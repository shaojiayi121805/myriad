// 目标负载 4 轮交替基准：native Myriad（默认二进制内核） vs 裸 mpz_t vs 平铺 C 封装 vs BigInt 直通 GMP C 热路径
// 串行构建：加 -DMYRIAD_DISABLE_PAR=1；并行构建：省略该宏（默认线程池开启）。
// 编译（串行）：g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I. -I $GMP_PREFIX/include bench_final.cpp $GMP_PREFIX/lib/libgmp.a -o bench_final.exe
#include <gmp.h>
#include "gmp_c_hotpath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <windows.h>

using namespace myriad;
using namespace myriadgmpc;

static double g_freq = 0.0;
static double now_us() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart * 1e6 / g_freq; }
static volatile unsigned long long g_sink = 0;
static inline void keepBig(const BigInt &x) { g_sink ^= (unsigned long long)(x.d.empty() ? 0 : x.d[0]); }
static inline void keepMpz(mpz_srcptr z) { g_sink ^= (unsigned long long)(z->_mp_size ? z->_mp_d[0] : 0); }
static inline void keepStr(const std::string &s) { g_sink ^= (unsigned long long)s.size() ^ (unsigned long long)(s.empty() ? 0 : (unsigned char)s[0]); }
static inline void keepBuf(const char *p) { g_sink ^= (unsigned long long)(unsigned char)p[0] ^ ((unsigned long long)(unsigned char)p[1] << 8); }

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
static bool bigEq(const BigInt &a, const BigInt &b) {
    if (a.neg != b.neg || a.d.size() != b.d.size()) return false;
    return a.d.empty() || std::memcmp(a.d.data(), b.d.data(), a.d.size() * sizeof(u64)) == 0;
}
static bool eqMpz(const BigInt &x, mpz_srcptr z) {
    long sz = z->_mp_size;
    size_t n = sz >= 0 ? (size_t)sz : (size_t)(-sz);
    if (n != x.d.size()) return false;
    if (n && std::memcmp(x.d.data(), z->_mp_d, n * sizeof(u64)) != 0) return false;
    return x.neg == (sz < 0 && n > 0);
}
static std::string mpzStr(mpz_srcptr z, int base) {
    char *p = mpz_get_str((char *)0, base, z);
    std::string s(p ? p : "");
    std::free(p);
    return s;
}
static std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

template <class F>
static double measure(F f) { // µs/次：自动定迭代数，3 块取最小
    double t0 = now_us(); f(); double t1 = now_us();
    double first = t1 - t0;
    if (first < 0.05) first = 0.05;
    int iters;
    if (first > 20000) iters = 1;
    else if (first > 4000) iters = 3;
    else if (first > 500) iters = 20;
    else if (first > 50) iters = 200;
    else if (first > 5) iters = 2000;
    else if (first > 0.5) iters = 20000;
    else iters = 200000;
    while (first * iters < 2000.0 && iters < 4000000) iters *= 2;
    int blocks = (first > 200000.0) ? 2 : 3;
    double best = 1e300;
    for (int k = 0; k < blocks; k++) {
        double a = now_us();
        for (int i = 0; i < iters; i++) f();
        double b = now_us();
        double d = (b - a) / (double)iters;
        if (d < best) best = d;
    }
    return best;
}

struct Case {
    const char *name;
    int weight;
    bool core;
    std::function<void()> fn[4]; // 0 native / 1 gmp-bare / 2 gmp-flat / 3 bigint-gmpc
    std::function<bool()> verify;
};

static double median4(double *v) {
    double a[4] = {v[0], v[1], v[2], v[3]};
    std::sort(a, a + 4);
    return 0.5 * (a[1] + a[2]);
}

int main() {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_freq = (double)f.QuadPart;
    SetThreadAffinityMask(GetCurrentThread(), 1);

    std::vector<Case> items;
    items.reserve(32);

    // 1) add_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 101)), B = std::make_shared<BigInt>(rndDigits(10000, 102));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "add_20k"; c.weight = 6; c.core = true;
        c.fn[0] = [=] { *outn = add(*A, *B); keepBig(*outn); };
        c.fn[1] = [=] { mpz_add(gz->z, ga->z, gb->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_add(gf->z, ga->z, gb->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_add_mpn(*outb, *A, *B); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = add(*A, *B), rb; hot_add(*ws, rb, *A, *B); BigInt rbm; hot_add_mpn(rbm, *A, *B);
            mpz_add(gz->z, ga->z, gb->z); mpz_add(gf->z, ga->z, gb->z);
            return bigEq(rn, rb) && bigEq(rn, rbm) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 2) sub_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 101)), B = std::make_shared<BigInt>(rndDigits(10000, 102));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "sub_20k"; c.weight = 6; c.core = true;
        c.fn[0] = [=] { *outn = sub(*A, *B); keepBig(*outn); };
        c.fn[1] = [=] { mpz_sub(gz->z, ga->z, gb->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_sub(gf->z, ga->z, gb->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_sub_mpn(*outb, *A, *B); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = sub(*A, *B), rb; hot_sub(*ws, rb, *A, *B); BigInt rbm; hot_sub_mpn(rbm, *A, *B);
            mpz_sub(gz->z, ga->z, gb->z); mpz_sub(gf->z, ga->z, gb->z);
            return bigEq(rn, rb) && bigEq(rn, rbm) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 3) mul_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 103)), B = std::make_shared<BigInt>(rndDigits(20000, 104));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "mul_20k"; c.weight = 10; c.core = true;
        c.fn[0] = [=] { *outn = mul(*A, *B); keepBig(*outn); };
        c.fn[1] = [=] { mpz_mul(gz->z, ga->z, gb->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_mul(gf->z, ga->z, gb->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_mul_mpn(*outb, *A, *B); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = mul(*A, *B), rb; hot_mul_mpn(rb, *A, *B); Ws w; BigInt rb2; hot_mul(w, rb2, *A, *B);
            mpz_mul(gz->z, ga->z, gb->z); mpz_mul(gf->z, ga->z, gb->z);
            return bigEq(rn, rb) && bigEq(rn, rb2) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 4) sqr_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 105));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "sqr_20k"; c.weight = 6; c.core = true;
        c.fn[0] = [=] { *outn = mul(*A, *A); keepBig(*outn); };
        c.fn[1] = [=] { mpz_mul(gz->z, ga->z, ga->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_sqr(gf->z, ga->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_sqr_mpn(*outb, *A); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = mul(*A, *A), rb; hot_sqr_mpn(rb, *A); Ws w; BigInt rb2; hot_sqr(w, rb2, *A);
            mpz_mul(gz->z, ga->z, ga->z); c_sqr(gf->z, ga->z);
            return bigEq(rn, rb) && bigEq(rn, rb2) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 5) divmod_40k_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(40000, 106)), B = std::make_shared<BigInt>(rndDigits(20000, 107));
        auto qn = std::make_shared<BigInt>(), rn = std::make_shared<BigInt>();
        auto qb = std::make_shared<BigInt>(), rb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>();
        auto gq = std::make_shared<Gz>(), gr = std::make_shared<Gz>(), gfq = std::make_shared<Gz>(), gfr = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "divmod_40k_20k"; c.weight = 8; c.core = true;
        c.fn[0] = [=] { divmod(*A, *B, *qn, *rn); keepBig(*qn); keepBig(*rn); };
        c.fn[1] = [=] { mpz_tdiv_qr(gq->z, gr->z, ga->z, gb->z); keepMpz(gq->z); keepMpz(gr->z); };
        c.fn[2] = [=] { c_divmod(gfq->z, gfr->z, ga->z, gb->z); keepMpz(gfq->z); keepMpz(gfr->z); };
        c.fn[3] = [=] { hot_divmod(*ws, *qb, *rb, *A, *B); keepBig(*qb); keepBig(*rb); };
        c.verify = [=] {
            BigInt xq, xr; divmod(*A, *B, xq, xr);
            Ws w; BigInt bq, br; hot_divmod(w, bq, br, *A, *B);
            mpz_tdiv_qr(gq->z, gr->z, ga->z, gb->z); c_divmod(gfq->z, gfr->z, ga->z, gb->z);
            return bigEq(xq, bq) && bigEq(xr, br) && eqMpz(xq, gq->z) && eqMpz(xr, gr->z) && eqMpz(xq, gfq->z) && eqMpz(xr, gfr->z);
        };
        items.push_back(c);
    }
    // 6) gcd_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 108)), B = std::make_shared<BigInt>(rndDigits(20000, 109));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "gcd_20k"; c.weight = 7; c.core = true;
        c.fn[0] = [=] { *outn = gcd(*A, *B); keepBig(*outn); };
        c.fn[1] = [=] { mpz_gcd(gz->z, ga->z, gb->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_gcd(gf->z, ga->z, gb->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_gcd(*ws, *outb, *A, *B); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = gcd(*A, *B), rb; hot_gcd(*ws, rb, *A, *B);
            mpz_gcd(gz->z, ga->z, gb->z); c_gcd(gf->z, ga->z, gb->z);
            return bigEq(rn, rb) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 7) parseDec_20k
    {
        auto S = std::make_shared<std::string>(rndDigits(20000, 110));
        auto outb = std::make_shared<BigInt>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "parseDec_20k"; c.weight = 5; c.core = true;
        c.fn[0] = [=] { BigInt r(*S); keepBig(r); };
        c.fn[1] = [=] { mpz_set_str(gz->z, S->c_str(), 10); keepMpz(gz->z); };
        c.fn[2] = [=] { c_from_str(gf->z, S->c_str(), 10); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_from_dec(*ws, *outb, S->c_str()); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn(*S), rb; hot_from_dec(*ws, rb, S->c_str());
            mpz_set_str(gz->z, S->c_str(), 10); c_from_str(gf->z, S->c_str(), 10);
            return bigEq(rn, rb) && eqMpz(rn, gz->z) && eqMpz(rn, gf->z);
        };
        items.push_back(c);
    }
    // 8) toDec_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 111));
        auto ga = std::make_shared<Gz>(); importBig(*ga, *A);
        auto buf = std::make_shared<std::vector<char> >(1 << 20, 0);
        auto sbig = std::make_shared<std::string>();
        Case c; c.name = "toDec_20k"; c.weight = 5; c.core = true;
        c.fn[0] = [=] { keepStr(A->toDec()); };
        c.fn[1] = [=] { keepBuf(mpz_get_str(buf->data(), 10, ga->z)); };
        c.fn[2] = [=] { keepBuf(c_to_str(buf->data(), 10, ga->z)); };
        c.fn[3] = [=] { hot_to_dec(*sbig, *A); keepStr(*sbig); };
        c.verify = [=] {
            std::string rn = A->toDec(), rb; hot_to_dec(rb, *A);
            std::string sg = mpzStr(ga->z, 10), sf = mpzStr(ga->z, 10);
            return rn == rb && rn == sg && rn == sf;
        };
        items.push_back(c);
    }
    // 9) mul_100k
    {
        auto A = std::make_shared<BigInt>(rndDigits(100000, 112)), B = std::make_shared<BigInt>(rndDigits(100000, 113));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "mul_100k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { *outn = mul(*A, *B); keepBig(*outn); };
        c.fn[1] = [=] { mpz_mul(gz->z, ga->z, gb->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_mul(gf->z, ga->z, gb->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_mul_mpn(*outb, *A, *B); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = mul(*A, *B), rb; hot_mul_mpn(rb, *A, *B);
            mpz_mul(gz->z, ga->z, gb->z);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 10) sqr_100k
    {
        auto A = std::make_shared<BigInt>(rndDigits(100000, 114));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gz = std::make_shared<Gz>();
        importBig(*ga, *A);
        Case c; c.name = "sqr_100k"; c.weight = 3; c.core = false;
        c.fn[0] = [=] { *outn = mul(*A, *A); keepBig(*outn); };
        c.fn[1] = [=] { mpz_mul(gz->z, ga->z, ga->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_sqr(gz->z, ga->z); keepMpz(gz->z); };
        c.fn[3] = [=] { hot_sqr_mpn(*outb, *A); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = mul(*A, *A), rb; hot_sqr_mpn(rb, *A);
            mpz_mul(gz->z, ga->z, ga->z);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 11) divmod_100k_50k
    {
        auto A = std::make_shared<BigInt>(rndDigits(100000, 115)), B = std::make_shared<BigInt>(rndDigits(50000, 116));
        auto qn = std::make_shared<BigInt>(), rn = std::make_shared<BigInt>();
        auto qb = std::make_shared<BigInt>(), rb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb = std::make_shared<Gz>();
        auto gq = std::make_shared<Gz>(), gr = std::make_shared<Gz>(), gfq = std::make_shared<Gz>(), gfr = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "divmod_100k_50k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { divmod(*A, *B, *qn, *rn); keepBig(*qn); keepBig(*rn); };
        c.fn[1] = [=] { mpz_tdiv_qr(gq->z, gr->z, ga->z, gb->z); keepMpz(gq->z); keepMpz(gr->z); };
        c.fn[2] = [=] { c_divmod(gfq->z, gfr->z, ga->z, gb->z); keepMpz(gfq->z); keepMpz(gfr->z); };
        c.fn[3] = [=] { hot_divmod(*ws, *qb, *rb, *A, *B); keepBig(*qb); keepBig(*rb); };
        c.verify = [=] {
            BigInt xq, xr; divmod(*A, *B, xq, xr);
            Ws w; BigInt bq, br; hot_divmod(w, bq, br, *A, *B);
            mpz_tdiv_qr(gq->z, gr->z, ga->z, gb->z);
            return bigEq(xq, bq) && bigEq(xr, br) && eqMpz(xq, gq->z) && eqMpz(xr, gr->z);
        };
        items.push_back(c);
    }
    // 12) egcd_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 117)), B = std::make_shared<BigInt>(rndDigits(20000, 118));
        auto gn = std::make_shared<BigInt>(), xn = std::make_shared<BigInt>(), yn = std::make_shared<BigInt>();
        auto gb = std::make_shared<BigInt>(), xb = std::make_shared<BigInt>(), yb = std::make_shared<BigInt>();
        auto ga = std::make_shared<Gz>(), gb2 = std::make_shared<Gz>();
        auto gg = std::make_shared<Gz>(), gx = std::make_shared<Gz>(), gy = std::make_shared<Gz>();
        auto gfg = std::make_shared<Gz>(), gfx = std::make_shared<Gz>(), gfy = std::make_shared<Gz>();
        importBig(*ga, *A); importBig(*gb2, *B);
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "egcd_20k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { *gn = egcd(*A, *B, *xn, *yn); keepBig(*gn); keepBig(*xn); keepBig(*yn); };
        c.fn[1] = [=] { mpz_gcdext(gg->z, gx->z, gy->z, ga->z, gb2->z); keepMpz(gg->z); keepMpz(gx->z); keepMpz(gy->z); };
        c.fn[2] = [=] { c_gcdext(gfg->z, gfx->z, gfy->z, ga->z, gb2->z); keepMpz(gfg->z); keepMpz(gfx->z); keepMpz(gfy->z); };
        c.fn[3] = [=] { hot_gcdext(*ws, *gb, *xb, *yb, *A, *B); keepBig(*gb); keepBig(*xb); keepBig(*yb); };
        c.verify = [=] {
            BigInt xg, xx, xy; xg = egcd(*A, *B, xx, xy);
            Ws w; BigInt bg, bx, by; hot_gcdext(w, bg, bx, by, *A, *B);
            BigInt gg2 = gcd(*A, *B);
            BigInt l = add(mul(*A, bx), mul(*B, by));
            return bg.neg == false && cmp(xg, bg) == 0 && cmp(xg, gg2) == 0 && cmp(l, bg) == 0;
        };
        items.push_back(c);
    }
    // 13) modinv_20k
    {
        std::string sm = rndDigits(20000, 119);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        auto M = std::make_shared<BigInt>(sm);
        auto gm = std::make_shared<Gz>(); importBig(*gm, *M);
        std::string sa;
        std::shared_ptr<BigInt> A;
        auto ga = std::make_shared<Gz>();
        auto gtmp = std::make_shared<Gz>();
        for (unsigned seed = 120; ; seed++) {
            sa = rndDigits(20000, seed);
            A = std::make_shared<BigInt>(sa);
            importBig(*ga, *A);
            if (mpz_invert(gtmp->z, ga->z, gm->z) != 0) break;
            if (seed > 200) break;
        }
        auto invn = std::make_shared<BigInt>(), invb = std::make_shared<BigInt>();
        auto gi = std::make_shared<Gz>(), gfi = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "modinv_20k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { bool ok = ModInverse(*A, *M, *invn); keepBig(*invn); g_sink ^= ok ? 1ULL : 0ULL; };
        c.fn[1] = [=] { int ok = mpz_invert(gi->z, ga->z, gm->z); keepMpz(gi->z); g_sink ^= ok ? 1ULL : 0ULL; };
        c.fn[2] = [=] { int ok = c_invert(gfi->z, ga->z, gm->z); keepMpz(gfi->z); g_sink ^= ok ? 1ULL : 0ULL; };
        c.fn[3] = [=] { bool ok = hot_invert(*ws, *invb, *A, *M); keepBig(*invb); g_sink ^= ok ? 1ULL : 0ULL; };
        c.verify = [=] {
            BigInt rn; bool ok1 = ModInverse(*A, *M, rn);
            Ws w; BigInt rb; bool ok2 = hot_invert(w, rb, *A, *M);
            int ok3 = mpz_invert(gi->z, ga->z, gm->z);
            return ok1 && ok2 && ok3 != 0 && bigEq(rn, rb) && eqMpz(rn, gi->z);
        };
        items.push_back(c);
    }
    // 14) powm_2048b
    {
        std::string sm = rndDigits(617, 130);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        sm[0] = '9';
        std::string se = rndDigits(617, 131), sb = rndDigits(617, 132);
        auto M = std::make_shared<BigInt>(sm), E = std::make_shared<BigInt>(se), B = std::make_shared<BigInt>(sb);
        auto gm = std::make_shared<Gz>(), ge = std::make_shared<Gz>(), gb = std::make_shared<Gz>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*gm, *M); importBig(*ge, *E); importBig(*gb, *B);
        // 底数先对 m 取模，避免 GMP 与 Myriad 在负/超大底数上的边界差异
        mpz_mod(gb->z, gb->z, gm->z);
        *B = BigInt(mpzStr(gb->z, 10));
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "powm_2048b"; c.weight = 5; c.core = false;
        c.fn[0] = [=] { *outn = powMod(*B, *E, *M); keepBig(*outn); };
        c.fn[1] = [=] { mpz_powm(gz->z, gb->z, ge->z, gm->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_powm(gf->z, gb->z, ge->z, gm->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_powm(*ws, *outb, *B, *E, *M); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = powMod(*B, *E, *M), rb; hot_powm(*ws, rb, *B, *E, *M);
            mpz_powm(gz->z, gb->z, ge->z, gm->z);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 15) pow_3e300k
    {
        auto B = std::make_shared<BigInt>(3);
        auto g3 = std::make_shared<Gz>(); importBig(*g3, *B);
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        const unsigned long E = 300000UL;
        Case c; c.name = "pow_3e300k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { *outn = expr::powU(*B, (u64)E); keepBig(*outn); };
        c.fn[1] = [=] { mpz_ui_pow_ui(gz->z, 3UL, E); keepMpz(gz->z); };
        c.fn[2] = [=] { c_pow_ui(gf->z, g3->z, E); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_pow_ui(*ws, *outb, *B, E); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = expr::powU(*B, (u64)E), rb; hot_pow_ui(*ws, rb, *B, E);
            mpz_ui_pow_ui(gz->z, 3UL, E);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 16) sqrt_20k
    {
        auto N = std::make_shared<BigInt>(rndDigits(20000, 133));
        auto gn = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*gn, *N);
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "sqrt_20k"; c.weight = 4; c.core = false;
        c.fn[0] = [=] { *outn = Isqrt(*N); keepBig(*outn); };
        c.fn[1] = [=] { mpz_sqrt(gz->z, gn->z); keepMpz(gz->z); };
        c.fn[2] = [=] { c_sqrt(gf->z, gn->z); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_sqrt(*ws, *outb, *N); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = Isqrt(*N), rb; hot_sqrt(*ws, rb, *N);
            mpz_sqrt(gz->z, gn->z);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 17) fac_100000
    {
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        const unsigned long N = 100000UL;
        Case c; c.name = "fac_100000"; c.weight = 3; c.core = false;
        c.fn[0] = [=] { *outn = expr::facU((u64)N); keepBig(*outn); };
        c.fn[1] = [=] { mpz_fac_ui(gz->z, N); keepMpz(gz->z); };
        c.fn[2] = [=] { c_fac_ui(gf->z, N); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_fac_ui(*ws, *outb, N); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = expr::facU((u64)N), rb; hot_fac_ui(*ws, rb, N);
            mpz_fac_ui(gz->z, N);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 18) parseHex_30k
    {
        auto A0 = std::make_shared<BigInt>(rndDigits(30000, 134));
        auto HEX = std::make_shared<std::string>("0x" + A0->toHex());
        auto PLAIN = std::make_shared<std::string>(A0->toHex());
        auto outb = std::make_shared<BigInt>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "parseHex_30k"; c.weight = 3; c.core = false;
        c.fn[0] = [=] { BigInt r(*HEX); keepBig(r); };
        c.fn[1] = [=] { mpz_set_str(gz->z, PLAIN->c_str(), 16); keepMpz(gz->z); };
        c.fn[2] = [=] { c_from_str(gf->z, PLAIN->c_str(), 16); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_from_base(*ws, *outb, PLAIN->c_str(), 16); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn(*HEX), rb; hot_from_base(*ws, rb, PLAIN->c_str(), 16);
            mpz_set_str(gz->z, PLAIN->c_str(), 16);
            return bigEq(rn, *A0) && bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 19) toHex_30k
    {
        auto A = std::make_shared<BigInt>(rndDigits(30000, 134));
        auto ga = std::make_shared<Gz>(); importBig(*ga, *A);
        auto buf = std::make_shared<std::vector<char> >(1 << 20, 0);
        auto sbig = std::make_shared<std::string>();
        Case c; c.name = "toHex_30k"; c.weight = 3; c.core = false;
        c.fn[0] = [=] { keepStr(A->toHex()); };
        c.fn[1] = [=] { keepBuf(mpz_get_str(buf->data(), 16, ga->z)); };
        c.fn[2] = [=] { keepBuf(c_to_str(buf->data(), 16, ga->z)); };
        c.fn[3] = [=] { hot_to_base(*sbig, *A, 16); keepStr(*sbig); };
        c.verify = [=] {
            std::string rn = A->toHex(), rb; hot_to_base(rb, *A, 16);
            std::string sg = mpzStr(ga->z, 16);
            return rn == rb && rn == sg;
        };
        items.push_back(c);
    }
    // 20) toBase36_20k
    {
        auto A = std::make_shared<BigInt>(rndDigits(20000, 135));
        auto ga = std::make_shared<Gz>(); importBig(*ga, *A);
        auto buf = std::make_shared<std::vector<char> >(1 << 20, 0);
        auto sbig = std::make_shared<std::string>();
        Case c; c.name = "toBase36_20k"; c.weight = 2; c.core = false;
        c.fn[0] = [=] { keepStr(ToBase(*A, 36)); };
        c.fn[1] = [=] { keepBuf(mpz_get_str(buf->data(), 36, ga->z)); };
        c.fn[2] = [=] { keepBuf(c_to_str(buf->data(), 36, ga->z)); };
        c.fn[3] = [=] { hot_to_base(*sbig, *A, 36); keepStr(*sbig); };
        c.verify = [=] {
            std::string rn = ToBase(*A, 36), rb; hot_to_base(rb, *A, 36);
            std::string sg = mpzStr(ga->z, 36);
            return rn == rb && rn == sg;
        };
        items.push_back(c);
    }
    // 21) parseBase36_20k
    {
        auto A0 = std::make_shared<BigInt>(rndDigits(20000, 135));
        auto S36 = std::make_shared<std::string>(ToBase(*A0, 36));
        auto outb = std::make_shared<BigInt>();
        auto gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        auto ws = std::make_shared<Ws>();
        Case c; c.name = "parseBase36_20k"; c.weight = 2; c.core = false;
        c.fn[0] = [=] { BigInt r = FromBase(*S36, 36); keepBig(r); };
        c.fn[1] = [=] { mpz_set_str(gz->z, S36->c_str(), 36); keepMpz(gz->z); };
        c.fn[2] = [=] { c_from_str(gf->z, S36->c_str(), 36); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_from_base(*ws, *outb, S36->c_str(), 36); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = FromBase(*S36, 36), rb; hot_from_base(*ws, rb, S36->c_str(), 36);
            mpz_set_str(gz->z, S36->c_str(), 36);
            return bigEq(rn, *A0) && bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 22) shl_100k
    {
        auto A = std::make_shared<BigInt>(rndDigits(100000, 136));
        auto ga = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A);
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ws = std::make_shared<Ws>();
        const size_t S = 12345;
        Case c; c.name = "shl_100k"; c.weight = 1; c.core = false;
        c.fn[0] = [=] { *outn = shlBits(*A, S); keepBig(*outn); };
        c.fn[1] = [=] { mpz_mul_2exp(gz->z, ga->z, S); keepMpz(gz->z); };
        c.fn[2] = [=] { c_mul_2exp(gf->z, ga->z, S); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_shl(*ws, *outb, *A, (unsigned long)S); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = shlBits(*A, S), rb; hot_shl(*ws, rb, *A, (unsigned long)S);
            mpz_mul_2exp(gz->z, ga->z, S);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }
    // 23) shr_100k
    {
        auto A = std::make_shared<BigInt>(rndDigits(100000, 136));
        auto ga = std::make_shared<Gz>(), gz = std::make_shared<Gz>(), gf = std::make_shared<Gz>();
        importBig(*ga, *A);
        auto outn = std::make_shared<BigInt>(), outb = std::make_shared<BigInt>();
        auto ws = std::make_shared<Ws>();
        const size_t S = 12345;
        Case c; c.name = "shr_100k"; c.weight = 1; c.core = false;
        c.fn[0] = [=] { *outn = shrBits(*A, S); keepBig(*outn); };
        c.fn[1] = [=] { mpz_tdiv_q_2exp(gz->z, ga->z, S); keepMpz(gz->z); };
        c.fn[2] = [=] { c_tdiv_q_2exp(gf->z, ga->z, S); keepMpz(gf->z); };
        c.fn[3] = [=] { hot_shr(*ws, *outb, *A, (unsigned long)S); keepBig(*outb); };
        c.verify = [=] {
            BigInt rn = shrBits(*A, S), rb; hot_shr(*ws, rb, *A, (unsigned long)S);
            mpz_tdiv_q_2exp(gz->z, ga->z, S);
            return bigEq(rn, rb) && eqMpz(rn, gz->z);
        };
        items.push_back(c);
    }

    if (const char *only = std::getenv("GJ_ONLY")) {
        std::string list = std::string(",") + only + ",";
        std::vector<Case> f;
        for (size_t i = 0; i < items.size(); i++) {
            std::string nm = std::string(",") + items[i].name + ",";
            if (list.find(nm) != std::string::npos) f.push_back(items[i]);
        }
        items.swap(f);
    }
    int n = (int)items.size();
    printf("INFO|items=%d|parallel=%s|gmp=%s\n", n,
           MYRIAD_DISABLE_PAR ? "off(MYRIAD_DISABLE_PAR=1)" : "on(default thread pool)",
           gmp_version);
    int totalW = 0;
    int verifyFails = 0;
    for (int i = 0; i < n; i++) {
        totalW += items[i].weight;
        bool ok = false;
        try { ok = items[i].verify(); } catch (const std::exception &e) { printf("VERIFY_EXC|%s|%s\n", items[i].name, e.what()); }
        printf("VERIFY|%s|%s\n", items[i].name, ok ? "OK" : "FAIL");
        fflush(stdout);
        if (!ok) verifyFails++;
    }
    printf("VERIFY_TOTAL|fail=%d|weight_sum=%d\n", verifyFails, totalW);
    fflush(stdout);

    const int R = 4;
    const char *cn[4] = {"native", "gmp", "flat", "big"};
    std::vector<std::vector<std::vector<double> > > res(n, std::vector<std::vector<double> >(R, std::vector<double>(4, 0.0)));
    for (int r = 0; r < R; r++) {
        printf("=== ROUND %d ===\n", r + 1);
        fflush(stdout);
        for (int i = 0; i < n; i++) {
            for (int k = 0; k < 4; k++) {
                int c = (k + r) % 4;
                double us = measure(items[i].fn[c]);
                res[i][r][c] = us;
                printf("ROUND|%d|%s|%s|%.6f\n", r + 1, items[i].name, cn[c], us);
            }
            fflush(stdout);
        }
    }

    double wsum = 0.0, logn = 0.0, logb = 0.0, logh = 0.0, logf = 0.0;
    double maxCoreN = 0.0, maxCoreB = 0.0, maxCoreH = 0.0;
    double bestRatio[32];
    for (int i = 0; i < n; i++) {
        double med[4];
        for (int c = 0; c < 4; c++) { double v[4] = {res[i][0][c], res[i][1][c], res[i][2][c], res[i][3][c]}; med[c] = median4(v); }
        double rn_ = med[0] / med[1], rf_ = med[2] / med[1], rb_ = med[3] / med[1];
        double best = rn_ < rb_ ? rn_ : rb_;
        const char *bs = rn_ <= rb_ ? "native" : "big";
        bestRatio[i] = best;
        wsum += items[i].weight;
        logn += items[i].weight * std::log(rn_);
        logb += items[i].weight * std::log(rb_);
        logf += items[i].weight * std::log(rf_);
        logh += items[i].weight * std::log(best);
        if (items[i].core) {
            if (rn_ > maxCoreN) maxCoreN = rn_;
            if (rb_ > maxCoreB) maxCoreB = rb_;
            if (best > maxCoreH) maxCoreH = best;
        }
        printf("ITEM|%s|w=%d|core=%d|native_us=%.6f|gmp_us=%.6f|flat_us=%.6f|big_us=%.6f|native_ratio=%.4f|flat_ratio=%.4f|big_ratio=%.4f|best_ratio=%.4f|best_src=%s\n",
               items[i].name, items[i].weight, items[i].core ? 1 : 0, med[0], med[1], med[2], med[3], rn_, rf_, rb_, best, bs);
        fflush(stdout);
    }
    printf("SUMMARY|weight_sum=%.0f|geo_native=%.4f|geo_big=%.4f|geo_flat=%.4f|geo_hybrid=%.4f|max_core_native=%.4f|max_core_big=%.4f|max_core_hybrid=%.4f|verify_fails=%d\n",
           wsum, std::exp(logn / wsum), std::exp(logb / wsum), std::exp(logf / wsum), std::exp(logh / wsum),
           maxCoreN, maxCoreB, maxCoreH, verifyFails);
    return 0;
}