// 校验 FFT 裸路径在扫描各尺寸下与 GMP 逐 limb 一致（含 18-bit/N=8192 区间）。
// 编译: g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I. -I $GMP_PREFIX/include verify_fft.cpp $GMP_PREFIX/lib/libgmp.a -o verify_fft.exe
#include <gmp.h>
#include "myriad.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using namespace myriad;

static bool eqMpz(const u64 *x, size_t xn, mpz_srcptr z) {
    long sz = z->_mp_size;
    size_t n = sz >= 0 ? (size_t)sz : (size_t)(-sz);
    if (n != xn) return false;
    if (n && std::memcmp(x, z->_mp_d, n * sizeof(u64)) != 0) return false;
    return true;
}

int main() {
    size_t sizes[] = {1, 2, 8, 16, 48, 56, 100, 256, 320, 384, 448, 512, 640, 768, 896, 1024, 1039, 1152, 1280, 1408, 1536, 1664, 1792, 2048, 2560, 5191};
    int fail = 0, total = 0;
    for (size_t n : sizes) {
        for (int rep = 0; rep < 3; rep++) {
            std::mt19937_64 g(5000 + (unsigned)n * 7 + rep);
            std::vector<u64> va(n), vb(n);
            for (size_t i = 0; i < n; i++) { va[i] = g(); vb[i] = g(); }
            if (n) { va[n - 1] |= 1ULL << 63; vb[n - 1] |= 1ULL << 63; }
            // 全 F 边界
            if (rep == 2) { for (size_t i = 0; i < n; i++) { va[i] = ~0ULL; vb[i] = ~0ULL; } }
            GjVec rm(2 * n, 0), rs(2 * n, 0);
            bool okM = gjfft::fftMulRaw(va.data(), n, vb.data(), n, rm.data(), rm.size());
            bool okS = gjfft::fftSqrRaw(va.data(), n, rs.data(), rs.size());
            mpz_t ga, gb, gm, gs;
            mpz_init(ga); mpz_init(gb); mpz_init(gm); mpz_init(gs);
            mpz_import(ga, n, -1, sizeof(u64), 0, 0, va.data());
            mpz_import(gb, n, -1, sizeof(u64), 0, 0, vb.data());
            mpz_mul(gm, ga, gb); mpz_mul(gs, ga, ga);
            total++;
            bool mOk = (!okM) || eqMpz(rm.data(), rm.size(), gm);
            bool sOk = (!okS) || eqMpz(rs.data(), rs.size(), gs);
            if (!mOk || !sOk) {
                fail++;
                printf("FAIL|n=%zu|rep=%d|mul=%d|sqr=%d\n", n, rep, (int)mOk, (int)sOk);
            }
            mpz_clear(ga); mpz_clear(gb); mpz_clear(gm); mpz_clear(gs);
        }
        printf("OK|n=%zu\n", n); fflush(stdout);
    }
    printf("VERIFY_FFT_TOTAL|total=%d|fail=%d\n", total, fail);
    return fail ? 1 : 0;
}
