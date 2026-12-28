// ============================================================
// src/62_montgomery_powmod.h - Montgomery multiply/square, CIOS and modular exponentiation powMod
// ============================================================
// Dedicated 16-limb (1024-bit) CIOS, unrolled
template<int N>
inline void montMulCIOS(const MontCtx &ctx, const u64 *a, const u64 *b, u64 *out) {
    u64 t[N + 2];
    const u64 *mod = ctx.mod.data();
    const u64 n0 = ctx.n0inv;
    for (int i = 0; i < N + 2; i++) t[i] = 0;
    for (int i = 0; i < N; i++) {
        u64 ai = a[i];
        u64 carry = 0;
        for (int j = 0; j < N; j++) {
            u128 cur = (u128)ai * b[j] + t[j] + carry;
            t[j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        u128 s = (u128)t[N] + carry;
        t[N] = (u64)s;
        t[N + 1] = (u64)(s >> 64);
        u64 q = t[0] * n0;
        u128 c = (u128)q * mod[0] + t[0];
        u64 carry2 = (u64)(c >> 64);
        for (int j = 1; j < N; j++) {
            c = (u128)q * mod[j] + t[j] + carry2;
            t[j - 1] = (u64)c;
            carry2 = (u64)(c >> 64);
        }
        c = (u128)t[N] + carry2;
        t[N - 1] = (u64)c;
        t[N] = (u64)(c >> 64) + t[N + 1];
        t[N + 1] = 0;
    }
    u64 extra = t[N];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = N - 1; i >= 0; i--) {
            if (t[i] != mod[i]) { ge = t[i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < N; i++) {
            u64 av = t[i], bv = mod[i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            t[i] = d1;
            borrow = b1 | b2;
        }
        extra -= borrow;
    }
    for (int i = 0; i < N; i++) out[i] = t[i];
}

// 16-limb symmetric squaring + SOS Montgomery reduction (used when a == b)
inline void montSqr16(const MontCtx &ctx, const u64 *a, u64 *out) {
    const int N = 16;
    u64 prod[2 * 16 + 2];
    for (int i = 0; i < 2 * 16 + 2; i++) prod[i] = 0;
    u128 carry = 0;
    for (int k = 0; k <= 2 * N - 2; k++) {
        u128 acc = carry;
        u64 ov = 0;
        int i0 = k - (N - 1);
        if (i0 < 0) i0 = 0;
        int i1 = k < N - 1 ? k : N - 1;
        if ((k & 1) == 0) {
            int i = k >> 1;
            if (i >= i0 && i <= i1) {
                u64 ai = a[i];
                u128 p = (u128)ai * ai;
                u128 t = acc + p;
                ov += (t < acc);
                acc = t;
            }
        }
        int half = (k - 1) >> 1;
        if (half > i1) half = i1;
        for (int i = i0; i <= half; i++) {
            int j = k - i;
            if (i >= j) continue;
            u128 p = (u128)a[i] * a[j];
            u128 t = acc + p;
            ov += (t < acc);
            acc = t;
            t = acc + p;
            ov += (t < acc);
            acc = t;
        }
        prod[k] = (u64)acc;
        carry = (acc >> 64) + ((u128)ov << 64);
    }
    prod[2 * N - 1] = (u64)carry;
    const u64 *mod = ctx.mod.data();
    const u64 n0 = ctx.n0inv;
    for (int i = 0; i < N; i++) {
        u64 q = prod[i] * n0;
        u64 c = 0;
        for (int j = 0; j < N; j++) {
            u128 cur = (u128)q * mod[j] + prod[i + j] + c;
            prod[i + j] = (u64)cur;
            c = (u64)(cur >> 64);
        }
        int k = i + N;
        while (c) {
            u128 cur = (u128)prod[k] + c;
            prod[k] = (u64)cur;
            c = (u64)(cur >> 64);
            k++;
        }
    }
    u64 extra = prod[2 * N];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = N - 1; i >= 0; i--) {
            if (prod[N + i] != mod[i]) { ge = prod[N + i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < N; i++) {
            u64 av = prod[N + i], bv = mod[i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            prod[N + i] = d1;
            borrow = b1 | b2;
        }
        extra -= borrow;
    }
    for (int i = 0; i < N; i++) out[i] = prod[N + i];
}

// 16-limb symmetric squaring + SOS Montgomery reduction formula, carry flip + diagonal square sum
inline void montSqr16b(const MontCtx &ctx, const u64 *a, u64 *out) {
    const int N = 16;
    u64 p[2 * N + 2];
    for (int i = 0; i < 2 * N + 2; i++) p[i] = 0;
    for (int i = 0; i < N; i++) {
        u64 ai = a[i];
        u64 carry = 0;
        for (int j = i + 1; j < N; j++) {
            u128 cur = (u128)ai * a[j] + p[i + j] + carry;
            p[i + j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        p[i + N] = carry;
    }
    u64 cy = 0;
    for (int k = 0; k < 2 * N; k++) {
        u64 nc = p[k] >> 63;
        p[k] = (p[k] << 1) | cy;
        cy = nc;
    }
    p[2 * N] = cy;
    for (int i = 0; i < N; i++) {
        u128 sq = (u128)a[i] * a[i];
        u128 t = (u128)p[2 * i] + (u64)sq;
        p[2 * i] = (u64)t;
        u64 c = (u64)(t >> 64);
        t = (u128)p[2 * i + 1] + (u64)(sq >> 64) + c;
        p[2 * i + 1] = (u64)t;
        c = (u64)(t >> 64);
        int k = 2 * i + 2;
        while (c) {
            u128 u = (u128)p[k] + c;
            p[k] = (u64)u;
            c = (u64)(u >> 64);
            k++;
        }
    }
    const u64 *mod = ctx.mod.data();
    const u64 n0 = ctx.n0inv;
    for (int i = 0; i < N; i++) {
        u64 q = p[i] * n0;
        u64 c = 0;
        for (int j = 0; j < N; j++) {
            u128 cur = (u128)q * mod[j] + p[i + j] + c;
            p[i + j] = (u64)cur;
            c = (u64)(cur >> 64);
        }
        int k = i + N;
        while (c) {
            u128 cur = (u128)p[k] + c;
            p[k] = (u64)cur;
            c = (u64)(cur >> 64);
            k++;
        }
    }
    u64 extra = p[2 * N];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = N - 1; i >= 0; i--) {
            if (p[N + i] != mod[i]) { ge = p[N + i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < N; i++) {
            u64 av = p[N + i], bv = mod[i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            p[N + i] = d1;
            borrow = b1 | b2;
        }
        extra -= borrow;
    }
    for (int i = 0; i < N; i++) out[i] = p[N + i];
}

// out = a * b * R^{-1} mod m; a,b,out length n; scratch length >= 2n+4
inline void montMulRaw(const MontCtx &ctx, const u64 *a, const u64 *b, u64 *out, u64 *tmp) {
    const int n = ctx.n;
#if GJ_WIN64_GNU_ASM
    if (gjcpu::hasBmi2() && gjcpu::hasAdx()) {
        if (n == 16) { myriad_montmul16u(ctx.mod.data(), ctx.n0inv, a, b, out); return; }
        if (n == 4)  { myriad_montmul4u(ctx.mod.data(), ctx.n0inv, a, b, out); return; }
        if (n == 8)  { myriad_montmul8u(ctx.mod.data(), ctx.n0inv, a, b, out); return; }
        if (n == 32) { myriad_montmul32u(ctx.mod.data(), ctx.n0inv, a, b, out); return; }
        if (n == 33) { myriad_montmul33u(ctx.mod.data(), ctx.n0inv, a, b, out); return; }
    }
#endif
    if (n == 16) {
        montMulCIOS<16>(ctx, a, b, out);
        return;
    }
    if (n == 33) {
        montMulCIOS<33>(ctx, a, b, out);
        return;
    }
    const u64 *mod = ctx.mod.data();
    const int total = 2 * n + 2;
    for (int i = 0; i < total; i++) tmp[i] = 0;
    // multiply a*b
    for (int i = 0; i < n; i++) {
        u64 ai = a[i];
        u64 carry = 0;
        int j = 0;
        for (; j < n; j++) {
            u128 cur = (u128)ai * b[j] + tmp[i + j] + carry;
            tmp[i + j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        int k = i + j;
        while (carry) {
            u128 cur = (u128)tmp[k] + carry;
            tmp[k] = (u64)cur;
            carry = (u64)(cur >> 64);
            k++;
        }
    }
    // Montgomery reduce (SOS)
    for (int i = 0; i < n; i++) {
        u64 q = tmp[i] * ctx.n0inv; // mod 2^64
        u64 carry = 0;
        for (int j = 0; j < n; j++) {
            u128 cur = (u128)q * mod[j] + tmp[i + j] + carry;
            tmp[i + j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        int k = i + n;
        while (carry) {
            u128 cur = (u128)tmp[k] + carry;
            tmp[k] = (u64)cur;
            carry = (u64)(cur >> 64);
            k++;
        }
    }
    // result in tmp[n..2n] (n+1 limbs possible)
    u64 extra = tmp[2 * n];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = n - 1; i >= 0; i--) {
            if (tmp[n + i] != mod[i]) { ge = tmp[n + i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < n; i++) {
            u64 av = tmp[n + i];
            u64 bv = mod[i];
            u64 t = av - bv;
            u64 b1 = (av < bv);
            u64 t2 = t - borrow;
            u64 b2 = (t < borrow);
            tmp[n + i] = t2;
            borrow = b1 | b2;
        }
        // subtract borrow from tmp[2n] (should not go negative because ge)
        tmp[2 * n] = extra - borrow;
    }
    for (int i = 0; i < n; i++) out[i] = tmp[n + i];
}

// Dedicated Montgomery reduction: out = a * R^{-1} mod m (no a*b multiply stage).
// a must be reduced (< m), which holds for every value returned by montMulRaw/montSqrRaw.
// Used for the final exit from Montgomery form (formerly montMulRaw(cur, 1)).
inline void montReduceRaw(const MontCtx &ctx, const u64 *a, u64 *out, u64 *tmp) {
    const int n = ctx.n;
    const u64 *mod = ctx.mod.data();
    const int total = 2 * n + 2;
    for (int i = 0; i < n; i++) tmp[i] = a[i];
    for (int i = n; i < total; i++) tmp[i] = 0;
    for (int i = 0; i < n; i++) {
        u64 q = tmp[i] * ctx.n0inv;
        u64 carry = 0;
        for (int j = 0; j < n; j++) {
            u128 cur = (u128)q * mod[j] + tmp[i + j] + carry;
            tmp[i + j] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        int k = i + n;
        while (carry) {
            u128 cur = (u128)tmp[k] + carry;
            tmp[k] = (u64)cur;
            carry = (u64)(cur >> 64);
            k++;
        }
    }
    u64 extra = tmp[2 * n];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = n - 1; i >= 0; i--) {
            if (tmp[n + i] != mod[i]) { ge = tmp[n + i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < n; i++) {
            u64 av = tmp[n + i], bv = mod[i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            tmp[n + i] = d1;
            borrow = b1 | b2;
        }
        extra -= borrow;
    }
    for (int i = 0; i < n; i++) out[i] = tmp[n + i];
}

// Limb array of BigInt mod n (fixed length)
inline void toLimbsN(const BigInt &x, u64 *out, int n) {
    for (int i = 0; i < n; i++) out[i] = (size_t)i < x.d.size() ? x.d[(size_t)i] : 0;
}

// Dedicated 16-limb squaring: symmetric multiplication (120+16 mulq) + REDC reduction (256 mulq) = 392 mulq
inline void montSqr16sos(const MontCtx &ctx, const u64 *a, u64 *out) {
    const int N = 16;
    u64 t[36];
    for (int i = 0; i < 36; i++) t[i] = 0;
        for (int i = 0; i < N; i++) {                       // accumulate off-diagonal to avoid duplication
        u64 ai = a[i];
        u64 carry = 0;
        for (int j = i + 1; j < N; j++) {
            u128 p = (u128)ai * a[j] + t[i + j] + carry;
            t[i + j] = (u64)p;
            carry = (u64)(p >> 64);
        }
        int k = i + N;
        while (carry) {
            u128 u = (u128)t[k] + carry;
            t[k] = (u64)u;
            carry = (u64)(u >> 64);
            k++;
        }
    }
        u64 sh = 0;                                         // carry difference 2
    for (int i = 0; i < 2 * N; i++) {
        u64 v = t[i];
        t[i] = (v << 1) | sh;
        sh = v >> 63;
    }
        for (int i = 0; i < N; i++) {                       // add diagonal terms a[i]^2
        u128 p = (u128)a[i] * a[i];
        u128 u = (u128)t[2 * i] + (u64)p;
        t[2 * i] = (u64)u;
        u64 cy = (u64)(u >> 64);
        u = (u128)t[2 * i + 1] + (u64)(p >> 64) + cy;
        t[2 * i + 1] = (u64)u;
        cy = (u64)(u >> 64);
        int k = 2 * i + 2;
        while (cy) {
            u128 w = (u128)t[k] + cy;
            t[k] = (u64)w;
            cy = (u64)(w >> 64);
            k++;
        }
    }
    const u64 *mod = ctx.mod.data();                    // REDC
    const u64 n0 = ctx.n0inv;
    for (int i = 0; i < N; i++) {
        u64 q = t[i] * n0;
        u64 carry = 0;
        for (int j = 0; j < N; j++) {
            u128 c = (u128)q * mod[j] + t[i + j] + carry;
            t[i + j] = (u64)c;
            carry = (u64)(c >> 64);
        }
        int k = i + N;
        while (carry) {
            u128 u = (u128)t[k] + carry;
            t[k] = (u64)u;
            carry = (u64)(u >> 64);
            k++;
        }
    }
    u64 r[17];
    for (int i = 0; i < N; i++) r[i] = t[N + i];
    u64 extra = t[2 * N];
    bool ge = (extra != 0);
    if (!ge) {
        ge = true;
        for (int i = N - 1; i >= 0; i--) {
            if (r[i] != mod[i]) { ge = r[i] > mod[i]; break; }
        }
    }
    if (ge) {
        u64 borrow = 0;
        for (int i = 0; i < N; i++) {
            u64 av = r[i], bv = mod[i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            r[i] = d1;
            borrow = b1 | b2;
        }
        extra -= borrow;
    }
    for (int i = 0; i < N; i++) out[i] = r[i];
}

inline void montSqrRaw(const MontCtx &ctx, const u64 *a, u64 *out, u64 *tmp) {
#if GJ_WIN64_GNU_ASM
    if (gjcpu::hasBmi2() && gjcpu::hasAdx()) {
        const int n = ctx.n;
        if (n == 16) { myriad_montsqr16u(ctx.mod.data(), ctx.n0inv, a, out); return; }
        if (n == 4)  { myriad_montsqr4u(ctx.mod.data(), ctx.n0inv, a, out); return; }
        if (n == 8)  { myriad_montsqr8u(ctx.mod.data(), ctx.n0inv, a, out); return; }
        if (n == 32) { myriad_montsqr32u(ctx.mod.data(), ctx.n0inv, a, out); return; }
        if (n == 33) { myriad_montsqr33u(ctx.mod.data(), ctx.n0inv, a, out); return; }
    }
#endif
    if (ctx.n == 16) {
        montSqr16sos(ctx, a, out);
        return;
    }
    montMulRaw(ctx, a, a, out, tmp);
}

// Even-modulus modular exponentiation: handle with Montgomery first (odd n)
inline GjVec powModMontVec(const BigInt &base, const BigInt &exp,
                                      const MontCtx &ctx, const BigInt &m) {
    const int n = ctx.n;
    if (exp.isZero()) return ctx.oneM;
    BigInt br = modPos(base, m);
    GjVec scratch((size_t)(2 * n + 8), 0);
    GjVec aM((size_t)n, 0), cur((size_t)n, 0), buf((size_t)n, 0);
    toLimbsN(br, aM.data(), n);
    montMulRaw(ctx, aM.data(), ctx.R2.data(), aM.data(), scratch.data());
    const int W = 6;
    const int TS = 1 << (W - 1);
    const u64 *ew = exp.d.empty() ? nullptr : exp.d.data();
    int ebits = (int)exp.bitLength();
    if (ebits <= 96) {
        bool started = false;
        for (int bit = ebits - 1; bit >= 0; bit--) {
            bool one = ((ew[(size_t)(bit >> 6)] >> (bit & 63)) & 1ULL) != 0;
            if (!started) {
                if (!one) continue;
                for (int k = 0; k < n; k++) cur[(size_t)k] = aM[(size_t)k];
                started = true;
                continue;
            }
            montSqrRaw(ctx, cur.data(), buf.data(), scratch.data());
            cur.swap(buf);
            if (one) {
                montMulRaw(ctx, cur.data(), aM.data(), buf.data(), scratch.data());
                cur.swap(buf);
            }
        }
        return cur;
    }
    GjVec tab((size_t)TS * (size_t)n, 0);
    for (int i = 0; i < n; i++) tab[(size_t)i] = aM[(size_t)i];
    GjVec a2((size_t)n, 0);
    montSqrRaw(ctx, aM.data(), a2.data(), scratch.data());
    for (int k = 1; k < TS; k++) {
        montMulRaw(ctx, &tab[(size_t)(k - 1) * n], a2.data(), &tab[(size_t)k * n], scratch.data());
    }
    for (int i = 0; i < n; i++) cur[(size_t)i] = ctx.oneM[(size_t)i];
    bool started = false;
    int i = ebits - 1;
    while (i >= 0) {
        if (!((ew[(size_t)(i >> 6)] >> (i & 63)) & 1ULL)) {
            montSqrRaw(ctx, cur.data(), buf.data(), scratch.data());
            cur.swap(buf);
            i--;
            continue;
        }
        int l = i - (W - 1);
        if (l < 0) l = 0;
        while (!((ew[(size_t)(l >> 6)] >> (l & 63)) & 1ULL)) l++;
        unsigned val = 0;
        for (int k = i; k >= l; k--) val = (val << 1) | (unsigned)((ew[(size_t)(k >> 6)] >> (k & 63)) & 1ULL);
        int len = i - l + 1;
        if (!started) {
            const u64 *tp = &tab[(size_t)((val - 1) / 2) * n];
            for (int k = 0; k < n; k++) cur[(size_t)k] = tp[k];
            started = true;
            i = l - 1;
            continue;
        }
        for (int k = 0; k < len; k++) {
            montSqrRaw(ctx, cur.data(), buf.data(), scratch.data());
            cur.swap(buf);
        }
        montMulRaw(ctx, cur.data(), &tab[(size_t)((val - 1) / 2) * n], buf.data(), scratch.data());
        cur.swap(buf);
        i = l - 1;
    }
    return cur;
}

inline void powModWithCtxTo(BigInt &out, const BigInt &base, const BigInt &exp,
                            const MontCtx &ctx, const BigInt &m) {
    const int n = ctx.n;
    if (exp.isZero()) { out.d.assign(1, 1ULL); out.neg = false; return; }
    const int ebits0 = (int)exp.bitLength();
    // Small-modulus hot path (RSA-1024/2048/4096 style, <= 2048-bit modulus):
    // keep all working limbs on the stack for every exponent size.  Exponents
    // <= 96 bits use plain binary; larger exponents use a 6-bit odd window with
    // a stack table so they no longer allocate GjVec buffers per call.
    // Writes directly into `out` so callers can reuse destination capacity.
    if (n <= 32) {
        u64 aM[32], cur[32], buf[32], scratch[72];
        if (!base.neg && cmpAbs(base, m) < 0) toLimbsN(base, aM, n);
        else { BigInt br = modPos(base, m); toLimbsN(br, aM, n); }
        montMulRaw(ctx, aM, ctx.R2.data(), aM, scratch);
        const u64 *ew = exp.d.empty() ? nullptr : exp.d.data();
        u64 *pcur = cur, *pbuf = buf;
        if (ebits0 > 96) {
            const int W = 6, TS = 1 << (W - 1);
                        // Window table stored row-wise: 32 limbs per row (n <= 32 guaranteed by outer guard).
                        // 2D layout lets compiler bound-check per row and avoids 1D flat indexing being
                        // misdiagnosed as cross-object overflow under static analysis (-Wstringop-overread false positive); behavior unchanged.
            u64 tab[TS][32];
            u64 a2[32];
            for (int k = 0; k < n; k++) tab[0][k] = aM[k];
            montSqrRaw(ctx, aM, a2, scratch);
            for (int k = 1; k < TS; k++) {
                montMulRaw(ctx, tab[k - 1], a2, tab[k], scratch);
            }
            for (int k = 0; k < n; k++) cur[k] = ctx.oneM[(size_t)k];
            bool winStarted = false;
            int i = ebits0 - 1;
            while (i >= 0) {
                if (!((ew[(size_t)(i >> 6)] >> (i & 63)) & 1ULL)) {
                    montSqrRaw(ctx, pcur, pbuf, scratch);
                    std::swap(pcur, pbuf);
                    i--;
                    continue;
                }
                int l = i - (W - 1);
                if (l < 0) l = 0;
                while (!((ew[(size_t)(l >> 6)] >> (l & 63)) & 1ULL)) l++;
                unsigned val = 0;
                for (int k = i; k >= l; k--) val = (val << 1) | (unsigned)((ew[(size_t)(k >> 6)] >> (k & 63)) & 1ULL);
                int len = i - l + 1;
                                // val is built from W=6 bit window with lowest set bit set, always odd;
                                // thus slot=(val-1)/2 always falls in [0, TS-1].
                unsigned slot = (val - 1U) >> 1;
                if (slot >= (unsigned)TS) slot = (unsigned)TS - 1;
                if (!winStarted) {
                    const u64 *tp = tab[slot];
                    for (int k = 0; k < n; k++) pcur[k] = tp[k];
                    winStarted = true;
                    i = l - 1;
                    continue;
                }
                for (int k = 0; k < len; k++) {
                    montSqrRaw(ctx, pcur, pbuf, scratch);
                    std::swap(pcur, pbuf);
                }
                montMulRaw(ctx, pcur, tab[slot], pbuf, scratch);
                std::swap(pcur, pbuf);
                i = l - 1;
            }
            u64 *pout = (pcur == cur) ? buf : cur;
            montReduceRaw(ctx, pcur, pout, scratch);
            out.d.assign((size_t)n, 0);
            for (int k = 0; k < n; k++) out.d[(size_t)k] = pout[k];
            out.norm();
            out.neg = false;
            return;
        }
        bool started = false;
        for (int bit = ebits0 - 1; bit >= 0; bit--) {
            bool one = ((ew[(size_t)(bit >> 6)] >> (bit & 63)) & 1ULL) != 0;
            if (!started) {
                if (!one) continue;
                for (int k = 0; k < n; k++) pcur[k] = aM[k];
                started = true;
                continue;
            }
            montSqrRaw(ctx, pcur, pbuf, scratch);
            std::swap(pcur, pbuf);
            if (one) {
                montMulRaw(ctx, pcur, aM, pbuf, scratch);
                std::swap(pcur, pbuf);
            }
        }
        u64 *pout = (pcur == cur) ? buf : cur;
        montReduceRaw(ctx, pcur, pout, scratch);
        out.d.assign((size_t)n, 0);
        for (int k = 0; k < n; k++) out.d[(size_t)k] = pout[k];
        out.norm();
        return;
    }
    GjVec cur = powModMontVec(base, exp, ctx, m);
    GjVec scratch((size_t)(2 * n + 8), 0);
    GjVec buf((size_t)n, 0);
    montReduceRaw(ctx, cur.data(), buf.data(), scratch.data());
    out.d.assign((size_t)n, 0);
    for (int k = 0; k < n; k++) out.d[(size_t)k] = buf[(size_t)k];
    out.norm();
    out.neg = false;
}

inline BigInt powModWithCtx(const BigInt &base, const BigInt &exp, const MontCtx &ctx,
                            const BigInt &m) {
    BigInt out;
    powModWithCtxTo(out, base, exp, ctx, m);
    return out;
}

inline u64 mulModU64(u64 a, u64 b, u64 m) {
    if (m <= 0xffffffffULL) return (a * b) % m;
    return (u64)(((u128)a * b) % m);
}
inline u64 powModU64(u64 a, u64 e, u64 m) {
    if (m == 0) return 0;
    u64 r = 1 % m;
    a %= m;
    while (e) {
        if (e & 1) r = mulModU64(r, a, m);
        a = mulModU64(a, a, m);
        e >>= 1;
    }
    return r;
}

struct GjPowMontCacheSlot { MontCtx ctx; BigInt m; bool has = false; };
struct GjPowMontCacheRing {
    static constexpr int SLOTS = 4;
    GjPowMontCacheSlot slots[SLOTS];
    int next = 0;
};
inline GjPowMontCacheRing &gjPowMontCache() {
    static GjTlsSlot<GjPowMontCacheRing> slot;
    return slot.get();
}
inline MontCtx &gjPowMontCtx(const BigInt &m) {
    GjPowMontCacheRing &ring = gjPowMontCache();
    for (int s = 0; s < GjPowMontCacheRing::SLOTS; s++)
        if (ring.slots[s].has && cmpAbs(ring.slots[s].m, m) == 0)
            return ring.slots[s].ctx;
    GjPowMontCacheSlot &hit = ring.slots[ring.next];
    ring.next = (ring.next + 1) % GjPowMontCacheRing::SLOTS;
    hit.ctx.init(m);
    hit.m = m;
    hit.has = true;
    return hit.ctx;
}

inline BigInt powMod(const BigInt &base, const BigInt &exp, const BigInt &m) {
    if (m.isZero()) throw std::runtime_error("MYRIAD: modulus is zero");
    if (m.neg) throw std::invalid_argument("MYRIAD: negative modulus");
    if (m.isOne()) return BigInt();
    if (exp.isNeg()) throw std::invalid_argument("MYRIAD: negative exponent");
    if (exp.isZero()) return BigInt(1ULL);
    if (!base.neg && !exp.neg && base.d.size() <= 1 && exp.d.size() <= 1 && m.d.size() <= 1) {
        u64 ub = base.d.empty() ? 0 : base.d[0];
        u64 ue = exp.d.empty() ? 0 : exp.d[0];
        u64 um = m.d.empty() ? 0 : m.d[0];
        return BigInt(powModU64(ub, ue, um));
    }
    if (m.isOdd()) {
        // Montgomery precomputation reused for repeated calls with the same modulus;
        // 4-slot ring keyed by modulus; TLS per-thread, covers a few alternating moduli.
        return powModWithCtx(base, exp, gjPowMontCtx(m), m);
    }
        // Even modulus: split into 2^k * odd, handle separately then CRT
    u64 k = m.ctz();
    BigInt odd = m;
    odd.shrBitsInPlace((size_t)k);
    BigInt rOdd;
    if (odd.isOne()) rOdd = BigInt();
    else {
        MontCtx ctx;
        ctx.init(odd);
        rOdd = powModWithCtx(base, exp, ctx, odd);
    }
        // mod 2^k: base/exp; take low-bit truncation
    if (k == 0) return rOdd;
    if (k >= 64) {
                // Generic binary square-and-multiply mod 2^k (keep only low k bits)
        BigInt bm = modPos(base, m);
        BigInt res(1ULL);
        size_t ebits = exp.bitLength();
        for (size_t i = ebits; i-- > 0;) {
            BigInt sq = mulAbs(res, res);
            sq.d.resize((size_t)((k + 63) / 64), 0);
            sq.norm();
            res = sq;
            if (exp.getBit(i)) {
                BigInt p = mulAbs(res, bm);
                p.d.resize((size_t)((k + 63) / 64), 0);
                p.norm();
                res = p;
            }
        }
        BigInt mod2k(1ULL); mod2k.shlBitsInPlace((size_t)k);
        BigInt r2k = modPos(res, mod2k);
                // CRT: x = rOdd (mod odd), x = r2k (mod 2^k)
        BigInt inv, tmp;
        // inv = odd^{-1} mod 2^k
        if (k == 64) {
            u64 od = odd.d.empty() ? 0 : odd.d[0];
            u64 x = 1;
            for (int it = 0; it < 6; it++) x *= 2ULL - od * x;
            inv = BigInt(x);
        } else {
                        // Compute other coefficient from inverse; odd is odd
            BigInt modpow2(1ULL); modpow2.shlBitsInPlace((size_t)k);
                        // Note: modInverse recurses on even moduli; if parameter is not odd BigInt it fails
            BigInt x(1ULL);
            int iter = 1;
            while (iter < (int)k) {
                iter <<= 1;
                // Newton iteration for a^{-1} mod 2^k: x' = x * (2 - a*x).
                BigInt ax = mulAbs(odd, x);
                BigInt t = sub(BigInt(2ULL), ax);
                BigInt nx = mul(x, t); // signed: t may be negative
                nx = modPos(nx, modpow2);
                x = nx;
            }
            inv = modPos(x, modpow2);
        }
        BigInt diff = sub(r2k, rOdd);
        BigInt diffMod = modPos(diff, mod2k);
        BigInt t = mulAbs(diffMod, inv); // here inv mod2^k
        t = modPos(t, mod2k);
        BigInt addv = mulAbs(odd, t);
        return add(rOdd, addv);
    }
    // k < 64: u64 arithmetic
    u64 mod2 = 1ULL << k;
    u64 b = mod2 ? 0 : 0;
    BigInt bm = modPos(base, m);
    u64 bb = bm.d.empty() ? 0 : (bm.d[0] & (mod2 - 1));
    u64 acc = 1ULL & (mod2 - 1);
    BigInt ee = exp;
    while (!ee.isZero()) {
        u64 rem = 0; BigInt q; divmodSmall(ee, 2ULL, q, rem);
        if (rem) acc = (u64)((u128)acc * bb & (mod2 - 1));
        bb = (u64)((u128)bb * bb & (mod2 - 1));
        ee = q;
    }
    (void)b;
    BigInt r2k(acc);
    // CRT
    u64 od = odd.d.empty() ? 1 : odd.d[0];
    u64 xinv = 1;
    for (int it = 0; it < 6; it++) xinv *= 2ULL - od * xinv;
    xinv &= (mod2 - 1);
    u64 ro = rOdd.d.empty() ? 0 : rOdd.d[0];
    u64 diff = (acc + mod2 - (ro & (mod2 - 1))) & (mod2 - 1);
    u64 t = (u64)((u128)diff * xinv & (mod2 - 1));
    BigInt addv = mulSmall(odd, t);
    return add(rOdd, addv);
}

// In-place variant used by the P4 runtime: writes into an existing BigInt so
// the destination vector's capacity is reused across calls (saves one
// malloc/free per powmod).  Errors and edge-case values match powMod().
inline void powModTo(BigInt &out, const BigInt &base, const BigInt &exp, const BigInt &m) {
    if (&out == &base || &out == &exp || &out == &m) {
        BigInt tmp = powMod(base, exp, m);
        out = std::move(tmp);
        return;
    }
    if (m.isZero()) throw std::runtime_error("MYRIAD: modulus is zero");
    if (m.neg) throw std::invalid_argument("MYRIAD: negative modulus");
    if (m.isOne()) { out.d.clear(); out.neg = false; return; }
    if (exp.isNeg()) throw std::invalid_argument("MYRIAD: negative exponent");
    if (exp.isZero()) { out.d.assign(1, 1ULL); out.neg = false; return; }
    if (!base.neg && !exp.neg && base.d.size() <= 1 && exp.d.size() <= 1 && m.d.size() <= 1) {
        u64 ub = base.d.empty() ? 0 : base.d[0];
        u64 ue = exp.d.empty() ? 0 : exp.d[0];
        u64 um = m.d.empty() ? 0 : m.d[0];
        u64 v = powModU64(ub, ue, um);
        out.neg = false;
        if (v == 0) out.d.clear();
        else out.d.assign(1, v);
        return;
    }
    if (m.isOdd()) {
        powModWithCtxTo(out, base, exp, gjPowMontCtx(m), m);
        return;
    }
    BigInt tmp = powMod(base, exp, m);
    out = std::move(tmp);
}

inline BigInt powMod(const BigInt &base, const BigInt &exp, const BigInt &m, const MontCtx &ctx) {
    return powModWithCtx(base, exp, ctx, m);
}
