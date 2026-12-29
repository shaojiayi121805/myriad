// ============================================================
// src/05_tuning.h - runtime hardware adaptation and threshold overrides
// ============================================================
// Design goals:
//   1. All thresholds are based on compile-time defaults in config/myriad_thresholds.h
//      (inlined into the single header); no per-CPU measured values are hard-coded at call sites.
//   2. On first use, read environment overrides once (same name as macro, e.g. MYRIAD_NTT_THRESH=4096);
//      compile-time constant hot paths read the cached RuntimeConfig, with no startup benchmark.
//   3. Conservatively adapt to available CPU threads: single-thread/single-core disables parallel dispatch,
//      and the thread-pool cap follows hardware (old code hard-coded 16, wasting 32/64-core machines).
//   4. SIMD backend is chosen at runtime via gjcpu CPUID/XGETBV (x86) or compile-time arch (ARM64),
//      selecting the highest usable ISA; MYRIAD_FORCE_BACKEND (compat GJ_FORCE_BACKEND)
//      =scalar|sse2|avx1|avx2|avx512|neon forces downgrade; unsupported targets safely fall back
//      to the highest actually available backend.
//   Note: ARM64 implements only basic NEON limb primitives (add/sub/xor/shift); no SVE,
//   NEON inline multiply kernel, or ARM specialization of high-level NTT/FFT; other paths use scalar C++.
namespace tuning {

struct RuntimeConfig {
        // multiplication / NTT / FFT
    size_t karaThresh, sqrKaraThresh, toomThresh, toomMulThresh, toom4Thresh;
    size_t kparMin, kparMax, nttThresh, fftThresh, fftMaxN;
    size_t gjNttThreshold, gjMpnKaraTh;
        // division
    size_t gjBzThreshold, gjBzBase, bzBase, gjDivNewtonMin, divDcMin;
        // GCD / extended GCD
    size_t egcdHalfStop, egcdHalfMin, egcdHalfNum, egcdHalfDen;
    size_t hgcdBase, hgcdOneStepMin, hgcdFixedSwitch, hgcdOneNum, hgcdOneDen;
    size_t hgcdTargetNum, hgcdTargetDen, gcdFixedMax;
        // parallel / radix / BigFloat fast path
    size_t parMin, parMax, parseParMinK, parseParMin, decParMin, parseLeaf, decLeaf, decRecMinChunks;
    size_t bfdecPrecMax, bfdecAddPrecMax, bfdecSubPrecMax, bfdecMulPrecMax, bfdecDivPrecMax, bfdecExpDiffMax;
        // SIMD dispatch thresholds
    size_t sse2Min, avx2Min, avx512Min, neonMin;
    size_t xorSse2Min, xorAvx1Min, xorAvx2Min, xorAvx512Min, xorNeonMin;
    size_t shiftSse2Min, shiftAvx2Min, shiftAvx512Min, shiftNeonMin;
        // CUDA auto-dispatch / batching
    size_t gjCudaMinLimbs, gjCudaBatchMax, cudaMinLimbs, cudaBatchMax;
        // runtime environment
    unsigned cpuThreads;
    int maxThreads;
    const char *cpuArch;
    const char *profile;
};

inline bool envPresent(const char *name) {
    const char *e = std::getenv(name);
    return e && *e;
}
inline bool envUnsigned(const char *name, unsigned long long &out) {
    const char *e = std::getenv(name);
    if (!e || !*e) return false;
    char *end = nullptr;
    unsigned long long v = std::strtoull(e, &end, 10);
    if (end == e) return false;
    out = v;
    return true;
}
inline size_t envSize(const char *name, size_t def) {
    unsigned long long v = 0;
    return envUnsigned(name, v) ? (size_t)v : def;
}
inline int envInt(const char *name, int def) {
    unsigned long long v = 0;
    return envUnsigned(name, v) ? (int)v : def;
}
inline const char *archName() {
#if defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "aarch64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#elif defined(__arm__) || defined(_M_ARM)
    return "arm32";
#elif defined(__riscv)
    return "riscv";
#else
    return "unknown";
#endif
}

// ---- CPU-feature profile tiers ----
// Tiers: legacy (x86 AVX2/untuned), avx512 (x86 with AVX-512 detected), generic (other arches).
enum ProfileId { PROFILE_LEGACY = 0, PROFILE_AVX512 = 1, PROFILE_GENERIC = 2 };

inline const char *profileName(ProfileId p) {
    switch (p) {
        case PROFILE_AVX512:  return "avx512";
        case PROFILE_GENERIC: return "generic";
        default:              return "legacy";
    }
}

// MYRIAD_PROFILE=auto|legacy|avx512|generic; invalid values safely fall back to auto (probe-based).
inline ProfileId resolveProfile() {
    const char *e = std::getenv("MYRIAD_PROFILE");
    if (e && *e) {
        if (std::strcmp(e, "legacy") == 0) return PROFILE_LEGACY;
        if (std::strcmp(e, "avx512") == 0) return PROFILE_AVX512;
        if (std::strcmp(e, "generic") == 0) return PROFILE_GENERIC;
    }
#if defined(__aarch64__) || defined(_M_ARM64) || defined(__arm__) || defined(_M_ARM) || defined(__riscv)
    return PROFILE_GENERIC;
#else
    if (::gjcpu::hasAvx512()) return PROFILE_AVX512;
    return PROFILE_LEGACY;
#endif
}

// Tier value resolution: same-name env var first; otherwise tier override; uncovered falls back to legacy.
inline size_t tierValue(const char *envName, size_t legacy, size_t tierAvx512,
                        size_t tierGeneric, ProfileId p) {
    unsigned long long v = 0;
    if (envUnsigned(envName, v)) return (size_t)v;
    if (p == PROFILE_AVX512) return tierAvx512;
    if (p == PROFILE_GENERIC) return tierGeneric;
    return legacy;
}

inline RuntimeConfig makeConfig() {
    RuntimeConfig c;
    const ProfileId profile = resolveProfile();
    c.karaThresh = envSize("MYRIAD_KARA_THRESH", (size_t)(MYRIAD_KARA_THRESH));
    c.sqrKaraThresh = envSize("MYRIAD_SQR_KARA_THRESH", (size_t)(MYRIAD_SQR_KARA_THRESH));
    c.toomThresh = envSize("MYRIAD_TOOM_THRESH", (size_t)(MYRIAD_TOOM_THRESH));
    c.toomMulThresh = envSize("MYRIAD_TOOM_MUL_THRESH", (size_t)(MYRIAD_TOOM_MUL_THRESH));
    c.toom4Thresh = envSize("MYRIAD_TOOM4_THRESH", (size_t)(MYRIAD_TOOM4_THRESH));
    c.kparMin = envSize("MYRIAD_KPAR_MIN", (size_t)(MYRIAD_KPAR_MIN));
    c.kparMax = envSize("MYRIAD_KPAR_MAX", (size_t)(MYRIAD_KPAR_MAX));
    c.nttThresh = envSize("MYRIAD_NTT_THRESH", (size_t)(MYRIAD_NTT_THRESH));
    c.fftThresh = envSize("MYRIAD_FFT_THRESH", (size_t)(MYRIAD_FFT_THRESH));
    c.fftMaxN = envSize("MYRIAD_FFT_MAX_N", (size_t)(MYRIAD_FFT_MAX_N));
    c.gjNttThreshold = envSize("GJ_NTT_THRESHOLD", (size_t)(GJ_NTT_THRESHOLD));
    c.gjMpnKaraTh = envSize("GJ_MPN_KARA_TH", (size_t)(GJ_MPN_KARA_TH));
    c.gjBzThreshold = envSize("GJ_BZ_THRESHOLD", (size_t)(GJ_BZ_THRESHOLD));
    c.gjBzBase = envSize("GJ_BZ_BASE", (size_t)(GJ_BZ_BASE));
    c.bzBase = envSize("MYRIAD_BZ_BASE", (size_t)(MYRIAD_BZ_BASE));
    c.gjDivNewtonMin = envSize("GJ_DIVNEWTON_MIN", (size_t)(GJ_DIVNEWTON_MIN));
    c.divDcMin = envSize("MYRIAD_DIV_DC_MIN", (size_t)(MYRIAD_DIV_DC_MIN));
    c.egcdHalfStop = envSize("MYRIAD_EGCD_HALF_STOP", (size_t)(MYRIAD_EGCD_HALF_STOP));
    c.egcdHalfMin = envSize("MYRIAD_EGCD_HALF_MIN", (size_t)(MYRIAD_EGCD_HALF_MIN));
    c.egcdHalfNum = envSize("MYRIAD_EGCD_HALF_NUM", (size_t)(MYRIAD_EGCD_HALF_NUM));
    c.egcdHalfDen = envSize("MYRIAD_EGCD_HALF_DEN", (size_t)(MYRIAD_EGCD_HALF_DEN) ? (size_t)(MYRIAD_EGCD_HALF_DEN) : 100);
    c.hgcdBase = envSize("MYRIAD_HGCD_BASE", (size_t)(MYRIAD_HGCD_BASE));
    c.hgcdOneStepMin = envSize("MYRIAD_HGCD_ONE_STEP_MIN", (size_t)(MYRIAD_HGCD_ONE_STEP_MIN));
    c.hgcdFixedSwitch = envSize("MYRIAD_HGCD_FIXED_SWITCH", (size_t)(MYRIAD_HGCD_FIXED_SWITCH));
    c.hgcdOneNum = envSize("MYRIAD_HGCD_ONE_NUM", (size_t)(MYRIAD_HGCD_ONE_NUM));
    c.hgcdOneDen = envSize("MYRIAD_HGCD_ONE_DEN", (size_t)(MYRIAD_HGCD_ONE_DEN) ? (size_t)(MYRIAD_HGCD_ONE_DEN) : 4);
    c.hgcdTargetNum = envSize("MYRIAD_HGCD_TARGET_NUM", (size_t)(MYRIAD_HGCD_TARGET_NUM));
    c.hgcdTargetDen = envSize("MYRIAD_HGCD_TARGET_DEN", (size_t)(MYRIAD_HGCD_TARGET_DEN) ? (size_t)(MYRIAD_HGCD_TARGET_DEN) : 100);
    c.gcdFixedMax = envSize("MYRIAD_GCD_FIXED_MAX", (size_t)(MYRIAD_GCD_FIXED_MAX));
    c.parMin = envSize("MYRIAD_PAR_MIN", (size_t)(MYRIAD_PAR_MIN));
    c.parMax = envSize("MYRIAD_PAR_MAX", (size_t)(MYRIAD_PAR_MAX));
    c.parseParMinK = envSize("MYRIAD_PARSE_PAR_MIN_K", (size_t)(MYRIAD_PARSE_PAR_MIN_K));
    c.parseLeaf = envSize("MYRIAD_PARSE_LEAF", (size_t)(MYRIAD_PARSE_LEAF));
    c.decLeaf = envSize("MYRIAD_DEC_LEAF", (size_t)(MYRIAD_DEC_LEAF));
    c.decParMin = envSize("MYRIAD_DEC_PAR_MIN", (size_t)(MYRIAD_DEC_PAR_MIN));
    c.decRecMinChunks = envSize("DEC_REC_MIN_CHUNKS", (size_t)(DEC_REC_MIN_CHUNKS));
    c.bfdecPrecMax = envSize("MYRIAD_BFDEC_PREC_MAX", (size_t)(MYRIAD_BFDEC_PREC_MAX));
    c.bfdecAddPrecMax = envSize("MYRIAD_BFDEC_ADD_PREC_MAX", (size_t)(MYRIAD_BFDEC_ADD_PREC_MAX));
    if (c.bfdecAddPrecMax > c.bfdecPrecMax) c.bfdecAddPrecMax = c.bfdecPrecMax;
    c.bfdecSubPrecMax = envSize("MYRIAD_BFDEC_SUB_PREC_MAX", (size_t)(MYRIAD_BFDEC_SUB_PREC_MAX));
    if (c.bfdecSubPrecMax > c.bfdecPrecMax) c.bfdecSubPrecMax = c.bfdecPrecMax;
    c.bfdecMulPrecMax = envSize("MYRIAD_BFDEC_MUL_PREC_MAX", (size_t)(MYRIAD_BFDEC_MUL_PREC_MAX));
    if (c.bfdecMulPrecMax > c.bfdecPrecMax) c.bfdecMulPrecMax = c.bfdecPrecMax;
    c.bfdecDivPrecMax = envSize("MYRIAD_BFDEC_DIV_PREC_MAX", (size_t)(MYRIAD_BFDEC_DIV_PREC_MAX));
    if (c.bfdecDivPrecMax > c.bfdecPrecMax) c.bfdecDivPrecMax = c.bfdecPrecMax;
    c.bfdecExpDiffMax = envSize("MYRIAD_BFDEC_EXP_DIFF_MAX", (size_t)(MYRIAD_BFDEC_EXP_DIFF_MAX));
    c.sse2Min = envSize("MYRIAD_SSE2_MIN", (size_t)(MYRIAD_SSE2_MIN));
    c.avx2Min = envSize("MYRIAD_AVX2_MIN", (size_t)(MYRIAD_AVX2_MIN));
c.avx512Min = tierValue("MYRIAD_AVX512_MIN", (size_t)(MYRIAD_AVX512_MIN),
                            (size_t)(MYRIAD_PROFILE_AVX512_MIN), (size_t)(MYRIAD_AVX512_MIN), profile);
    c.neonMin = envSize("MYRIAD_NEON_MIN", (size_t)(MYRIAD_NEON_MIN));
    c.xorSse2Min = envSize("MYRIAD_XOR_SSE2_MIN", (size_t)(MYRIAD_XOR_SSE2_MIN));
    c.xorAvx1Min = envSize("MYRIAD_XOR_AVX1_MIN", (size_t)(MYRIAD_XOR_AVX1_MIN));
    c.xorAvx2Min = envSize("MYRIAD_XOR_AVX2_MIN", (size_t)(MYRIAD_XOR_AVX2_MIN));
    c.xorAvx512Min = tierValue("MYRIAD_XOR_AVX512_MIN", (size_t)(MYRIAD_XOR_AVX512_MIN),
                            (size_t)(MYRIAD_PROFILE_XOR_AVX512_MIN), (size_t)(MYRIAD_XOR_AVX512_MIN), profile);
    c.xorNeonMin = envSize("MYRIAD_XOR_NEON_MIN", (size_t)(MYRIAD_XOR_NEON_MIN));
    c.shiftSse2Min = envSize("MYRIAD_SHIFT_SSE2_MIN", (size_t)(MYRIAD_SHIFT_SSE2_MIN));
    c.shiftAvx2Min = envSize("MYRIAD_SHIFT_AVX2_MIN", (size_t)(MYRIAD_SHIFT_AVX2_MIN));
    c.shiftAvx512Min = tierValue("MYRIAD_SHIFT_AVX512_MIN", (size_t)(MYRIAD_SHIFT_AVX512_MIN),
                            (size_t)(MYRIAD_PROFILE_SHIFT_AVX512_MIN), (size_t)(MYRIAD_SHIFT_AVX512_MIN), profile);
    c.shiftNeonMin = envSize("MYRIAD_SHIFT_NEON_MIN", (size_t)(MYRIAD_SHIFT_NEON_MIN));
    c.gjCudaMinLimbs = envSize("GJ_CUDA_MIN_LIMBS", (size_t)(GJ_CUDA_MIN_LIMBS));
    c.gjCudaBatchMax = envSize("GJ_CUDA_BATCH_MAX", (size_t)(GJ_CUDA_BATCH_MAX));
    c.cudaMinLimbs = envSize("MYRIAD_CUDA_MIN_LIMBS", (size_t)(MYRIAD_CUDA_MIN_LIMBS));
    c.cudaBatchMax = envSize("MYRIAD_CUDA_BATCH_MAX", (size_t)(MYRIAD_CUDA_BATCH_MAX));
    c.parseParMin = 0;

    unsigned hc = gjThreadTarget();
    if (hc < 1) hc = 1;
    c.cpuThreads = hc;
    c.maxThreads = envInt("MYRIAD_MAX_THREADS", (int)(hc > 64 ? 64 : hc));
    if (c.maxThreads < 1) c.maxThreads = 1;
    if (c.maxThreads > 256) c.maxThreads = 256;
    c.cpuArch = archName();
    c.profile = profileName(profile);

        // Runtime adaptation: single-core/single-thread (including MYRIAD_THREADS=1) disables parallel dispatch
        // to avoid thread-pool overhead when parallel gives no benefit; explicit env overrides win.
    if (hc <= 1) {
        const size_t off = (size_t)1 << 30;
        if (!envPresent("MYRIAD_PAR_MIN")) c.parMin = off;
        if (!envPresent("MYRIAD_KPAR_MIN")) c.kparMin = off;
        if (!envPresent("MYRIAD_PARSE_PAR_MIN_K")) c.parseParMinK = off;
        if (!envPresent("MYRIAD_DEC_PAR_MIN")) c.decParMin = off;
    }
    return c;
}

inline const RuntimeConfig &runtime() {
    static const RuntimeConfig c = makeConfig();
    return c;
}

inline size_t karaThresh() { return runtime().karaThresh; }
inline size_t sqrKaraThresh() { return runtime().sqrKaraThresh; }
inline size_t toomThresh() { return runtime().toomThresh; }
inline size_t toomMulThresh() { return runtime().toomMulThresh; }
inline size_t toom4Thresh() { return runtime().toom4Thresh; }
inline size_t kparMin() { return runtime().kparMin; }
inline size_t kparMax() { return runtime().kparMax; }
inline size_t nttThresh() { return runtime().nttThresh; }
inline size_t fftThresh() { return runtime().fftThresh; }
inline size_t fftMaxN() { return runtime().fftMaxN; }
inline size_t gjNttThreshold() { return runtime().gjNttThreshold; }
inline size_t gjMpnKaraTh() { return runtime().gjMpnKaraTh; }
inline size_t gjBzThreshold() { return runtime().gjBzThreshold; }
inline size_t gjBzBase() { return runtime().gjBzBase; }
inline size_t bzBase() { return runtime().bzBase; }
inline size_t gjDivNewtonMin() { return runtime().gjDivNewtonMin; }
inline size_t divDcMin() { return runtime().divDcMin; }
inline size_t egcdHalfStop() { return runtime().egcdHalfStop; }
inline size_t egcdHalfMin() { return runtime().egcdHalfMin; }
inline size_t egcdHalfNum() { return runtime().egcdHalfNum; }
inline size_t egcdHalfDen() { return runtime().egcdHalfDen; }
inline size_t hgcdBase() { return runtime().hgcdBase; }
inline size_t hgcdOneStepMin() { return runtime().hgcdOneStepMin; }
inline size_t hgcdFixedSwitch() { return runtime().hgcdFixedSwitch; }
inline size_t hgcdOneNum() { return runtime().hgcdOneNum; }
inline size_t hgcdOneDen() { return runtime().hgcdOneDen; }
inline size_t hgcdTargetNum() { return runtime().hgcdTargetNum; }
inline size_t hgcdTargetDen() { return runtime().hgcdTargetDen; }
inline size_t gcdFixedMax() { return runtime().gcdFixedMax; }
inline size_t parMin() { return runtime().parMin; }
inline size_t parMax() { return runtime().parMax; }
inline size_t parseParMinK() { return runtime().parseParMinK; }
inline size_t parseLeaf() { return runtime().parseLeaf; }
inline size_t decLeaf() { return runtime().decLeaf; }
inline size_t decParMin() { return runtime().decParMin; }
inline size_t decRecMinChunks() { return runtime().decRecMinChunks; }
inline size_t bfdecPrecMax() { return runtime().bfdecPrecMax; }
inline size_t bfdecAddPrecMax() { return runtime().bfdecAddPrecMax; }
inline size_t bfdecSubPrecMax() { return runtime().bfdecSubPrecMax; }
inline size_t bfdecMulPrecMax() { return runtime().bfdecMulPrecMax; }
inline size_t bfdecDivPrecMax() { return runtime().bfdecDivPrecMax; }
inline size_t bfdecExpDiffMax() { return runtime().bfdecExpDiffMax; }
inline size_t sse2Min() { return runtime().sse2Min; }
inline size_t avx2Min() { return runtime().avx2Min; }
inline size_t avx512Min() { return runtime().avx512Min; }
inline size_t neonMin() { return runtime().neonMin; }
inline size_t xorSse2Min() { return runtime().xorSse2Min; }
inline size_t xorAvx1Min() { return runtime().xorAvx1Min; }
inline size_t xorAvx2Min() { return runtime().xorAvx2Min; }
inline size_t xorAvx512Min() { return runtime().xorAvx512Min; }
inline size_t xorNeonMin() { return runtime().xorNeonMin; }
inline size_t shiftSse2Min() { return runtime().shiftSse2Min; }
inline size_t shiftAvx2Min() { return runtime().shiftAvx2Min; }
inline size_t shiftAvx512Min() { return runtime().shiftAvx512Min; }
inline size_t shiftNeonMin() { return runtime().shiftNeonMin; }
inline size_t gjCudaMinLimbs() { return runtime().gjCudaMinLimbs; }
inline size_t gjCudaBatchMax() { return runtime().gjCudaBatchMax; }
inline size_t cudaMinLimbs() { return runtime().cudaMinLimbs; }
inline size_t cudaBatchMax() { return runtime().cudaBatchMax; }
inline unsigned cpuThreads() { return runtime().cpuThreads; }
inline int maxThreads() { return runtime().maxThreads; }
inline const char *cpuArch() { return runtime().cpuArch; }
inline const char *profile() { return runtime().profile; }

} // namespace tuning
