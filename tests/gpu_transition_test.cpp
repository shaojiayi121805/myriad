// ============================================================
//  gpu_transition_test.cpp — CUDA 后端 NTT 长度切换回归测试
//
//  针对已定位缺陷：legacy 回退路径在 n 变化后重建旋转因子表时，
//  可分页 H2D 拷贝未与计算流同步，随后在非阻塞流上启动的 kernel
//  可能读到尚未写完/旧内容的表，表现为间歇性结果错误（历史上曾以
//  “GPU 结果多 1 个 limb、firstDiff=0”出现）。
//
//  本测试每轮固定做两次长度切换：
//    1) 70000×100000 位乘法（n=32768）；
//    2) 70000 位平方（n=16384）。
//  分别与 CPU mul 和 GMP mpz_mul 对拍。默认走 fast 路径；设置
//  MYRIAD_CUDA_FORCE_MPS=1 可强制走 legacy 回退路径验证修复。
//
//  编译（需 GMP 与 CUDA 后端，仅本机有 GPU 时构建）：
//    nvcc -O3 -arch=sm_120 -shared myriad_cuda.cu -o myriad_cuda.dll
//    g++ -O2 -std=c++11 -DMYRIAD_ENABLE_CUDA=1 -I. -lgmp \
//        tests/gpu_transition_test.cpp myriad_cuda.dll -o gpu_transition_test
//  用法：gpu_transition_test [iters]（默认 500）
//  退出码：0 = 全部一致；1 = 存在 fail/err；2 = 无可用 GPU。
// ============================================================
#include "myriad.h"

#include <gmp.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace myriad;

namespace {

std::string rndDigits(size_t n, unsigned long long seed) {
    std::mt19937_64 g(seed);
    std::string s(n, '0');
    if (n) s[0] = (char)('1' + (int)(g() % 9));
    for (size_t i = 1; i < n; i++) s[i] = (char)('0' + (int)(g() % 10));
    return s;
}

void mpzFromBig(mpz_t z, const BigInt &x) {
    if (x.d.empty()) { mpz_set_ui(z, 0); return; }
    mpz_import(z, x.d.size(), -1, sizeof(u64), 0, 0, x.d.data());
    if (x.neg) mpz_neg(z, z);
}

bool mpzEqOut(const std::vector<u64> &o, int n, mpz_srcptr z) {
    mpz_t t;
    mpz_init(t);
    if (n > 0) mpz_import(t, (size_t)n, -1, sizeof(u64), 0, 0, o.data());
    else mpz_set_ui(t, 0);
    bool ok = (mpz_cmp(t, z) == 0);
    mpz_clear(t);
    return ok;
}

bool sameAsCpu(const std::vector<u64> &o, int n, const BigInt &c, size_t &firstDiff) {
    firstDiff = (size_t)n < c.d.size() ? (size_t)n : c.d.size();
    size_t mm = firstDiff;
    for (size_t i = 0; i < mm; i++) {
        if (o[i] != c.d[i]) { firstDiff = i; break; }
    }
    if (n != (int)c.d.size()) return false;
    return firstDiff == mm;
}

}  // namespace

int main(int argc, char **argv) {
    int iters = argc > 1 ? std::atoi(argv[1]) : 500;
    if (iters < 1) iters = 1;
    if (!Gpu::Available()) { std::printf("GPU unavailable\n"); return 2; }

    int mig = 0, mps = 0, poolMax = 0, coop = 0;
    myriad_cuda_env_info(&mig, &mps, &poolMax, &coop);
    std::printf("Info=%s\nenv: mps=%d poolMax=%d coop=%d\n",
                Gpu::Info().c_str(), mps, poolMax, coop);

    BigInt A(rndDigits(70000, 777001));
    BigInt B(rndDigits(100000, 777002));
    BigInt CA = mul(A, B);
    BigInt CS = mul(A, A);
    mpz_t GA, GS;
    mpz_init(GA);
    mpz_init(GS);
    mpzFromBig(GA, CA);
    mpzFromBig(GS, CS);

    const int la = (int)A.d.size();
    const int lb = (int)B.d.size();
    long long total = 0, fail = 0, err = 0;
    auto t0 = std::chrono::steady_clock::now();

    for (int it = 0; it < iters; it++) {
        {
            std::vector<u64> o((size_t)la + lb + 8, 0);
            int ol = -1;
            int rc = myriad_cuda_mul_direct(A.d.data(), la, B.d.data(), lb,
                                            o.data(), &ol, 0);
            total++;
            if (rc != 0) {
                err++;
                std::printf("ERR|it=%d|op=mul|rc=%d|lastErr=%d\n", it, rc,
                            myriad_cuda_last_error());
            } else {
                size_t fd = 0;
                bool cok = sameAsCpu(o, ol, CA, fd);
                bool gok = (ol >= 0 && ol <= la + lb + 8) && mpzEqOut(o, ol, GA);
                if (!cok || !gok) {
                    fail++;
                    std::printf("FAIL|it=%d|op=mul|da=%d|db=%d|ngpu=%d|ncpu=%zu|firstDiff=%zu|cpuOk=%d|gmpOk=%d\n",
                                it, la, lb, ol, CA.d.size(), fd, cok ? 1 : 0, gok ? 1 : 0);
                }
            }
        }
        {
            std::vector<u64> o((size_t)2 * la + 8, 0);
            int ol = -1;
            int rc = myriad_cuda_mul_direct(A.d.data(), la, A.d.data(), la,
                                            o.data(), &ol, 1);
            total++;
            if (rc != 0) {
                err++;
                std::printf("ERR|it=%d|op=sqr|rc=%d|lastErr=%d\n", it, rc,
                            myriad_cuda_last_error());
            } else {
                size_t fd = 0;
                bool cok = sameAsCpu(o, ol, CS, fd);
                bool gok = (ol >= 0 && ol <= 2 * la + 8) && mpzEqOut(o, ol, GS);
                if (!cok || !gok) {
                    fail++;
                    std::printf("FAIL|it=%d|op=sqr|da=%d|db=%d|ngpu=%d|ncpu=%zu|firstDiff=%zu|cpuOk=%d|gmpOk=%d\n",
                                it, la, la, ol, CS.d.size(), fd, cok ? 1 : 0, gok ? 1 : 0);
                }
            }
        }
        if (fail >= 5 || err >= 5) break;
    }
    mpz_clear(GA);
    mpz_clear(GS);
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("TRANSITION iters=%d total=%lld fail=%lld err=%lld sec=%.1f\n",
                iters, total, fail, err, sec);
    return (fail || err) ? 1 : 0;
}