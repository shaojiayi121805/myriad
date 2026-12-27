// verify_small.cpp — 小体量矩阵正确性校验（配套 bench_small.cpp 的 n=1/2/4/8 输入）
// 对每个 n：比较 mpn_add_n / myriad_add_n / inline / BigInt add/addTo/addTmp / hot_add / hot_add_mpn，
// 以及 sub / mul 的同组实现，结果逐 limb 对齐（与 bench_small 同一 mt19937_64(20261225) 数据流）。
// 编译：g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I. -I $GMP_PREFIX/include verify_small.cpp $GMP_PREFIX/lib/libgmp.a -o verify_small.exe
#include <gmp.h>
#include "../benchmarks/gmp_c_hotpath.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;
using namespace myriadgmpc;

struct Gz {
    mpz_t z;
    Gz() { mpz_init(z); }
    ~Gz() { mpz_clear(z); }
    Gz(const Gz &) = delete;
    Gz &operator=(const Gz &) = delete;
};
static void importBig(Gz &out, const BigInt &x) {
    mpz_import(out.z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.empty() ? (const void *)0 : (const void *)x.d.data());
    if (x.neg) mpz_neg(out.z, out.z);
}

static inline u64 inline_add_seq(u64 *r, const u64 *a, const u64 *b, size_t n) {
    u64 c = 0;
    for (size_t i = 0; i < n; i++) {
        u64 s = a[i] + b[i];
        u64 c1 = (s < a[i]) ? 1 : 0;
        u64 t = s + c;
        u64 c2 = (t < s) ? 1 : 0;
        r[i] = t;
        c = c1 | c2;
    }
    return c;
}

// BigInt (绝对值) 与裸 limb 序列比较（忽略高位 0）
static bool eqLimbs(const BigInt &x, const u64 *p, size_t len, bool neg) {
    size_t l = len;
    while (l > 0 && p[l - 1] == 0) l--;
    if (x.neg != neg) return false;
    if (x.d.size() != l) return false;
    return l == 0 || std::memcmp(x.d.data(), p, l * sizeof(u64)) == 0;
}
static bool eqMpz(const BigInt &x, mpz_srcptr z) {
    long sz = z->_mp_size;
    size_t n = sz >= 0 ? (size_t)sz : (size_t)(-sz);
    if (n != x.d.size()) return false;
    if (n && std::memcmp(x.d.data(), z->_mp_d, n * sizeof(u64)) != 0) return false;
    return x.neg == (sz < 0 && n > 0);
}
static bool eqLimbs(const BigInt &a, const BigInt &b) {
    if (a.neg != b.neg || a.d.size() != b.d.size()) return false;
    return a.d.empty() || std::memcmp(a.d.data(), b.d.data(), a.d.size() * sizeof(u64)) == 0;
}

int main() {
    printf("INFO|verify_small|threads=1|MYRIAD_DISABLE_PAR=1|gmp=%s\n", gmp_version);
    const size_t Ns[4] = {1, 2, 4, 8};
    std::mt19937_64 rng(20261225ULL);
    int fails = 0, total = 0;
    for (int ni = 0; ni < 4; ni++) {
        size_t n = Ns[ni];
        BigInt A, B;
        A.d.resize(n); B.d.resize(n);
        for (size_t i = 0; i < n; i++) { A.d[i] = rng() | (1ULL << 63); B.d[i] = rng() | 1ULL; }
        A.neg = false; B.neg = false;

        alignas(64) u64 la[16], lb[16], lr[32], lr2[32];
        for (size_t i = 0; i < n; i++) { la[i] = A.d[i]; lb[i] = B.d[i]; }
        memset(lr, 0, sizeof(lr)); memset(lr2, 0, sizeof(lr2));

        Gz ga, gb, gz;
        importBig(ga, A); importBig(gb, B);
        Ws ws;
        BigInt out;

        // ---- add ----
        memset(lr, 0, sizeof(lr)); memset(lr2, 0, sizeof(lr2));
        u64 c_mpn = mpn_add_n(lr, la, lb, (mp_size_t)n);
        lr[n] = (u64)c_mpn; // mpn_add_n 的进位由返回值给出，不写入 lr[n]；这里补成完整 n+1 limb 期望值
        memset(lr2, 0, sizeof(lr2));
        u64 c_asm = myriad::myriad_add_n(lr2, la, lb, n);
        lr2[n] = (u64)c_asm;
        unsigned mask = 0;
        if (!((c_mpn == c_asm) && memcmp(lr, lr2, (n + (c_mpn ? 1 : 0)) * sizeof(u64)) == 0)) mask |= 1u;
        memset(lr2, 0, sizeof(lr2));
        u64 c_inl = inline_add_seq(lr2, la, lb, n);
        lr2[n] = (u64)c_inl;
        if (!((c_inl == c_mpn) && memcmp(lr, lr2, (n + (c_mpn ? 1 : 0)) * sizeof(u64)) == 0)) mask |= 2u;
        BigInt r_add = add(A, B);
        if (!eqLimbs(r_add, lr, n + (size_t)c_mpn, false)) mask |= 4u;
        addTo(out, A, B); if (!eqLimbs(out, r_add)) mask |= 8u;
        BigInt r_tmp = add(A, B); if (!eqLimbs(r_tmp, r_add)) mask |= 16u;
        hot_add(ws, out, A, B); if (!eqLimbs(out, r_add)) mask |= 32u;
        hot_add_mpn(out, A, B); if (!eqLimbs(out, r_add)) mask |= 64u;
        mpz_add(gz.z, ga.z, gb.z);
        c_add(gz.z, ga.z, gb.z); if (!eqMpz(r_add, gz.z)) mask |= 128u;
        bool ok = (mask == 0);
        if (mask) printf("  addmask=0x%x c_mpn=%llu c_asm=%llu c_inl=%llu dsize=%zu\n", mask,
                         (unsigned long long)c_mpn, (unsigned long long)c_asm, (unsigned long long)c_inl, r_add.d.size());
        printf("VERIFY_SMALL|n=%zu|add|%s\n", n, ok ? "OK" : "FAIL"); total++; if (!ok) fails++;

        // ---- sub (A > B 因 A 顶 limb >= 2^63 > B 顶 limb) ----
        memset(lr, 0, sizeof(lr)); memset(lr2, 0, sizeof(lr2));
        u64 b_mpn = mpn_sub_n(lr, la, lb, (mp_size_t)n);
        BigInt r_sub = sub(A, B);
        ok = (b_mpn == 0) && eqLimbs(r_sub, lr, n, false);
        subTo(out, A, B); ok = ok && eqLimbs(out, r_sub);
        BigInt r_stmp = sub(A, B); ok = ok && eqLimbs(r_stmp, r_sub);
        hot_sub(ws, out, A, B); ok = ok && eqLimbs(out, r_sub);
        hot_sub_mpn(out, A, B); ok = ok && eqLimbs(out, r_sub);
        mpz_sub(gz.z, ga.z, gb.z); ok = ok && eqMpz(r_sub, gz.z);
        printf("VERIFY_SMALL|n=%zu|sub|%s\n", n, ok ? "OK" : "FAIL"); total++; if (!ok) fails++;

        // ---- mul ----
        memset(lr, 0, sizeof(lr)); memset(lr2, 0, sizeof(lr2));
        mpn_mul(lr, la, (mp_size_t)n, lb, (mp_size_t)n);
        myriad::mulRaw(la, n, lb, n, lr2);
        ok = memcmp(lr, lr2, 2 * n * sizeof(u64)) == 0;
        BigInt r_mul = mul(A, B);
        ok = ok && eqLimbs(r_mul, lr, 2 * n, false);
        mulTo(out, A, B); ok = ok && eqLimbs(out, r_mul);
        BigInt r_mtmp = mul(A, B); ok = ok && eqLimbs(r_mtmp, r_mul);
        hot_mul_mpn(out, A, B); ok = ok && eqLimbs(out, r_mul);
        hot_mul(ws, out, A, B); ok = ok && eqLimbs(out, r_mul);
        mpz_mul(gz.z, ga.z, gb.z);
        c_mul(gz.z, ga.z, gb.z); ok = ok && eqMpz(r_mul, gz.z);
        printf("VERIFY_SMALL|n=%zu|mul|%s\n", n, ok ? "OK" : "FAIL"); total++; if (!ok) fails++;

        printf("VERIFY_SMALL_SAMPLE|n=%zu|add0=%016llx|sub0=%016llx|mul0=%016llx|mullast=%016llx\n", n,
               (unsigned long long)(r_add.d.empty() ? 0 : r_add.d[0]),
               (unsigned long long)(r_sub.d.empty() ? 0 : r_sub.d[0]),
               (unsigned long long)(r_mul.d.empty() ? 0 : r_mul.d[0]),
               (unsigned long long)(r_mul.d.empty() ? 0 : r_mul.d[r_mul.d.size() - 1]));
    }
    printf("VERIFY_SMALL_TOTAL|total=%d|fail=%d\n", total, fails);
    return fails ? 1 : 0;
}