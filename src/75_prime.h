// ============================================================
// src/75_prime.h - Miller-Rabin / BPSW primality test and prime factorization
// ============================================================
// ------------------------------------------------------------
//  Primality test / prime factorization
// ------------------------------------------------------------
inline const std::vector<unsigned> &smallTrialPrimes() {
    static std::vector<unsigned> sp;
    if (sp.empty()) {
        const int LIM = 5000;
        std::vector<unsigned char> comp((size_t)LIM + 1, 0);
        for (int i = 2; i <= LIM; i++) if (!comp[(size_t)i]) {
            sp.push_back((unsigned)i);
            if ((long long)i * i <= LIM)
                for (int j = i * i; j <= LIM; j += i) comp[(size_t)j] = 1;
        }
    }
    return sp;
}

inline bool vecEq(const GjVec &a, const GjVec &b) {
    return a == b;
}
inline bool mrPassOne(const MontCtx &ctx, const BigInt &n, const BigInt &d, int s,
                      const BigInt &base, const GjVec &negOneM) {
    const int nn = ctx.n;
    GjVec x = powModMontVec(base, d, ctx, n);
    if (x == ctx.oneM || x == negOneM) return true;
    GjVec scratch((size_t)(2 * nn + 8), 0);
    GjVec buf((size_t)nn, 0);
    for (int j = 1; j < s; j++) {
        montSqrRaw(ctx, x.data(), buf.data(), scratch.data());
        x.swap(buf);
        if (x == negOneM) return true;
        if (x == ctx.oneM) return false;
    }
    return false;
}

// ---------- BPSW strong Lucas probable prime test (n odd and above small prime range) ----------
inline int jacobiU64(u64 a, u64 n) {
    int res = 1;
    a %= n;
    while (a) {
        while ((a & 1ULL) == 0) {
            a >>= 1;
            u64 r = n & 7ULL;
            if (r == 3 || r == 5) res = -res;
        }
        std::swap(a, n);
        if ((a & 3ULL) == 3 && (n & 3ULL) == 3) res = -res;
        a %= n;
    }
    return n == 1 ? res : 0;
}
inline u64 bigModSmallU64(const BigInt &n, u64 d) {
    u128 r = 0;
    for (size_t i = n.d.size(); i-- > 0;) {
        r = ((r << 64) + n.d[i]) % d;
    }
    return (u64)r;
}
inline int jacobiSmallD(int64_t D, const BigInt &n) {
    u64 a = (u64)(D < 0 ? -D : D);
    int res = 1;
    u64 nmod4 = n.d.empty() ? 0 : (n.d[0] & 3ULL);
    if (D < 0 && nmod4 == 3) res = -res;
    u64 r = bigModSmallU64(n, a);
    int j = jacobiU64(r, a);
    if (j == 0) return 0;
    res *= j;
    if ((a & 3ULL) == 3 && nmod4 == 3) res = -res;
    return res;
}
inline int cmpVecN(const GjVec &a, const GjVec &b, int n) {
    for (int i = n - 1; i >= 0; i--) {
        if (a[(size_t)i] != b[(size_t)i]) return a[(size_t)i] > b[(size_t)i] ? 1 : -1;
    }
    return 0;
}
inline void subVecMod(const GjVec &a, const GjVec &b,
                      const GjVec &mod, int n, GjVec &out) {
    u64 borrow = 0;
    for (int i = 0; i < n; i++) {
        u64 av = a[(size_t)i], bv = b[(size_t)i];
        u64 d0 = av - bv;
        u64 b1 = (av < bv);
        u64 d1 = d0 - borrow;
        u64 b2 = (d0 < borrow);
        out[(size_t)i] = d1;
        borrow = b1 | b2;
    }
    if (borrow) {
        u64 carry = 0;
        for (int i = 0; i < n; i++) {
            u128 s = (u128)out[(size_t)i] + mod[(size_t)i] + carry;
            out[(size_t)i] = (u64)s;
            carry = (u64)(s >> 64);
        }
    }
}
inline void addVecMod(const GjVec &a, const GjVec &b,
                      const GjVec &mod, int n, GjVec &out) {
    u64 carry = 0;
    for (int i = 0; i < n; i++) {
        u128 s = (u128)a[(size_t)i] + b[(size_t)i] + carry;
        out[(size_t)i] = (u64)s;
        carry = (u64)(s >> 64);
    }
    if (carry || cmpVecN(out, mod, n) >= 0) {
        u64 borrow = 0;
        for (int i = 0; i < n; i++) {
            u64 av = out[(size_t)i], bv = mod[(size_t)i];
            u64 d0 = av - bv;
            u64 b1 = (av < bv);
            u64 d1 = d0 - borrow;
            u64 b2 = (d0 < borrow);
            out[(size_t)i] = d1;
            borrow = b1 | b2;
        }
    }
}
inline void halveVecMod(const GjVec &a, const GjVec &mod, int n,
                        GjVec &out, GjVec &tmp) {
    const u64 *src = a.data();
    if (a[0] & 1ULL) {
        u64 carry = 0;
        for (int i = 0; i < n; i++) {
            u128 s = (u128)a[(size_t)i] + mod[(size_t)i] + carry;
            tmp[(size_t)i] = (u64)s;
            carry = (u64)(s >> 64);
        }
        u64 cy = carry;
        for (int i = n - 1; i >= 0; i--) {
            u64 t = tmp[(size_t)i];
            out[(size_t)i] = (t >> 1) | (cy << 63);
            cy = t & 1ULL;
        }
    } else {
        u64 cy = 0;
        for (int i = n - 1; i >= 0; i--) {
            u64 t = src[i];
            out[(size_t)i] = (t >> 1) | (cy << 63);
            cy = t & 1ULL;
        }
    }
}
inline void montSmallSigned(int64_t v, const MontCtx &ctx, int n, GjVec &out,
                            GjVec &tmp, GjVec &scratch) {
    (void)scratch;
    out.assign((size_t)n, 0);
    u64 mv = (u64)(v < 0 ? -v : v);
    for (u64 k = 0; k < mv; k++) addVecMod(out, ctx.oneM, ctx.mod, n, tmp), out.swap(tmp);
    if (v < 0 && mv) {
        GjVec zero((size_t)n, 0);
        subVecMod(zero, out, ctx.mod, n, tmp);
        out.swap(tmp);
    }
}
inline bool vecZero(const GjVec &a) {
    for (size_t i = 0; i < a.size(); i++) if (a[i]) return false;
    return true;
}
inline void mulSmallMont(const MontCtx &ctx, const GjVec &a, int64_t v,
                         int n, GjVec &out, GjVec &tmp) {
    if (v == 0) { out.assign((size_t)n, 0); return; }
    if (v == 1) { for (int i = 0; i < n; i++) out[(size_t)i] = a[(size_t)i]; return; }
    if (v == -1) {
        u64 borrow = 0;
        for (int i = 0; i < n; i++) {
            u64 av = ctx.mod[(size_t)i], bv = a[(size_t)i];
            u64 d0 = av - bv; u64 b1 = (av < bv);
            u64 d1 = d0 - borrow; u64 b2 = (d0 < borrow);
            out[(size_t)i] = d1; borrow = b1 | b2;
        }
        return;
    }
    u64 m = (u64)(v < 0 ? -v : v);
    for (int i = 0; i < n; i++) { out[(size_t)i] = 0; tmp[(size_t)i] = a[(size_t)i]; }
    while (m) {
        if (m & 1ULL) addVecMod(out, tmp, ctx.mod, n, out);
        m >>= 1;
        if (m) addVecMod(tmp, tmp, ctx.mod, n, tmp);
    }
    if (v < 0) {
        u64 borrow = 0;
        for (int i = 0; i < n; i++) {
            u64 av = ctx.mod[(size_t)i], bv = out[(size_t)i];
            u64 d0 = av - bv; u64 b1 = (av < bv);
            u64 d1 = d0 - borrow; u64 b2 = (d0 < borrow);
            out[(size_t)i] = d1; borrow = b1 | b2;
        }
    }
}
inline bool strongLucasPass(const MontCtx &ctx, const BigInt &n) {
    const int nn = ctx.n;
    // Selfridge Method A: scan D in {5, -7, 9, -11, ...} for the first D with
    // Jacobi(D, n) = -1.  (D = +/-3 is deliberately excluded from the sequence;
    // D = -3 gives Q = 1 and makes Fermat numbers false Lucas pseudoprimes.)
    long long mag = 5; int sgn = 1; int64_t D = 0; bool found = false;
    for (int it = 0; it < 2000 && mag < 100000; it++, mag += 2, sgn = -sgn) {
        D = (int64_t)(sgn * mag);
        int j = jacobiSmallD(D, n);
        if (j == 0) return false;
        if (j == -1) { found = true; break; }
    }
    if (!found) return false;
    int64_t Q = (1 - D) / 4;
    BigInt np1 = addSmall(n, 1);
    int s = (int)np1.ctz();
    BigInt dd = np1;
    dd.shrBitsInPlace((size_t)s);
    GjVec scratch((size_t)(2 * nn + 8), 0), tmp((size_t)nn, 0);
    GjVec t1((size_t)nn, 0), t2((size_t)nn, 0);
    GjVec twoM((size_t)nn, 0);
    addVecMod(ctx.oneM, ctx.oneM, ctx.mod, nn, twoM);
    const bool qOne = (Q == 1);
    const bool qNegOne = (Q == -1);
    const bool qTrivial = qOne || qNegOne;
        int qSign = 1; // when Q==-1, use sign of current Q^k
    GjVec U((size_t)nn, 0), V = ctx.oneM, Qk = ctx.oneM;
    V = twoM;
    GjVec U2((size_t)nn, 0), V2((size_t)nn, 0), Qk2((size_t)nn, 0);
    GjVec nU((size_t)nn, 0), nV((size_t)nn, 0), nQ((size_t)nn, 0);
    int ebits = (int)dd.bitLength();
    for (int bi = ebits - 1; bi >= 0; bi--) {
        montMulRaw(ctx, U.data(), V.data(), U2.data(), scratch.data());
        montSqrRaw(ctx, V.data(), V2.data(), scratch.data());
        if (!qTrivial) {
            montSqrRaw(ctx, Qk.data(), Qk2.data(), scratch.data());
            addVecMod(Qk, Qk, ctx.mod, nn, t1);
            subVecMod(V2, t1, ctx.mod, nn, V2);
        } else if (qOne || qSign > 0) {
            subVecMod(V2, twoM, ctx.mod, nn, V2);
        } else {
            addVecMod(V2, twoM, ctx.mod, nn, V2);
        }
        bool bit = dd.getBit((size_t)bi);
        if (bit) {
            addVecMod(U2, V2, ctx.mod, nn, t1);
            halveVecMod(t1, ctx.mod, nn, nU, tmp);
            mulSmallMont(ctx, U2, D, nn, t2, t1);
            addVecMod(t2, V2, ctx.mod, nn, t1);
            halveVecMod(t1, ctx.mod, nn, nV, tmp);
            if (!qTrivial) mulSmallMont(ctx, Qk2, Q, nn, nQ, t1);
            U.swap(nU); V.swap(nV);
            if (!qTrivial) Qk.swap(nQ);
        } else {
            U.swap(U2); V.swap(V2);
            if (!qTrivial) Qk.swap(Qk2);
        }
        if (qNegOne) qSign = bit ? -1 : 1;
    }
    if (vecZero(U) || vecZero(V)) return true;
    int strongSign = qNegOne ? -1 : 1;
    for (int r = 1; r < s; r++) {
        montSqrRaw(ctx, V.data(), V2.data(), scratch.data());
        if (!qTrivial) {
            montSqrRaw(ctx, Qk.data(), Qk2.data(), scratch.data());
            addVecMod(Qk, Qk, ctx.mod, nn, t1);
            subVecMod(V2, t1, ctx.mod, nn, V2);
        } else if (qOne || strongSign > 0) {
            subVecMod(V2, twoM, ctx.mod, nn, V2);
        } else {
            addVecMod(V2, twoM, ctx.mod, nn, V2);
        }
        V.swap(V2);
        if (!qTrivial) Qk.swap(Qk2);
        else if (qNegOne) strongSign = 1;
        if (vecZero(V)) return true;
    }
    return false;
}

// Small-prime trial division: pack product P of several primes into one u64; each round needs one n mod P,
// then check whether remainder is divisible by any prime; ~15-20 iterations faster than one-by-one modulo.
inline bool hasSmallPrimeFactor(const BigInt &n) {
    const std::vector<unsigned> &sp = smallTrialPrimes();
        // Trial division only up to 2000; primes above 2000 are used by nextPrime sieve.
    size_t iEnd = 1;
    while (iEnd < sp.size() && sp[iEnd] <= 2000u) iEnd++;
        size_t i = 1; // start from 2, skip even
    while (i < iEnd) {
        u64 P = 1;
        size_t j = i;
        while (j < iEnd) {
            u64 p = sp[j];
            if (P > (~0ULL) / p) break;
            P *= p;
            j++;
        }
        u64 r = modSmall(n, P);
        for (size_t k = i; k < j; k++) {
            if (r % sp[k] == 0) return true;
        }
        i = j;
    }
    return false;
}

// Sieve c+2k (k=0..B-1) by small primes; bad[k]!=0 means a small prime factor.
inline void sieveSmallPrimeOffsets(const BigInt &c, const std::vector<unsigned> &sp,
                                   int B, unsigned char *bad) {
    std::memset(bad, 0, (size_t)B);
        size_t i = 1; // skip 2, start from odd
    while (i < sp.size()) {
        u64 P = 1;
        size_t j = i;
        while (j < sp.size()) {
            u64 p = sp[j];
            if (P > (~0ULL) / p) break;
            P *= p;
            j++;
        }
        u64 r = modSmall(c, P);
        for (size_t k = i; k < j; k++) {
            u64 p = sp[k];
            u64 rp = r % p;
            u64 inv2 = (p + 1) >> 1;
            u64 k0 = ((p - rp) % p) * inv2 % p;
            for (u64 idx = k0; idx < (u64)B; idx += p) bad[(size_t)idx] = 1;
        }
        i = j;
    }
}

inline bool isProbablePrime(const BigInt &nIn, int rounds = 25) {
    BigInt n = absVal(nIn);
    if (n.d.empty()) return false;
    if (n.d.size() == 1) {
        u64 v = n.d[0];
        if (v < 2) return false;
        if (v == 2 || v == 3) return true;
        if ((v & 1ULL) == 0) return false;
        // deterministic MR for 64-bit
        u64 d = v - 1; int s = 0;
        while ((d & 1ULL) == 0) { d >>= 1; s++; }
        auto mulmod = [&](u64 a, u64 b) -> u64 {
            return (u64)(((u128)a * b) % v);
        };
        u64 bases[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
        for (int bi = 0; bi < 12; bi++) {
            u64 a = bases[bi] % v;
            if (a == 0) continue;
            u64 x = 1, b = a, e = d;
            while (e) {
                if (e & 1) x = mulmod(x, b);
                b = mulmod(b, b);
                e >>= 1;
            }
            if (x == 1 || x == v - 1) continue;
            bool comp = true;
            for (int j = 1; j < s; j++) {
                x = mulmod(x, x);
                if (x == v - 1) { comp = false; break; }
            }
            if (comp) return false;
        }
        return true;
    }
    if (n.isEven()) return false;
    if (hasSmallPrimeFactor(n)) return false;
    BigInt nm1 = subAbs(n, BigInt(1ULL));
    u64 tz = nm1.ctz();
    int s = (int)tz;
    BigInt d = nm1; d.shrBitsInPlace((size_t)s);

        // BPSW: base-2 MR + strong Lucas; when rounds>24 add rounds-24 MR rounds (matches GMP)
    int extra = rounds > 24 ? rounds - 24 : 0;
    const unsigned extra_b[] = {3,5,7,11,13,17,19,23,29,31,37};
    std::vector<BigInt> bases;
    bases.reserve((size_t)(1 + extra));
    bases.push_back(BigInt(2ULL));
    u64 seed = 88172645463325252ULL;
    for (int i = 0; i < extra; i++) {
        if (i < 11) bases.push_back(BigInt((u64)extra_b[i]));
        else {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            u64 v = (seed >> 17) | 1ULL;
            BigInt tmp((long long)(v % 1000000007ULL));
            tmp = addSmall(tmp, 1);
            bases.push_back(tmp);
        }
    }
    MontCtx ctx;
    ctx.init(n);
    const int nn = ctx.n;
    GjVec negOneM((size_t)nn, 0);
    {
        u64 borrow = 0;
        for (int i = 0; i < nn; i++) {
            u64 av = ctx.mod[(size_t)i];
            u64 bv = ctx.oneM[(size_t)i];
            u64 t = av - bv;
            u64 b1 = (av < bv);
            u64 t2 = t - borrow;
            u64 b2 = (t < borrow);
            negOneM[(size_t)i] = t2;
            borrow = b1 | b2;
        }
        if (borrow) {
                        // oneM==0 means n is composite; otherwise do Montgomery conversion nm1
            GjVec tmp((size_t)(2 * nn + 8), 0), nm((size_t)nn, 0);
            toLimbsN(nm1, nm.data(), nn);
            montMulRaw(ctx, nm.data(), ctx.R2.data(), negOneM.data(), tmp.data());
        }
    }
    int nMR = (int)bases.size();
        // Small/medium batch testing: thread pool covers ~60-85us per batch, good for 256/512/1024-bit chunks.
    if (n.d.size() < 64) {
        for (int i = 0; i < nMR; i++) {
            if (!mrPassOne(ctx, n, d, s, bases[(size_t)i], negOneM)) return false;
        }
        return strongLucasPass(ctx, n);
    }
    int totalTasks = nMR + 1;
    std::vector<unsigned char> weak((size_t)totalTasks, 0);
    volatile bool bad = false;
    parallelFor(totalTasks, [&](int tid, int nt) {
        for (int idx = tid; idx < totalTasks && !bad; idx += nt) {
            bool ok;
            if (idx < nMR) ok = mrPassOne(ctx, n, d, s, bases[(size_t)idx], negOneM);
            else ok = strongLucasPass(ctx, n);
            if (!ok) { weak[(size_t)idx] = 1; bad = true; }
        }
    });
    for (int i = 0; i < totalTasks; i++) if (weak[(size_t)i]) return false;
    return true;
}

inline BigInt nextPrime(const BigInt &nIn) {
    BigInt n = absVal(nIn);
    if (n.d.empty() || (n.d.size() == 1 && n.d[0] < 2)) return BigInt(2ULL);
    BigInt c = addSmall(n, 1);
    if (c.isEven()) c = addSmall(c, 1);
        // For each small candidate prime, sieve candidates first to avoid repeated trial division.
    if (c.d.size() <= 1 && c.d[0] <= 5000ULL) {
        while (!isProbablePrime(c, 20)) c = addSmall(c, 2);
        return c;
    }
    const std::vector<unsigned> &sp = smallTrialPrimes();
    const int B = 1024;
    const bool usePar = c.bitLength() >= 768;
    if (!usePar) {
        unsigned char bad[1024];
        for (;;) {
            sieveSmallPrimeOffsets(c, sp, B, bad);
            for (int k = 0; k < B; k++) {
                if (bad[k]) continue;
                BigInt cc = addSmall(c, (u64)(2 * k));
                if (cc.d.size() == 1) {
                    if (isProbablePrime(cc, 20)) return cc;
                    continue;
                }
                BigInt nm1 = subAbs(cc, BigInt(1ULL));
                u64 tz = nm1.ctz();
                int s = (int)tz;
                BigInt d = nm1; d.shrBitsInPlace((size_t)s);
                MontCtx ctx; ctx.init(cc);
                const int nn = ctx.n;
                GjVec negOneM((size_t)nn, 0);
                u64 borrow = 0;
                for (int ii = 0; ii < nn; ii++) {
                    u64 av = ctx.mod[(size_t)ii], bv = ctx.oneM[(size_t)ii];
                    u64 t = av - bv;
                    u64 b1 = (av < bv);
                    u64 t2 = t - borrow;
                    u64 b2 = (t < borrow);
                    negOneM[(size_t)ii] = t2; borrow = b1 | b2;
                }
                if (mrPassOne(ctx, cc, d, s, BigInt(2ULL), negOneM)) {
                    if (strongLucasPass(ctx, cc)) return cc;
                }
            }
            c = addSmall(c, (u64)(2 * B));
        }
    }
    const int CHUNK = 16;
    for (;;) {
        std::vector<unsigned char> bad((size_t)B, 0);
        sieveSmallPrimeOffsets(c, sp, B, bad.data());
        std::vector<BigInt> cand;
        cand.reserve((size_t)B / 4);
        for (int k = 0; k < B; k++) {
            if (!bad[(size_t)k]) cand.push_back(addSmall(c, (u64)(2 * k)));
        }
        int curChunk = 4;
        for (size_t base = 0; base < cand.size(); ) {
            int cnt = (int)(cand.size() - base);
            if (cnt > curChunk) cnt = curChunk;
            if (curChunk < CHUNK) curChunk = curChunk * 2 > CHUNK ? CHUNK : curChunk * 2;
            std::vector<unsigned char> pass((size_t)cnt, 0);
            parallelFor(cnt, [&](int tid, int nt) {
                for (int idx = tid; idx < cnt; idx += nt) {
                    const BigInt &cc = cand[base + (size_t)idx];
                    BigInt nm1 = subAbs(cc, BigInt(1ULL));
                    u64 tz = nm1.ctz();
                    int s = (int)tz;
                    BigInt d = nm1; d.shrBitsInPlace((size_t)s);
                    MontCtx ctx;
                    ctx.init(cc);
                    const int nn = ctx.n;
                    GjVec negOneM((size_t)nn, 0);
                    u64 borrow = 0;
                    for (int ii = 0; ii < nn; ii++) {
                        u64 av = ctx.mod[(size_t)ii], bv = ctx.oneM[(size_t)ii];
                        u64 t = av - bv;
                        u64 b1 = (av < bv);
                        u64 t2 = t - borrow;
                        u64 b2 = (t < borrow);
                        negOneM[(size_t)ii] = t2; borrow = b1 | b2;
                    }
                    if (mrPassOne(ctx, cc, d, s, BigInt(2ULL), negOneM))
                        pass[(size_t)idx] = 1;
                }
            });
            for (int j = 0; j < cnt; j++) {
                if (!pass[(size_t)j]) continue;
                if (isProbablePrime(cand[base + (size_t)j], 20))
                    return cand[base + (size_t)j];
            }
            base += (size_t)cnt;
        }
        c = addSmall(c, (u64)(2 * B));
    }
}

// Sieve table
inline BigInt PowMod(const BigInt &a, const BigInt &e, const BigInt &m) {
    return powMod(a, e, m);
}
inline bool ModInverse(const BigInt &a, const BigInt &m, BigInt &inv) {
    return modInverse(a, m, inv);
}
inline BigInt Gcd(const BigInt &a, const BigInt &b) { return gcd(a, b); }
inline BigInt Egcd(const BigInt &a, const BigInt &b, BigInt &x, BigInt &y) {
    return egcd(a, b, x, y);
}
inline bool IsProbablePrime(const BigInt &n, int rounds = 25) {
    return isProbablePrime(n, rounds);
}
inline BigInt NextPrime(const BigInt &n) { return nextPrime(n); }
