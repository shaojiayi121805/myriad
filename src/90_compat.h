// ============================================================
// src/90_compat.h - legacy common spellings and decimal-API compatibility wrappers
// ============================================================
// ============================================================
//  Compatible with legacy common spellings / convenience wrapper interfaces
//    All are wrappers or direct conversions implemented in-header; no new logic.
// ============================================================
inline bool IsZero(const BigInt &x) { return x.isZero(); }
inline bool IsOne(const BigInt &x) { return x.isOne(); }
inline bool IsOdd(const BigInt &x) { return x.isOdd(); }
inline bool IsEven(const BigInt &x) { return x.isEven(); }
inline bool IsPositive(const BigInt &x) { return !x.neg && !x.isZero(); }
inline bool IsNegative(const BigInt &x) { return x.neg && !x.isZero(); }
inline int  Sign(const BigInt &x) { return x.isZero() ? 0 : (x.neg ? -1 : 1); }
inline BigInt Abs(const BigInt &x) { return absVal(x); }
inline BigInt Min(const BigInt &a, const BigInt &b) { return cmp(a, b) <= 0 ? a : b; }
inline BigInt Max(const BigInt &a, const BigInt &b) { return cmp(a, b) >= 0 ? a : b; }
inline void Swap(BigInt &a, BigInt &b) { std::swap(a, b); }
inline std::string ToString(const BigInt &x) { return x.toDec(); }
inline BigInt ParseAuto(const std::string &s);
inline BigInt ToBigInt(const std::string &s) { return ParseAuto(s); }
inline bool TryParse(const std::string &s, BigInt &out) {
    try { out = ParseAuto(s); return true; } catch (...) { return false; }
}
inline int DigitCount(const BigInt &x) {
    std::string s = x.toDec();
    int n = (int)s.size();
    if (!s.empty() && s[0] == '-') n--;
    return n > 0 ? n : 1;
}
inline int DigitSum(const BigInt &x) {
    std::string s = x.toDec();
    int sum = 0;
    for (size_t i = 0; i < s.size(); i++) if (s[i] >= '0' && s[i] <= '9') sum += s[i] - '0';
    return sum;
}
inline BigInt Isqrt(const BigInt &n) {
    if (!n.neg) return expr::isqrtBig(n);
    return expr::isqrtBig(absVal(n));
}

// ============================================================
// Decimal-API compatibility wrappers (binary kernel)
// Pow / Plus / Sub / Mul / Div / Mod / DivMod and pinyin aliases.
// String versions catch exceptions and return "ERR: ..."; BigInt versions throw on failure.
// ============================================================
inline BigInt ParseAuto(const std::string &s);
inline BigInt Plus(const BigInt &a, const BigInt &b) { return add(a, b); }
inline BigInt Sub(const BigInt &a, const BigInt &b) { return sub(a, b); }
inline BigInt Mul(const BigInt &a, const BigInt &b) { return mul(a, b); }
inline BigInt Div(const BigInt &a, const BigInt &b) { return div(a, b); }
inline BigInt Mod(const BigInt &a, const BigInt &b) { return mod(a, b); }
inline BigInt Pow(const BigInt &base, const BigInt &exp) {
    if (exp.neg) throw std::runtime_error("MYRIAD: negative exponent");
    if (exp.isZero()) return BigInt(1);
    if (base.isZero()) return BigInt(0);
    if (base.d.size() == 1 && base.d[0] == 1) {
        if (!base.neg) return BigInt(1);
        return (exp.d[0] & 1ULL) ? BigInt(-1) : BigInt(1);
    }
    if (exp.d.size() > 1 || exp.d[0] > 4000000000ULL)
        throw std::runtime_error("MYRIAD: exponent too large");
    u64 e = exp.d[0];
        // Sliding-window fast power: W=9 for small base, W=4 for large base, limiting precompute table memory.
    int nb = 0;
    for (u64 t = e; t; t >>= 1) nb++;
    int W = (base.d.size() <= 2 && nb >= 20) ? 9 : 4;
    int nOdd = 1 << (W - 1);
    std::vector<BigInt> odd((size_t)nOdd);
    odd[0] = base;
    BigInt b2 = mul(base, base);
    for (int k = 1; k < nOdd; k++) odd[(size_t)k] = mul(odd[(size_t)(k - 1)], b2);
    BigInt result(1);
    int i = nb - 1;
    while (i >= 0) {
        if (!((e >> i) & 1ULL)) { result = mul(result, result); i--; continue; }
        int l = i - W + 1; if (l < 0) l = 0;
        while (!((e >> l) & 1ULL)) l++;
        u64 w = (e >> l) & ((1ULL << (i - l + 1)) - 1ULL);
        for (int k = 0; k < i - l + 1; k++) result = mul(result, result);
        result = mul(result, odd[(size_t)((w - 1) / 2)]);
        i = l - 1;
    }
    return result;
}
inline std::pair<BigInt, BigInt> DivMod(const BigInt &a, const BigInt &b) {
    BigInt q, r; divmod(a, b, q, r); return std::make_pair(q, r);
}

inline std::string Plus(const std::string &a, const std::string &b) {
    try { return add(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string Plu(const std::string &a, const std::string &b) { return Plus(a, b); }
inline std::string Sub(const std::string &a, const std::string &b) {
    try { return sub(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string Mul(const std::string &a, const std::string &b) {
    try { return mul(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string Div(const std::string &a, const std::string &b) {
    try { return div(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string Mod(const std::string &a, const std::string &b) {
    try { return mod(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline std::string Pow(const std::string &a, const std::string &b) {
    try { return Pow(ParseAuto(a), ParseAuto(b)).toDec(); } catch (const std::exception &e) { return std::string("ERR: ") + e.what(); }
}
inline bool DivMod(const std::string &a, const std::string &b, std::string &q, std::string &r) {
    try { auto pr = DivMod(ParseAuto(a), ParseAuto(b)); q = pr.first.toDec(); r = pr.second.toDec(); return true; }
    catch (const std::exception &e) { q = r = std::string("ERR: ") + e.what(); return false; }
}
inline BigInt jia(const BigInt &a, const BigInt &b) { return add(a, b); }
inline BigInt jian(const BigInt &a, const BigInt &b) { return sub(a, b); }
inline BigInt cheng(const BigInt &a, const BigInt &b) { return mul(a, b); }
inline BigInt chu(const BigInt &a, const BigInt &b) { return div(a, b); }
inline BigInt quyu(const BigInt &a, const BigInt &b) { return mod(a, b); }
inline BigInt chengfang(const BigInt &a, const BigInt &b) { return Pow(a, b); }
inline BigInt chengfang1(const BigInt &a, const BigInt &b) { return Pow(a, b); }
inline std::string jia(const std::string &a, const std::string &b) { return Plus(a, b); }
inline std::string jian(const std::string &a, const std::string &b) { return Sub(a, b); }
inline std::string cheng(const std::string &a, const std::string &b) { return Mul(a, b); }
inline std::string chu(const std::string &a, const std::string &b) { return Div(a, b); }
inline std::string quyu(const std::string &a, const std::string &b) { return Mod(a, b); }
inline std::string chengfang(const std::string &a, const std::string &b) { return Pow(a, b); }
inline std::string chengfang1(const std::string &a, const std::string &b) { return Pow(a, b); }
