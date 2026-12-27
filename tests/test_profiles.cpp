// test_profiles.cpp — 分档（profile）选择 / 环境覆盖 / 非法回退冒烟测试
//
// 不依赖 GPU / GMP。验证：
//   1. MYRIAD_PROFILE=legacy|avx512|generic 强制选档，非法值安全回退 auto；
//   2. auto 模式按架构/CPUID 选档：x86 探测到 AVX-512 → avx512，
//      arm/riscv → generic，其余 → legacy；
//   3. 同名环境变量覆盖优先于档位取值。
//
// 编译：g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I. tests/test_profiles.cpp -o test_profiles
#include "myriad.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static std::string envStr(const char *name) {
    const char *e = std::getenv(name);
    return e ? std::string(e) : std::string();
}

static bool isGenericArch(const char *arch) {
    return std::strcmp(arch, "aarch64") == 0 || std::strcmp(arch, "arm32") == 0 ||
           std::strcmp(arch, "riscv") == 0;
}

int main() {
    int fails = 0;
    const char *prof = myriad::tuning::profile();
    const char *arch = myriad::tuning::cpuArch();
    std::printf("profile=%s arch=%s backend=%s avx512=%d\n",
                prof, arch, gjcpu::backendName(), (int)gjcpu::hasAvx512());

    const std::string forced = envStr("MYRIAD_PROFILE");
    if (forced == "legacy" || forced == "avx512" || forced == "generic") {
        if (std::strcmp(prof, forced.c_str()) != 0) {
            std::printf("FAIL forced profile: want=%s got=%s\n", forced.c_str(), prof);
            fails++;
        }
    } else {
        // auto（含空值或非法值）：按探测结果选档。
        const char *expect = gjcpu::hasAvx512() ? "avx512"
                            : (isGenericArch(arch) ? "generic" : "legacy");
        if (std::strcmp(prof, expect) != 0) {
            std::printf("FAIL auto profile: expect=%s got=%s\n", expect, prof);
            fails++;
        }
    }

    // 同名环境变量覆盖优先于档位默认值。
    if (std::getenv("MYRIAD_AVX512_MIN")) {
        size_t wantV = (size_t)std::strtoull(std::getenv("MYRIAD_AVX512_MIN"), nullptr, 10);
        if (myriad::tuning::avx512Min() != wantV) {
            std::printf("FAIL env override AVX512_MIN want=%zu got=%zu\n",
                        wantV, myriad::tuning::avx512Min());
            fails++;
        }
    }

    if (fails == 0) std::printf("profile checks passed (profile=%s)\n", prof);
    else std::printf("profile checks FAILED: %d\n", fails);
    return fails ? 1 : 0;
}
