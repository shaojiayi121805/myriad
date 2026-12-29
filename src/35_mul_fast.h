// ============================================================
// src/35_mul_fast.h - Karatsuba / Toom / NTT / FFT fast multiplication and mul() dispatch
// ============================================================
// ------------------------------------------------------------
//  Karatsuba (medium) + 3-prime NTT convolution (large)
//  Limbs are base 2^64 digits; NTT splits into 32-bit words and reconstructs via 3-prime CRT
// ------------------------------------------------------------
// Build-time hard switch: when set to 1 no worker threads are created and all
// parallel dispatch helpers take their serial path. Unlike tuning PAR_MIN,
// this also covers unbalanced chunked multiplication and allocation shapes.
#ifndef MYRIAD_DISABLE_PAR
#define MYRIAD_DISABLE_PAR 0
#endif

#ifndef MYRIAD_DISABLE_FFT_AVX2
#define MYRIAD_DISABLE_FFT_AVX2 0
#endif
#if !MYRIAD_DISABLE_FFT_AVX2 && (defined(__x86_64__) || defined(__amd64__)) && (defined(__GNUC__) || defined(__clang__))
#define MYRIAD_HAVE_FFT_AVX2 1
#else
#define MYRIAD_HAVE_FFT_AVX2 0
#endif

// Recursive dispatch: when size exceeds a single NTT's modulus length limit, Toom/Karatsuba subtrees
// switch directly to NTT once reduced to a coverable length, instead of falling back to mulRaw forever.
namespace gjntt {
inline bool nttWins(size_t na, size_t nb, bool square);
inline void nttMulRaw(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, bool square);
}

namespace gjmul {

// Runtime node check: whether current subproblem uses NTT directly. If length exceeds 3*2^21 support,
// nttWins returns false and the caller keeps splitting with Toom/Karatsuba until the subtree fits.
inline bool tryNttNode(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, bool square) {
    if (na < ::myriad::tuning::nttThresh() || nb < ::myriad::tuning::nttThresh()) return false;
    if (!gjntt::nttWins(na, nb, square)) return false;
    gjntt::nttMulRaw(a, na, b, nb, r, square);
    return true;
}

// dst[0..dn) += src[0..sn)   (sn <= dn)
inline void addInto(u64 *dst, size_t dn, const u64 *src, size_t sn) {
#if GJ_WIN64_GNU_ASM
    if (sn) {
        u64 carry = myriad_add_n(dst, dst, src, sn);
        size_t i = sn;
        while (carry && i < dn) {
            u64 s = dst[i] + 1;
            carry = (s == 0);
            dst[i] = s;
            i++;
        }
    }
#else
    u64 carry = 0;
    size_t i = 0;
    for (; i < sn; i++) {
        u64 s = dst[i] + src[i];
        u64 c1 = (s < src[i]);
        u64 s2 = s + carry;
        u64 c2 = (s2 < carry);
        dst[i] = s2;
        carry = c1 | c2;
    }
    for (; carry && i < dn; i++) {
        u64 s = dst[i] + carry;
        carry = (s < carry);
        dst[i] = s;
    }
#endif
}

// dst[0..dn) -= src[0..sn)   (assumes dst >= src)
inline void subFrom(u64 *dst, size_t dn, const u64 *src, size_t sn) {
#if GJ_WIN64_GNU_ASM
    if (sn) {
        u64 borrow = myriad_sub_n(dst, dst, src, sn);
        size_t i = sn;
        while (borrow && i < dn) {
            u64 t = dst[i] - 1;
            borrow = (dst[i] == 0);
            dst[i] = t;
            i++;
        }
    }
#else
    u64 borrow = 0;
    size_t i = 0;
    for (; i < sn; i++) {
        u64 t = dst[i] - src[i];
        u64 b1 = (dst[i] < src[i]);
        u64 t2 = t - borrow;
        u64 b2 = (t < borrow);
        dst[i] = t2;
        borrow = b1 | b2;
    }
    for (; borrow && i < dn; i++) {
        u64 t = dst[i] - borrow;
        borrow = (dst[i] < borrow);
        dst[i] = t;
    }
#endif
}

inline void sumHalvesP(const u64 *x, size_t h, size_t t, u64 *out) {
#if GJ_WIN64_GNU_ASM
    u64 carry = myriad_add_n(out, x, x + h, h);
    if (t > h) {
        u64 v = x[2 * h];
        u64 s = v + carry;
        out[h] = s;
        carry = (s < v) ? 1ULL : 0ULL;
    }
    out[t] = carry;
#else
    u64 carry = 0;
    for (size_t i = 0; i < t; i++) {
        u64 a = (i < h) ? x[i] : 0;
        u64 b = x[h + i];
        u128 s = (u128)a + b + carry;
        out[i] = (u64)s;
        carry = (u64)(s >> 64);
    }
    out[t] = carry;
#endif
}

// ---- Arena-based Karatsuba: all intermediates come from caller-provided sc buffer; recursion does not allocate ----
// Memory layout: each level uses 2h + 2t + (2m+2) + 2m (~4n + m); depth log2 => ~8*min(na,nb)+256 limbs
inline void karaEqParImpl(const u64 *a, const u64 *b, size_t n, u64 *r, u64 *sc);
#if !GJ_WIN64_GNU_ASM
extern "C" void myriad_kara_a26(const u64 *a, const u64 *b, u64 *r, u64 *sc) {
    (void)sc;
    std::memset(r, 0, 52 * sizeof(u64));
    for (size_t i = 0; i < 26; i++) {
        u64 carry = 0;
        for (size_t j = 0; j < 26; j++) {
            u128 cur = (u128)a[i] * b[j] + r[i + j] + carry;
            r[i + j] = (u64)cur; carry = (u64)(cur >> 64);
        }
        size_t k = i + 26;
        while (carry && k < 52) { u128 cur = (u128)r[k] + carry; r[k] = (u64)cur; carry = (u64)(cur >> 64); k++; }
    }
}
extern "C" void myriad_kara_a52(const u64 *a, const u64 *b, u64 *r, u64 *sc) {
    (void)sc;
    std::memset(r, 0, 104 * sizeof(u64));
    for (size_t i = 0; i < 52; i++) {
        u64 carry = 0;
        for (size_t j = 0; j < 52; j++) {
            u128 cur = (u128)a[i] * b[j] + r[i + j] + carry;
            r[i + j] = (u64)cur; carry = (u64)(cur >> 64);
        }
        size_t k = i + 52;
        while (carry && k < 104) { u128 cur = (u128)r[k] + carry; r[k] = (u64)cur; carry = (u64)(cur >> 64); k++; }
    }
}
#endif
extern "C" void myriad_kara_a26(const u64 *a, const u64 *b, u64 *r, u64 *sc);
extern "C" void myriad_kara_a52(const u64 *a, const u64 *b, u64 *r, u64 *sc);
inline size_t mulKaraNeed(size_t na, size_t nb);
inline size_t sqrKaraNeed(size_t n);
inline void karaEqA(const u64 *a, const u64 *b, size_t n, u64 *r, u64 *sc) {
    if (gjcpu::hasBmi2() && gjcpu::hasAdx()) {
        if (n == 26) { myriad_kara_a26(a, b, r, sc); return; }
        if (n == 52) { myriad_kara_a52(a, b, r, sc); return; }
    }
    if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::kparMin() && n <= ::myriad::tuning::kparMax()) { karaEqParImpl(a, b, n, r, sc); return; }
    if (n <= ::myriad::tuning::karaThresh()) { mulRaw(a, n, b, n, r); return; }
    if (n >= ::myriad::tuning::nttThresh() && tryNttNode(a, n, b, n, r, false)) return;
    size_t h = n >> 1, t = n - h;
    size_t m = t + 1;
        // Sub-products p0/p2: low part written to r[0..2h), high part to r[2h..2n)
    u64 *p1 = sc;
    u64 *sa = p1 + 2 * m + 2;
    u64 *sb = sa + m;
    u64 *sub = sb + m;
    karaEqA(a, b, h, r, sub);
    karaEqA(a + h, b + h, t, r + 2 * h, sub);
    sumHalvesP(a, h, t, sa);
    sumHalvesP(b, h, t, sb);
    karaEqA(sa, sb, t, p1, sub);
    size_t p1len = 2 * t + 2;
    p1[2 * t] = 0; p1[2 * t + 1] = 0;
    u64 ca = sa[t], cb = sb[t];
    if (ca | cb) {
        if (ca) addInto(p1 + t, t + 2, sb, t);
        if (cb) addInto(p1 + t, t + 2, sa, t);
        if (ca & cb) { u64 one = 1; addInto(p1 + 2 * t, 2, &one, 1); }
    }
    subFrom(p1, p1len, r, 2 * h);
    myriad_kara_finish(p1, p1len, r + 2 * h, 2 * t, r + h, 2 * n - h);
}


// ---- Toom-3 (0, 1, -1, 2, infinity) multiply/square, recursive; all buffers supplied by caller sc ----
inline void tvZero(u64 *p, size_t L) { std::memset(p, 0, L * sizeof(u64)); }
inline int tvCmpMag(const u64 *x, const u64 *y, size_t L) {
    for (size_t i = L; i-- > 0;) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}
inline void tvAddMag(u64 *o, const u64 *x, const u64 *y, size_t L) {
#if GJ_WIN64_GNU_ASM
    if (L) myriad_add_n(o, x, y, L);
#else
    u64 c = 0;
    for (size_t i = 0; i < L; i++) {
        u64 a = x[i], b = y[i];
        u64 s = a + b; u64 c1 = (s < a) ? 1 : 0;
        u64 s2 = s + c; u64 c2 = (s2 < c) ? 1 : 0;
        o[i] = s2; c = c1 | c2;
    }
#endif
}
inline void tvSubMag(u64 *o, const u64 *x, const u64 *y, size_t L) { // |x|>=|y|
#if GJ_WIN64_GNU_ASM
    if (L) myriad_sub_n(o, x, y, L);
#else
    u64 b = 0;
    for (size_t i = 0; i < L; i++) {
        u64 a = x[i], d = y[i];
        u64 t = a - d; u64 b1 = (a < d) ? 1 : 0;
        u64 t2 = t - b; u64 b2 = (t < b) ? 1 : 0;
        o[i] = t2; b = b1 | b2;
    }
#endif
}
struct TVal { u64 *p; size_t L; bool neg; };
inline void tvSet(TVal &v, u64 *out, size_t L, bool neg) { v.p = out; v.L = L; v.neg = neg; }
inline TVal tvAdd(TVal x, TVal y, u64 *out, size_t L) {
    if (x.neg == y.neg) { tvAddMag(out, x.p, y.p, L); return {out, L, x.neg}; }
    int c = tvCmpMag(x.p, y.p, L);
    if (c == 0) { tvZero(out, L); return {out, L, false}; }
    if (c > 0) { tvSubMag(out, x.p, y.p, L); return {out, L, x.neg}; }
    tvSubMag(out, y.p, x.p, L); return {out, L, y.neg};
}
inline TVal tvSub(TVal x, TVal y, u64 *out, size_t L) {
    if (x.neg != y.neg) { tvAddMag(out, x.p, y.p, L); return {out, L, x.neg}; }
#if GJ_WIN64_GNU_ASM
    if (!x.neg) {
        u64 borrow = myriad_sub_n(out, x.p, y.p, L);
        if (!borrow) return {out, L, false};
        u64 carry = 1;
        for (size_t i = 0; i < L; i++) {
            u64 v = ~out[i];
            u64 s = v + carry;
            carry = (s < v) ? 1 : 0;
            out[i] = s;
        }
        return {out, L, true};
    }
#endif
    int c = tvCmpMag(x.p, y.p, L);
    if (c == 0) { tvZero(out, L); return {out, L, false}; }
    if (c > 0) { tvSubMag(out, x.p, y.p, L); return {out, L, x.neg}; }
    tvSubMag(out, y.p, x.p, L); return {out, L, !x.neg};
}
inline TVal tvShl(TVal x, unsigned sh, u64 *out, size_t L) {
    u64 carry = 0;
    for (size_t i = 0; i < L; i++) {
        u64 v = x.p[i];
        out[i] = (v << sh) | carry;
        carry = v >> (64 - sh);
    }
    return {out, L, x.neg};
}
inline TVal tvDiv2(TVal x, u64 *out, size_t L) {
    u64 carry = 0;
    for (size_t i = L; i-- > 0;) {
        u64 v = x.p[i];
        out[i] = (v >> 1) | (carry << 63);
        carry = v & 1;
    }
    return {out, L, x.neg};
}
inline TVal tvDiv3(TVal x, u64 *out, size_t L) {
    // Exact division by 3, processing low -> high using 3^-1 mod 2^64.
    static const u64 INV3 = 0xAAAAAAAAAAAAAAABULL;
    u64 carry = 0;
    for (size_t i = 0; i < L; i++) {
        u64 t = x.p[i] - carry;
        u64 q = t * INV3;
        out[i] = q;
        u128 s = (u128)q * 3 + carry;
        carry = (u64)(s >> 64);
    }
    return {out, L, x.neg};
}
inline void tvLoadPart(const u64 *a, size_t na, size_t t, int idx, u64 *out, size_t EL) {
    std::memset(out, 0, EL * sizeof(u64));
    size_t st = (size_t)idx * t;
    if (st < na) {
        size_t cnt = na - st; if (cnt > t) cnt = t; if (cnt > EL) cnt = EL;
        if (cnt) std::memcpy(out, a + st, cnt * sizeof(u64));
    }
}
// Evaluate a at points {0,1,-1,2,4}, write to out (EL limbs), sign handles sign
inline void tvEval(const u64 *a, size_t na, size_t t, int point, u64 *out, size_t EL,
                   u64 *tmp1, u64 *tmp2, bool &neg) {
    neg = false;
    if (point == 0) { tvLoadPart(a, na, t, 0, out, EL); return; }
    if (point == 4) { tvLoadPart(a, na, t, 2, out, EL); return; }
    size_t lim1 = (na > t) ? (na - t) : 0; if (lim1 > t) lim1 = t;
    size_t lim2 = (na > 2 * t) ? (na - 2 * t) : 0; if (lim2 > t) lim2 = t;
    size_t len0 = na < t ? na : t;
    auto addPart = [&](size_t off, size_t len) {
        if (!len) return;
        u64 carry = myriad_add_n(out, out, a + off, len);
        size_t k = len;
        while (carry && k < EL) {
            u64 v = out[k], s = v + 1;
            out[k] = s; carry = (s == 0); k++;
        }
    };
    if (point == 1) {
        size_t l0 = na < t ? na : t;
        size_t l1 = (na > t) ? (na - t < t ? na - t : t) : 0;
        size_t l2 = (na > 2 * t) ? (na - 2 * t < t ? na - 2 * t : t) : 0;
        const u64 *p1 = l1 ? a + t : a, *p2 = l2 ? a + 2 * t : a;
        u64 carry = 0;
        size_t i = 0;
        for (; i < l2; i++) {
            u128 s = (u128)a[i] + p1[i] + p2[i] + carry;
            out[i] = (u64)s; carry = (u64)(s >> 64);
        }
        for (; i < l1; i++) {
            u128 s = (u128)a[i] + p1[i] + carry;
            out[i] = (u64)s; carry = (u64)(s >> 64);
        }
        for (; i < l0; i++) {
            u128 s = (u128)a[i] + carry;
            out[i] = (u64)s; carry = (u64)(s >> 64);
        }
        for (; i < EL; i++) { out[i] = carry; carry = 0; }
        return;
    }
    if (point == -1) {
        {
            const u64 *p2 = lim2 ? a + 2 * t : a;
            size_t both = (lim2 < len0) ? lim2 : len0;
            u64 carry = 0; size_t i = 0;
            for (; i < both; i++) {
                u128 s = (u128)a[i] + p2[i] + carry;
                out[i] = (u64)s; carry = (u64)(s >> 64);
            }
            for (; i < len0; i++) {
                u128 s = (u128)a[i] + carry;
                out[i] = (u64)s; carry = (u64)(s >> 64);
            }
            for (; i < EL; i++) { out[i] = carry; carry = 0; }
        }
        const u64 *p1 = (na > t) ? a + t : a;
        int cmp = 0;
        for (size_t i = EL; i-- > 0;) {
            u64 ai = (i < lim1) ? p1[i] : 0;
            if (out[i] != ai) { cmp = out[i] < ai ? -1 : 1; break; }
        }
        if (cmp == 0) { std::memset(out, 0, EL * sizeof(u64)); return; }
        if (cmp > 0) {
            u64 br = lim1 ? myriad_sub_n(out, out, p1, lim1) : 0;
            size_t k = lim1;
            while (br && k < EL) {
                u64 v = out[k]; out[k] = v - 1; br = (v == 0); k++;
            }
            return;
        }
        std::memset(tmp1, 0, EL * sizeof(u64));
        if (lim1) std::memcpy(tmp1, p1, lim1 * sizeof(u64));
        myriad_sub_n(out, tmp1, out, EL);
        neg = true;
        return;
    }
    // point == 2: a0 + 2 a1 + 4 a2
    const u64 *p1 = (na > t) ? a + t : a;
    const u64 *p2 = (na > 2 * t) ? a + 2 * t : a;
    u64 c1hi = 0, c2hi = 0, carry = 0;
    size_t i = 0;
    for (; i < lim2; i++) {
        u64 v1 = p1[i], v2 = p2[i];
        u64 sh1 = (v1 << 1) | c1hi; c1hi = v1 >> 63;
        u64 sh2 = (v2 << 2) | c2hi; c2hi = v2 >> 62;
        u128 s = (u128)a[i] + sh1 + sh2 + carry;
        out[i] = (u64)s; carry = (u64)(s >> 64);
    }
    for (; i < lim1; i++) {
        u64 v1 = p1[i];
        u64 sh1 = (v1 << 1) | c1hi; c1hi = v1 >> 63;
        u64 sh2 = c2hi; c2hi = 0;
        u128 s = (u128)a[i] + sh1 + sh2 + carry;
        out[i] = (u64)s; carry = (u64)(s >> 64);
    }
    for (; i < len0; i++) {
        u64 sh1 = c1hi; c1hi = 0;
        u64 sh2 = c2hi; c2hi = 0;
        u128 s = (u128)a[i] + sh1 + sh2 + carry;
        out[i] = (u64)s; carry = (u64)(s >> 64);
    }
    for (; i < EL; i++) {
        u64 sh1 = c1hi; c1hi = 0;
        u64 sh2 = c2hi; c2hi = 0;
        u128 s = (u128)sh1 + sh2 + carry;
        out[i] = (u64)s; carry = (u64)(s >> 64);
    }
}
// Interpolate: p[0..4] are W-limb products (computed by caller), assemble back into r[0..rlen)
inline void toomInterp(u64 **P, bool pm1neg, size_t W, size_t t, size_t rlen, u64 *r, u64 *sc) {
    u64 *w2 = sc; sc += W;
    u64 *u1 = sc; sc += W;
    u64 *u2 = sc; sc += W;
    u64 *c3 = sc; sc += W;
    u64 *c1 = sc; sc += W;
    i128 ps = pm1neg ? -1 : 1;
    // u1 = (P1 - ps*P2)/2, w2 = (P1 + ps*P2)/2 - P0 - P4
    if (ps > 0) {
        u64 br = myriad_sub_n(u1, P[1], P[2], W); (void)br;
        myriad_add_n(w2, P[1], P[2], W);
    } else {
        myriad_add_n(u1, P[1], P[2], W);
        u64 br = myriad_sub_n(w2, P[1], P[2], W); (void)br;
    }
    tvDiv2(TVal{u1, W, false}, u1, W);
    tvDiv2(TVal{w2, W, false}, w2, W);
    myriad_sub_n(w2, w2, P[0], W);
    myriad_sub_n(w2, w2, P[4], W);
    // u2 = (P2 - P0 - 16 P4 - 4 w2)/2
    tvShl(TVal{P[4], W, false}, 4, c3, W);
    myriad_add_n(c3, c3, P[0], W);
    tvShl(TVal{w2, W, false}, 2, c1, W);
    myriad_add_n(c3, c3, c1, W);
    myriad_sub_n(u2, P[3], c3, W);
    tvDiv2(TVal{u2, W, false}, u2, W);
    // c3 = (u2 - u1)/3 (fused subtraction + exact division by 3, low -> high)
    {
        static const u64 INV3 = 0xAAAAAAAAAAAAAAABULL;
        static const u64 T1[3] = {0x5555555555555556ULL, 0x5555555555555555ULL, 0x5555555555555555ULL};
        static const u64 T2[3] = {0xAAAAAAAAAAAAAAABULL, 0xAAAAAAAAAAAAAAABULL, 0xAAAAAAAAAAAAAAAAULL};
        u64 borrow = 0, carry = 0;
        for (size_t i = 0; i < W; i++) {
            u64 a = u2[i], b = u1[i];
            u64 d0 = a - b; u64 br0 = (a < b) ? 1ULL : 0ULL;
            u64 d = d0 - borrow; u64 br1 = (d0 < borrow) ? 1ULL : 0ULL;
            borrow = br0 | br1;
            u64 t = d - carry;
            u64 q = t * INV3;
            c3[i] = q;
            carry = (u64)(q >= T1[carry]) + (u64)(q >= T2[carry]);
        }
    }
    myriad_sub_n(c1, u1, c3, W);
    // Assemble result (clamp the top coefficient to rlen).
    size_t p0n = W < rlen ? W : rlen;
    std::memcpy(r, P[0], p0n * sizeof(u64));
    if (p0n < rlen) std::memset(r + p0n, 0, (rlen - p0n) * sizeof(u64));
    auto addCoef = [&](size_t off, const u64 *src) {
        if (off >= rlen) return;
        size_t cnt = W < rlen - off ? W : rlen - off;
        addInto(r + off, rlen - off, src, cnt);
    };
    addCoef(t, c1);
    addCoef(2 * t, w2);
    addCoef(3 * t, c3);
    addCoef(4 * t, P[4]);
}
inline void mulKaraA(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, u64 *sc);
inline void sqrKaraA(const u64 *a, size_t n, u64 *r, u64 *sc);
struct ParJob {
    void (*fn)(int, void *);
    void *ctx;
    int total;
    std::atomic<int> next, finished, workersExited, errFlag;
    std::mutex errMu;
    std::exception_ptr err;
    ParJob() : fn(nullptr), ctx(nullptr), total(0), next(0), finished(0),
               workersExited(0), errFlag(0), err(nullptr) {}
    void reset() {
        fn = nullptr; ctx = nullptr; total = 0;
        next.store(0); finished.store(0);
        workersExited.store(0); errFlag.store(0);
        err = nullptr;
    }
    void recordError(std::exception_ptr e) {
        std::lock_guard<std::mutex> lk(errMu);
        if (!err) err = e;
        errFlag.store(1, std::memory_order_release);
    }
};
struct SpinPool {
    std::atomic<bool> busy;
    struct alignas(64) FastLine {
        // Pack generation and mode into one atomic word: low bit is mode
        // (0 = general, 1 = fast), upper bits are the generation.  Separate
        // gen/mode stores let a lagging worker observe the old fast generation
        // together with mode=0 from the next general run and execute a stale
        // ParJob slot.
        std::atomic<uint64_t> state;
        void (*fn)(int, void *);
        void *ctx;
    } fast;
    std::exception_ptr fastErr;
    std::mutex fastErrMu;
    std::atomic<int> fastErrFlag;
    struct alignas(64) DoneSlot { std::atomic<unsigned> v; };
    static const int MAXW = 4;
    DoneSlot done[4];
    ParJob slots[32];
    int slotGen;
    int nw;
    GjCpuMask cpuPick[MAXW];
    int cpuCnt;
    static int pickCpus(GjCpuMask *out) {
#if defined(_WIN32)
#if defined(_WIN32_WINNT) && (_WIN32_WINNT >= 0x0601)
        int cnt = 0;
        DWORD cur = GetCurrentProcessorNumber();
        DWORD len = 0;
        GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
        if (len == 0) return 0;
        std::vector<char> buf(len);
        if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
                (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf.data(), &len)) return 0;
        for (char *p = buf.data(); p < buf.data() + len; ) {
            auto *q = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)p;
            if (q->Relationship == RelationProcessorCore && q->Processor.GroupCount > 0) {
                GjCpuMask mask = q->Processor.GroupMask[0].Mask;
                if (cur < 64 && !(mask & ((GjCpuMask)1 << cur))) {
                    for (int b = 0; b < 64; b++) if (mask & ((GjCpuMask)1 << b)) {
                        if (cnt < MAXW) out[cnt++] = ((GjCpuMask)1 << b);
                        break;
                    }
                }
            }
            if (q->Size == 0) break;
            p += q->Size;
        }
        return cnt;
#elif defined(_WIN32_WINNT) && (_WIN32_WINNT >= 0x0501)
        int cnt = 0;
        DWORD cur = GetCurrentProcessorNumber();
        DWORD len = 0;
        GetLogicalProcessorInformation(nullptr, &len);
        if (len == 0) return 0;
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> buf(
            len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION) + 1);
        if (!GetLogicalProcessorInformation(buf.data(), &len)) return 0;
        size_t n = len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);
        for (size_t i = 0; i < n; i++) {
            if (buf[i].Relationship != RelationProcessorCore) continue;
            ULONG_PTR mask = buf[i].ProcessorMask;
            if (cur < 64 && (mask & ((ULONG_PTR)1 << cur))) continue;
            for (int b = 0; b < 64; b++) if (mask & ((ULONG_PTR)1 << b)) {
                if (cnt < MAXW) out[cnt++] = ((GjCpuMask)1 << b);
                break;
            }
        }
        return cnt;
#else
        (void)out; return 0;
#endif
#else
        (void)out; return 0;
#endif
    }
    SpinPool() : busy(false), fastErr(nullptr), fastErrFlag(0), slotGen(0), nw(0), cpuCnt(0) {
        fast.state.store(0, std::memory_order_relaxed); fast.fn = nullptr; fast.ctx = nullptr;
        for (int i = 0; i < MAXW; i++) done[i].v.store(0);
        if (MYRIAD_DISABLE_PAR) return;
        int target = gjThreadTarget();
        nw = (target <= 1) ? 0 : target - 1;
        if (nw > MAXW) nw = MAXW;
        cpuCnt = pickCpus(cpuPick);
        for (int i = 0; i < nw; i++) {
            GjCpuMask cpu = (i < cpuCnt) ? cpuPick[i] : (GjCpuMask)-1;
            std::thread([this, cpu, i] { worker(cpu, i); }).detach();
        }
    }
    void fastRecordError(std::exception_ptr e) {
        std::lock_guard<std::mutex> lk(fastErrMu);
        if (!fastErr) fastErr = e;
        fastErrFlag.store(1, std::memory_order_release);
    }
    std::exception_ptr fastTakeError() {
        std::lock_guard<std::mutex> lk(fastErrMu);
        std::exception_ptr e = fastErr;
        fastErr = nullptr;
        fastErrFlag.store(0, std::memory_order_relaxed);
        return e;
    }
    template<class T>
    static void waitValue(std::atomic<T> &v, T target) {
        int spins = 0;
        while (v.load(std::memory_order_acquire) != target) {
            if (spins < (1 << 20)) { ++spins; gjCpuPause(); }
            else { std::this_thread::yield(); spins = (1 << 19); }
        }
    }
    static void waitAtLeast(std::atomic<int> &v, int target) {
        int spins = 0;
        while (v.load(std::memory_order_acquire) < target) {
            if (spins < (1 << 20)) { ++spins; gjCpuPause(); }
            else { std::this_thread::yield(); spins = (1 << 19); }
        }
    }
    void worker(GjCpuMask cpu, int id) {
#if defined(_WIN32)
        if (cpu != (GjCpuMask)-1) gjPinCurrentThread(cpu);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#else
        (void)cpu;
#endif
        unsigned seen = 0;
        for (;;) {
            uint64_t st = fast.state.load(std::memory_order_acquire);
            unsigned g = (unsigned)(st >> 1);
            if (g == seen) {
                int pc = 0;
                do {
                    st = fast.state.load(std::memory_order_acquire);
                    g = (unsigned)(st >> 1);
                    if ((++pc & 31) == 0) gjCpuPause();
                } while (g == seen);
            }
            seen = g;
            if ((st & 1ULL) != 0) {
                if (id < 2) {
                    try { fast.fn(id, fast.ctx); }
                    catch (...) { fastRecordError(std::current_exception()); }
                    done[id].v.store(seen, std::memory_order_release);
                }
                continue;
            }
            ParJob *j = &slots[seen & 31];
            for (;;) {
                if (j->errFlag.load(std::memory_order_acquire)) break;
                int idx = j->next.fetch_add(1, std::memory_order_relaxed);
                if (idx >= j->total) break;
                try { j->fn(idx, j->ctx); }
                catch (...) { j->recordError(std::current_exception()); }
                j->finished.fetch_add(1, std::memory_order_release);
            }
            j->workersExited.fetch_add(1, std::memory_order_release);
        }
    }
    void run(int total, void (*fn)(int, void *), void *ctx) {
        if (nw == 0 || total <= 1) {
            for (int i = 0; i < total; i++) fn(i, ctx);
            return;
        }
        if (busy.exchange(true, std::memory_order_acquire)) {
            for (int i = 0; i < total; i++) fn(i, ctx);
            return;
        }
        struct BusyGuard {
            std::atomic<bool> &b;
            ~BusyGuard() { b.store(false, std::memory_order_release); }
        } busyGuard{busy};
        int ng = slotGen + 1;
        slotGen = ng;
        if (total == 3 && nw >= 2) {
            fastErrFlag.store(0, std::memory_order_relaxed);
            fast.fn = fn; fast.ctx = ctx;
            fast.state.store((uint64_t((unsigned)ng) << 1) | 1ULL,
                             std::memory_order_release);
            try { fn(2, ctx); }
            catch (...) { fastRecordError(std::current_exception()); }
            waitValue(done[0].v, (unsigned)ng);
            waitValue(done[1].v, (unsigned)ng);
            if (fastErrFlag.load(std::memory_order_acquire)) {
                std::exception_ptr e = fastTakeError();
                if (e) std::rethrow_exception(e);
            }
        } else {
            ParJob &j = slots[ng & 31];
            j.reset();
            j.fn = fn; j.ctx = ctx; j.total = total;
            fast.state.store((uint64_t((unsigned)ng) << 1),
                             std::memory_order_release);
            for (;;) {
                if (j.errFlag.load(std::memory_order_acquire)) break;
                int idx = j.next.fetch_add(1, std::memory_order_relaxed);
                if (idx >= total) break;
                try { fn(idx, ctx); }
                catch (...) { j.recordError(std::current_exception()); }
                j.finished.fetch_add(1, std::memory_order_release);
            }
            waitAtLeast(j.workersExited, nw);
            std::exception_ptr e;
            {
                std::lock_guard<std::mutex> lk(j.errMu);
                e = j.err;
            }
            if (e) std::rethrow_exception(e);
        }
    }
};
inline SpinPool &spinPool() { static SpinPool *p = new SpinPool(); return *p; }
struct Kara3ParCtx {
    const u64 *a[3], *b[3];
    size_t n[3];
    u64 *r[3], *sc[3];
};
inline void kara3ParTask(int i, void *vp) {
    Kara3ParCtx *c = (Kara3ParCtx *)vp;
    karaEqA(c->a[i], c->b[i], c->n[i], c->r[i], c->sc[i]);
}
inline void karaEqParImpl(const u64 *a, const u64 *b, size_t n, u64 *r, u64 *sc) {
    size_t h = n >> 1, t = n - h;
    size_t m = t + 1;
    u64 *p1 = sc;
    u64 *sa = p1 + 2 * m + 2;
    u64 *sb = sa + m;
    u64 *base = sb + m;
    sumHalvesP(a, h, t, sa);
    sumHalvesP(b, h, t, sb);
    size_t childNeed = mulKaraNeed(m, m) + 16;
    Kara3ParCtx c;
    c.a[0] = a; c.b[0] = b; c.n[0] = h; c.r[0] = r; c.sc[0] = base;
    c.a[1] = a + h; c.b[1] = b + h; c.n[1] = t; c.r[1] = r + 2 * h; c.sc[1] = base + childNeed;
    c.a[2] = sa; c.b[2] = sb; c.n[2] = m; c.r[2] = p1; c.sc[2] = base + 2 * childNeed;
    spinPool().run(3, kara3ParTask, &c);
    subFrom(p1, 2 * m + 2, r, 2 * h);
    subFrom(p1, 2 * m + 2, r + 2 * h, 2 * t);
    addInto(r + h, 2 * n - h, p1, 2 * m);
}
struct Toom3ParCtx {
    const u64 *ea[5], *eb[5];
    u64 *P[5], *cs[5];
    size_t EL;
};
inline void toom3MulTask(int i, void *vp) {
    Toom3ParCtx *c = (Toom3ParCtx *)vp;
    mulKaraA(c->ea[i], c->EL, c->eb[i], c->EL, c->P[i], c->cs[i]);
}
inline void toom3SqrTask(int i, void *vp) {
    Toom3ParCtx *c = (Toom3ParCtx *)vp;
    sqrKaraA(c->ea[i], c->EL, c->P[i], c->cs[i]);
}
inline void toom3MulA(const u64 *a, size_t n, const u64 *b, u64 *r, u64 *sc) {
    if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax()) {
        size_t t = (n + 2) / 3;
        size_t EL = t + 2;
        size_t W = 2 * EL + 4;
        Toom3ParCtx c;
        for (int i = 0; i < 5; i++) { c.P[i] = sc; sc += W; tvZero(c.P[i], W); }
        u64 *ea0 = sc; sc += 5 * EL;
        u64 *eb0 = sc; sc += 5 * EL;
        u64 *t1 = sc; sc += EL;
        u64 *t2 = sc; sc += EL;
        size_t C = mulKaraNeed(EL, EL) + 16;
        for (int i = 0; i < 5; i++) { c.ea[i] = ea0 + i * EL; c.eb[i] = eb0 + i * EL; c.cs[i] = sc; sc += C; }
        c.EL = EL;
        static const int pts[5] = {0, 1, -1, 2, 4};
        bool pm1neg = false;
        for (int i = 0; i < 5; i++) {
            bool na_, nb_;
            tvEval(a, n, t, pts[i], (u64*)c.ea[i], EL, t1, t2, na_);
            tvEval(b, n, t, pts[i], (u64*)c.eb[i], EL, t1, t2, nb_);
            if (pts[i] == -1) pm1neg = (na_ != nb_);
        }
        u64 *save = sc;
        spinPool().run(5, toom3MulTask, &c);
        toomInterp(c.P, pm1neg, W, t, 2 * n, r, save);
        return;
    }
        // Equal-length n>=threshold, r[0..2n)
    size_t t = (n + 2) / 3;
    size_t EL = t + 2;
    size_t W = 2 * EL + 4;
    u64 *P[5];
    for (int i = 0; i < 5; i++) { P[i] = sc; sc += W; }
    u64 *ea = sc; sc += EL;
    u64 *eb = sc; sc += EL;
    u64 *t1 = sc; sc += EL;
    u64 *t2 = sc; sc += EL;
    u64 *childSc = sc;
    static const int pts[5] = {0, 1, -1, 2, 4};
    bool pm1neg = false;
    for (int i = 0; i < 5; i++) {
        bool na_, nb_;
        if (pts[i] == 0) {
            mulKaraA(a, t, b, t, P[i], childSc);
            tvZero(P[i] + 2 * t, W - 2 * t);
            continue;
        }
        if (pts[i] == 4) {
            size_t rn = n - 2 * t;
            if (rn) mulKaraA(a + 2 * t, rn, b + 2 * t, rn, P[i], childSc);
            tvZero(P[i] + 2 * rn, W - 2 * rn);
            continue;
        }
        tvEval(a, n, t, pts[i], ea, EL, t1, t2, na_);
        tvEval(b, n, t, pts[i], eb, EL, t1, t2, nb_);
        mulKaraA(ea, EL, eb, EL, P[i], childSc);
        tvZero(P[i] + 2 * EL, W - 2 * EL);
        if (pts[i] == -1) pm1neg = (na_ != nb_);
    }
    u64 *save = sc;
    toomInterp(P, pm1neg, W, t, 2 * n, r, save);
}
inline void toom3SqrA(const u64 *a, size_t n, u64 *r, u64 *sc) {
    if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax()) {
        size_t t = (n + 2) / 3;
        size_t EL = t + 2;
        size_t W = 2 * EL + 4;
        Toom3ParCtx c;
        for (int i = 0; i < 5; i++) { c.P[i] = sc; sc += W; tvZero(c.P[i], W); }
        u64 *ea0 = sc; sc += 5 * EL;
        u64 *t1 = sc; sc += EL;
        u64 *t2 = sc; sc += EL;
        size_t C = sqrKaraNeed(EL) + 16;
        for (int i = 0; i < 5; i++) { c.ea[i] = ea0 + i * EL; c.cs[i] = sc; sc += C; }
        c.EL = EL;
        static const int pts[5] = {0, 1, -1, 2, 4};
        for (int i = 0; i < 5; i++) {
            bool neg_;
            tvEval(a, n, t, pts[i], (u64*)c.ea[i], EL, t1, t2, neg_);
        }
        u64 *save = sc;
        spinPool().run(5, toom3SqrTask, &c);
        toomInterp(c.P, false, W, t, 2 * n, r, save);
        return;
    }
    size_t t = (n + 2) / 3;
    size_t EL = t + 2;
    size_t W = 2 * EL + 4;
    u64 *P[5];
    for (int i = 0; i < 5; i++) { P[i] = sc; sc += W; tvZero(P[i], W); }
    u64 *ea = sc; sc += EL;
    u64 *t1 = sc; sc += EL;
    u64 *t2 = sc; sc += EL;
    u64 *childSc = sc;
    static const int pts[5] = {0, 1, -1, 2, 4};
    for (int i = 0; i < 5; i++) {
        bool neg_;
        tvEval(a, n, t, pts[i], ea, EL, t1, t2, neg_);
        sqrKaraA(ea, EL, P[i], childSc);
    }
    u64 *save = sc;
    toomInterp(P, false, W, t, 2 * n, r, save);
}

// ---- Toom-4 (0, 1, -1, 2, -2, 3, inf) and unequal Toom-3 ----
inline TVal tvMulU(TVal x, u64 m, u64 *out, size_t L) {
    u128 carry = 0;
    for (size_t i = 0; i < L; i++) {
        u128 cur = (u128)x.p[i] * m + carry;
        out[i] = (u64)cur;
        carry = cur >> 64;
    }
    return {out, L, x.neg};
}
inline TVal tvDivU(TVal x, u64 d, u64 *out, size_t L) {
    if ((d & (d - 1)) == 0) {
        unsigned sh = 0; while (((u64)1 << sh) < d) sh++;
        if (sh == 0) { if (out != x.p) std::memcpy(out, x.p, L * sizeof(u64)); return {out, L, x.neg}; }
        u64 carry = 0;
        for (size_t i = L; i-- > 0;) {
            u64 v = x.p[i];
            out[i] = (v >> sh) | (sh < 64 ? (carry << (64 - sh)) : 0);
            carry = v & ((sh < 64 ? ((u64)1 << sh) : 0) - 1);
        }
        return {out, L, x.neg};
    }
    // Fast exact division by a small constant (all callers pass exact quotients).
    // Factor out powers of two, then divide the odd part low -> high using its
    // multiplicative inverse mod 2^64 (no per-limb hardware division).
    unsigned sh = 0;
    u64 od = d;
    while ((od & 1ULL) == 0) { od >>= 1; sh++; }
    if (sh) {
        u64 carry = 0;
        if (sh >= 64) { std::memset(out, 0, L * sizeof(u64)); return {out, L, x.neg}; }
        for (size_t i = L; i-- > 0;) {
            u64 v = x.p[i];
            out[i] = (v >> sh) | (carry << (64 - sh));
            carry = v & ((1ULL << sh) - 1);
        }
    } else if (out != x.p) {
        std::memcpy(out, x.p, L * sizeof(u64));
    }
    if (od != 1) {
        u64 inv = od;
        for (int k = 0; k < 6; k++) inv *= (2ULL - od * inv);
        u64 carry = 0;
        for (size_t i = 0; i < L; i++) {
            u64 t = out[i] - carry;
            u64 q = t * inv;
            out[i] = q;
            carry = (u64)(((u128)q * od + carry) >> 64);
        }
    }
    return {out, L, x.neg};
}
inline TVal tvEval4Raw(const u64 *a, size_t na, size_t t, int point, u64 *out, size_t EL,
                       u64 *tmp1, u64 *tmp2) {
    bool neg = false;
    if (point == 0) { tvLoadPart(a, na, t, 0, out, EL); return {out, EL, false}; }
    if (point == 1) {
        tvLoadPart(a, na, t, 0, out, EL);
        for (int k = 1; k < 4; k++) {
            tvLoadPart(a, na, t, k, tmp1, EL);
            tvAddMag(out, out, tmp1, EL);
        }
        return {out, EL, false};
    }
    if (point == -1) {
        tvLoadPart(a, na, t, 0, out, EL);
        tvLoadPart(a, na, t, 2, tmp1, EL); tvAddMag(out, out, tmp1, EL);
        tvLoadPart(a, na, t, 1, tmp2, EL);
        tvLoadPart(a, na, t, 3, tmp1, EL); tvAddMag(tmp2, tmp2, tmp1, EL);
        int c = tvCmpMag(out, tmp2, EL);
        if (c == 0) { tvZero(out, EL); return {out, EL, false}; }
        if (c > 0) { tvSubMag(tmp1, out, tmp2, EL); std::memcpy(out, tmp1, EL * sizeof(u64)); return {out, EL, false}; }
        tvSubMag(tmp1, tmp2, out, EL); std::memcpy(out, tmp1, EL * sizeof(u64));
        return {out, EL, true};
    }
    if (point == 2) {
        tvLoadPart(a, na, t, 0, out, EL);
        tvLoadPart(a, na, t, 1, tmp1, EL);
        TVal v{tmp1, EL, false}; (void)tvShl(v, 1, tmp1, EL); tvAddMag(out, out, tmp1, EL);
        tvLoadPart(a, na, t, 2, tmp1, EL);
        v = TVal{tmp1, EL, false}; (void)tvShl(v, 2, tmp1, EL); tvAddMag(out, out, tmp1, EL);
        tvLoadPart(a, na, t, 3, tmp1, EL);
        v = TVal{tmp1, EL, false}; (void)tvShl(v, 3, tmp1, EL); tvAddMag(out, out, tmp1, EL);
        return {out, EL, false};
    }
    if (point == -2) {
        tvLoadPart(a, na, t, 0, out, EL);
        tvLoadPart(a, na, t, 2, tmp1, EL);
        TVal v{tmp1, EL, false}; (void)tvShl(v, 2, tmp1, EL); tvAddMag(out, out, tmp1, EL);
        tvLoadPart(a, na, t, 1, tmp2, EL);
        v = TVal{tmp2, EL, false}; (void)tvShl(v, 1, tmp2, EL);
        tvLoadPart(a, na, t, 3, tmp1, EL);
        v = TVal{tmp1, EL, false}; (void)tvShl(v, 3, tmp1, EL);
        tvAddMag(tmp2, tmp2, tmp1, EL);
        int c = tvCmpMag(out, tmp2, EL);
        if (c == 0) { tvZero(out, EL); return {out, EL, false}; }
        if (c > 0) { tvSubMag(tmp1, out, tmp2, EL); std::memcpy(out, tmp1, EL * sizeof(u64)); return {out, EL, false}; }
        tvSubMag(tmp1, tmp2, out, EL); std::memcpy(out, tmp1, EL * sizeof(u64));
        return {out, EL, true};
    }
    // point == 3: a0 + 3*a1 + 9*a2 + 27*a3
    tvLoadPart(a, na, t, 0, out, EL);
    tvLoadPart(a, na, t, 1, tmp1, EL);
    (void)tvMulU(TVal{tmp1, EL, false}, 3, tmp1, EL); tvAddMag(out, out, tmp1, EL);
    tvLoadPart(a, na, t, 2, tmp1, EL);
    (void)tvMulU(TVal{tmp1, EL, false}, 9, tmp1, EL); tvAddMag(out, out, tmp1, EL);
    tvLoadPart(a, na, t, 3, tmp1, EL);
    (void)tvMulU(TVal{tmp1, EL, false}, 27, tmp1, EL); tvAddMag(out, out, tmp1, EL);
    return {out, EL, false};
}
inline void tvEval4(const u64 *a, size_t na, size_t t, int point, u64 *out, size_t EL,
                    u64 *tmp1, u64 *tmp2, bool &neg) {
    TVal r = tvEval4Raw(a, na, t, point, out, EL, tmp1, tmp2);
    neg = r.neg;
}
// Fused Toom-4 evaluation over all seven points. out[7] slots of EL limbs:
// out[0]=a0, out[6]=a3; slots 1..5 hold a(1),a(-1),a(2),a(-2),a(3); outNeg[1..5] set.
// Parts are read straight from a (no per-point memset/memcpy); signed points keep
// magnitude in t1/t2 then normalize sign.
inline void tvEval4All(const u64 *a, size_t na, size_t t, u64 *out, size_t EL,
                       u64 *t1, u64 *t2, bool outNeg[7]) {
    size_t len[4];
    for (int k = 0; k < 4; k++) {
        size_t st = (size_t)k * t;
        len[k] = (st < na ? na - st : 0); if (len[k] > t) len[k] = t;
    }
    auto pl = [&](int k, size_t i) -> u64 { return i < len[k] ? a[(size_t)k * t + i] : (u64)0; };
    outNeg[0] = false; outNeg[6] = false;
    tvLoadPart(a, na, t, 0, out, EL);
    tvLoadPart(a, na, t, 3, out + 6 * EL, EL);
    // a(1) = a0+a1+a2+a3
    { u64 *o = out + 1 * EL; u128 carry = 0;
      for (size_t i = 0; i < EL; i++) {
          u128 v = carry + (u128)pl(0,i) + pl(1,i) + pl(2,i) + pl(3,i);
          o[i] = (u64)v; carry = v >> 64;
      }
      outNeg[1] = false; }
    // a(-1) = (a0+a2) - (a1+a3)
    { u64 *E = t1, *O = t2;
      u128 c = 0;
      for (size_t i = 0; i < EL; i++) { u128 v = c + pl(0,i) + pl(2,i); E[i] = (u64)v; c = v >> 64; }
      c = 0;
      for (size_t i = 0; i < EL; i++) { u128 v = c + pl(1,i) + pl(3,i); O[i] = (u64)v; c = v >> 64; }
      u64 *o = out + 2 * EL; int cmp = tvCmpMag(E, O, EL);
      if (cmp == 0) { tvZero(o, EL); outNeg[2] = false; }
      else if (cmp > 0) { tvSubMag(o, E, O, EL); outNeg[2] = false; }
      else { tvSubMag(o, O, E, EL); outNeg[2] = true; } }
    // a(2) = a0+2a1+4a2+8a3
    { u64 *o = out + 3 * EL; u128 carry = 0;
      for (size_t i = 0; i < EL; i++) {
          u128 v = carry + (u128)pl(0,i) + 2*(u128)pl(1,i) + 4*(u128)pl(2,i) + 8*(u128)pl(3,i);
          o[i] = (u64)v; carry = v >> 64;
      }
      outNeg[3] = false; }
    // a(-2) = (a0+4a2) - (2a1+8a3)
    { u64 *E = t1, *O = t2;
      u128 c = 0;
      for (size_t i = 0; i < EL; i++) { u128 v = c + pl(0,i) + 4*(u128)pl(2,i); E[i] = (u64)v; c = v >> 64; }
      c = 0;
      for (size_t i = 0; i < EL; i++) { u128 v = c + 2*(u128)pl(1,i) + 8*(u128)pl(3,i); O[i] = (u64)v; c = v >> 64; }
      u64 *o = out + 4 * EL; int cmp = tvCmpMag(E, O, EL);
      if (cmp == 0) { tvZero(o, EL); outNeg[4] = false; }
      else if (cmp > 0) { tvSubMag(o, E, O, EL); outNeg[4] = false; }
      else { tvSubMag(o, O, E, EL); outNeg[4] = true; } }
    // a(3) = a0+3a1+9a2+27a3
    { u64 *o = out + 5 * EL; u128 carry = 0;
      for (size_t i = 0; i < EL; i++) {
          u128 v = carry + (u128)pl(0,i) + 3*(u128)pl(1,i) + 9*(u128)pl(2,i) + 27*(u128)pl(3,i);
          o[i] = (u64)v; carry = v >> 64;
      }
      outNeg[5] = false; }
}
inline void toom4Interp(u64 **P, const bool *Pneg, size_t W, size_t t, size_t rlen, u64 *r, u64 *sc) {
    u64 *e1 = sc; u64 *em1 = sc + W; u64 *S1 = sc + 2 * W; u64 *D1 = sc + 3 * W;
    u64 *e2 = sc + 4 * W; u64 *em2 = sc + 5 * W; u64 *Q2 = sc + 6 * W; u64 *D2 = sc + 7 * W;
    u64 *c4 = sc + 8 * W; u64 *c2 = sc + 9 * W; u64 *T = sc + 10 * W; u64 *e3 = sc + 11 * W;
    u64 *c5 = sc + 12 * W; u64 *c3 = sc + 13 * W; u64 *c1 = sc + 14 * W;
    u64 *ta = sc + 15 * W; u64 *tb = sc + 16 * W; u64 *tc = sc + 17 * W;
    TVal p0{P[0], W, false}, p1{P[1], W, Pneg[1]}, pm1{P[2], W, Pneg[2]}, p2{P[3], W, Pneg[3]};
    TVal pm2{P[4], W, Pneg[4]}, p3{P[5], W, Pneg[5]}, p6{P[6], W, false};
    TVal e1v = tvSub(p1, p0, ta, W); e1v = tvSub(e1v, p6, e1, W);
    TVal em1v = tvSub(pm1, p0, ta, W); em1v = tvSub(em1v, p6, em1, W);
    TVal S1v = tvDivU(tvAdd(e1v, em1v, ta, W), 2, S1, W);
    TVal D1v = tvDivU(tvSub(e1v, em1v, ta, W), 2, D1, W);
    TVal c6x64 = tvMulU(p6, 64, tb, W);
    TVal e2v = tvSub(p2, p0, ta, W); e2v = tvSub(e2v, c6x64, e2, W);
    TVal em2v = tvSub(pm2, p0, ta, W); em2v = tvSub(em2v, c6x64, em2, W);
    TVal Q2v = tvDivU(tvAdd(e2v, em2v, ta, W), 8, Q2, W);
    TVal D2v = tvDivU(tvSub(e2v, em2v, ta, W), 4, D2, W);
    TVal c4v = tvDivU(tvSub(Q2v, S1v, ta, W), 3, c4, W);
    TVal c2v = tvSub(S1v, c4v, c2, W);
    TVal Tv = tvDivU(tvSub(D2v, D1v, ta, W), 3, T, W);
    TVal c6x729 = tvMulU(p6, 729, tc, W);
    TVal e3v = tvSub(p3, p0, ta, W); e3v = tvSub(e3v, c6x729, e3, W);
    TVal acc = e3v;
    TVal u3 = tvMulU(D1v, 3, tb, W); acc = tvSub(acc, u3, ta, W);
    TVal u9 = tvMulU(c2v, 9, tb, W); acc = tvSub(acc, u9, ta, W);
    TVal u24 = tvMulU(Tv, 24, tb, W); acc = tvSub(acc, u24, ta, W);
    TVal u81 = tvMulU(c4v, 81, tb, W); acc = tvSub(acc, u81, ta, W);
    TVal c5v = tvDivU(acc, 120, c5, W);
    TVal c3v = tvSub(Tv, tvMulU(c5v, 5, tb, W), c3, W);
    TVal c1v = tvSub(D1v, tvAdd(c3v, c5v, tb, W), c1, W);
    u64 *coef[7] = {P[0], c1, c2, c3, c4, c5, P[6]};
    tvZero(r, rlen);
    for (int k = 0; k < 7; k++) {
        size_t off = (size_t)k * t;
        if (off >= rlen) continue;
        size_t cnt = W; if (off + cnt > rlen) cnt = rlen - off;
        addInto(r + off, rlen - off, coef[k], cnt);
    }
}
inline size_t toom4Need(size_t n, bool square, bool par) {
    size_t t = (n + 3) / 4;
    size_t EL = t + 4;
    size_t W = 2 * EL + 4;
    size_t child = (square ? sqrKaraNeed(EL) : mulKaraNeed(EL, EL)) + 16;
    size_t evalB = square ? (9 * EL) : (16 * EL);
    size_t childTotal = par ? (7 * child) : child;
    return 7 * W + evalB + 19 * W + childTotal + 64;
}
struct Toom4ParCtx {
    const u64 *ea[7], *eb[7];
    u64 *P[7], *cs[7];
    size_t EL;
    bool square;
};
inline void toom4MulTask(int i, void *vp) {
    Toom4ParCtx *c = (Toom4ParCtx *)vp;
    mulKaraA(c->ea[i], c->EL, c->eb[i], c->EL, c->P[i], c->cs[i]);
}
inline void toom4SqrTask(int i, void *vp) {
    Toom4ParCtx *c = (Toom4ParCtx *)vp;
    sqrKaraA(c->ea[i], c->EL, c->P[i], c->cs[i]);
}
inline void toom4MulA(const u64 *a, size_t n, const u64 *b, u64 *r, u64 *sc) {
    size_t t = (n + 3) / 4;
    size_t EL = t + 4;
    size_t W = 2 * EL + 4;
    u64 *P[7];
    for (int i = 0; i < 7; i++) { P[i] = sc; sc += W; }
    u64 *eabuf = sc; sc += 7 * EL;
    u64 *ebbuf = sc; sc += 7 * EL;
    u64 *t1 = sc; sc += EL;
    u64 *t2 = sc; sc += EL;
    u64 *save = sc;
    bool par = !MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax();
    size_t C = mulKaraNeed(EL, EL) + 16;
    bool negA[7], negB[7], Pneg[7];
    tvEval4All(a, n, t, eabuf, EL, t1, t2, negA);
    tvEval4All(b, n, t, ebbuf, EL, t1, t2, negB);
    for (int i = 0; i < 7; i++) Pneg[i] = negA[i] ^ negB[i];
    if (par) {
        Toom4ParCtx c;
        for (int i = 0; i < 7; i++) {
            c.ea[i] = eabuf + i * EL; c.eb[i] = ebbuf + i * EL;
            c.P[i] = P[i]; c.cs[i] = save + i * C;
        }
        c.EL = EL; c.square = false;
        spinPool().run(7, toom4MulTask, &c);
        for (int i = 0; i < 7; i++) tvZero(P[i] + 2 * EL, W - 2 * EL);
    } else {
        for (int i = 0; i < 7; i++) {
            mulKaraA(eabuf + i * EL, EL, ebbuf + i * EL, EL, P[i], save);
            tvZero(P[i] + 2 * EL, W - 2 * EL);
        }
    }
    toom4Interp(P, Pneg, W, t, 2 * n, r, save);
}
inline void toom4SqrA(const u64 *a, size_t n, u64 *r, u64 *sc) {
    size_t t = (n + 3) / 4;
    size_t EL = t + 4;
    size_t W = 2 * EL + 4;
    u64 *P[7];
    for (int i = 0; i < 7; i++) { P[i] = sc; sc += W; }
    u64 *eabuf = sc; sc += 7 * EL;
    u64 *t1 = sc; sc += EL;
    u64 *t2 = sc; sc += EL;
    u64 *save = sc;
    bool par = !MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax();
    size_t C = sqrKaraNeed(EL) + 16;
    bool Pneg[7];
    tvEval4All(a, n, t, eabuf, EL, t1, t2, Pneg);
    if (par) {
        Toom4ParCtx c;
        for (int i = 0; i < 7; i++) { c.ea[i] = eabuf + i * EL; c.P[i] = P[i]; c.cs[i] = save + i * C; }
        c.EL = EL; c.square = true;
        spinPool().run(7, toom4SqrTask, &c);
        for (int i = 0; i < 7; i++) tvZero(P[i] + 2 * EL, W - 2 * EL);
    } else {
        for (int i = 0; i < 7; i++) {
            sqrKaraA(eabuf + i * EL, EL, P[i], save);
            tvZero(P[i] + 2 * EL, W - 2 * EL);
        }
    }
    toom4Interp(P, Pneg, W, t, 2 * n, r, save);
}

inline bool toom3UnequalEligible(size_t na, size_t nb) {
    if (na >= nb) return false;
    if (na < ::myriad::tuning::toomMulThresh()) return false;
    if (nb <= na + (na >> 2)) return false;
    if (nb > 2 * na) return false;
    return true;
}
inline size_t toom3UnequalNeed(size_t na, size_t nb) {
    size_t t = (nb + 2) / 3;
    size_t EL = t + 2;
    size_t W = 2 * EL + 4;
    size_t child = mulKaraNeed(EL, EL) + 16;
    bool par = !MYRIAD_DISABLE_PAR && nb >= ::myriad::tuning::parMin();
    return 13 * W + 12 * EL + (par ? 5 * child : child) + 64;
}
struct Toom3UneqCtx {
    const u64 *ea[5], *eb[5];
    u64 *P[5], *cs[5];
    size_t EL;
};
inline void toom3UneqTask(int i, void *vp) {
    Toom3UneqCtx *c = (Toom3UneqCtx *)vp;
    mulKaraA(c->ea[i], c->EL, c->eb[i], c->EL, c->P[i], c->cs[i]);
}
inline void toom3MulUnequalA(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, u64 *sc) {
    size_t t = (nb + 2) / 3;
    size_t EL = t + 2;
    size_t W = 2 * EL + 4;
    u64 *P[5];
    for (int i = 0; i < 5; i++) { P[i] = sc; sc += W; tvZero(P[i], W); }
    u64 *eabuf = sc; sc += 5 * EL;
    u64 *ebbuf = sc; sc += 5 * EL;
    u64 *t1 = sc; sc += EL;
    u64 *t2 = sc; sc += EL;
    u64 *save = sc;
    bool par = !MYRIAD_DISABLE_PAR && nb >= ::myriad::tuning::parMin();
    size_t C = mulKaraNeed(EL, EL) + 16;
    static const int pts[5] = {0, 1, -1, 2, 4};
    bool pm1neg = false;
    for (int i = 0; i < 5; i++) {
        bool na_, nb_;
        tvEval(a, na, t, pts[i], eabuf + i * EL, EL, t1, t2, na_);
        tvEval(b, nb, t, pts[i], ebbuf + i * EL, EL, t1, t2, nb_);
        if (pts[i] == -1) pm1neg = na_ ^ nb_;
    }
    if (par) {
        Toom3UneqCtx c;
        for (int i = 0; i < 5; i++) {
            c.ea[i] = eabuf + i * EL; c.eb[i] = ebbuf + i * EL;
            c.P[i] = P[i]; c.cs[i] = save + i * C;
        }
        c.EL = EL;
        spinPool().run(5, toom3UneqTask, &c);
    } else {
        for (int i = 0; i < 5; i++) mulKaraA(eabuf + i * EL, EL, ebbuf + i * EL, EL, P[i], save);
    }
    toomInterp(P, pm1neg, W, t, na + nb, r, save);
}
static inline bool toom3EqWins(size_t n);
inline void mulKaraA(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, u64 *sc) {
    if (na > nb) { std::swap(a, b); std::swap(na, nb); }
    if (na <= ::myriad::tuning::karaThresh()) { mulRaw(a, na, b, nb, r); return; }
    if (na >= ::myriad::tuning::nttThresh() && tryNttNode(a, na, b, nb, r, false)) return;
    if (na == nb && na >= ::myriad::tuning::toom4Thresh()) { toom4MulA(a, na, b, r, sc); return; }
    if (na == nb && toom3EqWins(na)) { toom3MulA(a, na, b, r, sc); return; }
    if (na == nb) { karaEqA(a, b, na, r, sc); return; }
    if (toom3UnequalEligible(na, nb)) { toom3MulUnequalA(a, na, b, nb, r, sc); return; }
    std::memset(r, 0, (na + nb) * sizeof(u64));
    u64 *tmp = sc;
    u64 *sub = tmp + na + nb + 2;
    size_t off = 0;
    while (off < nb) {
        size_t c = (nb - off < na) ? (nb - off) : na;
        std::memset(tmp, 0, (na + nb + 2) * sizeof(u64));
        mulKaraA(a, na, b + off, c, tmp, sub);
        addInto(r + off, na + nb - off, tmp, na + c);
        off += c;
    }
}

struct Sqr3ParCtx {
    const u64 *a[3];
    size_t n[3];
    u64 *r[3], *sc[3];
};
inline void sqr3ParTask(int i, void *vp) {
    Sqr3ParCtx *c = (Sqr3ParCtx *)vp;
    sqrKaraA(c->a[i], c->n[i], c->r[i], c->sc[i]);
}
inline void sqrKaraParImpl(const u64 *a, size_t n, u64 *r, u64 *sc) {
    size_t h = n >> 1, t = n - h;
    size_t m = t + 1;
    u64 *p1 = sc;
    u64 *sa = p1 + 2 * m + 2;
    u64 *base = sa + m;
    sumHalvesP(a, h, t, sa);
    size_t childNeed = sqrKaraNeed(m) + 16;
    Sqr3ParCtx c;
    c.a[0] = a;     c.n[0] = h; c.r[0] = r;       c.sc[0] = base;
    c.a[1] = a + h; c.n[1] = t; c.r[1] = r + 2*h; c.sc[1] = base + childNeed;
    c.a[2] = sa;    c.n[2] = m; c.r[2] = p1;      c.sc[2] = base + 2 * childNeed;
    spinPool().run(3, sqr3ParTask, &c);
    subFrom(p1, 2 * m + 2, r, 2 * h);
    subFrom(p1, 2 * m + 2, r + 2 * h, 2 * t);
    addInto(r + h, 2 * n - h, p1, 2 * m);
}
inline void sqrKaraA(const u64 *a, size_t n, u64 *r, u64 *sc) {
    if (n <= ::myriad::tuning::sqrKaraThresh()) { sqrRaw(a, n, r); return; }
    if (n >= ::myriad::tuning::nttThresh() && tryNttNode(a, n, a, n, r, true)) return;
    if (n >= ::myriad::tuning::toom4Thresh()) { toom4SqrA(a, n, r, sc); return; }
    if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::kparMin() && n <= ::myriad::tuning::kparMax()) { sqrKaraParImpl(a, n, r, sc); return; }
    if (n >= ::myriad::tuning::toomThresh()) { toom3SqrA(a, n, r, sc); return; }
    size_t h = n >> 1, t = n - h;
    size_t m = t + 1;
    u64 *p1 = sc;
    u64 *sa = p1 + 2 * m + 2;
    u64 *sub = sa + m;
    sqrKaraA(a, h, r, sub);
    sqrKaraA(a + h, t, r + 2 * h, sub);
    sumHalvesP(a, h, t, sa);
    sqrKaraA(sa, m, p1, sub);
    subFrom(p1, 2 * m + 2, r, 2 * h);
    subFrom(p1, 2 * m + 2, r + 2 * h, 2 * t);
    addInto(r + h, 2 * n - h, p1, 2 * m);
}

// One recursive buffer per thread (read-only shared; caller does not allocate)
inline GjVec &karaScratch() {
    static GjTlsSlot<GjVec> slot;
    return slot.get();
}

// a: na, b: nb -> r: na+nb (Karatsuba wrapper: recursion buffer reuses current thread's buffer)
// Size-calibrated Toom-3 selection: measured on i5-12600KF, a 300..380 limb
// equal product wins ~15% from Toom-3 (its ~1/3 children land on the fast
// <=32-limb Karatsuba leaves); 430..530 loses because those children then
// land on slower ~40-limb leaves.  Larger sizes use the normal threshold.
static inline bool toom3EqWins(size_t n) {
    if (n >= ::myriad::tuning::toomMulThresh()) return true;
    if (n >= 150 && n <= 190) return true;
    if (n >= 300 && n <= 380) return true;
    if (n >= 450 && n < ::myriad::tuning::toomMulThresh()) return true;
    return false;
}

inline size_t mulKaraNeed(size_t na, size_t nb) {
    if (na > nb) std::swap(na, nb);
    if (na <= ::myriad::tuning::karaThresh()) return 0;
    if (na == nb) {
        if (na >= ::myriad::tuning::toom4Thresh()) {
            bool par = !MYRIAD_DISABLE_PAR && na >= ::myriad::tuning::parMin() && na <= ::myriad::tuning::parMax();
            return toom4Need(na, false, par);
        }
        if (toom3EqWins(na)) {
            size_t t = (na + 2) / 3, EL = t + 2, W = 2 * EL + 4;
            if (!MYRIAD_DISABLE_PAR && na >= ::myriad::tuning::parMin() && na <= ::myriad::tuning::parMax()) {
                size_t C = mulKaraNeed(EL, EL) + 16;
                return 13 * W + 12 * EL + 5 * C + 64;
            }
            return 13 * W + 4 * EL + mulKaraNeed(EL, EL) + 64;
        }
        size_t h = na >> 1, t = na - h, m = t + 1;
        if (!MYRIAD_DISABLE_PAR && na >= ::myriad::tuning::kparMin() && na <= ::myriad::tuning::kparMax()) {
            size_t m2 = na - h + 1;
            return (2 * m2 + 2) + 2 * m2 + 3 * (mulKaraNeed(m2, m2) + 16) + 64;
        }
        size_t cm = 0;
        if (h > ::myriad::tuning::karaThresh()) { size_t c0 = mulKaraNeed(h, h); if (c0 > cm) cm = c0; }
        if (t > ::myriad::tuning::karaThresh()) { size_t c1 = mulKaraNeed(t, t); if (c1 > cm) cm = c1; }
        if (m > ::myriad::tuning::karaThresh()) { size_t c2 = mulKaraNeed(m, m); if (c2 > cm) cm = c2; }
        return (2 * m + 2) + 2 * m + cm + 64;
    }
    if (toom3UnequalEligible(na, nb)) return toom3UnequalNeed(na, nb);
    size_t need = (na + nb + 2) + mulKaraNeed(na, na);
    size_t rem = nb % na;
    if (rem) {
        size_t rn = (na + nb + 2) + mulKaraNeed(rem, na);
        if (rn > need) need = rn;
    }
    return need;
}
inline size_t sqrKaraNeed(size_t n) {
    if (n <= ::myriad::tuning::sqrKaraThresh()) return 0;
    if (n >= ::myriad::tuning::toom4Thresh()) {
        bool par = !MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax();
        return toom4Need(n, true, par);
    }
    if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::kparMin() && n <= ::myriad::tuning::kparMax()) {
        size_t h = n >> 1, t = n - h, m = t + 1;
        return (2 * m + 2) + m + 3 * (sqrKaraNeed(m) + 16) + 64;
    }
    if (n >= ::myriad::tuning::toomThresh()) {
        size_t t = (n + 2) / 3, EL = t + 2, W = 2 * EL + 4;
        if (!MYRIAD_DISABLE_PAR && n >= ::myriad::tuning::parMin() && n <= ::myriad::tuning::parMax()) {
            size_t C = sqrKaraNeed(EL) + 16;
            return 13 * W + 7 * EL + 5 * C + 64;
        }
        return 13 * W + 3 * EL + sqrKaraNeed(EL) + 64;
    }
    size_t h = n >> 1, t = n - h, m = t + 1;
    size_t cm = 0;
    size_t c0 = sqrKaraNeed(h); if (c0 > cm) cm = c0;
    size_t c1 = sqrKaraNeed(t); if (c1 > cm) cm = c1;
    size_t c2 = sqrKaraNeed(m); if (c2 > cm) cm = c2;
    return (2 * m + 2) + m + cm + 64;
}
inline void mulKara(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r);
struct MulChunksParCtx {
    const u64 *a; size_t na;
    const u64 *b; size_t nb;
    u64 *base; u64 *scratchBase;
    size_t off[64], c[64], outOff[64], scOff[64];
};
inline void mulChunksParTask(int i, void *vp) {
    MulChunksParCtx *c = (MulChunksParCtx *)vp;
    mulKara(c->a, c->na, c->b + c->off[i], c->c[i],
            c->base + c->outOff[i]);
}
inline void mulKaraChunksPar(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r) {
        // na < nb, 2..4 small chunks of na; each chunk uses independent recursion buffer, merged non-recursively after
    size_t k = (nb + na - 1) / na;
    MulChunksParCtx ctx;
    ctx.a = a; ctx.na = na; ctx.b = b; ctx.nb = nb;
    size_t outTotal = 0, scTotal = 0;
    for (size_t i = 0; i < k; i++) {
        size_t off = i * na;
        size_t c = (nb - off < na) ? (nb - off) : na;
        ctx.off[i] = off; ctx.c[i] = c;
        ctx.outOff[i] = outTotal; outTotal += 2 * na;
        ctx.scOff[i] = scTotal; scTotal += mulKaraNeed(na, c) + 16;
    }
    (void)scTotal;
        // After split, each chunk eventually calls mulKara using current thread's TLS recursion buffer.
        // And each thread calling karaScratch() returns this top-level ctx.base.
    GjVec outv(outTotal, 0);
    ctx.base = outv.data();
    ctx.scratchBase = nullptr;
    spinPool().run((int)k, mulChunksParTask, &ctx);
    std::memset(r, 0, (na + nb) * sizeof(u64));
    for (size_t i = 0; i < k; i++) {
        addInto(r + ctx.off[i], na + nb - ctx.off[i], ctx.base + ctx.outOff[i], na + ctx.c[i]);
    }
}
inline void mulKara(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r) {
    if (na > nb) { std::swap(a, b); std::swap(na, nb); }
    if (na <= ::myriad::tuning::karaThresh()) { mulRaw(a, na, b, nb, r); return; }
        // After split, small kernel 130x131: each chunk uses the smaller equal-length Karatsuba path directly.
        // Chunk lengths differ; merge recursion results with memset/addInto respectively.
    if (nb > na && nb <= na + (na >> 2)) {
        size_t eqNeed = mulKaraNeed(nb, nb);
        size_t total = nb + 2 * nb + eqNeed + 8;
        GjVec &sc = karaScratch();
        if (sc.size() < total) sc.resize(total, 0);
        u64 *ap = sc.data();
        std::memcpy(ap, a, na * sizeof(u64));
        std::memset(ap + na, 0, (nb - na) * sizeof(u64));
        u64 *pr = ap + nb;
        u64 *sub = pr + 2 * nb;
        mulKaraA(ap, nb, b, nb, pr, sub);
        std::memcpy(r, pr, (na + nb) * sizeof(u64));
        return;
    }
    if (toom3UnequalEligible(na, nb)) {
        size_t need = toom3UnequalNeed(na, nb);
        GjVec &sc = karaScratch();
        if (sc.size() < need) sc.resize(need, 0);
        toom3MulUnequalA(a, na, b, nb, r, sc.data());
        return;
    }
    if (!MYRIAD_DISABLE_PAR && na >= 256 && nb > na + (na >> 2)) {
        size_t k = (nb + na - 1) / na;
        if (k >= 2 && k <= 32) { mulKaraChunksPar(a, na, b, nb, r); return; }
    }
    size_t need = mulKaraNeed(na, nb);
    GjVec &sc = karaScratch();
    if (sc.size() < need) sc.resize(need, 0);
    mulKaraA(a, na, b, nb, r, sc.data());
}

// Squaring, Karatsuba version (arena, recursive buffer reuse)
inline void sqrKara(const u64 *a, size_t n, u64 *r) {
    if (n <= ::myriad::tuning::sqrKaraThresh()) { sqrRaw(a, n, r); return; }
    size_t need = sqrKaraNeed(n);
    GjVec &sc = karaScratch();
    if (sc.size() < need) sc.resize(need, 0);
    sqrKaraA(a, n, r, sc.data());
}

} // namespace gjmul

namespace gjntt {

// Primes chosen so (P-1) is divisible by 3*2^21:
//   P1 = 61 * 3 * 2^21 + 1, P2 = 73 * 3 * 2^21 + 1, P3 = 101 * 3 * 2^21 + 1.
// The factor 3 enables the mixed-radix 3*2^k transform used when padding to
// the next power of two would waste more than 25% of the work.
static const u32 NC_P1 = 383778817u, NC_P2 = 459276289u, NC_P3 = 635437057u;
static const u32 NC_G1 = 5u, NC_G2 = 11u, NC_G3 = 11u;
static const u64 NC_INV12 = 421003271ULL;           // P1^-1 mod P2
static const u64 NC_INV123 = 276301658ULL;          // (P1*P2)^-1 mod P3
static const u64 NC_P12 = 176260510868570113ULL;    // P1*P2

inline u32 modPow32(u64 a, u64 e, u32 p) {
    u64 r = 1; a %= p;
    while (e) { if (e & 1) r = r * a % p; a = a * a % p; e >>= 1; }
    return (u32)r;
}

// Montgomery 32-bit constants (R = 2^32), matching NTT kernel constants
template<u32 P, u32 NP, u32 R2>
struct Mont32 {
    static inline u32 mul(u32 a, u32 b) {
        u64 t = (u64)a * b;
        u32 m = (u32)t * NP;
        u64 u = (t + (u64)m * P) >> 32;
        return (u32)(u >= (u64)P ? u - (u64)P : u);
    }
    static inline u32 toMont(u32 a) { return mul(a % P, R2); }
};

#if GJ_WIN64_GNU_ASM
__attribute__((target("avx2")))
static inline __m256i gj_ntt_mul4(__m256i a, __m256i b, __m256i Pv, __m256i NPv, __m256i Pm1v) {
    __m256i t = _mm256_mul_epu32(a, b);
    __m256i m = _mm256_mul_epu32(t, NPv);
    __m256i mp = _mm256_mul_epu32(m, Pv);
    __m256i u = _mm256_srli_epi64(_mm256_add_epi64(t, mp), 32);
    __m256i ge = _mm256_cmpgt_epi64(u, Pm1v);
    u = _mm256_sub_epi64(u, _mm256_and_si256(ge, Pv));
    return u;
}
__attribute__((target("avx2")))
static inline __m256i gj_ntt_mul8(__m256i a, __m256i b, __m256i Pv, __m256i NPv,
                                  __m256i Pm1v, __m256i mask32) {
    __m256i ae = _mm256_and_si256(a, mask32);
    __m256i ao = _mm256_srli_epi64(a, 32);
    __m256i be = _mm256_and_si256(b, mask32);
    __m256i bo = _mm256_srli_epi64(b, 32);
    __m256i ue = gj_ntt_mul4(ae, be, Pv, NPv, Pm1v);
    __m256i uo = gj_ntt_mul4(ao, bo, Pv, NPv, Pm1v);
    return _mm256_or_si256(ue, _mm256_slli_epi64(uo, 32));
}
__attribute__((target("avx2")))
static inline __m256i gj_ntt_add8(__m256i a, __m256i b, __m256i P32) {
    __m256i s = _mm256_add_epi32(a, b);
    __m256i s2 = _mm256_sub_epi32(s, P32);
    return _mm256_min_epu32(s, s2);
}
__attribute__((target("avx2")))
static inline __m256i gj_ntt_sub8(__m256i a, __m256i b, __m256i P32) {
    __m256i d = _mm256_sub_epi32(a, b);
    __m256i d2 = _mm256_add_epi32(d, P32);
    return _mm256_min_epu32(d, d2);
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_fwd_block(u32 *lo, u32 *hi, const u32 *w, size_t half, u32 P, u32 NP) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i P32 = _mm256_set1_epi32((int)P);
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    size_t j = 0;
    for (; j + 8 <= half; j += 8) {
        __m256i u = _mm256_loadu_si256((const __m256i *)(lo + j));
        __m256i v = _mm256_loadu_si256((const __m256i *)(hi + j));
        __m256i s = gj_ntt_add8(u, v, P32);
        __m256i d = gj_ntt_sub8(u, v, P32);
        __m256i wv = _mm256_loadu_si256((const __m256i *)(w + j));
        __m256i y = gj_ntt_mul8(d, wv, P64, NP64, Pm164, mask32);
        _mm256_storeu_si256((__m256i *)(lo + j), s);
        _mm256_storeu_si256((__m256i *)(hi + j), y);
    }
    return j;
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_inv_block(u32 *lo, u32 *hi, const u32 *w, size_t half, u32 P, u32 NP) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i P32 = _mm256_set1_epi32((int)P);
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    size_t j = 0;
    for (; j + 8 <= half; j += 8) {
        __m256i u = _mm256_loadu_si256((const __m256i *)(lo + j));
        __m256i h = _mm256_loadu_si256((const __m256i *)(hi + j));
        __m256i wv = _mm256_loadu_si256((const __m256i *)(w + j));
        __m256i v = gj_ntt_mul8(h, wv, P64, NP64, Pm164, mask32);
        __m256i s = gj_ntt_add8(u, v, P32);
        __m256i d = gj_ntt_sub8(u, v, P32);
        _mm256_storeu_si256((__m256i *)(lo + j), s);
        _mm256_storeu_si256((__m256i *)(hi + j), d);
    }
    return j;
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_scale_block(u32 *a, size_t n, u32 ninv, u32 P, u32 NP) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i NI = _mm256_set1_epi32((int)ninv);
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256i x = _mm256_loadu_si256((const __m256i *)(a + i));
        __m256i y = gj_ntt_mul8(x, NI, P64, NP64, Pm164, mask32);
        _mm256_storeu_si256((__m256i *)(a + i), y);
    }
    return i;
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_pointwise_block(u32 *fa, const u32 *fb, size_t n, u32 P, u32 NP, bool square) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    size_t i = 0;
    if (square) {
        for (; i + 8 <= n; i += 8) {
            __m256i x = _mm256_loadu_si256((const __m256i *)(fa + i));
            __m256i y = gj_ntt_mul8(x, x, P64, NP64, Pm164, mask32);
            _mm256_storeu_si256((__m256i *)(fa + i), y);
        }
    } else {
        for (; i + 8 <= n; i += 8) {
            __m256i x = _mm256_loadu_si256((const __m256i *)(fa + i));
            __m256i y = _mm256_loadu_si256((const __m256i *)(fb + i));
            __m256i z = gj_ntt_mul8(x, y, P64, NP64, Pm164, mask32);
            _mm256_storeu_si256((__m256i *)(fa + i), z);
        }
    }
    return i;
}
#endif

// Thread-local twiddle-table cache key: fwd/inv Montgomery forms (w^j * R mod P)
template<u32 P, u32 NP, u32 R2>
struct NttTwMont {
    std::vector<u32> fwd, inv;
    size_t n;
    u32 root;
    NttTwMont() : n(0), root(0) {}
};

template<u32 P, u32 NP, u32 R2>
inline void ntt(std::vector<u32> &a, bool inv, u32 root, u32 invLenOverride = 0) {
    size_t n = a.size();
    static GjTlsSlot<std::vector<NttTwMont<P, NP, R2> > > twCacheSlot;
    std::vector<NttTwMont<P, NP, R2> > &twCache = twCacheSlot.get();
    NttTwMont<P, NP, R2> *twp = nullptr;
    for (size_t ci = 0; ci < twCache.size(); ci++) {
        if (twCache[ci].n == n && twCache[ci].root == root) { twp = &twCache[ci]; break; }
    }
    if (!twp) {
        if (twCache.size() >= 8) twCache.erase(twCache.begin());
        twCache.push_back(NttTwMont<P, NP, R2>());
        twp = &twCache.back();
        NttTwMont<P, NP, R2> &tw = *twp;

        tw.n = n; tw.root = root;
        tw.fwd.assign(n, 0); tw.inv.assign(n, 0);
        u32 r0 = root, r1 = modPow32(root, P - 2, P);
        const u32 R = (u32)((1ULL << 32) % P);   // Montgomery(1)
        for (size_t len = 2; len <= n; len <<= 1) {
            u32 wl0 = modPow32(r0, (P - 1) / len, P);
            u32 wl1 = modPow32(r1, (P - 1) / len, P);
            u32 wl0m = (u32)((u64)wl0 * R % P);
            u32 wl1m = (u32)((u64)wl1 * R % P);
            size_t half = len >> 1;
            tw.fwd[half] = R; tw.inv[half] = R;
            for (size_t j = 1; j < half; j++) {
                tw.fwd[half + j] = Mont32<P, NP, R2>::mul(tw.fwd[half + j - 1], wl0m);
                tw.inv[half + j] = Mont32<P, NP, R2>::mul(tw.inv[half + j - 1], wl1m);
            }
        }
    
    }
    NttTwMont<P, NP, R2> &tw = *twp;

    if (!inv) {
                // DIF forward: natural-order input -> bit-reversed output
        for (size_t len = n; len >= 2; len >>= 1) {
            size_t half = len >> 1;
            const u32 *w = tw.fwd.data() + half;
            for (size_t i = 0; i < n; i += len) {
                u32 *lo = a.data() + i, *hi = lo + half;
                size_t j = 0;
#if GJ_WIN64_GNU_ASM
                if (gjcpu::hasAvx2()) j = gj_ntt_avx2_fwd_block(lo, hi, w, half, P, NP);
#endif
                for (; j < half; j++) {
                    u32 u = lo[j], v = hi[j];
                    u32 s = u + v; if (s >= P) s -= P;
                    u32 d = (u >= v) ? (u - v) : (u - v + P);
                    lo[j] = s;
                    hi[j] = Mont32<P, NP, R2>::mul(d, w[j]);
                }
            }
        }
    } else {
                // DIT inverse: bit-reversed input -> natural-order output
        for (size_t len = 2; len <= n; len <<= 1) {
            size_t half = len >> 1;
            const u32 *w = tw.inv.data() + half;
            for (size_t i = 0; i < n; i += len) {
                u32 *lo = a.data() + i, *hi = lo + half;
                size_t j = 0;
#if GJ_WIN64_GNU_ASM
                if (gjcpu::hasAvx2()) j = gj_ntt_avx2_inv_block(lo, hi, w, half, P, NP);
#endif
                for (; j < half; j++) {
                    u32 u = lo[j];
                    u32 v = Mont32<P, NP, R2>::mul(hi[j], w[j]);
                    u32 s = u + v; if (s >= P) s -= P;
                    u32 d = (u >= v) ? (u - v) : (u - v + P);
                    lo[j] = s; hi[j] = d;
                }
            }
        }
                u32 ninv = invLenOverride ? invLenOverride : modPow32((u64)n, P - 2, P);   // normal-domain n^-1, not Montgomery inverse
        size_t i = 0;
#if GJ_WIN64_GNU_ASM
        if (gjcpu::hasAvx2()) i = gj_ntt_avx2_scale_block(a.data(), n, ninv, P, NP);
#endif
        for (; i < n; i++) a[i] = Mont32<P, NP, R2>::mul(a[i], ninv);
    }
}

template<u32 P, u32 G, u32 NP, u32 R2>
inline void conv(const std::vector<u32> &A, const std::vector<u32> &B, bool square,
                 size_t n, std::vector<u32> &out) {
    static GjTlsSlot<std::vector<u32> > faSlot, fbSlot;
    std::vector<u32> &fa = faSlot.get();
    std::vector<u32> &fb = fbSlot.get();
    fa.assign(n, 0);
    for (size_t i = 0; i < A.size(); i++) fa[i] = Mont32<P, NP, R2>::toMont(A[i]);
    ntt<P, NP, R2>(fa, false, G);
    if (square) {
        size_t i = 0;
#if GJ_WIN64_GNU_ASM
        if (gjcpu::hasAvx2()) i = gj_ntt_avx2_pointwise_block(fa.data(), fa.data(), n, P, NP, true);
#endif
        for (; i < n; i++) fa[i] = Mont32<P, NP, R2>::mul(fa[i], fa[i]);
    } else {
        fb.assign(n, 0);
        for (size_t i = 0; i < B.size(); i++) fb[i] = Mont32<P, NP, R2>::toMont(B[i]);
        ntt<P, NP, R2>(fb, false, G);
        size_t i = 0;
#if GJ_WIN64_GNU_ASM
        if (gjcpu::hasAvx2()) i = gj_ntt_avx2_pointwise_block(fa.data(), fb.data(), n, P, NP, false);
#endif
        for (; i < n; i++) fa[i] = Mont32<P, NP, R2>::mul(fa[i], fb[i]);
    }
    ntt<P, NP, R2>(fa, true, G);
    out.swap(fa);
}

template<u32 P>
inline u32 nttAddMod(u32 a, u32 b) { u32 s = a + b; if (s >= P) s -= P; return s; }
template<u32 P>
inline u32 nttSubMod(u32 a, u32 b) { return a >= b ? (a - b) : (a + P - b); }
template<u32 P>
inline u32 nttDiv2Mod(u32 a) { return (a & 1u) ? ((a + P) >> 1) : (a >> 1); }

template<u32 P, u32 NP, u32 R2, u32 G>
struct NttMixTw {
    size_t m, n;
    std::vector<u32> w1, w2, wi1, wi2;   // W_N^{k,2k,-k,-2k} in Montgomery form, bit-reversed positions
    u32 hM, threeInvDiffM;               // radix-3 constants: (rho-rho^2)/2 and 3/(rho-rho^2)
};

template<u32 P, u32 NP, u32 R2, u32 G>
inline NttMixTw<P, NP, R2, G> &getNttMixTw(size_t m) {
    static GjTlsSlot<std::vector<NttMixTw<P, NP, R2, G> > > cacheSlot;
    std::vector<NttMixTw<P, NP, R2, G> > &cache = cacheSlot.get();
    for (size_t i = 0; i < cache.size(); i++)
        if (cache[i].m == m) return cache[i];
    if (cache.size() >= 8) cache.erase(cache.begin());
    cache.push_back(NttMixTw<P, NP, R2, G>());
    NttMixTw<P, NP, R2, G> &tw = cache.back();
    tw.m = m; tw.n = 3 * m;
    tw.w1.assign(m, 0); tw.w2.assign(m, 0);
    tw.wi1.assign(m, 0); tw.wi2.assign(m, 0);
    u32 wn = modPow32(G, (P - 1) / (3 * m), P);
    u32 wni = modPow32(wn, P - 2, P);
    u32 wm = Mont32<P, NP, R2>::toMont(wn);
    u32 wmi = Mont32<P, NP, R2>::toMont(wni);
    u32 one = Mont32<P, NP, R2>::toMont(1);
    tw.w1[0] = one; tw.wi1[0] = one;
    for (size_t k = 1; k < m; k++) {
        tw.w1[k] = Mont32<P, NP, R2>::mul(tw.w1[k - 1], wm);
        tw.wi1[k] = Mont32<P, NP, R2>::mul(tw.wi1[k - 1], wmi);
    }
    for (size_t k = 0; k < m; k++) {
        tw.w2[k] = Mont32<P, NP, R2>::mul(tw.w1[k], tw.w1[k]);
        tw.wi2[k] = Mont32<P, NP, R2>::mul(tw.wi1[k], tw.wi1[k]);
    }
    for (size_t i = 1, j = 0; i < m; i++) {
        size_t bit = m >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(tw.w1[i], tw.w1[j]); std::swap(tw.w2[i], tw.w2[j]);
            std::swap(tw.wi1[i], tw.wi1[j]); std::swap(tw.wi2[i], tw.wi2[j]);
        }
    }
    u32 rho = modPow32(G, (P - 1) / 3, P);
    u32 rho2 = (u32)((u64)rho * rho % P);
    u32 diff = (rho >= rho2) ? (rho - rho2) : (rho + P - rho2);
    u32 invDiff = modPow32(diff, P - 2, P);
    u32 inv2 = (P + 1) >> 1;
    u32 h = (u32)((u64)diff * inv2 % P);
    u32 threeInvDiff = (u32)((u64)3 * invDiff % P);
    tw.hM = Mont32<P, NP, R2>::toMont(h);
    tw.threeInvDiffM = Mont32<P, NP, R2>::toMont(threeInvDiff);
    return tw;
}

#if GJ_WIN64_GNU_ASM
__attribute__((target("avx2")))
static inline __m256i gj_ntt_div2_8(__m256i a, __m256i P32, __m256i one32, __m256i halfConst) {
    __m256i odd = _mm256_cmpeq_epi32(_mm256_and_si256(a, one32), one32);
    __m256i inc = _mm256_and_si256(odd, halfConst);
    return _mm256_add_epi32(_mm256_srli_epi32(a, 1), inc);
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_mix_fwd_block(u32 *a0, u32 *a1, u32 *a2,
                                         const u32 *w1, const u32 *w2,
                                         size_t m, u32 P, u32 NP, u32 hM) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i P32 = _mm256_set1_epi32((int)P);
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    const __m256i one32 = _mm256_set1_epi32(1);
    const __m256i halfConst = _mm256_set1_epi32((int)((P + 1) >> 1));
    const __m256i hV = _mm256_set1_epi32((int)hM);
    size_t j = 0;
    for (; j + 8 <= m; j += 8) {
        __m256i x0 = _mm256_loadu_si256((const __m256i *)(a0 + j));
        __m256i x1 = _mm256_loadu_si256((const __m256i *)(a1 + j));
        __m256i x2 = _mm256_loadu_si256((const __m256i *)(a2 + j));
        __m256i wv1 = _mm256_loadu_si256((const __m256i *)(w1 + j));
        __m256i wv2 = _mm256_loadu_si256((const __m256i *)(w2 + j));
        __m256i z1 = gj_ntt_mul8(x1, wv1, P64, NP64, Pm164, mask32);
        __m256i z2 = gj_ntt_mul8(x2, wv2, P64, NP64, Pm164, mask32);
        __m256i s = gj_ntt_add8(z1, z2, P32);
        __m256i d = gj_ntt_sub8(z1, z2, P32);
        __m256i b = gj_ntt_mul8(d, hV, P64, NP64, Pm164, mask32);
        __m256i hs = gj_ntt_div2_8(s, P32, one32, halfConst);
        __m256i base = gj_ntt_sub8(x0, hs, P32);
        _mm256_storeu_si256((__m256i *)(a0 + j), gj_ntt_add8(x0, s, P32));
        _mm256_storeu_si256((__m256i *)(a1 + j), gj_ntt_add8(base, b, P32));
        _mm256_storeu_si256((__m256i *)(a2 + j), gj_ntt_sub8(base, b, P32));
    }
    return j;
}

__attribute__((target("avx2"), noinline))
static size_t gj_ntt_avx2_mix_inv_block(u32 *a0, u32 *a1, u32 *a2,
                                         const u32 *wi1, const u32 *wi2,
                                         size_t m, u32 P, u32 NP, u32 threeInvDiffM) {
    const __m256i P64 = _mm256_set1_epi64x((long long)P);
    const __m256i NP64 = _mm256_set1_epi64x((long long)NP);
    const __m256i Pm164 = _mm256_set1_epi64x((long long)(P - 1));
    const __m256i P32 = _mm256_set1_epi32((int)P);
    const __m256i mask32 = _mm256_set1_epi64x(0xffffffffLL);
    const __m256i one32 = _mm256_set1_epi32(1);
    const __m256i halfConst = _mm256_set1_epi32((int)((P + 1) >> 1));
    const __m256i cV = _mm256_set1_epi32((int)threeInvDiffM);
    size_t j = 0;
    for (; j + 8 <= m; j += 8) {
        __m256i y0 = _mm256_loadu_si256((const __m256i *)(a0 + j));
        __m256i y1 = _mm256_loadu_si256((const __m256i *)(a1 + j));
        __m256i y2 = _mm256_loadu_si256((const __m256i *)(a2 + j));
        __m256i x0_3 = gj_ntt_add8(y0, gj_ntt_add8(y1, y2, P32), P32);
        __m256i twoY0 = gj_ntt_add8(y0, y0, P32);
        __m256i sumz3 = gj_ntt_sub8(gj_ntt_sub8(twoY0, y1, P32), y2, P32);
        __m256i diffz3 = gj_ntt_mul8(gj_ntt_sub8(y1, y2, P32), cV, P64, NP64, Pm164, mask32);
        __m256i z1_3 = gj_ntt_div2_8(gj_ntt_add8(sumz3, diffz3, P32), P32, one32, halfConst);
        __m256i z2_3 = gj_ntt_div2_8(gj_ntt_sub8(sumz3, diffz3, P32), P32, one32, halfConst);
        __m256i wi1v = _mm256_loadu_si256((const __m256i *)(wi1 + j));
        __m256i wi2v = _mm256_loadu_si256((const __m256i *)(wi2 + j));
        _mm256_storeu_si256((__m256i *)(a0 + j), x0_3);
        _mm256_storeu_si256((__m256i *)(a1 + j), gj_ntt_mul8(z1_3, wi1v, P64, NP64, Pm164, mask32));
        _mm256_storeu_si256((__m256i *)(a2 + j), gj_ntt_mul8(z2_3, wi2v, P64, NP64, Pm164, mask32));
    }
    return j;
}
#endif

template<u32 P, u32 NP, u32 R2, u32 G>
inline void nttMixFwd(std::vector<u32> &a0, std::vector<u32> &a1, std::vector<u32> &a2,
                      const NttMixTw<P, NP, R2, G> &tw) {
    size_t i = 0;
#if GJ_WIN64_GNU_ASM
    if (gjcpu::hasAvx2())
        i = gj_ntt_avx2_mix_fwd_block(a0.data(), a1.data(), a2.data(),
                                      tw.w1.data(), tw.w2.data(), tw.m, P, NP, tw.hM);
#endif
    for (; i < tw.m; i++) {
        u32 x0 = a0[i];
        u32 z1 = Mont32<P, NP, R2>::mul(a1[i], tw.w1[i]);
        u32 z2 = Mont32<P, NP, R2>::mul(a2[i], tw.w2[i]);
        u32 s = nttAddMod<P>(z1, z2);
        u32 d = nttSubMod<P>(z1, z2);
        u32 b = Mont32<P, NP, R2>::mul(d, tw.hM);
        u32 base = nttSubMod<P>(x0, nttDiv2Mod<P>(s));
        a0[i] = nttAddMod<P>(x0, s);
        a1[i] = nttAddMod<P>(base, b);
        a2[i] = nttSubMod<P>(base, b);
    }
}

template<u32 P, u32 NP, u32 R2, u32 G>
inline void nttMixInv(std::vector<u32> &y0v, std::vector<u32> &y1v, std::vector<u32> &y2v,
                      const NttMixTw<P, NP, R2, G> &tw) {
    size_t i = 0;
#if GJ_WIN64_GNU_ASM
    if (gjcpu::hasAvx2())
        i = gj_ntt_avx2_mix_inv_block(y0v.data(), y1v.data(), y2v.data(),
                                      tw.wi1.data(), tw.wi2.data(), tw.m, P, NP, tw.threeInvDiffM);
#endif
    for (; i < tw.m; i++) {
        u32 y0 = y0v[i], y1 = y1v[i], y2 = y2v[i];
        u32 x0_3 = nttAddMod<P>(y0, nttAddMod<P>(y1, y2));
        u32 twoY0 = nttAddMod<P>(y0, y0);
        u32 sumz3 = nttSubMod<P>(nttSubMod<P>(twoY0, y1), y2);
        u32 diffz3 = Mont32<P, NP, R2>::mul(nttSubMod<P>(y1, y2), tw.threeInvDiffM);
        u32 z1_3 = nttDiv2Mod<P>(nttAddMod<P>(sumz3, diffz3));
        u32 z2_3 = nttDiv2Mod<P>(nttSubMod<P>(sumz3, diffz3));
        u32 x1_3 = Mont32<P, NP, R2>::mul(z1_3, tw.wi1[i]);
        u32 x2_3 = Mont32<P, NP, R2>::mul(z2_3, tw.wi2[i]);
        y0v[i] = x0_3; y1v[i] = x1_3; y2v[i] = x2_3;
    }
}

// Cyclic convolution of length N = 3*m (m power of two) by decimating the
// inputs into three length-m NTTs plus one radix-3 combine pass.
template<u32 P, u32 G, u32 NP, u32 R2>
inline void convMixed3(const std::vector<u32> &A, const std::vector<u32> &B, bool square,
                       size_t m, std::vector<u32> &out) {
    static GjTlsSlot<std::vector<u32> > a0Slot, a1Slot, a2Slot, b0Slot, b1Slot, b2Slot;
    std::vector<u32> &a0 = a0Slot.get(), &a1 = a1Slot.get(), &a2 = a2Slot.get();
    std::vector<u32> &b0 = b0Slot.get(), &b1 = b1Slot.get(), &b2 = b2Slot.get();
    a0.assign(m, 0); a1.assign(m, 0); a2.assign(m, 0);
    size_t n = 3 * m;
    size_t lima = A.size() < n ? A.size() : n;
    for (size_t i = 0; i < lima; i++) {
        u32 v = Mont32<P, NP, R2>::toMont(A[i]);
        size_t j = i / 3, r = i % 3;
        if (r == 0) a0[j] = v; else if (r == 1) a1[j] = v; else a2[j] = v;
    }
    ntt<P, NP, R2>(a0, false, G);
    ntt<P, NP, R2>(a1, false, G);
    ntt<P, NP, R2>(a2, false, G);
    NttMixTw<P, NP, R2, G> &tw = getNttMixTw<P, NP, R2, G>(m);
    nttMixFwd<P, NP, R2, G>(a0, a1, a2, tw);
    if (!square) {
        b0.assign(m, 0); b1.assign(m, 0); b2.assign(m, 0);
        size_t limb = B.size() < n ? B.size() : n;
        for (size_t i = 0; i < limb; i++) {
            u32 v = Mont32<P, NP, R2>::toMont(B[i]);
            size_t j = i / 3, r = i % 3;
            if (r == 0) b0[j] = v; else if (r == 1) b1[j] = v; else b2[j] = v;
        }
        ntt<P, NP, R2>(b0, false, G);
        ntt<P, NP, R2>(b1, false, G);
        ntt<P, NP, R2>(b2, false, G);
        nttMixFwd<P, NP, R2, G>(b0, b1, b2, tw);
        for (size_t i = 0; i < m; i++) {
            a0[i] = Mont32<P, NP, R2>::mul(a0[i], b0[i]);
            a1[i] = Mont32<P, NP, R2>::mul(a1[i], b1[i]);
            a2[i] = Mont32<P, NP, R2>::mul(a2[i], b2[i]);
        }
    } else {
        for (size_t i = 0; i < m; i++) {
            a0[i] = Mont32<P, NP, R2>::mul(a0[i], a0[i]);
            a1[i] = Mont32<P, NP, R2>::mul(a1[i], a1[i]);
            a2[i] = Mont32<P, NP, R2>::mul(a2[i], a2[i]);
        }
    }
    nttMixInv<P, NP, R2, G>(a0, a1, a2, tw);
    u32 invN = modPow32((u64)3 * m, P - 2, P);   // inverse of 3*m: absorbs the /3 from radix-3 inverse as well
    ntt<P, NP, R2>(a0, true, G, invN);
    ntt<P, NP, R2>(a1, true, G, invN);
    ntt<P, NP, R2>(a2, true, G, invN);
    out.resize(n);
    for (size_t j = 0; j < m; j++) {
        out[3 * j] = a0[j];
        out[3 * j + 1] = a1[j];
        out[3 * j + 2] = a2[j];
    }
}

struct NttConvCtx {
    const std::vector<u32> *A; const std::vector<u32> *B;
    bool square; size_t n;
    bool mixed; size_t m;
    std::vector<u32> *C[3];
};
inline void nttConvTask(int i, void *vp) {
    NttConvCtx *c = (NttConvCtx *)vp;
    if (c->mixed) {
        if (i == 0) convMixed3<NC_P1, NC_G1, 383778815u, 124373845u>(*c->A, *c->B, c->square, c->m, *c->C[0]);
        else if (i == 1) convMixed3<NC_P2, NC_G2, 459276287u, 60664279u>(*c->A, *c->B, c->square, c->m, *c->C[1]);
        else convMixed3<NC_P3, NC_G3, 635437055u, 380449720u>(*c->A, *c->B, c->square, c->m, *c->C[2]);
        return;
    }
    if (i == 0) conv<NC_P1, NC_G1, 383778815u, 124373845u>(*c->A, *c->B, c->square, c->n, *c->C[0]);
    else if (i == 1) conv<NC_P2, NC_G2, 459276287u, 60664279u>(*c->A, *c->B, c->square, c->n, *c->C[1]);
    else conv<NC_P3, NC_G3, 635437055u, 380449720u>(*c->A, *c->B, c->square, c->n, *c->C[2]);
}

struct NttCrtCtx {
    const std::vector<u32> *C[3];
    u128 *X;
    size_t lo, hi;
};
inline void nttCrtTask(int i, void *vp) {
    NttCrtCtx *c = (NttCrtCtx *)vp;
    const u32 *c1 = c->C[0]->data(), *c2 = c->C[1]->data(), *c3 = c->C[2]->data();
    for (size_t k = c->lo; k < c->hi; k++) {
        u64 a1 = c1[k], a2 = c2[k], a3 = c3[k];
        u64 d2 = (a2 + NC_P2 - a1) % NC_P2;
        u64 t2 = d2 * NC_INV12 % NC_P2;
        u64 x12 = a1 + NC_P1 * t2;
        u64 x3 = x12 % NC_P3;
        u64 d3 = (a3 + NC_P3 - x3) % NC_P3;
        u64 t3 = d3 * NC_INV123 % NC_P3;
        c->X[k] = (u128)x12 + (u128)NC_P12 * t3;
    }
}

inline void nttCrt3Task(int i, void *vp) {
    NttCrtCtx *s = (NttCrtCtx *)vp;
    nttCrtTask(i, &s[i]);
}

inline void nttMulRaw(const u64 *a, size_t na, const u64 *b, size_t nb, u64 *r, bool square) {
    size_t wa = 2 * na;
    size_t wb = square ? wa : 2 * nb;
    size_t need = wa + wb - 1;
    size_t n = 1; while (n < need) n <<= 1;
    size_t m = 1;
    size_t mneed = (need + 2) / 3;
    while (m < mneed) m <<= 1;
        // Moduli support only 2^21 and 3*2^21 lengths: when n exceeds 2^21, use mixed radix 3*m,
        // even if 3*m is not smaller than n (zero-pad to 3*m, still >= need, no wraparound).
    bool mixed = (n > ((size_t)1 << 21)) || (3 * m < n);   // avoid >25% padding waste with a 3*2^k transform
    static GjTlsSlot<std::vector<u32> > ASlot, BSlot, C1Slot, C2Slot, C3Slot;
    static GjTlsSlot<std::vector<u128> > XSlot;
    std::vector<u32> &A = ASlot.get(), &B = BSlot.get(), &C1 = C1Slot.get(), &C2 = C2Slot.get(), &C3 = C3Slot.get();
    std::vector<u128> &X = XSlot.get();
    A.resize(wa);
    for (size_t i = 0; i < na; i++) { A[2 * i] = (u32)(a[i] & 0xffffffffULL); A[2 * i + 1] = (u32)(a[i] >> 32); }
    if (!square) {
        B.resize(wb);
        for (size_t i = 0; i < nb; i++) { B[2 * i] = (u32)(b[i] & 0xffffffffULL); B[2 * i + 1] = (u32)(b[i] >> 32); }
    }
    NttConvCtx ctx;
    ctx.A = &A; ctx.B = &B; ctx.square = square; ctx.n = n;
    ctx.mixed = mixed; ctx.m = m;
    ctx.C[0] = &C1; ctx.C[1] = &C2; ctx.C[2] = &C3;
    bool usePar = !MYRIAD_DISABLE_PAR && (na + nb >= (size_t)::myriad::tuning::parMin());
    if (usePar) gjmul::spinPool().run(3, nttConvTask, &ctx);
    else { nttConvTask(0, &ctx); nttConvTask(1, &ctx); nttConvTask(2, &ctx); }
    X.resize(need);
    size_t third = (need + 2) / 3;
    size_t b1 = third < need ? third : need, b2 = 2 * third < need ? 2 * third : need;
    NttCrtCtx c0, c1, c2;
    c0.C[0] = &C1; c0.C[1] = &C2; c0.C[2] = &C3; c0.X = X.data(); c0.lo = 0;  c0.hi = b1;
    c1 = c0; c1.lo = b1; c1.hi = b2;
    c2 = c0; c2.lo = b2; c2.hi = need;
    if (usePar) {
        struct Segs { NttCrtCtx v[3]; };
        static GjTlsSlot<Segs> segsSlot;
        NttCrtCtx *segs = segsSlot.get().v;
        segs[0] = c0; segs[1] = c1; segs[2] = c2;
        gjmul::spinPool().run(3, nttCrt3Task, segs);
    } else {
        nttCrtTask(0, &c0); nttCrtTask(1, &c1); nttCrtTask(2, &c2);
    }
    size_t outn = na + nb;
    u128 carry = 0;
    size_t widx = 0;
    u64 lo = 0;
    for (size_t i = 0; i < need; i++) {
        u128 cur = X[i] + carry;
        u32 word = (u32)(cur & 0xffffffffULL);
        carry = cur >> 32;
        if ((widx & 1) == 0) lo = word;
        else if ((widx >> 1) < outn) r[widx >> 1] = lo | ((u64)word << 32);
        widx++;
    }
    while (carry && widx < 2 * outn) {
        u32 word = (u32)(carry & 0xffffffffULL);
        carry >>= 32;
        if ((widx & 1) == 0) lo = word;
        else r[widx >> 1] = lo | ((u64)word << 32);
        widx++;
    }
    if ((widx & 1) && ((widx - 1) >> 1) < outn) r[(widx - 1) >> 1] = lo;
}

// Measured cost model (calibrated on local i5-12600KF, AVX2 Montgomery + 3-level fused NTT):
//   Transform phase: mixed-radix length L (pure-power L=n, mixed L=m), 1 or 3 transforms per modulus
//   per direction, (square?6:9) transforms total (mixed-radix x3). Measured single L-point transform
//   ~7.3e-4 * L * log2(L) us (including AVX2 Montgomery iterations).
//   Reconstruct phase: measured at 3^100000000 scale need=3.32M/4.95M:
//   CRT 3x 2^21 reconstruction 14.8/29.5 ms (single-thread 19.6/28.4 ms), carry packing
//   5.2/8.6 ms (single-thread 5.4/6.9 ms), total ~0.0075 us/need item;
//   old model counted only 0.004*need, underestimating by ~1.9x.
//   Toom/Karatsuba comparison term ~ 1.05e-3 * hi * lo^0.585 us (square x0.9).
inline double nttCostUs(size_t na, size_t nb, bool square) {
    size_t lo = na < nb ? na : nb, hi = na < nb ? nb : na;
    if (hi > 8 * lo) return 1e300;
    size_t need = 2 * (na + nb) - 1;
    if (need > ((size_t)3 << 21)) return 1e300;
    size_t n = 1; while (n < need) n <<= 1;
    size_t m = 1, mneed = (need + 2) / 3;
    while (m < mneed) m <<= 1;
        // Same mixed-radix choice as nttMulRaw: when n>2^21, moduli do not support pure power-of-two length.
    bool mixed = (n > ((size_t)1 << 21)) || (3 * m < n);
    size_t L = mixed ? m : n;
    unsigned lg = 0; for (size_t t = L; t > 1; t >>= 1) lg++;
    int cnt = (square ? 6 : 9) * (mixed ? 3 : 1);
    double trans = 7.3e-4 * (double)L * (double)lg * (double)cnt;
    double recon = 0.0075 * (double)need;
#if MYRIAD_DISABLE_PAR
    const double parScale = 1.0;
#else
        // Default MT: 3 moduli in parallel + CRT/carry in 3 parallel segments; measured ~0.58..0.71 vs single-thread;
        // use 0.62 as median parallel factor for routing comparison (i5-12600KF).
    const double parScale = 0.62;
#endif
    return (trans + recon) * parScale;
}
inline bool nttWins(size_t na, size_t nb, bool square) {
    size_t lo = na < nb ? na : nb, hi = na < nb ? nb : na;
    double nc = nttCostUs(na, nb, square);
    if (nc > 1e290) return false;
    double kc = 1.05e-3 * (double)hi * std::pow((double)lo, 0.585) * (square ? 0.9 : 1.0);
    return nc < kc;
}

} // namespace gjntt

#if GJ_WIN64_GNU_ASM
__asm__(
"# Hand-written Win64 unbalanced schoolbook wrapper:\n"
"#   void gjasm_mul_unbal(u64 *r, const u64 *a, size_t na,\n"
"#                        const u64 *b, size_t nb)\n"
"# rcx=r, rdx=a, r8=na, r9=b, [rsp+40]=nb.  requires 1 <= na <= 48, nb >= 128.\n"
"# Splits the large operand into 32-limb blocks, computes each block product\n"
"# with the existing tuned mulx/adcx/adox leaf gjasm_mul_basecase, and adds it\n"
"# into r with a hand-written adc carry chain.  Output r[0..na+nb) is fully\n"
"# written (zeroed first), matching mulRaw's contract.\n"
".text\n"
".intel_syntax noprefix\n"
".weak gjasm_mul_unbal\n"
"gjasm_mul_unbal:\n"
"    push rbx\n"
"    push rbp\n"
"    push rdi\n"
"    push rsi\n"
"    push r12\n"
"    push r13\n"
"    push r14\n"
"    push r15\n"
"    sub rsp, 1064\n"
"    mov r12, rcx                    # r\n"
"    mov r13, rdx                    # a\n"
"    mov r14, r8                     # na\n"
"    mov r15, r9                     # b\n"
"    mov rbx, qword ptr [rsp+1168]   # nb (5th arg above ret+8regs+frame)\n"
"    test r14, r14\n"
"    jz .Lmu_done\n"
"    test rbx, rbx\n"
"    jz .Lmu_done\n"
"    # zero r[0..na+nb)\n"
"    mov rdi, r12\n"
"    mov rcx, r14\n"
"    add rcx, rbx\n"
"    xor eax, eax\n"
"    rep stosq\n"
"    xor ebp, ebp                    # off = 0\n"
".Lmu_loop:\n"
"    cmp rbp, rbx\n"
"    jae .Lmu_done\n"
"    mov rsi, rbx\n"
"    sub rsi, rbp\n"
"    cmp rsi, 32\n"
"    jbe .Lmu_havec\n"
"    mov rsi, 32\n"
".Lmu_havec:\n"
"    mov qword ptr [rsp+40], rsi     # save c\n"
"    # tmp = a[0..na) * b[off..off+c); leaf overwrites tmp[0..na+c) fully\n"
"    lea rcx, [rsp+64]\n"
"    mov rdx, r13\n"
"    mov r8, r14\n"
"    mov r9, r15\n"
"    mov rax, rbp\n"
"    shl rax, 3\n"
"    add r9, rax\n"
"    mov rax, qword ptr [rsp+40]\n"
"    mov qword ptr [rsp+32], rax\n"
"    call gjasm_mul_basecase\n"
"    # r[off..off+na+c) += tmp[0..na+c) with carry chain\n"
"    mov rsi, qword ptr [rsp+40]     # c\n"
"    mov rcx, r14\n"
"    add rcx, rsi                    # count = na + c\n"
"    lea rsi, [rsp+64]\n"
"    mov rdi, r12\n"
"    mov rax, rbp\n"
"    shl rax, 3\n"
"    add rdi, rax\n"
"    xor eax, eax                    # r10d currently 0? set carry chain\n"
"    lea rsi, [rsp+64]\n"
"    mov rdi, r12\n"
"    mov rax, rbp\n"
"    shl rax, 3\n"
"    add rdi, rax\n"
"    clc\n"
".Lmu_acc:\n"
"    mov rax, qword ptr [rsi]\n"
"    adc rax, qword ptr [rdi]\n"
"    mov qword ptr [rdi], rax\n"
"    lea rsi, [rsi+8]\n"
"    lea rdi, [rdi+8]\n"
"    dec rcx                         # dec preserves CF\n"
"    jnz .Lmu_acc\n"
"    jnc .Lmu_next\n"
".Lmu_prop:\n"
"    adc qword ptr [rdi], 0\n"
"    lea rdi, [rdi+8]\n"
"    jc .Lmu_prop\n"
".Lmu_next:\n"
"    mov rax, qword ptr [rsp+40]\n"
"    add rbp, rax\n"
"    jmp .Lmu_loop\n"
".Lmu_done:\n"
"    add rsp, 1064\n"
"    pop r15\n"
"    pop r14\n"
"    pop r13\n"
"    pop r12\n"
"    pop rsi\n"
"    pop rdi\n"
"    pop rbp\n"
"    pop rbx\n"
"    ret\n"
);
#endif

#if MYRIAD_HAVE_FFT_AVX2 && GJ_WIN64_GNU_ASM
__asm__(
"# Hand-written Win64 AVX2 kernels for the FFT packing / pointwise / unpacking\n"
"# loops in fftMulRaw / fftSqrRaw.\n"
"#\n"
"# Baseline point/invpack loops traverse frequency index k in natural order and\n"
"# touch re/im/zr/zi at plan.order[k] / plan.order[N-k] / plan.order[k+M], a\n"
"# digit-reversal permutation (rev4), so every access is a random cache miss.\n"
"# The kernels below iterate in DIF storage order instead: partner addresses\n"
"# are block-local (one cache line per 8 consecutive elements), and writes go\n"
"# directly into the next stage's storage layout.\n"
"#\n"
"# No FMA is used.  Every arithmetic step mirrors the scalar C++ evaluation\n"
"# order (vmulpd / vaddpd / vsubpd, no reassociation), so results are bitwise\n"
"# identical to the baseline C++ loops.\n"
"\n"
".text\n"
".intel_syntax noprefix\n"
"\n"
"# ---------------------------------------------------------------------------\n"
"# void gjfft_point_mul_asm(const GjFftMulPointArgs *a)\n"
"#   args offsets: re 0, im 8, cr 16, ci 24, partner 32, pos 40, n 48\n"
"#   for each storage index j: k=invOrder[j], partner q[j] = storage(N-k)\n"
"#   computes C[k] = A[k]*B[k] from Z[k], conj(Z[N-k]) and stores it at\n"
"#   cr[pos[j]], ci[pos[j]] (pos maps to the invpack half layouts).\n"
"#   n must be a multiple of 4.\n"
"# ---------------------------------------------------------------------------\n"
".weak gjfft_point_mul_asm\n"
"gjfft_point_mul_asm:\n"
"    push rbx\n"
"    push rdi\n"
"    push rsi\n"
"    push r12\n"
"    push r13\n"
"    push r14\n"
"    push r15\n"
"    mov rdi, qword ptr [rcx]        # re base\n"
"    mov rsi, qword ptr [rcx+8]      # im base\n"
"    mov r8,  qword ptr [rcx+16]     # cr\n"
"    mov r9,  qword ptr [rcx+24]     # ci\n"
"    mov r14, qword ptr [rcx+32]     # partner q\n"
"    mov r15, qword ptr [rcx+40]     # pos\n"
"    mov rbx, qword ptr [rcx+48]     # n\n"
"    mov r12, rdi                    # re cursor\n"
"    mov r13, rsi                    # im cursor\n"
"    shr rbx, 2\n"
"    jz .Lpm_done\n"
".Lpm_loop:\n"
"    vmovupd ymm0, ymmword ptr [r12]         # z1r\n"
"    vmovupd ymm1, ymmword ptr [r13]         # z1i\n"
"\n"
"    movsxd rax, dword ptr [r14]\n"
"    vmovsd xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r14+4]\n"
"    vmovhpd xmm2, xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r14+8]\n"
"    vmovsd xmm4, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r14+12]\n"
"    vmovhpd xmm4, xmm4, qword ptr [rdi+rax*8]\n"
"    vinsertf128 ymm2, ymm2, xmm4, 1          # z2r\n"
"\n"
"    movsxd rax, dword ptr [r14]\n"
"    vmovsd xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r14+4]\n"
"    vmovhpd xmm3, xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r14+8]\n"
"    vmovsd xmm5, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r14+12]\n"
"    vmovhpd xmm5, xmm5, qword ptr [rsi+rax*8]\n"
"    vinsertf128 ymm3, ymm3, xmm5, 1          # im2\n"
"\n"
"    vaddpd ymm4, ymm0, ymm2\n"
"    vmulpd ymm4, ymm4, ymmword ptr [rip+.Lfft_half]   # ar\n"
"    vsubpd ymm5, ymm1, ymm3\n"
"    vmulpd ymm5, ymm5, ymmword ptr [rip+.Lfft_half]   # ai\n"
"    vsubpd ymm0, ymm0, ymm2\n"
"    vaddpd ymm1, ymm1, ymm3\n"
"    vmulpd ymm1, ymm1, ymmword ptr [rip+.Lfft_half]   # br = di*0.5\n"
"    vmulpd ymm0, ymm0, ymmword ptr [rip+.Lfft_half]   # dr*0.5\n"
"    vmulpd ymm2, ymm4, ymm1\n"
"    vmulpd ymm3, ymm5, ymm0\n"
"    vaddpd ymm2, ymm2, ymm3                            # cr = ar*br + ai*(dr/2)\n"
"    vmulpd ymm1, ymm5, ymm1\n"
"    vmulpd ymm0, ymm4, ymm0\n"
"    vsubpd ymm3, ymm1, ymm0                            # ci = ai*br - ar*(dr/2)\n"
"\n"
"    movsxd rax, dword ptr [r15]\n"
"    vmovsd qword ptr [r8+rax*8], xmm2\n"
"    vpermilpd xmm0, xmm2, 1\n"
"    movsxd rax, dword ptr [r15+4]\n"
"    vmovsd qword ptr [r8+rax*8], xmm0\n"
"    vextractf128 xmm1, ymm2, 1\n"
"    movsxd rax, dword ptr [r15+8]\n"
"    vmovsd qword ptr [r8+rax*8], xmm1\n"
"    vpermilpd xmm0, xmm1, 1\n"
"    movsxd rax, dword ptr [r15+12]\n"
"    vmovsd qword ptr [r8+rax*8], xmm0\n"
"\n"
"    movsxd rax, dword ptr [r15]\n"
"    vmovsd qword ptr [r9+rax*8], xmm3\n"
"    vpermilpd xmm0, xmm3, 1\n"
"    movsxd rax, dword ptr [r15+4]\n"
"    vmovsd qword ptr [r9+rax*8], xmm0\n"
"    vextractf128 xmm1, ymm3, 1\n"
"    movsxd rax, dword ptr [r15+8]\n"
"    vmovsd qword ptr [r9+rax*8], xmm1\n"
"    vpermilpd xmm0, xmm1, 1\n"
"    movsxd rax, dword ptr [r15+12]\n"
"    vmovsd qword ptr [r9+rax*8], xmm0\n"
"\n"
"    add r12, 32\n"
"    add r13, 32\n"
"    add r14, 16\n"
"    add r15, 16\n"
"    dec rbx\n"
"    jnz .Lpm_loop\n"
".Lpm_done:\n"
"    vzeroupper\n"
"    pop r15\n"
"    pop r14\n"
"    pop r13\n"
"    pop r12\n"
"    pop rsi\n"
"    pop rdi\n"
"    pop rbx\n"
"    ret\n"
"\n"
"# ---------------------------------------------------------------------------\n"
"# void gjfft_invmul_seq_asm(const GjFftInvSeqArgs *a)\n"
"#   args offsets: cr 0, ci 8, twr 16, twi 24, zr 32, zi 40, m 48\n"
"#   cr/ci hold 2*m doubles: [0,m) is C[k], [m,2m) is C[k+m].\n"
"#   twr/twi are the (already inverse-order-permuted) twiddles exp(-2pi i k/n),\n"
"#   twi = rni so baseline wi=-rni[k].  Both reads and writes are sequential.\n"
"#   m must be a multiple of 4.\n"
"# ---------------------------------------------------------------------------\n"
".weak gjfft_invmul_seq_asm\n"
"gjfft_invmul_seq_asm:\n"
"    push rbx\n"
"    push rdi\n"
"    push rsi\n"
"    push r12\n"
"    push r13\n"
"    push r14\n"
"    push r15\n"
"    sub rsp, 64\n"
"    vmovdqu ymmword ptr [rsp], ymm6\n"
"    vmovdqu ymmword ptr [rsp+32], ymm7\n"
"    mov rdi, qword ptr [rcx]        # cr1\n"
"    mov rsi, qword ptr [rcx+8]      # ci1\n"
"    mov r14, qword ptr [rcx+16]     # twr\n"
"    mov r15, qword ptr [rcx+24]     # twi\n"
"    mov r8,  qword ptr [rcx+32]     # zr\n"
"    mov r9,  qword ptr [rcx+40]     # zi\n"
"    mov rbx, qword ptr [rcx+48]     # m\n"
"    mov r10, rbx\n"
"    shl r10, 3\n"
"    lea r10, [rdi+r10]              # cr2 = cr1 + m\n"
"    mov r11, rbx\n"
"    shl r11, 3\n"
"    lea r11, [rsi+r11]              # ci2 = ci1 + m\n"
"    shr rbx, 2\n"
"    jz .Lim_done\n"
".Lim_loop:\n"
"    vmovupd ymm0, ymmword ptr [rdi]         # x1r\n"
"    vmovupd ymm1, ymmword ptr [rsi]         # x1i\n"
"    vmovupd ymm2, ymmword ptr [r10]         # x2r\n"
"    vmovupd ymm3, ymmword ptr [r11]         # x2i\n"
"    vaddpd ymm4, ymm0, ymm2\n"
"    vmulpd ymm4, ymm4, ymmword ptr [rip+.Lfft_half]   # er\n"
"    vaddpd ymm5, ymm1, ymm3\n"
"    vmulpd ymm5, ymm5, ymmword ptr [rip+.Lfft_half]   # ei\n"
"    vsubpd ymm0, ymm0, ymm2\n"
"    vmulpd ymm0, ymm0, ymmword ptr [rip+.Lfft_half]   # dr\n"
"    vsubpd ymm1, ymm1, ymm3\n"
"    vmulpd ymm1, ymm1, ymmword ptr [rip+.Lfft_half]   # di\n"
"    vmovupd ymm2, ymmword ptr [r14]         # wr\n"
"    vmovupd ymm3, ymmword ptr [r15]         # twi = rni, baseline wi=-rni\n"
"    vmulpd ymm6, ymm0, ymm2                 # dr*wr\n"
"    vmulpd ymm7, ymm1, ymm3                 # di*twi\n"
"    vaddpd ymm6, ymm6, ymm7                 # orr = dr*wr + di*twi\n"
"    vmulpd ymm1, ymm1, ymm2                 # di*wr\n"
"    vmulpd ymm0, ymm0, ymm3                 # dr*twi\n"
"    vsubpd ymm7, ymm1, ymm0                 # oi = di*wr - dr*twi\n"
"    vsubpd ymm4, ymm4, ymm7                 # zr = er - oi\n"
"    vaddpd ymm5, ymm5, ymm6                 # zi = ei + orr\n"
"    vmovupd ymmword ptr [r8], ymm4\n"
"    vmovupd ymmword ptr [r9], ymm5\n"
"    add rdi, 32\n"
"    add rsi, 32\n"
"    add r10, 32\n"
"    add r11, 32\n"
"    add r14, 32\n"
"    add r15, 32\n"
"    add r8, 32\n"
"    add r9, 32\n"
"    dec rbx\n"
"    jnz .Lim_loop\n"
".Lim_done:\n"
"    vmovdqu ymm6, ymmword ptr [rsp]\n"
"    vmovdqu ymm7, ymmword ptr [rsp+32]\n"
"    add rsp, 64\n"
"    vzeroupper\n"
"    pop r15\n"
"    pop r14\n"
"    pop r13\n"
"    pop r12\n"
"    pop rsi\n"
"    pop rdi\n"
"    pop rbx\n"
"    ret\n"
"\n"
"# ---------------------------------------------------------------------------\n"
"# void gjfft_point_sqr_asm(const GjFftSqrPointArgs *a)\n"
"#   args offsets: re 0, im 8, crp 16, cip 24, partner 32, twr 40, twi 48, m 56\n"
"#   for storage index j (k=invOrder[j]) reads Z[k] at j and partner at p[j],\n"
"#   computes S[k]=A[k]^2 and stores it in storage order at crp[j], cip[j].\n"
"#   twr/twi are exp(-2pi i k/N) permuted to storage order (positive rni).\n"
"#   Index 0 (k=0) is overwritten by the caller's scalar special case.\n"
"#   m must be a multiple of 4.\n"
"# ---------------------------------------------------------------------------\n"
".weak gjfft_point_sqr_asm\n"
"gjfft_point_sqr_asm:\n"
"    push rbx\n"
"    push rdi\n"
"    push rsi\n"
"    push r12\n"
"    push r13\n"
"    push r14\n"
"    push r15\n"
"    sub rsp, 64\n"
"    vmovdqu ymmword ptr [rsp], ymm6\n"
"    vmovdqu ymmword ptr [rsp+32], ymm7\n"
"    mov rdi, qword ptr [rcx]        # re base\n"
"    mov rsi, qword ptr [rcx+8]      # im base\n"
"    mov r14, qword ptr [rcx+16]     # crp cursor\n"
"    mov r15, qword ptr [rcx+24]     # cip cursor\n"
"    mov r8,  qword ptr [rcx+32]     # partner cursor\n"
"    mov r9,  qword ptr [rcx+40]     # twr cursor\n"
"    mov r10, qword ptr [rcx+48]     # twi cursor\n"
"    mov rbx, qword ptr [rcx+56]     # m\n"
"    mov r12, rdi                    # re cursor\n"
"    mov r13, rsi                    # im cursor\n"
"    shr rbx, 2\n"
"    jz .Lps_done\n"
".Lps_loop:\n"
"    vmovupd ymm0, ymmword ptr [r12]         # z1r\n"
"    vmovupd ymm1, ymmword ptr [r13]         # z1i\n"
"\n"
"    movsxd rax, dword ptr [r8]\n"
"    vmovsd xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+4]\n"
"    vmovhpd xmm2, xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+8]\n"
"    vmovsd xmm4, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+12]\n"
"    vmovhpd xmm4, xmm4, qword ptr [rdi+rax*8]\n"
"    vinsertf128 ymm2, ymm2, xmm4, 1          # z2r\n"
"\n"
"    movsxd rax, dword ptr [r8]\n"
"    vmovsd xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+4]\n"
"    vmovhpd xmm3, xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+8]\n"
"    vmovsd xmm5, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+12]\n"
"    vmovhpd xmm5, xmm5, qword ptr [rsi+rax*8]\n"
"    vinsertf128 ymm3, ymm3, xmm5, 1          # im2\n"
"\n"
"    vaddpd ymm4, ymm0, ymm2\n"
"    vmulpd ymm4, ymm4, ymmword ptr [rip+.Lfft_half]   # er\n"
"    vsubpd ymm5, ymm1, ymm3\n"
"    vmulpd ymm5, ymm5, ymmword ptr [rip+.Lfft_half]   # ei\n"
"    vsubpd ymm0, ymm0, ymm2\n"
"    vmulpd ymm0, ymm0, ymmword ptr [rip+.Lfft_half]   # dr\n"
"    vaddpd ymm1, ymm1, ymm3\n"
"    vmulpd ymm1, ymm1, ymmword ptr [rip+.Lfft_half]   # di\n"
"    vmovupd ymm2, ymmword ptr [r9]                    # wr\n"
"    vmovupd ymm3, ymmword ptr [r10]                   # wi = rni\n"
"    vmulpd ymm6, ymm1, ymm2                 # di*wr\n"
"    vmulpd ymm7, ymm0, ymm3                 # dr*wi\n"
"    vmulpd ymm0, ymm0, ymm2                 # dr*wr\n"
"    vmulpd ymm1, ymm1, ymm3                 # di*wi\n"
"    vaddpd ymm2, ymm6, ymm7                 # tr = di*wr + dr*wi\n"
"    vsubpd ymm3, ymm1, ymm0                 # ti = di*wi - dr*wr\n"
"    vaddpd ymm4, ymm4, ymm2                 # ar\n"
"    vaddpd ymm5, ymm5, ymm3                 # ai\n"
"    vmulpd ymm6, ymm4, ymm4\n"
"    vmulpd ymm7, ymm5, ymm5\n"
"    vsubpd ymm6, ymm6, ymm7                 # sr = ar*ar - ai*ai\n"
"    vaddpd ymm4, ymm4, ymm4                 # 2*ar (exact)\n"
"    vmulpd ymm4, ymm4, ymm5                 # si = (2*ar)*ai\n"
"    vmovupd ymmword ptr [r14], ymm6\n"
"    vmovupd ymmword ptr [r15], ymm4\n"
"    add r12, 32\n"
"    add r13, 32\n"
"    add r14, 32\n"
"    add r15, 32\n"
"    add r8, 16\n"
"    add r9, 32\n"
"    add r10, 32\n"
"    dec rbx\n"
"    jnz .Lps_loop\n"
".Lps_done:\n"
"    vmovdqu ymm6, ymmword ptr [rsp]\n"
"    vmovdqu ymm7, ymmword ptr [rsp+32]\n"
"    add rsp, 64\n"
"    vzeroupper\n"
"    pop r15\n"
"    pop r14\n"
"    pop r13\n"
"    pop r12\n"
"    pop rsi\n"
"    pop rdi\n"
"    pop rbx\n"
"    ret\n"
"\n"
"# ---------------------------------------------------------------------------\n"
"# void gjfft_invsqr_asm(const GjFftInvSqrArgs *a)\n"
"#   args offsets: crp 0, cip 8, partner 16, twr 24, twi 32, zr 40, zi 48, m 56\n"
"#   sequential output s; k=invOrder[s]; x1=S[k] at crp[s]; x2=S[M-k] at\n"
"#   crp[partner[s]] (ci sign flipped); twr/twi are exp(-2pi i k/N) in storage\n"
"#   order with twi=rni (baseline wi=-rni).  s=0 needs S[M] and is overwritten\n"
"#   by the caller's scalar special case.\n"
"# ---------------------------------------------------------------------------\n"
".weak gjfft_invsqr_asm\n"
"gjfft_invsqr_asm:\n"
"    push rbx\n"
"    push rdi\n"
"    push rsi\n"
"    push r12\n"
"    push r13\n"
"    push r14\n"
"    push r15\n"
"    sub rsp, 64\n"
"    vmovdqu ymmword ptr [rsp], ymm6\n"
"    vmovdqu ymmword ptr [rsp+32], ymm7\n"
"    mov rdi, qword ptr [rcx]        # crp base\n"
"    mov rsi, qword ptr [rcx+8]      # cip base\n"
"    mov r8,  qword ptr [rcx+16]     # partner cursor\n"
"    mov r9,  qword ptr [rcx+24]     # twr cursor\n"
"    mov r10, qword ptr [rcx+32]     # twi cursor\n"
"    mov r14, qword ptr [rcx+40]     # zr cursor\n"
"    mov r15, qword ptr [rcx+48]     # zi cursor\n"
"    mov rbx, qword ptr [rcx+56]     # m\n"
"    mov r12, rdi                    # crp cursor\n"
"    mov r13, rsi                    # cip cursor\n"
"    shr rbx, 2\n"
"    jz .Lis_done\n"
".Lis_loop:\n"
"    vmovupd ymm0, ymmword ptr [r12]         # x1r\n"
"    vmovupd ymm1, ymmword ptr [r13]         # x1i\n"
"\n"
"    movsxd rax, dword ptr [r8]\n"
"    vmovsd xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+4]\n"
"    vmovhpd xmm2, xmm2, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+8]\n"
"    vmovsd xmm4, qword ptr [rdi+rax*8]\n"
"    movsxd rax, dword ptr [r8+12]\n"
"    vmovhpd xmm4, xmm4, qword ptr [rdi+rax*8]\n"
"    vinsertf128 ymm2, ymm2, xmm4, 1          # x2r\n"
"\n"
"    movsxd rax, dword ptr [r8]\n"
"    vmovsd xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+4]\n"
"    vmovhpd xmm3, xmm3, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+8]\n"
"    vmovsd xmm5, qword ptr [rsi+rax*8]\n"
"    movsxd rax, dword ptr [r8+12]\n"
"    vmovhpd xmm5, xmm5, qword ptr [rsi+rax*8]\n"
"    vinsertf128 ymm3, ymm3, xmm5, 1          # cip[p]\n"
"\n"
"    vaddpd ymm4, ymm0, ymm2\n"
"    vmulpd ymm4, ymm4, ymmword ptr [rip+.Lfft_half]   # er\n"
"    vsubpd ymm5, ymm1, ymm3\n"
"    vmulpd ymm5, ymm5, ymmword ptr [rip+.Lfft_half]   # ei\n"
"    vsubpd ymm0, ymm0, ymm2\n"
"    vmulpd ymm0, ymm0, ymmword ptr [rip+.Lfft_half]   # dr\n"
"    vaddpd ymm1, ymm1, ymm3\n"
"    vmulpd ymm1, ymm1, ymmword ptr [rip+.Lfft_half]   # di\n"
"    vmovupd ymm2, ymmword ptr [r9]                    # wr\n"
"    vmovupd ymm3, ymmword ptr [r10]                   # twi = rni\n"
"    vmulpd ymm6, ymm1, ymm2                 # di*wr\n"
"    vmulpd ymm7, ymm0, ymm3                 # dr*twi\n"
"    vmulpd ymm0, ymm0, ymm2                 # dr*wr\n"
"    vmulpd ymm1, ymm1, ymm3                 # di*twi\n"
"    vaddpd ymm2, ymm0, ymm1                 # orr = dr*wr + di*twi\n"
"    vsubpd ymm3, ymm6, ymm7                 # oi = di*wr - dr*twi\n"
"    vsubpd ymm4, ymm4, ymm3                 # zr = er - oi\n"
"    vaddpd ymm5, ymm5, ymm2                 # zi = ei + orr\n"
"    vmovupd ymmword ptr [r14], ymm4\n"
"    vmovupd ymmword ptr [r15], ymm5\n"
"    add r12, 32\n"
"    add r13, 32\n"
"    add r8, 16\n"
"    add r9, 32\n"
"    add r10, 32\n"
"    add r14, 32\n"
"    add r15, 32\n"
"    dec rbx\n"
"    jnz .Lis_loop\n"
".Lis_done:\n"
"    vmovdqu ymm6, ymmword ptr [rsp]\n"
"    vmovdqu ymm7, ymmword ptr [rsp+32]\n"
"    add rsp, 64\n"
"    vzeroupper\n"
"    pop r15\n"
"    pop r14\n"
"    pop r13\n"
"    pop r12\n"
"    pop rsi\n"
"    pop rdi\n"
"    pop rbx\n"
"    ret\n"
"\n"
".balign 32\n"
".Lfft_half:\n"
"    .quad 0x3FE0000000000000\n"
"    .quad 0x3FE0000000000000\n"
"    .quad 0x3FE0000000000000\n"
"    .quad 0x3FE0000000000000\n"
);
#endif

#if MYRIAD_HAVE_FFT_AVX2
namespace gjfft {

// Split 64-bit limbs into b-bit digits. The largest convolution coefficient is
// roughly (2^b-1)^2 * min(digits_a, digits_b).  At N<=131072 keep <=2^49
// (verified exact on all-ones limbs for 17-bit N=65536); at N=262144 lower the
// bound to 2^48 because 25966 all-ones limbs with 16-bit chunks (max coeff
// 4.46e14) rounded wrongly against GMP in both fftMulRaw and fftSqrRaw.  2^48
// forces 15-bit there and was verified exact.
//
// 18-bit chunks are deliberately NOT in the candidate set: on maximal operands
// the double-precision FFT roundoff at 18 bits pushes near-zero cancellation
// coefficients across the rounding boundary (silent single-limb or high-half
// errors in both fftSqrRaw and fftMulRaw, e.g. all-ones squares at 1834/2302
// limbs and asymmetric ~4095x2049 products at N=32768).  The 17/16/15-bit bands
// keep enough headroom and are exercised by the regression suite.
// Pick the smallest N that satisfies that bound, preferring more bits on ties.
static const int kFftBits = 17;

static inline int fftChooseBits(size_t na, size_t nb) {
    int bestBits = kFftBits;
    size_t bestN = (size_t)-1;
    for (int b = 17; b >= 15; b--) {
        size_t da = (na * 64 + (size_t)b - 1) / (size_t)b;
        size_t db = (nb * 64 + (size_t)b - 1) / (size_t)b;
        size_t need = da + db - 1;
        size_t n = 1;
        while (n < need) n <<= 1;
        if (n > (size_t)::myriad::tuning::fftMaxN()) continue;
        u64 maxCoeff = (((u64)1 << b) - 1) * (((u64)1 << b) - 1) * (u64)(da < db ? da : db);
        u64 kMaxCoeff = (n >= (size_t)262144) ? ((u64)1 << 48) : ((u64)1 << 49);
        if (maxCoeff > kMaxCoeff) continue;
        if (n < bestN) { bestN = n; bestBits = b; }
    }
    return bestBits;
}

struct FftPlan {
    int n = 0, lg = 0;
    std::vector<int> order;       // natural frequency k -> storage index of DIF output
    std::vector<double> wr, wi;   // per-stage radix-4 twiddles (3*q entries per stage)
    std::vector<double> rnr, rni; // exp(-2*pi*i*k/n), k = 0 .. n/2-1
    std::vector<int> roff;
    std::vector<int> rlen;
};

static inline int rev4(int k, int m) {
    int r = 0;
    for (int i = 0; i < m; i++) { r = (r << 2) | (k & 3); k >>= 2; }
    return r;
}

static FftPlan makePlan(int n) {
    FftPlan p; p.n = n; p.lg = 0;
    while ((1 << p.lg) < n) p.lg++;
    p.order.resize((size_t)n);
    int m = p.lg / 2;
    if ((p.lg & 1) == 0) {
        for (int k = 0; k < n; k++) p.order[(size_t)k] = rev4(k, m);
    } else {
        int half = n >> 1;
        for (int k = 0; k < n; k++) {
            int b = k & 1, r = k >> 1;
            p.order[(size_t)k] = b * half + rev4(r, m);
        }
    }
    p.rnr.resize((size_t)n / 2); p.rni.resize((size_t)n / 2);
    const double kPi = 3.14159265358979323846264338327950288;
    for (int k = 0; k < n / 2; k++) {
        double a = -2.0 * kPi * (double)k / (double)n;
        p.rnr[(size_t)k] = std::cos(a);
        p.rni[(size_t)k] = std::sin(a);
    }
    std::vector<int> lens;
    if (p.lg & 1) lens.push_back(n);
    for (int len = n >> (p.lg & 1); len >= 4; len >>= 2) lens.push_back(len);
    p.rlen = lens;
    p.roff.resize(lens.size());
    size_t total = 0;
    for (size_t si = 0; si < lens.size(); si++) {
        int len = lens[si];
        if (len == n && (p.lg & 1)) { p.roff[si] = (int)total; total += (size_t)len / 2; }
        else { int q = len >> 2; p.roff[si] = (int)total; total += (size_t)3 * (size_t)q; }
    }
    p.wr.resize(total); p.wi.resize(total);
    for (size_t si = 0; si < lens.size(); si++) {
        int len = lens[si], off = p.roff[si];
        if (len == n && (p.lg & 1)) {
            int half = len >> 1;
            for (int j = 0; j < half; j++) {
                double a = -2.0 * kPi * (double)j / (double)len;
                p.wr[(size_t)off + (size_t)j] = std::cos(a);
                p.wi[(size_t)off + (size_t)j] = std::sin(a);
            }
        } else {
            int q = len >> 2;
            for (int t = 0; t < 3; t++) {
                for (int j = 0; j < q; j++) {
                    double a = -2.0 * kPi * (double)(t + 1) * (double)j / (double)len;
                    p.wr[(size_t)off + (size_t)t * (size_t)q + (size_t)j] = std::cos(a);
                    p.wi[(size_t)off + (size_t)t * (size_t)q + (size_t)j] = std::sin(a);
                }
            }
        }
    }
    return p;
}

// Plans are immutable after makePlan(), so cache one copy globally instead
// of one deque per thread. A lock is held only for the lookup/first build.
struct FftPlanCache {
    std::mutex mu;
    std::vector<std::unique_ptr<FftPlan> > plans;
};
static inline const FftPlan &getPlan(int n) {
    static FftPlanCache cache;
    std::lock_guard<std::mutex> lk(cache.mu);
    for (size_t i = 0; i < cache.plans.size(); i++)
        if (cache.plans[i]->n == n) return *cache.plans[i];
    cache.plans.push_back(std::unique_ptr<FftPlan>(new FftPlan(makePlan(n))));
    return *cache.plans.back();
}

// Complex multiply is inlined at each call site. A standalone helper taking
// __m256d by value spills its ymm parameters/out-result to stack slots under
// -O0; MinGW GCC 16.2.0 lowers those spills via vmovapd (32-aligned) onto
// 16-aligned slots, intermittently faulting with #GP (0xC0000005).

template<class F>
struct FftParCtx { const F *f; int total; int nTasks; };

template<class F>
static void fftParTaskFn(int idx, void *vp) {
    FftParCtx<F> *c = static_cast<FftParCtx<F> *>(vp);
    int lo = (int)((long long)c->total * idx / c->nTasks);
    int hi = (int)((long long)c->total * (idx + 1) / c->nTasks);
    if (lo < hi) (*c->f)(lo, hi);
}

// Run f(lo,hi) over disjoint subranges of [0,total). Routed through
// gjmul::spinPool(), whose busy flag guarantees a serial fallback when FFT is
// entered from inside an already-parallel CPU task (no nested-pool deadlock).
template<class F>
static inline void fftParForIf(bool enable, int total, const F &f) {
    if (total <= 0) return;
#if MYRIAD_DISABLE_PAR
    (void)enable;
    f(0, total);
#else
    if (!enable || total <= 1) { f(0, total); return; }
    int nTasks = total < 64 ? total : 64;
    if (nTasks <= 1) { f(0, total); return; }
    FftParCtx<F> ctx; ctx.f = &f; ctx.total = total; ctx.nTasks = nTasks;
    gjmul::spinPool().run(nTasks, &fftParTaskFn<F>, &ctx);
#endif
}

// AVX2 stage spans live in named target("avx2") functions: GCC 11 does not
// propagate a function's target attribute to a lambda's operator(), and the
// cloud soak build compiles without -mavx2 on the command line.
__attribute__((target("avx2")))
static void fft_dif_r2_span(std::vector<double> &re, std::vector<double> &im,
                            int half, int g0, int g1, const double *w, const double *wi) {
    for (int g = g0; g < g1; g++) {
        int j = g << 2;
        size_t b0 = (size_t)j;
        __m256d ur = _mm256_loadu_pd(&re[b0]), ui = _mm256_loadu_pd(&im[b0]);
        __m256d vr = _mm256_loadu_pd(&re[b0 + (size_t)half]), vi = _mm256_loadu_pd(&im[b0 + (size_t)half]);
        __m256d sr = _mm256_add_pd(ur, vr), si_ = _mm256_add_pd(ui, vi);
        __m256d dr = _mm256_sub_pd(ur, vr), di = _mm256_sub_pd(ui, vi);
        _mm256_storeu_pd(&re[b0], sr);
        _mm256_storeu_pd(&im[b0], si_);
        __m256d wr = _mm256_loadu_pd(w + j), wim = _mm256_loadu_pd(wi + j);
        __m256d orr = _mm256_sub_pd(_mm256_mul_pd(dr, wr), _mm256_mul_pd(di, wim));
        __m256d oi  = _mm256_add_pd(_mm256_mul_pd(dr, wim), _mm256_mul_pd(di, wr));
        _mm256_storeu_pd(&re[b0 + (size_t)half], orr);
        _mm256_storeu_pd(&im[b0 + (size_t)half], oi);
    }
}

__attribute__((target("avx2")))
static void fft_dif_r4_span(std::vector<double> &re, std::vector<double> &im,
                            int len, int q, int gpb, int g0, int g1,
                            const double *w1, const double *wi1, const double *w2, const double *wi2,
                            const double *w3, const double *wi3) {
    int blk = g0 / gpb;
    int jg = g0 - blk * gpb;
    int i = blk * len, j = jg << 2;
    for (long long g = g0; g < g1; g++) {
        size_t b0 = (size_t)i + (size_t)j;
        __m256d x0r = _mm256_loadu_pd(&re[b0]), x0i = _mm256_loadu_pd(&im[b0]);
        __m256d x1r = _mm256_loadu_pd(&re[b0 + (size_t)q]), x1i = _mm256_loadu_pd(&im[b0 + (size_t)q]);
        __m256d x2r = _mm256_loadu_pd(&re[b0 + (size_t)2 * (size_t)q]), x2i = _mm256_loadu_pd(&im[b0 + (size_t)2 * (size_t)q]);
        __m256d x3r = _mm256_loadu_pd(&re[b0 + (size_t)3 * (size_t)q]), x3i = _mm256_loadu_pd(&im[b0 + (size_t)3 * (size_t)q]);
        __m256d t0r = _mm256_add_pd(x0r, x2r), t0i = _mm256_add_pd(x0i, x2i);
        __m256d t1r = _mm256_sub_pd(x0r, x2r), t1i = _mm256_sub_pd(x0i, x2i);
        __m256d t2r = _mm256_add_pd(x1r, x3r), t2i = _mm256_add_pd(x1i, x3i);
        __m256d t3r = _mm256_sub_pd(x1r, x3r), t3i = _mm256_sub_pd(x1i, x3i);
        __m256d o0r = _mm256_add_pd(t0r, t2r), o0i = _mm256_add_pd(t0i, t2i);
        __m256d o2r = _mm256_sub_pd(t0r, t2r), o2i = _mm256_sub_pd(t0i, t2i);
        __m256d o1r = _mm256_add_pd(t1r, t3i), o1i = _mm256_sub_pd(t1i, t3r);
        __m256d o3r = _mm256_sub_pd(t1r, t3i), o3i = _mm256_add_pd(t1i, t3r);
        _mm256_storeu_pd(&re[b0], o0r); _mm256_storeu_pd(&im[b0], o0i);
        __m256d wr, wim, zr, zi;
        wr = _mm256_loadu_pd(w1 + j); wim = _mm256_loadu_pd(wi1 + j);
        zr = _mm256_sub_pd(_mm256_mul_pd(o1r, wr), _mm256_mul_pd(o1i, wim));
        zi = _mm256_add_pd(_mm256_mul_pd(o1r, wim), _mm256_mul_pd(o1i, wr));
        _mm256_storeu_pd(&re[b0 + (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)q], zi);
        wr = _mm256_loadu_pd(w2 + j); wim = _mm256_loadu_pd(wi2 + j);
        zr = _mm256_sub_pd(_mm256_mul_pd(o2r, wr), _mm256_mul_pd(o2i, wim));
        zi = _mm256_add_pd(_mm256_mul_pd(o2r, wim), _mm256_mul_pd(o2i, wr));
        _mm256_storeu_pd(&re[b0 + (size_t)2 * (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)2 * (size_t)q], zi);
        wr = _mm256_loadu_pd(w3 + j); wim = _mm256_loadu_pd(wi3 + j);
        zr = _mm256_sub_pd(_mm256_mul_pd(o3r, wr), _mm256_mul_pd(o3i, wim));
        zi = _mm256_add_pd(_mm256_mul_pd(o3r, wim), _mm256_mul_pd(o3i, wr));
        _mm256_storeu_pd(&re[b0 + (size_t)3 * (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)3 * (size_t)q], zi);
        j += 4;
        if (j == q) { j = 0; i += len; }
    }
}

__attribute__((target("avx2")))
static void fft_dit_r2_span(std::vector<double> &re, std::vector<double> &im,
                            int half, int g0, int g1, const double *w, const double *wi) {
    for (int g = g0; g < g1; g++) {
        int j = g << 2;
        size_t b0 = (size_t)j;
        __m256d ur = _mm256_loadu_pd(&re[b0]), ui = _mm256_loadu_pd(&im[b0]);
        __m256d vr = _mm256_loadu_pd(&re[b0 + (size_t)half]), vi = _mm256_loadu_pd(&im[b0 + (size_t)half]);
        __m256d wr = _mm256_loadu_pd(w + j), wim = _mm256_loadu_pd(wi + j);
        __m256d tr = _mm256_add_pd(_mm256_mul_pd(vr, wr), _mm256_mul_pd(vi, wim));
        __m256d ti = _mm256_sub_pd(_mm256_mul_pd(vi, wr), _mm256_mul_pd(vr, wim));
        _mm256_storeu_pd(&re[b0], _mm256_add_pd(ur, tr)); _mm256_storeu_pd(&im[b0], _mm256_add_pd(ui, ti));
        _mm256_storeu_pd(&re[b0 + (size_t)half], _mm256_sub_pd(ur, tr)); _mm256_storeu_pd(&im[b0 + (size_t)half], _mm256_sub_pd(ui, ti));
    }
}

__attribute__((target("avx2")))
static void fft_dit_r4_span(std::vector<double> &re, std::vector<double> &im,
                            int len, int q, int gpb, int g0, int g1,
                            const double *w1, const double *wi1, const double *w2, const double *wi2,
                            const double *w3, const double *wi3) {
    int blk = g0 / gpb;
    int jg = g0 - blk * gpb;
    int i = blk * len, j = jg << 2;
    for (long long g = g0; g < g1; g++) {
        size_t b0 = (size_t)i + (size_t)j;
        __m256d y0r = _mm256_loadu_pd(&re[b0]), y0i = _mm256_loadu_pd(&im[b0]);
        __m256d y1r = _mm256_loadu_pd(&re[b0 + (size_t)q]), y1i = _mm256_loadu_pd(&im[b0 + (size_t)q]);
        __m256d y2r = _mm256_loadu_pd(&re[b0 + (size_t)2 * (size_t)q]), y2i = _mm256_loadu_pd(&im[b0 + (size_t)2 * (size_t)q]);
        __m256d y3r = _mm256_loadu_pd(&re[b0 + (size_t)3 * (size_t)q]), y3i = _mm256_loadu_pd(&im[b0 + (size_t)3 * (size_t)q]);
        __m256d wr = _mm256_loadu_pd(w1 + j), wim = _mm256_loadu_pd(wi1 + j);
        __m256d z1r = _mm256_add_pd(_mm256_mul_pd(y1r, wr), _mm256_mul_pd(y1i, wim));
        __m256d z1i = _mm256_sub_pd(_mm256_mul_pd(y1i, wr), _mm256_mul_pd(y1r, wim));
        wr = _mm256_loadu_pd(w2 + j); wim = _mm256_loadu_pd(wi2 + j);
        __m256d z2r = _mm256_add_pd(_mm256_mul_pd(y2r, wr), _mm256_mul_pd(y2i, wim));
        __m256d z2i = _mm256_sub_pd(_mm256_mul_pd(y2i, wr), _mm256_mul_pd(y2r, wim));
        wr = _mm256_loadu_pd(w3 + j); wim = _mm256_loadu_pd(wi3 + j);
        __m256d z3r = _mm256_add_pd(_mm256_mul_pd(y3r, wr), _mm256_mul_pd(y3i, wim));
        __m256d z3i = _mm256_sub_pd(_mm256_mul_pd(y3i, wr), _mm256_mul_pd(y3r, wim));
        __m256d ar = _mm256_add_pd(y0r, z2r), ai = _mm256_add_pd(y0i, z2i);
        __m256d br = _mm256_sub_pd(y0r, z2r), bi = _mm256_sub_pd(y0i, z2i);
        __m256d cr = _mm256_add_pd(z1r, z3r), ci = _mm256_add_pd(z1i, z3i);
        __m256d dr = _mm256_sub_pd(z1r, z3r), di = _mm256_sub_pd(z1i, z3i);
        _mm256_storeu_pd(&re[b0], _mm256_add_pd(ar, cr)); _mm256_storeu_pd(&im[b0], _mm256_add_pd(ai, ci));
        _mm256_storeu_pd(&re[b0 + (size_t)q], _mm256_sub_pd(br, di)); _mm256_storeu_pd(&im[b0 + (size_t)q], _mm256_add_pd(bi, dr));
        _mm256_storeu_pd(&re[b0 + (size_t)2 * (size_t)q], _mm256_sub_pd(ar, cr)); _mm256_storeu_pd(&im[b0 + (size_t)2 * (size_t)q], _mm256_sub_pd(ai, ci));
        _mm256_storeu_pd(&re[b0 + (size_t)3 * (size_t)q], _mm256_add_pd(br, di)); _mm256_storeu_pd(&im[b0 + (size_t)3 * (size_t)q], _mm256_sub_pd(bi, dr));
        j += 4;
        if (j == q) { j = 0; i += len; }
    }
}

__attribute__((target("avx2")))
static void fft_dif_r4(std::vector<double> &re, std::vector<double> &im, int n, const FftPlan &p) {
    for (size_t si = 0; si < p.rlen.size(); si++) {
        int len = p.rlen[si], off = p.roff[si];
        if (len == n && (p.lg & 1)) {
            int half = len >> 1;
            const double *w = p.wr.data() + off, *wi = p.wi.data() + off;
            if (n >= 131072 && half >= 4 && (half & 3) == 0) {
                int gpb = half >> 2;
                fftParForIf(true, gpb, [&](int g0, int g1) {
                    fft_dif_r2_span(re, im, half, g0, g1, w, wi);
                });
                continue;
            }
            for (int i = 0; i < n; i += len) {
                int j = 0;
                for (; j + 4 <= half; j += 4) {
                    __m256d ur = _mm256_loadu_pd(&re[(size_t)i + (size_t)j]);
                    __m256d ui = _mm256_loadu_pd(&im[(size_t)i + (size_t)j]);
                    __m256d vr = _mm256_loadu_pd(&re[(size_t)i + (size_t)j + (size_t)half]);
                    __m256d vi = _mm256_loadu_pd(&im[(size_t)i + (size_t)j + (size_t)half]);
                    __m256d sr = _mm256_add_pd(ur, vr), si_ = _mm256_add_pd(ui, vi);
                    __m256d dr = _mm256_sub_pd(ur, vr), di = _mm256_sub_pd(ui, vi);
                    _mm256_storeu_pd(&re[(size_t)i + (size_t)j], sr);
                    _mm256_storeu_pd(&im[(size_t)i + (size_t)j], si_);
                    __m256d wr = _mm256_loadu_pd(w + j), wim = _mm256_loadu_pd(wi + j);
                    __m256d orr = _mm256_sub_pd(_mm256_mul_pd(dr, wr), _mm256_mul_pd(di, wim));
                    __m256d oi  = _mm256_add_pd(_mm256_mul_pd(dr, wim), _mm256_mul_pd(di, wr));
                    _mm256_storeu_pd(&re[(size_t)i + (size_t)j + (size_t)half], orr);
                    _mm256_storeu_pd(&im[(size_t)i + (size_t)j + (size_t)half], oi);
                }
                for (; j < half; j++) {
                    double ur = re[(size_t)i + (size_t)j], ui = im[(size_t)i + (size_t)j];
                    double vr = re[(size_t)i + (size_t)j + (size_t)half], vi = im[(size_t)i + (size_t)j + (size_t)half];
                    double sr = ur + vr, si_ = ui + vi, dr = ur - vr, di = ui - vi;
                    double wr = w[j], wim = wi[j];
                    re[(size_t)i + (size_t)j] = sr; im[(size_t)i + (size_t)j] = si_;
                    re[(size_t)i + (size_t)j + (size_t)half] = dr * wr - di * wim;
                    im[(size_t)i + (size_t)j + (size_t)half] = dr * wim + di * wr;
                }
            }
            continue;
        }
        int q = len >> 2;
        const double *w1 = p.wr.data() + off, *wi1 = p.wi.data() + off;
        const double *w2 = w1 + q, *wi2 = wi1 + q, *w3 = w2 + q, *wi3 = wi2 + q;
        if (n >= 131072 && len >= 1024 && q >= 4 && (q & 3) == 0) {
            int gpb = q >> 2, nb = n / len, total = nb * gpb;
            fftParForIf(true, total, [&](int g0, int g1) {
                if (g0 >= g1) return;
                fft_dif_r4_span(re, im, len, q, gpb, g0, g1, w1, wi1, w2, wi2, w3, wi3);
            });
            continue;
        }
        for (int i = 0; i < n; i += len) {
            int j = 0;
            for (; j + 4 <= q; j += 4) {
                size_t b0 = (size_t)i + (size_t)j;
                __m256d x0r = _mm256_loadu_pd(&re[b0]), x0i = _mm256_loadu_pd(&im[b0]);
                __m256d x1r = _mm256_loadu_pd(&re[b0 + (size_t)q]), x1i = _mm256_loadu_pd(&im[b0 + (size_t)q]);
                __m256d x2r = _mm256_loadu_pd(&re[b0 + (size_t)2 * (size_t)q]), x2i = _mm256_loadu_pd(&im[b0 + (size_t)2 * (size_t)q]);
                __m256d x3r = _mm256_loadu_pd(&re[b0 + (size_t)3 * (size_t)q]), x3i = _mm256_loadu_pd(&im[b0 + (size_t)3 * (size_t)q]);
                __m256d t0r = _mm256_add_pd(x0r, x2r), t0i = _mm256_add_pd(x0i, x2i);
                __m256d t1r = _mm256_sub_pd(x0r, x2r), t1i = _mm256_sub_pd(x0i, x2i);
                __m256d t2r = _mm256_add_pd(x1r, x3r), t2i = _mm256_add_pd(x1i, x3i);
                __m256d t3r = _mm256_sub_pd(x1r, x3r), t3i = _mm256_sub_pd(x1i, x3i);
                __m256d o0r = _mm256_add_pd(t0r, t2r), o0i = _mm256_add_pd(t0i, t2i);
                __m256d o2r = _mm256_sub_pd(t0r, t2r), o2i = _mm256_sub_pd(t0i, t2i);
                __m256d o1r = _mm256_add_pd(t1r, t3i), o1i = _mm256_sub_pd(t1i, t3r);
                __m256d o3r = _mm256_sub_pd(t1r, t3i), o3i = _mm256_add_pd(t1i, t3r);
                _mm256_storeu_pd(&re[b0], o0r); _mm256_storeu_pd(&im[b0], o0i);
                __m256d wr, wim, zr, zi;
                wr = _mm256_loadu_pd(w1 + j); wim = _mm256_loadu_pd(wi1 + j);
                zr = _mm256_sub_pd(_mm256_mul_pd(o1r, wr), _mm256_mul_pd(o1i, wim));
                zi = _mm256_add_pd(_mm256_mul_pd(o1r, wim), _mm256_mul_pd(o1i, wr));
                _mm256_storeu_pd(&re[b0 + (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)q], zi);
                wr = _mm256_loadu_pd(w2 + j); wim = _mm256_loadu_pd(wi2 + j);
                zr = _mm256_sub_pd(_mm256_mul_pd(o2r, wr), _mm256_mul_pd(o2i, wim));
                zi = _mm256_add_pd(_mm256_mul_pd(o2r, wim), _mm256_mul_pd(o2i, wr));
                _mm256_storeu_pd(&re[b0 + (size_t)2 * (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)2 * (size_t)q], zi);
                wr = _mm256_loadu_pd(w3 + j); wim = _mm256_loadu_pd(wi3 + j);
                zr = _mm256_sub_pd(_mm256_mul_pd(o3r, wr), _mm256_mul_pd(o3i, wim));
                zi = _mm256_add_pd(_mm256_mul_pd(o3r, wim), _mm256_mul_pd(o3i, wr));
                _mm256_storeu_pd(&re[b0 + (size_t)3 * (size_t)q], zr); _mm256_storeu_pd(&im[b0 + (size_t)3 * (size_t)q], zi);
            }
            for (; j < q; j++) {
                size_t b0 = (size_t)i + (size_t)j;
                double x0r = re[b0], x0i = im[b0];
                double x1r = re[b0 + (size_t)q], x1i = im[b0 + (size_t)q];
                double x2r = re[b0 + (size_t)2 * (size_t)q], x2i = im[b0 + (size_t)2 * (size_t)q];
                double x3r = re[b0 + (size_t)3 * (size_t)q], x3i = im[b0 + (size_t)3 * (size_t)q];
                double t0r = x0r + x2r, t0i = x0i + x2i, t1r = x0r - x2r, t1i = x0i - x2i;
                double t2r = x1r + x3r, t2i = x1i + x3i, t3r = x1r - x3r, t3i = x1i - x3i;
                double o0r = t0r + t2r, o0i = t0i + t2i, o2r = t0r - t2r, o2i = t0i - t2i;
                double o1r = t1r + t3i, o1i = t1i - t3r, o3r = t1r - t3i, o3i = t1i + t3r;
                re[b0] = o0r; im[b0] = o0i;
                double wr = w1[j], wim = wi1[j];
                re[b0 + (size_t)q] = o1r * wr - o1i * wim; im[b0 + (size_t)q] = o1r * wim + o1i * wr;
                wr = w2[j]; wim = wi2[j];
                re[b0 + (size_t)2 * (size_t)q] = o2r * wr - o2i * wim; im[b0 + (size_t)2 * (size_t)q] = o2r * wim + o2i * wr;
                wr = w3[j]; wim = wi3[j];
                re[b0 + (size_t)3 * (size_t)q] = o3r * wr - o3i * wim; im[b0 + (size_t)3 * (size_t)q] = o3r * wim + o3i * wr;
            }
        }
    }
}

__attribute__((target("avx2")))
static void fft_dit_r4_inv(std::vector<double> &re, std::vector<double> &im, int n, const FftPlan &p) {
    for (size_t si = p.rlen.size(); si-- > 0;) {
        int len = p.rlen[si], off = p.roff[si];
        if (len == n && (p.lg & 1)) {
            int half = len >> 1;
            const double *w = p.wr.data() + off, *wi = p.wi.data() + off;
            if (n >= 131072 && half >= 4 && (half & 3) == 0) {
                int gpb = half >> 2;
                fftParForIf(true, gpb, [&](int g0, int g1) {
                    fft_dit_r2_span(re, im, half, g0, g1, w, wi);
                });
                continue;
            }
            for (int i = 0; i < n; i += len) {
                int j = 0;
                for (; j + 4 <= half; j += 4) {
                    size_t b0 = (size_t)i + (size_t)j;
                    __m256d ur = _mm256_loadu_pd(&re[b0]), ui = _mm256_loadu_pd(&im[b0]);
                    __m256d vr = _mm256_loadu_pd(&re[b0 + (size_t)half]), vi = _mm256_loadu_pd(&im[b0 + (size_t)half]);
                    __m256d wr = _mm256_loadu_pd(w + j), wim = _mm256_loadu_pd(wi + j);
                    __m256d tr = _mm256_add_pd(_mm256_mul_pd(vr, wr), _mm256_mul_pd(vi, wim));
                    __m256d ti = _mm256_sub_pd(_mm256_mul_pd(vi, wr), _mm256_mul_pd(vr, wim));
                    _mm256_storeu_pd(&re[b0], _mm256_add_pd(ur, tr)); _mm256_storeu_pd(&im[b0], _mm256_add_pd(ui, ti));
                    _mm256_storeu_pd(&re[b0 + (size_t)half], _mm256_sub_pd(ur, tr)); _mm256_storeu_pd(&im[b0 + (size_t)half], _mm256_sub_pd(ui, ti));
                }
                for (; j < half; j++) {
                    size_t b0 = (size_t)i + (size_t)j;
                    double ur = re[b0], ui = im[b0], vr = re[b0 + (size_t)half], vi = im[b0 + (size_t)half];
                    double wr = w[j], wim = wi[j], tr = vr * wr + vi * wim, ti = vi * wr - vr * wim;
                    re[b0] = ur + tr; im[b0] = ui + ti;
                    re[b0 + (size_t)half] = ur - tr; im[b0 + (size_t)half] = ui - ti;
                }
            }
            continue;
        }
        int q = len >> 2;
        const double *w1 = p.wr.data() + off, *wi1 = p.wi.data() + off;
        const double *w2 = w1 + q, *wi2 = wi1 + q, *w3 = w2 + q, *wi3 = wi2 + q;
        if (n >= 131072 && len >= 1024 && q >= 4 && (q & 3) == 0) {
            int gpb = q >> 2, nb = n / len, total = nb * gpb;
            fftParForIf(true, total, [&](int g0, int g1) {
                if (g0 >= g1) return;
                fft_dit_r4_span(re, im, len, q, gpb, g0, g1, w1, wi1, w2, wi2, w3, wi3);
            });
            continue;
        }
        for (int i = 0; i < n; i += len) {
            int j = 0;
            for (; j + 4 <= q; j += 4) {
                size_t b0 = (size_t)i + (size_t)j;
                __m256d y0r = _mm256_loadu_pd(&re[b0]), y0i = _mm256_loadu_pd(&im[b0]);
                __m256d y1r = _mm256_loadu_pd(&re[b0 + (size_t)q]), y1i = _mm256_loadu_pd(&im[b0 + (size_t)q]);
                __m256d y2r = _mm256_loadu_pd(&re[b0 + (size_t)2 * (size_t)q]), y2i = _mm256_loadu_pd(&im[b0 + (size_t)2 * (size_t)q]);
                __m256d y3r = _mm256_loadu_pd(&re[b0 + (size_t)3 * (size_t)q]), y3i = _mm256_loadu_pd(&im[b0 + (size_t)3 * (size_t)q]);
                __m256d wr = _mm256_loadu_pd(w1 + j), wim = _mm256_loadu_pd(wi1 + j);
                __m256d z1r = _mm256_add_pd(_mm256_mul_pd(y1r, wr), _mm256_mul_pd(y1i, wim));
                __m256d z1i = _mm256_sub_pd(_mm256_mul_pd(y1i, wr), _mm256_mul_pd(y1r, wim));
                wr = _mm256_loadu_pd(w2 + j); wim = _mm256_loadu_pd(wi2 + j);
                __m256d z2r = _mm256_add_pd(_mm256_mul_pd(y2r, wr), _mm256_mul_pd(y2i, wim));
                __m256d z2i = _mm256_sub_pd(_mm256_mul_pd(y2i, wr), _mm256_mul_pd(y2r, wim));
                wr = _mm256_loadu_pd(w3 + j); wim = _mm256_loadu_pd(wi3 + j);
                __m256d z3r = _mm256_add_pd(_mm256_mul_pd(y3r, wr), _mm256_mul_pd(y3i, wim));
                __m256d z3i = _mm256_sub_pd(_mm256_mul_pd(y3i, wr), _mm256_mul_pd(y3r, wim));
                __m256d ar = _mm256_add_pd(y0r, z2r), ai = _mm256_add_pd(y0i, z2i);
                __m256d br = _mm256_sub_pd(y0r, z2r), bi = _mm256_sub_pd(y0i, z2i);
                __m256d cr = _mm256_add_pd(z1r, z3r), ci = _mm256_add_pd(z1i, z3i);
                __m256d dr = _mm256_sub_pd(z1r, z3r), di = _mm256_sub_pd(z1i, z3i);
                _mm256_storeu_pd(&re[b0], _mm256_add_pd(ar, cr)); _mm256_storeu_pd(&im[b0], _mm256_add_pd(ai, ci));
                _mm256_storeu_pd(&re[b0 + (size_t)q], _mm256_sub_pd(br, di)); _mm256_storeu_pd(&im[b0 + (size_t)q], _mm256_add_pd(bi, dr));
                _mm256_storeu_pd(&re[b0 + (size_t)2 * (size_t)q], _mm256_sub_pd(ar, cr)); _mm256_storeu_pd(&im[b0 + (size_t)2 * (size_t)q], _mm256_sub_pd(ai, ci));
                _mm256_storeu_pd(&re[b0 + (size_t)3 * (size_t)q], _mm256_add_pd(br, di)); _mm256_storeu_pd(&im[b0 + (size_t)3 * (size_t)q], _mm256_sub_pd(bi, dr));
            }
            for (; j < q; j++) {
                size_t b0 = (size_t)i + (size_t)j;
                double y0r = re[b0], y0i = im[b0], y1r = re[b0 + (size_t)q], y1i = im[b0 + (size_t)q];
                double y2r = re[b0 + (size_t)2 * (size_t)q], y2i = im[b0 + (size_t)2 * (size_t)q];
                double y3r = re[b0 + (size_t)3 * (size_t)q], y3i = im[b0 + (size_t)3 * (size_t)q];
                double wr = w1[j], wim = wi1[j];
                double z1r = y1r * wr + y1i * wim, z1i = y1i * wr - y1r * wim;
                wr = w2[j]; wim = wi2[j];
                double z2r = y2r * wr + y2i * wim, z2i = y2i * wr - y2r * wim;
                wr = w3[j]; wim = wi3[j];
                double z3r = y3r * wr + y3i * wim, z3i = y3i * wr - y3r * wim;
                double ar = y0r + z2r, ai = y0i + z2i, br = y0r - z2r, bi = y0i - z2i;
                double cr = z1r + z3r, ci = z1i + z3i, dr = z1r - z3r, di = z1i - z3i;
                re[b0] = ar + cr; im[b0] = ai + ci;
                re[b0 + (size_t)q] = br - di; im[b0 + (size_t)q] = bi + dr;
                re[b0 + (size_t)2 * (size_t)q] = ar - cr; im[b0 + (size_t)2 * (size_t)q] = ai - ci;
                re[b0 + (size_t)3 * (size_t)q] = br + di; im[b0 + (size_t)3 * (size_t)q] = bi - dr;
            }
        }
    }
}

struct FftWork {
    int N = 0, M = 0;
    std::vector<double> ca, cb, re, im, cr, ci, zr, zi;
    std::vector<long long> coeff;
    std::vector<u64> limbs;
};
#if GJ_WIN64_GNU_ASM
struct GjFftMulPointArgs { const double *re; const double *im; double *cr; double *ci; const int *partner; const int *pos; long long n; };
struct GjFftInvSeqArgs  { const double *cr; const double *ci; const double *twr; const double *twi; double *zr; double *zi; long long m; };
struct GjFftSqrPointArgs{ const double *re; const double *im; double *crp; double *cip; const int *partner; const double *twr; const double *twi; long long m; };
struct GjFftInvSqrArgs  { const double *crp; const double *cip; const int *partner; const double *twr; const double *twi; double *zr; double *zi; long long m; };
extern "C" {
void gjfft_point_mul_asm(const GjFftMulPointArgs *a);
void gjfft_invmul_seq_asm(const GjFftInvSeqArgs *a);
void gjfft_point_sqr_asm(const GjFftSqrPointArgs *a);
void gjfft_invsqr_asm(const GjFftInvSqrArgs *a);
}
#endif

// Workspace pool: at most a bounded number of idle workspaces are kept for
// reuse, shared across threads. Previously every thread that ever called FFT
// retained its own ~48*N bytes (1.6 MB at N=32768, ~13 MB at N=262144).
struct FftWorkPool {
    std::mutex mu;
    std::vector<FftWork *> idle;
    size_t idleBytes = 0;
    ~FftWorkPool() { for (size_t i = 0; i < idle.size(); i++) delete idle[i]; }
};
static inline FftWorkPool &fftWorkPool() { static FftWorkPool *p = new FftWorkPool(); return *p; }
static inline size_t fftWorkBytes(const FftWork &w) {
    return (w.ca.capacity() + w.cb.capacity() + w.re.capacity() + w.im.capacity() +
            w.cr.capacity() + w.ci.capacity() + w.zr.capacity() + w.zi.capacity()) * sizeof(double) +
           w.coeff.capacity() * sizeof(long long) + w.limbs.capacity() * sizeof(u64);
}
static inline FftWork *fftWorkAcquire() {
    FftWorkPool &p = fftWorkPool();
    std::lock_guard<std::mutex> lk(p.mu);
    if (!p.idle.empty()) {
        FftWork *w = p.idle.back();
        p.idle.pop_back();
        p.idleBytes -= fftWorkBytes(*w);
        return w;
    }
    return new FftWork();
}
static inline void fftWorkRelease(FftWork *w) {
    FftWorkPool &p = fftWorkPool();
    size_t b = fftWorkBytes(*w);
    const size_t kIdleCap = (size_t)32 << 20;
    std::lock_guard<std::mutex> lk(p.mu);
    if (!p.idle.empty() && p.idleBytes + b > kIdleCap) { delete w; return; }
    p.idle.push_back(w);
    p.idleBytes += b;
    while (p.idle.size() > 1 && p.idleBytes > kIdleCap) {
        FftWork *v = p.idle.back();
        p.idle.pop_back();
        p.idleBytes -= fftWorkBytes(*v);
        delete v;
    }
}
struct FftWorkHold {
    FftWork *w;
    FftWorkHold() : w(fftWorkAcquire()) {}
    ~FftWorkHold() { fftWorkRelease(w); }
};
#if GJ_WIN64_GNU_ASM
static inline bool fftAsmUse(int n) {
    int M = n / 2;
    return gjcpu::hasAvx2() && n >= 8192 && n < 262144 && M >= 4 && (M & 3) == 0;
}
// Plan-size keyed persistent tables for the hand-written AVX2 kernels: storage
// order partner maps, destination map, and storage-ordered twiddles.  Kept
// outside FftWork so alternating FFT sizes do not rebuild them on every call.
struct FftPrep {
    int n = 0;
    std::vector<int> invM, partnerM, partnerN, pos;
    std::vector<double> twrP, twiP;
};
struct FftPrepCache {
    std::mutex mu;
    std::vector<FftPrep *> items;
    ~FftPrepCache() { for (size_t i = 0; i < items.size(); i++) delete items[i]; }
};
static inline const FftPrep &fftGetPrep(int n) {
    static FftPrepCache cache;
    std::lock_guard<std::mutex> lk(cache.mu);
    for (size_t i = 0; i < cache.items.size(); i++)
        if (cache.items[i]->n == n) return *cache.items[i];
    FftPrep *q = new FftPrep();
    q->n = n;
    int M = n / 2;
    const FftPlan &p = getPlan(n);
    const FftPlan &pm = getPlan(M);
    q->invM.assign((size_t)M, 0);
    for (int k = 0; k < M; k++) q->invM[(size_t)pm.order[(size_t)k]] = k;
    q->partnerM.resize((size_t)M);
    for (int s = 0; s < M; s++)
        q->partnerM[(size_t)s] = pm.order[(size_t)((M - q->invM[(size_t)s]) % M)];
    std::vector<int> invN((size_t)n, 0);
    for (int k = 0; k < n; k++) invN[(size_t)p.order[(size_t)k]] = k;
    q->partnerN.resize((size_t)n);
    q->pos.resize((size_t)n);
    for (int j = 0; j < n; j++) {
        int k = invN[(size_t)j];
        q->partnerN[(size_t)j] = p.order[(size_t)((n - k) % n)];
        if (k < M) q->pos[(size_t)j] = pm.order[(size_t)k];
        else q->pos[(size_t)j] = M + pm.order[(size_t)(k - M)];
    }
    q->twrP.resize((size_t)M);
    q->twiP.resize((size_t)M);
    for (int s = 0; s < M; s++) {
        int k = q->invM[(size_t)s];
        q->twrP[(size_t)s] = p.rnr[(size_t)k];
        q->twiP[(size_t)s] = p.rni[(size_t)k];
    }
    cache.items.push_back(q);
    return *q;
}
#endif

static void limbsToChunks(const u64 *d, size_t n, std::vector<double> &out, int bits) {
    if (n == 0) { out.clear(); return; }
    size_t cnt = (n * 64 + (size_t)bits - 1) / (size_t)bits;
    out.resize(cnt);
#if !MYRIAD_DISABLE_PAR
    // At N=262144 (15-bit digits, ~72k..111k chunks) convert independent
    // lcm(64,bits)-aligned limb blocks in parallel.  Every full block emits an
    // exact whole number of chunks, so the packed bit stream never crosses a
    // block boundary and the indexed writes stay disjoint.
    if (cnt >= 48000) {
        const int blockLimbs = (bits == 15) ? 15 : (bits == 16) ? 1 : (bits == 17) ? 17 : (bits == 18) ? 9 : 0;
        if (blockLimbs > 0) {
            const size_t chunksPerBlock = (size_t)blockLimbs * 64u / (size_t)bits;
            const size_t nblocks = (n + (size_t)blockLimbs - 1) / (size_t)blockLimbs;
            const u64 mask = ((u64)1 << bits) - 1;
            fftParForIf(true, (int)nblocks, [&](int b0, int b1) {
                for (int bi = b0; bi < b1; bi++) {
                    size_t b = (size_t)bi;
                    size_t limb0 = b * (size_t)blockLimbs;
                    size_t limbs = n - limb0;
                    if (limbs > (size_t)blockLimbs) limbs = (size_t)blockLimbs;
                    const u64 *p = d + limb0;
                    size_t oi = b * chunksPerBlock;
                    __uint128_t buf = 0;
                    int nb = 0;
                    for (size_t i = 0; i < limbs; i++) {
                        buf |= (__uint128_t)p[i] << nb;
                        nb += 64;
                        while (nb >= bits) {
                            out[oi++] = (double)(u64)(buf & mask);
                            buf >>= bits;
                            nb -= bits;
                        }
                    }
                    if (nb > 0) out[oi++] = (double)(u64)(buf & mask);
                }
            });
            return;
        }
    }
#endif
    const u64 mask = ((u64)1 << bits) - 1;
    __uint128_t buf = 0;
    int nb = 0;
    size_t oi = 0;
    for (size_t i = 0; i < n; i++) {
        buf |= (__uint128_t)d[i] << nb;
        nb += 64;
        while (nb >= bits) {
            out[oi++] = (double)(u64)(buf & mask);
            buf >>= bits;
            nb -= bits;
        }
    }
    if (nb > 0) out[oi++] = (double)(u64)(buf & mask);
}

// Pack a limb stream straight into one FFT plane (real or imag).  Same digit
// bitstream as limbsToChunks, but writes the plane directly and zero-fills the
// tail up to N, removing the intermediate chunk vector's write+read pass.
static void limbsToPlane(const u64 *d, size_t n, std::vector<double> &out, int bits, size_t N) {
    if (n == 0) { out.assign(N, 0.0); return; }
    size_t cnt = (n * 64 + (size_t)bits - 1) / (size_t)bits;
    out.resize(N);
    (void)cnt;
#if !MYRIAD_DISABLE_PAR
    if (cnt >= 48000) {
        const int blockLimbs = (bits == 15) ? 15 : (bits == 16) ? 1 : (bits == 17) ? 17 : (bits == 18) ? 9 : 0;
        if (blockLimbs > 0) {
            const size_t chunksPerBlock = (size_t)blockLimbs * 64u / (size_t)bits;
            const size_t nblocks = (n + (size_t)blockLimbs - 1) / (size_t)blockLimbs;
            const u64 mask = ((u64)1 << bits) - 1;
            fftParForIf(true, (int)nblocks, [&](int b0, int b1) {
                for (int bi = b0; bi < b1; bi++) {
                    size_t b = (size_t)bi;
                    size_t limb0 = b * (size_t)blockLimbs;
                    size_t limbs = n - limb0;
                    if (limbs > (size_t)blockLimbs) limbs = (size_t)blockLimbs;
                    const u64 *p = d + limb0;
                    size_t oi = b * chunksPerBlock;
                    __uint128_t buf = 0;
                    int nb = 0;
                    for (size_t i = 0; i < limbs; i++) {
                        buf |= (__uint128_t)p[i] << nb;
                        nb += 64;
                        while (nb >= bits) {
                            out[oi++] = (double)(u64)(buf & mask);
                            buf >>= bits;
                            nb -= bits;
                        }
                    }
                    if (nb > 0) out[oi++] = (double)(u64)(buf & mask);
                }
            });
            for (size_t i = cnt; i < N; i++) out[i] = 0.0;
            return;
        }
    }
#endif
    const u64 mask = ((u64)1 << bits) - 1;
    __uint128_t buf = 0;
    int nb = 0;
    size_t oi = 0;
    for (size_t i = 0; i < n; i++) {
        buf |= (__uint128_t)d[i] << nb;
        nb += 64;
        while (nb >= bits) {
            out[oi++] = (double)(u64)(buf & mask);
            buf >>= bits;
            nb -= bits;
        }
    }
    if (nb > 0) out[oi++] = (double)(u64)(buf & mask);
    for (size_t i = oi; i < N; i++) out[i] = 0.0;
}

// Square-only packer: emit digits interleaved into z[k]=a[2k]+i*a[2k+1],
// writing the real and imag planes directly (tail zero-filled to M).
static void limbsToPlanesPair(const u64 *d, size_t n, std::vector<double> &re,
                              std::vector<double> &im, int bits, size_t M) {
    if (n == 0) { re.assign(M, 0.0); im.assign(M, 0.0); return; }
    re.resize(M); im.resize(M);
    const u64 mask = ((u64)1 << bits) - 1;
    __uint128_t buf = 0;
    int nb = 0;
    size_t k = 0;
    bool odd = false;
    auto emit = [&](double v) {
        if (!odd) { re[k] = v; odd = true; }
        else { im[k] = v; k++; odd = false; }
    };
    for (size_t i = 0; i < n; i++) {
        buf |= (__uint128_t)d[i] << nb;
        nb += 64;
        while (nb >= bits) {
            emit((double)(u64)(buf & mask));
            buf >>= bits;
            nb -= bits;
        }
    }
    if (nb > 0) emit((double)(u64)(buf & mask));
    if (odd) im[k] = 0.0; // odd digit count: trailing imag slot is zero
    for (size_t i = k + (odd ? 1 : 0); i < M; i++) { re[i] = 0.0; im[i] = 0.0; }
}

static void chunksToLimbs(const long long *c, size_t cnt, std::vector<u64> &out, int bits) {
    if (cnt == 0) { out.clear(); return; }
    size_t maxL = (cnt * (size_t)bits + 63) / 64;
    out.resize(maxL);
#if !MYRIAD_DISABLE_PAR
    // Convolution coefficients c[i] are up to ~2^49, so adjacent chunks carry
    // into each other; a per-limb decode is NOT valid.  Split into
    // lcm(64,bits)-bit blocks instead: each block's low blockLimbs limbs are
    // independent and computed in parallel, with only a small overflow
    // (blockCarry, <2^34) propagated sequentially between blocks.
    if (cnt >= 48000) {
        const int blockLimbs = (bits == 15) ? 15 : (bits == 16) ? 1 : (bits == 17) ? 17 : (bits == 18) ? 9 : 0;
        if (blockLimbs > 0) {
            const size_t chunksPerBlock = (size_t)blockLimbs * 64u / (size_t)bits;
            const size_t nblocks = (cnt + chunksPerBlock - 1) / chunksPerBlock;
            const size_t totalL = nblocks * (size_t)blockLimbs;
            out.resize(totalL);
            std::vector<u64> blockCarry(nblocks);
            fftParForIf(true, (int)nblocks, [&](int b0, int b1) {
                for (int bi = b0; bi < b1; bi++) {
                    size_t b = (size_t)bi;
                    size_t i0 = b * chunksPerBlock;
                    size_t len = cnt - i0;
                    if (len > chunksPerBlock) len = chunksPerBlock;
                    __uint128_t acc = 0;
                    int nb = 0;
                    size_t base = b * (size_t)blockLimbs;
                    size_t end = base + (size_t)blockLimbs;
                    size_t oi = base;
                    for (size_t j = 0; j < len; j++) {
                        long long cv = c[i0 + j];
                        // True convolution coefficients are non-negative;
                        // FFT rounding can leave a tiny negative (typically -1
                        // at a zero top coefficient), which must clamp to 0
                        // instead of wrapping to ~2^64.
                        acc += (__uint128_t)(cv > 0 ? (u64)cv : 0) << nb;
                        nb += bits;
                        while (nb >= 64) {
                            out[oi++] = (u64)acc;
                            acc >>= 64;
                            nb -= 64;
                        }
                    }
                    while (oi < end) { out[oi++] = (u64)acc; acc >>= 64; }
                    blockCarry[b] = (u64)acc;
                }
            });
            u64 cin = 0;
            for (size_t b = 0; b < nblocks; b++) {
                size_t base = b * (size_t)blockLimbs;
                u64 add = cin;
                for (int l = 0; l < blockLimbs && add; l++) {
                    __uint128_t s = (__uint128_t)out[base + (size_t)l] + add;
                    out[base + (size_t)l] = (u64)s;
                    add = (u64)(s >> 64);
                }
                cin = blockCarry[b] + add;
            }
            if (cin) out.push_back(cin);
            size_t L = out.size();
            while (L > 1 && out[L - 1] == 0) L--;
            out.resize(L);
            return;
        }
    }
#endif
    __uint128_t acc = 0;
    int nb = 0;
    size_t oi = 0;
    for (size_t i = 0; i < cnt; i++) {
        long long cv = c[i];
        acc += (__uint128_t)(cv > 0 ? (u64)cv : 0) << nb;
        nb += bits;
        while (nb >= 64) {
            out[oi++] = (u64)acc;
            acc >>= 64;
            nb -= 64;
        }
    }
    while (acc) { out[oi++] = (u64)acc; acc >>= 64; }
    out.resize(oi);
    while (out.size() > 1 && out.back() == 0) out.pop_back();
}

__attribute__((target("avx2")))
static void roundInterleaved(const double *er, const double *oi, double scale,
                             long long *dst, size_t pairs) {
    const __m256d scalev = _mm256_set1_pd(scale);
    const __m256d magic = _mm256_set1_pd(6755399441055744.0);
    const __m256i off = _mm256_set1_epi64x(0x4338000000000000LL);
    size_t i = 0;
    for (; i + 4 <= pairs; i += 4) {
        __m256d ve = _mm256_add_pd(_mm256_mul_pd(_mm256_loadu_pd(er + i), scalev), magic);
        __m256d vo = _mm256_add_pd(_mm256_mul_pd(_mm256_loadu_pd(oi + i), scalev), magic);
        __m256i e = _mm256_sub_epi64(_mm256_castpd_si256(ve), off);
        __m256i o = _mm256_sub_epi64(_mm256_castpd_si256(vo), off);
        __m256i lo = _mm256_unpacklo_epi64(e, o), hi = _mm256_unpackhi_epi64(e, o);
        _mm256_storeu_si256((__m256i *)(dst + 2 * i), _mm256_permute2x128_si256(lo, hi, 0x20));
        _mm256_storeu_si256((__m256i *)(dst + 2 * i + 4), _mm256_permute2x128_si256(lo, hi, 0x31));
    }
    for (; i < pairs; i++) {
        dst[2 * i] = std::llround(er[i] * scale);
        dst[2 * i + 1] = std::llround(oi[i] * scale);
    }
}

// Single-thread calibrated cost model (i5-12600KF, pinned CPU, MYRIAD_DISABLE_PAR=1):
// General FFT ~160us at N=16384, ~320us at N=32768, ~760us at N=65536,
// ~2300us at N=131072, ~5600us at N=262144; square FFT has its own table
// below (it uses an M-point forward instead of an N-point forward).
// Toom fallback model fitted to measured single-thread timings (1.35x for
// unequal operands).  The 17-bit plan at ~2200x2200 uses N=32768, making FFT
// faster than Toom there.
static inline bool fftWins(size_t na, size_t nb, bool square) {
    size_t lo = na < nb ? na : nb, hi = na < nb ? nb : na;
    if (lo < ::myriad::tuning::fftThresh()) return false;
    int bits = fftChooseBits(na, nb);
    size_t da = (na * 64 + (size_t)bits - 1) / (size_t)bits;
    size_t db = (nb * 64 + (size_t)bits - 1) / (size_t)bits;
    size_t need = da + db - 1;
    size_t n = 1;
    while (n < need) n <<= 1;
    if (n < 8192 || n > (size_t)::myriad::tuning::fftMaxN()) return false;
    // Square FFT is not a fixed fraction of the general FFT cost: fftSqrRaw does
    // one M-point forward + one M-point inverse (no N-point forward), so its
    // fixed packing/unpacking share changes with N.  This table is measured
    // directly for fftSqrRaw (i5-12600KF, pinned CPU, MYRIAD_DISABLE_PAR=1,
    // medians, N=8192/16384 -> 40/80us; larger-N bands kept conservative)
    // instead of scaling the general-FFT table by an arbitrary constant.
    double fftUs;
    if (square) {
        // Measured on i5-12600KF (pinned CPU11, MYRIAD_DISABLE_PAR=1), cycles/3.7GHz:
        // M-point forward + M-point inverse. N=8192 ~44us, N=16384 ~87us.
        if (n <= 8192) fftUs = 44.0;
        else if (n <= 16384) fftUs = 87.0;
        else if (n <= 32768) fftUs = 290.0;
        else if (n <= 65536) fftUs = 620.0;
        else if (n <= 131072) fftUs = 1600.0;
        else fftUs = 5700.0;
    } else if (n <= 8192) fftUs = 100.0;
    else if (n <= 16384) fftUs = 180.0;
    else if (n <= 32768) fftUs = 320.0;
    else if (n <= 65536) fftUs = 760.0;
    else if (n <= 131072) fftUs = 2300.0;
    else fftUs = 5600.0;
    double fftCost = fftUs;
    // Square Karatsuba was measured at ~0.99e-3 * n^1.585 (us), noticeably
    // below the general Toom/mul fallback fit; use the measured square
    // coefficient so N=16384 FFT is not chosen between the 2^k cliffs where
    // Karatsuba is still faster.
    double kcCoef = square ? 0.99e-3 : 1.35e-3 * 1.35;
    double kcUs = kcCoef * (double)hi * std::pow((double)lo, 0.585);
    return kcUs > fftCost;
}

// Raw FFT multiplication: out[0..outCap) receives na+nb limbs (zero padded).
// Returns false if the requested size is outside the verified plan range.
static bool fftMulRaw(const u64 *a, size_t na, const u64 *b, size_t nb,
                      u64 *out, size_t outCap) {
    if (!a || !b || !out || na == 0 || nb == 0) return false;
    int bits = fftChooseBits(na, nb);
    size_t da = (na * 64 + (size_t)bits - 1) / (size_t)bits;
    size_t db = (nb * 64 + (size_t)bits - 1) / (size_t)bits;
    size_t need = da + db - 1;
    size_t N = 1;
    while (N < need) N <<= 1;
    if (N < 4 || N > (size_t)::myriad::tuning::fftMaxN()) return false;
    if (outCap < na + nb) return false;
    int n = (int)N, M = (int)(N / 2);
    FftWorkHold hold;
    FftWork &w = *hold.w;
    if (w.N != n) {
        w.N = n; w.M = M;
        w.re.resize(N); w.im.resize(N);
        w.cr.resize(N); w.ci.resize(N);
        w.zr.resize((size_t)M); w.zi.resize((size_t)M);
    }
    if (w.coeff.size() < N) w.coeff.resize(N);
    limbsToPlane(a, na, w.re, bits, N);
    limbsToPlane(b, nb, w.im, bits, N);
    const FftPlan &p = getPlan(n);
    const bool fftPar = (n >= 262144);
    fft_dif_r4(w.re, w.im, n, p);
    const FftPlan &pm = getPlan(M);
#if GJ_WIN64_GNU_ASM
    if (fftAsmUse(n)) {
        const FftPrep &fp = fftGetPrep(n);
        GjFftMulPointArgs pa;
        pa.re = w.re.data(); pa.im = w.im.data(); pa.cr = w.cr.data(); pa.ci = w.ci.data();
        pa.partner = fp.partnerN.data(); pa.pos = fp.pos.data(); pa.n = (long long)n;
        gjfft_point_mul_asm(&pa);
        int j0 = p.order[0], jM = p.order[(size_t)M];
        w.cr[0] = w.re[(size_t)j0] * w.im[(size_t)j0]; w.ci[0] = 0.0;
        w.cr[(size_t)M] = w.re[(size_t)jM] * w.im[(size_t)jM]; w.ci[(size_t)M] = 0.0;
        GjFftInvSeqArgs ia;
        ia.cr = w.cr.data(); ia.ci = w.ci.data(); ia.twr = fp.twrP.data(); ia.twi = fp.twiP.data();
        ia.zr = w.zr.data(); ia.zi = w.zi.data(); ia.m = (long long)M;
        gjfft_invmul_seq_asm(&ia);
    } else
#endif
    {
        int j = p.order[0];
        w.cr[0] = w.re[(size_t)j] * w.im[(size_t)j]; w.ci[0] = 0.0;
        j = p.order[(size_t)M];
        w.cr[(size_t)M] = w.re[(size_t)j] * w.im[(size_t)j]; w.ci[(size_t)M] = 0.0;
        fftParForIf(fftPar, M - 1, [&](int k0, int k1) {
            for (int k = k0 + 1; k < k1 + 1; k++) {
                int jj = p.order[k], jp = p.order[N - k];
                double z1r = w.re[(size_t)jj], z1i = w.im[(size_t)jj];
                double z2r = w.re[(size_t)jp], z2i = -w.im[(size_t)jp];
                double ar = (z1r + z2r) * 0.5, ai = (z1i + z2i) * 0.5;
                double dr = z1r - z2r, di = z1i - z2i;
                double br = di * 0.5, bi = -dr * 0.5;
                double cr = ar * br - ai * bi, ci = ar * bi + ai * br;
                w.cr[k] = cr; w.ci[k] = ci;
                w.cr[N - k] = cr; w.ci[N - k] = -ci;
            }
        });
        fftParForIf(fftPar, M, [&](int k0, int k1) {
            for (int k = k0; k < k1; k++) {
                double x1r = w.cr[(size_t)k], x1i = w.ci[(size_t)k];
                double x2r = w.cr[(size_t)k + (size_t)M], x2i = w.ci[(size_t)k + (size_t)M];
                double er = (x1r + x2r) * 0.5, ei = (x1i + x2i) * 0.5;
                double dr = (x1r - x2r) * 0.5, di = (x1i - x2i) * 0.5;
                double wr = p.rnr[(size_t)k], wi = -p.rni[(size_t)k];
                double orr = dr * wr - di * wi, oi = dr * wi + di * wr;
                int dst = pm.order[(size_t)k];
                w.zr[(size_t)dst] = er - oi;
                w.zi[(size_t)dst] = ei + orr;
            }
        });
    }
    fft_dit_r4_inv(w.zr, w.zi, M, pm);
    double invM = 1.0 / (double)M;
    roundInterleaved(w.zr.data(), w.zi.data(), invM, w.coeff.data(), (size_t)M);
    chunksToLimbs(w.coeff.data(), need, w.limbs, bits);
    size_t got = w.limbs.size();
    if (got > outCap) return false;
    std::memcpy(out, w.limbs.data(), got * sizeof(u64));
    if (got < outCap) std::memset(out + got, 0, (outCap - got) * sizeof(u64));
    return true;
}

// Square FFT: a real input of length N is packed as M=N/2 complex values
// z[k]=a[2k]+i*a[2k+1].  Only one M-point forward FFT is needed (instead of
// the N-point forward used by a general product), then A[k] is recovered,
// squared, and transformed back through the same M-point inverse path as
// fftMulRaw.  This halves the forward transform work for squaring.
static bool fftSqrRaw(const u64 *a, size_t na, u64 *out, size_t outCap) {
    if (!a || !out || na == 0) return false;
    int bits = fftChooseBits(na, na);
    size_t da = (na * 64 + (size_t)bits - 1) / (size_t)bits;
    size_t need = 2 * da - 1;
    size_t N = 1;
    while (N < need) N <<= 1;
    if (N < 4 || N > (size_t)::myriad::tuning::fftMaxN()) return false;
    if (outCap < na + na) return false;
    int n = (int)N, M = (int)(N / 2);
    FftWorkHold hold;
    FftWork &w = *hold.w;
    if (w.N != n) {
        w.N = n; w.M = M;
        w.re.resize(N); w.im.resize(N);
        w.cr.resize(N); w.ci.resize(N);
        w.zr.resize((size_t)M); w.zi.resize((size_t)M);
    }
    if (w.coeff.size() < N) w.coeff.resize(N);
    limbsToPlanesPair(a, na, w.re, w.im, bits, (size_t)M);
    const FftPlan &pm = getPlan(M);
    const bool fftPar = (n >= 262144);
    fft_dif_r4(w.re, w.im, M, pm);
    const FftPlan &p = getPlan(n);
#if GJ_WIN64_GNU_ASM
    if (fftAsmUse(n)) {
        const FftPrep &fp = fftGetPrep(n);
        int j0 = pm.order[0];
        double zr0 = w.re[(size_t)j0], zi0 = w.im[(size_t)j0];
        double a0 = zr0 + zi0;      // A[0]
        double am = zr0 - zi0;      // A[M], since W_N^M = -1
        GjFftSqrPointArgs pa;
        pa.re = w.re.data(); pa.im = w.im.data(); pa.crp = w.cr.data(); pa.cip = w.ci.data();
        pa.partner = fp.partnerM.data(); pa.twr = fp.twrP.data(); pa.twi = fp.twiP.data(); pa.m = (long long)M;
        gjfft_point_sqr_asm(&pa);
        w.cr[0] = a0 * a0; w.ci[0] = 0.0;
        GjFftInvSqrArgs ia;
        ia.crp = w.cr.data(); ia.cip = w.ci.data(); ia.partner = fp.partnerM.data();
        ia.twr = fp.twrP.data(); ia.twi = fp.twiP.data();
        ia.zr = w.zr.data(); ia.zi = w.zi.data(); ia.m = (long long)M;
        gjfft_invsqr_asm(&ia);
        // Storage index 0 (k=0) needs S[M] and is recomputed scalar-exact.
        double x1r = w.cr[0], x1i = w.ci[0], x2r = am * am, x2i = 0.0;
        double er = (x1r + x2r) * 0.5, ei = (x1i + x2i) * 0.5;
        double dr = (x1r - x2r) * 0.5, di = (x1i - x2i) * 0.5;
        double wr = p.rnr[0], wi = -p.rni[0];
        double orr = dr * wr - di * wi, oi = dr * wi + di * wr;
        w.zr[0] = er - oi; w.zi[0] = ei + orr;
    } else
#endif
    {
        int j0 = pm.order[0];
        double zr = w.re[(size_t)j0], zi = w.im[(size_t)j0];
        double a0 = zr + zi;      // A[0]
        double am = zr - zi;      // A[M], since W_N^M = -1
        w.cr[0] = a0 * a0; w.ci[0] = 0.0;
        w.cr[(size_t)M] = am * am; w.ci[(size_t)M] = 0.0;
        fftParForIf(fftPar, M - 1, [&](int k0, int k1) {
            for (int k = k0 + 1; k < k1 + 1; k++) {
                int j1 = pm.order[k], j2 = pm.order[(size_t)M - (size_t)k];
                double z1r = w.re[(size_t)j1], z1i = w.im[(size_t)j1];
                double z2r = w.re[(size_t)j2], z2i = -w.im[(size_t)j2];
                double er = (z1r + z2r) * 0.5, ei = (z1i + z2i) * 0.5;
                double dr = (z1r - z2r) * 0.5, di = (z1i - z2i) * 0.5;
                double orr = di, oi = -dr; // O = (Z[k] - conj(Z[M-k])) / (2i)
                double wr = p.rnr[(size_t)k], wi = p.rni[(size_t)k]; // W_N^k
                double tr = orr * wr - oi * wi, ti = orr * wi + oi * wr;
                double ar = er + tr, ai = ei + ti;
                double sr = ar * ar - ai * ai, si = 2.0 * ar * ai;
                w.cr[(size_t)k] = sr; w.ci[(size_t)k] = si;
                // Only S[0..M] is stored.  S[N-k] = conj(S[k]) is recovered on the fly
                // during the inverse real-FFT packing below, halving the cr/ci traffic.
            }
        });
        fftParForIf(fftPar, M, [&](int k0, int k1) {
            for (int k = k0; k < k1; k++) {
                double x1r = w.cr[(size_t)k], x1i = w.ci[(size_t)k];
                double x2r, x2i;
                if (k == 0) { x2r = w.cr[(size_t)M]; x2i = w.ci[(size_t)M]; }
                else { x2r = w.cr[(size_t)M - (size_t)k]; x2i = -w.ci[(size_t)M - (size_t)k]; }
                double er = (x1r + x2r) * 0.5, ei = (x1i + x2i) * 0.5;
                double dr = (x1r - x2r) * 0.5, di = (x1i - x2i) * 0.5;
                double wr = p.rnr[(size_t)k], wi = -p.rni[(size_t)k];
                double orr = dr * wr - di * wi, oi = dr * wi + di * wr;
                int dst = pm.order[(size_t)k];
                w.zr[(size_t)dst] = er - oi;
                w.zi[(size_t)dst] = ei + orr;
            }
        });
    }
    fft_dit_r4_inv(w.zr, w.zi, M, pm);
    double invM = 1.0 / (double)M;
    roundInterleaved(w.zr.data(), w.zi.data(), invM, w.coeff.data(), (size_t)M);
    chunksToLimbs(w.coeff.data(), need, w.limbs, bits);
    size_t got = w.limbs.size();
    if (got > outCap) return false;
    std::memcpy(out, w.limbs.data(), got * sizeof(u64));
    if (got < outCap) std::memset(out + got, 0, (outCap - got) * sizeof(u64));
    return true;
}

} // namespace gjfft
#endif

#if MYRIAD_ENABLE_CUDA
namespace gpu_detail {

struct CudaState { int probed, usable, fails, seenOn; CudaState() : probed(0), usable(0), fails(0), seenOn(0) {} };
inline CudaState &state() { static GjTlsSlot<CudaState> slot; return slot.get(); }
inline void resetState() {
    CudaState &s = state();
    s.probed = 0; s.usable = 0; s.fails = 0; s.seenOn = 0;
}

inline bool deviceOk() {
    CudaState &s = state();
    if (!s.probed) {
        s.probed = 1;
        s.usable = (myriad_cuda_probe() == 0) ? 1 : 0;
    }
    return s.usable != 0;
}

// Auto-probe switch, like runtime Enable; device-independent
inline bool usable() {
    CudaState &s = state();
    if (!myriad_cuda_enabled()) {
        s.seenOn = 0; s.probed = 0; s.usable = 0; s.fails = 0;
        return false;
    }
    if (!s.seenOn) {
        // First use, or re-enabled after a previous failure / disable.
        s.seenOn = 1; s.probed = 0; s.usable = 0; s.fails = 0;
    }
    return deviceOk();
}

inline int transformLen(size_t na, size_t nb) {
    if (na == 0 || nb == 0) return 0;
    if (na > ((size_t)-1) / 2 - nb) return 0;
    size_t needw = 2 * (na + nb) - 1;
    if (needw > ((size_t)1 << 21)) return 0;
    int n = 1;
    while ((size_t)n < needw) n <<= 1;
    return n;
}

inline bool autoWants(size_t na, size_t nb) {
    if (!usable()) return false;
    int n = transformLen(na, nb);
    return n > 0 && n >= (int)::myriad::tuning::cudaMinLimbs();
}

// If GPU direct=true on first multiply, it may quickly disable; explicit Gpu::Mul overrides
inline bool callMul(const BigInt &a, const BigInt &b, bool square, bool direct, BigInt &out) {
    int la = (int)a.d.size(), lb = (int)b.d.size();
    if (la <= 0 || lb <= 0) return false;
    int n = transformLen((size_t)la, (size_t)lb);
    if (n <= 0) return false;
    int need = la + lb;
    GjVec od((size_t)need + 4, 0);
    int outLen = 0;
    int rc = direct
        ? myriad_cuda_mul_direct(a.d.data(), la, b.d.data(), lb, od.data(), &outLen, square ? 1 : 0)
        : myriad_cuda_mul(a.d.data(), la, b.d.data(), lb, od.data(), &outLen, square ? 1 : 0);
    CudaState &st = state();
    if (rc != 0 || outLen < 0 || outLen > need) {
                if (++st.fails >= 3) st.usable = 0;      // three consecutive failures disable; all fall back to CPU
        return false;
    }
    st.fails = 0;
    od.resize((size_t)outLen);
    out.d.swap(od);
    out.neg = false;
    return true;
}

} // namespace gpu_detail
#endif

inline BigInt mulAbs(const BigInt &a, const BigInt &b) {
    if (a.isZero() || b.isZero()) return BigInt();
    size_t na = a.d.size(), nb = b.d.size();
    size_t lo = na < nb ? na : nb;
    bool same = (&a == &b);
        // Distinct objects with equal values still use dedicated square path; mulAbs uses magnitudes only, sign-independent.
    if (!same && na == nb && std::memcmp(a.d.data(), b.d.data(), na * sizeof(u64)) == 0) same = true;
#if MYRIAD_ENABLE_CUDA
    if (gpu_detail::autoWants(na, nb)) {
        BigInt gr;
        if (gpu_detail::callMul(a, b, same, false, gr)) return gr;
    }
#endif
    BigInt r;
#if MYRIAD_HAVE_FFT_AVX2
    if (gjcpu::hasAvx2() && gjfft::fftWins(na, nb, same)) {
        r.d.resize(na + nb);
        if (same ? gjfft::fftSqrRaw(a.d.data(), na, r.d.data(), na + nb)
                 : gjfft::fftMulRaw(a.d.data(), na, b.d.data(), nb, r.d.data(), na + nb)) {
            r.norm();
            return r;
        }
        r.d.clear();
    }
#endif
    if (same && lo < ::myriad::tuning::karaThresh()) {
        r.d.resize(na + nb);
        sqrRaw(a.d.data(), na, r.d.data());
    } else if (same && lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, true)) {
        r.d.resize(na + nb);
        gjntt::nttMulRaw(a.d.data(), na, a.d.data(), na, r.d.data(), true);
    } else {
        r.d.assign(na + nb, 0);
        if (same) {
            gjmul::sqrKara(a.d.data(), na, r.d.data());
        } else if (lo < ::myriad::tuning::karaThresh()) {
            mulRaw(a.d.data(), na, b.d.data(), nb, r.d.data());
        } else if (lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, false)) {
            gjntt::nttMulRaw(a.d.data(), na, b.d.data(), nb, r.d.data(), false);
        } else {
            gjmul::mulKara(a.d.data(), na, b.d.data(), nb, r.d.data());
        }
    }
    r.norm();
    return r;
}
inline BigInt mul(const BigInt &a, const BigInt &b) {
    BigInt r = mulAbs(a, b);
    r.neg = (a.neg != b.neg) && !r.isZero();
    return r;
}

// In-place variants for runtime/JIT helpers: write into an already-owned
// BigInt so repeated calls reuse its limb buffer. Not alias-safe with a/b.
inline void negTo(BigInt &out, const BigInt &a) {
    if (&out == &a) { if (!out.isZero()) out.neg = !out.neg; return; }
    out.d.assign(a.d.begin(), a.d.end());
    out.neg = a.isZero() ? false : !a.neg;
}
// Reuse the destination buffer when applying a one-limb immediate.
inline void addSmallTo(BigInt &out, const BigInt &a, u64 m) {
    if (m == 0) { if (&out != &a) out = a; return; }
    if (!a.neg) {
        if (&out != &a) out = a;
        out.addSmallInPlace(m);
        return;
    }
    BigInt r = addSmall(a, m);
    out = std::move(r);
}
inline void subSmallTo(BigInt &out, const BigInt &a, u64 m) {
    if (m == 0) { if (&out != &a) out = a; return; }
    if (!a.neg) {
        if (&out != &a) out = a;
        if (out.d.empty()) { out = BigInt(m); out.neg = true; return; }
        if (out.d.size() == 1 && out.d[0] < m) {
            u64 v = m - out.d[0];
            out = BigInt(v);
            out.neg = true;
            return;
        }
        u64 old = out.d[0];
        out.d[0] = old - m;
        u64 borrow = (old < m) ? 1ULL : 0ULL;
        for (size_t i = 1; borrow && i < out.d.size(); i++) {
            u64 x = out.d[i];
            out.d[i] = x - borrow;
            borrow = (x < borrow) ? 1ULL : 0ULL;
        }
        while (!out.d.empty() && out.d.back() == 0) out.d.pop_back();
        if (out.d.empty()) out.neg = false;
        return;
    }
    BigInt r = sub(a, BigInt(m));
    out = std::move(r);
}
inline void mulSmallTo(BigInt &out, const BigInt &a, u64 m) {
    if (m == 0 || a.isZero()) { out = BigInt(); return; }
    if (m == 1) { if (&out != &a) out = a; return; }
    if (&out == &a) { BigInt r = mulSmall(a, m); out = std::move(r); return; }
    size_t n = a.d.size();
    out.neg = a.neg;
    out.d.resize(n + 1);
    u64 carry = myriad_mul_1(out.d.data(), a.d.data(), n, m);
    out.d[n] = carry;
    if (!carry) out.d.resize(n);
}
inline void addTo(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { BigInt t = add(a, b); out.d.swap(t.d); out.neg = t.neg; return; }
    if (a.isZero()) { out.d.assign(b.d.begin(), b.d.end()); out.neg = b.neg; return; }
    if (b.isZero()) { out.d.assign(a.d.begin(), a.d.end()); out.neg = a.neg; return; }
    size_t na = a.d.size(), nb = b.d.size();
    if (a.neg == b.neg) {
        size_t n = na < nb ? na : nb, m = na < nb ? nb : na;
        out.d.resize(m);
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) {
            u128 cur = (u128)a.d[i] + b.d[i] + carry;
            out.d[i] = (u64)cur; carry = (u64)(cur >> 64);
        }
        const GjVec &lg = (na >= nb) ? a.d : b.d;
        for (size_t i = n; i < m; i++) out.d[i] = lg[i];
        while (carry && n < m) {
            u64 v = out.d[n] + carry;
            carry = (v < carry) ? 1 : 0;
            out.d[n] = v; n++;
        }
        if (carry) out.d.push_back(1);
        out.neg = a.neg;
        return;
    }
    int c = cmpAbs(a, b);
    if (c == 0) { out.d.clear(); out.neg = false; return; }
    const BigInt &x = c > 0 ? a : b;
    const BigInt &y = c > 0 ? b : a;
    size_t nx = x.d.size(), ny = y.d.size();
    out.d.resize(nx);
    u64 borrow = 0;
    for (size_t i = 0; i < ny; i++) {
        u64 av = x.d[i], bv = y.d[i];
        u64 t = av - bv, b1 = (av < bv);
        u64 t2 = t - borrow, b2 = (t < borrow);
        out.d[i] = t2; borrow = b1 | b2;
    }
    for (size_t i = ny; i < nx; i++) {
        u64 av = x.d[i];
        u64 t2 = av - borrow;
        borrow = (av < borrow) ? 1 : 0;
        out.d[i] = t2;
    }
    while (!out.d.empty() && out.d.back() == 0) out.d.pop_back();
    out.neg = out.d.empty() ? false : x.neg;
}
inline void subTo(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { BigInt t = sub(a, b); out.d.swap(t.d); out.neg = t.neg; return; }
    if (b.isZero()) { out.d.assign(a.d.begin(), a.d.end()); out.neg = a.neg; return; }
    if (a.isZero()) { out.d.assign(b.d.begin(), b.d.end()); out.neg = !b.neg; return; }
    if (a.neg != b.neg) {
        size_t na = a.d.size(), nb = b.d.size();
        size_t n = na < nb ? na : nb, m = na < nb ? nb : na;
        out.d.resize(m);
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) {
            u128 cur = (u128)a.d[i] + b.d[i] + carry;
            out.d[i] = (u64)cur; carry = (u64)(cur >> 64);
        }
        const GjVec &lg = (na >= nb) ? a.d : b.d;
        for (size_t i = n; i < m; i++) out.d[i] = lg[i];
        while (carry && n < m) {
            u64 v = out.d[n] + carry;
            carry = (v < carry) ? 1 : 0;
            out.d[n] = v; n++;
        }
        if (carry) out.d.push_back(1);
        out.neg = a.neg;
        return;
    }
    int c = cmpAbs(a, b);
    if (c == 0) { out.d.clear(); out.neg = false; return; }
    const BigInt &x = c > 0 ? a : b;
    const BigInt &y = c > 0 ? b : a;
    size_t nx = x.d.size(), ny = y.d.size();
    out.d.resize(nx);
    u64 borrow = 0;
    for (size_t i = 0; i < ny; i++) {
        u64 av = x.d[i], bv = y.d[i];
        u64 t = av - bv, b1 = (av < bv);
        u64 t2 = t - borrow, b2 = (t < borrow);
        out.d[i] = t2; borrow = b1 | b2;
    }
    for (size_t i = ny; i < nx; i++) {
        u64 av = x.d[i];
        u64 t2 = av - borrow;
        borrow = (av < borrow) ? 1 : 0;
        out.d[i] = t2;
    }
    while (!out.d.empty() && out.d.back() == 0) out.d.pop_back();
    out.neg = out.d.empty() ? false : (c > 0 ? a.neg : !a.neg);
}
inline void mulTo(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { BigInt t = mul(a, b); out.d.swap(t.d); out.neg = t.neg; return; }
    if (a.isZero() || b.isZero()) { out.d.clear(); out.neg = false; return; }
    size_t na = a.d.size(), nb = b.d.size();
    size_t lo = na < nb ? na : nb;
    if (lo == 1) {
        const BigInt &x = (na >= nb) ? a : b;
        const BigInt &y = (na >= nb) ? b : a;
        u64 c = y.d[0];
        size_t nx = x.d.size();
        out.d.resize(nx + 1);
        u64 carry = 0;
        for (size_t i = 0; i < nx; i++) {
            u128 cur = (u128)x.d[i] * c + carry;
            out.d[i] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        if (carry) out.d[nx] = carry;
        else out.d.resize(nx);
        out.neg = (a.neg != b.neg) && !(out.d.empty() || (out.d.size() == 1 && out.d[0] == 0));
        return;
    }
    bool same = (&a == &b);
#if MYRIAD_HAVE_FFT_AVX2
    if (gjcpu::hasAvx2() && gjfft::fftWins(na, nb, same)) {
        out.d.resize(na + nb);
        if (same ? gjfft::fftSqrRaw(a.d.data(), na, out.d.data(), na + nb)
                 : gjfft::fftMulRaw(a.d.data(), na, b.d.data(), nb, out.d.data(), na + nb)) {
            out.norm();
            out.neg = (a.neg != b.neg) && !out.isZero();
            return;
        }
        out.d.clear();
    }
#endif
    if (same && lo < ::myriad::tuning::karaThresh()) {
        out.d.resize(na + nb);
        sqrRaw(a.d.data(), na, out.d.data());
    } else if (same && lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, true)) {
        out.d.resize(na + nb);
        gjntt::nttMulRaw(a.d.data(), na, a.d.data(), na, out.d.data(), true);
    } else {
        out.d.assign(na + nb, 0);
        if (same) gjmul::sqrKara(a.d.data(), na, out.d.data());
        else if (lo < ::myriad::tuning::karaThresh()) mulRaw(a.d.data(), na, b.d.data(), nb, out.d.data());
        else if (lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, false))
            gjntt::nttMulRaw(a.d.data(), na, b.d.data(), nb, out.d.data(), false);
        else gjmul::mulKara(a.d.data(), na, b.d.data(), nb, out.d.data());
    }
    out.norm();
    out.neg = (a.neg != b.neg) && !out.isZero();
}
