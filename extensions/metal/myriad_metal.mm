/* ============================================================================
 * extensions/metal/myriad_metal.mm
 *
 * Opt-in Apple Metal GPU backend for myriad (multi-vendor GPU registry).
 * Objective-C++ host layer; MSL kernels live in myriad_metal_kernel.metal.
 *
 * ----------------------------------------------------------------------------
 * STATUS: SOURCE-ONLY REFERENCE IMPLEMENTATION.
 * This module was written on a machine WITHOUT macOS/Xcode/Metal toolchain and
 * WITHOUT any Apple GPU. It has NEVER BEEN COMPILED and NEVER BEEN RUN ON REAL
 * HARDWARE. Do NOT trust numerical results until compiled and verified on real
 * hardware. The reported caps always set verified = 0; the host selector
 * (src/86_gpu_adaptive.h) falls back to CPU unless
 * MYRIAD_GPU_ALLOW_UNVERIFIED=1 is explicitly set.
 * ----------------------------------------------------------------------------
 *
 * Real build commands (macOS, Xcode toolchain):
 *   Compile the MSL archive (optional; host can also compile from source):
 *     xcrun -sdk macosx metal -O3 -std=metal2.0 -c \
 *         extensions/metal/myriad_metal_kernel.metal \
 *         -o build/myriad_metal_kernel.air
 *   Compile/link the host:
 *     clang++ -x objective-c++ -O2 -std=c++17 -DMYRIAD_ENABLE_METAL=1 \
 *         -I<path-to-myriad>/extensions/common \
 *         extensions/metal/myriad_metal.mm -o build/myriad \
 *         -framework Metal -framework Foundation
 *
 * Math (mirrors myriad_cuda.cu, legacy per-stage NTT path):
 *   - 64-bit limbs split into two 32-bit words; three-prime NTT convolution:
 *       P1 = 998244353, P2 = 1004535809, P3 = 469762049 (primitive root 3).
 *   - Pointwise multiply, inverse NTT on the GPU; Garner CRT plus the 32-bit
 *     carry chain run on the host.
 *   - Modular multiplies use a 64-bit intermediate (u32*u32 < 2^60).
 *
 * C ABI (see extensions/common/myriad_gpu_backend.h):
 *   int  myriad_metal_caps(MyriadGpuCapsC *out);
 *   int  myriad_metal_set_enabled(int on);
 *   int  myriad_metal_enabled(void);
 *   int  myriad_metal_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
 *                         uint64_t *out, int *outLen, int square);
 *   int  myriad_metal_batch_mul(const uint64_t *a, const int *la,
 *                         const uint64_t *b, const int *lb,
 *                         int jobs, int lda, int ldb, int n, int squareHint,
 *                         uint64_t *out, int ldo, int *outLens);
 *   void myriad_metal_release(void);
 *
 * Any negative return means: the caller must fall back to CPU.
 * Thread-safe for concurrent calls: device/queue/library/pipelines are guarded
 * by a mutex; g_enabled is an atomic int.
 * ========================================================================== */

#import <Metal/Metal.h>
#import <Foundation/Foundation.h>

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <atomic>
#include <mutex>
#include <vector>
#include <string>

#include "../common/myriad_gpu_backend.h"

typedef uint32_t u32;
typedef uint64_t u64;

/* ---- three NTT primes and primitive root 3 (same as CUDA backend) ---- */
static const u32 BP1 = 998244353u;
static const u32 BP2 = 1004535809u;
static const u32 BP3 = 469762049u;
static const u32 BROOT = 3u;
static const int MAX_NTT_LOG = 21;

static const u64 BC_INV12 = 669690699ULL;
static const u64 BC_INV123 = 354521948ULL;
static const u64 BC_P12 = 1002772198720536577ULL;

static const u32 kPrimes[3] = { BP1, BP2, BP3 };

/* Conservative threadgroup width (Metal devices support >= 32/64; 64 is safe). */
static const NSUInteger kThreadgroupWidth = 64;

/* -------------------------------------------------------------------------- */
/* host helpers                                                               */
/* -------------------------------------------------------------------------- */

static u32 hostModPow(u64 a, u64 e, u32 p) {
    u64 r = 1;
    a %= p;
    while (e) {
        if (e & 1) r = r * a % p;
        a = a * a % p;
        e >>= 1;
    }
    return (u32)r;
}

static u64 hostMulHi64(u64 a, u64 b) {
    u64 a0 = a & 0xffffffffULL, a1 = a >> 32;
    u64 b0 = b & 0xffffffffULL, b1 = b >> 32;
    u64 p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    u64 mid = (p00 >> 32) + (p01 & 0xffffffffULL) + (p10 & 0xffffffffULL);
    return p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

/* ---- cached, thread-safe device state ---- */
namespace {

struct MetalState {
    std::mutex mu;
    bool filled = false;
    bool usable = false;
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLLibrary> library = nil;
    NSMutableDictionary<NSString *, id<MTLComputePipelineState>> *pipelines = nil;
    MyriadGpuCapsC caps;
};

static MetalState &g_state() {
    static MetalState s;
    return s;
}

static std::atomic<int> g_enabled(0);

/* Embedded MSL source. MUST stay in sync with myriad_metal_kernel.metal; the
 * standalone .metal file is the canonical source consumed by the `metal`
 * compiler. Runtime compilation uses this string via newLibraryWithSource. */
static const char *kEmbeddedMsl = R"msl(
#include <metal_stdlib>
using namespace metal;

constant constant uint kPrimes[3] = { 998244353u, 1004535809u, 469762049u };

static inline uint bitrev_metal(uint x, uint logN) {
    uint j = 0;
    for (uint s = 0; s < logN; ++s) { j = (j << 1) | (x & 1u); x >>= 1; }
    return j;
}

kernel void myriad_metal_load(
        device const ulong* in,
        device uint* out,
        constant int& n,
        constant int& logN,
        constant int& lenIn,
        constant uint& P,
        constant int& p,
        uint id [[thread_position_in_grid]]) {
    if (id >= (uint)n) return;
    uint v = 0;
    if (id < 2 * (uint)lenIn) {
        ulong limb = in[id >> 1];
        uint word = (id & 1) ? (uint)(limb >> 32)
                             : (uint)(limb & 0xffffffffUL);
        v = (uint)(word % P);
    }
    uint j = bitrev_metal(id, (uint)logN);
    out[(uint)p * n + j] = v;
}

kernel void myriad_metal_stage(
        device uint* X,
        device const uint* tw,
        constant int& n,
        constant int& half,
        constant int& stage,
        constant uint& P,
        constant int& p,
        uint id [[thread_position_in_grid]]) {
    int m = n >> 1;
    if (id >= (uint)m) return;
    int len = half << 1;
    int g = (int)id / half;
    int j = (int)id - g * half;
    int i = g * len + j;
    uint w = tw[stage * half + j];
    uint base = (uint)p * n;
    uint u = X[base + i];
    uint v = (uint)((ulong)X[base + i + half] * w % P);
    uint x = u + v; if (x >= P) x -= P;
    uint y = (u >= v) ? (u - v) : (u + P - v);
    X[base + i] = x;
    X[base + i + half] = y;
}

kernel void myriad_metal_point(
        device uint* X,
        device const uint* Y,
        constant int& n,
        constant int& square,
        uint id [[thread_position_in_grid]]) {
    uint P = kPrimes[id / (uint)n];
    ulong x = X[id];
    ulong y = square ? x : (ulong)Y[id];
    X[id] = (uint)(x * y % P);
}

kernel void myriad_metal_scale(
        device uint* X,
        constant int& n,
        constant uint& s0,
        constant uint& s1,
        constant uint& s2,
        uint id [[thread_position_in_grid]]) {
    uint s = (id < (uint)n) ? s0 : (id < 2 * (uint)n) ? s1 : s2;
    uint P = kPrimes[id / (uint)n];
    X[id] = (uint)((ulong)X[id] * s % P);
}
)msl";

static id<MTLComputePipelineState> pipelineFor(MetalState &st, NSString *name) {
    if (st.pipelines[name]) return st.pipelines[name];
    NSError *err = nil;
    id<MTLFunction> fn = [st.library newFunctionWithName:name];
    if (!fn) return nil;
    id<MTLComputePipelineState> ps =
        [st.device newComputePipelineStateWithFunction:fn error:&err];
    if (!ps) return nil;
    st.pipelines[name] = ps;
    return ps;
}

static MTLSize threadsFor(NSUInteger count) {
    return MTLSizeMake((NSUInteger)count, 1, 1);
}

static MTLSize groupsFor(NSUInteger count) {
    NSUInteger g = (count + kThreadgroupWidth - 1) / kThreadgroupWidth;
    return MTLSizeMake(g, 1, 1);
}

static MTLSize groupSize(void) {
    return MTLSizeMake(kThreadgroupWidth, 1, 1);
}

/* Lazily create device, queue, library and pipelines. 0 on success. */
static int probe() {
    MetalState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    if (st.filled) return st.usable ? 0 : -1;

    std::memset(&st.caps, 0, sizeof(st.caps));
    st.filled = true;

    st.device = MTLCreateSystemDefaultDevice();
    if (!st.device) {
        st.usable = false;
        st.caps.usable = 0;
        st.caps.verified = 0;
        std::strncpy(st.caps.note, "Metal probe failed: no default MTLDevice.",
                     sizeof(st.caps.note) - 1);
        st.caps.note[sizeof(st.caps.note) - 1] = 0;
        return -1;
    }

    st.queue = [st.device newCommandQueue];
    if (!st.queue) {
        st.usable = false;
        st.caps.usable = 0;
        return -1;
    }

    NSError *err = nil;
    NSString *src = [NSString stringWithUTF8String:kEmbeddedMsl];
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
    st.library = [st.device newLibraryWithSource:src options:opts error:&err];
    if (!st.library) {
        st.usable = false;
        st.caps.usable = 0;
        std::strncpy(st.caps.note, "Metal library compile failed (newLibraryWithSource).",
                     sizeof(st.caps.note) - 1);
        st.caps.note[sizeof(st.caps.note) - 1] = 0;
        return -1;
    }

    st.pipelines = [NSMutableDictionary dictionary];
    NSArray<NSString *> *names = @[
        @"myriad_metal_load", @"myriad_metal_stage",
        @"myriad_metal_point", @"myriad_metal_scale"
    ];
    for (NSString *n in names) {
        if (!pipelineFor(st, n)) {
            st.usable = false;
            st.caps.usable = 0;
            return -1;
        }
    }

    NSUInteger memBytes = st.device.recommendedMaxWorkingSetSize;
    st.caps.abiVersion = MYRIAD_GPU_ABI_VERSION;
    st.caps.api = MYRIAD_GPU_API_METAL;
    st.caps.vendor = MYRIAD_GPU_VENDOR_APPLE;
    st.caps.ccMajor = 0;
    st.caps.ccMinor = 0;
    st.caps.computeUnits = 0; /* Apple GPUs do not expose a core count. */
    st.caps.smCount = 0;
    st.caps.warpSize = 0;
    st.caps.integrated = st.device.hasUnifiedMemory ? 1 : 0;
    st.caps.totalGlobalMemMB = (long long)(memBytes / (1024ull * 1024ull));
    st.caps.maxThreadsPerSM = 0;
    st.caps.maxWorkgroupSize = (int)st.device.maxThreadsPerThreadgroup.width;
    st.caps.maxNttLog = MAX_NTT_LOG;
    st.caps.coopLaunch = 0;
    st.caps.fastPathOk = 1; /* per-stage global-memory path only. */
    st.caps.usable = 1;
    st.caps.verified = 0;   /* NEVER set by this reference module. */

    std::string name = [st.device.name UTF8String] ?: "Apple Metal device";
    std::strncpy(st.caps.name, name.c_str(), sizeof(st.caps.name) - 1);
    st.caps.name[sizeof(st.caps.name) - 1] = 0;
    std::strncpy(st.caps.note,
        "Apple Metal backend; source-only, NOT compiled or verified on real "
        "hardware; select only with MYRIAD_GPU_ALLOW_UNVERIFIED=1.",
        sizeof(st.caps.note) - 1);
    st.caps.note[sizeof(st.caps.note) - 1] = 0;

    st.usable = true;
    return 0;
}

/* ---- twiddle tables (host side, same schedule as CUDA/SYCL backends) ---- */

static std::vector<u32> buildTwiddles(int n, int logN, bool inverse) {
    std::vector<u32> tw((size_t)3 * n, 0);
    for (int p = 0; p < 3; ++p) {
        u32 P = kPrimes[p];
        u32 wlen = hostModPow(BROOT, (u64)((P - 1) / (u32)n), P);
        if (inverse) wlen = hostModPow(wlen, P - 2, P);
        for (int s = 0; s < logN; ++s) {
            int half = 1 << s;
            u32 step = hostModPow(wlen, (u64)(n / (half << 1)), P);
            u32 w = 1;
            for (int j = 0; j < half; ++j) {
                tw[p * n + s * half + j] = w;
                w = (u32)((u64)w * step % P);
            }
        }
    }
    return tw;
}

/* Garner CRT + 32-bit carry chain (host), mirroring myriad_cuda.cu. */
static int hostCrt(const std::vector<u32> &h, int n, int needw,
                   int la, int lb, u64 *out, int *outLen) {
    std::vector<u32> W((size_t)needw + 8, 0);
    size_t wc = 0;
    u64 carry = 0;
    const u32 *C1 = h.data();
    const u32 *C2 = h.data() + n;
    const u32 *C3 = h.data() + 2 * n;
    for (int i = 0; i < needw; ++i) {
        u64 c1 = C1[i], c2 = C2[i], c3 = C3[i];
        u64 d2 = (c2 + BP2 - c1) % BP2;
        u64 t2 = d2 * BC_INV12 % BP2;
        u64 x12 = c1 + (u64)BP1 * t2;
        u64 x3 = x12 % BP3;
        u64 d3 = (c3 + BP3 - x3) % BP3;
        u64 t3 = d3 * BC_INV123 % BP3;
        u64 lo = BC_P12 * t3;
        u64 hi = hostMulHi64(BC_P12, t3);
        u64 nlo = lo + x12;
        if (nlo < lo) hi++;
        u64 clo = nlo + carry;
        if (clo < nlo) hi++;
        W[wc++] = (u32)(clo & 0xffffffffULL);
        carry = (hi << 32) | (clo >> 32);
    }
    while (carry) { W[wc++] = (u32)(carry & 0xffffffffULL); carry >>= 32; }

    int outn = la + lb;
    for (int i = 0; i < outn; ++i) {
        u64 lo = (2 * (size_t)i < wc) ? W[2 * (size_t)i] : 0;
        u64 hi = (2 * (size_t)i + 1 < wc) ? W[2 * (size_t)i + 1] : 0;
        out[i] = lo | (hi << 32);
    }
    int L = outn;
    while (L > 0 && out[L - 1] == 0) L--;
    *outLen = L;
    return 0;
}

static void encodeStage(MetalState &st, id<MTLCommandBuffer> cb,
                        id<MTLBuffer> X, id<MTLBuffer> tw,
                        int p, int n, int half, int stage, u32 P) {
    id<MTLComputePipelineState> ps = pipelineFor(st, @"myriad_metal_stage");
    id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
    [enc setComputePipelineState:ps];
    [enc setBuffer:X offset:0 atIndex:0];
    [enc setBuffer:tw offset:0 atIndex:1];
    [enc setBytes:&n length:sizeof(int) atIndex:2];
    [enc setBytes:&half length:sizeof(int) atIndex:3];
    [enc setBytes:&stage length:sizeof(int) atIndex:4];
    [enc setBytes:&P length:sizeof(u32) atIndex:5];
    [enc setBytes:&p length:sizeof(int) atIndex:6];
    [enc dispatchThreadgroups:groupsFor((NSUInteger)(n >> 1))
            threadsPerThreadgroup:groupSize()];
    [enc endEncoding];
}

static int runMul(const u64 *a, int la, const u64 *b, int lb, bool square,
                  u64 *out, int *outLen) {
    if (!a || !b || !out || !outLen || la <= 0 || lb <= 0) return -2;

    MetalState &st = g_state();
    if (probe() != 0 || !st.usable) return -1;

    int needw = 2 * (la + lb) - 1;
    int n = 1, logN = 0;
    while (n < needw) { n <<= 1; logN++; }
    if (logN > MAX_NTT_LOG) return -20;
    if (n < 4) { n = 4; logN = 2; }

    @autoreleasepool {
        id<MTLCommandBuffer> cb = [st.queue commandBuffer];

        MTLResourceOptions sharedOpt = MTLResourceCPUCacheModeDefaultCache;
        id<MTLBuffer> bufX = [st.device newBufferWithLength:3 * n * sizeof(u32)
                                                    options:sharedOpt];
        id<MTLBuffer> bufY = [st.device newBufferWithLength:3 * n * sizeof(u32)
                                                    options:sharedOpt];
        id<MTLBuffer> bufInA = [st.device newBufferWithLength:(NSUInteger)la * sizeof(u64)
                                                      options:sharedOpt];
        id<MTLBuffer> bufInB = nil;
        if (!square) {
            bufInB = [st.device newBufferWithLength:(NSUInteger)lb * sizeof(u64)
                                             options:sharedOpt];
        }
        if (!bufX || !bufY || !bufInA || (!square && !bufInB)) return -4;

        std::memcpy(bufInA.contents, a, (size_t)la * sizeof(u64));
        if (!square) std::memcpy(bufInB.contents, b, (size_t)lb * sizeof(u64));

        std::vector<u32> twFwd = buildTwiddles(n, logN, false);
        std::vector<u32> twInv = buildTwiddles(n, logN, true);
        id<MTLBuffer> bufTwFwd = [st.device newBufferWithLength:twFwd.size() * sizeof(u32)
                                                        options:sharedOpt];
        id<MTLBuffer> bufTwInv = [st.device newBufferWithLength:twInv.size() * sizeof(u32)
                                                        options:sharedOpt];
        std::memcpy(bufTwFwd.contents, twFwd.data(), twFwd.size() * sizeof(u32));
        std::memcpy(bufTwInv.contents, twInv.data(), twInv.size() * sizeof(u32));

        /* Load A on all three planes. */
        for (int p = 0; p < 3; ++p) {
            id<MTLComputePipelineState> ps = pipelineFor(st, @"myriad_metal_load");
            id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
            [enc setComputePipelineState:ps];
            [enc setBuffer:bufInA offset:0 atIndex:0];
            [enc setBuffer:bufX offset:0 atIndex:1];
            [enc setBytes:&n length:sizeof(int) atIndex:2];
            [enc setBytes:&logN length:sizeof(int) atIndex:3];
            [enc setBytes:&la length:sizeof(int) atIndex:4];
            u32 P = kPrimes[p];
            [enc setBytes:&P length:sizeof(u32) atIndex:5];
            [enc setBytes:&p length:sizeof(int) atIndex:6];
            [enc dispatchThreadgroups:groupsFor((NSUInteger)n)
                    threadsPerThreadgroup:groupSize()];
            [enc endEncoding];
        }
        if (!square) {
            for (int p = 0; p < 3; ++p) {
                id<MTLComputePipelineState> ps = pipelineFor(st, @"myriad_metal_load");
                id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
                [enc setComputePipelineState:ps];
                [enc setBuffer:bufInB offset:0 atIndex:0];
                [enc setBuffer:bufY offset:0 atIndex:1];
                [enc setBytes:&n length:sizeof(int) atIndex:2];
                [enc setBytes:&logN length:sizeof(int) atIndex:3];
                [enc setBytes:&lb length:sizeof(int) atIndex:4];
                u32 P = kPrimes[p];
                [enc setBytes:&P length:sizeof(u32) atIndex:5];
                [enc setBytes:&p length:sizeof(int) atIndex:6];
                [enc dispatchThreadgroups:groupsFor((NSUInteger)n)
                        threadsPerThreadgroup:groupSize()];
                [enc endEncoding];
            }
        }

        /* Forward NTT. */
        for (int p = 0; p < 3; ++p) {
            u32 P = kPrimes[p];
            for (int s = 0; s < logN; ++s) {
                int half = 1 << s;
                encodeStage(st, cb, bufX, bufTwFwd, p, n, half, s, P);
            }
        }
        if (!square) {
            for (int p = 0; p < 3; ++p) {
                u32 P = kPrimes[p];
                for (int s = 0; s < logN; ++s) {
                    int half = 1 << s;
                    encodeStage(st, cb, bufY, bufTwFwd, p, n, half, s, P);
                }
            }
        }

        /* Pointwise multiply. */
        {
            id<MTLComputePipelineState> ps = pipelineFor(st, @"myriad_metal_point");
            id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
            [enc setComputePipelineState:ps];
            [enc setBuffer:bufX offset:0 atIndex:0];
            [enc setBuffer:bufY offset:0 atIndex:1];
            [enc setBytes:&n length:sizeof(int) atIndex:2];
            int sq = square ? 1 : 0;
            [enc setBytes:&sq length:sizeof(int) atIndex:3];
            [enc dispatchThreadgroups:groupsFor((NSUInteger)(3 * n))
                    threadsPerThreadgroup:groupSize()];
            [enc endEncoding];
        }

        /* Inverse NTT. */
        for (int p = 0; p < 3; ++p) {
            u32 P = kPrimes[p];
            for (int s = 0; s < logN; ++s) {
                int half = 1 << s;
                encodeStage(st, cb, bufX, bufTwInv, p, n, half, s, P);
            }
            u32 invN = hostModPow((u64)n, P - 2, P);
            u32 s0 = (p == 0) ? invN : 1;
            u32 s1 = (p == 1) ? invN : 1;
            u32 s2 = (p == 2) ? invN : 1;
            id<MTLComputePipelineState> ps = pipelineFor(st, @"myriad_metal_scale");
            id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
            [enc setComputePipelineState:ps];
            [enc setBuffer:bufX offset:0 atIndex:0];
            [enc setBytes:&n length:sizeof(int) atIndex:1];
            [enc setBytes:&s0 length:sizeof(u32) atIndex:2];
            [enc setBytes:&s1 length:sizeof(u32) atIndex:3];
            [enc setBytes:&s2 length:sizeof(u32) atIndex:4];
            [enc dispatchThreadgroups:groupsFor((NSUInteger)(3 * n))
                    threadsPerThreadgroup:groupSize()];
            [enc endEncoding];
        }

        [cb commit];
        [cb waitUntilCompleted];

        std::vector<u32> h((size_t)3 * n);
        const u32 *contents = (const u32 *)bufX.contents;
        for (int i = 0; i < 3 * n; ++i) h[i] = contents[i];

        return hostCrt(h, n, needw, la, lb, out, outLen);
    }
}

} /* namespace */

/* -------------------------------------------------------------------------- */
/* C ABI                                                                       */
/* -------------------------------------------------------------------------- */

extern "C" {

int myriad_metal_caps(MyriadGpuCapsC *out) {
    if (!out) return -1;
    int rc = probe();
    MetalState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    *out = st.caps;
    return (st.usable && out->usable) ? 0 : -1;
}

int myriad_metal_set_enabled(int on) {
    g_enabled.store(on != 0 ? 1 : 0);
    return g_enabled.load();
}

int myriad_metal_enabled(void) {
    return g_enabled.load();
}

int myriad_metal_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                     uint64_t *out, int *outLen, int square) {
    return runMul(a, la, b, lb, square != 0, out, outLen);
}

int myriad_metal_batch_mul(const uint64_t *a, const int *la, const uint64_t *b,
                           const int *lb, int jobs, int lda, int ldb, int n,
                           int squareHint, uint64_t *out, int ldo, int *outLens) {
    (void)n;
    if (jobs <= 0 || !a || !b || !la || !lb || !out || !outLens) return -2;
    if (lda <= 0 || ldb <= 0 || ldo <= 0) return -2;

    int firstErr = 0;
    for (int j = 0; j < jobs; ++j) {
        int ol = 0;
        int r = runMul(a + (size_t)j * lda, la[j],
                       b + (size_t)j * ldb, lb[j],
                       squareHint != 0, out + (size_t)j * ldo, &ol);
        outLens[j] = (r == 0) ? ol : -1;
        if (r != 0 && firstErr == 0) firstErr = r;
    }
    return firstErr;
}

void myriad_metal_release(void) {
    MetalState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    st.pipelines = nil;
    st.library = nil;
    st.queue = nil;
    st.device = nil;
    st.filled = false;
    st.usable = false;
    std::memset(&st.caps, 0, sizeof(st.caps));
}

} /* extern "C" */
