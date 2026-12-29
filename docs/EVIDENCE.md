# 可复现实验证据（2026-12-29）

本文件把“已经跑过并有原始日志留存的测试”集中到仓库内，方便外部读者直接核对。
本仓库仍是个人实验项目（见 [README](../README.md)）；下列结果只代表记录的机器、编译选项与种子，不代表其他环境或普遍结论。

## 结论先行（诚实边界）

- **本仓库目前没有一次连续 24 小时的 `RESULT=PASS` 记录。** `tests/test_24h.cpp` 支持 `--hours 24`，但还没有完整跑满 24h 的通过记录；本文件不会把短时测试写成 24h 通过。
- 本分支（`agent/ext-backends`，commit **`b59744b`**）已有的最长连续 PASS 记录为 **4h49m31s（`--seconds 17371`）**：`RESULT=PASS`、`fail=0`、`iterations=9,732,690`、`checks=152,215,657`，CUDA / OpenCL（unverified）/ ISA / JIT / 并行 / 6 个 SIMD 后端均有实际计数且失败数为 0。
- 作为缺陷回归，两个曾在旧版触发 `rand.egcd_bezout` / `rand.gcd_divides` FAIL 的种子已在本分支复跑越过旧触发迭代号，均为 `RESULT=PASS`、`fail=0`（见下文）。

### 被测文件指纹

| 文件 | SHA-256 |
|---|---|
| `myriad.h`（本分支 `b59744b`，1,094,952 字节） | `fa0443e60a1797a2e5c1ac929dfb2bfda7bd3b6e57172928fb42466bd19c07e1` |
| `tests/test_24h.cpp`（本分支 `b59744b`） | `a0dda217e63fa3272126696e8c3e63aaf57846abe6d15c307c9ce321d5e606c5` |

## 1. 原始日志索引（均已入库）

全部位于 [`tests/logs/evidence_20261229/`](../tests/logs/evidence_20261229/)，哈希见 [`EVIDENCE_20261229.sha256`](EVIDENCE_20261229.sha256)。

| 文件 | 内容 | 结果 |
|---|---|---|
| `test_24h_longrun_v4_b59744b_stdout.log` | 2026-12-29 17:10:28–22:00:00，`--seconds 17371 --progress-sec 60 --seed 2026122901 --cuda --parallel --backends auto,scalar,sse2,avx1,avx2,avx512 --ext-backends opencl,isa,jit`，环境 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` | `RESULT=PASS`，`fail=0`，152,215,657 checks |
| `seed_regression_0x517cc1b727220a95.log` | 本分支 `b59744b`，`--seconds 240 --progress-sec 60 --seed 0x517cc1b727220a95` + 同长测扩展参数 | `RESULT=PASS`，`fail=0`，`iterations=130,385`（> 旧版触发点 99,151） |
| `seed_regression_0x9e3779b97f4a7c15.log` | 本分支 `b59744b`，`--seconds 1100 --progress-sec 60 --seed 0x9e3779b97f4a7c15` + 同长测扩展参数 | `RESULT=PASS`，`fail=0`，`iterations=495,837`（> 旧版触发点 405,785） |
| `smoke_6s_after_egcd_budget_fix.log` | `b59744b` 修复后 6 秒全扩展+GPU smoke（`--seconds 6`） | `RESULT=PASS`，`fail=0`，checks=36,145；CUDA/并行/6 SIMD/OpenCL/ISA/JIT 全计数 |
| `release_smoke_default_6s.log` | 发布目录 `D:\Myriad_20261228` 合并本分支头文件后的默认 CPU 6 秒编译冒烟 | `RESULT=PASS`，`fail=0`（无扩展路径，详见日志） |
| `release_smoke_cuda_6s.log` | 发布目录 `D:\Myriad_20261228` 合并本分支头文件后的 CUDA + `--parallel` + 6 SIMD 6 秒编译冒烟 | `RESULT=PASS`，`fail=0`，`iterations=300`，`cuda_kernel_ops=346`，`cuda_fail=0` |

> 注：`seed_regression_0x9e3779b97f4a7c15.log` 之前另做过几次未越过旧触发点的短跑（分别到 294,244、389,056 等次迭代，`fail=0`），均低于 405,785，故不计入“越过旧触发点”的判据；最终以本文件所列 1100 s 完整回归日志（`iterations=495,837`）为准。

## 2. 长测 v4 终态汇总（原始日志末尾 printSummary）

```
RESULT=PASS
checks=152215657
fail=0
seed=0x0000000078c42e95
iterations=9732690
elapsed_s=17371.096
requested_s=17371.000
boundary_iters=3406442
threshold_iters=1459904
random_iters=4866344
boundary_ratio=0.350000
boundary_target=0.350000
threshold_ratio=0.150000
threshold_target=0.150000
ext_ops=21898687
ext_fallbacks=3649770
cuda_checks=10949321
cuda_fail=0
cuda_kernel_ops=7299639
cuda_warp_tail_ops=2433184
cuda_shared_boundary_ops=1216590
cuda_capacity_boundaries=2433178
cuda_batch_boundaries=5
cuda_batch_ops=1216592
cuda_fastpath_switches=1216592
cuda_minlimb_boundaries=1216591
cuda_selector_fallbacks=1216594
parallel_checks=9732691
parallel_fail=0
backend_checks=6
backend_fail=0
ext_backend_checks=2433176
ext_backend_fail=0
ext_backend_ops=2433172
```

要点：

- `ext_fallbacks / ext_ops = 3,649,770 / 21,898,687 ≈ 16.67%`；`boundary_iters + threshold_iters + random_iters = 9,732,690 = iterations`。
- 扩展后端启用证据（日志开头）：`EXT_BACKEND_ACTIVE=opencl (usable: NVIDIA GeForce RTX 5060 (unverified))`、`EXT_BACKEND_ACTIVE=isa (GJ-ISA reference VM (opt-in extension))`、`EXT_BACKEND_ACTIVE=jit (GJ-JIT template engine supported on this host)`。
- CUDA：`CUDA_RESULT=PASS checks=44 fail=0 kernel_ops=122`（启动阶段），主循环累计 `cuda_checks=10949321, cuda_fail=0, cuda_kernel_ops=7299639`。
- 并行：`PARALLEL_BEGIN threads=16 max_threads=16 ... backend=avx2`，`parallel_checks=9732691, parallel_fail=0`。
- 6 个 SIMD 后端：`auto→avx2`、`scalar`、`sse2`、`avx1`、`avx2`、`avx512→avx2`，每个子进程 `BACKEND_RESULT=PASS checks=157 fail=0`，`backend_checks=6, backend_fail=0`（本机无 AVX-512，按设计回退 avx2）。

## 3. FAIL → 修复 → 回归链

| # | 失败/停滞现场 | 提交 | 修复要点 | 回归证据 |
|---|---|---|---|---|
| 1 | v1（旧分支 `076c3d8`）：`FAIL\|iter=427133\|rand.egcd_bezout`（aa 2119 limbs / bb 2302 limbs，`RESULT=FAIL fail=1`） | `ac6da54` `fix(gcd): detect negative half-GCD results before truncating matrix apply` | `binHalfGcdT` 路径产生负半 GCD 结果时先判定符号，避免截断成正补码；重生成 `myriad.h` | 32 例 GCD 压力 `fail=0`；`test_regressions` 668 项通过；5 秒全扩展 smoke PASS |
| 2 | v2（`ac6da54`）：无 PROGRESS 输出（计时器初值使用开机秒数） | `db2eacd` `fix(24h): initialise progress timer to elapsed-zero so PROGRESS logs print` | `tests/test_24h.cpp` 的 `last_progress` 初值改为 `0.0` | 8 秒烟测正常输出 PROGRESS |
| 3 | v3（`db2eacd`）：稳定运行至 `iter=29,940,379, elapsed_s=48,603.668, fail=0` 后，stdout 自 16:54:53 起 754 秒无更新；gdb 显示主线程 `egcdHalf→binHalfGcdT` 约 190 层递归、WS 3.2 GB | `b59744b` `fix(gcd): bound half-GCD recursion depth and total calls` | 给 `binHalfGcdT` 增加递归树共享 `callBudget`（默认上限 1024 次），深度上限收紧到 40；命中上限按 bail 逻辑返回单位矩阵，调用方校验未缩小则退回普通欧几里得步 | 见下：6 秒全扩展 smoke、v4 4h49m 长测、两个旧 FAIL 种子回归 |

### 旧版云端 FAIL 种子的本地回归（在本分支 `b59744b`）

- `0x517cc1b727220a95`：旧版记录在 `iter=99151` 触发 `rand.gcd_divides` 与 `rand.egcd_bezout`（约 14.7 万位 / 9.1 万位输入）。本分支 240 s 回归：`RESULT=PASS`、`fail=0`、`iterations=130,385`、`checks=2,040,721`（日志 `seed_regression_0x517cc1b727220a95.log`）。
- `0x9e3779b97f4a7c15`：旧版记录在 `iter=405785` 触发 `rand.egcd_bezout`（约 9.5 万位 / 14.1 万位输入）。本分支 1100 s 回归：`RESULT=PASS`、`fail=0`、`iterations=495,837`（越过旧触发点 405,785）、`checks=7,756,436`、`elapsed_s=1100.000`（日志 `seed_regression_0x9e3779b97f4a7c15.log`）。

> 说明：这两个触发点引自本地留存的旧版云端测试记录；本次是在修复后的本分支上用相同种子与相同迭代序列复跑，确认越过该迭代号仍 `fail=0`。未在本机重新编译旧版代码来复现旧 FAIL。

## 4. 复现命令

本机环境：Windows x64，Intel i5-12600KF，NVIDIA GeForce RTX 5060（CUDA 驱动 621.47，OpenCL 运行时可用），MinGW g++ 16.2.0。以下命令在仓库根目录执行（CUDA 需另链接 `myriad_cuda`，占位符按本机路径替换）：

```powershell
# 全扩展 + GPU + 并行 + 6 SIMD 构建（Windows MinGW 示例）
g++ -O2 -std=c++11 -DMYRIAD_ENABLE_CUDA=1 -DMYRIAD_ENABLE_OPENCL=1 -DMYRIAD_24H_ENABLE_ISA_JIT=1 `
    -I . tests/test_24h.cpp extensions/opencl/myriad_opencl.cpp myriad_cuda.dll -o test_24h
$env:MYRIAD_GPU_ALLOW_UNVERIFIED = "1"
.\test_24h --seconds 17371 --progress-sec 60 --seed 2026122901 --cuda --parallel `
    --backends auto,scalar,sse2,avx1,avx2,avx512 --ext-backends opencl,isa,jit

# 两个旧 FAIL 种子回归（短窗口）
.\test_24h --seconds 240 --progress-sec 60 --seed 0x517cc1b727220a95 --cuda --parallel `
    --backends auto,scalar,sse2,avx1,avx2,avx512 --ext-backends opencl,isa,jit
.\test_24h --seconds 1100 --progress-sec 60 --seed 0x9e3779b97f4a7c15 --cuda --parallel `
    --backends auto,scalar,sse2,avx1,avx2,avx512 --ext-backends opencl,isa,jit

# 纯 CPU 默认构建（无 GPU/扩展依赖）
g++ -O2 -std=c++11 -I . tests/test_24h.cpp -o test_24h
.\test_24h --seconds 6 --seed 0x24c0ffee20261228
```

核对方式：检查 stdout 末尾 `RESULT=PASS`、`fail=0`，以及 `cuda_fail=0`、`parallel_fail=0`、`backend_fail=0`、`ext_backend_fail=0` 与对应 `*_ops`/`*_checks` 非零。

## 5. 外部/未入库摘要（仅作线索，不作为本仓库可独立复核证据）

- **四站云端 16 路并行 soak**（据本地 2026-12-29 交付说明，原始云日志未入库）：00:45 起至 22:30:42 约 21h45m，16/16 在线、4/4 站点可达、当前运行 `fail=0`；累计 785,822,591 次迭代 / 10,424,022,825 次自检（分站迭代：205,112,562 / 187,558,654 / 190,223,585 / 202,927,790）。未产生 `RESULT=` 终态，属于外部部署摘要，不能替代本仓库 24h 记录。
- **云主机 run3（fix2 版）**：`RESULT=INTERRUPTED`（用户要求停止），attempt=2 运行 15,302.320 s、iterations=7,433,770、checks=98,605,900、fail=0；未满 24h，纯 CPU 路径（ext/CUDA/并行计数为 0），同样不是 24h PASS。
- **未运行路径**：HIP / SYCL / Metal 本机无工具链或硬件，未运行；OpenCL 在本机以 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 运行且 `Gpu::Backends()` 的 caps 字段为 0（已知精度问题，未修）；AVX-512 本机无硬件，按设计回退 avx2。

## 6. 证据强度分级（阅读时请按此判断）

1. **入库原始日志**（本文件第 1 节）：可在仓库内复核文本与哈希，最强。
2. **入库摘要与复现命令**（第 2–4 节）：与原始日志一致，但可重新运行的范围受本机硬件限制。
3. **外部摘要**（第 5 节）：只有本地记录、无仓库内原始日志，仅作线索。
4. **未做/未验项**：24h 连续完整运行、HIP/SYCL/Metal、AVX-512 真机、OpenCL 正式（verified）路径等，均不宣称已通过。