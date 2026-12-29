// ============================================================
// src/85_gpu_runtime.h - GPU runtime interface dispatch
//   (MYRIAD_ENABLE_CUDA, plus opt-in extension backends OPENCL/HIP/SYCL/METAL)
// ============================================================
// Compile time: -DMYRIAD_ENABLE_CUDA=1 and compile/link myriad_cuda.cu, and/or
//               -DMYRIAD_ENABLE_OPENCL=1 etc. and link the matching extension
//               module from extensions/<be>/.
// Runtime: auto-dispatch is off by default; when Enabled() is false all normal
//          operations use CPU. After Enable(), multiply/square reaching the
//          threshold may auto-dispatch to GPU (CUDA path in mulAbs; extension
//          backends are reachable through the explicit Gpu::Mul / MulBatch API).
//          Disable() switches back to CPU immediately.
// Backend priority: CUDA, OpenCL, HIP, SYCL, Metal. Selection policy
// (Gpu::SelectPlan) sends unverified backends back to CPU unless the user sets
// MYRIAD_GPU_ALLOW_UNVERIFIED=1. Every backend failure falls back to CPU.
// ============================================================
#if MYRIAD_ENABLE_CUDA || MYRIAD_ENABLE_OPENCL || MYRIAD_ENABLE_HIP || MYRIAD_ENABLE_SYCL || MYRIAD_ENABLE_METAL
namespace Gpu {

// If no usable GPU device exists, no backend is initialized or occupied.
inline bool Available() { return Probe(); }

// Whether auto-dispatch is enabled now (default false).
inline bool Enabled() {
#if MYRIAD_ENABLE_CUDA
    if (myriad_cuda_enabled()) return true;
#endif
#if MYRIAD_ENABLE_OPENCL
    if (myriad_opencl_enabled()) return true;
#endif
#if MYRIAD_ENABLE_HIP
    if (myriad_hip_enabled()) return true;
#endif
#if MYRIAD_ENABLE_SYCL
    if (myriad_sycl_enabled()) return true;
#endif
#if MYRIAD_ENABLE_METAL
    if (myriad_metal_enabled()) return true;
#endif
    return false;
}

// Manual switch: toggles every compiled backend.
inline void SetEnabled(bool on) {
#if MYRIAD_ENABLE_CUDA
    myriad_cuda_set_enabled(on ? 1 : 0); gpu_detail::resetState();
#endif
#if MYRIAD_ENABLE_OPENCL
    myriad_opencl_set_enabled(on ? 1 : 0);
#endif
#if MYRIAD_ENABLE_HIP
    myriad_hip_set_enabled(on ? 1 : 0);
#endif
#if MYRIAD_ENABLE_SYCL
    myriad_sycl_set_enabled(on ? 1 : 0);
#endif
#if MYRIAD_ENABLE_METAL
    myriad_metal_set_enabled(on ? 1 : 0);
#endif
}
inline void Enable() { SetEnabled(true); }
inline void Disable() { SetEnabled(false); }
inline void ResetState() {
#if MYRIAD_ENABLE_CUDA
    gpu_detail::resetState();
#endif
}
// Release GPU memory held by this thread; rebuilt on next call.
inline void Release() {
#if MYRIAD_ENABLE_CUDA
    myriad_cuda_release(); gpu_detail::resetState();
#endif
#if MYRIAD_ENABLE_OPENCL
    myriad_opencl_release();
#endif
#if MYRIAD_ENABLE_HIP
    myriad_hip_release();
#endif
#if MYRIAD_ENABLE_SYCL
    myriad_sycl_release();
#endif
#if MYRIAD_ENABLE_METAL
    myriad_metal_release();
#endif
}

// Unified device/GPU query; returns "GPU: none" when no usable GPU.
inline std::string Info() {
    std::vector<GpuCaps> bs = Backends();
    std::string s;
    for (size_t i = 0; i < bs.size(); ++i) {
        if (!bs[i].usable) continue;
        if (!s.empty()) s += " ; ";
        s += bs[i].name;
        s += " [";
        s += gpuApiName(bs[i].backendApi);
        s += bs[i].verified ? ", verified]" : ", unverified]";
    }
    if (s.empty()) return std::string("GPU: none");
    return s;
}

// Real GPU multiply: on success returns true and writes out (signed result);
// on failure returns false and the caller falls back to CPU.
inline bool Mul(const BigInt &a, const BigInt &b, BigInt &out) {
    size_t la = a.d.size(), lb = b.d.size();
    if (la == 0 || lb == 0) return false;
    std::vector<GpuCaps> bs = Backends();
    int idx = -1;
    GpuPlan plan = SelectBestBackend(bs, la, lb, &idx);
    if (!plan.useGpu || idx < 0) return false;
    const GpuCaps &c = bs[(size_t)idx];
    bool square = (&a == &b);
#if MYRIAD_ENABLE_CUDA
    if (c.backendApi == GpuApi::ApiCuda) {
        if (!gpu_detail::deviceOk()) return false;
        BigInt r;
        if (!gpu_detail::callMul(a, b, square, true, r)) return false;
        r.neg = (a.neg != b.neg) && !r.isZero();
        out = r;
        return true;
    }
#endif
#if MYRIAD_ENABLE_OPENCL || MYRIAD_ENABLE_HIP || MYRIAD_ENABLE_SYCL || MYRIAD_ENABLE_METAL
    {
        size_t need = la + lb + 4;
        GjVec od(need, 0);
        int outLen = 0;
        int rc = -1;
        int sq = square ? 1 : 0;
#if MYRIAD_ENABLE_OPENCL
        if (c.backendApi == GpuApi::ApiOpencl)
            rc = myriad_opencl_mul(a.d.data(), (int)la, b.d.data(), (int)lb, od.data(), &outLen, sq);
#endif
#if MYRIAD_ENABLE_HIP
        if (c.backendApi == GpuApi::ApiHip)
            rc = myriad_hip_mul(a.d.data(), (int)la, b.d.data(), (int)lb, od.data(), &outLen, sq);
#endif
#if MYRIAD_ENABLE_SYCL
        if (c.backendApi == GpuApi::ApiSycl)
            rc = myriad_sycl_mul(a.d.data(), (int)la, b.d.data(), (int)lb, od.data(), &outLen, sq);
#endif
#if MYRIAD_ENABLE_METAL
        if (c.backendApi == GpuApi::ApiMetal)
            rc = myriad_metal_mul(a.d.data(), (int)la, b.d.data(), (int)lb, od.data(), &outLen, sq);
#endif
        if (rc == 0 && outLen >= 0 && (size_t)outLen <= need) {
            BigInt r;
            r.d.assign(od.begin(), od.begin() + outLen);
            r.norm();
            r.neg = (a.neg != b.neg) && !r.isZero();
            out = r;
            return true;
        }
    }
#else
    (void)c;
#endif
    return false;
}

// Real GPU multiply: fallback return; failure automatically falls back to CPU.
inline BigInt Mul(const BigInt &a, const BigInt &b) {
    BigInt r;
    if (Mul(a, b, r)) return r;
    return mul(a, b);
}

// One multiply: out[i] = A[i] * B[i], i < min(A.size(), B.size())
//   CUDA: bucket by transform length then call myriad_cuda_batch_mul.
//   Other backends: per-item Gpu::Mul (with CPU fallback).
//   Returns success count; negative item -1 means empty result.
inline int MulBatch(const std::vector<BigInt> &A, const std::vector<BigInt> &B,
                    std::vector<BigInt> &out, int maxJobs = 0) {
    int m = (int)(A.size() < B.size() ? A.size() : B.size());
    if (m <= 0) return -1;
    out.resize((size_t)m);
#if MYRIAD_ENABLE_CUDA
    {
        std::vector<GpuCaps> bs = Backends();
        int cudaIdx = -1;
        for (size_t bi = 0; bi < bs.size(); ++bi) {
            if (bs[(size_t)bi].backendApi == GpuApi::ApiCuda && bs[(size_t)bi].usable) {
                cudaIdx = (int)bi;
                break;
            }
        }
        if (cudaIdx >= 0 && gpu_detail::deviceOk()) {
            int chunk = (maxJobs > 0) ? maxJobs : ::myriad::tuning::cudaBatchMax();
            if (chunk < 1) chunk = 1;
            if (chunk > 64) chunk = 64;
            std::vector<int> ns((size_t)m, 0);
            std::vector<int> uniq;
            std::vector<char> got((size_t)m, 0);
            int eligible = 0;
            for (int i = 0; i < m; i++) {
                if (A[(size_t)i].isZero() || B[(size_t)i].isZero()) {
                    out[(size_t)i] = BigInt(); got[(size_t)i] = 1; continue;
                }
                int la = (int)A[(size_t)i].d.size(), lb = (int)B[(size_t)i].d.size();
                GpuPlan p = SelectPlan(bs[(size_t)cudaIdx], (size_t)la, (size_t)lb);
                if (!p.useGpu) continue;  // below threshold/capacity: CPU fallback for this item
                int n = gpu_detail::transformLen((size_t)la, (size_t)lb);
                if (n <= 0 || n > (1 << 21)) continue;
                ns[(size_t)i] = n;
                ++eligible;
                bool seen = false;
                for (size_t j = 0; j < uniq.size(); j++) if (uniq[j] == n) { seen = true; break; }
                if (!seen) uniq.push_back(n);
            }
            if (eligible > 0) {
                for (size_t g = 0; g < uniq.size(); g++) {
                    std::vector<int> pick;
                    for (int i = 0; i < m; i++) if (ns[(size_t)i] == uniq[g]) pick.push_back(i);
                    for (size_t base = 0; base < pick.size(); base += (size_t)chunk) {
                        size_t end = base + (size_t)chunk; if (end > pick.size()) end = pick.size();
                        int jobs = (int)(end - base);
                        int lda = 1, ldb = 1, ldo = 1, n = uniq[g];
                        for (size_t t = base; t < end; t++) {
                            int i2 = pick[t];
                            int la = (int)A[(size_t)i2].d.size(), lb = (int)B[(size_t)i2].d.size();
                            if (la > lda) lda = la;
                            if (lb > ldb) ldb = lb;
                            if (la + lb > ldo) ldo = la + lb;
                        }
                        GjVec pa((size_t)lda * jobs, 0), pb((size_t)ldb * jobs, 0);
                        std::vector<int> las((size_t)jobs, 0), lbs((size_t)jobs, 0);
                        for (int j = 0; j < jobs; j++) {
                            int i2 = pick[(size_t)(base + (size_t)j)];
                            int la = (int)A[(size_t)i2].d.size(), lb = (int)B[(size_t)i2].d.size();
                            las[(size_t)j] = la; lbs[(size_t)j] = lb;
                            std::memcpy(&pa[(size_t)j * lda], A[(size_t)i2].d.data(), (size_t)la * sizeof(u64));
                            std::memcpy(&pb[(size_t)j * ldb], B[(size_t)i2].d.data(), (size_t)lb * sizeof(u64));
                        }
                        GjVec po((size_t)ldo * jobs, 0);
                        std::vector<int> olens((size_t)jobs, 0);
                        int rc = myriad_cuda_batch_mul(pa.data(), las.data(), pb.data(), lbs.data(),
                                                      jobs, lda, ldb, n, 0, po.data(), ldo, olens.data());
                        if (rc == 0) {
                            for (int j = 0; j < jobs; j++) {
                                int i2 = pick[(size_t)(base + (size_t)j)];
                                if (olens[(size_t)j] < 0) continue;
                                BigInt r;
                                r.d.assign(po.begin() + (size_t)j * ldo, po.begin() + (size_t)j * ldo + olens[(size_t)j]);
                                r.norm();
                                r.neg = (A[(size_t)i2].neg != B[(size_t)i2].neg) && !r.isZero();
                                out[(size_t)i2] = r;
                                got[(size_t)i2] = 1;
                            }
                        }
                    }
                }
                // Fallback: zero, trailing zeros, below-threshold and failed GPU items go to CPU.
                for (int i = 0; i < m; i++) {
                    if (got[(size_t)i]) continue;
                    out[(size_t)i] = mul(A[(size_t)i], B[(size_t)i]);
                }
                return m;
            }
        }
    }
#endif
#if MYRIAD_ENABLE_OPENCL || MYRIAD_ENABLE_HIP || MYRIAD_ENABLE_SYCL || MYRIAD_ENABLE_METAL
    for (int i = 0; i < m; i++) {
        BigInt r;
        if (!Mul(A[(size_t)i], B[(size_t)i], r)) r = mul(A[(size_t)i], B[(size_t)i]);
        out[(size_t)i] = r;
    }
    return m;
#else
    for (int i = 0; i < m; i++) out[(size_t)i] = mul(A[(size_t)i], B[(size_t)i]);
    return m;
#endif
}

} // namespace Gpu
#endif