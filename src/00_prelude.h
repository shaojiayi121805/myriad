// ============================================================
//  myriad.h — Myriad（万象）：任意精度大数单头文件库（C++11）
//
//  本文件由 src/ 下的模块按固定顺序拼接生成（scripts/build_single_header.py）。
//  如需修改源码，请编辑 src/ 模块并重新生成；不要直接手工修改根目录的 myriad.h。
//
//  默认内核使用 base 2^64 limb，并提供三套高层数值接口：
//    - BigInt  : 任意精度整数
//    - BigRat  : 任意精度精确分数（自动约分，分母恒正）
//    - BigFloat: 任意精度十进制浮点（sig * 10^exp10，prec 默认 50）
//  另包含：AVX2 double-FFT / 多素数 NTT、线程池并行、表达式求值、数论与进制转换，
//  以及需显式编译链接的 CUDA 后端（默认关闭）。
//  详细功能与实测数据见仓库 README.md、docs/API.md 与 docs/BENCHMARKS.md。
// ============================================================
#ifndef MYRIAD_BIN_H
#define MYRIAD_BIN_H

#ifndef GJ_AUTO_BASE_DETECT
#define GJ_AUTO_BASE_DETECT 1   // 1: ParseAuto/FromAuto 识别 0b/0x 前缀; 可用宏或运行时开关调整
#endif

// ---- Shared TLS slot（平台相关线程局部存储）----
#include <new>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif
#ifndef GJ_TLS_SLOT_DEFINED
#define GJ_TLS_SLOT_DEFINED
template<class T>
struct GjTlsSlot {
#if defined(_WIN32)
    struct Box {
        DWORD key;
        T obj{};
        explicit Box(DWORD k) : key(k) {}
    };
    DWORD key;
    static VOID WINAPI callback(PVOID p) {
        Box *b = (Box*)p;
        if (b) {
            FlsSetValue(b->key, nullptr);
            delete b;
        }
    }
    GjTlsSlot() : key(FlsAlloc(&GjTlsSlot::callback)) {}
    T &get() {
        void *p = FlsGetValue(key);
        if (!p) {
            Box *b = new Box(key);
            if (!FlsSetValue(key, b)) {
                delete b;
                throw std::bad_alloc();
            }
            p = b;
        }
        return ((Box*)p)->obj;
    }
#else
    pthread_key_t key;
    static void destroy(void *p) { delete (T*)p; }
    GjTlsSlot() {
        if (pthread_key_create(&key, &GjTlsSlot::destroy) != 0)
            throw std::bad_alloc();
    }
    T &get() {
        void *p = pthread_getspecific(key);
        if (!p) {
            p = new T();
            if (pthread_setspecific(key, p) != 0) {
                delete (T*)p;
                throw std::bad_alloc();
            }
        }
        return *(T*)p;
    }
#endif
};
#endif

// ---- 运行期线程数目标（env MYRIAD_THREADS；<=0 = 硬件并发；未设置时与历史行为一致）----
#include <thread>
#include <cstdlib>
inline int gjThreadTarget() {
    static int target = -1;
    if (target < 0) {
        unsigned hc = std::thread::hardware_concurrency();
        if (hc == 0) hc = 1;
        long v = 0;
        const char *e = std::getenv("MYRIAD_THREADS");
        if (e && *e) v = std::strtol(e, nullptr, 10);
        if (v <= 0) v = (long)hc;
        if (v > (long)hc) v = (long)hc;
        if (v < 1) v = 1;
        target = (int)v;
    }
    return target;
}


// ============================================================
// 二进制内核：base 2^64 little-endian limb + 符号位
// ============================================================
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <deque>
#include <atomic>
#include <chrono>
#include <new>
#include <type_traits>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

// ---- GJ_PORT_P3: 跨平台线程/核/暂停/亲和性/对齐与 64x64->128 封装 ----
#include <cstddef>
#if defined(__linux__)
#include <sched.h>
#endif
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#endif
typedef uint64_t GjCpuMask;
inline unsigned gjHardwareThreads() {
    unsigned hc = std::thread::hardware_concurrency();
    return hc ? hc : 1u;
}
inline void gjCpuPause() {
#if (defined(__x86_64__) || defined(__i386__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("pause");
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    _mm_pause();
#elif defined(__aarch64__) || defined(_M_ARM64)
    __asm__ __volatile__("yield");
#else
    std::this_thread::yield();
#endif
}
inline bool gjPinCurrentThread(GjCpuMask mask) {
#if defined(_WIN32)
    if (!mask) return false;
    return SetThreadAffinityMask(GetCurrentThread(), (GjCpuMask)mask) != 0;
#elif defined(__linux__)
    if (!mask || sizeof(cpu_set_t) * 8 < 64) return false;
    cpu_set_t set; CPU_ZERO(&set);
    for (int b = 0; b < 64; b++) if (mask & (1ULL << b)) CPU_SET(b, &set);
    return sched_setaffinity(0, sizeof(set), &set) == 0;
#else
    (void)mask; return false; // macOS/BSD 等无公开绑核接口：安全回退不绑核
#endif
}
namespace gjport {
typedef uint64_t u64;
inline u64 mul128(u64 a, u64 b, u64 &hi) {
#if defined(_MSC_VER) && defined(_M_X64)
    return _umul128(a, b, &hi);
#else
    unsigned __int128 p = (unsigned __int128)a * b;
    hi = (u64)(p >> 64);
    return (u64)p;
#endif
}
inline u64 addCarry(u64 a, u64 b, u64 cin, u64 &sum) {
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    return _addcarry_u64((unsigned char)cin, a, b, (unsigned __int64*)&sum);
#else
    unsigned __int128 s = (unsigned __int128)a + b + cin;
    sum = (u64)s;
    return (u64)(s >> 64);
#endif
}
inline void *alignedAlloc(size_t size, size_t align) {
    if (align < sizeof(void*)) align = sizeof(void*);
#if defined(_WIN32)
    return _aligned_malloc(size, align);
#else
    void *p = nullptr;
    if (posix_memalign(&p, align, size) != 0) return nullptr;
    return p;
#endif
}
inline void alignedFree(void *p) {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
} // namespace gjport

// ---- GJ_PORT_P3: 线程本地块缓存；随线程退出通过 GjTlsSlot 回收 ----
// 旧实现把 GjAlloc 缓存链表指针放在 TEB TlsSlots 直读槽中，线程退出时没有
// 清理回调：每退出一个 worker 线程就永久泄漏最多 4 个已缓存块（24h soak 中
// 线程反复创建/退出会造成明显 WS 增长）。改为 FLS/pthread key 持有缓存头，
// 线程退出回调中逐块释放。
struct GjAllocHdr { size_t bytes; size_t pad; };
struct GjAllocCache {
    GjAllocHdr *head = nullptr;
    bool dead = false;
    // 小对象精确尺寸桶：8..128 字节、8 字节步长，共 16 档。
    // 仅用于快速分配/释放；其他尺寸仍走原来的 head 链表。
    static const int NCLASS = 16;
    GjAllocHdr *bkt[NCLASS] = {};
    unsigned char bcnt[NCLASS] = {};
    static int cls(size_t bytes) {
        if (bytes >= 8 && bytes <= 128 && (bytes & 7) == 0) return (int)(bytes >> 3) - 1;
        return -1;
    }
    void release() {
        GjAllocHdr *h = head;
        head = nullptr;
        while (h) {
            GjAllocHdr *nxt = (GjAllocHdr*)h->pad;
            ::operator delete((void*)h);
            h = nxt;
        }
        for (int i = 0; i < NCLASS; i++) {
            h = bkt[i]; bkt[i] = nullptr; bcnt[i] = 0;
            while (h) {
                GjAllocHdr *nxt = (GjAllocHdr*)h->pad;
                ::operator delete((void*)h);
                h = nxt;
            }
        }
    }
#if defined(_WIN32)
    static VOID WINAPI flsCallback(PVOID p) {
        GjAllocCache *c = (GjAllocCache*)p;
        if (c) { c->release(); c->dead = true; }
    }
#else
    static void pthreadCallback(void *p) {
        GjAllocCache *c = (GjAllocCache*)p;
        if (c) { c->release(); c->dead = true; }
    }
#endif
};
#if defined(_WIN64) && (defined(__x86_64__) || defined(__amd64__)) && defined(__GNUC__)
static inline DWORD gjallocTlsIndex() {
    static const DWORD idx = (DWORD)TlsAlloc();
    return idx;
}
static inline void *gjallocTlsGetRaw() {
    DWORD idx = gjallocTlsIndex();
    if (idx >= 64) return nullptr;
    void *r;
    __asm__("movq %%gs:0x1480(,%1,8), %0" : "=r"(r) : "r"((unsigned long long)idx));
    return r;
}
static inline void gjallocTlsSetRaw(void *p) {
    DWORD idx = gjallocTlsIndex();
    if (idx >= 64) return;
    __asm__("movq %0, %%gs:0x1480(,%1,8)" :: "r"(p), "r"((unsigned long long)idx) : "memory");
}
#endif
inline GjAllocCache &gjallocCache() {
#if defined(_WIN64) && (defined(__x86_64__) || defined(__amd64__)) && defined(__GNUC__)
    if (gjallocTlsIndex() < 64) {
        void *p = gjallocTlsGetRaw();
        if (!p) {
            GjAllocCache *c = new GjAllocCache();
            gjallocTlsSetRaw(c);
            static const DWORD key = FlsAlloc(&GjAllocCache::flsCallback);
            if (key != FLS_OUT_OF_INDEXES) FlsSetValue(key, c);
            p = c;
        }
        return *(GjAllocCache*)p;
    }
    static GjTlsSlot<GjAllocCache> fallback;
    return fallback.get();
#elif defined(_WIN32)
    // Keep the box alive after the callback (dead=true) so any deallocate from a
    // later FLS destructor bypasses the cache instead of creating a fresh,
    // never-cleaned cache.  Only one tiny box per thread is retained.
    static const DWORD key = FlsAlloc(&GjAllocCache::flsCallback);
    void *p = FlsGetValue(key);
    if (!p) {
        GjAllocCache *c = new GjAllocCache();
        if (!FlsSetValue(key, c)) { delete c; throw std::bad_alloc(); }
        p = c;
    }
    return *(GjAllocCache*)p;
#else
    static thread_local GjAllocCache cache;
    return cache;
#endif
}
template<class T>
struct GjAlloc {
    using value_type = T;
    GjAlloc() noexcept {}
    template<class U> GjAlloc(const GjAlloc<U>&) noexcept {}
    T *allocate(size_t n) {
        if (n > (size_t)-1 / sizeof(T)) throw std::bad_array_new_length();
        size_t bytes = (n ? n : 1) * sizeof(T);
if (bytes >= 8) {
            // 线程本地缓存：小对象优先走 O(1) 精确桶，其余尺寸走原 head 链表。
            GjAllocCache &cache = gjallocCache();
            int bc = GjAllocCache::cls(bytes);
            if (!cache.dead && bc >= 0) {
                GjAllocHdr *h = cache.bkt[bc];
                if (h) {
                    cache.bkt[bc] = (GjAllocHdr*)h->pad;
                    cache.bcnt[bc]--;
                    h->pad = 0;
                    return (T*)(h + 1);
                }
            } else if (!cache.dead) {
                GjAllocHdr *head = cache.head;
                GjAllocHdr *prev = nullptr, *bestPrev = nullptr, *best = nullptr;
                GjAllocHdr *cur = head;
                int steps = 0;
                while (cur && steps < 4) {
                    GjAllocHdr *nxt = (GjAllocHdr*)cur->pad;
                    if (cur->bytes >= bytes && (!best || cur->bytes < best->bytes)) {
                        best = cur; bestPrev = prev;
                        if (cur->bytes == bytes) break; // 精确匹配直接取走，不再扫描链表
                    }
                    prev = cur; cur = nxt; steps++;
                }
                if (best) {
                    if (bestPrev) bestPrev->pad = (size_t)((GjAllocHdr*)best->pad);
                    else cache.head = (GjAllocHdr*)best->pad;
                    best->pad = 0;
                    return (T*)(best + 1);
                }
            }
        }
        GjAllocHdr *h = (GjAllocHdr*)::operator new(sizeof(GjAllocHdr) + bytes);
        h->bytes = bytes; h->pad = 0;
        return (T*)(h + 1);
    }
    void deallocate(T *p, size_t) noexcept {
        if (!p) return;
        GjAllocHdr *h = ((GjAllocHdr*)p) - 1;
if (h->bytes >= 8 && h->bytes <= (1u << 20)) {
            GjAllocCache &cache = gjallocCache();
            if (!cache.dead) {
                int bc = GjAllocCache::cls(h->bytes);
                if (bc >= 0) {
                    if (cache.bcnt[bc] < 4) {
                        h->pad = (size_t)cache.bkt[bc];
                        cache.bkt[bc] = h;
                        cache.bcnt[bc]++;
                        return;
                    }
                    ::operator delete((void*)h);
                    return;
                }
                GjAllocHdr *head = cache.head;
            GjAllocHdr *cur = head;
            int cnt = 0;
            // 最多缓存 4 块（每块 <= 1 MiB，总计 <= 4 MiB）；满时淘汰最旧块，把新释放的块放入链表头
            // 保证分配与释放走同一大小起始的块链表，避免扫描开销
            while (cur && cnt < 4) { cnt++; cur = (GjAllocHdr*)cur->pad; }
            if (cnt >= 4) {
                GjAllocHdr *prev = nullptr, *node = head;
                for (int i = 0; i < 3 && node; i++) { prev = node; node = (GjAllocHdr*)node->pad; }
                if (prev && node) {
                    prev->pad = 0;
                    ::operator delete((void*)node);
                }
            }
            h->pad = (size_t)head;
            cache.head = h;
            return;
            }
        }
        ::operator delete((void*)h);
    }
    template<class U, class... Args>
    typename std::enable_if<sizeof...(Args) == 0>::type construct(U *p) {
        ::new((void*)p) U;
    }
    template<class U, class F, class... R>
    void construct(U *p, F &&f, R &&... r) {
        ::new((void*)p) U(std::forward<F>(f), std::forward<R>(r)...);
    }
    template<class U> void destroy(U *p) { p->~U(); }
    bool operator==(const GjAlloc&) const noexcept { return true; }
    bool operator!=(const GjAlloc&) const noexcept { return false; }
};
using GjVec = std::vector<uint64_t, GjAlloc<uint64_t>>;

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3,unroll-loops")
#endif

// GJ_PORT_P0/P1: 基线不再全局抬到 AVX2；运行期按 CPUID/XGETBV 选特化核。
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#include <cpuid.h>
#endif
#if defined(__x86_64__) && defined(__GNUC__) && defined(_WIN32) && !defined(GJ_DISABLE_WIN_ASM)
#define GJ_WIN64_GNU_ASM 1
#else
#define GJ_WIN64_GNU_ASM 0
#endif
namespace gjcpu {
// 能力位图（保留 r7/r8 位序，新增高位）:
// bit0 AVX1/OSXSAVE-YMM, bit1 AVX2, bit2 BMI2, bit3 ADX, bit4 SSE2, bit5 AVX512F+OS-ZMM,
// bit6 ARM64 NEON
enum Cap : unsigned {
    CAP_AVX1 = 1u << 0, CAP_AVX2 = 1u << 1, CAP_BMI2 = 1u << 2, CAP_ADX = 1u << 3,
    CAP_SSE2 = 1u << 4, CAP_AVX512F = 1u << 5, CAP_NEON = 1u << 6,
    CAP_ALL_SIMD = CAP_AVX1 | CAP_AVX2 | CAP_SSE2 | CAP_AVX512F | CAP_NEON
};
enum BackendId { BE_SCALAR = 0, BE_SSE2 = 1, BE_AVX1 = 2, BE_AVX2 = 3, BE_AVX512 = 4, BE_NEON = 5 };
struct BackendDesc { int id; const char *name; unsigned need; };
inline const BackendDesc *backendTable(size_t &count) {
    static const BackendDesc tab[] = {
        {BE_SCALAR, "scalar", 0},
        {BE_SSE2,   "sse2",   CAP_SSE2},
        {BE_AVX1,   "avx1",   CAP_AVX1 | CAP_SSE2},
        {BE_AVX2,   "avx2",   CAP_AVX2 | CAP_AVX1 | CAP_SSE2},
        {BE_AVX512, "avx512", CAP_AVX512F | CAP_AVX2 | CAP_AVX1 | CAP_SSE2},
        {BE_NEON,   "neon",   CAP_NEON}
    };
    count = sizeof(tab) / sizeof(tab[0]);
    return tab;
}
inline unsigned detectMask() {
    unsigned m = 0;
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    unsigned eax = 0, ebx = 0, ecx = 0, edx = 0;
    __asm__ __volatile__("cpuid" : "=a"(eax) : "a"(0) : "ebx", "ecx", "edx");
    const unsigned maxLeaf = eax;
    if (maxLeaf < 1) return m;
    __asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1), "c"(0));
    const bool osxsave = ((ecx >> 27) & 1u) != 0;
    const bool avxbit  = ((ecx >> 28) & 1u) != 0;
    const bool sse2bit = ((edx >> 26) & 1u) != 0;
    unsigned long long xcr0 = 0;
    if (osxsave) {
        unsigned lo = 0, hi = 0;
        __asm__ __volatile__("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
        xcr0 = ((unsigned long long)hi << 32) | lo;
    }
    if (sse2bit) m |= CAP_SSE2;
    const bool avxOk = osxsave && avxbit && ((xcr0 & 0x6ULL) == 0x6ULL);
    const bool zmmOk = osxsave && ((xcr0 & 0xE6ULL) == 0xE6ULL);
    if (avxOk) m |= CAP_AVX1;
    if (maxLeaf >= 7) {
        __asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(7), "c"(0));
        if (((ebx >> 5) & 1u) && avxOk) m |= CAP_AVX2;
        if ((ebx >> 8) & 1u) m |= CAP_BMI2;
        if ((ebx >> 19) & 1u) m |= CAP_ADX;
        if (((ebx >> 16) & 1u) && zmmOk) m |= CAP_AVX512F;
    }
#endif
#if defined(__aarch64__) && (defined(__ARM_NEON) || defined(__ARM_NEON__)) && !defined(MYRIAD_DISABLE_NEON)
    // ARMv8/AArch64 上 NEON 为架构强制能力；编译期即可判定，无运行期枚举需求。
    m |= CAP_NEON;
#endif
    return m;
}
inline const char *requestedEnv() {
    static const std::string f = []() -> std::string {
        const char *e = std::getenv("MYRIAD_FORCE_BACKEND");
        if (!e || !*e) e = std::getenv("GJ_FORCE_BACKEND");
        return e ? std::string(e) : std::string();
    }();
    return f.c_str();
}
inline unsigned caps() {
    static const unsigned m = []() {
        unsigned v = detectMask();
        const char *f = requestedEnv();
        if (f && *f && std::strcmp(f, "auto") != 0) {
            if (std::strcmp(f, "scalar") == 0) {
                v = 0;
            } else if (std::strcmp(f, "sse2") == 0) {
                v = (v & CAP_SSE2) ? CAP_SSE2 : 0;
            } else if (std::strcmp(f, "avx1") == 0) {
                unsigned keep = v & (CAP_SSE2 | CAP_AVX1);
                v = ((keep & CAP_AVX1) == CAP_AVX1 && (keep & CAP_SSE2)) ? keep : ((v & CAP_SSE2) ? CAP_SSE2 : 0);
            } else if (std::strcmp(f, "avx2") == 0) {
                unsigned keep = v & (CAP_SSE2 | CAP_AVX1 | CAP_AVX2 | CAP_BMI2 | CAP_ADX);
                if ((keep & (CAP_SSE2 | CAP_AVX1 | CAP_AVX2)) == (CAP_SSE2 | CAP_AVX1 | CAP_AVX2)) v = keep;
                else if ((keep & (CAP_SSE2 | CAP_AVX1)) == (CAP_SSE2 | CAP_AVX1)) v = keep & ~(CAP_AVX2 | CAP_BMI2 | CAP_ADX);
                else v = (keep & CAP_SSE2) ? CAP_SSE2 : 0;
            } else if (std::strcmp(f, "avx512") == 0) {
                // 不支持 AVX512 时保留已探测能力，安全回退到当前最高可用后端
                if (!(v & CAP_AVX512F)) v &= ~CAP_AVX512F;
            } else if (std::strcmp(f, "neon") == 0) {
                // 不支持 NEON 时安全回退到标量（保留探测结果，去除 NEON 位）
                v = (v & CAP_NEON) ? CAP_NEON : 0;
            } else {
                // 非法值：按 auto 处理（保留探测结果）
            }
        }
        return v;
    }();
    return m;
}
inline bool hasSse2() { return (caps() & CAP_SSE2) != 0; }
inline bool hasAvx1() { return (caps() & CAP_AVX1) != 0; }
inline bool hasAvx2() { return (caps() & (CAP_AVX1 | CAP_AVX2)) == (CAP_AVX1 | CAP_AVX2); }
inline bool hasAvx512() { return (caps() & (CAP_AVX512F | CAP_AVX2 | CAP_AVX1 | CAP_SSE2)) == (CAP_AVX512F | CAP_AVX2 | CAP_AVX1 | CAP_SSE2); }
inline bool hasBmi2() { return (caps() & CAP_BMI2) != 0; }
inline bool hasAdx()  { return (caps() & CAP_ADX) != 0; }
inline bool hasNeon() { return (caps() & CAP_NEON) != 0; }
inline int activeBackend() {
    static const int id = []() {
        const unsigned m = caps();
        if ((m & (CAP_AVX512F | CAP_AVX2 | CAP_AVX1 | CAP_SSE2)) == (CAP_AVX512F | CAP_AVX2 | CAP_AVX1 | CAP_SSE2)) return BE_AVX512;
        if ((m & (CAP_AVX1 | CAP_AVX2)) == (CAP_AVX1 | CAP_AVX2)) return BE_AVX2;
        if ((m & CAP_AVX1) && (m & CAP_SSE2)) return BE_AVX1;
        if (m & CAP_SSE2) return BE_SSE2;
        if (m & CAP_NEON) return BE_NEON;
        return BE_SCALAR;
    }();
    return id;
}
inline const char *backendName() {
    static const char *nm = []() {
        size_t n = 0; const BackendDesc *t = backendTable(n);
        int id = activeBackend();
        for (size_t i = 0; i < n; i++) if (t[i].id == id) return t[i].name;
        return "scalar";
    }();
    return nm;
}
inline const char *requestedBackend() {
    static const std::string v = []() {
        const char *f = requestedEnv();
        return (f && *f) ? std::string(f) : std::string("auto");
    }();
    return v.c_str();
}
} // namespace gjcpu

// 集中阈值配置（构建单头时由 scripts/build_single_header.py 内联展开）
#include "../config/myriad_thresholds.h"

// ------------------------------------------------------------
//  CUDA / GPU 并行：按 limb 存，默认不启用
// ------------------------------------------------------------
// MYRIAD_ENABLE_CUDA : 置 1 才把 GPU 接口编译进头文件；此时必须把
//                    myriad_cuda.cu 一起编译（或链接其 obj），
//                    否则链接时会报找不到 myriad_cuda_* 符号。
//                    置 0（默认）时头文件完全不依赖 CUDA 后端。
// 运行时开关 myriad_cuda_g_enabled 默认 0（关闭）：
//                    普通运算（* / sqr / powMod ...）不会走 GPU 自动分流。
//                    需要时用 myriad::Gpu::Enable()（或 SetEnabled(true)）
//                    手动打开；Disable() 则实时切回 CPU。
//                    实际分流门限可用环境变量 MYRIAD_CUDA_MIN_LIMBS 在运行期覆盖（见 src/05_tuning.h）。
// MYRIAD_CUDA_MIN_LIMBS : 自动分流的最小长度（NTT 变换长度 n，u32 字，2 的幂），
//                    默认 16384（约 5 万位十进制）。本机 RTX 5060 实测
//                    （含完整 H2D + kernel + D2H + 主机 CRT）：
//                    2 万位 GPU 0.154 ms / 单核 GMP 0.115 ms（不赢）；
//                    5 万位 0.165 / 0.419 ms；10 万位 0.197 / 0.899 ms；
//                    20 万位 0.483 / 3.037 ms（基线 DLL）。批量吞吐目前
//                    仍弱于公开多槽位实现，详见 docs/BENCHMARKS.md。
// MYRIAD_CUDA_BATCH_MAX : 批量接口默认分批大小上限。
// ------------------------------------------------------------
#ifndef MYRIAD_ENABLE_CUDA
#define MYRIAD_ENABLE_CUDA 0
#endif

#if MYRIAD_ENABLE_CUDA
extern "C" {
int  myriad_cuda_probe(void);
int  myriad_cuda_info(char *name, int nameLen, int *smCount, long long *memMB,
                     int *ccMajor, int *ccMinor, int *maxThreadsPerSM);
int  myriad_cuda_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                    uint64_t *out, int *outLen, int square);
int  myriad_cuda_mul_direct(const uint64_t *a, int la, const uint64_t *b, int lb,
                           uint64_t *out, int *outLen, int square);
int  myriad_cuda_batch_mul(const uint64_t *A, const int *la, const uint64_t *B, const int *lb,
                          int jobs, int lda, int ldb, int n, int square,
                          uint64_t *out, int ldo, int *outLens);
int  myriad_cuda_last_error(void);
void myriad_cuda_release(void);
void myriad_cuda_release_all(void);
int  myriad_cuda_env_info(int *isMig, int *isMps, int *poolMax, int *coopAttr);
int  myriad_cuda_pool_info(int *created, int *idle, int *maxCtx, long long *acquires);
extern int myriad_cuda_g_enabled;
int  myriad_cuda_set_enabled(int on);
int  myriad_cuda_enabled(void);
}
#endif

#if GJ_WIN64_GNU_ASM
#include <immintrin.h>
#endif
