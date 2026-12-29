// ============================================================
// src/95_bigtypes.h - high-level BigInt / BigRat / BigFloat types and decimal fast path
// ============================================================
// ============================================================
//  Three high-level numeric APIs: integer BigInt / rational BigRat / decimal BigFloat
//    Exposed by default binary kernel; all three convert between each other.
//    BigInt  : existing arbitrary-precision integer.
//    BigRat  : arbitrary-precision exact rational (num / den, auto-reduced, den > 0).
//    BigFloat: arbitrary-precision decimal float, value = sig * 10^exp10,
//              prec is max significant decimal digits (default 50).
//              Rounding rule: round half away from zero.
//    Aliases: BigFrac/BigFraction = BigRat, BigDec/BigDecimal = BigFloat.
// ============================================================
#define GJ_HAS_BIG_TYPES 1

// Give BigInt common operators consistent with BigRat/BigFloat (default binary kernel only).
inline BigInt operator+(const BigInt &a, const BigInt &b) { return add(a, b); }
inline BigInt operator-(const BigInt &a, const BigInt &b) { return sub(a, b); }
inline BigInt operator*(const BigInt &a, const BigInt &b) { return mul(a, b); }
inline BigInt operator/(const BigInt &a, const BigInt &b) { return div(a, b); }
inline BigInt operator%(const BigInt &a, const BigInt &b) { return mod(a, b); }
inline BigInt operator-(const BigInt &a) { return negate(a); }
inline BigInt operator+(const BigInt &a) { return a; }
inline bool operator<(const BigInt &a, const BigInt &b) { return cmp(a, b) < 0; }
inline bool operator<=(const BigInt &a, const BigInt &b) { return cmp(a, b) <= 0; }
inline bool operator>(const BigInt &a, const BigInt &b) { return cmp(a, b) > 0; }
inline bool operator>=(const BigInt &a, const BigInt &b) { return cmp(a, b) >= 0; }

namespace gjtypes {

const long long POW10_LIMIT = 1000000LL;
const long long EXP_LIMIT = 4000000000000000000LL;
// When ordinary decimal strings switch to scientific notation: positive exponent (integer side) exceeds
// STR_SCI_LIMIT digits, or negative exponent (fraction side) exceeds STR_SCI_FRAC_LIMIT, avoiding huge strings.
const long long STR_SCI_LIMIT = 32LL;
const long long STR_SCI_FRAC_LIMIT = 200LL;

inline long long checkedExp(long long a, long long b) {
    if (b > 0 && a > EXP_LIMIT - b) throw std::overflow_error("MYRIAD: exponent overflow");
    if (b < 0 && a < -EXP_LIMIT - b) throw std::overflow_error("MYRIAD: exponent underflow");
    return a + b;
}
inline long long negExp(long long a) {
    if (a <= -EXP_LIMIT) throw std::overflow_error("MYRIAD: exponent overflow");
    return -a;
}
inline const BigInt &pow10LargeRef(long long k) {
    // Cache large decimal powers per thread: BigFloat normalization calls
    // digitCount() repeatedly for the same precision, and rebuilding 10^k with
    // Pow() dominates add/sub latency at thousands of decimal digits.
    // Keep a tiny bounded cache so large precisions cannot grow memory without bound.
    const size_t kMaxCache = 6;
#if defined(_WIN32)
    static GjTlsSlot<std::vector<std::pair<long long, BigInt> > > slot;
    std::vector<std::pair<long long, BigInt> > &cache = slot.get();
#else
    static thread_local std::vector<std::pair<long long, BigInt> > cache;
#endif
    for (size_t i = 0; i < cache.size(); i++)
        if (cache[i].first == k) return cache[i].second;
    if (cache.size() >= kMaxCache) cache.erase(cache.begin());
    cache.push_back(std::make_pair(k, Pow(BigInt(10), BigInt(k))));
    return cache.back().second;
}
inline BigInt pow10Large(long long k) {
    return pow10LargeRef(k);
}
        inline const BigInt &pow10Ref(long long k);
        // Split 10^k = 5^k * 2^k for large rounding divisions: dividing by 5^k (about 30% fewer
        // limbs than 10^k) after shifting off k low bits yields the same quotient, and rounding
        // is decided from the remainder against floor(5^k/2) plus the low bits.
struct Pow5Split {
    long long k;
    BigInt p5;
    BigInt half;
};
inline const Pow5Split &pow5SplitRef(long long k) {
    const size_t kMaxCache = 6;
#if defined(_WIN32)
    static GjTlsSlot<std::vector<Pow5Split> > slot;
    std::vector<Pow5Split> &cache = slot.get();
#else
    static thread_local std::vector<Pow5Split> cache;
#endif
    for (size_t i = 0; i < cache.size(); i++)
        if (cache[i].k == k) return cache[i];
    if (cache.size() >= kMaxCache) cache.erase(cache.begin());
    const BigInt &p10 = (k <= 2048) ? pow10Ref(k) : pow10LargeRef(k);
    Pow5Split e;
    e.k = k;
    e.p5 = p10;
    e.p5.shrBitsInPlace((size_t)k);
    e.half = e.p5;
    e.half.shrBitsInPlace(1);
    cache.push_back(std::move(e));
    return cache.back();
}
inline bool bigintBitAt(const BigInt &x, long long bit) {
    if (bit < 0) return false;
    size_t li = (size_t)((unsigned long long)bit >> 6);
    unsigned off = (unsigned)((unsigned long long)bit & 63ULL);
    if (li >= x.d.size()) return false;
    return ((x.d[li] >> off) & 1ULL) != 0;
}
inline bool bigintLowerBitsZero(const BigInt &x, long long nbits) {
    if (nbits <= 0) return true;
    size_t limbs = (size_t)((unsigned long long)nbits >> 6);
    unsigned off = (unsigned)((unsigned long long)nbits & 63ULL);
    size_t lim = limbs < x.d.size() ? limbs : x.d.size();
    for (size_t i = 0; i < lim; i++)
        if (x.d[i] != 0) return false;
    if (off && limbs < x.d.size()) {
        uint64_t mask = (1ULL << off) - 1ULL;
        if (x.d[limbs] & mask) return false;
    }
    return true;
}
inline const BigInt &pow10Ref(long long k) {
#if defined(_WIN32)
        // MinGW default thread_local uses emutls calls (~30 ns each);
        // use a native FLS slot here, reducing pow10 lookup to ~10 ns.
    static GjTlsSlot<std::vector<BigInt> > slot;
    std::vector<BigInt> &cache = slot.get();
#else
    static thread_local std::vector<BigInt> cache;
#endif
    if (cache.empty()) cache.push_back(BigInt(1));
    while ((long long)cache.size() <= k)
        cache.push_back(mul(cache.back(), BigInt(10)));
    return cache[(size_t)k];
}
inline BigInt pow10(long long k) {
    if (k < 0) throw std::invalid_argument("MYRIAD: negative pow10");
    if (k > POW10_LIMIT) throw std::overflow_error("MYRIAD: decimal exponent too large");
    if (k == 0) return BigInt(1);
    if (k <= 2048) return pow10Ref(k);
    return pow10Large(k);
}
inline int cmpMagnitudePos(const BigInt &x, const BigInt &p) {
    const GjVec &a = x.d;
    const GjVec &b = p.d;
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (size_t i = a.size(); i-- > 0;)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
inline size_t digitCount(const BigInt &x) {
    if (x.isZero()) return 1;
    size_t bits = x.bitLength();
    size_t d = (size_t)((double)(bits - 1) * 0.30102999566398119521) + 1;
    for (;;) {
        if (d <= 2048) {
            if (cmpMagnitudePos(x, pow10Ref((long long)d)) >= 0) { d++; continue; }
            if (d > 1 && cmpMagnitudePos(x, pow10Ref((long long)(d - 1))) < 0) { d--; continue; }
            return d;
        }
        if (cmpMagnitudePos(x, pow10LargeRef((long long)d)) >= 0) { d++; continue; }
        if (d > 1 && cmpMagnitudePos(x, pow10LargeRef((long long)(d - 1))) < 0) { d--; continue; }
        return d;
    }
}
inline std::string trim(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') a++;
    while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
    return s.substr(a, b - a);
}
inline bool isDigitChar(char c) { return c >= '0' && c <= '9'; }

// Parse decimal/scientific string, yielding 0 or (neg ? -1 : 1) * digits * 10^exp10.
// digits has leading/trailing zeros removed; exp10 includes trailing-zero shift.
inline void parseDecimalText(const std::string &in, bool &neg, std::string &digits, long long &exp10) {
    std::string t = trim(in);
    if (t.empty()) throw std::invalid_argument("MYRIAD: empty decimal");
    size_t i = 0;
    neg = false;
    if (t[i] == '+' || t[i] == '-') { neg = (t[i] == '-'); i++; }
    if (i >= t.size()) throw std::invalid_argument("MYRIAD: empty decimal");
    size_t epos = std::string::npos;
    for (size_t k = i; k < t.size(); k++) {
        if (t[k] == 'e' || t[k] == 'E') { epos = k; break; }
    }
    std::string mant = (epos == std::string::npos) ? t.substr(i) : t.substr(i, epos - i);
    long long ex = 0;
    if (epos != std::string::npos) {
        std::string es = trim(t.substr(epos + 1));
        if (es.empty()) throw std::invalid_argument("MYRIAD: bad exponent");
        size_t j = 0;
        bool eneg = false;
        if (es[j] == '+' || es[j] == '-') { eneg = (es[j] == '-'); j++; }
        if (j >= es.size()) throw std::invalid_argument("MYRIAD: bad exponent");
        long long val = 0;
        for (; j < es.size(); j++) {
            if (!isDigitChar(es[j])) throw std::invalid_argument("MYRIAD: bad exponent");
            int d = es[j] - '0';
            if (val > (EXP_LIMIT - d) / 10)
                throw std::overflow_error("MYRIAD: decimal exponent too large");
            val = val * 10 + d;
        }
        ex = eneg ? -val : val;
    }
    if (mant.empty()) throw std::invalid_argument("MYRIAD: empty decimal");
    std::string ip, fp;
    bool dot = false, any = false;
    for (size_t k = 0; k < mant.size(); k++) {
        char c = mant[k];
        if (c == '.') {
            if (dot) throw std::invalid_argument("MYRIAD: multiple decimal points");
            dot = true;
            continue;
        }
        if (!isDigitChar(c)) throw std::invalid_argument("MYRIAD: bad decimal");
        any = true;
        if (dot) fp.push_back(c); else ip.push_back(c);
    }
    if (!any) throw std::invalid_argument("MYRIAD: bad decimal");
    long long frac = (long long)fp.size();
    digits = ip + fp;
    size_t start = 0;
    while (start < digits.size() && digits[start] == '0') start++;
    if (start == digits.size()) { neg = false; digits = "0"; exp10 = 0; return; }
    digits.erase(0, start);
    size_t tz = 0;
    while (tz < digits.size() && digits[digits.size() - 1 - tz] == '0') tz++;
    if (tz) digits.erase(digits.size() - tz);
    long long v = ex - frac;
    if (v > EXP_LIMIT || v < -EXP_LIMIT) throw std::overflow_error("MYRIAD: decimal exponent too large");
    exp10 = checkedExp(v, (long long)tz);
}

inline unsigned decimalMod10(const BigInt &x) {
    if (x.isZero()) return 0;
    // modSmall uses the cached reciprocal/Montgomery small-mod path; avoids one 64-bit
    // remainder per limb (previously two %10 operations per limb).
    return (unsigned)modSmall(x, 10);
}

// Divide the magnitude of q in place by D, returning the remainder.
// Even divisors are split into 2^t * odd: one right-shift pass plus the Montgomery-style
// single-limb odd divisor pass (myriad_divrem1_odd), avoiding 128/64 constant-division
// library calls per limb and avoiding quotient/remainder allocations.
inline void divSmallAbsInPlace(BigInt &q, uint64_t D, uint64_t &rem) {
    size_t n = q.d.size();
    if (n == 0) { rem = 0; return; }
    if (D == 1) { rem = 0; return; }
    unsigned t = (unsigned)__builtin_ctzll(D);
    uint64_t mo = D >> t;
    if (t == 0) {
        myriad_divrem1_odd(q.d.data(), q.d.data(), n, D, rem);
        q.norm();
        return;
    }
    uint64_t mask = (1ULL << t) - 1ULL;
    uint64_t low = q.d[0] & mask;
    for (size_t i = 0; i < n; i++) {
        uint64_t v = q.d[i] >> t;
        if (i + 1 < n) v |= q.d[i + 1] << (64 - t);
        q.d[i] = v;
    }
    while (n > 0 && q.d[n - 1] == 0) n--;
    q.d.resize(n);
    if (n == 0) { q.neg = false; rem = low; return; }
    if (mo == 1) { rem = low; q.norm(); return; }
    uint64_t r = 0;
    myriad_divrem1_odd(q.d.data(), q.d.data(), n, mo, r);
    q.norm();
    rem = (r << t) | low;
}
template<uint64_t D>
inline uint64_t divSmallAbsConst(BigInt &q) {
    uint64_t rem = 0;
    divSmallAbsInPlace(q, D, rem);
    return rem;
}

inline uint64_t pow10U64Small(int k) {
    static const uint64_t t[19] = {
        1ULL,
        10ULL,
        100ULL,
        1000ULL,
        10000ULL,
        100000ULL,
        1000000ULL,
        10000000ULL,
        100000000ULL,
        1000000000ULL,
        10000000000ULL,
        100000000000ULL,
        1000000000000ULL,
        10000000000000ULL,
        100000000000000ULL,
        1000000000000000ULL,
        10000000000000000ULL,
        100000000000000000ULL,
        1000000000000000000ULL
    };
    return t[k];
}

inline uint64_t divPow10SmallInPlace(BigInt &q, int k) {
    switch (k) {
        case 1:  return divSmallAbsConst<10ULL>(q);
        case 2:  return divSmallAbsConst<100ULL>(q);
        case 3:  return divSmallAbsConst<1000ULL>(q);
        case 4:  return divSmallAbsConst<10000ULL>(q);
        case 5:  return divSmallAbsConst<100000ULL>(q);
        case 6:  return divSmallAbsConst<1000000ULL>(q);
        case 7:  return divSmallAbsConst<10000000ULL>(q);
        case 8:  return divSmallAbsConst<100000000ULL>(q);
        case 9:  return divSmallAbsConst<1000000000ULL>(q);
        case 10: return divSmallAbsConst<10000000000ULL>(q);
        case 11: return divSmallAbsConst<100000000000ULL>(q);
        case 12: return divSmallAbsConst<1000000000000ULL>(q);
        case 13: return divSmallAbsConst<10000000000000ULL>(q);
        case 14: return divSmallAbsConst<100000000000000ULL>(q);
        case 15: return divSmallAbsConst<1000000000000000ULL>(q);
        case 16: return divSmallAbsConst<10000000000000000ULL>(q);
        case 17: return divSmallAbsConst<100000000000000000ULL>(q);
        case 18: return divSmallAbsConst<1000000000000000000ULL>(q);
        default: return 0;
    }
}

inline void stripTrailingZeros(BigInt &m, long long &e) {
    if (m.isZero()) { e = 0; return; }
    if (modSmall(m, 10) != 0) return;
    long long d = (long long)digitCount(m);
        // Exact power of ten (e.g. 999...9 + 1 or 10^p): avoid all per-digit divisions.
    if (d >= 2) {
        const BigInt &p10 = (d - 1 <= 2048)
            ? pow10Ref(d - 1)
            : pow10LargeRef(d - 1);
        if (cmpMagnitudePos(m, p10) == 0) {
            long long ne = checkedExp(e, d - 1);
            m.d.assign(1, 1);
            e = ne;
            return;
        }
    }
        // Near the exponent limit, keep a backup so a checkedExp overflow leaves m untouched.
    bool nearLimit = (e > EXP_LIMIT - d);
    BigInt backup;
    if (nearLimit) backup = m;
    size_t z = 0;
        // Strip 18 decimal zeros per pass across limbs in place (10^18 < 2^60, so modSmall uses
        // its cached fast path); avoids allocating a quotient/remainder BigInt per stripped zero.
    static const uint64_t CHUNK = 1000000000000000000ULL;
    while (modSmall(m, CHUNK) == 0) {
        divSmallAbsConst<CHUNK>(m);
        z += 18;
        if (m.isZero()) break;
    }
    while (modSmall(m, 10) == 0) {
        divSmallAbsConst<10ULL>(m);
        z++;
        if (m.isZero()) break;
    }
    if (z) {
        try {
            e = checkedExp(e, (long long)z);
        } catch (...) {
            if (nearLimit) m = std::move(backup);
            throw;
        }
    }
}

// Round m * 10^e to p significant decimal digits.
// tieDown=false: half away from zero; tieDown=true: half toward zero.
inline void roundSig(BigInt &m, long long &e, int p, bool tieDown) {
    if (p < 1) throw std::invalid_argument("MYRIAD: precision must be >= 1");
    if (m.isZero()) { e = 0; return; }
    long long d = (long long)digitCount(m);
    if (d > (long long)p) {
        long long drop = d - (long long)p;
        if (drop <= 18) {
                // Small drops (especially drop=1 on add/sub carry) divide in place by a constant
                // 10^drop; avoids full BigInt divmod plus temporary quotient/remainder allocations.
            long long ne = checkedExp(e, drop);
            uint64_t rem = divPow10SmallInPlace(m, (int)drop);
            uint64_t half = pow10U64Small((int)drop) / 2ULL;
            if (rem > half || (rem == half && !tieDown)) m.addSmallInPlace(1);
            e = ne;
        } else if (drop >= 64) {
                // Large decimal drop: divide by 10^drop = 2^drop * 5^drop. The shifted numerator
                // (a >> drop bits) divided by 5^drop has the same quotient while the divisor is
                // ~31% smaller. Rounding is decided from r5 vs floor(5^drop/2) and the low bits.
            long long ne = checkedExp(e, drop);
            bool ng = m.isNeg();
            bool cbit = bigintBitAt(m, drop - 1);
            BigInt aH = absVal(m);
            aH.shrBitsInPlace((size_t)drop);
            const Pow5Split &sp = pow5SplitRef(drop);
            BigInt q, r5;
            divmod(aH, sp.p5, q, r5);
            int c = cmp(r5, sp.half);
            bool up = false;
            if (c > 0) up = true;
            else if (c == 0 && cbit) {
                if (tieDown) {
                    bool exactTie = bigintLowerBitsZero(m, drop - 1);
                    up = !exactTie;
                } else {
                    up = true;
                }
            }
            if (up) q.addSmallInPlace(1);
            if (ng && !q.isZero()) q.neg = true;
            m = std::move(q);
            e = ne;
        } else {
            bool ng = m.isNeg();
            BigInt a = absVal(m);
            BigInt p10 = pow10(drop);
            BigInt q, r;
            divmod(a, p10, q, r);
            BigInt twice = add(r, r);
            int c = cmp(twice, p10);
            long long ne = checkedExp(e, drop);
            if (c > 0 || (c == 0 && !tieDown)) q.addSmallInPlace(1);
            if (ng && !q.isZero()) q.neg = true;
            m = std::move(q);
            e = ne;
        }
    }
    stripTrailingZeros(m, e);
}

// Signed integer division returning quotient rounded to p significant digits (half away from zero),
// result value = return value * 10^expAdj.
inline BigInt divSigToPrec(const BigInt &ma, const BigInt &mb, int p, long long &expAdj) {
    if (mb.isZero()) throw std::runtime_error("MYRIAD: division by zero");
    if (p < 1) throw std::invalid_argument("MYRIAD: precision must be >= 1");
    if (ma.isZero()) { expAdj = 0; return BigInt(); }
    bool ng = (ma.isNeg() != mb.isNeg());
    BigInt A = absVal(ma), B = absVal(mb);
    long long da = (long long)digitCount(A), db = (long long)digitCount(B);
    long long shift = (long long)p + 2 + db - da;
    if (shift < 0) shift = 0;
    if (shift > POW10_LIMIT) throw std::overflow_error("MYRIAD: precision too large");
    BigInt N = shift ? mul(A, pow10(shift)) : A;
    BigInt q, r;
    divmod(N, B, q, r);
    long long adj = -shift;
    long long qd = (long long)digitCount(q);
    if (qd > (long long)p) {
        long long drop = qd - (long long)p;
        BigInt p10 = pow10(drop);
        BigInt high, low;
        divmod(q, p10, high, low);
        q = high;
        BigInt remNum = add(mul(low, B), r);
        BigInt twice = add(remNum, remNum);
        BigInt den = mul(B, p10);
        if (cmp(twice, den) >= 0) q.addSmallInPlace(1);
        adj = checkedExp(adj, drop);
    }
    expAdj = adj;
    if (ng && !q.isZero()) q = negate(q);
    return q;
}

inline void addAbsInPlace(BigInt &t, const BigInt &r) {
    size_t rn = r.d.size();
    if (!rn) return;
    if (t.d.size() < rn) t.d.resize(rn, 0);
    uint64_t carry = 0;
    size_t tn = t.d.size();
    for (size_t i = 0; i < tn; i++) {
        unsigned __int128 s = (unsigned __int128)t.d[i] + (i < rn ? r.d[i] : 0) + carry;
        t.d[i] = (uint64_t)s;
        carry = (uint64_t)(s >> 64);
        if (!carry && i >= rn) break;
    }
    if (carry) t.d.push_back(carry);
}
// BigFloat-specific: when |ma| and |mb| both have <= p significant digits, use one decimal
// guard digit: shift = p+1+db-da, Q = floor(A*10^shift/B) has p+1 or p+2 digits. For
// x=(A/B)*10^shift, rounding to p significant digits (half away from zero) depends only on
// the dropped low digits of Q: drop=1 compares Q%10 with 5, drop=2 compares Q%100 with 50
// (when the dropped part is exactly half, x>=Q and half-away still rounds up). Therefore the
// exact remainder is unnecessary and quotient-only approximate division (preinverse BZ path)
// can be used when its guard limb is safe; otherwise fall back to exact divmod.
inline BigInt divSigToPrecBF(const BigInt &ma, const BigInt &mb, int p, long long &expAdj) {
    if (mb.isZero()) throw std::runtime_error("MYRIAD: division by zero");
    if (p < 1) throw std::invalid_argument("MYRIAD: precision must be >= 1");
    if (ma.isZero()) { expAdj = 0; return BigInt(); }
    bool ng = (ma.isNeg() != mb.isNeg());
    BigInt A = absVal(ma), B = absVal(mb);
    long long da = (long long)digitCount(A), db = (long long)digitCount(B);
    if (da > (long long)p || db > (long long)p) return divSigToPrec(ma, mb, p, expAdj);
    long long shift = (long long)p + 1 + db - da;
    if (shift > POW10_LIMIT) throw std::overflow_error("MYRIAD: precision too large");
    BigInt N = shift ? mul(A, pow10(shift)) : A;
    BigInt q;
    bool approx = false;
    if (B.d.size() > 48 && N.d.size() >= B.d.size() && N.d.size() <= 2 * B.d.size()) {
        GjVec qv;
        if (gjdiv::divVecApprox(N.d, B.d, qv)) {
            q.d.swap(qv);
            q.neg = false;
            q.norm();
            approx = true;
        }
    }
    if (!approx) {
        BigInt r;
        divmod(N, B, q, r);
    }
    long long qd = (long long)digitCount(q);
    long long drop = qd - (long long)p;
    if (drop != 1 && drop != 2) return divSigToPrec(ma, mb, p, expAdj);
    if (drop == 1) {
        uint64_t low = divSmallAbsConst<10>(q);
        if (low >= 5ULL) q.addSmallInPlace(1);
    } else {
        uint64_t low = divSmallAbsConst<100>(q);
        if (low >= 50ULL) q.addSmallInPlace(1);
    }
    expAdj = drop - shift;
    if (ng && !q.isZero()) q.neg = true;
    return q;
}

// ------------------------------------------------------------
//  BigFloat decimal chunk fast path (prec <= 200)
//    - significant digits cached in fixed-capacity base 10^8 chunks (DC_MAX=56);
//    - add, sub, mul and small-precision division run on chunks; result grouped by 10^16
//      and written back to BigInt via Horner;
//    - above 200 digits, huge exponent difference or unmet conditions fall back to generic
//      BigInt path; public semantics and rounding rules unchanged.
// ------------------------------------------------------------
// Fixed-capacity decimal chunk utility: base 10^8 for BigFloat small-precision fast path.
namespace gjbfdec {
const int DC_MAX = MYRIAD_BFDEC_DC_MAX;
typedef uint32_t dc_t;
const uint64_t DC_BASE = 100000000ULL;
const uint64_t dcP10[8] = {
    1ULL, 10ULL, 100ULL, 1000ULL, 10000ULL, 100000ULL, 1000000ULL, 10000000ULL
};

inline void dcTrim(const dc_t *a, int &n) {
    while (n > 0 && a[n - 1] == 0) n--;
}
inline int dcDigits(const dc_t *a, int n) {
    if (n <= 0) return 0;
    uint32_t x = a[n - 1];
    int d = 0;
    while (x) { d++; x /= 10; }
    return (n - 1) * 8 + d;
}
inline int dcCmp(const dc_t *a, int na, const dc_t *b, int nb) {
    if (na != nb) return na < nb ? -1 : 1;
    for (int i = na; i-- > 0;)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
inline bool dcAdd(const dc_t *a, int na, const dc_t *b, int nb,
                  dc_t *out, int &no) {
    int n = na > nb ? na : nb;
    if (n + 1 > DC_MAX) return false;
    uint64_t carry = 0;
    for (int i = 0; i < n; i++) {
        uint64_t av = i < na ? a[i] : 0, bv = i < nb ? b[i] : 0;
        uint64_t cur = av + bv + carry;
        if (cur >= DC_BASE) { out[i] = (dc_t)(cur - DC_BASE); carry = 1; }
        else { out[i] = (dc_t)cur; carry = 0; }
    }
    no = n;
    if (carry) out[no++] = 1;
    dcTrim(out, no);
    return true;
}
inline bool dcSub(const dc_t *a, int na, const dc_t *b, int nb,
                  dc_t *out, int &no) {
    uint32_t borrow = 0;
    for (int i = 0; i < na; i++) {
        uint64_t av = a[i], bv = i < nb ? b[i] : 0;
        uint64_t sub = bv + borrow;
        if (av < sub) {
            out[i] = (dc_t)(av + DC_BASE - sub);
            borrow = 1;
        } else {
            out[i] = (dc_t)(av - sub);
            borrow = 0;
        }
    }
    no = na;
    dcTrim(out, no);
    return borrow == 0;
}
inline bool dcMul(const dc_t *a, int na, const dc_t *b, int nb,
                  dc_t *out, int &no) {
    if (na + nb > DC_MAX) return false;
        // Diagonal convolution: each output chunk accumulates in registers then normalizes immediately,
        // saving coefficient-array read-modify-write and separate zeroing. Chunk count <= DC_MAX; single coefficient bound
        // DC_MAX*(DC_BASE-1)^2 < 2^63, so uint64_t cannot overflow.
    uint64_t carry = 0;
    int on = 0;
    for (int k = 0; k < na + nb - 1; k++) {
        int i0 = k - (nb - 1); if (i0 < 0) i0 = 0;
        int i1 = k < na - 1 ? k : na - 1;
        uint64_t sum = 0;
        for (int i = i0; i <= i1; i++) sum += (uint64_t)a[i] * b[k - i];
        sum += carry;
        out[on++] = (dc_t)(sum % DC_BASE);
        carry = sum / DC_BASE;
    }
    while (carry) {
        if (on >= DC_MAX) { no = on; return false; }
        out[on++] = (dc_t)(carry % DC_BASE);
        carry /= DC_BASE;
    }
    no = on;
    dcTrim(out, no);
    return true;
}
inline bool dcMulSmallInPlace(dc_t *a, int &n, uint64_t m) {
    uint64_t carry = 0;
    for (int i = 0; i < n; i++) {
        uint64_t cur = (uint64_t)a[i] * m + carry;
        a[i] = (dc_t)(cur % DC_BASE);
        carry = cur / DC_BASE;
    }
    while (carry) {
        if (n >= DC_MAX) return false;
        a[n++] = (dc_t)(carry % DC_BASE);
        carry /= DC_BASE;
    }
    dcTrim(a, n);
    return true;
}
inline bool dcScale10(const dc_t *in, int n, long long diff,
                      dc_t *out, int &no) {
    if (diff < 0) return false;
    if (n <= 0) { no = 0; return true; }
    if (diff == 0) {
        std::memcpy(out, in, (size_t)n * sizeof(dc_t));
        no = n;
        return true;
    }
    int cs = (int)(diff / 8);
    int r = (int)(diff % 8);
    if (cs < 0 || n + cs + 1 > DC_MAX) return false;
    if (cs) std::memset(out, 0, (size_t)cs * sizeof(dc_t));
    if (r == 0) {
        std::memcpy(out + cs, in, (size_t)n * sizeof(dc_t));
        no = n + cs;
        return true;
    }
    uint64_t carry = 0;
    uint64_t mul = dcP10[r];
    for (int i = 0; i < n; i++) {
        uint64_t cur = (uint64_t)in[i] * mul + carry;
        out[i + cs] = (dc_t)(cur % DC_BASE);
        carry = cur / DC_BASE;
    }
    no = n + cs;
    if (carry) {
        if (no >= DC_MAX) return false;
        out[no++] = (dc_t)carry;
    }
    dcTrim(out, no);
    return true;
}
inline void dcAddOne(dc_t *a, int &n) {
    for (int i = 0; i < n; i++) {
        if ((uint64_t)a[i] + 1 < DC_BASE) { a[i] += 1; return; }
        a[i] = 0;
    }
    if (n < DC_MAX) a[n++] = 1;
}
inline uint64_t dcDivSmallInPlace(dc_t *a, int &n, uint64_t d) {
    uint64_t rem = 0;
    for (int i = n; i-- > 0;) {
        uint64_t cur = rem * DC_BASE + a[i];
        a[i] = (dc_t)(cur / d);
        rem = cur % d;
    }
    dcTrim(a, n);
    return rem;
}
template <uint64_t D>
inline uint64_t dcDivConstInline(dc_t *a, int &n) {
    uint64_t rem = 0;
    for (int i = n; i-- > 0;) {
        uint64_t cur = rem * DC_BASE + a[i];
        a[i] = (dc_t)(cur / D);
        rem = cur % D;
    }
    dcTrim(a, n);
    return rem;
}
inline uint64_t dcDivPow10InPlace(dc_t *a, int &n, int r) {
    switch (r) {
        case 1: return dcDivConstInline<10ULL>(a, n);
        case 2: return dcDivConstInline<100ULL>(a, n);
        case 3: return dcDivConstInline<1000ULL>(a, n);
        case 4: return dcDivConstInline<10000ULL>(a, n);
        case 5: return dcDivConstInline<100000ULL>(a, n);
        case 6: return dcDivConstInline<1000000ULL>(a, n);
        case 7: return dcDivConstInline<10000000ULL>(a, n);
        default: return 0;
    }
}
// Round chunk value a * 10^e to p digits; tieDown=true rounds half toward zero.
inline bool dcRoundToPrec(dc_t *a, int &n, long long &e, int p, bool tieDown) {
    if (p < 1) throw std::invalid_argument("MYRIAD: precision must be >= 1");
    if (n == 0) { e = 0; return true; }
    int D = dcDigits(a, n);
    if (D > p) {
        int drop = D - p;
        int pos = drop - 1;
        int ci = pos / 8, off = pos % 8;
        unsigned digit = (unsigned)((a[ci] / dcP10[off]) % 10ULL);
        bool lowerNZ = false;
        if (tieDown && digit == 5) {
            if (a[ci] % dcP10[off] != 0) lowerNZ = true;
            for (int i = 0; i < ci && !lowerNZ; i++)
                if (a[i] != 0) lowerNZ = true;
        }
        bool roundUp = (digit > 5) || (digit == 5 && (!tieDown || lowerNZ));
        int dq = drop / 8, r = drop % 8;
            // Drop whole base-1e8 chunks first, then divide the surviving chunks by 10^r.
            // Mathematically identical to floor(N / (10^r * BASE^dq)) and avoids dividing
            // chunks that are immediately discarded.
        if (dq) {
            if (dq >= n) n = 0;
            else {
                for (int i = 0; i + dq < n; i++) a[i] = a[i + dq];
                n -= dq;
            }
        }
        if (r && n > 0) dcDivPow10InPlace(a, n, r);
        dcTrim(a, n);
        e = checkedExp(e, drop);
        if (roundUp) dcAddOne(a, n);
    }
    while (n > 0) {
        if (a[0] == 0) {
            for (int i = 0; i + 1 < n; i++) a[i] = a[i + 1];
            n--;
            e = checkedExp(e, 8);
        } else if (a[0] % 10ULL == 0) {
            dcDivPow10InPlace(a, n, 1);
            e = checkedExp(e, 1);
        } else break;
    }
    return true;
}
// Decimal chunk long division (Knuth Algorithm D, base=10^8).
inline bool dcDivMod(const dc_t *u, int n, const dc_t *v, int m,
                     dc_t *Q, int &qn, dc_t *R, int &rn) {
    if (m <= 0) return false;
    if (n <= 0 || n < m) {
        qn = 0; rn = n;
        for (int i = 0; i < n; i++) R[i] = u[i];
        dcTrim(R, rn);
        return true;
    }
    if (m == 1) {
        uint64_t d = v[0];
        uint64_t rem = 0;
        for (int i = n; i-- > 0;) {
            uint64_t cur = rem * DC_BASE + u[i];
            Q[i] = (dc_t)(cur / d);
            rem = cur % d;
        }
        qn = n; dcTrim(Q, qn);
        R[0] = (dc_t)rem; rn = rem ? 1 : 0;
        return true;
    }
    uint64_t f = DC_BASE / ((uint64_t)v[m - 1] + 1);
    if (f == 0) f = 1;
    dc_t V[DC_MAX];
    uint64_t carry = 0;
    for (int i = 0; i < m; i++) {
        uint64_t cur = (uint64_t)v[i] * f + carry;
        V[i] = (dc_t)(cur % DC_BASE);
        carry = cur / DC_BASE;
    }
    if (carry) return false;
    dc_t U[DC_MAX + 2];
    carry = 0;
    for (int i = 0; i < n; i++) {
        uint64_t cur = (uint64_t)u[i] * f + carry;
        U[i] = (dc_t)(cur % DC_BASE);
        carry = cur / DC_BASE;
    }
    U[n] = (dc_t)carry;
    for (int j = n - m; j >= 0; j--) {
        uint64_t num = (uint64_t)U[j + m] * DC_BASE + U[j + m - 1];
        uint64_t qhat = num / V[m - 1];
        uint64_t rhat = num - qhat * V[m - 1];
        if (qhat >= DC_BASE) {
            qhat = DC_BASE - 1;
            rhat = num - qhat * V[m - 1];
        }
        while ((uint64_t)qhat * V[m - 2] > rhat * DC_BASE + U[j + m - 2]) {
            qhat--;
            rhat += V[m - 1];
            if (rhat >= DC_BASE) break;
        }
        uint64_t carryProd = 0;
        uint32_t borrow = 0;
        for (int i = 0; i < m; i++) {
            uint64_t prod = (uint64_t)qhat * V[i] + carryProd;
            uint32_t plow = (uint32_t)(prod % DC_BASE);
            carryProd = prod / DC_BASE;
            uint64_t sub = (uint64_t)plow + borrow;
            if ((uint64_t)U[j + i] < sub) {
                U[j + i] = (dc_t)((uint64_t)U[j + i] + DC_BASE - sub);
                borrow = 1;
            } else {
                U[j + i] = (dc_t)((uint64_t)U[j + i] - sub);
                borrow = 0;
            }
        }
        uint64_t subTop = carryProd + borrow;
        bool neg = (uint64_t)U[j + m] < subTop;
        if (neg) U[j + m] = (dc_t)((uint64_t)U[j + m] + DC_BASE - subTop);
        else U[j + m] = (dc_t)((uint64_t)U[j + m] - subTop);
        Q[j] = (dc_t)qhat;
        if (neg) {
            Q[j]--;
            uint32_t c = 0;
            for (int i = 0; i < m; i++) {
                uint64_t s = (uint64_t)U[j + i] + V[i] + c;
                if (s >= DC_BASE) { U[j + i] = (dc_t)(s - DC_BASE); c = 1; }
                else { U[j + i] = (dc_t)s; c = 0; }
            }
            U[j + m] = (dc_t)(((uint64_t)U[j + m] + c) % DC_BASE);
        }
    }
    qn = n - m + 1;
    dcTrim(Q, qn);
    rn = m;
    for (int i = 0; i < m; i++) R[i] = U[i];
    if (f > 1) dcDivSmallInPlace(R, rn, f);
    dcTrim(R, rn);
    return true;
}
} // namespace gjbfdec

} // namespace gjtypes

class BigFloat;

class BigRat {
public:
    BigInt num, den;

    BigRat() : num(0), den(1) {}
    BigRat(int v) : num(v), den(1) {}
    BigRat(long long v) : num(v), den(1) {}
    BigRat(const BigInt &v) : num(v), den(1) {}
    BigRat(const BigInt &n, const BigInt &d) : num(n), den(d) { normalize(); }
    BigRat(const std::string &s) { parse(s); }
    BigRat(const char *s) { parse(std::string(s ? s : "")); }

    void normalize() {
        if (den.isZero()) throw std::runtime_error("MYRIAD: BigRat zero denominator");
        if (num.isZero()) { den = BigInt(1); return; }
        if (den.isNeg()) { num = negate(num); den = negate(den); }
        BigInt g = gcd(absVal(num), den);
        if (!g.isOne()) { num = div(num, g); den = div(den, g); }
    }

    void parse(const std::string &s) {
        std::string t = gjtypes::trim(s);
        if (t.empty()) throw std::invalid_argument("MYRIAD: empty BigRat");
        size_t slash = t.find('/');
        if (slash != std::string::npos) {
            if (t.find('/', slash + 1) != std::string::npos)
                throw std::invalid_argument("MYRIAD: bad BigRat fraction");
            std::string a = gjtypes::trim(t.substr(0, slash));
            std::string b = gjtypes::trim(t.substr(slash + 1));
            if (a.empty() || b.empty()) throw std::invalid_argument("MYRIAD: bad BigRat fraction");
            num = BigInt(a); den = BigInt(b);
            normalize();
            return;
        }
        bool ng = false;
        std::string digits;
        long long e = 0;
        gjtypes::parseDecimalText(t, ng, digits, e);
        BigInt n(digits);
        if (ng) n = negate(n);
        if (e >= 0) {
            num = mul(n, gjtypes::pow10(e));
            den = BigInt(1);
        } else {
            num = n;
            den = gjtypes::pow10(-e);
        }
        normalize();
    }

    bool isZero() const { return num.isZero(); }
    bool isInt() const { return den.isOne(); }
    int sign() const { return num.isZero() ? 0 : (num.isNeg() ? -1 : 1); }
    BigInt truncToBigInt() const { return isInt() ? num : div(num, den); }
    BigFloat toBigFloat(int prec = 50) const;
    double toDouble() const;
    std::string toDecimal(int prec = 50) const;
    std::string str() const {
        std::string ns = num.toDec();
        if (den.isOne()) return ns;
        return ns + "/" + den.toDec();
    }
};

class BigFloat {
public:
        BigInt sig;        // signed significant digits
        long long exp10;   // value = sig * 10^exp10
        int prec;          // max significant decimal digits
    mutable gjtypes::gjbfdec::dc_t dc[gjtypes::gjbfdec::DC_MAX];
    mutable int dcn = 0;
        // Published cache key (0 = not ready). Key hashes only the magnitude limbs: dc chunks
        // depend exclusively on |sig|, so sign/exponent/precision changes keep the cache valid.
        // Writers fill dc/dcn then release-store the key; hot readers acquire-load and compare
        // calcDecKey(), taking dcMu only on a miss/rebuild.
    mutable std::atomic<uint64_t> dcKeyAtom{0};
        // Decimal chunk cache can be filled by const methods (concurrent reads); mutex serializes
        // cache rebuild/publish. Hot reads are lock-free atomics.
    mutable std::mutex dcMu;

    BigFloat() : sig(0), exp10(0), prec(50) {}
    BigFloat(int v, int p = 50) : sig((long long)v), exp10(0), prec(p) { normalize(); }
    BigFloat(long long v, int p = 50) : sig(v), exp10(0), prec(p) { normalize(); }
    BigFloat(const BigInt &v, int p = 50) : sig(v), exp10(0), prec(p) { normalize(); }
    BigFloat(const BigRat &r, int p = 50);
    BigFloat(const std::string &s, int p = 50) : sig(0), exp10(0), prec(p) { parse(s); }
    BigFloat(const char *s, int p = 50) : sig(0), exp10(0), prec(p) { parse(std::string(s ? s : "")); }
        // Mutex is non-copyable/non-movable: copy/move copies values and preserves the immutable
        // magnitude cache when it is already published (avoids rebuilding it after neg/sub/copy).
    BigFloat(const BigFloat &o) : sig(o.sig), exp10(o.exp10), prec(o.prec) { copyCacheFrom(o); }
    BigFloat(BigFloat &&o) : sig(std::move(o.sig)), exp10(o.exp10), prec(o.prec) { stealCacheFrom(o); }
    BigFloat &operator=(const BigFloat &o) {
        if (this == &o) return *this;
        sig = o.sig; exp10 = o.exp10; prec = o.prec; copyCacheFrom(o); return *this;
    }
    BigFloat &operator=(BigFloat &&o) {
        if (this == &o) return *this;
        sig = std::move(o.sig); exp10 = o.exp10; prec = o.prec; stealCacheFrom(o); return *this;
    }

    static BigFloat zero(int p = 50) { return BigFloat(BigInt(0), p); }
    static BigFloat one(int p = 50) { return BigFloat(BigInt(1), p); }

    void parse(const std::string &s) {
        if (prec < 1) throw std::invalid_argument("MYRIAD: BigFloat precision must be >= 1");
        bool ng = false;
        std::string digits;
        long long e = 0;
        gjtypes::parseDecimalText(s, ng, digits, e);
        sig = BigInt(digits);
        if (ng) sig = negate(sig);
        exp10 = e;
        normalize();
    }
    void normalize() {
        if (prec < 1) throw std::invalid_argument("MYRIAD: BigFloat precision must be >= 1");
            // Do not clear the published key here: if normalization leaves |sig| unchanged (e.g.
            // a+0 or sign/precision-only edits), the magnitude cache remains valid; if |sig|
            // changes, the old key no longer matches calcDecKey() and ensureDecCache rebuilds.
        gjtypes::roundSig(sig, exp10, prec, false);
    }
    void setPrecision(int p) {
        if (p < 1) throw std::invalid_argument("MYRIAD: BigFloat precision must be >= 1");
        prec = p;
        normalize();
    }
    int precision() const { return prec; }
uint64_t calcDecKey() const {
        uint64_t h = 1469598103934665603ULL;
        for (size_t i = 0; i < sig.d.size(); i++) {
            h ^= sig.d[i];
            h *= 1099511628211ULL;
        }
        h ^= (uint64_t)sig.d.size(); h *= 1099511628211ULL;
        return h ? h : 1ULL;
    }
    void copyCacheFrom(const BigFloat &o) {
        uint64_t k = o.dcKeyAtom.load(std::memory_order_acquire);
        if (k == 0) {
            dcKeyAtom.store(0, std::memory_order_relaxed);
            return;
        }
        dcn = o.dcn;
        if (dcn > 0)
            std::memcpy(dc, o.dc, (size_t)dcn * sizeof(gjtypes::gjbfdec::dc_t));
        dcKeyAtom.store(k, std::memory_order_release);
    }
    void stealCacheFrom(BigFloat &o) {
        uint64_t k = o.dcKeyAtom.load(std::memory_order_relaxed);
        if (k != 0) {
            dcn = o.dcn;
            if (dcn > 0)
                std::memcpy(dc, o.dc, (size_t)dcn * sizeof(gjtypes::gjbfdec::dc_t));
            dcKeyAtom.store(k, std::memory_order_release);
        } else {
            dcKeyAtom.store(0, std::memory_order_relaxed);
        }
        o.dcKeyAtom.store(0, std::memory_order_relaxed);
    }
    bool buildDecCache() const {
        if (prec < 1 || prec > ::myriad::tuning::bfdecPrecMax()) return false;
        if (sig.isZero()) { dcn = 0; return true; }
        GjVec tmp = sig.d;
        int n = 0;
        while (!tmp.empty()) {
            if (n >= gjtypes::gjbfdec::DC_MAX) { dcn = 0; return false; }
            uint64_t rem = 0;
            for (size_t i = tmp.size(); i-- > 0;) {
                unsigned __int128 cur = ((unsigned __int128)rem << 64) | tmp[i];
                tmp[i] = (uint64_t)(cur / gjtypes::gjbfdec::DC_BASE);
                rem = (uint64_t)(cur % gjtypes::gjbfdec::DC_BASE);
            }
            while (!tmp.empty() && tmp.back() == 0) tmp.pop_back();
            dc[n++] = (gjtypes::gjbfdec::dc_t)rem;
        }
        dcn = n;
        return true;
    }
    bool ensureDecCache() const {
        if (prec < 1 || prec > ::myriad::tuning::bfdecPrecMax()) return false;
        uint64_t k = calcDecKey();
        if (dcKeyAtom.load(std::memory_order_acquire) == k) return true;
        std::lock_guard<std::mutex> lk(dcMu);
        k = calcDecKey();
        if (dcKeyAtom.load(std::memory_order_relaxed) == k) return true;
        dcKeyAtom.store(0, std::memory_order_relaxed);
        if (!buildDecCache()) { dcn = 0; return false; }
        dcKeyAtom.store(k, std::memory_order_release);
        return true;
    }
    void setFromDecChunks(const gjtypes::gjbfdec::dc_t *a, int n, bool ng, long long e) {
        exp10 = 0;
        dcn = 0;
        sig.d.clear();
        sig.neg = false;
        if (n <= 0) {
            dcKeyAtom.store(calcDecKey(), std::memory_order_release);
            return;
        }
                // One u64 word per 16 decimal digits; Horner builds binary significant digits from high to low.
                // Merge multiply by 10^16 and add low word into one limb scan, avoiding two passes per word.
        sig.d.reserve((size_t)(n / 2 + 3));
        const uint64_t HORNER = 10000000000000000ULL;
        int i = n - 1;
        if (n % 2 == 1) {
            uint64_t w = a[i];
            if (w) sig.d.push_back(w);
            i--;
        } else {
            uint64_t w = (uint64_t)a[i] * gjtypes::gjbfdec::DC_BASE + a[i - 1];
            if (w) sig.d.push_back(w);
            i -= 2;
        }
        for (; i >= 1; i -= 2) {
            uint64_t word = (uint64_t)a[i] * gjtypes::gjbfdec::DC_BASE + a[i - 1];
            uint64_t carry = word;
            for (size_t k = 0; k < sig.d.size(); k++) {
                unsigned __int128 cur = (unsigned __int128)sig.d[k] * HORNER + carry;
                sig.d[k] = (uint64_t)cur;
                carry = (uint64_t)(cur >> 64);
            }
            if (carry) sig.d.push_back(carry);
        }
        if (ng && !sig.isZero()) sig.neg = true;
        exp10 = e;
        std::memcpy(dc, a, (size_t)n * sizeof(gjtypes::gjbfdec::dc_t));
        dcn = n;
        dcKeyAtom.store(calcDecKey(), std::memory_order_release);
    }
    bool fastAdd(const BigFloat &b, int p, BigFloat &r, bool flipB = false) const {
        size_t cap = flipB ? ::myriad::tuning::bfdecSubPrecMax() : ::myriad::tuning::bfdecAddPrecMax();
        if (prec > ::myriad::tuning::bfdecPrecMax() || b.prec > ::myriad::tuning::bfdecPrecMax() || p > cap) return false;
        if (!ensureDecCache() || !b.ensureDecCache()) return false;
        gjtypes::gjbfdec::dc_t A[gjtypes::gjbfdec::DC_MAX], C[gjtypes::gjbfdec::DC_MAX];
        int na = 0, nb = 0, nc = 0;
        long long ea = exp10, eb = b.exp10;
        long long diff = ea >= eb ? ea - eb : eb - ea;
        if (diff > ::myriad::tuning::bfdecExpDiffMax()) return false;
                // Equal exponents: both blocks reference cache directly; otherwise scale only the smaller exponent side.
        const gjtypes::gjbfdec::dc_t *pa = dc, *pb = b.dc;
        if (ea >= eb) {
            na = dcn; nb = b.dcn;
            if (diff && !gjtypes::gjbfdec::dcScale10(dc, dcn, diff, A, na)) return false;
            pa = diff ? A : dc;
        } else {
            na = dcn; nb = b.dcn;
            if (!gjtypes::gjbfdec::dcScale10(b.dc, b.dcn, diff, A, nb)) return false;
            pb = A;
        }
        bool negA = sig.neg, negB = (b.sig.neg != flipB);
        bool negR = false;
        if (negA == negB) {
            if (!gjtypes::gjbfdec::dcAdd(pa, na, pb, nb, C, nc)) return false;
            negR = negA;
        } else {
            int c = gjtypes::gjbfdec::dcCmp(pa, na, pb, nb);
            if (c == 0) {
                r.prec = p;
                r.setFromDecChunks(C, 0, false, 0);
                return true;
            }
            if (c > 0) {
                if (!gjtypes::gjbfdec::dcSub(pa, na, pb, nb, C, nc)) return false;
                negR = negA;
            } else {
                if (!gjtypes::gjbfdec::dcSub(pb, nb, pa, na, C, nc)) return false;
                negR = negB;
            }
        }
        long long e = ea < eb ? ea : eb;
        if (!gjtypes::gjbfdec::dcRoundToPrec(C, nc, e, p, false)) return false;
        r.prec = p;
        r.setFromDecChunks(C, nc, negR, e);
        return true;
    }
    bool fastMul(const BigFloat &b, int p, BigFloat &r) const {
        if (prec > ::myriad::tuning::bfdecPrecMax() || b.prec > ::myriad::tuning::bfdecPrecMax() || p > ::myriad::tuning::bfdecMulPrecMax()) return false;
        if (!ensureDecCache() || !b.ensureDecCache()) return false;
        gjtypes::gjbfdec::dc_t C[gjtypes::gjbfdec::DC_MAX]; int nc = 0;
        if (!gjtypes::gjbfdec::dcMul(dc, dcn, b.dc, b.dcn, C, nc)) return false;
        long long e = gjtypes::checkedExp(exp10, b.exp10);
        bool ng = (sig.neg != b.sig.neg);
        if (!gjtypes::gjbfdec::dcRoundToPrec(C, nc, e, p, false)) return false;
        r.prec = p;
        r.setFromDecChunks(C, nc, ng, e);
        return true;
    }
    bool fastDiv(const BigFloat &b, int p, BigFloat &r) const {
        if (prec > ::myriad::tuning::bfdecPrecMax() || b.prec > ::myriad::tuning::bfdecPrecMax() || p > ::myriad::tuning::bfdecDivPrecMax()) return false;
        if (!ensureDecCache() || !b.ensureDecCache()) return false;
        if (dcn == 0 || b.dcn == 0) return false;
        int da = gjtypes::gjbfdec::dcDigits(dc, dcn), db = gjtypes::gjbfdec::dcDigits(b.dc, b.dcn);
        long long shift = (long long)p + 2 + db - da;
        if (shift < 0) shift = 0;
        gjtypes::gjbfdec::dc_t N[gjtypes::gjbfdec::DC_MAX]; int nn = 0;
        if (!gjtypes::gjbfdec::dcScale10(dc, dcn, shift, N, nn)) return false;
        gjtypes::gjbfdec::dc_t Q[gjtypes::gjbfdec::DC_MAX], R[gjtypes::gjbfdec::DC_MAX];
        int qn = 0, rn = 0;
        if (!gjtypes::gjbfdec::dcDivMod(N, nn, b.dc, b.dcn, Q, qn, R, rn)) return false;
        if (qn == 0) return false;
        int qd = gjtypes::gjbfdec::dcDigits(Q, qn);
        long long drop = (long long)qd - p;
        if (drop < 1 || drop > 7) return false;
        uint64_t low = gjtypes::gjbfdec::dcDivPow10InPlace(Q, qn, (int)drop);
        gjtypes::gjbfdec::dc_t T[gjtypes::gjbfdec::DC_MAX], T2[gjtypes::gjbfdec::DC_MAX], TH[gjtypes::gjbfdec::DC_MAX];
        int nt = b.dcn;
        std::memcpy(T, b.dc, (size_t)nt * sizeof(gjtypes::gjbfdec::dc_t));
        if (!gjtypes::gjbfdec::dcMulSmallInPlace(T, nt, low)) return false;
        if (rn > 0) {
            gjtypes::gjbfdec::dc_t S[gjtypes::gjbfdec::DC_MAX]; int ns = 0;
            if (!gjtypes::gjbfdec::dcAdd(T, nt, R, rn, S, ns)) return false;
            nt = ns; std::memcpy(T, S, (size_t)ns * sizeof(gjtypes::gjbfdec::dc_t));
        }
        int nt2 = nt;
        std::memcpy(T2, T, (size_t)nt * sizeof(gjtypes::gjbfdec::dc_t));
        if (!gjtypes::gjbfdec::dcMulSmallInPlace(T2, nt2, 2)) return false;
        int nth = b.dcn;
        std::memcpy(TH, b.dc, (size_t)nth * sizeof(gjtypes::gjbfdec::dc_t));
        if (!gjtypes::gjbfdec::dcMulSmallInPlace(TH, nth, gjtypes::gjbfdec::dcP10[(int)drop])) return false;
        if (gjtypes::gjbfdec::dcCmp(T2, nt2, TH, nth) >= 0) gjtypes::gjbfdec::dcAddOne(Q, qn);
        long long adj = drop - shift;
        long long e = gjtypes::checkedExp(gjtypes::checkedExp(exp10, gjtypes::negExp(b.exp10)), adj);
        bool ng = (sig.neg != b.sig.neg);
        if (!gjtypes::gjbfdec::dcRoundToPrec(Q, qn, e, p, false)) return false;
        r.prec = p;
        r.setFromDecChunks(Q, qn, ng, e);
        return true;
    }
    bool isZero() const { return sig.isZero(); }
    bool isNeg() const { return sig.isNeg(); }
    int sign() const { return sig.isZero() ? 0 : (sig.isNeg() ? -1 : 1); }

    std::string toScientific() const {
        if (sig.isZero()) return "0";
        std::string s = sig.toDec();
        bool ng = !s.empty() && s[0] == '-';
        std::string d = ng ? s.substr(1) : s;
        std::string mant;
        if (d.size() <= 1) mant = d;
        else mant = d.substr(0, 1) + "." + d.substr(1);
        long long e = gjtypes::checkedExp(exp10, (long long)d.size() - 1);
        bool eneg = e < 0;
        unsigned long long ae = eneg ? (unsigned long long)(-e) : (unsigned long long)e;
        return std::string(ng ? "-" : "") + mant + (eneg ? "e-" : "e+") + std::to_string(ae);
    }

    std::string str() const {
        if (sig.isZero()) return "0";
        std::string s = sig.toDec();
        bool ng = !s.empty() && s[0] == '-';
        std::string d = ng ? s.substr(1) : s;
        if (exp10 >= 0) {
            if (exp10 > gjtypes::STR_SCI_LIMIT) return toScientific();
            d.append((size_t)exp10, '0');
            return ng ? "-" + d : d;
        }
        long long k = -exp10;
        if (k > gjtypes::STR_SCI_FRAC_LIMIT) return toScientific();
        long long point = (long long)d.size() - k;
        std::string out;
        if (point <= 0) out = "0." + std::string((size_t)(-point), '0') + d;
        else out = d.substr(0, (size_t)point) + "." + d.substr((size_t)point);
        return ng ? "-" + out : out;
    }
    std::string toDecimal() const { return str(); }
    double toDouble() const {
        return (double)std::strtold(toScientific().c_str(), nullptr);
    }

    BigInt truncToBigInt() const {
        if (sig.isZero()) return BigInt();
        if (exp10 >= 0) {
            if (exp10 > gjtypes::POW10_LIMIT)
                throw std::overflow_error("MYRIAD: BigFloat exponent too large for integer");
            return mul(sig, gjtypes::pow10(exp10));
        }
        long long k = -exp10;
        if ((long long)gjtypes::digitCount(sig) <= k) return BigInt();
        if (k > gjtypes::POW10_LIMIT)
            throw std::overflow_error("MYRIAD: BigFloat exponent too small for integer");
        return div(sig, gjtypes::pow10(k));
    }
    BigInt roundToBigInt() const {
        if (sig.isZero()) return BigInt();
        if (exp10 >= 0) return truncToBigInt();
        long long k = -exp10;
        bool ng = sig.isNeg();
        BigInt a = absVal(sig);
        long long d = (long long)gjtypes::digitCount(a);
                // |x| < 1: judge from first decimal digit whether 0.5 is reached.
        if (d <= k) {
            if (d < k) return BigInt();
            std::string s = a.toDec();
            if (s[0] >= '5') return ng ? BigInt(-1) : BigInt(1);
            return BigInt();
        }
        if (k > gjtypes::POW10_LIMIT)
            throw std::overflow_error("MYRIAD: BigFloat exponent too small for integer rounding");
        BigInt den = gjtypes::pow10(k);
        BigInt twice = add(a, a);
                // floor((2*|sig| + den) / (2*den)): half away from zero.
        BigInt num2 = add(twice, den);
        BigInt den2 = add(den, den);
        BigInt q = div(num2, den2);
        if (q.isZero()) return BigInt();
        return ng ? negate(q) : q;
    }

    BigRat toBigRat() const {
        if (sig.isZero()) return BigRat();
        if (exp10 >= 0) {
            if (exp10 > gjtypes::POW10_LIMIT)
                throw std::overflow_error("MYRIAD: BigFloat exponent too large for BigRat");
            return BigRat(mul(sig, gjtypes::pow10(exp10)), BigInt(1));
        }
        long long k = -exp10;
        if (k > gjtypes::POW10_LIMIT)
            throw std::overflow_error("MYRIAD: BigFloat exponent too small for BigRat");
        return BigRat(sig, gjtypes::pow10(k));
    }
};

inline BigFloat::BigFloat(const BigRat &r, int p) : sig(0), exp10(0), prec(p) {
    if (p < 1) throw std::invalid_argument("MYRIAD: BigFloat precision must be >= 1");
    if (r.num.isZero()) { sig = BigInt(); exp10 = 0; return; }
    long long adj = 0;
    sig = gjtypes::divSigToPrec(r.num, r.den, p, adj);
    exp10 = adj;
    normalize();
}

inline BigFloat BigRat::toBigFloat(int prec) const { return BigFloat(*this, prec); }
inline double BigRat::toDouble() const { return toBigFloat(50).toDouble(); }
inline std::string BigRat::toDecimal(int prec) const { return toBigFloat(prec).str(); }

inline BigRat bigratAdd(const BigRat &a, const BigRat &b) {
    if (a.isZero()) return b;
    if (b.isZero()) return a;
    BigInt g = gcd(a.den, b.den);
    BigInt ad = div(a.den, g), bd = div(b.den, g);
    BigInt n = add(mul(a.num, bd), mul(b.num, ad));
    if (n.isZero()) return BigRat();
    BigInt d = mul(ad, b.den);
        // When a/b and c/d are reduced, common factor of result denominator and new numerator can only come from g.
    BigInt g2 = gcd(absVal(n), g);
    if (!g2.isOne()) { n = div(n, g2); d = div(d, g2); }
    BigRat r;
    r.num = n;
    r.den = d;
    return r;
}
inline BigRat bigratSub(const BigRat &a, const BigRat &b) {
    BigRat nb = b;
    nb.num = negate(nb.num);
    return bigratAdd(a, nb);
}
inline BigRat bigratMul(const BigRat &a, const BigRat &b) {
    if (a.isZero() || b.isZero()) return BigRat();
    BigInt g1 = gcd(absVal(a.num), b.den);
    BigInt g2 = gcd(absVal(b.num), a.den);
    BigInt an = div(a.num, g1), bd = div(b.den, g1);
    BigInt bn = div(b.num, g2), ad = div(a.den, g2);
    BigRat r;
    r.num = mul(an, bn);
    r.den = mul(ad, bd);
    return r;
}
inline BigRat bigratDiv(const BigRat &a, const BigRat &b) {
    if (b.isZero()) throw std::runtime_error("MYRIAD: BigRat division by zero");
    if (a.isZero()) return BigRat();
    BigRat inv;
    inv.num = b.den;
    inv.den = b.num;
    if (inv.den.isNeg()) { inv.num = negate(inv.num); inv.den = negate(inv.den); }
    return bigratMul(a, inv);
}
inline BigRat bigratNeg(const BigRat &a) {
    BigRat r;
    r.num = negate(a.num);
    r.den = a.den;
    return r;
}
inline int bigratCmp(const BigRat &a, const BigRat &b) {
    return cmp(mul(a.num, b.den), mul(b.num, a.den));
}
inline bool operator==(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) == 0; }
inline bool operator!=(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) != 0; }
inline bool operator<(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) < 0; }
inline bool operator<=(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) <= 0; }
inline bool operator>(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) > 0; }
inline bool operator>=(const BigRat &a, const BigRat &b) { return bigratCmp(a, b) >= 0; }
inline BigRat operator+(const BigRat &a, const BigRat &b) { return bigratAdd(a, b); }
inline BigRat operator-(const BigRat &a, const BigRat &b) { return bigratSub(a, b); }
inline BigRat operator*(const BigRat &a, const BigRat &b) { return bigratMul(a, b); }
inline BigRat operator/(const BigRat &a, const BigRat &b) { return bigratDiv(a, b); }
inline BigRat operator-(const BigRat &a) { return bigratNeg(a); }
inline BigRat absBigRat(const BigRat &a) {
    BigRat r = a;
    if (r.num.isNeg()) r.num = negate(r.num);
    return r;
}

inline int cmpAbsBigFloat(const BigFloat &a, const BigFloat &b) {
    if (a.sig.isZero()) return b.sig.isZero() ? 0 : -1;
    if (b.sig.isZero()) return 1;
    BigInt aa = absVal(a.sig), bb = absVal(b.sig);
    long long da = (long long)gjtypes::digitCount(aa), db = (long long)gjtypes::digitCount(bb);
    long long oa = gjtypes::checkedExp(a.exp10, da);
    long long ob = gjtypes::checkedExp(b.exp10, db);
    if (oa != ob) return oa < ob ? -1 : 1;
    if (a.exp10 == b.exp10) return cmp(aa, bb);
    if (a.exp10 > b.exp10) {
        long long diff = a.exp10 - b.exp10;
        if (diff > gjtypes::POW10_LIMIT) throw std::overflow_error("MYRIAD: BigFloat compare exponent too large");
        return cmp(mul(aa, gjtypes::pow10(diff)), bb);
    }
    long long diff = b.exp10 - a.exp10;
    if (diff > gjtypes::POW10_LIMIT) throw std::overflow_error("MYRIAD: BigFloat compare exponent too large");
    return cmp(aa, mul(bb, gjtypes::pow10(diff)));
}

inline int bigfloatCmp(const BigFloat &a, const BigFloat &b) {
    int sa = a.sign(), sb = b.sign();
    if (sa != sb) return sa < sb ? -1 : 1;
    if (sa == 0) return 0;
    int c = cmpAbsBigFloat(a, b);
    return sa < 0 ? -c : c;
}

inline BigFloat bigfloatAdd(const BigFloat &a, const BigFloat &b) {
    int p = a.prec > b.prec ? a.prec : b.prec;
    if (p < 1) p = 1;
    if (a.isZero()) { BigFloat r = b; r.prec = p; r.normalize(); return r; }
    if (b.isZero()) { BigFloat r = a; r.prec = p; r.normalize(); return r; }
    { BigFloat fr; if (a.fastAdd(b, p, fr)) return fr; }
    bool same = (a.sig.isNeg() == b.sig.isNeg());
    if (a.exp10 == b.exp10) {
        BigFloat r;
        r.sig = add(a.sig, b.sig);
        r.exp10 = a.exp10;
        r.prec = p;
        r.normalize();
        return r;
    }
    const BigFloat *hi = &a, *lo = &b;
    if (cmpAbsBigFloat(a, b) < 0) std::swap(hi, lo);
    bool hiNeg = hi->sig.isNeg();
    BigInt mh = absVal(hi->sig), ml = absVal(lo->sig);
    long long eh = hi->exp10, el = lo->exp10;
    long long dh = (long long)gjtypes::digitCount(mh);
    long long dl = (long long)gjtypes::digitCount(ml);
    long long diff = eh >= el ? eh - el : el - eh;
    long long sep = (eh >= el) ? (diff + dh - dl) : (dh - dl - diff);

        // When top digits differ by more than p+8 decimal places, small term cannot affect p-digit rounding.
    if (sep > (long long)p + 8) {
        BigInt rsig = mh;
        long long re = eh;
                bool tieDown = !same; // opposite signs mean hi - lo; exact half falls below half
        gjtypes::roundSig(rsig, re, p, tieDown);
        BigFloat r;
        r.sig = hiNeg ? negate(rsig) : rsig;
        r.exp10 = re;
        r.prec = p;
        return r;
    }

    BigInt sh, sl;
    long long re;
    if (eh >= el) {
        sh = mul(mh, gjtypes::pow10(eh - el));
        sl = ml;
        re = el;
    } else {
        sh = mh;
        sl = mul(ml, gjtypes::pow10(el - eh));
        re = eh;
    }
    BigInt mm = same ? add(sh, sl) : sub(sh, sl);
    BigFloat r;
    if (mm.isZero()) { r.sig = BigInt(); r.exp10 = 0; r.prec = p; return r; }
    r.sig = hiNeg ? negate(mm) : mm;
    r.exp10 = re;
    r.prec = p;
    r.normalize();
    return r;
}

inline BigFloat bigfloatSub(const BigFloat &a, const BigFloat &b) {
    int p = a.prec > b.prec ? a.prec : b.prec;
    if (p < 1) p = 1;
    if (a.isZero()) { BigFloat r = b; r.sig = negate(r.sig); r.prec = p; r.normalize(); return r; }
    if (b.isZero()) { BigFloat r = a; r.prec = p; r.normalize(); return r; }
        // Flip b's sign inside fastAdd without copying b (avoids losing its decimal chunk cache).
    { BigFloat fr; if (a.fastAdd(b, p, fr, true)) return fr; }
    BigFloat nb = b;
    nb.sig = negate(nb.sig);
    return bigfloatAdd(a, nb);
}

inline BigFloat bigfloatMul(const BigFloat &a, const BigFloat &b) {
    int p = a.prec > b.prec ? a.prec : b.prec;
    if (p < 1) p = 1;
    if (a.isZero() || b.isZero()) return BigFloat::zero(p);
    { BigFloat fr; if (a.fastMul(b, p, fr)) return fr; }
    BigFloat r;
    r.sig = mul(a.sig, b.sig);
    r.exp10 = gjtypes::checkedExp(a.exp10, b.exp10);
    r.prec = p;
    r.normalize();
    return r;
}

inline BigFloat bigfloatDiv(const BigFloat &a, const BigFloat &b) {
    int p = a.prec > b.prec ? a.prec : b.prec;
    if (p < 1) p = 1;
    if (b.isZero()) throw std::runtime_error("MYRIAD: BigFloat division by zero");
    if (a.isZero()) return BigFloat::zero(p);
    { BigFloat fr; if (a.fastDiv(b, p, fr)) return fr; }
    long long adj = 0;
    BigInt q = gjtypes::divSigToPrecBF(a.sig, b.sig, p, adj);
    long long e = gjtypes::checkedExp(a.exp10, gjtypes::negExp(b.exp10));
    e = gjtypes::checkedExp(e, adj);
    BigFloat r;
    r.sig = std::move(q);
    r.exp10 = e;
    r.prec = p;
        // divSigToPrecBF already rounded to p digits; only restore normalized "no trailing zeros" form.
    gjtypes::stripTrailingZeros(r.sig, r.exp10);
    return r;
}

inline BigFloat bigfloatNeg(const BigFloat &a) {
    BigFloat r = a;
    r.sig = negate(r.sig);
    return r;
}
inline BigFloat absBigFloat(const BigFloat &a) {
    BigFloat r = a;
    if (r.sig.isNeg()) r.sig = negate(r.sig);
    return r;
}
inline bool operator==(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) == 0; }
inline bool operator!=(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) != 0; }
inline bool operator<(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) < 0; }
inline bool operator<=(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) <= 0; }
inline bool operator>(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) > 0; }
inline bool operator>=(const BigFloat &a, const BigFloat &b) { return bigfloatCmp(a, b) >= 0; }
inline BigFloat operator+(const BigFloat &a, const BigFloat &b) { return bigfloatAdd(a, b); }
inline BigFloat operator-(const BigFloat &a, const BigFloat &b) { return bigfloatSub(a, b); }
inline BigFloat operator*(const BigFloat &a, const BigFloat &b) { return bigfloatMul(a, b); }
inline BigFloat operator/(const BigFloat &a, const BigFloat &b) { return bigfloatDiv(a, b); }
inline BigFloat operator-(const BigFloat &a) { return bigfloatNeg(a); }

using BigFrac = BigRat;
using BigFraction = BigRat;
using BigDec = BigFloat;
using BigDecimal = BigFloat;

inline std::ostream &operator<<(std::ostream &os, const BigRat &x) { return os << x.str(); }
inline std::ostream &operator<<(std::ostream &os, const BigFloat &x) { return os << x.str(); }

inline BigInt ToBigInt(const BigRat &r) { return r.truncToBigInt(); }
inline BigInt ToBigInt(const BigFloat &f) { return f.truncToBigInt(); }
inline BigRat ToBigRat(const BigInt &x) { return BigRat(x); }
inline BigRat ToBigRat(const BigFloat &f) { return f.toBigRat(); }
inline BigFloat ToBigFloat(const BigInt &x, int prec = 50) { return BigFloat(x, prec); }
inline BigFloat ToBigFloat(const BigRat &r, int prec = 50) { return BigFloat(r, prec); }
