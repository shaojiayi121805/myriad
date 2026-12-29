// ============================================================
// tests/gpu_selector_test.cpp — GPU 后端抽象 / 能力选择器离线测试
//
// 不依赖 CUDA 运行时与任何 GPU：用 mock 设备描述覆盖不同算力、共享内存、
// warp 尺寸、未知厂商、零能力、超大/超小规模等场景，断言 SelectPlan 输出。
// 编译（默认 MYRIAD_ENABLE_CUDA=0，无 CUDA 链接）：
//   g++ -O2 -std=c++11 -I . tests/gpu_selector_test.cpp -o gpu_selector_test
// ============================================================
#include "myriad.h"
#include <cstdio>
#include <cstring>
#include <vector>

using namespace myriad;

static int g_fail = 0;
static int g_checks = 0;

static void expectGpu(const GpuCaps &c, size_t na, size_t nb, const char *tag) {
    GpuPlan p = Gpu::SelectPlan(c, na, nb);
    ++g_checks;
    if (!p.useGpu) {
        ++g_fail;
        std::printf("FAIL|%s|expect=gpu|reason=%s\n", tag, p.reason);
    } else {
        std::printf("PASS|%s|useGpu=1\n", tag);
    }
}

static void expectCpu(const GpuCaps &c, size_t na, size_t nb, const char *tag, const char *why) {
    GpuPlan p = Gpu::SelectPlan(c, na, nb);
    ++g_checks;
    if (p.useGpu) {
        ++g_fail;
        std::printf("FAIL|%s|expect=cpu|but useGpu=1\n", tag);
    } else if (std::strstr(p.reason, why) == nullptr) {
        ++g_fail;
        std::printf("FAIL|%s|reason=%s|expect≈%s\n", tag, p.reason, why);
    } else {
        std::printf("PASS|%s|cpu|reason=%s\n", tag, p.reason);
    }
}

static GpuCaps mockNvidia(int ccMajor, int ccMinor, int fastPathOk,
                          size_t shMem = 48 * 1024, int maxNttLog = 21,
                          int warpSize = 32, int usable = 1) {
    GpuCaps c;
    c.vendor = GpuVendor::VendorNvidiaCuda;
    c.name = "mock-NVIDIA";
    c.ccMajor = ccMajor; c.ccMinor = ccMinor;
    c.smCount = 30; c.warpSize = warpSize; c.integrated = 0;
    c.totalGlobalMemMB = 8123;
    c.sharedMemPerBlock = shMem;
    c.sharedMemPerBlockOptin = shMem;
    c.coopLaunch = fastPathOk; c.maxThreadsPerSM = 1536;
    c.maxNttLog = maxNttLog; c.fastPathOk = fastPathOk; c.usable = usable;
    return c;
}

int main() {
    // 1. 各算力 NVIDIA 中端规模可走 GPU（sm_75 / 80 / 89 / 90 / 120）。
    expectGpu(mockNvidia(7, 5, 1), 20000, 20000, "sm75-mid");
    expectGpu(mockNvidia(8, 0, 1), 20000, 20000, "sm80-mid");
    expectGpu(mockNvidia(8, 9, 1), 20000, 20000, "sm89-mid");
    expectGpu(mockNvidia(9, 0, 1), 20000, 20000, "sm90-mid");
    expectGpu(mockNvidia(12, 0, 1), 20000, 20000, "sm120-mid");

    // 2. 共享内存过小（fastPathOk=0）→ 回退 CPU。
    expectCpu(mockNvidia(12, 0, 0, 8192), 20000, 20000, "small-shmem", "insufficient");

    // 3. warp 尺寸非 32：选择器不按 warp 尺寸判死，仅记录；能力满足仍走 GPU。
    expectGpu(mockNvidia(8, 6, 1, 48 * 1024, 21, 64), 20000, 20000, "warp64-mid");

    // 4. 未知/预留厂商：即使标记可用，也回退 CPU。
    GpuCaps amd;
    amd.vendor = GpuVendor::VendorAmdRocm; amd.usable = 1;
    amd.fastPathOk = 1; amd.maxNttLog = 21;
    expectCpu(amd, 20000, 20000, "unknown-vendor", "not implemented");

    // 5. 零能力 / 不可用后端 → 回退 CPU。
    GpuCaps none;
    expectCpu(none, 20000, 20000, "zero-caps", "unavailable");
    expectCpu(mockNvidia(12, 0, 1, 48 * 1024, 21, 32, 0), 20000, 20000, "unusable", "unavailable");

    // 6. 超小规模 / 零操作数：低于 GPU 最小阈值或零值直接回退 CPU。
    expectCpu(mockNvidia(12, 0, 1), 100, 100, "tiny", "threshold");
    expectCpu(mockNvidia(12, 0, 1), 0, 0, "zero-zero", "zero operand");
    expectCpu(mockNvidia(12, 0, 1), 0, 100, "zero-a", "zero operand");
    expectCpu(mockNvidia(12, 0, 1), 100, 0, "zero-b", "zero operand");

    // 7. 超大规模：n 超出设备 maxNttLog 或 size_t 溢出保护 → 回退 CPU。
    expectCpu(mockNvidia(12, 0, 1, 48 * 1024, 15), 200000, 200000, "oversized", "capacity");
    expectCpu(mockNvidia(12, 0, 1), ((size_t)-1) / 2, 2, "overflow", "capacity");

    // 8. 不等长混合：能力满足时走 GPU。
    expectGpu(mockNvidia(12, 0, 1), 12000, 26000, "unequal-len");

    // 9. 后端枚举：默认（MYRIAD_ENABLE_CUDA=0）无可用后端。
    std::vector<GpuCaps> bs = Gpu::Backends();
    ++g_checks;
    if (bs.empty()) {
        ++g_fail;
        std::printf("FAIL|backends|empty list\n");
    } else if (Gpu::Probe()) {
        ++g_fail;
        std::printf("FAIL|backends|probe=1 but CUDA disabled\n");
    } else {
        std::printf("PASS|backends|count=%zu|probe=0|note=%s\n",
                    bs.size(), bs[0].note.c_str());
    }
    ++g_checks;
    GpuCaps act = Gpu::ActiveCaps();
    if (act.usable) {
        ++g_fail;
        std::printf("FAIL|active-caps|usable=1 without CUDA\n");
    } else {
        std::printf("PASS|active-caps|usable=0\n");
    }

    std::printf("=== SELECTOR_TEST checks=%d fail=%d ===\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
