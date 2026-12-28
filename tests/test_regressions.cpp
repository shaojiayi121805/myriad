// 回归测试（不依赖 GMP / CUDA）：
//  1) powMod 栈上窗口表（n <= 32 热路径）正确性复核；
//  2) addPrimePower 在 u128 超出 u64 时不得截断到 u64；
//  3) Isqrt 完全平方数不得返回偏小值（BUG G：Toom-3 平方求值在两半
//     相等时未清零求值缓冲，残留垃圾参与平方/乘积，导致余数借位误判、
//     候选平方根被多减 1）；
//  4) 极大操作数 FFT 平方/乘积不得因 18-bit 分块舍入而静默出错（BUG H）。
// 覆盖 src/62_montgomery_powmod.h 的 powModWithCtxTo 栈表，
// src/80_expr.h 的 addPrimePower 大整数回退路径与 Isqrt 路径，
// 以及 src/35_mul_fast.h 的 Toom-3 求值与 FFT 分块调度。

#include <cstdio>
#include <string>
#include <vector>
#include "myriad.h"

using namespace myriad;

static int g_checks = 0;
static int g_failed = 0;

static void check(bool ok, const std::string &name) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL: %s\n", name.c_str());
    }
}

// 朴素重复平方参考实现（与库内实现独立，仅作对照）。
static BigInt refPowMod(BigInt base, const BigInt &exp, const BigInt &m) {
    BigInt acc(1ULL);
    base = modPos(base, m);
    int bits = (int)exp.bitLength();
    for (int k = bits - 1; k >= 0; k--) {
        acc = modPos(mul(acc, acc), m);
        if (exp.getBit((size_t)k)) acc = modPos(mul(acc, base), m);
    }
    return acc;
}

static void checkPowMod(const char *name, const std::string &baseDec,
                        const std::string &expDec, const BigInt &m) {
    BigInt base(baseDec), exp(expDec);
    BigInt got = powMod(base, exp, m);
    BigInt want = refPowMod(base, exp, m);
    check(cmp(got, want) == 0, name);
}

// BUG H（FFT 大整数平方静默错误）：18-bit 分块在极大操作数上把近零抵消系数
// 推过舍入边界。全 1 平方 (2^(64n)-1)^2 = 2^(128n) - 2^(64n+1) + 1，参考值由
// 移位直接构造，不依赖 GMP。2301/2302 对应云 fuzz 原始复现尺寸；1833/1834 为
// 裸 FFT 复现点（该尺寸区间调度走 FFT 路径）。
static void checkFftSquareOnes(size_t n) {
    BigInt one(1ULL);
    BigInt T = shlBits(one, 64 * n);          // 2^(64n)
    BigInt a = sub(T, one);                   // 2^(64n)-1
    BigInt H = shlBits(one, 128 * n);         // 2^(128n)
    BigInt D = shlBits(BigInt(2ULL), 64 * n); // 2^(64n+1)
    BigInt want = add(sub(H, D), one);        // 2^(128n) - 2^(64n+1) + 1
    BigInt got = mul(a, a);
    char nm[96];
    std::snprintf(nm, sizeof(nm), "large square all-ones n=%zu", n);
    check(cmp(got, want) == 0, nm);
}

static BigInt sparseS(const std::vector<size_t> &bits) {
    BigInt s(0);
    for (size_t p : bits) {
        BigInt t(1);
        t.shlBitsInPlace(p);
        s = add(s, t);
    }
    return s;
}

// floor(sqrt(N)) 的基本性质：R^2 <= N < (R+1)^2
static bool floorProp(const BigInt &R, const BigInt &N) {
    BigInt R1 = add(R, BigInt(1));
    return cmp(mul(R, R), N) <= 0 && cmp(mul(R1, R1), N) > 0;
}

static void checkIsqrtSparse(const char *name, const std::vector<size_t> &bits) {
    BigInt s = sparseS(bits);
    BigInt s2 = mul(s, s);

    BigInt r = Isqrt(s2);
    check(cmp(r, s) == 0, name);
    check(floorProp(r, s2), std::string(name) + " [floor s^2]");

    BigInt rLo = Isqrt(sub(s2, BigInt(1)));
    check(cmp(rLo, sub(s, BigInt(1))) == 0, std::string(name) + " [s^2-1]");
    check(floorProp(rLo, sub(s2, BigInt(1))), std::string(name) + " [floor s^2-1]");

    BigInt rHi = Isqrt(add(s2, BigInt(1)));
    check(cmp(rHi, s) == 0, std::string(name) + " [s^2+1]");
    check(floorProp(rHi, add(s2, BigInt(1))), std::string(name) + " [floor s^2+1]");
}

// ---- 3) Isqrt 完全平方数回归（BUG G，云端 fuzzer 原始用例的根）----
// 下列 s 为云端 24h fuzzer 命中用例的正确平方根（完全平方数的根）；
// 每条重建 s^2，复核 Isqrt(s^2)=s、Isqrt(s^2-1)=s-1、Isqrt(s^2+1)=s。
static const std::vector<size_t> kSqrtCases[] = {
    {{5866, 15402, 36853, 57216, 57225, 57227, 57228, 57233, 57235, 57237,
      57239, 57243, 57244, 57245, 57250, 57251, 57255, 57257, 57258, 57260,
      57264, 57266, 57267, 57272, 57273, 57274, 57278, 57279}},
    {{5271, 19289, 23257, 37342, 45432, 51137, 51138, 51141, 51142, 51145,
      51148, 51149, 51152, 51155, 51157, 51162, 51163, 51166, 51171, 51172,
      51173, 51174, 51175, 51177, 51178, 51179, 51187, 51189, 51192, 51193,
      51196, 51199}},
    {{10632, 27016, 84000, 95374, 98241, 98242, 98248, 98249, 98255, 98256,
      98258, 98259, 98265, 98269, 98273, 98275, 98277, 98279, 98285, 98286,
      98287, 98294, 98296, 98298, 98301, 98302, 98303}},
    {{7171, 17411, 46739, 55339, 57518, 61379, 61381, 61382, 61384, 61386,
      61388, 61390, 61391, 61392, 61393, 61394, 61395, 61397, 61398, 61399,
      61400, 61401, 61405, 61407, 61408, 61409, 61410, 61411, 61412, 61413,
      61414, 61415, 61416, 61417, 61420, 61421, 61422, 61423, 61424, 61425,
      61427, 61428, 61433, 61434, 61435, 61436, 61437, 61439}},
    {{18028, 28268, 45397, 61442, 61443, 61444, 61446, 61447, 61450, 61451,
      61454, 61455, 61456, 61463, 61465, 61468, 61469, 61470, 61473, 61475,
      61476, 61478, 61481, 61483, 61488, 61489, 61490, 61491, 61492, 61495,
      61497}},
    {{10082, 19618, 33531, 42673, 54169, 57217, 57218, 57220, 57221, 57223,
      57226, 57227, 57228, 57229, 57231, 57233, 57234, 57236, 57237, 57238,
      57242, 57243, 57244, 57245, 57248, 57250, 57251, 57252, 57254, 57256,
      57259, 57264, 57265, 57266, 57268, 57270, 57272, 57273, 57277, 57279}},
    {{3445, 17269, 46198, 56635, 79155, 82881, 82882, 82884, 82885, 82888,
      82891, 82895, 82897, 82898, 82903, 82906, 82909, 82910, 82911, 82914,
      82919, 82924, 82925, 82929, 82930, 82931, 82933, 82935, 82937, 82942}},
    {{4403, 15347, 35452, 65536, 65538, 65539, 65540, 65548, 65550, 65551,
      65553, 65554, 65556, 65558, 65559, 65561, 65562, 65564, 65567, 65569,
      65570, 65572, 65573, 65576, 65577, 65578, 65581, 65583, 65584, 65586,
      65587, 65590, 65591, 65592, 65593, 65594, 65599}},
};
static const char *kSqrtNames[] = {
    "isqrt finding 1133528 (895 limbs)",
    "isqrt finding 2100995 (800 limbs)",
    "isqrt finding 1144340 (1536 limbs)",
    "isqrt finding 1735536 (960 limbs)",
    "isqrt finding 2976441 (961 limbs)",
    "isqrt finding 3134191 (895 limbs)",
    "isqrt finding 3305648 (1296 limbs)",
    "isqrt finding 818760 (1025 limbs)",
};

int main() {
    // ---- BUG H: 大整数平方全 1 用例（2301/2302 云 fuzz 复现，1833/1834 FFT 区间）----
    checkFftSquareOnes(1833);
    checkFftSquareOnes(1834);
    checkFftSquareOnes(2301);
    checkFftSquareOnes(2302);

    // ---- 1) powMod 栈上窗口表（模数 2047 位，n=32，落在 n<=32 热路径）----
    BigInt m(1ULL);
    m.shlBitsInPlace(2047);
    m.addSmallInPlace(199); // 奇数模数，避免 Montgomery 偶数路径

    // 指数 >96 位，强制走 6-bit 奇数窗口表路径（栈上 tab[TS][32]）。
    checkPowMod("powMod stack window: base small",
                "7",
                "123456789012345678901234567890123456789012345678901234567890",
                m);
    checkPowMod("powMod stack window: base large",
                "123456789012345678901234567890123456789012345678901234567890",
                "987654321098765432109876543210987654321098765432109876543210",
                m);

    // 小模数 / 小指数对照（朴素二进制路径）。
    BigInt m3(101ULL);
    check(powMod(BigInt(3), BigInt(20ULL), m3).toDec() ==
              refPowMod(BigInt(3), BigInt(20ULL), m3).toDec(),
          "powMod small modulus");

    // ---- 2) addPrimePower 截断复核 ----
    // 2^10 = 1024（u64 路径，正常值）。
    {
        expr::FacCollector C(1024U);
        expr::addPrimePower(C, 2U, 10U);
        BigInt got = C.finish();
        check(cmp(got, BigInt(1024ULL)) == 0, "addPrimePower u64 branch");
    }
    // 3^20 ≈ 3.49e9，仍在 u64 内（u64 路径）。
    {
        expr::FacCollector C(1024U);
        expr::addPrimePower(C, 3U, 20U);
        BigInt got = C.finish();
        BigInt ref(1ULL);
        for (unsigned k = 0; k < 20U; k++) ref.mulSmallInPlace(3U);
        check(cmp(got, ref) == 0, "addPrimePower 3^20 within u64");
    }
    // 65535^5 ≈ 1.21e24，落在 (u64max, u128max]：旧实现会把高位截断到 u64。
    // 这里必须走大整数路径，结果与独立连乘一致。
    {
        expr::FacCollector C(1024U);
        expr::addPrimePower(C, 65535U, 5U);
        BigInt got = C.finish();
        BigInt ref(1ULL);
        for (unsigned k = 0; k < 5U; k++) ref.mulSmallInPlace(65535U);
        check(cmp(got, ref) == 0, "addPrimePower >u64 no truncation");
        // 显式确认结果确实超过 u64（否则本例未真正覆盖截断分支）。
        check(got.d.size() > 1, "addPrimePower >u64 result spans two limbs");
    }

    // 端到端：阶乘与组合数（内部经 swingProdU/combU -> addPrimePower）。
    {
        BigInt ref(1ULL);
        for (u64 i = 2; i <= 100U; i++) ref.mulSmallInPlace(i);
        check(cmp(expr::facU(100U), ref) == 0, "facU(100) matches sequential product");
    }
    {
        BigInt c = expr::combU(60U, 30U);
        BigInt ref = div(mul(expr::facU(60U), BigInt(1ULL)),
                         mul(expr::facU(30U), expr::facU(30U)));
        check(cmp(c, ref) == 0, "combU(60,30) consistent");
    }

    // ---- 3) Isqrt 边界与小值复核 ----
    check(cmp(Isqrt(BigInt(0)), BigInt(0)) == 0, "isqrt(0)=0");
    check(cmp(Isqrt(BigInt(1)), BigInt(1)) == 0, "isqrt(1)=1");
    check(cmp(Isqrt(BigInt(2)), BigInt(1)) == 0, "isqrt(2)=1");
    check(cmp(Isqrt(BigInt(3)), BigInt(1)) == 0, "isqrt(3)=1");
    check(cmp(Isqrt(BigInt(4)), BigInt(2)) == 0, "isqrt(4)=2");
    check(cmp(Isqrt(BigInt(8)), BigInt(2)) == 0, "isqrt(8)=2");
    check(cmp(Isqrt(BigInt(9)), BigInt(3)) == 0, "isqrt(9)=3");
    for (u64 n = 1; n <= 200U; ++n) {
        BigInt N(n);
        BigInt sq = mul(N, N);
        std::string tag = "small square n=" + std::to_string(n);
        check(cmp(Isqrt(sq), N) == 0, tag + " n^2");
        check(cmp(Isqrt(sub(sq, BigInt(1))), sub(N, BigInt(1))) == 0,
              tag + " n^2-1");
        check(cmp(Isqrt(add(sq, BigInt(1))), N) == 0, tag + " n^2+1");
    }

    // 云端 fuzzer 原始用例（完全平方数，根为稀疏大数）。
    for (size_t i = 0; i < sizeof(kSqrtCases) / sizeof(kSqrtCases[0]); ++i) {
        checkIsqrtSparse(kSqrtNames[i], kSqrtCases[i]);
    }

    if (g_failed == 0) {
        std::printf("regression checks passed (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("%d of %d checks failed\n", g_failed, g_checks);
    return 1;
}
