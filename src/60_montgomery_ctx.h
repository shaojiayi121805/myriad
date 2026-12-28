// ============================================================
// src/60_montgomery_ctx.h - Montgomery context MontCtx
// ============================================================
// ------------------------------------------------------------
//  Montgomery constants (for odd modulus)
// ------------------------------------------------------------
struct MontCtx {
    int n;
    GjVec mod;
    u64 n0inv; // -mod[0]^{-1} mod 2^64
    GjVec R2;   // 2^(128n) mod mod
    GjVec oneM; // R mod mod = 2^(64n) mod mod

    MontCtx() : n(0), n0inv(0) {}

    void init(const BigInt &m) {
        if (m.isZero() || m.neg || !m.isOdd())
            throw std::invalid_argument("MYRIAD: MontCtx requires positive odd modulus");
        n = (int)m.d.size();
        mod.assign((size_t)n, 0);
        for (int i = 0; i < n; i++) mod[(size_t)i] = m.d[(size_t)i];
        // Newton inverse mod 2^64
        u64 x = 1;
        for (int i = 0; i < 6; i++) x *= 2ULL - mod[0] * x;
        n0inv = 0ULL - x;
        // R^2 = 2^(128n) mod m
        BigInt p2(1ULL);
        p2.shlBitsInPlace((size_t)128 * (size_t)n);
        BigInt q, rr;
        divmodAbs(p2, m, q, rr);
        rr.neg = false;
        R2.assign((size_t)n, 0);
        for (size_t i = 0; i < rr.d.size() && i < (size_t)n; i++) R2[i] = rr.d[i];
        // R = 2^(64n) mod m
        BigInt p1(1ULL);
        p1.shlBitsInPlace((size_t)64 * (size_t)n);
        BigInt q1, r1;
        divmodAbs(p1, m, q1, r1);
        r1.neg = false;
        oneM.assign((size_t)n, 0);
        for (size_t i = 0; i < r1.d.size() && i < (size_t)n; i++) oneM[i] = r1.d[i];
    }
};
