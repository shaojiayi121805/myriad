/* ============================================================
 * extensions/common/myriad_gpu_backend.h
 *
 * Shared C ABI between myriad.h's multi-vendor GPU registry
 * (src/87_gpu_multivendor.h) and the opt-in extension backends:
 *   OpenCL (extensions/opencl/myriad_opencl.cpp)
 *   HIP    (extensions/hip/myriad_hip.hip)
 *   SYCL   (extensions/sycl/myriad_sycl.cpp)
 *   Metal  (extensions/metal/myriad_metal.mm)
 *
 * The NVIDIA CUDA backend (myriad_cuda.cu) keeps its original ABI
 * (myriad_cuda_caps / myriad_cuda_mul / ...) and is not changed.
 *
 * This header is pure C (usable from C and C++), C++11 compatible,
 * and has no dependency besides <stdint.h> / <stddef.h>.
 * ============================================================ */
#ifndef MYRIAD_GPU_BACKEND_H
#define MYRIAD_GPU_BACKEND_H

#include <stdint.h>
#include <stddef.h>

#define MYRIAD_GPU_ABI_VERSION 1

/* Values must stay identical to GpuVendor::Id / GpuApi::Id in myriad.h */
enum MyriadGpuVendorId {
    MYRIAD_GPU_VENDOR_NONE = 0,
    MYRIAD_GPU_VENDOR_NVIDIA_CUDA = 1,
    MYRIAD_GPU_VENDOR_AMD_ROCM = 2,
    MYRIAD_GPU_VENDOR_INTEL = 3,
    MYRIAD_GPU_VENDOR_APPLE = 4,
    MYRIAD_GPU_VENDOR_OTHER = 5,
    MYRIAD_GPU_VENDOR_AMD_OPENCL = 6,
    MYRIAD_GPU_VENDOR_INTEL_SYCL = 7
};

enum MyriadGpuApiId {
    MYRIAD_GPU_API_NONE = 0,
    MYRIAD_GPU_API_CUDA = 1,
    MYRIAD_GPU_API_OPENCL = 2,
    MYRIAD_GPU_API_HIP = 3,
    MYRIAD_GPU_API_SYCL = 4,
    MYRIAD_GPU_API_METAL = 5
};

typedef struct MyriadGpuCapsC {
    int abiVersion;          /* must be MYRIAD_GPU_ABI_VERSION */
    int api;                 /* MyriadGpuApiId */
    int vendor;              /* MyriadGpuVendorId */
    int ccMajor;
    int ccMinor;
    int computeUnits;        /* SMs / OpenCL compute units / SYCL sub-groups / Metal cores */
    int smCount;             /* legacy alias for computeUnits where meaningful, else 0 */
    int warpSize;            /* warp / wave / subgroup / SIMD width; 0 = unknown */
    int integrated;          /* 1 = integrated / UMA device */
    long long totalGlobalMemMB;
    int maxThreadsPerSM;
    int maxWorkgroupSize;
    int maxNttLog;           /* max power-of-two log2 of transform length; 0 = unknown (treated as 21) */
    int coopLaunch;
    int fastPathOk;          /* 1 = the backend's fast path is usable on this device */
    int usable;              /* 1 = a usable device was found and kernels can run */
    int verified;            /* 1 = verified on real hardware by the project; 0 = unverified */
    char name[128];
    char note[192];
} MyriadGpuCapsC;

/*
 * Convention for each opt-in backend <be> in {opencl, hip, sycl, metal}:
 *
 *   int  myriad_<be>_caps(MyriadGpuCapsC *out);
 *        Fills *out (including abiVersion/api/vendor/usable/verified/name/note).
 *        Returns 0 when out->usable != 0, negative otherwise. Never throws.
 *
 *   int  myriad_<be>_set_enabled(int on);
 *   int  myriad_<be>_enabled(void);
 *
 *   int  myriad_<be>_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
 *                        uint64_t *out, int *outLen, int square);
 *        Writes little-endian 2^64 limbs to out (caller provides capacity
 *        la + lb + 4 limbs), sets *outLen to the produced limb count (>= 0),
 *        returns 0 on success. square != 0 is a hint that a == b.
 *
 *   int  myriad_<be>_batch_mul(const uint64_t *a, const int *la,
 *                        const uint64_t *b, const int *lb,
 *                        int jobs, int lda, int ldb, int n, int squareHint,
 *                        uint64_t *out, int ldo, int *outLens);
 *        Batched variant; job i inputs start at a + i*lda / b + i*ldb,
 *        output at out + i*ldo (capacity ldo limbs per job).
 *        outLens[i] = limb count written, or -1 for per-item failure.
 *        Returns 0 when the call itself succeeded (per-item failures reported
 *        via outLens[i] == -1). Negative return = whole call failed.
 *
 *   void myriad_<be>_release(void);
 *
 * Any negative return means: the caller must fall back to CPU (or to the next
 * backend). All implementations must be thread-safe for concurrent calls
 * unless documented otherwise.
 */
#endif /* MYRIAD_GPU_BACKEND_H */