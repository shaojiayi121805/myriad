// ============================================================
//  gmp_c_hotpath.h — 可选实验层：用 GMP C 接口（mpz_t / mpn）重写性能关键路径
// ------------------------------------------------------------
//  性质：opt-in 实验头。默认 myriad.h 构建完全不依赖 GMP；只有显式
//        #include "gmp_c_hotpath.h" 并链接 libgmp 的程序才会使用本层。
//  约束：
//    1) 不使用 mpz_class（gmpxx），不使用临时 BigInt 包装返回值；
//    2) 热点接口一律平铺 C 参数（out 在前），输出由调用方复用（Ws / out / buf）；
//    3) BigInt 输入以栈上 __mpz_struct 只读视图传入，零拷贝、不构造临时 BigInt；
//    4) 主战场为默认二进制内核（base2^64 / GjVec d / bool neg）。
// ============================================================
#ifndef MYRIAD_GMP_C_HOTPATH_H
#define MYRIAD_GMP_C_HOTPATH_H

#include <gmp.h>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include "myriad.h"

static_assert(GMP_LIMB_BITS == 64 && GMP_NAIL_BITS == 0, "gmp_c_hotpath: expects 64-bit limbs");
static_assert(sizeof(mp_limb_t) == sizeof(uint64_t), "gmp_c_hotpath: limb size mismatch");

namespace myriadgmpc {

using myriad::BigInt;
using myriad::u64;

// ------------------------------------------------------------
//  1. 平铺 C 接口（mpz_t 裸调用；输出由调用方持有复用）
// ------------------------------------------------------------
inline void c_add(mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_add(r, a, b); }
inline void c_sub(mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_sub(r, a, b); }
inline void c_mul(mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_mul(r, a, b); }
inline void c_sqr(mpz_ptr r, mpz_srcptr a) { mpz_mul(r, a, a); } // GMP 6.2.1 无 mpz_sqr
inline void c_divmod(mpz_ptr q, mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_tdiv_qr(q, r, a, b); }
inline void c_div(mpz_ptr q, mpz_srcptr a, mpz_srcptr b) { mpz_tdiv_q(q, a, b); }
inline void c_mod(mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_tdiv_r(r, a, b); }
inline void c_gcd(mpz_ptr r, mpz_srcptr a, mpz_srcptr b) { mpz_gcd(r, a, b); }
inline void c_gcdext(mpz_ptr g, mpz_ptr x, mpz_ptr y, mpz_srcptr a, mpz_srcptr b) { mpz_gcdext(g, x, y, a, b); }
inline int  c_invert(mpz_ptr inv, mpz_srcptr a, mpz_srcptr m) { return mpz_invert(inv, a, m); }
inline void c_pow_ui(mpz_ptr r, mpz_srcptr b, unsigned long e) { mpz_pow_ui(r, b, e); }
inline void c_powm(mpz_ptr r, mpz_srcptr b, mpz_srcptr e, mpz_srcptr m) { mpz_powm(r, b, e, m); }
inline void c_sqrt(mpz_ptr s, mpz_srcptr n) { mpz_sqrt(s, n); }
inline void c_sqrtrem(mpz_ptr s, mpz_ptr r, mpz_srcptr n) { mpz_sqrtrem(s, r, n); }
inline void c_fac_ui(mpz_ptr r, unsigned long n) { mpz_fac_ui(r, n); }
inline void c_mul_2exp(mpz_ptr r, mpz_srcptr a, mp_bitcnt_t s) { mpz_mul_2exp(r, a, s); }
inline void c_tdiv_q_2exp(mpz_ptr r, mpz_srcptr a, mp_bitcnt_t s) { mpz_tdiv_q_2exp(r, a, s); }
inline int  c_from_str(mpz_ptr r, const char *s, int base) { return mpz_set_str(r, s, base); }
inline char *c_to_str(char *buf, int base, mpz_srcptr z) { return mpz_get_str(buf, base, z); }

// ------------------------------------------------------------
//  2. 输出复用工作区（mpz_t 槽位一次初始化，跨调用复用容量）
// ------------------------------------------------------------
struct Ws {
    mpz_t r0, r1, r2, r3;
    Ws() { mpz_inits(r0, r1, r2, r3, (mpz_ptr)0); }
    ~Ws() { mpz_clears(r0, r1, r2, r3, (mpz_ptr)0); }
    Ws(const Ws &) = delete;
    Ws &operator=(const Ws &) = delete;
};

// ------------------------------------------------------------
//  3. BigInt <-> mpz_t 零拷贝视图 / 原地写回（不构造临时 BigInt）
// ------------------------------------------------------------
inline mp_limb_t &dummy_limb() { static mp_limb_t v = 0; return v; }

// 只读视图：直接指向 BigInt 的 limb 数组（_mp_alloc=0，只交给只读 mpz 函数）
inline void src_view(__mpz_struct &v, const BigInt &x, bool force_abs = false) {
    size_t n = x.d.size();
    v._mp_alloc = 0;
    v._mp_size = (x.neg && !force_abs) ? -(int)n : (int)n;
    v._mp_d = n ? (mp_limb_t *)(void *)x.d.data() : &dummy_limb();
}

// 写回：直接把 mpz_t 的 limb 拷进 out.d（复用 out.d 既有容量，不建临时对象）
inline void store_out(BigInt &out, mpz_srcptr z) {
    long sz = z->_mp_size;
    size_t n = sz >= 0 ? (size_t)sz : (size_t)(-sz);
    if (n) {
        out.d.resize(n);
        std::memcpy(out.d.data(), z->_mp_d, n * sizeof(u64));
        out.neg = (sz < 0);
    } else {
        out.d.clear();
        out.neg = false;
    }
}

// ------------------------------------------------------------
//  4. BigInt 热路径（GMP C 接口实现）：平铺参数 + 输出复用
// ------------------------------------------------------------
inline void hot_add(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_add(w.r0, &va, &vb); store_out(out, w.r0);
}
inline void hot_sub(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_sub(w.r0, &va, &vb); store_out(out, w.r0);
}
inline void hot_mul(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_mul(w.r0, &va, &vb); store_out(out, w.r0);
}
inline void hot_sqr(Ws &w, BigInt &out, const BigInt &a) {
    __mpz_struct va; src_view(va, a);
    mpz_mul(w.r0, &va, &va); store_out(out, w.r0);
}

// mpn 直写 out.d：不经过 mpz_t 结果槽，少一次结果拷贝
inline int mag_cmp(const BigInt &a, const BigInt &b) {
    size_t na = a.d.size(), nb = b.d.size();
    if (na != nb) return na < nb ? -1 : 1;
    for (size_t i = na; i-- > 0;)
        if (a.d[i] != b.d[i]) return a.d[i] < b.d[i] ? -1 : 1;
    return 0;
}
// out = a + b，符号/绝对值语义与 Myriad 一致；直接 mpn_add/mpn_sub 写 out.d（输出复用，无临时对象）
inline void hot_add_mpn(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { Ws w; hot_add(w, out, a, b); return; }
    size_t na = a.d.size(), nb = b.d.size();
    if (na == 0) { out.d.assign(b.d.begin(), b.d.end()); out.neg = b.neg; return; }
    if (nb == 0) { out.d.assign(a.d.begin(), a.d.end()); out.neg = a.neg; return; }
    if (a.neg == b.neg) {
        if (na >= nb) {
            out.d.resize(na + 1);
            u64 c = mpn_add(out.d.data(), a.d.data(), (mp_size_t)na, b.d.data(), (mp_size_t)nb);
            out.d[na] = c;
            if (!c) out.d.resize(na);
        } else {
            out.d.resize(nb + 1);
            u64 c = mpn_add(out.d.data(), b.d.data(), (mp_size_t)nb, a.d.data(), (mp_size_t)na);
            out.d[nb] = c;
            if (!c) out.d.resize(nb);
        }
        out.neg = a.neg;
        return;
    }
    int c = mag_cmp(a, b);
    if (c == 0) { out.d.clear(); out.neg = false; return; }
    const BigInt &x = c > 0 ? a : b;
    const BigInt &y = c > 0 ? b : a;
    size_t nx = x.d.size(), ny = y.d.size();
    out.d.resize(nx);
    mpn_sub(out.d.data(), x.d.data(), (mp_size_t)nx, y.d.data(), (mp_size_t)ny);
    out.norm();
    out.neg = out.d.empty() ? false : (c > 0 ? a.neg : !a.neg);
}
// out = a - b，同上
inline void hot_sub_mpn(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { Ws w; hot_sub(w, out, a, b); return; }
    size_t na = a.d.size(), nb = b.d.size();
    if (nb == 0) { out.d.assign(a.d.begin(), a.d.end()); out.neg = a.neg; return; }
    if (na == 0) { out.d.assign(b.d.begin(), b.d.end()); out.neg = !b.neg; return; }
    if (a.neg != b.neg) {
        if (na >= nb) {
            out.d.resize(na + 1);
            u64 c = mpn_add(out.d.data(), a.d.data(), (mp_size_t)na, b.d.data(), (mp_size_t)nb);
            out.d[na] = c;
            if (!c) out.d.resize(na);
        } else {
            out.d.resize(nb + 1);
            u64 c = mpn_add(out.d.data(), b.d.data(), (mp_size_t)nb, a.d.data(), (mp_size_t)na);
            out.d[nb] = c;
            if (!c) out.d.resize(nb);
        }
        out.neg = a.neg;
        return;
    }
    int c = mag_cmp(a, b);
    if (c == 0) { out.d.clear(); out.neg = false; return; }
    const BigInt &x = c > 0 ? a : b;
    const BigInt &y = c > 0 ? b : a;
    size_t nx = x.d.size(), ny = y.d.size();
    out.d.resize(nx);
    mpn_sub(out.d.data(), x.d.data(), (mp_size_t)nx, y.d.data(), (mp_size_t)ny);
    out.norm();
    out.neg = out.d.empty() ? false : (c > 0 ? a.neg : !a.neg);
}

inline void hot_mul_mpn(BigInt &out, const BigInt &a, const BigInt &b) {
    if (&out == &a || &out == &b) { Ws w; hot_mul(w, out, a, b); return; }
    size_t na = a.d.size(), nb = b.d.size();
    if (!na || !nb) { out.d.clear(); out.neg = false; return; }
    out.d.resize(na + nb);
    if (na >= nb)
        mpn_mul(out.d.data(), a.d.data(), (mp_size_t)na, b.d.data(), (mp_size_t)nb);
    else
        mpn_mul(out.d.data(), b.d.data(), (mp_size_t)nb, a.d.data(), (mp_size_t)na);
    out.neg = (a.neg != b.neg);
    out.norm();
}
inline void hot_sqr_mpn(BigInt &out, const BigInt &a) {
    if (&out == &a) { Ws w; hot_sqr(w, out, a); return; }
    size_t na = a.d.size();
    if (!na) { out.d.clear(); out.neg = false; return; }
    out.d.resize(2 * na);
    mpn_sqr(out.d.data(), a.d.data(), (mp_size_t)na);
    out.neg = false;
    out.norm();
}

inline void hot_divmod(Ws &w, BigInt &q, BigInt &r, const BigInt &a, const BigInt &b) {
    if (b.d.empty()) throw std::runtime_error("gmp_c_hotpath: division by zero");
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_tdiv_qr(w.r0, w.r1, &va, &vb);
    store_out(q, w.r0); store_out(r, w.r1);
}
inline void hot_div(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    if (b.d.empty()) throw std::runtime_error("gmp_c_hotpath: division by zero");
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_tdiv_q(w.r0, &va, &vb); store_out(out, w.r0);
}
inline void hot_mod(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    if (b.d.empty()) throw std::runtime_error("gmp_c_hotpath: division by zero");
    __mpz_struct va, vb; src_view(va, a); src_view(vb, b);
    mpz_tdiv_r(w.r0, &va, &vb); store_out(out, w.r0);
}
inline void hot_gcd(Ws &w, BigInt &out, const BigInt &a, const BigInt &b) {
    __mpz_struct va, vb; src_view(va, a, true); src_view(vb, b, true);
    mpz_gcd(w.r0, &va, &vb); store_out(out, w.r0);
}
// 与 Myriad 语义一致：g >= 0，g = a*x + b*y
inline void hot_gcdext(Ws &w, BigInt &g, BigInt &x, BigInt &y, const BigInt &a, const BigInt &b) {
    __mpz_struct va, vb; src_view(va, a, true); src_view(vb, b, true);
    mpz_gcdext(w.r0, w.r1, w.r2, &va, &vb);
    if (a.neg) mpz_neg(w.r1, w.r1);
    if (b.neg) mpz_neg(w.r2, w.r2);
    store_out(g, w.r0); store_out(x, w.r1); store_out(y, w.r2);
}
// 与 modInverse 语义一致：m > 0 且 m != 1；inv in [0, m)
inline bool hot_invert(Ws &w, BigInt &inv, const BigInt &a, const BigInt &m) {
    if (m.d.empty() || m.neg || (m.d.size() == 1 && m.d[0] == 1)) return false;
    __mpz_struct va, vm; src_view(va, a); src_view(vm, m);
    mpz_mod(w.r3, &va, &vm);
    if (mpz_sgn(w.r3) == 0) return false;
    if (!mpz_invert(w.r0, w.r3, &vm)) return false;
    store_out(inv, w.r0);
    return true;
}
inline void hot_pow_ui(Ws &w, BigInt &out, const BigInt &base, unsigned long e) {
    __mpz_struct vb; src_view(vb, base);
    mpz_pow_ui(w.r0, &vb, e); store_out(out, w.r0);
}
inline void hot_powm(Ws &w, BigInt &out, const BigInt &base, const BigInt &exp, const BigInt &m) {
    if (m.d.empty()) throw std::runtime_error("gmp_c_hotpath: mod zero");
    __mpz_struct vb, ve, vm; src_view(vb, base); src_view(ve, exp); src_view(vm, m, true);
    mpz_powm(w.r0, &vb, &ve, &vm); store_out(out, w.r0);
}
// Isqrt(n) = floor(sqrt(|n|))，与 Myriad 一致
inline void hot_sqrt(Ws &w, BigInt &out, const BigInt &n) {
    __mpz_struct vn; src_view(vn, n, true);
    mpz_sqrt(w.r0, &vn); store_out(out, w.r0);
}
inline void hot_fac_ui(Ws &w, BigInt &out, unsigned long n) {
    mpz_fac_ui(w.r0, n); store_out(out, w.r0);
}
inline void hot_shl(Ws &w, BigInt &out, const BigInt &a, unsigned long s) {
    __mpz_struct va; src_view(va, a);
    mpz_mul_2exp(w.r0, &va, (mp_bitcnt_t)s); store_out(out, w.r0);
}
inline void hot_shr(Ws &w, BigInt &out, const BigInt &a, unsigned long s) {
    __mpz_struct va; src_view(va, a);
    mpz_tdiv_q_2exp(w.r0, &va, (mp_bitcnt_t)s); store_out(out, w.r0);
}

// 十进制 / 任意进制：直接写入调用方复用缓冲（不返回临时 std::string）
inline void hot_from_dec(Ws &w, BigInt &out, const char *s) {
    if (*s == '+') ++s;
    if (mpz_set_str(w.r0, s, 10) != 0) throw std::invalid_argument("gmp_c_hotpath: bad dec");
    store_out(out, w.r0);
}
inline void hot_to_dec(std::string &out, const BigInt &x) {
    __mpz_struct v; src_view(v, x);
    size_t need = (size_t)mpz_sizeinbase(&v, 10) + 4;
    if (out.size() < need) out.resize(need);
    char *p = mpz_get_str(&out[0], 10, &v);
    if (p == &out[0]) {
        size_t len = need;
        while (len > 0 && out[len - 1] == '\0') --len; // 长度只差 ≤4，O(1) 定位
        out.resize(len);
    } else { out.assign(p); std::free(p); }
}
inline void hot_from_base(Ws &w, BigInt &out, const char *s, int base) {
    if (*s == '+') ++s;
    if (mpz_set_str(w.r0, s, base) != 0) throw std::invalid_argument("gmp_c_hotpath: bad digits");
    store_out(out, w.r0);
}
inline void hot_to_base(std::string &out, const BigInt &x, int base) {
    __mpz_struct v; src_view(v, x);
    size_t need = (size_t)mpz_sizeinbase(&v, base) + 4;
    if (out.size() < need) out.resize(need);
    char *p = mpz_get_str(&out[0], base, &v);
    if (p == &out[0]) {
        size_t len = need;
        while (len > 0 && out[len - 1] == '\0') --len;
        out.resize(len);
    } else { out.assign(p); std::free(p); }
}

} // namespace myriadgmpc
#endif // MYRIAD_GMP_C_HOTPATH_H