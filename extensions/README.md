# extensions/ — opt-in 扩展后端（Myriad）

本目录收录全部 **opt-in 扩展后端**：默认构建不编译、不链接、不分派；未在真机验证的后端 `verified=0`，选择器默认回退 CPU，仅当显式设置 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 时才可能被选中。

> 基线：`main` `3123d2c`；本目录内容在分支 `agent/ext-backends` 上。所有后端只做**乘法/平方**（BigInt），不覆盖除法/GCD/进制转换。
> 除 `isa_jit`（CPU 参考/校验后端）外，GPU 扩展统一实现 `common/myriad_gpu_backend.h` 定义的 C ABI。

## 1. 一览

| 后端 | 目录 | 状态（真机） | 编译宏（默认 0） | `verified` | 接入生产 `myriad.h` 分派 | 结论 |
|---|---|---|---|---|---|---|
| GJ-ISA 解释器 | `isa_jit/isa/gj_isa.h` | 本机 CPU 验证 | `MYRIAD_24H_ENABLE_ISA_JIT`（仅 24H 测试） | — | 否（opt-in 参考/校验） | 保留为 opt-in 参考/校验后端 |
| GJ-JIT 引擎 / JIT-VM | `isa_jit/jit/gj_jit.h` | 本机 CPU 验证（功能），性能慢 | 仅 `extensions/isa_jit/tests/` opt-in | — | **否（回退）** | 慢/不划算，不接入生产分派，默认不编译不启用 |
| GJ-IR | `isa_jit/ir/gj_ir.h` | 本机 CPU 验证（前端） | 仅 `extensions/isa_jit/tests/` opt-in | — | **否（回退）** | opt-in 前端原型，不进生产 codegen |
| OpenCL（通用） | `opencl/myriad_opencl.cpp` | **PoCL CPU 逻辑验证通过；真实 GPU 未实跑** | `MYRIAD_ENABLE_OPENCL` | 0 | 仅 C ABI opt-in | 未真机验证，默认回退 CPU |
| HIP / ROCm | `hip/myriad_hip.hip` | **仅静态检查 + 主机桩语法检查；无 hipcc/AMD GPU** | `MYRIAD_ENABLE_HIP` | 0（`usable=0`） | 仅 C ABI opt-in | 未编译/未真机验证，默认回退 CPU |
| SYCL / oneAPI | `sycl/myriad_sycl.cpp` | **仅静态检查；无 icpx/dpcpp/Intel GPU** | `MYRIAD_ENABLE_SYCL` | 0 | 仅 C ABI opt-in | 未编译/未真机验证，默认回退 CPU |
| Metal | `metal/myriad_metal.mm` + `myriad_metal_kernel.metal` | **仅静态检查；无 Xcode/Metal/Apple GPU** | `MYRIAD_ENABLE_METAL` | 0 | 仅 C ABI opt-in | 未编译/未真机验证，默认回退 CPU |
| CUDA（既有） | 仓库根 `myriad_cuda.cu` | 本机 RTX 5060 实测 | `MYRIAD_ENABLE_CUDA` | 1 | 是（唯一现有生产 GPU 后端） | 保持原样，未改动 |

## 2. 统一 C ABI 与选择器

- `common/myriad_gpu_backend.h`：`MYRIAD_GPU_ABI_VERSION=1`；`MyriadGpuVendorId`（NONE=0, NVIDIA_CUDA=1, AMD_ROCM=2, INTEL=3, APPLE=4, OTHER=5, AMD_OPENCL=6, INTEL_SYCL=7）；`MyriadGpuApiId`（NONE=0, CUDA=1, OPENCL=2, HIP=3, SYCL=4, METAL=5）；`MyriadGpuCapsC`（`abiVersion, api, vendor, ccMajor, ccMinor, computeUnits, smCount, warpSize, integrated, totalGlobalMemMB, maxThreadsPerSM, maxWorkgroupSize, maxNttLog, coopLaunch, fastPathOk, usable, verified, name[128], note[192]`）。
- 每后端导出 6 个 `extern "C"` 符号：`myriad_<be>_caps`（0 表示 usable，负值不可用）、`set_enabled(int)`、`enabled(void)`、`mul(a,la,b,lb,out,&outLen,square)`（调用方提供 `la+lb+4` limbs）、`batch_mul(...)`、`release(void)`。**任何负返回 = 回退 CPU / 下一后端。**
- `src/87_gpu_multivendor.h`（已并入单头 `myriad.h`）：按 `MYRIAD_ENABLE_OPENCL/HIP/SYCL/METAL` 条件编译，`Gpu::Backends()`/`Probe()`/`ActiveCaps()` 依次追加 CUDA → OpenCL → HIP → SYCL → Metal。
- `src/86_gpu_adaptive.h`：`GpuApi::{ApiNone,Cuda,Opencl,Hip,Sycl,Metal}`；`GpuCaps` 追加 `backendApi/verified/backendImplemented/maxWorkgroupSize/computeUnits`；`GpuVendor` 新增 `VendorAmdOpencl=6`、`VendorIntelSycl=7`。选择器 `SelectPlan(c,na,nb,allowUnverified)` 对非 CUDA 后端要求 `backendImplemented && backendApi!=none && verified`，否则返回 `reason="backend not hardware-verified (set MYRIAD_GPU_ALLOW_UNVERIFIED=1 to opt in)"`；`gpuAllowUnverified()` 读取 `MYRIAD_GPU_ALLOW_UNVERIFIED`（只读一次）。**仅 CUDA 分支置 `verified=1`。**
- `src/85_gpu_runtime.h`：任一扩展宏为 1 时启用扩展运行时路径；CUDA 批处理路径原样保留；扩展后端失败回退 CPU。

## 3. 各后端验证证据（如实）

### 3.1 GJ-ISA / JIT / IR（`isa_jit/`）
- 原型测试 9 套全部退出码 0：`GJ-ISA ALL OK fails=0`、`GJ_ISA_V02 OK failures=0 cases=160`、`GJ_ISA_V02_PERF OK cases=678`、`_jit_smoke calls=3 fb=0`、`GJ_JIT_V02 OK fails=0 cases=330`、`gj_jit_bench`（GMP 行 SKIP，本机无 libgmp）、`GJ_IR_V03 OK checks=160`、`IR_EXT_TEST checks=84 fails=0`、`GJ_IR_V03_MACRO OK schoolMaxBits=64`。
- 新增对拍 `tests/test_ext_isa_jit.cpp`：g++ 16.2.0 与 Zig 0.17.1 均 `EXT_ISA_JIT_OK checks=952 fail=0`。
- 新增基准 `benchmarks/bench_ext_isa_jit.cpp`（约 4.5 s，3 轮中位，g++）：宿主原始原语最快；`isa_interp` mul/sqr 同量级（约 1.1–1.5×），add/sub/NTT 受 VM 分发拖累明显更慢；`jit_vm` 全部最慢（mul/sqr 约 7–19 µs，add/sub 约 6.7–7.3 µs，ntt 约 5.8–6.4 µs）；`jit_engine` 小尺寸接近宿主，n≥32 时 mul/sqr 与 sub 落后宿主 basecase。Zig 趋势一致。
- 结论：ISA 解释器保留为 opt-in 参考/校验后端；JIT 引擎直调/VM 包装/NTT 蝶形 **回退**（不接入生产 `myriad.h` 分派、默认不编译不启用）；GJ-IR 保留 opt-in 前端原型，不进生产 codegen（多块 lowering 边界未验证）。
- 未验证：GMP 对比、跨架构 JIT、长稳/多线程基准、IR 多块 lowering。

### 3.2 OpenCL（`opencl/myriad_opencl.cpp`）
- 运行时动态加载 ICD（Windows `OpenCL.dll` / Linux `libOpenCL.so.1`），不依赖 OpenCL 头；内嵌 4 个 OpenCL C 内核 `k_bitrev/k_stage/k_point/k_scale`；3 素数 NTT（P1=998244353, P2=1004535809, P3=469762049，原根 3，maxNttLog=21）+ 主机 Garner CRT；小尺寸（<16 limb）返回 `-10` 回退 CPU；`verified` 恒 0。
- Windows 本机（g++ 16.2.0）：仅编译通过（**未在 RTX 5060 上执行任何 kernel**）；探测程序只调 `caps`/`SelectPlan`，输出含 `backend 1: api=2 vendor=1 usable=1 verified=0 name="NVIDIA GeForce RTX 5060"`，`plan: useGpu=0 reason="backend not hardware-verified (set MYRIAD_GPU_ALLOW_UNVERIFIED=1 to opt in)"`。
- 云主机 PoCL CPU OpenCL（Ubuntu 22.04.5 / g++ 11.4.0 / pocl 1.8-3，CPU 模拟设备）：`OPENCL_BACKEND_OK checks=20 fail=0 fallback=7`。20 项对拍（16…512 等长、32×48/64×17/100×100、2048×2048/2048×1999、平方 32/128/2048、批量 4 项不等长）与 `BigInt` 逐 limb 一致；7 项小尺寸按预期回退 CPU。
- **未验证**：真实 AMD/Intel/NVIDIA/其它 GPU 内核从未实跑，正确性仅经 PoCL CPU JIT 验证；真实设备信息/显存/工作组/性能未测，**不提供也不外推任何 GPU 性能数字**（PoCL 是 CPU 模拟，不计 GPU 性能）；未实现融合快路径；并发多流未测；>2^21 不支持（设计如此）。
- 开发期修复留痕：`k_stage` 线程映射越界写（堆损坏）、逆 NTT 缺位逆序。

### 3.3 HIP / ROCm（`hip/myriad_hip.hip`）
- 69,287 B / 1770 行纯 ASCII；完整移植 3 素数 NTT、radix-8/4 融合、warp shuffle、Garner CRT、持久 grid 自旋屏障、批量与轮转因子表；6 个 ABI 函数签名与 `87_gpu_multivendor.h` 逐字一致；`hip_to_cuda_shim.h` 只是编译检查用垫片（非真实 ROCm）。
- caps 保守填值：`abiVersion=1, api=3(HIP), vendor=2(AMD_ROCM), verified=0, usable=0, fastPathOk=0, coopLaunch=0`。
- 检查：nvcc 13.4 两次失败（`Unknown option '-fsyntax-only'`；`Cannot find compiler 'cl.exe' in PATH`，本机无 MSVC host 编译器）；g++ 16.2.0 主机桩副本 `-fsyntax-only` exit 0 / 0 error（**仅主机语法/符号/桩类型，不是 HIP 编译**）；Python 静态检查 26 项 ALL PASS。
- 无 hipcc、无 AMD GPU：未编译设备代码、未跑设备代码、未测性能。
- 未验证风险：CDNA waveSize=64 下 32-lane shuffle 蝶形/因子表可能错位；coop launch 与自旋屏障语义；共享内存上限；`__umulhi/__umul64hi/__shfl_xor_sync/__nanosleep` lowering；内部 `prop.major>=6` 为 NVIDIA 语义。
- 真机复现命令（供有 ROCm 环境）：`hipcc -O3 -std=c++17 --offload-arch=gfx90a -fPIC -shared extensions/hip/myriad_hip.hip -o libmyriad_hip.so`。

### 3.4 SYCL / oneAPI（`sycl/myriad_sycl.cpp`）
- 17,769 B，C++17 单源 queue/buffer/accessor，3 素数 NTT + 主机 Garner CRT + 32 位进位链，6 个 ABI 符号；caps `api=4, vendor=Intel→7 否则 OTHER=5, verified=0, maxNttLog=21`。
- **未编译、未真机验证**（无 icpx/dpcpp、无 Intel GPU）。静态自检脚本 exit 0 ALL CHECKS PASSED（ABI 符号参数个数、kernel 名、括号引号配对、纯 ASCII、无 CUDA/HIP 残留、`verified=0`）。
- 风险：oneAPI API 漂移未验证。

### 3.5 Metal（`metal/myriad_metal.mm` + `myriad_metal_kernel.metal`）
- 22,775 B Objective-C++（`MTLCreateSystemDefaultDevice` / `newLibraryWithSource` / `MTLBuffer` / compute pipeline / `dispatchThreadgroups` / `waitUntilCompleted`）+ 4,606 B MSL（4 个 kernel load/stage/point/scale）；caps `api=5, vendor=4(APPLE), verified=0`。
- **未编译、未真机验证**（无 Xcode/Metal、无 Apple GPU）。静态自检同过；`.metal` 与 `.mm` 内嵌 MSL 需人工保持同步（静态检查仅核 kernel 名）。
- 真机复现：需 macOS + Xcode，用 clang++ 以 `-framework Metal -framework Foundation` 编译 `myriad_metal.mm` 与 `myriad_metal_kernel.metal`。

## 4. 24H 测试的严格 opt-in 扩展调度（`tests/test_24h.cpp`）

- 新增 `--ext-backends LIST`（或 `MYRIAD_24H_EXT_BACKENDS=...`），名字：`opencl,hip,sycl,metal,isa,jit`。默认输出 `EXT_BACKENDS_SKIP=not_requested (use --ext-backends opencl,hip,sycl,metal,isa,jit)`，**不初始化任何扩展后端**。
- 任一请求项**未编译、不可用、或 ops==0** 均判 FAIL（不静默跳过）。汇总新增 `ext_backend_checks/ext_backend_fail/ext_backend_ops`。
- GPU 扩展在迭代 `iter%8==0` 对 128..256 limb 随机乘做逐 limb 对拍；ISA/JIT 在 `iter%8==4`（需 `-DMYRIAD_24H_ENABLE_ISA_JIT=1`，默认 0，此时 include `extensions/isa_jit/isa/gj_isa.h`）。
- 既有 24H 测试行为未被覆盖：不加 `--ext-backends` 时与之前完全一致（`RESULT=PASS`、`ext_backend_checks=0`）。

已实跑的 24H 联动验证（Windows，单进程短 smoke）：

| 构建 | 命令 | 结果 |
|---|---|---|
| 默认（无扩展宏） | `test_24h.exe --seconds 1 --no-strict-ratios --seed 0x1234` | `RESULT=PASS`、`ext_backend_checks=0`、`EXT_BACKENDS_SKIP=not_requested (...)` |
| 默认构建 + 请求 opencl | `--ext-backends opencl` | FAIL：`ext_backend.opencl.available` not compiled（严格性） |
| `-DMYRIAD_ENABLE_OPENCL=1` + `tests/stub_gpu_backends.cpp` | `--seconds 5 --max-iters 16 --ext-backends opencl` | 在 iter=8 FAIL（stub 返回 `-3`），符合预期 |
| `-DMYRIAD_ENABLE_OPENCL=1` + 真实 `extensions/opencl/myriad_opencl.cpp` | 仅编译 `test_24h.cpp + myriad_opencl.cpp` | 编译 exit 0；**未运行 `--ext-backends opencl`**（不在本机 RTX 5060 上执行 kernel） |
| `-DMYRIAD_24H_ENABLE_ISA_JIT=1` | `--seconds 10 --max-iters 24 --ext-backends isa,jit` | `RESULT=PASS`、`ext_backend_checks=6`、`ext_backend_ops=3` |
| 默认构建 + 请求 isa | `--ext-backends isa` | FAIL（未编译，严格性） |

## 5. 构建与测试命令

```powershell
# 多厂商选择器 / 注册表离线测试（默认构建；加 stub 全开）
g++ -O2 -std=c++11 -I . tests/test_gpu_multivendor.cpp -o test_gpu_multivendor
g++ -O2 -std=c++11 -DMYRIAD_ENABLE_OPENCL=1 -DMYRIAD_ENABLE_HIP=1 -DMYRIAD_ENABLE_SYCL=1 -DMYRIAD_ENABLE_METAL=1 `
    -I . tests/test_gpu_multivendor.cpp tests/stub_gpu_backends.cpp -o test_gpu_multivendor_all

# ISA/JIT/IR 扩展对拍 + 基准
g++ -O2 -std=c++11 -I . tests/test_ext_isa_jit.cpp -o test_ext_isa_jit
g++ -O2 -std=c++11 -I . benchmarks/bench_ext_isa_jit.cpp -o bench_ext_isa_jit

# OpenCL 后端对拍（PoCL / 真机 OpenCL 环境；本机仅编译）
g++ -O2 -std=c++11 -I . tests/test_opencl_backend.cpp extensions/opencl/myriad_opencl.cpp -o test_opencl_backend

# 24H opt-in 扩展（示例：ISA/JIT）
g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -DMYRIAD_24H_ENABLE_ISA_JIT=1 -I . tests/test_24h.cpp -o test_24h_isajit
./test_24h_isajit --seconds 10 --ext-backends isa,jit

# 24H opt-in 扩展（示例：GPU 扩展，需真机/对应工具链；未验证后端还须显式放开）
g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -DMYRIAD_ENABLE_OPENCL=1 -I . tests/test_24h.cpp extensions/opencl/myriad_opencl.cpp -o test_24h_ocl
# 仅在确有 OpenCL GPU 且用户明确允许时：
# MYRIAD_GPU_ALLOW_UNVERIFIED=1 ./test_24h_ocl --seconds 30 --ext-backends opencl
```

## 6. 回退与默认态总则

1. 所有扩展宏（`MYRIAD_ENABLE_OPENCL/HIP/SYCL/METAL`）默认 **0**：不定义即不进入二进制、不链接对应源文件。
2. 所有扩展后端 `verified=0`（HIP 另有 `usable=0/fastPathOk=0/coopLaunch=0`）；`Gpu::SelectPlan` 默认拒绝未验证后端并回退 CPU，仅 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 可放开。
3. 任何 `mul`/`batch_mul` 负返回、探测失败、尺寸过小、超限均回退 CPU；批量路径按 `outLens[i] == -1` 上报单项失败。
4. ISA 解释器与 GJ-IR 仅作为 opt-in 参考/校验与前端原型；JIT 引擎与 JIT-VM 包装路径**回退**，不接入生产分派。
5. 未真机验证的后端在验证通过前不得把 `verified` 置 1；性能数字只引用实测（ISA/JIT 有基准实数；OpenCL/HIP/SYCL/Metal 无 GPU 性能数据）。
6. 本目录所有源文件为纯 ASCII；`myriad.h` 由 `py -3 scripts/build_single_header.py` 重建并通过 `--check`（1,092,957 bytes，纯 ASCII，无 BOM）。