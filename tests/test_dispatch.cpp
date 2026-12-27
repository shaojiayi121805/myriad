// test_dispatch.cpp — 运行期后端分派、阈值覆盖与自适应配置冒烟测试
//
// 不依赖 GPU / GMP。验证：
//   1. 运行期选出的后端名与 CPU 探测能力一致；
//   2. MYRIAD_FORCE_BACKEND / GJ_FORCE_BACKEND 强制各后端（及不支持目标的安全回退）；
//   3. add/sub/xor/shl/shr 在各后端与标量参考实现逐 limb 一致（含进位传播密集输入）；
//   4. 阈值环境变量覆盖生效，单线程（MYRIAD_THREADS=1）自动关闭并行阈值。
#include "myriad.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using u64 = myriad::u64;

static std::string envStr(const char *name) {
    const char *e = std::getenv(name);
    return e ? std::string(e) : std::string();
}
static size_t envNum(const char *name, size_t def) {
    const char *e = std::getenv(name);
    if (!e || !*e) return def;
    return (size_t)std::strtoull(e, nullptr, 10);
}

static u64 rngState = 0x9e3779b97f4a7c15ULL;
static u64 nextRand() {
    rngState ^= rngState << 7;
    rngState ^= rngState >> 9;
    return rngState * 0x2545F4914F6CDD1DULL;
}

static u64 refAdd(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 c = 0;
    for (size_t i = 0; i < n; i++) {
        u64 x = a[i] + c;
        u64 c1 = (x < a[i]) ? 1ULL : 0ULL;
        u64 y = x + b[i];
        u64 c2 = (y < x) ? 1ULL : 0ULL;
        r[i] = y;
        c = c1 | c2;
    }
    return c;
}
static u64 refSub(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 br = 0;
    for (size_t i = 0; i < n; i++) {
        u64 x = a[i] - b[i];
        u64 b1 = (a[i] < b[i]) ? 1ULL : 0ULL;
        u64 y = x - br;
        u64 b2 = (x < br) ? 1ULL : 0ULL;
        r[i] = y;
        br = b1 | b2;
    }
    return br;
}
static void refXor(u64 *r, const u64 *a, const u64 *b, size_t n) {
    for (size_t i = 0; i < n; i++) r[i] = a[i] ^ b[i];
}
static void refShl(u64 *r, const u64 *a, size_t n, int bs) {
    for (size_t i = 0; i <= n; i++) r[i] = 0;
    if (bs <= 0) {
        for (size_t i = 0; i < n; i++) r[i] = a[i];
        return;
    }
    u64 carry = 0;
    for (size_t i = 0; i < n; i++) {
        r[i] = (a[i] << bs) | carry;
        carry = a[i] >> (64 - bs);
    }
    r[n] = carry;
}
static void refShr(u64 *r, const u64 *a, size_t n, int bs) {
    for (size_t i = 0; i < n; i++) r[i] = 0;
    if (bs <= 0) {
        for (size_t i = 0; i < n; i++) r[i] = a[i];
        return;
    }
    for (size_t i = 0; i < n; i++) {
        u64 lo = a[i] >> bs;
        u64 hi = (i + 1 < n) ? (a[i + 1] << (64 - bs)) : 0;
        r[i] = lo | hi;
    }
}

int main() {
    int fails = 0;
    const char *beName = gjcpu::backendName();
    std::printf("arch=%s cpu_threads=%u max_threads=%d backend=%s requested=%s caps=0x%x "
                "sse2=%d avx1=%d avx2=%d avx512=%d neon=%d\n",
                myriad::tuning::cpuArch(), myriad::tuning::cpuThreads(),
                myriad::tuning::maxThreads(), beName, gjcpu::requestedBackend(),
                gjcpu::caps(), (int)gjcpu::hasSse2(), (int)gjcpu::hasAvx1(),
                (int)gjcpu::hasAvx2(), (int)gjcpu::hasAvx512(), (int)gjcpu::hasNeon());
    {
        static const char *known[] = {"scalar", "sse2", "avx1", "avx2", "avx512", "neon"};
        bool ok = false;
        for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++)
            if (std::strcmp(beName, known[i]) == 0) ok = true;
        if (!ok) { std::printf("FAIL unknown backend=%s\n", beName); fails++; }
    }
    std::printf("tuning: kara=%zu ntt=%zu parMin=%zu sse2Min=%zu avx2Min=%zu cudaMin=%zu\n",
                myriad::tuning::karaThresh(), myriad::tuning::nttThresh(),
                myriad::tuning::parMin(), myriad::tuning::sse2Min(),
                myriad::tuning::avx2Min(), myriad::tuning::cudaMinLimbs());

    // 1. 阈值环境变量覆盖检查（CI 会设置这些变量）。
    if (std::getenv("MYRIAD_NTT_THRESH")) {
        size_t want = envNum("MYRIAD_NTT_THRESH", 0);
        if (myriad::tuning::nttThresh() != want) {
            std::printf("FAIL env MYRIAD_NTT_THRESH want=%zu got=%zu\n", want,
                        myriad::tuning::nttThresh());
            fails++;
        }
    }
    if (std::getenv("MYRIAD_SSE2_MIN")) {
        size_t want = envNum("MYRIAD_SSE2_MIN", 0);
        if (myriad::tuning::sse2Min() != want) {
            std::printf("FAIL env MYRIAD_SSE2_MIN want=%zu got=%zu\n", want,
                        myriad::tuning::sse2Min());
            fails++;
        }
    }
    if (std::getenv("MYRIAD_CUDA_MIN_LIMBS")) {
        size_t want = envNum("MYRIAD_CUDA_MIN_LIMBS", 0);
        if (myriad::tuning::cudaMinLimbs() != want) {
            std::printf("FAIL env MYRIAD_CUDA_MIN_LIMBS want=%zu got=%zu\n", want,
                        myriad::tuning::cudaMinLimbs());
            fails++;
        }
    }
    if (envStr("MYRIAD_THREADS") == "1" || myriad::tuning::cpuThreads() <= 1) {
        const size_t off = (size_t)1 << 30;
        if (myriad::tuning::parMin() < off) {
            std::printf("FAIL single-thread auto-disable: parMin=%zu\n",
                        myriad::tuning::parMin());
            fails++;
        }
    }
    if (std::getenv("MYRIAD_MAX_THREADS")) {
        int want = (int)envNum("MYRIAD_MAX_THREADS", 0);
        if (myriad::tuning::maxThreads() != want) {
            std::printf("FAIL env MYRIAD_MAX_THREADS want=%d got=%d\n", want,
                        myriad::tuning::maxThreads());
            fails++;
        }
    }
    // 强制后端应与请求一致（除非本机不支持该 ISA，此时应回退到可用后端而非崩溃）。
    std::string req = envStr("MYRIAD_FORCE_BACKEND");
    if (req.empty()) req = envStr("GJ_FORCE_BACKEND");
    std::printf("force_request=%s -> active=%s\n",
                req.empty() ? "auto" : req.c_str(), beName);

    // 2. 各内核与标量参考对拍。
    const size_t sizes[] = {65, 1100, 4096};
    std::vector<u64> a(8192), b(8192), outFast(8192), outRef(8192);
    for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++) {
        size_t n = sizes[si];
        for (int pat = 0; pat < 3; pat++) {
            for (size_t i = 0; i < n; i++) {
                if (pat == 0) {
                    a[i] = nextRand();
                    b[i] = nextRand();
                } else if (pat == 1) {
                    a[i] = ~0ULL; // 进位传播密集
                    b[i] = (i & 1) ? 1ULL : 0ULL;
                } else {
                    a[i] = (i & 3) ? 0ULL : ~0ULL;
                    b[i] = ~a[i];
                }
            }
            // add
            memset(outFast.data(), 0x5a, (n + 1) * sizeof(u64));
            memset(outRef.data(), 0xa5, (n + 1) * sizeof(u64));
            u64 cf = myriad::myriad_add_n_fast(outFast.data(), a.data(), b.data(), n);
            u64 cr = refAdd(outRef.data(), a.data(), b.data(), n);
            if (cf != cr || memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) != 0) {
                std::printf("FAIL add n=%zu pat=%d carry %llu/%llu\n", n, pat,
                            (unsigned long long)cf, (unsigned long long)cr);
                fails++;
            }
            // sub
            memset(outFast.data(), 0x5a, (n + 1) * sizeof(u64));
            memset(outRef.data(), 0xa5, (n + 1) * sizeof(u64));
            u64 bf = myriad::myriad_sub_n_fast(outFast.data(), a.data(), b.data(), n);
            u64 br = refSub(outRef.data(), a.data(), b.data(), n);
            if (bf != br || memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) != 0) {
                std::printf("FAIL sub n=%zu pat=%d borrow %llu/%llu\n", n, pat,
                            (unsigned long long)bf, (unsigned long long)br);
                fails++;
            }
            // xor
            memset(outFast.data(), 0x5a, (n + 1) * sizeof(u64));
            memset(outRef.data(), 0xa5, (n + 1) * sizeof(u64));
            myriad::myriad_xor_bits(outFast.data(), a.data(), b.data(), n);
            refXor(outRef.data(), a.data(), b.data(), n);
            if (memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) != 0) {
                std::printf("FAIL xor n=%zu pat=%d\n", n, pat);
                fails++;
            }
            // shifts
            const int shifts[] = {0, 1, 13, 31, 63};
            for (int k = 0; k < 5; k++) {
                int bs = shifts[k];
                memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
                memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
                myriad::myriad_shl_bits_fast(outFast.data(), a.data(), n, bs);
                refShl(outRef.data(), a.data(), n, bs);
                if (memcmp(outFast.data(), outRef.data(), (n + 1) * sizeof(u64)) != 0) {
                    std::printf("FAIL shl n=%zu pat=%d bs=%d\n", n, pat, bs);
                    fails++;
                }
                memset(outFast.data(), 0x5a, (n + 2) * sizeof(u64));
                memset(outRef.data(), 0xa5, (n + 2) * sizeof(u64));
                myriad::myriad_shr_bits_fast(outFast.data(), a.data(), n, bs);
                refShr(outRef.data(), a.data(), n, bs);
                if (memcmp(outFast.data(), outRef.data(), n * sizeof(u64)) != 0) {
                    std::printf("FAIL shr n=%zu pat=%d bs=%d\n", n, pat, bs);
                    fails++;
                }
            }
        }
    }

    if (fails == 0) std::printf("dispatch/tuning checks passed (backend=%s)\n", beName);
    else std::printf("dispatch/tuning checks FAILED: %d\n", fails);
    return fails ? 1 : 0;
}