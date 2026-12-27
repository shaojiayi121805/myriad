// ============================================================
//  bench_gmp_base.cpp — 纯 GMP 长时基线采样器（不依赖 myriad.h / gmp_c_hotpath.h）
//  输入构造逐位照抄 缓存访问顺序_20261227\bench\bench_final.cpp（同种子 rndDigits），
//  fn 序列照抄其 fn[1] 裸 mpz_t 列；small 矩阵照抄 GMP对比测试_20261226 bench_small.cpp。
//  编译（固定口径，不加 -march=native）：
//  g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 ^
//    -I $GMP_PREFIX/include -I <tools 目录> ^
//    bench_gmp_base.cpp $GMP_PREFIX/lib/libgmp.a -o bench_gmp_base.exe
//  环境变量：GJ_CORE 绑定逻辑核(默认8)，GJ_ROUNDS 轮数，GJ_TAG(pilot/final)，
//            GJ_BLOCK 块号，GJ_ONLY 逗号分隔只测项。
// ============================================================
#include <gmp.h>
#include "sentinel.h"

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

static double g_freq = 0.0;
static double now_us() {
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e6 / g_freq;
}
static volatile unsigned long long g_sink = 0;
static inline void keepMpz(mpz_srcptr z) {
    g_sink ^= (unsigned long long)(z->_mp_size ? z->_mp_d[0] : 0);
}

static std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

static std::string mpzStr(mpz_srcptr z, int base) {
    char *p = mpz_get_str((char *)0, base, z);
    std::string s(p ? p : "");
    std::free(p);
    return s;
}

static void localStamp(char *buf, size_t cap) {
    SYSTEMTIME st; GetLocalTime(&st);
    snprintf(buf, cap, "%02d:%02d:%02d.%03d",
             st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
}

// ---------- measure()：µs/次，照抄 bench_final.cpp ----------
template <class F>
static double measure(F f) {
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

// ---------- measure_ns()：ns/次，照抄 bench_small.cpp ----------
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
        double d = (b - a) * 1000.0 / (double)iters;
        if (d < best) best = d;
    }
    return best;
}

struct Item {
    std::string name;
    int weight = 0;
    mpz_t a, b, q, r, z, inv, tmp;
    std::string sa, sb, ss;
    std::vector<char> buf;
    std::function<void()> fn;
    std::function<bool()> verify;
    int bitsA = 0, bitsB = 0, bitsR = 0;

    Item() { mpz_inits(a, b, q, r, z, inv, tmp, (mpz_ptr)0); }
    ~Item() { mpz_clears(a, b, q, r, z, inv, tmp, (mpz_ptr)0); }
    Item(const Item &) = delete;
    Item &operator=(const Item &) = delete;
};

static void setDec(mpz_t out, const std::string &s) { mpz_set_str(out, s.c_str(), 10); }

int main(int argc, char **argv) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_freq = (double)f.QuadPart;

    // 单实例：防止运行时重复拉起导致两个采样器互相抢占同一逻辑核
    HANDLE mtx = CreateMutexA(NULL, FALSE, "GJ_GMP_BASE_SINGLETON_V1");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        std::printf("ALREADY_RUNNING|single-instance mutex held|exit=4\n");
        std::fflush(stdout);
        return 4;
    }

    const char *coreEnv = std::getenv("GJ_CORE");
    int core = coreEnv ? atoi(coreEnv) : 8;
    const char *roundsEnv = std::getenv("GJ_ROUNDS");
    int rounds = roundsEnv ? atoi(roundsEnv) : 1;
    const char *tagEnv = std::getenv("GJ_TAG");
    std::string tag = tagEnv ? tagEnv : "run";
    const char *blockEnv = std::getenv("GJ_BLOCK");
    std::string block = blockEnv ? blockEnv : "0";
    const char *onlyEnv = std::getenv("GJ_ONLY");
    std::string only = onlyEnv ? std::string(",") + onlyEnv + "," : "";
    const char *prioEnv = std::getenv("GJ_PRIO");
    std::string prio = prioEnv ? prioEnv : "normal";
    bool prioHighest = (prio == "highest");

    if (const char *lg = std::getenv("GJ_LOG")) {
        FILE *f = std::freopen(lg, "w", stdout);
        if (f) std::setvbuf(f, (char *)0, _IOLBF, 0);
    }
    if (const char *le = std::getenv("GJ_LOG_ERR")) {
        FILE *f = std::freopen(le, "w", stderr);
        if (f) std::setvbuf(f, (char *)0, _IOLBF, 0);
    }

    char logPath[1024]; logPath[0] = 0;
    if (const char *ld = std::getenv("GJ_LOG_DIR")) {
        const char *tag2 = std::getenv("GJ_TAG");
        const char *blk2 = std::getenv("GJ_BLOCK");
        std::snprintf(logPath, sizeof(logPath), "%s\\%s_%s_pid%d.log", ld,
                      tag2 ? tag2 : "run", blk2 ? blk2 : "0",
                      (int)GetCurrentProcessId());
        FILE *f = std::freopen(logPath, "w", stdout);
        if (f) std::setvbuf(f, (char *)0, _IOLBF, 0);
        std::freopen(logPath, "w", stderr);
    }

    SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)(1ULL << core));
    if (prioHighest) {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    } else {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
    }

    char tstart[32]; localStamp(tstart, sizeof(tstart));
    printf("INFO|tag=%s|block=%s|core=%d|gmp=%s|threads=1|prio=%s|MYRIAD_DISABLE_PAR=1|start=%s\n",
           tag.c_str(), block.c_str(), core, gmp_version, prio.c_str(), tstart);
    fflush(stdout);

    std::vector<std::unique_ptr<Item>> items;
    items.reserve(32);
    auto newItem = [&](const char *name, int weight) -> Item & {
        items.emplace_back(new Item());
        Item &it = *items.back();
        it.name = name; it.weight = weight;
        return it;
    };

    // 1) add_20k
    {
        Item &it = newItem("add_20k", 6);
        it.sa = rndDigits(20000, 101); it.sb = rndDigits(10000, 102);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_add(it.z, it.a, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_add(it.z, it.a, it.b);
            mpz_sub(it.tmp, it.z, it.b);
            return mpz_cmp(it.tmp, it.a) == 0;
        };
    }
    // 2) sub_20k
    {
        Item &it = newItem("sub_20k", 6);
        it.sa = rndDigits(20000, 101); it.sb = rndDigits(10000, 102);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_sub(it.z, it.a, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_sub(it.z, it.a, it.b);
            mpz_add(it.tmp, it.z, it.b);
            return mpz_cmp(it.tmp, it.a) == 0;
        };
    }
    // 3) mul_20k
    {
        Item &it = newItem("mul_20k", 10);
        it.sa = rndDigits(20000, 103); it.sb = rndDigits(20000, 104);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_mul(it.z, it.a, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_mul(it.z, it.a, it.b);
            mpz_tdiv_qr(it.q, it.r, it.z, it.b);
            return mpz_cmp(it.q, it.a) == 0 && mpz_cmp_ui(it.r, 0) == 0;
        };
    }
    // 4) sqr_20k
    {
        Item &it = newItem("sqr_20k", 6);
        it.sa = rndDigits(20000, 105);
        setDec(it.a, it.sa);
        it.fn = [&] { mpz_mul(it.z, it.a, it.a); keepMpz(it.z); };
        it.verify = [&] {
            mpz_mul(it.z, it.a, it.a);
            mpz_tdiv_qr(it.q, it.r, it.z, it.a);
            return mpz_cmp(it.q, it.a) == 0 && mpz_cmp_ui(it.r, 0) == 0;
        };
    }
    // 5) divmod_40k_20k
    {
        Item &it = newItem("divmod_40k_20k", 8);
        it.sa = rndDigits(40000, 106); it.sb = rndDigits(20000, 107);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_tdiv_qr(it.q, it.r, it.a, it.b); keepMpz(it.q); keepMpz(it.r); };
        it.verify = [&] {
            mpz_tdiv_qr(it.q, it.r, it.a, it.b);
            mpz_mul(it.tmp, it.q, it.b); mpz_add(it.tmp, it.tmp, it.r);
            return mpz_cmp(it.tmp, it.a) == 0 && mpz_cmp(it.r, it.b) < 0 &&
                   mpz_sgn(it.r) >= 0;
        };
    }
    // 6) gcd_20k
    {
        Item &it = newItem("gcd_20k", 7);
        it.sa = rndDigits(20000, 108); it.sb = rndDigits(20000, 109);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_gcd(it.z, it.a, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_gcd(it.z, it.a, it.b);
            mpz_mod(it.tmp, it.a, it.z);
            if (mpz_cmp_ui(it.tmp, 0) != 0) return false;
            mpz_mod(it.tmp, it.b, it.z);
            return mpz_cmp_ui(it.tmp, 0) == 0;
        };
    }
    // 7) parseDec_20k
    {
        Item &it = newItem("parseDec_20k", 5);
        it.ss = rndDigits(20000, 110);
        it.fn = [&] { mpz_set_str(it.z, it.ss.c_str(), 10); keepMpz(it.z); };
        it.verify = [&] {
            mpz_set_str(it.z, it.ss.c_str(), 10);
            return mpzStr(it.z, 10) == it.ss;
        };
    }
    // 8) toDec_20k
    {
        Item &it = newItem("toDec_20k", 5);
        it.sa = rndDigits(20000, 111);
        setDec(it.a, it.sa);
        it.buf.assign(1 << 20, 0);
        it.fn = [&] {
            char *p = mpz_get_str(it.buf.data(), 10, it.a);
            g_sink ^= (unsigned long long)(unsigned char)p[0] ^
                      ((unsigned long long)(unsigned char)p[1] << 8);
        };
        it.verify = [&] {
            std::string s = mpzStr(it.a, 10);
            mpz_set_str(it.z, s.c_str(), 10);
            return mpz_cmp(it.z, it.a) == 0;
        };
    }
    // 9) mul_100k
    {
        Item &it = newItem("mul_100k", 4);
        it.sa = rndDigits(100000, 112); it.sb = rndDigits(100000, 113);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_mul(it.z, it.a, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_mul(it.z, it.a, it.b);
            mpz_tdiv_qr(it.q, it.r, it.z, it.b);
            return mpz_cmp(it.q, it.a) == 0 && mpz_cmp_ui(it.r, 0) == 0;
        };
    }
    // 10) sqr_100k
    {
        Item &it = newItem("sqr_100k", 3);
        it.sa = rndDigits(100000, 114);
        setDec(it.a, it.sa);
        it.fn = [&] { mpz_mul(it.z, it.a, it.a); keepMpz(it.z); };
        it.verify = [&] {
            mpz_mul(it.z, it.a, it.a);
            mpz_tdiv_qr(it.q, it.r, it.z, it.a);
            return mpz_cmp(it.q, it.a) == 0 && mpz_cmp_ui(it.r, 0) == 0;
        };
    }
    // 11) divmod_100k_50k
    {
        Item &it = newItem("divmod_100k_50k", 4);
        it.sa = rndDigits(100000, 115); it.sb = rndDigits(50000, 116);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] { mpz_tdiv_qr(it.q, it.r, it.a, it.b); keepMpz(it.q); keepMpz(it.r); };
        it.verify = [&] {
            mpz_tdiv_qr(it.q, it.r, it.a, it.b);
            mpz_mul(it.tmp, it.q, it.b); mpz_add(it.tmp, it.tmp, it.r);
            return mpz_cmp(it.tmp, it.a) == 0 && mpz_cmp(it.r, it.b) < 0 &&
                   mpz_sgn(it.r) >= 0;
        };
    }
    // 12) egcd_20k
    {
        Item &it = newItem("egcd_20k", 4);
        it.sa = rndDigits(20000, 117); it.sb = rndDigits(20000, 118);
        setDec(it.a, it.sa); setDec(it.b, it.sb);
        it.fn = [&] {
            mpz_gcdext(it.z, it.q, it.r, it.a, it.b);
            keepMpz(it.z); keepMpz(it.q); keepMpz(it.r);
        };
        it.verify = [&] {
            mpz_gcdext(it.z, it.q, it.r, it.a, it.b);
            mpz_mul(it.tmp, it.a, it.q);
            mpz_mul(it.inv, it.b, it.r);
            mpz_add(it.tmp, it.tmp, it.inv);
            if (mpz_cmp(it.tmp, it.z) != 0) return false;
            mpz_gcdext(it.tmp, it.inv, it.r, it.a, it.b);
            return mpz_cmp(it.tmp, it.z) == 0;
        };
    }
    // 13) modinv_20k
    {
        Item &it = newItem("modinv_20k", 4);
        std::string sm = rndDigits(20000, 119);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        setDec(it.b, sm); // b = M
        for (unsigned seed = 120; seed <= 200; seed++) {
            std::string sa = rndDigits(20000, seed);
            setDec(it.a, sa);
            if (mpz_invert(it.inv, it.a, it.b) != 0) break;
        }
        it.fn = [&] {
            int ok = mpz_invert(it.inv, it.a, it.b);
            keepMpz(it.inv); g_sink ^= ok ? 1ULL : 0ULL;
        };
        it.verify = [&] {
            int ok = mpz_invert(it.inv, it.a, it.b);
            if (ok == 0) return false;
            mpz_mul(it.tmp, it.inv, it.a);
            mpz_mod(it.tmp, it.tmp, it.b);
            return mpz_cmp_ui(it.tmp, 1) == 0;
        };
    }
    // 14) powm_2048b
    {
        Item &it = newItem("powm_2048b", 5);
        std::string sm = rndDigits(617, 130);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        sm[0] = '9';
        std::string se = rndDigits(617, 131), sb = rndDigits(617, 132);
        setDec(it.b, sm);   // b = M
        setDec(it.q, se);   // q = E
        setDec(it.r, sb);   // r = B
        mpz_mod(it.r, it.r, it.b);
        it.fn = [&] { mpz_powm(it.z, it.r, it.q, it.b); keepMpz(it.z); };
        it.verify = [&] {
            mpz_powm(it.z, it.r, it.q, it.b);
            mpz_powm(it.tmp, it.r, it.q, it.b);
            return mpz_cmp(it.z, it.tmp) == 0 && mpz_cmp(it.z, it.b) < 0;
        };
    }
    // 15) pow_3e300k
    {
        Item &it = newItem("pow_3e300k", 4);
        const unsigned long E = 300000UL;
        it.fn = [&] { mpz_ui_pow_ui(it.z, 3UL, E); keepMpz(it.z); };
        it.verify = [&] {
            mpz_ui_pow_ui(it.z, 3UL, E);
            mpz_ui_pow_ui(it.tmp, 3UL, E);
            return mpz_cmp(it.z, it.tmp) == 0 && mpz_sgn(it.z) > 0;
        };
    }
    // 16) sqrt_20k
    {
        Item &it = newItem("sqrt_20k", 4);
        it.sa = rndDigits(20000, 133);
        setDec(it.a, it.sa); // a = N
        it.fn = [&] { mpz_sqrt(it.z, it.a); keepMpz(it.z); };
        it.verify = [&] {
            mpz_sqrt(it.z, it.a);
            mpz_mul(it.tmp, it.z, it.z);
            if (mpz_cmp(it.tmp, it.a) > 0) return false;
            mpz_add_ui(it.q, it.z, 1);
            mpz_mul(it.tmp, it.q, it.q);
            return mpz_cmp(it.tmp, it.a) > 0;
        };
    }
    // 17) fac_100000
    {
        Item &it = newItem("fac_100000", 3);
        const unsigned long N = 100000UL;
        it.fn = [&] { mpz_fac_ui(it.z, N); keepMpz(it.z); };
        it.verify = [&] {
            mpz_fac_ui(it.z, N);
            mpz_fac_ui(it.tmp, N);
            if (mpz_cmp(it.z, it.tmp) != 0) return false;
            mpz_mod_ui(it.tmp, it.z, N);
            return mpz_cmp_ui(it.tmp, 0) == 0;
        };
    }
    // 18) parseHex_30k
    {
        Item &it = newItem("parseHex_30k", 3);
        it.sa = rndDigits(30000, 134);
        setDec(it.a, it.sa);
        it.ss = mpzStr(it.a, 16); // PLAIN（无 0x 前缀）
        it.fn = [&] { mpz_set_str(it.z, it.ss.c_str(), 16); keepMpz(it.z); };
        it.verify = [&] {
            mpz_set_str(it.z, it.ss.c_str(), 16);
            return mpz_cmp(it.z, it.a) == 0;
        };
    }
    // 19) toHex_30k
    {
        Item &it = newItem("toHex_30k", 3);
        it.sa = rndDigits(30000, 134);
        setDec(it.a, it.sa);
        it.buf.assign(1 << 20, 0);
        it.fn = [&] {
            char *p = mpz_get_str(it.buf.data(), 16, it.a);
            g_sink ^= (unsigned long long)(unsigned char)p[0] ^
                      ((unsigned long long)(unsigned char)p[1] << 8);
        };
        it.verify = [&] {
            std::string s = mpzStr(it.a, 16);
            mpz_set_str(it.z, s.c_str(), 16);
            return mpz_cmp(it.z, it.a) == 0;
        };
    }
    // 20) toBase36_20k
    {
        Item &it = newItem("toBase36_20k", 2);
        it.sa = rndDigits(20000, 135);
        setDec(it.a, it.sa);
        it.buf.assign(1 << 20, 0);
        it.fn = [&] {
            char *p = mpz_get_str(it.buf.data(), 36, it.a);
            g_sink ^= (unsigned long long)(unsigned char)p[0] ^
                      ((unsigned long long)(unsigned char)p[1] << 8);
        };
        it.verify = [&] {
            std::string s = mpzStr(it.a, 36);
            mpz_set_str(it.z, s.c_str(), 36);
            return mpz_cmp(it.z, it.a) == 0;
        };
    }
    // 21) parseBase36_20k
    {
        Item &it = newItem("parseBase36_20k", 2);
        it.sa = rndDigits(20000, 135);
        setDec(it.a, it.sa);
        it.ss = mpzStr(it.a, 36);
        it.fn = [&] { mpz_set_str(it.z, it.ss.c_str(), 36); keepMpz(it.z); };
        it.verify = [&] {
            mpz_set_str(it.z, it.ss.c_str(), 36);
            return mpz_cmp(it.z, it.a) == 0;
        };
    }
    // 22) shl_100k
    {
        Item &it = newItem("shl_100k", 1);
        it.sa = rndDigits(100000, 136);
        setDec(it.a, it.sa);
        const mp_bitcnt_t S = 12345;
        it.fn = [&] { mpz_mul_2exp(it.z, it.a, S); keepMpz(it.z); };
        it.verify = [&] {
            mpz_mul_2exp(it.z, it.a, S);
            mpz_tdiv_q_2exp(it.tmp, it.z, S);
            return mpz_cmp(it.tmp, it.a) == 0;
        };
    }
    // 23) shr_100k
    {
        Item &it = newItem("shr_100k", 1);
        it.sa = rndDigits(100000, 136);
        setDec(it.a, it.sa);
        const mp_bitcnt_t S = 12345;
        it.fn = [&] { mpz_tdiv_q_2exp(it.z, it.a, S); keepMpz(it.z); };
        it.verify = [&] {
            mpz_tdiv_q_2exp(it.z, it.a, S);
            mpz_mul_2exp(it.tmp, it.z, S);
            if (mpz_cmp(it.tmp, it.a) > 0) return false;
            mpz_sub(it.inv, it.a, it.tmp);
            return mpz_sizeinbase(it.inv, 2) <= S;
        };
    }

    // 可选只测过滤
    if (!only.empty()) {
        std::vector<std::unique_ptr<Item>> f;
        for (size_t i = 0; i < items.size(); i++) {
            std::string nm = "," + items[i]->name + ",";
            if (only.find(nm) != std::string::npos) f.push_back(std::move(items[i]));
        }
        items = std::move(f);
    }

    // ---------- 启动自检 ----------
    int verifyFails = 0;
    int n = (int)items.size();
    for (int i = 0; i < n; i++) {
        bool ok = false;
        try { ok = items[i]->verify(); } catch (const std::exception &e) {
            printf("VERIFY_EXC|%s|%s\n", items[i]->name.c_str(), e.what());
        }
        printf("VERIFY|target|%s|%s\n", items[i]->name.c_str(), ok ? "OK" : "FAIL");
        fflush(stdout);
        if (!ok) verifyFails++;
    }

    // 位宽审计
    for (int i = 0; i < n; i++) {
        Item &it = *items[i];
        it.bitsA = (int)mpz_sizeinbase(it.a, 2);
        it.bitsB = (int)mpz_sizeinbase(it.b, 2);
        it.fn();
        it.bitsR = (int)mpz_sizeinbase(it.z, 2);
        printf("INPUT|%s|bitsA=%d|bitsB=%d|bitsR=%d\n",
               it.name.c_str(), it.bitsA, it.bitsB, it.bitsR);
        fflush(stdout);
    }

    // ---------- small 矩阵输入（照抄 bench_small.cpp 的 RNG 顺序）----------
    const size_t Ns[4] = {1, 2, 4, 8};
    std::mt19937_64 rng(20261225ULL);
    struct SmallIn {
        size_t n;
        uint64_t A[16], B[16];
        mpz_t ga, gb, gz;
        alignas(64) uint64_t la[16], lb[16], lr[32];
        SmallIn() { mpz_inits(ga, gb, gz, (mpz_ptr)0); }
        ~SmallIn() { mpz_clears(ga, gb, gz, (mpz_ptr)0); }
        SmallIn(const SmallIn &) = delete;
        SmallIn &operator=(const SmallIn &) = delete;
    };
    std::vector<std::unique_ptr<SmallIn>> small;
    small.reserve(4);
    for (int ni = 0; ni < 4; ni++) {
        std::unique_ptr<SmallIn> s(new SmallIn());
        s->n = Ns[ni];
        for (size_t i = 0; i < s->n; i++) s->A[i] = rng() | (1ULL << 63);
        for (size_t i = 0; i < s->n; i++) s->B[i] = rng() | 1ULL;
        for (size_t i = 0; i < s->n; i++) { s->la[i] = s->A[i]; s->lb[i] = s->B[i]; }
        memset(s->lr, 0, sizeof(s->lr));
        mpz_import(s->ga, s->n, -1, sizeof(uint64_t), 0, 0, s->A);
        mpz_import(s->gb, s->n, -1, sizeof(uint64_t), 0, 0, s->B);
        small.push_back(std::move(s));
    }

    // small 自检：mpn 结果 vs mpz 结果
    for (size_t si = 0; si < small.size(); si++) {
        SmallIn &s = *small[si];
        bool ok = true;
        unsigned long long mis = 0;
        mpn_add_n(s.lr, s.la, s.lb, (mp_size_t)s.n);
        mpz_add(s.gz, s.ga, s.gb);
        for (size_t i = 0; i < s.n; i++) {
            uint64_t g = s.gz->_mp_size ? s.gz->_mp_d[i] : 0;
            if (s.lr[i] != g) { ok = false; mis = i;
                fprintf(stderr, "ADD n=%zu limb=%zu lr=%016llx gz=%016llx\n",
                        s.n, i, (unsigned long long)s.lr[i], (unsigned long long)g); }
        }
        {
            uint64_t borrow = mpn_sub_n(s.lr, s.la, s.lb, (mp_size_t)s.n);
            mpz_sub(s.gz, s.ga, s.gb);
            if (borrow) {
                // A < B：mpn 补码无效，改用 lb-la 与 |gz| 比较，并核对符号为负
                mpn_sub_n(s.lr, s.lb, s.la, (mp_size_t)s.n);
                if (mpz_sgn(s.gz) >= 0) { ok = false; fprintf(stderr, "SUB n=%zu sign-expect-neg\n", s.n); }
            }
            for (size_t i = 0; i < s.n; i++) {
                uint64_t g = s.gz->_mp_size ? s.gz->_mp_d[i] : 0;
                if (s.lr[i] != g) { ok = false; mis = i;
                    fprintf(stderr, "SUB n=%zu limb=%zu lr=%016llx gz=%016llx sign=%ld\n",
                            s.n, i, (unsigned long long)s.lr[i], (unsigned long long)g, s.gz->_mp_size); }
            }
        }
        mpn_mul(s.lr, s.la, (mp_size_t)s.n, s.lb, (mp_size_t)s.n);
        mpz_mul(s.gz, s.ga, s.gb);
        for (size_t i = 0; i < 2 * s.n; i++) {
            uint64_t g = s.gz->_mp_size > (long)i ? s.gz->_mp_d[i] : 0;
            if (s.lr[i] != g) { ok = false; mis = i;
                fprintf(stderr, "MUL n=%zu limb=%zu lr=%016llx gz=%016llx size=%ld\n",
                        s.n, i, (unsigned long long)s.lr[i], (unsigned long long)g, s.gz->_mp_size); }
        }
        (void)mis;
        printf("VERIFY|small|n=%zu|%s\n", s.n, ok ? "OK" : "FAIL");
        fflush(stdout);
        if (!ok) verifyFails++;
    }

    if (verifyFails > 0) {
        printf("VERIFY_TOTAL|fail=%d|ABORT_SAMPLING\n", verifyFails);
        fflush(stdout);
        return 2;
    }
    printf("VERIFY_TOTAL|fail=0\n");
    fflush(stdout);

    // ---------- small 层定义（仅 GMP 侧）----------
    struct Layer { std::string key; int kind; };
    std::vector<Layer> L;
    L.push_back({"add:mpn", 0});
    L.push_back({"add:mpz", 1});
    L.push_back({"add:flat", 2});
    L.push_back({"sub:mpn", 3});
    L.push_back({"sub:mpz", 4});
    L.push_back({"mul:mpn", 5});
    L.push_back({"mul:mpz", 6});
    L.push_back({"mul:flat", 7});
    L.push_back({"overhead:mpzInitClear", 8});
    const int NL = (int)L.size();

    auto smallFn = [&](SmallIn &s, int kind) {
        switch (kind) {
            case 0: { uint64_t c = mpn_add_n(s.lr, s.la, s.lb, (mp_size_t)s.n);
                     g_sink ^= c ^ s.lr[0]; break; }
            case 1: mpz_add(s.gz, s.ga, s.gb); keepMpz(s.gz); break;
            case 2: mpz_add(s.gz, s.ga, s.gb); keepMpz(s.gz); break; // c_add=mpz_add 一行内联
            case 3: { uint64_t c = mpn_sub_n(s.lr, s.la, s.lb, (mp_size_t)s.n);
                     g_sink ^= c ^ s.lr[0]; break; }
            case 4: mpz_sub(s.gz, s.ga, s.gb); keepMpz(s.gz); break;
            case 5: mpn_mul(s.lr, s.la, (mp_size_t)s.n, s.lb, (mp_size_t)s.n);
                    g_sink ^= s.lr[0] ^ s.lr[2 * s.n - 1]; break;
            case 6: mpz_mul(s.gz, s.ga, s.gb); keepMpz(s.gz); break;
            case 7: mpz_mul(s.gz, s.ga, s.gb); keepMpz(s.gz); break; // c_mul=mpz_mul
            case 8: { mpz_t t; mpz_init(t); mpz_set_ui(t, 1); mpz_clear(t); break; }
        }
    };

    // ---------- 采样轮次 ----------
    for (int r = 0; r < rounds; r++) {
        double wall0 = gj_qpc_us();
        double cpu0 = gj_thread_cpu_us();
        int seq = 0;

        int start = r % n;
        for (int i = 0; i < n; i++) {
            int idx = (start + i) % n;
            Item &it = *items[idx];
            GjSentinel sent = gj_sentinel_measure();
            double us = measure(it.fn);
            char ts[32]; localStamp(ts, sizeof(ts));
            printf("SAMPLE_T|block=%s|round=%d|seq=%d|item=%s|us=%.6f|sent_ns_min=%.3f|sent_ns_mean=%.3f|ts=%s\n",
                   block.c_str(), r, seq++, it.name.c_str(), us, sent.ns_min, sent.ns_mean, ts);
            fflush(stdout);
        }

        for (size_t si = 0; si < small.size(); si++) {
            SmallIn &s = *small[si];
            for (int k = 0; k < NL; k++) {
                int l = (k + r) % NL;
                GjSentinel sent = gj_sentinel_measure();
                double ns = measure_ns([&] { smallFn(s, L[l].kind); });
                char ts[32]; localStamp(ts, sizeof(ts));
                printf("SAMPLE_S|block=%s|round=%d|seq=%d|n=%zu|layer=%s|ns=%.3f|sent_ns_min=%.3f|sent_ns_mean=%.3f|ts=%s\n",
                       block.c_str(), r, seq++, s.n, L[l].key.c_str(), ns,
                       sent.ns_min, sent.ns_mean, ts);
                fflush(stdout);
            }
        }

        double wall1 = gj_qpc_us();
        double cpu1 = gj_thread_cpu_us();
        double wall = wall1 - wall0;
        double cpu = cpu1 - cpu0;
        double frac = wall > 0 ? cpu / wall : 0.0;
        printf("ROUND|block=%s|round=%d|cpu_frac=%.4f|wall_us=%.1f|cpu_us=%.1f\n",
               block.c_str(), r, frac, wall, cpu);
        fflush(stdout);
    }

    char tend[32]; localStamp(tend, sizeof(tend));
    printf("DONE|tag=%s|block=%s|rounds=%d|end_ts=%s\n",
           tag.c_str(), block.c_str(), rounds, tend);
    fflush(stdout);
    return 0;
}
