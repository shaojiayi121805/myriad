// 24h 差分 fuzz 回归 B 组（C Karatsuba/Toom 乘法、D divmod BZ arena、
// E gcd/半 GCD、F egcd/modInverse 不平衡长度）。
// 编译（本机）：
//   zig c++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I. \
//       -I <gmp-prefix>\include tests/test_fuzz_regressions_b.cpp \
//       <gmp-prefix>\lib\libgmp.a -o test_fuzz_regressions_b.exe
// 编译（CI）：g++ $FLAGS tests/test_fuzz_regressions_b.cpp -lgmp -o ...
#include <gmp.h>
#include "myriad.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

static int g_checks = 0, g_fails = 0;

static void check(bool ok, const char *name) {
    ++g_checks;
    if (!ok) { ++g_fails; std::printf("FAIL: %s\n", name); }
    else std::printf("ok: %s\n", name);
}

static BigInt ones(size_t n) {
    std::string s = "0x" + std::string(16 * n, 'f');
    return BigInt(s);
}

static void toMpz(const BigInt &x, mpz_t z) {
    if (x.d.empty()) { mpz_set_ui(z, 0); return; }
    mpz_import(z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.data());
    if (x.neg) mpz_neg(z, z);
}

static BigInt fromMpz(const mpz_t z) {
    BigInt r;
    size_t n = mpz_size(z);
    r.d.resize(n);
    if (n) mpz_export(r.d.data(), 0, -1, sizeof(u64), 0, 0, z);
    r.norm();
    return r;
}

static bool sameBig(const BigInt &x, const BigInt &y) {
    if (x.neg != y.neg) return false;
    if (x.d.size() != y.d.size()) return false;
    for (size_t i = 0; i < x.d.size(); ++i) if (x.d[i] != y.d[i]) return false;
    return true;
}

// ---------- BUG C: 乘法（Karatsuba / Toom-3 不等长）----------
static void dumpBig(const char *tag, const BigInt &x) {
    std::printf("%s size=%zu head=", tag, x.d.size());
    for (size_t i = x.d.size(), j = 0; i-- > 0 && j < 4; ++j) std::printf("%016llx ", (unsigned long long)x.d[i]);
    std::printf("| tail=");
    for (size_t i = 0; i < 4 && i < x.d.size(); ++i) std::printf("%016llx ", (unsigned long long)x.d[i]);
    std::printf("\n");
}
static size_t firstDiff(const BigInt &x, const BigInt &y) {
    size_t n = x.d.size() < y.d.size() ? x.d.size() : y.d.size();
    for (size_t i = n; i-- > 0;) if (x.d[i] != y.d[i]) return i;
    return n;
}
static void bugC_mul() {
    std::printf("== BUG C: mul all-ones ==\n");
    struct Case { size_t na, nb; };
    std::vector<Case> cases = {
        {1000, 1500}, {999, 1500}, {1001, 1500}, {1000, 1499}, {1000, 1501},
        {1000, 1000}, {1500, 1500}, {500, 750}, {400, 600}, {384, 512},
        {560, 700}, {960, 1200},
    };
    for (size_t k = 0; k < cases.size(); ++k) {
        BigInt a = ones(cases[k].na);
        BigInt b = ones(cases[k].nb);
        BigInt p = mul(a, b);
        mpz_t A, B, P;
        mpz_init(A); mpz_init(B); mpz_init(P);
        toMpz(a, A); toMpz(b, B);
        mpz_mul(P, A, B);
        BigInt pref = fromMpz(P);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "mul %zux%zu all-ones", cases[k].na, cases[k].nb);
        if (!sameBig(p, pref)) { dumpBig(" got ", p); dumpBig("want ", pref); std::printf(" first diff limb=%zu\n", firstDiff(p, pref)); }
        check(sameBig(p, pref), nm);
        mpz_clear(A); mpz_clear(B); mpz_clear(P);
    }
    // 随机对拍（覆盖 Karatsuba/Toom 区间）
    std::mt19937_64 rng(20261227);
    for (int k = 0; k < 30; ++k) {
        size_t na = 30 + rng() % 1000;
        size_t nb = 30 + rng() % 1000;
        BigInt a, b;
        a.d.resize(na); b.d.resize(nb);
        for (size_t i = 0; i < na; ++i) a.d[i] = rng();
        for (size_t i = 0; i < nb; ++i) b.d[i] = rng();
        a.norm(); b.norm();
        BigInt p = mul(a, b);
        mpz_t A, B, P;
        mpz_init(A); mpz_init(B); mpz_init(P);
        toMpz(a, A); toMpz(b, B);
        mpz_mul(P, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "mul random %zux%zu", na, nb);
        check(sameBig(p, fromMpz(P)), nm);
        mpz_clear(A); mpz_clear(B); mpz_clear(P);
    }
}

// ---------- BUG D: divmod（BZ arena 容量）----------
static void bugD_divmod() {
    std::printf("== BUG D: divmod BZ arena ==\n");
    size_t nas[] = {1420, 1424, 1428, 1432, 1440, 1460};
    for (size_t k = 0; k < sizeof(nas) / sizeof(nas[0]); ++k) {
        BigInt a = ones(nas[k]);
        BigInt b = BigInt(1); b.shlBitsInPlace(128); b.addSmallInPlace(1);
        BigInt q, r;
        bool threw = false;
        try { divmod(a, b, q, r); } catch (...) { threw = true; }
        mpz_t A, B, Q, R;
        mpz_init(A); mpz_init(B); mpz_init(Q); mpz_init(R);
        toMpz(a, A); toMpz(b, B);
        mpz_fdiv_qr(Q, R, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "divmod na=%zu no-throw", nas[k]);
        check(!threw, nm);
        if (!threw) {
            BigInt qref = fromMpz(Q), rref = fromMpz(R);
            std::snprintf(nm, sizeof(nm), "divmod na=%zu quotient", nas[k]);
            check(sameBig(q, qref), nm);
            std::snprintf(nm, sizeof(nm), "divmod na=%zu remainder", nas[k]);
            check(sameBig(r, rref), nm);
            // 恒等式 a = q*b + r
            BigInt back = add(mul(q, b), r);
            std::snprintf(nm, sizeof(nm), "divmod na=%zu identity", nas[k]);
            check(sameBig(back, a), nm);
        }
        mpz_clear(A); mpz_clear(B); mpz_clear(Q); mpz_clear(R);
    }
}

// ---------- BUG E: gcd / 半 GCD ----------
static void bugE_gcd() {
    std::printf("== BUG E: gcd half-gcd boundary ==\n");
    // 云 fuzz 原始输入（报告 §BUG E）：A=ones(2191)，
    // B=(0xb80bebc29e35de94<<(64*2190))+(1<<(64*1476+49))+(2<<(64*968))，gcd=3。
    {
        BigInt A = ones(2191);
        BigInt B(0xb80bebc29e35de94ULL); B.shlBitsInPlace(64 * 2190);
        BigInt t1(1); t1.shlBitsInPlace(64 * 1476 + 49);
        BigInt t2(2); t2.shlBitsInPlace(64 * 968);
        B = add(add(B, t1), t2);
        BigInt g = gcd(A, B);
        mpz_t A_, B_, G;
        mpz_init(A_); mpz_init(B_); mpz_init(G);
        toMpz(A, A_); toMpz(B, B_);
        mpz_gcd(G, A_, B_);
        check(sameBig(g, fromMpz(G)) && g.d.size() == 1 && g.d[0] == 3, "gcd fuzz original L=2191");
        mpz_clear(A_); mpz_clear(B_); mpz_clear(G);
    }
    for (size_t L = 2185; L <= 2200; ++L) {
        BigInt x = ones(L);
        BigInt a = mul(BigInt(3), x);
        BigInt y = sub(x, BigInt(2));
        BigInt b = mul(BigInt(3), y);
        BigInt g = gcd(a, b);
        mpz_t A, B, G;
        mpz_init(A); mpz_init(B); mpz_init(G);
        toMpz(a, A); toMpz(b, B);
        mpz_gcd(G, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "gcd L=%zu expect 3", L);
        check(sameBig(g, fromMpz(G)) && g.isOne() == false && g.d.size() == 1 && g.d[0] == 3, nm);
        mpz_clear(A); mpz_clear(B); mpz_clear(G);
    }
    // 随机对拍覆盖 2100..2300 区间
    std::mt19937_64 rng(424242);
    for (int k = 0; k < 20; ++k) {
        size_t na = 2100 + rng() % 200;
        size_t nb = 2100 + rng() % 200;
        BigInt a, b;
        a.d.resize(na); b.d.resize(nb);
        for (size_t i = 0; i < na; ++i) a.d[i] = rng();
        for (size_t i = 0; i < nb; ++i) b.d[i] = rng();
        a.norm(); b.norm();
        BigInt g = gcd(a, b);
        mpz_t A, B, G;
        mpz_init(A); mpz_init(B); mpz_init(G);
        toMpz(a, A); toMpz(b, B);
        mpz_gcd(G, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "gcd random %zux%zu", na, nb);
        check(sameBig(g, fromMpz(G)), nm);
        mpz_clear(A); mpz_clear(B); mpz_clear(G);
    }
}

// ---------- BUG F: egcd / modInverse 不平衡长度 ----------
static void bugF_egcd() {
    std::printf("== BUG F: egcd / modInverse unbalanced ==\n");
    size_t limbs[] = {58, 59, 60};
    for (size_t k = 0; k < sizeof(limbs) / sizeof(limbs[0]); ++k) {
        BigInt a = ones(limbs[k]);
        BigInt b = BigInt(1); b.shlBitsInPlace(86); // 2^86, even
        BigInt x, y;
        BigInt g = egcd(a, b, x, y);
        mpz_t A, B, X, Y, G;
        mpz_init(A); mpz_init(B); mpz_init(X); mpz_init(Y); mpz_init(G);
        toMpz(a, A); toMpz(b, B);
        mpz_gcd(G, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "egcd L=%zu gcd", limbs[k]);
        check(sameBig(g, fromMpz(G)), nm);
        // a*x + b*y == g
        BigInt lin = add(mul(a, x), mul(b, y));
        std::snprintf(nm, sizeof(nm), "egcd L=%zu Bezout", limbs[k]);
        check(sameBig(lin, g), nm);
        bool ok = modInverse(a, b, y);
        BigInt prod = mul(a, y);
        BigInt rem = modPos(prod, b);
        std::snprintf(nm, sizeof(nm), "modInverse L=%zu ok", limbs[k]);
        check(ok && rem.isOne(), nm);
        mpz_clear(A); mpz_clear(B); mpz_clear(X); mpz_clear(Y); mpz_clear(G);
    }
    // 小奇数 b（需与 ones(59) 互质；3、5 整除全 1 串，属非可逆，不纳入）
    u64 odds[] = {7, 11, 13, 101, 17, 19, 23, 29};
    for (size_t k = 0; k < sizeof(odds) / sizeof(odds[0]); ++k) {
        BigInt a = ones(59);
        BigInt b(odds[k]);
        BigInt x, y;
        BigInt g = egcd(a, b, x, y);
        BigInt lin = add(mul(a, x), mul(b, y));
        mpz_t A, B, G;
        mpz_init(A); mpz_init(B); mpz_init(G);
        toMpz(a, A); toMpz(b, B); mpz_gcd(G, A, B);
        char nm[128];
        std::snprintf(nm, sizeof(nm), "egcd vs %llu gcd", (unsigned long long)odds[k]);
        check(sameBig(g, fromMpz(G)) && sameBig(lin, g), nm);
        if (g.isOne()) {
            bool ok = modInverse(a, b, y);
            BigInt rem = modPos(mul(a, y), b);
            std::snprintf(nm, sizeof(nm), "modInverse vs %llu", (unsigned long long)odds[k]);
            check(ok && rem.isOne(), nm);
        }
        mpz_clear(A); mpz_clear(B); mpz_clear(G);
    }
    // 云 fuzz 原始第二例：egcd(2^6196, 2^6080-128)，gcd=80。
    {
        BigInt a(1); a.shlBitsInPlace(6196);
        BigInt b(1); b.shlBitsInPlace(6080); b = sub(b, BigInt(128));
        BigInt x, y;
        BigInt g = egcd(a, b, x, y);
        BigInt lin = add(mul(a, x), mul(b, y));
        mpz_t A, B, G;
        mpz_init(A); mpz_init(B); mpz_init(G);
        toMpz(a, A); toMpz(b, B); mpz_gcd(G, A, B);
        check(sameBig(g, fromMpz(G)) && sameBig(lin, g), "egcd fuzz second gcd=80");
        bool ok = modInverse(a, b, y);
        check(!ok, "modInverse vs 80 gcd (non-invertible)");
        mpz_clear(A); mpz_clear(B); mpz_clear(G);
    }
}

// ---------- 随机对拍加强：跨 Karatsuba / 半GCD / BZ 区间 ----------
static void bugG_randomSoak() {
    std::printf("== random soak: mul / gcd / egcd / divmod ==\n");
    gmp_randstate_t rs; gmp_randinit_default(rs); gmp_randseed_ui(rs, 20261227);
    mpz_t A, B, G, Q, R, P, T;
    mpz_inits(A, B, G, Q, R, P, T, NULL);
    std::mt19937_64 rng(20261227);
    std::uniform_int_distribution<int> nd(30, 2400);
    for (int k = 0; k < 40; ++k) {
        int na = nd(rng), nb = nd(rng);
        mpz_urandomb(A, rs, (unsigned long)(64u * na));
        mpz_urandomb(B, rs, (unsigned long)(64u * nb));
        if (mpz_sgn(B) == 0) mpz_set_ui(B, 1);
        BigInt a = fromMpz(A), b = fromMpz(B);
        char nm[160];
        // mul
        BigInt rm = mul(a, b);
        mpz_mul(P, A, B);
        std::snprintf(nm, sizeof(nm), "mul %dx%d", na, nb);
        check(sameBig(rm, fromMpz(P)), nm);
        // gcd
        BigInt gg = gcd(a, b);
        mpz_gcd(G, A, B);
        std::snprintf(nm, sizeof(nm), "gcd %dx%d", na, nb);
        check(sameBig(gg, fromMpz(G)), nm);
        // egcd + Bezout
        BigInt x, y, ge = egcd(a, b, x, y);
        BigInt lin = add(mul(a, x), mul(b, y));
        mpz_gcd(G, A, B);
        std::snprintf(nm, sizeof(nm), "egcd %dx%d", na, nb);
        check(sameBig(ge, fromMpz(G)) && sameBig(lin, ge), nm);
        // divmod identity vs GMP quotient/remainder
        BigInt q, r; divmod(a, b, q, r);
        mpz_divmod(Q, R, A, B);
        std::snprintf(nm, sizeof(nm), "divmod %dx%d", na, nb);
        check(sameBig(q, fromMpz(Q)) && sameBig(r, fromMpz(R)), nm);
    }
    mpz_clears(A, B, G, Q, R, P, T, NULL);
    gmp_randclear(rs);
}

int main() {
    bugC_mul();
    bugD_divmod();
    bugE_gcd();
    bugF_egcd();
    bugG_randomSoak();
    if (g_fails == 0) {
        std::printf("all fuzz-regression-B checks passed (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("%d of %d checks failed\n", g_fails, g_checks);
    return 1;
}
