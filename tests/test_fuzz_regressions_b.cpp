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

// ---------- CRASH: gcd 不平衡 A≫B 触发 BZ arena 溢出 ----------
// 24h 云测 2026-12-28 20:24:00，mode=gcd seed=1247389853 campaign iter=1 稳定抛
// "MYRIAD: BZ arena overflow" (rc=134)。该例 A=2049 limbs 交替 FF/00，B=23 limbs
// 随机负数，gcd=3。下方按 fuzzer 的 Rng/genBig 流程确定性复刻该对；核心断言不依赖
// GMP（仅校验不抛异常且结果为 3），另附 GMP 对拍。
static const uint64_t H_GOLD = 0x9e3779b97f4a7c15ULL;
static const size_t H_BOUND[] = {
    1,2,3,4,5,7,8,9,15,16,17,23,24,25,31,32,33,47,48,49,55,56,57,63,64,65,
    79,80,95,96,97,111,112,113,127,128,129,143,144,159,160,191,192,193,199,
    200,201,223,224,225,239,240,255,256,257,263,264,271,272,319,320,383,384,
    385,447,448,449,479,480,511,512,513,559,560,561,639,640,671,672,767,768,
    769,799,800,895,896,959,960,961,1023,1024,1025,1151,1152,1200,1296,1535,
    1536,1537,1919,1920,2047,2048,2049,2299,2300,2301,2400,2559,2560,3071,
    3072,4095,4096,4097,5191,5192,6144,8191,8192,8193};
static const size_t H_NBOUND = sizeof(H_BOUND) / sizeof(H_BOUND[0]);

struct H_Rng {
    uint64_t s;
    explicit H_Rng(uint64_t seed) : s(seed ? seed : 0xabcdef123456789ULL) {}
    uint64_t next() {
        s += H_GOLD;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    uint64_t below(uint64_t n) { return n ? next() % n : 0; }
    bool coin(unsigned pct) { return (next() % 100) < pct; }
};

static size_t h_pickLimbs(H_Rng &r, size_t maxRand, size_t cap) {
    size_t n;
    if (r.coin(65)) {
        std::vector<size_t> ok;
        for (size_t i = 0; i < H_NBOUND; i++) if (H_BOUND[i] <= cap) ok.push_back(H_BOUND[i]);
        n = ok[r.below(ok.size())];
    } else n = 1 + (size_t)r.below(maxRand > cap ? cap : maxRand);
    if (n > cap) n = cap;
    return n;
}

static BigInt h_genBig(H_Rng &r, size_t n, int pat) {
    if (n == 0) return BigInt(0);
    if (pat < 0) pat = (int)r.below(10);
    BigInt x; x.neg = false; x.d.resize(n, 0);
    switch (pat) {
    case 0: for (size_t i = 0; i < n; i++) x.d[i] = r.next(); break;
    case 1: for (size_t i = 0; i < n; i++) x.d[i] = ~0ULL; break;
    case 2: {
        for (size_t i = 0; i < n; i++) x.d[i] = 0;
        int bits = 1 + (int)r.below(5);
        for (int k = 0; k < bits; k++) { size_t p = (size_t)r.below(n * 64); x.d[p >> 6] |= 1ULL << (p & 63); }
        break; }
    case 3: for (size_t i = 0; i < n; i++) x.d[i] = r.next(); x.d[n-1] = ~0ULL; if (n > 1) x.d[0] = r.next() >> (r.below(32)); break;
    case 4: for (size_t i = 0; i < n; i++) x.d[i] = r.next(); x.d[0] = ~0ULL; if (n > 1) x.d[n-1] |= (1ULL << (63 - r.below(32))); break;
    case 5: for (size_t i = 0; i < n; i++) x.d[i] = (i & 1) ? 0 : ~0ULL; break;
    case 6: for (size_t i = 0; i < n; i++) x.d[i] = r.coin(30) ? r.next() : 0; break;
    case 7: x.d[n-1] = 1ULL << r.below(64); break;
    case 8: for (size_t i = 0; i < n; i++) x.d[i] = ~0ULL; { size_t sh = (size_t)r.below(64); if (sh) { for (size_t i = 0; i < n; i++) x.d[i] = ~0ULL; x.d[0] &= ~((1ULL << sh) - 1); } } break;
    default: for (size_t i = 0; i < n; i++) x.d[i] = r.below(1000000007ULL) * (r.below(1000) + 1); break;
    }
    if (x.d[n-1] == 0) x.d[n-1] = 1 + r.below(0xFFFFFFFFFFFFFFFFULL);
    x.norm();
    if (r.coin(45) && !x.isZero()) x.neg = true;
    return x;
}

static void bugCrash_gcdArena() {
    std::printf("== CRASH: gcd A>>B BZ arena (seed 1247389853 iter=1) ==\n");
    H_Rng r(1247389853ULL + 1 * H_GOLD);
    int roll = (int)r.below(100);
    size_t na, nb;
    if (roll < 55) { na = h_pickLimbs(r, 240, 400);  nb = h_pickLimbs(r, 240, 400); }
    else if (roll < 90) { na = h_pickLimbs(r, 900, 2300); nb = h_pickLimbs(r, 900, 2300); }
    else { na = 2290 + r.below(40); nb = 2280 + r.below(60); }
    BigInt a = h_genBig(r, na, (int)r.below(10));
    BigInt b = h_genBig(r, nb, (int)r.below(10));
    if (r.coin(40)) a.neg = false;
    if (r.coin(40)) b.neg = false;
    std::printf("  roll=%d na=%zu nb=%zu negA=%d negB=%d\n", roll, na, nb, (int)a.neg, (int)b.neg);

    bool threw = false;
    BigInt g;
    try { g = gcd(a, b); } catch (...) { threw = true; }
    check(!threw, "gcd crash pair no-throw");
    if (!threw) {
        check(g.d.size() == 1 && g.d[0] == 3, "gcd crash pair result == 3");
        mpz_t A, B, G;
        mpz_init(A); mpz_init(B); mpz_init(G);
        toMpz(a, A); toMpz(b, B);
        mpz_gcd(G, A, B);
        check(sameBig(g, fromMpz(G)), "gcd crash pair vs GMP");
        mpz_clear(A); mpz_clear(B); mpz_clear(G);
    }
}

int main() {
    bugC_mul();
    bugD_divmod();
    bugE_gcd();
    bugF_egcd();
    bugG_randomSoak();
    bugCrash_gcdArena();
    if (g_fails == 0) {
        std::printf("all fuzz-regression-B checks passed (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("%d of %d checks failed\n", g_fails, g_checks);
    return 1;
}
