// ============================================================
// tests/stub_gpu_backends.cpp -- TEST-ONLY stub GPU backend modules.
//
// This is NOT a real backend. It implements the C ABI declared in
// extensions/common/myriad_gpu_backend.h / src/87_gpu_multivendor.h with
// fixed "usable but unverified" caps and a mul() that always fails, so
// offline tests can exercise the registry path, priority order and CPU
// fallback without any GPU hardware, driver or toolchain.
//
// NOTE: this file includes only the C ABI header (not myriad.h) because
// myriad.h is a single-TU header and must not be included twice in one link.
//
// Build example:
//   g++ -O2 -std=c++11 -DMYRIAD_ENABLE_OPENCL=1 -DMYRIAD_ENABLE_HIP=1 \
//       -I . tests/test_gpu_multivendor.cpp tests/stub_gpu_backends.cpp -o t
// ============================================================
#include "../extensions/common/myriad_gpu_backend.h"
#include <cstring>
#include <cstdio>

static void stubCaps(MyriadGpuCapsC *out, int api, int vendor, const char *name,
                     const char *note) {
    if (!out) return;
    std::memset(out, 0, sizeof(*out));
    out->abiVersion = MYRIAD_GPU_ABI_VERSION;
    out->api = api;
    out->vendor = vendor;
    out->computeUnits = 32;
    out->smCount = 32;
    out->warpSize = 32;
    out->totalGlobalMemMB = 8192;
    out->maxNttLog = 21;
    out->fastPathOk = 1;
    out->usable = 1;
    out->verified = 0; /* stub: never claim hardware verification */
    std::snprintf(out->name, sizeof(out->name), "%s", name);
    std::snprintf(out->note, sizeof(out->note), "%s", note);
}

extern "C" {
#if MYRIAD_ENABLE_OPENCL
int myriad_opencl_caps(MyriadGpuCapsC *out) {
    stubCaps(out, MYRIAD_GPU_API_OPENCL, MYRIAD_GPU_VENDOR_AMD_OPENCL,
             "stub-opencl", "test-only stub, not a real backend");
    return 0;
}
int myriad_opencl_set_enabled(int on) { (void)on; return 0; }
int myriad_opencl_enabled(void) { return 0; }
int myriad_opencl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                      uint64_t *out, int *outLen, int square) {
    (void)a; (void)la; (void)b; (void)lb; (void)out; (void)square;
    if (outLen) *outLen = 0;
    return -3; /* force CPU fallback */
}
int myriad_opencl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                            int jobs, int lda, int ldb, int n, int squareHint,
                            uint64_t *out, int ldo, int *outLens) {
    (void)a; (void)la; (void)b; (void)lb; (void)jobs; (void)lda; (void)ldb; (void)n;
    (void)squareHint; (void)out; (void)ldo; (void)outLens;
    return -3;
}
void myriad_opencl_release(void) {}
#endif
#if MYRIAD_ENABLE_HIP
int myriad_hip_caps(MyriadGpuCapsC *out) {
    stubCaps(out, MYRIAD_GPU_API_HIP, MYRIAD_GPU_VENDOR_AMD_ROCM,
             "stub-hip", "test-only stub, not a real backend");
    return 0;
}
int myriad_hip_set_enabled(int on) { (void)on; return 0; }
int myriad_hip_enabled(void) { return 0; }
int myriad_hip_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                   uint64_t *out, int *outLen, int square) {
    (void)a; (void)la; (void)b; (void)lb; (void)out; (void)square;
    if (outLen) *outLen = 0;
    return -3;
}
int myriad_hip_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                         int jobs, int lda, int ldb, int n, int squareHint,
                         uint64_t *out, int ldo, int *outLens) {
    (void)a; (void)la; (void)b; (void)lb; (void)jobs; (void)lda; (void)ldb; (void)n;
    (void)squareHint; (void)out; (void)ldo; (void)outLens;
    return -3;
}
void myriad_hip_release(void) {}
#endif
#if MYRIAD_ENABLE_SYCL
int myriad_sycl_caps(MyriadGpuCapsC *out) {
    stubCaps(out, MYRIAD_GPU_API_SYCL, MYRIAD_GPU_VENDOR_INTEL_SYCL,
             "stub-sycl", "test-only stub, not a real backend");
    return 0;
}
int myriad_sycl_set_enabled(int on) { (void)on; return 0; }
int myriad_sycl_enabled(void) { return 0; }
int myriad_sycl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                    uint64_t *out, int *outLen, int square) {
    (void)a; (void)la; (void)b; (void)lb; (void)out; (void)square;
    if (outLen) *outLen = 0;
    return -3;
}
int myriad_sycl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                          int jobs, int lda, int ldb, int n, int squareHint,
                          uint64_t *out, int ldo, int *outLens) {
    (void)a; (void)la; (void)b; (void)lb; (void)jobs; (void)lda; (void)ldb; (void)n;
    (void)squareHint; (void)out; (void)ldo; (void)outLens;
    return -3;
}
void myriad_sycl_release(void) {}
#endif
#if MYRIAD_ENABLE_METAL
int myriad_metal_caps(MyriadGpuCapsC *out) {
    stubCaps(out, MYRIAD_GPU_API_METAL, MYRIAD_GPU_VENDOR_APPLE,
             "stub-metal", "test-only stub, not a real backend");
    return 0;
}
int myriad_metal_set_enabled(int on) { (void)on; return 0; }
int myriad_metal_enabled(void) { return 0; }
int myriad_metal_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                     uint64_t *out, int *outLen, int square) {
    (void)a; (void)la; (void)b; (void)lb; (void)out; (void)square;
    if (outLen) *outLen = 0;
    return -3;
}
int myriad_metal_batch_mul(const uint64_t *a, const int *la, const uint64_t *b, const int *lb,
                           int jobs, int lda, int ldb, int n, int squareHint,
                           uint64_t *out, int ldo, int *outLens) {
    (void)a; (void)la; (void)b; (void)lb; (void)jobs; (void)lda; (void)ldb; (void)n;
    (void)squareHint; (void)out; (void)ldo; (void)outLens;
    return -3;
}
void myriad_metal_release(void) {}
#endif
} // extern "C"