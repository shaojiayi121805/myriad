// ============================================================
// src/86_gpu_adaptive.h - multi-backend/vendor GPU abstraction and pure selector
// ============================================================
// Design:
//   - Vendor enum: NVIDIA CUDA is the only backend with a real probe implementation; AMD/Intel/Apple are
//     reserved placeholders returning unavailable, documented as "not implemented/not verified", not claimed supported.
//   - SelectPlan is pure: does not link CUDA or touch devices, unit-testable offline/without GPU.
//   - Compiles even when MYRIAD_ENABLE_CUDA=0; Backends() returns only a NONE placeholder.
// ============================================================
#if MYRIAD_ENABLE_CUDA
extern "C" int myriad_cuda_caps(int *ccMajor, int *ccMinor, int *smCount, int *warpSize,
    int *integrated, long long *memMB, size_t *shMem, size_t *shMemOptin,
    int *coop, int *thr, int *maxNttLog, int *fastPathOk, int *usable);
#endif

namespace GpuVendor {
enum Id {
    VendorNone = 0,
    VendorNvidiaCuda = 1,
        VendorAmdRocm = 2,   // reserved placeholder: not implemented/not verified
        VendorIntel = 3,     // reserved placeholder: not implemented/not verified
        VendorApple = 4,     // reserved placeholder: not implemented/not verified
    VendorOther = 5
};
}

struct GpuCaps {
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
};

struct GpuPlan {
    bool useGpu;
    int vendor;
    const char *reason;
};

namespace Gpu {

// Pure function: select path by device capability and task size. na/nb are operand limb counts.
inline GpuPlan SelectPlan(const GpuCaps &c, size_t na, size_t nb) {
        if (!c.usable) return GpuPlan{false, c.vendor, "backend/device unavailable"};
    if (c.vendor != GpuVendor::VendorNvidiaCuda)
                return GpuPlan{false, c.vendor, "vendor backend not implemented/not verified"};
    size_t needw = 2 * (na + nb) - 1;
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

// List detected backends. Returns only NONE placeholder when CUDA is not compiled.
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
        c.ccMajor = ccM; c.ccMinor = ccm;
        c.smCount = sm; c.warpSize = warp; c.integrated = intg;
        c.totalGlobalMemMB = memMB;
        c.sharedMemPerBlock = sh; c.sharedMemPerBlockOptin = shOpt;
        c.coopLaunch = coop; c.maxThreadsPerSM = thr;
        c.maxNttLog = maxK; c.fastPathOk = fast; c.usable = usable;
                c.note = "NVIDIA CUDA (locally measured backend)";
        out.push_back(c);
    } else {
                GpuCaps c; c.usable = 0; c.note = "CUDA probe failed: no usable NVIDIA device";
        out.push_back(c);
    }
#else
    GpuCaps c;
    c.vendor = GpuVendor::VendorNone;
    c.usable = 0;
        c.note = "CUDA backend not compiled (MYRIAD_ENABLE_CUDA=0); other vendor backends not implemented";
    out.push_back(c);
#endif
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
