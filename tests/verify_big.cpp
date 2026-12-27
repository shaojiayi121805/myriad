// BigInt 层正确性回归：native mul/sqr vs GMP mpz，随机 + 边界。
// 编译: g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I. -I $GMP_PREFIX/include verify_big.cpp $GMP_PREFIX/lib/libgmp.a -o verify_big.exe
#include <gmp.h>
#include "myriad.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

static std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    if (n) s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

static bool mpzEqBig(const BigInt &x, mpz_srcptr z) {
    mpz_t t; mpz_init(t);
    if (x.d.empty()) { mpz_set_ui(t, 0); }
    else {
        mpz_import(t, x.d.size(), -1, sizeof(u64), 0, 0, x.d.data());
        if (x.neg) mpz_neg(t, t);
    }
    bool eq = mpz_cmp(t, z) == 0;
    mpz_clear(t);
    return eq;
}

static int fail = 0, total = 0;

static void checkMul(const std::string &tag, const BigInt &A, const BigInt &B) {
    BigInt R = mul(A, B);
    mpz_t ga, gb, gr;
    mpz_init(ga); mpz_init(gb); mpz_init(gr);
    mpz_import(ga, A.d.size(), -1, sizeof(u64), 0, 0, A.d.empty() ? (const void*)0 : A.d.data());
    mpz_import(gb, B.d.size(), -1, sizeof(u64), 0, 0, B.d.empty() ? (const void*)0 : B.d.data());
    if (A.neg) mpz_neg(ga, ga);
    if (B.neg) mpz_neg(gb, gb);
    mpz_mul(gr, ga, gb);
    total++;
    if (!mpzEqBig(R, gr)) { fail++; printf("FAIL|MUL|%s|na=%zu|nb=%zu\n", tag.c_str(), A.d.size(), B.d.size()); }
    mpz_clear(ga); mpz_clear(gb); mpz_clear(gr);
}

static void checkSqr(const std::string &tag, const BigInt &A) {
    BigInt R = mul(A, A); // 同对象平方分支
    BigInt A2 = A;        // 异对象同值
    BigInt R2 = mul(A2, A2);
    mpz_t ga, gr;
    mpz_init(ga); mpz_init(gr);
    mpz_import(ga, A.d.size(), -1, sizeof(u64), 0, 0, A.d.empty() ? (const void*)0 : A.d.data());
    if (A.neg) mpz_neg(ga, ga);
    mpz_mul(gr, ga, ga);
    total++;
    if (!mpzEqBig(R, gr)) { fail++; printf("FAIL|SQR|%s|na=%zu|same-object\n", tag.c_str(), A.d.size()); }
    total++;
    if (!mpzEqBig(R2, gr)) { fail++; printf("FAIL|SQR|%s|na=%zu|diff-object\n", tag.c_str(), A.d.size()); }
    mpz_clear(ga); mpz_clear(gr);
}

int main() {
    // 随机大尺寸
    for (int rep = 0; rep < 3; rep++) {
        BigInt A(rndDigits(20000, 103 + rep)), B(rndDigits(20000, 203 + rep));
        checkMul("mul20k", A, B); checkSqr("sqr20k", A);
    }
    for (int rep = 0; rep < 2; rep++) {
        BigInt A(rndDigits(100000, 303 + rep)), B(rndDigits(100000, 403 + rep));
        checkMul("mul100k", A, B); checkSqr("sqr100k", A);
    }
    // 边界：1/2/小尺寸，全 F，等长/不等长
    std::vector<size_t> small = {1, 2, 3, 8, 16, 47, 48, 55, 56, 100, 256, 512, 1000, 1039, 1280, 1536};
    for (size_t n : small) {
        BigInt A(rndDigits(n, (unsigned)n)), B(rndDigits(n + (n & 1), (unsigned)n + 77));
        checkMul("small", A, B); checkSqr("small", A);
    }
    // 全 F 边界
    {
        BigInt A(rndDigits(1039, 900)), B(rndDigits(1039, 901));
        for (size_t i = 0; i < A.d.size(); i++) A.d[i] = ~0ULL;
        for (size_t i = 0; i < B.d.size(); i++) B.d[i] = ~0ULL;
        checkMul("allF", A, B); checkSqr("allF", A);
    }
    // 一位差 / 不等长
    {
        BigInt A(rndDigits(1039, 910)), B(rndDigits(500, 911));
        checkMul("uneq", A, B); checkMul("uneq", B, A);
    }
    printf("VERIFY_BIG|total=%d|fail=%d\n", total, fail);
    return fail ? 1 : 0;
}
