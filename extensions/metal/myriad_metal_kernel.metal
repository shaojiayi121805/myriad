/* ============================================================================
 * extensions/metal/myriad_metal_kernel.metal
 *
 * Metal Shading Language (MSL) kernels for the opt-in Apple Metal backend of
 * myriad. Companion host file: extensions/metal/myriad_metal.mm.
 *
 * ----------------------------------------------------------------------------
 * STATUS: SOURCE-ONLY REFERENCE IMPLEMENTATION.
 * This module was written on a machine WITHOUT macOS/Xcode and WITHOUT any
 * Apple GPU. It has NEVER BEEN COMPILED and NEVER BEEN RUN ON REAL HARDWARE.
 * Do NOT trust numerical results until compiled and verified on real hardware.
 * The host caps always report verified = 0; the selector falls back to CPU
 * unless MYRIAD_GPU_ALLOW_UNVERIFIED=1 is explicitly set.
 * ----------------------------------------------------------------------------
 *
 * Real build commands (macOS, Xcode toolchain):
 *   xcrun -sdk macosx metal -O3 -std=metal2.0 -c \
 *       extensions/metal/myriad_metal_kernel.metal -o build/myriad_metal_kernel.air
 *   xcrun -sdk macosx metal-ar rcs build/libmyriad_metal_kernel.a \
 *       build/myriad_metal_kernel.air
 * Or, at runtime, the host compiles this source via newLibraryWithSource:
 *   clang++ -x objective-c++ -O2 -DMYRIAD_ENABLE_METAL=1 \
 *       -I<path-to-myriad>/extensions/common \
 *       extensions/metal/myriad_metal.mm -o build/myriad \
 *       -framework Metal -framework Foundation
 *
 * Math (mirrors myriad_cuda.cu, legacy per-stage NTT path):
 *   - 64-bit limbs split into two 32-bit words.
 *   - Three-prime NTT convolution:
 *       P1 = 998244353, P2 = 1004535809, P3 = 469762049 (primitive root 3).
 *   - Pointwise multiply, inverse NTT; Garner CRT and the 32-bit carry chain
 *     run on the host (see myriad_metal.mm).
 *   - Modular multiplies use a 64-bit intermediate (u32*u32 < 2^60).
 *
 * Threadgroup memory: NOT used. This per-stage global-memory path keeps every
 * kernel simple; threadgroup size is conservatively 64 threads per group.
 * ========================================================================== */

#include <metal_stdlib>
using namespace metal;

constant constant uint kPrimes[3] = { 998244353u, 1004535809u, 469762049u };

static inline uint bitrev_metal(uint x, uint logN) {
    uint j = 0;
    for (uint s = 0; s < logN; ++s) { j = (j << 1) | (x & 1u); x >>= 1; }
    return j;
}

/* Load limbs for plane p into X[p*n + word], written bit-reversed. */
kernel void myriad_metal_load(
        device const ulong* in,
        device uint* out,
        constant int& n,
        constant int& logN,
        constant int& lenIn,
        constant uint& P,
        constant int& p,
        uint id [[thread_position_in_grid]]) {
    if (id >= (uint)n) return;
    uint v = 0;
    if (id < 2 * (uint)lenIn) {
        ulong limb = in[id >> 1];
        uint word = (id & 1) ? (uint)(limb >> 32)
                             : (uint)(limb & 0xffffffffUL);
        v = (uint)(word % P);
    }
    uint j = bitrev_metal(id, (uint)logN);
    out[(uint)p * n + j] = v;
}

/* One radix-2 NTT butterfly stage, one plane. */
kernel void myriad_metal_stage(
        device uint* X,
        device const uint* tw,
        constant int& n,
        constant int& half,
        constant int& stage,
        constant uint& P,
        constant int& p,
        uint id [[thread_position_in_grid]]) {
    int m = n >> 1;
    if (id >= (uint)m) return;
    int len = half << 1;
    int g = (int)id / half;
    int j = (int)id - g * half;
    int i = g * len + j;
    uint w = tw[stage * half + j];
    uint base = (uint)p * n;
    uint u = X[base + i];
    uint v = (uint)((ulong)X[base + i + half] * w % P);
    uint x = u + v; if (x >= P) x -= P;
    uint y = (u >= v) ? (u - v) : (u + P - v);
    X[base + i] = x;
    X[base + i + half] = y;
}

/* Pointwise multiply X = X * Y mod P (square: X = X * X). */
kernel void myriad_metal_point(
        device uint* X,
        device const uint* Y,
        constant int& n,
        constant int& square,
        uint id [[thread_position_in_grid]]) {
    uint P = kPrimes[id / (uint)n];
    ulong x = X[id];
    ulong y = square ? x : (ulong)Y[id];
    X[id] = (uint)(x * y % P);
}

/* Scale by the inverse transform length. */
kernel void myriad_metal_scale(
        device uint* X,
        constant int& n,
        constant uint& s0,
        constant uint& s1,
        constant uint& s2,
        uint id [[thread_position_in_grid]]) {
    uint s = (id < (uint)n) ? s0 : (id < 2 * (uint)n) ? s1 : s2;
    uint P = kPrimes[id / (uint)n];
    X[id] = (uint)((ulong)X[id] * s % P);
}
