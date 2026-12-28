// ============================================================
// src/85_gpu_runtime.h - GPU runtime interface dispatch (controlled by MYRIAD_ENABLE_CUDA)
// ============================================================
// ============================================================
//  GPU runtime interface (controlled by MYRIAD_ENABLE_CUDA, disabled by default)
//    Compile time: -DMYRIAD_ENABLE_CUDA=1 and compile/link myriad_cuda.cu.
//    Runtime: off by default; when Enabled() is false all normal operations use CPU;
//            after Enable(), multiply/square reaching MYRIAD_CUDA_MIN_LIMBS auto-dispatch to GPU;
//            Disable() switches back to CPU immediately.
//    Explicit Gpu::Mul / Gpu::MulBatch calls are not affected by auto switch (as long as enabled).
// ============================================================
#if MYRIAD_ENABLE_CUDA
namespace Gpu {

// If no usable NVIDIA device exists, CUDA is not initialized or occupied.
inline bool Available() { return myriad_cuda_probe() == 0; }
// Whether auto-dispatch is enabled now, default false; after calling, defaults to GPU.
inline bool Enabled() { return myriad_cuda_enabled() != 0; }
// Manual switch
inline void SetEnabled(bool on) { myriad_cuda_set_enabled(on ? 1 : 0); gpu_detail::resetState(); }
inline void Enable() { myriad_cuda_set_enabled(1); gpu_detail::resetState(); }
inline void Disable() { myriad_cuda_set_enabled(0); gpu_detail::resetState(); }
inline void ResetState() { gpu_detail::resetState(); }
// Release GPU memory held by this thread (context + twiddle tables); rebuilt on next call
inline void Release() { myriad_cuda_release(); gpu_detail::resetState(); }

// Unified device/GPU query; returns "GPU: none" when no usable GPU
inline std::string Info() {
    char name[160] = {0};
    int sm = 0, ccM = 0, ccM2 = 0, thr = 0;
    long long memMB = 0;
    if (myriad_cuda_info(name, 160, &sm, &memMB, &ccM, &ccM2, &thr) != 0)
        return std::string("GPU: none");
    char buf[768];
    std::snprintf(buf, sizeof(buf), "%s | SM %d | %lld MB | sm_%d%d | %d threads/SM",
                  name, sm, memMB, ccM, ccM2, thr);
    return std::string(buf);
}

// Real GPU multiply: on success returns true and writes out (negative); on failure false, caller falls back to CPU.
inline bool Mul(const BigInt &a, const BigInt &b, BigInt &out) {
    if (!gpu_detail::deviceOk()) return false;
    GpuPlan plan = SelectPlan(ActiveCaps(), a.d.size(), b.d.size());
    if (!plan.useGpu) return false;
    bool square = (&a == &b);
    BigInt r;
    if (!gpu_detail::callMul(a, b, square, true, r)) return false;
    r.neg = (a.neg != b.neg) && !r.isZero();
    out = r;
    return true;
}
// Real GPU multiply: fallback return; failure automatically falls back to CPU for correctness.
inline BigInt Mul(const BigInt &a, const BigInt &b) {
    BigInt r;
    if (Mul(a, b, r)) return r;
    return mul(a, b);
}

// One multiply: out[i] = A[i] * B[i], i < min(A.size(), B.size())
//   Bucket by transform length then call myriad_cuda_batch_mul; failed GPU results are handled by CPU fallback.
//   Returns success count; negative item -1 means empty result.
inline int MulBatch(const std::vector<BigInt> &A, const std::vector<BigInt> &B,
                    std::vector<BigInt> &out, int maxJobs = 0) {
    int m = (int)(A.size() < B.size() ? A.size() : B.size());
    if (m <= 0) return -1;
    out.resize((size_t)m);
    int chunk = (maxJobs > 0) ? maxJobs : ::myriad::tuning::cudaBatchMax();
    if (chunk < 1) chunk = 1;
    if (chunk > 64) chunk = 64;
    const bool gpu = gpu_detail::deviceOk() &&
        SelectPlan(ActiveCaps(), A[0].d.size(), B[0].d.size()).useGpu;

        // Group by transform length n
    std::vector<int> ns(m, 0), ids;
    std::vector<int> uniq;
    std::vector<char> got((size_t)m, 0);
    for (int i = 0; i < m; i++) {
        if (A[(size_t)i].isZero() || B[(size_t)i].isZero()) { out[(size_t)i] = BigInt(); got[(size_t)i] = 1; continue; }
        int la = (int)A[(size_t)i].d.size(), lb = (int)B[(size_t)i].d.size();
        int n = gpu_detail::transformLen((size_t)la, (size_t)lb);
        if (n > (1 << 21)) continue;
        ns[(size_t)i] = n;
        bool seen = false;
        for (size_t j = 0; j < uniq.size(); j++) if (uniq[j] == n) { seen = true; break; }
        if (!seen) uniq.push_back(n);
    }
    for (size_t g = 0; g < uniq.size(); g++) {
        std::vector<int> pick;
        for (int i = 0; i < m; i++) if (ns[(size_t)i] == uniq[g]) pick.push_back(i);
        for (size_t base = 0; base < pick.size(); base += (size_t)chunk) {
            size_t end = base + (size_t)chunk; if (end > pick.size()) end = pick.size();
            int jobs = (int)(end - base);
            int lda = 1, ldb = 1, n = uniq[g];
            for (size_t t = base; t < end; t++) {
                int i2 = pick[t];
                int la = (int)A[(size_t)i2].d.size(), lb = (int)B[(size_t)i2].d.size();
                if (la > lda) lda = la;
                if (lb > ldb) ldb = lb;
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
            int ldo = n + 4;
            GjVec po((size_t)ldo * jobs, 0);
            std::vector<int> olens((size_t)jobs, 0);
            int rc = -1;
            if (gpu)
                rc = myriad_cuda_batch_mul(pa.data(), las.data(), pb.data(), lbs.data(),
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
        // Fallback: zero, trailing zeros, infinite modulus, and failed GPU results are all computed on CPU
    for (int i = 0; i < m; i++) {
        if (got[(size_t)i]) continue;
        out[(size_t)i] = mul(A[(size_t)i], B[(size_t)i]);
    }
    return m;
}

} // namespace Gpu
#endif
