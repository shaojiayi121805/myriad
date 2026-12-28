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
inline BigInt pow10Large(long long k) {
    return Pow(BigInt(10), BigInt(k));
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
        BigInt a = x.isNeg() ? negate(x) : x;
        if (cmp(a, pow10Large((long long)d)) >= 0) { d++; continue; }
        if (d > 1 && cmp(a, pow10Large((long long)(d - 1))) < 0) { d--; continue; }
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
    unsigned r = 0;
    for (size_t i = x.d.size(); i-- > 0;)
        r = (unsigned)(((unsigned long long)r * 6ULL + (unsigned long long)(x.d[i] % 10ULL)) % 10ULL);
    return r;
}
inline void stripTrailingZeros(BigInt &m, long long &e) {
    if (m.isZero()) { e = 0; return; }
    if (decimalMod10(m) != 0) return;
    bool ng = m.isNeg();
    BigInt a = absVal(m);
    BigInt ten(10);
    long long z = 0;
    while (!a.isZero()) {
        BigInt q, r;
        divmod(a, ten, q, r);
        if (!r.isZero()) break;
        a = q;
        z++;
    }
    if (!z) return;
    e = checkedExp(e, z);
    m = ng ? negate(a) : a;
}

// Round m * 10^e to p significant decimal digits.
// tieDown=false: half away from zero; tieDown=true: half toward zero.
inline void roundSig(BigInt &m, long long &e, int p, bool tieDown) {
    if (p < 1) throw std::invalid_argument("MYRIAD: precision must be >= 1");
    if (m.isZero()) { e = 0; return; }
    bool ng = m.isNeg();
    BigInt a = absVal(m);
    long long d = (long long)digitCount(a);
    if (d > (long long)p) {
        long long drop = d - (long long)p;
        BigInt p10 = pow10(drop);
        BigInt q, r;
        divmod(a, p10, q, r);
        BigInt twice = add(r, r);
        int c = cmp(twice, p10);
        if (c > 0 || (c == 0 && !tieDown)) q.addSmallInPlace(1);
        e = checkedExp(e, drop);
        a = std::move(q);
    }
    stripTrailingZeros(a, e);
    if (ng) a = negate(a);
    m = std::move(a);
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

template<uint64_t D>
inline uint64_t divSmallAbsConst(BigInt &q) {
    uint64_t rem = 0;
    for (size_t i = q.d.size(); i-- > 0;) {
        unsigned __int128 cur = ((unsigned __int128)rem << 64) | q.d[i];
        q.d[i] = (uint64_t)(cur / D);
        rem = (uint64_t)(cur % D);
    }
    q.norm();
    return rem;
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
// BigFloat-specific: when |ma| and |mb| both have <= p significant digits, trial quotient q has
// p+2 or p+3 digits (shift = p+2+db-da); rounding only handles 1..3 digits, dividing by small
// integers 10/100/1000, avoiding full BigInt division in generic divmod(q, 10^drop).
inline BigInt divSigToPrecBF(const BigInt &ma, const BigInt &mb, int p, long long &expAdj) {
    bool ng = (ma.isNeg() != mb.isNeg());
    BigInt A = absVal(ma), B = absVal(mb);
    long long da = (long long)digitCount(A), db = (long long)digitCount(B);
    long long shift = (long long)p + 2 + db - da;
    if (shift < 0) shift = 0;
    if (shift > POW10_LIMIT) throw std::overflow_error("MYRIAD: precision too large");
    BigInt N = shift ? mul(A, pow10(shift)) : A;
    BigInt q, r;
    divmod(N, B, q, r);
    long long qd = (long long)digitCount(q);
    long long drop = qd - (long long)p;
    if (drop <= 0) {
        expAdj = -shift;
    } else if (drop <= 3) {
        uint64_t low, dsmall;
        if (drop == 1) { low = divSmallAbsConst<10>(q); dsmall = 10; }
        else if (drop == 2) { low = divSmallAbsConst<100>(q); dsmall = 100; }
        else { low = divSmallAbsConst<1000>(q); dsmall = 1000; }
        BigInt t = mulSmall(B, low);
        addAbsInPlace(t, r);
        BigInt twice = mulSmall(t, 2);
        BigInt den = mulSmall(B, dsmall);
        if (cmp(twice, den) >= 0) q.addSmallInPlace(1);
        expAdj = drop - shift;
    } else {
        BigInt p10 = pow10(drop);
        BigInt high, lowBig;
        divmod(q, p10, high, lowBig);
        q = high;
        BigInt remNum = add(mul(lowBig, B), r);
        BigInt twice = add(remNum, remNum);
        BigInt den = mul(B, p10);
        if (cmp(twice, den) >= 0) q.addSmallInPlace(1);
        expAdj = checkedExp(-shift, drop);
    }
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
        if (r) dcDivPow10InPlace(a, n, r);
        if (dq) {
            if (dq >= n) n = 0;
            else {
                for (int i = 0; i + dq < n; i++) a[i] = a[i + dq];
                n -= dq;
                dcTrim(a, n);
            }
        }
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
    mutable uint64_t dcKey = 0;
    mutable bool dcReady = false;
        // Decimal chunk cache can be filled by const methods (concurrent reads); mutex prevents data races on publish/read.
    mutable std::mutex dcMu;

    BigFloat() : sig(0), exp10(0), prec(50) {}
    BigFloat(int v, int p = 50) : sig((long long)v), exp10(0), prec(p) { normalize(); }
    BigFloat(long long v, int p = 50) : sig(v), exp10(0), prec(p) { normalize(); }
    BigFloat(const BigInt &v, int p = 50) : sig(v), exp10(0), prec(p) { normalize(); }
    BigFloat(const BigRat &r, int p = 50);
    BigFloat(const std::string &s, int p = 50) : sig(0), exp10(0), prec(p) { parse(s); }
    BigFloat(const char *s, int p = 50) : sig(0), exp10(0), prec(p) { parse(std::string(s ? s : "")); }
        // Mutex is non-copyable/non-movable: copy/move copies only values; cache cleared and rebuilt on demand.
    BigFloat(const BigFloat &o) : sig(o.sig), exp10(o.exp10), prec(o.prec) { dcReady = false; }
    BigFloat(BigFloat &&o) : sig(std::move(o.sig)), exp10(o.exp10), prec(o.prec) { dcReady = false; }
    BigFloat &operator=(const BigFloat &o) {
        sig = o.sig; exp10 = o.exp10; prec = o.prec; dcReady = false; return *this;
    }
    BigFloat &operator=(BigFloat &&o) {
        sig = std::move(o.sig); exp10 = o.exp10; prec = o.prec; dcReady = false; return *this;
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
        dcReady = false;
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
        h ^= (sig.neg ? 1ULL : 0ULL); h *= 1099511628211ULL;
        h ^= (uint64_t)exp10; h *= 1099511628211ULL;
        h ^= (uint64_t)prec; h *= 1099511628211ULL;
        return h;
    }
    bool buildDecCache() const {
        if (prec < 1 || prec > ::myriad::tuning::bfdecPrecMax()) return false;
        if (sig.isZero()) { dcn = 0; return true; }
        GjVec tmp = sig.d;
        int n = 0;
        while (!tmp.empty()) {
            if (n >= gjtypes::gjbfdec::DC_MAX) return false;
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
        std::lock_guard<std::mutex> lk(dcMu);
        uint64_t k = calcDecKey();
        if (dcReady && dcKey == k) return true;
        if (!buildDecCache()) { dcReady = false; return false; }
        dcKey = k; dcReady = true;
        return true;
    }
    void setFromDecChunks(const gjtypes::gjbfdec::dc_t *a, int n, bool ng, long long e) {
        exp10 = 0;
        dcn = 0;
        sig.d.clear();
        sig.neg = false;
        if (n <= 0) {
            dcKey = calcDecKey(); dcReady = true;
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
        dcKey = calcDecKey(); dcReady = true;
    }
    bool fastAdd(const BigFloat &b, int p, BigFloat &r) const {
        if (prec > ::myriad::tuning::bfdecPrecMax() || b.prec > ::myriad::tuning::bfdecPrecMax() || p > ::myriad::tuning::bfdecPrecMax()) return false;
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
        bool negA = sig.neg, negB = b.sig.neg;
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
        if (prec > ::myriad::tuning::bfdecPrecMax() || b.prec > ::myriad::tuning::bfdecPrecMax() || p > ::myriad::tuning::bfdecPrecMax()) return false;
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
