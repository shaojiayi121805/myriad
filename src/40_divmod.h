// ============================================================
// src/40_divmod.h - Knuth division, Burnikel-Ziegler divide-and-conquer division and div/mod/divmod
// ============================================================
// ------------------------------------------------------------
//  Unsigned division: Knuth Algorithm D (base 2^64)
//  Knuth division kernel only for alignment / very small sizes
// ------------------------------------------------------------
// 4-limb block reduction by a single-limb divisor (precomputed reciprocal blocks).
// Struct layout is part of the assembly ABI: D, s, inv, C1..C5.
struct GjMod4Cps { u64 D, s, inv, C1, C2, C3, C4, C5, C6, C7, C8, C9, d; };
extern "C" u64 myriad_mod_1s_4p(const u64 *ap, size_t n, const GjMod4Cps *c);
extern "C" u64 myriad_mod_1s_8p(const u64 *ap, size_t n, const GjMod4Cps *c);
#if !GJ_WIN64_GNU_ASM
extern "C" u64 myriad_mod_1s_4p(const u64 *ap, size_t n, const GjMod4Cps *c) {
    u64 d = c->D >> c->s;
    if (!d) return 0;
    u128 r = 0;
    for (size_t i = n; i-- > 0;) r = ((r << 64) | (u128)ap[i]) % d;
    return (u64)r;
}
extern "C" u64 myriad_mod_1s_8p(const u64 *ap, size_t n, const GjMod4Cps *c) {
    return myriad_mod_1s_4p(ap, n, c);
}
#endif
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak myriad_mod_1s_4p\n"
"myriad_mod_1s_4p:\n"
"push rbx\n"
"push rbp\n"
"push rdi\n"
"push rsi\n"
"push r12\n"
"push r13\n"
"push r14\n"
"push r15\n"
"mov rdi, rcx\n"
"mov rsi, rdx\n"
"mov r14, r8\n"
"xor r8d, r8d\n"
"mov r15, qword ptr [r14+0]\n"
"mov r11, qword ptr [r14+24]\n"
"mov rbx, qword ptr [r14+32]\n"
"mov rbp, qword ptr [r14+40]\n"
"mov r13, qword ptr [r14+48]\n"
"mov r12, qword ptr [r14+56]\n"
"mov rdx, rsi\n"
"and edx, 3\n"
"je .Lgjmod4_init0\n"
"cmp edx, 2\n"
"jb .Lgjmod4_init1\n"
"je .Lgjmod4_init2\n"
"lea rdi, [rdi+rsi*8-24]\n"
"mov rax, qword ptr [rdi+8]\n"
"mul r11\n"
"mov r9, qword ptr [rdi]\n"
"add r9, rax\n"
"adc r8, rdx\n"
"mov rax, qword ptr [rdi+16]\n"
"mul rbx\n"
"add r9, rax\n"
"adc r8, rdx\n"
"jmp .Lgjmod4_afterinit\n"
".Lgjmod4_init0:\n"
"lea rdi, [rdi+rsi*8-32]\n"
"mov rax, qword ptr [rdi+8]\n"
"mul r11\n"
"mov r9, qword ptr [rdi]\n"
"add r9, rax\n"
"adc r8, rdx\n"
"mov rax, qword ptr [rdi+16]\n"
"mul rbx\n"
"add r9, rax\n"
"adc r8, rdx\n"
"mov rax, qword ptr [rdi+24]\n"
"mul rbp\n"
"add r9, rax\n"
"adc r8, rdx\n"
"jmp .Lgjmod4_afterinit\n"
".Lgjmod4_init1:\n"
"lea rdi, [rdi+rsi*8-8]\n"
"mov r9, qword ptr [rdi]\n"
"jmp .Lgjmod4_afterinit\n"
".Lgjmod4_init2:\n"
"lea rdi, [rdi+rsi*8-16]\n"
"mov r8, qword ptr [rdi+8]\n"
"mov r9, qword ptr [rdi]\n"
".Lgjmod4_afterinit:\n"
"sub rsi, 4\n"
"jbe .Lgjmod4_tail\n"
".Lgjmod4_loop:\n"
"mov rax, qword ptr [rdi-24]\n"
"mov r10, qword ptr [rdi-32]\n"
"mul r11\n"
"add r10, rax\n"
"mov rax, qword ptr [rdi-16]\n"
"mov ecx, 0\n"
"adc rcx, rdx\n"
"mul rbx\n"
"add r10, rax\n"
"mov rax, qword ptr [rdi-8]\n"
"adc rcx, rdx\n"
"sub rdi, 32\n"
"mul rbp\n"
"add r10, rax\n"
"mov rax, r13\n"
"adc rcx, rdx\n"
"mul r9\n"
"add r10, rax\n"
"mov rax, r12\n"
"adc rcx, rdx\n"
"mul r8\n"
"mov r9, r10\n"
"mov r8, rcx\n"
"add r9, rax\n"
"adc r8, rdx\n"
"sub rsi, 4\n"
"ja .Lgjmod4_loop\n"
".Lgjmod4_tail:\n"
"mov esi, dword ptr [r14+8]\n"
"mov rax, r8\n"
"mul r11\n"
"mov r8, rax\n"
"add r8, r9\n"
"adc rdx, 0\n"
"xor ecx, ecx\n"
"sub ecx, esi\n"
"mov rdi, r8\n"
"shr rdi, cl\n"
"mov ecx, esi\n"
"shl rdx, cl\n"
"or rdi, rdx\n"
"mov rax, rdi\n"
"mul qword ptr [r14+16]\n"
"mov r9, rax\n"
"shl r8, cl\n"
"inc rdi\n"
"add r9, r8\n"
"adc rdx, rdi\n"
"imul rdx, r15\n"
"sub r8, rdx\n"
"lea rax, [r8+r15]\n"
"cmp r9, r8\n"
"cmovb r8, rax\n"
"mov rax, r8\n"
"sub rax, r15\n"
"cmovb rax, r8\n"
"shr rax, cl\n"
"pop r15\n"
"pop r14\n"
"pop r13\n"
"pop r12\n"
"pop rsi\n"
"pop rdi\n"
"pop rbp\n"
"pop rbx\n"
"ret\n"
".att_syntax prefix\n");
#endif

#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak myriad_mod_1s_8p\n"
"myriad_mod_1s_8p:\n"
"push rbx\n"
"push rbp\n"
"push rdi\n"
"push rsi\n"
"push r12\n"
"push r13\n"
"push r14\n"
"push r15\n"
"mov rdi, rcx\n"
"mov rsi, rdx\n"
"mov r14, r8\n"
"mov r15, qword ptr [r14+0]\n"
"mov rbx, rsi\n"
"and ebx, 7\n"
"jnz .Lgjmod8_grp\n"
"mov ebx, 8\n"
".Lgjmod8_grp:\n"
"mov r12, rsi\n"
"sub r12, rbx\n"
"lea rdi, [rdi+r12*8]\n"
"mov r9, qword ptr [rdi]\n"
"xor r8d, r8d\n"
"cmp ebx, 1\n"
"je .Lgjmod8_topdone\n"
"mov rbp, rbx\n"
"dec rbp\n"
"lea r10, [rdi+8]\n"
"lea r11, [r14+24]\n"
".Lgjmod8_toploop:\n"
"mov rax, qword ptr [r10]\n"
"mul qword ptr [r11]\n"
"add r9, rax\n"
"adc r8, rdx\n"
"add r10, 8\n"
"add r11, 8\n"
"dec rbp\n"
"jnz .Lgjmod8_toploop\n"
".Lgjmod8_topdone:\n"
"mov rsi, r12\n"
"test rsi, rsi\n"
"jz .Lgjmod8_tail\n"
".Lgjmod8_loop:\n"
"sub rdi, 64\n"
"xor ecx, ecx\n"
"mov r10, qword ptr [rdi]\n"
"mov rax, qword ptr [rdi+8]\n"
"mul qword ptr [r14+24]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+16]\n"
"mul qword ptr [r14+32]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+24]\n"
"mul qword ptr [r14+40]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+32]\n"
"mul qword ptr [r14+48]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+40]\n"
"mul qword ptr [r14+56]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+48]\n"
"mul qword ptr [r14+64]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, qword ptr [rdi+56]\n"
"mul qword ptr [r14+72]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, r9\n"
"mul qword ptr [r14+80]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov rax, r8\n"
"mul qword ptr [r14+88]\n"
"add r10, rax\n"
"adc rcx, rdx\n"
"mov r9, r10\n"
"mov r8, rcx\n"
"sub rsi, 8\n"
"jnz .Lgjmod8_loop\n"
".Lgjmod8_tail:\n"
"mov r11, qword ptr [r14+24]\n"
"mov esi, dword ptr [r14+8]\n"
"mov rax, r8\n"
"mul r11\n"
"mov r8, rax\n"
"add r8, r9\n"
"adc rdx, 0\n"
"xor ecx, ecx\n"
"sub ecx, esi\n"
"mov rdi, r8\n"
"shr rdi, cl\n"
"mov ecx, esi\n"
"shl rdx, cl\n"
"or rdi, rdx\n"
"mov rax, rdi\n"
"mul qword ptr [r14+16]\n"
"mov r9, rax\n"
"shl r8, cl\n"
"inc rdi\n"
"add r9, r8\n"
"adc rdx, rdi\n"
"imul rdx, r15\n"
"sub r8, rdx\n"
"lea rax, [r8+r15]\n"
"cmp r9, r8\n"
"cmovb r8, rax\n"
"mov rax, r8\n"
"sub rax, r15\n"
"cmovb rax, r8\n"
"shr rax, cl\n"
"pop r15\n"
"pop r14\n"
"pop r13\n"
"pop r12\n"
"pop rsi\n"
"pop rdi\n"
"pop rbp\n"
"pop rbx\n"
"ret\n"
".att_syntax prefix\n");
#endif

inline GjMod4Cps myriad_mod4_makeCps(u64 d) {
    GjMod4Cps c;
    c.d = d;
    c.s = (u64)__builtin_clzll(d);
    c.D = d << c.s;
    u64 r;
    c.inv = div128by64((u64)(~0ULL - c.D), ~0ULL, c.D, r);
    u64 s = c.s, inv = c.inv, D = c.D;
    u64 rsi = s ? ((1ULL << s) | (inv >> (64 - s))) : 1ULL;
    rsi *= (u64)(0 - D);
    u128 p = (u128)inv * rsi;
    u64 plo = (u64)p;
    u64 rdx = (u64)(p >> 64) + rsi;
    c.C1 = rsi >> s;
    u64 *cs[8] = { &c.C2, &c.C3, &c.C4, &c.C5, &c.C6, &c.C7, &c.C8, &c.C9 };
    for (int k = 0; k < 8; ++k) {
        rdx = (~rdx) * D;
        u64 t = rdx + D;
        if (plo >= rdx) t = rdx;
        p = (u128)inv * t;
        plo = (u64)p;
        rdx = (u64)(p >> 64) + t;
        *cs[k] = t >> s;
    }
    return c;
}

inline const GjMod4Cps &myriad_mod_cps_cached(u64 m) {
    struct ModCpsTls { u64 m = 0; GjMod4Cps cps; };
    static GjTlsSlot<ModCpsTls> slot;
    ModCpsTls &c = slot.get();
    if (c.m != m) {
        c.cps = myriad_mod4_makeCps(m);
        c.m = m;
    }
    return c.cps;
}

inline u64 myriad_mod_vec_small(const u64 *a, size_t n, u64 m) {
    if (m == 1 || n == 0) return 0;
    if (n >= 8 && m <= ((1ULL << 60) - 1ULL)) {
        const GjMod4Cps &c = myriad_mod_cps_cached(m);
        return myriad_mod_1s_8p(a, n, &c);
    }
    if (n >= 16 && m <= 0x3fffffffffffffffULL) {
        const GjMod4Cps &c = myriad_mod_cps_cached(m);
        return myriad_mod_1s_4p(a, n, &c);
    }
    u128 r = 0;
    for (size_t i = n; i-- > 0;) {
        r = ((((r << 64) | (u128)a[i]) % m));
    }
    return (u64)r;
}

inline u64 myriad_inv64_odd(u64 d) {
    u64 x = d;
    for (int i = 0; i < 6; ++i) x *= 2 - d * x;
    return x;
}

inline void myriad_mont_div_odd_vec(const u64 *a, size_t n, u64 d, u64 inv, u64 rem, u64 *q) {
    u64 hinv = (u64)(((u128)d * inv) >> 64);
    u64 invH = (u64)(0 - (u128)hinv * inv);
    u64 carry = rem;
    size_t pairs = n >> 1;
    for (size_t j = 0; j < pairs; ++j) {
        size_t i = j << 1;
        u64 a0 = a[i], a1 = a[i + 1];
        u64 t0 = a0 - carry;
        u64 b1 = (a0 < carry) ? 1ULL : 0ULL;
        u64 t1 = a1 - b1;
        u64 bout = (a1 < b1) ? 1ULL : 0ULL;
        u128 p0 = (u128)t0 * inv;
        u64 q0 = (u64)p0;
        u64 p0hi = (u64)(p0 >> 64);
        u64 q1 = p0hi + (u64)((u128)t1 * inv) + (u64)((u128)t0 * invH);
        u64 h0 = (u64)(((u128)d * q0) >> 64);
        u128 p1 = (u128)d * q1;
        u64 l1 = (u64)p1, h1 = (u64)(p1 >> 64);
        u64 sm = h0 + l1;
        u64 c1 = (sm < h0) ? 1ULL : 0ULL;
        carry = h1 + c1 + bout;
        q[i] = q0;
        q[i + 1] = q1;
    }
    if (n & 1) {
        size_t i = n - 1;
        u64 ai = a[i];
        u64 t = ai - carry;
        u64 borrow = (ai < carry) ? 1ULL : 0ULL;
        u64 qi = t * inv;
        u64 k = (u64)(((u128)d * qi) >> 64);
        carry = k + borrow;
        q[i] = qi;
    }
}

// Single-limb division by odd m>1: one top-down pass with preinverse
// (v = floor(B^2/(m<<s)) - B), quotient n limbs, remainder rem.
inline void myriad_divrem1_odd(u64 *q, const u64 *a, size_t n, u64 m, u64 &rem) {
    if (n == 0) { rem = 0; return; }
    unsigned s = (unsigned)__builtin_clzll(m);
    u64 d = m << s;
    u64 dummy = 0;
    u64 vlo = div128by64((u64)(0 - d), 0, d, dummy);
    u64 r = s ? (a[n - 1] >> (64 - s)) : 0;
    for (size_t i = n; i-- > 0;) {
        u64 n0 = s ? ((a[i] << s) | (i ? (a[i - 1] >> (64 - s)) : 0)) : a[i];
        u128 p1 = (u128)r * vlo;
        u64 h2 = (u64)(((u128)n0 * vlo) >> 64);
        u128 T = p1 + n0 + h2;
        u64 qhat = r + (u64)(T >> 64);
        u128 N = ((u128)r << 64) | n0;
        u128 p = (u128)qhat * d;
        u128 rr = N - p;
        if (rr >= (u128)d) { qhat++; rr -= d; }
        q[i] = qhat;
        r = (u64)rr;
    }
    rem = r >> s;
}

inline void divmodSmall(const BigInt &a, u64 m, BigInt &q, u64 &rem) {
    if (m == 0) throw std::runtime_error("MYRIAD: division by zero");
    size_t n = a.d.size();
    if (n == 0) { q.d.clear(); q.neg = false; rem = 0; return; }
    if (m == 1) { q = a; q.neg = false; rem = 0; return; }
    if (m & 1ULL) {
        q.d.assign(n, 0);
        myriad_divrem1_odd(q.d.data(), a.d.data(), n, m, rem);
        q.neg = false; q.norm();
        return;
    }
    unsigned t = (unsigned)__builtin_ctzll(m);
    u64 mo = m >> t;
    u64 mask = (1ULL << t) - 1ULL;
    u64 low = a.d[0] & mask;
    if (mo == 1) {
        q.d.assign(n, 0);
        for (size_t i = 0; i < n; ++i) {
            u64 v = a.d[i] >> t;
            if (i + 1 < n) v |= a.d[i + 1] << (64 - t);
            q.d[i] = v;
        }
        q.neg = false; q.norm();
        rem = low;
        return;
    }
    std::vector<u64> tmp(n);
    for (size_t i = 0; i < n; ++i) {
        u64 v = a.d[i] >> t;
        if (i + 1 < n) v |= a.d[i + 1] << (64 - t);
        tmp[i] = v;
    }
    size_t nn = n;
    while (nn > 0 && tmp[nn - 1] == 0) --nn;
    if (nn == 0) { q.d.clear(); q.neg = false; rem = low; return; }
    u64 r = 0;
    q.d.assign(nn, 0);
    myriad_divrem1_odd(q.d.data(), tmp.data(), nn, mo, r);
    q.neg = false; q.norm();
    rem = (r << t) | low;
}

inline u64 modSmall(const BigInt &a, u64 m) {
    if (m == 0) throw std::runtime_error("MYRIAD: division by zero");
    return myriad_mod_vec_small(a.d.data(), a.d.size(), m);
}

// Binary long division (simple & exact)
inline void divmodAbsBinary(const BigInt &a, const BigInt &b, BigInt &q, BigInt &r) {
    if (b.isZero()) throw std::runtime_error("MYRIAD: division by zero");
    if (cmpAbs(a, b) < 0) { q = BigInt(); r = absVal(a); return; }
    size_t shift = a.bitLength() - b.bitLength();
    r = absVal(a);
    q.d.assign((shift >> 6) + 1, 0);
    BigInt sub = shlBits(b, shift);
    for (size_t k = shift + 1; k-- > 0;) {
        if (cmpAbs(r, sub) >= 0) {
            r = subAbs(r, sub);
            r.neg = false;
            q.d[k >> 6] |= (1ULL << (k & 63));
        }
        if (k) sub.shrBitsInPlace(1);
    }
    q.neg = false; q.norm();
    r.neg = false; r.norm();
}

// Knuth D
inline void divmodAbsKnuth(const BigInt &a, const BigInt &b, BigInt &q, BigInt &r) {
    if (b.isZero()) throw std::runtime_error("MYRIAD: division by zero");
    if (cmpAbs(a, b) < 0) { q = BigInt(); r = absVal(a); return; }
    if (b.d.size() == 1) {
        u64 rem = 0;
        divmodSmall(a, b.d[0], q, rem);
        r = BigInt(rem);
        return;
    }
    const size_t n = b.d.size();
    const int s = clz64(b.d.back());
    GjVec vn(n, 0);
    if (s == 0) {
        vn = b.d;
    } else {
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) {
            u64 cur = b.d[i];
            vn[i] = (cur << s) | carry;
            carry = cur >> (64 - s);
        }
    }
    const size_t uLen = a.d.size();
    const size_t mLen = uLen - n;
    GjVec un(uLen + 1, 0);
    if (s == 0) {
        for (size_t i = 0; i < uLen; i++) un[i] = a.d[i];
        un[uLen] = 0;
    } else {
        u64 carry = 0;
        for (size_t i = 0; i < uLen; i++) {
            u64 cur = a.d[i];
            un[i] = (cur << s) | carry;
            carry = cur >> (64 - s);
        }
        un[uLen] = carry;
    }
    GjVec qd(mLen + 1, 0);
    const u64 vTop = vn[n - 1];
    const u64 vNext = vn[n - 2];
    const u128 BASE128 = ((u128)1) << 64;
    for (size_t jj = mLen + 1; jj-- > 0;) {
        size_t j = jj;
        u128 num = ((u128)un[j + n] << 64) | (u128)un[j + n - 1];
        u128 qhat, rhat;
        if (un[j + n] >= vTop) {
            qhat = BASE128 - 1;
            rhat = num - qhat * (u128)vTop;
        } else {
            u64 rr; qhat = div128by64(un[j + n], un[j + n - 1], vTop, rr); rhat = rr;
        }
        while (rhat < BASE128 &&
               qhat * (u128)vNext > ((rhat << 64) | (u128)un[j + n - 2])) {
            qhat--;
            rhat += vTop;
        }
        u64 qh = (u64)qhat;
        // multiply-subtract
        u64 carry = 0, borrow = 0;
        for (size_t i = 0; i < n; i++) {
            u128 prod = (u128)qh * vn[i] + carry;
            u64 plo = (u64)prod;
            carry = (u64)(prod >> 64);
            u64 ui = un[j + i];
            u64 t = ui - plo;
            u64 b1 = (ui < plo);
            u64 t2 = t - borrow;
            u64 b2 = (t < borrow);
            un[j + i] = t2;
            borrow = b1 | b2;
        }
        u64 ui = un[j + n];
        u64 t = ui - carry;
        u64 b1 = (ui < carry);
        u64 t2 = t - borrow;
        u64 b2 = (t < borrow);
        un[j + n] = t2;
        bool under = (b1 | b2) != 0;
        if (under) {
            qh--;
            u64 c = 0;
            for (size_t i = 0; i < n; i++) {
                u128 sum = (u128)un[j + i] + vn[i] + c;
                un[j + i] = (u64)sum;
                c = (u64)(sum >> 64);
            }
            un[j + n] += c;
        }
        qd[j] = qh;
    }
    q.d.assign(qd.begin(), qd.end());
    q.neg = false; q.norm();
    // remainder = un[0..n-1] >> s
    r.d.assign(n, 0);
    if (s == 0) {
        for (size_t i = 0; i < n; i++) r.d[i] = un[i];
    } else {
        for (size_t i = 0; i < n; i++) {
            u64 lo = un[i] >> s;
            u64 hi = (i + 1 < n) ? (un[i + 1] << (64 - s)) : 0;
            r.d[i] = lo | hi;
        }
    }
    r.neg = false; r.norm();
}


// ------------------------------------------------------------
//  gjdiv: Divide-and-conquer division (Burnikel-Ziegler), raw limb implementation
//    Requirement: top limb bit63 of divisor must be 1 (normalized); otherwise shift-normalize at caller
// ------------------------------------------------------------
namespace gjdiv {

inline void trimG(GjVec &v) { while (!v.empty() && v.back() == 0) v.pop_back(); }

inline int vCmpG(const GjVec &a, const GjVec &b) {
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (size_t i = a.size(); i-- > 0;) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

inline GjVec vAddG(const GjVec &a, const GjVec &b) {
    const GjVec *px = &a, *py = &b;
    if (px->size() < py->size()) std::swap(px, py);
    size_t n = px->size(), m = py->size();
    GjVec r(n + 1, 0);
    u64 c = 0;
#if GJ_WIN64_GNU_ASM
    if (m) c = myriad_add_n(r.data(), px->data(), py->data(), m);
    if (n > m) std::memcpy(r.data() + m, px->data() + m, (n - m) * sizeof(u64));
#else
    for (size_t i = 0; i < m; i++) { u64 s = px->at(i) + py->at(i); u64 c1=(s<px->at(i)); u64 s2=s+c; c=(s2<s)?1:(c1|(s2<s?1:0)); r[i]=s2; }
    for (size_t i = m; i < n; i++) r[i] = px->at(i);
#endif
    size_t i = m;
    for (; c && i < n; i++) { u64 v = r[i] + c; c = (v < c) ? 1 : 0; r[i] = v; }
    r[n] = c;
    trimG(r);
    return r;
}

// a - b (requires a >= b)
inline GjVec vSubG(const GjVec &a, const GjVec &b) {
    size_t n = a.size(), m = b.size();
    GjVec r(n, 0);
    u64 borrow = 0;
#if GJ_WIN64_GNU_ASM
    if (m) borrow = myriad_sub_n(r.data(), a.data(), b.data(), m);
    if (n > m) std::memcpy(r.data() + m, a.data() + m, (n - m) * sizeof(u64));
#else
    for (size_t i = 0; i < m; i++) {
        u64 av = a[i], bv = b[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - borrow; u64 b2 = (t < borrow);
        r[i] = t2; borrow = b1 | b2;
    }
    for (size_t i = m; i < n; i++) r[i] = a[i];
#endif
    size_t i = m;
    for (; borrow && i < n; i++) { u64 v = r[i]; r[i] = v - 1; borrow = (v == 0) ? 1 : 0; }
    trimG(r);
    return r;
}

inline void vDecG(GjVec &v) {
    size_t i = 0;
    while (i < v.size()) {
        if (v[i]) { v[i]--; break; }
        v[i] = ~0ULL; i++;
    }
    trimG(v);
}
inline void vIncG(GjVec &v) {
    size_t i = 0;
    while (i < v.size()) {
        v[i]++;
        if (v[i]) return;
        i++;
    }
    v.push_back(1);
}

inline GjVec vMulG(const GjVec &a, const GjVec &b) {
    if (a.empty() || b.empty()) return GjVec();
    size_t na = a.size(), nb = b.size();
    GjVec r(na + nb, 0);
    size_t lo = na < nb ? na : nb;
#if MYRIAD_HAVE_FFT_AVX2
    if (gjcpu::hasAvx2() && gjfft::fftWins(na, nb, false)) {
        if (gjfft::fftMulRaw(a.data(), na, b.data(), nb, r.data(), na + nb)) { trimG(r); return r; }
    }
#endif
    if (lo < ::myriad::tuning::karaThresh()) mulRaw(a.data(), na, b.data(), nb, r.data());
    else if (lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, false))
        gjntt::nttMulRaw(a.data(), na, b.data(), nb, r.data(), false);
    else gjmul::mulKara(a.data(), na, b.data(), nb, r.data());
    trimG(r);
    return r;
}

inline GjVec vBlkG(const GjVec &v, size_t off, size_t len) {
    size_t cnt = (off < v.size()) ? (v.size() - off < len ? v.size() - off : len) : 0;
    GjVec r(cnt ? cnt : len, 0);
    if (cnt) std::memcpy(r.data(), v.data() + off, cnt * sizeof(u64));
    trimG(r);
    return r;
}

// hi * beta^m + lo
inline GjVec vCatG(const GjVec &hi, const GjVec &lo, size_t m) {
    size_t sz = (m + hi.size() > lo.size()) ? (m + hi.size()) : lo.size();
    GjVec r(sz, 0);
    if (!hi.empty()) std::memcpy(r.data() + m, hi.data(), hi.size() * sizeof(u64));
    if (!lo.empty()) std::memcpy(r.data(), lo.data(), lo.size() * sizeof(u64));
    trimG(r);
    return r;
}

inline GjVec shlVG(const GjVec &v, unsigned s) {
    if (v.empty() || s == 0) return v;
    GjVec r(v.size() + 1, 0);
    u64 carry = 0;
    for (size_t i = 0; i < v.size(); i++) { r[i] = (v[i] << s) | carry; carry = v[i] >> (64 - s); }
    r[v.size()] = carry;
    trimG(r);
    return r;
}
inline GjVec shrVG(const GjVec &v, unsigned s) {
    if (v.empty() || s == 0) return v;
    GjVec r(v.size(), 0);
    for (size_t i = 0; i < v.size(); i++) {
        u64 lo = v[i] >> s;
        u64 hi = (i + 1 < v.size()) ? (v[i + 1] << (64 - s)) : 0;
        r[i] = lo | hi;
    }
    trimG(r);
    return r;
}

// Callable Knuth D (raw), requires b normalized (b.back() bit63=1)
inline void knuthRawG(const GjVec &a, const GjVec &b,
                      GjVec &q, GjVec &r) {
    if (vCmpG(a, b) < 0) { q.clear(); r = a; trimG(r); return; }
    size_t n = b.size();
    if (n == 1) {
        u64 dv = b[0], rem = 0;
        q.assign(a.size(), 0);
        for (size_t i = a.size(); i-- > 0;) {
            q[i] = div128by64(rem, a[i], dv, rem);
        }
        trimG(q);
        r.clear(); if (rem) r.push_back(rem);
        return;
    }
    const GjVec &vn = b;
    GjVec un(a.size() + 1, 0);
    for (size_t i = 0; i < a.size(); i++) un[i] = a[i];
    size_t mLen = a.size() - n;
    q.assign(mLen + 1, 0);
    u64 vTop = vn[n - 1], vNext = vn[n - 2];
    const u128 BASE = ((u128)1) << 64;
    for (size_t jj = mLen + 1; jj-- > 0;) {
        size_t j = jj;
        u128 num = ((u128)un[j + n] << 64) | (u128)un[j + n - 1];
        u128 qhat, rhat;
        if (un[j + n] >= vTop) { qhat = BASE - 1; rhat = num - qhat * (u128)vTop; }
        else { u64 rr; qhat = div128by64(un[j + n], un[j + n - 1], vTop, rr); rhat = rr; }
        while (rhat < BASE && qhat * (u128)vNext > ((rhat << 64) | (u128)un[j + n - 2])) {
            qhat--; rhat += vTop;
        }
        u64 qh = (u64)qhat;
#if GJ_WIN64_GNU_ASM
        u64 borrow = myriad_submul1u(un.data() + j, vn.data(), n, qh);
        if (borrow) {
            qh--;
            u64 c = myriad_add_n(un.data() + j, un.data() + j, vn.data(), n);
            un[j + n] += c;
        }
#else
        u64 carry = 0, borrow = 0;
        for (size_t i = 0; i < n; i++) {
            u128 prod = (u128)qh * vn[i] + carry;
            u64 plo = (u64)prod;
            carry = (u64)(prod >> 64);
            u64 ui = un[j + i];
            u64 t = ui - plo; u64 b1 = (ui < plo);
            u64 t2 = t - borrow; u64 b2 = (t < borrow);
            un[j + i] = t2; borrow = b1 | b2;
        }
        u64 ui = un[j + n];
        u64 t = ui - carry; u64 b1 = (ui < carry);
        u64 t2 = t - borrow; u64 b2 = (t < borrow);
        un[j + n] = t2;
        if (b1 | b2) {
            qh--;
            u64 c = 0;
            for (size_t i = 0; i < n; i++) {
                u128 s2 = (u128)un[j + i] + vn[i] + c;
                un[j + i] = (u64)s2; c = (u64)(s2 >> 64);
            }
            un[j + n] += c;
        }
#endif
        q[j] = qh;
    }
    trimG(q);
    r.assign(un.begin(), un.begin() + n);
    trimG(r);
}

static const size_t BZ_BASE = ::myriad::tuning::bzBase();

inline void div2n1nG(const GjVec &A, const GjVec &B, size_t n,
                     GjVec &Q, GjVec &R);

// X: <= 3m limbs (trimmed), B: 2m limbs trimmed and normalized; requires X < B*beta^m
inline void div3n2nG(const GjVec &X, const GjVec &B, size_t m,
                     GjVec &Q, GjVec &R) {
    GjVec b0 = vBlkG(B, 0, m), b1 = vBlkG(B, m, m);
    GjVec x0 = vBlkG(X, 0, m), x1 = vBlkG(X, m, m), x2 = vBlkG(X, 2 * m, m);
    GjVec R1;
    if (vCmpG(x2, b1) < 0) {
        GjVec top = vCatG(x2, x1, m);
        div2n1nG(top, b1, m, Q, R1);
    } else {
        Q.assign(m, ~0ULL);
        GjVec t1 = vSubG(x2, b1);
        R1 = vAddG(vCatG(t1, x1, m), b1);
    }
    GjVec prod = vMulG(Q, b0);
    GjVec cur = vCatG(R1, x0, m);
    while (vCmpG(cur, prod) < 0) {
        vDecG(Q);
        cur = vAddG(cur, B);
    }
    R = vSubG(cur, prod);
    while (vCmpG(R, B) >= 0) {
        vIncG(Q);
        R = vSubG(R, B);
    }
}

// A: trimmed, A < B*beta^n; B exactly n limbs, trimmed, normalized
inline void div2n1nG(const GjVec &A, const GjVec &B, size_t n,
                     GjVec &Q, GjVec &R) {
    if (vCmpG(A, B) < 0) { Q.clear(); R = A; trimG(R); return; }
    if (n & 1) {
                // Add one low 0 digit (i.e. beta), n+1 ensures alignment
        GjVec A2(A.size() + 1, 0), B2(B.size() + 1, 0);
        for (size_t i = 0; i < A.size(); i++) A2[i + 1] = A[i];
        for (size_t i = 0; i < B.size(); i++) B2[i + 1] = B[i];
        GjVec Q2, R2;
        div2n1nG(A2, B2, n + 1, Q2, R2);
        Q = Q2;
        if (R2.size() <= 1) R.clear();
        else { R.assign(R2.begin() + 1, R2.end()); trimG(R); }
        return;
    }
    if (n <= BZ_BASE) { knuthRawG(A, B, Q, R); return; }
    size_t m = n / 2;
    GjVec a0 = vBlkG(A, 0, m), a1 = vBlkG(A, m, m);
    GjVec a2 = vBlkG(A, 2 * m, m), a3 = vBlkG(A, 3 * m, m);
    GjVec H = vCatG(vCatG(a3, a2, m), a1, m);
    GjVec Q1, R1, Q2, R2;
    div3n2nG(H, B, m, Q1, R1);
    GjVec M = vCatG(R1, a0, m);
    div3n2nG(M, B, m, Q2, R2);
    Q = vCatG(Q1, Q2, m);
    R = R2;
}


// ---- BZ recursion: all intermediates from thread-reused arena; recursion does not allocate ----
struct BzV { u64 *p; size_t n; };
struct BzA {
    u64 *base; size_t used, cap;
    u64 *alloc(size_t n) {
        if (used + n > cap) {
            throw std::runtime_error("MYRIAD: BZ arena overflow");
        }
        u64 *r = base + used; used += n; return r;
    }
};
inline BzV bzTrim(u64 *p, size_t n) { while (n && p[n - 1] == 0) n--; return {p, n}; }
inline int bzCmp(BzV a, BzV b) {
    if (a.n != b.n) return a.n < b.n ? -1 : 1;
    for (size_t i = a.n; i-- > 0;) if (a.p[i] != b.p[i]) return a.p[i] < b.p[i] ? -1 : 1;
    return 0;
}
inline BzV bzBlk(BzV v, size_t off, size_t len, BzA &ar) {
    (void)ar;
    if (off >= v.n) return {nullptr, 0};
    size_t cnt = v.n - off; if (cnt > len) cnt = len;
    u64 *p = v.p + off;
    while (cnt && p[cnt - 1] == 0) cnt--;
    return {p, cnt};
}
inline BzV bzCat(BzV hi, BzV lo, size_t m, BzA &ar) {
    if (!hi.n) return lo;
    size_t sz = m + hi.n; if (lo.n > sz) sz = lo.n;
    u64 *p = ar.alloc(sz);
    if (lo.n) std::memcpy(p, lo.p, lo.n * sizeof(u64));
    if (lo.n < m) std::memset(p + lo.n, 0, (m - lo.n) * sizeof(u64));
    std::memcpy(p + m, hi.p, hi.n * sizeof(u64));
    return bzTrim(p, sz);
}
inline BzV bzCat3(BzV a3, BzV a2, BzV a1, size_t m, BzA &ar) {
    size_t sz = 3 * m;
    u64 *p = ar.alloc(sz);
    std::memset(p, 0, sz * sizeof(u64));
    if (a1.n) std::memcpy(p, a1.p, (a1.n < m ? a1.n : m) * sizeof(u64));
    if (a2.n) std::memcpy(p + m, a2.p, (a2.n < m ? a2.n : m) * sizeof(u64));
    if (a3.n) std::memcpy(p + 2 * m, a3.p, (a3.n < m ? a3.n : m) * sizeof(u64));
    return bzTrim(p, sz);
}
inline BzV bzAdd(BzV a, BzV b, BzA &ar) {
    if (a.n < b.n) std::swap(a, b);
    size_t n = a.n, m = b.n;
    u64 *p = ar.alloc(n + 1);
    u64 c = 0;
#if GJ_WIN64_GNU_ASM
    if (m) c = myriad_add_n(p, a.p, b.p, m);
    if (n > m) std::memcpy(p + m, a.p + m, (n - m) * sizeof(u64));
#else
    for (size_t i = 0; i < m; i++) {
        u64 s = a.p[i] + b.p[i]; u64 c1 = (s < a.p[i]) ? 1 : 0;
        u64 s2 = s + c; u64 c2 = (s2 < c) ? 1 : 0;
        p[i] = s2; c = c1 | c2;
    }
    if (n > m) std::memcpy(p + m, a.p + m, (n - m) * sizeof(u64));
#endif
    size_t i = m;
    for (; c && i < n; i++) { u64 v = p[i] + c; c = (v < c) ? 1 : 0; p[i] = v; }
    p[n] = c;
    return bzTrim(p, n + 1);
}
inline BzV bzSub(BzV a, BzV b, BzA &ar) { // requires a >= b
    size_t n = a.n, m = b.n;
    u64 *p = ar.alloc(n);
    u64 br = 0;
#if GJ_WIN64_GNU_ASM
    if (m) br = myriad_sub_n(p, a.p, b.p, m);
    if (n > m) std::memcpy(p + m, a.p + m, (n - m) * sizeof(u64));
#else
    for (size_t i = 0; i < m; i++) {
        u64 av = a.p[i], bv = b.p[i];
        u64 t = av - bv; u64 b1 = (av < bv) ? 1 : 0;
        u64 t2 = t - br; u64 b2 = (t < br) ? 1 : 0;
        p[i] = t2; br = b1 | b2;
    }
    if (n > m) std::memcpy(p + m, a.p + m, (n - m) * sizeof(u64));
#endif
    size_t i = m;
    for (; br && i < n; i++) { u64 v = p[i]; p[i] = v - 1; br = (v == 0) ? 1 : 0; }
    return bzTrim(p, n);
}
inline BzV bzMul(BzV a, BzV b, BzA &ar) {
    if (!a.n || !b.n) return {nullptr, 0};
    size_t na = a.n, nb = b.n;
    u64 *p = ar.alloc(na + nb);
    size_t lo = na < nb ? na : nb;
    bool done = false;
#if MYRIAD_HAVE_FFT_AVX2
    if (lo >= ::myriad::tuning::karaThresh() && gjcpu::hasAvx2() && gjfft::fftWins(na, nb, false))
        done = gjfft::fftMulRaw(a.p, na, b.p, nb, p, na + nb);
#endif
    if (!done) {
        if (lo < ::myriad::tuning::karaThresh()) mulRaw(a.p, na, b.p, nb, p);
        else if (lo >= ::myriad::tuning::nttThresh() && gjntt::nttWins(na, nb, false))
            gjntt::nttMulRaw(a.p, na, b.p, nb, p, false);
        else gjmul::mulKara(a.p, na, b.p, nb, p);
    }
    return bzTrim(p, na + nb);
}
inline void bzDec(BzV &v, BzA &ar) {
    size_t i = 0;
    while (i < v.n) { if (v.p[i]) { v.p[i]--; break; } v.p[i] = ~0ULL; i++; }
    v.n = v.n; while (v.n && v.p[v.n - 1] == 0) v.n--;
    (void)ar;
}
inline BzV bzInc(BzV v, BzA &ar) {
    u64 *p = ar.alloc(v.n + 1);
    std::memcpy(p, v.p, v.n * sizeof(u64));
    size_t i = 0;
    while (i < v.n) { p[i]++; if (p[i]) break; i++; }
    if (i == v.n) p[v.n] = 1;
    return bzTrim(p, v.n + 1);
}
// ---- Pre-normalized 3/2 periodic recursion (Moller-Granlund / GMP sbpi1 approach) ----
inline void gjdiv_umul(u64 &hi, u64 &lo, u64 a, u64 b) {
    u128 p = (u128)a * b; hi = (u64)(p >> 64); lo = (u64)p;
}
inline void gjdiv_addss(u64 &hi, u64 &lo, u64 ah, u64 al, u64 bh, u64 bl) {
    u128 s = (((u128)ah << 64) | al) + (((u128)bh << 64) | bl);
    hi = (u64)(s >> 64); lo = (u64)s;
}
inline void gjdiv_subss(u64 &hi, u64 &lo, u64 ah, u64 al, u64 bh, u64 bl) {
    u128 s = (((u128)ah << 64) | al) - (((u128)bh << 64) | bl);
    hi = (u64)(s >> 64); lo = (u64)s;
}
inline u64 gjdiv_calc_dinv(u64 d1, u64 d0) {
    u64 r2 = (~0ULL) - d1, r1 = (~0ULL) - d0, r0 = ~0ULL;
    u64 rem;
    u64 q = div128by64(r2, r1, d1, rem);
    for (;;) {
        u128 p0 = (u128)q * d0; u64 lo0 = (u64)p0, c0 = (u64)(p0 >> 64);
        u128 p1 = (u128)q * d1 + c0; u64 lo1 = (u64)p1, hi1 = (u64)(p1 >> 64);
        bool le = (hi1 < r2) || (hi1 == r2 && (lo1 < r1 || (lo1 == r1 && lo0 <= r0)));
        if (le) return q;
        q--;
    }
}
inline void gjdiv_udiv3by2(u64 &q, u64 &r1, u64 &r0, u64 n2, u64 n1, u64 n0,
                           u64 d1, u64 d0, u64 dinv) {
    u64 q0; gjdiv_umul(q, q0, n2, dinv);
    gjdiv_addss(q, q0, q, q0, n2, n1);
    r1 = (u64)(n1 - d1 * q);
    gjdiv_subss(r1, r0, r1, n0, d1, d0);
    u64 t1, t0; gjdiv_umul(t1, t0, d0, q);
    gjdiv_subss(r1, r0, r1, r0, t1, t0);
    q++;
    u64 mask = -(u64)(r1 >= q0);
    q += mask;
    gjdiv_addss(r1, r0, r1, r0, mask & d1, mask & d0);
    if (r1 >= d1) {
        if (r1 > d1 || r0 >= d0) { q++; gjdiv_subss(r1, r0, r1, r0, d1, d0); }
    }
}
inline void bzSbpi1Leaf(BzV A, BzV B, BzV &Q, BzV &R, BzA &ar) {
    size_t nn = A.n, dn = B.n;
    u64 *un = ar.alloc(nn + 1);
    std::memcpy(un, A.p, nn * sizeof(u64));
    un[nn] = 0;
    size_t m = nn - dn;
    u64 *qp = ar.alloc(m + 1);
    int qh = 0;
    if (nn >= dn) {
        int c = 0;
        for (size_t i = dn; i-- > 0;) {
            u64 x = un[nn - dn + i], y = B.p[i];
            if (x != y) { c = (x > y) ? 1 : -1; break; }
        }
        if (c >= 0) { qh = 1; myriad_sub_n(un + m, un + m, B.p, dn); }
    }
    qp[m] = (u64)qh;
    size_t dn2 = dn - 2;
    u64 d1 = B.p[dn - 1], d0 = B.p[dn - 2];
    u64 dinv = gjdiv_calc_dinv(d1, d0);
    u64 *np = un + (nn - 2);
    u64 n1 = np[1];
    for (size_t it = m; it > 0; it--) {
        np--;
        if (n1 == d1 && np[1] == d0) {
            u64 q = ~0ULL;
            (void)myriad_submul_ret(np - dn2, B.p, dn, q);
            n1 = np[1];
            qp[it - 1] = q;
        } else {
            u64 q, n0;
            gjdiv_udiv3by2(q, n1, n0, n1, np[1], np[0], d1, d0, dinv);
            u64 cy = myriad_submul_ret(np - dn2, B.p, dn2, q);
            u64 cy1 = (n0 < cy); n0 -= cy;
            cy = (n1 < cy1); n1 -= cy1;
            np[0] = n0;
            if (cy) {
                u64 c = myriad_add_n(np - dn2, np - dn2, B.p, dn2 + 1);
                n1 += d1 + c;
                q--;
            }
            qp[it - 1] = q;
        }
    }
    np[1] = n1;
    Q = bzTrim(qp, m + 1);
    R = bzTrim(un, dn);
}
inline void bzKnuth(BzV A, BzV B, BzV &Q, BzV &R, BzA &ar) {
    if (bzCmp(A, B) < 0) { Q = {nullptr, 0}; R = A; return; }
    if (B.n >= 3) { bzSbpi1Leaf(A, B, Q, R, ar); return; }
    size_t n = B.n;
    if (n == 1) {
        u64 dv = B.p[0], rem = 0;
        u64 *qp = ar.alloc(A.n);
        for (size_t i = A.n; i-- > 0;) qp[i] = div128by64(rem, A.p[i], dv, rem);
        Q = bzTrim(qp, A.n);
        if (rem) { u64 *rp = ar.alloc(1); rp[0] = rem; R = {rp, 1}; }
        else R = {nullptr, 0};
        return;
    }
    u64 *vn = B.p;
    u64 *un = ar.alloc(A.n + 1);
    std::memcpy(un, A.p, A.n * sizeof(u64));
    un[A.n] = 0;
    size_t mLen = A.n - n;
    u64 *qp = ar.alloc(mLen + 1);
    u64 vTop = vn[n - 1], vNext = vn[n - 2];
    const u128 BASE = ((u128)1) << 64;
    for (size_t jj = mLen + 1; jj-- > 0;) {
        size_t j = jj;
        u128 num = ((u128)un[j + n] << 64) | (u128)un[j + n - 1];
        u128 qhat, rhat;
        if (un[j + n] >= vTop) { qhat = BASE - 1; rhat = num - qhat * (u128)vTop; }
        else { u64 rr; qhat = div128by64(un[j + n], un[j + n - 1], vTop, rr); rhat = rr; }
        while (rhat < BASE && qhat * (u128)vNext > ((rhat << 64) | (u128)un[j + n - 2])) {
            qhat--; rhat += vTop;
        }
        u64 qh = (u64)qhat;
#if GJ_WIN64_GNU_ASM
        u64 borrow = myriad_submul1u(un + j, vn, n, qh);
        if (borrow) {
            qh--;
            u64 c = myriad_add_n(un + j, un + j, vn, n);
            un[j + n] += c;
        }
#else
        u64 carry = 0, borrow = 0;
        for (size_t i = 0; i < n; i++) {
            u128 prod = (u128)qh * vn[i] + carry;
            u64 plo = (u64)prod;
            carry = (u64)(prod >> 64);
            u64 ui = un[j + i];
            u64 t = ui - plo; u64 b1 = (ui < plo);
            u64 t2 = t - borrow; u64 b2 = (t < borrow);
            un[j + i] = t2; borrow = b1 | b2;
        }
        u64 ui = un[j + n];
        u64 t = ui - carry; u64 b1 = (ui < carry);
        u64 t2 = t - borrow; u64 b2 = (t < borrow);
        un[j + n] = t2;
        if (b1 | b2) {
            qh--;
            u64 c = 0;
            for (size_t i = 0; i < n; i++) {
                u128 s2 = (u128)un[j + i] + vn[i] + c;
                un[j + i] = (u64)s2; c = (u64)(s2 >> 64);
            }
            un[j + n] += c;
        }
#endif
        qp[j] = qh;
    }
    Q = bzTrim(qp, mLen + 1);
    u64 *rp = ar.alloc(n);
    std::memcpy(rp, un, n * sizeof(u64));
    R = bzTrim(rp, n);
}
inline void bzDiv2n1n(BzV A, BzV B, size_t n, BzV &Q, BzV &R, BzA &ar);
inline void bzDiv3n2n(BzV X, BzV B, size_t m, BzV &Q, BzV &R, BzA &ar) {
    BzV b0 = bzBlk(B, 0, m, ar), b1 = bzBlk(B, m, m, ar);
    BzV x0 = bzBlk(X, 0, m, ar), x1 = bzBlk(X, m, m, ar), x2 = bzBlk(X, 2 * m, m, ar);
    BzV R1;
    if (bzCmp(x2, b1) < 0) {
        BzV top = bzBlk(X, m, 2 * m, ar);
        bzDiv2n1n(top, b1, m, Q, R1, ar);
    } else {
        u64 *qp = ar.alloc(m); for (size_t i = 0; i < m; i++) qp[i] = ~0ULL;
        Q = {qp, m};
        BzV t1 = bzSub(x2, b1, ar);
        R1 = bzAdd(bzCat(t1, x1, m, ar), b1, ar);
    }
    BzV prod = bzMul(Q, b0, ar);
    BzV cur = bzCat(R1, x0, m, ar);
    while (bzCmp(cur, prod) < 0) {
        bzDec(Q, ar);
        cur = bzAdd(cur, B, ar);
    }
    R = bzSub(cur, prod, ar);
    while (bzCmp(R, B) >= 0) {
        Q = bzInc(Q, ar);
        R = bzSub(R, B, ar);
    }
}
inline void bzDiv2n1n(BzV A, BzV B, size_t n, BzV &Q, BzV &R, BzA &ar) {
    if (bzCmp(A, B) < 0) { Q = {nullptr, 0}; R = A; return; }
    if (n <= BZ_BASE) { bzKnuth(A, B, Q, R, ar); return; }
    if (n & 1) {
        u64 *ap = ar.alloc(A.n + 1); ap[0] = 0;
        std::memcpy(ap + 1, A.p, A.n * sizeof(u64));
        u64 *bp = ar.alloc(B.n + 1); bp[0] = 0;
        std::memcpy(bp + 1, B.p, B.n * sizeof(u64));
        BzV Q2, R2;
        bzDiv2n1n({ap, A.n + 1}, {bp, B.n + 1}, n + 1, Q2, R2, ar);
        Q = Q2;
        if (R2.n <= 1) R = {nullptr, 0};
        else {
            u64 *rp = ar.alloc(R2.n - 1);
            std::memcpy(rp, R2.p + 1, (R2.n - 1) * sizeof(u64));
            R = bzTrim(rp, R2.n - 1);
        }
        return;
    }
    size_t m = n / 2;
    BzV a0 = bzBlk(A, 0, m, ar);
    BzV H = bzBlk(A, m, 3 * m, ar);
    BzV Q1, R1, Q2, R2;
    bzDiv3n2n(H, B, m, Q1, R1, ar);
    BzV M = bzCat(R1, a0, m, ar);
    bzDiv3n2n(M, B, m, Q2, R2, ar);
    Q = bzCat(Q1, Q2, m, ar);
    R = R2;
}
// ---- Dedicated approximate-quotient division (GMP dcpi1_divappr_q approach): recursion computes only upper half of exact quotient ----
inline u64 bzSubPad(u64 *dst, const u64 *src, size_t n, size_t sn) {
    u64 br = 0;
    if (sn) { if (sn > n) sn = n; br = myriad_sub_n(dst, dst, src, sn); }
    size_t i = sn;
    while (br && i < n) { u64 v = dst[i]; dst[i] = v - 1; br = (v == 0) ? 1 : 0; i++; }
    return br;
}
inline u64 bzAddFull(u64 *dst, const u64 *src, size_t n) {
    return n ? myriad_add_n(dst, dst, src, n) : 0;
}
inline u64 bzDecLimbs(u64 *p, size_t n) {
    for (size_t i = 0; i < n; i++) { if (p[i]) { p[i]--; return 0; } p[i] = ~0ULL; }
    return 1;
}
inline void bzDivApprN(u64 *np, const u64 *dp, size_t n, u64 *qp, u64 &qhOut, BzA &ar) {
        // np[0..2n) may be modified in place; dp[0..n) limbs normalized; qp gets n limbs, qhOut is high quotient
    if (n <= BZ_BASE) {
        (void)ar;
        size_t nn = 2 * n;
        u64 qh = 0;
        int c = 0;
        for (size_t i = n; i-- > 0;) { u64 x = np[n + i], y = dp[i]; if (x != y) { c = (x > y) ? 1 : -1; break; } }
        if (c >= 0) { qh = 1; myriad_sub_n(np + n, np + n, dp, n); }
        size_t dlen = n - 2;
        const u64 *dptr = dp;
        u64 d1 = dp[n - 1], d0 = dp[n - 2];
        u64 dinv = gjdiv_calc_dinv(d1, d0);
        u64 *npp = np + nn - 2;
        u64 n1 = npp[1];
        long ci = (long)n - (long)(dlen + 2);
        u64 *qpp = qp + n;
        for (; ci >= 0; ci--) {
            npp--;
            if (n1 == d1 && npp[1] == d0) {
                u64 q = ~0ULL;
                myriad_submul_ret(npp - dlen, dptr, dlen + 2, q);
                n1 = npp[1];
                *--qpp = q;
            } else {
                u64 q, n0;
                gjdiv_udiv3by2(q, n1, n0, n1, npp[1], npp[0], d1, d0, dinv);
                u64 cy = myriad_submul_ret(npp - dlen, dptr, dlen, q);
                u64 cy1 = (n0 < cy); n0 -= cy;
                cy = (n1 < cy1); n1 -= cy1;
                npp[0] = n0;
                if (cy) {
                    u64 cc = myriad_add_n(npp - dlen, npp - dlen, dptr, dlen + 1);
                    n1 += d1 + cc;
                    q--;
                }
                *--qpp = q;
            }
        }
        u64 flag = ~0ULL;
        for (size_t it = dlen; it > 0; it--) {
            npp--;
            if (n1 >= (d1 & flag)) {
                u64 q = ~0ULL;
                u64 cy = myriad_submul_ret(npp - dlen, dptr, dlen + 2, q);
                if (n1 != cy) {
                    if (n1 < (cy & flag)) {
                        q--;
                        myriad_add_n(npp - dlen, npp - dlen, dptr, dlen + 2);
                    } else flag = 0;
                }
                n1 = npp[1];
                *--qpp = q;
            } else {
                u64 q, n0;
                gjdiv_udiv3by2(q, n1, n0, n1, npp[1], npp[0], d1, d0, dinv);
                u64 cy = myriad_submul_ret(npp - dlen, dptr, dlen, q);
                u64 cy1 = (n0 < cy); n0 -= cy;
                cy = (n1 < cy1); n1 -= cy1;
                npp[0] = n0;
                if (cy) {
                    u64 cc = myriad_add_n(npp - dlen, npp - dlen, dptr, dlen + 1);
                    n1 += d1 + cc;
                    q--;
                }
                *--qpp = q;
            }
            dlen--; dptr++;
        }
        npp--;
        if (n1 >= (d1 & flag)) {
            u64 q = ~0ULL;
            u64 cy = myriad_submul_ret(npp, dptr, 2, q);
            if (n1 != cy) {
                if (n1 < (cy & flag)) {
                    q--;
                    u64 a0 = npp[0], a1 = npp[1];
                    u64 s0 = a0 + dptr[0]; u64 c0 = (s0 < a0);
                    u64 s1 = a1 + dptr[1] + c0;
                    npp[0] = s0; npp[1] = s1;
                } else flag = 0;
            }
            n1 = npp[1];
        } else {
            u64 q, n0;
            gjdiv_udiv3by2(q, n1, n0, n1, npp[1], npp[0], d1, d0, dinv);
            npp[1] = n1; npp[0] = n0;
            *--qpp = q;
        }
        qhOut = qh;
        return;
    }
    size_t lo = n >> 1, hi = n - lo;
    BzV Qh, Rh;
    bzDiv2n1n({np + 2 * lo, 2 * hi}, {(u64*)(dp + lo), hi}, hi, Qh, Rh, ar);
    for (size_t i = 0; i < 2 * hi; i++) np[2 * lo + i] = (i < Rh.n) ? Rh.p[i] : 0;
    for (size_t i = 0; i < hi; i++) qp[lo + i] = (i < Qh.n) ? Qh.p[i] : 0;
    u64 qh = (Qh.n > hi) ? Qh.p[hi] : 0;
    BzV qcore;
    { size_t qn = Qh.n < hi ? Qh.n : hi; while (qn && Qh.p[qn - 1] == 0) qn--; qcore = {Qh.p, qn}; }
    size_t blon = lo; while (blon && dp[blon - 1] == 0) blon--;
    BzV prod = bzMul(qcore, {(u64*)dp, blon}, ar);
    u64 cy = bzSubPad(np + lo, prod.p, n, prod.n);
    if (qh) cy += bzSubPad(np + n, dp, lo, lo);
    while (cy != 0) {
        qh -= bzDecLimbs(qp + lo, hi);
        cy -= bzAddFull(np + lo, dp, n);
    }
    u64 ql = 0;
    bzDivApprN(np + hi, dp + hi, lo, qp, ql, ar);
    if (ql != 0) { for (size_t i = 0; i < lo; i++) qp[i] = ~0ULL; }
    qhOut = qh;
}
inline GjVec &bzArenaVec();
// Call: inputs trimmed a,b; output q; returns one limb already adjusted, final result +1 adjust
inline bool divVecApproxRaw(const u64 *ap, size_t na, const u64 *bp, size_t nb, GjVec &q, u64 *guardOut = nullptr) {

    if (na < nb || nb < 3 || na > 2 * nb) return false;
    unsigned s = (unsigned)clz64(bp[nb - 1]);
    size_t n = nb;
    size_t naN = na;
    if (s && ((ap[na - 1] >> (64 - s)) != 0)) naN++;
    if (naN > 2 * n) return false;
    GjVec &buf = bzArenaVec();
    size_t need = 512 * n + 65536;
    if (buf.size() < need) buf.resize(need, 0);
    BzA ar; ar.base = buf.data(); ar.used = 0; ar.cap = buf.size();
    const u64 *bpn = bp;
    if (s) {
        u64 *bn = ar.alloc(n);
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) { u64 v = bpn[i]; bn[i] = (v << s) | carry; carry = v >> (64 - s); }
        bpn = bn;
    }
        // Take limb i of A, concatenate with low part, ignore top bit
    auto getA = [&](size_t i) -> u64 {
        if (i >= naN || i >= na + 1) return 0;
        if (i > na) return 0;
        if (s == 0) return (i < na) ? ap[i] : 0;
        u64 lo = (i < na) ? (ap[i] << s) : 0;
        u64 hi = (i && i - 1 < na) ? (ap[i - 1] >> (64 - s)) : 0;
        return lo | hi;
    };
        // A_shift = A * B0 (left shift one limb); high part Ah = limbs [n..2n] (n+1 limbs), compute qtop(1 limb)+Rh with B
    u64 *Ah = ar.alloc(n + 1);
    for (size_t i = 0; i <= n; i++) Ah[i] = getA(n - 1 + i);
    BzV Qtop, Rh;
    size_t ahN = n + 1; while (ahN && Ah[ahN - 1] == 0) ahN--;
    if (ahN < n) return false;
    bzSbpi1Leaf({Ah, ahN}, {(u64*)bpn, n}, Qtop, Rh, ar);
    if (Qtop.n > 1) return false;
    u64 qtop = Qtop.n ? Qtop.p[0] : 0;
        // R = Rh * B^n + (A<<limb low n limbs)
    u64 *R = ar.alloc(2 * n);
    R[0] = 0;
    for (size_t i = 1; i < n; i++) R[i] = getA(i - 1);
    for (size_t i = 0; i < n; i++) R[n + i] = (i < Rh.n) ? Rh.p[i] : 0;
    u64 *Qlow = ar.alloc(n);
    u64 qh = 0;
    bzDivApprN(R, bpn, n, Qlow, qh, ar);
    if (qh != 0) return false;
    u64 guard = Qlow[0];
    // Keep the approximate-quotient guard limb away from both limb boundaries so a
    // +/-1 low-limb adjustment cannot carry/borrow into the returned high limbs.
    // Near the boundary the approximate quotient may be one too large (e.g. A=q*B-1
    // with small guard), so callers must fall back to exact divmod.
    static const u64 APPROX_GUARD_MARGIN = 4096ULL;
    if (guard < APPROX_GUARD_MARGIN || guard > ~0ULL - APPROX_GUARD_MARGIN) return false;
    if (guardOut) *guardOut = guard;
    q.resize(n);
    for (size_t i = 0; i + 1 < n; i++) q[i] = Qlow[i + 1];
    q[n - 1] = qtop;
    while (!q.empty() && q.back() == 0) q.pop_back();
    return true;
}
inline bool divVecApprox(const GjVec &a, const GjVec &b, GjVec &q) {
    if (b.size() <= 48 || b.empty() || a.empty()) return false;
    return divVecApproxRaw(a.data(), a.size(), b.data(), b.size(), q);
}
inline GjVec &bzArenaVec() {
    static GjTlsSlot<GjVec> slot;
    return slot.get();
}
inline void bzDivmodStream(const GjVec &aN, const GjVec &bN, unsigned s,
                           GjVec *qpOut, GjVec &rOut, bool wantQ) {
    size_t n = bN.size(), na = aN.size();
    size_t need = 256 * n + 4096;
    GjVec &buf = bzArenaVec();
    if (buf.size() < need) buf.resize(need, 0);
    BzA ar; ar.base = buf.data(); ar.used = 0; ar.cap = buf.size();
    GjVec Qp;
    if (wantQ) Qp.assign(na + 1, 0);
    GjVec Rhold;
    size_t full = na / n;
    size_t rem = na - full * n;
    size_t ci = full;
    if (rem) {
                // Top part shorter than B; use directly as initial adjustment
        Rhold.assign(aN.begin() + full * n, aN.end());
        while (!Rhold.empty() && Rhold.back() == 0) Rhold.pop_back();
    } else if (full) {
        size_t off = (full - 1) * n;
        BzV chunk{(u64*)aN.data() + off, n};
        while (chunk.n && chunk.p[chunk.n - 1] == 0) chunk.n--;
        int cmpTop = bzCmp(chunk, {(u64*)bN.data(), n});
        if (cmpTop < 0) {
            Rhold.assign(chunk.p, chunk.p + chunk.n);
            ci = full - 1;
        } else {
            Rhold.assign(aN.begin() + off, aN.begin() + off + n);
            if (cmpTop > 0) myriad_sub_n(Rhold.data(), Rhold.data(), bN.data(), n);
            else Rhold.clear();
            while (!Rhold.empty() && Rhold.back() == 0) Rhold.pop_back();
            if (wantQ) Qp[off] = 1;
            ci = full - 1;
        }
    }
    for (; ci-- > 0;) {
        size_t off = ci * n;
        ar.used = 0;
        BzV R{Rhold.empty() ? nullptr : Rhold.data(), Rhold.size()};
        BzV chunk = bzBlk({(u64*)aN.data(), aN.size()}, off, n, ar);
        BzV X = bzCat(R, chunk, n, ar);
        BzV Qi, Ri;
        bzDiv2n1n(X, {(u64*)bN.data(), n}, n, Qi, Ri, ar);
        if (wantQ && Qi.n) std::memcpy(Qp.data() + off, Qi.p, Qi.n * sizeof(u64));
        Rhold.assign(Ri.p, Ri.p + Ri.n);
    }
    if (wantQ) {
        while (!Qp.empty() && Qp.back() == 0) Qp.pop_back();
        qpOut->swap(Qp);
    }
    size_t Rn = Rhold.size();
    if (s == 0) rOut.swap(Rhold);
    else {
        rOut.assign(Rn, 0);
        for (size_t i = 0; i < Rn; i++) {
            u64 lo = Rhold[i] >> s;
            u64 hi = (i + 1 < Rn) ? (Rhold[i + 1] << (64 - s)) : 0;
            rOut[i] = lo | hi;
        }
        while (!rOut.empty() && rOut.back() == 0) rOut.pop_back();
    }
}
// Call: a, b trimmed positives; output q, r (trimmed)
inline void divmodVecG(const GjVec &a, const GjVec &b,
                       GjVec &q, GjVec &r) {
    if (b.empty()) throw std::runtime_error("MYRIAD: division by zero");
    if (vCmpG(a, b) < 0) { q.clear(); r = a; trimG(r); return; }
    unsigned s = (unsigned)clz64(b.back());
    GjVec bNtmp;
    const GjVec &bN = s ? (bNtmp = shlVG(b, s)) : b;
    size_t n = bN.size();
    if (n <= BZ_BASE) {
        GjVec aNtmp;
        const GjVec &aN = s ? (aNtmp = shlVG(a, s)) : a;
        GjVec R;
        {
            GjVec &buf = bzArenaVec();
            size_t need = 64 * n + 4096;
            if (buf.size() < need) buf.resize(need, 0);
            BzA ar; ar.base = buf.data(); ar.used = 0; ar.cap = buf.size();
            BzV Qb, Rb;
            bzKnuth({(u64*)aN.data(), aN.size()}, {(u64*)bN.data(), bN.size()}, Qb, Rb, ar);
            if (Qb.n) q.assign(Qb.p, Qb.p + Qb.n); else q.clear();
            if (Rb.n) R.assign(Rb.p, Rb.p + Rb.n); else R.clear();
        }
        r = s ? shrVG(R, s) : R;
        return;
    }
    GjVec aNtmp;
    const GjVec &aN = s ? (aNtmp = shlVG(a, s)) : a;
    bzDivmodStream(aN, bN, s, &q, r, true);
}
inline void modVecExactG(const GjVec &a, const GjVec &b, GjVec &r) {
    if (b.empty()) throw std::runtime_error("MYRIAD: division by zero");
    if (vCmpG(a, b) < 0) { r = a; trimG(r); return; }
    unsigned s = (unsigned)clz64(b.back());
    GjVec bNtmp;
    const GjVec &bN = s ? (bNtmp = shlVG(b, s)) : b;
    size_t n = bN.size();
    if (n <= BZ_BASE) {
        GjVec aNtmp;
        const GjVec &aN = s ? (aNtmp = shlVG(a, s)) : a;
        GjVec R;
        {
            GjVec &buf = bzArenaVec();
            size_t need = 64 * n + 4096;
            if (buf.size() < need) buf.resize(need, 0);
            BzA ar; ar.base = buf.data(); ar.used = 0; ar.cap = buf.size();
            BzV Qb, Rb;
            bzKnuth({(u64*)aN.data(), aN.size()}, {(u64*)bN.data(), bN.size()}, Qb, Rb, ar);
            if (Rb.n) R.assign(Rb.p, Rb.p + Rb.n); else R.clear();
        }
        r = s ? shrVG(R, s) : R;
        return;
    }
    GjVec aNtmp;
    const GjVec &aN = s ? (aNtmp = shlVG(a, s)) : a;
    GjVec dummy;
    bzDivmodStream(aN, bN, s, nullptr, r, false);
}
// Small (nb <= BZ_BASE) uses pointer exact division; otherwise allocate thread arena.
// Uses GjVec Av/Bv to avoid per-call allocation; returned Q/R point into arena, valid until next arena reuse!
inline void divmodRawBzG(const u64 *A, size_t na, const u64 *B, size_t nb, BzV &Q, BzV &R) {
    while (na && A[na - 1] == 0) na--;
    while (nb && B[nb - 1] == 0) nb--;
    if (!nb) throw std::runtime_error("MYRIAD: division by zero");
    bool lt = (na < nb);
    if (na == nb) {
        int c = 0;
        for (size_t i = na; i-- > 0;) if (A[i] != B[i]) { c = (A[i] < B[i]) ? -1 : 1; break; }
        lt = c < 0;
    }
    GjVec &buf = bzArenaVec();
    if (lt) {
        Q = {nullptr, 0};
        size_t need = na + 16;
        if (buf.size() < need) buf.resize(need, 0);
        u64 *rp = buf.data();
        if (na) std::memcpy(rp, A, na * sizeof(u64));
        R = {rp, na};
        return;
    }
    unsigned s = (unsigned)clz64(B[nb - 1]);
    size_t need = 64 * nb + 3 * na + 4096;
    if (buf.size() < need) buf.resize(need, 0);
    BzA ar; ar.base = buf.data(); ar.used = 0; ar.cap = buf.size();
    u64 *bn;
    if (s) {
        bn = ar.alloc(nb);
        u64 carry = 0;
        for (size_t i = 0; i < nb; i++) { u64 v = B[i]; bn[i] = (v << s) | carry; carry = v >> (64 - s); }
    } else bn = (u64*)B;
    u64 *an;
    if (s) {
        an = ar.alloc(na + 1);
        u64 carry = 0;
        for (size_t i = 0; i < na; i++) { u64 v = A[i]; an[i] = (v << s) | carry; carry = v >> (64 - s); }
        if (carry) { an[na] = carry; na++; }
        else an[na] = 0;
    } else an = (u64*)A;
    BzV Qb, Rb;
    bzKnuth({an, na}, {bn, nb}, Qb, Rb, ar);
    Q = Qb;
    if (s && Rb.n) {
        u64 *rp = ar.alloc(Rb.n);
        for (size_t i = 0; i < Rb.n; i++) {
            u64 lo = Rb.p[i] >> s;
            u64 hi = (i + 1 < Rb.n) ? (Rb.p[i + 1] << (64 - s)) : 0;
            rp[i] = lo | hi;
        }
        size_t rn = Rb.n;
        while (rn && rp[rn - 1] == 0) rn--;
        R = {rp, rn};
    } else R = Rb;
}
} // namespace gjdiv

inline void divmodAbs(const BigInt &a, const BigInt &b, BigInt &q, BigInt &r) {
    if (b.d.empty()) throw std::runtime_error("MYRIAD: division by zero");
    if (b.d.size() >= 3 && b.d.size() <= gjdiv::BZ_BASE && a.d.size() >= b.d.size()) {
        gjdiv::BzV Qb, Rb;
        gjdiv::divmodRawBzG(a.d.data(), a.d.size(), b.d.data(), b.d.size(), Qb, Rb);
        if (Qb.n) q.d.assign(Qb.p, Qb.p + Qb.n); else q.d.clear();
        if (Rb.n) r.d.assign(Rb.p, Rb.p + Rb.n); else r.d.clear();
        q.neg = false; r.neg = false;
        q.norm(); r.norm();
        return;
    }
    if (b.d.size() >= ::myriad::tuning::divDcMin() && a.d.size() >= b.d.size()) {
        gjdiv::divmodVecG(a.d, b.d, q.d, r.d);
        q.neg = false; r.neg = false;
        q.norm(); r.norm();
        return;
    }
    divmodAbsKnuth(a, b, q, r);
}
inline void divmod(const BigInt &a, const BigInt &b, BigInt &q, BigInt &r) {
    bool na = a.isNeg(), nb = b.isNeg();
    if (!na && !nb) { divmodAbs(a, b, q, r); q.neg = false; r.neg = false; return; }
    BigInt aa = absVal(a), bb = absVal(b);
    divmodAbs(aa, bb, q, r);
    q.neg = (na != nb) && !q.isZero();
    r.neg = na && !r.isZero();
}
inline BigInt div(const BigInt &a, const BigInt &b) {
    if (!a.neg && !b.neg && !b.d.empty() && b.d.size() > 48 &&
        a.d.size() >= b.d.size() && a.d.size() <= 2 * b.d.size()) {
        BigInt q;
        if (gjdiv::divVecApprox(a.d, b.d, q.d)) { q.neg = false; q.norm(); return q; }
    }
    BigInt q, r; divmod(a, b, q, r); return q;
}
inline BigInt mod(const BigInt &a, const BigInt &b) {
    if (!a.neg && !b.neg && !b.d.empty() && b.d.size() > 48 && a.d.size() >= b.d.size()) {
        BigInt r;
        gjdiv::modVecExactG(a.d, b.d, r.d);
        r.neg = false; r.norm(); return r;
    }
    BigInt q, r; divmod(a, b, q, r); return r;
}
inline BigInt modPos(const BigInt &a, const BigInt &m) {
        if (!a.neg && cmpAbs(a, m) < 0) return a;   // inside [0, m), no need for another modulo
    BigInt r = mod(a, m);
    if (r.isNeg()) r = add(r, m);
    return r;
}
