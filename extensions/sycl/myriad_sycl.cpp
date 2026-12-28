/* ============================================================
 * extensions/sycl/myriad_sycl.cpp
 *
 * Opt-in SYCL / oneAPI GPU backend for myriad (multi-vendor GPU registry).
 *
 * ----------------------------------------------------------------------------
 * STATUS: SOURCE-ONLY REFERENCE IMPLEMENTATION.
 * This module was written on a machine WITHOUT an icpx/dpcpp toolchain and
 * WITHOUT any SYCL-compatible GPU or Intel/Apple/AMD/NVIDIA accelerator.
 * It has therefore NEVER BEEN COMPILED and NEVER BEEN RUN ON REAL HARDWARE.
 * Do NOT trust numerical results from this module until it has been compiled
 * and verified on real hardware by the project. The reported caps always set
 * verified = 0; the host selector (src/86_gpu_adaptive.h) falls back to CPU
 * unless MYRIAD_GPU_ALLOW_UNVERIFIED=1 is explicitly set.
 * ----------------------------------------------------------------------------
 *
 * Real compile command (oneAPI DPC++, Linux or Windows):
 *   icpx -fsycl -O2 -std=c++17 -DMYRIAD_ENABLE_SYCL=1 \
 *       -I<path-to-myriad>/extensions/common \
 *       -c extensions/sycl/myriad_sycl.cpp -o build/myriad_sycl.o
 *   Then link with the main object:
 *   icpx -fsycl -O2 build/main.o build/myriad_sycl.o -o build/myriad
 *
 * Math (mirrors myriad_cuda.cu, legacy per-stage NTT path):
 *   - Each 64-bit limb is split into two 32-bit words.
 *   - Three-prime NTT convolution:
 *       P1 = 998244353, P2 = 1004535809, P3 = 469762049 (primitive root 3).
 *   - Pointwise multiply, inverse NTT, then Garner CRT on the host plus a
 *     32-bit carry chain that reassembles the 64-bit output limbs.
 *   - Modular multiplies use a uint64 intermediate (u32*u32 < 2^60) to avoid
 *     overflow. maxNttLog = 21 (P2 = 479 * 2^21 + 1).
 *
 * C ABI (see extensions/common/myriad_gpu_backend.h):
 *   int  myriad_sycl_caps(MyriadGpuCapsC *out);
 *   int  myriad_sycl_set_enabled(int on);
 *   int  myriad_sycl_enabled(void);
 *   int  myriad_sycl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
 *                        uint64_t *out, int *outLen, int square);
 *   int  myriad_sycl_batch_mul(const uint64_t *a, const int *la,
 *                        const uint64_t *b, const int *lb,
 *                        int jobs, int lda, int ldb, int n, int squareHint,
 *                        uint64_t *out, int ldo, int *outLens);
 *   void myriad_sycl_release(void);
 *
 * Any negative return means: the caller must fall back to CPU.
 * Thread-safe for concurrent calls: the queue and cached caps are guarded by a
 * mutex; g_enabled is an atomic int.
 * ============================================================ */

#include <CL/sycl.hpp>

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <atomic>
#include <mutex>
#include <memory>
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

/* Garner CRT constants (precomputed; identical to myriad_cuda.cu) */
static const u64 BC_INV12 = 669690699ULL;    /* P1^-1 mod P2        */
static const u64 BC_INV123 = 354521948ULL;  /* (P1*P2)^-1 mod P3   */
static const u64 BC_P12 = 1002772198720536577ULL;

static const u32 kPrimes[3] = { BP1, BP2, BP3 };

/* -------------------------------------------------------------------------- */
/* host-side helpers                                                          */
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

static inline unsigned bitrev(unsigned x, int logN) {
    unsigned j = 0;
    for (int s = 0; s < logN; ++s) { j = (j << 1) | (x & 1u); x >>= 1; }
    return j;
}

/* ---- cached, thread-safe device state ---- */
namespace {

struct SyclState {
    std::mutex mu;
    bool filled = false;
    bool usable = false;
    std::unique_ptr<sycl::queue> queue;
    MyriadGpuCapsC caps;
};

static SyclState &g_state() {
    static SyclState s;
    return s;
}

static std::atomic<int> g_enabled(0);

/* Map a SYCL vendor string onto the common vendor id. */
static int mapVendor(const std::string &vendor) {
    std::string v;
    for (size_t i = 0; i < vendor.size(); ++i) {
        char c = vendor[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        v.push_back(c);
    }
    if (v.find("intel") != std::string::npos) return MYRIAD_GPU_VENDOR_INTEL_SYCL;
    return MYRIAD_GPU_VENDOR_OTHER;
}

/* Lazily create the queue and fill caps. Returns 0 on success, negative on failure. */
static int probe() {
    SyclState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    if (st.filled) return st.usable ? 0 : -1;

    std::memset(&st.caps, 0, sizeof(st.caps));
    st.filled = true;

    try {
        st.queue.reset(new sycl::queue(sycl::default_selector{}));
        sycl::device dev = st.queue->get_device();

        std::string name = dev.get_info<sycl::info::device::name>();
        std::string vendor = dev.get_info<sycl::info::device::vendor>();

        int cu = 0;
        try { cu = (int)dev.get_info<sycl::info::device::max_compute_units>(); }
        catch (const sycl::exception &) { cu = 0; }

        long long memMB = 0;
        try {
            u64 gb = dev.get_info<sycl::info::device::global_mem_size>();
            memMB = (long long)(gb / (1024ull * 1024ull));
        } catch (const sycl::exception &) { memMB = 0; }

        int maxWg = 0;
        try { maxWg = (int)dev.get_info<sycl::info::device::max_work_group_size>(); }
        catch (const sycl::exception &) { maxWg = 0; }

        int warp = 0;
        try {
            auto sg = dev.get_info<sycl::info::device::sub_group_sizes>();
            if (!sg.empty()) warp = (int)sg[0];
        } catch (const sycl::exception &) { warp = 0; }

        st.caps.abiVersion = MYRIAD_GPU_ABI_VERSION;
        st.caps.api = MYRIAD_GPU_API_SYCL;
        st.caps.vendor = mapVendor(vendor);
        st.caps.ccMajor = 0;
        st.caps.ccMinor = 0;
        st.caps.computeUnits = cu;
        st.caps.smCount = 0;
        st.caps.warpSize = warp;
        st.caps.integrated = 0;
        st.caps.totalGlobalMemMB = memMB;
        st.caps.maxThreadsPerSM = 0;
        st.caps.maxWorkgroupSize = maxWg;
        st.caps.maxNttLog = MAX_NTT_LOG;
        st.caps.coopLaunch = 0;
        /* Per-stage NTT path only; no fused persistent cooperative kernel. */
        st.caps.fastPathOk = 1;
        st.caps.usable = 1;
        /* NEVER set by this reference module: unverified on real hardware. */
        st.caps.verified = 0;

        std::strncpy(st.caps.name, name.c_str(), sizeof(st.caps.name) - 1);
        st.caps.name[sizeof(st.caps.name) - 1] = 0;
        std::strncpy(st.caps.note,
            "SYCL/oneAPI backend; source-only, NOT compiled or verified on "
            "real hardware; select only with MYRIAD_GPU_ALLOW_UNVERIFIED=1.",
            sizeof(st.caps.note) - 1);
        st.caps.note[sizeof(st.caps.note) - 1] = 0;

        st.usable = true;
        return 0;
    } catch (const sycl::exception &) {
        st.usable = false;
        st.caps.usable = 0;
        st.caps.verified = 0;
        std::strncpy(st.caps.note, "SYCL probe failed: no usable SYCL device.",
                     sizeof(st.caps.note) - 1);
        st.caps.note[sizeof(st.caps.note) - 1] = 0;
        return -1;
    }
}

/* -------------------------------------------------------------------------- */
/* device kernels (single-source SYCL)                                         */
/* -------------------------------------------------------------------------- */

/* Load limbs for prime p into X[p*n + word], written bit-reversed. */
class k_sycl_load {};
/* One radix-2 NTT butterfly stage. */
class k_sycl_stage {};
/* Pointwise multiply X = X * Y mod P (square: X = X * X). */
class k_sycl_point {};
/* Scale by the inverse transform length. */
class k_sycl_scale {};

static void submitLoad(sycl::queue &q, sycl::buffer<u32, 1> &X, int n, int logN,
                       const u64 *in, int lenIn, u32 P) {
    q.submit([&](sycl::handler &h) {
        auto acc = X.get_access<sycl::access::mode::read_write>(h);
        h.parallel_for<k_sycl_load>(sycl::range<1>(3 * n), [=](sycl::id<1> id) {
            int p = (int)(id / n);
            int i = (int)(id % n);
            u32 v = 0;
            if (i < 2 * lenIn) {
                u64 limb = in[i >> 1];
                u32 word = (i & 1) ? (u32)(limb >> 32)
                                   : (u32)(limb & 0xffffffffULL);
                v = (u32)((u64)word % P);
            }
            unsigned j = bitrev((unsigned)i, logN);
            acc[p * n + j] = v;
        });
    });
}

static void submitStage(sycl::queue &q, sycl::buffer<u32, 1> &X,
                        sycl::buffer<u32, 1> &tw, int p, int n, int half,
                        int stage, u32 P) {
    int len = half << 1;
    int m = n >> 1;
    q.submit([&](sycl::handler &h) {
        auto acc = X.get_access<sycl::access::mode::read_write>(h);
        auto twAcc = tw.get_access<sycl::access::mode::read>(h);
        h.parallel_for<k_sycl_stage>(sycl::range<1>(m), [=](sycl::id<1> idx) {
            int g = (int)(idx / half);
            int j = (int)(idx - g * half);
            int i = g * len + j;
            u32 w = twAcc[stage * half + j];
            u32 u = acc[p * n + i];
            u32 v = (u32)((u64)acc[p * n + i + half] * w % P);
            u32 x = u + v; if (x >= P) x -= P;
            u32 y = (u >= v) ? (u - v) : (u + P - v);
            acc[p * n + i] = x;
            acc[p * n + i + half] = y;
        });
    });
}

static void submitPoint(sycl::queue &q, sycl::buffer<u32, 1> &X,
                        sycl::buffer<u32, 1> &Y, int n, int square) {
    q.submit([&](sycl::handler &h) {
        auto ax = X.get_access<sycl::access::mode::read_write>(h);
        auto ay = Y.get_access<sycl::access::mode::read>(h);
        h.parallel_for<k_sycl_point>(sycl::range<1>(3 * n), [=](sycl::id<1> id) {
            u64 x = ax[id];
            u64 y = square ? x : (u64)ay[id];
            u32 P = kPrimes[id / n];
            ax[id] = (u32)(x * y % P);
        });
    });
}

static void submitScale(sycl::queue &q, sycl::buffer<u32, 1> &X, int n,
                        u32 s0, u32 s1, u32 s2) {
    q.submit([&](sycl::handler &h) {
        auto acc = X.get_access<sycl::access::mode::read_write>(h);
        h.parallel_for<k_sycl_scale>(sycl::range<1>(3 * n), [=](sycl::id<1> id) {
            u32 s = (id < n) ? s0 : (id < 2 * n) ? s1 : s2;
            u32 P = kPrimes[id / n];
            acc[id] = (u32)((u64)acc[id] * s % P);
        });
    });
}

/* Forward or inverse NTT over one prime plane. */
static void nttPlane(sycl::queue &q, sycl::buffer<u32, 1> &X, sycl::buffer<u32, 1> &tw,
                     int p, int n, int logN, bool inverse) {
    u32 P = kPrimes[p];
    for (int s = 0; s < logN; ++s) {
        int half = 1 << s;
        submitStage(q, X, tw, p, n, half, s, P);
    }
    if (inverse) {
        u32 invN = hostModPow((u64)n, P - 2, P);
        submitScale(q, X, n,
                    p == 0 ? invN : 1, p == 1 ? invN : 1, p == 2 ? invN : 1);
    }
}

/* Precompute per-stage twiddles for forward and inverse transforms. */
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

/* Core convolution. Returns 0 on success, negative on failure. */
static int runMul(const u64 *a, int la, const u64 *b, int lb, bool square,
                  u64 *out, int *outLen) {
    if (!a || !b || !out || !outLen || la <= 0 || lb <= 0) return -2;

    SyclState &st = g_state();
    if (probe() != 0 || !st.usable) return -1;

    int needw = 2 * (la + lb) - 1;
    int n = 1, logN = 0;
    while (n < needw) { n <<= 1; logN++; }
    if (logN > MAX_NTT_LOG) return -20;
    if (n < 4) { n = 4; logN = 2; }

    try {
        sycl::queue &q = *st.queue;

        sycl::buffer<u32, 1> bufX(sycl::range<1>(3 * n));
        sycl::buffer<u32, 1> bufY(sycl::range<1>(3 * n));

        std::vector<u32> twFwd = buildTwiddles(n, logN, false);
        std::vector<u32> twInv = buildTwiddles(n, logN, true);
        sycl::buffer<u32, 1> bufTwFwd(twFwd.data(), sycl::range<1>(twFwd.size()));
        sycl::buffer<u32, 1> bufTwInv(twInv.data(), sycl::range<1>(twInv.size()));

        /* Load A on all three planes. */
        for (int p = 0; p < 3; ++p) {
            submitLoad(q, bufX, n, logN, a, la, kPrimes[p]);
        }
        if (!square) {
            for (int p = 0; p < 3; ++p) {
                submitLoad(q, bufY, n, logN, b, lb, kPrimes[p]);
            }
        }
        q.wait();

        for (int p = 0; p < 3; ++p) nttPlane(q, bufX, bufTwFwd, p, n, logN, false);
        if (!square) {
            for (int p = 0; p < 3; ++p) nttPlane(q, bufY, bufTwFwd, p, n, logN, false);
        }
        submitPoint(q, bufX, bufY, n, square ? 1 : 0);
        for (int p = 0; p < 3; ++p) nttPlane(q, bufX, bufTwInv, p, n, logN, true);
        q.wait();

        std::vector<u32> h((size_t)3 * n);
        auto acc = bufX.get_host_access();
        for (int i = 0; i < 3 * n; ++i) h[i] = acc[i];

        return hostCrt(h, n, needw, la, lb, out, outLen);
    } catch (const sycl::exception &) {
        return -8;
    }
}

} /* namespace */

/* -------------------------------------------------------------------------- */
/* C ABI                                                                       */
/* -------------------------------------------------------------------------- */

extern "C" {

int myriad_sycl_caps(MyriadGpuCapsC *out) {
    if (!out) return -1;
    int rc = probe();
    SyclState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    *out = st.caps;
    return (st.usable && out->usable) ? 0 : -1;
}

int myriad_sycl_set_enabled(int on) {
    g_enabled.store(on != 0 ? 1 : 0);
    return g_enabled.load();
}

int myriad_sycl_enabled(void) {
    return g_enabled.load();
}

int myriad_sycl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                    uint64_t *out, int *outLen, int square) {
    return runMul(a, la, b, lb, square != 0, out, outLen);
}

int myriad_sycl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b,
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

void myriad_sycl_release(void) {
    SyclState &st = g_state();
    std::lock_guard<std::mutex> lk(st.mu);
    st.queue.reset();
    st.filled = false;
    st.usable = false;
    std::memset(&st.caps, 0, sizeof(st.caps));
}

} /* extern "C" */
