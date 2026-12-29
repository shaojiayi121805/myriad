/* ============================================================================
 * calibrate_thresholds.cpp — Myriad 阈值独立标定程序
 *
 * 目的：在本机真实测量可由公开接口观测的运算代价曲线，作为阈值集中配置的
 * 标定依据。本程序只 include myriad.h 使用公开接口，不修改 myriad.h。
 *
 * 重要说明（诚实性约束）：
 *   - 公开接口无法隔离内部单条乘法/除法路径（basecase / Kara / Toom / NTT /
 *     FFT），因此本程序给出的是“整体运算每 op 耗时随规模的曲线”，而不是
 *     某两条内部路径的直接交点。无法隔离测量的阈值，程序在 emit 模式下
 *     一律回退集中头默认值，并标注“未实测，保留默认”。
 *   - 程序不在运行期自动改写任何配置；测量结果只输出到 stdout / 结果文件。
 *
 * 固定编译选项（见 scripts/run_calibrate.ps1 与报告）：
 *   g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I.
 *
 * 用法：
 *   calibrate_thresholds                 人读表（默认基准扫描）
 *   calibrate_thresholds --csv           CSV 行（bench,digits,approx_limbs,reps,median_us,min_us）
 *   calibrate_thresholds --emit-header   输出配置头数值片段（#define MACRO value）
 *   calibrate_thresholds --emit-defaults 输出 宏名<TAB>默认值 对照清单
 *   calibrate_thresholds --probe         在已记录阈值附近做定点观测
 *
 * 退出码：0 成功；2 参数错误；1 其他运行错误。
 * ========================================================================== */

#include "myriad.h"
#include "config/myriad_thresholds.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

namespace {

const double kDigitsPerLimb = 19.27; /* 64-bit limb ≈ 19.26 十进制位，仅用于换算展示 */

/* 固定随机种子，保证样本可复现。 */
std::mt19937_64 &rng() {
    static std::mt19937_64 g(20261227ULL);
    return g;
}

/* 跨调用保留的结果槽，防止编译器把被测量结果优化掉；不读取其内容。 */
BigInt &intSink() { static BigInt v; return v; }
std::string &strSink() { static std::string v; return v; }
BigFloat &bfSink() { static BigFloat v; return v; }

/* 生成 n 位随机十进制数字串（首位 1..9，其余 0..9）。 */
std::string randDigits(int n) {
    if (n <= 0) return "0";
    std::string s(n, '0');
    s[0] = (char)('1' + (int)(rng()() % 9));
    for (int i = 1; i < n; ++i) s[i] = (char)('0' + (int)(rng()() % 10));
    return s;
}

struct Result {
    double medianUs;
    double minUs;
    int reps;
};

/* 计时：先热身，再取 reps 次稳态测量的中位与最小值（us/op）。 */
template <class Fn>
Result benchOp(int reps, Fn &&fn) {
    for (int w = 0; w < 2; ++w) fn();

    std::vector<double> samples;
    samples.reserve(reps);
    for (int r = 0; r < reps; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        fn();
        auto t1 = std::chrono::steady_clock::now();
        double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        samples.push_back(us);
    }
    std::sort(samples.begin(), samples.end());
    double medianUs = samples.empty() ? 0.0 : samples[samples.size() / 2];
    double minUs = samples.empty() ? 0.0 : samples.front();
    return Result{medianUs, minUs, reps};
}

void printHumanHeader() {
    std::printf("%-12s %8s %12s %6s %12s %12s\n",
                "bench", "digits", "approx_limbs", "reps", "median_us", "min_us");
    std::printf("%-12s %8s %12s %6s %12s %12s\n",
                "----", "------", "------------", "----", "---------", "-------");
}

void printCsvRow(const char *bench, int digits, const Result &r) {
    std::printf("%s,%d,%.1f,%d,%.3f,%.3f\n",
                bench, digits, digits / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
}

/* 根据规模选择重复次数：小规模多跑取稳，大规模少跑控总时长。 */
int repsFor(int digits) {
    if (digits <= 128) return 300;
    if (digits <= 512) return 120;
    if (digits <= 2048) return 40;
    return 12;
}

/* ------------------------------- 基准扫描 -------------------------------- */

void runMul(bool csv) {
    const int sizes[] = {64, 96, 128, 192, 256, 384, 512, 768, 1024,
                         1536, 2048, 3072, 4096, 6144, 8192, 12288, 16384};
    if (!csv) std::printf("\n== mul（公开乘法 a*b）==\n"), printHumanHeader();
    for (int d : sizes) {
        BigInt a(randDigits(d));
        BigInt b(randDigits(d));
        Result r = benchOp(repsFor(d), [&]() { BigInt p = a * b; intSink() = p; });
        if (csv) printCsvRow("mul", d, r);
        else std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                         "mul", d, d / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
    }
}

void runSqr(bool csv) {
    const int sizes[] = {64, 128, 192, 256, 384, 512, 768, 1024, 1536,
                         2048, 3072, 4096, 6144, 8192, 12288, 16384};
    if (!csv) std::printf("\n== sqr（公开平方 a*a，内部平方路径）==\n"), printHumanHeader();
    for (int d : sizes) {
        BigInt a(randDigits(d));
        Result r = benchOp(repsFor(d), [&]() { BigInt p = a * a; intSink() = p; });
        if (csv) printCsvRow("sqr", d, r);
        else std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                         "sqr", d, d / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
    }
}

void runDivMod(bool csv) {
    const int sizes[] = {128, 256, 512, 1024, 2048, 4096, 8192, 16384};
    if (!csv) std::printf("\n== divmod（公开 DivMod(a,b)，等长）==\n"), printHumanHeader();
    for (int d : sizes) {
        BigInt a(randDigits(d + 8));
        BigInt b(randDigits(d));
        Result r = benchOp(repsFor(d) / 2 + 5, [&]() {
            std::pair<BigInt, BigInt> qr = DivMod(a, b);
            intSink() = qr.first;
        });
        if (csv) printCsvRow("divmod", d, r);
        else std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                         "divmod", d, d / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
    }
}

void runParse(bool csv) {
    const int sizes[] = {64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
    if (!csv) std::printf("\n== parse（字符串 -> BigInt）==\n"), printHumanHeader();
    for (int d : sizes) {
        std::string s = randDigits(d);
        Result r = benchOp(repsFor(d), [&]() { BigInt x = BigInt(s); intSink() = x; });
        if (csv) printCsvRow("parse", d, r);
        else std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                         "parse", d, d / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
    }
}

void runFormat(bool csv) {
    const int sizes[] = {64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
    if (!csv) std::printf("\n== format（BigInt -> 十进制串 toDec）==\n"), printHumanHeader();
    for (int d : sizes) {
        BigInt a(randDigits(d));
        Result r = benchOp(repsFor(d), [&]() { std::string s = a.toDec(); strSink() = s; });
        if (csv) printCsvRow("format", d, r);
        else std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                         "format", d, d / kDigitsPerLimb, r.reps, r.medianUs, r.minUs);
    }
}

void runBigFloat(bool csv) {
    const int precs[] = {20, 40, 50, 80, 120, 160, 180, 200, 260};
    if (!csv) std::printf("\n== bigfloat（BigFloat 加/减/乘/除，按 prec）==\n"), printHumanHeader();
    for (int p : precs) {
        std::string sa = randDigits(p), sb = randDigits(p);
        BigFloat x(sa, p), y(sb, p);
        Result ra = benchOp(80, [&]() { BigFloat z = x + y; bfSink() = z; });
        Result rs = benchOp(80, [&]() { BigFloat z = x - y; bfSink() = z; });
        Result rm = benchOp(80, [&]() { BigFloat z = x * y; bfSink() = z; });
        Result rd = benchOp(40, [&]() { BigFloat z = x / y; bfSink() = z; });
        if (csv) {
            printCsvRow("bf_add", p, ra);
            printCsvRow("bf_sub", p, rs);
            printCsvRow("bf_mul", p, rm);
            printCsvRow("bf_div", p, rd);
        } else {
            std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                        "bf_add", p, p / kDigitsPerLimb, ra.reps, ra.medianUs, ra.minUs);
            std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                        "bf_sub", p, p / kDigitsPerLimb, rs.reps, rs.medianUs, rs.minUs);
            std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                        "bf_mul", p, p / kDigitsPerLimb, rm.reps, rm.medianUs, rm.minUs);
            std::printf("%-12s %8d %12.1f %6d %12.3f %12.3f\n",
                        "bf_div", p, p / kDigitsPerLimb, rd.reps, rd.medianUs, rd.minUs);
        }
    }
}

/* --------------------- 阈值附近定点观测（--probe） --------------------- */

struct ProbePoint { const char *name; int limbs; };

void runProbe() {
    /* 与 inventory 中乘法/除法相关阈值对应的 limb 规模；digits = limbs*19.27。 */
    const ProbePoint pts[] = {
        {"MYRIAD_KARA_THRESH", MYRIAD_KARA_THRESH},
        {"MYRIAD_SQR_KARA_THRESH", MYRIAD_SQR_KARA_THRESH},
        {"MYRIAD_TOOM_THRESH", MYRIAD_TOOM_THRESH},
        {"MYRIAD_TOOM_MUL_THRESH", MYRIAD_TOOM_MUL_THRESH},
        {"MYRIAD_FFT_THRESH", MYRIAD_FFT_THRESH},
        {"MYRIAD_NTT_THRESH", MYRIAD_NTT_THRESH},
        {"GJ_BZ_THRESHOLD", GJ_BZ_THRESHOLD},
        {"GJ_DIVNEWTON_MIN", GJ_DIVNEWTON_MIN},
    };
    std::printf("\n== probe：已记录阈值附近公开运算耗时（观测用，非路径交点）==\n");
    std::printf("%-26s %8s %8s %12s %12s\n", "macro", "limbs", "digits", "mul_us", "sqr_us");
    for (const auto &pt : pts) {
        int d = (int)(pt.limbs * kDigitsPerLimb) + 8;
        BigInt a(randDigits(d));
        BigInt b(randDigits(d));
        Result rm = benchOp(repsFor(d), [&]() { BigInt p = a * b; intSink() = p; });
        Result rs = benchOp(repsFor(d), [&]() { BigInt p = a * a; intSink() = p; });
        std::printf("%-26s %8d %8d %12.3f %12.3f\n",
                    pt.name, pt.limbs, d, rm.medianUs, rs.medianUs);
    }
}

/* ------------------------- emit 模式：默认值片段 ------------------------ */

struct DefMacro { const char *name; long long value; const char *status; const char *expr; };

/* 与 config/myriad_thresholds.h 一一对应（63 个宏：60 个数字型 + 3 个 profile 别名）；
 * status 标注本机标定状态；expr 非空时 --emit-header 保留宏别名表达式，
 * --emit-defaults 始终输出解析后的数值便于与头文件逐项比对。 */
const DefMacro kDefaults[] = {
    {"GJ_NTT_THRESHOLD",        GJ_NTT_THRESHOLD,        "default; not measured", nullptr},
    {"MYRIAD_KARA_THRESH",      MYRIAD_KARA_THRESH,      "default; not measured", nullptr},
    {"MYRIAD_SQR_KARA_THRESH",  MYRIAD_SQR_KARA_THRESH,  "default; not measured", nullptr},
    {"MYRIAD_TOOM_THRESH",      MYRIAD_TOOM_THRESH,      "default; not measured", nullptr},
    {"MYRIAD_TOOM_MUL_THRESH",  MYRIAD_TOOM_MUL_THRESH,  "default; not measured", nullptr},
    {"MYRIAD_TOOM4_THRESH",     MYRIAD_TOOM4_THRESH,     "default; disabled by design", nullptr},
    {"MYRIAD_KPAR_MIN",         MYRIAD_KPAR_MIN,         "default; parallel, not measured", nullptr},
    {"MYRIAD_KPAR_MAX",         MYRIAD_KPAR_MAX,         "default; parallel, not measured", nullptr},
    {"MYRIAD_NTT_THRESH",       MYRIAD_NTT_THRESH,       "default; source: measured on i5-12600KF", nullptr},
    {"MYRIAD_FFT_THRESH",       MYRIAD_FFT_THRESH,       "default; source: measured on i5-12600KF", nullptr},
    {"MYRIAD_FFT_MAX_N",        MYRIAD_FFT_MAX_N,        "correctness boundary", nullptr},
    {"GJ_MPN_KARA_TH",          GJ_MPN_KARA_TH,          "default; internal, not measured", nullptr},
    {"GJ_BZ_THRESHOLD",         GJ_BZ_THRESHOLD,         "default; not measured", nullptr},
    {"GJ_BZ_BASE",              GJ_BZ_BASE,              "parameter", nullptr},
    {"MYRIAD_BZ_BASE",          MYRIAD_BZ_BASE,          "parameter", nullptr},
    {"GJ_DIVNEWTON_MIN",        GJ_DIVNEWTON_MIN,        "default; not measured", nullptr},
    {"MYRIAD_DIV_DC_MIN",       MYRIAD_DIV_DC_MIN,       "default; not measured", nullptr},
    {"MYRIAD_EGCD_HALF_STOP",   MYRIAD_EGCD_HALF_STOP,   "default; not measured", nullptr},
    {"MYRIAD_EGCD_HALF_MIN",    MYRIAD_EGCD_HALF_MIN,    "default; not measured", nullptr},
    {"MYRIAD_EGCD_HALF_NUM",    MYRIAD_EGCD_HALF_NUM,    "ratio", nullptr},
    {"MYRIAD_EGCD_HALF_DEN",    MYRIAD_EGCD_HALF_DEN,    "ratio", nullptr},
    {"MYRIAD_HGCD_BASE",        MYRIAD_HGCD_BASE,        "default; not measured", nullptr},
    {"MYRIAD_HGCD_ONE_STEP_MIN",MYRIAD_HGCD_ONE_STEP_MIN,"default; source: measured", nullptr},
    {"MYRIAD_HGCD_FIXED_SWITCH",MYRIAD_HGCD_FIXED_SWITCH,"default; source: measured", nullptr},
    {"MYRIAD_HGCD_ONE_NUM",     MYRIAD_HGCD_ONE_NUM,     "ratio", nullptr},
    {"MYRIAD_HGCD_ONE_DEN",     MYRIAD_HGCD_ONE_DEN,     "ratio", nullptr},
    {"MYRIAD_HGCD_TARGET_NUM",  MYRIAD_HGCD_TARGET_NUM,  "ratio", nullptr},
    {"MYRIAD_HGCD_TARGET_DEN",  MYRIAD_HGCD_TARGET_DEN,  "ratio", nullptr},
    {"MYRIAD_GCD_FIXED_MAX",    MYRIAD_GCD_FIXED_MAX,    "default; source: measured", nullptr},
    {"MYRIAD_PAR_MIN",          MYRIAD_PAR_MIN,          "default; parallel, not measured", nullptr},
    {"MYRIAD_PAR_MAX",          MYRIAD_PAR_MAX,          "default; parallel, not measured", nullptr},
    {"MYRIAD_PARSE_PAR_MIN_K",  MYRIAD_PARSE_PAR_MIN_K,  "default; parallel, not measured", nullptr},
    {"MYRIAD_DEC_PAR_MIN",      MYRIAD_DEC_PAR_MIN,      "default; parallel, not measured", nullptr},
    {"MYRIAD_PARSE_LEAF",       MYRIAD_PARSE_LEAF,       "default; not measured", nullptr},
    {"MYRIAD_DEC_LEAF",         MYRIAD_DEC_LEAF,         "default; not measured", nullptr},
    {"DEC_REC_MIN_CHUNKS",      DEC_REC_MIN_CHUNKS,      "default; wired via decRecMinChunks()", nullptr},
    {"MYRIAD_SSE2_MIN",         MYRIAD_SSE2_MIN,         "default; source: measured", nullptr},
    {"MYRIAD_AVX2_MIN",         MYRIAD_AVX2_MIN,         "default; source: measured", nullptr},
    {"MYRIAD_AVX512_MIN",       MYRIAD_AVX512_MIN,       "conservative; unverified on real AVX512", nullptr},
    {"MYRIAD_NEON_MIN",         MYRIAD_NEON_MIN,         "conservative; unverified on real NEON", nullptr},
    {"MYRIAD_XOR_SSE2_MIN",     MYRIAD_XOR_SSE2_MIN,     "default; not measured", nullptr},
    {"MYRIAD_XOR_AVX1_MIN",     MYRIAD_XOR_AVX1_MIN,     "default; not measured", nullptr},
    {"MYRIAD_XOR_AVX2_MIN",     MYRIAD_XOR_AVX2_MIN,     "default; not measured", nullptr},
    {"MYRIAD_XOR_AVX512_MIN",   MYRIAD_XOR_AVX512_MIN,   "conservative; unverified", nullptr},
    {"MYRIAD_XOR_NEON_MIN",     MYRIAD_XOR_NEON_MIN,     "conservative; unverified on real NEON", nullptr},
    {"MYRIAD_SHIFT_SSE2_MIN",   MYRIAD_SHIFT_SSE2_MIN,   "default; not measured", nullptr},
    {"MYRIAD_SHIFT_AVX2_MIN",   MYRIAD_SHIFT_AVX2_MIN,   "default; not measured", nullptr},
    {"MYRIAD_SHIFT_AVX512_MIN", MYRIAD_SHIFT_AVX512_MIN, "conservative; unverified", nullptr},
    {"MYRIAD_SHIFT_NEON_MIN",   MYRIAD_SHIFT_NEON_MIN,   "conservative; unverified on real NEON", nullptr},
    {"GJ_CUDA_MIN_LIMBS",       GJ_CUDA_MIN_LIMBS,       "default; no GPU on host", nullptr},
    {"GJ_CUDA_BATCH_MAX",       GJ_CUDA_BATCH_MAX,       "default; no GPU on host", nullptr},
    {"MYRIAD_CUDA_MIN_LIMBS",   MYRIAD_CUDA_MIN_LIMBS,   "default; source: measured 2026-12-30 (unit: NTT n, u32 words)", nullptr},
    {"MYRIAD_CUDA_BATCH_MAX",   MYRIAD_CUDA_BATCH_MAX,   "default; no GPU on host", nullptr},
    {"MYRIAD_BFDEC_PREC_MAX",       MYRIAD_BFDEC_PREC_MAX,       "default; functional gate (master switch)", nullptr},
    {"MYRIAD_BFDEC_ADD_PREC_MAX",   MYRIAD_BFDEC_ADD_PREC_MAX,   "default; source: measured crossover 2026-12-30", nullptr},
    {"MYRIAD_BFDEC_SUB_PREC_MAX",   MYRIAD_BFDEC_SUB_PREC_MAX,   "default; source: measured crossover 2026-12-30", nullptr},
    {"MYRIAD_BFDEC_MUL_PREC_MAX",   MYRIAD_BFDEC_MUL_PREC_MAX,   "default; source: measured crossover 2026-12-30", nullptr},
    {"MYRIAD_BFDEC_DIV_PREC_MAX",   MYRIAD_BFDEC_DIV_PREC_MAX,   "default; source: measured crossover 2026-12-30", nullptr},
    {"MYRIAD_BFDEC_EXP_DIFF_MAX",   MYRIAD_BFDEC_EXP_DIFF_MAX,   "default; functional gate", nullptr},
    {"MYRIAD_BFDEC_DC_MAX",         MYRIAD_BFDEC_DC_MAX,         "capacity boundary", nullptr},
    {"MYRIAD_PROFILE_AVX512_MIN",       MYRIAD_PROFILE_AVX512_MIN,       "alias; conservative (unverified on real AVX512)", "MYRIAD_AVX512_MIN"},
    {"MYRIAD_PROFILE_XOR_AVX512_MIN",   MYRIAD_PROFILE_XOR_AVX512_MIN,   "alias; conservative (unverified on real AVX512)", "MYRIAD_XOR_AVX512_MIN"},
    {"MYRIAD_PROFILE_SHIFT_AVX512_MIN", MYRIAD_PROFILE_SHIFT_AVX512_MIN, "alias; conservative (unverified on real AVX512)", "MYRIAD_SHIFT_AVX512_MIN"},
};

void emitHeader() {
    std::printf("/* Generated by tools/calibrate_thresholds.cpp --emit-header.\n");
    std::printf(" * Values below are the centralized defaults; host measurement did not\n");
    std::printf(" * replace them unless status says measured. Do not auto-measure at runtime. */\n");
    for (const auto &m : kDefaults) {
        if (m.expr)
            std::printf("#define %-28s %-6s /* %s */\n", m.name, m.expr, m.status);
        else
            std::printf("#define %-28s %-6lld /* %s */\n", m.name, m.value, m.status);
    }
}

void emitDefaults() {
    std::printf("macro\tdefault\tstatus\n");
    for (const auto &m : kDefaults) {
        std::printf("%s\t%lld\t%s\n", m.name, m.value, m.status);
    }
}

} /* namespace */

int main(int argc, char **argv) {
    bool csv = false, emitHdr = false, emitDef = false, probe = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--csv") == 0) csv = true;
        else if (std::strcmp(argv[i], "--emit-header") == 0) emitHdr = true;
        else if (std::strcmp(argv[i], "--emit-defaults") == 0) emitDef = true;
        else if (std::strcmp(argv[i], "--probe") == 0) probe = true;
        else { std::fprintf(stderr, "unknown option: %s\n", argv[i]); return 2; }
    }

    if (emitHdr) { emitHeader(); return 0; }
    if (emitDef) { emitDefaults(); return 0; }

    if (probe) { runProbe(); return 0; }

    if (csv) {
        std::printf("bench,digits,approx_limbs,reps,median_us,min_us\n");
        runMul(true);
        runSqr(true);
        runDivMod(true);
        runParse(true);
        runFormat(true);
        runBigFloat(true);
    } else {
        std::printf("Myriad threshold calibration — host: %s\n",
#ifdef __x86_64__
                    "x86_64"
#else
                    "generic"
#endif
        );
        runMul(false);
        runSqr(false);
        runDivMod(false);
        runParse(false);
        runFormat(false);
        runBigFloat(false);
    }
    return 0;
}
