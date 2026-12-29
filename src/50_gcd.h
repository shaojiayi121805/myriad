// ============================================================
// src/50_gcd.h - binary GCD, Lehmer, half-GCD and extended Euclidean
// ============================================================
// ------------------------------------------------------------
//  Unsigned GCD / extended GCD / modular inverse
// ------------------------------------------------------------
inline BigInt gcdBinary(const BigInt &a, const BigInt &b) {
    BigInt u = absVal(a), v = absVal(b);
    if (u.isZero()) return v;
    if (v.isZero()) return u;
    size_t cap = (u.d.size() > v.d.size() ? u.d.size() : v.d.size()) + 2;
    u.d.reserve(cap); v.d.reserve(cap);
    u64 tzU = u.ctz(), tzV = v.ctz();
    u64 shift = tzU < tzV ? tzU : tzV;
    u.shrBitsInPlace((size_t)tzU);
    v.shrBitsInPlace((size_t)tzV);
    while (!v.isZero()) {
        if (cmpAbs(u, v) > 0) std::swap(u, v);
        v.subAbsInPlace(u);
        if (!v.isZero()) v.shrBitsInPlace((size_t)v.ctz());
    }
    if (shift) u.shlBitsInPlace((size_t)shift);
    return u;
}
inline BigInt gcdLehmer(const BigInt &a, const BigInt &b);   // declared before egcdLehmer
inline BigInt gcd(const BigInt &a, const BigInt &b) {
    if (a.isZero()) return absVal(b);
    if (b.isZero()) return absVal(a);
    if (a.d.size() <= 1 || b.d.size() <= 1) {
        const BigInt &big = (a.d.size() <= 1) ? b : a;
        const BigInt &sm = (a.d.size() <= 1) ? a : b;
        u64 u = sm.d.empty() ? 0ULL : sm.d[0];
        if (u == 0) return absVal(big);
        if (u == 1) return BigInt(1ULL);
        u64 v = modSmall(big, u);
        while (v) { u64 t = u % v; u = v; v = t; }
        return BigInt(u);
    }
        if (a.d.size() >= 2 && b.d.size() >= 2) {       // use fast Lehmer reduction (only X/Y reduction)
        if (a.neg || b.neg) {
            BigInt A = absVal(a), B = absVal(b);
            if (A.isZero()) return B;
            if (B.isZero()) return A;
            return gcdLehmer(A, B);
        }
        return gcdLehmer(a, b);
    }
    return gcdBinary(a, b);
}

// ---------------------------------------------------------------------------
// Lehmer-accelerated Euclidean algorithm
//   Use at most 128-bit approximate quotients for one Euclidean round, accumulate coefficients into 2x2 small matrix (within i64),
//   then multiply matrix back into big integers once. Below 1024 bits, ~100 big divisions compress into ~20 matrix multiplications.
// ---------------------------------------------------------------------------
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
// u64 myriad_lin_sub(u64* r, const u64* a, const u64* b, size_t n, u64 ca, u64 cb)
// r[0..n) = low_n(a*ca - b*cb); returns signed top (a*ca-b*cb) >> (64*n) mod 2^64
".weak gjasm_lin_sub\n"
"gjasm_lin_sub:\n"
"mov r10, qword ptr [rsp+40]\n"
"mov r11, qword ptr [rsp+48]\n"
"push rbx\n"
"push rsi\n"
"push rdi\n"
"push r12\n"
"push r13\n"
"push r14\n"
"push r15\n"
"mov r12, r10\n"
"mov r13, r11\n"
"mov rdi, rdx\n"
"mov rsi, r8\n"
"mov r8, r9\n"
"xor r9d, r9d\n"
"xor r10d, r10d\n"
"xor r11d, r11d\n"
"test r8, r8\n"
"jz .Llj_linsub_done\n"
".Llj_linsub_loop:\n"
"mov rdx, r12\n"
"mulx rbx, rax, qword ptr [rdi]\n"
"add rax, r9\n"
"adc rbx, 0\n"
"mov r9, rbx\n"
"mov rdx, r13\n"
"mulx r15, r14, qword ptr [rsi]\n"
"add r14, r10\n"
"adc r15, 0\n"
"mov r10, r15\n"
"bt r11, 0\n"
"sbb rax, r14\n"
"setc r11b\n"
"mov qword ptr [rcx], rax\n"
"lea rdi, [rdi+8]\n"
"lea rsi, [rsi+8]\n"
"lea rcx, [rcx+8]\n"
"dec r8\n"
"jnz .Llj_linsub_loop\n"
".Llj_linsub_done:\n"
"bt r11, 0\n"
"mov rax, r9\n"
"sbb rax, r10\n"
"pop r15\n"
"pop r14\n"
"pop r13\n"
"pop r12\n"
"pop rdi\n"
"pop rsi\n"
"pop rbx\n"
"ret\n"
".att_syntax prefix\n"
);
#endif

extern "C" u64 myriad_lin_sub(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb);

#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
// void myriad_lin_add(u64* r, const u64* a, const u64* b, size_t n, u64 ca, u64 cb)
// r[0..n+2) = a*ca + b*cb (exact n-limb products sum)
".weak gjasm_lin_add\n"
"gjasm_lin_add:\n"
"mov r10, qword ptr [rsp+40]\n"
"mov r11, qword ptr [rsp+48]\n"
"push rbx\n"
"push rsi\n"
"push rdi\n"
"push r12\n"
"push r13\n"
"push r14\n"
"push r15\n"
"mov r12, r10\n"
"mov r13, r11\n"
"mov rdi, rdx\n"
"mov rsi, r8\n"
"mov r8, r9\n"
"xor r9d, r9d\n"
"xor r10d, r10d\n"
"test r8, r8\n"
"jz .Llj_linadd_done\n"
".Llj_linadd_loop:\n"
"mov rdx, r12\n"
"mulx rbx, rax, qword ptr [rdi]\n"
"mov rdx, r13\n"
"mulx r15, r14, qword ptr [rsi]\n"
"mov r11, r10\n"
"add rax, r9\n"
"adc rbx, 0\n"
"add rax, r14\n"
"adc rbx, r15\n"
"adc rbx, r11\n"
"setc r10b\n"
"mov r9, rbx\n"
"mov qword ptr [rcx], rax\n"
"lea rdi, [rdi+8]\n"
"lea rsi, [rsi+8]\n"
"lea rcx, [rcx+8]\n"
"dec r8\n"
"jnz .Llj_linadd_loop\n"
".Llj_linadd_done:\n"
"mov qword ptr [rcx], r9\n"
"mov qword ptr [rcx+8], r10\n"
"pop r15\n"
"pop r14\n"
"pop r13\n"
"pop r12\n"
"pop rdi\n"
"pop rsi\n"
"pop rbx\n"
"ret\n"
".att_syntax prefix\n"
);
#endif

extern "C" void myriad_lin_add(u64 *r, const u64 *a, const u64 *b, size_t n, u64 ca, u64 cb);

namespace leh {

inline size_t bitCount(const GjVec &v) {
    size_t n = v.size();
    if (!n) return 0;
    return (n - 1) * 64 + (size_t)(64 - clz64(v[n - 1]));
}

inline void trimV(GjVec &v) { while (!v.empty() && v.back() == 0) v.pop_back(); }

struct SNum {
    GjVec a;
    bool neg;
    SNum() : neg(false) {}
    void clear() { a.clear(); neg = false; }
    bool isZero() const { return a.empty(); }
};

inline void setFromBig(SNum &s, const BigInt &b) {
    s.a.assign(b.d.begin(), b.d.end());
    trimV(s.a);
    s.neg = b.neg && !s.a.empty();
}

inline BigInt toBig(const SNum &s) {
    BigInt r;
    r.d = s.a;
    r.neg = s.neg && !s.a.empty();
    return r;
}

// out = in * c, c unsigned
inline void magMul(GjVec &out, const GjVec &in, u64 c) {
    if (c == 0 || in.empty()) { out.clear(); return; }
    out.resize(in.size() + 1);
#if GJ_WIN64_GNU_ASM
    u64 carry = myriad_mul_1(out.data(), in.data(), in.size(), c);
#else
    u64 carry = 0;
    for (size_t i = 0; i < in.size(); i++) {
        u128 p = (u128)in[i] * c + carry;
        out[i] = (u64)p;
        carry = (u64)(p >> 64);
    }
#endif
    out[in.size()] = carry;
    trimV(out);
}

inline void magAdd(GjVec &out, const GjVec &in) {
    if (out.size() < in.size()) out.resize(in.size(), 0);
    size_t n = in.size();
    u64 carry = 0;
#if GJ_WIN64_GNU_ASM
    if (n) carry = myriad_add_n(out.data(), out.data(), in.data(), n);
#else
    for (size_t i = 0; i < n; i++) {
        u64 s = out[i] + in[i];
        u64 c1 = (s < in[i]) ? 1u : 0u;
        u64 s2 = s + carry;
        u64 c2 = (s2 < carry) ? 1u : 0u;
        out[i] = s2;
        carry = c1 | c2;
    }
#endif
    size_t i = n;
    for (; carry && i < out.size(); i++) { u64 s = out[i] + carry; carry = (s < carry) ? 1u : 0u; out[i] = s; }
    if (carry) out.push_back(carry);
}

// out -= in (returns whether borrow occurred, out < in)
inline bool magSub(GjVec &out, const GjVec &in) {
    size_t n = in.size();
    if (n > out.size()) { trimV(out); return true; }
    u64 borrow = 0;
#if GJ_WIN64_GNU_ASM
    if (n) borrow = myriad_sub_n(out.data(), out.data(), in.data(), n);
#else
    for (size_t i = 0; i < n; i++) {
        u64 t = out[i];
        u64 lo = in[i];
        u64 d = t - lo;
        u64 b1 = (t < lo) ? 1u : 0u;
        u64 d2 = d - borrow;
        u64 b2 = (d < borrow) ? 1u : 0u;
        out[i] = d2;
        borrow = b1 | b2;
    }
#endif
    size_t i = n;
    for (; borrow && i < out.size(); i++) { u64 t = out[i]; out[i] = t - borrow; borrow = (t < borrow) ? 1u : 0u; }
    trimV(out);
    return borrow != 0;
}

inline int magCmp(const GjVec &x, const GjVec &y) {
    if (x.size() != y.size()) return x.size() < y.size() ? -1 : 1;
    for (size_t i = x.size(); i-- > 0;) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}

// x and c1*x + c2*y (unsigned); t1/t2/t3 are buffers to avoid per-call allocation
inline void combine(SNum &x, i64 c1, const SNum &y, i64 c2,
                    GjVec &t1, GjVec &t2, GjVec &t3) {
    bool s1 = (c1 < 0) ^ x.neg;
    bool s2 = (c2 < 0) ^ y.neg;
    u64 a1 = (u64)(c1 < 0 ? -c1 : c1);
    u64 a2 = (u64)(c2 < 0 ? -c2 : c2);
    magMul(t1, x.a, a1);
    magMul(t2, y.a, a2);
    bool neg;
    if (s1 == s2) {
        magAdd(t1, t2);
        neg = s1;
    } else {
        int c = magCmp(t1, t2);
        if (c >= 0) {
            magSub(t1, t2);
            neg = s1;
        } else {
            t3.swap(t1);
            t1.swap(t2);
            magSub(t1, t3);
            neg = s2;
        }
    }
    if (t1.empty()) neg = false;
    x.a.swap(t1);
    x.neg = neg;
    if (x.a.empty()) x.neg = false;
}
inline void combineTo(SNum &out, const SNum &x, i64 c1, const SNum &y, i64 c2,
                      GjVec &t1, GjVec &t2, GjVec &t3) {
    bool s1 = (c1 < 0) ^ x.neg;
    bool s2 = (c2 < 0) ^ y.neg;
    u64 a1 = (u64)(c1 < 0 ? -c1 : c1);
    u64 a2 = (u64)(c2 < 0 ? -c2 : c2);
    magMul(t1, x.a, a1);
    magMul(t2, y.a, a2);
    bool neg;
    if (s1 == s2) {
        magAdd(t1, t2);
        neg = s1;
    } else {
        int c = magCmp(t1, t2);
        if (c >= 0) { magSub(t1, t2); neg = s1; }
        else { t3.swap(t1); t1.swap(t2); magSub(t1, t3); neg = s2; }
    }
    if (t1.empty()) neg = false;
    out.a.swap(t1);
    out.neg = neg;
    if (out.a.empty()) out.neg = false;
}

// Accelerated big-integer linear combination: out = c1*x + c2*y, out may alias x/y
// Write out directly with mul_1 / addmul_1 / submul_1, avoiding generic magMul allocation+compare+copy+extra memory.
inline void combineFast(SNum &out, const SNum &x, i64 c1, const SNum &y, i64 c2) {
    u64 a1 = (u64)(c1 < 0 ? -c1 : c1);
    u64 a2 = (u64)(c2 < 0 ? -c2 : c2);
    bool p1 = (a1 != 0 && !x.a.empty());
    bool p2 = (a2 != 0 && !y.a.empty());
    if (!p1 && !p2) { out.a.clear(); out.neg = false; return; }
    if (!p1) { magMul(out.a, y.a, a2); out.neg = (c2 < 0) ^ y.neg; if (out.a.empty()) out.neg = false; return; }
    if (!p2) { magMul(out.a, x.a, a1); out.neg = (c1 < 0) ^ x.neg; if (out.a.empty()) out.neg = false; return; }
    bool s1 = (c1 < 0) ^ x.neg;
    bool s2 = (c2 < 0) ^ y.neg;
    size_t np = x.a.size(), nq = y.a.size();
#if GJ_WIN64_GNU_ASM
    if (s1 == s2) {
        out.a.resize(np + 1);
        u64 carry = myriad_mul_1(out.a.data(), x.a.data(), np, a1);
        out.a[np] = carry;
        if (out.a.size() < nq + 1) out.a.resize(nq + 1, 0);
        u64 c = myriad_addmul1u(out.a.data(), y.a.data(), nq, a2);
        size_t k = nq;
        u128 sm = (u128)out.a[k] + c; out.a[k] = (u64)sm; c = (u64)(sm >> 64);
        k++;
        while (c) {
            if (k == out.a.size()) out.a.push_back(0);
            u128 s2v = (u128)out.a[k] + c; out.a[k] = (u64)s2v; c = (u64)(s2v >> 64);
            k++;
        }
        trimV(out.a);
        out.neg = out.a.empty() ? false : s1;
        return;
    }
        // Sign handling: effective results are positive; if coefficient signs differ and result is negative, negate and adjust tail
    const GjVec *pv, *nv; u64 pm, nm;
    if (!s1) { pv = &x.a; pm = a1; nv = &y.a; nm = a2; }
    else     { pv = &y.a; pm = a2; nv = &x.a; nm = a1; }
    size_t npp = pv->size(), nn = nv->size();
    out.a.resize(npp + 1);
    u64 carry = myriad_mul_1(out.a.data(), pv->data(), npp, pm);
    out.a[npp] = carry;
    if (out.a.size() < nn + 1) out.a.resize(nn + 1, 0);
    u64 br = myriad_submul_ret(out.a.data(), nv->data(), nn, nm);
    u64 v0 = out.a[nn];
    out.a[nn] = v0 - br;
    bool borrow = (v0 < br);
    size_t k = nn + 1;
    while (borrow && k < out.a.size()) {
        u64 v = out.a[k]; out.a[k] = v - 1; borrow = (v == 0); k++;
    }
    if (borrow) {
        size_t L = out.a.size();
        u64 c = 1;
        for (size_t t = 0; t < L; t++) {
            u128 v = (u128)(~out.a[t]) + c;
            out.a[t] = (u64)v; c = (u64)(v >> 64);
        }
        trimV(out.a);
        out.neg = out.a.empty() ? false : true;
    } else {
        trimV(out.a);
        out.neg = false;
    }
#else
    GjVec t1, t2;
    magMul(t1, x.a, a1);
    magMul(t2, y.a, a2);
    bool neg;
    if (s1 == s2) { magAdd(t1, t2); neg = s1; }
    else {
        int cmp = magCmp(t1, t2);
        if (cmp >= 0) { magSub(t1, t2); neg = s1; }
        else { GjVec z(t1); t1 = t2; magSub(t1, z); neg = s2; }
    }
    out.a.swap(t1); out.neg = out.a.empty() ? false : neg;
#endif
}

// 64-bit small-quotient division (GMP div1 method3): q estimated by small quotient, 3-bit branch handling
static inline u64 div1Fast64(u64 n, u64 d, u64 &rem) {
    if ((d >> 61) != 0 || n >= (d << 3)) {
        u64 q = n / d; rem = n - q * d; return q;
    }
    return div1Small(n, d, rem);
}
// GMP mpn_hgcd2 port: reduce 128-bit integers (ah:al, bh:bl),
// newX = m00*X + m01*Y, newY = m10*X + m11*Y; returns true on success.
inline u64 div2_gmp(u64 &rh, u64 &rl, u64 n1, u64 n0, u64 d1, u64 d0) {
    u64 q = 0;
    int ncnt = clz64(n1);
    int dcnt = clz64(d1) - ncnt;
    d1 = (d1 << dcnt) + (d0 >> 1 >> (63 - dcnt));
    d0 <<= dcnt;
    do {
        q <<= 1;
        u64 mask;
        if (__builtin_expect(n1 == d1, 0)) mask = 0 - (u64)(n0 >= d0);
        else mask = 0 - (u64)(n1 > d1);
        q -= mask;
        u64 s0 = mask & d0, s1 = mask & d1;
        u64 t0 = n0 - s0; u64 br = (n0 < s0);
        n0 = t0; n1 = n1 - s1 - br;
        d0 = (d1 << 63) | (d0 >> 1);
        d1 >>= 1;
    } while (dcnt--);
    rh = n1; rl = n0;
    return q;
}

struct HMat { i64 m00, m01, m10, m11; };
__attribute__((noinline)) inline bool hgcd2_leh(u64 ah, u64 al, u64 bh, u64 bl, HMat &M) {
    i64 &m00 = M.m00; i64 &m01 = M.m01; i64 &m10 = M.m10; i64 &m11 = M.m11;
    if (ah < 2 || bh < 2) return false;
    u64 u00, u01, u10, u11;
    if (ah > bh || (ah == bh && al > bl)) {
        u128 t = (((u128)ah << 64) | al) - (((u128)bh << 64) | bl);
        ah = (u64)(t >> 64); al = (u64)t;
        if (ah < 2) return false;
        u00 = u01 = u11 = 1; u10 = 0;
    } else {
        u128 t = (((u128)bh << 64) | bl) - (((u128)ah << 64) | al);
        bh = (u64)(t >> 64); bl = (u64)t;
        if (bh < 2) return false;
        u00 = u10 = u11 = 1; u01 = 0;
    }
    if (ah < bh) goto subtract_a;
    for (;;) {
        if (ah == bh) goto done;
        if (ah < ((u64)1 << 32)) {
            ah = (ah << 32) + (al >> 32);
            bh = (bh << 32) + (bl >> 32);
            break;
        }
        {
            u128 t = (((u128)ah << 64) | al) - (((u128)bh << 64) | bl);
            ah = (u64)(t >> 64); al = (u64)t;
        }
        if (ah < 2) goto done;
        if (ah <= bh) { u01 += u00; u11 += u10; }
        else {
            u64 q; u64 rr0, rr1;
            q = div2_gmp(rr1, rr0, ah, al, bh, bl);
            ah = rr1; al = rr0;
            if (ah < 2) { u01 += q * u00; u11 += q * u10; goto done; }
            q++;
            u01 += q * u00; u11 += q * u10;
        }
    subtract_a:
        if (ah == bh) goto done;
        if (bh < ((u64)1 << 32)) {
            ah = (ah << 32) + (al >> 32);
            bh = (bh << 32) + (bl >> 32);
            goto subtract_a1;
        }
        {
            u128 t = (((u128)bh << 64) | bl) - (((u128)ah << 64) | al);
            bh = (u64)(t >> 64); bl = (u64)t;
        }
        if (bh < 2) goto done;
        if (bh <= ah) { u00 += u01; u10 += u11; }
        else {
            u64 q; u64 rr0, rr1;
            q = div2_gmp(rr1, rr0, bh, bl, ah, al);
            bh = rr1; bl = rr0;
            if (bh < 2) { u00 += q * u01; u10 += q * u11; goto done; }
            q++;
            u00 += q * u01; u10 += q * u11;
        }
    }
    for (;;) {
        ah -= bh;
        if (ah < ((u64)1 << 33)) break;
        if (ah <= bh) { u01 += u00; u11 += u10; }
        else {
            u64 rem; u64 q = div1Fast64(ah, bh, rem); ah = rem;
            if (ah < ((u64)1 << 33)) { u01 += q * u00; u11 += q * u10; break; }
            q++;
            u01 += q * u00; u11 += q * u10;
        }
    subtract_a1:
        bh -= ah;
        if (bh < ((u64)1 << 33)) break;
        if (bh <= ah) { u00 += u01; u10 += u11; }
        else {
            u64 rem; u64 q = div1Fast64(bh, ah, rem); bh = rem;
            if (bh < ((u64)1 << 33)) { u00 += q * u01; u10 += q * u11; break; }
            q++;
            u00 += q * u01; u10 += q * u11;
        }
    }
done:
    m00 = (i64)u11; m01 = -(i64)u01; m10 = -(i64)u10; m11 = (i64)u00;
    return true;
}
inline BigInt bigFromU128(u128 v) {
    BigInt r;
    u64 lo = (u64)v, hi = (u64)(v >> 64);
    if (lo) r.d.push_back(lo);
    if (hi) r.d.push_back(hi);
    return r;
}
inline u128 lowU128(const GjVec &v) {
    u64 lo = v.size() > 0 ? v[0] : 0;
    u64 hi = v.size() > 1 ? v[1] : 0;
    return ((u128)hi << 64) | lo;
}
inline BigInt signedMulRow(const SNum &row, i128 c) {
    if (c == 0 || row.a.empty()) return BigInt();
    u128 mag = (c < 0) ? (u128)(-c) : (u128)c;
    BigInt p = mul(toBig(row), bigFromU128(mag));
    if (p.isZero()) return p;
    if (c < 0) p.neg = !p.neg;
    return p;
}
// Low 128 bits of floor(v / 2^s)
inline u128 extract128(const GjVec &v, size_t s) {
    size_t wi = s >> 6, sh = s & 63;
    u64 lo = (wi < v.size()) ? v[wi] : 0;
    u64 mid = (wi + 1 < v.size()) ? v[wi + 1] : 0;
    u64 hi = (wi + 2 < v.size()) ? v[wi + 2] : 0;
    u64 lo2, hi2;
    if (sh == 0) { lo2 = lo; hi2 = mid; }
    else {
        lo2 = (lo >> sh) | (mid << (64 - sh));
        hi2 = (mid >> sh) | (hi << (64 - sh));
    }
    return ((u128)hi2 << 64) | lo2;
}

// out = in * m (m up to 128 bits), using u64 limb mul/addmul without BigInt allocation
inline void magMul128(GjVec &out, const GjVec &in, u128 m) {
    if (m == 0 || in.empty()) { out.clear(); return; }
    u64 m0 = (u64)m, m1 = (u64)(m >> 64);
    size_t n = in.size();
    out.assign(n + (m1 ? 2 : 1), 0);
#if GJ_WIN64_GNU_ASM
    u64 carry = 0;
    if (m0) carry = myriad_mul_1(out.data(), in.data(), n, m0);
    out[n] = carry;
    if (m1) {
        u64 c = myriad_addmul1u(out.data() + 1, in.data(), n, m1);
        out[n + 1] = c;
    }
#else
    u64 c = 0;
    for (size_t i = 0; i < n; i++) {
        u128 p = (u128)in[i] * m0 + c;
        out[i] = (u64)p; c = (u64)(p >> 64);
    }
    out[n] = c;
    if (m1) {
        c = 0;
        for (size_t i = 0; i < n; i++) {
            u128 p = (u128)in[i] * m1 + (u128)out[i + 1] + c;
            out[i + 1] = (u64)p; c = (u64)(p >> 64);
        }
        out[n + 1] = c;
    }
#endif
    trimV(out);
}

// out = c1*x + c2*y (signed 128-bit coefficients), into BigInt without BigInt mul allocations
inline void linearCombine128(BigInt &out, const SNum &x, i128 c1, const SNum &y, i128 c2,
                             GjVec &t1, GjVec &t2) {
    u128 a1 = (c1 < 0) ? (u128)(-c1) : (u128)c1;
    u128 a2 = (c2 < 0) ? (u128)(-c2) : (u128)c2;
    bool s1 = (c1 < 0) ^ x.neg;
    bool s2 = (c2 < 0) ^ y.neg;
    magMul128(t1, x.a, a1);
    magMul128(t2, y.a, a2);
    bool neg;
    if (s1 == s2) {
        magAdd(t1, t2);
        neg = s1;
    } else {
        int c = magCmp(t1, t2);
        if (c >= 0) { magSub(t1, t2); neg = s1; }
        else { GjVec z; z.swap(t1); t1.swap(t2); magSub(t1, z); neg = s2; }
    }
    if (t1.empty()) neg = false;
    out.d.swap(t1);
    out.neg = neg;
    if (out.d.empty()) out.neg = false;
}



// ---------------------------------------------------------------------------
// Fixed-capacity Lehmer core for <=58-limb operands: pointers + no heap in hot loop
// ---------------------------------------------------------------------------
template<size_t CAP>
struct FB {
    u64 d[CAP];
    size_t n;
    bool neg;
    FB() : n(0), neg(false) {}
};
template<size_t CAP>
inline void fTrim(FB<CAP> &v) { while (v.n && v.d[v.n - 1] == 0) v.n--; if (!v.n) v.neg = false; }
template<size_t CAP>
inline size_t fBitCount(const FB<CAP> &v) {
    if (!v.n) return 0;
    return (v.n - 1) * 64 + (size_t)(64 - clz64(v.d[v.n - 1]));
}
template<size_t CAP>
inline void fSetBig(FB<CAP> &v, const BigInt &b) {
    size_t n = b.d.size();
    if (n > CAP) n = CAP;
    for (size_t i = 0; i < n; i++) v.d[i] = b.d[i];
    v.n = n; v.neg = b.neg && n;
    fTrim(v);
    if (v.n + 2 < CAP) { v.d[v.n] = 0; v.d[v.n+1] = 0; v.d[v.n+2] = 0; }
}
template<size_t CAP>
inline BigInt fToBig(const FB<CAP> &v) {
    BigInt r;
    r.d.assign(v.d, v.d + v.n);
    r.neg = v.neg && v.n;
    return r;
}
template<size_t CAP>
inline void fToBigInto(BigInt &r, const FB<CAP> &v) {
    r.d.assign(v.d, v.d + v.n);
    r.neg = v.neg && v.n;
}
template<size_t CAP>
inline int fCmp(const FB<CAP> &x, const FB<CAP> &y) {
    if (x.n != y.n) return x.n < y.n ? -1 : 1;
    for (size_t i = x.n; i-- > 0;) if (x.d[i] != y.d[i]) return x.d[i] < y.d[i] ? -1 : 1;
    return 0;
}
template<size_t CAP>
inline void fMul128Raw(FB<CAP> &out, const u64 *in, size_t n, u128 m) {
    if (m == 0 || n == 0) { out.n = 0; out.neg = false; return; }
    u64 m0 = (u64)m, m1 = (u64)(m >> 64);
    if (m0) {
        u64 cy = myriad_mul_1(out.d, in, n, m0);
        out.d[n] = cy; out.n = n + (cy != 0);
    } else {
        for (size_t i = 0; i <= n; i++) out.d[i] = 0;
        out.n = n;
    }
    if (m1) {
        u64 c = myriad_addmul1u(out.d + 1, in, n, m1);
        out.d[n + 1] = c; out.n = n + 1 + (c != 0);
        while (out.n && out.d[out.n - 1] == 0) out.n--;
    }
    if (!out.n) out.neg = false;
}
template<size_t CAP>
inline void fLinear128(FB<CAP> &out, const FB<CAP> &x, i128 c1, const FB<CAP> &y, i128 c2,
                       FB<CAP> &t1, FB<CAP> &t2) {
    u128 a1 = (c1 < 0) ? (u128)(-c1) : (u128)c1;
    u128 a2 = (c2 < 0) ? (u128)(-c2) : (u128)c2;
    bool s1 = (c1 < 0) ^ x.neg, s2 = (c2 < 0) ^ y.neg;
    fMul128Raw(t1, x.d, x.n, a1);
    fMul128Raw(t2, y.d, y.n, a2);
    if (s1 == s2) {
        size_t L = t1.n > t2.n ? t1.n : t2.n;
        u64 cy = 0;
        for (size_t i = 0; i < L; i++) {
            u128 z = (u128)(i < t1.n ? t1.d[i] : 0) + (i < t2.n ? t2.d[i] : 0) + cy;
            out.d[i] = (u64)z; cy = (u64)(z >> 64);
        }
        out.n = L;
        if (cy && out.n < CAP) out.d[out.n++] = cy;
        out.neg = out.n ? s1 : false; fTrim(out); return;
    }
    int c = t1.n != t2.n ? (t1.n < t2.n ? -1 : 1) : 0;
    if (!c) for (size_t i = t1.n; i-- > 0;) if (t1.d[i] != t2.d[i]) { c = t1.d[i] < t2.d[i] ? -1 : 1; break; }
    const FB<CAP> *a = &t1, *b = &t2; bool sn = s1;
    if (c < 0) { a = &t2; b = &t1; sn = s2; }
    u64 br = 0;
    for (size_t i = 0; i < a->n; i++) {
        u64 bi = i < b->n ? b->d[i] : 0;
        u128 sub=(u128)bi+br; u64 lo=(u64)sub; u64 hi=(u64)(sub>>64);
        u64 t=a->d[i]; out.d[i]=t-lo; br=(t<lo)||(hi!=0);
    }
    out.n = a->n; out.neg = out.n ? sn : false; fTrim(out);
}
template<size_t CAP>
inline void fLinear64(FB<CAP> &out, const FB<CAP> &x, i64 c1, const FB<CAP> &y, i64 c2,
                      FB<CAP> &t1, FB<CAP> &t2) {
    u64 a1 = (u64)(c1 < 0 ? -c1 : c1), a2 = (u64)(c2 < 0 ? -c2 : c2);
    bool s1 = (c1 < 0) ^ x.neg, s2 = (c2 < 0) ^ y.neg;
    fMul128Raw(t1, x.d, x.n, (u128)a1);
    fMul128Raw(t2, y.d, y.n, (u128)a2);
    if (s1 == s2) {
        size_t L = t1.n > t2.n ? t1.n : t2.n;
        u64 cy = 0;
        for (size_t i = 0; i < L; i++) {
            u128 z = (u128)(i < t1.n ? t1.d[i] : 0) + (i < t2.n ? t2.d[i] : 0) + cy;
            out.d[i] = (u64)z; cy = (u64)(z >> 64);
        }
        out.n = L;
        if (cy && out.n < CAP) out.d[out.n++] = cy;
        out.neg = out.n ? s1 : false; fTrim(out); return;
    }
    int c = t1.n != t2.n ? (t1.n < t2.n ? -1 : 1) : 0;
    if (!c) for (size_t i = t1.n; i-- > 0;) if (t1.d[i] != t2.d[i]) { c = t1.d[i] < t2.d[i] ? -1 : 1; break; }
    const FB<CAP> *a = &t1, *b = &t2; bool sn = s1;
    if (c < 0) { a = &t2; b = &t1; sn = s2; }
    u64 br = 0;
    for (size_t i = 0; i < a->n; i++) {
        u64 bi = i < b->n ? b->d[i] : 0;
        u128 sub = (u128)bi + br; u64 lo = (u64)sub; u64 hi = (u64)(sub >> 64);
        u64 t = a->d[i]; out.d[i] = t - lo; br = (t < lo) || (hi != 0);
    }
    out.n = a->n; out.neg = out.n ? sn : false; fTrim(out);
}
template<size_t CAP>
inline void fCombine(FB<CAP> &out, const FB<CAP> &x, i64 c1, const FB<CAP> &y, i64 c2) {
    u64 a1 = (u64)(c1 < 0 ? -c1 : c1);
    u64 a2 = (u64)(c2 < 0 ? -c2 : c2);
    bool p1 = a1 != 0 && x.n != 0;
    bool p2 = a2 != 0 && y.n != 0;
    if (!p1 && !p2) { out.n = 0; out.neg = false; return; }
    if (!p1) {
        u64 cy = myriad_mul_1(out.d, y.d, y.n, a2); out.d[y.n] = cy;
        out.n = y.n + (cy != 0); out.neg = ((c2 < 0) ^ y.neg) && out.n; fTrim(out); return;
    }
    if (!p2) {
        u64 cy = myriad_mul_1(out.d, x.d, x.n, a1); out.d[x.n] = cy;
        out.n = x.n + (cy != 0); out.neg = ((c1 < 0) ^ x.neg) && out.n; fTrim(out); return;
    }
    bool s1 = (c1 < 0) ^ x.neg, s2 = (c2 < 0) ^ y.neg;
    size_t np = x.n, nq = y.n;
    if (s1 == s2) {
        size_t nmax = np > nq ? np : nq;
        size_t ndiff = np > nq ? np - nq : nq - np;
        if (false && ndiff <= 1 && nmax + 2 <= CAP) {
            if (np < nmax) { const_cast<FB<CAP>*>(&x)->d[np] = 0; }
            if (nq < nmax) { const_cast<FB<CAP>*>(&y)->d[nq] = 0; }
            myriad_lin_add(out.d, x.d, y.d, nmax, a1, a2);
            out.n = nmax + 2; out.neg = s1; fTrim(out); return;
        }
        u64 cy = myriad_mul_1(out.d, x.d, np, a1);
        out.d[np] = cy;
        size_t L = np + 1;
        for (size_t i = L; i < nq + 1; i++) out.d[i] = 0;
        if (L < nq + 1) L = nq + 1;
        u64 c = myriad_addmul1u(out.d, y.d, nq, a2);
        size_t k = nq;
        while (c) {
            u128 z = (u128)out.d[k] + c; out.d[k] = (u64)z; c = (u64)(z >> 64); k++;
            if (k > L) { if (L < CAP) out.d[L] = 0; L = k; }
        }
        if (L > np + 1) { /* trailing zeros already set up to nq, carry chain initialized via out.d[nq] existing */ }
        out.n = L; out.neg = s1; fTrim(out); return;
    }
    const FB<CAP> *pv, *nv; u64 pm, nm;
    if (!s1) { pv = &x; pm = a1; nv = &y; nm = a2; }
    else     { pv = &y; pm = a2; nv = &x; nm = a1; }
    size_t npp = pv->n, nn = nv->n;
    size_t nmax = npp > nn ? npp : nn;
    size_t ndiff = npp > nn ? npp - nn : nn - npp;
    if (false && ndiff <= 1 && nmax + 2 <= CAP) {
        if (npp < nmax) { const_cast<FB<CAP>*>(pv)->d[npp] = 0; }
        if (nn < nmax)  { const_cast<FB<CAP>*>(nv)->d[nn] = 0; }
        u64 hi = myriad_lin_sub(out.d, pv->d, nv->d, nmax, pm, nm);
        if ((i64)hi >= 0) {
            out.n = nmax;
            if (hi) { out.d[out.n++] = hi; }
            out.neg = false; fTrim(out);
        } else {
            u64 c = 1;
            for (size_t i = 0; i < nmax; i++) { u128 v = (u128)(~out.d[i]) + c; out.d[i] = (u64)v; c = (u64)(v >> 64); }
            u64 top = (u64)(~hi) + c;
            out.n = nmax;
            if (top) out.d[out.n++] = top;
            out.neg = out.n != 0; fTrim(out);
        }
        return;
    }
    u64 cy = myriad_mul_1(out.d, pv->d, npp, pm);
    out.d[npp] = cy;
    size_t L = npp + 1;
    for (size_t i = L; i < nn + 1; i++) out.d[i] = 0;
    if (L < nn + 1) L = nn + 1;
    u64 br = myriad_submul_ret(out.d, nv->d, nn, nm);
    u64 v0 = out.d[nn]; out.d[nn] = v0 - br;
    bool borrow = (v0 < br);
    size_t k = nn + 1;
    while (borrow && k < L) { u64 v = out.d[k]; out.d[k] = v - 1; borrow = (v == 0); k++; }
    if (borrow) {
        u64 c = 1;
        for (size_t i = 0; i < L; i++) { u128 v = (u128)(~out.d[i]) + c; out.d[i] = (u64)v; c = (u64)(v >> 64); }
        out.n = L; out.neg = true; fTrim(out);
    } else { out.n = L; out.neg = false; fTrim(out); }
}

template<size_t CAP>
inline void fSubMulPos(FB<CAP> &out, const FB<CAP> &x, u64 cx, const FB<CAP> &y, u64 cy) {
    if (cy == 0 || y.n == 0) {
        if (cx == 0 || x.n == 0) { out.n = 0; out.neg = false; return; }
        u64 c = myriad_mul_1(out.d, x.d, x.n, cx); out.d[x.n] = c;
        out.n = x.n + (c != 0); out.neg = false; fTrim(out); return;
    }
    size_t np = x.n, nq = y.n;
    u64 cyy = myriad_mul_1(out.d, x.d, np, cx); out.d[np] = cyy;
    size_t L = np + 1;
    for (size_t i = L; i < nq + 1; i++) out.d[i] = 0;
    if (L < nq + 1) L = nq + 1;
    u64 br = myriad_submul_ret(out.d, y.d, nq, cy);
    u64 v0 = out.d[nq]; out.d[nq] = v0 - br;
    bool borrow = (v0 < br);
    size_t k = nq + 1;
    while (borrow && k < L) { u64 v = out.d[k]; out.d[k] = v - 1; borrow = (v == 0); k++; }
    if (borrow) {
        u64 c = 1;
        for (size_t i = 0; i < L; i++) { u128 v = (u128)(~out.d[i]) + c; out.d[i] = (u64)v; c = (u64)(v >> 64); }
        out.n = L; out.neg = true; fTrim(out);
    } else { out.n = L; out.neg = false; fTrim(out); }
}

template<size_t CAP>
struct FU {
    u64 d[CAP];
    size_t n;
    FU() : n(0) {}
};
template<size_t CAP>
inline void fUTrim(FU<CAP> &v) { while (v.n && v.d[v.n - 1] == 0) v.n--; }
template<size_t CAP>
inline size_t fUBits(const FU<CAP> &v) { return v.n ? (v.n - 1) * 64 + (size_t)(64 - clz64(v.d[v.n - 1])) : 0; }
template<size_t CAP>
inline void fUFromBig(FU<CAP> &o, const BigInt &b) {
    size_t n = b.d.size(); if (n > CAP) n = CAP;
    for (size_t i = 0; i < n; i++) o.d[i] = b.d[i];
    o.n = n; fUTrim(o);
}
template<size_t CAP>
inline BigInt fUToBig(const FU<CAP> &v) {
    BigInt r; r.d.assign(v.d, v.d + v.n); r.neg = false; return r;
}
template<size_t CAP>
inline void fUToFB(FB<CAP> &o, const FU<CAP> &v) {
    for (size_t i = 0; i < v.n; i++) o.d[i] = v.d[i];
    o.n = v.n; o.neg = false;
}

extern "C" int myriad_lehmer2_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak gjasm_lehmer2_eq\n"
".p2align 5\n"
"gjasm_lehmer2_eq:\n"
"push rbx\n""push rbp\n""push rdi\n""push rsi\n""push r12\n""push r13\n""push r14\n""push r15\n"
"mov rdi, rcx\n""mov rsi, rdx\n"
"mov r10, qword ptr [rsp+112]\n""mov r11, qword ptr [rsp+120]\n""mov r12, qword ptr [rsp+128]\n"
"mov rcx, qword ptr [rsp+104]\n""xor r14d, r14d\n""xor r15d, r15d\n"
".Lmyriad_l2_loop:\n"
"mov rdx, r10\n""mulx rbx, rax, qword ptr [r8]\n"
"mov rdx, r11\n""mulx r13, rbp, qword ptr [r9]\n"
"sub rax, rbp\n""sbb rbx, r13\n""mov r13, r14\n""sar r13, 63\n""add rax, r14\n""adc rbx, r13\n""mov r14, rbx\n""mov qword ptr [rdi], rax\n"
"mov rdx, qword ptr [rsp+136]\n""mulx rbx, rax, qword ptr [r9]\n"
"mov rdx, r12\n""mulx r13, rbp, qword ptr [r8]\n"
"sub rax, rbp\n""sbb rbx, r13\n""mov r13, r15\n""sar r13, 63\n""add rax, r15\n""adc rbx, r13\n""mov r15, rbx\n""mov qword ptr [rsi], rax\n"
"lea r8, [r8+8]\n""lea r9, [r9+8]\n""lea rdi, [rdi+8]\n""lea rsi, [rsi+8]\n""dec rcx\n""jnz .Lmyriad_l2_loop\n"
"mov qword ptr [rdi], r14\n""mov qword ptr [rsi], r15\n"
"test r14, r14\n""js .Lmyriad_l2_fail\n""test r15, r15\n""js .Lmyriad_l2_fail\n""mov eax, 1\n""jmp .Lmyriad_l2_done\n"
".Lmyriad_l2_fail:\n""xor eax, eax\n"
".Lmyriad_l2_done:\n"
"pop r15\n""pop r14\n""pop r13\n""pop r12\n""pop rsi\n""pop rdi\n""pop rbp\n""pop rbx\n""ret\n"
".att_syntax prefix\n");
#endif

extern "C" int myriad_lehmer2_add_eq(u64 *ox, u64 *oy, const u64 *x, const u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak gjasm_lehmer2_add_eq\n"
".p2align 5\n"
"gjasm_lehmer2_add_eq:\n"
"push rbx\n""push rbp\n""push rdi\n""push rsi\n""push r12\n""push r13\n""push r14\n""push r15\n"
"mov rdi, rcx\n""mov rsi, rdx\n"
"mov r10, qword ptr [rsp+112]\n""mov r11, qword ptr [rsp+120]\n""mov r12, qword ptr [rsp+128]\n"
"mov rcx, qword ptr [rsp+104]\n""xor r14d, r14d\n""xor r15d, r15d\n"
".Lmyriad_l2a_loop:\n"
"mov rdx, r10\n""mulx rbx, rax, qword ptr [r8]\n"
"mov rdx, r11\n""mulx r13, rbp, qword ptr [r9]\n"
"add rax, rbp\n""adc rbx, r13\n""add rax, r14\n""adc rbx, 0\n""mov r14, rbx\n""mov qword ptr [rdi], rax\n"
"mov rdx, qword ptr [rsp+136]\n""mulx rbx, rax, qword ptr [r9]\n"
"mov rdx, r12\n""mulx r13, rbp, qword ptr [r8]\n"
"add rax, rbp\n""adc rbx, r13\n""add rax, r15\n""adc rbx, 0\n""mov r15, rbx\n""mov qword ptr [rsi], rax\n"
"lea r8, [r8+8]\n""lea r9, [r9+8]\n""lea rdi, [rdi+8]\n""lea rsi, [rsi+8]\n""dec rcx\n""jnz .Lmyriad_l2a_loop\n"
"mov qword ptr [rdi], r14\n""mov qword ptr [rsi], r15\n""mov eax, 1\n"
"pop r15\n""pop r14\n""pop r13\n""pop r12\n""pop rsi\n""pop rdi\n""pop rbp\n""pop rbx\n""ret\n"
".att_syntax prefix\n");
#endif
extern "C" int gjasm_lehmer2_eq_ip(u64 *x, u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
extern "C" int gjasm_lehmer2_add_ip(u64 *x, u64 *y, size_t n, u64 a00, u64 a01, u64 a10, u64 a11);
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak gjasm_lehmer2_eq_ip\n"
".p2align 5\n"
"gjasm_lehmer2_eq_ip:\n"
"push rbx\n""push rbp\n""push rdi\n""push rsi\n""push r12\n""push r13\n""push r14\n""push r15\n"
"mov rdi, rcx\n""mov rsi, rdx\n"
"mov r10, r9\n""mov r11, qword ptr [rsp+104]\n""mov r12, qword ptr [rsp+112]\n"
"mov rcx, r8\n""xor r14d, r14d\n""xor r15d, r15d\n"
".Lmyriad_l2ip_loop:\n"
"mov rdx, r10\n""mulx rbx, rax, qword ptr [rdi]\n"
"mov rdx, r11\n""mulx r13, rbp, qword ptr [rsi]\n"
"sub rax, rbp\n""sbb rbx, r13\n""mov r13, r14\n""sar r13, 63\n""add rax, r14\n""adc rbx, r13\n""mov r14, rbx\n"
"mov rdx, qword ptr [rsp+120]\n""mulx rbx, rbp, qword ptr [rsi]\n"
"mov rdx, r12\n""mulx r13, r8, qword ptr [rdi]\n"
"sub rbp, r8\n""sbb rbx, r13\n""mov r13, r15\n""sar r13, 63\n""add rbp, r15\n""adc rbx, r13\n""mov r15, rbx\n"
"mov qword ptr [rdi], rax\n""mov qword ptr [rsi], rbp\n"
"lea rdi, [rdi+8]\n""lea rsi, [rsi+8]\n""dec rcx\n""jnz .Lmyriad_l2ip_loop\n"
"mov qword ptr [rdi], r14\n""mov qword ptr [rsi], r15\n"
"test r14, r14\n""js .Lmyriad_l2ip_fail\n""test r15, r15\n""js .Lmyriad_l2ip_fail\n""mov eax, 1\n""jmp .Lmyriad_l2ip_done\n"
".Lmyriad_l2ip_fail:\n""xor eax, eax\n"
".Lmyriad_l2ip_done:\n"
"pop r15\n""pop r14\n""pop r13\n""pop r12\n""pop rsi\n""pop rdi\n""pop rbp\n""pop rbx\n""ret\n"
".att_syntax prefix\n");
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak gjasm_lehmer2_add_ip\n"
".p2align 5\n"
"gjasm_lehmer2_add_ip:\n"
"push rbx\n""push rbp\n""push rdi\n""push rsi\n""push r12\n""push r13\n""push r14\n""push r15\n"
"mov rdi, rcx\n""mov rsi, rdx\n"
"mov r10, r9\n""mov r11, qword ptr [rsp+104]\n""mov r12, qword ptr [rsp+112]\n"
"mov rcx, r8\n""xor r14d, r14d\n""xor r15d, r15d\n"
".Lmyriad_l2aip_loop:\n"
"mov rdx, r10\n""mulx rbx, rax, qword ptr [rdi]\n"
"mov rdx, r11\n""mulx r13, rbp, qword ptr [rsi]\n"
"add rax, rbp\n""adc rbx, r13\n""add rax, r14\n""adc rbx, 0\n""mov r14, rbx\n"
"mov rdx, qword ptr [rsp+120]\n""mulx rbx, rbp, qword ptr [rsi]\n"
"mov rdx, r12\n""mulx r13, r8, qword ptr [rdi]\n"
"add rbp, r8\n""adc rbx, r13\n""add rbp, r15\n""adc rbx, 0\n""mov r15, rbx\n"
"mov qword ptr [rdi], rax\n""mov qword ptr [rsi], rbp\n"
"lea rdi, [rdi+8]\n""lea rsi, [rsi+8]\n""dec rcx\n""jnz .Lmyriad_l2aip_loop\n"
"mov qword ptr [rdi], r14\n""mov qword ptr [rsi], r15\n""mov eax, 1\n"
"pop r15\n""pop r14\n""pop r13\n""pop r12\n""pop rsi\n""pop rdi\n""pop rbp\n""pop rbx\n""ret\n"
".att_syntax prefix\n");
#endif
inline int myriad_lehmer2_eq_ip(u64 *x, u64 *y, size_t n,
                                u64 a00, u64 a01, u64 a10, u64 a11) {
    if (n == 0) { x[0] = 0; y[0] = 0; return 1; }
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_lehmer2_eq_ip(x, y, n, a00, a01, a10, a11);
#endif
    i64 cx = 0, cy = 0;
    for (size_t i = 0; i < n; i++) {
        u64 xi = x[i], yi = y[i];
        u128 dx = (u128)a00 * xi - (u128)a01 * yi + (u128)(i128)cx;
        u128 dy = (u128)a11 * yi - (u128)a10 * xi + (u128)(i128)cy;
        x[i] = (u64)dx; cx = (i64)(u64)(dx >> 64);
        y[i] = (u64)dy; cy = (i64)(u64)(dy >> 64);
    }
    x[n] = (u64)cx; y[n] = (u64)cy;
    return (cx >= 0 && cy >= 0) ? 1 : 0;
}
inline int myriad_lehmer2_add_ip(u64 *x, u64 *y, size_t n,
                                 u64 a00, u64 a01, u64 a10, u64 a11) {
    if (n == 0) { x[0] = 0; y[0] = 0; return 1; }
#if GJ_WIN64_GNU_ASM
    if (gj_fastMulAsm()) return gjasm_lehmer2_add_ip(x, y, n, a00, a01, a10, a11);
#endif
    u64 cx = 0, cy = 0;
    for (size_t i = 0; i < n; i++) {
        u64 xi = x[i], yi = y[i];
        u128 tx = (u128)a00 * xi + (u128)a01 * yi + cx;
        u128 ty = (u128)a11 * yi + (u128)a10 * xi + cy;
        x[i] = (u64)tx; cx = (u64)(tx >> 64);
        y[i] = (u64)ty; cy = (u64)(ty >> 64);
    }
    x[n] = cx; y[n] = cy;
    return 1;
}
template<size_t CAP>
inline bool fLehmer2Add(FU<CAP> &ox, FU<CAP> &oy, const FU<CAP> &x, const FU<CAP> &y,
                        u64 a00, u64 a01, u64 a10, u64 a11) {
    if (x.n == 0 || x.n > 32 || x.n != y.n || x.n + 4 > CAP) return false;
    size_t n = x.n;
    myriad_lehmer2_add_eq(ox.d, oy.d, x.d, y.d, n, a00, a01, a10, a11);
    size_t lx = n + 1; while (lx && ox.d[lx - 1] == 0) lx--; ox.n = lx;
    if (lx + 2 < CAP) { ox.d[lx] = 0; ox.d[lx+1] = 0; ox.d[lx+2] = 0; }
    size_t ly = n + 1; while (ly && oy.d[ly - 1] == 0) ly--; oy.n = ly;
    if (ly + 2 < CAP) { oy.d[ly] = 0; oy.d[ly+1] = 0; oy.d[ly+2] = 0; }
    return true;
}

template<size_t CAP>
inline bool fLehmer2(FB<CAP> &ox, FB<CAP> &oy, const FB<CAP> &x, const FB<CAP> &y,
                     u64 a00, u64 a01, u64 a10, u64 a11) {
    if (x.n == 0 || x.n + 4 > CAP || y.n > x.n || x.n - y.n > 3) return false;
    size_t n = x.n;
    for (size_t i = y.n; i < n; i++) if (y.d[i] != 0) return false;
    int ok = myriad_lehmer2_eq(ox.d, oy.d, x.d, y.d, n, a00, a01, a10, a11);
    if (!ok) return false;
    size_t lx = n + 1; while (lx && ox.d[lx - 1] == 0) lx--; ox.n = lx;
    if (lx + 2 < CAP) { ox.d[lx] = 0; ox.d[lx+1] = 0; ox.d[lx+2] = 0; }
    size_t ly = n + 1; while (ly && oy.d[ly - 1] == 0) ly--; oy.n = ly;
    if (ly + 2 < CAP) { oy.d[ly] = 0; oy.d[ly+1] = 0; oy.d[ly+2] = 0; }
    return true;
}

// out = cx*x + cy*y, all unsigned, out must not alias inputs
template<size_t CAP>
inline void fUAddMul(FU<CAP> &out, const FU<CAP> &x, u64 cx, const FU<CAP> &y, u64 cy) {
    bool px = (cx != 0 && x.n != 0), py = (cy != 0 && y.n != 0);
    if (!px && !py) { out.n = 0; return; }
    if (!px) {
        u64 c = myriad_mul_1(out.d, y.d, y.n, cy); out.d[y.n] = c;
        out.n = y.n + (c != 0); fUTrim(out); return;
    }
    if (!py) {
        u64 c = myriad_mul_1(out.d, x.d, x.n, cx); out.d[x.n] = c;
        out.n = x.n + (c != 0); fUTrim(out); return;
    }
    size_t np = x.n, nq = y.n;
    u64 c0 = myriad_mul_1(out.d, x.d, np, cx);
    out.d[np] = c0;
    size_t L = np + 1;
    for (size_t i = L; i < nq + 1; i++) out.d[i] = 0;
    if (L < nq + 1) L = nq + 1;
    u64 c = myriad_addmul1u(out.d, y.d, nq, cy);
    size_t k = nq;
    while (c) {
        u128 z = (u128)out.d[k] + c; out.d[k] = (u64)z; c = (u64)(z >> 64); k++;
        if (k > L) { if (L < CAP) out.d[L] = 0; L = k; }
    }
    out.n = L; fUTrim(out);
}
// out = cx*x - cy*y, guaranteed nonnegative; returns false on unexpected borrow
template<size_t CAP, class VX, class VY>
inline bool fUSubMul(FB<CAP> &out, const VX &x, u64 cx, const VY &y, u64 cy) {
    if (cy == 0 || y.n == 0) {
        if (cx == 0 || x.n == 0) { out.n = 0; return true; }
        u64 c = myriad_mul_1(out.d, x.d, x.n, cx); out.d[x.n] = c;
        out.n = x.n + (c != 0); while (out.n && out.d[out.n - 1] == 0) out.n--; return true;
    }
    size_t np = x.n, nq = y.n;
    u64 cyy = myriad_mul_1(out.d, x.d, np, cx); out.d[np] = cyy;
    size_t L = np + 1;
    for (size_t i = L; i < nq + 1; i++) out.d[i] = 0;
    if (L < nq + 1) L = nq + 1;
    u64 br = myriad_submul_ret(out.d, y.d, nq, cy);
    u64 v0 = out.d[nq]; out.d[nq] = v0 - br;
    bool borrow = (v0 < br);
    size_t k = nq + 1;
    while (borrow && k < L) { u64 v = out.d[k]; out.d[k] = v - 1; borrow = (v == 0); k++; }
    if (borrow) { out.n = 0; return false; }
    out.n = L; while (out.n && out.d[out.n - 1] == 0) out.n--;
    if (out.n + 2 < CAP) { out.d[out.n] = 0; out.d[out.n+1] = 0; out.d[out.n+2] = 0; }
    return true;
}

template<bool WANTY, size_t CAP>
inline BigInt egcdLehmerFixed(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut) {
    FB<CAP> bs[4];
    FU<CAP> us[6];
    FB<CAP> *pX=&bs[0], *pY=&bs[1], *qX=&bs[2], *qY=&bs[3];
    FU<CAP> *pU0=&us[0], *pU1=&us[1], *pV0=&us[2], *pV1=&us[3];
    FU<CAP> *qU0=&us[4], *qU1=&us[5];
    FU<CAP> bsV0, bsV1, bsQV0, bsQV1;
    FU<CAP> *qV0=&bsQV0, *qV1=&bsQV1;
    if (WANTY) { pV0=&bsV0; pV1=&bsV1; }
    int sgn = 1;
    fSetBig(*pX, a); fSetBig(*pY, b);
    pU0->d[0] = 1; pU0->n = 1; pU1->n = 0;
    if (WANTY) { pV0->n = 0; pV1->d[0] = 1; pV1->n = 1; }
    auto swapVals = [&]() {
        FB<CAP>* t = pX; pX = pY; pY = t;
        FU<CAP>* u = pU0; pU0 = pU1; pU1 = u;
        if (WANTY) { FU<CAP>* v = pV0; pV0 = pV1; pV1 = v; }
        sgn = -sgn;
    };
    auto plainStep = [&]() {
        BigInt BX = fToBig(*pX), BY = fToBig(*pY), Q, R;
        divmod(BX, BY, Q, R);
        bool firstU = (pU1->n == 0 && pU0->n == 1 && pU0->d[0] == 1);
        if (firstU) {
            qU0->n = 0;
            qU1->d[0] = 1; qU1->n = 1;
        } else {
            BigInt u0 = fUToBig(*pU0), u1 = fUToBig(*pU1);
            BigInt nu1 = add(u0, mul(Q, u1));
            fUFromBig(*qU0, u1);
            fUFromBig(*qU1, nu1);
        }
        FU<CAP>* tu = pU0; pU0 = qU0; qU0 = tu;
        tu = pU1; pU1 = qU1; qU1 = tu;
        if (WANTY) {
            bool firstV = (pV0->n == 0 && pV1->n == 1 && pV1->d[0] == 1);
            if (firstV) {
                qV0->d[0] = 1; qV0->n = 1;
                size_t nq = Q.d.size(); if (nq > CAP) nq = CAP;
                for (size_t i = 0; i < nq; i++) qV1->d[i] = Q.d[i];
                qV1->n = nq; fUTrim(*qV1);
            } else {
                BigInt v0 = fUToBig(*pV0), v1 = fUToBig(*pV1);
                BigInt nv1 = add(v0, mul(Q, v1));
                fUFromBig(*qV0, v1);
                fUFromBig(*qV1, nv1);
            }
            FU<CAP>* tv = pV0; pV0 = qV0; qV0 = tv;
            tv = pV1; pV1 = qV1; qV1 = tv;
        }
        FB<CAP>* t = pX; pX = pY; pY = t;
        fSetBig(*pY, R);
        sgn = -sgn;
    };
    size_t guard = 0;
    for (;;) {
        if (pY->n == 0) break;
        if (++guard > 200000) break;
        size_t by = fBitCount(*pY), bx = fBitCount(*pX);
        if (bx < by) { swapVals(); continue; }
        if (bx <= 62) {
            u64 orr = pX->n ? pX->d[0] : 0, rr = pY->n ? pY->d[0] : 0;
            i64 os = 1, ss = 0, ot = 0, tt = 1;
            while (rr) {
                u64 q = orr / rr; u64 rem = orr - q * rr;
                orr = rr; rr = rem;
                i64 ns = os - (i64)((u64)q * (u64)ss); os = ss; ss = ns;
                i64 nt = ot - (i64)((u64)q * (u64)tt); ot = tt; tt = nt;
            }
            FB<CAP> a0, a1, xr, yr, t1, t2;
            fUToFB(a0, *pU0); fUToFB(a1, *pU1);
            fLinear64(xr, a0, os, a1, -ot, t1, t2);
            if (sgn < 0 && xr.n) xr.neg = !xr.neg;
            fToBigInto(xOut, xr);
            if (WANTY) {
                FB<CAP> b0, b1;
                fUToFB(b0, *pV0); fUToFB(b1, *pV1);
                fLinear64(yr, b0, -os, b1, ot, t1, t2);
                if (sgn < 0 && yr.n) yr.neg = !yr.neg;
                fToBigInto(yOut, yr);
            } else { yOut.d.clear(); yOut.neg = false; }
            return BigInt(orr);
        }
        size_t sh = (bx > 128) ? (bx - 128) : 0;
        if (by <= sh) { plainStep(); continue; }
        u128 Xh, Yh;
        if (bx >= 128) {
            size_t wi = sh >> 6, so = sh & 63;
            u64 x0, x1, x2, y0, y1, y2;
            if (__builtin_expect(wi + 2 < pY->n + 3, 1)) {
                x0 = pX->d[wi]; x1 = pX->d[wi + 1]; x2 = pX->d[wi + 2];
                y0 = pY->d[wi]; y1 = pY->d[wi + 1]; y2 = pY->d[wi + 2];
            } else {
                x0 = wi < pX->n ? pX->d[wi] : 0; x1 = wi + 1 < pX->n ? pX->d[wi + 1] : 0; x2 = wi + 2 < pX->n ? pX->d[wi + 2] : 0;
                y0 = wi < pY->n ? pY->d[wi] : 0; y1 = wi + 1 < pY->n ? pY->d[wi + 1] : 0; y2 = wi + 2 < pY->n ? pY->d[wi + 2] : 0;
            }
            u64 lo2, hi2, ylo2, yhi2;
            if (so == 0) { lo2 = x0; hi2 = x1; ylo2 = y0; yhi2 = y1; }
            else {
                lo2 = (x0 >> so) | (x1 << (64 - so)); hi2 = (x1 >> so) | (x2 << (64 - so));
                ylo2 = (y0 >> so) | (y1 << (64 - so)); yhi2 = (y1 >> so) | (y2 << (64 - so));
            }
            Xh = ((u128)hi2 << 64) | lo2; Yh = ((u128)yhi2 << 64) | ylo2;
        } else {
            unsigned lsh = (unsigned)(128 - bx);
            Xh = ((u128)pX->d[0] | ((u128)pX->d[1] << 64)) << lsh;
            Yh = ((u128)pY->d[0] | ((u128)pY->d[1] << 64)) << lsh;
        }
        leh::HMat hm{1, 0, 0, 1};
        int ok = hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm) ? 1 : 0;
        if (!ok) { plainStep(); continue; }
        i64 m00=hm.m00, m01=hm.m01, m10=hm.m10, m11=hm.m11;
        u64 a00=(u64)m00, a01=(u64)(-m01), a10=(u64)(-m10), a11=(u64)m11;
        bool okv = fLehmer2(*qX, *qY, *pX, *pY, a00, a01, a10, a11);
        if (!okv) { okv = fUSubMul(*qX, *pX, a00, *pY, a01); okv = okv && fUSubMul(*qY, *pY, a11, *pX, a10); }
        if (!okv) { plainStep(); continue; }
        if (!fLehmer2Add(*qU0, *qU1, *pU0, *pU1, a00, a01, a10, a11)) {
            fUAddMul(*qU0, *pU0, a00, *pU1, a01);
            fUAddMul(*qU1, *pU0, a10, *pU1, a11);
        }
        if (WANTY) {
            if (!fLehmer2Add(*qV0, *qV1, *pV0, *pV1, a00, a01, a10, a11)) {
                fUAddMul(*qV0, *pV0, a00, *pV1, a01);
                fUAddMul(*qV1, *pV0, a10, *pV1, a11);
            }
        }
        FB<CAP>* t = pX; pX = qX; qX = t;
        t = pY; pY = qY; qY = t;
        FU<CAP>* u = pU0; pU0 = qU0; qU0 = u;
        u = pU1; pU1 = qU1; qU1 = u;
        if (WANTY) {
            FU<CAP>* v = pV0; pV0 = qV0; qV0 = v;
            v = pV1; pV1 = qV1; qV1 = v;
        }
    }
    FB<CAP> xr, yr;
    for (size_t i = 0; i < pU0->n; i++) xr.d[i] = pU0->d[i];
    xr.n = pU0->n; xr.neg = false;
    if (sgn < 0 && xr.n) xr.neg = true;
    fToBigInto(xOut, xr);
    if (WANTY) {
        for (size_t i = 0; i < pV0->n; i++) yr.d[i] = pV0->d[i];
        yr.n = pV0->n; yr.neg = (yr.n != 0);
        if (sgn < 0 && yr.n) yr.neg = !yr.neg;
        fToBigInto(yOut, yr);
    } else { yOut.d.clear(); yOut.neg = false; }
    return fToBig(*pX);
}
// ---------------------------------------------------------------------------
// Fixed-capacity positive-operand Lehmer core (fast path for a,b >= 0).
// Rows are unsigned magnitudes with separate sign flags and logical lengths;
// buffers are allocated once with zero headroom so the paired lehmer2 asm
// kernels can update (value rows) and (coefficient rows) in one pass each.
// ---------------------------------------------------------------------------
struct FRow {
    u64 *p; size_t n; bool neg;
};
inline size_t frBits(const FRow &r) {
    return r.n ? (r.n - 1) * 64 + (size_t)(64 - clz64(r.p[r.n - 1])) : 0;
}
inline void frTrim(FRow &r) { while (r.n && r.p[r.n - 1] == 0) r.n--; if (!r.n) r.neg = false; }
inline BigInt frToBig(const FRow &r) {
    BigInt z; z.d.assign(r.p, r.p + r.n); z.neg = (r.n != 0) && r.neg; return z;
}
inline void frCopyBig(FRow &dst, const BigInt &v, size_t cap) {
    size_t n = v.d.size(); if (n > cap) n = cap;
    if (n) std::memcpy(dst.p, v.d.data(), n * sizeof(u64));
    dst.n = n; dst.neg = (n != 0) && v.neg; frTrim(dst);
}
inline void frCopyRow(FRow &dst, const FRow &src) {
    if (dst.p == src.p) { dst.n = src.n; dst.neg = src.neg; return; }
    if (src.n) std::memcpy(dst.p, src.p, src.n * sizeof(u64));
    dst.n = src.n; dst.neg = src.neg && dst.n; frTrim(dst);
}
static inline void lehmerIpMul3(u64 v0, u64 v1, u64 v2, u64 m, u64 out[4]) {
    u128 z = (u128)v0 * m; out[0] = (u64)z;
    z = (u128)v1 * m + (u64)(z >> 64); out[1] = (u64)z;
    z = (u128)v2 * m + (u64)(z >> 64); out[2] = (u64)z;
    out[3] = (u64)(z >> 64);
}
static inline bool lehmerIpGeMulSub(u64 x0, u64 x1, u64 x2, u64 cx,
                                    u64 y0, u64 y1, u64 y2, u64 cy, u64 thresh) {
    u64 A[4], B[4];
    lehmerIpMul3(x0, x1, x2, cx, A);
    lehmerIpMul3(y0, y1, y2, cy, B);
    u64 d[4]; u64 br = 0;
    for (int i = 0; i < 4; i++) {
        u64 bi = B[i] + br;
        u64 br1 = (bi < B[i]);
        u64 t = A[i] - bi;
        u64 br2 = (A[i] < bi);
        d[i] = t;
        br = br1 | br2;
    }
    if (br) return false;
    if (thresh == 0) return true;
    if (d[1] | d[2] | d[3]) return true;
    return d[0] >= thresh;
}
// Cheap 192-bit-prefix check that both Lehmer rows stay non-negative.
// The in-place asm kernel overwrites its inputs, so this must be checked first.
static inline bool lehmerIpPrecheck(const FRow &X, const FRow &Y, size_t bx,
                                    u64 p00, u64 q01, u64 q10, u64 p11) {
    size_t shift = bx > 192 ? bx - 192 : 0;
    size_t wi = shift >> 6; unsigned so = (unsigned)(shift & 63);
    auto getl = [&](const FRow &r, size_t i) -> u64 { return i < r.n ? r.p[i] : 0; };
    auto ex3 = [&](const FRow &r, u64 out[3]) {
        u64 a0 = getl(r, wi), a1 = getl(r, wi + 1), a2 = getl(r, wi + 2), a3 = getl(r, wi + 3);
        if (so == 0) { out[0] = a0; out[1] = a1; out[2] = a2; }
        else {
            out[0] = (a0 >> so) | (a1 << (64 - so));
            out[1] = (a1 >> so) | (a2 << (64 - so));
            out[2] = (a2 >> so) | (a3 << (64 - so));
        }
    };
    u64 x3[3], y3[3]; ex3(X, x3); ex3(Y, y3);
    u64 thr1 = shift ? q01 : 0, thr2 = shift ? q10 : 0;
    if (!lehmerIpGeMulSub(x3[0], x3[1], x3[2], p00, y3[0], y3[1], y3[2], q01, thr1)) return false;
    if (!lehmerIpGeMulSub(y3[0], y3[1], y3[2], p11, x3[0], x3[1], x3[2], q10, thr2)) return false;
    return true;
}
template<bool WANTY>
inline BigInt egcdLehmerPos(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut) {
    size_t mx = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
    size_t cap = mx * 2 + 64;
    if (cap < 128) cap = 128;
    std::vector<u64> store(cap * 4, 0);
    FRow X{store.data() + 0 * cap, 0, false}, Y{store.data() + 1 * cap, 0, false};
    FRow R0{store.data() + 2 * cap, 0, false}, R1{store.data() + 3 * cap, 0, false};
    auto frCopyBig2 = [&](FRow &dst, const BigInt &v) {
        size_t n = v.d.size(); if (n > cap) n = cap;
        if (n) std::memcpy(dst.p, v.d.data(), n * sizeof(u64));
        dst.n = n; dst.neg = (n != 0) && v.neg; frTrim(dst);
    };
    frCopyBig2(X, a);
    frCopyBig2(Y, b);
    R0.p[0] = 1; R0.n = 1; R0.neg = false;
    R1.n = 0; R1.neg = false;
    auto fallbackGeneric = [&]() -> BigInt {
        BigInt r0 = a, r1 = b, s0(1ULL), s1(0ULL), t0(0ULL), t1(1ULL);
        if (cmpAbs(r0, r1) < 0) {
            std::swap(r0, r1); std::swap(s0, s1); std::swap(t0, t1);
        }
        while (!r1.isZero()) {
            BigInt q, r;
            divmodAbs(r0, r1, q, r);
            BigInt ns = sub(s0, mul(q, s1));
            BigInt nt = sub(t0, mul(q, t1));
            r0 = std::move(r1); r1 = std::move(r);
            s0 = std::move(s1); s1 = std::move(ns);
            t0 = std::move(t1); t1 = std::move(nt);
        }
        xOut = s0; xOut.norm();
        if (WANTY) { yOut = t0; yOut.norm(); } else yOut = BigInt();
        return r0;
    };
    size_t guard = 0;
    auto plainStep = [&]() {
        BigInt BX = frToBig(X), BY = frToBig(Y), Q, R;
        divmod(BX, BY, Q, R);
        SNum s0, s1;
        s0.a.assign(R0.p, R0.p + R0.n); s0.neg = R0.neg && R0.n;
        s1.a.assign(R1.p, R1.p + R1.n); s1.neg = R1.neg && R1.n;
        BigInt oldR1 = toBig(s1);
        BigInt n1 = sub(toBig(s0), mul(Q, oldR1));
        frCopyBig2(X, BY);
        frCopyBig2(Y, R);
        frCopyBig2(R0, oldR1);
        frCopyBig2(R1, n1);
    };

    for (;;) {
        if (Y.n == 0) break;
        if (++guard > 200000) break;
        size_t bx = frBits(X), by = frBits(Y);
        if (bx < by) { std::swap(X, Y); std::swap(R0, R1); continue; }
        if (bx <= 62) {
            u64 orr = X.n ? X.p[0] : 0, rr = Y.n ? Y.p[0] : 0;
            i128 os = 1, ss = 0, ot = 0, tt = 1;
            while (rr) {
                u64 q = orr / rr; u64 rem = orr - q * rr;
                orr = rr; rr = rem;
                i128 ns = os - (i128)q * ss; os = ss; ss = ns;
                i128 nt = ot - (i128)q * tt; ot = tt; tt = nt;
            }
            SNum s0, s1;
            s0.a.assign(R0.p, R0.p + R0.n); s0.neg = R0.neg && R0.n;
            s1.a.assign(R1.p, R1.p + R1.n); s1.neg = R1.neg && R1.n;
            GjVec t1, t2;
            linearCombine128(xOut, s0, os, s1, ot, t1, t2);
            if (WANTY) {
                BigInt g = BigInt(orr);
                BigInt prod = mul(xOut, a);
                BigInt num = sub(g, prod);
                BigInt remTmp;
                if (num.isNeg()) {
                    BigInt q, r;
                    divmodAbs(absVal(num), b, q, r);
                    q.neg = !q.isZero();
                    yOut = q;
                } else {
                    divmodAbs(num, b, yOut, remTmp);
                }
            } else yOut = BigInt();
            return BigInt(orr);
        }
        size_t sh = (bx > 128) ? (bx - 128) : 0;
        if (by <= sh) { plainStep(); continue; }
        u128 Xh, Yh;
        auto top128 = [&](const FRow &r, size_t bits) -> u128 {
            if (bits >= 128) {
                size_t wi = sh >> 6, so = sh & 63;
                u64 a0 = wi < r.n ? r.p[wi] : 0;
                u64 a1 = wi + 1 < r.n ? r.p[wi + 1] : 0;
                u64 a2 = wi + 2 < r.n ? r.p[wi + 2] : 0;
                if (so == 0) return ((u128)a1 << 64) | a0;
                u64 lo = (a0 >> so) | (a1 << (64 - so));
                u64 hi = (a1 >> so) | (a2 << (64 - so));
                return ((u128)hi << 64) | lo;
            }
            unsigned lsh = (unsigned)(128 - bits);
            u64 lo = r.n > 0 ? r.p[0] : 0;
            u64 hi = r.n > 1 ? r.p[1] : 0;
            return (((u128)hi << 64) | lo) << lsh;
        };
        if (bx >= 128) { Xh = top128(X, bx); Yh = top128(Y, by); }
        else { Xh = top128(X, bx); Yh = top128(Y, by); }
        HMat hm{1, 0, 0, 1};
        if (!hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm)) {
            plainStep(); continue;
        }
        i64 m00 = hm.m00, m01 = hm.m01, m10 = hm.m10, m11 = hm.m11;
        if (m00 < 0 || m11 < 0 || m01 > 0 || m10 > 0 || m00 == 0 || m11 == 0) {
            plainStep(); continue;
        }
        u64 p00 = (u64)m00, q01 = (u64)(-m01), q10 = (u64)(-m10), p11 = (u64)m11;
        size_t nv = X.n;
        if (nv != Y.n || nv + 2 > cap) { plainStep(); continue; }
        if (!lehmerIpPrecheck(X, Y, bx, p00, q01, q10, p11)) { plainStep(); continue; }
        for (size_t i = Y.n; i < nv; i++) Y.p[i] = 0;
        int ok = myriad_lehmer2_eq_ip(X.p, Y.p, nv, p00, q01, q10, p11);
        if (!ok) return fallbackGeneric();
        size_t lx = nv + 1; while (lx && X.p[lx - 1] == 0) lx--;
        size_t ly = nv + 1; while (ly && Y.p[ly - 1] == 0) ly--;
        if (lx == 0) return fallbackGeneric();
        X.n = lx; X.neg = false;
        Y.n = ly; Y.neg = false;
        size_t nc = R0.n > R1.n ? R0.n : R1.n;
        if (nc + 2 > cap) return fallbackGeneric();
        bool old0nz = R0.n != 0, old1nz = R1.n != 0;
        bool old0neg = R0.neg, old1neg = R1.neg;
        bool s0 = old0nz ? old0neg : !(old1nz && old1neg);
        bool s1 = old1nz ? old1neg : !(old0nz && old0neg);
        if (!old0nz && !old1nz) { s0 = s1 = false; }
        for (size_t i = R0.n; i < nc; i++) R0.p[i] = 0;
        for (size_t i = R1.n; i < nc; i++) R1.p[i] = 0;
        if (nc) myriad_lehmer2_add_ip(R0.p, R1.p, nc, p00, q01, q10, p11);
        size_t l0 = nc ? nc + 1 : 0, l1 = nc ? nc + 1 : 0;
        while (l0 && R0.p[l0 - 1] == 0) l0--;
        while (l1 && R1.p[l1 - 1] == 0) l1--;
        R0.n = l0; R0.neg = (l0 != 0) && s0;
        R1.n = l1; R1.neg = (l1 != 0) && s1;
    }
    BigInt gEnd = frToBig(X);
    xOut = frToBig(R0);
    xOut.norm();
    if (WANTY) {
        if (b.isZero()) yOut = BigInt();
        else {
            BigInt prod = mul(xOut, a);
            BigInt num = sub(gEnd, prod);
            BigInt remTmp;
            if (num.isNeg()) {
                BigInt q;
                divmodAbs(absVal(num), b, q, remTmp);
                q.neg = !q.isZero();
                yOut = q;
            } else {
                divmodAbs(num, b, yOut, remTmp);
            }
        }
    } else yOut = BigInt();
    return gEnd;
}
} // namespace leh
template<bool WANTY>
inline BigInt egcdHalf(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut);
template<bool WANTY>
inline BigInt egcdLehmerT(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut) {
    using namespace leh;
    {
        size_t mx = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
        if (mx <= 18) return egcdLehmerFixed<WANTY, 24>(a, b, xOut, yOut);
        if (mx <= 34) return egcdLehmerFixed<WANTY, 40>(a, b, xOut, yOut);
        if (mx <= 54) return egcdLehmerFixed<WANTY, 60>(a, b, xOut, yOut);
        if (mx <= 58) return egcdLehmerFixed<WANTY, 72>(a, b, xOut, yOut);
    }
    {
        size_t mxh = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
        if (!a.neg && !b.neg && mxh >= ::myriad::tuning::egcdHalfMin() && mxh > (size_t)::myriad::tuning::egcdHalfStop())
            return egcdHalf<WANTY>(a, b, xOut, yOut);
    }
    if (!a.neg && !b.neg) return egcdLehmerPos<WANTY>(a, b, xOut, yOut);
    SNum X, Y, r0a, r1a;
    setFromBig(X, a);
    setFromBig(Y, b);
    r0a.a.assign(1, 1);            // coefficient of original a in X
    r1a.a.assign(1, 0);            // coefficient of original a in Y
    if (magCmp(X.a, Y.a) < 0) {                  // ensure X >= Y
        X.a.swap(Y.a); { bool t = X.neg; X.neg = Y.neg; Y.neg = t; }
        r0a.a.swap(r1a.a); { bool t = r0a.neg; r0a.neg = r1a.neg; r1a.neg = t; }
    }

    // one full BigInt Euclidean step (rare fallback)
    auto plainStep = [&]() {
        BigInt BX = toBig(X), BY = toBig(Y);
        BigInt Q, R;
        divmod(BX, BY, Q, R);
        if (r1a.a.size() <= 1) {
            // Fast path: r1a is a scalar, compute r1a' = r0a - Q*r1a with limb ops
            u64 c = r1a.a.empty() ? 0ULL : r1a.a[0];
            SNum prod;
            if (c != 0 && !Q.isZero()) {
                size_t nq = Q.d.size();
                prod.a.resize(nq + 1);
                u64 cy = myriad_mul_1(prod.a.data(), Q.d.data(), nq, c);
                prod.a[nq] = cy;
                trimV(prod.a);
                prod.neg = Q.neg ^ r1a.neg;
                if (prod.a.empty()) prod.neg = false;
            }
            bool s1 = r0a.neg, s2 = !prod.neg; // r0a + (-prod)
            SNum nr1;
            if (r0a.a.empty()) { nr1.a.swap(prod.a); nr1.neg = prod.a.empty() ? false : !prod.neg; }
            else if (prod.a.empty()) { nr1.a = r0a.a; nr1.neg = r0a.neg; }
            else if (s1 == s2) {
                nr1.a = r0a.a;
                magAdd(nr1.a, prod.a);
                nr1.neg = nr1.a.empty() ? false : s1;
            } else {
                int cmp = magCmp(r0a.a, prod.a);
                if (cmp >= 0) {
                    nr1.a = r0a.a; magSub(nr1.a, prod.a); nr1.neg = nr1.a.empty() ? false : s1;
                } else {
                    nr1.a = prod.a; magSub(nr1.a, r0a.a); nr1.neg = nr1.a.empty() ? false : s2;
                }
            }
            r0a.a.swap(r1a.a); { bool t = r0a.neg; r0a.neg = r1a.neg; r1a.neg = t; }
            r1a.a.swap(nr1.a); r1a.neg = nr1.neg;
        } else {
            BigInt n0a = toBig(r1a);
            BigInt n1a = sub(toBig(r0a), mul(Q, toBig(r1a)));
            setFromBig(r0a, n0a);
            setFromBig(r1a, n1a);
        }
        X.a.swap(Y.a); X.neg = Y.neg;
        Y.a.assign(R.d.begin(), R.d.end());
        Y.neg = false;
    };
    SNum nX, nY, o0, o2;                   // double buffers, reserve to avoid realloc
    r0a.a.reserve(96); r1a.a.reserve(96);
    nX.a.reserve(96); nY.a.reserve(96);
    o0.a.reserve(96); o2.a.reserve(96);

    size_t guard = 0;
    for (;;) {
        if (Y.isZero()) break;
        if (++guard > 200000) break;

        size_t by = bitCount(Y.a), bx = bitCount(X.a);
        if (bx < by) {                               // swap X/Y and coefficient rows
            X.a.swap(Y.a); { bool t = X.neg; X.neg = Y.neg; Y.neg = t; }
            r0a.a.swap(r1a.a); { bool t = r0a.neg; r0a.neg = r1a.neg; r1a.neg = t; }
            continue;
        }
        if (bx <= 62) {                              // small tail: u64 extended Euclid
            u64 orr = (u64)lowU128(X.a), rr = (u64)lowU128(Y.a);
            i128 os = 1, ss = 0, ot = 0, tt = 1;
            while (rr) {
                u64 q = orr / rr;
                u64 rem = orr - q * rr;
                orr = rr; rr = rem;
                i128 ns = os - (i128)q * ss; os = ss; ss = ns;
                i128 nt = ot - (i128)q * tt; ot = tt; tt = nt;
            }
            linearCombine128(xOut, r0a, os, r1a, ot, o0.a, o2.a);
            if (WANTY) {
                // y = (g - x*a) / b, exact division
                BigInt g = BigInt(orr);
                BigInt prod = mul(xOut, a);
                BigInt num = sub(g, prod);
                BigInt remTmp;
                if (num.isNeg()) {
                    BigInt q, r;
                    divmodAbs(absVal(num), b, q, r);
                    q.neg = !q.isZero();
                    yOut = q;
                } else {
                    divmodAbs(num, b, yOut, remTmp);
                }
            } else yOut = BigInt();
            return BigInt(orr);
        }
        size_t s = (bx > 128) ? (bx - 128) : 0;      // top 128 bits of X window

        bool needPlain = (by <= s) || (bx < by);
        if (needPlain) {
            plainStep();
            continue;
        }

        u128 Xh, Yh;
        if (bx >= 128) { Xh = extract128(X.a, s); Yh = extract128(Y.a, s); }
        else {
            unsigned lsh = (unsigned)(128 - bx);
            Xh = lowU128(X.a) << lsh;
            Yh = lowU128(Y.a) << lsh;
        }
        i64 m00 = 1, m01 = 0, m10 = 0, m11 = 1;
        int steps = 0;
        { leh::HMat hm{m00, m01, m10, m11}; if (hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm)) { m00=hm.m00; m01=hm.m01; m10=hm.m10; m11=hm.m11; steps = 1; } }

        if (steps == 0) {
            plainStep();
            continue;
        }

        combineFast(nX, X, m00, Y, m01);
        combineFast(nY, X, m10, Y, m11);
        if (nX.neg || nY.neg) {                       // invalid batch: fallback
            plainStep();
            continue;
        }

        combineFast(o0, r0a, m00, r1a, m01);
        combineFast(o2, r1a, m11, r0a, m10);
        r0a.a.swap(o0.a); r0a.neg = o0.neg;
        r1a.a.swap(o2.a); r1a.neg = o2.neg;
        X.a.swap(nX.a); X.neg = nX.neg;
        Y.a.swap(nY.a); Y.neg = nY.neg;
    }
    xOut = toBig(r0a);
    xOut.norm();
    BigInt gEnd = toBig(X);
    gEnd.norm();
    if (WANTY) {
        if (b.isZero()) yOut = BigInt();
        else {
            BigInt prod = mul(xOut, a);
            BigInt num = sub(gEnd, prod);
            BigInt remTmp;
            if (num.isNeg()) {
                BigInt q;
                divmodAbs(absVal(num), b, q, remTmp);
                q.neg = !q.isZero();
                yOut = q;
            } else {
                divmodAbs(num, b, yOut, remTmp);
            }
        }
    } else yOut = BigInt();
    return gEnd;
}
inline BigInt egcdLehmer(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut) {
    return egcdLehmerT<true>(a, b, xOut, yOut);
}
// Compute x coefficient (for modular inverse); if b has common factor, coefficient may be meaningless
inline BigInt egcdLehmerX(const BigInt &a, const BigInt &b, BigInt &xOut) {
    BigInt dummy;
    return egcdLehmerT<false>(a, b, xOut, dummy);
}
// GCD-only Lehmer acceleration: no coefficients; each round only does 2 big combines
template<size_t CAP>
inline BigInt gcdLehmerFixed(const BigInt &a, const BigInt &b) {
    using namespace leh;
    std::vector<FB<CAP>> bs(4);
    FB<CAP> *pX = &bs[0], *pY = &bs[1], *qX = &bs[2], *qY = &bs[3];
    fSetBig(*pX, a); fSetBig(*pY, b);
    if (fCmp(*pX, *pY) < 0) { FB<CAP>* t = pX; pX = pY; pY = t; }
    auto plainStep = [&]() {
        BigInt BX = fToBig(*pX), BY = fToBig(*pY), Q, R;
        divmod(BX, BY, Q, R);
        FB<CAP>* t = pX; pX = pY; pY = t;
        fSetBig(*pY, R);
    };
    for (;;) {
        if (pY->n == 0) break;
        size_t bx = fBitCount(*pX), by = fBitCount(*pY);
        if (bx < by) { FB<CAP>* t = pX; pX = pY; pY = t; continue; }
        if (bx <= 62) {
            u64 xv = pX->n ? pX->d[0] : 0, yv = pY->n ? pY->d[0] : 0;
            while (yv) { u64 r = xv % yv; xv = yv; yv = r; }
            return BigInt(xv);
        }
        size_t sh = (bx > 128) ? (bx - 128) : 0;
        if (by <= sh) { plainStep(); continue; }
        u128 Xh, Yh;
        if (bx >= 128) {
            size_t wi = sh >> 6, so = sh & 63;
            u64 x0, x1, x2, y0, y1, y2;
            if (__builtin_expect(wi + 2 < pX->n + 3 && wi + 2 < pY->n + 3, 1)) {
                x0 = pX->d[wi]; x1 = pX->d[wi + 1]; x2 = pX->d[wi + 2];
                y0 = pY->d[wi]; y1 = pY->d[wi + 1]; y2 = pY->d[wi + 2];
            } else {
                x0 = wi < pX->n ? pX->d[wi] : 0; x1 = wi + 1 < pX->n ? pX->d[wi + 1] : 0; x2 = wi + 2 < pX->n ? pX->d[wi + 2] : 0;
                y0 = wi < pY->n ? pY->d[wi] : 0; y1 = wi + 1 < pY->n ? pY->d[wi + 1] : 0; y2 = wi + 2 < pY->n ? pY->d[wi + 2] : 0;
            }
            u64 lo2, hi2, ylo2, yhi2;
            if (so == 0) { lo2 = x0; hi2 = x1; ylo2 = y0; yhi2 = y1; }
            else {
                lo2 = (x0 >> so) | (x1 << (64 - so)); hi2 = (x1 >> so) | (x2 << (64 - so));
                ylo2 = (y0 >> so) | (y1 << (64 - so)); yhi2 = (y1 >> so) | (y2 << (64 - so));
            }
            Xh = ((u128)hi2 << 64) | lo2; Yh = ((u128)yhi2 << 64) | ylo2;
        } else {
            unsigned lsh = (unsigned)(128 - bx);
            u64 x0 = pX->n > 0 ? pX->d[0] : 0, x1 = pX->n > 1 ? pX->d[1] : 0;
            u64 y0 = pY->n > 0 ? pY->d[0] : 0, y1 = pY->n > 1 ? pY->d[1] : 0;
            Xh = ((u128)x0 | ((u128)x1 << 64)) << lsh;
            Yh = ((u128)y0 | ((u128)y1 << 64)) << lsh;
        }
        leh::HMat hm{1, 0, 0, 1};
        if (!hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm)) { plainStep(); continue; }
        u64 a00 = (u64)hm.m00, a01 = (u64)(-hm.m01), a10 = (u64)(-hm.m10), a11 = (u64)hm.m11;
        bool ok = fLehmer2(*qX, *qY, *pX, *pY, a00, a01, a10, a11);
        if (!ok) { ok = fUSubMul(*qX, *pX, a00, *pY, a01); ok = ok && fUSubMul(*qY, *pY, a11, *pX, a10); }
        if (!ok) { plainStep(); continue; }
        FB<CAP>* t = pX; pX = qX; qX = t;
        t = pY; pY = qY; qY = t;
    }
    return fToBig(*pX);
}

// ---- Recursive half-GCD for large binary operands (subquadratic path) ----
struct BinHMat { BigInt a, b, c, d; };
inline BinHMat binHId() {
    BinHMat M; M.a = BigInt(1ULL); M.b = BigInt(); M.c = BigInt(); M.d = BigInt(1ULL); return M;
}
inline bool binHIsId(const BinHMat &M) {
    return M.b.isZero() && M.c.isZero() && M.a.isOne() && M.d.isOne();
}
inline size_t binBits(const BigInt &x) {
    if (x.d.empty()) return 0;
    return (x.d.size() - 1) * 64 + (64 - (size_t)clz64(x.d.back()));
}
inline BigInt binHighLimbs(const BigInt &x, size_t k) {
    if (x.d.empty() || k >= x.d.size()) return BigInt();
    BigInt r; r.d.assign(x.d.begin() + k, x.d.end()); r.neg = x.neg; r.norm(); return r;
}
inline BigInt binMulGcd(const BigInt &a, const BigInt &b) {
    size_t na = a.d.size(), nb = b.d.size();
    if (na == 0 || nb == 0) return BigInt();
    if (na < nb) return binMulGcd(b, a);
#if MYRIAD_HAVE_FFT_AVX2
    // GCD matrix products are often large balanced or moderately unbalanced
    // products in the 1000..1500 limb band where the general mul() cost model
    // (calibrated for unrelated workloads) declines AVX2 FFT.  Use a dedicated
    // estimate against the chunked Karatsuba path used below.
    if (gjcpu::hasAvx2() && nb >= 900) {
        int bits = gjfft::fftChooseBits(na, nb);
        if (bits > 0) {
            size_t da = (na * 64 + (size_t)bits - 1) / (size_t)bits;
            size_t db = (nb * 64 + (size_t)bits - 1) / (size_t)bits;
            size_t need = da + db - 1, N = 1;
            while (N < need) N <<= 1;
            if (N >= 4 && N <= (size_t)::myriad::tuning::fftMaxN()) {
                double fftUs = N <= 8192 ? 82.0 : N <= 16384 ? 160.0 : N <= 32768 ? 330.0
                             : N <= 65536 ? 760.0 : 2300.0;
                double est = 0;
                if (na > nb + (nb >> 1) && nb >= 192) {
                    for (size_t off = 0; off < na; off += nb) {
                        size_t cn = na - off < nb ? na - off : nb;
                        est += 2.8e-3 * (double)nb * std::sqrt((double)cn);
                    }
                } else {
                    est = 2.8e-3 * (double)na * std::sqrt((double)nb);
                }
                if (est * 0.94 > fftUs) {
                    BigInt res;
                    res.d.resize(na + nb);
                    if (gjfft::fftMulRaw(a.d.data(), na, b.d.data(), nb, res.d.data(), na + nb)) {
                        res.norm();
                        res.neg = (a.neg != b.neg) && !res.isZero();
                        return res;
                    }
                }
            }
        }
    }
#endif
    // Long x short with ratio > 1.5 : chunked balanced products avoid unbalanced Toom-3.
    if (nb >= 192 && na > nb + (nb >> 1)) {
        BigInt res;
        res.d.assign(na + nb, 0);
        BigInt chunk, p;
        chunk.d.reserve(nb);
        for (size_t off = 0; off < na; off += nb) {
            size_t cn = na - off < nb ? na - off : nb;
            chunk.d.assign(a.d.begin() + off, a.d.begin() + off + cn);
            mulTo(p, b, chunk);
            size_t pn = p.d.size();
            u64 carry = 0;
            for (size_t i = 0; i < pn; i++) {
                u128 z = (u128)res.d[off + i] + p.d[i] + carry;
                res.d[off + i] = (u64)z;
                carry = (u64)(z >> 64);
            }
            size_t k = off + pn;
            while (carry) {
                u128 z = (u128)res.d[k] + carry;
                res.d[k] = (u64)z;
                carry = (u64)(z >> 64);
                k++;
            }
        }
        while (!res.d.empty() && res.d.back() == 0) res.d.pop_back();
        res.neg = (a.neg != b.neg) && !res.d.empty();
        return res;
    }
    return mul(a, b);
}
inline BigInt binMulOpt(const BigInt &a, const BigInt &b) {
    if (a.isZero() || b.isZero()) return BigInt();
    if (a.d.size() == 1) { BigInt r = mulSmall(b, a.d[0]); r.neg = (a.neg != b.neg) && !r.isZero(); return r; }
    if (b.d.size() == 1) { BigInt r = mulSmall(a, b.d[0]); r.neg = (a.neg != b.neg) && !r.isZero(); return r; }
    return binMulGcd(a, b);
}
inline BigInt binLowAbs(const BigInt &x, size_t keep) {
    if (keep == 0 || x.d.size() <= keep) { BigInt r = x; r.neg = false; return r; }
    BigInt r;
    r.d.assign(x.d.begin(), x.d.begin() + keep);
    r.neg = false;
    return r;
}
// low `keep` limbs of the signed sum c1*v1 + c2*v2, as a non-negative value
// modulo B^keep.  Callers guarantee the exact positive result fits in `keep` limbs.
inline BigInt binHApplyRow(const BigInt &c1, const BigInt &v1, const BigInt &c2, const BigInt &v2, size_t keep) {
    BigInt p1, p2;
    if (!c1.isZero() && !v1.isZero()) {
        BigInt a = keep ? binLowAbs(c1, keep) : BigInt(), x = keep ? binLowAbs(v1, keep) : v1;
        p1 = keep ? binMulOpt(a, x) : binMulOpt(c1, v1);
        p1.neg = (c1.neg != v1.neg) && !p1.d.empty();
        if (keep && p1.d.size() > keep) { p1.d.resize(keep); while (!p1.d.empty() && p1.d.back() == 0) p1.d.pop_back(); if (p1.d.empty()) p1.neg = false; }
    }
    if (!c2.isZero() && !v2.isZero()) {
        BigInt b = keep ? binLowAbs(c2, keep) : BigInt(), y = keep ? binLowAbs(v2, keep) : v2;
        p2 = keep ? binMulOpt(b, y) : binMulOpt(c2, v2);
        p2.neg = (c2.neg != v2.neg) && !p2.d.empty();
        if (keep && p2.d.size() > keep) { p2.d.resize(keep); while (!p2.d.empty() && p2.d.back() == 0) p2.d.pop_back(); if (p2.d.empty()) p2.neg = false; }
    }
    BigInt s = add(p1, p2);
    if (!keep) return s;
    if (!s.neg) {
        if (s.d.size() > keep) s.d.resize(keep);
        while (!s.d.empty() && s.d.back() == 0) s.d.pop_back();
        s.neg = false;
        return s;
    }
    // Negative truncated sum: take its two's-complement modulo B^keep.
    BigInt out;
    out.d.assign(keep, 0);
    u64 carry = 1;
    size_t n = s.d.size() < keep ? s.d.size() : keep;
    for (size_t i = 0; i < keep; i++) {
        u64 v = i < n ? s.d[i] : 0;
        u128 z = (u128)(u64)(~v) + carry;
        out.d[i] = (u64)z;
        carry = (u64)(z >> 64);
    }
    size_t len = keep;
    while (len && out.d[len - 1] == 0) len--;
    out.d.resize(len);
    out.neg = false;
    return out;
}
inline BigInt binHApplyR0(const BinHMat &M, const BigInt &x, const BigInt &y, size_t keep = 0) {
    if (binHIsId(M)) return x;
    if (M.a.isZero() && M.b.isZero()) return BigInt();
    return binHApplyRow(M.a, x, M.b, y, keep);
}
inline BigInt binHApplyR1(const BinHMat &M, const BigInt &x, const BigInt &y, size_t keep = 0) {
    if (binHIsId(M)) return y;
    if (M.c.isZero() && M.d.isZero()) return BigInt();
    return binHApplyRow(M.c, x, M.d, y, keep);
}
inline BinHMat binHStep(const BinHMat &M, const BigInt &q) {
    BinHMat R;
    R.a = M.c; R.b = M.d;
    R.c = sub(M.a, binMulOpt(q, M.c));
    R.d = sub(M.b, binMulOpt(q, M.d));
    return R;
}
inline BinHMat binHMul(const BinHMat &X, const BinHMat &Y) {
    if (binHIsId(X)) return Y;
    if (binHIsId(Y)) return X;
    // Strassen (7 products instead of 8) for dense, sufficiently large matrices.
    // Small or sparse matrices keep the direct 8-product path (zero entries are free).
    size_t mn = (size_t)-1;
    const BigInt *xe[4] = {&X.a, &X.b, &X.c, &X.d};
    const BigInt *ye[4] = {&Y.a, &Y.b, &Y.c, &Y.d};
    bool dense = true;
    for (int i = 0; i < 4; i++) {
        size_t sx = xe[i]->d.size(), sy = ye[i]->d.size();
        if (!sx || !sy) { dense = false; break; }
        if (sx < mn) mn = sx;
        if (sy < mn) mn = sy;
    }
    BinHMat Z;
    if (dense && mn >= 48) {
        BigInt M1 = binMulOpt(add(X.a, X.d), add(Y.a, Y.d));
        BigInt M2 = binMulOpt(add(X.c, X.d), Y.a);
        BigInt M3 = binMulOpt(X.a, sub(Y.b, Y.d));
        BigInt M4 = binMulOpt(X.d, sub(Y.c, Y.a));
        BigInt M5 = binMulOpt(add(X.a, X.b), Y.d);
        BigInt M6 = binMulOpt(sub(X.c, X.a), add(Y.a, Y.b));
        BigInt M7 = binMulOpt(sub(X.b, X.d), add(Y.c, Y.d));
        Z.a = add(sub(add(M1, M4), M5), M7);
        Z.b = add(M3, M5);
        Z.c = add(M2, M4);
        Z.d = add(add(sub(M1, M2), M3), M6);
        return Z;
    }
    Z.a = add(binMulOpt(X.a, Y.a), binMulOpt(X.b, Y.c));
    Z.b = add(binMulOpt(X.a, Y.b), binMulOpt(X.b, Y.d));
    Z.c = add(binMulOpt(X.c, Y.a), binMulOpt(X.d, Y.c));
    Z.d = add(binMulOpt(X.c, Y.b), binMulOpt(X.d, Y.d));
    return Z;
}
inline BinHMat binHalfGcdT(const BigInt &a, const BigInt &b, int target, int dep, size_t *outBound, BigInt *outC = nullptr, BigInt *outD = nullptr, int *callBudget = nullptr);
// Extended GCD accelerated by recursive half-GCD matrices (large inputs).
template<bool WANTY>
inline BigInt egcdHalf(const BigInt &a, const BigInt &b, BigInt &xOut, BigInt &yOut) {
    BigInt X = a, Y = b;
    std::vector<BinHMat> ms;
    if (cmpAbs(X, Y) < 0) {
        std::swap(X, Y);
        BinHMat S = binHId();
        S.a = BigInt(); S.b = BigInt(1ULL); S.c = BigInt(1ULL); S.d = BigInt();
        ms.push_back(std::move(S));
    }
    auto plainStep = [&]() {
        BigInt Q, R;
        divmod(X, Y, Q, R);
        ms.push_back(binHStep(binHId(), Q));
        X = std::move(Y);
        Y = std::move(R);
    };
    size_t guard = 0;
    while (!Y.isZero() && ++guard < 20000) {
        size_t n = X.d.size();
        if (n <= (size_t)::myriad::tuning::egcdHalfStop()) break;
        int target = (int)((n * ::myriad::tuning::egcdHalfNum()) / ::myriad::tuning::egcdHalfDen());
        if (target < (int)::myriad::tuning::egcdHalfStop()) target = (int)::myriad::tuning::egcdHalfStop();
        BigInt c, d;
        BinHMat M = binHalfGcdT(X, Y, target, 0, nullptr, &c, &d);
        bool ok = !c.neg && !d.neg;
        if (ok && !d.isZero()) {
            if (cmpAbs(c, d) < 0) {
                std::swap(c, d);
                std::swap(M.a, M.c);
                std::swap(M.b, M.d);
            }
            size_t dn = d.d.size(), yn = Y.d.size();
            bool smallerD = dn < yn || (dn == yn && cmpAbs(d, Y) < 0);
            size_t cn = c.d.size(), xn = X.d.size();
            bool smallerC = cn < xn || (cn == xn && cmpAbs(c, X) < 0);
            if (!smallerD || !smallerC) ok = false;
        }
        if (!ok) { plainStep(); continue; }
        ms.push_back(std::move(M));
        X = std::move(c);
        Y = std::move(d);
    }
    // Matrices are applied small->large; accumulate from the right so each
    // multiplication combines comparable operand sizes.
    BinHMat T;
    if (ms.empty()) T = binHId();
    else {
        T = std::move(ms.back());
        for (size_t i = ms.size() - 1; i-- > 0;)
            T = binHMul(T, ms[i]);
    }
    BigInt ux, uy, g;
    if (Y.isZero()) {
        g = X; ux = BigInt(1ULL); uy = BigInt();
    } else {
        g = egcdLehmerT<true>(X, Y, ux, uy);
    }
    xOut = add(binMulOpt(ux, T.a), binMulOpt(uy, T.c));
    xOut.norm();
    if (WANTY) { yOut = add(binMulOpt(ux, T.b), binMulOpt(uy, T.d)); yOut.norm(); }
    else yOut = BigInt();
    return g;
}
inline u128 binTop128(const BigInt &v, size_t shBits) {
    size_t wi = shBits >> 6; unsigned so = (unsigned)(shBits & 63);
    u64 a0 = wi < v.d.size() ? v.d[wi] : 0;
    u64 a1 = wi + 1 < v.d.size() ? v.d[wi + 1] : 0;
    u64 a2 = wi + 2 < v.d.size() ? v.d[wi + 2] : 0;
    u64 lo, hi;
    if (so == 0) { lo = a0; hi = a1; }
    else {
        lo = (a0 >> so) | (a1 << (64 - so));
        hi = (a1 >> so) | (a2 << (64 - so));
    }
    return ((u128)hi << 64) | lo;
}
inline void binMulScalarInto(BigInt &out, const BigInt &x, u64 c) {
    if (c == 0 || x.d.empty()) { out.d.clear(); out.neg = false; return; }
    size_t n = x.d.size();
    out.d.resize(n + 1);
    u64 cy = myriad_mul_1(out.d.data(), x.d.data(), n, c);
    if (cy) out.d[n] = cy; else out.d.resize(n);
    out.neg = x.neg && !out.d.empty();
}
// out = +/- (cx*|x| + cy*|y|): fused same-sign two-term scalar combination.
inline void binLin2MagSum(BigInt &out, const BigInt &x, u64 cx, const BigInt &y, u64 cy, bool negative) {
    bool hx = (cx != 0 && !x.d.empty()), hy = (cy != 0 && !y.d.empty());
    if (!hx && !hy) { out.d.clear(); out.neg = false; return; }
    if (hx && !hy) { binMulScalarInto(out, x, cx); out.neg = negative && !out.d.empty(); return; }
    if (!hx && hy) { binMulScalarInto(out, y, cy); out.neg = negative && !out.d.empty(); return; }
    size_t np = x.d.size(), nq = y.d.size();
    size_t need = (np > nq ? np : nq) + 3;
    if (out.d.size() < need) out.d.resize(need);
    u64 *od = out.d.data();
    u64 c0 = myriad_mul_1(od, x.d.data(), np, cx);
    od[np] = c0;
    size_t L = np + 1;
    for (size_t i = L; i < nq + 1; i++) od[i] = 0;
    if (L < nq + 1) L = nq + 1;
    u64 c = myriad_addmul1u(od, y.d.data(), nq, cy);
    size_t k = nq;
    while (c) {
        u128 z = (u128)od[k] + c;
        od[k] = (u64)z;
        c = (u64)(z >> 64);
        k++;
        if (k > L) { od[L] = 0; L = k; }
    }
    while (L && od[L - 1] == 0) L--;
    out.d.resize(L);
    out.neg = negative && L != 0;
}
inline void binSubMagFrom(BigInt &out, const BigInt &a, const BigInt &b) {
    size_t na = a.d.size(), nb = b.d.size();
    out.d.resize(na);
    u64 *od = out.d.data();
    const u64 *ad = a.d.data(), *bd = b.d.data();
    u64 borrow = 0;
    for (size_t i = 0; i < na; i++) {
        u64 av = ad[i], bv = i < nb ? bd[i] : 0;
        u64 t = av - bv, b1 = (av < bv);
        u64 t2 = t - borrow, b2 = (t < borrow);
        od[i] = t2;
        borrow = b1 | b2;
    }
    size_t len = na;
    while (len && od[len - 1] == 0) len--;
    out.d.resize(len);
}
inline void binSubSignedInto(BigInt &out, const BigInt &a, const BigInt &b) {
    if (b.d.empty()) { out.d.assign(a.d.begin(), a.d.end()); out.neg = a.neg && !out.d.empty(); return; }
    if (a.d.empty()) { out.d.assign(b.d.begin(), b.d.end()); out.neg = !b.neg && !out.d.empty(); return; }
    bool aneg = a.neg, bneg = !b.neg;
    if (aneg == bneg) {
        size_t na = a.d.size(), nb = b.d.size();
        size_t n = na > nb ? na : nb;
        out.d.resize(n + 1);
        u64 *od = out.d.data();
        const u64 *ad = a.d.data(), *bd = b.d.data();
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) {
            u64 av = i < na ? ad[i] : 0, bv = i < nb ? bd[i] : 0;
            u128 z = (u128)av + bv + carry;
            od[i] = (u64)z;
            carry = (u64)(z >> 64);
        }
        if (carry) out.d[n] = carry; else out.d.resize(n);
        out.neg = aneg && !out.d.empty();
    } else {
        int cmp = cmpAbs(a, b);
        if (cmp >= 0) { binSubMagFrom(out, a, b); out.neg = aneg && !out.d.empty(); }
        else { binSubMagFrom(out, b, a); out.neg = bneg && !out.d.empty(); }
    }
}
inline bool binSubMulPos(const BigInt &x, u64 c1, const BigInt &y, u64 c2, BigInt &out) {
    bool yz = (c2 == 0 || y.isZero());
    if (c1 == 0 || x.isZero()) {
        if (yz) { out.d.clear(); out.neg = false; return true; }
        return false;
    }
    size_t np = x.d.size(), nq = yz ? 0 : y.d.size();
    size_t L = np + 1; if (L < nq + 1) L = nq + 1;
    if (out.d.size() < L + 1) out.d.resize(L + 1);
    u64 *od = out.d.data();
    u64 cy = myriad_mul_1(od, x.d.data(), np, c1);
    od[np] = cy;
    if (np + 1 < L) std::memset(od + np + 1, 0, (L - np - 1) * sizeof(u64));
    if (nq) {
        u64 br = myriad_submul_ret(od, y.d.data(), nq, c2);
        u64 v0 = od[nq]; od[nq] = v0 - br;
        bool borrow = (v0 < br);
        size_t k = nq + 1;
        while (borrow && k < L) { u64 v = od[k]; od[k] = v - 1; borrow = (v == 0); k++; }
        if (borrow) { out.d.clear(); out.neg = false; return false; }
    }
    size_t len = L;
    while (len && od[len - 1] == 0) len--;
    out.d.resize(len);
    out.neg = false;
    return true;
}
inline BinHMat binHalfGcdBase(const BigInt &a, const BigInt &b, int target) {
    BinHMat M = binHId(), T;
    BigInt x = a, y = b, nx, ny, p, q;
    while (!y.isZero() && (int)y.d.size() > target) {
        bool batched = false;
        size_t bx = binBits(x), by = binBits(y);
        if (bx >= 128 && by + 64 >= bx && x.d.size() <= y.d.size() + 1) {
            size_t sh = bx - 128;
            u128 Xh = binTop128(x, sh), Yh = binTop128(y, sh);
            leh::HMat hm{1, 0, 0, 1};
            if (hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm)) {
                u64 a00 = (u64)hm.m00, a01 = (u64)(-hm.m01), a10 = (u64)(-hm.m10), a11 = (u64)hm.m11;
                if (binSubMulPos(x, a00, y, a01, nx) && binSubMulPos(y, a11, x, a10, ny)) {
                    bool zeroPair = nx.isZero() || ny.isZero();
                    if (zeroPair || (binBits(nx) < bx && binBits(ny) < by)) {
                        // Matrix entries of a GCD product keep alternating signs, so each new
                        // entry is a same-sign sum of two scalar products. Fuse them to avoid
                        // two temporary multiplies plus a signed subtraction per entry.
                        auto upd = [&](BigInt &dst, const BigInt &u, u64 cu, bool flipU,
                                      const BigInt &v, u64 cv, bool flipV) {
                            bool hu = (cu != 0 && !u.d.empty()), hv = (cv != 0 && !v.d.empty());
                            if (!hu && !hv) { dst = BigInt(); return; }
                            bool su = u.neg ^ flipU, sv = v.neg ^ flipV;
                            if (hu && hv && su != sv) {
                                binMulScalarInto(p, u, cu); binMulScalarInto(q, v, cv);
                                if (flipU) p.neg = !p.neg && !p.isZero();
                                if (flipV) q.neg = !q.neg && !q.isZero();
                                binSubSignedInto(dst, p, q);
                                return;
                            }
                            bool neg = hu ? su : sv;
                            binLin2MagSum(dst, u, cu, v, cv, neg);
                            if (hu && !hv) dst.neg = su && !dst.isZero();
                            if (!hu && hv) dst.neg = sv && !dst.isZero();
                        };
                        upd(T.a, M.a, a00, false, M.c, a01, true);
                        upd(T.b, M.b, a00, false, M.d, a01, true);
                        upd(T.c, M.c, a11, false, M.a, a10, true);
                        upd(T.d, M.d, a11, false, M.b, a10, true);
                        bool flip = (nx.isZero() != ny.isZero())
                                    ? nx.isZero()
                                    : (!nx.isZero() && cmpAbs(nx, ny) < 0);
                        if (flip) {
                            std::swap(T.a, T.c); std::swap(T.b, T.d);
                            std::swap(nx, ny);
                        }
                        std::swap(M.a, T.a); std::swap(M.b, T.b);
                        std::swap(M.c, T.c); std::swap(M.d, T.d);
                        std::swap(x, nx); std::swap(y, ny);
                        batched = true;
                    }
                }
            }
        }
        if (!batched) {
            BigInt aa = x.neg ? BigInt() : x, bb = y.neg ? BigInt() : y;
            if (aa.isZero() && bb.isZero()) break;
            BigInt q, r;
            if (bb.isZero()) break;
            divmod(aa, bb, q, r);
            M = binHStep(M, q);
            x = std::move(y); y = std::move(r);
        }
    }
    return M;
}
inline size_t binHSafeApplyBound(const BinHMat &M, size_t highBound, size_t sh) {
    // If both components of M*(x1,y1) fit in `highBound` limbs, where
    // (x1,y1) = floor((x,y)/B^sh), then M*(x,y) = M*(x1,y1)*B^sh +
    // M*(x0,y0) with 0 <= x0,y0 < B^sh.  M*(x1,y1) has at most
    // C + highBound limbs (C = largest coefficient limb count); shifted by
    // sh that is < B^(C+highBound+sh).  For the second term it is
    // < 2*B^C*B^sh < B^(C+1+sh). Hence the sum fits in at most
    // max(C+highBound+sh, C+1+sh)+1 limbs.
    size_t C = 0;
    const BigInt *e[4] = {&M.a, &M.b, &M.c, &M.d};
    for (int i = 0; i < 4; i++) if (e[i]->d.size() > C) C = e[i]->d.size();
    size_t b1 = highBound ? highBound + C + sh : 0;
    size_t b2 = C ? C + 1 + sh : 0;
    size_t bound = b1 > b2 ? b1 : b2;
    if (!bound) return 1;
    return bound + 1;
}
inline size_t binHSafeKeepLen(const BinHMat &M, size_t highBound, size_t sh, size_t inputLimbs) {
    size_t bound = binHSafeApplyBound(M, highBound, sh);
    // Keep two guard limbs above the positive bound.  A negative half-GCD
    // result wraps to near B^keep and is then detected by
    // binHApplyOverflow(); callers fall back to an exact signed apply.
    size_t keep = bound + 2;
    // Truncating products to `keep` limbs is only useful when it is
    // meaningfully smaller than the full multiply.
    if (keep >= inputLimbs + 2) return 0;
    return keep;
}
inline bool binHApplyOverflow(const BigInt &x, size_t keep) {
    return keep != 0 && x.d.size() > keep - 2;
}
inline BinHMat binHalfGcdT(const BigInt &a, const BigInt &b, int target, int dep = 0, size_t *outBound = nullptr,
                           BigInt *outC, BigInt *outD, int *callBudget) {
    // Every top-level call owns a call budget shared by the whole recursion
    // tree.  Pathological inputs can make the target shrink by only a few
    // limbs per level, turning the earlier dep<=200 guard into an exponential
    // recursion that allocates gigabytes without making progress (observed
    // 2026-12-29 16:54 during the long soak: egcdHalf -> binHalfGcdT depth
    // ~190 with WS > 3 GB).  Abort the subtree as identity when the budget is
    // exhausted; callers verify that both outputs actually shrank and fall
    // back to a plain Euclidean step otherwise.
    int localBudget = 0;
    if (!callBudget) callBudget = &localBudget;
    ++(*callBudget);
    if (dep > 40 || *callBudget > 1024) {
        if (outBound) *outBound = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
        if (outC) *outC = a;
        if (outD) *outD = b;
        return binHId();
    }
    if (b.isZero() || (int)b.d.size() <= target) {
        if (outBound) *outBound = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
        if (outC) *outC = a;
        if (outD) *outD = b;
        return binHId();
    }
    int n = (int)a.d.size();
    if (n <= ::myriad::tuning::hgcdBase()) {
        BinHMat M = binHalfGcdBase(a, b, target);
        if (outBound || outC || outD) {
            BigInt oc = binHApplyR0(M, a, b), od = binHApplyR1(M, a, b);
            if (outBound) *outBound = oc.d.size() > od.d.size() ? oc.d.size() : od.d.size();
            if (outC) *outC = std::move(oc);
            if (outD) *outD = std::move(od);
        }
        return M;
    }
    int sh = n / 2;
    BigInt a1 = binHighLimbs(a, (size_t)sh), b1 = binHighLimbs(b, (size_t)sh);
    int rt = (int)a1.d.size() / 2 + 4;
    size_t rBound = 0;
    BinHMat R = binHalfGcdT(a1, b1, rt, dep + 1, &rBound, nullptr, nullptr, callBudget);
    size_t inN = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
    size_t keep = (outC || outD) ? 0 : binHSafeKeepLen(R, rBound, (size_t)sh, inN);
    BigInt c = binHApplyR0(R, a, b, keep), d = binHApplyR1(R, a, b, keep);
    bool signFixed = false;
    if (keep && (binHApplyOverflow(c, keep) || binHApplyOverflow(d, keep))) {
        c = binHApplyR0(R, a, b);
        d = binHApplyR1(R, a, b);
        signFixed = true;
    }
    if (c.neg) { c.neg = false; signFixed = true; }
    if (d.neg) { d.neg = false; signFixed = true; }
    auto emitApplied = [&](const BinHMat &M, BigInt &oc, BigInt &od) {
        if (signFixed) {
            oc = binHApplyR0(M, a, b);
            od = binHApplyR1(M, a, b);
        } else {
            oc = c;
            od = d;
        }
    };
    if (d.isZero() || (int)d.d.size() <= target) {
        if (outBound) *outBound = c.d.size() > d.d.size() ? c.d.size() : d.d.size();
        if (outC || outD) {
            BigInt oc, od;
            emitApplied(R, oc, od);
            if (outC) *outC = std::move(oc);
            if (outD) *outD = std::move(od);
        }
        return R;
    }
    BigInt q, r;
    if (c.d.size() >= d.d.size() && c.d.size() <= d.d.size() + 2)
        divmodAbsKnuth(c, d, q, r);
    else
        divmod(c, d, q, r);
    R = binHStep(R, q);
    c = std::move(d); d = std::move(r);
    if (d.isZero() || (int)d.d.size() <= target) {
        if (outBound) *outBound = c.d.size() > d.d.size() ? c.d.size() : d.d.size();
        if (outC || outD) {
            BigInt oc, od;
            emitApplied(R, oc, od);
            if (outC) *outC = std::move(oc);
            if (outD) *outD = std::move(od);
        }
        return R;
    }
    int k = 2 * target - (int)c.d.size();
    if (k < 0) k = 0;
    size_t sBound = 0;
    BinHMat S = binHalfGcdT(binHighLimbs(c, (size_t)k), binHighLimbs(d, (size_t)k), target - k + 4, dep + 1, &sBound, nullptr, nullptr, callBudget);
    BinHMat M = binHMul(S, R);
    if (outBound) {
        if (!binHIsId(S)) *outBound = binHSafeApplyBound(S, sBound, (size_t)k);
        else *outBound = c.d.size() > d.d.size() ? c.d.size() : d.d.size();
    }
    if (outC || outD) {
        if (signFixed) {
            BigInt oc = binHApplyR0(M, a, b), od = binHApplyR1(M, a, b);
            if (outC) *outC = std::move(oc);
            if (outD) *outD = std::move(od);
        } else if (!binHIsId(S)) {
            BigInt oc = binHApplyR0(S, c, d), od = binHApplyR1(S, c, d);
            if (outC) *outC = std::move(oc);
            if (outD) *outD = std::move(od);
        } else {
            if (outC) *outC = std::move(c);
            if (outD) *outD = std::move(d);
        }
    }
    return M;
}
// Top-level half-GCD that directly reduces the full operands instead of building
// and applying the final 2x2 matrix. Saves one full matrix multiply and one full apply.
inline bool binHalfGcdTop(const BigInt &a, const BigInt &b, int target, BigInt &outC, BigInt &outD, int rTarget = 0) {
    if (b.isZero() || (int)b.d.size() <= target) { outC = a; outD = b; return true; }
    int n = (int)a.d.size();
    if (n <= ::myriad::tuning::hgcdBase()) {
        BinHMat M = binHalfGcdBase(a, b, target);
        outC = binHApplyR0(M, a, b); outD = binHApplyR1(M, a, b);
        return !outC.neg && !outD.neg;
    }
    int sh = n / 2;
    BigInt a1 = binHighLimbs(a, (size_t)sh), b1 = binHighLimbs(b, (size_t)sh);
    int rt = rTarget > 0 ? rTarget : ((int)a1.d.size() / 2 + 4);
    size_t rBound = 0;
    BinHMat R = binHalfGcdT(a1, b1, rt, 1, &rBound);
    size_t inN = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
    size_t keep = binHSafeKeepLen(R, rBound, (size_t)sh, inN);
    BigInt c = binHApplyR0(R, a, b, keep), d = binHApplyR1(R, a, b, keep);
    if (keep && (binHApplyOverflow(c, keep) || binHApplyOverflow(d, keep))) {
        c = binHApplyR0(R, a, b);
        d = binHApplyR1(R, a, b);
    }
    // A half-GCD matrix built from the high halves can map the full pair to
    // a negative value.  Do not take its absolute value: the caller will
    // fall back to a plain Euclidean step.
    if (c.neg || d.neg) { outC = std::move(c); outD = std::move(d); return false; }
    if (d.isZero() || (int)d.d.size() <= target) { outC = std::move(c); outD = std::move(d); return true; }
    BigInt q, r;
    if (c.d.size() >= d.d.size() && c.d.size() <= d.d.size() + 2)
        divmodAbsKnuth(c, d, q, r);
    else
        divmod(c, d, q, r);
    c = std::move(d); d = std::move(r);
    if (d.isZero() || (int)d.d.size() <= target) { outC = std::move(c); outD = std::move(d); return true; }
    int k = 2 * target - (int)c.d.size();
    if (k < 0) k = 0;
    size_t sBound = 0;
    BinHMat S = binHalfGcdT(binHighLimbs(c, (size_t)k), binHighLimbs(d, (size_t)k), target - k + 4, 1, &sBound);
    if (binHIsId(S)) { outC = std::move(c); outD = std::move(d); return true; }
    size_t inCD = c.d.size() > d.d.size() ? c.d.size() : d.d.size();
    size_t keepS = binHSafeKeepLen(S, sBound, (size_t)k, inCD);
    BigInt na = binHApplyR0(S, c, d, keepS), nb = binHApplyR1(S, c, d, keepS);
    if (keepS && (binHApplyOverflow(na, keepS) || binHApplyOverflow(nb, keepS))) {
        na = binHApplyR0(S, c, d);
        nb = binHApplyR1(S, c, d);
    }
    if (na.neg || nb.neg) { outC = std::move(na); outD = std::move(nb); return false; }
    outC = std::move(na); outD = std::move(nb);
    return true;
}
inline BigInt gcdHalf(const BigInt &aIn, const BigInt &bIn) {
    BigInt a = absVal(aIn), b = absVal(bIn);
    if (a.isZero()) return b;
    if (b.isZero()) return a;
    if (cmpAbs(a, b) < 0) std::swap(a, b);
    bool halfDone = false;
    auto plainDivStep = [&]() {
        BigInt q, r;
        divmod(a, b, q, r);
        a = std::move(b);
        b = std::move(r);
    };
    while (!b.isZero()) {
        int asize = (int)a.d.size();
        int bsize = (int)b.d.size();
        if (!halfDone && (size_t)asize <= ::myriad::tuning::hgcdFixedSwitch()) {
            if (asize >= ::myriad::tuning::hgcdOneStepMin()) {
                // 40k-scale: reduce to ~0.75*n, then fixed Lehmer tail.
                // The old target ~n-1 only shaved ~7% off the operands while
                // still paying full matrix apply cost; ~0.75*n balances the two.
                int rt = (asize * ::myriad::tuning::hgcdOneNum()) / ::myriad::tuning::hgcdOneDen();
                BigInt na, nb;
                if (!binHalfGcdTop(a, b, rt, na, nb, 0)) { halfDone = false; plainDivStep(); continue; }
                halfDone = true;
                if (na.neg || nb.neg) { halfDone = false; plainDivStep(); continue; }
                if (nb.isZero()) return absVal(na);
                if (cmpAbs(na, nb) < 0) std::swap(na, nb);
                if (nb.d.size() >= b.d.size()) { halfDone = false; plainDivStep(); continue; }
                a = std::move(na); b = std::move(nb);
                continue;
            }
            return gcdLehmerFixed<2200>(a, b);
        }
        if (halfDone && (size_t)asize <= ::myriad::tuning::hgcdFixedSwitch() && (size_t)bsize <= ::myriad::tuning::hgcdFixedSwitch())
            return gcdLehmerFixed<2200>(a, b);
        if (!halfDone && (size_t)asize <= ::myriad::tuning::gcdFixedMax()) {
            // 40k-80k digit range: keep the proven 3/5 target and
            // <=4380-limb Lehmer tail dispatch unchanged.
            int lt = (asize * 3) / 5;
            if (lt < 64) lt = 64;
            BigInt na, nb;
            if (!binHalfGcdTop(a, b, lt, na, nb, 0)) { halfDone = false; plainDivStep(); continue; }
            halfDone = true;
            if (na.neg || nb.neg) { halfDone = false; plainDivStep(); continue; }
            if (nb.isZero()) return absVal(na);
            if (cmpAbs(na, nb) < 0) std::swap(na, nb);
            if (nb.d.size() >= b.d.size()) { halfDone = false; plainDivStep(); continue; }
            if (na.d.size() <= 2200 && nb.d.size() <= 2200) return gcdLehmerFixed<2200>(na, nb);
            return gcdLehmerFixed<4400>(na, nb);
        }
        if (!halfDone && bsize <= ::myriad::tuning::hgcdFixedSwitch()) {
            if (a.d.size() <= ::myriad::tuning::hgcdFixedSwitch()) return gcdLehmerFixed<2200>(a, b);
            plainDivStep();
            continue;
        }
        int target = (asize * ::myriad::tuning::hgcdTargetNum()) / ::myriad::tuning::hgcdTargetDen();
        if (target < 64) target = 64;
        BigInt na, nb;
        if (!binHalfGcdTop(a, b, target, na, nb, 0)) { halfDone = false; plainDivStep(); continue; }
        halfDone = true;
        if (na.neg || nb.neg) { halfDone = false; plainDivStep(); continue; }
        if (nb.isZero()) return absVal(na);
        if (cmpAbs(na, nb) < 0) std::swap(na, nb);
        if (nb.d.size() >= b.d.size()) {
            BigInt q, r;
            if (na.d.size() >= nb.d.size() && na.d.size() <= nb.d.size() + 2)
                divmodAbsKnuth(na, nb, q, r);
            else
                divmod(na, nb, q, r);
            a = std::move(nb); b = std::move(r);
        } else { a = std::move(na); b = std::move(nb); }
    }
    return a;
}
inline BigInt gcdLehmer(const BigInt &a, const BigInt &b) {
    size_t mx = a.d.size() > b.d.size() ? a.d.size() : b.d.size();
    if (mx <= ::myriad::tuning::gcdFixedMax()) {
        if (mx <= 1096) return gcdLehmerFixed<1100>(a, b);
        if (mx <= 2190) return gcdLehmerFixed<2200>(a, b);
        if (mx <= 4380) return gcdHalf(a, b);
        if (mx <= 8760) return gcdLehmerFixed<8800>(a, b);
        return gcdLehmerFixed<17600>(a, b);
    }
    if (std::getenv("MYRIAD_GCD_OLD") == nullptr) return gcdHalf(a, b);
    using namespace leh;
    SNum X, Y;
    setFromBig(X, a); setFromBig(Y, b);
    if (X.isZero()) { BigInt r = toBig(Y); r.neg = false; return r; }
    if (Y.isZero()) { BigInt r = toBig(X); r.neg = false; return r; }
    if (magCmp(X.a, Y.a) < 0) X.a.swap(Y.a);
    size_t cap = (X.a.size() > Y.a.size() ? X.a.size() : Y.a.size()) + 3;
    SNum nX, nY;
    nX.a.reserve(cap); nY.a.reserve(cap);
    for (;;) {
        if (Y.isZero()) break;
        size_t by = bitCount(Y.a), bx = bitCount(X.a);
        if (bx < by) { X.a.swap(Y.a); X.neg = Y.neg = false; continue; }
        if (bx <= 62) {
            u64 xv = (u64)lowU128(X.a), yv = (u64)lowU128(Y.a);
            while (yv) { u64 r = xv % yv; xv = yv; yv = r; }
            return BigInt(xv);
        }
        size_t s = (bx > 128) ? (bx - 128) : 0;
                if (by <= s || bx < by) {                        // termination condition
            BigInt BX = toBig(X), BY = toBig(Y), Q, R;
            divmod(BX, BY, Q, R);
            X.a.swap(Y.a);
            Y.a.assign(R.d.begin(), R.d.end());
            continue;
        }
        u128 Xh, Yh;
        if (bx >= 128) { Xh = extract128(X.a, s); Yh = extract128(Y.a, s); }
        else {
            unsigned lsh = (unsigned)(128 - bx);
            Xh = lowU128(X.a) << lsh;
            Yh = lowU128(Y.a) << lsh;
        }
        i64 m00 = 1, m01 = 0, m10 = 0, m11 = 1;
        int steps = 0;
        { leh::HMat hm{m00, m01, m10, m11}; if (hgcd2_leh((u64)(Xh >> 64), (u64)Xh, (u64)(Yh >> 64), (u64)Yh, hm)) { m00=hm.m00; m01=hm.m01; m10=hm.m10; m11=hm.m11; steps = 1; } }

                if (steps == 0) {                                // degenerate: fall back one step
            BigInt BX = toBig(X), BY = toBig(Y), Q, R;
            divmod(BX, BY, Q, R);
            X.a.swap(Y.a);
            Y.a.assign(R.d.begin(), R.d.end());
            continue;
        }
        nX.neg = false; nY.neg = false;
        combineFast(nX, X, m00, Y, m01);
        combineFast(nY, X, m10, Y, m11);
                if (nX.neg || nY.neg) {                          // sign invalid: fall back one step
            BigInt BX = toBig(X), BY = toBig(Y), Q, R;
            divmod(BX, BY, Q, R);
            X.a.swap(Y.a);
            Y.a.assign(R.d.begin(), R.d.end());
            continue;
        }
        X.a.swap(nX.a);
        Y.a.swap(nY.a);
    }
    BigInt r = toBig(X);
    r.neg = false;
    return r;
}

// Modular inverse: extended Euclidean algorithm; requires gcd(a,m)=1
inline bool invOdd(const BigInt &aIn, const BigInt &m, BigInt &inv) {
    BigInt u = modPos(aIn, m);
    BigInt v = m;
    if (u.isZero()) return false;
    size_t cap = m.d.size() + 2;
    u.d.reserve(cap); v.d.reserve(cap);
    BigInt x1(1ULL), x2(0ULL);
    x1.d.reserve(cap); x2.d.reserve(cap);
    while (!u.isOne() && !v.isOne()) {
        if (cmpAbs(u, v) == 0) return false; // gcd > 1
        while (u.isEven()) {
            u.shrOne();
            if (x1.isOdd()) x1.addAbsInPlace(m);
            x1.shrOne();
        }
        while (v.isEven()) {
            v.shrOne();
            if (x2.isOdd()) x2.addAbsInPlace(m);
            x2.shrOne();
        }
        if (cmpAbs(u, v) == 0) {
            if (u.isOne()) break;
            return false;
        }
        if (u.isOne()) break;
        if (v.isOne()) break;
        if (cmpAbs(u, v) >= 0) {
            u.subAbsInPlace(v);
            if (cmpAbs(x1, x2) >= 0) x1.subAbsInPlace(x2);
            else { x1.addAbsInPlace(m); x1.subAbsInPlace(x2); }
        } else {
            v.subAbsInPlace(u);
            if (cmpAbs(x2, x1) >= 0) x2.subAbsInPlace(x1);
            else { x2.addAbsInPlace(m); x2.subAbsInPlace(x1); }
        }
    }
    inv = u.isOne() ? x1 : x2;
    inv.neg = false;
    if (cmpAbs(inv, m) >= 0) {
        BigInt q, r; divmodAbs(inv, m, q, r); inv = r;
    }
    return true;
}

inline BigInt egcd(const BigInt &a, const BigInt &b, BigInt &x, BigInt &y);

inline bool modInverse(const BigInt &a, const BigInt &m, BigInt &inv) {
    if (m.isZero() || m.neg || m.isOne()) return false;
    BigInt amStorage;
    const BigInt *ap = &a;
    if (a.neg || cmpAbs(a, m) >= 0) { amStorage = modPos(a, m); ap = &amStorage; }
    if (ap->isZero()) return false;
    if (m.d.size() >= 3) {
        BigInt dummy, cand;
        size_t kmx = ap->d.size() > m.d.size() ? ap->d.size() : m.d.size();
        BigInt g;
        if (kmx <= 18) g = leh::egcdLehmerFixed<false, 24>(*ap, m, cand, dummy);
        else if (kmx <= 34) g = leh::egcdLehmerFixed<false, 40>(*ap, m, cand, dummy);
        else if (kmx <= 54) g = leh::egcdLehmerFixed<false, 60>(*ap, m, cand, dummy);
        else if (kmx <= 58) g = leh::egcdLehmerFixed<false, 72>(*ap, m, cand, dummy);
        else g = egcdLehmerT<false>(*ap, m, cand, dummy);
        if (!g.isOne()) return false;
        if (!cand.neg && cmpAbs(cand, m) < 0) { inv.d.swap(cand.d); inv.neg = cand.neg; return true; }
        if (cand.neg && cmpAbs(cand, m) < 0) {
            BigInt t = add(m, cand);
            cand.d.swap(t.d); cand.neg = t.neg;
        } else {
            BigInt t = modPos(cand, m);
            cand.d.swap(t.d); cand.neg = t.neg;
        }
        inv.d.swap(cand.d); inv.neg = cand.neg;
        return true;
    }
    if (m.isOdd()) {
        BigInt cand;
        if (!invOdd(*ap, m, cand)) return false;
        inv.d.swap(cand.d); inv.neg = cand.neg;
        return true;
    }
    // even modulus: general egcd fallback
    BigInt x, y;
    BigInt g = egcd(a, m, x, y);
    if (!g.isOne()) return false;
    BigInt cand = modPos(x, m);
    inv.d.swap(cand.d); inv.neg = cand.neg;
    return true;
}

// Extended gcd: g = a*x + b*y (g >= 0)
inline BigInt egcd(const BigInt &aIn, const BigInt &bIn, BigInt &x, BigInt &y) {
    bool na = aIn.isNeg(), nb = bIn.isNeg();
    BigInt tmpA, tmpB;
    const BigInt *Ap = &aIn, *Bp = &bIn;
    if (na) { tmpA = absVal(aIn); Ap = &tmpA; }
    if (nb) { tmpB = absVal(bIn); Bp = &tmpB; }
    const BigInt &A = *Ap, &B = *Bp;
    if (A.isZero()) {
        x = BigInt(); y = nb ? BigInt(-1LL) : BigInt(1LL);
        return B;
    }
    if (B.isZero()) {
        x = na ? BigInt(-1LL) : BigInt(1LL); y = BigInt();
        return A;
    }
        if (A.d.size() >= 2 && B.d.size() >= 2) {       // use fast Lehmer reduction
        BigInt g = egcdLehmer(A, B, x, y);
        if (na) x = negate(x);
        if (nb) y = negate(y);
        return g;
    }
        // If gcd is small, do one modular inverse directly, saving gcd and reduction
    if (A.isOdd()) {
        BigInt inv;
        if (invOdd(B, A, inv)) {
            BigInt prod = mul(B, inv);
            BigInt num = subAbs(prod, BigInt(1ULL));
            BigInt kq, kr;
            divmodAbs(num, A, kq, kr);
            if (kr.isZero()) {
                BigInt xp = kq.isZero() ? BigInt() : negate(kq);
                x = na ? negate(xp) : xp;
                y = nb ? negate(inv) : inv;
                return BigInt(1ULL);
            }
        }
    } else if (B.isOdd()) {
        BigInt inv;
        if (invOdd(A, B, inv)) {
            BigInt prod = mul(A, inv);
            BigInt num = subAbs(prod, BigInt(1ULL));
            BigInt kq, kr;
            divmodAbs(num, B, kq, kr);
            if (kr.isZero()) {
                BigInt yp = kq.isZero() ? BigInt() : negate(kq);
                x = na ? negate(inv) : inv;
                y = nb ? negate(yp) : yp;
                return BigInt(1ULL);
            }
        }
    }
    BigInt g = gcdBinary(A, B);
        // After dividing out gcd, choose smaller one as modulus
    BigInt Ag, Bg, remTmp;
    divmodAbs(A, g, Ag, remTmp);
    divmodAbs(B, g, Bg, remTmp);
    BigInt xp, yp;
    if (Bg.isOne()) {
        if (Bg.isOne() && Ag.isOne()) { xp = BigInt(1ULL); yp = BigInt(); }
        else { xp = BigInt(); yp = BigInt(1ULL); }
                // A*xp + B*yp = g  => if Bg==1, then B=g, yp=1
        xp = BigInt(); yp = BigInt(1ULL);
    } else if (Bg.isOdd()) {
        BigInt inv;
        if (!invOdd(Ag, Bg, inv)) {
                        // Else gcd(Ag,Bg)=1; adjust to coprime Euclidean state
            BigInt r0 = A, r1 = B, s0(1ULL), s1(0ULL), t0(0ULL), t1(1ULL);
            while (!r1.isZero()) {
                BigInt q, rr; divmodAbs(r0, r1, q, rr);
                BigInt ns = sub(s0, mul(q, s1));
                BigInt nt = sub(t0, mul(q, t1));
                r0 = r1; r1 = rr; s0 = s1; s1 = ns; t0 = t1; t1 = nt;
            }
            x = na ? negate(s0) : s0;
            y = nb ? negate(t0) : t0;
            return r0;
        }
        xp = inv;
                // A*xp - g = k*B  (k integer)
        BigInt num = subAbs(mul(A, xp), g);
        BigInt kq, kr;
        divmodAbs(num, B, kq, kr);
                if (!kr.isZero()) { // remainder non-zero
            BigInt r0 = A, r1 = B, s0(1ULL), s1(0ULL), t0(0ULL), t1(1ULL);
            while (!r1.isZero()) {
                BigInt q, rr; divmodAbs(r0, r1, q, rr);
                BigInt ns = sub(s0, mul(q, s1));
                BigInt nt = sub(t0, mul(q, t1));
                r0 = r1; r1 = rr; s0 = s1; s1 = ns; t0 = t1; t1 = nt;
            }
            x = na ? negate(s0) : s0;
            y = nb ? negate(t0) : t0;
            return r0;
        }
        yp = negate(kq);
    } else if (Ag.isOne()) {
        xp = BigInt(1ULL); yp = BigInt();
        } else { // Ag odd, Bg even => subtract Ag from Bg to obtain y
        BigInt inv;
        if (!invOdd(Bg, Ag, inv)) {
            BigInt r0 = A, r1 = B, s0(1ULL), s1(0ULL), t0(0ULL), t1(1ULL);
            while (!r1.isZero()) {
                BigInt q, rr; divmodAbs(r0, r1, q, rr);
                BigInt ns = sub(s0, mul(q, s1));
                BigInt nt = sub(t0, mul(q, t1));
                r0 = r1; r1 = rr; s0 = s1; s1 = ns; t0 = t1; t1 = nt;
            }
            x = na ? negate(s0) : s0;
            y = nb ? negate(t0) : t0;
            return r0;
        }
        yp = inv;
        BigInt num = subAbs(mul(B, yp), g);
        BigInt kq, kr;
        divmodAbs(num, A, kq, kr);
        if (!kr.isZero()) {
            BigInt r0 = A, r1 = B, s0(1ULL), s1(0ULL), t0(0ULL), t1(1ULL);
            while (!r1.isZero()) {
                BigInt q, rr; divmodAbs(r0, r1, q, rr);
                BigInt ns = sub(s0, mul(q, s1));
                BigInt nt = sub(t0, mul(q, t1));
                r0 = r1; r1 = rr; s0 = s1; s1 = ns; t0 = t1; t1 = nt;
            }
            x = na ? negate(s0) : s0;
            y = nb ? negate(t0) : t0;
            return r0;
        }
        xp = negate(kq);
    }
    x = na ? negate(xp) : xp;
    y = nb ? negate(yp) : yp;
    return g;
}
