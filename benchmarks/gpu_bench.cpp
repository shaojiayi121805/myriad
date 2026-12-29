// GPU backend harness for the myriad_cuda_* C ABI backend (myriad_cuda.dll).
// Two reporting tracks (kept separate):
//   (1) single-call latency: one multiplication, full H2D + kernel + D2H + host CRT;
//   (2) batch throughput: many independent multiplications via Gpu::MulBatch.
// CPU references: in-process myriad mul (default build = thread pool; serial build = -DMYRIAD_DISABLE_PAR=1)
// and single-thread GMP mpz_mul. Correctness is cross-checked limb-by-limb and against GMP.
#include "myriad.h"
#include <gmp.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

static std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    if (n) s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

static bool limbEq(const BigInt &x, const BigInt &y) {
    if (x.d.size() != y.d.size()) return false;
    if (x.d.empty()) return true;
    return std::memcmp(x.d.data(), y.d.data(), x.d.size() * sizeof(u64)) == 0;
}

static void mpzFromBig(mpz_t z, const BigInt &x) {
    if (x.d.empty()) { mpz_set_ui(z, 0); return; }
    mpz_import(z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.data());
    if (x.neg) mpz_neg(z, z);
}

static bool mpzEqBig(const BigInt &x, mpz_srcptr z) {
    mpz_t t; mpz_init(t); mpzFromBig(t, x);
    bool eq = mpz_cmp(t, z) == 0;
    mpz_clear(t);
    return eq;
}

static double ms(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

int main() {
    printf("=== DEVICE ===\n");
    printf("Available=%d\n", (int)Gpu::Available());
    printf("Info=%s\n", Gpu::Info().c_str());

    int fail = 0, total = 0, fallback = 0;

    // ---------- correctness: single mul / square ----------
    {
        size_t digits[] = {20000, 50000, 100000};
        for (size_t k = 0; k < sizeof(digits)/sizeof(digits[0]); ++k) {
            BigInt A(rndDigits(digits[k], 1003 + k * 31));
            BigInt B(rndDigits(digits[k], 2003 + k * 31));
            BigInt Rc = mul(A, B);
            Rc.norm(); Rc.neg = A.neg != B.neg;
            BigInt Rg;
            bool ok = Gpu::Mul(A, B, Rg);
            total++;
            bool expectGpu = Gpu::SelectPlan(Gpu::ActiveCaps(), A.d.size(), B.d.size()).useGpu;
            if (!ok && !expectGpu) {
                BigInt Rf = Gpu::Mul(A, B);
                if (limbEq(Rf, Rc)) {
                    fallback++;
                    printf("FALLBACK|GPU_MUL|digits=%zu|reason=below_threshold_cpu_fallback\n", digits[k]);
                } else {
                    fail++;
                    printf("FAIL|GPU_MUL_FALLBACK|digits=%zu\n", digits[k]);
                }
            } else if (!ok || !limbEq(Rg, Rc)) {
                fail++;
                printf("FAIL|GPU_MUL|digits=%zu|ok=%d|expect_gpu=%d|ncpu=%zu|ngpu=%zu\n",
                       digits[k], (int)ok, (int)expectGpu, Rc.d.size(), Rg.d.size());
            } else {
                mpz_t ga, gb, gr;
                mpz_init(ga); mpz_init(gb); mpz_init(gr);
                mpzFromBig(ga, A); mpzFromBig(gb, B); mpz_mul(gr, ga, gb);
                if (!mpzEqBig(Rg, gr)) { fail++; printf("FAIL|GPU_MUL_GMP|digits=%zu\n", digits[k]); }
                mpz_clear(ga); mpz_clear(gb); mpz_clear(gr);
            }
            BigInt Sc = mul(A, A);
            BigInt Sg;
            bool oks = Gpu::Mul(A, A, Sg);
            total++;
            bool expectGpuS = Gpu::SelectPlan(Gpu::ActiveCaps(), A.d.size(), A.d.size()).useGpu;
            if (!oks && !expectGpuS) {
                BigInt Sf = Gpu::Mul(A, A);
                if (limbEq(Sf, Sc)) {
                    fallback++;
                    printf("FALLBACK|GPU_SQR|digits=%zu|reason=below_threshold_cpu_fallback\n", digits[k]);
                } else {
                    fail++;
                    printf("FAIL|GPU_SQR_FALLBACK|digits=%zu\n", digits[k]);
                }
            } else if (!oks || !limbEq(Sg, Sc)) {
                fail++;
                printf("FAIL|GPU_SQR|digits=%zu|ok=%d|expect_gpu=%d\n",
                       digits[k], (int)oks, (int)expectGpuS);
            }
        }
    }

    // ---------- correctness: mixed unequal-length + square batch ----------
    {
        const int jobs = 16;
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            size_t da = 30000 + (size_t)(j % 3) * 20000;   // 30k / 50k / 70k
            A.push_back(BigInt(rndDigits(da, 7103 + j)));
            if (j % 2 == 0) B.push_back(BigInt(rndDigits(30000 + (size_t)((j + 1) % 3) * 20000, 8103 + j)));
            else B.push_back(A[j]);  // odd tasks = square
        }
        std::vector<BigInt> out;
        int got = Gpu::MulBatch(A, B, out);
        total += jobs;
        std::vector<BigInt> cout(jobs);
        for (int j = 0; j < jobs; ++j) cout[j] = mul(A[j], B[j]);
        int bad = 0;
        std::vector<mpz_t> ga(jobs), gb(jobs), gr(jobs);
        for (int j = 0; j < jobs; ++j) {
            mpz_init(ga[j]); mpz_init(gb[j]); mpz_init(gr[j]);
            mpzFromBig(ga[j], A[j]); mpzFromBig(gb[j], B[j]); mpz_mul(gr[j], ga[j], gb[j]);
            bool okJ = limbEq(out[j], cout[j]) && mpzEqBig(out[j], gr[j]);
            if (!okJ) {
                ++bad;
                size_t na = A[j].d.size(), nb = B[j].d.size();
                size_t no = out[j].d.size(), nc = cout[j].d.size();
                size_t mm = no < nc ? no : nc;
                size_t diff = mm;
                for (size_t i = 0; i < mm; ++i) if (out[j].d[i] != cout[j].d[i]) { diff = i; break; }
                printf("EDGE_FAIL j=%d la=%zu lb=%zu ngpu=%zu ncpu=%zu firstDiff=%zu\n",
                       j, na, nb, no, nc, diff);
            }
        }
        for (int j = 0; j < jobs; ++j) { mpz_clear(ga[j]); mpz_clear(gb[j]); mpz_clear(gr[j]); }
        if (bad || got != jobs) {
            fail += bad ? bad : 1;
            printf("FAIL|BATCH_EDGE|jobs=%d|bad=%d|got=%d\n", jobs, bad, got);
        }
    }
    printf("=== CORRECTNESS === total=%d fail=%d fallback=%d\n", total, fail, fallback);

    // ---------- track 1: single-call latency ----------
    printf("=== SINGLE-CALL LATENCY (ms, min of reps; full H2D+kernel+D2H) ===\n");
    size_t digits[] = {20000, 50000, 100000};
    for (size_t k = 0; k < sizeof(digits)/sizeof(digits[0]); ++k) {
        BigInt A(rndDigits(digits[k], 3103 + k));
        BigInt B(rndDigits(digits[k], 4103 + k));
        { BigInt R; Gpu::Mul(A, B, R); }  // warmup
        int reps = 3;
        double tG = 1e30, tC = 1e30, tM = 1e30;
        for (int r = 0; r < reps; ++r) {
            BigInt R;
            auto t0 = std::chrono::steady_clock::now();
            bool ok = Gpu::Mul(A, B, R);
            auto t1 = std::chrono::steady_clock::now();
            if (ok) { double v = ms(t0, t1); if (v < tG) tG = v; }
            t0 = std::chrono::steady_clock::now();
            BigInt Rc = mul(A, B);
            t1 = std::chrono::steady_clock::now();
            { double v = ms(t0, t1); if (v < tC) tC = v; }
            mpz_t ga, gb, gr; mpz_init(ga); mpz_init(gb); mpz_init(gr);
            mpzFromBig(ga, A); mpzFromBig(gb, B);
            t0 = std::chrono::steady_clock::now();
            mpz_mul(gr, ga, gb);
            t1 = std::chrono::steady_clock::now();
            { double v = ms(t0, t1); if (v < tM) tM = v; }
            mpz_clear(ga); mpz_clear(gb); mpz_clear(gr);
        }
        if (tG < 1e29)
            printf("digits=%zu | cpu=%.3f | gmp=%.3f | gpu=%.3f | cpu/gpu=%.2f | gmp/gpu=%.2f | fallback=0\n",
                   digits[k], tC, tM, tG, tC / tG, tM / tG);
        else
            printf("digits=%zu | cpu=%.3f | gmp=%.3f | gpu=fallback_cpu | cpu/gpu=0.00 | gmp/gpu=0.00 | fallback=1\n",
                   digits[k], tC, tM);
    }

    // ---------- track 2: batch throughput ----------
    printf("=== BATCH THROUGHPUT (jobs independent mul, 50000 digits) ===\n");
    size_t bdigits = 50000;
    int jobsList[] = {8, 16, 32, 64};
    for (int ji = 0; ji < 4; ++ji) {
        int jobs = jobsList[ji];
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            A.push_back(BigInt(rndDigits(bdigits, 5103 + j)));
            B.push_back(BigInt(rndDigits(bdigits, 6103 + j)));
        }
        { std::vector<BigInt> w; Gpu::MulBatch(A, B, w); }  // warmup
        double tGb = 1e30, tCb = 1e30, tMb = 1e30;
        int got = 0, batchBad = 0;
        std::vector<BigInt> out, cout(jobs);
        std::vector<mpz_t> ga(jobs), gb(jobs), gr(jobs);
        for (int j = 0; j < jobs; ++j) {
            mpz_init(ga[j]); mpz_init(gb[j]); mpz_init(gr[j]);
            mpzFromBig(ga[j], A[j]); mpzFromBig(gb[j], B[j]);
        }
        for (int rep = 0; rep < 3; ++rep) {
            std::vector<BigInt> rout;
            auto t0 = std::chrono::steady_clock::now();
            got = Gpu::MulBatch(A, B, rout);
            auto t1 = std::chrono::steady_clock::now();
            double v = ms(t0, t1); if (v < tGb) tGb = v;
            if (rep == 0) out = rout;

            t0 = std::chrono::steady_clock::now();
            for (int j = 0; j < jobs; ++j) cout[j] = mul(A[j], B[j]);
            t1 = std::chrono::steady_clock::now();
            v = ms(t0, t1); if (v < tCb) tCb = v;

            t0 = std::chrono::steady_clock::now();
            for (int j = 0; j < jobs; ++j) mpz_mul(gr[j], ga[j], gb[j]);
            t1 = std::chrono::steady_clock::now();
            v = ms(t0, t1); if (v < tMb) tMb = v;
        }
        for (int j = 0; j < jobs; ++j) if (!limbEq(out[j], cout[j])) ++batchBad;
        if (batchBad) printf("BATCH_MISMATCH jobs=%d bad=%d\n", jobs, batchBad);
        for (int j = 0; j < jobs; ++j) { mpz_clear(ga[j]); mpz_clear(gb[j]); mpz_clear(gr[j]); }

        printf("jobs=%d digits=%zu | cpu=%.3f | gmp=%.3f | gpu=%.3f | cpu/gpu=%.2f | gmp/gpu=%.2f | gpu_ok=%d\n",
               jobs, bdigits, tCb, tMb, tGb, tGb > 0 ? tCb / tGb : 0.0, tGb > 0 ? tMb / tGb : 0.0, got);
    }

    Gpu::Release();
    return fail ? 1 : 0;
}
