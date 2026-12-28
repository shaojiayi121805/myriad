// tests/test_24h.cpp -- self-contained 24h soak + directed boundary suite.
//
// This file is ASCII-only and has no GMP / CUDA dependency: it compiles and
// runs with any supported Myriad configuration. By default it runs for 24
// hours: first a fixed set of directed boundary cases, then a long stratified
// random/invariant/differential loop (boundary >=35%, threshold/transition
// >=15%, remaining random; ratios are counted and strict-checked by default).
// At the requested deadline (or on Ctrl+C / SIGTERM, or --max-iters) it
// prints a summary and exits.
//
// Extensions are strictly opt-in and never auto-initialize the GPU:
//   --cuda             run the CUDA path in the main loop when compiled with
//                      -DMYRIAD_ENABLE_CUDA=1 and link myriad_cuda backend;
//                      without that compile flag it prints CUDA_SKIP and
//                      continues. With CUDA compiled but no usable device it
//                      fails (explicit request never silently skips).
//   --parallel         run parallel worker-pool extension in the main loop
//                      (requires a build without -DMYRIAD_DISABLE_PAR=1).
//   --backends LIST    run per-backend SIMD dispatch checks as sequential
//                      child processes: auto,scalar,sse2,avx1,avx2,avx512
//   --ext-backends LIST  run opt-in extension backends in the main loop:
//                      opencl,hip,sycl,metal (require -DMYRIAD_ENABLE_<BE>=1
//                      plus the linked extension module) and isa,jit (require
//                      -DMYRIAD_24H_ENABLE_ISA_JIT=1). An explicit request
//                      without the matching build is a FAIL, never a silent
//                      skip; default CPU run never probes/initializes them.
//   Env equivalents: MYRIAD_24H_CUDA=1, MYRIAD_24H_PARALLEL=1,
//                    MYRIAD_24H_BACKENDS=..., MYRIAD_24H_EXT_BACKENDS=...
//
// Build (C++11, single translation unit; CPU lightweight smoke):
//   g++ -O2 -std=c++11 -I . tests/test_24h.cpp -o test_24h
//   g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_24h.cpp -o test_24h
// Optional CUDA build (manual, only when explicitly requested and machine idle):
//   g++ -O2 -std=c++11 -DMYRIAD_ENABLE_CUDA=1 -I . tests/test_24h.cpp myriad_cuda.obj -o test_24h
//   (or link the CUDA shared library/DLL; see docs/TESTING.md)
//
// Usage:
//   test_24h                          # run 24 hours, CPU-only default
//   test_24h --hours 24
//   test_24h --minutes 10
//   test_24h --seconds 2              # smoke / short run
//   test_24h --seconds 2 --seed 0x1234
//   test_24h --boundary-ratio 0.35 --threshold-ratio 0.15
//   test_24h --cuda --parallel --backends auto,scalar,sse2,avx1,avx2,avx512
//   test_24h --no-strict-ratios       # diagnostic short run only
//   test_24h --help
//
// Environment variables (CLI overrides them):
//   MYRIAD_24H_HOURS, MYRIAD_24H_MINUTES, MYRIAD_24H_SECONDS
//   MYRIAD_24H_SEED, MYRIAD_24H_PROGRESS_SEC, MYRIAD_24H_MAX_ITERS
//   MYRIAD_24H_BOUNDARY_RATIO, MYRIAD_24H_THRESHOLD_RATIO
//   MYRIAD_24H_CUDA, MYRIAD_24H_PARALLEL, MYRIAD_24H_BACKENDS
//
// Exit codes: 0 = PASS, 1 = FAIL, 2 = bad arguments, 130 = interrupted.
//
// NOTE: There is no JIT implementation in this Myriad repository. This test
// does not claim or emulate JIT results; extension entry points are kept
// separate so another repository's JIT can be wired in explicitly.

#include "myriad.h"

#ifndef MYRIAD_24H_ENABLE_ISA_JIT
#define MYRIAD_24H_ENABLE_ISA_JIT 0
#endif
#if MYRIAD_24H_ENABLE_ISA_JIT
#include "../extensions/isa_jit/isa/gj_isa.h"
#endif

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

// Extension / stratified coverage counters (printed in the final summary).
long long g_ext_ops = 0;
long long g_ext_fallbacks = 0;
long long g_cuda_checks = 0;
long long g_cuda_fails = 0;
long long g_cuda_kernel_ops = 0;
long long g_cuda_warp_tail_ops = 0;
long long g_cuda_shared_boundary_ops = 0;
long long g_cuda_capacity_boundaries = 0;
long long g_cuda_batch_boundaries = 0;
long long g_cuda_batch_ops = 0;
long long g_cuda_fastpath_switches = 0;
long long g_cuda_minlimb_boundaries = 0;
long long g_cuda_selector_fallbacks = 0;
long long g_parallel_checks = 0;
long long g_parallel_fails = 0;
long long g_backend_checks = 0;
long long g_backend_fails = 0;
long long g_ext_backend_checks = 0;
long long g_ext_backend_fails = 0;
long long g_ext_backend_ops = 0;
long long g_cat_boundary = 0;
long long g_cat_threshold = 0;
long long g_cat_random = 0;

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

bool chkCuda(bool ok, const char *label) {
    ++g_checks; ++g_cuda_checks;
    if (!ok) { ++g_cuda_fails; failReport(label, ""); }
    return ok;
}
template <class F>
bool chkCuda(bool ok, const char *label, F detail) {
    ++g_checks; ++g_cuda_checks;
    if (!ok) { ++g_cuda_fails; failReport(label, detail()); }
    return ok;
}
bool chkParallel(bool ok, const char *label) {
    ++g_checks; ++g_parallel_checks;
    if (!ok) { ++g_parallel_fails; failReport(label, ""); }
    return ok;
}
template <class F>
bool chkParallel(bool ok, const char *label, F detail) {
    ++g_checks; ++g_parallel_checks;
    if (!ok) { ++g_parallel_fails; failReport(label, detail()); }
    return ok;
}
bool chkBackend(bool ok, const char *label) {
    ++g_checks; ++g_backend_checks;
    if (!ok) { ++g_backend_fails; failReport(label, ""); }
    return ok;
}
template <class F>
bool chkBackend(bool ok, const char *label, F detail) {
    ++g_checks; ++g_backend_checks;
    if (!ok) { ++g_backend_fails; failReport(label, detail()); }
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
// Extension support (strictly opt-in): CUDA, parallel/SIMD, stratified quotas
// ---------------------------------------------------------------------------

bool g_cuda_runtime_active = false;

std::string hexU64(u64 x);

bool chkCudaEqBig(const char *label, const BigInt &got, const BigInt &want,
                  const std::string &ctx) {
    return chkCuda(got == want, label, [&]() -> std::string {
        std::string s = ctx + " got{" + brief(got) + "} want{" + brief(want) + "}";
        s += " got_neg=" + std::to_string(got.isNeg() ? 1 : 0);
        s += " want_neg=" + std::to_string(want.isNeg() ? 1 : 0);
        size_t n = got.d.size() < want.d.size() ? got.d.size() : want.d.size();
        for (size_t i = 0; i < n; ++i) {
            if (got.d[i] != want.d[i]) {
                s += " first_diff_limb=" + std::to_string((unsigned long long)i);
                s += " got_limb=0x" + hexU64(got.d[i]);
                s += " want_limb=0x" + hexU64(want.d[i]);
                break;
            }
        }
        return s;
    });
}

std::string hexU64(u64 x) {
    static const char *dig = "0123456789abcdef";
    char buf[17];
    for (int i = 15; i >= 0; --i) { buf[i] = dig[x & 15ULL]; x >>= 4; }
    buf[16] = 0;
    return std::string(buf);
}

size_t nextPow2Size(size_t x) {
    size_t n = 1;
    while (n < x) n <<= 1;
    return n;
}

size_t cudaTransformLen(size_t na, size_t nb) {
    size_t needw = 2 * (na + nb) - 1;
    size_t n = 1;
    while (n < needw) n <<= 1;
    return n;
}

size_t cudaAtTransformN() {
    size_t m = ::myriad::tuning::cudaMinLimbs();
    if (m < 4) m = 4;
    return nextPow2Size(m);
}

GpuCaps cudaMockCaps(int maxNttLog, int fastPathOk, int usable) {
    GpuCaps c;
    c.vendor = GpuVendor::VendorNvidiaCuda;
    c.name = "mock-NVIDIA";
    c.ccMajor = 12; c.ccMinor = 0;
    c.smCount = 30; c.warpSize = 32; c.integrated = 0;
    c.totalGlobalMemMB = 8123;
    c.sharedMemPerBlock = 16384;
    c.sharedMemPerBlockOptin = 16384;
    c.coopLaunch = fastPathOk;
    c.maxThreadsPerSM = 1536;
    c.maxNttLog = maxNttLog;
    c.fastPathOk = fastPathOk;
    c.usable = usable;
    return c;
}

#if MYRIAD_ENABLE_CUDA
bool rawGpuCompare(const char *label, const BigInt &a, const BigInt &b,
                   bool square, bool direct, bool countWarpTail,
                   const std::string &ctx) {
    int la = (int)a.d.size(), lb = (int)b.d.size();
    if (la <= 0 || lb <= 0) {
        ++g_ext_ops; ++g_ext_fallbacks;
        return chkCuda(false, label);
    }
    std::vector<u64> out((size_t)la + (size_t)lb + 4, 0);
    int outLen = 0;
    int rc = direct
        ? myriad_cuda_mul_direct(a.d.data(), la, b.d.data(), lb, out.data(), &outLen, square ? 1 : 0)
        : myriad_cuda_mul(a.d.data(), la, b.d.data(), lb, out.data(), &outLen, square ? 1 : 0);
    ++g_ext_ops;
    if (rc != 0 || outLen < 0 || outLen > la + lb) {
        ++g_ext_fallbacks;
        return chkCuda(false, label, [&]() -> std::string {
            return ctx + " rc=" + std::to_string(rc) +
                   " outLen=" + std::to_string(outLen) +
                   " la=" + std::to_string(la) + " lb=" + std::to_string(lb) +
                   " scope=" + (direct ? "direct" : "auto");
        });
    }
    BigInt got;
    got.d.assign(out.begin(), out.begin() + outLen);
    got.norm();
    got.neg = (a.neg != b.neg) && !got.isZero();
    BigInt want = square ? mul(a, a) : mul(a, b);
    bool ok = (got == want);
    if (ok) {
        ++g_cuda_kernel_ops;
        if (countWarpTail) ++g_cuda_warp_tail_ops;
    }
    return chkCudaEqBig(label, got, want, ctx);
}

bool rawGpuBatchCheck(const char *label, const BigInt &a, const BigInt &b,
                      int jobs, const std::string &ctx) {
    int la = (int)a.d.size(), lb = (int)b.d.size();
    int lda = la, ldb = lb;
    std::vector<u64> A((size_t)lda * jobs), B((size_t)ldb * jobs);
    for (int j = 0; j < jobs; ++j) {
        std::memcpy(&A[(size_t)j * lda], a.d.data(), (size_t)la * sizeof(u64));
        std::memcpy(&B[(size_t)j * ldb], b.d.data(), (size_t)lb * sizeof(u64));
    }
    std::vector<int> las(jobs, la), lbs(jobs, lb), olens(jobs, 0);
    int ldo = la + lb + 4;
    std::vector<u64> out((size_t)ldo * jobs, 0);
    int n = (int)cudaTransformLen((size_t)la, (size_t)lb);
    int rc = myriad_cuda_batch_mul(A.data(), las.data(), B.data(), lbs.data(),
                                   jobs, lda, ldb, n, 0, out.data(), ldo, olens.data());
    ++g_ext_ops;
    ++g_cuda_batch_ops;
    if (rc != 0) {
        ++g_ext_fallbacks;
        return chkCuda(false, label, [&]() -> std::string {
            return ctx + " rc=" + std::to_string(rc) + " jobs=" + std::to_string(jobs) +
                   " la=" + std::to_string(la) + " lb=" + std::to_string(lb);
        });
    }
    BigInt want = mul(a, b);
    bool ok = true;
    std::string why;
    for (int j = 0; j < jobs; ++j) {
        if (olens[j] < 0 || olens[j] > la + lb) {
            ok = false; why = "job=" + std::to_string(j) + " bad_outLen=" + std::to_string(olens[j]);
            break;
        }
        BigInt got;
        got.d.assign(out.begin() + (size_t)j * ldo,
                     out.begin() + (size_t)j * ldo + olens[j]);
        got.norm();
        got.neg = (a.neg != b.neg) && !got.isZero();
        if (!(got == want)) {
            ok = false;
            why = "job=" + std::to_string(j) + " got{" + brief(got) + "} want{" + brief(want) + "}";
            break;
        }
    }
    if (ok) {
        ++g_cuda_kernel_ops;
        g_cuda_kernel_ops += jobs - 1;
    }
    return chkCuda(ok, label, [&]() -> std::string { return ctx + " " + why; });
}

void runCudaSelectorChecks() {
    // Pure selector checks work even without touching device memory.
    GpuCaps okCap = cudaMockCaps(21, 1, 1);
    GpuCaps noneCap;
    GpuCaps amdCap = okCap;
    amdCap.vendor = GpuVendor::VendorAmdRocm;
    GpuCaps noFast = cudaMockCaps(21, 0, 1);
    GpuCaps unusable = cudaMockCaps(21, 1, 0);
    const size_t maxN = (size_t)1 << 21;
    const size_t minN = ::myriad::tuning::cudaMinLimbs();
    const size_t atN = cudaAtTransformN();
    const size_t atL = atN >= 4 ? atN / 4 : 1;
    const size_t belowN = atN >= 8 ? atN / 2 : 0;
    const size_t belowL = belowN >= 4 ? belowN / 4 : 0;

    struct PCase { const char *tag; GpuCaps c; size_t na, nb; bool useGpu; const char *reasonPart; };
    PCase cases[] = {
        {"cuda.selector.unavailable_zero", noneCap, atL, atL, false, "unavailable"},
        {"cuda.selector.unavailable_flag", unusable, atL, atL, false, "unavailable"},
        {"cuda.selector.vendor_amd", amdCap, atL, atL, false, "not implemented"},
        {"cuda.selector.fastpath_insufficient", noFast, atL, atL, false, "insufficient"},
        {"cuda.selector.maxntt_minus1_ok", cudaMockCaps(21, 1, 1),
         (maxN / 2 >= 4 ? maxN / 8 : 1), (maxN / 2 >= 4 ? maxN / 8 : 1), true, "ok"},
        {"cuda.selector.ntt_at_limit_ok", cudaMockCaps(21, 1, 1), maxN / 4, maxN / 4, true, "ok"},
        {"cuda.selector.ntt_over_limit_fallback", cudaMockCaps(21, 1, 1),
         maxN / 2, maxN / 2, false, "capacity"}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const PCase &pc = cases[i];
        GpuPlan plan = Gpu::SelectPlan(pc.c, pc.na, pc.nb);
        bool ok = (plan.useGpu == pc.useGpu) &&
                  (std::strstr(plan.reason, pc.reasonPart) != nullptr);
        ++g_ext_ops;
        if (!pc.useGpu) { ++g_ext_fallbacks; ++g_cuda_selector_fallbacks; }
        if (std::strstr(pc.reasonPart, "capacity") != nullptr) ++g_cuda_capacity_boundaries;
        if (std::strstr(pc.reasonPart, "insufficient") != nullptr) ++g_cuda_shared_boundary_ops;
        if (std::strstr(pc.tag, "ntt_") != nullptr || std::strstr(pc.tag, "maxntt_") != nullptr)
            ++g_cuda_capacity_boundaries;
        chkCuda(ok, pc.tag, [&]() -> std::string {
            return std::string("na=") + std::to_string((unsigned long long)pc.na) +
                   " nb=" + std::to_string((unsigned long long)pc.nb) +
                   " useGpu=" + std::to_string(plan.useGpu ? 1 : 0) +
                   " reason='" + plan.reason + "' want=" + pc.reasonPart;
        });
    }
    // Threshold boundary via selector (below/at min limbs).
    if (belowL > 0) {
        GpuPlan p = Gpu::SelectPlan(okCap, belowL, belowL);
        ++g_cuda_minlimb_boundaries;
        ++g_ext_ops;
        ++g_ext_fallbacks;
        ++g_cuda_selector_fallbacks;
        chkCuda(!p.useGpu && std::strstr(p.reason, "threshold") != nullptr,
                "cuda.selector.minlimbs_below", [&]() -> std::string {
                    return "belowL=" + std::to_string((unsigned long long)belowL) +
                           " n=" + std::to_string((unsigned long long)cudaTransformLen(belowL, belowL)) +
                           " reason='" + p.reason + "'";
                });
    }
    {
        GpuPlan p = Gpu::SelectPlan(okCap, atL, atL);
        ++g_cuda_minlimb_boundaries;
        ++g_ext_ops;
        chkCuda(p.useGpu, "cuda.selector.minlimbs_at", [&]() -> std::string {
            return "atL=" + std::to_string((unsigned long long)atL) +
                   " n=" + std::to_string((unsigned long long)cudaTransformLen(atL, atL)) +
                   " reason='" + p.reason + "'";
        });
    }
    // Shared-memory boundary: exact minimum 16384 vs below minimum.
    GpuCaps shExact = cudaMockCaps(21, 1, 1);
    shExact.sharedMemPerBlock = 16384;
    GpuCaps shBelow = cudaMockCaps(21, 0, 1);
    shBelow.sharedMemPerBlock = 16383;
    {
        GpuPlan p1 = Gpu::SelectPlan(shExact, atL, atL);
        GpuPlan p2 = Gpu::SelectPlan(shBelow, atL, atL);
        ++g_cuda_shared_boundary_ops;
        ++g_ext_ops; ++g_ext_fallbacks;
        ++g_cuda_selector_fallbacks;
        chkCuda(p1.useGpu && !p2.useGpu, "cuda.selector.sharedmem_boundary", [&]() -> std::string {
            return std::string("shExact_useGpu=") + std::to_string(p1.useGpu ? 1 : 0) +
                   " shBelow_useGpu=" + std::to_string(p2.useGpu ? 1 : 0) +
                   " shBelow_reason='" + p2.reason + "'";
        });
    }
    (void)minN;
}

void runCudaExtension(bool opt_in) {
    if (!opt_in) return;
    std::printf("CUDA_BEGIN opt_in=1 compiled=MYRIAD_ENABLE_CUDA=1\n");
    std::fflush(stdout);
    Gpu::Disable(); // explicit extension starts from CPU state; device will be probed by Available()
    bool avail = Gpu::Available();
    if (!avail) {
        std::printf("CUDA_UNAVAILABLE=probe_returned_unusable_device\n");
        chkCuda(false, "cuda.device_available", []() -> std::string {
            return "explicit --cuda requested but no usable CUDA device/kernel path";
        });
        return;
    }
    runCudaSelectorChecks();

    char name[160] = {0};
    int sm = 0, ccM = 0, ccM2 = 0, thr = 0;
    long long memMB = 0;
    int irc = myriad_cuda_info(name, 160, &sm, &memMB, &ccM, &ccM2, &thr);
    chkCuda(irc == 0 && name[0] != 0 && sm > 0, "cuda.info", [&]() -> std::string {
        return std::string("rc=") + std::to_string(irc) + " name='" + name +
               "' sm=" + std::to_string(sm) + " memMB=" + std::to_string(memMB) +
               " cc=" + std::to_string(ccM) + "." + std::to_string(ccM2);
    });
    std::string info = Gpu::Info();
    chkCuda(info != "GPU: none" && !info.empty(), "cuda.info_string",
            [&]() -> std::string { return "info='" + info + "'"; });
    std::printf("CUDA_INFO=%s\n", info.c_str());

    std::vector<GpuCaps> backs = Gpu::Backends();
    bool gotUsable = false;
    for (size_t i = 0; i < backs.size(); ++i) if (backs[i].usable) gotUsable = true;
    chkCuda(gotUsable && Gpu::Probe(), "cuda.backends_probe",
            [&]() -> std::string { return "count=" + std::to_string(backs.size()); });
    GpuCaps act = Gpu::ActiveCaps();
    chkCuda(act.usable && act.vendor == GpuVendor::VendorNvidiaCuda &&
            act.maxNttLog >= 2 && act.sharedMemPerBlock > 0,
            "cuda.active_caps", [&]() -> std::string {
                return "usable=" + std::to_string(act.usable) +
                       " vendor=" + std::to_string(act.vendor) +
                       " maxNttLog=" + std::to_string(act.maxNttLog) +
                       " shMem=" + std::to_string((unsigned long long)act.sharedMemPerBlock) +
                       " fastPathOk=" + std::to_string(act.fastPathOk);
            });
    ++g_cuda_shared_boundary_ops;
    chkCuda((act.sharedMemPerBlock >= 16384) || !act.fastPathOk,
            "cuda.sharedmem_device_boundary", [&]() -> std::string {
                return "shMem=" + std::to_string((unsigned long long)act.sharedMemPerBlock) +
                       " fastPathOk=" + std::to_string(act.fastPathOk);
            });

    const size_t atN = cudaAtTransformN();
    const size_t atL = atN >= 4 ? atN / 4 : 1;

    // 1) Small raw direct calls: NTT lengths 4..4096 with partial warp / tail threads.
    static const size_t smallNs[] = {4, 8, 16, 32, 64, 256, 512, 1024, 2048, 4096};
    for (size_t i = 0; i < sizeof(smallNs) / sizeof(smallNs[0]); ++i) {
        size_t n = smallNs[i];
        size_t lb = n / 2 > 0 ? n / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        rawGpuCompare("cuda.warp_tail_small_direct", a, b, false, true, true,
                      "n=" + std::to_string((unsigned long long)n) +
                      " la=1 lb=" + std::to_string((unsigned long long)lb));
    }

    // 2) Threshold boundary: at min limbs (GPU accepted), below (CPU fallback).
    {
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        ++g_cuda_minlimb_boundaries;
        if (!okG) ++g_ext_fallbacks;
        bool eq = okG && (out == ref);
        if (okG && eq) { ++g_cuda_kernel_ops; ++g_cuda_shared_boundary_ops; }
        chkCuda(okG && eq, "cuda.minlimbs_at_gpu", [&]() -> std::string {
            return "n=" + std::to_string((unsigned long long)cudaTransformLen(1, lb)) +
                   " okGpu=" + std::to_string(okG ? 1 : 0) + " ref{" + brief(ref) + "}";
        });
        if (atN >= 8) {
            size_t lb2 = atN / 2 / 2 - 1;
            if (lb2 < 1) lb2 = 1;
            BigInt a2 = ones(1), b2 = ones(lb2);
            BigInt ref2 = mul(a2, b2);
            BigInt out2;
            bool okB = Gpu::Mul(a2, b2, out2);
            ++g_ext_ops;
            ++g_cuda_minlimb_boundaries;
            if (!okB) ++g_ext_fallbacks;
            BigInt fb = Gpu::Mul(a2, b2);
            chkCuda(!okB && fb == ref2, "cuda.minlimbs_below_fallback", [&]() -> std::string {
                return "n=" + std::to_string((unsigned long long)cudaTransformLen(1, lb2)) +
                       " explicit_gpu_ok=" + std::to_string(okB ? 1 : 0) +
                       " fallback_equal=" + std::to_string(fb == ref2 ? 1 : 0);
            });
        }
    }

    // 3) Odd block / non-warp-aligned CRT summary tail: asymmetric sum, odd nb.
    {
        size_t sum = atN / 2 > 129 ? atN / 2 - 129 : 2;
        size_t la = sum / 2 + 1;
        size_t lb = sum > la ? sum - la : 1;
        BigInt a = ones(la), b = ones(lb);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        if (!okG) ++g_ext_fallbacks;
        bool eq = okG && (out == ref);
        if (okG && eq) { ++g_cuda_kernel_ops; ++g_cuda_warp_tail_ops; }
        chkCuda(okG && eq, "cuda.warp_tail_odd_blocks_gpu", [&]() -> std::string {
            return "la=" + std::to_string((unsigned long long)la) +
                   " lb=" + std::to_string((unsigned long long)lb) +
                   " n=" + std::to_string((unsigned long long)cudaTransformLen(la, lb)) +
                   " okGpu=" + std::to_string(okG ? 1 : 0);
        });
    }

    // 4) Asymmetric all-ones multiply and same-object square at GPU threshold.
    {
        BigInt a = ones(atL), b = ones(atL > 3 ? atL - 3 : 1);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        if (!okG) ++g_ext_fallbacks;
        bool eq = okG && (out == ref);
        if (okG && eq) ++g_cuda_kernel_ops;
        chkCuda(okG && eq, "cuda.asym_allones_gpu", [&]() -> std::string {
            return "na=" + std::to_string((unsigned long long)a.d.size()) +
                   " nb=" + std::to_string((unsigned long long)b.d.size()) +
                   " okGpu=" + std::to_string(okG ? 1 : 0);
        });
        BigInt sq = ones(atL);
        BigInt refSq = mul(sq, sq);
        BigInt outSq;
        bool okS = Gpu::Mul(sq, sq, outSq);
        ++g_ext_ops;
        if (!okS) ++g_ext_fallbacks;
        bool eqS = okS && (outSq == refSq);
        if (okS && eqS) ++g_cuda_kernel_ops;
        chkCuda(okS && eqS, "cuda.square_allones_gpu", [&]() -> std::string {
            return "limbs=" + std::to_string((unsigned long long)sq.d.size()) +
                   " okGpu=" + std::to_string(okS ? 1 : 0);
        });
    }

    // 5) NTT capacity boundary: active selector maxNttLog +/-1 and actual guard rejection.
    {
        int maxLog = act.maxNttLog > 0 ? act.maxNttLog : 21;
        size_t maxN = (size_t)1 << maxLog;
        BigInt dummy(1);
        std::vector<u64> out(8, 0);
        int outLen = 0;
        size_t overL = (maxLog >= 2) ? ((size_t)1 << (maxLog - 1)) : 1;
        int rc = myriad_cuda_mul_direct(dummy.d.data(), (int)overL,
                                        dummy.d.data(), (int)overL,
                                        out.data(), &outLen, 0);
        ++g_ext_ops;
        ++g_cuda_capacity_boundaries;
        ++g_ext_fallbacks;
        chkCuda(rc == -20, "cuda.capacity_actual_over_maxnttlog_guard", [&]() -> std::string {
            return "maxNttLog=" + std::to_string(maxLog) +
                   " overL=" + std::to_string((unsigned long long)overL) +
                   " rc=" + std::to_string(rc) + " want=-20";
        });
        size_t atMaxL = maxN / 4;
        GpuPlan pAt = Gpu::SelectPlan(act, atMaxL, atMaxL);
        GpuPlan pOver = Gpu::SelectPlan(act, maxN / 2, maxN / 2);
        bool atOk = act.fastPathOk
            ? pAt.useGpu
            : (!pAt.useGpu && std::strstr(pAt.reason, "insufficient") != nullptr);
        ++g_cuda_capacity_boundaries;
        ++g_ext_ops; ++g_ext_fallbacks;
        ++g_cuda_selector_fallbacks;
        chkCuda(atOk && !pOver.useGpu &&
                std::strstr(pOver.reason, "capacity") != nullptr,
                "cuda.capacity_active_maxnttlog_boundary", [&]() -> std::string {
                    return "maxLog=" + std::to_string(maxLog) +
                           " atUse=" + std::to_string(pAt.useGpu ? 1 : 0) +
                           " fastPathOk=" + std::to_string(act.fastPathOk ? 1 : 0) +
                           " overUse=" + std::to_string(pOver.useGpu ? 1 : 0) +
                           " overReason='" + pOver.reason + "'";
                });
    }

    // 6) Batch path boundaries: jobs around batch max, chunking, empty/direct zero-job guards.
    {
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        BigInt want = onesProductExpected(1, lb);
        int bm = (int)::myriad::tuning::cudaBatchMax();
        if (bm < 1) bm = 1;
        if (bm > 64) bm = 64;
        int jobCounts[3];
        int nj = 0;
        if (bm > 1) jobCounts[nj++] = bm - 1;
        jobCounts[nj++] = bm;
        jobCounts[nj++] = bm + 1;
        for (int ci = 0; ci < nj; ++ci) {
            int jobs = jobCounts[ci];
            std::vector<BigInt> A((size_t)jobs, a), B((size_t)jobs, b), out;
            int got = Gpu::MulBatch(A, B, out, 0);
            ++g_ext_ops; g_ext_ops += jobs - 1;
            ++g_cuda_batch_ops;
            ++g_cuda_batch_boundaries;
            bool ok = (got == jobs && (int)out.size() == jobs);
            if (!ok) ++g_ext_fallbacks;
            for (int j = 0; ok && j < jobs; ++j) {
                if (!(out[(size_t)j] == want)) {
                    ok = false;
                    ++g_ext_fallbacks;
                    chkCuda(false, "cuda.batch_mismatch", [&]() -> std::string {
                        return "jobs=" + std::to_string(jobs) + " idx=" + std::to_string(j) +
                               " got{" + brief(out[(size_t)j]) + "} want{" + brief(want) + "}";
                    });
                }
            }
            if (ok) g_cuda_kernel_ops += jobs;
            chkCuda(ok, "cuda.batch_jobs_boundary", [&]() -> std::string {
                return "jobs=" + std::to_string(jobs) + " bm=" + std::to_string(bm) +
                       " gotCount=" + std::to_string(got);
            });
        }
        // maxJobs=1 forces chunked batch execution.
        {
            std::vector<BigInt> A(3, a), B(3, b), out;
            int got = Gpu::MulBatch(A, B, out, 1);
            ++g_ext_ops; g_ext_ops += 2;
            ++g_cuda_batch_ops;
            ++g_cuda_batch_boundaries;
            bool ok = (got == 3 && (int)out.size() == 3);
            for (int j = 0; ok && j < 3; ++j) if (!(out[(size_t)j] == want)) ok = false;
            if (ok) g_cuda_kernel_ops += 3; else ++g_ext_fallbacks;
            chkCuda(ok, "cuda.batch_maxjobs_chunk1", [&]() -> std::string {
                return "jobs=3 maxJobs=1 gotCount=" + std::to_string(got);
            });
        }
        // Empty batch sentinel and direct batch zero-job guard.
        {
            std::vector<BigInt> eA, eB, out;
            int got = Gpu::MulBatch(eA, eB, out, 0);
            u64 dummyA = 0, dummyB = 0, dummyOut = 0;
            int dummyLens = 0;
            int rc0 = myriad_cuda_batch_mul(&dummyA, &dummyLens, &dummyB, &dummyLens,
                                            0, 1, 1, 4, 0, &dummyOut, 1, &dummyLens);
            ++g_ext_ops; ++g_cuda_batch_ops; ++g_cuda_batch_boundaries;
            ++g_ext_fallbacks;
            chkCuda(got == -1 && rc0 == -2, "cuda.batch_empty_zero_jobs", [&]() -> std::string {
                return "emptyRet=" + std::to_string(got) + " directJobs0=" + std::to_string(rc0);
            });
        }
    }

    // 7) Fastpath <-> fallback / enable x disable repeated switching and release-recreate.
    {
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        Gpu::Disable();
        BigInt ref = mul(a, b);
        for (int cycle = 0; cycle < 3; ++cycle) {
            Gpu::Enable();
            bool en = Gpu::Enabled();
            Gpu::ResetState();
            BigInt r1 = mul(a, b); // auto path while enabled
            bool eq1 = (r1 == ref);
            BigInt out;
            bool okG = Gpu::Mul(a, b, out);
            ++g_ext_ops; ++g_ext_fallbacks;
            if (okG) { --g_ext_fallbacks; ++g_cuda_kernel_ops; }
            bool eq2 = okG && (out == ref);
            Gpu::Disable();
            bool dis = !Gpu::Enabled();
            BigInt r2 = mul(a, b); // CPU path
            bool eq3 = (r2 == ref);
            ++g_cuda_fastpath_switches;
            chkCuda(en && dis && eq1 && eq2 && eq3, "cuda.fastpath_switch_cycle",
                    [&]() -> std::string {
                        return "cycle=" + std::to_string(cycle) +
                               " enabled=" + std::to_string(en ? 1 : 0) +
                               " disabled=" + std::to_string(dis ? 1 : 0) +
                               " autoEq=" + std::to_string(eq1 ? 1 : 0) +
                               " gpuEq=" + std::to_string(eq2 ? 1 : 0) +
                               " cpuEq=" + std::to_string(eq3 ? 1 : 0) +
                               " gpuOk=" + std::to_string(okG ? 1 : 0);
                    });
            // Release and rebuild context once per cycle.
            Gpu::Disable();
            Gpu::Release();
            Gpu::ResetState();
            BigInt out2;
            bool okR = Gpu::Mul(a, b, out2);
            ++g_ext_ops;
            if (!okR) ++g_ext_fallbacks;
            else ++g_cuda_kernel_ops;
            chkCuda(okR && out2 == ref, "cuda.release_recreate", [&]() -> std::string {
                return "cycle=" + std::to_string(cycle) +
                       " okGpu=" + std::to_string(okR ? 1 : 0);
            });
            ++g_cuda_fastpath_switches;
        }
        Gpu::Disable();
        Gpu::Release();
    }

    // 8) Raw batch direct path at threshold (GPU kernel batch).
    {
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        rawGpuBatchCheck("cuda.batch_direct_gpu", a, b, 3, "jobs=3 la=1 lb=...");
    }
    g_cuda_runtime_active = true;
    std::printf("CUDA_RESULT=PASS checks=%lld fail=%lld kernel_ops=%lld\n",
                g_cuda_checks, g_cuda_fails, g_cuda_kernel_ops);
    std::fflush(stdout);
}
#else
void runCudaExtension(bool opt_in) {
    (void)opt_in; // skip notice is printed once by announceExtensions()
}
#endif

// ---------------------------------------------------------------------------
// Parallel / SIMD backend extension (strictly opt-in)
// ---------------------------------------------------------------------------
bool g_parallel_runtime_active = false;

u64 refAddLimb(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 c = 0;
    for (size_t i = 0; i < n; ++i) {
        u64 x = a[i] + c, c1 = (x < a[i]) ? 1ULL : 0ULL;
        u64 y = x + b[i], c2 = (y < x) ? 1ULL : 0ULL;
        r[i] = y; c = c1 | c2;
    }
    return c;
}
u64 refSubLimb(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 br = 0;
    for (size_t i = 0; i < n; ++i) {
        u64 x = a[i] - b[i], b1 = (a[i] < b[i]) ? 1ULL : 0ULL;
        u64 y = x - br, b2 = (x < br) ? 1ULL : 0ULL;
        r[i] = y; br = b1 | b2;
    }
    return br;
}
void refXorLimb(u64 *r, const u64 *a, const u64 *b, size_t n) {
    for (size_t i = 0; i < n; ++i) r[i] = a[i] ^ b[i];
}
void refShlLimb(u64 *r, const u64 *a, size_t n, int bs) {
    for (size_t i = 0; i <= n; ++i) r[i] = 0;
    if (bs <= 0) { for (size_t i = 0; i < n; ++i) r[i] = a[i]; return; }
    u64 carry = 0;
    for (size_t i = 0; i < n; ++i) { r[i] = (a[i] << bs) | carry; carry = a[i] >> (64 - bs); }
    r[n] = carry;
}
void refShrLimb(u64 *r, const u64 *a, size_t n, int bs) {
    for (size_t i = 0; i < n; ++i) r[i] = 0;
    if (bs <= 0) { for (size_t i = 0; i < n; ++i) r[i] = a[i]; return; }
    for (size_t i = 0; i < n; ++i) {
        u64 lo = a[i] >> bs;
        u64 hi = (i + 1 < n) ? (a[i + 1] << (64 - bs)) : 0;
        r[i] = lo | hi;
    }
}

std::string backendFromMask(unsigned m) {
    if ((m & (gjcpu::CAP_AVX512F | gjcpu::CAP_AVX2 | gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) ==
        (gjcpu::CAP_AVX512F | gjcpu::CAP_AVX2 | gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) return "avx512";
    if ((m & (gjcpu::CAP_AVX1 | gjcpu::CAP_AVX2)) == (gjcpu::CAP_AVX1 | gjcpu::CAP_AVX2)) return "avx2";
    if ((m & gjcpu::CAP_AVX1) && (m & gjcpu::CAP_SSE2)) return "avx1";
    if (m & gjcpu::CAP_SSE2) return "sse2";
    if (m & gjcpu::CAP_NEON) return "neon";
    return "scalar";
}

std::string expectedBackendForRequest(const std::string &req, unsigned raw) {
    if (req == "auto") return backendFromMask(raw);
    if (req == "scalar") return "scalar";
    if (req == "sse2") return (raw & gjcpu::CAP_SSE2) ? "sse2" : "scalar";
    if (req == "avx1") {
        if ((raw & (gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) == (gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) return "avx1";
        return (raw & gjcpu::CAP_SSE2) ? "sse2" : "scalar";
    }
    if (req == "avx2") {
        if ((raw & (gjcpu::CAP_SSE2 | gjcpu::CAP_AVX1 | gjcpu::CAP_AVX2)) ==
            (gjcpu::CAP_SSE2 | gjcpu::CAP_AVX1 | gjcpu::CAP_AVX2)) return "avx2";
        if ((raw & (gjcpu::CAP_SSE2 | gjcpu::CAP_AVX1)) == (gjcpu::CAP_SSE2 | gjcpu::CAP_AVX1)) return "avx1";
        return (raw & gjcpu::CAP_SSE2) ? "sse2" : "scalar";
    }
    if (req == "avx512") {
        if ((raw & (gjcpu::CAP_AVX512F | gjcpu::CAP_AVX2 | gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) ==
            (gjcpu::CAP_AVX512F | gjcpu::CAP_AVX2 | gjcpu::CAP_AVX1 | gjcpu::CAP_SSE2)) return "avx512";
        return backendFromMask(raw & ~((unsigned)gjcpu::CAP_AVX512F));
    }
    if (req == "neon") return (raw & gjcpu::CAP_NEON) ? "neon" : "scalar";
    return backendFromMask(raw);
}

bool isKnownBackendName(const std::string &s) {
    return s == "auto" || s == "scalar" || s == "sse2" || s == "avx1" ||
           s == "avx2" || s == "avx512" || s == "neon";
}

std::vector<std::string> splitCsv(const std::string &s) {
    std::vector<std::string> out;
    size_t p = 0;
    while (p <= s.size()) {
        size_t q = s.find(',', p);
        if (q == std::string::npos) q = s.size();
        std::string t = s.substr(p, q - p);
        while (!t.empty() && (t[0] == ' ' || t[0] == '\t')) t.erase(t.begin());
        while (!t.empty() && (t[t.size() - 1] == ' ' || t[t.size() - 1] == '\t')) t.erase(t.size() - 1);
        if (!t.empty()) out.push_back(t);
        if (q == s.size()) break;
        p = q + 1;
    }
    return out;
}

bool setEnvVar(const char *k, const char *v) {
#if defined(_WIN32)
    std::string kv = std::string(k) + "=" + (v ? v : "");
    return _putenv(kv.c_str()) == 0;
#else
    return setenv(k, v ? v : "", 1) == 0;
#endif
}

int runBackendSingle(const std::string &req) {
    // Child process: environment is fresh, set here before any gjcpu/tuning call.
    setEnvVar("MYRIAD_FORCE_BACKEND", req.c_str());
    unsigned raw = gjcpu::detectMask();
    const char *actual = gjcpu::backendName();
    std::string expected = expectedBackendForRequest(req, raw);
    std::printf("BACKEND_BEGIN requested=%s actual=%s expected=%s env_req=%s arch=%s caps=0x%x "
                "sse2=%d avx1=%d avx2=%d avx512=%d neon=%d\n",
                req.c_str(), actual, expected.c_str(), gjcpu::requestedBackend(),
                myriad::tuning::cpuArch(), gjcpu::caps(),
                (int)gjcpu::hasSse2(), (int)gjcpu::hasAvx1(), (int)gjcpu::hasAvx2(),
                (int)gjcpu::hasAvx512(), (int)gjcpu::hasNeon());
    std::fflush(stdout);
    chkBackend(std::string(actual) == expected, "backend.selection",
               [&]() -> std::string {
                   return "requested=" + req + " actual=" + std::string(actual) +
                          " expected=" + expected + " raw=0x" + hexU64((u64)raw);
               });

const size_t sizes[] = {1, 65, 257, 1100};
    const size_t maxn = 2048;
    std::vector<u64> a(maxn), b(maxn), outFast(maxn + 2), outRef(maxn + 2);
    u64 st = 0x9e3779b97f4a7c15ULL ^ (u64)raw;
    for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); ++si) {
        size_t n = sizes[si];
        for (int pat = 0; pat < 3; ++pat) {
            for (size_t i = 0; i < n; ++i) {
                st ^= st << 7; st ^= st >> 9;
                u64 rv = st * 0x2545F4914F6CDD1DULL;
                if (pat == 0) { a[i] = rv; b[i] = rv ^ 0x9e3779b97f4a7c15ULL; }
                else if (pat == 1) { a[i] = ~0ULL; b[i] = (i & 1) ? 1ULL : 0ULL; }
                else { a[i] = (i & 3) ? 0ULL : ~0ULL; b[i] = ~a[i]; }
            }
            std::memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
            std::memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
            u64 cf = myriad::myriad_add_n_fast(outFast.data(), a.data(), b.data(), n);
            u64 cr = refAddLimb(outRef.data(), a.data(), b.data(), n);
            chkBackend(cf == cr && std::memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) == 0,
                       "backend.add_kernel", [&]() -> std::string {
                           return std::string("backend=") + actual + " n=" + std::to_string(n) +
                                  " pat=" + std::to_string(pat) + " carry=" + std::to_string(cf) +
                                  "/" + std::to_string(cr);
                       });
            std::memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
            std::memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
            u64 bf = myriad::myriad_sub_n_fast(outFast.data(), a.data(), b.data(), n);
            u64 br = refSubLimb(outRef.data(), a.data(), b.data(), n);
            chkBackend(bf == br && std::memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) == 0,
                       "backend.sub_kernel", [&]() -> std::string {
                           return std::string("backend=") + actual + " n=" + std::to_string(n) +
                                  " pat=" + std::to_string(pat) + " borrow=" + std::to_string(bf) +
                                  "/" + std::to_string(br);
                       });
            std::memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
            std::memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
            myriad::myriad_xor_bits(outFast.data(), a.data(), b.data(), n);
            refXorLimb(outRef.data(), a.data(), b.data(), n);
            chkBackend(std::memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) == 0,
                       "backend.xor_kernel", [&]() -> std::string {
                           return std::string("backend=") + actual + " n=" + std::to_string(n) +
                                  " pat=" + std::to_string(pat);
                       });
            const int shifts[] = {0, 1, 13, 31, 63};
            for (int k = 0; k < 5; ++k) {
                int bs = shifts[k];
                std::memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
                std::memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
                myriad::myriad_shl_bits_fast(outFast.data(), a.data(), n, bs);
                refShlLimb(outRef.data(), a.data(), n, bs);
                chkBackend(std::memcmp(outFast.data(), outRef.data(), (n + 1) * sizeof(u64)) == 0,
                           "backend.shl_kernel", [&]() -> std::string {
                               return std::string("backend=") + actual + " n=" + std::to_string(n) +
                                      " pat=" + std::to_string(pat) + " shift=" + std::to_string(bs);
                           });
                std::memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
                std::memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
                myriad::myriad_shr_bits_fast(outFast.data(), a.data(), n, bs);
                refShrLimb(outRef.data(), a.data(), n, bs);
                chkBackend(std::memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) == 0,
                           "backend.shr_kernel", [&]() -> std::string {
                               return std::string("backend=") + actual + " n=" + std::to_string(n) +
                                      " pat=" + std::to_string(pat) + " shift=" + std::to_string(bs);
                           });
            }
            ++g_ext_ops;
        }
    }
    std::printf("BACKEND_RESULT=%s backend=%s checks=%lld fail=%lld\n",
                g_backend_fails == 0 ? "PASS" : "FAIL", actual,
                g_backend_checks, g_backend_fails);
    std::fflush(stdout);
    return g_backend_fails ? 1 : 0;
}

void runBackendsExtension(const std::string &list, const char *argv0) {
    std::vector<std::string> items = splitCsv(list);
    std::printf("BACKENDS_BEGIN count=%lu list=%s\n",
                (unsigned long)items.size(), list.c_str());
    std::fflush(stdout);
    const char *oldEnv = std::getenv("MYRIAD_FORCE_BACKEND");
    const std::string oldEnvVal = oldEnv ? std::string(oldEnv) : std::string();
    for (size_t i = 0; i < items.size(); ++i) {
        // The child inherits the backend request from its process environment.
        // Setting it inside the child's main can be too late if gjcpu already
        // cached requestedEnv during static initialization.
        setEnvVar("MYRIAD_FORCE_BACKEND", items[i].c_str());
        std::string cmd = std::string("\"") + argv0 + "\" --backend-one " + items[i];
        std::fflush(stdout);
        int rc = std::system(cmd.c_str());
        chkBackend(rc == 0, "backend.child_process", [&]() -> std::string {
            return "backend=" + items[i] + " rc=" + std::to_string(rc) +
                   " cmd=" + cmd;
        });
        std::printf("BACKEND_CHILD backend=%s rc=%d\n", items[i].c_str(), rc);
        std::fflush(stdout);
    }
    setEnvVar("MYRIAD_FORCE_BACKEND", oldEnvVal.c_str());
}

void runParallelExtension(bool opt_in) {
    (void)opt_in;
#if MYRIAD_DISABLE_PAR
    // Skip notice is printed once by announceExtensions(); no thread pool is touched.
#else
    std::printf("PARALLEL_BEGIN threads=%u max_threads=%d par_min=%zu kpar_min=%zu backend=%s arch=%s\n",
                myriad::tuning::cpuThreads(), myriad::tuning::maxThreads(),
                myriad::tuning::parMin(), myriad::tuning::kparMin(),
                gjcpu::backendName(), myriad::tuning::cpuArch());
    std::fflush(stdout);
    const int total = 256;
    std::vector<unsigned long long> v((size_t)total, 0);
    myriad::parallelFor(total, [&](int tid, int nt) {
        for (int i = tid; i < total; i += nt) v[(size_t)i] = (unsigned long long)(i + 1) * 3ULL + (unsigned long long)(i % 7);
    });
    bool ok = true;
    for (int i = 0; i < total; ++i)
        if (v[(size_t)i] != (unsigned long long)(i + 1) * 3ULL + (unsigned long long)(i % 7)) ok = false;
    ++g_ext_ops;
    chkParallel(ok, "parallel.parallelFor_basic", [&]() -> std::string {
        return "total=" + std::to_string(total) + " threads=" + std::to_string(myriad::tuning::cpuThreads()) +
               " max_threads=" + std::to_string(myriad::tuning::maxThreads());
    });
    g_parallel_runtime_active = ok;
    std::printf("PARALLEL_RESULT=%s checks=%lld fail=%lld\n",
                g_parallel_fails == 0 ? "PASS" : "FAIL", g_parallel_checks, g_parallel_fails);
    std::fflush(stdout);
#endif
}

void parallelLoopStep(long long iter) {
#if !MYRIAD_DISABLE_PAR
    if (!g_parallel_runtime_active) return;
    int phase = (int)(iter % 3);
    if (phase == 0) {
        const int total = 64;
        std::vector<unsigned long long> v((size_t)total, 0);
        myriad::parallelFor(total, [&](int tid, int nt) {
            for (int i = tid; i < total; i += nt) v[(size_t)i] = (unsigned long long)(i * 11 + 7);
        });
        bool ok = true;
        for (int i = 0; i < total; ++i) if (v[(size_t)i] != (unsigned long long)(i * 11 + 7)) ok = false;
        ++g_ext_ops;
        chkParallel(ok, "parallel.loop_parallelFor", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " total=" + std::to_string(total);
        });
    } else if (phase == 1) {
        size_t pmin = myriad::tuning::parMin();
        size_t n = pmin < 4 || pmin > 100000 ? 200 : pmin;
        if (n > 1500) n = 1500;
        BigInt a = ones(n), b = ones(n + 13);
        BigInt got = mul(a, b);
        BigInt want = onesProductExpected(n, n + 13);
        ++g_ext_ops;
        chkParallel(got == want, "parallel.loop_mul_boundary", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " n=" + std::to_string(n) +
                   " got{" + brief(got) + "} want{" + brief(want) + "}";
        });
    } else {
        size_t kmin = myriad::tuning::kparMin();
        size_t n = kmin < 4 || kmin > 100000 ? 120 : kmin;
        if (n > 1000) n = 1000;
        BigInt a = ones(n);
        BigInt got = mul(a, a);
        BigInt want = onesSquareExpected(n);
        ++g_ext_ops;
        chkParallel(got == want, "parallel.loop_square_boundary", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " n=" + std::to_string(n) +
                   " got{" + brief(got) + "} want{" + brief(want) + "}";
        });
    }
#else
    (void)iter;
#endif
}

// ---------------------------------------------------------------------------
// Stratified main-loop scheduler: boundary >=35%, threshold >=15%, random rest
// ---------------------------------------------------------------------------
enum IterClass { CLS_BOUNDARY = 0, CLS_THRESHOLD = 1, CLS_RANDOM = 2 };

IterClass pickIterClass(long long nextIter, double bRatio, double tRatio) {
    double n = (double)nextIter;
    double needB = bRatio * n - (double)g_cat_boundary;
    double needT = tRatio * n - (double)g_cat_threshold;
    if (needB >= needT && needB > 1e-12) return CLS_BOUNDARY;
    if (needT > 1e-12) return CLS_THRESHOLD;
    return CLS_RANDOM;
}

void boundaryIteration(std::mt19937_64 &rng, long long iter) {
    int mode = (int)(iter % 12);
    if (mode == 0) {
        checkOnesMul(273, 511);
    } else if (mode == 1) {
        checkOnesSquare(333);
    } else if (mode == 2) {
        checkOnesMul(17, 700);
    } else if (mode == 3) {
        BigInt r = add(ones(64), BigInt((u64)(iter % 17) + 1));
        BigInt sq = mul(r, r);
        BigInt got = Isqrt(sq);
        chkEqBig("strat.boundary.isqrt_exact_square", got, r,
                 "iter=" + std::to_string(iter) + " limbs=64");
        if (!r.isZero()) {
            chkEqBig("strat.boundary.isqrt_square_minus1", Isqrt(sub(sq, BigInt(1))),
                     sub(r, BigInt(1)), "iter=" + std::to_string(iter));
        }
        chkEqBig("strat.boundary.isqrt_square_plus1", Isqrt(add(sq, BigInt(1))),
                 r, "iter=" + std::to_string(iter));
    } else if (mode == 4) {
        int k = 5 + (int)(iter % 4);
        BigInt f = fermatNumber(k);
        chk(!isProbablePrime(f, 12), "strat.boundary.fermat_composite",
            [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " F" + std::to_string(k) +
                       " {" + brief(f) + "}";
            });
    } else if (mode == 5) {
        u64 k = 64 + (u64)(iter % 4);
        BigInt M = modEven(k, 3);
        BigInt base((u64)(123457 + (iter % 100)));
        BigInt e((u64)(65537 + (iter % 31)));
        BigInt got = powMod(base, e, M);
        BigInt ref = refPowMod(base, e, M);
        chk(got == ref, "strat.boundary.powmod_even_v2", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " k=" + std::to_string((unsigned long long)k) +
                   " base={" + brief(base) + "} e={" + brief(e) + "} got={" + brief(got) +
                   "} ref={" + brief(ref) + "}";
        });
    } else if (mode == 6) {
        if ((iter % 240) == 6) {
            BigInt A = ones(2191);
            BigInt B(0xb80bebc29e35de94ULL);
            B.shlBitsInPlace(64 * 2190);
            BigInt t1 = pow2(64 * 1476 + 49);
            BigInt t2 = pow2(64 * 968 + 1);
            B = add(add(B, t1), t2);
            BigInt g = gcd(A, B);
            chk(g.d.size() == 1 && g.d[0] == 3, "strat.boundary.gcd_2191",
                [&]() -> std::string {
                    return "iter=" + std::to_string(iter) + " g={" + brief(g) + "}";
                });
        } else {
            BigInt A = ones(17), B = sub(ones(17), BigInt(1));
            BigInt g = gcd(A, B);
            chk(g.isOne(), "strat.boundary.gcd_small_boundary",
                [&]() -> std::string { return "iter=" + std::to_string(iter); });
        }
    } else if (mode == 7) {
        if ((iter % 240) == 7) {
            BigInt div = add(pow2(128), BigInt(1));
            checkDivmodIdentity("strat.boundary.bz_arena", ones(1432), div);
        } else {
            checkDivmodIdentity("strat.boundary.divmod_boundary", ones(130), add(pow2(128), BigInt(1)));
        }
    } else if (mode == 8) {
        BigInt a = ones(7);
        BigInt t = add(a, BigInt(1));
        chkEqBig("strat.boundary.carry_chain", t, pow2(64 * 7), "iter=" + std::to_string(iter));
        chkEqBig("strat.boundary.borrow_chain", sub(t, BigInt(1)), a, "iter=" + std::to_string(iter));
    } else if (mode == 9) {
        size_t L = 2189 + (size_t)(iter % 5);
        BigInt x = ones(L);
        BigInt a = mul(BigInt(3), x);
        BigInt b = mul(BigInt(3), sub(x, BigInt(2)));
        BigInt g = gcd(a, b);
        chk(g.d.size() == 1 && g.d[0] == 3, "strat.boundary.gcd_half_switch",
            [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " L=" + std::to_string((unsigned long long)L) +
                       " g={" + brief(g) + "}";
            });
    } else if (mode == 10) {
        static const char *vals[] = {"0", "1", "-1", "18446744073709551615",
                                     "-18446744073709551615", "18446744073709551616"};
        const int i = (int)(iter % 6);
        BigInt a(vals[i]);
        chk(a - a == BigInt(0) && a + BigInt(0) == a, "strat.boundary.signed_zero",
            [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " a=" + vals[i];
            });
    } else {
        BigInt r(100 + (u64)(iter % 97));
        BigInt s(37 + (u64)(iter % 41));
        BigRat q(r, s);
        chk((q - q).isZero() && (q / q) == BigRat(1), "strat.boundary.bigrat_zero_rat",
            [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " r={" + brief(r) + "} s={" + brief(s) + "}";
            });
    }
    (void)rng;
}

void thresholdIteration(std::mt19937_64 &rng, long long iter) {
    const long long kara = (long long)MYRIAD_KARA_THRESH;
    const long long sqrK = (long long)MYRIAD_SQR_KARA_THRESH;
    const long long toom = (long long)MYRIAD_TOOM_THRESH;
    const long long toomMul = (long long)MYRIAD_TOOM_MUL_THRESH;
    const long long fft = (long long)MYRIAD_FFT_THRESH;
    const long long ntt = (long long)MYRIAD_NTT_THRESH;
    int d = (int)(iter % 3) - 1;
    int mode = (int)((iter / 3) % 6);
    if (mode == 0) checkOnesMul((size_t)(kara + d), (size_t)(kara + d) + 23);
    else if (mode == 1) checkOnesSquare((size_t)(sqrK + d));
    else if (mode == 2) checkOnesMul((size_t)(toom + d), (size_t)(toom + d) + 37);
    else if (mode == 3) {
        if (toomMul != toom) checkOnesMul((size_t)(toomMul + d), (size_t)(toomMul + d) + 37);
        else checkOnesMul((size_t)(kara + d), (size_t)(kara + d) + 37);
    } else if (mode == 4) checkOnesMul((size_t)(fft + d), (size_t)(fft + d) + 511);
    else checkOnesMul((size_t)(ntt + d), (size_t)(ntt + d) + 33);
    (void)rng;
}

// ---------------------------------------------------------------------------
// CUDA main-loop step (only called after explicit opt-in and successful probe)
// ---------------------------------------------------------------------------
#if MYRIAD_ENABLE_CUDA
void cudaLoopStep(long long iter, std::mt19937_64 &rng) {
    if (!g_cuda_runtime_active) return;
    const size_t atN = cudaAtTransformN();
    const size_t atL = atN >= 4 ? atN / 4 : 1;
    int phase = (int)(iter % 8);
    if (phase == 0) {
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        if (!okG) {
            ++g_ext_fallbacks;
            BigInt fb = Gpu::Mul(a, b);
            chkCuda(fb == ref, "cuda.loop_fallback_eq", [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " ref{" + brief(ref) + "}";
            });
        } else {
            ++g_cuda_kernel_ops;
            ++g_cuda_shared_boundary_ops;
            chkCudaEqBig("cuda.loop_gpu_mul", out, ref,
                         "iter=" + std::to_string(iter) + " phase=0 la=1 lb=" +
                         std::to_string((unsigned long long)lb));
        }
    } else if (phase == 1) {
        size_t n = 4 + ((size_t)(iter % 6) * 60); // 4..304, partial-warp tails
        size_t lb = n >= 4 ? n / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        rawGpuCompare("cuda.loop_warp_tail_direct", a, b, false, true, true,
                      "iter=" + std::to_string(iter) + " n=" + std::to_string((unsigned long long)n) +
                      " la=1 lb=" + std::to_string((unsigned long long)lb));
    } else if (phase == 2) {
        // Below-threshold fallback path, plus selector threshold boundary.
        size_t lb = atN >= 8 ? atN / 4 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        ++g_cuda_minlimb_boundaries;
        if (!okG) ++g_ext_fallbacks;
        BigInt fb = Gpu::Mul(a, b);
        chkCuda(!okG && fb == ref, "cuda.loop_minlimbs_below_fallback",
                [&]() -> std::string {
                    return "iter=" + std::to_string(iter) + " lb=" + std::to_string((unsigned long long)lb) +
                           " explicit_gpu_ok=" + std::to_string(okG ? 1 : 0) +
                           " fallbackEq=" + std::to_string(fb == ref ? 1 : 0);
                });
    } else if (phase == 3) {
        size_t sum = atN / 2 > 129 ? atN / 2 - 129 : 2;
        size_t la = sum / 2 + 1;
        size_t lb = sum > la ? sum - la : 1;
        BigInt a = ones(la), b = ones(lb);
        BigInt ref = mul(a, b);
        BigInt out;
        bool okG = Gpu::Mul(a, b, out);
        ++g_ext_ops;
        if (!okG) {
            ++g_ext_fallbacks;
            chkCuda(false, "cuda.loop_odd_blocks_gpu", [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " la=" + std::to_string((unsigned long long)la) +
                       " lb=" + std::to_string((unsigned long long)lb) + " explicit_gpu_failed=1";
            });
        } else {
            ++g_cuda_kernel_ops; ++g_cuda_warp_tail_ops;
            chkCudaEqBig("cuda.loop_odd_blocks_gpu", out, ref,
                         "iter=" + std::to_string(iter) + " la=" +
                         std::to_string((unsigned long long)la) + " lb=" +
                         std::to_string((unsigned long long)lb));
        }
    } else if (phase == 4) {
        BigInt a = ones(atL);
        BigInt ref = mul(a, a);
        BigInt out;
        bool okG = Gpu::Mul(a, a, out);
        ++g_ext_ops;
        if (!okG) {
            ++g_ext_fallbacks;
            chkCuda(false, "cuda.loop_square_gpu", [&]() -> std::string {
                return "iter=" + std::to_string(iter) + " limbs=" +
                       std::to_string((unsigned long long)a.d.size()) + " explicit_gpu_failed=1";
            });
        } else {
            ++g_cuda_kernel_ops;
            chkCudaEqBig("cuda.loop_square_gpu", out, ref,
                         "iter=" + std::to_string(iter) + " limbs=" +
                         std::to_string((unsigned long long)a.d.size()));
        }
    } else if (phase == 5) {
        // fastpath <-> fallback toggle, auto path, repeated consistency
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        myriad_cuda_set_enabled(0);
        BigInt ref = mul(a, b);
        myriad_cuda_set_enabled(1);
        Gpu::ResetState();
        BigInt autoR = mul(a, b);
        bool eqAuto = (autoR == ref);
        myriad_cuda_set_enabled(0);
        bool dis = !myriad_cuda_enabled();
        BigInt cpuR = mul(a, b);
        bool eqCpu = (cpuR == ref);
        ++g_ext_ops;
        ++g_cuda_fastpath_switches;
        chkCuda(eqAuto && dis && eqCpu, "cuda.loop_fastpath_switch",
                [&]() -> std::string {
                    return "iter=" + std::to_string(iter) +
                           " autoEq=" + std::to_string(eqAuto ? 1 : 0) +
                           " disabled=" + std::to_string(dis ? 1 : 0) +
                           " cpuEq=" + std::to_string(eqCpu ? 1 : 0);
                });
    } else if (phase == 6) {
        // Batch path in loop: small batch, immediate per-item comparison.
        size_t lb = atN >= 4 ? atN / 2 - 1 : 1;
        if (lb < 1) lb = 1;
        BigInt a = ones(1), b = ones(lb);
        int jobs = 1 + (int)(iter % 3);
        std::vector<BigInt> A((size_t)jobs, a), B((size_t)jobs, b), out;
        int got = Gpu::MulBatch(A, B, out, 0);
        ++g_ext_ops;
        g_ext_ops += jobs - 1;
        ++g_cuda_batch_ops;
        BigInt want = mul(a, b);
        bool ok = (got == jobs && (int)out.size() == jobs);
        if (!ok) ++g_ext_fallbacks;
        for (int j = 0; ok && j < jobs; ++j) {
            if (!(out[(size_t)j] == want)) {
                ok = false;
                ++g_ext_fallbacks;
                chkCudaEqBig("cuda.loop_batch_mismatch", out[(size_t)j], want,
                             "iter=" + std::to_string(iter) + " jobs=" + std::to_string(jobs) +
                             " idx=" + std::to_string(j));
                break;
            }
            ++g_cuda_kernel_ops;
        }
        chkCuda(ok, "cuda.loop_batch_path", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " jobs=" + std::to_string(jobs) +
                   " gotCount=" + std::to_string(got) + " la=1 lb=" +
                   std::to_string((unsigned long long)lb);
        });
    } else {
        // Capacity guard + selector fallback path.
        GpuCaps c = Gpu::ActiveCaps();
        int maxLog = c.maxNttLog > 0 ? c.maxNttLog : 21;
        size_t maxN = (size_t)1 << maxLog;
        size_t la = maxN / 2 > 0 ? maxN / 2 : 1;
        GpuPlan p = Gpu::SelectPlan(c, la, la);
        ++g_ext_ops;
        ++g_cuda_capacity_boundaries;
        if (!p.useGpu) { ++g_ext_fallbacks; ++g_cuda_selector_fallbacks; }
        chkCuda(!p.useGpu && std::strstr(p.reason, "capacity") != nullptr,
                "cuda.loop_capacity_selector_fallback", [&]() -> std::string {
                    return "iter=" + std::to_string(iter) + " maxLog=" + std::to_string(maxLog) +
                           " la=" + std::to_string((unsigned long long)la) +
                           " reason='" + p.reason + "'";
                });
        BigInt dummy(1);
        std::vector<u64> obuf(8, 0);
        int olen = 0;
        size_t overL = maxLog >= 2 ? ((size_t)1 << (maxLog - 1)) : 1;
        int rc = myriad_cuda_mul_direct(dummy.d.data(), (int)overL,
                                        dummy.d.data(), (int)overL,
                                        obuf.data(), &olen, 0);
        ++g_ext_ops;
        ++g_cuda_capacity_boundaries;
        ++g_ext_fallbacks;
        chkCuda(rc == -20, "cuda.loop_capacity_guard", [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " maxLog=" + std::to_string(maxLog) +
                   " overL=" + std::to_string((unsigned long long)overL) +
                   " rc=" + std::to_string(rc);
        });
    }
    (void)rng;
}
#else
void cudaLoopStep(long long iter, std::mt19937_64 &rng) { (void)iter; (void)rng; }
#endif

// ---------------------------------------------------------------------------
// Extension GPU backends (opencl / hip / sycl / metal): strictly opt-in.
// Default CPU run never probes or initializes them. Requesting one without
// the matching MYRIAD_ENABLE_<BE>=1 build + linked module is a FAIL (explicit
// request never silently skips). Extension caps report verified=0 (not
// verified on real GPU hardware); they are exercised only when explicitly
// named on the command line.
// ---------------------------------------------------------------------------
template <class F>
void chkExtBackend(bool ok, const char *label, F detail) {
    ++g_checks; ++g_ext_backend_checks;
    if (ok) return;
    ++g_fails; ++g_ext_backend_fails;
    std::printf("FAIL|iter=%lld|%s|%s\n", g_iter, label, std::string(detail()).c_str());
    std::fflush(stdout);
}

struct ExtGpuState {
    int api;
    std::string name;
    bool active;
    std::string detail;
};
std::vector<ExtGpuState> g_ext_gpu;
bool g_ext_gpu_any_requested = false;
std::vector<ExtGpuState> g_ext_isajit;
bool g_ext_isajit_any = false;

inline int extGpuMulRaw(int api, const u64 *a, int la, const u64 *b, int lb,
                        u64 *out, int *outLen, int sq) {
    switch (api) {
#if MYRIAD_ENABLE_OPENCL
        case GpuApi::ApiOpencl: return myriad_opencl_mul(a, la, b, lb, out, outLen, sq);
#endif
#if MYRIAD_ENABLE_HIP
        case GpuApi::ApiHip: return myriad_hip_mul(a, la, b, lb, out, outLen, sq);
#endif
#if MYRIAD_ENABLE_SYCL
        case GpuApi::ApiSycl: return myriad_sycl_mul(a, la, b, lb, out, outLen, sq);
#endif
#if MYRIAD_ENABLE_METAL
        case GpuApi::ApiMetal: return myriad_metal_mul(a, la, b, lb, out, outLen, sq);
#endif
        default: return -99;
    }
}

inline void setExtGpuEnabled(int api, bool on) {
    switch (api) {
#if MYRIAD_ENABLE_OPENCL
        case GpuApi::ApiOpencl: myriad_opencl_set_enabled(on ? 1 : 0); break;
#endif
#if MYRIAD_ENABLE_HIP
        case GpuApi::ApiHip: myriad_hip_set_enabled(on ? 1 : 0); break;
#endif
#if MYRIAD_ENABLE_SYCL
        case GpuApi::ApiSycl: myriad_sycl_set_enabled(on ? 1 : 0); break;
#endif
#if MYRIAD_ENABLE_METAL
        case GpuApi::ApiMetal: myriad_metal_set_enabled(on ? 1 : 0); break;
#endif
        default: break;
    }
}

inline void enableActiveExtGpu() {
    for (size_t k = 0; k < g_ext_gpu.size(); ++k) {
        if (g_ext_gpu[k].active) setExtGpuEnabled(g_ext_gpu[k].api, true);
    }
}

void setupExtBackends(const std::vector<std::string> &names) {
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string &n = names[i];
        int api = GpuApi::ApiNone;
        bool compiled = false;
        const char *macro = "";
        if (n == "opencl") { api = GpuApi::ApiOpencl; compiled = MYRIAD_ENABLE_OPENCL != 0; macro = "MYRIAD_ENABLE_OPENCL"; }
        else if (n == "hip") { api = GpuApi::ApiHip; compiled = MYRIAD_ENABLE_HIP != 0; macro = "MYRIAD_ENABLE_HIP"; }
        else if (n == "sycl") { api = GpuApi::ApiSycl; compiled = MYRIAD_ENABLE_SYCL != 0; macro = "MYRIAD_ENABLE_SYCL"; }
        else if (n == "metal") { api = GpuApi::ApiMetal; compiled = MYRIAD_ENABLE_METAL != 0; macro = "MYRIAD_ENABLE_METAL"; }
        else if (n == "isa" || n == "jit") {
            g_ext_isajit_any = true;
            bool ok = false;
            std::string detail;
#if MYRIAD_24H_ENABLE_ISA_JIT
            if (n == "isa") {
                ok = true;
                detail = "GJ-ISA reference VM (opt-in extension)";
            } else {
                ok = gjjit::Engine::supported();
                detail = ok ? "GJ-JIT template engine supported on this host"
                            : "GJ-JIT unsupported on this host (needs x86-64 JIT)";
            }
#else
            detail = "not compiled: rebuild with -DMYRIAD_24H_ENABLE_ISA_JIT=1";
#endif
            ExtGpuState st;
            st.api = GpuApi::ApiNone; st.name = n; st.active = ok; st.detail = detail;
            g_ext_isajit.push_back(st);
            chkExtBackend(ok, ("ext_backend." + n + ".available").c_str(), [&detail, &n]() -> std::string {
                return "ext_backend=" + n + " " + detail;
            });
            std::printf("EXT_BACKEND_%s=%s (%s)\n", ok ? "ACTIVE" : "UNAVAILABLE",
                        n.c_str(), detail.c_str());
            std::fflush(stdout);
            continue;
        }
        else continue;
        g_ext_gpu_any_requested = true;
        ExtGpuState st;
        st.api = api; st.name = n; st.active = false;
        if (!compiled) {
            st.detail = std::string("not compiled: rebuild with -D") + macro + "=1 and link extension module";
        } else {
            std::vector<GpuCaps> bs = Gpu::Backends();
            bool found = false;
            for (size_t k = 0; k < bs.size(); ++k) {
                if (bs[k].backendApi != api) continue;
                found = true;
                if (bs[k].usable) {
                    setExtGpuEnabled(api, true);
                    st.active = true;
                    st.detail = "usable: " + bs[k].name + (bs[k].verified ? " (verified)" : " (unverified)");
                } else {
                    st.detail = "device not usable: " + bs[k].note;
                }
            }
            if (!found) st.detail = "backend entry missing from Gpu::Backends()";
        }
        g_ext_gpu.push_back(st);
        const std::string detail = g_ext_gpu.back().detail;
        chkExtBackend(st.active, ("ext_backend." + n + ".available").c_str(), [&detail, &n]() -> std::string {
            return "ext_backend=" + n + " " + detail;
        });
        std::printf("EXT_BACKEND_%s=%s (%s)\n", st.active ? "ACTIVE" : "UNAVAILABLE",
                    n.c_str(), detail.c_str());
        std::fflush(stdout);
    }
}

void extBackendLoopStep(long long iter, std::mt19937_64 &rng) {
    if (g_ext_gpu.empty()) return;
    bool anyActive = false;
    for (size_t k = 0; k < g_ext_gpu.size(); ++k) if (g_ext_gpu[k].active) anyActive = true;
    if (!anyActive) return;
    if ((iter % 8) != 0) return;
    for (size_t k = 0; k < g_ext_gpu.size(); ++k) {
        if (!g_ext_gpu[k].active) continue;
        if (((iter / 8) % (long long)g_ext_gpu.size()) != (long long)k) continue;
        size_t la = 128 + (size_t)((iter * 37) % 129); // 128..256 limbs
        size_t lb = 128 + (size_t)((iter * 53) % 129);
        BigInt a = rndBigPattern(rng, la, false);
        BigInt b = rndBigPattern(rng, lb, false);
        BigInt want = mul(a, b);
        size_t need = a.d.size() + b.d.size() + 4;
        std::vector<u64> od(need, 0);
        int olen = 0;
        int rc = extGpuMulRaw(g_ext_gpu[k].api, a.d.data(), (int)a.d.size(),
                              b.d.data(), (int)b.d.size(), od.data(), &olen, 0);
        ++g_ext_backend_ops;
        bool ok = (rc == 0 && olen >= 0 && (size_t)olen <= need);
        BigInt got;
        if (ok) {
            got.d.assign(od.begin(), od.begin() + olen);
            got.norm();
            ok = (got == want);
        } else {
            ++g_ext_fallbacks;
        }
        const std::string bname = g_ext_gpu[k].name;
        chkExtBackend(ok, ("ext_backend." + bname + ".mul").c_str(), [&]() -> std::string {
            return "iter=" + std::to_string(iter) + " op=" + bname +
                   " rc=" + std::to_string(rc) + " la=" + std::to_string(a.d.size()) +
                   " lb=" + std::to_string(b.d.size()) +
                   " got{" + brief(got) + "} want{" + brief(want) + "}";
        });
    }
}

#if MYRIAD_24H_ENABLE_ISA_JIT
// Run a fixed GJ-ISA program in the reference VM (interpreter or JIT policy).
// Returns the VM by value; the Module is static per call site via the caller's
// string (assembled fresh each call; short program, low frequency in the loop).
gjisa::VM extIsaRun(const std::string &src, const std::vector<std::vector<u64> > &initM,
                    bool cin, gjjit::JitPolicy pol) {
    static gjisa::Module holder;
    holder = gjisa::assemble(src);
    gjisa::VM vm;
    vm.mod = &holder;
    for (size_t i = 0; i < initM.size() && i < 16; i++) vm.m[i] = initM[i];
    vm.cf = cin;
    vm.jit.setPolicy(pol);
    vm.run();
    return vm;
}
#endif

void extIsaJitLoopStep(long long iter, std::mt19937_64 &rng) {
    if (g_ext_isajit.empty()) return;
    bool anyActive = false;
    for (size_t k = 0; k < g_ext_isajit.size(); ++k) if (g_ext_isajit[k].active) anyActive = true;
    if (!anyActive) return;
    if ((iter % 8) != 4) return;
    for (size_t k = 0; k < g_ext_isajit.size(); ++k) {
        if (!g_ext_isajit[k].active) continue;
        if (((iter / 8) % (long long)g_ext_isajit.size()) != (long long)k) continue;
        ++g_ext_backend_ops;
        bool ok = false;
        std::string detail;
        const std::string bname = g_ext_isajit[k].name;
#if MYRIAD_24H_ENABLE_ISA_JIT
        if (bname == "isa") {
            size_t limbs = 2 + (size_t)(iter % 5); // 2..6 limbs, decimal string interface
            BigInt a = rndBigPattern(rng, limbs, false);
            BigInt b = rndBigPattern(rng, limbs, false);
            std::string src = std::string("bld b0, \"") + a.toDec() + "\"\nbld b1, \"" +
                              b.toDec() + "\"\nbmul b2, b0, b1\noutb b2\nhalt\n";
            gjisa::VM vm = extIsaRun(src, std::vector<std::vector<u64> >(), false, gjjit::JitPolicy::Off);
            std::string want = mul(a, b).toDec();
            ok = vm.ok && vm.out.size() == 1 && vm.out[0] == want;
            detail = "iter=" + std::to_string(iter) + " op=isa bmul got=" +
                     (vm.out.empty() ? std::string("<none>") : vm.out[0]) + " want=" + want;
        } else { // jit
            size_t la = 4 + (size_t)(iter % 13); // 4..16 limbs
            size_t lb = 4 + (size_t)((iter * 3) % 13);
            BigInt a = rndBigPattern(rng, la, false);
            BigInt b = rndBigPattern(rng, lb, false);
            std::vector<std::vector<u64> > mm(3);
            mm[1].assign(a.d.begin(), a.d.end());
            mm[2].assign(b.d.begin(), b.d.end());
            gjisa::VM vm = extIsaRun("jschool m0, m1, m2\nhalt\n", mm, false, gjjit::JitPolicy::Auto);
            BigInt want = mul(a, b);
            BigInt got = gjisa::detail::vecToBig(vm.m[0]);
            ok = vm.ok && (got == want);
            detail = "iter=" + std::to_string(iter) + " op=jit jschool got{" + brief(got) +
                     "} want{" + brief(want) + "}";
        }
#else
        detail = "isa/jit extension not compiled";
#endif
        chkExtBackend(ok, ("ext_backend." + bname + ".mul").c_str(), [&detail]() -> std::string {
            return detail;
        });
    }
}

void announceExtensions(bool cuda_opt, bool par_opt, const std::string &backends,
                        const std::string &extBackends) {
#if MYRIAD_ENABLE_CUDA
    if (!cuda_opt) {
        std::printf("CUDA_SKIP=not_requested (default CPU path; use --cuda or MYRIAD_24H_CUDA=1)\n");
    }
#else
    if (!cuda_opt) {
        std::printf("CUDA_SKIP=not_requested (default CPU path; use --cuda or MYRIAD_24H_CUDA=1)\n");
    } else {
        std::printf("CUDA_SKIP=not_compiled (MYRIAD_ENABLE_CUDA=0; rebuild with -DMYRIAD_ENABLE_CUDA=1 and link myriad_cuda backend)\n");
    }
#endif
    if (!par_opt) {
        std::printf("PARALLEL_SKIP=not_requested (use --parallel or MYRIAD_24H_PARALLEL=1)\n");
    }
#if MYRIAD_DISABLE_PAR
    else {
        std::printf("PARALLEL_SKIP=compiled_with_MYRIAD_DISABLE_PAR=1 (rebuild without it for parallel dispatch)\n");
    }
#endif
    if (backends.empty()) {
        std::printf("BACKENDS_SKIP=not_requested (use --backends auto,scalar,sse2,avx1,avx2,avx512)\n");
    }
    if (extBackends.empty()) {
        std::printf("EXT_BACKENDS_SKIP=not_requested (use --ext-backends opencl,hip,sycl,metal,isa,jit)\n");
    }
    std::fflush(stdout);
}

bool isKnownExtBackendName(const std::string &n) {
    return n == "opencl" || n == "hip" || n == "sycl" || n == "metal" ||
           n == "isa" || n == "jit";
}

// ---------------------------------------------------------------------------
// CLI / environment / summary
// ---------------------------------------------------------------------------

void printUsage(const char *prog) {
    std::printf(
        "Usage: %s [--hours H] [--minutes M] [--seconds S] [--seed N]\n"
        "          [--progress-sec P] [--max-iters N]\n"
        "          [--boundary-ratio R] [--threshold-ratio R] [--no-strict-ratios]\n"
        "          [--cuda] [--parallel] [--backends LIST] [--ext-backends LIST] [--help]\n"
        "Default duration: 24 hours. Last duration option on the command line wins.\n"
        "Stratified loop quotas: boundary >=35%%, threshold/transition >=15%%,\n"
        "remaining random; default 24h run FAILs if actual ratios are below target.\n"
        "Extensions are opt-in only; default CPU run never initializes CUDA.\n"
        "  --cuda           explicit CUDA extension (compiled MYRIAD_ENABLE_CUDA=1;\n"
        "                   unavailable device is a FAIL, not a silent skip)\n"
        "  --parallel       explicit parallel worker-pool extension\n"
        "  --backends LIST  comma list: auto,scalar,sse2,avx1,avx2,avx512\n"
        "  --ext-backends LIST  comma list: opencl,hip,sycl,metal,isa,jit;\n"
        "                   explicit request without the matching compiled/linked\n"
        "                   extension is a FAIL (never a silent skip)\n"
        "Environment: MYRIAD_24H_HOURS/MINUTES/SECONDS, MYRIAD_24H_SEED,\n"
        "             MYRIAD_24H_PROGRESS_SEC, MYRIAD_24H_MAX_ITERS,\n"
        "             MYRIAD_24H_BOUNDARY_RATIO, MYRIAD_24H_THRESHOLD_RATIO,\n"
        "             MYRIAD_24H_CUDA, MYRIAD_24H_PARALLEL, MYRIAD_24H_BACKENDS,\n"
        "             MYRIAD_24H_EXT_BACKENDS\n"
        "Exit: 0 PASS, 1 FAIL, 2 bad arguments, 130 interrupted.\n"
        "Note: this repository has no JIT implementation; JIT is not claimed or run.\n",
        prog);
}

std::string envStr(const char *name) {
    const char *s = std::getenv(name);
    return s ? std::string(s) : std::string();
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
                  long long iters, uint64_t seed, double boundaryTarget,
                  double thresholdTarget) {
    double denom = iters > 0 ? (double)iters : 1.0;
    std::printf("============================================================\n");
    std::printf("RESULT=%s\n", result);
    std::printf("checks=%lld\n", g_checks);
    std::printf("fail=%lld\n", g_fails);
    std::printf("seed=0x%016llx\n", (unsigned long long)seed);
    std::printf("iterations=%lld\n", iters);
    std::printf("elapsed_s=%.3f\n", elapsed);
    std::printf("requested_s=%.3f\n", requested);
    std::printf("boundary_iters=%lld\n", g_cat_boundary);
    std::printf("threshold_iters=%lld\n", g_cat_threshold);
    std::printf("random_iters=%lld\n", g_cat_random);
    std::printf("boundary_ratio=%.6f\n", (double)g_cat_boundary / denom);
    std::printf("boundary_target=%.6f\n", boundaryTarget);
    std::printf("threshold_ratio=%.6f\n", (double)g_cat_threshold / denom);
    std::printf("threshold_target=%.6f\n", thresholdTarget);
    std::printf("ext_ops=%lld\n", g_ext_ops);
    std::printf("ext_fallbacks=%lld\n", g_ext_fallbacks);
    std::printf("cuda_checks=%lld\n", g_cuda_checks);
    std::printf("cuda_fail=%lld\n", g_cuda_fails);
    std::printf("cuda_kernel_ops=%lld\n", g_cuda_kernel_ops);
    std::printf("cuda_warp_tail_ops=%lld\n", g_cuda_warp_tail_ops);
    std::printf("cuda_shared_boundary_ops=%lld\n", g_cuda_shared_boundary_ops);
    std::printf("cuda_capacity_boundaries=%lld\n", g_cuda_capacity_boundaries);
    std::printf("cuda_batch_boundaries=%lld\n", g_cuda_batch_boundaries);
    std::printf("cuda_batch_ops=%lld\n", g_cuda_batch_ops);
    std::printf("cuda_fastpath_switches=%lld\n", g_cuda_fastpath_switches);
    std::printf("cuda_minlimb_boundaries=%lld\n", g_cuda_minlimb_boundaries);
    std::printf("cuda_selector_fallbacks=%lld\n", g_cuda_selector_fallbacks);
    std::printf("parallel_checks=%lld\n", g_parallel_checks);
    std::printf("parallel_fail=%lld\n", g_parallel_fails);
    std::printf("backend_checks=%lld\n", g_backend_checks);
    std::printf("backend_fail=%lld\n", g_backend_fails);
    std::printf("ext_backend_checks=%lld\n", g_ext_backend_checks);
    std::printf("ext_backend_fail=%lld\n", g_ext_backend_fails);
    std::printf("ext_backend_ops=%lld\n", g_ext_backend_ops);
    std::printf("============================================================\n");
    std::fflush(stdout);
}

} // namespace

int main(int argc, char **argv) {
    double duration_s = 24.0 * 3600.0;
    double progress_s = 30.0;
    long long max_iters = 0;
    uint64_t seed = 0x24c0ffee20261228ULL;
    double boundary_ratio = 0.35;
    double threshold_ratio = 0.15;
    bool strict_ratios = true;
    bool cuda_opt = false;
    bool par_opt = false;

    double dv = 0.0;
    if (envDouble("MYRIAD_24H_SECONDS", dv)) duration_s = dv;
    if (envDouble("MYRIAD_24H_MINUTES", dv)) duration_s = dv * 60.0;
    if (envDouble("MYRIAD_24H_HOURS", dv)) duration_s = dv * 3600.0;
    if (envDouble("MYRIAD_24H_PROGRESS_SEC", dv)) progress_s = dv;
    if (envDouble("MYRIAD_24H_BOUNDARY_RATIO", dv)) boundary_ratio = dv;
    if (envDouble("MYRIAD_24H_THRESHOLD_RATIO", dv)) threshold_ratio = dv;
    std::string backends = envStr("MYRIAD_24H_BACKENDS");
    std::string extBackends = envStr("MYRIAD_24H_EXT_BACKENDS");
    {
        uint64_t uv = 0;
        if (envU64("MYRIAD_24H_SEED", uv)) seed = uv;
        if (envU64("MYRIAD_24H_MAX_ITERS", uv)) max_iters = (long long)uv;
        if (envU64("MYRIAD_24H_CUDA", uv)) cuda_opt = (uv != 0);
        if (envU64("MYRIAD_24H_PARALLEL", uv)) par_opt = (uv != 0);
    }

    std::string backend_child;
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
        } else if (a == "--boundary-ratio") {
            boundary_ratio = std::atof(need("--boundary-ratio").c_str());
        } else if (a == "--threshold-ratio") {
            threshold_ratio = std::atof(need("--threshold-ratio").c_str());
        } else if (a == "--strict-ratios") {
            strict_ratios = true;
        } else if (a == "--no-strict-ratios") {
            strict_ratios = false;
        } else if (a == "--cuda") {
            cuda_opt = true;
        } else if (a == "--parallel") {
            par_opt = true;
        } else if (a == "--backends") {
            backends = need("--backends");
        } else if (a.compare(0, 11, "--backends=") == 0) {
            backends = a.substr(11);
        } else if (a == "--ext-backends") {
            extBackends = need("--ext-backends");
        } else if (a.compare(0, 15, "--ext-backends=") == 0) {
            extBackends = a.substr(15);
        } else if (a == "--backend-one") {
            backend_child = need("--backend-one");
        } else {
            std::printf("error: unknown argument %s\n", a.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }
    if (!backend_child.empty()) {
        setEnvVar("MYRIAD_FORCE_BACKEND", backend_child.c_str());
        return runBackendSingle(backend_child);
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
    if (!(boundary_ratio >= 0.0 && boundary_ratio <= 1.0) ||
        !(threshold_ratio >= 0.0 && threshold_ratio <= 1.0) ||
        boundary_ratio + threshold_ratio > 1.0 + 1e-9) {
        std::printf("error: invalid ratios boundary=%.6f threshold=%.6f (need 0..1 and sum<=1)\n",
                    boundary_ratio, threshold_ratio);
        return 2;
    }
    if (!backends.empty()) {
        std::vector<std::string> bits = splitCsv(backends);
        if (bits.empty()) {
            std::printf("error: --backends list is empty\n");
            return 2;
        }
        for (size_t k = 0; k < bits.size(); ++k) {
            if (!isKnownBackendName(bits[k])) {
                std::printf("error: unknown backend '%s' (use auto,scalar,sse2,avx1,avx2,avx512,neon)\n",
                            bits[k].c_str());
                return 2;
            }
        }
    }

    std::vector<std::string> extBits;
    if (!extBackends.empty()) {
        extBits = splitCsv(extBackends);
        if (extBits.empty()) {
            std::printf("error: --ext-backends list is empty\n");
            return 2;
        }
        for (size_t k = 0; k < extBits.size(); ++k) {
            if (!isKnownExtBackendName(extBits[k])) {
                std::printf("error: unknown ext backend '%s' (use opencl,hip,sycl,metal,isa,jit)\n",
                            extBits[k].c_str());
                return 2;
            }
        }
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    const double t0 = now_s();
    std::printf("Myriad test_24h START seed=0x%016llx duration_s=%.3f "
                "progress_s=%.3f max_iters=%lld boundary_target=%.3f threshold_target=%.3f "
                "strict_ratios=%d\n",
                (unsigned long long)seed, duration_s, progress_s, max_iters,
                boundary_ratio, threshold_ratio, strict_ratios ? 1 : 0);
    std::fflush(stdout);
    announceExtensions(cuda_opt, par_opt, backends, extBackends);

    g_iter = 0;
    if (!extBits.empty()) setupExtBackends(extBits);
    if (g_fails > 0) {
        printSummary("FAIL", now_s() - t0, duration_s, 0, seed,
                     boundary_ratio, threshold_ratio);
        return 1;
    }
    std::printf("DIRECTED begin\n");
    std::fflush(stdout);
    runDirected();
    double directed_elapsed = now_s() - t0;
    std::printf("DIRECTED done checks=%lld fail=%lld elapsed_s=%.3f\n",
                g_checks, g_fails, directed_elapsed);
    std::fflush(stdout);

    if (g_fails == 0 && !g_stop) {
        if (cuda_opt) runCudaExtension(cuda_opt);
        if (g_fails == 0 && !g_stop && par_opt) runParallelExtension(par_opt);
        if (g_fails == 0 && !g_stop && !backends.empty())
            runBackendsExtension(backends, argv[0]);
        // CUDA extension setup/teardown uses Gpu::Disable()/Release(), which
        // toggles/releases every compiled backend. Restore the explicitly
        // requested extension GPU backends before entering the main loop.
        if (g_fails == 0 && !g_stop && !g_ext_gpu.empty())
            enableActiveExtGpu();
    }

    if (g_fails > 0) {
        printSummary("FAIL", now_s() - t0, duration_s, 0, seed,
                     boundary_ratio, threshold_ratio);
        return 1;
    }
    if (g_stop) {
        printSummary("INTERRUPTED", now_s() - t0, duration_s, 0, seed,
                     boundary_ratio, threshold_ratio);
        return 130;
    }

    std::mt19937_64 rng(seed);
    long long iter = 0;
    // `el` below is elapsed time since t0; initialise to 0 so PROGRESS lines
    // actually fire every progress_s seconds.
    double last_progress = 0.0;
    bool interrupted = false;

    while (true) {
        double el = now_s() - t0;
        if (g_stop) { interrupted = true; break; }
        if (el >= duration_s) break;
        if (max_iters > 0 && iter >= max_iters) break;

        ++iter;
        g_iter = iter;
        IterClass cls = pickIterClass(iter, boundary_ratio, threshold_ratio);
        try {
            if (cls == CLS_BOUNDARY) {
                boundaryIteration(rng, iter);
                ++g_cat_boundary;
            } else if (cls == CLS_THRESHOLD) {
                thresholdIteration(rng, iter);
                ++g_cat_threshold;
            } else {
                randomIteration(rng, iter);
                ++g_cat_random;
            }
            if (cuda_opt) cudaLoopStep(iter, rng);
            if (par_opt) parallelLoopStep(iter);
            if (g_ext_gpu_any_requested) extBackendLoopStep(iter, rng);
            if (g_ext_isajit_any) extIsaJitLoopStep(iter, rng);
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
            std::printf("PROGRESS iter=%lld elapsed_s=%.3f checks=%lld fail=%lld "
                        "boundary=%lld threshold=%lld random=%lld ext_ops=%lld ext_fb=%lld\n",
                        iter, el, g_checks, g_fails,
                        g_cat_boundary, g_cat_threshold, g_cat_random,
                        g_ext_ops, g_ext_fallbacks);
            std::fflush(stdout);
        }
    }

    if (!interrupted && !g_stop && strict_ratios && iter >= 2 && g_fails == 0) {
        double br = (double)g_cat_boundary / (double)iter;
        double tr = (double)g_cat_threshold / (double)iter;
        if (br + 1e-12 < boundary_ratio) {
            chk(false, "ratio.boundary", [&]() -> std::string {
                return "actual=" + std::to_string(br) + " target=" +
                       std::to_string(boundary_ratio) + " count=" +
                       std::to_string(g_cat_boundary) + " iterations=" +
                       std::to_string(iter);
            });
        }
        if (tr + 1e-12 < threshold_ratio) {
            chk(false, "ratio.threshold", [&]() -> std::string {
                return "actual=" + std::to_string(tr) + " target=" +
                       std::to_string(threshold_ratio) + " count=" +
                       std::to_string(g_cat_threshold) + " iterations=" +
                       std::to_string(iter);
            });
        }
    }

#if MYRIAD_ENABLE_CUDA
    if (cuda_opt && g_fails == 0) {
        chkCuda(g_cuda_kernel_ops > 0, "cuda.kernel_ops_nonzero", [&]() -> std::string {
            return std::string("explicit --cuda requested and CUDA compiled, but ") +
                   "cuda_kernel_ops=0 (silent skip is forbidden)";
        });
    }
#endif
    if ((g_ext_gpu_any_requested || g_ext_isajit_any) && g_fails == 0) {
        chkExtBackend(g_ext_backend_ops > 0, "ext_backend.ops_nonzero", []() -> std::string {
            return std::string("explicit --ext-backends requested, but ") +
                   "ext_backend_ops=0 (silent skip is forbidden)";
        });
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
    printSummary(result, total_elapsed, duration_s, iter, seed,
                 boundary_ratio, threshold_ratio);
    return rc;
}