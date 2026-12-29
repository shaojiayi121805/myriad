# SYCL / Metal 扩展 GPU 后端补齐报告（2026-12-29）

## 0. 状态声明（最高优先级）

- **未编译**：本机无 icpx/dpcpp、无 macOS/Xcode/Metal 工具链，本次未执行任何编译动作。
- **未真机验证**：本机无 Intel/Apple/AMD/NVIDIA 加速硬件，未运行任何 GPU 内核，未做过数值正确性比对。
- 两个后端在 caps 中均写死 **`verified = 0`**；默认不编译、不启用；选择器在未显式 opt-in 时一律回退 CPU。
- 本报告与源码中的所有「实现」均为**源码级交付**，静态自检通过不等于可编译或可运行。

## 1. 文件清单

工作树根：`D:\dsh-data\项目\大数库内核与通用化\回复\GitHub发布_20261227\worktrees\ext-backends`

| 文件 | 作用 |
|---|---|
| `extensions\sycl\myriad_sycl.cpp` | SYCL/oneAPI 后端主机层 + 单源内核（C++17） |
| `extensions\metal\myriad_metal.mm` | Metal 后端 Objective-C++ 主机层 |
| `extensions\metal\myriad_metal_kernel.metal` | MSL 内核源码（4 个 compute kernel） |
| `C:\dsh-work\ext-syclmetal\check.py` | 静态自检脚本（临时目录，可复跑） |
| `logs\sycl_metal\check.log` | 静态自检文本日志 |
| `logs\sycl_metal\check.json` | 自检结构化结果（含 `compiled=false`、`hardware_verified=false`） |

未修改 `src/`、`myriad.h`、`scripts/`、`docs/`、`README.md`、`tests/` 等既有文件；未执行 git commit/push；未触碰其它 worktree。

## 2. 实现范围

### 2.1 共用算法（对齐 `myriad_cuda.cu` 的 legacy 逐 stage 路径）

- 64 位 limb 拆两个 32 位字；三素数 NTT 卷积：
  P1=998244353，P2=1004535809，P3=469762049，原根 3；`maxNttLog = 21`。
- 设备侧：载入（按位倒序）→ 正向 NTT → 逐点乘 → 逆向 NTT。
- 主机侧：三素数 Garner CRT（`BC_INV12 / BC_INV123 / BC_P12`）+ 32 位进位链拼回 64 位 limb，与 CUDA 主机回退路径同构。
- 模乘一律用 64 位中间量（u32×u32 < 2^60）防溢出。

### 2.2 C ABI（与 `src/87_gpu_multivendor.h` 声明逐字一致）

每个后端导出 6 个符号：`<be>_caps / <be>_set_enabled / <be>_enabled / <be>_mul / <be>_batch_mul / <be>_release`。

- `myriad_sycl_caps`：abiVersion=1，api=MYRIAD_GPU_API_SYCL(4)；vendor 按 `device::vendor` 判定，含 `intel` → `MYRIAD_GPU_VENDOR_INTEL_SYCL(7)`，否则 `OTHER(5)`；computeUnits=max_compute_units；maxWorkgroupSize=max_work_group_size；totalGlobalMemMB=global_mem_size；warpSize=sub_group_sizes[0]（取不到记 0）；maxNttLog=21；coopLaunch=0；fastPathOk=探测成功记 1；usable=探测成功；**verified=0**。
- `myriad_metal_caps`：api=MYRIAD_GPU_API_METAL(5)，vendor=MYRIAD_GPU_VENDOR_APPLE(4)；MTLCreateSystemDefaultDevice → newLibraryWithSource 编译 4 个管线；integrated=hasUnifiedMemory；maxWorkgroupSize=maxThreadsPerThreadgroup.width；computeUnits=0（Apple GPU 不暴露核心数）；maxNttLog=21；**verified=0**。
- 开关 `g_enabled` 为原子 int，默认 0；`batch_mul` 逐任务串行调用 `mul`，单任务失败写 `outLens[j] = -1`；任何负返回要求调用方回退 CPU。
- 设备/队列/管线缓存由互斥量保护；`release()` 释放缓存资源并重置探测状态。

### 2.3 文件头记录的真实编译命令（源码内已注明）

- SYCL：`icpx -fsycl -O2 -std=c++17 -DMYRIAD_ENABLE_SYCL=1 -I.../extensions/common -c extensions/sycl/myriad_sycl.cpp`
- Metal：`xcrun -sdk macosx metal -O3 -std=metal2.0 -c extensions/metal/myriad_metal_kernel.metal`；主机：`clang++ -x objective-c++ -O2 -std=c++17 -DMYRIAD_ENABLE_METAL=1 ... -framework Metal -framework Foundation`

## 3. 静态自检结果（未编译，仅源码级）

脚本：`py -3 C:\dsh-work\ext-syclmetal\check.py`，退出码 0，**ALL CHECKS PASSED**。

| 检查项 | SYCL | Metal |
|---|---|---|
| ABI 符号齐全（6 个） | PASS | PASS |
| 参数个数与 87 声明一致（caps=1, set_enabled=1, enabled=0, mul=7, batch_mul=12, release=0） | PASS | PASS |
| kernel 名引用一致（.metal ↔ .mm） | — | PASS（load/stage/point/scale 4 个） |
| 括号/引号配对 | PASS | PASS |
| 纯 ASCII（无 >127 字节） | PASS | PASS |
| 无 CUDA/HIP 专属 API 残留（cuda*/hip*/`__global__`/`blockIdx`/`threadIdx` 等） | PASS | PASS |
| caps 写死 verified=0 | PASS | PASS |

日志：`logs\sycl_metal\check.log`、`logs\sycl_metal\check.json`。

## 4. 与 CUDA 后端对比表

| 维度 | CUDA（`myriad_cuda.cu`，已真机验证） | SYCL（本次交付，未验证） | Metal（本次交付，未验证） |
|---|---|---|---|
| verified | 1 | 0 | 0 |
| 工具链 | nvcc | icpx/oneAPI DPC++ | Xcode: metal + clang++(-framework Metal) |
| 设备 API | cuda_runtime（流、事件、显存池） | sycl::queue / buffer / accessor / parallel_for | MTLDevice / MTLCommandQueue / MTLBuffer / compute pipeline / dispatchThreadgroups / waitUntilCompleted |
| 内核组织 | 持久 grid + 自旋屏障，radix-8/4 融合，warp shuffle 寄存器蝶形，Montgomery + `__umulhi` | 逐素数逐 stage 全局内存蝶形；twiddle 表主机预计算；uint64 取模 | 逐素数逐 stage 全局内存蝶形；threadgroup 内存未使用；线程组宽保守取 64；ulong 取模 |
| CRT/进位链 | 设备端 block-scan 进位链，一次 D2H | 主机端 Garner CRT + 32 位进位链 | 同左 |
| 并发模型 | 多上下文线程池，每槽位独立流 | 单队列 + 互斥量，批量任务串行提交 | 单 commandQueue + 互斥量，批量任务串行提交 |
| NTT 容量上限 | 2^21 | 2^21 | 2^21 |
| 主要风险 | 已实测 | 未编译；oneAPI 不同版本 SYCL API/头文件路径可能漂移；子组大小、计算单元数未实测；未验证数值正确性 | 未编译；无 macOS 硬件；内嵌 MSL 字符串须与 `.metal` 文件保持同步；管线编译失败路径未在真机验证 |
| 失败回退 | 负返回 → CPU | 负返回 → CPU | 负返回 → CPU |

## 5. 回退与 opt-in 说明

1. **默认不编译**：`MYRIAD_ENABLE_SYCL / MYRIAD_ENABLE_METAL` 在 `src/86_gpu_adaptive.h` 默认 0；不链接对应翻译单元即不进入注册表。
2. **默认不启用**：后端 `g_enabled` 默认 0；`Gpu::Enabled()` 不会命中。
3. **verified=0 → 默认回退 CPU**：`Gpu::SelectPlan`（src/86）在 `!verified && !allowUnverified` 时拒绝该后端，原因记为 “backend not hardware-verified”。
4. **显式 opt-in**：需设置环境变量 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 后，未验证后端才可能被选中；即便如此，本批代码仍未经真机验证，存在数值/兼容性风险。
5. **运行期失败回退**：探测失败、n 超 2^21、缓冲分配失败、内核提交异常均返回负值；调用方按 ABI 契约回退 CPU。

## 6. 已知限制（交付边界）

- 未实现 CUDA 版的融合持久内核/协作启动；当前为逐 stage 启动路径，性能未评估。
- SYCL twiddle 表与工作区按调用分配，未做跨调用持久工作区缓存。
- Metal `.mm` 内嵌一份与 `.metal` 同源的 MSL 字符串用于 `newLibraryWithSource`；两处修改需同步（静态检查仅核对 kernel 名一致，不比对 MSL 正文）。
- 数值正确性、设备枚举覆盖率、真实性能均未在真机上验证；上线前需在对应硬件上补编译、跑测试向量并把 `verified` 改为 1（或保持 0 并标注实验性）。
