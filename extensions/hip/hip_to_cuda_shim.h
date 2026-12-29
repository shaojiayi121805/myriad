/* ============================================================
 *  extensions/hip/hip_to_cuda_shim.h
 *
 *  CHECK-ONLY COMPATIBILITY SHIM. NOT A REAL ROCm/HIP LAYER.
 *
 *  This header maps the HIP runtime types, enums and entry points used by
 *  myriad_hip.hip onto their CUDA equivalents, so that the HIP-flavored source
 *  can be parsed / syntax-checked by a CUDA toolchain (nvcc) on a machine that
 *  has neither hipcc nor ROCm installed.
 *
 *  It MUST NOT be shipped in a real ROCm build, and it MUST NOT be interpreted
 *  as proof that myriad_hip.hip compiles under hipcc or runs on AMD hardware.
 *  The real HIP backend targets the ROCm/HIP runtime; this shim exists only to
 *  exercise the C ABI shape, name resolution, brace balance and obvious type
 *  mismatches locally.
 *
 *  Usage (syntax check only, examples - not executed as part of the library):
 *    nvcc -std=c++17 -fsyntax-only \
 *         -DMYRIAD_HIP_SHIM=1 \
 *         -include cuda_runtime.h \
 *         -include extensions/hip/hip_to_cuda_shim.h \
 *         <wrapper>.cpp
 *
 *  Device builtins used by the kernels (__global__/__device__/__shared__,
 *  threadIdx/blockIdx/blockDim/gridDim, __syncthreads/__threadfence/atomicAdd/
 *  __shfl_xor_sync/__clz/__nanosleep/__umulhi/__umul64hi) are CUDA-compatible
 *  names and are provided natively by the CUDA compiler under this check; on
 *  real AMD targets their lowering must be re-verified (see myriad_hip.hip
 *  header "Unverified / risk items").
 * ============================================================
 */
#ifndef MYRIAD_HIP_TO_CUDA_SHIM_H
#define MYRIAD_HIP_TO_CUDA_SHIM_H

/* The shim assumes the CUDA runtime header is already visible. */
#ifndef cuda_runtime_api_h
#include <cuda_runtime.h>
#endif

/* ---- types: HIP -> CUDA ---- */
typedef cudaStream_t    hipStream_t;
typedef cudaError_t     hipError_t;
typedef cudaDeviceProp  hipDeviceProp_t;

/* ---- enums / constants: HIP -> CUDA ---- */
#define hipSuccess                                  cudaSuccess
#define hipStreamNonBlocking                        cudaStreamNonBlocking
#define hipMemcpyHostToDevice                       cudaMemcpyHostToDevice
#define hipMemcpyDeviceToHost                       cudaMemcpyDeviceToHost
#define hipDeviceAttributeCooperativeLaunch        cudaDevAttrCooperativeLaunch
#define hipDeviceAttributeMultiprocessorCount       cudaDevAttrMultiProcessorCount
#define hipErrorCooperativeLaunchTooLarge           cudaErrorCooperativeLaunchTooLarge

/* ---- runtime entry points: HIP -> CUDA (name-only mapping) ---- */
#define hipMalloc                                   cudaMalloc
#define hipFree                                     cudaFree
#define hipMemcpy                                   cudaMemcpy
#define hipMemcpyAsync                              cudaMemcpyAsync
#define hipMemsetAsync                              cudaMemsetAsync
#define hipStreamCreateWithFlags                    cudaStreamCreateWithFlags
#define hipStreamSynchronize                        cudaStreamSynchronize
#define hipStreamDestroy                            cudaStreamDestroy
#define hipGetDeviceCount                           cudaGetDeviceCount
#define hipGetDeviceProperties                      cudaGetDeviceProperties
#define hipGetDevice                                cudaGetDevice
#define hipGetLastError                             cudaGetLastError
#define hipDeviceGetAttribute                       cudaDeviceGetAttribute
#define hipOccupancyMaxActiveBlocksPerMultiprocessor cudaOccupancyMaxActiveBlocksPerMultiprocessor
#define hipLaunchCooperativeKernel                  cudaLaunchCooperativeKernel

#endif /* MYRIAD_HIP_TO_CUDA_SHIM_H */
