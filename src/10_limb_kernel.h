// ============================================================
// src/10_limb_kernel.h - low-level limb primitives, platform dispatch and SIMD integer kernels
// ============================================================
typedef uint64_t u64;
typedef uint32_t u32;
typedef unsigned __int128 u128;
typedef int64_t i64;
typedef __int128 i128;
#if GJ_WIN64_GNU_ASM
extern "C" {
u64 myriad_add_n(u64 *r, const u64 *a, const u64 *b, size_t n);
u64 myriad_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n);
u64 myriad_mul_1(u64 *r, const u64 *a, size_t n, u64 c);
}
#endif

extern "C" {
u64 myriad_add_n(u64 *r, const u64 *a, const u64 *b, size_t n);
u64 myriad_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n);
u64 myriad_add_nc(u64 *r, const u64 *a, const u64 *b, size_t n, u64 cin);
u64 myriad_sub_nc(u64 *r, const u64 *a, const u64 *b, size_t n, u64 bin);
}
#if !GJ_WIN64_GNU_ASM
extern "C" u64 myriad_add_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 c = 0;
    for (size_t i = 0; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + c;
        r[i] = (u64)t; c = (u64)(t >> 64);
    }
    return c;
}
extern "C" u64 myriad_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 br = 0;
    for (size_t i = 0; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - br; u64 b2 = (t < br);
        r[i] = t2; br = b1 | b2;
    }
    return br;
}
extern "C" u64 myriad_add_nc(u64 *r, const u64 *a, const u64 *b, size_t n, u64 cin) {
    u64 c = cin & 1u;
    for (size_t i = 0; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + c;
        r[i] = (u64)t; c = (u64)(t >> 64);
    }
    return c;
}
extern "C" u64 myriad_sub_nc(u64 *r, const u64 *a, const u64 *b, size_t n, u64 bin) {
    u64 br = bin & 1u;
    for (size_t i = 0; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - br; u64 b2 = (t < br);
        r[i] = t2; br = b1 | b2;
    }
    return br;
}
#endif

// GJ_PORT_P1: runtime BMI2+ADX gate for Win64 asm primitives.
#if 1
#if GJ_WIN64_GNU_ASM
extern "C" {
u64 gjasm_addmul1u(u64 *r, const u64 *a, size_t n, u64 b);
u64 gjasm_submul1u(u64 *un, const u64 *v, size_t n, u64 q);
u64 gjasm_submul_ret(u64 *un, const u64 *v, size_t n, u64 q);
u64 gjasm_mul_1(u64 *r, const u64 *a, size_t n, u64 c);
void gjasm_mul_basecase(u64 *r, const u64 *a, size_t na, const u64 *b, size_t nb);
void gjasm_kara_finish(u64 *p1, size_t p1len, const u64 *high, size_t highLen, u64 *out, size_t outLen);
u64 gjasm_lin_sub(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb);
void gjasm_lin_add(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb);
int gjasm_lehmer2_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
int gjasm_lehmer2_add_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
void gjasm_mul_unbal(u64 *r, const u64 *a, size_t na, const u64 *b, size_t nb);
}
inline bool gj_fastMulAsm() { return gjcpu::hasBmi2() && gjcpu::hasAdx(); }
#else
inline bool gj_fastMulAsm() { return false; }
#endif

extern "C" u64 myriad_addmul1u(u64 *r, const u64 *a, size_t n, u64 b) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_addmul1u(r, a, n, b);
#endif
    u128 c = 0;
    for (size_t i = 0; i < n; i++) {
        u128 t = (u128)a[i] * b + r[i] + c;
        r[i] = (u64)t;
        c = t >> 64;
    }
    return (u64)c;
}

extern "C" u64 myriad_submul1u(u64 *un, const u64 *v, size_t n, u64 q) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_submul1u(un, v, n, q);
#endif
    u64 hi = 0, borrow = 0;
    for (size_t i = 0; i < n; i++) {
        u128 p = (u128)q * v[i] + hi;
        u64 plo = (u64)p;
        hi = (u64)(p >> 64);
        u64 t = un[i];
        u64 d = t - plo;
        u64 b1 = (t < plo);
        u64 d2 = d - borrow;
        u64 b2 = (d < borrow);
        un[i] = d2;
        borrow = b1 | b2;
    }
    u64 top = un[n];
    u64 d = top - hi;
    u64 b1 = (top < hi);
    u64 d2 = d - borrow;
    u64 b2 = (d < borrow);
    un[n] = d2;
    return (b1 | b2) ? 1u : 0u;
}

extern "C" u64 myriad_submul_ret(u64 *un, const u64 *v, size_t n, u64 q) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_submul_ret(un, v, n, q);
#endif
    u64 hi = 0, borrow = 0;
    for (size_t i = 0; i < n; i++) {
        u128 p = (u128)q * v[i] + hi;
        u64 plo = (u64)p;
        hi = (u64)(p >> 64);
        u64 t = un[i];
        u64 d = t - plo;
        u64 b1 = (t < plo);
        u64 d2 = d - borrow;
        u64 b2 = (d < borrow);
        un[i] = d2;
        borrow = b1 | b2;
    }
    return hi + borrow;
}

extern "C" u64 myriad_mul_1(u64 *r, const u64 *a, size_t n, u64 c) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_mul_1(r, a, n, c);
#endif
    u64 carry = 0;
    for (size_t i = 0; i < n; i++) {
        u128 t = (u128)a[i] * c + carry;
        r[i] = (u64)t;
        carry = (u64)(t >> 64);
    }
    return carry;
}

extern "C" void myriad_mul_basecase(u64 *r, const u64 *a, size_t na, const u64 *b, size_t nb) {
#if GJ_WIN64_GNU_ASM
    if (na == 0 || nb == 0) {
        if (na + nb) std::memset(r, 0, (na + nb) * sizeof(u64));
        return;
    }
    if (gj_fastMulAsm()) { gjasm_mul_basecase(r, a, na, b, nb); return; }
#endif
    std::memset(r, 0, (na + nb) * sizeof(u64));
    for (size_t i = 0; i < na; i++) {
        u64 ai = a[i];
        u64 carry = 0;
        size_t j = 0;
        for (; j < nb; j++) {
            u128 cur = (u128)ai * b[j] + r[i + j] + carry;
            r[i + j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        size_t k = i + j;
        while (carry && k < na + nb) {
            u128 cur = (u128)r[k] + carry;
            r[k] = (u64)cur;
            carry = (u64)(cur >> 64);
            k++;
        }
    }
}

extern "C" void myriad_kara_finish(u64 *p1, size_t p1len, const u64 *high, size_t highLen, u64 *out, size_t outLen) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) { gjasm_kara_finish(p1, p1len, high, highLen, out, outLen); return; }
#endif
    size_t n1 = (highLen < p1len) ? highLen : p1len;
    u64 borrow = 0, carry = 0;
    for (size_t i = 0; i < n1; i++) {
        u64 pv = p1[i], hv = high[i];
        u64 d0 = pv - hv;
        u64 b0 = (pv < hv);
        u64 d = d0 - borrow;
        u64 b1 = (d0 < borrow);
        borrow = b0 | b1;
        u128 s = (u128)out[i] + d + carry;
        out[i] = (u64)s;
        carry = (u64)(s >> 64);
    }
    for (size_t i = n1; i < p1len; i++) {
        u64 d0 = p1[i];
        u64 b0 = (d0 < borrow);
        u64 d = d0 - borrow;
        borrow = b0;
        u128 s = (u128)out[i] + d + carry;
        out[i] = (u64)s;
        carry = (u64)(s >> 64);
    }
    for (size_t i = p1len; carry && i < outLen; i++) {
        u128 s = (u128)out[i] + carry;
        out[i] = (u64)s;
        carry = (u64)(s >> 64);
    }
}

extern "C" u64 myriad_lin_sub(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb) {
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_lin_sub(r, a, b, n, ca, cb);
#endif
    u64 ca_hi = 0, cb_hi = 0, borrow = 0;
    for (size_t i = 0; i < n; i++) {
        u128 pa = (u128)a[i] * ca + ca_hi;
        u64 alo = (u64)pa;
        ca_hi = (u64)(pa >> 64);
        u128 pb = (u128)b[i] * cb + cb_hi;
        u64 blo = (u64)pb;
        cb_hi = (u64)(pb >> 64);
        u64 d0 = alo - blo;
        u64 b1 = (alo < blo);
        u64 d = d0 - borrow;
        u64 b2 = (d0 < borrow);
        r[i] = d;
        borrow = b1 | b2;
    }
    return ca_hi - cb_hi - borrow;
}

extern "C" void myriad_lin_add(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb) {
    // r9 Win64 fast asm had a carry-propagation defect on multi-limb inputs
    // (verified against exact big-integer arithmetic); use the verified C++ path.
    u64 carry = 0, top = 0;
    for (size_t i = 0; i < n; i++) {
        u128 p1 = (u128)a[i] * ca;
        u128 p2 = (u128)b[i] * cb;
        u64 l1 = (u64)p1, h1 = (u64)(p1 >> 64);
        u64 l2 = (u64)p2, h2 = (u64)(p2 >> 64);
        u64 t0 = l1 + l2;
        u64 c0 = (t0 < l1);
        u64 t1 = h1 + h2;
        u64 t2 = (t1 < h1) ? 1u : 0u;
        u64 old = t1; t1 += c0; if (t1 < old) t2++;
        old = t0; t0 += carry; u64 c2 = (t0 < old);
        old = t1; t1 += c2; if (t1 < old) t2++;
        old = t1; t1 += top; if (t1 < old) t2++;
        r[i] = t0;
        carry = t1;
        top = t2;
    }
    r[n] = carry;
    r[n + 1] = top;
}

extern "C" int myriad_lehmer2_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n,
                                u64 a00, u64 a01, u64 a10, u64 a11) {
    if (n == 0) { ox[0] = 0; oy[0] = 0; return 1; }
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_lehmer2_eq(ox, oy, x, y, n, a00, a01, a10, a11);
#endif
    i64 cx = 0, cy = 0;
    for (size_t i = 0; i < n; i++) {
        u128 dx = (u128)a00 * x[i] - (u128)a01 * y[i] + (u128)(i128)cx;
        ox[i] = (u64)dx;
        cx = (i64)(u64)(dx >> 64);
        u128 dy = (u128)a11 * y[i] - (u128)a10 * x[i] + (u128)(i128)cy;
        oy[i] = (u64)dy;
        cy = (i64)(u64)(dy >> 64);
    }
    ox[n] = (u64)cx;
    oy[n] = (u64)cy;
    return (cx >= 0 && cy >= 0) ? 1 : 0;
}

extern "C" int myriad_lehmer2_add_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n,
                                    u64 a00, u64 a01, u64 a10, u64 a11) {
    if (n == 0) { ox[0] = 0; oy[0] = 0; return 1; }
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_lehmer2_add_eq(ox, oy, x, y, n, a00, a01, a10, a11);
#endif
    u64 cx = 0, cy = 0;
    for (size_t i = 0; i < n; i++) {
        u128 tx = (u128)a00 * x[i] + (u128)a01 * y[i] + cx;
        ox[i] = (u64)tx;
        cx = (u64)(tx >> 64);
        u128 ty = (u128)a11 * y[i] + (u128)a10 * x[i] + cy;
        oy[i] = (u64)ty;
        cy = (u64)(ty >> 64);
    }
    ox[n] = cx;
    oy[n] = cy;
    return 1;
}
#endif

#if 1
// ============================================================
// GJ_PORT_P1/P2: multi-version integer kernels + runtime dispatch table
//   add/sub: scalar -> sse2 -> avx2 -> avx512f (AVX1 is not forced for 256-bit integer add)
//   xor:     scalar -> sse2 -> avx1 (FP-domain vxorps) -> avx2 -> avx512f
//   shl/shr: scalar -> avx2 -> avx512f (SSE2/AVX1 lack per-lane variable 64-bit shifts)
// All SIMD kernels compile separately with __attribute__((target(...))); baseline code does not raise ISA.
// Return value ~0ULL means a carry/borrow propagation candidate in the block; dispatcher safely falls back to next tier.
// ============================================================

static inline u64 myriad_scalar_add_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
#if GJ_WIN64_GNU_ASM
    return myriad_add_n(r, a, b, n);
#else
    u64 c = 0;
    for (size_t i = 0; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + c;
        r[i] = (u64)t; c = (u64)(t >> 64);
    }
    return c;
#endif
}
static inline u64 myriad_scalar_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
#if GJ_WIN64_GNU_ASM
    return myriad_sub_n(r, a, b, n);
#else
    u64 br = 0;
    for (size_t i = 0; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - br; u64 b2 = (t < br);
        r[i] = t2; br = b1 | b2;
    }
    return br;
#endif
}
static inline void myriad_scalar_xor_bits(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    for (size_t i = 0; i < n; i++) dst[i] = a[i] ^ b[i];
}
static inline void myriad_scalar_shl_bits(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    dst[0] = src[0] << bs;
    for (size_t i = 1; i < n; i++) dst[i] = (src[i] << bs) | (src[i - 1] >> (64 - bs));
    dst[n] = src[n - 1] >> (64 - bs);
}
static inline void myriad_scalar_shr_bits(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    for (size_t i = 0; i + 1 < n; i++) dst[i] = (src[i] >> bs) | (src[i + 1] << (64 - bs));
    dst[n - 1] = src[n - 1] >> bs;
}

// ---- ARM64 NEON basic primitives (compile-time arch check; MYRIAD_DISABLE_NEON=1 disables all) ----
#if defined(__aarch64__) && (defined(__ARM_NEON) || defined(__ARM_NEON__)) && !defined(MYRIAD_DISABLE_NEON)
#define MYRIAD_HAVE_NEON 1
#include <arm_neon.h>
#else
#define MYRIAD_HAVE_NEON 0
#endif

#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
alignas(16) static const u64 GJ_CV16[4][2] = {
    {0, 0}, {1, 0}, {0, 1}, {1, 1}
};
__attribute__((target("sse2"), noinline, unused))
static __m128i gj_sse2_lt64(__m128i x, __m128i y) {
        // SSE2 lacks signed 64-bit compare (pcmpgtq is SSE4.2): split into unsigned 32-bit compares
    const __m128i s = _mm_set1_epi32((int)0x80000000u);
    __m128i xh = _mm_xor_si128(_mm_shuffle_epi32(x, _MM_SHUFFLE(3, 3, 1, 1)), s);
    __m128i yh = _mm_xor_si128(_mm_shuffle_epi32(y, _MM_SHUFFLE(3, 3, 1, 1)), s);
    __m128i xl = _mm_xor_si128(_mm_shuffle_epi32(x, _MM_SHUFFLE(2, 2, 0, 0)), s);
    __m128i yl = _mm_xor_si128(_mm_shuffle_epi32(y, _MM_SHUFFLE(2, 2, 0, 0)), s);
    __m128i hiLt = _mm_cmpgt_epi32(yh, xh);
    __m128i hiEq = _mm_cmpeq_epi32(xh, yh);
    __m128i loLt = _mm_cmpgt_epi32(yl, xl);
    return _mm_or_si128(hiLt, _mm_and_si128(hiEq, loLt));
}
__attribute__((target("sse2"), noinline, unused))
static __m128i gj_sse2_eq64(__m128i x, __m128i y) {
    return _mm_and_si128(_mm_cmpeq_epi32(x, y),
        _mm_and_si128(_mm_cmpeq_epi32(_mm_shuffle_epi32(x, _MM_SHUFFLE(3, 2, 1, 0)),
                                      _mm_shuffle_epi32(y, _MM_SHUFFLE(3, 2, 1, 0))),
                      _mm_cmpeq_epi32(_mm_shuffle_epi32(x, _MM_SHUFFLE(2, 3, 0, 1)),
                                      _mm_shuffle_epi32(y, _MM_SHUFFLE(2, 3, 0, 1)))));
}
__attribute__((target("sse2"), noinline, unused))
static u64 myriad_add_n_sse2_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m128i ones = _mm_set1_epi64x(-1);
    __m128i pacc = _mm_setzero_si128();
    size_t i = 0;
    u64 cin = 0;
    for (; i + 2 <= n; i += 2) {
        __m128i va = _mm_loadu_si128((const __m128i *)(const void *)(a + i));
        __m128i vb = _mm_loadu_si128((const __m128i *)(const void *)(b + i));
        __m128i sv = _mm_add_epi64(va, vb);
        __m128i gv = gj_sse2_lt64(sv, va);
        pacc = _mm_or_si128(pacc, gj_sse2_eq64(sv, ones));
        unsigned gm = (unsigned)_mm_movemask_pd(_mm_castsi128_pd(gv)) & 3u;
        unsigned cm = (gm << 1) | (unsigned)cin;
        sv = _mm_add_epi64(sv, _mm_load_si128((const __m128i *)(const void *)GJ_CV16[cm & 3u]));
        _mm_storeu_si128((__m128i *)(void *)(r + i), sv);
        cin = gm >> 1;
    }
    if (_mm_movemask_pd(_mm_castsi128_pd(pacc)) != 0) return ~0ULL;
    for (; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + cin;
        r[i] = (u64)t; cin = (u64)(t >> 64);
    }
    return cin;
}
__attribute__((target("sse2"), noinline, unused))
static u64 myriad_sub_n_sse2_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m128i zero = _mm_setzero_si128();
    __m128i pacc = _mm_setzero_si128();
    size_t i = 0;
    u64 bin = 0;
    for (; i + 2 <= n; i += 2) {
        __m128i va = _mm_loadu_si128((const __m128i *)(const void *)(a + i));
        __m128i vb = _mm_loadu_si128((const __m128i *)(const void *)(b + i));
        __m128i dv = _mm_sub_epi64(va, vb);
        __m128i gv = gj_sse2_lt64(va, vb);
        pacc = _mm_or_si128(pacc, gj_sse2_eq64(dv, zero));
        unsigned gm = (unsigned)_mm_movemask_pd(_mm_castsi128_pd(gv)) & 3u;
        unsigned cm = (gm << 1) | (unsigned)bin;
        dv = _mm_sub_epi64(dv, _mm_load_si128((const __m128i *)(const void *)GJ_CV16[cm & 3u]));
        _mm_storeu_si128((__m128i *)(void *)(r + i), dv);
        bin = gm >> 1;
    }
    if (_mm_movemask_pd(_mm_castsi128_pd(pacc)) != 0) return ~0ULL;
    for (; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - bin; u64 b2 = (t < bin);
        r[i] = t2; bin = b1 | b2;
    }
    return bin;
}
__attribute__((target("sse2"), noinline, unused))
static void myriad_xor_sse2_core(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    size_t i = 0;
    for (; i + 2 <= n; i += 2) {
        __m128i x = _mm_loadu_si128((const __m128i *)(const void *)(a + i));
        __m128i y = _mm_loadu_si128((const __m128i *)(const void *)(b + i));
        _mm_storeu_si128((__m128i *)(void *)(dst + i), _mm_xor_si128(x, y));
    }
    for (; i < n; i++) dst[i] = a[i] ^ b[i];
}

alignas(32) static const u64 GJ_CV32[32][4] = {
    {0, 0, 0, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}, {1, 1, 0, 0},
    {0, 0, 1, 0}, {1, 0, 1, 0}, {0, 1, 1, 0}, {1, 1, 1, 0},
    {0, 0, 0, 1}, {1, 0, 0, 1}, {0, 1, 0, 1}, {1, 1, 0, 1},
    {0, 0, 1, 1}, {1, 0, 1, 1}, {0, 1, 1, 1}, {1, 1, 1, 1},
    {0, 0, 0, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}, {1, 1, 0, 0},
    {0, 0, 1, 0}, {1, 0, 1, 0}, {0, 1, 1, 0}, {1, 1, 1, 0},
    {0, 0, 0, 1}, {1, 0, 0, 1}, {0, 1, 0, 1}, {1, 1, 0, 1},
    {0, 0, 1, 1}, {1, 0, 1, 1}, {0, 1, 1, 1}, {1, 1, 1, 1},
};
__attribute__((target("avx2"), noinline, unused))
static u64 myriad_add_n_avx2_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m256i sign = _mm256_set1_epi64x((long long)0x8000000000000000ULL);
    const __m256i ones = _mm256_set1_epi64x(-1);
    __m256i pacc = _mm256_setzero_si256();
    size_t i = 0;
    u64 cin = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i va = _mm256_loadu_si256((const __m256i *)(const void *)(a + i));
        __m256i vb = _mm256_loadu_si256((const __m256i *)(const void *)(b + i));
        __m256i sv = _mm256_add_epi64(va, vb);
        __m256i gv = _mm256_cmpgt_epi64(_mm256_xor_si256(va, sign), _mm256_xor_si256(sv, sign));
        pacc = _mm256_or_si256(pacc, _mm256_cmpeq_epi64(sv, ones));
        unsigned gm = (unsigned)_mm256_movemask_pd(_mm256_castsi256_pd(gv));
        unsigned cm = (gm << 1) | (unsigned)cin;
        sv = _mm256_add_epi64(sv, _mm256_load_si256((const __m256i *)(const void *)GJ_CV32[cm]));
        _mm256_storeu_si256((__m256i *)(void *)(r + i), sv);
        cin = gm >> 3;
    }
    if (_mm256_movemask_pd(_mm256_castsi256_pd(pacc)) != 0) return ~0ULL;
    for (; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + cin;
        r[i] = (u64)t; cin = (u64)(t >> 64);
    }
    return cin;
}
__attribute__((target("avx2"), noinline, unused))
static u64 myriad_sub_n_avx2_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m256i sign = _mm256_set1_epi64x((long long)0x8000000000000000ULL);
    const __m256i zero = _mm256_setzero_si256();
    __m256i pacc = _mm256_setzero_si256();
    size_t i = 0;
    u64 bin = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i va = _mm256_loadu_si256((const __m256i *)(const void *)(a + i));
        __m256i vb = _mm256_loadu_si256((const __m256i *)(const void *)(b + i));
        __m256i dv = _mm256_sub_epi64(va, vb);
        __m256i gv = _mm256_cmpgt_epi64(_mm256_xor_si256(vb, sign), _mm256_xor_si256(va, sign));
        pacc = _mm256_or_si256(pacc, _mm256_cmpeq_epi64(dv, zero));
        unsigned gm = (unsigned)_mm256_movemask_pd(_mm256_castsi256_pd(gv));
        unsigned cm = (gm << 1) | (unsigned)bin;
        dv = _mm256_sub_epi64(dv, _mm256_load_si256((const __m256i *)(const void *)GJ_CV32[cm]));
        _mm256_storeu_si256((__m256i *)(void *)(r + i), dv);
        bin = gm >> 3;
    }
    if (_mm256_movemask_pd(_mm256_castsi256_pd(pacc)) != 0) return ~0ULL;
    for (; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - bin; u64 b2 = (t < bin);
        r[i] = t2; bin = b1 | b2;
    }
    return bin;
}
__attribute__((target("avx"), noinline, unused))
static void myriad_xor_avx1_core(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256 x = _mm256_loadu_ps((const float *)(const void *)(a + i));
        __m256 y = _mm256_loadu_ps((const float *)(const void *)(b + i));
        __m256 z = _mm256_xor_ps(x, y);
        _mm256_storeu_ps((float *)(void *)(dst + i), z);
    }
    for (; i < n; i++) dst[i] = a[i] ^ b[i];
}
__attribute__((target("avx2"), noinline, unused))
static void myriad_xor_avx2_core(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256i x = _mm256_loadu_si256((const __m256i *)(const void *)(a + i));
        __m256i y = _mm256_loadu_si256((const __m256i *)(const void *)(b + i));
        _mm256_storeu_si256((__m256i *)(void *)(dst + i), _mm256_xor_si256(x, y));
    }
    for (; i < n; i++) dst[i] = a[i] ^ b[i];
}
__attribute__((target("avx512f"), noinline, unused))
static void myriad_xor_avx512_core(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m512i x = _mm512_loadu_si512((const void *)(a + i));
        __m512i y = _mm512_loadu_si512((const void *)(b + i));
        _mm512_storeu_si512((void *)(dst + i), _mm512_xor_si512(x, y));
    }
    for (; i < n; i++) dst[i] = a[i] ^ b[i];
}
__attribute__((target("avx512f"), noinline, unused))
static u64 myriad_add_n_avx512_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m512i ones = _mm512_set1_epi64(-1);
    const __m512i addOne = _mm512_set1_epi64(1);
    __mmask8 pacc = 0;
    size_t i = 0;
    u64 cin = 0;
    for (; i + 8 <= n; i += 8) {
        __m512i va = _mm512_loadu_si512((const void *)(a + i));
        __m512i vb = _mm512_loadu_si512((const void *)(b + i));
        __m512i sv = _mm512_add_epi64(va, vb);
        __mmask8 gm = _mm512_cmp_epu64_mask(sv, va, _MM_CMPINT_LT);
        pacc |= _mm512_cmpeq_epi64_mask(sv, ones);
        __mmask8 cm = (__mmask8)((gm << 1) | (__mmask8)cin);
        sv = _mm512_mask_add_epi64(sv, cm, sv, addOne);
        _mm512_storeu_si512((void *)(r + i), sv);
        cin = (u64)(gm >> 7);
    }
    if (pacc) return ~0ULL;
    for (; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + cin;
        r[i] = (u64)t; cin = (u64)(t >> 64);
    }
    return cin;
}
__attribute__((target("avx512f"), noinline, unused))
static u64 myriad_sub_n_avx512_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const __m512i one = _mm512_set1_epi64(1);
    __mmask8 pacc = 0;
    size_t i = 0;
    u64 bin = 0;
    for (; i + 8 <= n; i += 8) {
        __m512i va = _mm512_loadu_si512((const void *)(a + i));
        __m512i vb = _mm512_loadu_si512((const void *)(b + i));
        __m512i dv = _mm512_sub_epi64(va, vb);
        __mmask8 gm = _mm512_cmp_epu64_mask(va, vb, _MM_CMPINT_LT);
        pacc |= _mm512_cmpeq_epi64_mask(dv, _mm512_setzero_si512());
        __mmask8 cm = (__mmask8)((gm << 1) | (__mmask8)bin);
        dv = _mm512_mask_sub_epi64(dv, cm, dv, one);
        _mm512_storeu_si512((void *)(r + i), dv);
        bin = (u64)(gm >> 7);
    }
    if (pacc) return ~0ULL;
    for (; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - bin; u64 b2 = (t < bin);
        r[i] = t2; bin = b1 | b2;
    }
    return bin;
}
__attribute__((target("avx2"), noinline, unused))
static void myriad_shl_bits_avx2_core(u64 *dst, const u64 *src, size_t n, int bs) {
    __m256i vbs = _mm256_set1_epi64x((long long)bs);
    __m256i vrb = _mm256_set1_epi64x((long long)(64 - bs));
    dst[0] = src[0] << bs;
    size_t i = 1;
    for (; i + 4 <= n; i += 4) {
        __m256i v = _mm256_loadu_si256((const __m256i *)(const void *)(src + i));
        __m256i p = _mm256_loadu_si256((const __m256i *)(const void *)(src + i - 1));
        __m256i o = _mm256_or_si256(_mm256_sllv_epi64(v, vbs), _mm256_srlv_epi64(p, vrb));
        _mm256_storeu_si256((__m256i *)(void *)(dst + i), o);
    }
    for (; i < n; i++) dst[i] = (src[i] << bs) | (src[i - 1] >> (64 - bs));
    dst[n] = src[n - 1] >> (64 - bs);
}
__attribute__((target("avx2"), noinline, unused))
static void myriad_shr_bits_avx2_core(u64 *dst, const u64 *src, size_t n, int bs) {
    __m256i vbs = _mm256_set1_epi64x((long long)bs);
    __m256i vrb = _mm256_set1_epi64x((long long)(64 - bs));
    size_t i = 0;
    for (; i + 4 < n; i += 4) {
        __m256i v = _mm256_loadu_si256((const __m256i *)(const void *)(src + i));
        __m256i hi = _mm256_loadu_si256((const __m256i *)(const void *)(src + i + 1));
        __m256i o = _mm256_or_si256(_mm256_srlv_epi64(v, vbs), _mm256_sllv_epi64(hi, vrb));
        _mm256_storeu_si256((__m256i *)(void *)(dst + i), o);
    }
    for (; i + 1 < n; i++) dst[i] = (src[i] >> bs) | (src[i + 1] << (64 - bs));
    dst[n - 1] = src[n - 1] >> bs;
}
__attribute__((target("avx512f"), noinline, unused))
static void myriad_shl_bits_avx512_core(u64 *dst, const u64 *src, size_t n, int bs) {
    __m512i vbs = _mm512_set1_epi64((long long)bs);
    __m512i vrb = _mm512_set1_epi64((long long)(64 - bs));
    dst[0] = src[0] << bs;
    size_t i = 1;
    for (; i + 8 <= n; i += 8) {
        __m512i v = _mm512_loadu_si512((const void *)(src + i));
        __m512i p = _mm512_loadu_si512((const void *)(src + i - 1));
        __m512i o = _mm512_or_si512(_mm512_sllv_epi64(v, vbs), _mm512_srlv_epi64(p, vrb));
        _mm512_storeu_si512((void *)(dst + i), o);
    }
    for (; i < n; i++) dst[i] = (src[i] << bs) | (src[i - 1] >> (64 - bs));
    dst[n] = src[n - 1] >> (64 - bs);
}
__attribute__((target("avx512f"), noinline, unused))
static void myriad_shr_bits_avx512_core(u64 *dst, const u64 *src, size_t n, int bs) {
    __m512i vbs = _mm512_set1_epi64((long long)bs);
    __m512i vrb = _mm512_set1_epi64((long long)(64 - bs));
    size_t i = 0;
    for (; i + 8 < n; i += 8) {
        __m512i v = _mm512_loadu_si512((const void *)(src + i));
        __m512i hi = _mm512_loadu_si512((const void *)(src + i + 1));
        __m512i o = _mm512_or_si512(_mm512_srlv_epi64(v, vbs), _mm512_sllv_epi64(hi, vrb));
        _mm512_storeu_si512((void *)(dst + i), o);
    }
    for (; i + 1 < n; i++) dst[i] = (src[i] >> bs) | (src[i + 1] << (64 - bs));
    dst[n - 1] = src[n - 1] >> bs;
}
#endif // x86_64 SIMD

#if MYRIAD_HAVE_NEON
// NEON processes 2 limbs per uint64x2_t. Carry/borrow is extracted per lane via unsigned compare,
// then the same small lookup table as x86 propagates carries within the block; any lane equal to all-ones
// (carry may be hidden) returns ~0ULL, so the dispatcher safely falls back to scalar (same conservative policy as SSE2/AVX2).
alignas(16) static const u64 GJ_CV16_NEON[4][2] = {
    {0, 0}, {1, 0}, {0, 1}, {1, 1}
};
static inline unsigned gj_neon_carry_mask(uint64x2_t gv) {
    unsigned m = 0;
    if (vgetq_lane_u64(gv, 0) != 0) m |= 1u;
    if (vgetq_lane_u64(gv, 1) != 0) m |= 2u;
    return m;
}
static u64 myriad_add_n_neon_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const uint64x2_t ones = vdupq_n_u64(~0ULL);
    uint64x2_t pacc = vdupq_n_u64(0);
    size_t i = 0;
    u64 cin = 0;
    for (; i + 2 <= n; i += 2) {
        uint64x2_t va = vld1q_u64(a + i);
        uint64x2_t vb = vld1q_u64(b + i);
        uint64x2_t sv = vaddq_u64(va, vb);
                // overflow: a+b wraps and sv < va
        uint64x2_t gv = vcltq_u64(sv, va);
        pacc = vorrq_u64(pacc, vceqq_u64(sv, ones));
        unsigned gm = gj_neon_carry_mask(gv);
        unsigned cm = (gm << 1) | (unsigned)cin;
        sv = vaddq_u64(sv, vld1q_u64(GJ_CV16_NEON[cm & 3u]));
        vst1q_u64(r + i, sv);
        cin = gm >> 1;
    }
    if (vgetq_lane_u64(pacc, 0) != 0 || vgetq_lane_u64(pacc, 1) != 0) return ~0ULL;
    for (; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + cin;
        r[i] = (u64)t; cin = (u64)(t >> 64);
    }
    return cin;
}
static u64 myriad_sub_n_neon_core(u64 *r, const u64 *a, const u64 *b, size_t n) {
    const uint64x2_t zero = vdupq_n_u64(0);
    uint64x2_t pacc = vdupq_n_u64(0);
    size_t i = 0;
    u64 bin = 0;
    for (; i + 2 <= n; i += 2) {
        uint64x2_t va = vld1q_u64(a + i);
        uint64x2_t vb = vld1q_u64(b + i);
        uint64x2_t dv = vsubq_u64(va, vb);
                // borrow: va < vb
        uint64x2_t gv = vcltq_u64(va, vb);
        pacc = vorrq_u64(pacc, vceqq_u64(dv, zero));
        unsigned gm = gj_neon_carry_mask(gv);
        unsigned cm = (gm << 1) | (unsigned)bin;
        dv = vsubq_u64(dv, vld1q_u64(GJ_CV16_NEON[cm & 3u]));
        vst1q_u64(r + i, dv);
        bin = gm >> 1;
    }
    if (vgetq_lane_u64(pacc, 0) != 0 || vgetq_lane_u64(pacc, 1) != 0) return ~0ULL;
    for (; i < n; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - bin; u64 b2 = (t < bin);
        r[i] = t2; bin = b1 | b2;
    }
    return bin;
}
static void myriad_xor_neon_core(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    size_t i = 0;
    for (; i + 2 <= n; i += 2) {
        uint64x2_t x = vld1q_u64(a + i);
        uint64x2_t y = vld1q_u64(b + i);
        vst1q_u64(dst + i, veorq_u64(x, y));
    }
    for (; i < n; i++) dst[i] = a[i] ^ b[i];
}
static void myriad_shl_neon_core(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    if (bs == 0) { for (size_t i = 0; i < n; i++) dst[i] = src[i]; dst[n] = 0; return; }
    const int64x2_t vbs = vdupq_n_s64(bs);
    const int64x2_t vrb = vdupq_n_s64(64 - bs);
    dst[0] = src[0] << bs;
    size_t i = 1;
    for (; i + 2 <= n; i += 2) {
        uint64x2_t v = vld1q_u64(src + i);
        uint64x2_t p = vld1q_u64(src + i - 1);
                // right shift 64-bs: NEON in this header lacks vector-count vshrq_u64; use negative-count USHL.
        uint64x2_t o = vorrq_u64(vshlq_u64(v, vbs), vshlq_u64(p, vnegq_s64(vrb)));
        vst1q_u64(dst + i, o);
    }
    for (; i < n; i++) dst[i] = (src[i] << bs) | (src[i - 1] >> (64 - bs));
    dst[n] = src[n - 1] >> (64 - bs);
}
static void myriad_shr_neon_core(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    if (bs == 0) { for (size_t i = 0; i < n; i++) dst[i] = src[i]; return; }
    const int64x2_t vbs = vdupq_n_s64(bs);
    const int64x2_t vrb = vdupq_n_s64(64 - bs);
    size_t i = 0;
    for (; i + 2 < n; i += 2) {
        uint64x2_t v = vld1q_u64(src + i);
        uint64x2_t hi = vld1q_u64(src + i + 1);
                // right shift bs: negative-count USHL; left shift 64-bs.
        uint64x2_t o = vorrq_u64(vshlq_u64(v, vnegq_s64(vbs)), vshlq_u64(hi, vrb));
        vst1q_u64(dst + i, o);
    }
    for (; i + 1 < n; i++) dst[i] = (src[i] >> bs) | (src[i + 1] << (64 - bs));
    dst[n - 1] = src[n - 1] >> bs;
}
#endif // MYRIAD_HAVE_NEON

typedef u64 (*MyriadBinAddSubFn)(u64 *, const u64 *, const u64 *, size_t);
typedef void (*MyriadBinXorFn)(u64 *, const u64 *, const u64 *, size_t);
typedef void (*MyriadBinShiftFn)(u64 *, const u64 *, size_t, int);
struct MyriadBinAddSubDesc { int backend; const char *name; size_t minLimbs; MyriadBinAddSubFn fn; };
struct MyriadBinXorDesc { int backend; const char *name; size_t minLimbs; MyriadBinXorFn fn; };
struct MyriadBinShiftDesc { int backend; const char *name; size_t minLimbs; MyriadBinShiftFn fn; };

static const MyriadBinAddSubDesc GJ_ADD_TABLE[] = {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    {gjcpu::BE_AVX512, "avx512", ::myriad::tuning::avx512Min(), myriad_add_n_avx512_core},
    {gjcpu::BE_AVX2,   "avx2",   ::myriad::tuning::avx2Min(),   myriad_add_n_avx2_core},
    {gjcpu::BE_SSE2,   "sse2",   ::myriad::tuning::sse2Min(),   myriad_add_n_sse2_core},
#endif
#if MYRIAD_HAVE_NEON
    {gjcpu::BE_NEON,   "neon",   ::myriad::tuning::neonMin(),   myriad_add_n_neon_core},
#endif
    {gjcpu::BE_SCALAR, "scalar", 0,                myriad_scalar_add_n},
};
static const MyriadBinAddSubDesc GJ_SUB_TABLE[] = {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    {gjcpu::BE_AVX512, "avx512", ::myriad::tuning::avx512Min(), myriad_sub_n_avx512_core},
    {gjcpu::BE_AVX2,   "avx2",   ::myriad::tuning::avx2Min(),   myriad_sub_n_avx2_core},
    {gjcpu::BE_SSE2,   "sse2",   ::myriad::tuning::sse2Min(),   myriad_sub_n_sse2_core},
#endif
#if MYRIAD_HAVE_NEON
    {gjcpu::BE_NEON,   "neon",   ::myriad::tuning::neonMin(),   myriad_sub_n_neon_core},
#endif
    {gjcpu::BE_SCALAR, "scalar", 0,                myriad_scalar_sub_n},
};
static const MyriadBinXorDesc GJ_XOR_TABLE[] = {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    {gjcpu::BE_AVX512, "avx512", ::myriad::tuning::xorAvx512Min(), myriad_xor_avx512_core},
    {gjcpu::BE_AVX2,   "avx2",   ::myriad::tuning::xorAvx2Min(),   myriad_xor_avx2_core},
    {gjcpu::BE_AVX1,   "avx1",   ::myriad::tuning::xorAvx1Min(),   myriad_xor_avx1_core},
    {gjcpu::BE_SSE2,   "sse2",   ::myriad::tuning::xorSse2Min(),   myriad_xor_sse2_core},
#endif
#if MYRIAD_HAVE_NEON
    {gjcpu::BE_NEON,   "neon",   ::myriad::tuning::xorNeonMin(),   myriad_xor_neon_core},
#endif
    {gjcpu::BE_SCALAR, "scalar", 0,                    myriad_scalar_xor_bits},
};
static const MyriadBinShiftDesc GJ_SHL_TABLE[] = {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    {gjcpu::BE_AVX512, "avx512", ::myriad::tuning::shiftAvx512Min(), myriad_shl_bits_avx512_core},
    {gjcpu::BE_AVX2,   "avx2",   ::myriad::tuning::shiftAvx2Min(),   myriad_shl_bits_avx2_core},
#endif
#if MYRIAD_HAVE_NEON
    {gjcpu::BE_NEON,   "neon",   ::myriad::tuning::shiftNeonMin(),   myriad_shl_neon_core},
#endif
    {gjcpu::BE_SCALAR, "scalar", 0,                      myriad_scalar_shl_bits},
};
static const MyriadBinShiftDesc GJ_SHR_TABLE[] = {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    {gjcpu::BE_AVX512, "avx512", ::myriad::tuning::shiftAvx512Min(), myriad_shr_bits_avx512_core},
    {gjcpu::BE_AVX2,   "avx2",   ::myriad::tuning::shiftAvx2Min(),   myriad_shr_bits_avx2_core},
#endif
#if MYRIAD_HAVE_NEON
    {gjcpu::BE_NEON,   "neon",   ::myriad::tuning::shiftNeonMin(),   myriad_shr_neon_core},
#endif
    {gjcpu::BE_SCALAR, "scalar", 0,                      myriad_scalar_shr_bits},
};

static inline u64 myriad_small_add_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
    switch (n) {
    case 0: return 0;
    case 1: { u128 z = (u128)a[0] + b[0]; r[0] = (u64)z; return (u64)(z >> 64); }
    case 2: { u128 z = (u128)a[0] + b[0]; r[0] = (u64)z; u64 c = (u64)(z >> 64);
              z = (u128)a[1] + b[1] + c; r[1] = (u64)z; return (u64)(z >> 64); }
    case 3: { u128 z = (u128)a[0] + b[0]; r[0] = (u64)z; u64 c = (u64)(z >> 64);
              z = (u128)a[1] + b[1] + c; r[1] = (u64)z; c = (u64)(z >> 64);
              z = (u128)a[2] + b[2] + c; r[2] = (u64)z; return (u64)(z >> 64); }
    case 4: { u128 z = (u128)a[0] + b[0]; r[0] = (u64)z; u64 c = (u64)(z >> 64);
              z = (u128)a[1] + b[1] + c; r[1] = (u64)z; c = (u64)(z >> 64);
              z = (u128)a[2] + b[2] + c; r[2] = (u64)z; c = (u64)(z >> 64);
              z = (u128)a[3] + b[3] + c; r[3] = (u64)z; return (u64)(z >> 64); }
    default: { u64 c = 0; for (size_t i = 0; i < n; i++) { u128 z = (u128)a[i] + b[i] + c; r[i] = (u64)z; c = (u64)(z >> 64); } return c; }
    }
}
static inline u64 myriad_small_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n) {
    switch (n) {
    case 0: return 0;
    case 1: { u64 av = a[0], bv = b[0]; r[0] = av - bv; return (u64)(av < bv); }
    case 2: { u64 br = 0;
              u64 av = a[0], bv = b[0]; u64 t = av - bv, b1 = (av < bv), b2 = 0; u64 t2 = t; r[0] = t2; br = b1 | b2;
              av = a[1]; bv = b[1]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[1] = t2; return b1 | b2; }
    case 3: { u64 br = 0;
              u64 av = a[0], bv = b[0]; u64 t = av - bv, b1 = (av < bv), b2 = 0; u64 t2 = t; r[0] = t2; br = b1 | b2;
              av = a[1]; bv = b[1]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[1] = t2; br = b1 | b2;
              av = a[2]; bv = b[2]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[2] = t2; return b1 | b2; }
    case 4: { u64 br = 0;
              u64 av = a[0], bv = b[0]; u64 t = av - bv, b1 = (av < bv), b2 = 0; u64 t2 = t; r[0] = t2; br = b1 | b2;
              av = a[1]; bv = b[1]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[1] = t2; br = b1 | b2;
              av = a[2]; bv = b[2]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[2] = t2; br = b1 | b2;
              av = a[3]; bv = b[3]; t = av - bv; b1 = (av < bv); t2 = t - br; b2 = (t < br); r[3] = t2; return b1 | b2; }
    default: { u64 br = 0; for (size_t i = 0; i < n; i++) { u64 av = a[i], bv = b[i]; u64 t = av - bv, b1 = (av < bv); u64 t2 = t - br, b2 = (t < br); r[i] = t2; br = b1 | b2; } return br; }
    }
}
static inline u64 myriad_add_n_fast(u64 *r, const u64 *a, const u64 *b, size_t n) {
#if GJ_WIN64_GNU_ASM
        // Win64 small limbs use host inline fast path, avoiding extern asm call overhead; n>=8 still favors extern asm.
    if (n <= 4) return myriad_small_add_n(r, a, b, n);
    return myriad_add_n(r, a, b, n);
#else
    const int be = gjcpu::activeBackend();
    size_t lo = (be == gjcpu::BE_NEON) ? ::myriad::tuning::neonMin() : ::myriad::tuning::sse2Min();
    if (n <= lo) return myriad_scalar_add_n(r, a, b, n);
        // SIMD kernels may write r before carry-propagation fallback; if r aliases input exactly, use scalar to avoid reading overwritten input.
    if (r == a || r == b) return myriad_scalar_add_n(r, a, b, n);
    for (size_t k = 0; k < sizeof(GJ_ADD_TABLE) / sizeof(GJ_ADD_TABLE[0]); k++) {
        const MyriadBinAddSubDesc &e = GJ_ADD_TABLE[k];
        if (e.backend != be || n < e.minLimbs) continue;
        u64 c = e.fn(r, a, b, n);
        if (c != ~0ULL) return c;
    }
    return myriad_scalar_add_n(r, a, b, n);
#endif
}
static inline u64 myriad_sub_n_fast(u64 *r, const u64 *a, const u64 *b, size_t n) {
#if GJ_WIN64_GNU_ASM
    if (n <= 4) return myriad_small_sub_n(r, a, b, n);
    return myriad_sub_n(r, a, b, n);
#else
    const int be = gjcpu::activeBackend();
    size_t lo = (be == gjcpu::BE_NEON) ? ::myriad::tuning::neonMin() : ::myriad::tuning::sse2Min();
    if (n <= lo) return myriad_scalar_sub_n(r, a, b, n);
        // Same as above: SIMD fallback may have written r; if output aliases input exactly, use scalar.
    if (r == a || r == b) return myriad_scalar_sub_n(r, a, b, n);
    for (size_t k = 0; k < sizeof(GJ_SUB_TABLE) / sizeof(GJ_SUB_TABLE[0]); k++) {
        const MyriadBinAddSubDesc &e = GJ_SUB_TABLE[k];
        if (e.backend != be || n < e.minLimbs) continue;
        u64 c = e.fn(r, a, b, n);
        if (c != ~0ULL) return c;
    }
    return myriad_scalar_sub_n(r, a, b, n);
#endif
}
static inline void myriad_xor_bits(u64 *dst, const u64 *a, const u64 *b, size_t n) {
    const int be = gjcpu::activeBackend();
    for (size_t k = 0; k < sizeof(GJ_XOR_TABLE) / sizeof(GJ_XOR_TABLE[0]); k++) {
        const MyriadBinXorDesc &e = GJ_XOR_TABLE[k];
        if (e.backend != be || n < e.minLimbs) continue;
        e.fn(dst, a, b, n); return;
    }
    myriad_scalar_xor_bits(dst, a, b, n);
}
static inline void myriad_shl_bits_fast(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    if (bs == 0) { for (size_t i = 0; i <= n; i++) dst[i] = src[i]; return; }
    const int be = gjcpu::activeBackend();
    for (size_t k = 0; k < sizeof(GJ_SHL_TABLE) / sizeof(GJ_SHL_TABLE[0]); k++) {
        const MyriadBinShiftDesc &e = GJ_SHL_TABLE[k];
        if (e.backend != be || n < e.minLimbs) continue;
        e.fn(dst, src, n, bs); return;
    }
    myriad_scalar_shl_bits(dst, src, n, bs);
}
static inline void myriad_shr_bits_fast(u64 *dst, const u64 *src, size_t n, int bs) {
    if (n == 0) return;
    if (bs == 0) { for (size_t i = 0; i < n; i++) dst[i] = src[i]; return; }
    const int be = gjcpu::activeBackend();
    for (size_t k = 0; k < sizeof(GJ_SHR_TABLE) / sizeof(GJ_SHR_TABLE[0]); k++) {
        const MyriadBinShiftDesc &e = GJ_SHR_TABLE[k];
        if (e.backend != be || n < e.minLimbs) continue;
        e.fn(dst, src, n, bs); return;
    }
    myriad_scalar_shr_bits(dst, src, n, bs);
}
#endif

inline int clz64(u64 x) {
    if (!x) return 64;
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_clzll(x);
#else
    int n = 0;
    while (!(x & (1ULL << 63))) { x <<= 1; n++; }
    return n;
#endif
}

// 128/64 unsigned division: check hi < d to avoid divq #DE (divide error); quotient/remainder returned normally.
inline u64 div128by64(u64 hi, u64 lo, u64 d, u64 &rem) {
#if (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
    u64 q;
    __asm__("divq %%rcx" : "=a"(q), "=d"(rem) : "a"(lo), "d"(hi), "c"(d) : "cc");
    return q;
#else
    u128 cur = ((u128)hi << 64) | (u128)lo;
    rem = (u64)(cur % d);
    return (u64)(cur / d);
#endif
}
// Test q * b <= a (q<2^64, b<2^128, a<2^128) using 64-bit chunk multiplication and 128-bit compare.
inline bool mul64x128Le(u64 q, u128 b, u128 a) {
    u64 b0 = (u64)b, b1 = (u64)(b >> 64);
    u128 p0 = (u128)b0 * q;
    u128 p1 = (u128)b1 * q;
    u64 lo0 = (u64)p0, hi0 = (u64)(p0 >> 64);
    u64 lo1 = (u64)p1, hi1 = (u64)(p1 >> 64);
    u64 r1 = lo1 + hi0;
    u64 c = (r1 < lo1) ? 1ULL : 0ULL;
    u64 r2 = hi1 + c;
    u64 ah = (u64)(a >> 64), al = (u64)a;
    if (r2 != 0) return false;
    if (r1 != ah) return r1 < ah;
    return lo0 <= al;
}
// 64-bit small-quotient division: current n/d < 8; use 3-bit branch handling.
static inline u64 div1Small(u64 n, u64 d, u64 &rem) {
    u64 r = n, q = 0, m;
    m = 0 - (u64)((r >> 2) >= d); r -= (d << 2) & m; q |= 4 & m;
    m = 0 - (u64)((r >> 1) >= d); r -= (d << 1) & m; q |= 2 & m;
    m = 0 - (u64)(r >= d);        r -= d & m;        q |= 1 & m;
    rem = r; return q;
}
// GMP hgcd2-style 128/128 division: compute q=floor(n/d), n is dividend.
// Requires n>=d and the 64-bit high halves of n,d are not all zero (both < 2^64).
static inline u64 div2_rem128(u128 &n, u128 d) {
    u64 n1 = (u64)(n >> 64), n0 = (u64)n;
    u64 d1 = (u64)(d >> 64), d0 = (u64)d;
    int dcnt = clz64(d1) - clz64(n1);
    u64 dd1, dd0;
    if (dcnt == 0) { dd1 = d1; dd0 = d0; }
    else {
        dd1 = (d1 << dcnt) | (d0 >> (64 - dcnt));
        dd0 = d0 << dcnt;
    }
    u64 q = 0;
    do {
        q <<= 1;
        u64 mask;
        if (n1 == dd1) mask = 0 - (u64)(n0 >= dd0);
        else           mask = 0 - (u64)(n1 > dd1);
        q -= mask;
        u64 s0 = dd0 & mask, s1 = dd1 & mask;
        u64 t0 = n0 - s0;
        u64 br = (n0 < s0) ? 1ULL : 0ULL;
        n0 = t0;
        n1 = n1 - s1 - br;
        dd0 = (dd1 << 63) | (dd0 >> 1);
        dd1 >>= 1;
    } while (dcnt--);
    n = ((u128)n1 << 64) | n0;
    return q;
}
// 64x64 -> signed 128-bit (q unsigned, m signed)
static inline i128 mul_q_i64(u64 q, i64 m) {
    u64 am = (m < 0) ? (0ULL - (u64)m) : (u64)m;
    u128 p = (u128)q * am;
    return (m < 0) ? -(i128)p : (i128)p;
}
// 128/128 division: valid only when quotient satisfies a / b < 2^64.
// Use this 64-bit small-quotient estimate for small cases; otherwise use generic hardware divq.
inline u64 divmod128Fast(u128 a, u128 b, u128 &remOut) {
    u64 ah = (u64)(a >> 64), al = (u64)a;
    u64 bh = (u64)(b >> 64), bl = (u64)b;
    if (bh == 0) {
        u64 rem;
        u64 q = div128by64(ah, al, bl, rem);
        remOut = rem;
        return q;
    }
        if ((ah >> 3) < bh) {                         // quotient 64-bit high part <= 7
        u64 remH;
        u64 q = div1Small(ah, bh, remH);
        while (q && !mul64x128Le(q, b, a)) q--;
        u128 rem = a - (u128)q * b;
        while (rem >= b) { q++; rem -= b; }
        remOut = rem;
        return q;
    }
    int sh = clz64(bh);
    u64 a2, a1, b1;
    if (sh == 0) {
        a2 = 0; a1 = ah; b1 = bh;
    } else {
        a2 = ah >> (64 - sh);
        a1 = (ah << sh) | (al >> (64 - sh));
        b1 = (bh << sh) | (bl >> (64 - sh));
    }
    u64 q;
    if (a2 >= b1) {
        q = ~0ULL;
    } else {
        u64 rem;
        q = div128by64(a2, a1, b1, rem);
    }
    while (q && !mul64x128Le(q, b, a)) q--;
    u128 rem = a - (u128)q * b;
    while (rem >= b) { q++; rem -= b; }
    remOut = rem;
    return q;
}
inline u64 div128Fast(u128 a, u128 b) {
    u128 rem; return divmod128Fast(a, b, rem);
}
inline int ctz64(u64 x) {
    if (!x) return 64;
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_ctzll(x);
#else
    int n = 0;
    while (!(x & 1ULL)) { x >>= 1; n++; }
    return n;
#endif
}
