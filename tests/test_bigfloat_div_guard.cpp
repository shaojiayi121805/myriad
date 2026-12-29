// Regression for BigFloat guard-digit quotient-only division (divSigToPrecBF) and
// approximate-quotient guard safety (divVecApproxRaw / public div fallback).
// Compile: g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I <root> tests/test_bigfloat_div_guard.cpp -o out.exe
#include "myriad.h"
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

using namespace myriad;

static int checks = 0, fails = 0;
static uint64_t rs = 0x0f1e2d3c4b5a6978ULL;
static uint64_t rnd64() { uint64_t x = rs; x ^= x << 13; x ^= x >> 7; x ^= x << 17; rs = x; return x; }

static std::string mkDigits(int p, bool allowZeroLeading = false) {
    std::string s; s.reserve((size_t)p);
    for (int i = 0; i < p; i++) s.push_back(char('0' + int(rnd64() % 10)));
    if (!allowZeroLeading && !s.empty() && s[0] == '0') s[0] = char('1' + int(rnd64() % 9));
    return s;
}
static BigInt absBig(const BigInt &x) { BigInt a = x; a.neg = false; return a; }

static void checkOne(const BigInt &A, const BigInt &B, int p, const char *tag) {
    long long e1 = 0, e2 = 0;
    BigInt q1 = gjtypes::divSigToPrecBF(A, B, p, e1);
    BigInt q2 = gjtypes::divSigToPrec(A, B, p, e2);
    checks++;
    if (cmp(q1, q2) != 0 || e1 != e2) {
        fails++;
        if (fails <= 20) {
            printf("[FAIL] %s p=%d e1=%lld e2=%lld A=%zuB B=%zuB\n", tag, p, e1, e2,
                   (size_t)gjtypes::digitCount(absBig(A)), (size_t)gjtypes::digitCount(absBig(B)));
        }
    }
}

int main() {
    // 1) Random normalized <=p-digit operands, differential against generic exact divSigToPrec.
    for (int it = 0; it < 800; it++) {
        int p = 41 + (int)(rnd64() % 900);
        if (it % 11 == 0) p = 41 + (int)(rnd64() % 80);
        BigInt A(mkDigits(p)), B(mkDigits(1 + (int)(rnd64() % (size_t)p)));
        if (it & 1) A.neg = true;
        if (it & 2) B.neg = true;
        checkOne(A, B, p, "random");
    }

    // 2) Denominators with short decimal expansions / exact halves and carries (tie coverage).
    for (int p : {41, 50, 64, 100, 200, 500, 1000, 2000}) {
        for (int div : {2, 4, 5, 8, 10, 20, 25, 40, 50, 100, 1000}) {
            std::string s = mkDigits(p);
            BigInt A(s), B(div);
            checkOne(A, B, p, "short-div");
            checkOne(negate(A), B, p, "short-div-neg");
        }
        // All 9s / all 5s, powers of ten, and non-terminating 1/3-style ratios.
        checkOne(BigInt(std::string((size_t)p, '9')), BigInt(7), p, "all9/7");
        checkOne(BigInt(std::string((size_t)p, '5')), BigInt(2), p, "all5/2");
        checkOne(BigInt(std::string("1") + std::string((size_t)p - 1, '0')), BigInt(3), p, "10^k/3");
        checkOne(BigInt(std::string((size_t)p, '9')), BigInt(std::string((size_t)p, '8')), p, "9s/8s");
    }

    // 3) Operands longer than p digits must still match generic divSigToPrec via fallback.
    for (int it = 0; it < 30; it++) {
        int p = 41 + (int)(rnd64() % 300);
        BigInt A(mkDigits(p + 1 + (int)(rnd64() % 50)));
        BigInt B(mkDigits(p + 1 + (int)(rnd64() % 50)));
        checkOne(A, B, p, "over-p");
    }

    // 4) Exact zero handling.
    {
        long long e = 123; BigInt z = gjtypes::divSigToPrecBF(BigInt(0), BigInt(7), 50, e);
        checks++; if (!z.isZero() || e != 0) { fails++; printf("[FAIL] zero\n"); }
    }

    // 5) Public div approximate path must stay exact near q*B-1 / q*B+k boundaries.
    // This deterministic stream reproduces the old guard-limb boundary bug (q*B-k
    // yielded a quotient one too large when the dropped guard limb was tiny).
    rs = 0x55aa55aa12345678ULL;
    for (int it = 0; it < 300; it++) {
        int nb = 60 + (it % 200);
        BigInt B; B.d.resize((size_t)nb);
        for (int i = 0; i < nb; i++) B.d[(size_t)i] = rnd64();
        B.d.back() |= 1ULL << 63; B.neg = false; B.norm();
        BigInt q; q.d.resize((size_t)nb);
        for (int i = 0; i < nb; i++) q.d[(size_t)i] = rnd64();
        q.d.back() = (q.d.back() & (~0ULL >> 1)) | (1ULL << 60); q.neg = false; q.norm();
        BigInt P = mul(q, B);
        if (P.d.size() != 2 * B.d.size()) continue;
        for (uint64_t k : {1ULL, 2ULL, 3ULL, 100ULL, 1000000ULL}) {
            BigInt A = sub(P, BigInt(k));
            if (A.isZero() || A.d.size() > 2 * B.d.size()) continue;
            BigInt qe, re; divmod(A, B, qe, re);
            BigInt qp = div(A, B);
            checks++;
            if (cmp(qp, qe) != 0) {
                fails++;
                if (fails <= 20) printf("[FAIL] public div boundary nb=%d k=%llu\n",
                                        nb, (unsigned long long)k);
            }
            GjVec qv; u64 guard = 0;
            bool ok = gjdiv::divVecApproxRaw(A.d.data(), A.d.size(), B.d.data(), B.d.size(), qv, &guard);
            if (ok) {
                BigInt qa; qa.d = qv; qa.norm();
                checks++;
                if (cmp(qa, qe) != 0) {
                    fails++;
                    if (fails <= 20) printf("[FAIL] approx raw returned bad q nb=%d guard=%llx\n",
                                            nb, (unsigned long long)guard);
                }
            }
        }
    }

    printf("checks=%d fails=%d\n", checks, fails);
    return fails ? 1 : 0;
}
