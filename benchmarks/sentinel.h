// ============================================================
//  sentinel.h — GMP 长时基线采样与“只测我方库”评测共用的哨兵/时钟
// ------------------------------------------------------------
//  同一份文件、同一份实现，供两侧 harness 同时 #include：
//    - baseline\bench_gmp_base.cpp（纯 GMP 采样）
//    - tools\eval_ours.cpp（只计 native 列 + 正确性校验）
//  哨兵 gj_sentinel_measure() 不依赖 GMP、不依赖 dashu_bin，纯整数依赖链，
//  每次调用做 3 块 × GJ_SENTINEL_ITERS 次迭代：
//    - ns_min  = 3 块中最小块的单次 ns  → 频率/稳态速度指标（对偶发抢占不敏感）
//    - ns_mean = 3 块合计墙钟 / 总迭代 → 抢占/干扰敏感指标（ns_mean/ns_min 越大越脏）
//  跨时段/跨运行的归一化用 ns_min：norm = 项耗时(us) / ns_min。
//  线程 CPU 时间（GetThreadTimes）粒度粗（~ms 级），只用于“整轮”级 cpu_frac：
//    cpu_frac = 本轮线程CPU增量 / 本轮墙钟增量，<0.97 视为该轮被抢占/迁核。
//  改动本文件须两侧同时重编并重新记录 SHA256。
// ============================================================
#ifndef GJ_SENTINEL_H
#define GJ_SENTINEL_H

#include <windows.h>

#ifndef GJ_SENTINEL_ITERS
#define GJ_SENTINEL_ITERS 200000ULL
#endif

static inline double gj_qpc_us() {
    static double us_per_tick = 0.0;
    if (us_per_tick == 0.0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        us_per_tick = 1e6 / (double)f.QuadPart;
    }
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * us_per_tick;
}

static inline double gj_thread_cpu_us() {
    FILETIME c, e, k, u;
    if (!GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u)) return -1.0;
    unsigned long long kk = ((unsigned long long)k.dwHighDateTime << 32) | (unsigned long long)k.dwLowDateTime;
    unsigned long long uu = ((unsigned long long)u.dwHighDateTime << 32) | (unsigned long long)u.dwLowDateTime;
    return (double)(kk + uu) * 0.1; // 100ns tick -> us
}

__attribute__((noinline)) static unsigned long long gj_sentinel_work(unsigned long long n) {
    unsigned long long x = 0x243F6A8885A308D3ULL;
    for (unsigned long long i = 0; i < n; i++)
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
    return x;
}

struct GjSentinel {
    double ns_min;  // 最小块单次 ns
    double ns_mean; // 总墙钟/总迭代 ns
};

__attribute__((noinline)) static GjSentinel gj_sentinel_measure() {
    volatile unsigned long long sink = 0;
    double best = 1e300;
    double wall_tot = 0.0;
    for (int blk = 0; blk < 3; blk++) {
        double w0 = gj_qpc_us();
        unsigned long long r = gj_sentinel_work(GJ_SENTINEL_ITERS);
        sink = sink ^ r;
        double w1 = gj_qpc_us();
        double per = (w1 - w0) * 1000.0 / (double)GJ_SENTINEL_ITERS;
        if (per < best) best = per;
        wall_tot += (w1 - w0);
    }
    GjSentinel o;
    o.ns_min = best;
    o.ns_mean = wall_tot * 1000.0 / (double)(3ULL * GJ_SENTINEL_ITERS);
    return o;
}

#endif // GJ_SENTINEL_H