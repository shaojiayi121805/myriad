// ============================================================
// tests/test_opencl_backend.cpp
//
// Bit-exact cross-check for the optional OpenCL backend
// (extensions/opencl/myriad_opencl.cpp) against myriad::BigInt.
//
// Build (Linux/PoCL or Windows):
//   g++ -O2 -std=c++11 -I <repo> <repo>/tests/test_opencl_backend.cpp \
//       <repo>/extensions/opencl/myriad_opencl.cpp -lpthread -ldl \
//       -o test_opencl
//
// Runs:
//   ./test_opencl            full cross-check suite
//   ./test_opencl --probe    print detected caps only, then exit
//
// If no OpenCL device/ICD is available the test prints OPENCL_SKIP and exits 0.
// Pure ASCII. C++11. No GMP dependency.
// ============================================================

#include <cstdio>
#include <cstring>
#include <vector>
#include <string>

#include "myriad.h"

/* src/87_gpu_multivendor.h (pasted into myriad.h in the worktree) defines
 * MyriadGpuCapsC and sets MYRIAD_GPU_CAPS_C_DEFINED. On a plain main checkout
 * that header is absent, so pull the shared C ABI definition from the common
 * extension header instead. The guard keeps both paths mutually exclusive. */
#if !defined(MYRIAD_GPU_CAPS_C_DEFINED)
#include "../extensions/common/myriad_gpu_backend.h"
#endif

using namespace myriad;

extern "C" {
int  myriad_opencl_caps(MyriadGpuCapsC *out);
int  myriad_opencl_set_enabled(int on);
int  myriad_opencl_enabled(void);
int  myriad_opencl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                      uint64_t *out, int *outLen, int square);
int  myriad_opencl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b,
                             const int *lb, int jobs, int lda, int ldb, int n,
                             int squareHint, uint64_t *out, int ldo, int *outLens);
void myriad_opencl_release(void);
}

using namespace myriad;

static int g_checks = 0;
static int g_failed = 0;
static int g_fallback = 0;

static uint64_t g_rng = 0x9E3779B97F4A7C15ULL;

static uint64_t rngNext(void) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return g_rng;
}

static void randLimbs(std::vector<uint64_t> &v, int n, uint64_t seed) {
    g_rng = seed ? seed : 1;
    v.resize(n);
    for (int i = 0; i < n; ++i) v[i] = rngNext();
}

static BigInt toBigInt(const std::vector<uint64_t> &v) {
    BigInt x;
    x.d.assign(v.begin(), v.end());
    x.norm();
    return x;
}

static void reportFail(const char *label, const char *why) {
    ++g_failed;
    std::printf("FAIL [%s]: %s\n", label, why);
}

// Compare backend result against BigInt reference. Returns true if OK
// (either matched, or an expected small-size CPU fallback).
static bool checkMul(const std::vector<uint64_t> &va, const std::vector<uint64_t> &vb,
                     int square, const char *label) {
    int la = (int)va.size();
    int lb = (int)vb.size();
    BigInt A = toBigInt(va);
    BigInt B = toBigInt(vb);
    BigInt R = square ? mul(A, A) : mul(A, B);

    std::vector<uint64_t> out((size_t)la + lb + 4, 0);
    int outLen = -1;
    int rc = myriad_opencl_mul(va.data(), la, vb.data(), lb, out.data(), &outLen, square);

    if (rc != 0) {
        // The backend falls back to CPU for small operands / unavailable device.
        if (la < 16 || lb < 16) {
            ++g_fallback;
            return true;
        }
        reportFail(label, "backend returned negative on NTT-sized operand");
        return false;
    }

    ++g_checks;
    if (outLen != (int)R.d.size()) {
        reportFail(label, "outLen mismatch");
        std::printf("  backend outLen=%d ref=%zu\n", outLen, R.d.size());
        return false;
    }
    for (int i = 0; i < outLen; ++i) {
        if (out[i] != R.d[i]) {
            reportFail(label, "limb mismatch");
            std::printf("  limb %d: backend=0x%016llx ref=0x%016llx\n", i,
                        (unsigned long long)out[i], (unsigned long long)R.d[i]);
            return false;
        }
    }
    return true;
}

static void caseRandom(int la, int lb, int square, uint64_t seed, const char *label) {
    std::vector<uint64_t> va, vb;
    randLimbs(va, la, seed);
    randLimbs(vb, lb, seed ^ 0x5555ULL);
    checkMul(va, vb, square, label);
}

static void caseCarry(int n, const char *label) {
    std::vector<uint64_t> va(n, 0xFFFFFFFFFFFFFFFFULL);
    std::vector<uint64_t> vb(n, 0xFFFFFFFFFFFFFFFFULL);
    checkMul(va, vb, 0, label);
}

static void runSuite(void) {
    // ---- small operands: expected CPU fallback (backend returns negative) ----
    int smallLens[] = { 1, 2, 3, 5, 8 };
    for (size_t i = 0; i < sizeof(smallLens) / sizeof(smallLens[0]); ++i) {
        char lab[64];
        std::snprintf(lab, sizeof(lab), "small-%d", smallLens[i]);
        std::vector<uint64_t> a, b;
        randLimbs(a, smallLens[i], 100 + i);
        randLimbs(b, smallLens[i], 200 + i);
        checkMul(a, b, 0, lab);
    }
    // Unequal small, odd length, all-max carry chain (small -> fallback).
    {
        std::vector<uint64_t> a, b;
        randLimbs(a, 3, 301);
        randLimbs(b, 5, 302);
        checkMul(a, b, 0, "small-3x5");
        caseCarry(4, "carry-4");
    }

    // ---- NTT-sized multiplies: random, mixed sizes ----
    int mulSizes[] = { 16, 17, 32, 64, 128, 256, 512 };
    for (size_t i = 0; i < sizeof(mulSizes) / sizeof(mulSizes[0]); ++i) {
        char lab[64];
        std::snprintf(lab, sizeof(lab), "mul-%dx%d", mulSizes[i], mulSizes[i]);
        caseRandom(mulSizes[i], mulSizes[i], 0, 1000 + i, lab);
    }
    // Unequal lengths in NTT range.
    caseRandom(32, 48, 0, 2001, "mul-32x48");
    caseRandom(64, 17, 0, 2002, "mul-64x17");
    caseRandom(100, 100, 0, 2003, "mul-100x100");

    // ~2048-limb random groups, three seeds.
    caseRandom(2048, 2048, 0, 3001, "mul-2048-a");
    caseRandom(2048, 1999, 0, 3002, "mul-2048x1999");
    caseRandom(2048, 2048, 0, 3003, "mul-2048-b");

    // ---- square flag ----
    caseRandom(32, 32, 1, 4001, "sqr-32");
    caseRandom(128, 128, 1, 4002, "sqr-128");
    caseRandom(2048, 2048, 1, 4003, "sqr-2048");

    // ---- batch: 4 jobs, unequal lengths ----
    {
        int la[4] = { 16, 32, 17, 64 };
        int lb[4] = { 20, 16, 32, 17 };
        std::vector<std::vector<uint64_t>> va(4), vb(4);
        for (int j = 0; j < 4; ++j) {
            randLimbs(va[j], la[j], 5000 + j);
            randLimbs(vb[j], lb[j], 6000 + j);
        }
        const int cap = 128;
        std::vector<uint64_t> out((size_t)4 * cap, 0);
        int outLens[4] = { -1, -1, -1, -1 };
        const uint64_t *aptr[4]; const uint64_t *bptr[4];
        for (int j = 0; j < 4; ++j) { aptr[j] = va[j].data(); bptr[j] = vb[j].data(); }

        // Batch ABI takes flat arrays with stride; assemble flat copies.
        std::vector<uint64_t> flatA((size_t)4 * cap, 0);
        std::vector<uint64_t> flatB((size_t)4 * cap, 0);
        for (int j = 0; j < 4; ++j) {
            std::memcpy(&flatA[(size_t)j * cap], va[j].data(), la[j] * sizeof(uint64_t));
            std::memcpy(&flatB[(size_t)j * cap], vb[j].data(), lb[j] * sizeof(uint64_t));
        }
        int rc = myriad_opencl_batch_mul(flatA.data(), la, flatB.data(), lb, 4,
                                         cap, cap, 0, 0, out.data(), cap, outLens);
        if (rc != 0) {
            reportFail("batch", "batch_mul returned negative");
        } else {
            for (int j = 0; j < 4; ++j) {
                char lab[64];
                std::snprintf(lab, sizeof(lab), "batch-%d", j);
                if (outLens[j] == -1) {
                    reportFail(lab, "per-job failure reported");
                    continue;
                }
                ++g_checks;
                BigInt A = toBigInt(va[j]);
                BigInt B = toBigInt(vb[j]);
                BigInt R = mul(A, B);
                if (outLens[j] != (int)R.d.size()) {
                    reportFail(lab, "batch outLen mismatch");
                    continue;
                }
                bool ok = true;
                for (int i = 0; i < outLens[j]; ++i) {
                    if (out[(size_t)j * cap + i] != R.d[i]) { ok = false; break; }
                }
                if (!ok) reportFail(lab, "batch limb mismatch");
            }
        }
    }
}

static int printProbe(void) {
    MyriadGpuCapsC rc;
    std::memset(&rc, 0, sizeof(rc));
    int st = myriad_opencl_caps(&rc);
    std::printf("opencl caps: status=%d usable=%d verified=%d api=%d vendor=%d\n",
                 st, rc.usable, rc.verified, rc.api, rc.vendor);
    std::printf("  name=\"%s\" note=\"%s\"\n", rc.name, rc.note);
    std::printf("  computeUnits=%d maxWorkgroup=%d memMB=%lld maxNttLog=%d fastPathOk=%d\n",
                rc.computeUnits, rc.maxWorkgroupSize, rc.totalGlobalMemMB,
                rc.maxNttLog, rc.fastPathOk);
    return rc.usable ? 0 : 1;
}

int main(int argc, char **argv) {
    bool probeOnly = (argc > 1 && std::strcmp(argv[1], "--probe") == 0);

    MyriadGpuCapsC caps;
    std::memset(&caps, 0, sizeof(caps));
    int cst = myriad_opencl_caps(&caps);
    if (probeOnly) {
        return printProbe();
    }

    if (cst != 0 || !caps.usable) {
        std::printf("OPENCL_SKIP reason=%s\n", caps.note[0] ? caps.note : "no device");
        return 0;
    }

    myriad_opencl_set_enabled(1);
    if (!myriad_opencl_enabled()) {
        std::printf("OPENCL_SKIP reason=backend enable flag not set\n");
        return 0;
    }

    runSuite();

    if (g_failed == 0) {
        std::printf("OPENCL_BACKEND_OK checks=%d fail=0 fallback=%d\n",
                    g_checks, g_fallback);
        myriad_opencl_release();
        return 0;
    }
    std::printf("OPENCL_BACKEND_FAIL checks=%d fail=%d fallback=%d\n",
                g_checks, g_failed, g_fallback);
    myriad_opencl_release();
    return 1;
}
