// BigFloat 评审回归：并发读压测、边界悬崖、toDouble/str 往返与大精度除法对拍。
// 编译（链接 GMP）：
//   zig c++/g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 \
//       -I<head> -I $GMP_PREFIX/include test_bigfloat_review.cpp \
//       $GMP_PREFIX/lib/libgmp.a -o test_bigfloat_review.exe
#include <gmp.h>
#include "myriad.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace myriad;

static int checks = 0, fails = 0;

static void fail(const std::string &tag, const std::string &detail) {
    fails++;
    std::cerr << "[FAIL] " << tag << " " << detail << "\n";
}
static void expectTrue(const std::string &tag, bool ok) {
    checks++;
    if (!ok) fail(tag, "");
}

// ---------------- 参考值工具（mpq 精确有理数按 p 位四舍五入） ----------------
struct Mpz { mpz_t z; Mpz() { mpz_init(z); } ~Mpz() { mpz_clear(z); } };
struct Mpq { mpq_t q; Mpq() { mpq_init(q); } ~Mpq() { mpq_clear(q); } };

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
static void bfToMpq(const BigFloat &f, mpq_t out) { ratToMpq(f.toBigRat(), out); }

static void roundMpqToP(const mpq_t q, int p, mpq_t out) {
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
    if (k >= 0) { mpq_set_num(out, qint.z); mpq_set_den(out, p10.z); }
    else {
        Mpz one; mpz_set_ui(one.z, 1);
        mpz_mul(qint.z, qint.z, p10.z);
        mpq_set_num(out, qint.z); mpq_set_den(out, one.z);
    }
    mpq_canonicalize(out);
    if (neg) mpq_neg(out, out);
}

static void checkBf(const std::string &tag, const BigFloat &got, const mpq_t exact, int p) {
    checks++;
    Mpq want, g;
    roundMpqToP(exact, p, want.q);
    bfToMpq(got, g.q);
    if (!mpq_equal(g.q, want.q)) {
        fail(tag, "got=" + got.str() + " toRat=" + got.toBigRat().str());
    }
}

static std::string rndDigits(int n, std::mt19937_64 &rng) {
    std::string s;
    s.reserve(n);
    s.push_back((char)('1' + rng() % 9));
    for (int i = 1; i < n; i++) s.push_back((char)('0' + rng() % 10));
    return s;
}

int main() {
    std::mt19937_64 rng(20261227ULL);

    // ---------- 一、功能边界与异常 ----------
    {
        try { BigFloat("NaN"); fail("parse NaN", "未抛异常"); }
        catch (const std::invalid_argument &) {}
        try { BigFloat("inf"); fail("parse inf", "未抛异常"); }
        catch (const std::invalid_argument &) {}
        try { BigFloat("Infinity"); fail("parse Infinity", "未抛异常"); }
        catch (const std::invalid_argument &) {}
        try { BigFloat(BigInt(1)) / BigFloat(BigInt(0)); fail("div0", "未抛异常"); }
        catch (const std::runtime_error &) {}

        double dPos = BigFloat("1e400").toDouble();
        expectTrue("toDouble +inf", std::isinf(dPos) && dPos > 0);
        double dNeg = BigFloat("-1e400").toDouble();
        expectTrue("toDouble -inf", std::isinf(dNeg) && dNeg < 0);
        double dUnder = BigFloat("1e-400").toDouble();
        expectTrue("toDouble underflow 0", dUnder == 0.0);
    }

    // ---------- 二、str() 科学计数法阈值与往返 ----------
    {
        BigFloat big("1e40");
        std::string s = big.str();
        expectTrue("str big exp scientific", s.find('e') != std::string::npos && s.substr(0, 1) == "1");
        BigFloat big2("1e300000");
        expectTrue("str huge exp scientific", big2.str().find("e+") != std::string::npos);
        // 小指数仍走普通十进制
        expectTrue("str 1e3 plain", BigFloat("1e3").str() == "1000");
        expectTrue("str 1e-3 plain", BigFloat("1e-3").str() == "0.001");
        expectTrue("str 1.23e-2 plain", BigFloat("1.23e-2").str() == "0.0123");

        // parse(str(x)) 往返一致
        for (int it = 0; it < 300; it++) {
            int p = 5 + (int)(rng() % 45);
            std::string ds = rndDigits(p, rng);
            BigFloat f(ds, p);
            BigFloat g(f.str(), p);
            checks++;
            if (!(f == g)) fail("roundtrip", f.str() + " -> " + g.str());
        }
    }

    // ---------- 三、极端指数转换一致性 ----------
    {
        try { BigFloat("1e2000000").toBigRat(); fail("toBigRat huge exp", "未抛异常"); }
        catch (const std::overflow_error &) {}
        try { BigFloat("1e2000000").truncToBigInt(); fail("trunc huge exp", "未抛异常"); }
        catch (const std::overflow_error &) {}
        try { BigFloat("1e-2000000").toBigRat(); fail("toBigRat tiny exp", "未抛异常"); }
        catch (const std::overflow_error &) {}
        // 同量级、小指数差比较不抛错且方向正确
        expectTrue("cmp 1.2e200 > 9.8e199", BigFloat("1.2e200") > BigFloat("9.8e199"));
        expectTrue("cmp neg", BigFloat("-1.3") < BigFloat("-1.2"));
    }

    // ---------- 四、精度语义：二元结果取 prec 较大值 ----------
    {
        BigFloat a("0.1", 5), b("0.2", 20);
        expectTrue("add prec max", (a + b).precision() == 20);
        expectTrue("mul prec max", (a * b).precision() == 20);
        expectTrue("div prec max", (a / b).precision() == 20);
    }

    // ---------- 五、并发读压测：同一 const BigFloat 多线程读取 ----------
    {
        const int N = 8, rounds = 2000;
        std::vector<BigFloat> shared;
        shared.emplace_back("1.234567890123456789", 50);
        shared.emplace_back("-9.876543210987654321", 50);
        shared.emplace_back(rndDigits(200, rng), 200);
        shared.emplace_back("6.022e23", 50);
        shared.emplace_back("2.99792458e8", 50);

        // 单线程参考值
        std::vector<std::string> refStr, refSci, refRat;
        std::vector<double> refD;
        for (const auto &f : shared) {
            refStr.push_back(f.str());
            refSci.push_back(f.toScientific());
            refRat.push_back(f.toBigRat().str());
            refD.push_back(f.toDouble());
        }

        std::atomic<int> errors{0};
        std::vector<std::thread> th;
        for (int t = 0; t < N; t++) {
            th.emplace_back([&, t] {
                std::mt19937_64 lrng(1000 + t);
                for (int i = 0; i < rounds; i++) {
                    const BigFloat &f = shared[(t + i) % shared.size()];
                    std::string s = f.str();
                    std::string sc = f.toScientific();
                    BigRat r = f.toBigRat();
                    double d = f.toDouble();
                    bool eq = (s == refStr[(t + i) % shared.size()]) &&
                              (sc == refSci[(t + i) % shared.size()]) &&
                              (r.str() == refRat[(t + i) % shared.size()]) &&
                              (d == refD[(t + i) % shared.size()]);
                    if (!eq) { errors++; continue; }
                    // 并发读参与四则运算（结果与本地副本一致）
                    BigFloat one("1.5", 50);
                    BigFloat x = f + one;
                    BigFloat y = f * one;
                    BigFloat z = f / one;
                    BigFloat fc(f);
                    if (!(x == fc + one && y == fc * one && z == fc / one)) errors++;
                    (void)lrng;
                }
            });
        }
        for (auto &t : th) t.join();
        expectTrue("concurrent read no divergence", errors.load() == 0);
    }

    // ---------- 六、扩展对拍：toDouble 与 GMP mpf ----------
    {
        mpf_t m1, m2;
        mpf_inits(m1, m2, (mpf_ptr)0);
        for (int it = 0; it < 200; it++) {
            int p = 8 + (int)(rng() % 30);
            std::string ds = rndDigits(p, rng);
            BigFloat f(ds, p);
            mpf_set_str(m1, ds.c_str(), 10);
            double g = mpf_get_d(m1);
            double ours = f.toDouble();
            checks++;
            double rel = g != 0 ? std::fabs(ours - g) / std::fabs(g) : std::fabs(ours - g);
            if (rel > 1e-12) fail("toDouble vs mpf", f.str() + " ours=" + std::to_string(ours) + " gmp=" + std::to_string(g));
        }
        mpf_clears(m1, m2, (mpf_ptr)0);
    }

    // ---------- 七、扩展对拍：大精度除法（p=2000） ----------
    {
        for (int it = 0; it < 10; it++) {
            int p = 2000;
            BigInt a(rndDigits(p, rng)), b(rndDigits(p, rng));
            if (b.isZero()) b = BigInt(1);
            BigFloat f = BigFloat(a, p) / BigFloat(b, p);
            Mpq exact;
            Mpz ma, mb;
            bigToMpz(a, ma.z);
            bigToMpz(b, mb.z);
            mpq_set_num(exact.q, ma.z);
            mpq_set_den(exact.q, mb.z);
            mpq_canonicalize(exact.q);
            checkBf("bf big div", f, exact.q, p);
        }
    }

    // ---------- 八、随机四则 + 除法对拍（补 GMP 精确参考） ----------
    {
        for (int it = 0; it < 300; it++) {
            int pa = 2 + (int)(rng() % 59);
            int pb = 2 + (int)(rng() % 59);
            BigInt a(rndDigits(45, rng)), b(rndDigits(45, rng));
            BigInt c(rndDigits(45, rng)), d(rndDigits(45, rng));
            if (b.isZero()) b = BigInt(1);
            if (d.isZero()) d = BigInt(1);
            BigRat rx(a, b), ry(c, d);
            BigFloat x(rx, pa), y(ry, pb);
            Mpq qx, qy, qz;
            bfToMpq(x, qx.q);
            bfToMpq(y, qy.q);
            int p = pa > pb ? pa : pb;
            mpq_add(qz.q, qx.q, qy.q); checkBf("bf add", x + y, qz.q, p);
            mpq_sub(qz.q, qx.q, qy.q); checkBf("bf sub", x - y, qz.q, p);
            mpq_mul(qz.q, qx.q, qy.q); checkBf("bf mul", x * y, qz.q, p);
            if (!y.isZero()) { mpq_div(qz.q, qx.q, qy.q); checkBf("bf div", x / y, qz.q, p); }
        }
    }

    std::cout << "checks=" << checks << " fails=" << fails << "\n";
    return fails ? 1 : 0;
}
