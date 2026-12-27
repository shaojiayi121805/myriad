// soak_24h.cpp — 24 小时长压（soak）自检程序（C++11，可移植，不依赖 GMP）。
//
// 目的：在当前统一头文件上长时间循环覆盖核心运算，每步自检并累计 fail；
// 进度带时间戳落盘（flush），到点正常收尾打印 SOAK_END；信号/异常路径打印
// SOAK_ABORT。本程序不预设 24h 内一定跑完——是否通过以日志中出现 SOAK_END
// 且 fail=0 为准；未看到 SOAK_END 之前，任务状态只能记为“进行中”。
//
// 编译（Windows / Linux 通用，C++11）：
//   zig c++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 \
//       -I <头文件所在目录> soak_24h.cpp -o soak_24h
//
// 用法：
//   soak_24h [--hours 24] [--seed 0x..] [--max-iters N] [--progress-sec 30]
//   --out <log>            同时写日志到该文件（不传则只写 stdout）
//   环境变量 SOAK_HEADER_SHA256：启动方传入被测头文件哈希，写入 START/END 行。

#include "myriad.h"

#include <atomic>
#include <chrono>
#include <csetjmp>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

using namespace myriad;

namespace {

struct Stats {
    std::atomic<long long> checks{0};
    std::atomic<long long> fail{0};
    std::atomic<long long> signal_flag{0};
    std::string last_fail;
};
Stats g_stats;

std::FILE *g_logf = nullptr;
const char *g_abort_reason = "unknown";

#if defined(_WIN32)
unsigned long g_pid = 0;
#else
#include <unistd.h>
pid_t g_pid = 0;
#endif

double now_s() {
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string ts_now() {
    std::time_t t = std::time(nullptr);
    std::tm tm;
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec);
    return std::string(buf);
}

void emit(const std::string &line) {
    std::printf("%s %s\n", ts_now().c_str(), line.c_str());
    std::fflush(stdout);
    if (g_logf) {
        std::fprintf(g_logf, "%s %s\n", ts_now().c_str(), line.c_str());
        std::fflush(g_logf);
    }
}

void record_fail(const std::string &label, const std::string &msg) {
    g_stats.fail.fetch_add(1);
    std::ostringstream os;
    os << label << ": " << msg;
    g_stats.last_fail = os.str();
    std::printf("%s FAIL|%s\n", ts_now().c_str(), os.str().c_str());
    std::fflush(stdout);
}

bool check(bool ok, const std::string &label, const std::string &msg) {
    g_stats.checks.fetch_add(1);
    if (!ok) record_fail(label, msg);
    return ok;
}

// ---------- 随机数：确定性种子，跨迭代推进 ----------
std::string rnd_digits(std::mt19937_64 &rng, size_t n) {
    std::string s(n, '0');
    s[0] = char('1' + int(rng() % 9));
    for (size_t i = 1; i < n; ++i) s[i] = char('0' + int(rng() % 10));
    return s;
}

BigInt rnd_big(std::mt19937_64 &rng, size_t digits, bool sign) {
    BigInt x(rnd_digits(rng, digits));
    if (sign && (rng() & 1ULL)) x = negate(x);
    return x;
}

// ---------- 各运算自检 ----------
void edge_pair_battery(std::mt19937_64 &rng) {
    static const char *vals[] = {
        "0", "1", "-1", "2", "-2",
        "999999999999999999", "1000000000000000000",
        "9999999999999999999", "10000000000000000000",
        "18446744073709551615", "-18446744073709551615",
        "18446744073709551616", "18446744073709551617"
    };
    const size_t n = sizeof(vals) / sizeof(vals[0]);
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            if (((i * 7 + j * 11) % 13) != 0) continue;
            BigInt a(vals[i]), b(vals[j]);
            BigInt p = add(a, b);
            BigInt q = sub(p, b);
            check(q == a, "edge.add_sub", std::string(vals[i]) + " + " + vals[j] + " - b != a");
            if (!b.isZero()) {
                BigInt m = mul(a, b);
                BigInt qq, rr;
                divmod(m, b, qq, rr);
                check(rr.isZero() && qq == a, "edge.mul_div",
                      std::string(vals[i]) + " * " + vals[j] + " 还原失败");
            }
        }
    }
    (void)rng;
}

void random_battery(std::mt19937_64 &rng) {
    static const size_t digit_sizes[] = {6, 18, 60, 200, 600};
    const size_t ns = sizeof(digit_sizes) / sizeof(digit_sizes[0]);

    for (size_t si = 0; si < ns; ++si) {
        size_t da = digit_sizes[si];
        size_t db = digit_sizes[(si + 1) % ns];
        BigInt a = rnd_big(rng, da, true);
        BigInt b = rnd_big(rng, db, true);

        // add/sub 往返
        BigInt p = add(a, b);
        check(sub(p, b) == a, "rand.add_sub", "(" + a.toDec() + ")+b-b != a");
        check(add(sub(a, b), b) == a, "rand.sub_add", "(" + a.toDec() + ")-b+b != a");

        // mul/divmod 往返（取非负、非零 b）
        BigInt aa = absVal(a), bb = absVal(b);
        if (bb.isZero()) bb = BigInt(1ULL);
        BigInt m = mul(aa, bb);
        BigInt qq, rr;
        divmod(m, bb, qq, rr);
        check(rr.isZero() && qq == aa, "rand.mul_div", "a*b 除回 != a");
        BigInt rebuild = add(mul(qq, bb), rr);
        check(rebuild == m, "rand.divmod.rebuild", "q*b+r != a*b");
        check(cmpAbs(rr, bb) < 0, "rand.divmod.range", "余数不在 [0,b)");

        // gcd 性质：g 整除 a、b
        BigInt g = gcd(aa, bb);
        check(!g.isZero() && mod(aa, g).isZero() && mod(bb, g).isZero(),
              "rand.gcd.divides", "gcd 不整除其一");
        check(g == gcd(bb, aa), "rand.gcd.symmetric", "gcd(a,b) != gcd(b,a)");

        // egcd：a*x + b*y == g
        BigInt x, y;
        BigInt ge = egcd(aa, bb, x, y);
        BigInt lin = add(mul(aa, x), mul(bb, y));
        check(lin == ge && ge == g, "rand.egcd.bezout", "ax+by != g");

        // 进制往返：2 / 10 / 16 / 36
        static const int bases[] = {2, 10, 16, 36};
        for (size_t k = 0; k < sizeof(bases) / sizeof(bases[0]); ++k) {
            std::string s = ToBase(aa, bases[k]);
            BigInt y = FromBase(s, bases[k]);
            check(y == aa, "rand.radix", "base " + std::to_string(bases[k]) + " 往返失败");
        }
        BigInt parse_back(aa.toDec());
        check(parse_back == aa, "rand.dec_roundtrip", "toDec/parse 往返失败");

        // powmod 一致性：b^(e1+e2) ≡ b^e1·b^e2 (mod m)；m 为奇数
        std::string sm = rnd_digits(rng, 120);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        BigInt M(sm);
        BigInt B = modPos(rnd_big(rng, 110, false), M);
        BigInt E1(rnd_digits(rng, 60));
        BigInt E2(rnd_digits(rng, 60));
        BigInt E = add(E1, E2);
        BigInt r1 = powMod(B, E1, M);
        BigInt r2 = powMod(B, E2, M);
        BigInt r12 = powMod(B, E, M);
        BigInt prod = modPos(mul(r1, r2), M);
        check(prod == r12, "rand.powmod.consistency", "b^(e1+e2) != b^e1*b^e2 mod m");
        check(powMod(B, BigInt(0ULL), M) == BigInt(1ULL), "rand.powmod.one", "b^0 != 1");
        check(powMod(B, E, M) == r12, "rand.powmod.repeat", "同输入两次结果不一致");
    }

    // 模逆：选与 a 互质的奇模
    for (int t = 0; t < 20; ++t) {
        std::string sm = rnd_digits(rng, 60);
        if (((sm.back() - '0') & 1) == 0) sm.back() = '7';
        BigInt M(sm);
        BigInt A = modPos(rnd_big(rng, 50, false), M);
        if (gcd(A, M).isOne() && !A.isZero()) {
            BigInt inv;
            bool ok = ModInverse(A, M, inv);
            check(ok && modPos(mul(A, inv), M) == BigInt(1ULL),
                  "rand.modinv", "a*a^-1 != 1 mod m");
            break;
        }
    }

    // 阶乘递推：n! = (n-1)! * n
    static const unsigned long fac_ns[] = {1, 2, 5, 20, 80, 200};
    for (size_t k = 0; k < sizeof(fac_ns) / sizeof(fac_ns[0]); ++k) {
        unsigned long n = fac_ns[k];
        BigInt f = expr::facU((u64)n);
        if (n >= 1) {
            BigInt fprev = expr::facU((u64)(n - 1));
            check(mul(fprev, BigInt((unsigned long long)n)) == f, "rand.fac.recur",
                  std::to_string(n) + "! 递推不一致");
        } else {
            check(f == BigInt(1ULL), "rand.fac.zero", "0! != 1");
        }
    }

    // BigRat / BigFloat 基础往返
    BigRat half = BigRat("1/3") + BigRat("1/6");
    check(half == BigRat("1/2"), "rand.bigrat.13_16", "1/3+1/6 != 1/2");
    BigRat norm("2/4");
    check(norm == BigRat("1/2"), "rand.bigrat.norm", "2/4 约分 != 1/2");
    static const char *fp_strs[] = {"0.1", "123.456", "-7.89", "3.14159265358979"};
    for (size_t k = 0; k < sizeof(fp_strs) / sizeof(fp_strs[0]); ++k) {
        BigFloat x(fp_strs[k], 50);
        BigFloat y(x.str(), 50);
        check(x == y, "rand.bigfloat.roundtrip", std::string(fp_strs[k]) + " parse/str 往返失败");
    }
    BigFloat x("0.1", 50), y("0.2", 50);
    BigFloat z = x + y;
    check(BigFloat(z.str(), 50) == z, "rand.bigfloat.add", "0.1+0.2 往返失败");
}

void signal_handler(int) {
    g_stats.signal_flag.fetch_add(1);
    g_abort_reason = "signal";
}

} // namespace

int main(int argc, char **argv) {
    double hours = 24.0;
    double progress_sec = 30.0;
    long long max_iters = 0;
    uint64_t seed = 0x9e3779b97f4a7c15ULL;
    std::string out_path;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char *name) -> std::string {
            (void)name;
            if (++i >= argc) { std::printf("SOAK_ABORT reason=missing_arg %s\n", name); std::fflush(stdout); std::exit(2); }
            return std::string(argv[i]);
        };
        if (a == "--hours") hours = std::atof(next("hours").c_str());
        else if (a == "--seed") {
            std::string s = next("seed");
            seed = std::strtoull(s.c_str(), nullptr, 0);
        } else if (a == "--max-iters") max_iters = std::atoll(next("max-iters").c_str());
        else if (a == "--progress-sec") progress_sec = std::atof(next("progress-sec").c_str());
        else if (a == "--out") out_path = next("out");
        else { std::printf("SOAK_ABORT reason=unknown_arg %s\n", a.c_str()); std::fflush(stdout); return 2; }
    }
    if (hours <= 0) hours = 24.0;

#if defined(_WIN32)
    g_pid = GetCurrentProcessId();
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGABRT, signal_handler);
#else
    g_pid = getpid();
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGABRT, signal_handler);
#endif

    if (!out_path.empty()) {
        g_logf = std::fopen(out_path.c_str(), "a");
        if (!g_logf) { std::printf("SOAK_ABORT reason=log_open %s\n", out_path.c_str()); std::fflush(stdout); return 2; }
    }

    const char *sha_env = std::getenv("SOAK_HEADER_SHA256");
    std::string sha = sha_env ? std::string(sha_env) : "unknown";

    std::mt19937_64 rng(seed);
    double t0 = now_s();
    double expected_s = hours * 3600.0;

    {
        std::ostringstream os;
        os << "SOAK_START expected_s=" << (long long)expected_s
           << " seed=0x" << std::hex << seed << std::dec
           << " pid=" << g_pid
           << " header_sha256=" << sha;
        emit(os.str());
    }

    long long iter = 0;
    double last_progress = -1e9;
    bool aborted = false;
    std::string abort_reason;

    while (true) {
        double el = now_s() - t0;
        if (el >= expected_s) break;
        if (max_iters > 0 && iter >= max_iters) break;
        if (g_stats.signal_flag.load()) { aborted = true; abort_reason = "signal_flag"; break; }
        ++iter;
        try {
            edge_pair_battery(rng);
            random_battery(rng);
        } catch (const std::exception &e) {
            record_fail("iteration.exception", e.what());
        } catch (...) {
            record_fail("iteration.exception", "unknown");
        }

        el = now_s() - t0;
        if (el - last_progress >= progress_sec) {
            last_progress = el;
            std::ostringstream os;
            os << "SOAK_PROGRESS iter=" << iter
               << " elapsed_s=" << (long long)el
               << " checks=" << g_stats.checks.load()
               << " fail=" << g_stats.fail.load();
            emit(os.str());
        }
    }

    double el = now_s() - t0;
    if (aborted) {
        std::ostringstream os;
        os << "SOAK_ABORT reason=" << abort_reason
           << " iter=" << iter << " elapsed_s=" << (long long)el
           << " checks=" << g_stats.checks.load()
           << " fail=" << g_stats.fail.load();
        emit(os.str());
        return 3;
    }

    std::ostringstream os;
    os << "SOAK_END elapsed_s=" << (long long)el
       << " iters=" << iter
       << " checks=" << g_stats.checks.load()
       << " fail=" << g_stats.fail.load()
       << " header_sha256=" << sha;
    emit(os.str());
    emit(std::string("SOAK_RESULT=") + (g_stats.fail.load() == 0 ? "OK" : "FAIL"));
    return g_stats.fail.load() == 0 ? 0 : 1;
}
