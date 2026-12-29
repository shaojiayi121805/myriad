// ============================================================
// src/92_radix.h - GJ_Radix<BASE> radix adapter and ToBase/FromBase
// ============================================================
// ============================================================
// K3: GJ_Radix<BASE> -- thin character/chunk/I/O adapter over
// the one generic BigInt small-mul / small-div arithmetic.
// No per-base arithmetic kernel is copied.  Base 10 uses the
// existing BigInt decimal parser/toDec path unchanged; base 2..36
// share one runtime-parameterized implementation.
// ============================================================
namespace gjradix {
inline const signed char *digitTable() {
    struct Tab {
        signed char t[256];
        Tab() {
            for (int i = 0; i < 256; i++) t[i] = -1;
            for (char x = '0'; x <= '9'; x++) t[(unsigned char)x] = (signed char)(x - '0');
            for (char x = 'a'; x <= 'z'; x++) t[(unsigned char)x] = (signed char)(x - 'a' + 10);
            for (char x = 'A'; x <= 'Z'; x++) t[(unsigned char)x] = (signed char)(x - 'A' + 10);
        }
    };
    static const Tab tab;
    return tab.t;
}
inline int digitOf(char c) { return digitTable()[(unsigned char)c]; }
inline char charOf(int d) { return d < 10 ? (char)('0' + d) : (char)('a' + d - 10); }
// Two-digit lookup table: base*base ordered pairs (high digit, low digit), lazily cached per base.
struct DigitPair { char hi, lo; };
inline const DigitPair *pairTable(int base) {
    struct PairCache {
        const DigitPair *t[37];
        PairCache() { for (int b = 0; b < 37; b++) t[b] = 0; }
        ~PairCache() { for (int b = 2; b <= 36; b++) delete[] t[b]; }
    };
    static PairCache cache;
    if (!cache.t[base]) {
        int n2 = base * base;
        DigitPair *p = new DigitPair[n2];
        for (int v = 0; v < n2; v++) {
            p[v].hi = charOf(v / base);
            p[v].lo = charOf(v % base);
        }
        cache.t[base] = p;
    }
    return cache.t[base];
}
inline void chunkInfo(int base, u64 &mul, int &digits) {
    u64 p = 1; int k = 0;
    while (p <= 0xFFFFFFFFULL / (u64)base) { p *= (u64)base; k++; }
    mul = p; digits = k;
}
inline bool isPow2Base(int base) { return base >= 2 && (base & (base - 1)) == 0; }
inline int pow2Bits(int base) {
    if (base == 2) return 1;
    if (base == 4) return 2;
    if (base == 8) return 3;
    if (base == 16) return 4;
    return 5; // 32
}
inline int floorLog2Base(int base) {
    if (base < 4) return 1;
    if (base < 8) return 2;
    if (base < 16) return 3;
    if (base < 32) return 4;
    return 5;
}
// General radix 2..36 block-power cache: P[j] = (base^K)^(2^j), P[0] is single-limb block base.
// Decimal still uses BigInt's decimal divide-and-conquer path; power-of-two radices use direct bit packing, not this cache.
// Value = h * 2^(64*shift); h has no whole zero low limbs.
struct StrippedPow {
    BigInt h;
    size_t shift = 0;
    size_t chunks = 0; // exponent of base^K
};
struct BasePowCache {
    std::mutex mu;
    std::deque<BigInt> v;
    std::deque<StrippedPow> bin; // M^(2^j) stripped
    std::deque<StrippedPow> arb; // other M^chunks stripped, cached on demand
    size_t arbLimbs = 0;
    int K = 0;
    u64 M = 1;
    double bitsPerChunk = 0;
    // Preinverse data for repeated single-limb division by M (normalized D = M << preShift)
    u64 preD = 1, preInv = 0;
    int preShift = 0;
};
inline BasePowCache &basePowCache(int base) {
    static BasePowCache caches[37];
    return caches[base];
}
inline const BigInt &basePow(int base, int level, int &K, u64 &M) {
    BasePowCache &c = basePowCache(base);
#if !MYRIAD_DISABLE_PAR
    std::lock_guard<std::mutex> lk(c.mu);
#endif
    if (c.K == 0) {
        const u64 lim = 0x7FFFFFFFFFFFFFFFULL;
        u64 p = 1; int k = 0;
        while (p <= lim / (u64)base) { p *= (u64)base; k++; }
        if (k == 0) { p = (u64)base; k = 1; }
        c.M = p; c.K = k;
        c.v.push_back(BigInt(p));
        StrippedPow sp0; sp0.h = BigInt(p); sp0.shift = 0; sp0.chunks = 1;
        c.bin.push_back(std::move(sp0));
        c.bitsPerChunk = (double)k * (std::log((double)base) / std::log(2.0));
        int sh = clz64(p);
        u64 D = p << sh;
        c.preShift = sh;
        c.preD = D;
        u128 qinv = (~(u128)0) / (u128)D;
        c.preInv = (u64)(qinv - ((u128)1 << 64));
    }
    while ((int)c.v.size() <= level) {
        const BigInt &last = c.v.back();
        c.v.push_back(mulAbs(last, last));
        const BigInt &full = c.v.back();
        size_t sh = 0;
        while (sh < full.d.size() && full.d[sh] == 0) sh++;
        StrippedPow sp;
        sp.h.d.assign(full.d.begin() + sh, full.d.end());
        sp.shift = sh;
        sp.chunks = (size_t)1 << (c.v.size() - 1);
        c.bin.push_back(std::move(sp));
    }
    K = c.K; M = c.M;
    return c.v[level];
}
// Return stripped M^chunks, building non-power-of-two exponents from cached binary powers.
inline const StrippedPow *getStrippedPow(int base, size_t chunks, int &K, u64 &M) {
    int hi = 0;
    for (size_t t = chunks; t > 1; t >>= 1) hi++;
    basePow(base, hi, K, M);
    BasePowCache &c = basePowCache(base);
#if !MYRIAD_DISABLE_PAR
    std::lock_guard<std::mutex> lk(c.mu);
#endif
    if ((chunks & (chunks - 1)) == 0) return &c.bin[hi];
    for (size_t i = 0; i < c.arb.size(); i++)
        if (c.arb[i].chunks == chunks) return &c.arb[i];
    StrippedPow sp;
    bool first = true;
    size_t sh = 0;
    BigInt acc;
    int j = 0;
    for (size_t t = chunks; t; t >>= 1, j++) {
        if (!(t & 1)) continue;
        const StrippedPow &b = c.bin[j];
        if (first) { acc = b.h; sh = b.shift; first = false; }
        else {
            BigInt prod = mulAbs(acc, b.h);
            size_t z = 0;
            while (z < prod.d.size() && prod.d[z] == 0) z++;
            if (z) {
                BigInt t2;
                t2.d.assign(prod.d.begin() + z, prod.d.end());
                acc = std::move(t2);
            } else acc = std::move(prod);
            sh += b.shift + z;
        }
    }
    sp.h = std::move(acc); sp.shift = sh; sp.chunks = chunks;
    // Bound the per-base cache to ~160 KiB of limbs; overflow rare sizes use thread-local slot.
    if (c.arbLimbs + sp.h.d.size() <= 20000) {
        c.arbLimbs += sp.h.d.size();
        c.arb.push_back(std::move(sp));
        return &c.arb.back();
    }
    static thread_local StrippedPow overflow;
    overflow = std::move(sp);
    return &overflow;
}
// Multiply hi by stripped power ph*2^(64*sh).
inline BigInt parseMulPow(const BigInt &hi, const BigInt &ph, size_t sh) {
    if (sh == 0) return mulAbs(hi, ph);
    BigInt prod = mulAbs(hi, ph);
    if (prod.isZero()) return prod;
    BigInt r;
    r.d.assign(sh, 0);
    r.d.insert(r.d.end(), prod.d.begin(), prod.d.end());
    return r;
}
// Non-power-of-two radix parsing: exact-length balanced divide-and-conquer over base^K chunks.
// Leaf accumulates with fused r = r * M + ch[i] without the separate add pass.
inline BigInt parseBaseRec(const u64 *ch, size_t len, int base, int &K, u64 &M) {
    static const size_t PARSE_LEAF_CHUNKS = 32;
    if (len <= PARSE_LEAF_CHUNKS) {
        BigInt r;
        for (size_t i = len; i-- > 0;) {
            u64 carry = ch[i];
            for (size_t j = 0; j < r.d.size(); j++) {
                u128 cur = (u128)r.d[j] * M + carry;
                r.d[j] = (u64)cur;
                carry = (u64)(cur >> 64);
            }
            if (carry) r.d.push_back(carry);
        }
        return r;
    }
    size_t half = len >> 1;
    size_t p = 1;
    while ((p << 1) <= half) p <<= 1;
    if (p == 0) p = 1;
    BigInt lo = parseBaseRec(ch, p, base, K, M);
    BigInt hi = parseBaseRec(ch + p, len - p, base, K, M);
    if (hi.isZero()) return lo;
    const StrippedPow *sp = getStrippedPow(base, p, K, M);
    BigInt r = parseMulPow(hi, sp->h, sp->shift);
    r.addAbsInPlace(lo);
    return r;
}
// One exact division step with normalized divisor d (top bit set) and preinverse
// dinv = floor((2^128-1)/d) - 2^64; requires nh < d.
inline void preinvDivStep(u64 nh, u64 nl, u64 d, u64 dinv, u64 &q, u64 &r) {
    u128 p = (u128)nh * dinv;
    p += ((u128)(nh + 1) << 64) + nl;
    u64 qh = (u64)(p >> 64), ql = (u64)p;
    u64 rr = nl - qh * d;
    u64 mask = (u64)0 - (u64)(rr > ql);
    qh += mask;
    rr += mask & d;
    if (rr >= d) { rr -= d; qh++; }
    q = qh; r = rr;
}
inline void formatChunkLeaf(const BigInt &x, GjVec &out, u64 M, int base) {
    const BasePowCache &pc = basePowCache(base);
    const int sh = pc.preShift;
    const u64 D = pc.preD, dinv = pc.preInv;
    GjVec cur(x.d.begin(), x.d.end());
    while (!cur.empty()) {
        u64 rem = 0;
        if (sh != 0) {
            // Shifted numerator has one extra top limb: carry = top >> (64-sh).
            u64 carry = cur.back() >> (64 - sh);
            u64 q;
            preinvDivStep(rem, carry, D, dinv, q, rem);
        }
        for (size_t i = cur.size(); i-- > 0;) {
            u64 nl = sh == 0 ? cur[i] : ((cur[i] << sh) | (i ? (cur[i - 1] >> (64 - sh)) : 0));
            u64 q;
            preinvDivStep(rem, nl, D, dinv, q, rem);
            cur[i] = q;
        }
        out.push_back(sh == 0 ? rem : (rem >> sh));
        while (!cur.empty() && cur.back() == 0) cur.pop_back();
    }
}
// Divide x by stripped power ph*2^(64*sh). If x = xh*2^(64*sh) + xl,
// floor(x/pw) = floor(xh/ph) and the full remainder is (xh mod ph)*2^(64*sh) + xl.
inline void formatDivModStripped(const BigInt &x, const BigInt &ph, size_t sh, BigInt &q, BigInt &r) {
    if (sh == 0 || sh >= x.d.size()) {
        divmodAbs(x, ph, q, r);
        return;
    }
    BigInt xh, r2;
    xh.d.assign(x.d.begin() + sh, x.d.end());
    xh.neg = x.neg;
    divmodAbs(xh, ph, q, r2);
    r.d.assign(x.d.begin(), x.d.begin() + sh);
    r.d.insert(r.d.end(), r2.d.begin(), r2.d.end());
    r.neg = false;
    r.norm();
}
// Compare |x| with power ph*2^(64*sh).
inline int cmpAbsShifted(const BigInt &x, const BigInt &ph, size_t sh) {
    size_t total = ph.d.size() + sh;
    if (x.d.size() != total) return x.d.size() < total ? -1 : 1;
    for (size_t i = ph.d.size(); i-- > 0;) {
        u64 a = x.d[i + sh], b = ph.d[i];
        if (a != b) return a < b ? -1 : 1;
    }
    return 0;
}
// Balanced divide-and-conquer formatting over base^K chunks: split around half the
// estimated chunk count, using stripped cached powers of arbitrary chunk exponents.
inline void formatBaseRec(const BigInt &x, GjVec &out, int base, int &K, u64 &M,
                          double bitsPerChunk) {
    static const size_t FORMAT_LEAF_LIMBS = 20;
    if (x.isZero()) return;
    if (x.d.size() <= FORMAT_LEAF_LIMBS) {
        formatChunkLeaf(x, out, M, base);
        return;
    }
    size_t bits = x.bitLength();
    size_t chunks = bitsPerChunk > 0 ? (size_t)((double)bits / bitsPerChunk) + 1 : bits / 60 + 2;
    size_t p = chunks >> 1;
    if (p <= 1) {
        formatChunkLeaf(x, out, M, base);
        return;
    }
    const StrippedPow *ps = getStrippedPow(base, p, K, M);
    while (p > 1 && cmpAbsShifted(x, ps->h, ps->shift) < 0) {
        p--;
        ps = getStrippedPow(base, p, K, M);
    }
    if (p <= 1) {
        formatChunkLeaf(x, out, M, base);
        return;
    }
    BigInt q, r;
    formatDivModStripped(x, ps->h, ps->shift, q, r);
    size_t before = out.size();
    formatBaseRec(r, out, base, K, M, bitsPerChunk);
    size_t got = out.size() - before;
    while (got < p) { out.push_back(0); got++; }
    formatBaseRec(q, out, base, K, M, bitsPerChunk);
}
inline bool parseBig(const std::string &text, int base, BigInt &out, std::string *err) {
    if (err) err->clear();
    out = BigInt();
    if (base < 2 || base > 36) { if (err) *err = "base must be in 2..36"; return false; }
    size_t i = 0, j = text.size();
    while (i < j && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n')) i++;
    while (j > i && (text[j-1] == ' ' || text[j-1] == '\t' || text[j-1] == '\r' || text[j-1] == '\n')) j--;
    if (i >= j) { if (err) *err = "empty number"; return false; }
    int sign = 1;
    if (text[i] == '+' || text[i] == '-') { if (text[i] == '-') sign = -1; i++; if (i >= j) { if (err) *err = "empty number"; return false; } }
    while (i < j && text[i] == '0') i++;
    if (i == j) return true;
    if (base == 10) {
        std::string body = text.substr(i, j - i);
        if (sign < 0) body.insert(body.begin(), '-');
        try { out = BigInt(body); }
        catch (const std::exception &e) { if (err) *err = e.what(); return false; }
        return true;
    }
    if (base == 16) {
        std::string h;
        if (sign < 0) h.push_back('-');
        h.append("0x");
        h.append(text, i, j - i);
        try { out = BigInt(h); }
        catch (const std::exception &) { out = BigInt(); if (err) *err = "illegal digit"; return false; }
        return true;
    }
    if (isPow2Base(base)) {
        int bpd = pow2Bits(base);
        int g = 64 / bpd;
        size_t nd = j - i;
        out.d.clear();
        out.d.reserve((nd * (size_t)bpd + 63) / 64);
        u64 buf = 0;
        int have = 0;
        size_t pos = j;
        while (pos > i) {
            size_t cnt = pos - i; if (cnt > (size_t)g) cnt = (size_t)g;
            size_t st = pos - cnt;
            u64 v = 0;
            for (size_t p = st; p < pos; p++) {
                int d = digitOf(text[p]);
                if (d < 0 || d >= base) { out = BigInt(); if (err) *err = "illegal digit"; return false; }
                v = (v << bpd) | (u64)d;
            }
            int vb = (int)cnt * bpd;
            if (have == 0 && vb == 64) {
                out.d.push_back(v);
            } else if (have + vb <= 64) {
                buf |= v << have;
                have += vb;
                if (have == 64) { out.d.push_back(buf); buf = 0; have = 0; }
            } else {
                int low = 64 - have;
                buf |= v << have;
                out.d.push_back(buf);
                int hi = vb - low;
                buf = hi > 0 ? (v >> low) : 0;
                have = hi;
            }
            pos = st;
        }
        if (have > 0) out.d.push_back(buf);
        out.norm();
        if (out.isZero()) { out.neg = false; return true; }
        out.neg = (sign < 0);
        return true;
    }
    int K = 0; u64 M = 1;
    basePow(base, 0, K, M);
    size_t nd = j - i;
    size_t chunks = (nd + (size_t)K - 1) / (size_t)K;
    GjVec ch(chunks, 0);
    const signed char *dt = digitTable();
    u64 powTab[64];
    powTab[0] = 1;
    for (int t = 1; t <= K && t < 64; t++) powTab[t] = powTab[t - 1] * (u64)base;
    size_t pos = j, idx = 0;
    while (pos > i) {
        size_t cnt = pos - i; if (cnt > (size_t)K) cnt = (size_t)K;
        size_t st = pos - cnt;
        int dg[64];
        for (size_t t = 0; t < cnt; t++) {
            int d = dt[(unsigned char)text[st + t]];
            if ((unsigned)d >= (unsigned)base) { if (err) *err = "illegal digit"; return false; }
            dg[t] = d;
        }
        size_t h = cnt >> 1;
        u64 a = 0, b = 0;
        for (size_t t = 0; t < h; t++) a = a * (u64)base + (u64)dg[t];
        for (size_t t = h; t < cnt; t++) b = b * (u64)base + (u64)dg[t];
        ch[idx++] = a * powTab[cnt - h] + b;
        pos = st;
    }
    out = parseBaseRec(ch.data(), chunks, base, K, M);
    if (out.isZero()) { out.neg = false; return true; }
    out.neg = (sign < 0);
    return true;
}
// Divide v < 2^64 by small d using inv = floor((2^64-1)/d); estimate is at most one low.
inline u64 divModSmallRecip(u64 v, u64 d, u64 inv, u64 &rem) {
    u64 q = (u64)(((u128)v * inv) >> 64);
    u64 r = v - q * d;
    u64 mask = (u64)0 - (u64)(r >= d);
    r -= d & mask;
    q += mask & 1;
    rem = r;
    return q;
}
inline std::string formatBig(const BigInt &x, int base, std::string *err) {
    if (err) err->clear();
    if (base < 2 || base > 36) { if (err) *err = "base must be in 2..36"; return "ERR: base must be in 2..36"; }
    if (base == 10) return x.toDec();
    if (x.isZero()) return "0";
    bool neg = x.neg && !x.isZero();
    if (base == 16) return x.toHex();
    if (isPow2Base(base)) {
        int bpd = pow2Bits(base);
        size_t bits = x.bitLength();
        size_t nd = (bits + (size_t)bpd - 1) / (size_t)bpd;
        size_t signLen = neg ? 1 : 0;
        std::string out;
        out.resize(signLen + nd);
        if (neg) out[0] = '-';
        u64 mask = (1ULL << bpd) - 1;
        if (bpd == 1 || bpd == 2) {
            int g = 64 / bpd;
            size_t pos = signLen;
            u64 top = x.d.back();
            size_t topDigits = nd - (x.d.size() - 1) * (size_t)g;
            for (size_t di = topDigits; di-- > 0;)
                out[pos++] = charOf((int)((top >> (di * (size_t)bpd)) & mask));
            for (size_t li = x.d.size() - 1; li-- > 0;) {
                u64 v = x.d[li];
                for (int j = g - 1; j >= 0; j--)
                    out[pos++] = charOf((int)((v >> (j * bpd)) & mask));
            }
            return out;
        }
        int g = 64 / bpd;
        for (size_t gs = 0; gs < nd; gs += (size_t)g) {
            size_t cnt = nd - gs; if (cnt > (size_t)g) cnt = (size_t)g;
            size_t bit = gs * (size_t)bpd;
            size_t w = bit >> 6;
            int sh = (int)(bit & 63);
            u64 chunk = x.d[w] >> sh;
            if (sh != 0 && w + 1 < x.d.size()) chunk |= x.d[w + 1] << (64 - sh);
            for (size_t t = 0; t < cnt; t++) {
                out[signLen + (nd - 1 - (gs + t))] = charOf((int)(chunk & mask));
                chunk >>= bpd;
            }
        }
        return out;
    }
    int K = 0; u64 M = 1;
    basePow(base, 0, K, M);
    BasePowCache &pc = basePowCache(base);
    GjVec parts;
    formatBaseRec(x, parts, base, K, M, pc.bitsPerChunk);
    size_t top = parts.size();
    while (top > 1 && parts[top - 1] == 0) top--;
    if (top == 0 || (top == 1 && parts[0] == 0)) return "0";

    const DigitPair *tab = pairTable(base);
    const u64 base2 = (u64)base * (u64)base;
    const u64 base2Inv = (~(u64)0) / base2;

        // Actual digits of top block (other blocks fixed K digits)
    u64 vTop = parts[top - 1];
    size_t dnTop = 1;
    for (u64 t = vTop; t >= (u64)base; t /= (u64)base) dnTop++;
    size_t total = dnTop + (size_t)K * (top - 1);

    size_t signLen = neg ? 1 : 0;
    std::string out;
    out.resize(signLen + total);
    size_t pos = signLen + total;
    if (neg) out[0] = '-';

        // Write v backwards two digits per base group.
    auto writeBack = [&](u64 v) {
        if (v == 0) { out[--pos] = '0'; return; }
        while (v >= base2) {
            u64 rem;
            v = divModSmallRecip(v, base2, base2Inv, rem);
            unsigned pr = (unsigned)rem;
            out[--pos] = tab[pr].lo; out[--pos] = tab[pr].hi;
        }
        if (v) {
            unsigned pr = (unsigned)v;
            out[--pos] = tab[pr].lo;
            if (pr >= (unsigned)base) out[--pos] = tab[pr].hi;
        }
    };

        // Fill backwards: low block first (right), high block last (left).
    for (size_t idx = 0; idx < top - 1; idx++) {
        size_t before = pos;
        writeBack(parts[idx]);
                while (pos > before - (size_t)K) out[--pos] = '0'; // pad to K digits with leading zeros
    }
    writeBack(vTop);
    return out;
}
} // namespace gjradix

template <int BASE>
struct GJ_Radix {
    static_assert(BASE >= 2 && BASE <= 36, "GJ_Radix: base must be in 2..36");
    static bool parse(const std::string &text, BigInt &out, std::string *err = 0) {
        if (BASE == 10) {
            if (err) err->clear();
            size_t a = 0, b = text.size();
            while (a < b && (text[a] == ' ' || text[a] == '\t' || text[a] == '\r' || text[a] == '\n')) a++;
            while (b > a && (text[b-1] == ' ' || text[b-1] == '\t' || text[b-1] == '\r' || text[b-1] == '\n')) b--;
            if (a >= b) { if (err) *err = "empty number"; return false; }
            std::string norm;
            size_t i = a;
            if (text[i] == '+' || text[i] == '-') { if (text[i] == '-') norm.push_back('-'); i++; }
            if (i >= b) { if (err) *err = "empty number"; return false; }
            for (; i < b; i++) {
                if (text[i] < '0' || text[i] > '9') { if (err) *err = "bad decimal"; return false; }
                norm.push_back(text[i]);
            }
            try { out = BigInt(norm); return true; }
            catch (const std::exception &e) { if (err) *err = e.what(); return false; }
        }
        return gjradix::parseBig(text, BASE, out, err);
    }
    static BigInt fromString(const std::string &text) {
        BigInt out; std::string err;
        if (!parse(text, out, &err)) throw std::invalid_argument("GJ_Radix: " + err);
        return out;
    }
    static std::string format(const BigInt &x) {
        if (BASE == 10) return x.toDec();
        std::string err;
        std::string r = gjradix::formatBig(x, BASE, &err);
        if (!err.empty()) throw std::invalid_argument("GJ_Radix: " + err);
        return r;
    }
};

inline std::string ToBase(const BigInt &x, int base) {
    std::string err;
    std::string r = gjradix::formatBig(x, base, &err);
    return err.empty() ? r : std::string("ERR: ") + err;
}
inline BigInt FromBase(const std::string &s, int base) {
    BigInt out; std::string err;
    if (!gjradix::parseBig(s, base, out, &err)) throw std::invalid_argument("GJ_Radix: " + err);
    return out;
}
inline std::string dec_to_base(const std::string &dec, int base) {
    try { return ToBase(BigInt(dec), base); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string base_to_dec(const std::string &s, int base) {
    try { return FromBase(s, base).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}

// Decimal/binary internal detection and conversion: ParseAuto/FromAuto auto-detect 0b/0x/0o prefixes.
// Controllable: compile-time -DGJ_AUTO_BASE_DETECT=0 or runtime GjSetAutoBaseDetect(false).
inline bool &gjAutoBaseDetectFlag() { static bool on = (GJ_AUTO_BASE_DETECT != 0); return on; }
inline bool GjAutoBaseDetectOn() { return gjAutoBaseDetectFlag(); }
inline bool GjSetAutoBaseDetect(bool on) { bool old = gjAutoBaseDetectFlag(); gjAutoBaseDetectFlag() = on; return old; }
inline int GjDetectBase(const std::string &s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    if (i + 1 < s.size() && s[i] == '0') {
        char c = s[i + 1];
        if (c == 'b' || c == 'B') return 2;
        if (c == 'x' || c == 'X') return 16;
        if (c == 'o' || c == 'O') return 8;
    }
    return 10;
}
inline BigInt ParseAuto(const std::string &s) {
    if (!GjAutoBaseDetectOn()) return BigInt(s);
    size_t i = 0; bool neg = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) { neg = (s[i] == '-'); i++; }
    if (i + 1 < s.size() && s[i] == '0') {
        char c = s[i + 1]; int base = 0;
        if (c == 'b' || c == 'B') base = 2;
        else if (c == 'x' || c == 'X') base = 16;
        else if (c == 'o' || c == 'O') base = 8;
        if (base) {
            std::string digits = s.substr(i + 2);
            if (digits.empty()) throw std::invalid_argument("MYRIAD: missing digits after base prefix");
            if (neg) digits.insert(digits.begin(), '-');
            return FromBase(digits, base);
        }
    }
    return BigInt(s);
}
inline BigInt FromAuto(const std::string &s) { return ParseAuto(s); }
inline std::string ToBinaryString(const BigInt &x) { return ToBase(x, 2); }
inline std::string ToDecimalString(const BigInt &x) { return x.toDec(); }
inline std::string ConvertBase(const std::string &s, int fromBase, int toBase) {
    return ToBase(FromBase(s, fromBase), toBase);
}
