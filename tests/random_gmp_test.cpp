// 随机对拍：BigRat / BigFloat 对 GMP mpq 精确参考。
// 编译：
//   g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 ^
//       -I<head_dir> -I $GMP_PREFIX/include random_gmp_test.cpp ^
//       $GMP_PREFIX/lib/libgmp.a -o random_gmp_test.exe
#include <gmp.h>
#include "myriad.h"
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

struct Mpz {
    mpz_t z;
    Mpz() { mpz_init(z); }
    ~Mpz() { mpz_clear(z); }
    Mpz(const Mpz &) = delete;
    Mpz &operator=(const Mpz &) = delete;
};
struct Mpq {
    mpq_t q;
    Mpq() { mpq_init(q); }
    ~Mpq() { mpq_clear(q); }
    Mpq(const Mpq &) = delete;
    Mpq &operator=(const Mpq &) = delete;
};

static int checks = 0, fails = 0;

static void bigToMpz(const BigInt &x, mpz_t out) {
    if (x.d.empty()) mpz_set_ui(out, 0);
    else mpz_import(out, x.d.size(), -1, sizeof(myriad::u64), 0, 0, x.d.data());
    if (x.neg && !x.d.empty()) mpz_neg(out, out);
}

static void ratToMpq(const BigRat &r, mpq_t out) {
    Mpz n, d;
    bigToMpz(r.num, n.z);
    bigToMpz(r.den, d.z);
    mpq_set_num(out, n.z);
    mpq_set_den(out, d.z);
    mpq_canonicalize(out);
}

static void bfToMpq(const BigFloat &f, mpq_t out) {
    ratToMpq(f.toBigRat(), out);
}

static BigInt randomBigInt(std::mt19937_64 &rng, int maxDigits, bool allowZero) {
    if (allowZero && (rng() % 17) == 0) return BigInt(0);
    int len = 1 + (int)(rng() % (unsigned)maxDigits);
    std::string s;
    s.reserve(len + 1);
    if (rng() & 1ULL) s.push_back('-');
    s.push_back((char)('1' + (int)(rng() % 9)));
    for (int i = 1; i < len; i++) s.push_back((char)('0' + (int)(rng() % 10)));
    return BigInt(s);
}

static void printMpq(const char *tag, const mpq_t q) {
    Mpz n, d;
    mpq_get_num(n.z, q);
    mpq_get_den(d.z, q);
    std::vector<char> sn(mpz_sizeinbase(n.z, 10) + 3, 0);
    std::vector<char> sd(mpz_sizeinbase(d.z, 10) + 3, 0);
    mpz_get_str(sn.data(), 10, n.z);
    mpz_get_str(sd.data(), 10, d.z);
    std::cerr << "  " << tag << " = " << sn.data() << "/" << sd.data() << "\n";
}

// 把有理数 q 按 p 位有效十进制数字、四舍五入（半数远离零）舍入到 mpq out。
static void roundMpqToP2(const mpq_t q, int p, mpq_t out) {
    if (mpq_sgn(q) == 0) { mpq_set_ui(out, 0, 1); return; }
    bool neg = mpq_sgn(q) < 0;
    Mpq a;
    mpq_abs(a.q, q);
    Mpz n, d;
    mpq_get_num(n.z, a.q);
    mpq_get_den(d.z, a.q);

    long long e = 0;
    if (mpz_cmp(n.z, d.z) >= 0) {
        Mpz ip;
        mpz_tdiv_q(ip.z, n.z, d.z);
        size_t cap = mpz_sizeinbase(ip.z, 10) + 3;
        std::vector<char> buf(cap, 0);
        mpz_get_str(buf.data(), 10, ip.z);
        e = (long long)std::strlen(buf.data()) - 1;
    } else {
        Mpz tmp;
        mpz_set(tmp.z, n.z);
        long long j = 0;
        while (mpz_cmp(tmp.z, d.z) < 0) { mpz_mul_ui(tmp.z, tmp.z, 10); j++; }
        e = -j;
    }
    long long k = (long long)p - 1 - e;
    Mpz p10, numScaled, denScaled, qint, rem;
    if (k >= 0) {
        mpz_ui_pow_ui(p10.z, 10, (unsigned long)k);
        mpz_mul(numScaled.z, n.z, p10.z);
        mpz_set(denScaled.z, d.z);
    } else {
        mpz_ui_pow_ui(p10.z, 10, (unsigned long)(-k));
        mpz_set(numScaled.z, n.z);
        mpz_mul(denScaled.z, d.z, p10.z);
    }
    mpz_tdiv_qr(qint.z, rem.z, numScaled.z, denScaled.z);
    Mpz twice;
    mpz_mul_ui(twice.z, rem.z, 2);
    if (mpz_cmp(twice.z, denScaled.z) >= 0) mpz_add_ui(qint.z, qint.z, 1);

    if (k >= 0) {
        mpq_set_num(out, qint.z);
        mpq_set_den(out, p10.z);
    } else {
        Mpz one;
        mpz_set_ui(one.z, 1);
        mpz_mul(qint.z, qint.z, p10.z);
        mpq_set_num(out, qint.z);
        mpq_set_den(out, one.z);
    }
    mpq_canonicalize(out);
    if (neg) mpq_neg(out, out);
}

static void checkRat(const std::string &tag, const BigRat &got, const mpq_t want) {
    checks++;
    Mpq g;
    ratToMpq(got, g.q);
    if (!mpq_equal(g.q, want)) {
        fails++;
        std::cerr << "[FAIL] " << tag << " got " << got.str() << "\n";
        printMpq("want", want);
    }
}

static void checkBf(const std::string &tag, const BigFloat &got, const mpq_t exact, int p) {
    checks++;
    Mpq want, g;
    roundMpqToP2(exact, p, want.q);
    bfToMpq(got, g.q);
    if (!mpq_equal(g.q, want.q)) {
        fails++;
        std::cerr << "[FAIL] " << tag << " p=" << p << " got=" << got.str() << " toRat=" << got.toBigRat().str() << "\n";
        printMpq("want", want.q);
    }
}

int main() {
    std::mt19937_64 rng(20261227ULL);
    for (int it = 0; it < 1500; it++) {
        BigInt a = randomBigInt(rng, 60, true);
        BigInt b = randomBigInt(rng, 60, true);
        BigInt c = randomBigInt(rng, 60, true);
        BigInt d = randomBigInt(rng, 60, false);
        if (d.isZero()) d = BigInt(1);
        BigRat x(a, b.isZero() ? BigInt(1) : b);
        BigRat y(c, d);

        Mpq qx, qy, qz;
        ratToMpq(x, qx.q);
        ratToMpq(y, qy.q);

        checkRat("rat add", x + y, (mpq_add(qz.q, qx.q, qy.q), qz.q));
        checkRat("rat sub", x - y, (mpq_sub(qz.q, qx.q, qy.q), qz.q));
        checkRat("rat mul", x * y, (mpq_mul(qz.q, qx.q, qy.q), qz.q));
        if (!y.isZero()) checkRat("rat div", x / y, (mpq_div(qz.q, qx.q, qy.q), qz.q));

        checks++;
        int wantCmp = mpq_cmp(qx.q, qy.q);
        int gotCmp = bigratCmp(x, y);
        if ((wantCmp < 0) != (gotCmp < 0) || (wantCmp == 0) != (gotCmp == 0) ||
            (wantCmp > 0) != (gotCmp > 0)) {
            fails++;
            std::cerr << "[FAIL] rat cmp " << x.str() << " vs " << y.str() << "\n";
        }
    }

    for (int it = 0; it < 1500; it++) {
        int pa = 2 + (int)(rng() % 59);
        int pb = 2 + (int)(rng() % 59);
        BigInt a = randomBigInt(rng, 45, true);
        BigInt b = randomBigInt(rng, 45, false);
        if (b.isZero()) b = BigInt(1);
        BigInt c = randomBigInt(rng, 45, true);
        BigInt d = randomBigInt(rng, 45, false);
        if (d.isZero()) d = BigInt(1);
        BigRat rx(a, b), ry(c, d);
        BigFloat x(rx, pa), y(ry, pb);

        Mpq qx, qy, qz;
        bfToMpq(x, qx.q);
        bfToMpq(y, qy.q);
        int p = pa > pb ? pa : pb;

        mpq_add(qz.q, qx.q, qy.q);
        checkBf("bf add", x + y, qz.q, p);
        mpq_sub(qz.q, qx.q, qy.q);
        checkBf("bf sub", x - y, qz.q, p);
        mpq_mul(qz.q, qx.q, qy.q);
        checkBf("bf mul", x * y, qz.q, p);
        if (!y.isZero()) {
            mpq_div(qz.q, qx.q, qy.q);
            checkBf("bf div", x / y, qz.q, p);
        }
    }

    // 纯整数除法的十进制舍入随机校验
    for (int it = 0; it < 1000; it++) {
        // 取 p 大于操作数位数，保证 BigFloat(a,p)/BigFloat(b,p) 的输入未被提前截断，
        // 从而与 GMP 精确 a/b 的舍入结果逐位对拍。
        int p = 45 + (int)(rng() % 30);
        BigInt a = randomBigInt(rng, 40, true);
        BigInt b = randomBigInt(rng, 40, false);
        if (b.isZero()) b = BigInt(1);
        BigFloat f = BigFloat(a, p) / BigFloat(b, p);
        Mpq exact;
        Mpz ma, mb;
        bigToMpz(a, ma.z);
        bigToMpz(b, mb.z);
        mpq_set_num(exact.q, ma.z);
        mpq_set_den(exact.q, mb.z);
        mpq_canonicalize(exact.q);
        checkBf("bf int div", f, exact.q, p);
    }

    std::cout << "checks=" << checks << " fails=" << fails << "\n";
    return fails ? 1 : 0;
}