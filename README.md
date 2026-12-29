# Myriad（万象）

Myriad（万象）是一个用 C++11 编写的任意精度大数单头文件库（`myriad.h`），提供 `BigInt`（任意精度整数）、`BigRat`（精确分数）和 `BigFloat`（十进制浮点）三套高层接口，并附带可选的 CUDA 乘法后端，以及一组默认不编译、仅 opt-in 的扩展后端（`extensions/`，其中未在真机验证的后端默认回退 CPU）。

> **AI 生成声明**：本仓库的代码、测试程序、文档和基准数据整理主要由 AI 助手（豆包）生成、修改或完成；人类使用者负责提出需求、提供运行环境并决定是否发布。AI 生成内容可能存在错误、遗漏或与实际实现不符之处，请在依赖前自行核验。本项目按“现状”提供，不保证准确性、完整性或适用于特定用途。

这是一个个人实验项目：**接口、性能与内部实现仍在演进，不保证生产可用**。代码、测试和文档可能存在错误，仅供学习、实验和对照参考。

## 项目定位：实验性代码 vs. 可复现证据

- **实验性代码**：接口、内部实现、性能阈值仍在变化，不承诺生产可用；外部依赖、其他 CPU/GPU 型号上的行为未验证。
- **可复现实验证据**：已跑过的长时 soak、缺陷修复链、回归种子和原始日志单独集中在 **[docs/EVIDENCE.md](docs/EVIDENCE.md)**（原始日志在 [`tests/logs/evidence_20261229/`](tests/logs/evidence_20261229/)）。当前最长连续通过记录为 **4h49m31s**：`RESULT=PASS`、`fail=0`、`iterations=9,732,690`、`checks=152,215,657`（含 CUDA / OpenCL（unverified）/ ISA / JIT / 并行 / 6 个 SIMD 后端计数且失败数均为 0）；被测 `myriad.h` 的 SHA-256 为 `fa0443e60a1797a2e5c1ac929dfb2bfda7bd3b6e57172928fb42466bd19c07e1`（commit `b59744b`）。
- **没有 24h 通过记录**：本仓库目前仍没有一次连续 24 小时的 `RESULT=PASS` 记录，`--hours 24` 命令可复现实验但尚未跑满，不把短测当作 24h 通过。
- **性能与基准**：本机 i5-12600KF / RTX 5060 的对比表见 [docs/BENCHMARKS.md](docs/BENCHMARKS.md) 与下文“性能数据（摘要）”；所有数字只代表记录的机器与口径。

## 功能概览

- **单头文件，CPU 核心无外部依赖**：`#include "myriad.h"` 即可使用；默认二进制内核以 base 2^64 limb 表示大整数，命名空间为 `myriad`。
- **三套高层数值类型**：
  - `BigInt`：任意精度有符号整数，支持加减乘除、取模、乘方、位操作、十进制/十六进制打印等。
  - `BigRat`：任意精度精确分数，构造和运算后自动约分，分母恒为正；支持与整数、分数和小数之间的转换。
  - `BigFloat`：以 `sig * 10^exp10` 表示的十进制浮点，`prec` 为有效十进制位数上限（默认 50），舍入规则为“恰好一半时远离零”；提供加、减、乘、除、比较与整数/分数转换。
- **整数与数论工具**：`divmod`、`gcd`、`egcd`、`modInverse`、`powMod`（Montgomery 路径）、`isProbablePrime` / `nextPrime`、`Isqrt` 等。
- **进制与解析**：`ToBase` / `FromBase` 支持 2–36 进制；`ParseAuto` / `FromAuto` 识别 `0b` / `0x` / `0o` 前缀；`EvalStr` / `EvalFrac` 提供表达式求值（支持 `+ - * / % ^`、后缀 `!` 以及 `gcd`、`lcm`、`fac`、`comb`、`isqrt`、`isprime` 等函数，详见 [docs/API.md](docs/API.md)）。
- **大数算法与并行**：
  - 乘法按规模使用基础算法、Karatsuba、Toom-3、AVX2 double-FFT 与多素数 NTT 等路径。
  - 默认启用线程池并行（线程池上限默认 `min(硬件并发, 64)`，可用环境变量 `MYRIAD_MAX_THREADS` 覆盖）；可通过编译宏 `MYRIAD_DISABLE_PAR=1` 关闭；运行期环境变量 `MYRIAD_THREADS` 可限制线程数（不大于硬件并发数），单线程时自动提高并行阈值。
  - 并行只对部分任务有实测收益，小任务可能因调度开销变慢，详见 [docs/BENCHMARKS.md](docs/BENCHMARKS.md)。
- **可选 CUDA 后端**（`myriad_cuda.cu`）：只负责大整数乘法/平方（及批量乘法），使用 3 素数 NTT + Garner CRT；**默认关闭**，需要 `-DMYRIAD_ENABLE_CUDA=1` 编译并链接 CUDA 源文件，再在运行期调用 `myriad::Gpu::Enable()`。未使用 Tensor Core、INT8 或 FP16。
- **运行期后端选择与阈值覆盖**：x86-64 上按 CPUID/XGETBV 自动选择最高可用后端（`scalar` / `sse2` / `avx1` / `avx2` / `avx512`），可用 `MYRIAD_FORCE_BACKEND`（兼容旧名 `GJ_FORCE_BACKEND`）强制指定，不支持的目标会安全回退；其他架构（含 ARM64）当前走标量 C++ 路径，尚无 NEON/SVE 专用内核。算法阈值集中在 `config/myriad_thresholds.h`，可在运行期用同名环境变量覆盖，详见下文“运行期自适应与阈值覆盖”。

## 快速开始

需要支持 C++11 的编译器。以下命令在 Windows x64 + MinGW-w64 g++ 16.2.0 上实际运行通过：

```powershell
g++ -O2 -std=c++11 -I . examples/quickstart.cpp -o quickstart
.\quickstart.exe
```

实测输出：

```text
a * b = 12193263113702179522496570642237463801111263526900
1/3 + 1/6 = 1/2
0.1 + 0.2 = 0.3
1/3 (20 digits) = 0.33333333333333333333
gcd(a, b) = 90
a mod 97 = 52
```

更多接口说明见 [docs/API.md](docs/API.md)。

## 运行期自适应与阈值覆盖

Myriad 不再把某一个 CPU 的实测阈值硬编码在调用点：

- **指令集后端自动选择**：x86-64 首次使用时执行 CPUID/XGETBV，选择 `scalar` / `sse2` / `avx1` / `avx2` / `avx512` 中实际可用的最高后端；SIMD 核与标量核共用同一套正确性测试。可用 `MYRIAD_FORCE_BACKEND` 强制降级（`scalar|sse2|avx1|avx2|avx512`），不支持的请求会回退到实际最高可用后端；旧变量名 `GJ_FORCE_BACKEND` 仍兼容。
- **阈值集中与运行期覆盖**：`config/myriad_thresholds.h` 保存编译期默认值，生成单头时内联进 `myriad.h`；`myriad::tuning` 在首次使用时读取一次同名环境变量并缓存，调用点通过 `myriad::tuning::xxx()` 读取，不再直接写死。例如 `MYRIAD_NTT_THRESH=4096`、`MYRIAD_SSE2_MIN=48`、`MYRIAD_KARA_THRESH=48`、`MYRIAD_CUDA_MIN_LIMBS=8192`、`MYRIAD_CUDA_BATCH_MAX=32`。
- **线程数与单线程自适应**：`MYRIAD_THREADS` 限制参与运算的线程数（不超过硬件并发数）；`MYRIAD_MAX_THREADS` 控制线程池上限（默认 `min(硬件并发, 64)`）。当可用线程数为 1 且未显式覆盖并行阈值时，并行阈值自动提高到极大值，避免无收益的线程池调度；显式环境变量优先。
- **阈值标定**：`tools/calibrate_thresholds.cpp` 是独立标定程序（运行期不会自动执行）；本机 i5-12600KF 的标定结果见 `benchmarks/results/thresholds_calibration_20261227.log` / `.csv`。阈值盘点与接入映射见 `config/thresholds_inventory.md`、`config/thresholds_mapping.md`。默认阈值来自本机 AVX2 实测，不宣称对其他 CPU 最优。
- **CUDA 后端**：当前只实现 NVIDIA CUDA（大整数乘法/平方）。运行期通过 `cudaDeviceProp` 探测算力、SM 数、warpSize、显存、共享内存与协作启动能力（`Gpu::Caps()` / `Gpu::Backends()` / `Gpu::Probe()`），由纯函数 `Gpu::SelectPlan` 按可用性、厂商、规模下限（`MYRIAD_CUDA_MIN_LIMBS`，运行期可覆盖）、NTT 容量上限、快路径能力逐级决定走 GPU 还是回退 CPU。后端抽象已预留 AMD/Intel/Apple 厂商枚举，但均未实现，选择器对非 NVIDIA CUDA 一律回退 CPU。未测试其他 GPU 厂商或型号，不能据此推断其表现。
- **多厂商 GPU 扩展与 ISA/JIT/IR 扩展（`extensions/`，全部默认关闭）**：统一 C ABI `extensions/common/myriad_gpu_backend.h` + 注册/选择器 `src/87_gpu_multivendor.h`、`src/86_gpu_adaptive.h`、`src/85_gpu_runtime.h` 已并入 `myriad.h`；`MYRIAD_ENABLE_OPENCL/HIP/SYCL/METAL` 均为 0。各后端现状（详见 [extensions/README.md](extensions/README.md)）：
  - **OpenCL（通用）**：`extensions/opencl/myriad_opencl.cpp`，动态加载 ICD、内嵌 4 个 OpenCL C 内核 + 3 素数 NTT + 主机 Garner CRT；经 cloud PoCL CPU 逻辑验证 `checks=20 fail=0 fallback=7`；2026-12-29 本机长测中以 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 在 RTX 5060 上实际运行并纳入 `ext_backend_checks` 计数（日志标记 unverified，caps 字段仍为 0，**未升级为 verified**）；`verified=0`。
  - **HIP/ROCm**：`extensions/hip/myriad_hip.hip`（1770 行纯 ASCII），仅静态检查 + 主机桩 `-fsyntax-only`；无 hipcc / 无 AMD GPU，**未编译、未真机验证**；`verified=0, usable=0`。
  - **SYCL/oneAPI**：`extensions/sycl/myriad_sycl.cpp`，仅静态自检；无 icpx/dpcpp / 无 Intel GPU，**未编译、未真机验证**；`verified=0`。
  - **Metal**：`extensions/metal/myriad_metal.mm` + `myriad_metal_kernel.metal`，仅静态自检；无 Xcode/Metal，**未编译、未真机验证**；`verified=0`。
  - **GJ-ISA/JIT/IR**：`extensions/isa_jit/{isa,jit,ir}/` 作为 opt-in 扩展接入。ISA 解释器保留为参考/校验后端；**JIT 引擎、JIT 的 VM 包装路径与 NTT 蝶形实测更慢/不划算，已回退**（不接入生产 `myriad.h` 分派、默认不编译不启用、仅留 `extensions/isa_jit/`）；GJ-IR 保留 opt-in 前端原型，不进生产 codegen。
  - **统一回退规则**：非 CUDA 后端 `verified=0` 时 `Gpu::SelectPlan` 默认拒绝并回退 CPU，仅 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 可显式放开；任何负返回均回退 CPU。**未真机验证不得声称已测性能**；ISA/JIT 有实测基准（见 `benchmarks/bench_ext_isa_jit.cpp`），其余 GPU 扩展无 GPU 性能数字。
- **ARM64 NEON 内核**：aarch64 + NEON 编译期探测，为 limb 级加、减、异或、左右移位提供 NEON 内核及独立分派表（阈值 `MYRIAD_NEON_MIN` / `MYRIAD_XOR_NEON_MIN` / `MYRIAD_SHIFT_NEON_MIN`），可用 `MYRIAD_FORCE_BACKEND=neon|scalar|auto` 与 `MYRIAD_DISABLE_NEON=1` 控制；ARM64 真机 CI runner 上 `test_neon_arm64` 6936 checks / 0 fail，微基准 add 1551.7→1345.8 µs（1.15×）、sub 1972.3→1374.0 µs（1.44×），xor/shl/shr 与标量基本持平；NEON 乘法核尚未实现。
- **CPU 分档（`MYRIAD_PROFILE`）**：`auto|legacy|avx512|generic`，优先级 环境变量 > 编译期 `-D` > 档位 > legacy 回落；`config/myriad_thresholds.h` 新增 `MYRIAD_PROFILE_*` 档位段。当前 `avx512` / `generic` 档继承 legacy 数值并标注“未实测”——本机 i5-12600KF 与云主机 AMD EPYC 7Y83（Zen3）均无 AVX-512，**AVX-512 仍属只编译、未真机执行**。
- **诚实边界**：自动选择只覆盖“当前已实现的内核 + 运行期阈值/线程自适应”，不做启动基准测试，也不宣称对其他 CPU/GPU 已经最优；CI 的强制后端矩阵验证的是分派与回退逻辑，不等于在对应硬件上的性能实测（GitHub 托管 runner 的 CPU 型号不固定，本机 i5-12600KF 无 AVX-512）。ARM64 作业自 2026-12-28 起为阻断作业，实跑 NEON 对拍与标量回退。

## 测试与数据现状

本次发布前，统一主头文件（默认内核）在 g++ 16.2.0、`-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1` 下重新编译并运行了以下测试，全部通过，原始日志在 [`tests/logs/`](tests/logs/)：

| 测试程序 | 结果 |
|---|---|
| `tests/test_basic.cpp` | `all basic checks passed (15 checks)` |
| `tests/test_bigtypes.cpp` | `checks=95 fails=0` |
| `tests/random_gmp_test.cpp` | `checks=14328 fails=0` |
| `tests/verify_small.cpp` | `total=12 fail=0` |
| `tests/verify_big.cpp` | `total=68 fail=0` |
| `tests/verify_fft.cpp` | `total=78 fail=0` |
| `tests/verify_radix.cpp` | `total=840 fail=0` |
| `tests/gpu_selector_test.cpp` | `checks=15 fail=0`（离线选择器，无 CUDA/GMP） |

此外，冒烟验证了：默认并行构建的 `test_basic` 通过；`-DGJ_DISABLE_WIN_ASM=1` 构建的 `test_basic` 通过；`quickstart.cpp` 编译并运行通过；`tests/test_dispatch.cpp` 在 `MYRIAD_FORCE_BACKEND=auto/scalar/sse2/avx1/avx2/avx512` 矩阵下的运行期后端分派、阈值环境变量覆盖与单线程自适应检查全部通过（本机 i5-12600KF 无 AVX-512，强制 `avx512` 按设计回退到 `avx2`，不代表在 AVX-512 硬件上实测）。本机日志见 `tests/logs/adaptive_dispatch_local_20261227.log` 与 `tests/logs/gpu_selector_local_20261227.log`。GPU 压力测试 `tests/gpu_stress.cpp` 在本机留存 11 轮 × 1921 对拍 = 21,131 对拍 `fail=0`；NTT 长度切换回归测试 `tests/gpu_transition_test.cpp` 在本机 `MYRIAD_CUDA_FORCE_MPS=1`（legacy 回退路径）500 轮 / 1000 次对拍 `fail=0`，默认 fast 路径 500 轮 / 1000 次对拍 `fail=0`（日志 `tests/logs/gpu_transition_local_20261227.log`）。两者需本机 CUDA，不进无 GPU 的 CI。

2026-12-28 合并本轮修复后的 main 再次全量回归（Windows x64，Zig/clang 22，日志 `tests/logs/merged_main_full_tests_20261228.log`）：`test_regressions` 9、`test_profiles`、`test_fuzz_regressions` 24、`test_bigfloat_review` 1724、`test_fuzz_regressions_b` 289 与上表各项、`test_dispatch` 后端矩阵（auto/scalar/sse2/avx1/avx2/avx512→回退 avx2/neon→回退 scalar）全部 `rc=0`，`ALL_OK=True`；`test_neon_arm64` 在 x86 上按预期 skip（ARM64 真机由 CI runner 实跑）。

2026-12-29 扩展后端分支（`agent/ext-backends`，基线 main `3123d2c`）回归（Windows x64，g++ 16.2.0）：`test_basic` 15、`test_dispatch`、`test_profiles`、`test_regressions` 668、`gpu_selector_test` 15、`test_bigtypes` 95 全部 `rc=0`；`test_gpu_multivendor` 离线/注册表（默认 20 checks、stub 全开 32 checks）0 fail；`test_ext_isa_jit` `checks=952 fail=0`（g++/Zig）；`test_opencl_backend` 在云主机 PoCL CPU 上 `checks=20 fail=0 fallback=7`；`test_24h` 默认 smoke `RESULT=PASS`、`--ext-backends` 严格 opt-in 路径已分别验证通过/失败分支（见 [extensions/README.md](extensions/README.md) 与 `tests/logs/ext_backends_20261229/`）；`myriad.h --check` 通过（1,092,957 bytes，纯 ASCII，无 BOM）。`gpu_transition_test` 因本机无 libgmp 未编译（环境限制，非本轮改动）。（以上为 2026-12-29 早间状态；晚间已完成本机扩展+GPU 长测与旧 FAIL 种子回归，见 [docs/EVIDENCE.md](docs/EVIDENCE.md)，仍非 24h 连续运行。）

2026-12-28 新增、2026-12-29 扩展自包含 24H 测试套件 [`tests/test_24h.cpp`](tests/test_24h.cpp)（纯 ASCII，不依赖 GMP；默认 CPU 路径不需要 CUDA）。默认运行 24 小时：先跑定向边界用例，再进入分层调度的主循环（默认边界/对抗输入 ≥35%、阈值/过渡带 ≥15%、其余随机；默认开启严格比例断言，实际比例低于目标即 FAIL，汇总打印各类计数与比例）。扩展路径必须显式 opt-in：`--cuda`（或 `MYRIAD_24H_CUDA=1`，仅在 `-DMYRIAD_ENABLE_CUDA=1` 且已链接 `myriad_cuda` 后端时运行）、`--parallel`（或 `MYRIAD_24H_PARALLEL=1`）、`--backends auto,scalar,sse2,avx1,avx2,avx512`（或 `MYRIAD_24H_BACKENDS=...`，按后端顺序起子进程检查 SIMD 内核）。默认不开启扩展时只打印 `CUDA_SKIP`/`PARALLEL_SKIP`/`BACKENDS_SKIP`，绝不初始化 GPU；显式 `--cuda` 且已编入 CUDA 但实际 GPU kernel 执行次数为 0 时判 FAIL，设备不可用也判 FAIL，不静默跳过。CUDA 扩展在主循环每轮按阶段调度 GPU 运算并立即与 CPU 基准逐 limb 比对，覆盖 warp 尾巴/奇数块、shared memory 边界、NTT `maxNttLog±1`/容量回退、batch 上限与尾块、fastpath↔fallback 切换、`MYRIAD_CUDA_MIN_LIMBS` 边界；独立计数见汇总 `cuda_checks/cuda_fail/ext_ops/ext_fallbacks/...`。JIT/ISA 扩展实现在 `extensions/isa_jit/` 下，仅在显式 `--ext-backends isa,jit` 且编译时开启对应宏时运行，默认 CPU 测试不初始化也不声称运行它们。运行命令：

```powershell
g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_24h.cpp -o test_24h
.\test_24h --hours 24
.\test_24h --seconds 2 --seed 0x24c0ffee20261228
# 可选扩展（仅用户明确要求且机器空闲时手动运行；默认 24H 不自动跑 CUDA）：
.\test_24h --hours 24 --cuda --parallel --backends auto,scalar,sse2,avx1,avx2,avx512
# 扩展后端 opt-in（默认不请求时打印 EXT_BACKENDS_SKIP=not_requested；请求未编译/不可用/ops==0 均判 FAIL）：
.\test_24h --seconds 10 --ext-backends isa,jit    # 需 -DMYRIAD_24H_ENABLE_ISA_JIT=1 编译
.\test_24h --seconds 30 --ext-backends opencl     # 需 -DMYRIAD_ENABLE_OPENCL=1 链接 myriad_opencl.cpp；未验证后端还须 MYRIAD_GPU_ALLOW_UNVERIFIED=1
```

（Windows 下可执行文件为 `test_24h.exe`。）本分支已有两类入库证据，原始日志与说明见 [docs/EVIDENCE.md](docs/EVIDENCE.md)：

- **长测（非 24h）**：`--seconds 17371 --progress-sec 60 --seed 2026122901 --cuda --parallel --backends auto,scalar,sse2,avx1,avx2,avx512 --ext-backends opencl,isa,jit` 于 2026-12-29 17:10:28–22:00:00 运行，输出 `RESULT=PASS`、`fail=0`、`iterations=9,732,690`、`checks=152,215,657`、`elapsed_s=17371.096`；`cuda_checks=10,949,321 / cuda_fail=0 / cuda_kernel_ops=7,299,639`、`parallel_checks=9,732,691 / parallel_fail=0`、`backend_checks=6 / backend_fail=0`、`ext_backend_checks=2,433,176 / ext_backend_fail=0 / ext_backend_ops=2,433,172`、`ext_ops=21,898,687 / ext_fallbacks=3,649,770`。原始日志：[`tests/logs/evidence_20261229/test_24h_longrun_v4_b59744b_stdout.log`](tests/logs/evidence_20261229/test_24h_longrun_v4_b59744b_stdout.log)。
- **旧 FAIL 种子回归**：`0x517cc1b727220a95`（旧版 `iter=99151` 触发）与 `0x9e3779b97f4a7c15`（旧版 `iter=405785` 触发）在本分支 `b59744b` 上复跑均 `RESULT=PASS`、`fail=0`，均越过各自旧触发迭代号；日志同在 `tests/logs/evidence_20261229/`。
- **仍未完成 24h**：`--hours 24` 的连续 24 小时通过记录尚不存在，不能用上述 4h49m 结果替代；旧通用 soak `tests/soak_24h.cpp` 保留。

## 性能数据（摘要）

**以下数据均为本机测出**，环境为 Intel i5-12600KF（Windows x64，g++ 16.2.0，GMP 6.2.1）或 NVIDIA GeForce RTX 5060 8GB（sm_120，CUDA 13.4，MSVC 14.44）。完整表格、口径和原始日志见 [docs/BENCHMARKS.md](docs/BENCHMARKS.md) 与 [`benchmarks/results/`](benchmarks/results/)。

需要特别说明：

- 单核、并行与中档探针数据来自默认二进制内核的最新记录；BigFloat A/B 数据来自本轮性能优化分支（以 main `25887f8` 为基线）在候选 `myriad.h` 上重跑的 7 轮交替实测（本机测出，非独占高负载环境）。除 BigFloat 外，**尚未在最新统一头上重跑全部性能基准**。
- 比值均为“本库 / GMP”，小于 1 表示本库更快；不同表、不同轮的 GMP 绝对耗时存在波动，不宜跨表直接相减。
- GMP 冻结基线本身只是“初步可用”：23/23 项虽均有数据，但每项通过样本仅 39–46 个（目标 ≥300），0 项达到样本门槛，不能当作严格验收基准。

### CPU 单核单线程（对比 GMP 6.2.1，4 轮中位）

| 负载 | 本库 µs | GMP µs | 本库 / GMP |
|---|---:|---:|---:|
| `mul_20k` | 69.15 | 83.00 | 0.833× |
| `sqr_20k` | 41.89 | 42.59 | 0.984× |
| `mul_100k` | 612.31 | 581.91 | 1.052× |
| `sqr_100k` | 384.00 | 348.92 | 1.100× |
| `divmod_100k_50k` | 829.16 | 638.71 | 1.298× |
| `egcd_20k` | 2170.13 | 1665.26 | 1.303× |
| `modinv_20k` | 1869.39 | 1450.86 | 1.289× |
| `fac_100000` | 5525.20 | 4821.33 | 1.146× |
| `toBase36_20k` | 235.96 | 171.27 | 1.378× |
| `parseBase36_20k` | 117.09 | 100.21 | 1.168× |

结论：只有 `mul_20k`、`sqr_20k`、`mul_100k`、`sqr_100k` 基本与 GMP 同级或略快；`divmod`、`egcd`、`modinv`、`toBase36` 仍落后超过 20%，`parseBase36` 波动较大，不记为稳定达标。

### CPU 线程池（测试时为 16 逻辑线程，对比单线程 GMP）

仅有 3 项有实测收益：`divmod_100k_50k` 461.60 µs vs GMP 726.73 µs（0.635×，并行加速 1.80×）、`fac_100000` 4767.42 µs vs 5007.92 µs（0.952×，1.16×）、`parseBase36_20k` 91.57 µs vs 91.96 µs（0.996×，1.28×）。其余项目大多退化或无收益，例如 `mul_20k` 为 76.98 µs（加速 0.90×）、`toBase36_20k` 为 256.73 µs（加速 0.92×）。

### BigFloat 精度 50 / 200 的 A/B（7 轮交替，`GJ_CORE=6`，本机测出）

以 main `25887f8` 为改造前基线，对性能优化分支生成的 `myriad.h` 重新做 7 轮交替实测；原始逐轮输出与 CSV 见 [`benchmarks/results/bigfloat_perf_ab_20261227.log`](benchmarks/results/bigfloat_perf_ab_20261227.log) / `.csv`。测试期间机器有其它高负载任务（非独占环境），小负载读数波动较大。

| 负载 | 改造前 µs | 最新 µs | 变化 | GMP µs | 最新 / GMP | 胜轮 |
|---|---:|---:|---:|---:|---:|---:|
| `fadd_50` | 0.0880 | 0.0548 | -37.7% | 0.01 | 3.79× | 5/7 |
| `fmul_50` | 0.1484 | 0.1507 | +1.5% | 0.02 | 8.66× | 3/7 |
| `fdiv_50` | 0.3286 | 0.3024 | -8.0% | 0.06 | 5.00× | 5/7 |
| `fadd_200` | 0.2333 | 0.1776 | -23.9% | 0.02 | 11.00× | 6/7 |
| `fmul_200` | 0.3658 | 0.3209 | -12.3% | 0.06 | 5.19× | 4/7 |
| `fdiv_200` | 1.3096 | 0.6732 | -48.6% | 0.15 | 4.45× | 7/7 |

结论：本轮收益最明确的是 200 位除法（中位 −48.6%，7/7 轮胜出）；其余项目除 `fmul_50` 外中位下降约 8%–38%。`fmul_50` 中位 +1.5%（3/7 胜），应视为持平或未验证，不能据此宣称稳定加速。绝对值仍比 GMP 慢约 3.8–11 倍（耗时都在亚微秒到微秒级，比值对负载与计时噪声敏感）。

### GPU（RTX 5060，单次完整延迟与批量吞吐分开看）

单次完整延迟（含 H2D + kernel + D2H + 主机 CRT）：

| 十进制位 | GPU ms | 单核 GMP ms | GMP / GPU | 结论 |
|---:|---:|---:|---:|---|
| 20,000 | 0.154 | 0.115 | 0.75× | GPU 不赢 |
| 50,000 | 0.165 | 0.419 | 2.54× | GPU 更快 |
| 100,000 | 0.197 | 0.899 | 4.56× | GPU 更快 |
| 200,000 | 0.483（串行基线 DLL） | 3.037 | 6.29× | GPU 更快 |

批量吞吐（50,000 位/任务）：8 个任务时串行基线 2.220 ms、并发版 3.775 ms、单核 GMP 3.537 ms（相对 GMP 约 0.94×，略慢）；16 个任务时 4.306 → 6.017 ms，GMP 7.245 ms（约 1.20×）；32/64 个任务时并发版与串行基线基本持平（8.311 vs 7.946 ms、19.408 vs 19.198 ms），GMP 未测。多流多槽位并发在本机没有带来批量提升，批量吞吐是当前 GPU 后端的弱项。

**正确性**：GPU 20k/50k/100k 位乘与平方、批量任务对拍 CPU 与 GMP 共 22 项全部一致（`total=22 fail=0`）；`tests/gpu_stress.cpp` 压力测试在本机留存 11 轮、每轮 1921 对拍，共 21,131 对拍 `fail=0`（汇总见 `benchmarks/results/gpu_stress_20261227.log`，仅本机 RTX 5060 实测）。历史上 2 次间歇不一致（`n=32768`，GPU 结果多 1 个 limb，`firstDiff=0`）的原始失败日志未留存；后在 legacy 回退路径按同签名复现并定位为旋转因子表重建竞态：新 n 建表时对可分页内存的同步 `cudaMemcpy` 返回后设备端 DMA 未保证完成，随后在非阻塞流上启动的 kernel 可能读到旧表。现已把 fast/legacy 建表统一改为本流 `cudaMemcpyAsync` + `cudaStreamSynchronize`，并补齐 H2D/D2H 错误路径的流排空。本机复测：legacy 回退路径 500 轮长度切换（1000 次对拍）与默认 fast 路径 500 轮（1000 次对拍）均 `fail=0`（`tests/logs/gpu_transition_local_20261227.log`）；新增回归测试 `tests/gpu_transition_test.cpp`。此处按“同签名缺陷已复现并修复”记录，不宣称逐次复现了历史现场。

## 仓库内容

| 路径 | 说明 |
|---|---|
| `myriad.h` | 生成后的单头文件，命名空间 `myriad`，包含默认二进制内核、`BigInt` / `BigRat` / `BigFloat`、表达式求值、数论/进制工具。请勿手改，编辑 `src/` 后运行脚本重新生成。 |
| `src/`、`scripts/build_single_header.py` | 单头文件的模块化源码（含 `src/05_tuning.h` 运行期自适应层）与生成/校验脚本。 |
| `config/myriad_thresholds.h` | 算法切换阈值集中配置（编译期默认值；运行期可由同名环境变量覆盖）。 |
| `tools/calibrate_thresholds.cpp`、`scripts/run_calibrate.ps1` | 独立阈值标定程序与运行脚本（本机结果见 `benchmarks/results/thresholds_calibration_20261227.*`）。 |
| `.github/workflows/ci.yml` | GitHub Actions CI：Linux GCC/Clang、ASan+UBSan、Windows MinGW、ARM64（阻断作业，含 NEON 对拍与微基准），以及强制后端/阈值覆盖矩阵；macOS 作业独立在 `macos-ci.yml`（best-effort）。 |
| `myriad_cuda.cu` | 可选的 CUDA 乘法后端（`extern "C"` 接口），默认不编译、不启用；含设备能力探测（`myriad_cuda_caps`）。 |
| `extensions/` | opt-in 扩展后端：`common/myriad_gpu_backend.h`（统一 C ABI）、`opencl/`、`hip/`、`sycl/`、`metal/`、`isa_jit/{isa,jit,ir}/`，默认不编译不启用；详见 [extensions/README.md](extensions/README.md)。 |
| `docs/API.md` | 主要类型、函数、宏开关与异常行为说明。 |
| `docs/BENCHMARKS.md` | 全部最新本机基准数据、口径、原始数据路径与未达标项。 |
| `docs/EVIDENCE.md` | 可复现实验证据索引：FAIL→修复→回归链、长测终态汇总、旧 FAIL 种子回归、文件 SHA-256 与复现命令（明确区分实验代码、入库原始日志、外部摘要与未做项）。 |
| `tests/logs/evidence_20261229/` | 2026-12-29 长测与回归原始日志（`myriad.h` 测试时 SHA-256 `fa0443e6…` / `b59744b`）。 |
| `tests/`、`tests/logs/` | 功能/对拍/分派与 GPU 选择器测试源码及最近一次运行日志（含 `test_dispatch.cpp`、`test_profiles.cpp`、`gpu_selector_test.cpp`、`test_gpu_multivendor.cpp`、`test_ext_isa_jit.cpp`、`test_opencl_backend.cpp`、`gpu_stress.cpp`、`gpu_transition_test.cpp`、`test_regressions.cpp`、`test_fuzz_regressions.cpp`、`test_fuzz_regressions_b.cpp`、`test_bigfloat_review.cpp`、`test_neon_arm64.cpp`、`soak_24h.cpp`、`test_24h.cpp`）。 |
| `benchmarks/`、`benchmarks/results/` | 基准源码、原始日志与整理后的 CSV。 |
| `examples/quickstart.cpp` | 展示 `BigInt` / `BigRat` / `BigFloat` 的最小示例。 |
| 归档原型（不在本分支） | 11 个早期独立原型与实验模块（汇编、HAL、并行、平台适配、IR/ISA/JIT、生成器、硬件模型、DSL 等）已从主分支移除；其冻结快照仅保留在本地 `archive/prototypes` 分支（尚未推送公开远端，公开仓库不存在该分支）。本分支不再包含这些目录，也未逐项重新验证这些目录中的测试。 |
| `LICENSE` | MIT 许可证。 |

## 已知限制与未达标项

- 个人实验项目，未做长期生产级稳定性验证；CI 已配置 Linux GCC/Clang、ASan+UBSan、Windows MinGW、ARM64（阻断）与独立的 macOS best-effort 作业，最新通过情况以仓库 Actions 页为准，本机主要在 Windows x64（MinGW g++ 16.2 / Zig clang 22）上验证。早期原型模块已从主分支移除，冻结快照仅保留在本地 `archive/prototypes` 分支（未推送公开远端），其开发阶段记录以本地归档为准。
- 单核 `divmod`、`egcd`、`modinv`、`toBase36` 仍慢于 GMP 超过 20%；中档 125–1298 limb 乘法/平方探针噪声较大，部分点差距明显，只作量级参考。
- 线程池仅 `divmod` / `fac` / `parseBase36` 有实测收益，其余项目多数退化或无收益。
- `BigFloat` 不提供 NaN / Infinity 特殊值；除零、非法格式和指数越界会抛出标准异常；结果精度取两操作数 `prec` 的较大值，舍入为“恰好一半时远离零”。
- GPU 后端只覆盖乘法/平方；2 万位单次延迟不赢单核 GMP，批量吞吐偏弱；历史 2 次间歇对拍不一致（原始失败日志未留存）已按同签名复现并修复：legacy 回退路径在 NTT 长度切换后重建旋转因子表时，可分页 H2D 拷贝未与计算流同步，改为流内拷贝 + 流同步，并补充回归测试（见上）；外部评审提到的多上下文 cooperative grid 并发、pbar 超时诊断等仍属未做专项实验的边界项。
- 运行期自适应目前限于：x86-64 指令集选择、单线程自动关闭并行分派、线程池上限跟随硬件并发，以及集中阈值/环境变量覆盖；没有自动基准搜索。ARM64 已有 NEON 加/减/xor/移位内核（add/sub 微基准约 1.15×/1.44×，xor/移位基本持平），NEON 乘法核未实现，其余运算仍走标量 C++ 路径。
- 其他 GPU 厂商/型号未实测；CUDA 后端只覆盖 NVIDIA 且仍是唯一在真机验证过的生产 GPU 后端。多厂商扩展（`extensions/`）已提供 OpenCL/HIP/SYCL/Metal 的 opt-in 源码与统一 ABI/选择器，但 **HIP/SYCL/Metal 仅静态检查或主机桩语法检查（未编译、未真机验证）**；OpenCL 仅通过 PoCL CPU 逻辑验证，另在 2026-12-29 本机长测中以 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 在 RTX 5060 上实际运行（日志标记 unverified，caps 字段仍为 0，未升级为 verified）；四者 `verified=0`、默认构建不启用，选择器默认回退 CPU（仅 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 可显式放开）。GJ-ISA/JIT/IR 作为 opt-in 扩展已接入，其中 JIT 引擎/VM 包装/NTT 蝶形因实测更慢/不划算已回退，不接入生产分派。自动分流门限默认值来自 RTX 5060 上的经验值，其他卡建议用 `MYRIAD_CUDA_MIN_LIMBS` 等环境变量实测调优；`MulBatch` 目前按首批操作数估算计划。
- GMP 对照基线未达样本目标：冻结基线每项仅 39–46 个合格样本（目标 ≥300）；2026-12-27 晚补采 pilot（30 轮）仅 12/30 达 `cpu_frac ≥ 0.97`，未追加样本（`benchmarks/results/gmp_baseline/ADDENDUM_20261227.md`）。2026-12-28 用当前头补跑 300 轮 × 23 项（6,900 样本，`VERIFY 23 OK / 0 FAIL`），但冻结规则下每项**接受样本 0**（233 轮被 `cpu_frac` 剔除、67 轮因哨兵阈值被剔除，绑核 12 疑似 E 核）；仅得到未过冻结过滤的描述性 raw 中位：`pow_3e300k` 约 655×，`parseDec`/`toDec`/`toBase36`/`parseBase36`/`sqrt`/`divmod` 约 4.5–7.3× 需优先复核（详见 `docs/BENCHMARKS.md` 第 10 节与 `benchmarks/results/gmp_baseline_300/`）。所有“本机测出”的对比数字只代表当前机器与当前环境下的观测值，不代表普遍结论。
- 长时间差分 soak（24h 对压）本地未完成：历史上云主机留存 12 份旧 soak 日志均无 `SOAK_END`（死亡点集中在多线程阶段 626.9–765.5 s，根因未唯一确定）；按用户要求本地已停止重复启动并由用户云主机执行 24h soak，**本仓库没有 24h 通过记录**。新增的 `tests/test_24h.cpp` 提供边界定向 + 随机不变量 24H 套件：本分支已有 4h49m31s 连续 `RESULT=PASS`（152,215,657 checks，含扩展/GPU 计数）、两个旧 FAIL 种子回归通过（见 [docs/EVIDENCE.md](docs/EVIDENCE.md)），但尚无连续 24h 实跑通过记录；云上四站 16 路摘要（785,822,591 次迭代 / 10,424,022,825 次自检，约 21h45m、无终态 RESULT）属未入库外部摘要，仅作线索。CI 仅覆盖 ASan+UBSan，无 TSan（BigFloat 并发读修复用 8 线程压测验收）；MSVC 原生、macOS 原生、32 位、大端、RVV 未实测；ARM64 仅有 NEON 微基准，无完整性能基准。AVX-512：本机 i5-12600KF 无 AVX-512，云主机实测为 AMD EPYC 7Y83（Zen3，无 AVX-512 flags），故 AVX-512 仍只编译未真机执行；CPU 分档机制 `MYRIAD_PROFILE=auto|legacy|avx512|generic` 已合入 main（`avx512`/`generic` 档当前继承 legacy 数值并标未实测）。

## 许可证

[MIT](LICENSE)