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
struct BasePowCache {
    std::mutex mu;
    std::deque<BigInt> v;
    int K = 0;
    u64 M = 1;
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
    }
    while ((int)c.v.size() <= level) {
        const BigInt &last = c.v.back();
        c.v.push_back(mulAbs(last, last));
    }
    K = c.K; M = c.M;
    return c.v[level];
}
// Non-power-of-two radix parsing: leaf covers 2^5=32 base blocks (same idea as decimal parseRecArr leaf=6),
// replacing lower Karatsuba nodes with sequential small multiplies; format direction keeps leaf threshold 4 (see formatBaseRec).
inline BigInt parseBaseRec(const u64 *ch, int k, int base, int &K, u64 &M) {
    if (k <= 5) {
        BigInt r;
        size_t n = (size_t)1 << k;
        for (size_t i = n; i-- > 0;) {
            r.mulSmallInPlace(M);
            r.addSmallInPlace(ch[i]);
        }
        return r;
    }
    size_t half = (size_t)1 << (k - 1);
    BigInt lo = parseBaseRec(ch, k - 1, base, K, M);
    BigInt hi = parseBaseRec(ch + half, k - 1, base, K, M);
    if (hi.isZero()) return lo;
    const BigInt &pw = basePow(base, k - 1, K, M);
    BigInt r = mulAbs(hi, pw);
    r.addAbsInPlace(lo);
    return r;
}
inline void formatBaseRec(const BigInt &x, int k, GjVec &out, int base, int &K, u64 &M) {
    if (k <= 4 || x.d.size() <= 20) {
        size_t chunks = (size_t)1 << k;
        GjVec cur(x.d.begin(), x.d.end());
        size_t got = 0;
        while (got < chunks && !cur.empty()) {
            u64 rem = 0;
            for (size_t i = cur.size(); i-- > 0;)
                cur[i] = div128by64(rem, cur[i], M, rem);
            while (!cur.empty() && cur.back() == 0) cur.pop_back();
            out.push_back(rem);
            got++;
        }
        out.insert(out.end(), chunks - got, 0);
        return;
    }
    size_t lowN = (size_t)1 << (k - 1), highN = lowN;
    const BigInt &pw = basePow(base, k - 1, K, M);
    if (cmpAbs(x, pw) < 0) {
        formatBaseRec(x, k - 1, out, base, K, M);
        out.insert(out.end(), highN, 0);
        return;
    }
    BigInt q, r;
    divmodAbs(x, pw, q, r);
    formatBaseRec(r, k - 1, out, base, K, M);
    formatBaseRec(q, k - 1, out, base, K, M);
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
    int k = 0;
    while (((size_t)1 << k) < chunks) k++;
    GjVec ch((size_t)1 << k, 0);
    const u64 base2 = (u64)base * (u64)base;
    size_t pos = j, idx = 0;
    while (pos > i) {
        size_t cnt = pos - i; if (cnt > (size_t)K) cnt = (size_t)K;
        size_t st = pos - cnt;
        size_t p = st;
        u64 v = 0;
        if (cnt & 1u) {
            int d = digitOf(text[p]);
            if (d < 0 || d >= base) { if (err) *err = "illegal digit"; return false; }
            v = (u64)d;
            p++;
        }
        while (p < pos) {
            int d1 = digitOf(text[p]), d2 = digitOf(text[p + 1]);
            if (d1 < 0 || d1 >= base || d2 < 0 || d2 >= base) { if (err) *err = "illegal digit"; return false; }
            v = v * base2 + (u64)(d1 * base + d2);
            p += 2;
        }
        ch[idx++] = v;
        pos = st;
    }
    out = parseBaseRec(ch.data(), k, base, K, M);
    if (out.isZero()) { out.neg = false; return true; }
    out.neg = (sign < 0);
    return true;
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
    size_t bits = x.bitLength();
    int fl = floorLog2Base(base);
    size_t digitsUpper = bits / (size_t)fl + 2;
    size_t chunksNeed = (digitsUpper + (size_t)K - 1) / (size_t)K;
    int k = 0;
    while (((size_t)1 << k) < chunksNeed) k++;
    GjVec parts;
    formatBaseRec(x, k, parts, base, K, M);
    size_t top = parts.size();
    while (top > 1 && parts[top - 1] == 0) top--;
    if (top == 0 || (top == 1 && parts[0] == 0)) return "0";

    const DigitPair *tab = pairTable(base);
    const u64 base2 = (u64)base * (u64)base;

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
            unsigned pr = (unsigned)(v % base2); v /= base2;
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
