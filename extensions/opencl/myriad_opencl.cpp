// ============================================================
// extensions/opencl/myriad_opencl.cpp
//
// Vendor-neutral optional OpenCL backend for myriad.h.
//
// ABI: see extensions/common/myriad_gpu_backend.h. Exported symbols:
//   myriad_opencl_caps / myriad_opencl_set_enabled / myriad_opencl_enabled /
//   myriad_opencl_mul / myriad_opencl_batch_mul / myriad_opencl_release
//
// Design notes:
//   - No OpenCL headers are required at compile time. The minimal CL types,
//     enums and function pointers are declared below; the ICD (OpenCL.dll on
//     Windows, libOpenCL.so.1 on Linux) is loaded at runtime with
//     LoadLibraryA / dlopen and resolved through GetProcAddress / dlsym.
//   - The OpenCL C program is embedded as a string and built at runtime with
//     clCreateProgramWithSource + clBuildProgram. Build failures are captured
//     into the caps note so they can be diagnosed.
//   - Math mirrors the CUDA reference backend (myriad_cuda.cu): each 64-bit
//     limb is split into two 32-bit words, a 3-prime NTT convolution is run on
//     the OpenCL device, then Garner CRT + 32-bit carry chain is reconstructed
//     on the host. Primes: P1=998244353, P2=1004535809, P3=469762049,
//     primitive root 3, max transform log2 = 21.
//   - verified is always 0: this backend has NOT been validated on real GPU
//     hardware. Any negative return makes the caller fall back to CPU.
//   - Pure ASCII. C++11. Thread-safe: all entry points take g_mtx.
// ============================================================

#include "../common/myriad_gpu_backend.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

typedef int cl_int;
typedef unsigned int cl_uint;
typedef unsigned long long cl_ulong;
typedef void *cl_platform_id;
typedef void *cl_device_id;
typedef void *cl_context;
typedef void *cl_command_queue;
typedef void *cl_program;
typedef void *cl_kernel;
typedef void *cl_mem;

// OpenCL info enum values (OpenCL 1.2 compatible)
static const cl_uint CL_DEVICE_TYPE_GPU = 0x4;
static const cl_uint CL_DEVICE_TYPE_CPU = 0x2;
static const cl_uint CL_DEVICE_NAME = 0x102B;
static const cl_uint CL_DEVICE_VENDOR = 0x102C;
static const cl_uint CL_DEVICE_MAX_COMPUTE_UNITS = 0x102D;
static const cl_uint CL_DEVICE_MAX_WORK_GROUP_SIZE = 0x102F;
static const cl_uint CL_DEVICE_GLOBAL_MEM_SIZE = 0x1020;
static const cl_uint CL_PROGRAM_BUILD_LOG = 0x1183;
static const cl_uint CL_MEM_READ_WRITE = 0x1;

// ------------------------------ math constants ------------------------------
static const uint32_t BP1 = 998244353u;
static const uint32_t BP2 = 1004535809u;
static const uint32_t BP3 = 469762049u;
static const uint32_t BROOT = 3u;
static const int MAX_NTT_LOG = 21;
static const uint64_t BC_INV12 = 669690699ULL;   // P1^-1 mod P2
static const uint64_t BC_INV123 = 354521948ULL;  // (P1*P2)^-1 mod P3
static const uint64_t BC_P12 = 1002772198720536577ULL; // P1*P2
static const uint32_t PRIMES[3] = { BP1, BP2, BP3 };

// Small operands go straight back to the CPU fallback; the OpenCL NTT path is
// only exercised for sizes at or above this many limbs.
static const int MIN_LIMBS = 16;

// ------------------------------ PFN declarations -----------------------------
typedef cl_int (PFN_clGetPlatformIDs)(cl_uint, cl_platform_id *, cl_uint *);
typedef cl_int (PFN_clGetDeviceIDs)(cl_platform_id, cl_uint, cl_uint,
                                    cl_device_id *, cl_uint *);
typedef cl_context (PFN_clCreateContext)(const void *, cl_uint, const cl_device_id *,
                                         void *, void *, cl_int *);
typedef cl_command_queue (PFN_clCreateCommandQueue)(cl_context, cl_device_id,
                                                    cl_ulong, cl_int *);
typedef cl_program (PFN_clCreateProgramWithSource)(cl_context, cl_uint,
                                                   const char **, const size_t *,
                                                   cl_int *);
typedef cl_int (PFN_clBuildProgram)(cl_program, cl_uint, const cl_device_id *,
                                    const char *, void *, void *, void *, void *);
typedef cl_int (PFN_clGetProgramBuildInfo)(cl_program, cl_device_id, cl_uint,
                                           size_t, void *, size_t *);
typedef cl_kernel (PFN_clCreateKernel)(cl_program, const char *, cl_int *);
typedef cl_mem (PFN_clCreateBuffer)(cl_context, cl_uint, size_t, void *, cl_int *);
typedef cl_int (PFN_clSetKernelArg)(cl_kernel, cl_uint, size_t, const void *);
typedef cl_int (PFN_clEnqueueWriteBuffer)(cl_command_queue, cl_mem, cl_int, size_t,
                                          size_t, const void *, cl_uint,
                                          void *, void *);
typedef cl_int (PFN_clEnqueueReadBuffer)(cl_command_queue, cl_mem, cl_int, size_t,
                                         size_t, void *, cl_uint, void *, void *);
typedef cl_int (PFN_clEnqueueNDRangeKernel)(cl_command_queue, cl_kernel, cl_uint,
                                            const size_t *, const size_t *,
                                            const size_t *, cl_uint, void *, void *);
typedef cl_int (PFN_clReleaseMemObject)(cl_mem);
typedef cl_int (PFN_clReleaseKernel)(cl_kernel);
typedef cl_int (PFN_clReleaseProgram)(cl_program);
typedef cl_int (PFN_clReleaseCommandQueue)(cl_command_queue);
typedef cl_int (PFN_clReleaseContext)(cl_context);
typedef cl_int (PFN_clGetDeviceInfo)(cl_device_id, cl_uint, size_t, void *, size_t *);

struct ClApi {
    void *lib;
    PFN_clGetPlatformIDs *getPlatformIDs;
    PFN_clGetDeviceIDs *getDeviceIDs;
    PFN_clCreateContext *createContext;
    PFN_clCreateCommandQueue *createCommandQueue;
    PFN_clCreateProgramWithSource *createProgramWithSource;
    PFN_clBuildProgram *buildProgram;
    PFN_clGetProgramBuildInfo *getProgramBuildInfo;
    PFN_clCreateKernel *createKernel;
    PFN_clCreateBuffer *createBuffer;
    PFN_clSetKernelArg *setKernelArg;
    PFN_clEnqueueWriteBuffer *enqueueWriteBuffer;
    PFN_clEnqueueReadBuffer *enqueueReadBuffer;
    PFN_clEnqueueNDRangeKernel *enqueueNDRangeKernel;
    PFN_clReleaseMemObject *releaseMemObject;
    PFN_clReleaseKernel *releaseKernel;
    PFN_clReleaseProgram *releaseProgram;
    PFN_clReleaseCommandQueue *releaseCommandQueue;
    PFN_clReleaseContext *releaseContext;
    PFN_clGetDeviceInfo *getDeviceInfo;
};

static ClApi g_api;

// ------------------------------ embedded OpenCL C ----------------------------
static const char *CL_SRC =
    "kernel void k_bitrev(global uint* X, int n, int logN, int base){\n"
    "  int i = get_global_id(0); if(i>=n) return;\n"
    "  int j=0, x=i;\n"
    "  for(int b=0;b<logN;b++){ j=(j<<1)|(x&1u); x>>=1; }\n"
    "  int a=base+i, b=base+j;\n"
    "  if(j>i){ uint t=X[a]; X[a]=X[b]; X[b]=t; }\n"
    "}\n"
    "kernel void k_stage(global uint* X, int n, int len, uint P,\n"
    "                    global uint* tw, int shift, int base, int twOff){\n"
    "  int i=get_global_id(0); if(i>=n) return;\n"
    "  int halfLen=len>>1;\n"
    "  int blk=i/len; int j=i%len;\n"
    "  if(j>=halfLen) return;\n"
    "  int idx=base+blk*len+j;\n"
    "  uint u=X[idx]; uint v=X[idx+halfLen];\n"
    "  uint w=tw[twOff+(j<<shift)];\n"
    "  uint vw=(uint)((ulong)v*w%P);\n"
    "  uint s=u+vw; if(s>=P) s-=P;\n"
    "  uint d=(u>=vw)?(u-vw):(u-vw+P);\n"
    "  X[idx]=s; X[idx+halfLen]=d;\n"
    "}\n"
    "kernel void k_point(global uint* A, global uint* B, int n, uint P,\n"
    "                    int square, int base){\n"
    "  int i=get_global_id(0); if(i>=n) return;\n"
    "  int k=base+i;\n"
    "  uint x=A[k];\n"
    "  uint y=square?x:B[k];\n"
    "  A[k]=(uint)((ulong)x*y%P);\n"
    "}\n"
    "kernel void k_scale(global uint* X, int n, uint P, uint invN, int base){\n"
    "  int i=get_global_id(0); if(i>=n) return;\n"
    "  X[base+i]=(uint)((ulong)X[base+i]*invN%P);\n"
    "}\n";

// ------------------------------ cached state ---------------------------------
static std::mutex g_mtx;
static bool g_probed = false;
static bool g_usable = false;
static bool g_enabled = false;

static cl_platform_id g_platform = 0;
static cl_device_id g_device = 0;
static cl_context g_ctx = 0;
static cl_command_queue g_queue = 0;
static cl_program g_prog = 0;
static cl_kernel g_kbitrev = 0;
static cl_kernel g_kstage = 0;
static cl_kernel g_kpoint = 0;
static cl_kernel g_kscale = 0;
static cl_mem g_bufA = 0;
static cl_mem g_bufB = 0;
static cl_mem g_twF = 0;   // 3*n forward twiddles
static cl_mem g_twI = 0;   // 3*n inverse twiddles
static size_t g_bufN = 0;

static char g_devName[128] = "";
static char g_devVendor[128] = "";
static char g_buildLog[512] = "";
static int g_computeUnits = 0;
static int g_maxWg = 0;
static long long g_memMB = 0;
static int g_devIsCpu = 0;

// ------------------------------ small helpers -------------------------------
static uint32_t modPow32(uint64_t a, uint64_t e, uint32_t p) {
    uint64_t r = 1;
    a %= p;
    while (e) {
        if (e & 1u) r = r * a % p;
        a = a * a % p;
        e >>= 1;
    }
    return (uint32_t)r;
}

// 64-bit high half of a*b, 32-bit schoolbook (no __int128 dependency).
static uint64_t mulhi64(uint64_t a, uint64_t b) {
    uint64_t a0 = a & 0xffffffffULL, a1 = a >> 32;
    uint64_t b0 = b & 0xffffffffULL, b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffULL) + (p10 & 0xffffffffULL);
    return p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

static int log2Int(int v) {
    int l = 0;
    while ((1 << l) < v) ++l;
    return l;
}

static std::string lowerOf(const std::string &s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); ++i) {
        char c = r[i];
        if (c >= 'A' && c <= 'Z') r[i] = (char)(c - 'A' + 'a');
    }
    return r;
}

static int mapVendor(const std::string &name, const std::string &vendor) {
    std::string s = lowerOf(name) + " " + lowerOf(vendor);
    if (s.find("nvidia") != std::string::npos) return 1;  // NVIDIA_CUDA
    if (s.find("amd") != std::string::npos || s.find("radeon") != std::string::npos ||
        s.find("advanced micro") != std::string::npos) return 6;  // AMD_OPENCL
    if (s.find("intel") != std::string::npos) return 3;  // INTEL
    return 5;  // OTHER
}

// ------------------------------ API loading ----------------------------------
static bool resolveSymbol(void *lib, const char *name, void **out) {
#if defined(_WIN32)
    *out = (void *)GetProcAddress((HMODULE)lib, name);
#else
    *out = dlsym(lib, name);
#endif
    return *out != 0;
}

static bool loadApi(void) {
    memset(&g_api, 0, sizeof(g_api));
#if defined(_WIN32)
    g_api.lib = (void *)LoadLibraryA("OpenCL.dll");
#else
    g_api.lib = dlopen("libOpenCL.so.1", RTLD_NOW);
    if (!g_api.lib) g_api.lib = dlopen("libOpenCL.so", RTLD_NOW);
#endif
    if (!g_api.lib) return false;

    const char *names[] = {
        "clGetPlatformIDs", "clGetDeviceIDs", "clCreateContext",
        "clCreateCommandQueue", "clCreateProgramWithSource", "clBuildProgram",
        "clGetProgramBuildInfo", "clCreateKernel", "clCreateBuffer",
        "clSetKernelArg", "clEnqueueWriteBuffer", "clEnqueueReadBuffer",
        "clEnqueueNDRangeKernel", "clReleaseMemObject", "clReleaseKernel",
        "clReleaseProgram", "clReleaseCommandQueue", "clReleaseContext",
        "clGetDeviceInfo"
    };
    void **ptrs[] = {
        (void **)&g_api.getPlatformIDs, (void **)&g_api.getDeviceIDs,
        (void **)&g_api.createContext, (void **)&g_api.createCommandQueue,
        (void **)&g_api.createProgramWithSource, (void **)&g_api.buildProgram,
        (void **)&g_api.getProgramBuildInfo, (void **)&g_api.createKernel,
        (void **)&g_api.createBuffer, (void **)&g_api.setKernelArg,
        (void **)&g_api.enqueueWriteBuffer, (void **)&g_api.enqueueReadBuffer,
        (void **)&g_api.enqueueNDRangeKernel, (void **)&g_api.releaseMemObject,
        (void **)&g_api.releaseKernel, (void **)&g_api.releaseProgram,
        (void **)&g_api.releaseCommandQueue, (void **)&g_api.releaseContext,
        (void **)&g_api.getDeviceInfo
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (!resolveSymbol(g_api.lib, names[i], ptrs[i])) {
#if !defined(_WIN32)
            dlclose(g_api.lib);
#endif
            g_api.lib = 0;
            return false;
        }
    }
    return true;
}

static void releaseBuffersLocked(void) {
    if (g_bufA) { g_api.releaseMemObject(g_bufA); g_bufA = 0; }
    if (g_bufB) { g_api.releaseMemObject(g_bufB); g_bufB = 0; }
    if (g_twF) { g_api.releaseMemObject(g_twF); g_twF = 0; }
    if (g_twI) { g_api.releaseMemObject(g_twI); g_twI = 0; }
    g_bufN = 0;
}

static void releaseObjects(void) {
    if (!g_api.lib) return;
    releaseBuffersLocked();
    if (g_kbitrev) { g_api.releaseKernel(g_kbitrev); g_kbitrev = 0; }
    if (g_kstage) { g_api.releaseKernel(g_kstage); g_kstage = 0; }
    if (g_kpoint) { g_api.releaseKernel(g_kpoint); g_kpoint = 0; }
    if (g_kscale) { g_api.releaseKernel(g_kscale); g_kscale = 0; }
    if (g_prog) { g_api.releaseProgram(g_prog); g_prog = 0; }
    if (g_queue) { g_api.releaseCommandQueue(g_queue); g_queue = 0; }
    if (g_ctx) { g_api.releaseContext(g_ctx); g_ctx = 0; }
    g_device = 0;
    g_platform = 0;
}

// Probe platform/device/program/kernels. Returns 0 on success, negative otherwise.
// Caller must hold g_mtx.
static int ensureInitLocked(void) {
    if (g_probed) return g_usable ? 0 : -1;
    g_probed = true;
    g_usable = false;
    g_buildLog[0] = '\0';

    if (!loadApi()) return -1;

    cl_uint nPlat = 0;
    if (g_api.getPlatformIDs(0, 0, &nPlat) != 0 || nPlat == 0) {
        snprintf(g_buildLog, sizeof(g_buildLog), "no OpenCL platform found");
        return -1;
    }
    std::vector<cl_platform_id> plats(nPlat);
    if (g_api.getPlatformIDs(nPlat, plats.data(), &nPlat) != 0) {
        snprintf(g_buildLog, sizeof(g_buildLog), "clGetPlatformIDs failed");
        return -1;
    }

    cl_uint nDev = 0;
    // Prefer a GPU device; fall back to a CPU device (e.g. PoCL) so the
    // backend can be exercised for logical/bit-exact validation without a GPU.
    for (size_t pi = 0; pi < plats.size() && !g_device; ++pi) {
        if (g_api.getDeviceIDs(plats[pi], CL_DEVICE_TYPE_GPU, 0, 0, &nDev) == 0 &&
            nDev > 0) {
            std::vector<cl_device_id> devs(nDev);
            if (g_api.getDeviceIDs(plats[pi], CL_DEVICE_TYPE_GPU, nDev, devs.data(),
                                   &nDev) == 0) {
                g_device = devs[0];
                g_platform = plats[pi];
                g_devIsCpu = 0;
            }
        }
    }
    if (!g_device) {
        for (size_t pi = 0; pi < plats.size() && !g_device; ++pi) {
            if (g_api.getDeviceIDs(plats[pi], CL_DEVICE_TYPE_CPU, 0, 0, &nDev) == 0 &&
                nDev > 0) {
                std::vector<cl_device_id> devs(nDev);
                if (g_api.getDeviceIDs(plats[pi], CL_DEVICE_TYPE_CPU, nDev, devs.data(),
                                       &nDev) == 0) {
                    g_device = devs[0];
                    g_platform = plats[pi];
                    g_devIsCpu = 1;
                }
            }
        }
    }
    if (!g_device) {
        snprintf(g_buildLog, sizeof(g_buildLog), "no GPU/CPU OpenCL device found");
        return -1;
    }

    char name[128]; char vendor[128]; size_t wr = 0;
    memset(name, 0, sizeof(name)); memset(vendor, 0, sizeof(vendor));
    g_api.getDeviceInfo(g_device, CL_DEVICE_NAME, sizeof(name) - 1, name, &wr);
    g_api.getDeviceInfo(g_device, CL_DEVICE_VENDOR, sizeof(vendor) - 1, vendor, &wr);
    strncpy(g_devName, name, sizeof(g_devName) - 1);
    strncpy(g_devVendor, vendor, sizeof(g_devVendor) - 1);

    cl_int err = 0;
    g_ctx = g_api.createContext(0, 1, &g_device, 0, 0, &err);
    if (!g_ctx || err != 0) return -1;
    g_queue = g_api.createCommandQueue(g_ctx, g_device, 0, &err);
    if (!g_queue || err != 0) { releaseObjects(); return -1; }

    const char *src = CL_SRC;
    size_t srcLen = strlen(src);
    g_prog = g_api.createProgramWithSource(g_ctx, 1, &src, &srcLen, &err);
    if (!g_prog || err != 0) { releaseObjects(); return -1; }

    cl_int berr = g_api.buildProgram(g_prog, 1, &g_device, "", 0, 0, 0, 0);
    if (berr != 0) {
        size_t logSize = 0;
        g_api.getProgramBuildInfo(g_prog, g_device, CL_PROGRAM_BUILD_LOG,
                                  0, 0, &logSize);
        if (logSize >= sizeof(g_buildLog)) logSize = sizeof(g_buildLog) - 1;
        if (logSize > 0) {
            g_api.getProgramBuildInfo(g_prog, g_device, CL_PROGRAM_BUILD_LOG,
                                      logSize, g_buildLog, &logSize);
        } else {
            snprintf(g_buildLog, sizeof(g_buildLog),
                     "clBuildProgram failed (err=%d), no build log", (int)berr);
        }
        releaseObjects();
        return -2;
    }

    const char *kNames[] = { "k_bitrev", "k_stage", "k_point", "k_scale" };
    cl_kernel *kOut[] = { &g_kbitrev, &g_kstage, &g_kpoint, &g_kscale };
    for (int k = 0; k < 4; ++k) {
        cl_int kerr = 0;
        *kOut[k] = g_api.createKernel(g_prog, kNames[k], &kerr);
        if (!*kOut[k] || kerr != 0) { releaseObjects(); return -3; }
    }

    cl_uint cu = 0; size_t wg = 0; cl_ulong mem = 0; size_t sz = 0;
    g_api.getDeviceInfo(g_device, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cu), &cu, &sz);
    g_api.getDeviceInfo(g_device, CL_DEVICE_MAX_WORK_GROUP_SIZE, sizeof(wg), &wg, &sz);
    g_api.getDeviceInfo(g_device, CL_DEVICE_GLOBAL_MEM_SIZE, sizeof(mem), &mem, &sz);
    g_computeUnits = (int)cu;
    g_maxWg = (int)wg;
    g_memMB = (long long)(mem / (1024ULL * 1024ULL));

    g_usable = true;
    return 0;
}

// Grow device buffers to hold 3*n words. Caller holds g_mtx.
static int ensureBuffersLocked(size_t n) {
    if (g_bufN >= n) return 0;
    releaseBuffersLocked();
    cl_int ea = 0, eb = 0, ef = 0, ei = 0;
    g_bufA = g_api.createBuffer(g_ctx, CL_MEM_READ_WRITE, 3 * n * sizeof(uint32_t), 0, &ea);
    g_bufB = g_api.createBuffer(g_ctx, CL_MEM_READ_WRITE, 3 * n * sizeof(uint32_t), 0, &eb);
    g_twF = g_api.createBuffer(g_ctx, CL_MEM_READ_WRITE, 3 * n * sizeof(uint32_t), 0, &ef);
    g_twI = g_api.createBuffer(g_ctx, CL_MEM_READ_WRITE, 3 * n * sizeof(uint32_t), 0, &ei);
    if (!g_bufA || !g_bufB || !g_twF || !g_twI || ea != 0 || eb != 0 || ef != 0 ||
        ei != 0) {
        releaseBuffersLocked();
        return -4;
    }
    g_bufN = n;
    return 0;
}

// Enqueue one NTT over one prime segment. inv=0 forward, inv=1 inverse.
// twDev holds the segment-local twiddles; invN is n^-1 mod P (inverse only).
static int runNttSegmentLocked(cl_mem buf, cl_mem twDev, int primeIdx, int n,
                              int logN, bool inv, uint32_t invN) {
    uint32_t P = PRIMES[primeIdx];
    int base = primeIdx * n;
    size_t gws = (size_t)n;

    // Bit-reversal runs before both the forward and the inverse transform:
    // this DIT layout permutes the input on load, so the inverse re-permutes
    // before its stages (the inverse of the forward permutation is itself).
    {
        cl_int e = g_api.setKernelArg(g_kbitrev, 0, sizeof(cl_mem), &buf);
        e |= g_api.setKernelArg(g_kbitrev, 1, sizeof(int), &n);
        e |= g_api.setKernelArg(g_kbitrev, 2, sizeof(int), &logN);
        e |= g_api.setKernelArg(g_kbitrev, 3, sizeof(int), &base);
        if (e != 0) return -5;
        e = g_api.enqueueNDRangeKernel(g_queue, g_kbitrev, 1, 0, &gws, 0, 0, 0, 0);
        if (e != 0) return -5;
    }

    for (int len = 2; len <= n; len <<= 1) {
        int half = len >> 1;
        int shift = logN - log2Int(len);
        cl_int e = g_api.setKernelArg(g_kstage, 0, sizeof(cl_mem), &buf);
        e |= g_api.setKernelArg(g_kstage, 1, sizeof(int), &n);
        e |= g_api.setKernelArg(g_kstage, 2, sizeof(int), &len);
        e |= g_api.setKernelArg(g_kstage, 3, sizeof(uint32_t), &P);
        e |= g_api.setKernelArg(g_kstage, 4, sizeof(cl_mem), &twDev);
        e |= g_api.setKernelArg(g_kstage, 5, sizeof(int), &shift);
        e |= g_api.setKernelArg(g_kstage, 6, sizeof(int), &base);
        e |= g_api.setKernelArg(g_kstage, 7, sizeof(int), &base);
        if (e != 0) return -5;
        e = g_api.enqueueNDRangeKernel(g_queue, g_kstage, 1, 0, &gws, 0, 0, 0, 0);
        if (e != 0) return -5;
        (void)half;
    }

    if (inv) {
        cl_int e = g_api.setKernelArg(g_kscale, 0, sizeof(cl_mem), &buf);
        e |= g_api.setKernelArg(g_kscale, 1, sizeof(int), &n);
        e |= g_api.setKernelArg(g_kscale, 2, sizeof(uint32_t), &P);
        e |= g_api.setKernelArg(g_kscale, 3, sizeof(uint32_t), &invN);
        e |= g_api.setKernelArg(g_kscale, 4, sizeof(int), &base);
        if (e != 0) return -5;
        e = g_api.enqueueNDRangeKernel(g_queue, g_kscale, 1, 0, &gws, 0, 0, 0, 0);
        if (e != 0) return -5;
    }
    return 0;
}

// Core multiply. Caller holds g_mtx. Returns 0 on success, negative otherwise.
static int mulImplLocked(const uint64_t *a, int la, const uint64_t *b, int lb,
                         bool square, uint64_t *out, int *outLen) {
    if (!a || !b || !out || !outLen || la <= 0 || lb <= 0) return -2;
    if (la < MIN_LIMBS || lb < MIN_LIMBS) return -10;  // small: CPU fallback

    int needw = 2 * (la + lb) - 1;
    int n = 1, logN = 0;
    while (n < needw) { n <<= 1; ++logN; }
    if (n < 4) { n = 4; logN = 2; }
    if (logN > MAX_NTT_LOG) return -20;

    if (ensureInitLocked() != 0) return -1;
    if (ensureBuffersLocked((size_t)n) != 0) return -4;

    // Host word arrays: three prime segments, each n words.
    std::vector<uint32_t> hA(3 * n, 0), hB(3 * n, 0);
    for (int p = 0; p < 3; ++p) {
        uint32_t P = PRIMES[p];
        uint32_t *sa = &hA[(size_t)p * n];
        uint32_t *sb = &hB[(size_t)p * n];
        for (int i = 0; i < la; ++i) {
            uint64_t limb = a[i];
            sa[2 * i] = (uint32_t)(limb & 0xffffffffULL) % P;
            sa[2 * i + 1] = (uint32_t)(limb >> 32) % P;
        }
        if (!square) {
            for (int i = 0; i < lb; ++i) {
                uint64_t limb = b[i];
                sb[2 * i] = (uint32_t)(limb & 0xffffffffULL) % P;
                sb[2 * i + 1] = (uint32_t)(limb >> 32) % P;
            }
        }
    }

    cl_int e = g_api.enqueueWriteBuffer(g_queue, g_bufA, 1, 0,
                                        hA.size() * sizeof(uint32_t),
                                        hA.data(), 0, 0, 0);
    if (e != 0) return -7;
    if (!square) {
        e = g_api.enqueueWriteBuffer(g_queue, g_bufB, 1, 0,
                                     hB.size() * sizeof(uint32_t),
                                     hB.data(), 0, 0, 0);
        if (e != 0) return -7;
    }

    // Per-prime twiddle tables (forward + inverse), uploaded to tw buffers.
    std::vector<uint32_t> twF(3 * n, 0), twI(3 * n, 0);
    for (int p = 0; p < 3; ++p) {
        uint32_t P = PRIMES[p];
        uint32_t wn = modPow32(BROOT, (P - 1) / (uint32_t)n, P);
        uint32_t iwn = modPow32(wn, P - 2, P);
        uint32_t *f = &twF[(size_t)p * n];
        uint32_t *iv = &twI[(size_t)p * n];
        f[0] = 1; iv[0] = 1;
        for (int j = 1; j < n; ++j) {
            f[j] = (uint32_t)((uint64_t)f[j - 1] * wn % P);
            iv[j] = (uint32_t)((uint64_t)iv[j - 1] * iwn % P);
        }
    }
    e = g_api.enqueueWriteBuffer(g_queue, g_twF, 1, 0,
                                 twF.size() * sizeof(uint32_t),
                                 twF.data(), 0, 0, 0);
    e |= g_api.enqueueWriteBuffer(g_queue, g_twI, 1, 0,
                                  twI.size() * sizeof(uint32_t),
                                  twI.data(), 0, 0, 0);
    if (e != 0) return -7;

    // Forward NTT on both operands (or one, for square).
    for (int p = 0; p < 3; ++p) {
        int rc = runNttSegmentLocked(g_bufA, g_twF, p, n, logN, false, 0);
        if (rc != 0) return rc;
        if (!square) {
            rc = runNttSegmentLocked(g_bufB, g_twF, p, n, logN, false, 0);
            if (rc != 0) return rc;
        }
    }

    // Pointwise multiply (or square).
    for (int p = 0; p < 3; ++p) {
        uint32_t P = PRIMES[p];
        int base = p * n;
        size_t gws = (size_t)n;
        cl_int ke = g_api.setKernelArg(g_kpoint, 0, sizeof(cl_mem), &g_bufA);
        ke |= g_api.setKernelArg(g_kpoint, 1, sizeof(cl_mem), &g_bufB);
        ke |= g_api.setKernelArg(g_kpoint, 2, sizeof(int), &n);
        ke |= g_api.setKernelArg(g_kpoint, 3, sizeof(uint32_t), &P);
        int sq = square ? 1 : 0;
        ke |= g_api.setKernelArg(g_kpoint, 4, sizeof(int), &sq);
        ke |= g_api.setKernelArg(g_kpoint, 5, sizeof(int), &base);
        if (ke != 0) return -5;
        ke = g_api.enqueueNDRangeKernel(g_queue, g_kpoint, 1, 0, &gws, 0, 0, 0, 0);
        if (ke != 0) return -5;
    }

    // Inverse NTT.
    for (int p = 0; p < 3; ++p) {
        uint32_t P = PRIMES[p];
        uint32_t invN = modPow32((uint32_t)n, P - 2, P);
        int rc = runNttSegmentLocked(g_bufA, g_twI, p, n, logN, true, invN);
        if (rc != 0) return rc;
    }

    // Read back the three prime convolutions.
    std::vector<uint32_t> h(3 * n, 0);
    e = g_api.enqueueReadBuffer(g_queue, g_bufA, 1, 0,
                                h.size() * sizeof(uint32_t),
                                h.data(), 0, 0, 0);
    if (e != 0) return -9;

    // Garner CRT + 32-bit carry chain (mirror myriad_cuda.cu fallback path).
    std::vector<uint32_t> W((size_t)needw + 8, 0);
    size_t wc = 0;
    uint64_t carry = 0;
    const uint32_t *C1 = h.data();
    const uint32_t *C2 = h.data() + n;
    const uint32_t *C3 = h.data() + 2 * n;
    for (int i = 0; i < needw; ++i) {
        uint64_t c1 = C1[i], c2 = C2[i], c3 = C3[i];
        uint64_t d2 = (c2 + BP2 - c1) % BP2;
        uint64_t t2 = d2 * BC_INV12 % BP2;
        uint64_t x12 = c1 + (uint64_t)BP1 * t2;
        uint64_t x3 = x12 % BP3;
        uint64_t d3 = (c3 + BP3 - x3) % BP3;
        uint64_t t3 = d3 * BC_INV123 % BP3;
        uint64_t lo = BC_P12 * t3;
        uint64_t hi = mulhi64(BC_P12, t3);
        uint64_t nlo = lo + x12;
        if (nlo < lo) ++hi;
        uint64_t clo = nlo + carry;
        if (clo < nlo) ++hi;
        W[wc++] = (uint32_t)(clo & 0xffffffffULL);
        carry = (hi << 32) | (clo >> 32);
    }
    while (carry) { W[wc++] = (uint32_t)(carry & 0xffffffffULL); carry >>= 32; }

    int outn = la + lb;
    for (int i = 0; i < outn; ++i) {
        uint64_t lo = (2 * (size_t)i < wc) ? W[2 * (size_t)i] : 0;
        uint64_t hi = (2 * (size_t)i + 1 < wc) ? W[2 * (size_t)i + 1] : 0;
        out[i] = lo | (hi << 32);
    }
    int L = outn;
    while (L > 0 && out[L - 1] == 0) --L;
    *outLen = L;
    return 0;
}

} // namespace

// ------------------------------ public C ABI ---------------------------------
extern "C" {

int myriad_opencl_caps(MyriadGpuCapsC *out) {
    // The ABI struct is defined in extensions/common/myriad_gpu_backend.h; we
    // accept it opaquely here and lay out fields in the same order.
    if (!out) return -1;
    memset(out, 0, sizeof(*out));

    std::lock_guard<std::mutex> lk(g_mtx);
    int rc = ensureInitLocked();

    out->abiVersion = 1;
    out->api = 2;  // MYRIAD_GPU_API_OPENCL
    out->ccMajor = 0;
    out->ccMinor = 0;
    out->smCount = g_computeUnits;
    out->warpSize = 0;
    out->integrated = 0;
    out->totalGlobalMemMB = g_memMB;
    out->maxThreadsPerSM = 0;
    out->maxWorkgroupSize = g_maxWg;
    out->maxNttLog = MAX_NTT_LOG;
    out->coopLaunch = 0;
    out->computeUnits = g_computeUnits;
    out->fastPathOk = g_usable ? 1 : 0;
    out->usable = g_usable ? 1 : 0;
    out->verified = 0;  // never hardware-verified

    if (g_usable) {
        out->vendor = mapVendor(g_devName, g_devVendor);
        snprintf(out->name, sizeof(out->name), "%s", g_devName[0] ? g_devName : "OpenCL device");
        const char *dtype = g_devIsCpu ? "CPU" : "GPU";
        snprintf(out->note, sizeof(out->note),
                 "OpenCL backend; device: %s; verified=0 (not verified on real GPU)",
                 dtype);
        return 0;
    }

    out->vendor = 5;  // OTHER
    snprintf(out->name, sizeof(out->name), "OpenCL (unavailable)");
    if (g_buildLog[0]) {
        snprintf(out->note, sizeof(out->note),
                 "OpenCL probe/build failed: %.160s", g_buildLog);
    } else {
        snprintf(out->note, sizeof(out->note),
                 "OpenCL backend; no usable device; verified=0");
    }
    (void)rc;
    return -1;
}

int myriad_opencl_set_enabled(int on) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_enabled = (on != 0);
    return 0;
}

int myriad_opencl_enabled(void) {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_enabled ? 1 : 0;
}

int myriad_opencl_mul(const uint64_t *a, int la, const uint64_t *b, int lb,
                     uint64_t *out, int *outLen, int square) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_enabled) return -1;
    return mulImplLocked(a, la, b, lb, square != 0, out, outLen);
}

int myriad_opencl_batch_mul(const uint64_t *a, const int *la, const uint64_t *b,
                            const int *lb, int jobs, int lda, int ldb, int n,
                            int squareHint, uint64_t *out, int ldo, int *outLens) {
    (void)n;
    if (jobs <= 0 || !a || !b || !la || !lb || !out || !outLens) return -2;
    if (lda <= 0 || ldb <= 0 || ldo <= 0) return -2;

    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_enabled) return -1;

    int whole = 0;
    for (int j = 0; j < jobs; ++j) {
        int ol = 0;
        int rc = mulImplLocked(a + (size_t)j * lda, la[j],
                                b + (size_t)j * ldb, lb[j],
                                squareHint != 0, out + (size_t)j * ldo, &ol);
        if (rc != 0) {
            outLens[j] = -1;
            if (whole == 0) whole = rc;
        } else {
            outLens[j] = ol;
        }
    }
    return whole;
}

void myriad_opencl_release(void) {
    std::lock_guard<std::mutex> lk(g_mtx);
    releaseObjects();
    g_probed = false;
    g_usable = false;
    g_devName[0] = '\0';
    g_devVendor[0] = '\0';
    g_buildLog[0] = '\0';
    g_computeUnits = 0;
    g_maxWg = 0;
    g_memMB = 0;
    g_devIsCpu = 0;
#if !defined(_WIN32)
    if (g_api.lib) { dlclose(g_api.lib); g_api.lib = 0; }
#endif
}

} // extern "C"
