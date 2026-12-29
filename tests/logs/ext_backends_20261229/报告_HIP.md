# HIP/ROCm 后端移植报告（myriad_hip）

日期：2026-12-29
工作树：`D:\dsh-data\项目\大数库内核与通用化\回复\GitHub发布_20261227\worktrees\ext-backends`（分支 agent/ext-backends，基于 main 3123d2c）
**结论先行：本次仅完成源码级移植与静态/主机桩语法检查；未在 ROCm/AMD 真机编译或运行，`verified=0`，默认不会被选择器启用。**

---

## 1. 文件清单

交付（仅允许写入的 `extensions/hip/` 内）：

| 文件 | 大小 | 说明 |
|---|---:|---|
| `extensions/hip/myriad_hip.hip` | 69 287 B，1770 行 | 完整 HIP/ROCm 后端源码：3 素数 NTT + radix-8/4 融合 + warp shuffle + Garner CRT + 持久 grid 自旋屏障 + 批量 + 轮转因子表缓存；实现共享扩展 C ABI 六个函数。纯 ASCII。 |
| `extensions/hip/hip_to_cuda_shim.h` | 3 684 B | 仅编译检查用垫片：把 hip* 类型/枚举/入口宏映射到 cuda*。**不是真实 ROCm 层**，仅供本机 nvcc/其它检查复用。 |

临时文件（`C:\dsh-work\ext-hip\`，非交付物，可随时清理）：

| 文件 | 用途 |
|---|---|
| `gen_hip.py` | 机械移植生成脚本（CUDA→HIP token 替换 + 手写 ABI 段） |
| `prep_check.py` / `prep_gxx.py` | 生成 nvcc / g++ 检查用临时副本（不改交付源码） |
| `stub_host.h` | g++ 主机桩：HIP 类型/函数/内置函数的最小宿主替身 |
| `hostcheck.cpp`、`hip/wrapper.cu`、`hip/myriad_hip.cu`、`common/myriad_gpu_backend.h` | 检查用预处理副本 |
| `run_checks.py`、`static_check.py` | 检查编排与 Python 静态检查脚本 |

日志（`回复\扩展后端补齐_20261229\logs\hip\`）：

| 文件 | 内容 |
|---|---|
| `nvcc_check.log` | 两次 nvcc 尝试及真实报错（见第 4 节） |
| `gxx_check.log` | g++ 主机桩 `-fsyntax-only` 结果（exit 0，0 error） |
| `static_check.log` | Python 静态检查 26 项全部 PASS |
| `toolchain.txt` | 本机工具链版本记录 |

未改动：`src/`、`myriad.h`、`scripts/`、`docs/`、`README.md`、`tests/`及其它既有文件；未执行 git commit/push；未触碰其它 worktree。

---

## 2. 与 `myriad_cuda.cu` 逐项对照

### 2.1 结构与算法（保留，未改算法）

| 项 | myriad_cuda.cu | myriad_hip.hip | 备注 |
|---|---|---|---|
| 素数 | P1=998244353, P2=1004535809, P3=469762049，原根 3 | 同 | 常量未变 |
| 最大 NTT | 2^21（MAX_NTT_LOG=21） | 同 | 未变 |
| Garner CRT 常量 | BC_INV12 / BC_INV123 / BC_P12 | 同 | 未变 |
| Kernel 数 | 12 个 `__global__` | 12 个，同名 | 见下表 |
| 快速路径 | 持久 grid + Montgomery 域 + 32-lane shuffle + 共享内存局部蝶形 | 源码保留 | **warpSize 假设在 AMD 上未验证**（见第 5 节 A） |
| 回退路径 | 逐 stage `ntt3`（k_bitrev/k_stage/k_point/k_scale） | 保留 | 源码保留 |
| CRT 进位链 | k_fast_crt + 块前缀扫描三段 kernel + 主机端 Garner | 保留 | 未变 |
| 上下文池 | 有界对象池、每槽位独立非阻塞流、租约代次 | 保留 | 环境变量改名 `MYRIAD_HIP_CTX_POOL` |
| 批量 | 多宿主线程按池槽位并发，失败回退串行 | 保留 | 签名对齐新 ABI |

Kernel 对照（定义名一致）：

`k_bitrev`、`k_load`、`k_stage`、`k_point`、`k_scale`、`k_fast_fwd`、`k_fast_point_inv`、`k_fast_crt`、`k_crt_block_summary`、`k_crt_block_prefix`、`k_crt_finalize`、`k_fast_fused`。

> 注：`k_fast_fwd`、`k_fast_point_inv` 在 CUDA 原版中即为未被启动的遗留 kernel，HIP 版原样保留。

### 2.2 API 表面移植（CUDA → HIP）

| CUDA | HIP | 状态 |
|---|---|---|
| `#include <cuda_runtime.h>` | `#include <hip/hip_runtime.h>` | 源码已换 |
| `cudaMalloc/cudaFree` | `hipMalloc/hipFree` | 已替换 |
| `cudaMemcpy/cudaMemcpyAsync` | `hipMemcpy/hipMemcpyAsync` | 已替换 |
| `cudaMemsetAsync` | `hipMemsetAsync` | 已替换 |
| `cudaStreamCreateWithFlags` | `hipStreamCreateWithFlags` | 已替换 |
| `cudaStreamSynchronize/cudaStreamDestroy` | `hipStreamSynchronize/hipStreamDestroy` | 已替换 |
| `cudaGetDeviceCount/cudaGetDeviceProperties/cudaGetDevice` | `hipGetDeviceCount/hipGetDeviceProperties/hipGetDevice` | 已替换 |
| `cudaGetLastError` | `hipGetLastError` | 已替换 |
| `cudaDeviceGetAttribute` + `cudaDevAttrCooperativeLaunch/MultiProcessorCount` | `hipDeviceGetAttribute` + `hipDeviceAttributeCooperativeLaunch/MultiprocessorCount` | 已替换 |
| `cudaOccupancyMaxActiveBlocksPerMultiprocessor` | `hipOccupancyMaxActiveBlocksPerMultiprocessor` | 已替换 |
| `cudaLaunchCooperativeKernel` | `hipLaunchCooperativeKernel` | 已替换 |
| `cudaStream_t/cudaError_t/cudaDeviceProp` | `hipStream_t/hipError_t/hipDeviceProp_t` | 已替换 |
| `cudaSuccess/cudaStreamNonBlocking/复制方向枚举/coop 过大错误码` | `hipSuccess/hipStreamNonBlocking/hipMemcpy*/hipErrorCooperativeLaunchTooLarge` | 已替换 |
| 启动语法 `<<<>>>` | 保持 `<<<>>>`（HIPCC 接受） | 源码保留 |
| 内置函数 `__global__/__device__/__shared__/__syncthreads/__threadfence/atomicAdd/__shfl_xor_sync/__clz/__nanosleep/__umulhi/__umul64hi` | 同名保留 | HIP 头文件提供 CUDA 兼容别名； lowering 未真机验证 |

### 2.3 C ABI 对照（旧 CUDA 私有 ABI → 共享扩展 ABI）

旧 CUDA 后端导出的是私有签名（`myriad_cuda_caps(int*, int*, ...)` 及 `probe/info/last_error/env_info/pool_info/mul_direct/release_all`）。HIP 版按 `extensions/common/myriad_gpu_backend.h` 与 `src/87_gpu_multivendor.h` 实现新契约，签名逐字一致：

| 新 ABI（87 头声明） | myriad_hip.hip 实现 |
|---|---|
| `int myriad_hip_caps(MyriadGpuCapsC *out)` | 已实现 |
| `int myriad_hip_set_enabled(int on)` | 已实现 |
| `int myriad_hip_enabled(void)` | 已实现 |
| `int myriad_hip_mul(const uint64_t*, int, const uint64_t*, int, uint64_t*, int*, int)` | 已实现 |
| `int myriad_hip_batch_mul(const uint64_t*, const int*, const uint64_t*, const int*, int, int, int, int, int, uint64_t*, int, int*)` | 已实现 |
| `void myriad_hip_release(void)` | 已实现 |

`caps` 填值（保守）：

| 字段 | 值 | 说明 |
|---|---:|---|
| `abiVersion` | `MYRIAD_GPU_ABI_VERSION`(1) | 固定 |
| `api` | `MYRIAD_GPU_API_HIP`(3) | 固定 |
| `vendor` | `MYRIAD_GPU_VENDOR_AMD_ROCM`(2) | 固定 |
| `verified` | **0** | 未在真机验证，永不在此构建置 1 |
| `usable` | **0** | 保守：即使探测到 HIP 设备也不置 1，待真机验证 |
| `fastPathOk` | **0** | 保守：coop launch / 自旋屏障 / waveSize-64 未确认 |
| `coopLaunch` | **0** | 保守 |
| `computeUnits/smCount/warpSize/integrated/totalGlobalMemMB/maxThreadsPerSM` | 探测时填值 | 探测失败则为 0 |
| `maxNttLog` | 21 | 与算法上限一致 |
| `name` / `note` | 英文 | 注明 verified=0、回退原因 |

契约约定：`out->usable == 0` 时 `caps` 返回负值；本实现据此返回 `-1`。

### 2.4 主动删除 / 改写

- 删除旧 CUDA 私有导出：`probe/info/last_error/env_info/pool_info/mul_direct/release_all`（新 ABI 不声明）。
- `detectMps`：ROCm 无 MPS 等价物，仅保留 `MYRIAD_HIP_FORCE_MPS` 显式强制。
- `detectMig`：MIG 为 NVIDIA 概念，仅保留 `MYRIAD_HIP_FORCE_MIG` 与 `HIP_VISIBLE_DEVICES` 子串判断。
- 原源码内中文注释按“纯 ASCII”要求移除；算法说明改写入文件头英文注释。

---

## 3. 源码层面已处理的差异

1. 运行时 API/类型/枚举整体替换为 HIP 名称（2.2 表）。
2. 启动语法保留 `<<<>>>`，HIPCC 编译时接受；nvcc 检查由垫片 `hip_to_cuda_shim.h` 接管。
3. 设备限定词与地址空间标注（`__global__/__device__/__host__/__shared__/__restrict__/__launch_bounds__`）原样保留，HIP 提供兼容映射。
4. 共享内存：`extern __shared__ u32 sx[]` 与静态 `__shared__` 数组保留；共享内存 opt-in 属性名差异未在源码中使用（未调用 opt-in 接口）。
5. 环境变量：`MYRIAD_CUDA_*` → `MYRIAD_HIP_*`。

## 4. 检查命令与真实输出

### 4.1 工具链（`toolchain.txt`）

- nvcc：13.4，`D:\练习\bin\nvcc.exe`（存在）
- g++：MinGW-W64 16.2.0（PATH）
- hipcc：**未安装**（PATH 中不可识别）
- cl.exe（MSVC host 编译器）：**不在 PATH**

### 4.2 nvcc（`nvcc_check.log`，exit 1，未通过）

尝试 1：`nvcc -std=c++17 -fsyntax-only wrapper.cu`
```
nvcc fatal   : Unknown option '-fsyntax-only'
```
尝试 2：`nvcc -std=c++17 -c wrapper.cu`
```
nvcc fatal   : Cannot find compiler 'cl.exe' in PATH
```
**判定：本机缺 MSVC host 编译器，nvcc 两次均未能完成解析。** 这是工具链限制，不代表后端 CUDA/HIP 编译通过；未产生设备代码、未链接、未运行。

### 4.3 g++ 主机桩（`gxx_check.log`，exit 0，0 error）

`g++ -std=c++17 -fsyntax-only hostcheck.cpp`（预处理副本，HIP/`<<<>>>`/限定词/运行时调用由 `stub_host.h` 替身）：
```
EXIT CODE: 0
```
**范围仅限**：主机编排语法、C ABI 符号存在性、桩类型形状、括号配平。**不是 HIP/ROCm 编译**，不能证明设备代码在 AMD 上正确。

### 4.4 Python 静态检查（`static_check.log`，26 项 ALL PASS）

覆盖：纯 ASCII；六个 ABI 符号存在；签名与 87 头一致；无 CUDA 运行时 API/符号残留（注释除外）；大括号 267/267、括号 1331/1331 配平；每个 launch 的 kernel 均有定义；caps 枚举与保守值（verified/usable/fastPathOk/coopLaunch = 0）；14 个 HIP API 均被引用；旧 CUDA 私有导出已移除；`extern "C"` 块存在。

---

## 5. 未验证项（不得视为已成立）

- **A. Wavefront 宽度**：NVIDIA warpSize=32；CDNA 上 waveSize 可为 64。融合 kernel 硬编码 32-lane 分组（`lane = tid & 31`、`NW = blockDim.x >> 5`、五级 32-lane shuffle 蝶形、32 项旋转因子表）。waveSize=64 目标上 shuffle 蝶形与因子表索引均可能错误。
- **B. 协作式启动 / 持久 grid 自旋屏障**：`hipLaunchCooperativeKernel` 的常驻保证、设备端 atomic 自旋等待（`pbar`）与屏障语义依赖 ROCm coop-launch 支持，未确认。
- **C. 共享内存**：18 KB 快速路径共享缓冲、每 block 共享上限与 opt-in 属性在 AMD 架构上未核实。
- **D. 设备内置函数 lowering**：`__umulhi/__umul64hi/__clz/__shfl_xor_sync/__nanosleep` 等在 AMD 目标上的代码生成需真机/真编译器复核。
- **E. 内部快开门限**：`fillDevCaps` 内仍沿用 NVIDIA `prop.major >= 6` 作为快速路径门限；该字段在 AMD 上语义不同，仅影响未启用的内部路径，公开 `fastPathOk` 已强制为 0。
- **F. 性能**：无 AMD 硬件，任何吞吐/延迟数据不可测，本报告不提供、不编造。
- **G. 真机编译**：未用 hipcc 编译；`--offload-arch=gfx90a` 等仅为文件头示例命令，未执行。

## 6. 回退与默认态标注

- 编译期：`MYRIAD_ENABLE_HIP` 默认 0（`src/86_gpu_adaptive.h`）；不定义该宏时本后端不进入二进制。
- 运行期：`caps` 返回 `usable=0`、`verified=0`、`fastPathOk=0`。按 `Gpu::SelectPlan`：未验证后端默认不被选择；仅当 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 显式放开时才可能进入，且还需通过 `usable/fastPathOk/阈值/NTT 容量` 各检查。
- 失败回退：任何乘法调用返回负值时，调用方回退 CPU（或下一后端）；批量路径按 `outLens[i] == -1` 报告单项失败。
- 文件头已写明参考编译命令：
  `hipcc -O3 -std=c++17 --offload-arch=gfx90a -fPIC -shared extensions/hip/myriad_hip.hip -o libmyriad_hip.so`
  （C++11 及以上假设；该命令未在本机执行。）

## 7. 复现步骤（在有 ROCm 的环境中后续验证用）

1. `hipcc -O3 -std=c++17 --offload-arch=<gfx arch>` 编译 `extensions/hip/myriad_hip.hip`，先修编译器报出的设备端差异。
2. 在真实 AMD GPU 上跑单素数/三素数 NTT 与乘法正确性对照（CPU/GMP 参考）。
3. 核对 waveSize、共享内存上限、coop launch 能力后，再视实测把对应 caps 字段放开；`verified=1` 必须由真机验证结果支撑。
