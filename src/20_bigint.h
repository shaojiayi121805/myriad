// ============================================================
// src/20_bigint.h - BigInt class definition, construction/normalization, decimal helpers, shifts
// ============================================================
// ------------------------------------------------------------
//  BigInt: unsigned magnitude d (little-endian)
// ------------------------------------------------------------
class BigInt;
inline void parallelFor(int total, const std::function<void(int, int)> &f);

namespace gjdec { BigInt parseRecArr(const u64 *ch, int k, bool allowPar = false); }


class BigInt {
public:
    GjVec d;
    bool neg;

    BigInt() : neg(false) {}
    BigInt(u64 v) : neg(false) { if (v) d.push_back(v); }
    BigInt(int v) : neg(false) {
        if (v < 0) { neg = true; u64 u = (u64)(-(i64)v); if (u) d.push_back(u); }
        else if (v) d.push_back((u64)v);
    }
    BigInt(long long v) : neg(false) {
        if (v < 0) { neg = true; u64 u = (u64)(-(v + 1)) + 1ULL; if (u) d.push_back(u); }
        else if (v) d.push_back((u64)v);
    }
#if defined(__LP64__) && !defined(_WIN64)
    BigInt(unsigned long long v) : neg(false) { u64 u = (u64)v; if (u) d.push_back(u); }
#endif
    explicit BigInt(const std::string &s) : neg(false) {
        size_t i = 0;
        if (!s.empty() && (s[0] == '-' || s[0] == '+')) { neg = (s[0] == '-'); i = 1; }
        if (i >= s.size()) throw std::invalid_argument("MYRIAD: empty number");
        if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
            i += 2;
            // direct nibble -> limb packing, O(n)
            struct HexTab {
                unsigned char v[256];
                HexTab() {
                    for (int k = 0; k < 256; k++) v[k] = 0xff;
                    for (int k = 0; k < 10; k++) v['0' + k] = (unsigned char)k;
                    for (int k = 0; k < 6; k++) { v['a' + k] = (unsigned char)(10 + k); v['A' + k] = (unsigned char)(10 + k); }
                }
            };
            static const HexTab ht;
            size_t nd = s.size() - i;
            size_t nl = (nd + 15) >> 4;
            if (nl) {
                d.resize(nl);
                size_t p = s.size();
                size_t li = 0;
                while (p > i) {
                    size_t cnt = p - i; if (cnt > 16) cnt = 16;
                    u64 limb = 0;
                    for (size_t t = 0; t < cnt; t++) {
                        unsigned v = ht.v[(unsigned char)s[p - 1 - t]];
                        if (v > 15) throw std::invalid_argument("MYRIAD: bad hex");
                        limb |= (u64)v << (t * 4);
                    }
                    d[li++] = limb;
                    p -= cnt;
                }
            }
            norm();
            if (isZero()) neg = false;
            return;
        }
        for (size_t k = i; k < s.size(); k++) {
            char c = s[k];
            if (c < '0' || c > '9') throw std::invalid_argument("MYRIAD: bad decimal");
        }
        {   // 19 decimal digits per chunk: 10^19 < 2^64
            const u64 DECCH = 10000000000000000000ULL;
            size_t len = s.size() - i;
            size_t pos = i;
            if (len > 600) {
                // divide and conquer parse: split into 19-digit chunks and merge with pow18 cache
                size_t chunks = (len + 18) / 19;
                int k = 0; while (((size_t)1 << k) < chunks) k++;
                GjVec ch((size_t)1 << k, 0);
                size_t idx = 0;
                size_t p = s.size();
                while (p > i) {
                    size_t q2 = (p - i >= 19) ? p - 19 : i;
                    u64 v = 0;
                    for (size_t t = q2; t < p; t++) v = v * 10 + (u64)(s[t] - '0');
                    ch[idx++] = v;
                    p = q2;
                }
                BigInt tmp = gjdec::parseRecArr(ch.data(), k, true);
                d.swap(tmp.d);
                norm();
                if (isZero()) neg = false;
                return;
            }
            size_t first = len % 19; if (first == 0) first = 19;
            u64 c0 = 0;
            for (size_t k = 0; k < first; k++) c0 = c0 * 10 + (u64)(s[pos + k] - '0');
            pos += first;
            if (c0) d.push_back(c0);
            while (pos < s.size()) {
                u64 ch = 0;
                for (size_t k = 0; k < 19; k++) ch = ch * 10 + (u64)(s[pos + k] - '0');
                pos += 19;
                mulSmallInPlace(DECCH);
                addSmallInPlace(ch);
            }
        }
        norm();
        if (isZero()) neg = false;
    }

    void norm() {
        while (!d.empty() && d.back() == 0) d.pop_back();
        if (d.empty()) neg = false;
    }
    bool isZero() const { return d.empty(); }
    bool isOne() const { return !neg && d.size() == 1 && d[0] == 1; }
    bool isOdd() const { return !d.empty() && (d[0] & 1ULL); }
    bool isEven() const { return d.empty() || !(d[0] & 1ULL); }
    bool isNeg() const { return neg && !d.empty(); }
    size_t bitLength() const {
        if (d.empty()) return 0;
        return (d.size() - 1) * 64 + (size_t)(64 - clz64(d.back()));
    }
    u64 ctz() const {
        if (d.empty()) return 0;
        for (size_t i = 0; i < d.size(); i++) {
            if (d[i]) return i * 64 + (u64)ctz64(d[i]);
        }
        return (u64)d.size() * 64;
    }
    bool getBit(size_t i) const {
        size_t w = i >> 6;
        if (w >= d.size()) return false;
        return ((d[w] >> (i & 63)) & 1ULL) != 0;
    }

    void shlBitsInPlace(size_t s) {
        if (d.empty() || s == 0) return;
        size_t ws = s >> 6; int bs = (int)(s & 63);
        size_t oldn = d.size();
        if (bs == 0) {
            d.resize(oldn + ws);
            if (ws) {
                std::memmove(d.data() + ws, d.data(), oldn * sizeof(u64));
                std::memset(d.data(), 0, ws * sizeof(u64));
            }
        } else {
            d.resize(oldn + ws + 1);
            u64 top = d[oldn - 1];
            d[oldn + ws] = top >> (64 - bs);
            for (size_t i = oldn - 1; i > 0; i--)
                d[i + ws] = (d[i] << bs) | (d[i - 1] >> (64 - bs));
            d[ws] = d[0] << bs;
            if (ws) std::memset(d.data(), 0, ws * sizeof(u64));
            if (d.back() == 0) d.pop_back();
        }
    }
    void shrBitsInPlace(size_t s) {
        if (d.empty() || s == 0) return;
        size_t ws = s >> 6; int bs = (int)(s & 63);
        if (ws >= d.size()) { d.clear(); neg = false; return; }
        size_t newn = d.size() - ws;
        if (bs == 0) {
            if (ws) std::memmove(d.data(), d.data() + ws, newn * sizeof(u64));
            d.resize(newn);
        } else {
            u64 *p = d.data();
            for (size_t i = 0; i + 1 < newn; i++)
                p[i] = (p[i + ws] >> bs) | (p[i + ws + 1] << (64 - bs));
            p[newn - 1] = p[ws + newn - 1] >> bs;
            d.resize(newn);
            if (d.back() == 0) d.pop_back();
            if (d.empty()) neg = false;
        }
    }    void shrOne() {
        u64 carry = 0;
        for (size_t i = d.size(); i-- > 0;) {
            u64 v = d[i];
            d[i] = (v >> 1) | (carry << 63);
            carry = v & 1ULL;
        }
        norm();
    }
    void mulSmallInPlace(u64 m) {
        if (d.empty() || m == 1) return;
        if (m == 0) { d.clear(); neg = false; return; }
        u64 carry = 0;
        for (size_t i = 0; i < d.size(); i++) {
            u128 cur = (u128)d[i] * m + carry;
            d[i] = (u64)cur; carry = (u64)(cur >> 64);
        }
        if (carry) d.push_back(carry);
    }
    void addSmallInPlace(u64 m) {
        if (m == 0) return;
        u128 cur = (u128)m + (d.empty() ? 0 : d[0]);
        if (d.empty()) d.push_back((u64)cur);
        else d[0] = (u64)cur;
        u64 carry = (u64)(cur >> 64);
        size_t i = 1;
        while (carry && i < d.size()) {
            cur = (u128)d[i] + carry;
            d[i] = (u64)cur; carry = (u64)(cur >> 64); i++;
        }
        if (carry) d.push_back(carry);
    }
        // used for non-negative magnitude: *this += b
    void addAbsInPlace(const BigInt &b) {
        size_t na = d.size(), nb = b.d.size();
        if (na == nb) {
            if (na == 0) { neg = false; return; }
#if GJ_WIN64_GNU_ASM
            u64 carry = myriad_add_n_fast(d.data(), d.data(), b.d.data(), na);
#else
            u64 carry = 0;
            for (size_t i = 0; i < na; i++) {
                u128 cur = (u128)d[i] + b.d[i] + carry;
                d[i] = (u64)cur; carry = (u64)(cur >> 64);
            }
#endif
            if (carry) d.push_back(carry);
        } else {
            size_t n = na < nb ? na : nb, m = na < nb ? nb : na;
            if (d.size() < m) d.resize(m, 0);
            u64 carry = 0;
#if GJ_WIN64_GNU_ASM
            if (n) carry = myriad_add_n_fast(d.data(), d.data(), b.d.data(), n);
#else
            for (size_t i = 0; i < n; i++) {
                u128 cur = (u128)d[i] + b.d[i] + carry;
                d[i] = (u64)cur; carry = (u64)(cur >> 64);
            }
#endif
            if (na < nb) { for (size_t i = n; i < m; i++) d[i] = b.d[i]; }
            while (carry && n < m) {
                u64 v = d[n] + carry;
                carry = (v < carry) ? 1 : 0;
                d[n] = v; n++;
            }
            if (carry) d.push_back(1);
        }
        neg = false;
    }
        // used for non-negative magnitude: when *this >= b, *this -= b
    void subAbsInPlace(const BigInt &b) {
        u64 borrow = 0;
        for (size_t i = 0; i < d.size(); i++) {
            u64 av = d[i];
            u64 bv = i < b.d.size() ? b.d[i] : 0;
            u64 t = av - bv;
            u64 b1 = (av < bv);
            u64 t2 = t - borrow;
            u64 b2 = (t < borrow);
            d[i] = t2;
            borrow = b1 | b2;
        }
        norm();
    }
    void subSmallAbsInPlace(u64 v) {
        if (v == 0 || d.empty()) return;
        u64 x = d[0];
        if (x >= v) { d[0] = x - v; norm(); return; }
        d[0] = x - v;
        size_t i = 1, n = d.size();
        while (i + 4 <= n) {
            u64 a0 = d[i], a1 = d[i + 1], a2 = d[i + 2], a3 = d[i + 3];
            if ((a0 | a1 | a2 | a3) != 0) break;
            d[i] = ~0ULL; d[i + 1] = ~0ULL; d[i + 2] = ~0ULL; d[i + 3] = ~0ULL;
            i += 4;
        }
        while (i < n && d[i] == 0) { d[i] = ~0ULL; i++; }
        if (i < n) d[i]--;
        norm();
    }

    std::string toHex() const {
        if (d.empty()) return "0";
        static const char H[17] = "0123456789abcdef";
        u64 top = d.back();
        int nd = (int)((64 - clz64(top) + 3) >> 2);
        size_t total = (neg ? 1 : 0) + (size_t)nd + (d.size() - 1) * 16;
        std::string out;
        out.resize(total);
        char *p = &out[0];
        if (neg) *p++ = '-';
        for (int sh = (nd - 1) * 4; sh >= 0; sh -= 4) *p++ = H[(top >> sh) & 15];
        for (size_t k = d.size() - 1; k-- > 0;) {
            u64 v = d[k];
            for (int j = 0; j < 16; j++) { *p++ = H[(v >> 60) & 15]; v <<= 4; }
        }
        return out;
    }
        std::string toDec() const;      // divide-and-conquer decimal conversion based on divmod
    std::string str() const { return toDec(); }
    friend std::ostream &operator<<(std::ostream &os, const BigInt &x) { return os << x.toDec(); }
    friend bool operator==(const BigInt &a, const BigInt &b) { return a.neg == b.neg && a.d == b.d; }
    friend bool operator!=(const BigInt &a, const BigInt &b) { return !(a == b); }
};

// ------------------------------------------------------------
//  Decimal numeric helpers
// ------------------------------------------------------------
inline int cmpAbs(const BigInt &a, const BigInt &b) {
    if (a.d.size() != b.d.size()) return a.d.size() < b.d.size() ? -1 : 1;
    for (size_t i = a.d.size(); i-- > 0;) {
        if (a.d[i] != b.d[i]) return a.d[i] < b.d[i] ? -1 : 1;
    }
    return 0;
}
inline int cmp(const BigInt &a, const BigInt &b) {
    if (a.neg != b.neg) return a.neg ? -1 : 1;
    int c = cmpAbs(a, b);
    return a.neg ? -c : c;
}
inline BigInt absVal(const BigInt &a) { BigInt r = a; r.neg = false; return r; }
inline BigInt negate(const BigInt &a) { BigInt r = a; if (!r.isZero()) r.neg = !r.neg; return r; }

#if GJ_WIN64_GNU_ASM
extern "C" u64 myriad_add_n(u64 *r, const u64 *a, const u64 *b, size_t n);
extern "C" u64 myriad_sub_n(u64 *r, const u64 *a, const u64 *b, size_t n);
#endif

__attribute__((always_inline)) inline BigInt addAbs(const BigInt &a, const BigInt &b) {
    BigInt r;
    size_t na = a.d.size(), nb = b.d.size();
    if (na == nb) {
        if (na == 0) return r;
        r.d.resize(na + 1); r.d[na] = 0;
#if GJ_WIN64_GNU_ASM
        u64 carry = myriad_add_n_fast(r.d.data(), a.d.data(), b.d.data(), na);
#else
        u64 carry = 0;
        for (size_t i = 0; i < na; i++) {
            u128 cur = (u128)a.d[i] + b.d[i] + carry;
            r.d[i] = (u64)cur; carry = (u64)(cur >> 64);
        }
#endif
        if (carry) r.d[na] = 1; else r.d.pop_back();
                return r;   // preallocate na+1 to eliminate second allocation on carry
    }
    size_t n = na < nb ? na : nb, m = na < nb ? nb : na;
    r.d.resize(m + 1); r.d[m] = 0;
    u64 carry = 0;
#if GJ_WIN64_GNU_ASM
    if (n) carry = myriad_add_n_fast(r.d.data(), a.d.data(), b.d.data(), n);
    else carry = 0;
    const GjVec &lg = (na >= nb) ? a.d : b.d;
    if (m > n) std::memcpy(r.d.data() + n, lg.data() + n, (m - n) * sizeof(u64));
#else
    for (size_t i = 0; i < n; i++) {
        u128 cur = (u128)a.d[i] + b.d[i] + carry;
        r.d[i] = (u64)cur; carry = (u64)(cur >> 64);
    }
    const GjVec &lg = (na >= nb) ? a.d : b.d;
    if (m > n) std::memcpy(r.d.data() + n, lg.data() + n, (m - n) * sizeof(u64));
#endif
    while (carry && n < m) {
        u64 v = r.d[n] + carry;
        carry = (v < carry) ? 1 : 0;
        r.d[n] = v; n++;
    }
    if (carry) r.d[m] = 1; else r.d.pop_back();
        // addition: sum of two positives exceeds either operand (limb-wise add), then norm
    return r;
}
// require |a| >= |b|
__attribute__((always_inline)) inline BigInt subAbs(const BigInt &a, const BigInt &b) {
    BigInt r;
    size_t na = a.d.size(), nb = b.d.size();
    if (na == nb) {
        if (na == 0) return r;
        r.d.resize(na);
#if GJ_WIN64_GNU_ASM
        myriad_sub_n_fast(r.d.data(), a.d.data(), b.d.data(), na);
#else
        u64 borrow = 0;
        for (size_t i = 0; i < na; i++) {
            u64 av = a.d[i], bv = b.d[i];
            u64 t = av - bv; u64 b1 = (av < bv);
            u64 t2 = t - borrow; u64 b2 = (t < borrow);
            r.d[i] = t2; borrow = b1 | b2;
        }
#endif
        if (r.d.back() == 0) r.norm();
        return r;
    }
    r.d.resize(na);
    size_t n = na < nb ? na : nb;
    u64 borrow = 0;
#if GJ_WIN64_GNU_ASM
    if (n) borrow = myriad_sub_n_fast(r.d.data(), a.d.data(), b.d.data(), n);
    else borrow = 0;
    if (na > n) std::memcpy(r.d.data() + n, a.d.data() + n, (na - n) * sizeof(u64));
#else
    for (size_t i = 0; i < n; i++) {
        u64 av = a.d[i], bv = b.d[i];
        u64 t = av - bv; u64 b1 = (av < bv);
        u64 t2 = t - borrow; u64 b2 = (t < borrow);
        r.d[i] = t2; borrow = b1 | b2;
    }
    if (na > n) std::memcpy(r.d.data() + n, a.d.data() + n, (na - n) * sizeof(u64));
#endif
    while (borrow && n < na) {
        u64 v = r.d[n];
        r.d[n] = v - 1;
        borrow = (v == 0) ? 1 : 0;
        n++;
    }
    r.norm();
    return r;
}
inline BigInt add(const BigInt &a, const BigInt &b) {
    if (a.neg == b.neg) {
        BigInt r = addAbs(a, b);
                r.neg = a.neg;   // same sign and both normalized; neg=false when result is non-negative
        return r;
    }
    int c = cmpAbs(a, b);
    if (c == 0) return BigInt();
    if (c > 0) { BigInt r = subAbs(a, b); r.neg = a.neg; return r; }
    BigInt r = subAbs(b, a); r.neg = b.neg; return r;
}
inline BigInt sub(const BigInt &a, const BigInt &b) {
    if (a.neg != b.neg) {
        BigInt r = addAbs(a, b);
        r.neg = a.neg;
        return r;
    }
    int c = cmpAbs(a, b);
    if (c == 0) return BigInt();
    if (c > 0) { BigInt r = subAbs(a, b); r.neg = a.neg; return r; }
    BigInt r = subAbs(b, a); r.neg = !a.neg; return r;
}
inline BigInt addSmall(const BigInt &a, u64 v) {
    if (a.neg) {
        BigInt b(v);
        BigInt r = add(a, b); return r;
    }
    BigInt r = a; r.addSmallInPlace(v); return r;
}
inline BigInt mulSmall(const BigInt &a, u64 m) {
    if (a.isZero() || m == 0) return BigInt();
    if (m == 1) return a;
    size_t n = a.d.size();
    BigInt r;
    r.d.resize(n + 1);
    u64 carry = myriad_mul_1(r.d.data(), a.d.data(), n, m);
    r.d[n] = carry;
    if (!carry) r.d.resize(n);
    r.neg = a.neg;
    return r;
}
inline BigInt shlBits(const BigInt &a, size_t s) {
    if (a.isZero() || s == 0) return a;
    size_t ws = s >> 6; int bs = (int)(s & 63);
    size_t oldn = a.d.size();
    BigInt r; r.neg = a.neg;
    r.d.resize(oldn + ws + (bs ? 1 : 0));
    if (ws) std::memset(r.d.data(), 0, ws * sizeof(u64));
    if (bs == 0) {
        if (oldn) std::memcpy(r.d.data() + ws, a.d.data(), oldn * sizeof(u64));
    } else {
#if GJ_WIN64_GNU_ASM
        if (oldn >= ::myriad::tuning::sse2Min()) myriad_shl_bits_fast(r.d.data() + ws, a.d.data(), oldn, bs);
        else
#endif
        {
            u64 carry = 0;
            const u64 *src = a.d.data();
            u64 *dst = r.d.data() + ws;
            for (size_t i = 0; i < oldn; i++) {
                u64 v = src[i];
                dst[i] = (v << bs) | carry;
                carry = v >> (64 - bs);
            }
            dst[oldn] = carry;
        }
        if (r.d.back() == 0) r.d.pop_back();
    }
    return r;
}
inline BigInt shrBits(const BigInt &a, size_t s) {
    if (a.isZero() || s == 0) return a;
    size_t ws = s >> 6; int bs = (int)(s & 63);
    size_t oldn = a.d.size();
    if (ws >= oldn) return BigInt();
    size_t newn = oldn - ws;
    BigInt r; r.neg = a.neg;
    r.d.resize(newn);
    if (bs == 0) {
        if (newn) std::memcpy(r.d.data(), a.d.data() + ws, newn * sizeof(u64));
    } else {
#if GJ_WIN64_GNU_ASM
        if (newn >= ::myriad::tuning::sse2Min()) myriad_shr_bits_fast(r.d.data(), a.d.data() + ws, newn, bs);
        else
#endif
        {
            const u64 *src = a.d.data() + ws;
            u64 *dst = r.d.data();
            for (size_t i = 0; i + 1 < newn; i++)
                dst[i] = (src[i] >> bs) | (src[i + 1] << (64 - bs));
            dst[newn - 1] = src[newn - 1] >> bs;
        }
        if (r.d.back() == 0) r.d.pop_back();
    }
    if (r.d.empty()) r.neg = false;
    return r;
}
