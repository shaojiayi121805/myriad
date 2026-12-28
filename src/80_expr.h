// ============================================================
// src/80_expr.h - expression evaluation Eval / EvalStr / EvalFrac
// ============================================================
// ============================================================
//  Expression evaluation  Eval / EvalStr / EvalFrac
// ------------------------------------------------------------
//  Eval("2^100 * 3! - gcd(12,18)")   -> BigInt  (supports all operators; throws on failure)
//  EvalStr("(2^100 + 1) / 3")        -> string  (decimal, 50 digits default; returns "ERR: ..." on failure)
//  EvalFrac("1/3 + 1/6")             -> "1/2"   (fraction reduced; throws on failure)
//
//  Grammar (low to high):
//    expr    := add
//    add     := mul (('+'|'-') mul)*
//    mul     := unary (('*'|'/'|'%') unary)*
//    unary   := ('+'|'-') unary | power
//    power   := postfix (('^'|'**') unary)?     right-associative: 2^3^2 = 2^9
//    postfix := primary ('!' | '!!')*
//    primary := number | function(...) | '(' expr ')'
//  Numbers: decimal may contain underscores; 0x hex / 0b binary / 0o octal; '_' allowed inside
//  Functions: gcd lcm pow fac comb isqrt sqrt abs min max mod div powmod isprime digits
//  Operators: div integer division, % remainder (same precedence as division); case-insensitive, ASCII only
// ============================================================
namespace expr {

struct Rat {
    BigInt n;
    BigInt d;
};

inline Rat ratInt(BigInt v) {
    Rat r; r.n = std::move(v); r.d = BigInt(1ULL); return r;
}

inline Rat ratMake(BigInt n, BigInt d) {
    if (d.isZero()) throw std::runtime_error("MYRIAD Eval: division by zero");
    if (d.neg) { n = negate(n); d = negate(d); }
    if (n.isZero()) return ratInt(BigInt());
    if (d.isOne()) return ratInt(n);
    BigInt g = gcd(n, d);
    if (g.neg) g = negate(g);
    if (!g.isOne()) {
        BigInt q, rr;
        bool nn = n.neg;
        divmodAbs(absVal(n), g, q, rr); q.neg = nn && !q.isZero(); n = q;
        divmodAbs(d, g, q, rr); d = q;
    }
    Rat r; r.n = n; r.d = d; return r;
}

inline Rat ratAdd(const Rat &a, const Rat &b) {
    if (a.d.isOne() && b.d.isOne()) return ratInt(add(a.n, b.n));
    if (a.d == b.d) return ratMake(add(a.n, b.n), a.d);
    return ratMake(add(mul(a.n, b.d), mul(b.n, a.d)), mul(a.d, b.d));
}
inline Rat ratSub(const Rat &a, const Rat &b) {
    if (a.d.isOne() && b.d.isOne()) return ratInt(sub(a.n, b.n));
    if (a.d == b.d) return ratMake(sub(a.n, b.n), a.d);
    return ratMake(sub(mul(a.n, b.d), mul(b.n, a.d)), mul(a.d, b.d));
}
inline void ratAddAssign(Rat &a, const Rat &b) {
    if (a.d.isOne() && b.d.isOne()) {
        if (!a.n.isNeg() && !b.n.isNeg()) { a.n.addAbsInPlace(b.n); return; }
        if (a.n.isNeg() && b.n.isNeg()) { a.n.addAbsInPlace(b.n); a.n.neg = !a.n.isZero(); return; }
    }
    a = ratAdd(a, b);
}
inline void ratSubAssign(Rat &a, const Rat &b) {
    if (a.d.isOne() && b.d.isOne() && !a.n.isNeg() && !b.n.isNeg()) {
        if (cmpAbs(a.n, b.n) >= 0) {
            if (b.n.d.size() == 1 && !b.n.d.empty()) a.n.subSmallAbsInPlace(b.n.d[0]);
            else a.n.subAbsInPlace(b.n);
        } else {
            BigInt t = subAbs(b.n, a.n);
            t.neg = true;
            a.n = std::move(t);
        }
        return;
    }
    a = ratSub(a, b);
}
inline Rat ratMul(const Rat &a, const Rat &b) {
    if (a.d.isOne() && b.d.isOne()) return ratInt(mul(a.n, b.n));
    return ratMake(mul(a.n, b.n), mul(a.d, b.d));
}
inline Rat ratDivv(const Rat &a, const Rat &b) {
    if (b.n.isZero()) throw std::runtime_error("MYRIAD Eval: division by zero");
    if (a.d.isOne() && b.d.isOne()) return ratMake(a.n, b.n);
    return ratMake(mul(a.n, b.d), mul(a.d, b.n));
}
inline Rat ratNeg(const Rat &a) { Rat r; r.n = negate(a.n); r.d = a.d; return r; }
inline Rat ratAbs(const Rat &a) { Rat r; r.n = absVal(a.n); r.d = a.d; return r; }
inline bool ratIsInt(const Rat &a) { return a.d.isOne(); }
inline int ratCmp(const Rat &a, const Rat &b) { return cmp(mul(a.n, b.d), mul(b.n, a.d)); }

inline Rat ratMod(const Rat &a, const Rat &b) {
        if (!ratIsInt(a) || !ratIsInt(b)) throw std::runtime_error("MYRIAD Eval: % requires integer remainder");
    if (b.n.isZero()) throw std::runtime_error("MYRIAD Eval: division by zero");
    BigInt q, rr; divmod(a.n, b.n, q, rr);
    return ratInt(rr);
}

inline BigInt powU(const BigInt &b, u64 e);

inline void appendPadDigits(std::string &out, u64 v, int width) {
    char buf[24];
    for (int k = width - 1; k >= 0; k--) { buf[k] = (char)('0' + (v % 10ULL)); v /= 10ULL; }
    out.append(buf, buf + width);
}
inline std::string ratFormat(const Rat &v, int maxDec) {
    if (v.d.isOne()) return v.n.toDec();
    if (maxDec < 0) maxDec = 0;
    bool ng = v.n.isNeg();
    // Single-limb denominator: long division in base 10^18, avoids constructing
    // 10^maxDec and converting a huge integer back to decimal.
    if (v.d.d.size() == 1) {
        u64 den = v.d.d[0];
        const BigInt &an = v.n;
        u64 intPart = 0;
        u64 rem64 = 0;
        std::string intDigits;
        if (an.d.size() <= 1) {
            u64 num = an.d.empty() ? 0ULL : an.d[0];
            intPart = num / den;
            rem64 = num % den;
            intDigits = std::to_string(intPart);
        } else {
            BigInt q;
            u64 r64 = 0;
            divmodSmall(an, den, q, r64);
            intDigits = q.toDec();
            rem64 = r64;
        }
        if (maxDec == 0) {
            if ((u128)rem64 * 2 >= den) {
                int k = (int)intDigits.size() - 1;
                while (k >= 0 && intDigits[k] == '9') { intDigits[k] = '0'; k--; }
                if (k >= 0) intDigits[k]++; else intDigits.insert(intDigits.begin(), '1');
            }
            std::string out; if (ng) out.push_back('-'); out += intDigits; return out;
        }
        std::string frac;
        frac.reserve((size_t)maxDec);
        int full = maxDec / 18;
        int tail = maxDec % 18;
        static const u64 POW10T[19] = {1ULL,10ULL,100ULL,1000ULL,10000ULL,100000ULL,1000000ULL,10000000ULL,100000000ULL,1000000000ULL,10000000000ULL,100000000000ULL,1000000000000ULL,10000000000000ULL,100000000000000ULL,1000000000000000ULL,10000000000000000ULL,100000000000000000ULL,1000000000000000000ULL};
        if (rem64) {
            for (int k = 0; k < full; k++) {
                u128 cur = (u128)rem64 * 1000000000000000000ULL;
                u64 chunk = (u64)(cur / den);
                rem64 = (u64)(cur % den);
                appendPadDigits(frac, chunk, 18);
                if (!rem64) break;
            }
        }
        if ((int)frac.size() < maxDec) {
            if (rem64 && tail) {
                u128 cur = (u128)rem64 * POW10T[tail];
                u64 chunk = (u64)(cur / den);
                rem64 = (u64)(cur % den);
                appendPadDigits(frac, chunk, tail);
            }
        }
        if ((int)frac.size() < maxDec) frac.append((size_t)maxDec - frac.size(), '0');
        if ((u128)rem64 * 2 >= den) {
            int k = (int)frac.size() - 1;
            while (k >= 0 && frac[k] == '9') { frac[k] = '0'; k--; }
            if (k >= 0) frac[k]++;
            else {
                int k2 = (int)intDigits.size() - 1;
                while (k2 >= 0 && intDigits[k2] == '9') { intDigits[k2] = '0'; k2--; }
                if (k2 >= 0) intDigits[k2]++; else intDigits.insert(intDigits.begin(), '1');
            }
        }
        while (!frac.empty() && frac.back() == '0') frac.pop_back();
        std::string out;
        if (ng) out.push_back('-');
        out += intDigits;
        if (!frac.empty()) { out.push_back('.'); out += frac; }
        return out;
    }
    BigInt num = absVal(v.n), den = v.d;
    BigInt scaled = powU(BigInt(10ULL), (u64)maxDec);
    BigInt t = mul(num, scaled);
    BigInt q, rem;
    divmodAbs(t, den, q, rem);
    rem.mulSmallInPlace(2);
    if (cmp(rem, den) >= 0) q = addSmall(q, 1ULL);
    std::string digits = q.toDec();
    if ((int)digits.size() <= maxDec)
        digits = std::string((size_t)(maxDec - (int)digits.size() + 1), '0') + digits;
    std::string ip = digits.substr(0, digits.size() - (size_t)maxDec);
    std::string fp = digits.substr(digits.size() - (size_t)maxDec);
    while (!fp.empty() && fp.back() == '0') fp.pop_back();
    std::string out;
    if (ng) out.push_back('-');
    out += ip;
    if (!fp.empty()) { out.push_back('.'); out += fp; }
    return out;
}
inline std::string ratFrac(const Rat &v) {
    if (v.d.isOne()) return v.n.toDec();
    return v.n.toDec() + "/" + v.d.toDec();
}

inline BigInt powU(const BigInt &b, u64 e) {
    if (e == 0) return BigInt(1ULL);
    if (b.isZero()) return BigInt();
    if (b.d.size() == 1 && b.d[0] == 1) {
        BigInt r(1ULL);
        if (b.neg && (e & 1ULL)) r.neg = true;
        return r;
    }
    if (!b.isZero() && b.bitLength() > 1) {
        double est = (double)b.bitLength() * (double)e;
                if (est > 6.0e7) throw std::runtime_error("MYRIAD Eval: result too large");
    }
        // Powers of two (including -2^k) can directly build one high limb; 2^1000000 avoids repeated squaring
    if (b.d.size() == 1 && (b.d[0] & (b.d[0] - 1ULL)) == 0) {
        u64 bit = (u64)ctz64(b.d[0]);
        u64 total = bit * e;
        BigInt r;
        size_t ws = (size_t)(total >> 6);
        unsigned bs = (unsigned)(total & 63ULL);
        r.d.resize(ws + 1);
        std::memset(r.d.data(), 0, (ws + 1) * sizeof(u64));
        r.d[ws] = 1ULL << bs;
        if (b.neg && (e & 1ULL)) r.neg = true;
        return r;
    }
        // Factor out powers of 2 from base: b = 2^tz * odd; only compute odd^e, then shift left by tz*e bits.
        // E.g. 10^50000 becomes 5^50000 << 50000, reducing squaring size to ~0.57x in bit length.
    BigInt base = absVal(b);
    size_t tz = 0;
    for (size_t i = 0; i < base.d.size(); i++) {
        u64 w = base.d[i];
        if (w == 0) { tz += 64; continue; }
        tz += (size_t)ctz64(w);
        break;
    }
    if (tz) {
        base.shrBitsInPlace(tz);
        if (base.d.size() == 1 && base.d[0] == 1) {
            u64 total = (u64)tz * e;
            BigInt r;
            size_t ws = (size_t)(total >> 6);
            unsigned bs = (unsigned)(total & 63ULL);
            r.d.resize(ws + 1);
            std::memset(r.d.data(), 0, (ws + 1) * sizeof(u64));
            r.d[ws] = 1ULL << bs;
            if (b.neg && (e & 1ULL)) r.neg = true;
            return r;
        }
    }
    bool smallBase = (base.d.size() == 1);
    u64 smallMul = smallBase ? base.d[0] : 0;
    int top = 63 - (int)clz64(e);
    int nbits = top + 1;
    BigInt r;
        // Sliding window is used only when it reduces total full multiplications: first count binary-power
        // multiplications, then compare each window width's precompute + window multiplications; otherwise binary, avoiding slowdown on sparse exponents.
    int winW = 0;
    if (!smallBase && nbits > 16) {
        int binMul = __builtin_popcountll(e) - 1;
        int bestCost = binMul;
        for (int w = 3; w <= 6; w++) {
            int nw = 0;
            int i = top;
            while (i >= 0) {
                if (((e >> i) & 1ULL) == 0) { i--; continue; }
                int l = i - w + 1;
                if (l < 0) l = 0;
                while (((e >> l) & 1ULL) == 0) l++;
                nw++;
                i = l - 1;
            }
            int cost = ((1 << (w - 1)) - 1) + (nw > 0 ? nw - 1 : 0);
            if (cost < bestCost) { bestCost = cost; winW = w; }
        }
    }
    if (smallBase || winW == 0) {
                // Single-limb base uses mulSmallInPlace (O(n)); short or sparse exponents use binary power directly
        r = base;
        for (int k = top - 1; k >= 0; k--) {
            r = mul(r, r);
            if ((e >> k) & 1ULL) {
                if (smallBase) r.mulSmallInPlace(smallMul);
                else r = mul(r, base);
            }
        }
    } else {
                // Left-to-right sliding window: precompute base^1, base^3, ...; replace about half the bit multiplications with fewer operations.
        int w = winW;
        size_t no = (size_t)1 << (w - 1);
        std::vector<BigInt> odd(no);
        odd[0] = base;
        if (no > 1) {
            BigInt b2 = mul(base, base);
            for (size_t i = 1; i < no; i++) odd[i] = mul(odd[i - 1], b2);
        }
        bool started = false;
        int i = top;
        while (i >= 0) {
            if (((e >> i) & 1ULL) == 0) {
                if (started) r = mul(r, r);
                i--;
                continue;
            }
            int l = i - w + 1;
            if (l < 0) l = 0;
            while (((e >> l) & 1ULL) == 0) l++;
            int len = i - l + 1;
            unsigned v = 0;
            for (int j = i; j >= l; j--) v = (v << 1) | (unsigned)((e >> j) & 1ULL);
            const BigInt &pw = odd[(v - 1u) >> 1];
            if (!started) { r = pw; started = true; }
            else {
                for (int j = 0; j < len; j++) r = mul(r, r);
                r = mul(r, pw);
            }
            i = l - 1;
        }
    }
    if (tz) r.shlBitsInPlace((size_t)tz * (size_t)e);
    if (b.neg && (e & 1ULL)) r.neg = true;
    return r;
}

inline void sqrtDivRaw(const u64 *A, size_t na, const u64 *B, size_t nb,
                       GjVec &Q, GjVec &R) {
    GjVec Av(na), Bv(nb);
    if (na) std::memcpy(Av.data(), A, na * sizeof(u64));
    if (nb) std::memcpy(Bv.data(), B, nb * sizeof(u64));
    while (!Av.empty() && Av.back() == 0) Av.pop_back();
    while (!Bv.empty() && Bv.back() == 0) Bv.pop_back();
    gjdiv::divmodVecG(Av, Bv, Q, R);
}
// GMP dc_sqrtrem idea: np points to 2n limbs, top limb >= B/4;
// compute floor(sqrt) into sp[0..n), remainder n limbs into np[0..n), return high limb of remainder.
inline u64 dcSqrtrem(u64 *sp, u64 *np, size_t n) {
    if (n == 1) {
        u128 V = ((u128)np[1] << 64) | (u128)np[0];
        long double vd = (long double)np[1] * 18446744073709551616.0L + (long double)np[0];
        long double rd = sqrtl(vd);
        u64 x = (rd >= 18446744073709551615.0L) ? ~0ULL : (u64)rd;
        while ((u128)x * x > V) x--;
        while (x != ~0ULL && (u128)(x + 1) * (x + 1) <= V) x++;
        sp[0] = x;
        u128 rem = V - (u128)x * x;
        np[0] = (u64)rem;
        return (u64)(rem >> 64);
    }
    size_t l = n / 2, h = n - l;
    u64 q = dcSqrtrem(sp + l, np + 2 * l, h);
    if (q) myriad_sub_n(np + 2 * l, np + 2 * l, sp + l, h);
    GjVec Qv, Rv;
    gjdiv::BzV Qb{nullptr, 0}, Rb{nullptr, 0};
    bool rawQ = (h <= ::myriad::tuning::bzBase());
    if (rawQ) gjdiv::divmodRawBzG(np + l, n, sp + l, h, Qb, Rb);
    else sqrtDivRaw(np + l, n, sp + l, h, Qv, Rv);
    const u64 *qp = rawQ ? Qb.p : Qv.data();
    size_t qn = rawQ ? Qb.n : Qv.size();
    const u64 *rp = rawQ ? Rb.p : Rv.data();
    size_t rn = rawQ ? Rb.n : Rv.size();
    for (size_t i = 0; i < h; i++) np[l + i] = (i < rn) ? rp[i] : 0;
    u64 ql = (qn > l) ? qp[l] : 0;
    u64 qtop = q + ql;
    int c = qn ? (int)(qp[0] & 1ULL) : 0;
    for (size_t i = 0; i < l; i++) {
        u64 cur = (i < qn) ? qp[i] : 0;
        u64 nxt = (i + 1 < l && i + 1 < qn) ? qp[i + 1] : 0;
        sp[i] = (cur >> 1) | (nxt << 63);
    }
    sp[l - 1] |= (qtop & 1ULL) << 63;
    q = qtop >> 1;
    if (c) c = (int)myriad_add_n(np + l, np + l, sp + l, h);
    gjmul::sqrKara(sp, l, np + n);
    u64 br = myriad_sub_n(np, np, np + n, 2 * l);
    u64 b = q + br;
    if (l == h) {
        c -= (int)b;
    } else {
        u64 v = np[2 * l];
        u64 nb = (v < b) ? 1 : 0;
        np[2 * l] = v - b;
        c -= (int)nb;
    }
    if (c < 0) {
        u64 carry = 0;
        if (q) {
            u64 add = q;
            for (size_t i = l; i < l + h && add; i++) {
                u64 old = sp[i];
                u64 v = old + add;
                add = (v < old) ? 1 : 0;
                sp[i] = v;
            }
            carry = add;
        }
        q = carry;
        u64 cy = 0;
        for (size_t i = 0; i < n; i++) {
            u128 s = (u128)np[i] + ((u128)sp[i] << 1) + cy;
            np[i] = (u64)s;
            cy = (u64)(s >> 64);
        }
        c += (int)cy + (int)(2 * q);
        u64 borrow = 1;
        for (size_t i = 0; i < n && borrow; i++) {
            u64 old = np[i];
            np[i] = old - borrow;
            borrow = (old < borrow) ? 1 : 0;
        }
        c -= (int)borrow;
        u64 b2 = 1;
        for (size_t i = 0; i < n && b2; i++) {
            u64 old = sp[i];
            sp[i] = old - b2;
            b2 = (old < b2) ? 1 : 0;
        }
    }
    return (u64)c;
}
// Binary version (saves final l^2 squaring during recursive square root)
// When input has fewer than n bits, l = n/2 < h; recurse directly for exact floor(sqrt).
inline void dcSqrtTopFast(u64 *sp, u64 *np, size_t n) {
    size_t l = n / 2, h = n - l;
    u64 q = dcSqrtrem(sp + l, np + 2 * l, h);
    if (q) myriad_sub_n(np + 2 * l, np + 2 * l, sp + l, h);
    GjVec Qv;
    gjdiv::BzV Qb{nullptr, 0}, Rb{nullptr, 0};
    const u64 *qp = nullptr;
    size_t qn = 0;
    size_t naA = n, nbB = h;
    while (naA && np[l + naA - 1] == 0) naA--;
    while (nbB && sp[l + nbB - 1] == 0) nbB--;
    bool approxOk = false;
    bool haveRem = false;
    u64 guard = 0;
    if (nbB > 48) approxOk = (nbB >= 3) && gjdiv::divVecApproxRaw(np + l, naA, sp + l, nbB, Qv, &guard);
    if (approxOk) {
        qp = Qv.data(); qn = Qv.size();
    } else if (nbB <= ::myriad::tuning::bzBase()) {
        gjdiv::divmodRawBzG(np + l, n, sp + l, h, Qb, Rb);
        qp = Qb.p; qn = Qb.n;
        for (size_t i = 0; i < h; i++) np[l + i] = (i < Rb.n) ? Rb.p[i] : 0;
        haveRem = true;
    } else {
        GjVec Q2, R2;
        sqrtDivRaw(np + l, n, sp + l, h, Q2, R2);
        Qv.swap(Q2);
        qp = Qv.data(); qn = Qv.size();
        for (size_t i = 0; i < h; i++) np[l + i] = (i < R2.size()) ? R2[i] : 0;
        haveRem = true;
    }
    u64 ql = (qn > l) ? qp[l] : 0;
    u64 qtop = q + ql;
    int c = qn ? (int)(qp[0] & 1ULL) : 0;
    for (size_t i = 0; i < l; i++) {
        u64 cur = (i < qn) ? qp[i] : 0;
        u64 nxt = (i + 1 < l && i + 1 < qn) ? qp[i + 1] : 0;
        sp[i] = (cur >> 1) | (nxt << 63);
    }
    sp[l - 1] |= (qtop & 1ULL) << 63;
    u64 qcarry = qtop >> 1;
        // Fast sign screening: approximate-quotient path avoids extra big multiply for remainder, using guard remainder interval
        // to judge whether candidate S already satisfies S^2 <= N; if uncertain or too large, fall back to exact remainder + square correction.
    if (approxOk && !haveRem && l >= 4 && qcarry == 0 &&
        guard >= 32 && guard <= ~0ULL - 64) {
        const u64 MARGIN = 16;
        static thread_local GjVec P1, P2;
        P1.resize(h + 1);
        P2.resize(h + 1);
        auto mulScalarB = [&](u64 gv, GjVec &out) {
            u64 cy = 0;
            for (size_t i = 0; i < h; i++) {
                u128 t = (u128)sp[l + i] * gv + cy;
                out[i] = (u64)t;
                cy = (u64)(t >> 64);
            }
            out[h] = cy;
                        // In-place convert to (b*B + Rex interval endpoint): S = (P >> 1) + c*B
            cy = 0;
            for (size_t i = 0; i < h; i++) {
                u128 v = (u128)out[i + 1] + (c ? (u128)sp[l + i] : (u128)0) + cy;
                out[i] = (u64)v;
                cy = (u64)(v >> 64);
            }
            out[h] = cy;
        };
        mulScalarB(guard - MARGIN, P1);
        mulScalarB(guard + MARGIN + 1, P2);
        u64 tlo = sp[l - 2], thi = sp[l - 1];
        u64 lo1 = tlo + 1, hi1 = thi + (lo1 == 0 ? 1 : 0);
        if (!(thi == ~0ULL && lo1 == 0)) {
            u64 sqLo[4], sqUp[4];
            auto sq128 = [](u64 lo, u64 hi, u64 p[4]) {
                p[0] = p[1] = p[2] = p[3] = 0;
                auto addAt = [&](int idx, u64 v) {
                    while (v && idx < 4) {
                        u64 old = p[idx];
                        p[idx] = old + v;
                        v = (p[idx] < old) ? 1 : 0;
                        idx++;
                    }
                };
                u128 t0 = (u128)lo * lo;
                addAt(0, (u64)t0); addAt(1, (u64)(t0 >> 64));
                u128 t1 = (u128)lo * hi;
                addAt(1, (u64)t1); addAt(2, (u64)(t1 >> 64));
                addAt(1, (u64)t1); addAt(2, (u64)(t1 >> 64));
                u128 t2 = (u128)hi * hi;
                addAt(2, (u64)t2); addAt(3, (u64)(t2 >> 64));
            };
            sq128(tlo, thi, sqLo);
            sq128(lo1, hi1, sqUp);
            size_t off = 2 * l - 4;
                        // Compare from top limb down to l (below is only np low part, only adds positively, does not affect >/< decision)
            auto cmpTop = [&](const GjVec &P, const u64 *sq) -> int {
                for (size_t pos = n;; pos--) {
                    u64 x = P[pos - l];
                    u64 y = (pos >= off && pos < off + 4) ? sq[pos - off] : 0;
                    if (x != y) return x > y ? 1 : -1;
                    if (pos == l) break;
                }
                return 0;
            };
            int cm = cmpTop(P1, sqUp);
            if (cm >= 0) return;
        }
    }
    q = qcarry;
    if (!haveRem) {
        GjVec prod(n + 2, 0);
        if (qn) gjmul::mulKara(qp, qn, sp + l, h, prod.data());
        myriad_sub_n(np + l, np + l, prod.data(), n);
        for (size_t i = h; i < n; i++) np[l + i] = 0;
    }
    if (c) c = (int)myriad_add_n(np + l, np + l, sp + l, h);
    gjmul::sqrKara(sp, l, np + n);
    u64 br = myriad_sub_n(np, np, np + n, 2 * l);
    u64 b = q + br;
    if (l == h) {
        c -= (int)b;
    } else {
        u64 v = np[2 * l];
        u64 nb = (v < b) ? 1 : 0;
        np[2 * l] = v - b;
        c -= (int)nb;
    }
    if (c < 0) {
        u64 carry = 0;
        if (q) {
            u64 add = q;
            for (size_t i = l; i < l + h && add; i++) {
                u64 old = sp[i];
                u64 v = old + add;
                add = (v < old) ? 1 : 0;
                sp[i] = v;
            }
            carry = add;
        }
        q = carry;
        u64 cy = 0;
        for (size_t i = 0; i < n; i++) {
            u128 s = (u128)np[i] + ((u128)sp[i] << 1) + cy;
            np[i] = (u64)s;
            cy = (u64)(s >> 64);
        }
        c += (int)cy + (int)(2 * q);
        u64 borrow = 1;
        for (size_t i = 0; i < n && borrow; i++) {
            u64 old = np[i];
            np[i] = old - borrow;
            borrow = (old < borrow) ? 1 : 0;
        }
        c -= (int)borrow;
        u64 b2 = 1;
        for (size_t i = 0; i < n && b2; i++) {
            u64 old = sp[i];
            sp[i] = old - b2;
            b2 = (old < b2) ? 1 : 0;
        }
    }
}
inline BigInt isqrtBig(const BigInt &n) {
        if (n.isNeg()) throw std::runtime_error("MYRIAD Eval: cannot take square root of negative number");
    if (n.isZero()) return BigInt();
    size_t nn = n.d.size();
    size_t tn = (nn + 1) / 2;
    if ((tn & 1) == 0) tn++;
    size_t L = 2 * tn;
    size_t off = L - nn;
    unsigned clz = (unsigned)clz64(n.d.back());
    unsigned c = clz / 2;
    unsigned sh = 2 * c;
    GjVec npL(L, 0), sp(tn, 0);
    for (size_t i = 0; i < nn; i++) npL[off + i] = n.d[i];
    if (sh) {
        u64 carry = 0;
        for (size_t i = 0; i < L; i++) {
            u64 v = npL[i];
            npL[i] = (v << sh) | carry;
            carry = v >> (64 - sh);
        }
    }
    dcSqrtTopFast(sp.data(), npL.data(), tn);
    size_t k = off * 32 + c;
    if (k) {
        size_t ls = k / 64, bs = k % 64;
                // In-place copy: write from high to target index; source index >= target index, not yet overwritten
        for (size_t i = 0; i < tn; i++) {
            size_t src = i + ls;
            u64 lo = (src < tn) ? sp[src] : 0;
            u64 hi = (bs && src + 1 < tn) ? sp[src + 1] : 0;
            sp[i] = bs ? ((lo >> bs) | (hi << (64 - bs))) : lo;
        }
    }
    while (!sp.empty() && sp.back() == 0) sp.pop_back();
    BigInt r;
    r.d.swap(sp);
    r.neg = false;
    r.norm();
    return r;
}

inline Rat ratPow(const Rat &base, const Rat &e) {
        if (!ratIsInt(e)) throw std::runtime_error("MYRIAD Eval: exponent must be a non-negative integer");
    bool negE = e.n.isNeg();
    BigInt ea = absVal(e.n);
        if (ea.bitLength() > 24) throw std::runtime_error("MYRIAD Eval: exponent too large");
    u64 k = ea.d.empty() ? 0 : ea.d[0];
        if (k > 10000000ULL) throw std::runtime_error("MYRIAD Eval: exponent too large");
    if (!negE && base.d.isOne()) return ratInt(powU(base.n, k));
    BigInt num = powU(base.n, k);
    BigInt den = powU(base.d, k);
    if (negE) {
                if (num.isZero()) throw std::runtime_error("MYRIAD Eval: 0 has no negative exponent");
        return ratMake(den, num);
    }
    return ratMake(num, den);
}

struct PrimeTable {
    std::vector<unsigned> primes;
    std::vector<double> inv;
    unsigned limit;
    PrimeTable() : limit(0) {}
    void ensure(unsigned n) {
        if (n <= limit) return;
        unsigned nl = n < 131072U ? 131072U : n;
        std::vector<unsigned char> comp((size_t)nl + 1, 0);
        for (unsigned i = 2; (unsigned long long)i * i <= nl; i++) {
            if (!comp[i]) {
                for (unsigned j = i * i; j <= nl; j += i) comp[j] = 1;
            }
        }
        primes.clear();
        primes.reserve(nl / 10);
        for (unsigned i = 2; i <= nl; i++) if (!comp[i]) primes.push_back(i);
        inv.resize(primes.size());
        for (size_t i = 0; i < primes.size(); i++) inv[i] = 1.0 / (double)primes[i];
        limit = nl;
    }
};
inline PrimeTable &primeTable() {
    static PrimeTable t;
    return t;
}
inline unsigned legExpoU(unsigned n, unsigned p) {
    unsigned e = 0;
    while (n) { n /= p; e += n; }
    return e;
}
inline unsigned swingExpoU(unsigned n, unsigned p) {
    return legExpoU(n, p) - 2U * legExpoU(n / 2U, p);
}
inline unsigned qdivU(unsigned n, double inv, unsigned p) {
    unsigned q = (unsigned)((double)n * inv);
    unsigned long long r = (unsigned long long)q * p;
    if (r > n) q--;
    else if (r + p <= n) q++;
    return q;
}
struct FacCollector {
    std::vector<BigInt> nodes;
    BigInt acc;
    unsigned accBits;
    unsigned targetBits;
    u128 chunk;
    unsigned chunkBits;
    explicit FacCollector(unsigned tb = 1024U)
        : acc(1ULL), accBits(1), targetBits(tb), chunk(1), chunkBits(0) {
        nodes.reserve(64);
        acc.d.reserve(tb / 64 + 4);
    }
    static inline unsigned bitlenU(u64 v) { return 64U - (unsigned)clz64(v); }
    static inline void mulSmall2(BigInt &x, u64 lo, u64 hi) {
        if (hi == 0) { x.mulSmallInPlace(lo); return; }
        u64 tmp[64];
        size_t n = x.d.size();
        for (size_t i = 0; i < n + 2; i++) tmp[i] = 0;
        u64 carry = 0;
        for (size_t i = 0; i < n; i++) {
            u128 cur = (u128)x.d[i] * lo + carry;
            tmp[i] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        tmp[n] = carry;
        carry = 0;
        for (size_t i = 0; i < n; i++) {
            u128 cur = (u128)tmp[i + 1] + (u128)x.d[i] * hi + carry;
            tmp[i + 1] = (u64)cur;
            carry = (u64)(cur >> 64);
        }
        size_t k = n + 1;
        while (carry) {
            u128 cur = (u128)tmp[k] + carry;
            tmp[k] = (u64)cur;
            carry = (u64)(cur >> 64);
            k++;
        }
        if (k < n + 2) k = n + 2;
        x.d.assign(tmp, tmp + k);
        x.norm();
    }
    void flushAcc() {
        if (accBits > 1) {
            nodes.push_back(BigInt());
            nodes.back().d.swap(acc.d);
            nodes.back().neg = false;
        }
        acc.d.clear();
        acc.neg = false;
        accBits = 1;
        acc.d.reserve(targetBits / 64 + 4);
        acc.d.push_back(1ULL);
    }
    void flushChunk() {
        if (!chunkBits) return;
        u64 lo = (u64)chunk, hi = (u64)(chunk >> 64);
        unsigned cb = hi ? bitlenU(hi) + 64U : bitlenU(lo);
        if (accBits > 1 && accBits + cb > targetBits) flushAcc();
        if (accBits <= 1) {
            acc.d.clear();
            acc.d.reserve(targetBits / 64 + 4);
            if (lo) acc.d.push_back(lo);
            if (hi) acc.d.push_back(hi);
            accBits = cb;
        } else {
            mulSmall2(acc, lo, hi);
            accBits = (unsigned)acc.bitLength();
        }
        chunk = 1;
        chunkBits = 0;
        if (accBits >= targetBits) flushAcc();
    }
    inline void addSmall(u64 f) {
        unsigned fb = bitlenU(f);
        if (chunkBits && chunkBits + fb > 120U) flushChunk();
        chunk *= f;
        chunkBits += fb;
        if (chunkBits >= 116U) flushChunk();
    }
    void addBig(BigInt f) {
        flushChunk();
        unsigned fb = (unsigned)f.bitLength();
        if (fb >= targetBits) {
            flushAcc();
            nodes.push_back(BigInt());
            nodes.back().d.swap(f.d);
            nodes.back().neg = false;
            return;
        }
        if (accBits > 1 && accBits + fb > targetBits) flushAcc();
        if (accBits <= 1) {
            acc.d.swap(f.d);
            acc.neg = false;
            accBits = fb;
        } else {
            acc = mul(acc, f);
            accBits = (unsigned)acc.bitLength();
        }
        if (accBits >= targetBits) flushAcc();
    }
    static BigInt rec(std::vector<BigInt> &v, const std::vector<unsigned> &pref, size_t l, size_t r) {
        if (l + 1 == r) return v[l];
        unsigned total = pref[r] - pref[l], half = pref[l] + total / 2;
        size_t lo = l + 1, hi = r - 1, mid = r - 1;
        while (lo <= hi) {
            size_t m = (lo + hi) / 2;
            if (pref[m] >= half) { mid = m; hi = m - 1; }
            else lo = m + 1;
        }
        if (mid <= l) mid = l + 1;
        if (mid >= r) mid = r - 1;
        BigInt a = rec(v, pref, l, mid);
        BigInt b = rec(v, pref, mid, r);
        return mul(a, b);
    }
    BigInt finish() {
        flushChunk();
        flushAcc();
        std::vector<BigInt> &v = nodes;
        size_t m = v.size();
        if (m == 0) return BigInt(1ULL);
        if (m == 1) return v[0];
        if (m <= 8) {
            while (m > 1) {
                size_t w = 0;
                for (size_t i = 0; i < m; i += 2) {
                    if (i + 1 < m) v[w++] = mul(v[i], v[i + 1]);
                    else {
                        if (w != i) { v[w].d.swap(v[i].d); v[w].neg = v[i].neg; }
                        w++;
                    }
                }
                m = w;
                v.resize(m);
            }
            return v[0];
        }
        std::vector<unsigned> pref(m + 1, 0);
        for (size_t i = 0; i < m; i++) pref[i + 1] = pref[i] + (unsigned)(v[i].bitLength() ? v[i].bitLength() : 1);
        return rec(v, pref, 0, m);
    }
};
inline void addPrimePower(FacCollector &C, unsigned p, unsigned e) {
    if (e == 1) { C.addSmall((u64)p); return; }
    if (p < 65536U && e < 64U) {
        u128 r = 1, b = p;
        unsigned ee = e;
        bool ok = true;
        while (ee) {
            if (ee & 1U) {
                if (r > (~(u128)0) / b) { ok = false; break; }
                r *= b;
            }
            ee >>= 1;
            if (ee) {
                if (b > (~(u128)0) / b) { ok = false; break; }
                b *= b;
            }
        }
                // r only checked to not overflow u128; may still land in (u64max, u128max];
                // addSmall accepts only u64; must use big-integer path when exceeding, avoiding high-bit truncation.
        if (ok && (r >> 64) == 0U) { C.addSmall((u64)r); return; }
        if (ok) {
            BigInt f;
            f.d.push_back((u64)r);
            if ((r >> 64) != 0U) f.d.push_back((u64)(r >> 64));
            f.norm();
            C.addBig(f);
            return;
        }
    }
    BigInt f = powU(BigInt((u64)p), e);
    C.addBig(f);
}
inline BigInt swingProdU(unsigned n) {
    if (n < 2U) return BigInt(1ULL);
    PrimeTable &pt = primeTable();
    pt.ensure(n);
    FacCollector C(1024U);
    unsigned half = n / 2U;
    for (size_t i = 0; i < pt.primes.size(); i++) {
        unsigned p = pt.primes[i];
        if (p > n) break;
        unsigned e;
        if (p > half) e = 1U;
        else if ((unsigned long long)p * p > n) {
            double inv = pt.inv[i];
            e = qdivU(n, inv, p) - 2U * qdivU(half, inv, p);
        } else {
            e = swingExpoU(n, p);
        }
        if (e) {
            if (e == 1U) C.addSmall((u64)p);
            else addPrimePower(C, p, e);
        }
    }
    return C.finish();
}
inline const std::vector<BigInt> &facSmallTable() {
    static std::vector<BigInt> tbl;
    if (tbl.empty()) {
        const unsigned lim = 4096U;
        tbl.resize(lim + 1);
        tbl[0] = BigInt(1ULL);
        for (unsigned i = 1; i <= lim; i++) {
            tbl[i] = tbl[i - 1];
            tbl[i].mulSmallInPlace((u64)i);
        }
    }
    return tbl;
}
inline BigInt facSwingU(unsigned n) {
    if (n <= 4096U) return facSmallTable()[n];
    BigInt s = swingProdU(n);
    BigInt h = facSwingU(n / 2U);
        // Mathematically equals s * h^2; grouping as (s*h)*h avoids final large square + very unbalanced multiply,
        // putting both multiplies in FFT-efficient size ranges (s*h is unbalanced FFT, (s*h)*h near-balanced).
    BigInt sh = mul(s, h);
    return mul(sh, h);
}
inline BigInt prodArithRec(u64 first, u64 step, size_t count) {
    if (count == 0) return BigInt(1ULL);
    if (count == 1) return BigInt(first);
    size_t h = count >> 1;
    BigInt a = prodArithRec(first, step, h);
    BigInt b = prodArithRec(first + (u64)h * step, step, count - h);
    return mul(a, b);
}
inline BigInt facU(u64 n) {
    if (n < 2) return BigInt(1ULL);
    if (n <= 4096ULL) return facSmallTable()[(size_t)n];
    if (n <= 4000000ULL) return facSwingU((unsigned)n);
    return prodArithRec(2, 1, (size_t)(n - 1));
}
inline BigInt doubleFacU(u64 n) {
    if (n < 2) return BigInt(1ULL);
    if ((n & 1ULL) == 0) {
        u64 m = n >> 1;
        BigInt r = facU(m);
        r.shlBitsInPlace((size_t)m);
        return r;
    }
    if (n <= 4000001ULL) {
        unsigned nn = (unsigned)n;
        unsigned m = nn / 2U;
        BigInt s = swingProdU(nn);
        BigInt fm = facU((u64)m);
        BigInt r = mul(s, fm);
        r.shrBitsInPlace((size_t)m);
        return r;
    }
    BigInt r(1ULL);
    for (u64 k = n; k > 1; k -= 2) r.mulSmallInPlace(k);
    return r;
}
inline BigInt combU(u64 n, u64 k) {
    if (k > n) return BigInt();
    if (k > n - k) k = n - k;
    if (k == 0) return BigInt(1ULL);
    if (n <= 4000000ULL) {
        unsigned nn = (unsigned)n, kk = (unsigned)k, nk = nn - kk;
        PrimeTable &pt = primeTable();
        pt.ensure(nn);
        FacCollector C(1024U);
        unsigned half = nn / 2U;
        bool symHalf = (kk == nk);
        for (size_t i = 0; i < pt.primes.size(); i++) {
            unsigned p = pt.primes[i];
            if (p > nn) break;
            unsigned e;
            if (symHalf && p > half) e = 1U;
            else if ((unsigned long long)p * p > nn) {
                double inv = pt.inv[i];
                if (symHalf) {
                    // C(2k,k): floor(2k/p)-2*floor(k/p) is 0 or 1, decided by remainder.
                    unsigned q = qdivU(kk, inv, p);
                    unsigned rem = kk - q * p;
                    e = ((unsigned long long)rem * 2ULL >= p) ? 1U : 0U;
                } else e = qdivU(nn, inv, p) - qdivU(kk, inv, p) - qdivU(nk, inv, p);
            } else {
                if (symHalf) e = legExpoU(nn, p) - 2U * legExpoU(kk, p);
                else e = legExpoU(nn, p) - legExpoU(kk, p) - legExpoU(nk, p);
            }
            if (e) {
                if (e == 1U) C.addSmall((u64)p);
                else addPrimePower(C, p, e);
            }
        }
        return C.finish();
    }
    BigInt r(1ULL);
    for (u64 i = 1; i <= k; i++) {
        r.mulSmallInPlace(n - k + i);
        BigInt q, rr2;
        divmodAbs(r, BigInt(i), q, rr2);
        r = q;
    }
    return r;
}
inline std::string exprNormalize(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = (unsigned char)in[i];
        unsigned cp = 0; size_t len = 1;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1Fu; len = 2; }
        else if ((c >> 4) == 0xE) { cp = c & 0x0Fu; len = 3; }
        else if ((c >> 3) == 0x1E) { cp = c & 0x07u; len = 4; }
        else { out.push_back((char)c); i++; continue; }
        if (i + len > in.size()) { out.push_back((char)c); i++; continue; }
        for (size_t k = 1; k < len; k++) cp = (cp << 6) | ((unsigned char)in[i + k] & 0x3Fu);
        if (len == 1) out.push_back((char)cp);
        else if (cp >= 0xFF01 && cp <= 0xFF5E) out.push_back((char)(cp - 0xFEE0));
        else if (cp == 0x3000 || cp == 0x00A0) out.push_back(' ');
        else if (cp == 0x00D7) out.push_back('*');
        else if (cp == 0x00F7) out.push_back('/');
        else if (cp == 0x2212 || cp == 0x2013 || cp == 0x2014) out.push_back('-');
        else { for (size_t k = 0; k < len; k++) out.push_back(in[i + k]); }
        i += len;
    }
    return out;
}

class Parser {
public:
    Parser(const std::string &s, int maxDec) : s_(s), i_(0), maxDec_(maxDec) {}
    Rat run() {
        Rat v = parseAdd();
        skipWs();
                if (i_ < s_.size()) fail("unexpected trailing characters at end of expression");
        return v;
    }
private:
    const std::string &s_;
    size_t i_;
    int maxDec_;

    void skipWs() {
        while (i_ < s_.size()) {
            char c = s_[i_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') i_++;
            else break;
        }
    }
    void fail(const std::string &msg) {
                throw std::runtime_error("MYRIAD Eval: " + msg + " (at character " + std::to_string((long long)i_ + 1) + ")");
    }
    static int digitVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    Rat parseAdd() {
        Rat v = parseMul();
        for (;;) {
            skipWs();
            if (i_ >= s_.size()) break;
            if (s_[i_] == '+') { i_++; Rat rhs = parseMul(); ratAddAssign(v, rhs); }
            else if (s_[i_] == '-') { i_++; Rat rhs = parseMul(); ratSubAssign(v, rhs); }
            else break;
        }
        return v;
    }
    Rat parseMul() {
        Rat v = parseUnary();
        for (;;) {
            skipWs();
            if (i_ >= s_.size()) break;
            char c = s_[i_];
            if (c == '*' && i_ + 1 < s_.size() && s_[i_ + 1] == '*') break;
            if (c == '*') { i_++; v = ratMul(v, parseUnary()); }
            else if (c == '/') { i_++; v = ratDivv(v, parseUnary()); }
            else if (c == '%') { i_++; v = ratMod(v, parseUnary()); }
            else break;
        }
        return v;
    }
    Rat parseUnary() {
        skipWs();
        if (i_ < s_.size() && s_[i_] == '+') { i_++; return parseUnary(); }
        if (i_ < s_.size() && s_[i_] == '-') { i_++; return ratNeg(parseUnary()); }
        return parsePower();
    }
    Rat parsePower() {
        Rat base = parsePostfix();
        skipWs();
        if (i_ < s_.size() && s_[i_] == '^') { i_++; return ratPow(base, parseUnary()); }
        if (i_ + 1 < s_.size() && s_[i_] == '*' && s_[i_ + 1] == '*') { i_ += 2; return ratPow(base, parseUnary()); }
        return base;
    }
    Rat parsePostfix() {
        Rat v = parsePrimary();
        for (;;) {
            skipWs();
            if (i_ + 1 < s_.size() && s_[i_] == '!' && s_[i_ + 1] == '!') {
                i_ += 2;
                                if (!ratIsInt(v) || v.n.isNeg()) fail("!! only valid for non-negative integers");
                                if (v.n.bitLength() > 24) fail("!! argument too large");
                u64 n = v.n.d.empty() ? 0 : v.n.d[0];
                                if (n > 20000ULL) fail("!! argument too large");
                v = ratInt(doubleFacU(n));
            } else if (i_ < s_.size() && s_[i_] == '!') {
                i_++;
                                if (!ratIsInt(v) || v.n.isNeg()) fail("! only valid for non-negative integers");
                                if (v.n.bitLength() > 24) fail("factorial argument too large");
                u64 n = v.n.d.empty() ? 0 : v.n.d[0];
                                if (n > 20000ULL) fail("factorial argument too large");
                v = ratInt(facU(n));
            } else break;
        }
        return v;
    }
    Rat parseNumber() {
        size_t st = i_;
        int base = 10;
        if (s_[i_] == '0' && i_ + 1 < s_.size()) {
            char c1 = s_[i_ + 1];
            if (c1 == 'x' || c1 == 'X') { base = 16; i_ += 2; }
            else if (c1 == 'b' || c1 == 'B') { base = 2; i_ += 2; }
            else if (c1 == 'o' || c1 == 'O') { base = 8; i_ += 2; }
        }
        BigInt v(0);
        bool any = false;
        for (;;) {
            if (i_ >= s_.size()) break;
            char ch = s_[i_];
            if (ch == '_') { i_++; continue; }
            int dv = digitVal(ch);
            if (dv < 0 || dv >= base) break;
            v.mulSmallInPlace((u64)base);
            v.addSmallInPlace((u64)dv);
            any = true;
            i_++;
        }
                if (!any) { i_ = st; fail("invalid number format"); }
        if (base == 10 && i_ < s_.size() && s_[i_] == '.') {
            i_++;
            BigInt fr(0), pw(1ULL);
            bool any2 = false;
            for (;;) {
                if (i_ >= s_.size()) break;
                char ch = s_[i_];
                if (ch == '_') { i_++; continue; }
                int dv = digitVal(ch);
                if (dv < 0 || dv > 9) break;
                fr.mulSmallInPlace(10);
                fr.addSmallInPlace((u64)dv);
                pw.mulSmallInPlace(10);
                any2 = true;
                i_++;
            }
                        if (!any2) fail("decimal point needs digits on both sides");
            return ratMake(add(mul(v, pw), fr), pw);
        }
        return ratInt(v);
    }
    Rat parsePrimary() {
        skipWs();
                if (i_ >= s_.size()) fail("incomplete expression");
        char c = s_[i_];
        if (c == '(' || c == '[' || c == '{') {
            char close = (c == '(') ? ')' : ((c == '[') ? ']' : '}');
            i_++;
            Rat v = parseAdd();
            skipWs();
                        if (i_ >= s_.size() || s_[i_] != close) fail("unmatched parentheses");
            i_++;
            return v;
        }
        if ((c >= '0' && c <= '9') || c == '.') return parseNumber();
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') return parseCall();
                fail("identifier may contain only letters, digits and underscore");
        return Rat();
    }
    Rat parseCall() {
        std::string name;
        while (i_ < s_.size()) {
            char c = s_[i_];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
                name.push_back((char)std::tolower((unsigned char)c));
                i_++;
            } else break;
        }
        skipWs();
                if (i_ >= s_.size() || s_[i_] != '(') fail("function " + name + " needs '(' after name");
        i_++;
        std::vector<Rat> args;
        skipWs();
        if (i_ < s_.size() && s_[i_] == ')') i_++;
        else {
            for (;;) {
                args.push_back(parseAdd());
                skipWs();
                if (i_ < s_.size() && s_[i_] == ',') { i_++; continue; }
                if (i_ < s_.size() && s_[i_] == ')') { i_++; break; }
                                fail("unfinished function argument list");
            }
        }
        return callFunc(name, args);
    }
    BigInt wantInt(const Rat &v, const std::string &fn) {
                if (!ratIsInt(v)) fail(fn + " argument must be an integer");
        return v.n;
    }
    u64 wantSmall(const Rat &v, const std::string &fn) {
                if (!ratIsInt(v)) fail(fn + " argument must be an integer");
        const BigInt &x = v.n;
                if (x.isNeg()) fail(fn + " argument too large");
                if (x.d.size() > 1 || (!x.d.empty() && x.d[0] >= (1ULL << 24))) fail(fn + " argument too large");
        return x.d.empty() ? 0ULL : x.d[0];
    }
    Rat callFunc(const std::string &name, const std::vector<Rat> &a) {
        if (name == "gcd" || name == "lcm" || name == "pow" || name == "powmod") {
                        if (a.size() != 2 && a.size() != 3) fail(name + " needs 2 or 3 arguments");
        } else if (name == "min" || name == "max" || name == "mod" || name == "div" || name == "comb") {
                        if (a.size() != 2) fail(name + " needs 2 arguments");
        } else if (name == "fac" || name == "isqrt" || name == "sqrt" || name == "abs" ||
                   name == "isprime" || name == "digits") {
                        if (a.size() != 1) fail(name + " needs 1 argument");
        } else {
                        fail("unknown function " + name);
        }
        if (name == "gcd") {
            BigInt g = gcd(wantInt(a[0], name), wantInt(a[1], name));
            return ratInt(g);
        }
        if (name == "lcm") {
            BigInt x = wantInt(a[0], name), y = wantInt(a[1], name);
            if (x.isZero() || y.isZero()) return ratInt(BigInt());
            BigInt g = gcd(x, y);
            BigInt q, rr; divmodAbs(mul(x, y), g, q, rr);
            return ratInt(absVal(q));
        }
        if (name == "pow") return ratPow(a[0], a[1]);
        if (name == "powmod") {
                        if (a.size() != 3) fail("powmod needs 3 arguments");
            BigInt b = wantInt(a[0], name), e = wantInt(a[1], name), m = wantInt(a[2], name);
                        if (e.isNeg()) fail("powmod exponent must be non-negative");
                        if (m.isZero() || m.isNeg()) fail("powmod modulus must be non-negative");
            return ratInt(powMod(b, e, m));
        }
        if (name == "fac") {
            u64 n = wantSmall(a[0], name);
                        if (n > 20000ULL) fail("factorial argument too large");
            return ratInt(facU(n));
        }
        if (name == "comb") {
            u64 n = wantSmall(a[0], name), k = wantSmall(a[1], name);
                        if (n > 1000000ULL) fail("comb argument too large");
            return ratInt(combU(n, k));
        }
        if (name == "isqrt") return ratInt(isqrtBig(wantInt(a[0], name)));
        if (name == "sqrt") {
            BigInt x = wantInt(a[0], name);
                        if (x.isNeg()) fail("sqrt argument must be non-negative");
            BigInt r = isqrtBig(x);
            if (mul(r, r) == x) return ratInt(r);
            const int prec = maxDec_ > 0 ? maxDec_ : 25;
            BigInt scale = powU(BigInt(10ULL), (u64)prec);
            BigInt X = mul(x, powU(BigInt(10ULL), (u64)(2 * prec)));
            return ratMake(isqrtBig(X), scale);
        }
        if (name == "abs") return ratAbs(a[0]);
        if (name == "min") return ratCmp(a[0], a[1]) <= 0 ? a[0] : a[1];
        if (name == "max") return ratCmp(a[0], a[1]) >= 0 ? a[0] : a[1];
        if (name == "mod") return ratMod(a[0], a[1]);
        if (name == "div") {
            BigInt x = wantInt(a[0], name), y = wantInt(a[1], name);
                        if (y.isZero()) fail("div divisor cannot be 0");
            BigInt q, rr; divmod(x, y, q, rr);
            return ratInt(q);
        }
        if (name == "isprime") {
            BigInt x = wantInt(a[0], name);
            return ratInt(BigInt(isProbablePrime(x, 25) ? 1ULL : 0ULL));
        }
        if (name == "digits") {
            BigInt x = absVal(wantInt(a[0], name));
            return ratInt(BigInt((u64)x.toDec().size()));
        }
                fail("unknown function " + name);
        return Rat();
    }
};

struct SmallQ {
    u64 n, d;
    bool neg;
    SmallQ() : n(0), d(1), neg(false) {}
};
inline u64 gcdU64S(u64 a, u64 b) {
    while (b) { u64 t = a % b; a = b; b = t; }
    return a;
}
inline void smallQNorm(SmallQ &x) {
    if (x.n == 0) { x.d = 1; x.neg = false; return; }
    u64 g = gcdU64S(x.n, x.d);
    if (g > 1) { x.n /= g; x.d /= g; }
}
struct SmallQParser {
    const char *s;
    size_t len;
    size_t i;
    bool bad;
    SmallQParser(const char *str, size_t n) : s(str), len(n), i(0), bad(false) {}
    inline void ws() { while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++; }
    bool addSub(bool neg, SmallQ &out) {
        SmallQ a, b;
        if (!mulDiv(a)) return false;
        for (;;) {
            ws();
            if (i >= len) break;
            char c = s[i];
            if (c != '+' && c != '-') break;
            i++;
            if (!mulDiv(b)) return false;
            bool sa = a.neg, sb = b.neg ^ (c == '-');
            u64 g = gcdU64S(a.d, b.d);
            u64 ad = a.d / g, bd = b.d / g;
            u128 t1 = (u128)a.n * bd;
            u128 t2 = (u128)b.n * ad;
            u128 den = (u128)ad * b.d;
            if (den > (u128)~0ULL || t1 > (u128)~0ULL || t2 > (u128)~0ULL) return false;
            u128 num;
            bool sn;
            if (sa == sb) { num = t1 + t2; sn = sa; }
            else if (t1 >= t2) { num = t1 - t2; sn = sa; }
            else { num = t2 - t1; sn = sb; }
            if (num > (u128)~0ULL) return false;
            u64 nn = (u64)num, dd = (u64)den;
            if (nn == 0) { a = SmallQ(); continue; }
            u64 g2 = gcdU64S(nn, g);
            if (g2 > 1) { nn /= g2; dd /= g2; }
            a.n = nn; a.d = dd; a.neg = sn;
        }
        out = a;
        return true;
    }
    bool mulDiv(SmallQ &out) {
        SmallQ a;
        if (!unary(a)) return false;
        for (;;) {
            ws();
            if (i >= len) break;
            char c = s[i];
            if (c != '*' && c != '/') break;
            i++;
            SmallQ b;
            if (!unary(b)) return false;
            if (c == '/') {
                if (b.n == 0) return false;
                u64 g1 = gcdU64S(a.n, b.n), g2 = gcdU64S(a.d, b.d);
                u64 an = a.n / g1, bn = b.n / g1, ad = a.d / g2, bd = b.d / g2;
                u128 nn = (u128)an * bd, dd = (u128)ad * bn;
                if (nn > (u128)~0ULL || dd > (u128)~0ULL) return false;
                a.n = (u64)nn; a.d = (u64)dd; a.neg = a.neg ^ b.neg;
            } else {
                if (a.n == 0 || b.n == 0) { a.n = 0; a.d = 1; a.neg = false; continue; }
                u64 g1 = gcdU64S(a.n, b.d), g2 = gcdU64S(b.n, a.d);
                u64 an = a.n / g1, bd = b.d / g1, bn = b.n / g2, ad = a.d / g2;
                u128 nn = (u128)an * bn, dd = (u128)ad * bd;
                if (nn > (u128)~0ULL || dd > (u128)~0ULL) return false;
                a.n = (u64)nn; a.d = (u64)dd; a.neg = a.neg ^ b.neg;
            }
            smallQNorm(a);
        }
        out = a;
        return true;
    }
    bool unary(SmallQ &out) {
        ws();
        if (i < len && (s[i] == '+' || s[i] == '-')) {
            char c = s[i++];
            if (!unary(out)) return false;
            if (c == '-' && out.n != 0) out.neg = !out.neg;
            return true;
        }
        return primary(out);
    }
    bool primary(SmallQ &out) {
        ws();
        if (i >= len) return false;
        char c = s[i];
        if (c == '(' || c == '[' || c == '{') {
            char close = (c == '(') ? ')' : ((c == '[') ? ']' : '}');
            i++;
            if (!addSub(false, out)) return false;
            ws();
            if (i >= len || s[i] != close) return false;
            i++;
            return true;
        }
        if (c < '0' || c > '9') return false;
        u64 v = 0;
        bool any = false;
        while (i < len) {
            char ch = s[i];
            if (ch == '_') { i++; continue; }
            if (ch < '0' || ch > '9') break;
            u64 dv = (u64)(ch - '0');
            if (v > ((~(u64)0) - dv) / 10ULL) return false;
            v = v * 10ULL + dv;
            any = true;
            i++;
        }
        if (!any) return false;
        ws();
        if (i < len) {
            char ch = s[i];
            if (ch == '*' && i + 1 < len && s[i + 1] == '*') return false;
            if (ch == '.' || ch == '^' || ch == '!' || ch == '%' ||
                (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_') return false;
        }
        out.n = v; out.d = 1; out.neg = false;
        return true;
    }
};
inline bool parseSmallQ(const char *s, size_t len, SmallQ &out) {
    if (len == 0) return false;
    SmallQParser p(s, len);
    if (!p.addSub(false, out)) return false;
    p.ws();
    if (p.i != len) return false;
    smallQNorm(out);
    return true;
}
inline bool parseSmallQ(const std::string &s, SmallQ &out) {
    return parseSmallQ(s.data(), s.size(), out);
}
inline bool parseSmallQ(const char *s, SmallQ &out) {
    if (!s) return false;
    size_t n = 0;
    while (s[n]) n++;
    return parseSmallQ(s, n, out);
}
inline std::string smallQStr(const SmallQ &q) {
    char buf[48];
    char *p = buf;
    if (q.neg && q.n != 0) *p++ = '-';
    char tmpn[24]; int ln = 0; u64 v = q.n;
    do { tmpn[ln++] = (char)('0' + (v % 10ULL)); v /= 10ULL; } while (v);
    while (ln) *p++ = tmpn[--ln];
    if (q.d != 1) {
        *p++ = '/';
        char tmpd[24]; int ld = 0; v = q.d;
        do { tmpd[ld++] = (char)('0' + (v % 10ULL)); v /= 10ULL; } while (v);
        while (ld) *p++ = tmpd[--ld];
    }
    return std::string(buf, p - buf);
}
inline Rat smallQToRat(const SmallQ &q) {
    BigInt n(q.n);
    n.neg = q.neg && q.n != 0;
    Rat r; r.n = std::move(n); r.d = BigInt(q.d);
    return r;
}

} // namespace expr

// Expression evaluation interface; throws std::runtime_error on failure
inline bool exprPlainAscii(const std::string &s) {
    for (size_t i = 0; i < s.size(); i++) if ((unsigned char)s[i] >= 0x80) return false;
    return true;
}
inline BigInt Eval(const std::string &expression) {
    std::string norm;
    const std::string *sp = &expression;
    if (!exprPlainAscii(expression)) { norm = expr::exprNormalize(expression); sp = &norm; }
    if (sp->empty()) return BigInt();
    expr::Parser p(*sp, 50);
    expr::Rat v = p.run();
    if (!expr::ratIsInt(v))
                throw std::runtime_error("MYRIAD Eval: result is not rational; use EvalStr for decimal or EvalFrac for fraction");
    return std::move(v.n);
}
inline BigInt Eval(const char *expression) { return Eval(std::string(expression ? expression : "")); }

// Decimal form (50 digits default); returns "ERR: ..." on failure
inline std::string EvalStr(const std::string &expression, int maxDec) {
    try {
        std::string norm;
        const std::string *sp = &expression;
        if (!exprPlainAscii(expression)) { norm = expr::exprNormalize(expression); sp = &norm; }
        if (sp->empty()) return std::string("0");
        expr::SmallQ sq;
        if (expr::parseSmallQ(*sp, sq)) return expr::ratFormat(expr::smallQToRat(sq), maxDec);
        expr::Parser p(*sp, maxDec);
        expr::Rat v = p.run();
        return expr::ratFormat(v, maxDec);
    } catch (const std::exception &ex) {
        return std::string("ERR: ") + ex.what();
    }
}
inline std::string EvalStr(const std::string &expression) { return EvalStr(expression, 50); }
inline std::string EvalStr(const char *expression) { return EvalStr(std::string(expression ? expression : ""), 50); }

// Fraction form ("3" or "-1/2"); returns "ERR: ..." on failure
inline std::string EvalFrac(const std::string &expression) {
    try {
        std::string norm;
        const std::string *sp = &expression;
        if (!exprPlainAscii(expression)) { norm = expr::exprNormalize(expression); sp = &norm; }
        if (sp->empty()) return std::string("0");
        expr::SmallQ sq;
        if (expr::parseSmallQ(*sp, sq)) return expr::smallQStr(sq);
        expr::Parser p(*sp, 50);
        expr::Rat v = p.run();
        return expr::ratFrac(v);
    } catch (const std::exception &ex) {
        return std::string("ERR: ") + ex.what();
    }
}
inline std::string EvalFrac(const char *expression) {
    if (expression) {
        expr::SmallQ sq;
        if (expr::parseSmallQ(expression, sq)) return expr::smallQStr(sq);
    }
    return EvalFrac(std::string(expression ? expression : ""));
}
