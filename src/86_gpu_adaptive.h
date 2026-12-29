// ============================================================
// src/86_gpu_adaptive.h - multi-backend/vendor GPU abstraction and pure selector
// ============================================================
// Design:
//   - Vendor/API enums describe NVIDIA CUDA (the only backend verified on real
//     GPU hardware) plus opt-in extension backends: OpenCL (vendor neutral),
//     HIP/ROCm (AMD), SYCL/oneAPI (Intel), Metal (Apple). Extension backends are
//     compiled separately and enabled with -DMYRIAD_ENABLE_OPENCL=1 etc.
//     Each extension module reports its own caps/usable/verified flags through
//     the C ABI in extensions/common/myriad_gpu_backend.h.
//   - SelectPlan is pure: it does not link CUDA or touch devices, so it can be
//     unit-tested offline / without a GPU.
//   - Unverified backends (verified == 0) are never selected by default; they
//     require an explicit opt-in (MYRIAD_GPU_ALLOW_UNVERIFIED=1). Slower or
//     unverified paths therefore always fall back to CPU/CUDA and are annotated.
//   - Compiles even when all backend macros are 0; Backends() returns only a
//     NONE placeholder. New macro defaults are defined here, once.
// ============================================================
#ifndef MYRIAD_ENABLE_OPENCL
#define MYRIAD_ENABLE_OPENCL 0
#endif
#ifndef MYRIAD_ENABLE_HIP
#define MYRIAD_ENABLE_HIP 0
#endif
#ifndef MYRIAD_ENABLE_SYCL
#define MYRIAD_ENABLE_SYCL 0
#endif
#ifndef MYRIAD_ENABLE_METAL
#define MYRIAD_ENABLE_METAL 0
#endif

#if MYRIAD_ENABLE_CUDA
extern "C" int myriad_cuda_caps(int *ccMajor, int *ccMinor, int *smCount, int *warpSize,
    int *integrated, long long *memMB, size_t *shMem, size_t *shMemOptin,
    int *coop, int *thr, int *maxNttLog, int *fastPathOk, int *usable);
#endif

namespace GpuVendor {
enum Id {
    VendorNone = 0,
    VendorNvidiaCuda = 1,
    VendorAmdRocm = 2,   // AMD ROCm/HIP (extension backend, opt-in)
    VendorIntel = 3,     // Intel (OpenCL or SYCL extension backend, opt-in)
    VendorApple = 4,     // Apple Metal (extension backend, opt-in)
    VendorOther = 5,
    VendorAmdOpencl = 6, // AMD device exposed through the generic OpenCL backend
    VendorIntelSycl = 7  // Intel device through the SYCL/oneAPI backend
};
}

namespace GpuApi {
enum Id {
    ApiNone = 0,
    ApiCuda = 1,
    ApiOpencl = 2,
    ApiHip = 3,
    ApiSycl = 4,
    ApiMetal = 5
};
}

struct GpuCaps {
    // ---- existing fields (names/semantics unchanged) ----
    int vendor = GpuVendor::VendorNone;
    std::string name;
    int ccMajor = 0, ccMinor = 0;
    int smCount = 0;
    int warpSize = 0;
    int integrated = 0;
    long long totalGlobalMemMB = 0;
    size_t sharedMemPerBlock = 0;
    size_t sharedMemPerBlockOptin = 0;
    int coopLaunch = 0;
    int maxThreadsPerSM = 0;
    int maxNttLog = 0;
    int fastPathOk = 0;
    int usable = 0;
    std::string note;
    // ---- multi-vendor extension fields (appended; defaults keep old callers working) ----
    int backendApi = GpuApi::ApiNone;   // GpuApi::Id
    int verified = 0;                   // 1 = verified on real hardware by the project
    int backendImplemented = 0;         // 1 = a real executable kernel implementation exists
    int maxWorkgroupSize = 0;           // OpenCL work-group / SYCL work-group / Metal threadgroup size
    int computeUnits = 0;               // generic compute-unit count (SM / CU / core)
};

struct GpuPlan {
    bool useGpu;
    int vendor;
    const char *reason;
};

namespace Gpu {

// Defined in src/87_gpu_multivendor.h: appends compiled extension backends.
inline void probeMultivendorBackends(std::vector<GpuCaps> &out);

// Whether unverified (not hardware-verified) backends may be selected.
// Read once from MYRIAD_GPU_ALLOW_UNVERIFIED (truthy = allow); default 0.
inline bool gpuAllowUnverified() {
    static int cached = -1;
    if (cached < 0) {
        const char *e = std::getenv("MYRIAD_GPU_ALLOW_UNVERIFIED");
        cached = (e && *e && !(e[0] == '0' && e[1] == 0)) ? 1 : 0;
    }
    return cached != 0;
}

// Pure function: select path by device capability and task size.
// na/nb are operand limb counts.
inline GpuPlan SelectPlan(const GpuCaps &c, size_t na, size_t nb, bool allowUnverified) {
    if (!c.usable) return GpuPlan{false, c.vendor, "backend/device unavailable"};
    if (na == 0 || nb == 0)
        return GpuPlan{false, c.vendor, "zero operand"};
    const bool cudaLegacy = (c.vendor == GpuVendor::VendorNvidiaCuda) &&
                            (c.backendApi == GpuApi::ApiNone || c.backendApi == GpuApi::ApiCuda);
    if (!cudaLegacy) {
        if (!c.backendImplemented || c.backendApi == GpuApi::ApiNone)
            return GpuPlan{false, c.vendor, "vendor backend not implemented/not verified"};
        if (!c.verified && !allowUnverified)
            return GpuPlan{false, c.vendor,
                "backend not hardware-verified (set MYRIAD_GPU_ALLOW_UNVERIFIED=1 to opt in)"};
    }
    // Avoid size_t overflow in 2*(na+nb)-1 and int overflow in the power-of-two loop.
    if (na > ((size_t)-1) / 2 - nb)
        return GpuPlan{false, c.vendor, "exceeds device NTT capacity limit"};
    size_t needw = 2 * (na + nb) - 1;
    if (needw > ((size_t)1 << 21))
        return GpuPlan{false, c.vendor, "exceeds device NTT capacity limit"};
    int n = 1;
    while ((size_t)n < needw) n <<= 1;
    if (n < (int)tuning::cudaMinLimbs())
        return GpuPlan{false, c.vendor, "size below GPU minimum threshold"};
    int maxN = 1 << (c.maxNttLog > 0 ? c.maxNttLog : 21);
    if (n > maxN) return GpuPlan{false, c.vendor, "exceeds device NTT capacity limit"};
    if (!c.fastPathOk)
        return GpuPlan{false, c.vendor, "device cooperative-launch/shared-memory capability insufficient; fallback to CPU"};
    return GpuPlan{true, c.vendor, "ok"};
}

inline GpuPlan SelectPlan(const GpuCaps &c, size_t na, size_t nb) {
    return SelectPlan(c, na, nb, gpuAllowUnverified());
}

// Pick the first backend in priority order (CUDA, OpenCL, HIP, SYCL, Metal)
// whose plan says useGpu. Returns a CPU-fallback plan when none qualifies.
inline GpuPlan SelectBestBackend(const std::vector<GpuCaps> &bs, size_t na, size_t nb,
                                 int *outIndex, bool allowUnverified) {
    const char *firstReason = "no GPU backend available";
    for (size_t i = 0; i < bs.size(); ++i) {
        GpuPlan p = SelectPlan(bs[i], na, nb, allowUnverified);
        if (p.useGpu) {
            if (outIndex) *outIndex = (int)i;
            return p;
        }
        if (bs[i].usable && std::strcmp(p.reason, "ok") != 0) firstReason = p.reason;
    }
    if (outIndex) *outIndex = -1;
    return GpuPlan{false, GpuVendor::VendorNone, firstReason};
}

inline GpuPlan SelectBestBackend(const std::vector<GpuCaps> &bs, size_t na, size_t nb,
                                 int *outIndex = nullptr) {
    return SelectBestBackend(bs, na, nb, outIndex, gpuAllowUnverified());
}

// List detected backends. Returns only a NONE placeholder when no backend is compiled.
inline std::vector<GpuCaps> Backends() {
    std::vector<GpuCaps> out;
#if MYRIAD_ENABLE_CUDA
    int ccM, ccm, sm, warp, intg, coop, thr, maxK, fast, usable;
    long long memMB = 0;
    size_t sh = 0, shOpt = 0;
    if (myriad_cuda_caps(&ccM, &ccm, &sm, &warp, &intg, &memMB, &sh, &shOpt,
                         &coop, &thr, &maxK, &fast, &usable) == 0) {
        GpuCaps c;
        c.vendor = GpuVendor::VendorNvidiaCuda;
        c.backendApi = GpuApi::ApiCuda;
        c.backendImplemented = 1;
        c.verified = 1;
        c.ccMajor = ccM; c.ccMinor = ccm;
        c.smCount = sm; c.warpSize = warp; c.integrated = intg;
        c.totalGlobalMemMB = memMB;
        c.sharedMemPerBlock = sh; c.sharedMemPerBlockOptin = shOpt;
        c.coopLaunch = coop; c.maxThreadsPerSM = thr;
        c.maxNttLog = maxK; c.fastPathOk = fast; c.usable = usable;
        c.name = "NVIDIA CUDA";
        c.note = "NVIDIA CUDA (locally measured backend)";
        out.push_back(c);
    } else {
        GpuCaps c;
        c.vendor = GpuVendor::VendorNvidiaCuda;
        c.backendApi = GpuApi::ApiCuda;
        c.backendImplemented = 1;
        c.usable = 0;
        c.note = "CUDA probe failed: no usable NVIDIA device";
        out.push_back(c);
    }
#else
    GpuCaps c;
    c.vendor = GpuVendor::VendorNone;
    c.usable = 0;
    c.note = "CUDA backend not compiled (MYRIAD_ENABLE_CUDA=0)";
    out.push_back(c);
#endif
    probeMultivendorBackends(out);
    return out;
}

// Whether any usable backend exists.
inline bool Probe() {
    std::vector<GpuCaps> bs = Backends();
    for (size_t i = 0; i < bs.size(); ++i) if (bs[i].usable) return true;
    return false;
}

// Capability of first usable backend; returns NONE placeholder when no usable backend.
inline GpuCaps ActiveCaps() {
    std::vector<GpuCaps> bs = Backends();
    for (size_t i = 0; i < bs.size(); ++i) if (bs[i].usable) return bs[i];
    GpuCaps none;
    none.note = "no usable GPU backend";
    return none;
}

} // namespace Gpu