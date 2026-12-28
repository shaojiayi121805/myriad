// ============================================================
// src/87_gpu_multivendor.h - opt-in extension GPU backend registry
// ============================================================
// Extension backends (OpenCL / HIP / SYCL / Metal) are separate translation
// units compiled in by the user, each exporting the C ABI described in
// extensions/common/myriad_gpu_backend.h. They are enabled at compile time:
//   -DMYRIAD_ENABLE_OPENCL=1   link extensions/opencl/myriad_opencl.cpp
//   -DMYRIAD_ENABLE_HIP=1      link extensions/hip/myriad_hip.hip
//   -DMYRIAD_ENABLE_SYCL=1     link extensions/sycl/myriad_sycl.cpp
//   -DMYRIAD_ENABLE_METAL=1    link extensions/metal/myriad_metal.mm
// (defaults are 0, defined in src/86_gpu_adaptive.h)
//
// Priority order appended after CUDA: OpenCL, HIP, SYCL, Metal.
// Selection/verification policy lives in Gpu::SelectPlan (src/86):
// a backend is only selected when usable AND hardware-verified (verified==1),
// unless MYRIAD_GPU_ALLOW_UNVERIFIED=1 is set; otherwise CPU fallback.
// ============================================================
#ifndef MYRIAD_GPU_CAPS_C_DEFINED
#define MYRIAD_GPU_CAPS_C_DEFINED
typedef struct MyriadGpuCapsC {
    int abiVersion;
    int api;
    int vendor;
    int ccMajor;
    int ccMinor;
    int computeUnits;
    int smCount;
    int warpSize;
    int integrated;
    long long totalGlobalMemMB;
    int maxThreadsPerSM;
    int maxWorkgroupSize;
    int maxNttLog;
    int coopLaunch;
    int fastPathOk;
    int usable;
    int verified;
    char name[128];
    char note[192];
} MyriadGpuCapsC;
#endif

#if MYRIAD_ENABLE_OPENCL || MYRIAD_ENABLE_HIP || MYRIAD_ENABLE_SYCL || MYRIAD_ENABLE_METAL
extern "C" {
#if MYRIAD_ENABLE_OPENCL
int  myriad_opencl_caps(MyriadGpuCapsC *out);
int  myriad_opencl_set_enabled(int on);
int  myriad_opencl_enabled(void);
int  myriad_opencl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                       uint64_t *out, int *outLen, int square);
int  myriad_opencl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                             int jobs, int lda, int ldb, int n, int squareHint,
                             uint64_t *out, int ldo, int *outLens);
void myriad_opencl_release(void);
#endif
#if MYRIAD_ENABLE_HIP
int  myriad_hip_caps(MyriadGpuCapsC *out);
int  myriad_hip_set_enabled(int on);
int  myriad_hip_enabled(void);
int  myriad_hip_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                    uint64_t *out, int *outLen, int square);
int  myriad_hip_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                          int jobs, int lda, int ldb, int n, int squareHint,
                          uint64_t *out, int ldo, int *outLens);
void myriad_hip_release(void);
#endif
#if MYRIAD_ENABLE_SYCL
int  myriad_sycl_caps(MyriadGpuCapsC *out);
int  myriad_sycl_set_enabled(int on);
int  myriad_sycl_enabled(void);
int  myriad_sycl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                     uint64_t *out, int *outLen, int square);
int  myriad_sycl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                           int jobs, int lda, int ldb, int n, int squareHint,
                           uint64_t *out, int ldo, int *outLens);
void myriad_sycl_release(void);
#endif
#if MYRIAD_ENABLE_METAL
int  myriad_metal_caps(MyriadGpuCapsC *out);
int  myriad_metal_set_enabled(int on);
int  myriad_metal_enabled(void);
int  myriad_metal_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                      uint64_t *out, int *outLen, int square);
int  myriad_metal_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                            int jobs, int lda, int ldb, int n, int squareHint,
                            uint64_t *out, int ldo, int *outLens);
void myriad_metal_release(void);
#endif
}
#endif

namespace Gpu {

inline const char *gpuApiName(int api) {
    switch (api) {
        case GpuApi::ApiCuda: return "cuda";
        case GpuApi::ApiOpencl: return "opencl";
        case GpuApi::ApiHip: return "hip";
        case GpuApi::ApiSycl: return "sycl";
        case GpuApi::ApiMetal: return "metal";
        default: return "none";
    }
}

// Convert a C ABI caps report into GpuCaps and append it to out.
inline void gpuAppendExtCaps(std::vector<GpuCaps> &out, int expectApi,
                             const MyriadGpuCapsC &rc, int rcStatus) {
    GpuCaps c;
    c.backendApi = expectApi;
    c.vendor = rc.vendor >= 0 ? rc.vendor : GpuVendor::VendorOther;
    c.name = rc.name[0] ? std::string(rc.name) : std::string("unknown device");
    c.note = rc.note;
    c.ccMajor = rc.ccMajor;
    c.ccMinor = rc.ccMinor;
    c.smCount = rc.smCount > 0 ? rc.smCount : rc.computeUnits;
    c.warpSize = rc.warpSize;
    c.integrated = rc.integrated;
    c.totalGlobalMemMB = rc.totalGlobalMemMB;
    c.sharedMemPerBlock = (size_t)0;
    c.sharedMemPerBlockOptin = (size_t)0;
    c.coopLaunch = rc.coopLaunch;
    c.maxThreadsPerSM = rc.maxThreadsPerSM;
    c.maxWorkgroupSize = rc.maxWorkgroupSize;
    c.maxNttLog = rc.maxNttLog;
    c.fastPathOk = rc.fastPathOk;
    c.usable = (rcStatus == 0 && rc.usable && rc.abiVersion == 1) ? 1 : 0;
    c.verified = rc.verified ? 1 : 0;
    c.backendImplemented = 1;
    if (rc.abiVersion != 1 && c.note.empty())
        c.note = "extension backend ABI version mismatch";
    out.push_back(c);
}

inline void probeMultivendorBackends(std::vector<GpuCaps> &out) {
#if MYRIAD_ENABLE_OPENCL
    {
        MyriadGpuCapsC rc;
        std::memset(&rc, 0, sizeof(rc));
        int st = myriad_opencl_caps(&rc);
        gpuAppendExtCaps(out, GpuApi::ApiOpencl, rc, st);
    }
#endif
#if MYRIAD_ENABLE_HIP
    {
        MyriadGpuCapsC rc;
        std::memset(&rc, 0, sizeof(rc));
        int st = myriad_hip_caps(&rc);
        gpuAppendExtCaps(out, GpuApi::ApiHip, rc, st);
    }
#endif
#if MYRIAD_ENABLE_SYCL
    {
        MyriadGpuCapsC rc;
        std::memset(&rc, 0, sizeof(rc));
        int st = myriad_sycl_caps(&rc);
        gpuAppendExtCaps(out, GpuApi::ApiSycl, rc, st);
    }
#endif
#if MYRIAD_ENABLE_METAL
    {
        MyriadGpuCapsC rc;
        std::memset(&rc, 0, sizeof(rc));
        int st = myriad_metal_caps(&rc);
        gpuAppendExtCaps(out, GpuApi::ApiMetal, rc, st);
    }
#endif
}

} // namespace Gpu