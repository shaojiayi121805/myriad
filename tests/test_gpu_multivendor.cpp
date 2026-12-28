// ============================================================
// tests/test_gpu_multivendor.cpp -- offline tests for the
// multi-vendor GPU registry / selector (CUDA + opt-in extension backends).
//
// Pure selector tests need no GPU and no external library.
// When compiled with -DMYRIAD_ENABLE_OPENCL=1 (etc.) together with
// tests/stub_gpu_backends.cpp, the registry path (Gpu::Backends()) is
// exercised with test-only stub modules.
//
//   g++ -O2 -std=c++11 -I . tests/test_gpu_multivendor.cpp -o test_gpu_multivendor
//   g++ -O2 -std=c++11 -DMYRIAD_ENABLE_OPENCL=1 -I . \
//       tests/test_gpu_multivendor.cpp tests/stub_gpu_backends.cpp -o test_gpu_multivendor_ocl
// ============================================================
#include "myriad.h"
#include <cstdio>
#include <cstring>
#include <vector>

using namespace myriad;

static int g_checks = 0;
static int g_fail = 0;

static void check(bool cond, const char *tag) {
    ++g_checks;
    if (cond) {
        std::printf("PASS|%s\n", tag);
    } else {
        ++g_fail;
        std::printf("FAIL|%s\n", tag);
    }
}

static GpuCaps mockExt(int api, int vendor, int verified, int usable = 1,
                       int fastPathOk = 1, int maxNttLog = 21, int units = 32) {
    GpuCaps c;
    c.vendor = vendor;
    c.backendApi = api;
    c.backendImplemented = 1;
    c.verified = verified;
    c.usable = usable;
    c.fastPathOk = fastPathOk;
    c.maxNttLog = maxNttLog;
    c.smCount = units;
    c.computeUnits = units;
    c.name = "mock-ext";
    c.note = "mock";
    return c;
}

int main() {
    // 1. Unverified extension backends fall back to CPU by default.
    GpuCaps ocl = mockExt(GpuApi::ApiOpencl, GpuVendor::VendorAmdOpencl, 0);
    GpuPlan p = Gpu::SelectPlan(ocl, 20000, 20000, false);
    check(!p.useGpu && std::strstr(p.reason, "not hardware-verified") != nullptr,
          "opencl-unverified-default-cpu");
    p = Gpu::SelectPlan(ocl, 20000, 20000, true);
    check(p.useGpu, "opencl-unverified-optin-gpu");
    GpuCaps oclv = mockExt(GpuApi::ApiOpencl, GpuVendor::VendorAmdOpencl, 1);
    check(Gpu::SelectPlan(oclv, 20000, 20000, false).useGpu, "opencl-verified-gpu");

    // 2. HIP / SYCL / Metal unverified -> CPU; verified -> GPU.
    GpuCaps hip = mockExt(GpuApi::ApiHip, GpuVendor::VendorAmdRocm, 0);
    GpuCaps sycl = mockExt(GpuApi::ApiSycl, GpuVendor::VendorIntelSycl, 0);
    GpuCaps metal = mockExt(GpuApi::ApiMetal, GpuVendor::VendorApple, 0);
    check(!Gpu::SelectPlan(hip, 20000, 20000, false).useGpu, "hip-unverified-default-cpu");
    check(!Gpu::SelectPlan(sycl, 20000, 20000, false).useGpu, "sycl-unverified-default-cpu");
    check(!Gpu::SelectPlan(metal, 20000, 20000, false).useGpu, "metal-unverified-default-cpu");
    check(Gpu::SelectPlan(hip, 20000, 20000, true).useGpu, "hip-unverified-optin-gpu");
    check(Gpu::SelectPlan(sycl, 20000, 20000, true).useGpu, "sycl-unverified-optin-gpu");
    check(Gpu::SelectPlan(metal, 20000, 20000, true).useGpu, "metal-unverified-optin-gpu");

    // 3. Legacy vendor-only mock (no extension fields): still "not implemented".
    GpuCaps legacyAmd;
    legacyAmd.vendor = GpuVendor::VendorAmdRocm;
    legacyAmd.usable = 1;
    legacyAmd.fastPathOk = 1;
    legacyAmd.maxNttLog = 21;
    GpuPlan lp = Gpu::SelectPlan(legacyAmd, 20000, 20000, true);
    check(!lp.useGpu && std::strstr(lp.reason, "not implemented") != nullptr,
          "legacy-vendor-mock-not-implemented");

    // 4. Extension backend size/capacity/capability limits.
    check(!Gpu::SelectPlan(oclv, 10, 10, false).useGpu, "ext-tiny-threshold-cpu");
    GpuCaps oclCap = mockExt(GpuApi::ApiOpencl, GpuVendor::VendorAmdOpencl, 1, 1, 1, 12);
    check(!Gpu::SelectPlan(oclCap, 20000, 20000, false).useGpu, "ext-oversized-capacity-cpu");
    GpuCaps oclSlow = mockExt(GpuApi::ApiOpencl, GpuVendor::VendorAmdOpencl, 1, 1, 0);
    GpuPlan sp = Gpu::SelectPlan(oclSlow, 20000, 20000, false);
    check(!sp.useGpu && std::strstr(sp.reason, "insufficient") != nullptr,
          "ext-fastpath0-cpu");

    // 5. Priority order: CUDA > OpenCL > HIP > SYCL > Metal; unusable skipped.
    {
        std::vector<GpuCaps> bs;
        GpuCaps cudaDown;
        cudaDown.vendor = GpuVendor::VendorNvidiaCuda;
        cudaDown.backendApi = GpuApi::ApiCuda;
        cudaDown.backendImplemented = 1;
        cudaDown.verified = 1;
        cudaDown.usable = 0;
        bs.push_back(cudaDown);
        bs.push_back(oclv);
        GpuCaps hipv = mockExt(GpuApi::ApiHip, GpuVendor::VendorAmdRocm, 1);
        bs.push_back(hipv);
        int idx = -1;
        GpuPlan bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, false);
        check(bp.useGpu && idx == 1, "priority-skip-unusable-cuda-pick-opencl");
        bs[1].usable = 0;
        bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, false);
        check(bp.useGpu && idx == 2, "priority-fallback-to-hip");
        bs[2].usable = 0;
        bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, false);
        check(!bp.useGpu && idx == -1, "priority-none-usable-cpu");
    }

    // 6. Unverified entries skipped unless opted in.
    {
        std::vector<GpuCaps> bs;
        bs.push_back(ocl);
        bs.push_back(hip);
        int idx = -1;
        GpuPlan bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, false);
        check(!bp.useGpu && idx == -1, "all-unverified-default-cpu");
        bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, true);
        check(bp.useGpu && idx == 0, "all-unverified-optin-pick-opencl");
    }

    // 7. API names for diagnostics.
    check(std::strcmp(Gpu::gpuApiName(GpuApi::ApiCuda), "cuda") == 0 &&
          std::strcmp(Gpu::gpuApiName(GpuApi::ApiOpencl), "opencl") == 0 &&
          std::strcmp(Gpu::gpuApiName(GpuApi::ApiHip), "hip") == 0 &&
          std::strcmp(Gpu::gpuApiName(GpuApi::ApiSycl), "sycl") == 0 &&
          std::strcmp(Gpu::gpuApiName(GpuApi::ApiMetal), "metal") == 0,
          "api-names");

#if MYRIAD_ENABLE_OPENCL || MYRIAD_ENABLE_HIP || MYRIAD_ENABLE_SYCL || MYRIAD_ENABLE_METAL
    // 8. Registry path with test-only stub modules (tests/stub_gpu_backends.cpp).
    {
        std::vector<GpuCaps> bs = Gpu::Backends();
        int expectExt = 0;
#if MYRIAD_ENABLE_OPENCL
        ++expectExt;
#endif
#if MYRIAD_ENABLE_HIP
        ++expectExt;
#endif
#if MYRIAD_ENABLE_SYCL
        ++expectExt;
#endif
#if MYRIAD_ENABLE_METAL
        ++expectExt;
#endif
        int foundExt = 0;
        int openclIdx = -1, hipIdx = -1, syclIdx = -1, metalIdx = -1;
        for (size_t i = 0; i < bs.size(); ++i) {
            if (bs[i].backendApi != GpuApi::ApiNone && bs[i].backendApi != GpuApi::ApiCuda) {
                ++foundExt;
                check(bs[i].backendImplemented == 1 && bs[i].verified == 0 && bs[i].usable == 1,
                      "stub-entry-flags");
                if (bs[i].backendApi == GpuApi::ApiOpencl) openclIdx = (int)i;
                if (bs[i].backendApi == GpuApi::ApiHip) hipIdx = (int)i;
                if (bs[i].backendApi == GpuApi::ApiSycl) syclIdx = (int)i;
                if (bs[i].backendApi == GpuApi::ApiMetal) metalIdx = (int)i;
            }
        }
        check(foundExt == expectExt, "registry-found-expected-ext-count");
#if MYRIAD_ENABLE_OPENCL
        check(openclIdx > 0, "registry-opencl-after-cuda");
#endif
#if MYRIAD_ENABLE_HIP
        check(hipIdx > 0, "registry-hip-after-cuda");
#endif
#if MYRIAD_ENABLE_SYCL
        check(syclIdx > 0, "registry-sycl-after-cuda");
#endif
#if MYRIAD_ENABLE_METAL
        check(metalIdx > 0, "registry-metal-after-cuda");
#endif
        // Default: unverified stubs fall back to CPU; opt-in picks first ext.
        int idx = -1;
        GpuPlan bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, false);
        check(!bp.useGpu && idx == -1, "registry-unverified-default-cpu");
        bp = Gpu::SelectBestBackend(bs, 20000, 20000, &idx, true);
        check(bp.useGpu && idx > 0, "registry-unverified-optin-gpu");
        // Stub mul returns failure -> Gpu::Mul falls back to CPU and stays correct.
        BigInt a(0), b(0);
        a = BigInt("123456789012345678901234567890");
        b = BigInt("987654321098765432109876543210");
        BigInt g = Gpu::Mul(a, b);
        check(g == a * b, "gpu-mul-stub-failure-cpu-fallback");
        std::string info = Gpu::Info();
        check(info.find("unverified") != std::string::npos || info.find("GPU: none") != std::string::npos,
              "info-string");
    }
#else
    // 8. Default build: only the NONE placeholder exists.
    {
        std::vector<GpuCaps> bs = Gpu::Backends();
        check(bs.size() == 1 && bs[0].usable == 0 && !Gpu::Probe(), "default-no-backend");
    }
#endif

    std::printf("=== MULTIVENDOR_TEST checks=%d fail=%d ===\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}