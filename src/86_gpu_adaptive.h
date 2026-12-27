// ============================================================
// src/86_gpu_adaptive.h — 多后端/多厂商 GPU 抽象与纯函数选择器
// ============================================================
// 设计：
//   - Vendor 枚举：NVIDIA CUDA 是唯一有真实探测实现的后端；AMD/Intel/Apple 为
//     预留占位，一律返回 unavailable，文档明写"未实现/未验证"，不宣称已支持。
//   - SelectPlan 为纯函数：不链接 CUDA、不触碰设备，可在离线/无 GPU 环境单测。
//   - MYRIAD_ENABLE_CUDA=0 时本模块仍可编译；Backends() 仅返回 NONE 占位。
// ============================================================
#if MYRIAD_ENABLE_CUDA
extern "C" int myriad_cuda_caps(int *ccMajor, int *ccMinor, int *smCount, int *warpSize,
    int *integrated, long long *memMB, size_t *shMem, size_t *shMemOptin,
    int *coop, int *thr, int *maxNttLog, int *fastPathOk, int *usable);
#endif

namespace GpuVendor {
enum Id {
    VendorNone = 0,
    VendorNvidiaCuda = 1,
    VendorAmdRocm = 2,   // 预留占位：未实现/未验证
    VendorIntel = 3,     // 预留占位：未实现/未验证
    VendorApple = 4,     // 预留占位：未实现/未验证
    VendorOther = 5
};
}

struct GpuCaps {
    int vendor = GpuVendor::VendorNone;
    std::string name;
    int ccMajor = 0, ccMinor = 0;
    int smCount = 0;
    int warpSize = 0;
    int integrated = 0;
    long long totalGlobalMemMB = 0;
    size_t sharedMemPerBlock = 0;
    size_t sharedMemPerBlockOptin = 0;
    int coopLaunch = 0;
    int maxThreadsPerSM = 0;
    int maxNttLog = 0;
    int fastPathOk = 0;
    int usable = 0;
    std::string note;
};

struct GpuPlan {
    bool useGpu;
    int vendor;
    const char *reason;
};

namespace Gpu {

// 纯函数：按设备能力与任务规模选择路径。na/nb 为两操作数 limb 数。
inline GpuPlan SelectPlan(const GpuCaps &c, size_t na, size_t nb) {
    if (!c.usable) return GpuPlan{false, c.vendor, "后端/设备不可用"};
    if (c.vendor != GpuVendor::VendorNvidiaCuda)
        return GpuPlan{false, c.vendor, "厂商后端未实现/未验证"};
    size_t needw = 2 * (na + nb) - 1;
    int n = 1;
    while ((size_t)n < needw) n <<= 1;
    if (n < (int)tuning::cudaMinLimbs())
        return GpuPlan{false, c.vendor, "规模小于 GPU 最小阈值"};
    int maxN = 1 << (c.maxNttLog > 0 ? c.maxNttLog : 21);
    if (n > maxN) return GpuPlan{false, c.vendor, "超出设备 NTT 容量上限"};
    if (!c.fastPathOk)
        return GpuPlan{false, c.vendor, "设备协作启动/共享内存能力不足，回退 CPU"};
    return GpuPlan{true, c.vendor, "ok"};
}

// 列出已探测到的后端。CUDA 未编译时仅返回 NONE 占位。
inline std::vector<GpuCaps> Backends() {
    std::vector<GpuCaps> out;
#if MYRIAD_ENABLE_CUDA
    int ccM, ccm, sm, warp, intg, coop, thr, maxK, fast, usable;
    long long memMB = 0;
    size_t sh = 0, shOpt = 0;
    if (myriad_cuda_caps(&ccM, &ccm, &sm, &warp, &intg, &memMB, &sh, &shOpt,
                         &coop, &thr, &maxK, &fast, &usable) == 0) {
        GpuCaps c;
        c.vendor = GpuVendor::VendorNvidiaCuda;
        c.ccMajor = ccM; c.ccMinor = ccm;
        c.smCount = sm; c.warpSize = warp; c.integrated = intg;
        c.totalGlobalMemMB = memMB;
        c.sharedMemPerBlock = sh; c.sharedMemPerBlockOptin = shOpt;
        c.coopLaunch = coop; c.maxThreadsPerSM = thr;
        c.maxNttLog = maxK; c.fastPathOk = fast; c.usable = usable;
        c.note = "NVIDIA CUDA（本机实测后端）";
        out.push_back(c);
    } else {
        GpuCaps c; c.usable = 0; c.note = "CUDA 探测失败：无可用 NVIDIA 设备";
        out.push_back(c);
    }
#else
    GpuCaps c;
    c.vendor = GpuVendor::VendorNone;
    c.usable = 0;
    c.note = "CUDA 后端未编译（MYRIAD_ENABLE_CUDA=0）；其它厂商后端未实现";
    out.push_back(c);
#endif
    return out;
}

// 是否存在任一可用后端。
inline bool Probe() {
    std::vector<GpuCaps> bs = Backends();
    for (size_t i = 0; i < bs.size(); ++i) if (bs[i].usable) return true;
    return false;
}

// 首个可用后端的能力；无可用后端时返回 NONE 占位。
inline GpuCaps ActiveCaps() {
    std::vector<GpuCaps> bs = Backends();
    for (size_t i = 0; i < bs.size(); ++i) if (bs[i].usable) return bs[i];
    GpuCaps none;
    none.note = "无可用 GPU 后端";
    return none;
}

} // namespace Gpu
