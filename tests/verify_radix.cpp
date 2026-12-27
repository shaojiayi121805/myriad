// 对拍 gjradix ToBase/FromBase vs GMP mpz, 覆盖 2..36 各基数与多种尺寸/边界。
#include <gmp.h>
#include "myriad.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>
using namespace myriad;

static int fail = 0, total = 0;

static std::string rndDec(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    if (n) s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

static void checkOne(const BigInt &x, int base) {
    mpz_t z; mpz_init(z);
    mpz_import(z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.empty() ? (const void*)0 : (const void*)x.d.data());
    if (x.neg) mpz_neg(z, z);

    char *gs = mpz_get_str(nullptr, base, z);
    std::string gmpStr(gs ? gs : "");
    std::free(gs);

    std::string nat = ToBase(x, base);
    total++;
    if (nat != gmpStr) {
        fail++;
        if (fail <= 10) printf("FAIL|ToBase|base=%d|limbs=%zu|nat=%s|gmp=%s\n", base, x.d.size(), nat.c_str(), gmpStr.c_str());
    }

    // parse back: native FromBase vs GMP set_str, compare BigInt
    BigInt back = FromBase(gmpStr, base);
    total++;
    mpz_t zb; mpz_init(zb);
    mpz_set_str(zb, gmpStr.c_str(), base);
    bool eq = (back.d.size() == (size_t)mpz_size(zb));
    if (eq && back.d.size()) eq = std::memcmp(back.d.data(), mpz_limbs_read(zb), back.d.size() * sizeof(u64)) == 0;
    if (eq && back.neg != (mpz_sgn(zb) < 0)) eq = false;
    if (!eq) {
        fail++;
        if (fail <= 10) printf("FAIL|FromBase|base=%d|gmp=%s\n", base, gmpStr.c_str());
    }
    mpz_clear(z); mpz_clear(zb);
}

int main() {
    std::mt19937_64 g(424242);
    // 各基数：随机十进制数转成 BigInt 后对该基数格式化
    for (int base = 2; base <= 36; base++) {
        for (int rep = 0; rep < 6; rep++) {
            size_t nDig = 1 + (g() % (rep < 2 ? 60 : 400));
            BigInt x(rndDec(nDig, 1000 + base * 100 + rep));
            checkOne(x, base);
        }
    }
    // 边界：1、全 F、2 的幂、极小值、负数
    for (int base = 2; base <= 36; base++) {
        { BigInt x((u64)1); checkOne(x, base); }
        { BigInt x; x.neg = false; for (size_t i = 0; i < 8; i++) x.d.push_back(~0ULL); checkOne(x, base); }
        { BigInt x(rndDec(1, 9)); checkOne(x, base); }
        { BigInt x(rndDec(120, 5)); x.neg = true; checkOne(x, base); }
        // 零
        { BigInt x; checkOne(x, base); }
        // 含中间零块的稀疏数
        { BigInt x; x.neg = false; x.d.push_back(~0ULL); x.d.push_back(0); x.d.push_back(~0ULL); x.d.push_back(0); x.d.push_back(~0ULL); checkOne(x, base); }
    }
    printf("VERIFY_RADIX|total=%d|fail=%d\n", total, fail);
    return fail ? 1 : 0;
}
