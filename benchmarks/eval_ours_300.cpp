// eval_ours_300.cpp — “只测我方库”基线评测器（当前 myriad.h 口径，C++11）。
//
// 口径沿用 20261227 冻结版 eval_ours.cpp：
//   - 23 个目标项；每轮（round）对每项取一次 native 计时样本；
//   - GMP(mpz_t) 仅用于正确性校验，不计时；
//   - 每轮前后各跑一次哨兵（纯整数依赖链），输出 ns_min / ns_mean 供漂移剔除；
//   - 整轮 cpu_frac = 线程CPU增量/墙钟增量，<0.97 视为被抢占/迁核。
// 本文件与冻结版的差异：namespace 由 gjbin/gjgmpc 改为 myriad；删除旧内部 hot_*
// 平铺列（当前头文件无该层计时列），只保留 native 列 + mpz 校验。
//
// 编译（Windows，zig c++）：
//   zig c++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 \
//       -I <repo> -I <gmp-prefix>\include eval_ours_300.cpp \
//       <gmp-prefix>\lib\libgmp.a -o eval_ours_300.exe
//
// 环境变量：
//   GJ_CORE  绑定逻辑核（默认 12）
//   GJ_ROUNDS 轮数（默认 60）
//   GJ_ONLY  逗号分隔的只跑项（缺省全 23 项）
//   GJ_TAG   日志标签（默认 ours300）

#include <gmp.h>
#include "myriad.h"
#include "sentinel.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <windows.h>

using namespace myriad;

static double g_freq = 0.0;
static double now_us() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e6 / g_freq;
}
static volatile unsigned long long g_sink = 0;
static inline void keepBig(const BigInt &x) { g_sink ^= (unsigned long long)(x.d.empty() ? 0 : x.d[0]); }
static inline void keepStr(const std::string &s) { g_sink ^= (unsigned long long)(s.empty() ? 0 : s[0]); }

template <class F>
static double measure_ns(F f) {
    double t0 = now_us(); f(); double t1 = now_us();
    double first = t1 - t0;
    if (first < 0.0005) first = 0.0005;
    int iters;
    if (first > 20000) iters = 1;
    else if (first > 4000) iters = 3;
    else if (first > 500) iters = 20;
    else if (first > 50) iters = 200;
    else if (first > 5) iters = 2000;
    else if (first > 0.5) iters = 20000;
    else if (first > 0.05) iters = 200000;
    else iters = 1000000;
    while (first * iters < 1000.0 && iters < 8000000) iters *= 2;
    double best = 1e300;
    for (int k = 0; k < 3; k++) {
        double a = now_us();
        for (int i = 0; i < iters; i++) f();
        double b = now_us();
        double d = (b - a) * 1000.0 / (double)iters; // ns
        if (d < best) best = d;
    }
    return best;
}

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
static bool eqMpz(const Gz &a, const BigInt &b) {
    Gz bb; importBig(bb, b);
    return mpz_cmp(a.z, bb.z) == 0;
}

static std::string rnd_dec(std::mt19937_64 &rng, size_t n) {
    std::string s(n, '0');
    s[0] = char('1' + int(rng() % 9));
    for (size_t i = 1; i < n; ++i) s[i] = char('0' + int(rng() % 10));
    return s;
}
static std::string rnd_hex(std::mt19937_64 &rng, size_t n) {
    static const char h[] = "0123456789abcdef";
    std::string s(n, '0');
    s[0] = char('1' + int(rng() % 9));
    for (size_t i = 1; i < n; ++i) s[i] = h[rng() & 15];
    return s;
}

struct Case {
    std::string name;
    std::function<BigInt()> bigFn;    // 计时（返回 BigInt），可空
    std::function<std::string()> strFn; // 计时（返回字符串），可空
    std::function<void()> verify;    // 正确性校验（GMP 侧）
};

int main(int argc, char **argv) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_freq = (double)f.QuadPart;

    DWORD core = 12;
    if (const char *e = std::getenv("GJ_CORE")) core = (DWORD)std::strtoul(e, nullptr, 10);
    long long rounds = 60;
    if (const char *e = std::getenv("GJ_ROUNDS")) rounds = std::atoll(e);
    std::string tag = "ours300";
    if (const char *e = std::getenv("GJ_TAG")) tag = e;
    std::string only;
    if (const char *e = std::getenv("GJ_ONLY")) only = e;

    SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)(1ULL << core));

    std::mt19937_64 rng(20261227ULL);

    // ---------- 输入（固定种子，跨轮复用） ----------
    BigInt A20(rnd_dec(rng, 20000)), B20(rnd_dec(rng, 10000));
    BigInt A100(rnd_dec(rng, 100000)), B100(rnd_dec(rng, 50000));
    BigInt N20(rnd_dec(rng, 20000));
    BigInt MM(rnd_dec(rng, 20000));
    {
        std::string s = MM.toDec();
        s.back() = '7'; MM = BigInt(s);
    }
    BigInt AM = modPos(BigInt(rnd_dec(rng, 20000)), MM);
    {
        int tries = 0;
        while (!gcd(AM, MM).isOne() && tries++ < 20) AM = add(AM, BigInt(1ULL));
        if (!gcd(AM, MM).isOne()) AM = sub(MM, BigInt(1ULL));
    }
    BigInt BPM(rnd_dec(rng, 617));
    BigInt EPM(rnd_dec(rng, 617));
    BigInt MPM(rnd_dec(rng, 617));
    {
        std::string s = MPM.toDec(); s.back() = '7'; MPM = BigInt(s);
    }
    BigInt PWB(rnd_dec(rng, 30));
    std::string S20 = A20.toDec();
    std::string H30 = rnd_hex(rng, 30000);
    BigInt AH30("0x" + H30);
    std::string S36 = ToBase(A20, 36);

    std::vector<Case> cases;

    // 1 add_20k
    cases.push_back({"add_20k", [&]() { return add(A20, B20); }, nullptr, [&]() {
        Gz ga, gb, gc; importBig(ga, A20); importBig(gb, B20); mpz_add(gc.z, ga.z, gb.z);
        keepBig(add(A20, B20)); if (!eqMpz(gc, add(A20, B20))) throw std::runtime_error("add_20k");
    }});
    // 2 sub_20k
    cases.push_back({"sub_20k", [&]() { return sub(A20, B20); }, nullptr, [&]() {
        Gz ga, gb, gc; importBig(ga, A20); importBig(gb, B20); mpz_sub(gc.z, ga.z, gb.z);
        keepBig(sub(A20, B20)); if (!eqMpz(gc, sub(A20, B20))) throw std::runtime_error("sub_20k");
    }});
    // 3 mul_20k
    cases.push_back({"mul_20k", [&]() { return mul(A20, B20); }, nullptr, [&]() {
        Gz ga, gb, gc; importBig(ga, A20); importBig(gb, B20); mpz_mul(gc.z, ga.z, gb.z);
        keepBig(mul(A20, B20)); if (!eqMpz(gc, mul(A20, B20))) throw std::runtime_error("mul_20k");
    }});
    // 4 sqr_20k
    cases.push_back({"sqr_20k", [&]() { return mul(A20, A20); }, nullptr, [&]() {
        Gz ga, gc; importBig(ga, A20); mpz_mul(gc.z, ga.z, ga.z);
        keepBig(mul(A20, A20)); if (!eqMpz(gc, mul(A20, A20))) throw std::runtime_error("sqr_20k");
    }});
    // 5 divmod_40k_20k
    cases.push_back({"divmod_40k_20k", [&]() {
        BigInt q, r; divmod(A20, B20, q, r); return q;
    }, nullptr, [&]() {
        BigInt q, r; divmod(A20, B20, q, r);
        Gz ga, gb, gq, gr; importBig(ga, A20); importBig(gb, B20);
        mpz_tdiv_qr(gq.z, gr.z, ga.z, gb.z);
        if (!eqMpz(gq, q) || !eqMpz(gr, r)) throw std::runtime_error("divmod_40k_20k");
    }});
    // 6 gcd_20k
    cases.push_back({"gcd_20k", [&]() { return gcd(A20, B20); }, nullptr, [&]() {
        Gz ga, gb, gc; importBig(ga, A20); importBig(gb, B20); mpz_gcd(gc.z, ga.z, gb.z);
        keepBig(gcd(A20, B20)); if (!eqMpz(gc, gcd(A20, B20))) throw std::runtime_error("gcd_20k");
    }});
    // 7 parseDec_20k
    cases.push_back({"parseDec_20k", [&]() { return BigInt(S20); }, nullptr, [&]() {
        Gz ga; mpz_set_str(ga.z, S20.c_str(), 10);
        keepBig(BigInt(S20)); if (!eqMpz(ga, BigInt(S20))) throw std::runtime_error("parseDec_20k");
    }});
    // 8 toDec_20k
    cases.push_back({"toDec_20k", nullptr, [&]() { return A20.toDec(); }, [&]() {
        Gz ga; importBig(ga, A20);
        Gz gb; mpz_set_str(gb.z, A20.toDec().c_str(), 10);
        if (mpz_cmp(ga.z, gb.z) != 0) throw std::runtime_error("toDec_20k");
    }});
    // 9 mul_100k
    cases.push_back({"mul_100k", [&]() { return mul(A100, B100); }, nullptr, [&]() {
        Gz ga, gb, gc; importBig(ga, A100); importBig(gb, B100); mpz_mul(gc.z, ga.z, gb.z);
        keepBig(mul(A100, B100)); if (!eqMpz(gc, mul(A100, B100))) throw std::runtime_error("mul_100k");
    }});
    // 10 sqr_100k
    cases.push_back({"sqr_100k", [&]() { return mul(A100, A100); }, nullptr, [&]() {
        Gz ga, gc; importBig(ga, A100); mpz_mul(gc.z, ga.z, ga.z);
        keepBig(mul(A100, A100)); if (!eqMpz(gc, mul(A100, A100))) throw std::runtime_error("sqr_100k");
    }});
    // 11 divmod_100k_50k
    cases.push_back({"divmod_100k_50k", [&]() {
        BigInt q, r; divmod(A100, B100, q, r); return q;
    }, nullptr, [&]() {
        BigInt q, r; divmod(A100, B100, q, r);
        Gz ga, gb, gq, gr; importBig(ga, A100); importBig(gb, B100);
        mpz_tdiv_qr(gq.z, gr.z, ga.z, gb.z);
        if (!eqMpz(gq, q) || !eqMpz(gr, r)) throw std::runtime_error("divmod_100k_50k");
    }});
    // 12 egcd_20k
    cases.push_back({"egcd_20k", [&]() {
        BigInt x, y; return egcd(A20, B20, x, y);
    }, nullptr, [&]() {
        BigInt x, y; BigInt g = egcd(A20, B20, x, y);
        Gz ga, gb, gg, gx, gy; importBig(ga, A20); importBig(gb, B20);
        mpz_gcdext(gg.z, gx.z, gy.z, ga.z, gb.z);
        if (!eqMpz(gg, g)) throw std::runtime_error("egcd_20k g");
        BigInt lin = add(mul(A20, x), mul(B20, y));
        Gz gl; importBig(gl, lin);
        if (mpz_cmp(gl.z, gg.z) != 0) throw std::runtime_error("egcd_20k bezout");
    }});
    // 13 modinv_20k
    cases.push_back({"modinv_20k", [&]() {
        BigInt inv; ModInverse(AM, MM, inv); return inv;
    }, nullptr, [&]() {
        BigInt inv; ModInverse(AM, MM, inv);
        Gz ga, gm, gi; importBig(ga, AM); importBig(gm, MM);
        int ok = mpz_invert(gi.z, ga.z, gm.z);
        if (!ok) throw std::runtime_error("modinv_20k gmp no inverse");
        if (!eqMpz(gi, inv)) throw std::runtime_error("modinv_20k");
    }});
    // 14 powm_2048b
    cases.push_back({"powm_2048b", [&]() { return powMod(BPM, EPM, MPM); }, nullptr, [&]() {
        Gz gb, ge, gm, gr; importBig(gb, BPM); importBig(ge, EPM); importBig(gm, MPM);
        mpz_powm(gr.z, gb.z, ge.z, gm.z);
        keepBig(powMod(BPM, EPM, MPM));
        if (!eqMpz(gr, powMod(BPM, EPM, MPM))) throw std::runtime_error("powm_2048b");
    }});
    // 15 pow_3e300k
    cases.push_back({"pow_3e300k", [&]() { return expr::powU(PWB, 300000); }, nullptr, [&]() {
        Gz gb, gr; importBig(gb, PWB); mpz_pow_ui(gr.z, gb.z, 300000);
        keepBig(expr::powU(PWB, 300000));
        if (!eqMpz(gr, expr::powU(PWB, 300000))) throw std::runtime_error("pow_3e300k");
    }});
    // 16 sqrt_20k
    cases.push_back({"sqrt_20k", [&]() { return Isqrt(N20); }, nullptr, [&]() {
        Gz gn, gs; importBig(gn, N20); mpz_sqrt(gs.z, gn.z);
        keepBig(Isqrt(N20)); if (!eqMpz(gs, Isqrt(N20))) throw std::runtime_error("sqrt_20k");
    }});
    // 17 fac_100000
    cases.push_back({"fac_100000", [&]() { return expr::facU(100000); }, nullptr, [&]() {
        Gz gf; mpz_fac_ui(gf.z, 100000);
        keepBig(expr::facU(100000)); if (!eqMpz(gf, expr::facU(100000))) throw std::runtime_error("fac_100000");
    }});
    // 18 parseHex_30k
    cases.push_back({"parseHex_30k", [&]() { return BigInt("0x" + H30); }, nullptr, [&]() {
        Gz gh; mpz_set_str(gh.z, H30.c_str(), 16);
        keepBig(BigInt("0x" + H30));
        if (!eqMpz(gh, BigInt("0x" + H30))) throw std::runtime_error("parseHex_30k");
    }});
    // 19 toHex_30k
    cases.push_back({"toHex_30k", nullptr, [&]() { return AH30.toHex(); }, [&]() {
        Gz ga; importBig(ga, AH30);
        Gz gb; mpz_set_str(gb.z, AH30.toHex().c_str(), 16);
        if (mpz_cmp(ga.z, gb.z) != 0) throw std::runtime_error("toHex_30k");
    }});
    // 20 toBase36_20k
    cases.push_back({"toBase36_20k", nullptr, [&]() { return ToBase(A20, 36); }, [&]() {
        Gz ga; importBig(ga, A20);
        Gz gb; mpz_set_str(gb.z, ToBase(A20, 36).c_str(), 36);
        if (mpz_cmp(ga.z, gb.z) != 0) throw std::runtime_error("toBase36_20k");
    }});
    // 21 parseBase36_20k
    cases.push_back({"parseBase36_20k", [&]() { return FromBase(S36, 36); }, nullptr, [&]() {
        Gz ga; importBig(ga, A20);
        keepBig(FromBase(S36, 36));
        if (!eqMpz(ga, FromBase(S36, 36))) throw std::runtime_error("parseBase36_20k");
    }});
    // 22 shl_100k
    cases.push_back({"shl_100k", [&]() { return shlBits(A100, 12345); }, nullptr, [&]() {
        Gz ga, gr; importBig(ga, A100); mpz_mul_2exp(gr.z, ga.z, 12345);
        keepBig(shlBits(A100, 12345));
        if (!eqMpz(gr, shlBits(A100, 12345))) throw std::runtime_error("shl_100k");
    }});
    // 23 shr_100k
    cases.push_back({"shr_100k", [&]() { return shrBits(A100, 12345); }, nullptr, [&]() {
        Gz ga, gr; importBig(ga, A100); mpz_tdiv_q_2exp(gr.z, ga.z, 12345);
        keepBig(shrBits(A100, 12345));
        if (!eqMpz(gr, shrBits(A100, 12345))) throw std::runtime_error("shr_100k");
    }});

    // 只跑子集
    if (!only.empty()) {
        std::vector<std::string> want;
        std::string cur;
        for (char c : only) { if (c == ',') { want.push_back(cur); cur.clear(); } else cur.push_back(c); }
        want.push_back(cur);
        cases.erase(std::remove_if(cases.begin(), cases.end(), [&](const Case &c) {
            return std::find(want.begin(), want.end(), c.name) == want.end();
        }), cases.end());
    }

    char ts[32];
    SYSTEMTIME st; GetLocalTime(&st);
    std::snprintf(ts, sizeof(ts), "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    std::printf("INFO|tag=%s|block=target|core=%lu|gmp=%s|threads=1|MYRIAD_DISABLE_PAR=1|start=%s|cases=%zu\n",
                tag.c_str(), core, gmp_version, ts, cases.size());
    std::fflush(stdout);

    // 正确性校验
    bool allOk = true;
    for (auto &c : cases) {
        try { c.verify(); std::printf("VERIFY|target|%s|OK\n", c.name.c_str()); }
        catch (const std::exception &e) { allOk = false; std::printf("VERIFY|target|%s|FAIL|%s\n", c.name.c_str(), e.what()); }
        std::fflush(stdout);
    }
    if (!allOk) { std::printf("END|verify_failed|rounds=0|items=%zu\n", cases.size()); return 1; }

    for (long long r = 0; r < rounds; r++) {
        double cpu0 = gj_thread_cpu_us();
        double w0 = gj_qpc_us();
        GjSentinel s0 = gj_sentinel_measure();

        for (auto &c : cases) {
            double ns;
            if (c.bigFn) ns = measure_ns([&]() { keepBig(c.bigFn()); });
            else ns = measure_ns([&]() { keepStr(c.strFn()); });
            GjSentinel s1 = gj_sentinel_measure();
            GetLocalTime(&st);
            std::snprintf(ts, sizeof(ts), "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
            std::printf("SAMPLE|%lld|%s|%.6f|%.3f|%.3f|%s\n",
                        r, c.name.c_str(), ns / 1000.0, s1.ns_min, s1.ns_mean, ts);
            std::fflush(stdout);
            (void)s0;
        }

        double w1 = gj_qpc_us();
        double cpu1 = gj_thread_cpu_us();
        double wall = w1 - w0, cpu = cpu1 - cpu0;
        double frac = wall > 0 ? cpu / wall : 1.0;
        std::printf("ROUND|%lld|wall_us=%.1f|cpu_frac=%.4f|cpu_us=%.1f\n",
                    r, wall, frac, cpu);
        std::fflush(stdout);
    }

    GetLocalTime(&st);
    std::snprintf(ts, sizeof(ts), "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    std::printf("END|rounds=%lld|items=%zu|ts=%s\n", rounds, cases.size(), ts);
    std::fflush(stdout);
    return 0;
}
