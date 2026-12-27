// bench_arm_neon.cpp — 可移植 limb 原语微基准（x86/ARM 均可编译运行）
//
// 用法：
//   程序单次运行只测量当前进程分派到的后端；对比 scalar vs neon 时分别用
//   MYRIAD_FORCE_BACKEND=scalar 与 auto/neon 启动两个进程（CI 已接入）。
// 输出（每行一条，便于日志检索）：
//   ARM_NEON_BENCH|op=...|backend=...|n=...|us=...
//
// 注意：本基准只测 limb 级原语与小型 schoolbook 乘法；不代表高层 BigInt 吞吐。
// 计时用 std::chrono::steady_clock；QEMU/仿真器上的数字不能代表真机性能。
#include "myriad.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using u64 = myriad::u64;
using u128 = myriad::u128;

static u64 rngState = 0x2443423423423423ULL;
static u64 nextRand() {
    rngState ^= rngState << 7;
    rngState ^= rngState >> 9;
    return rngState * 0x2545F4914F6CDD1DULL;
}

static double usec(std::chrono::steady_clock::time_point s,
                   std::chrono::steady_clock::time_point e) {
    return std::chrono::duration<double, std::micro>(e - s).count();
}

template <class F>
static void bench(const char *op, size_t n, int reps, F fn) {
    std::vector<u64> a(n + 2), b(n + 2), r(n + 2);
    for (size_t i = 0; i < n; i++) { a[i] = nextRand(); b[i] = nextRand(); }
    // 预热一次，避免冷启动/页账计入。
    fn(r.data(), a.data(), b.data(), n);
    auto s = std::chrono::steady_clock::now();
    for (int k = 0; k < reps; k++) fn(r.data(), a.data(), b.data(), n);
    auto e = std::chrono::steady_clock::now();
    std::printf("ARM_NEON_BENCH|op=%s|backend=%s|n=%zu|reps=%d|us=%.1f\n",
                op, gjcpu::backendName(), n, reps, usec(s, e));
}

int main() {
    const char *envN = std::getenv("MYRIAD_BENCH_N");
    size_t N = envN ? (size_t)std::strtoull(envN, nullptr, 10) : 100000;
    if (N < 2) N = 2;
    const int reps = 20;
    std::printf("bench arm-neon primitives: arch=%s backend=%s n=%zu reps=%d\n",
                myriad::tuning::cpuArch(), gjcpu::backendName(), N, reps);

    bench("add",  N, reps, [](u64 *r, const u64 *a, const u64 *b, size_t n) {
        myriad::myriad_add_n_fast(r, a, b, n);
    });
    bench("sub",  N, reps, [](u64 *r, const u64 *a, const u64 *b, size_t n) {
        myriad::myriad_sub_n_fast(r, a, b, n);
    });
    bench("xor",   N, reps, [](u64 *r, const u64 *a, const u64 *b, size_t n) {
        myriad::myriad_xor_bits(r, a, b, n);
    });
    bench("shl",   N, reps, [](u64 *r, const u64 *a, const u64 *b, size_t n) {
        (void)b; myriad::myriad_shl_bits_fast(r, a, n, 13);
    });
    bench("shr",   N, reps, [](u64 *r, const u64 *a, const u64 *b, size_t n) {
        (void)b; myriad::myriad_shr_bits_fast(r, a, n, 13);
    });

    // schoolbook 乘法：4k / 16k limb（64k 仅在 MYRIAD_BENCH_BIG=1 时跑，控制 CI 时长）。
    const size_t mulSizes[] = {4096, 16384, 65536};
    for (size_t mi = 0; mi < sizeof(mulSizes) / sizeof(mulSizes[0]); mi++) {
        size_t mn = mulSizes[mi];
        if (mn > 16384 && !std::getenv("MYRIAD_BENCH_BIG")) continue;
        if (mn > N * 2) continue;
        std::vector<u64> a(mn), b(mn), r(mn * 2, 0);
        for (size_t i = 0; i < mn; i++) { a[i] = nextRand(); b[i] = nextRand(); }
        const int mrep = 2;
        myriad::myriad_mul_basecase(r.data(), a.data(), mn, b.data(), mn);
        auto s = std::chrono::steady_clock::now();
        for (int k = 0; k < mrep; k++) {
            std::memset(r.data(), 0, mn * 2 * sizeof(u64));
            myriad::myriad_mul_basecase(r.data(), a.data(), mn, b.data(), mn);
        }
        auto e = std::chrono::steady_clock::now();
        std::printf("ARM_NEON_BENCH|op=mul_basecase|backend=%s|n=%zu|reps=%d|us=%.1f\n",
                    gjcpu::backendName(), mn, mrep, usec(s, e));
    }
    return 0;
}
