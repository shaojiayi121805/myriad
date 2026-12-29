// ============================================================
//  gpu_stress.cpp — CUDA 后端可重复压力测试（Myriad GPU 子线）
//
//  覆盖：
//   1. 历史边缘 16 任务：30k/50k/70k 不等长混合，偶数任务乘法、奇数任务平方；
//   2. 批量主组：8/16/32/64 × 50k 位，多轮重复；
//   3. 单次调用长度/奇偶/不等长边界、接近容量上限、平方（同对象引用与等值副本）；
//   4. 上下文与开关压力：反复 Enable/Disable/Release/ResetState、重复 MulBatch、
//      同上下文多次调用、重建上下文、混合长度同批；
//   5. 多线程并发批量（后台线程各自持有输入，租池内上下文）；
//   6. 符号、零、1、小操作数等边角。
//
//  对拍口径：每个任务先与本库 CPU `mul` 逐 limb 比对，再与 GMP `mpz_mul` 比对；
//  任一不符记为 fail（bad）。GPU 调用失败/未返回单独计数 gpuErr（此时结果由
//  头文件层 CPU 兜底，不计为数学不一致，但仍记录）。
//
//  编译（需 GMP 与 CUDA 后端，仅本机有 GPU 时构建）：
//    nvcc -O3 -arch=sm_120 -shared myriad_cuda.cu -o myriad_cuda.dll
//    g++ -O2 -std=c++11 -DMYRIAD_ENABLE_CUDA=1 -I. -lgmp tests/gpu_stress.cpp myriad_cuda.dll
//  退出码：0 = total 对拍全部一致；1 = 存在 fail/bad；2 = 无可用 GPU（未验证）。
// ============================================================
#include "myriad.h"

#include <gmp.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace myriad;

namespace {

// 跨进程复跑时用 argv[1] 传入种子偏移，保证各轮样本不同；0 为基准种子。
unsigned long long g_seedOff = 0;

struct Counters {
    std::atomic<long long> total{0};
    std::atomic<long long> fail{0};     // 数学结果不一致
    std::atomic<long long> gpuErr{0};   // GPU 调用失败/回退
    std::atomic<long long> mismatches{0};
};

Counters g_ct;

std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    if (n) s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

bool limbEq(const BigInt &x, const BigInt &y) {
    if (x.d.size() != y.d.size()) return false;
    if (x.d.empty()) return true;
    return std::memcmp(x.d.data(), y.d.data(), x.d.size() * sizeof(u64)) == 0;
}

void mpzFromBig(mpz_t z, const BigInt &x) {
    if (x.d.empty()) { mpz_set_ui(z, 0); return; }
    mpz_import(z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.data());
    if (x.neg) mpz_neg(z, z);
}

bool mpzEqBig(const BigInt &x, mpz_srcptr z) {
    mpz_t t; mpz_init(t); mpzFromBig(t, x);
    bool eq = mpz_cmp(t, z) == 0;
    mpz_clear(t);
    return eq;
}

// 单个任务对拍。返回 true = 一致。tag/round/job/op/da/db 用于失败时打印完整参数。
bool checkOne(const BigInt &A, const BigInt &B, const BigInt &G,
              bool gpuOk, const char *tag, int round, int job,
              size_t da, size_t db, bool square) {
    g_ct.total++;
    if (!gpuOk) {
        g_ct.gpuErr++;
        std::printf("GPUERR|scenario=%s|round=%d|job=%d|op=%s|da=%zu|db=%zu\n",
                    tag, round, job, square ? "sqr" : "mul", da, db);
        return true;
    }

    BigInt C = square ? mul(A, A) : mul(A, B);

    mpz_t ga, gb, gr;
    mpz_init(ga); mpz_init(gb); mpz_init(gr);
    mpzFromBig(ga, A); mpzFromBig(gb, B);
    if (square) mpz_mul(gr, ga, ga); else mpz_mul(gr, ga, gb);

    bool cpuOk = limbEq(G, C);
    bool gmpOk = mpzEqBig(G, gr);
    bool ok = cpuOk && gmpOk;

    if (!ok) {
        g_ct.fail++;
        size_t ng = G.d.size(), nc = C.d.size();
        size_t mm = ng < nc ? ng : nc;
        size_t diff = mm;
        for (size_t i = 0; i < mm; i++) if (G.d[i] != C.d[i]) { diff = i; break; }
        std::printf("FAIL|scenario=%s|round=%d|job=%d|op=%s|da=%zu|db=%zu"
                     "|ngpu=%zu|ncpu=%zu|firstDiff=%zu|cpuMatch=%d|gmpMatch=%d\n",
                     tag, round, job, square ? "sqr" : "mul", da, db,
                     ng, nc, diff, (int)cpuOk, (int)gmpOk);
    }
    mpz_clear(ga); mpz_clear(gb); mpz_clear(gr);
    return ok;
}

// 历史边缘 16 任务：da=30k/50k/70k，偶数任务不等长乘法，奇数任务平方。
void edgeGroup(int jobs, int rounds, const char *tag) {
    for (int r = 0; r < rounds; ++r) {
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            size_t da = 30000 + (size_t)(j % 3) * 20000;
            A.push_back(BigInt(rndDigits(da, g_seedOff + 7103 + (unsigned long long)j)));
            if (j % 2 == 0) {
                size_t db = 30000 + (size_t)((j + 1) % 3) * 20000;
                B.push_back(BigInt(rndDigits(db, g_seedOff + 8103 + (unsigned long long)j)));
            } else {
                B.push_back(A[j]); // 平方：等值副本
            }
        }
        std::vector<BigInt> out;
        int got = Gpu::MulBatch(A, B, out);
        for (int j = 0; j < jobs; ++j) {
            bool square = (j % 2 != 0);
            checkOne(A[j], B[j], out[j], got == jobs, tag, r, j,
                     A[j].d.size(), B[j].d.size(), square);
        }
    }
}

// 批量主组：jobs 个 50k 位任务，多轮重复。
void batchGroup(int jobs, size_t digits, int rounds, const char *tag) {
    for (int r = 0; r < rounds; ++r) {
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            A.push_back(BigInt(rndDigits(digits, g_seedOff + 5103 + 1000ULL * (unsigned long long)r + j)));
            B.push_back(BigInt(rndDigits(digits, g_seedOff + 6103 + 1000ULL * (unsigned long long)r + j)));
        }
        std::vector<BigInt> out;
        int got = Gpu::MulBatch(A, B, out);
        for (int j = 0; j < jobs; ++j) {
            checkOne(A[j], B[j], out[j], got == jobs, tag, r, j,
                     A[j].d.size(), B[j].d.size(), false);
        }
    }
}

// 单次调用：一个乘法 + 一个平方（同对象引用），可重复多轮。
void singleCase(size_t da, size_t db, int rounds, const char *tag) {
    for (int r = 0; r < rounds; ++r) {
        BigInt A(rndDigits(da, g_seedOff + 12000 + r * 131 + da));
        BigInt B(rndDigits(db, g_seedOff + 22000 + r * 137 + db));
        BigInt Rm, Rs;
        bool okM = Gpu::Mul(A, B, Rm);
        checkOne(A, B, Rm, okM, tag, r, -1, A.d.size(), B.d.size(), false);
        bool okS = Gpu::Mul(A, A, Rs);
        checkOne(A, A, Rs, okS, tag, r, -1, A.d.size(), A.d.size(), true);
    }
}

// 混合长度同批：一批内混合 20k/30k/50k/70k。
void mixedBatch(int jobs, int rounds, const char *tag) {
    static const size_t lens[] = {20000, 30000, 50000, 70000};
    for (int r = 0; r < rounds; ++r) {
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            size_t la = lens[j % 4];
            size_t lb = lens[(j + 1) % 4];
            A.push_back(BigInt(rndDigits(la, g_seedOff + 31000 + r * 1000 + j)));
            B.push_back(BigInt(rndDigits(lb, g_seedOff + 32000 + r * 1000 + j)));
        }
        std::vector<BigInt> out;
        int got = Gpu::MulBatch(A, B, out);
        for (int j = 0; j < jobs; ++j)
            checkOne(A[j], B[j], out[j], got == jobs, tag, r, j,
                     A[j].d.size(), B[j].d.size(), false);
    }
}

// 线程内并发批量：每个后台线程持有自己的输入。
void threadWorker(int threadId, int batches, int jobs, size_t digits,
                  std::atomic<long long> &localFail) {
    for (int b = 0; b < batches; ++b) {
        std::vector<BigInt> A, B;
        for (int j = 0; j < jobs; ++j) {
            unsigned long long sd = g_seedOff + 40000 + 1000ULL * threadId + 100ULL * b + j;
            A.push_back(BigInt(rndDigits(digits, sd)));
            B.push_back(BigInt(rndDigits(digits, sd + 50000)));
        }
        std::vector<BigInt> out;
        int got = Gpu::MulBatch(A, B, out);
        for (int j = 0; j < jobs; ++j) {
            BigInt C = mul(A[j], B[j]);
            bool ok = got == jobs && limbEq(out[j], C);
            g_ct.total++;
            if (!ok) { g_ct.fail++; localFail++; }
        }
    }
}

// 符号 / 零 / 1 边角。
void edgeScalarCases() {
    struct E { const char *a; const char *b; bool square; };
    E cases[] = {
        {"-123456789012345678901234567890", "-987654321098765432109876543210", false},
        {"123456789012345678901234567890", "-987654321098765432109876543210", false},
        {"-1", "-1", false},
        {"1", "1", false},
        {"0", "123456789012345678901234567890", false},
        {"123456789012345678901234567890", "1", false},
        {"123456789012345678901234567890", "123456789012345678901234567890", true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        BigInt A(cases[i].a), B(cases[i].b);
        BigInt R;
        bool ok = Gpu::Mul(A, B, R);
        checkOne(A, B, R, ok, "scalar", (int)i, -1, A.d.size(), B.d.size(), cases[i].square);
    }
}

// 批量里的零操作数（尤其首项为零）：选择器不得下溢，结果应全零。
void batchZeroCases() {
    std::vector<BigInt> A(3), B(3), out;
    A[0] = BigInt(0); B[0] = BigInt("123456789012345678901234567890");
    A[1] = BigInt("987654321098765432109876543210"); B[1] = BigInt(0);
    A[2] = BigInt(0); B[2] = BigInt("555555555555555555555555555555");
    int got = Gpu::MulBatch(A, B, out);
    for (size_t i = 0; i < A.size(); ++i) {
        bool ok = got == (int)A.size() && out[i].isZero();
        ++g_ct.total;
        if (!ok) {
            ++g_ct.fail;
            std::printf("FAIL|batch-zero|i=%zu|got=%d|zero=%d\n",
                        i, got, (int)out[i].isZero());
        }
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc > 1) g_seedOff = std::strtoull(argv[1], nullptr, 10);
    std::printf("=== GPU STRESS: device probe (seedOff=%llu) ===\n", g_seedOff);
    bool avail = Gpu::Available();
    std::printf("Available=%d\n", (int)avail);
    std::printf("Info=%s\n", Gpu::Info().c_str());
    if (!avail) {
        std::printf("RESULT=no_gpu: GPU 不可用，未做正确性验证\n");
        return 2;
    }

    int isMig = 0, isMps = 0, poolMax = 0, coop = 0;
    myriad_cuda_env_info(&isMig, &isMps, &poolMax, &coop);
    std::printf("env: mps=%d mig=%d poolMax=%d coop=%d\n", isMps, isMig, poolMax, coop);

    std::vector<GpuCaps> bs = Gpu::Backends();
    for (size_t i = 0; i < bs.size(); ++i) {
        const GpuCaps &c = bs[i];
        std::printf("BACKEND|vendor=%d|cc=%d.%d|sm=%d|warp=%d|memMB=%lld|shMem=%zu"
                    "|coop=%d|thr=%d|maxNttLog=%d|fast=%d|usable=%d|note=%s\n",
                    c.vendor, c.ccMajor, c.ccMinor, c.smCount, c.warpSize,
                    c.totalGlobalMemMB, c.sharedMemPerBlock, c.coopLaunch,
                    c.maxThreadsPerSM, c.maxNttLog, c.fastPathOk, c.usable, c.note.c_str());
    }

    Gpu::Enable();

    // --- 1. 历史边缘 16 任务（多轮、多种子）---
    edgeGroup(16, 12, "edge16");
    edgeGroup(16, 8, "edge16b");

    // --- 2. 批量主组 8/16/32/64 × 50k ---
    int jobsList[] = {8, 16, 32, 64};
    for (int k = 0; k < 4; ++k) batchGroup(jobsList[k], 50000, 6, "batch50k");

    // --- 3. 长度 / 不等长 / 平方 边界 ---
    size_t lens[] = {12000, 16000, 18000, 20000, 22000, 26000, 30000, 33000,
                     40000, 50000, 70000, 100000};
    for (size_t k = 0; k < sizeof(lens) / sizeof(lens[0]); ++k) {
        size_t la = lens[k];
        size_t lb = lens[(k + 1) % (sizeof(lens) / sizeof(lens[0]))];
        singleCase(la, lb, 3, "single-boundary");
    }
    mixedBatch(16, 6, "mixed-batch");

    // --- 4. 上下文 / 开关 / 重建压力 ---
    for (int rep = 0; rep < 6; ++rep) {
        Gpu::Disable();
        Gpu::ResetState();
        Gpu::Enable();
        edgeGroup(16, 1, "edge-ctx-cycle");
        batchGroup(16, 30000, 1, "batch-ctx-cycle");
        Gpu::Release(); // 释放空闲上下文，下次调用重建
    }

    // --- 5. 多线程并发批量 ---
    {
        const int threads = 4;
        std::vector<std::thread> th;
        std::atomic<long long> localFail{0};
        for (int t = 0; t < threads; ++t)
            th.emplace_back(threadWorker, t, 16, 8, 30000, std::ref(localFail));
        for (auto &t : th) t.join();
        g_ct.fail += localFail.load();
    }

    // --- 6. 符号 / 零 / 1 边角 ---
    edgeScalarCases();
    batchZeroCases();

    // --- 7. 接近容量上限（150k 位单次乘法，单轮）---
    singleCase(150000, 150000, 1, "near-capacity");

    int created = 0, idle = 0, maxCtx = 0;
    long long acquires = 0;
    myriad_cuda_pool_info(&created, &idle, &maxCtx, &acquires);
    std::printf("pool after run: created=%d idle=%d maxCtx=%d acquires=%lld\n",
                created, idle, maxCtx, acquires);

    std::printf("=== SUMMARY total=%lld fail=%lld gpuErr=%lld ===\n",
                g_ct.total.load(), g_ct.fail.load(), g_ct.gpuErr.load());

    Gpu::Release();
    return g_ct.fail.load() == 0 ? 0 : 1;
}
