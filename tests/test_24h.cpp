// tests/test_24h.cpp -- self-contained 24h soak + directed boundary suite.
//
// This file is ASCII-only and has no GMP / CUDA dependency: it compiles and
// runs with any supported Myriad configuration. By default it runs for 24
// hours: first a fixed set of directed boundary cases, then a long random
// invariant/differential loop. At the requested deadline (or on Ctrl+C /
// SIGTERM, or --max-iters) it prints a summary and exits.
//
// Build (C++11, single translation unit):
//   g++ -O2 -std=c++11 -I . tests/test_24h.cpp -o test_24h
//   g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_24h.cpp -o test_24h
//
// Usage:
//   test_24h                          # run 24 hours
//   test_24h --hours 24
//   test_24h --minutes 10
//   test_24h --seconds 2              # smoke / short run
//   test_24h --seconds 2 --seed 0x1234
//   test_24h --progress-sec 5
//   test_24h --max-iters 10
//   test_24h --help
//
// Environment variables (CLI overrides them):
//   MYRIAD_24H_HOURS, MYRIAD_24H_MINUTES, MYRIAD_24H_SECONDS
//   MYRIAD_24H_SEED, MYRIAD_24H_PROGRESS_SEC, MYRIAD_24H_MAX_ITERS
//
// Exit codes: 0 = PASS, 1 = FAIL, 2 = bad arguments, 130 = interrupted.

#include "myriad.h"

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace myriad;

namespace {

volatile std::sig_atomic_t g_stop = 0;
long long g_checks = 0;
long long g_fails = 0;
long long g_iter = 0;

void onSignal(int) { g_stop = 1; }

double now_s() {
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void failReport(const char *label, const std::string &detail) {
    ++g_fails;
    std::printf("FAIL|iter=%lld|%s|%s\n", g_iter, label, detail.c_str());
    std::fflush(stdout);
}

bool chk(bool ok, const char *label) {
    ++g_checks;
    if (!ok) failReport(label, "");
    return ok;
}

template <class F>
bool chk(bool ok, const char *label, F detail) {
    ++g_checks;
    if (!ok) failReport(label, detail());
    return ok;
}

std::string brief(const BigInt &x) {
    const std::string h = x.toHex();
    if (h.size() <= 96) return "dec=" + x.toDec() + " hex=" + h;
    return "bits=" + std::to_string((unsigned long long)x.bitLength()) +
           " limbs=" + std::to_string((unsigned long long)x.d.size()) +
           " hexhead=" + h.substr(0, 48) +
           " hextail=" + h.substr(h.size() - 48);
}

std::string briefStr(const std::string &s) {
    if (s.size() <= 180) return s;
    return s.substr(0, 90) + "..." + s.substr(s.size() - 90);
}

std::string briefRat(const BigRat &r) {
    return "(" + brief(r.num) + ")/(" + brief(r.den) + ")";
}

bool chkEqBig(const char *label, const BigInt &got, const BigInt &want,
              const std::string &ctx) {
    return chk(cmp(got, want) == 0, label, [&]() -> std::string {
        return ctx + " got{" + brief(got) + "} want{" + brief(want) + "}";
    });
}

bool chkEqStr(const char *label, const std::string &got,
              const std::string &want, const std::string &ctx = "") {
    return chk(got == want, label, [&]() -> std::string {
        return ctx + " got='" + briefStr(got) + "' want='" + briefStr(want) + "'";
    });
}

BigInt pow2(size_t bits) {
    BigInt x(1);
    x.shlBitsInPlace(bits);
    return x;
}

// 2^(64*limbs) - 1: exactly all-ones limbs.
BigInt ones(size_t limbs) {
    return sub(pow2(64 * limbs), BigInt(1));
}

// (2^(64a)-1) * (2^(64b)-1) = 2^(64(a+b)) - 2^(64a) - 2^(64b) + 1.
BigInt onesProductExpected(size_t a, size_t b) {
    BigInt r = pow2(64 * (a + b));
    r = sub(r, pow2(64 * a));
    r = sub(r, pow2(64 * b));
    return add(r, BigInt(1));
}

// (2^(64n)-1)^2 = 2^(128n) - 2^(64n+1) + 1.
BigInt onesSquareExpected(size_t n) {
    return add(sub(pow2(128 * n), pow2(64 * n + 1)), BigInt(1));
}

BigInt fermatNumber(int n) {
    BigInt x(1);
    x.shlBitsInPlace((size_t)(1ULL << n));
    x.addSmallInPlace(1);
    return x;
}

BigInt modEven(u64 k, u64 odd) {
    BigInt m = pow2((size_t)k);
    if (odd != 1) m = mulSmall(m, odd);
    return m;
}

bool floorProp(const BigInt &r, const BigInt &n) {
    if (r.isNeg()) return false;
    BigInt r1 = add(r, BigInt(1));
    return cmp(mul(r, r), n) <= 0 && cmp(mul(r1, r1), n) > 0;
}

// ---------------------------------------------------------------------------
// Directed boundary cases
// ---------------------------------------------------------------------------

void directedAddSubCarry() {
    static const char *vals[] = {
        "0", "1", "-1", "2", "-2",
        "999999999999999999", "1000000000000000000",
        "9999999999999999999", "10000000000000000000",
        "18446744073709551615", "-18446744073709551615",
        "18446744073709551616", "18446744073709551617"
    };
    const size_t n = sizeof(vals) / sizeof(vals[0]);
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            BigInt a(vals[i]), b(vals[j]);
            BigInt s = add(a, b);
            chk(sub(s, b) == a, "directed.add_sub", [&]() -> std::string {
                return std::string("a=") + vals[i] + " b=" + vals[j];
            });
            chk(add(b, a) == s, "directed.add_comm", [&]() -> std::string {
                return std::string("a=") + vals[i] + " b=" + vals[j];
            });
            chk(add(sub(a, b), b) == a, "directed.sub_add", [&]() -> std::string {
                return std::string("a=") + vals[i] + " b=" + vals[j];
            });
        }
    }

    // Carry chain: ones(7) + 1 == 2^448; borrow chain: 2^448 - 1 == ones(7).
    BigInt all = ones(7);
    BigInt t = add(all, BigInt(1));
    chkEqBig("directed.carry_chain", t, pow2(64 * 7), "ones(7)+1");
    chkEqBig("directed.borrow_chain", sub(t, BigInt(1)), all, "2^448-1");
    chk(sub(BigInt(0), BigInt(1)).toDec() == "-1", "directed.zero_minus_one");
    chk(add(BigInt(-1), BigInt(1)).isZero(), "directed.neg_one_plus_one");

    // Single-limb max squared: (2^64-1)^2 = 2^128 - 2^65 + 1.
    BigInt mx("18446744073709551615");
    chkEqBig("directed.u64max_square", mul(mx, mx),
             add(sub(pow2(128), pow2(65)), BigInt(1)), "u64max^2");
    chk(mul(BigInt(0), mx).isZero() && mul(mx, BigInt(1)) == mx, "directed.mul_identity");
}

void checkOnesMul(size_t na, size_t nb) {
    BigInt a = ones(na), b = ones(nb);
    BigInt got = mul(a, b);
    BigInt want = onesProductExpected(na, nb);
    chkEqBig("directed.ones_mul", got, want,
             "na=" + std::to_string((unsigned long long)na) +
             " nb=" + std::to_string((unsigned long long)nb));
}

void checkOnesSquare(size_t n) {
    BigInt a = ones(n);
    BigInt got = mul(a, a);
    BigInt want = onesSquareExpected(n);
    chkEqBig("directed.ones_square", got, want,
             "limbs=" + std::to_string((unsigned long long)n));
}

void directedMulThresholds() {
    const long long kara = (long long)MYRIAD_KARA_THRESH;
    const long long sqrK = (long long)MYRIAD_SQR_KARA_THRESH;
    const long long toom = (long long)MYRIAD_TOOM_THRESH;
    const long long toomMul = (long long)MYRIAD_TOOM_MUL_THRESH;
    const long long fft = (long long)MYRIAD_FFT_THRESH;
    const long long ntt = (long long)MYRIAD_NTT_THRESH;

    // Asymmetric all-ones products (a != b) across dispatch thresholds.
    checkOnesMul(17, 300);
    for (int d = -1; d <= 1; ++d) {
        size_t k = (size_t)(kara + d);
        checkOnesMul(k, k + 23);
    }
    for (int d = -1; d <= 1; ++d) {
        size_t t = (size_t)(toom + d);
        checkOnesMul(t, t + 37);
    }
    if (toomMul != toom) {
        for (int d = -1; d <= 1; ++d) {
            size_t t = (size_t)(toomMul + d);
            checkOnesMul(t, t + 37);
        }
    }
    for (int d = -1; d <= 1; ++d) {
        size_t f = (size_t)(fft + d);
        checkOnesMul(f, f + 511);
    }
    for (int d = -1; d <= 1; ++d) {
        size_t n = (size_t)(ntt + d);
        checkOnesMul(n, n + 33);
    }
    // Explicit asymmetric FFT-range pair.
    checkOnesMul((size_t)fft, 1500);

    // All-ones squares near square/Karatsuba/FFT thresholds.
    for (int d = -1; d <= 1; ++d) checkOnesSquare((size_t)(sqrK + d));
    for (int d = -1; d <= 1; ++d) checkOnesSquare((size_t)(fft + d));
    checkOnesSquare(1834);   // observed FFT/bare-FFT boundary region
    checkOnesSquare(2301);   // large all-ones square regression size
}

void checkDivmodIdentity(const char *label, const BigInt &a, const BigInt &b) {
    if (b.isZero()) return;
    BigInt q, r;
    bool threw = false;
    std::string err;
    try {
        divmod(a, b, q, r);
    } catch (const std::exception &e) {
        threw = true;
        err = e.what();
    } catch (...) {
        threw = true;
        err = "unknown exception";
    }
    if (!chk(!threw, label, [&]() -> std::string {
            return "a={" + brief(a) + "} b={" + brief(b) + "} threw=" + err;
        })) return;
    chk(add(mul(q, b), r) == a, label, [&]() -> std::string {
        return "identity failed a={" + brief(a) + "} b={" + brief(b) +
               "} q={" + brief(q) + "} r={" + brief(r) + "}";
    });
    chk(!r.isNeg() && cmpAbs(r, b) < 0, label, [&]() -> std::string {
        return "range failed a={" + brief(a) + "} b={" + brief(b) +
               "} r={" + brief(r) + "}";
    });
}

void directedDivmod() {
    // Small known quotient/remainder.
    {
        BigInt a("18446744073709551615"), b(10), q, r;
        divmod(a, b, q, r);
        chkEqStr("directed.divmod.u64max_div10.q", q.toDec(), "1844674407370955161");
        chkEqStr("directed.divmod.u64max_div10.r", r.toDec(), "5");
    }
    // Large divisor (same size, > a/2): q = 1, r = a - b.
    {
        BigInt a = ones(300);
        BigInt b = sub(ones(300), BigInt(12345));
        BigInt q, r;
        divmod(a, b, q, r);
        chk(q.isOne(), "directed.divmod.large_divisor.q");
        chkEqBig("directed.divmod.large_divisor.r", r, BigInt(12345), "a-b");
    }
    // Dividend smaller than divisor.
    {
        BigInt a = ones(300), b = ones(400), q, r;
        divmod(a, b, q, r);
        chk(q.isZero() && r == a, "directed.divmod.smaller_dividend");
    }
    // BZ arena boundary sizes with small multi-limb divisor 2^128+1.
    static const size_t nas[] = {1420, 1424, 1428, 1432, 1440, 1460};
    BigInt bzDiv = add(pow2(128), BigInt(1));
    for (size_t i = 0; i < sizeof(nas) / sizeof(nas[0]); ++i) {
        checkDivmodIdentity("directed.divmod.bz_arena", ones(nas[i]), bzDiv);
    }
    // BZ base threshold as divisor, and large unequal sizes.
    checkDivmodIdentity("directed.divmod.bz_base131", ones(1500), ones((size_t)MYRIAD_BZ_BASE));
    checkDivmodIdentity("directed.divmod.unbalanced", ones(1500), ones(1000));
    checkDivmodIdentity("directed.divmod.three_limb", ones(1024), add(ones(3), BigInt(7)));
}

void directedGcdEgcdModInverse() {
    chk(gcd(BigInt(0), BigInt(0)).isZero(), "directed.gcd.zero_zero");
    chk(gcd(BigInt(12), BigInt(18)) == BigInt(6), "directed.gcd.12_18");
    chk(gcd(BigInt(-12), BigInt(18)) == BigInt(6), "directed.gcd.neg12_18");
    {
        BigInt inv;
        bool ok = modInverse(BigInt(3), BigInt(11), inv);
        chk(ok && modPos(BigInt(3) * inv, BigInt(11)).isOne(),
            "directed.modinv.3_mod11");
        chk(!modInverse(BigInt(2), BigInt(4), inv), "directed.modinv.2_mod4_false");
    }

    // Original 24h fuzz pair (half-GCD boundary, L=2191 limbs, gcd=3).
    {
        BigInt A = ones(2191);
        BigInt B(0xb80bebc29e35de94ULL);
        B.shlBitsInPlace(64 * 2190);
        BigInt t1 = pow2(64 * 1476 + 49);
        BigInt t2 = pow2(64 * 968 + 1); // 2 << (64*968)
        B = add(add(B, t1), t2);
        BigInt g = gcd(A, B);
        chk(g.d.size() == 1 && g.d[0] == 3, "directed.gcd.half_2191_fuzz_pair",
            [&]() -> std::string { return "g={" + brief(g) + "}"; });
    }

    // Near half-GCD switch: gcd(3*(ones(L)), 3*(ones(L)-2)) = 3.
    for (size_t L = 2189; L <= 2193; ++L) {
        BigInt x = ones(L);
        BigInt a = mul(BigInt(3), x);
        BigInt b = mul(BigInt(3), sub(x, BigInt(2)));
        BigInt g = gcd(a, b);
        chk(g.d.size() == 1 && g.d[0] == 3, "directed.gcd.half_switch",
            [&]() -> std::string {
                return "L=" + std::to_string((unsigned long long)L) +
                       " g={" + brief(g) + "}";
            });
    }

    // egcd + modInverse on 2191-limb operands: gcd(ones(2191), ones(2191)-2)=1.
    {
        BigInt a = ones(2191);
        BigInt b = sub(a, BigInt(2));
        BigInt x, y;
        BigInt g = egcd(a, b, x, y);
        BigInt lin = add(mul(a, x), mul(b, y));
        chk(g.isOne() && lin.isOne(), "directed.egcd.2191_bezout",
            [&]() -> std::string {
                return "g={" + brief(g) + "} lin={" + brief(lin) + "}";
            });
        BigInt inv;
        bool ok = modInverse(a, b, inv);
        chk(ok && modPos(mul(a, inv), b).isOne(), "directed.modinv.2191",
            [&]() -> std::string {
                return std::string("ok=") + (ok ? "1" : "0") +
                       " inv={" + brief(inv) + "}";
            });
    }

    // Unbalanced egcd/modInverse (large a, small power-of-two b).
    {
        BigInt a = ones(59);
        BigInt b = pow2(86);
        BigInt x, y;
        BigInt g = egcd(a, b, x, y);
        BigInt lin = add(mul(a, x), mul(b, y));
        chk(g.isOne() && lin.isOne(), "directed.egcd.unbalanced_1163");
        BigInt inv;
        bool ok = modInverse(a, b, inv);
        chk(ok && modPos(mul(a, inv), b).isOne(), "directed.modinv.unbalanced_1163");
    }
}

void directedPowModEven() {
    struct BCase {
        const char *name;
        u64 k;
        u64 odd;
        u64 a;
        u64 e;
        const char *expect;
    };
    static const BCase cases[] = {
        {"directed.powmod.even_v2_64", 64, 3, 123457, 65537, "21423166126836277825"},
        {"directed.powmod.even_v2_65", 65, 3, 123457, 65537, "76763398347964932673"},
        {"directed.powmod.even_v2_66", 66, 5, 123457, 65537, "150550374642803139137"},
        {"directed.powmod.even_v2_70", 70, 3, 123457, 65537, "2733094544962140365377"},
        {"directed.powmod.even_v2_128", 128, 7, 987654321, 30000,
         "1823200181427162595774702250008095340801"},
        {"directed.powmod.even_v2_70_pure2", 70, 1, 123457, 65537,
         "371911303527317758529"}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const BCase &c = cases[i];
        BigInt m = modEven(c.k, c.odd);
        BigInt r = powMod(BigInt(c.a), BigInt(c.e), m);
        chkEqStr(c.name, r.toDec(), c.expect,
                 "m=2^" + std::to_string((unsigned long long)c.k) +
                 "*" + std::to_string((unsigned long long)c.odd));
        chk(cmp(r, m) < 0, "directed.powmod.result_range", [&]() -> std::string {
            return "r={" + brief(r) + "} m={" + brief(m) + "}";
        });
    }
}

void directedPrimesFermat() {
    // F0..F4 are prime; F5..F8 are composite (BUG A regressions).
    for (int n = 0; n <= 4; ++n) {
        BigInt f = fermatNumber(n);
        chk(isProbablePrime(f, 20), "directed.prime.fermat_prime",
            [&]() -> std::string { return "n=" + std::to_string(n) + " F={" + brief(f) + "}"; });
    }
    for (int n = 5; n <= 8; ++n) {
        BigInt f = fermatNumber(n);
        chk(!isProbablePrime(f, 20), "directed.prime.fermat_composite",
            [&]() -> std::string { return "n=" + std::to_string(n) + " F={" + brief(f) + "}"; });
    }
    BigInt f6 = fermatNumber(6);
    BigInt f7 = fermatNumber(7);
    chk(modSmall(f6, 274177u) == 0, "directed.prime.f6_factor_274177");
    chk(modSmall(f7, 59649589127497217ULL) == 0, "directed.prime.f7_factor");

    // nextPrime(2^64-1) must be 2^64+13 = 18446744073709551629.
    BigInt n64m1("18446744073709551615");
    BigInt np = nextPrime(n64m1);
    chkEqStr("directed.nextprimer.u64_boundary", np.toDec(), "18446744073709551629");

    chkEqStr("directed.nextprimer.0", nextPrime(BigInt(0)).toDec(), "2");
    chkEqStr("directed.nextprimer.2", nextPrime(BigInt(2)).toDec(), "3");
    chkEqStr("directed.nextprimer.14", nextPrime(BigInt(14)).toDec(), "17");
    chkEqStr("directed.nextprimer.17", nextPrime(BigInt(17)).toDec(), "19");

    chk(isProbablePrime(BigInt(2), 20) && isProbablePrime(BigInt(3), 20) &&
        isProbablePrime(BigInt(5), 20) && isProbablePrime(BigInt(7), 20),
        "directed.prime.small_primes");
    BigInt m61("2305843009213693951"); // 2^61-1
    chk(isProbablePrime(m61, 20), "directed.prime.mersenne_61");
    chk(!isProbablePrime(BigInt(9), 20) && !isProbablePrime(BigInt(15), 20) &&
        !isProbablePrime(BigInt(25), 20) && !isProbablePrime(BigInt(561), 20) &&
        !isProbablePrime(BigInt(2047), 20), "directed.prime.composites");
}

void directedIsqrt() {
    chk(Isqrt(BigInt(0)).isZero(), "directed.isqrt.0");
    for (u64 n = 1; n <= 200; ++n) {
        BigInt N(n);
        BigInt sq = mul(N, N);
        chk(Isqrt(sq) == N, "directed.isqrt.square", [&]() -> std::string {
            return "n=" + std::to_string((unsigned long long)n);
        });
        chk(Isqrt(sub(sq, BigInt(1))) == sub(N, BigInt(1)),
            "directed.isqrt.square_minus1", [&]() -> std::string {
                return "n=" + std::to_string((unsigned long long)n);
            });
        chk(Isqrt(add(sq, BigInt(1))) == N, "directed.isqrt.square_plus1",
            [&]() -> std::string {
                return "n=" + std::to_string((unsigned long long)n);
            });
    }
    // Larger perfect squares and +/-1 neighbors (600 limbs, FFT-range square).
    BigInt s = ones(600);
    BigInt s2 = mul(s, s);
    BigInt r = Isqrt(s2);
    chkEqBig("directed.isqrt.big_square", r, s, "s=ones(600)");
    chk(floorProp(r, s2), "directed.isqrt.big_square_floor");
    BigInt rlo = Isqrt(sub(s2, BigInt(1)));
    chkEqBig("directed.isqrt.big_square_minus1", rlo, sub(s, BigInt(1)), "s=ones(600)");
    chk(floorProp(rlo, sub(s2, BigInt(1))), "directed.isqrt.big_square_minus1_floor");
    BigInt rhi = Isqrt(add(s2, BigInt(1)));
    chkEqBig("directed.isqrt.big_square_plus1", rhi, s, "s=ones(600)");
    chk(floorProp(rhi, add(s2, BigInt(1))), "directed.isqrt.big_square_plus1_floor");
    // Sparse non-square check.
    BigInt sp = add(add(pow2(5000), pow2(1234)), BigInt(12345));
    BigInt sp2 = mul(sp, sp);
    chk(Isqrt(sp2) == sp && Isqrt(sub(sp2, BigInt(1))) == sub(sp, BigInt(1)) &&
        Isqrt(add(sp2, BigInt(1))) == sp, "directed.isqrt.sparse_5000");
}

void directedRadix() {
    std::vector<BigInt> vals;
    vals.push_back(BigInt(0));
    vals.push_back(BigInt(1));
    vals.push_back(BigInt(-1));
    vals.push_back(BigInt("18446744073709551615"));
    vals.push_back(ones(8));
    vals.push_back(BigInt("-12345678901234567890123456789012345678901234567890"));
    for (int base = 2; base <= 36; ++base) {
        for (size_t i = 0; i < vals.size(); ++i) {
            const BigInt &x = vals[i];
            std::string s = ToBase(x, base);
            bool ok = s.size() >= 1 && s.compare(0, 4, "ERR:") != 0;
            BigInt back;
            if (ok) {
                try { back = FromBase(s, base); }
                catch (...) { ok = false; }
            }
            chk(ok && back == x, "directed.radix.roundtrip",
                [&]() -> std::string {
                    return "base=" + std::to_string(base) + " x={" + brief(x) +
                           "} str='" + briefStr(s) + "' back={" + brief(back) + "}";
                });
        }
    }
    chkEqStr("directed.radix.255_base16", ToBase(BigInt(255), 16), "ff");
    chkEqStr("directed.radix.35_base36", ToBase(BigInt(35), 36), "z");
    chkEqStr("directed.radix.0_base2", ToBase(BigInt(0), 2), "0");
    chk(FromBase("zz", 36) == BigInt(1295), "directed.radix.parse_zz_base36");
}

void directedBigRatBigFloat() {
    // BigRat boundaries.
    chkEqStr("directed.bigrat.norm_2_4", BigRat("2/4").str(), "1/2");
    chkEqStr("directed.bigrat.norm_spaces", BigRat("  +15 / 21 ").str(), "5/7");
    chk((BigRat(1, 3) + BigRat(1, 6)) == BigRat(1, 2), "directed.bigrat.add");
    chkEqStr("directed.bigrat.mul", (BigRat(2, 3) * BigRat(9, 4)).str(), "3/2");
    chk(BigRat(-7, 2).truncToBigInt() == BigInt(-3), "directed.bigrat.trunc");
    chkEqStr("directed.bigrat.to_decimal", BigRat(1, 3).toDecimal(10), "0.3333333333");
    chkEqStr("directed.bigrat.zero_den_sign", BigRat(BigInt(0), BigInt(-5)).str(), "0");
    chk(BigRat(6, 3).isInt(), "directed.bigrat.isint");
    {
        bool threw = false;
        try { BigRat bad(BigInt(1), BigInt(0)); (void)bad; }
        catch (...) { threw = true; }
        chk(threw, "directed.bigrat.zero_denominator_throws");
    }
    {
        BigInt n = ones(80);
        BigInt d = add(n, BigInt(1));
        BigRat r(n, d);
        chk(r.num == n && r.den == d, "directed.bigrat.large_normalized");
        chk((r - r).isZero(), "directed.bigrat.large_sub_self_zero");
        BigRat p = r * BigRat(d, n);
        chk(p.isInt() && p.num.isOne(), "directed.bigrat.large_mul_reciprocal");
    }

    // BigFloat rounding, huge/tiny exponents, cancellation, precision ties.
    chkEqStr("directed.bigfloat.tie_pos", BigFloat("0.125", 2).str(), "0.13");
    chkEqStr("directed.bigfloat.tie_neg", BigFloat("-0.125", 2).str(), "-0.13");
    chkEqStr("directed.bigfloat.p3_99999", BigFloat("99999", 3).str(), "100000");
    chkEqStr("directed.bigfloat.negative_zero", BigFloat("-0.000").str(), "0");
    chkEqStr("directed.bigfloat.div_tie", (BigFloat(1, 2) / BigFloat(8, 2)).str(), "0.13");
    chkEqStr("directed.bigfloat.div_tie_neg", (BigFloat(-1, 2) / BigFloat(8, 2)).str(), "-0.13");
    chkEqStr("directed.bigfloat.huge_exp", BigFloat("1e2000000").str(), "1e+2000000");
    chk(BigFloat("9.999e-2000000").roundToBigInt().isZero(),
        "directed.bigfloat.huge_neg_exp_round_zero");
    chk((BigFloat("1.23456789") + BigFloat("1e-2000000")) == BigFloat("1.23456789"),
        "directed.bigfloat.huge_tiny_add");
    chk((BigFloat("1.23456789") - BigFloat("1e-2000000")) == BigFloat("1.23456789"),
        "directed.bigfloat.huge_tiny_sub");
    chk((BigFloat("0.1") + BigFloat("0.2")) == BigFloat("0.3"),
        "directed.bigfloat.01_plus_02");
    chk(BigFloat("2.5").roundToBigInt() == BigInt(3) &&
        BigFloat("-2.5").roundToBigInt() == BigInt(-3),
        "directed.bigfloat.round_half_away");
    chk(ToBigRat(BigFloat("2.5")) == BigRat(5, 2), "directed.bigfloat.to_bigrat");
    {
        BigFloat f = BigFloat(1) / BigFloat(3);
        std::string s = f.str();
        bool ok = s.size() == 52 && s.substr(0, 2) == "0.";
        for (size_t i = 2; ok && i < s.size(); ++i) if (s[i] != '3') ok = false;
        chk(ok, "directed.bigfloat.one_third_50_digits",
            [&]() -> std::string { return "str='" + briefStr(s) + "'"; });
    }
    chkEqStr("directed.bigfloat.parse_sci", BigFloat("1e-3").str(), "0.001");
    chkEqStr("directed.bigfloat.parse_plus", BigFloat(" +12.5e-1 ").str(), "1.25");
    chk(BigFloat("1.0") == BigFloat("1"), "directed.bigfloat.normalized_eq");
}

void runDirected() {
    directedAddSubCarry();
    if (g_stop) return;
    directedMulThresholds();
    if (g_stop) return;
    directedDivmod();
    if (g_stop) return;
    directedGcdEgcdModInverse();
    if (g_stop) return;
    directedPowModEven();
    if (g_stop) return;
    directedPrimesFermat();
    if (g_stop) return;
    directedIsqrt();
    if (g_stop) return;
    directedRadix();
    if (g_stop) return;
    directedBigRatBigFloat();
}

// ---------------------------------------------------------------------------
// Long-running random invariant / differential loop (no GMP dependency)
// ---------------------------------------------------------------------------

size_t pickLimbs(std::mt19937_64 &rng) {
    static const size_t special[] = {
        1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 33, 47, 48, 49, 55, 56, 57,
        63, 64, 65, 95, 96, 97, 127, 128, 129, 191, 192, 193, 255, 256, 257,
        383, 384, 385, 511, 512, 513, 559, 560, 561, 767, 768, 959, 960, 961,
        1023, 1024, 1025, 1535, 1536, 2047, 2048, 2049, 2190, 2191, 2192,
        2301, 2302
    };
    unsigned r = (unsigned)(rng() % 100);
    if (r < 65) return 1 + (size_t)(rng() % 200);
    if (r < 90) return 201 + (size_t)(rng() % 800);
    if (r < 98) return 1001 + (size_t)(rng() % 1200);
    return special[rng() % (sizeof(special) / sizeof(special[0]))];
}

BigInt rndBigPattern(std::mt19937_64 &rng, size_t limbs, bool allowNeg) {
    if (limbs == 0) limbs = 1;
    BigInt x;
    x.neg = false;
    x.d.assign(limbs, 0);
    unsigned pat = (unsigned)(rng() % 10);
    if (pat == 0) {
        for (size_t i = 0; i < limbs; ++i) x.d[i] = ~0ULL;
    } else if (pat == 1) {
        for (size_t i = 0; i < limbs; ++i) x.d[i] = (i & 1) ? ~0ULL : 0ULL;
    } else if (pat == 2) {
        int bits = 1 + (int)(rng() % 5);
        for (int k = 0; k < bits; ++k) {
            size_t pos = (size_t)(rng() % (limbs * 64));
            x.d[pos >> 6] |= 1ULL << (pos & 63);
        }
    } else if (pat == 3) {
        for (size_t i = 0; i < limbs; ++i) x.d[i] = (rng() % 4 == 0) ? rng() : 0ULL;
    } else if (pat == 4) {
        for (size_t i = 0; i < limbs; ++i) x.d[i] = rng() % 1000000007ULL;
    } else {
        for (size_t i = 0; i < limbs; ++i) x.d[i] = rng();
    }
    if (x.d.back() == 0) x.d.back() = rng() | 1ULL;
    x.norm();
    if (x.isZero()) x = BigInt(1);
    if (allowNeg && (rng() & 1ULL)) x.neg = true;
    return x;
}

BigInt rndExponent(std::mt19937_64 &rng, size_t words) {
    BigInt e(0);
    for (size_t i = 0; i < words; ++i) {
        if (i) e.shlBitsInPlace(64);
        e.addSmallInPlace(rng());
    }
    return e;
}

BigInt refPowMod(BigInt base, const BigInt &exp, const BigInt &m) {
    BigInt acc(1);
    base = modPos(base, m);
    int bits = (int)exp.bitLength();
    for (int k = bits - 1; k >= 0; --k) {
        acc = modPos(mul(acc, acc), m);
        if (exp.getBit((size_t)k)) acc = modPos(mul(acc, base), m);
    }
    return acc;
}

std::string rndDecimalString(std::mt19937_64 &rng) {
    long long ip = (long long)(rng() % 2000001ULL) - 1000000LL;
    std::string s = std::to_string(ip);
    if (rng() & 1ULL) {
        unsigned long long frac = 100000ULL + (rng() % 900000ULL);
        s += ".";
        s += std::to_string(frac);
    }
    if ((rng() % 4) == 0) {
        long long ex = (long long)(rng() % 41ULL) - 20LL;
        s += "e";
        s += std::to_string(ex);
    }
    return s;
}

bool randomIteration(std::mt19937_64 &rng, long long iter) {
    // --- add/sub round trips ---
    size_t na = pickLimbs(rng), nb = pickLimbs(rng);
    BigInt a = rndBigPattern(rng, na, true);
    BigInt b = rndBigPattern(rng, nb, true);
    BigInt s = add(a, b);
    chk(sub(s, b) == a, "rand.add_sub", [&]() -> std::string {
        return "a={" + brief(a) + "} b={" + brief(b) + "}";
    });
    chk(add(b, a) == s, "rand.add_comm", [&]() -> std::string {
        return "a={" + brief(a) + "} b={" + brief(b) + "}";
    });
    chk(add(sub(a, b), b) == a, "rand.sub_add", [&]() -> std::string {
        return "a={" + brief(a) + "} b={" + brief(b) + "}";
    });

    // --- mul / divmod identities ---
    BigInt aa = absVal(a), bb = absVal(b);
    BigInt m = mul(aa, bb);
    BigInt q, r;
    divmod(m, bb, q, r);
    chk(q == aa && r.isZero(), "rand.mul_divmod", [&]() -> std::string {
        return "aa={" + brief(aa) + "} bb={" + brief(bb) + "}";
    });
    BigInt q2, r2;
    divmod(aa, bb, q2, r2);
    chk(add(mul(q2, bb), r2) == aa && !r2.isNeg() && cmpAbs(r2, bb) < 0,
        "rand.divmod_identity", [&]() -> std::string {
            return "aa={" + brief(aa) + "} bb={" + brief(bb) + "}";
        });

    // Occasional commutativity/distributivity with a third operand.
    if ((iter & 3) == 0) {
        size_t nc = pickLimbs(rng);
        if (nc > na + nb + 8) nc = na;
        BigInt c = rndBigPattern(rng, nc, true);
        chk(mul(a, b) == mul(b, a), "rand.mul_comm", [&]() -> std::string {
            return "a={" + brief(a) + "} b={" + brief(b) + "}";
        });
        BigInt lhs = mul(a, add(b, c));
        BigInt rhs = add(mul(a, b), mul(a, c));
        chk(lhs == rhs, "rand.mul_distributive", [&]() -> std::string {
            return "a={" + brief(a) + "} b={" + brief(b) + "} c={" + brief(c) + "}";
        });
    }

    // --- gcd / egcd invariants ---
    BigInt g = gcd(aa, bb);
    chk(g == gcd(bb, aa), "rand.gcd_sym", [&]() -> std::string {
        return "aa={" + brief(aa) + "} bb={" + brief(bb) + "}";
    });
    chk(!g.isZero() && mod(aa, g).isZero() && mod(bb, g).isZero(),
        "rand.gcd_divides", [&]() -> std::string {
            return "aa={" + brief(aa) + "} bb={" + brief(bb) + "} g={" + brief(g) + "}";
        });
    BigInt x, y;
    BigInt ge = egcd(aa, bb, x, y);
    BigInt lin = add(mul(aa, x), mul(bb, y));
    chk(ge == g && lin == ge, "rand.egcd_bezout", [&]() -> std::string {
        return "aa={" + brief(aa) + "} bb={" + brief(bb) + "} x={" + brief(x) +
               "} y={" + brief(y) + "}";
    });

    // --- modInverse: small/mid u64 range every iteration ---
    {
        u64 ma = 2 + (rng() % 1000003ULL);
        u64 mb = 2 + (rng() % 1000003ULL);
        BigInt A(ma), M(mb), inv;
        bool ok = modInverse(A, M, inv);
        bool cop = gcd(A, M).isOne();
        chk(ok == cop, "rand.modinv_existence",
            [&]() -> std::string {
                return "A=" + std::to_string((unsigned long long)ma) +
                       " M=" + std::to_string((unsigned long long)mb) +
                       " ok=" + (ok ? "1" : "0");
            });
        if (ok) {
            chk(modPos(mul(A, inv), M).isOne(), "rand.modinv_identity",
                [&]() -> std::string {
                    return "A=" + std::to_string((unsigned long long)ma) +
                           " M=" + std::to_string((unsigned long long)mb) +
                           " inv={" + brief(inv) + "}";
                });
        }
    }
    if ((iter & 7) == 0) {
        BigInt M = bb;
        if (M.d.size() == 1 && M.d[0] < 2) M = BigInt(17);
        BigInt inv;
        bool ok = modInverse(aa, M, inv);
        bool cop = gcd(aa, M).isOne();
        chk(ok == cop, "rand.modinv_big_existence", [&]() -> std::string {
            return "aa={" + brief(aa) + "} M={" + brief(M) + "}";
        });
        if (ok) {
            chk(modPos(mul(aa, inv), M).isOne(), "rand.modinv_big_identity",
                [&]() -> std::string {
                    return "aa={" + brief(aa) + "} M={" + brief(M) + "} inv={" + brief(inv) + "}";
                });
        }
    }

    // --- powMod invariants (odd/even arbitrary modulus) ---
    {
        size_t ml = 1 + (size_t)(rng() % 80);
        BigInt M = rndBigPattern(rng, ml, false);
        if (M.isOne() || M.isZero()) M = BigInt(17);
        BigInt base = modPos(rndBigPattern(rng, ml > 3 ? ml / 2 + 1 : 1, false), M);
        BigInt e1 = rndExponent(rng, 1 + (size_t)(rng() % 2));
        BigInt e2 = rndExponent(rng, 1 + (size_t)(rng() % 2));
        BigInt r1 = powMod(base, e1, M);
        BigInt r2 = powMod(base, e2, M);
        BigInt r12 = powMod(base, add(e1, e2), M);
        chk(modPos(mul(r1, r2), M) == r12, "rand.powmod_consistency",
            [&]() -> std::string {
                return "base={" + brief(base) + "} e1={" + brief(e1) +
                       "} e2={" + brief(e2) + "} M={" + brief(M) + "}";
            });
        chk(powMod(base, BigInt(0), M) == modPos(BigInt(1), M),
            "rand.powmod_zero_exp", [&]() -> std::string {
                return "base={" + brief(base) + "} M={" + brief(M) + "}";
            });
    }
    if ((iter % 3) == 0) {
        u64 k = 64 + (rng() % 65ULL);
        u64 odd = 3 + 2 * (rng() % 1000ULL);
        BigInt M = modEven(k, odd);
        BigInt base(2 + rng() % 1000000ULL);
        BigInt e(1 + rng() % 20000ULL);
        BigInt got = powMod(base, e, M);
        BigInt ref = refPowMod(base, e, M);
        chk(got == ref, "rand.powmod_even_ref", [&]() -> std::string {
            return "M=2^" + std::to_string((unsigned long long)k) + "*" +
                   std::to_string((unsigned long long)odd) +
                   " base={" + brief(base) + "} e={" + brief(e) +
                   "} got={" + brief(got) + "} ref={" + brief(ref) + "}";
        });
    }

    // --- Isqrt floor properties and exact squares +/-1 ---
    {
        BigInt n = rndBigPattern(rng, 1 + (size_t)(rng() % 100), false);
        BigInt rr = Isqrt(n);
        BigInt rr1 = add(rr, BigInt(1));
        chk(cmp(mul(rr, rr), n) <= 0 && cmp(mul(rr1, rr1), n) > 0,
            "rand.isqrt_floor_prop", [&]() -> std::string {
                return "n={" + brief(n) + "} r={" + brief(rr) + "}";
            });
        BigInt sq = mul(rr, rr);
        chk(Isqrt(sq) == rr, "rand.isqrt_exact_square", [&]() -> std::string {
            return "r={" + brief(rr) + "}";
        });
        if (!rr.isZero()) {
            chk(Isqrt(sub(sq, BigInt(1))) == sub(rr, BigInt(1)),
                "rand.isqrt_square_minus1", [&]() -> std::string {
                    return "r={" + brief(rr) + "}";
                });
        }
        chk(Isqrt(add(sq, BigInt(1))) == rr, "rand.isqrt_square_plus1",
            [&]() -> std::string { return "r={" + brief(rr) + "}"; });
    }

    // --- Radix 2..36 round trip (positive and negative) ---
    {
        int base = 2 + (int)(rng() % 35ULL);
        BigInt rv = (rng() & 1ULL) ? aa : negate(aa);
        std::string rs = ToBase(rv, base);
        bool ok = rs.size() >= 1 && rs.compare(0, 4, "ERR:") != 0;
        if (ok) {
            try { ok = (FromBase(rs, base) == rv); }
            catch (...) { ok = false; }
        }
        chk(ok, "rand.radix_roundtrip", [&]() -> std::string {
            return "base=" + std::to_string(base) + " x={" + brief(rv) +
                   "} s='" + briefStr(rs) + "'";
        });
    }

    // --- Small nextPrime checks ---
    if ((iter & 7) == 0) {
        u64 n = 2 + (rng() % 100000000ULL);
        BigInt p = nextPrime(BigInt(n));
        chk(cmp(p, BigInt(n)) > 0 && isProbablePrime(p, 20),
            "rand.nextprime_small", [&]() -> std::string {
                return "n=" + std::to_string((unsigned long long)n) +
                       " p={" + brief(p) + "}";
            });
    }

    // --- BigRat exact arithmetic invariants ---
    {
        long long n1 = (long long)(rng() % 2001ULL) - 1000LL;
        long long d1 = 1 + (long long)(rng() % 999ULL);
        long long n2 = (long long)(rng() % 2001ULL) - 1000LL;
        long long d2 = 1 + (long long)(rng() % 999ULL);
        BigRat r1 = BigRat(BigInt(n1), BigInt(d1));
        BigRat r2 = BigRat(BigInt(n2), BigInt(d2));
        chk((r1 - r1).isZero(), "rand.bigrat_sub_self", [&]() -> std::string {
            return "r1=" + briefRat(r1);
        });
        chk(((r1 + r2) - r2) == r1, "rand.bigrat_add_sub", [&]() -> std::string {
            return "r1=" + briefRat(r1) + " r2=" + briefRat(r2);
        });
        chk((r1 * r2) == (r2 * r1), "rand.bigrat_mul_comm", [&]() -> std::string {
            return "r1=" + briefRat(r1) + " r2=" + briefRat(r2);
        });
        if (!r2.isZero()) {
            chk(((r1 / r2) * r2) == r1, "rand.bigrat_div_mul", [&]() -> std::string {
                return "r1=" + briefRat(r1) + " r2=" + briefRat(r2);
            });
        }
    }

    // --- BigFloat parse/print round trip and arithmetic boundaries ---
    {
        int prec = 2 + (int)(rng() % 59ULL);
        std::string xs = rndDecimalString(rng);
        BigFloat x(xs, prec);
        BigFloat y(x.str(), prec);
        chk(x == y, "rand.bigfloat_roundtrip", [&]() -> std::string {
            return "s='" + xs + "' str='" + briefStr(x.str()) + "' prec=" +
                   std::to_string(prec);
        });
        chk((x - x).isZero(), "rand.bigfloat_sub_self", [&]() -> std::string {
            return "s='" + xs + "' str='" + briefStr(x.str()) + "' prec=" +
                   std::to_string(prec);
        });
        BigFloat z(0, prec);
        chk((x + z) == x, "rand.bigfloat_add_zero", [&]() -> std::string {
            return "s='" + xs + "' str='" + briefStr(x.str()) + "' prec=" +
                   std::to_string(prec);
        });
    }

    return g_fails == 0;
}

// ---------------------------------------------------------------------------
// CLI / environment / summary
// ---------------------------------------------------------------------------

void printUsage(const char *prog) {
    std::printf(
        "Usage: %s [--hours H] [--minutes M] [--seconds S] [--seed N]\n"
        "          [--progress-sec P] [--max-iters N] [--help]\n"
        "Default duration: 24 hours. Last duration option on the command line wins.\n"
        "Environment: MYRIAD_24H_HOURS/MINUTES/SECONDS, MYRIAD_24H_SEED,\n"
        "             MYRIAD_24H_PROGRESS_SEC, MYRIAD_24H_MAX_ITERS\n"
        "Exit: 0 PASS, 1 FAIL, 2 bad arguments, 130 interrupted.\n",
        prog);
}

bool envDouble(const char *name, double &out) {
    const char *s = std::getenv(name);
    if (!s || !*s) return false;
    char *end = nullptr;
    double v = std::strtod(s, &end);
    if (end == s) return false;
    out = v;
    return true;
}

bool envU64(const char *name, uint64_t &out) {
    const char *s = std::getenv(name);
    if (!s || !*s) return false;
    char *end = nullptr;
    unsigned long long v = std::strtoull(s, &end, 0);
    if (end == s) return false;
    out = (uint64_t)v;
    return true;
}

void printSummary(const char *result, double elapsed, double requested,
                  long long iters, uint64_t seed) {
    std::printf("============================================================\n");
    std::printf("RESULT=%s\n", result);
    std::printf("checks=%lld\n", g_checks);
    std::printf("fail=%lld\n", g_fails);
    std::printf("seed=0x%016llx\n", (unsigned long long)seed);
    std::printf("iterations=%lld\n", iters);
    std::printf("elapsed_s=%.3f\n", elapsed);
    std::printf("requested_s=%.3f\n", requested);
    std::printf("============================================================\n");
    std::fflush(stdout);
}

} // namespace

int main(int argc, char **argv) {
    double duration_s = 24.0 * 3600.0;
    double progress_s = 30.0;
    long long max_iters = 0;
    uint64_t seed = 0x24c0ffee20261228ULL;

    double dv = 0.0;
    if (envDouble("MYRIAD_24H_SECONDS", dv)) duration_s = dv;
    if (envDouble("MYRIAD_24H_MINUTES", dv)) duration_s = dv * 60.0;
    if (envDouble("MYRIAD_24H_HOURS", dv)) duration_s = dv * 3600.0;
    if (envDouble("MYRIAD_24H_PROGRESS_SEC", dv)) progress_s = dv;
    {
        uint64_t uv = 0;
        if (envU64("MYRIAD_24H_SEED", uv)) seed = uv;
        if (envU64("MYRIAD_24H_MAX_ITERS", uv)) max_iters = (long long)uv;
    }

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char *name) -> std::string {
            if (i + 1 >= argc) {
                std::printf("error: missing value for %s\n", name);
                std::fflush(stdout);
                std::exit(2);
            }
            return std::string(argv[++i]);
        };
        if (a == "--help" || a == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (a == "--hours") {
            duration_s = std::atof(need("--hours").c_str()) * 3600.0;
        } else if (a == "--minutes") {
            duration_s = std::atof(need("--minutes").c_str()) * 60.0;
        } else if (a == "--seconds") {
            duration_s = std::atof(need("--seconds").c_str());
        } else if (a == "--seed") {
            seed = std::strtoull(need("--seed").c_str(), nullptr, 0);
        } else if (a == "--progress-sec") {
            progress_s = std::atof(need("--progress-sec").c_str());
        } else if (a == "--max-iters") {
            max_iters = std::atoll(need("--max-iters").c_str());
        } else {
            std::printf("error: unknown argument %s\n", a.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }
    if (!(duration_s >= 0.0)) {
        std::printf("error: duration must be >= 0\n");
        return 2;
    }
    if (!(progress_s > 0.0)) progress_s = 30.0;
    if (max_iters < 0) {
        std::printf("error: --max-iters must be >= 0\n");
        return 2;
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    const double t0 = now_s();
    std::printf("Myriad test_24h START seed=0x%016llx duration_s=%.3f "
                "progress_s=%.3f max_iters=%lld\n",
                (unsigned long long)seed, duration_s, progress_s, max_iters);
    std::fflush(stdout);

    g_iter = 0;
    std::printf("DIRECTED begin\n");
    std::fflush(stdout);
    runDirected();
    double directed_elapsed = now_s() - t0;
    std::printf("DIRECTED done checks=%lld fail=%lld elapsed_s=%.3f\n",
                g_checks, g_fails, directed_elapsed);
    std::fflush(stdout);

    if (g_fails > 0) {
        printSummary("FAIL", now_s() - t0, duration_s, 0, seed);
        return 1;
    }
    if (g_stop) {
        printSummary("INTERRUPTED", now_s() - t0, duration_s, 0, seed);
        return 130;
    }

    std::mt19937_64 rng(seed);
    long long iter = 0;
    double last_progress = t0;
    bool interrupted = false;

    while (true) {
        double el = now_s() - t0;
        if (g_stop) { interrupted = true; break; }
        if (el >= duration_s) break;
        if (max_iters > 0 && iter >= max_iters) break;

        ++iter;
        g_iter = iter;
        try {
            randomIteration(rng, iter);
        } catch (const std::exception &e) {
            ++g_checks;
            failReport("rand.exception", std::string("what=") + e.what());
        } catch (...) {
            ++g_checks;
            failReport("rand.exception", "unknown exception");
        }
        if (g_fails > 0) break;

        el = now_s() - t0;
        if (el - last_progress >= progress_s) {
            last_progress = el;
            std::printf("PROGRESS iter=%lld elapsed_s=%.3f checks=%lld fail=%lld\n",
                        iter, el, g_checks, g_fails);
            std::fflush(stdout);
        }
    }

    double total_elapsed = now_s() - t0;
    const char *result = "PASS";
    int rc = 0;
    if (g_fails > 0) { result = "FAIL"; rc = 1; }
    else if (interrupted || g_stop) { result = "INTERRUPTED"; rc = 130; }

    if (interrupted || g_stop) {
        std::printf("INTERRUPTED at iter=%lld elapsed_s=%.3f checks=%lld fail=%lld\n",
                    iter, total_elapsed, g_checks, g_fails);
        std::fflush(stdout);
    }
    printSummary(result, total_elapsed, duration_s, iter, seed);
    return rc;
}