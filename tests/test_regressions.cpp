// 回归测试（不依赖 GMP / CUDA）：
//  1) powMod 栈上窗口表（n <= 32 热路径）正确性复核；
//  2) addPrimePower 在 u128 超出 u64 时不得截断到 u64。
// 覆盖 src/62_montgomery_powmod.h 的 powModWithCtxTo 栈表，
// 以及 src/80_expr.h 的 addPrimePower 大整数回退路径。

#include <cstdio>
#include <string>
#include "myriad.h"

using namespace myriad;

static int g_checks = 0;
static int g_failed = 0;

static void check(bool ok, const char *name) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL: %s\n", name);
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

    if (g_failed == 0) {
        std::printf("regression checks passed (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("%d of %d checks failed\n", g_failed, g_checks);
    return 1;
}
