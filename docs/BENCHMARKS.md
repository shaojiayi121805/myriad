# 基准与测试数据

本文件汇总发布前可取得的**最新实测数据**。除特别说明外，所有数字均为**本机测出**，不是理论估算，也不是其他机器的通用结论。

## 0. 口径、环境与重要限制

### 0.1 测试环境

- **CPU 基准**：Intel Core i5-12600KF，Windows x64，MinGW-w64 g++ 16.2.0，GMP 6.2.1。
  - 单核构建参数：`-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1`。
  - 线程池构建：省略 `-DMYRIAD_DISABLE_PAR=1`；下表数据测试时使用 16 个逻辑线程（当时代码上限硬编码为 16）。当前代码默认线程池上限为 `min(硬件并发, 64)`，可用 `MYRIAD_MAX_THREADS` / `MYRIAD_THREADS` 限制；本次未在 32/64 核机器上重测线程池性能。
- **GPU 基准**：NVIDIA GeForce RTX 5060，8123 MiB 显存，计算能力 12.0（`sm_120`），30 SM；驱动 621.47；CUDA Toolkit 13.4.92；MSVC 14.44 主机编译器搭配 g++ 16.2.0 调用方。后端为 `myriad_cuda.cu` 的 3 素数 NTT + Garner CRT 实现，未使用 Tensor Core、INT8 或 FP16。
- **数据版本**：单核、线程池、中档探针数据来自发布前默认二进制内核的最新记录；BigFloat A/B 数据来自本轮性能优化分支（基线 main `25887f8`）在候选统一头 `myriad.h` 上重新执行的 7 轮交替实测，见 `bigfloat_perf_ab_20261227.log` / `.csv`。此前 `step04 -> step05a` 的记录保留在 `bigfloat_step05a_ab.log` 作为历史数据。除 BigFloat 外，**尚未在最新统一头上重跑全部性能基准**；这些数据代表“各改动最新实测”，不能当作统一头在完全相同构建下的逐项复跑结果。

### 0.2 读表约定

- 比值均为“本库 / GMP”；**小于 1 表示本库更快**，大于 1 表示本库更慢。
- `µs` 为微秒，`ms` 为毫秒。
- 不同表或不同轮次之间，GMP 的绝对耗时存在正常波动，不宜跨表直接比较绝对差。
- 原始日志与整理后的 CSV 均在 `benchmarks/results/`，路径见 §7。

### 0.3 关于原始日志的两点说明

1. `cpu_serial_vs_gmp.log` 与 `cpu_parallel_vs_gmp.log` 首行原来由旧版基准程序硬编码为 `threads=1|GJBIN_DISABLE_PAR=1`（这是改名前旧宏名的历史记录，对应现在的 `MYRIAD_DISABLE_PAR`）。`bench_final.cpp` 已修正为按实际编译宏输出 `parallel=...`；但**已归档的原始日志未改写**。其中并行日志实际来自未定义 `MYRIAD_DISABLE_PAR` 的线程池构建（与同环境并行结果一致）。
2. `bigfloat_step05a_ab.log` 的逐轮原始 stdout 所在临时目录在后续清理中丢失；仓库中该文件是按当轮终端输出汇总落盘的记录，已注明这一点。

## 1. CPU 单核单线程对比 GMP 6.2.1

来源：`benchmarks/results/cpu_serial_vs_gmp.log`（整理 CSV：`cpu_serial_vs_gmp.csv`）。4 轮交替基准的中位数，`native_us` 为本库，`gmp_us` 为 GMP。

| 负载 | 本库 µs | GMP µs | 本库 / GMP |
|---|---:|---:|---:|
| `mul_20k` | 69.14775 | 83.00475 | 0.8331 |
| `sqr_20k` | 41.88500 | 42.58500 | 0.9836 |
| `mul_100k` | 612.31000 | 581.90500 | 1.0523 |
| `sqr_100k` | 384.00375 | 348.92375 | 1.1005 |
| `divmod_100k_50k` | 829.16000 | 638.70750 | 1.2982 |
| `egcd_20k` | 2170.13500 | 1665.26250 | 1.3032 |
| `modinv_20k` | 1869.39000 | 1450.86250 | 1.2885 |
| `fac_100000` | 5525.20000 | 4821.33334 | 1.1460 |
| `toBase36_20k` | 235.96375 | 171.27050 | 1.3777 |
| `parseBase36_20k` | 117.08975 | 100.21300 | 1.1684 |

**结论**：

- 仅 `mul_20k`、`sqr_20k`、`mul_100k`、`sqr_100k` 基本与 GMP 同级或略快（0.833×–1.100×）。
- `divmod_100k_50k`、`egcd_20k`、`modinv_20k`、`toBase36_20k` 仍慢于 GMP 超过 20%，属于未达标项。
- `parseBase36_20k` 本轮为 1.168×，但历史波动较大；最新单独 A/B（§5）显示 130.57 → 119.37 µs（-8.6%，5/7 轮胜），不记为稳定达标。

## 2. CPU 线程池对比单线程 GMP

来源：`benchmarks/results/cpu_parallel_vs_gmp.log`（整理 CSV：`cpu_parallel_vs_gmp.csv`）。并行列为线程池版本的 `native_us`；`parallel_speedup = 单核中位 / 并行中位`（来自同一批日志）。

| 负载 | 并行 µs | GMP µs | 并行 / GMP | 并行加速 |
|---|---:|---:|---:|---:|
| `mul_20k` | 76.97625 | 76.25000 | 1.0095 | 0.898× |
| `sqr_20k` | 47.82650 | 41.79350 | 1.1444 | 0.876× |
| `mul_100k` | 600.33750 | 595.82750 | 1.0076 | 1.020× |
| `sqr_100k` | 405.30500 | 338.96600 | 1.1957 | 0.947× |
| `divmod_100k_50k` | 461.60168 | 726.73000 | 0.6352 | 1.796× |
| `egcd_20k` | 2056.85004 | 1750.05250 | 1.1753 | 1.055× |
| `modinv_20k` | 1983.79750 | 1574.14250 | 1.2602 | 0.942× |
| `fac_100000` | 4767.41664 | 5007.91667 | 0.9520 | 1.159× |
| `toBase36_20k` | 256.73300 | 189.47925 | 1.3549 | 0.919× |
| `parseBase36_20k` | 91.57334 | 91.95500 | 0.9958 | 1.279× |

**结论**：

- 线程池只在 `divmod_100k_50k`（1.80× 加速，0.635× GMP）、`fac_100000`（1.16×，0.952× GMP）、`parseBase36_20k`（1.28×，0.996× GMP）上有实测收益。
- 其余项目多数退化或无收益；小/中任务受调度与同步开销影响，不能假设“开了线程池就一定更快”。

## 3. 中档 125–1298 limb 乘法/平方探针

来源：`benchmarks/results/mid_size_mul_sqr_probe.log`（CSV：`mid_size_mul_sqr_probe.csv`）。日志注明 `PROBE_TOTAL|fail=0`；每点为单轮探针的 `nat`（本库 µs）、`gmp`（GMP µs）以及中位/最佳比值。**本轮噪声较大，仅作量级参考，不用于严格验收。**

### MUL

| limb 数 | 本库 µs | GMP µs | 中位比 | 最佳比 |
|---:|---:|---:|---:|---:|
| 125 | 4.180 | 4.415 | 0.947 | 0.786 |
| 249 | 20.007 | 14.670 | 1.364 | 0.797 |
| 325 | 13.631 | 13.923 | 0.979 | 1.012 |
| 497 | 58.068 | 30.664 | 1.894 | 1.406 |
| 520 | 57.928 | 29.884 | 1.938 | 1.188 |
| 649 | 69.330 | 90.984 | 0.762 | 0.930 |
| 993 | 195.207 | 127.480 | 1.531 | 1.573 |
| 1298 | 205.702 | 92.540 | 2.223 | 1.233 |

### SQR

| limb 数 | 本库 µs | GMP µs | 中位比 | 最佳比 |
|---:|---:|---:|---:|---:|
| 125 | 3.404 | 2.694 | 1.263 | 1.481 |
| 249 | 14.211 | 6.615 | 2.148 | 1.589 |
| 325 | 11.722 | 11.288 | 1.038 | 1.529 |
| 497 | 24.402 | 54.208 | 0.450 | 1.144 |
| 520 | 32.010 | 34.224 | 0.935 | 1.433 |
| 649 | 129.932 | 56.035 | 2.319 | 1.336 |
| 993 | 176.117 | 68.600 | 2.567 | 1.727 |
| 1298 | 117.250 | 57.920 | 2.024 | 1.825 |

**说明**：例如 `n=497` 的 SQR 中位比 0.450，而 `n=649` 为 2.319，波动极大；仓库文档统一以原始日志为准，不沿用旧报告中与该日志不一致的摘要数字。未达标项中明确包含“中档平方未达 ≤1.05–1.10×”。

## 4. BigFloat 精度 50 / 200 的 A/B

来源：`benchmarks/results/bigfloat_perf_ab_20261227.log`（CSV：`bigfloat_perf_ab_20261227.csv`），均为**本机测出**。固定口径 `-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1`，绑核 `GJ_CORE=6`，7 轮交替，每轮分别运行基线（main `25887f8`）与候选（本轮性能优化分支生成的 `myriad.h`）各一次，逐轮原始输出保存在日志中。测试期间机器有其他高负载任务，属于非独占环境，亚微秒级读数噪声较大。

| 负载 | 改造前 µs | 最新 µs | 变化 | GMP µs | 改造前 / GMP | 最新 / GMP | 胜轮 |
|---|---:|---:|---:|---:|---:|---:|---:|
| `fadd_50` | 0.0880 | 0.0548 | -37.7% | 0.01 | 6.09 | 3.79 | 5/7 |
| `fmul_50` | 0.1484 | 0.1507 | +1.5% | 0.02 | 8.53 | 8.66 | 3/7 |
| `fdiv_50` | 0.3286 | 0.3024 | -8.0% | 0.06 | 5.44 | 5.00 | 5/7 |
| `fadd_200` | 0.2333 | 0.1776 | -23.9% | 0.02 | 14.45 | 11.00 | 6/7 |
| `fmul_200` | 0.3658 | 0.3209 | -12.3% | 0.06 | 5.92 | 5.19 | 4/7 |
| `fdiv_200` | 1.3096 | 0.6732 | -48.6% | 0.15 | 8.66 | 4.45 | 7/7 |

**结论**：本轮收益最明确的是 200 位除法（中位 −48.6%，7/7 轮胜出）；其余项目除 `fmul_50` 外中位下降约 8%–38%。`fmul_50` 中位 +1.5%（3/7 胜），按持平/未验证处理，不据此宣称稳定加速。绝对值仍比 GMP 慢约 3.8–11 倍（耗时都在亚微秒到微秒级，比值对负载与计时噪声敏感）。

**本轮改动对应的正确性验证**（日志 `tests/logs/bigfloat_perf_20261227.log`）：

- `tests/test_bigtypes.cpp`：`checks=95 fails=0`。
- 同一差分驱动分别对基线 `25887f8` 与候选 `myriad.h` 编译，覆盖随机加、减、乘、除与固定边界矩阵（tie、进位链、近零抵消、大指数差等）；种子 7、99、12345 各 5000 组随机用例，输出逐行一致（共 15000 组随机 + 3 份固定边界）。

**历史记录**：此前 `step04 -> step05a` 的 7 轮记录见 `bigfloat_step05a_ab.log`，其基线更早（中位改善约 3.9%–13.4%），本文最新表已由本轮以 `25887f8` 为基线的重测取代；旧记录仍保留用于追溯。

## 5. 36 进制解析/输出最新 A/B

来源：`benchmarks/results/parse_base36_ab.log`。口径：`main 54C4 -> parse leaf5 AF00`，固定 `-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1`，绑核 `GJ_CPU_MASK=4`（CPU2），7 轮交替。

| 用例 | base 中位 µs | 候选中位 µs | 变化 | 候选胜轮 |
|---|---:|---:|---:|---:|
| `divmod_100k_50k` | 886.60 | 902.88 | +1.8% | 4/7 |
| `toBase36_20k` | 256.16 | 260.66 | +1.8% | 3/7 |
| `parseBase36_20k` | 130.57 | 119.37 | -8.6% | 5/7 |

说明：`divmod` / `toBase36` 的代码未改动，±2% 属噪声；`parse` 降幅 8.6%，但历史波动大，不记为稳定达标。

## 6. GPU（RTX 5060）单次延迟与批量吞吐

来源：`benchmarks/results/gpu_single_call.csv`、`gpu_batch.csv`、`gpu_final_report.md`（由最终 GPU 报告整理）。

### 6.1 单次调用完整延迟（含 H2D + kernel + D2H + 主机 CRT）

| 十进制位 | GPU ms | 单核 GMP ms | GMP / GPU | 结论 |
|---:|---:|---:|---:|---|
| 20,000 | 0.154 | 0.115 | 0.75× | GPU 不赢 |
| 50,000 | 0.165 | 0.419 | 2.54× | GPU 更快 |
| 100,000 | 0.197 | 0.899 | 4.56× | GPU 更快 |
| 200,000 | 0.483（串行基线 DLL） | 3.037 | 6.29× | GPU 更快 |

对照单核自研 CPU（同报告）：20k 0.146 ms、50k 0.667 ms、100k 1.756 ms、200k 5.543 ms；GPU 在 50k 起明显领先，20k 不赢。

### 6.2 批量吞吐（独立任务，50,000 位/任务）

| jobs | 改造前串行 GPU ms | 改造后并发 GPU ms | 并发 / 串行 | 单核 GMP ms | GPU 相对单核 GMP |
|---:|---:|---:|---:|---:|---:|
| 8 | 2.220 | 3.775 | 1.70（略慢） | 3.537 | 0.94×（略慢） |
| 16 | 4.306 | 6.017 | 1.40（略慢） | 7.245 | 1.20× |
| 32 | 7.946 | 8.311 | 1.05（持平） | 未测 | — |
| 64 | 19.198 | 19.408 | 1.01（持平） | 未测 | — |

**结论**：多流 + 多槽位上下文并发在本机单卡**没有带来批量提升**（8/16 反慢，32/64 持平）；批量相对单核 GMP 仅约 0.94–1.20×，是当前 GPU 后端的明显弱项。原因是快路径常驻 cooperative-grid kernel 占满整卡，跨流/跨上下文在驱动层分时串行。未用 FP32/INT8 TOPS 折算。

**2026-12-30 更新（GPU 阈值 / 批量优化后，RTX 5060 本机实测，原始日志见 `回复/GPU阈值批量优化_20261230/`）：**

- 阈值保持默认 `MYRIAD_CUDA_MIN_LIMBS=16384`（NTT u32 字桶；`n=16384` 覆盖等长操作数约 39k–79k 十进制位，20k 的 `n=8192` 桶低于阈值回退 CPU）；20k 位显式 `Gpu::Mul` 返回 false，由 CPU 回退并验证结果，不再把预期回退记为 FAIL。`gpu_bench`：`CORRECTNESS total=22 fail=0 fallback=2`。
- 单次完整延迟：20k `fallback_cpu`；50k GPU 0.120 ms / CPU 0.279 ms；100k GPU 0.144 ms / CPU 0.608 ms。fast kernel 局部 tile 由 4096 调到 1024，提高 `n>=4096` 的 cooperative grid 占块数；大尺寸探针 50k–300k 位 GPU 0.107–0.249 ms。
- 批量 8/16/32/64 × 50k（`Gpu::MulBatch`，整批只租一套上下文并按任务逐项判定阈值；原先每批新建宿主线程、多上下文争用和按首对操作数决定整批的方式已移除）：GPU 0.946 / 2.015 / 4.152 / 8.305 ms，CPU 2.141 / 4.387 / 9.211 / 16.494 ms，GPU 相对 CPU 2.26 / 2.18 / 2.22 / 1.99×；8→64 jobs 时间放大 8.78×，接近线性。批量输出 stride 由 `n+4` 改为实际最大 `la+lb`，避免零初始化数 MB 的填充区。

### 6.3 GPU 正确性、压力测试与自适应（仅本机 RTX 5060 实测）

- 正确性对拍：20k/50k/100k 位乘法与平方对拍 CPU 逐 limb 与 GMP；边缘 16 任务（30k/50k/70k 不等长混合、奇数任务平方）与批量主组 8/16/32/64 × 50,000 位均无 mismatch；各轮 `total=22 fail=0`。
- 压力测试：`tests/gpu_stress.cpp` 单轮 1921 对拍（CPU 逐 limb + GMP 双对拍，覆盖随机长度、边界、批量与混合长度）。本机留存 11 轮、共 21,131 对拍 `fail=0`，留存汇总见 `benchmarks/results/gpu_stress_20261227.log`（原始逐轮日志未入库）；每轮 `gpuErr≈55` 为小规模低于 GPU 阈值的预期 CPU 回退，由 CPU 兜底，不属于错误。
- **历史间歇失败：同签名复现并修复（历史 2 次原始失败日志未留存）**：压力测试与更早记录中曾间歇出现对拍不一致共 2 次（`n=32768`：3634×5191 得 8825 limb vs CPU 8824；5191 平方得 10382 vs 10381，`firstDiff=0`，CPU 与 GMP 双对拍均与 GPU 不一致）。本机排查在 legacy 回退路径按同签名复现：根因是切换 NTT 长度后重建旋转因子表时，对可分页内存的同步 `cudaMemcpy` 返回后设备端 DMA 未保证完成，随后在非阻塞流上启动的 kernel 可能读到旧表。修复：fast/legacy 建表统一改为本流 `cudaMemcpyAsync` + `cudaStreamSynchronize`，并补齐 H2D/D2H 错误路径流排空；新增 `tests/gpu_transition_test.cpp`。本机 RTX 5060 复测（本机测出）：legacy 回退路径 500 轮长度切换（1000 次对拍）+ 默认 fast 路径 500 轮长度切换（1000 次对拍）均 `fail=0 err=0`，见 `tests/logs/gpu_transition_local_20261227.log`。历史 2 次原始失败日志未留存，无法事后重放确认具体路径与触发比例，按“同签名缺陷已复现并修复”记录，不宣称逐次复现历史现场。另：外部评审“pbar 自旋读侧无 acquire 屏障”与当前源码不符（自旋后有 `__threadfence()`）；“`gpuErr=55` 含 near-capacity 真错误”与原始日志不符（55 条全为 small 低阈值回退）。
- 运行期自适应（`src/86_gpu_adaptive.h`）：`Gpu::Probe()` 经 `myriad_cuda_caps` 查询算力、SM 数、warpSize、显存、共享内存、协作启动能力，折算 `maxNttLog` 容量上限与 `fastPathOk` 门限；`Gpu::SelectPlan(caps, na, nb)` 为纯函数，按零操作数/溢出保护 → 可用 → 厂商 → 规模下限（`tuning::cudaMinLimbs()`）→ NTT 容量 → 快路径逐级判定。`Mul`/`MulBatch` 均按每个任务经 `SelectPlan` 把关；`MulBatch` 现按桶内逐项判定阈值，低于阈值的 20k 项走 CPU，50k/100k 项仍走 GPU，零操作数批量不再下发到选择器（原先 `na=nb=0` 会在 `2*(na+nb)-1` 发生 `size_t` 下溢）。
- 2026-12-30 回归：`gpu_selector_test` 19 checks / 0 fail；`gpu_stress` 单轮 1924 对拍 `fail=0`（含批量零操作数、混合长度混合阈值）；`gpu_transition_test` 50 轮 100 对拍 `fail=0 err=0`；`test_24h --cuda --seconds 3` PASS。
- 多厂商抽象：`namespace GpuVendor` 已列 NVIDIA_CUDA / AMD_ROCM / INTEL / APPLE / OTHER，但仅 NVIDIA CUDA 有真实实现；其余为占位枚举，`Probe()` 返回不可用，选择器一律回退 CPU。19 项离线选择器断言见 `tests/gpu_selector_test.cpp`（无 CUDA/GMP）。
- 未测：其他 GPU 厂商或型号；H2D/D2H 与 kernel 拆分计时；batched kernel / 一次上传多任务；多卡/MPS/MIG；旧 `gjcuda_*` 后端未实现。
- 只覆盖乘法/平方，不覆盖除法、GCD、进制转换等。

## 7. GMP 冻结基线（为什么不能当严格验收基准）

原始数据在 `benchmarks/results/gmp_baseline/`：

- `gmp_baseline_target.csv`、`raw_samples_target.csv`
- `gmp_baseline_small.csv`、`raw_samples_small.csv`

状态：

- 目标矩阵 23/23 项均有记录，但每项通过样本只有 **39–46 个**，目标是每项 **≥300**，**0/23 项达标**；样本 CV 约 6.1%–18%，状态标为“初步可用（高质层，样本 <300）”。
- 小矩阵 36 格，每格 41–46 个样本，CV 15%–36%。
- 发布前尝试补采 pilot：15 轮 `cpu_frac` 最小 0.843、中位 0.912、最大 0.948，达到 ≥0.97 门槛的轮数为 **0/15**，因此没有追加新的 finalhi 数据块，冻结基线保持不变。
- 2026-12-27 再次补采尝试（见 `benchmarks/results/gmp_baseline/ADDENDUM_20261227.md`）：30 轮 pilot 中仅 12/30 达到 `cpu_frac ≥ 0.97`（最小 0.927、中位 0.965、最大 0.998）；合格轮相对冻结基线的加权几何均值为 ×1.142（逐项 1.090–1.321），说明当前机器状态与冻结基线存在系统性偏移，故**未追加任何样本**，4 个冻结 CSV 未改动。结论：GMP 基线维持“降级口径”，见下。
- 哨兵指标 `sent_ns_min` 为 0.892 ns（冻结值 0.891 ns），对这类抢占/兄弟核干扰不敏感，不能用这些样本充数。

因此，本仓库所有与 GMP 的对比都应理解为**当前机器、当前样本规模下的初步观测**，不是严格统计验收结果。

## 8. 功能与对拍测试汇总（统一主头文件 `myriad.h`，由 `src/` 拼接生成）

统一主头文件（`myriad.h`，由 `scripts/build_single_header.py` 从 `src/` 与 `config/myriad_thresholds.h` 生成）在 g++ 16.2.0、`-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1` 下的实际运行结果，原始日志见 `tests/logs/unified_*.log` 与 `tests/logs/unified_summary.json`（发布初版在拆分前测得；拆分与自适应合并后于本机复测，见 `tests/logs/adaptive_dispatch_local_20261227.log`、`tests/logs/gpu_selector_local_20261227.log`）：

| 程序 | 结果 |
|---|---|
| `test_basic` | `all basic checks passed (15 checks)` |
| `test_bigtypes` | `checks=95 fails=0` |
| `test_dispatch` | 后端矩阵（auto/scalar/sse2/avx1/avx2/avx512）+ 阈值覆盖 + 单线程自适应全部通过 |
| `gpu_selector_test` | `checks=19 fail=0`（离线，无 CUDA/GMP；2026-12-30 新增零操作数/溢出用例） |
| `random_gmp_test` | `checks=14328 fails=0` |
| `verify_small` | `VERIFY_SMALL_TOTAL total=12 fail=0` |
| `verify_big` | `VERIFY_BIG total=68 fail=0` |
| `verify_fft` | `VERIFY_FFT_TOTAL total=78 fail=0` |
| `verify_radix` | `VERIFY_RADIX total=840 fail=0` |
| `gpu_stress`（本机 CUDA） | 11 轮 × 1921 = 21,131 对拍 `fail=0`；历史 2 次间歇不一致已同签名复现并修复（见 6.3） |
| `gpu_transition_test`（本机 CUDA） | legacy 500 轮 / 1000 对拍 `fail=0`；fast 500 轮 / 1000 对拍 `fail=0`（`tests/logs/gpu_transition_local_20261227.log`） |
| `test_regressions` | 9 checks pass（栈表正确性 + 素数幂 >u64 截断回归） |
| `test_fuzz_regressions` | `checks=24 failed=0`（素数判定/nextPrime、偶数模 powMod，无 GMP） |
| `test_fuzz_regressions_b` | 289 checks 全过（Karatsuba/Toom 乘法、divmod BZ arena、半 GCD、egcd/modInverse，需 GMP） |
| `test_bigfloat_review` | `checks=1724 fails=0`（含 8 线程并发读压测，需 GMP） |
| `test_profiles` | 分档解析通过（环境变量 / -D / 档位 / legacy 优先级） |
| `test_neon_arm64` | ARM64 CI runner 真机 `6936 checks 0 fail`；x86 上按预期 skip |

2026-12-28 合并本轮 6 类 fuzz BUG 修复、ARM NEON、CPU 分档、BigFloat 并发/边界修复与审计修复后的 main 全量回归（Windows x64，Zig/clang 22，日志 `tests/logs/merged_main_full_tests_20261228.log`）：上表全部程序 + 新增回归全部 `rc=0`，`test_dispatch` 后端矩阵（auto/scalar/sse2/avx1/avx2/avx512→回退 avx2/neon→回退 scalar）全通过，`ALL_OK=True`。

编译/构建冒烟：

- `examples/quickstart.cpp`：编译与运行通过，输出见 README。
- 默认并行构建 `tests/test_basic.cpp`：`all basic checks passed (15 checks)`。
- `-DGJ_DISABLE_WIN_ASM=1` 构建 `tests/test_basic.cpp`：`all basic checks passed (15 checks)`。
- 运行期自适应与后端矩阵（本机测出）：`tests/test_dispatch.cpp` 在 `MYRIAD_FORCE_BACKEND=auto/scalar/sse2/avx1/avx2/avx512` 下全部通过；本机 i5-12600KF 无 AVX-512，`avx512` 请求按设计回退到 `avx2`。CI 的强制后端矩阵验证的是分派/回退逻辑，不等于在对应硬件上的性能实测。
- 早期实验性十进制内核已从主分支删除；`-DGJ_DECIMAL_KERNEL=1` 的历史编译失败记录不再适用当前源码。

阈值标定（新增于本次发布，本机 i5-12600KF 实测）：`tools/calibrate_thresholds.cpp` 标定结果见 `benchmarks/results/thresholds_calibration_20261227.log` / `.csv`，探针细节见 `benchmarks/results/thresholds_probe_20261227.log`；运行时使用的默认值集中在 `config/myriad_thresholds.h`（`src/05_tuning.h` 提供 `myriad::tuning::*()` 访问并支持同名环境变量覆盖），不宣称对其他 CPU 最优。

历史记录（不计入本次可复现结果）：早期候选头曾记录 `boundary36` 130/130，但对应源码未找到，故不作为当前证据。

## 9. 原始数据索引

| 文件 | 说明 |
|---|---|
| `benchmarks/results/cpu_serial_vs_gmp.log` / `.csv` | 单核 10 项原始日志与整理表 |
| `benchmarks/results/cpu_parallel_vs_gmp.log` / `.csv` | 线程池 10 项原始日志与整理表（含并行加速） |
| `benchmarks/results/mid_size_mul_sqr_probe.log` / `.csv` | 中档 125–1298 limb MUL/SQR 探针 |
| `benchmarks/results/bigfloat_perf_ab_20261227.log` / `.csv` | BigFloat 6 项最新 7 轮 A/B（基线 main `25887f8`，含逐轮原始输出） |
| `benchmarks/results/bigfloat_step05a_ab.log` / `.csv` | BigFloat 此前 `step04 -> step05a` 的 7 轮历史记录 |
| `benchmarks/results/parse_base36_ab.log` | 进制转换 3 项 7 轮 A/B |
| `benchmarks/results/gpu_single_call.csv` | GPU 单次完整延迟 4 档 |
| `benchmarks/results/gpu_batch.csv` | GPU 批量吞吐 4 档 |
| `benchmarks/results/gpu_final_report.md` | GPU 最终报告摘录（环境、口径、未测项与风险） |
| `benchmarks/results/gpu_stress_20261227.log` | GPU 压力测试 11 轮留存汇总（脱敏；`fail=0`、2 次历史间歇不一致说明） |
| `benchmarks/results/gmp_baseline/*.csv` | GMP 冻结基线汇总与逐样本原始数据（未改动） |
| `benchmarks/results/gmp_baseline/ADDENDUM_20261227.md` | GMP 基线 2026-12-27 补采 pilot 说明（30 轮中 12/30 合格、×1.142、未追加样本） |
| `benchmarks/results/thresholds_calibration_20261227.log` / `.csv` | 阈值标定程序本机输出（人读表 / CSV） |
| `benchmarks/results/thresholds_probe_20261227.log` | 阈值标定探针原始记录 |
| `tests/logs/*.log`、`tests/logs/unified_summary.json` | 功能、对拍与统一头运行日志（含 `adaptive_dispatch_local_20261227.log`、`gpu_selector_local_20261227.log`、`gpu_transition_local_20261227.log`、`bigfloat_perf_20261227.log`、`merged_main_full_tests_20261228.log`、`bigfloat_review_20261227.log`、`fuzz_bugfix_AB_*.log`、`fuzz_bugfix_CDEF_*.log`） |
| `benchmarks/results/gmp_baseline_300/` | 300 轮我方基线评测原始日志、逐样本 CSV 与摘要（冻结规则接受 0；描述性 raw 中位见 `summary.csv` / `eval_ours_300.meta`） |
| `benchmarks/results/` 其余文件 | `bench_arm_neon` 真机输出（ARM64 CI）、`bigfloat_perf_ab_20261227.log/.csv`、`thresholds_*` 等，随对应报告给出 |

## 10. 未达标项与诚实结论

1. 单核 `divmod_100k_50k`、`egcd_20k`、`modinv_20k`、`toBase36_20k` 仍慢于 GMP 超过 20%；`parseBase36_20k` 波动大，不记为稳定达标；`fac_100000` 1.146× 处于边界。
2. 中档 125–1298 limb 探针噪声大，部分点倍率很高；中档平方未达“≤1.05–1.10×”目标。
3. 线程池仅 `divmod` / `fac` / `parse` 有实测收益，其余项目无收益或退化；没有新增并行代码合入，仅保留可复现的线程数开关。
4. BigFloat 本轮以 `25887f8` 为基线重测：200 位除法收益最明确（中位 −48.6%，7/7 轮胜出），其余项目除 `fmul_50` 外中位下降约 8%–38%；`fmul_50` 中位 +1.5%（3/7 胜）按持平/未验证处理。绝对值仍比 GMP 慢约 3.8–11 倍（非独占高负载环境，读数有噪声）。2026-12-27/28 对 BigFloat 的外部评审复核（Zig/clang，绑核 2，9 轮中位，GMP 6.2.1）：`fadd/fsub/fmul/fdiv_50` = 6.38/12.12/11.39/6.38×，`_200` = 11.09/90.26/5.88/4.97×（`fsub_200` 异常偏高，定位为缓存重建/抵消路径）；大精度除法 200/1000/2000/5000/20000 位 = 1.12/3.75/10.02/90.1/748 µs，高段近 O(p²)。并发读竞态与 `str()` 十万字符悬崖已修（对象内 `std::mutex` 保护十进制缓存；整数 exp>32、小数 k>200 回科学计数法），超越函数/可配置舍入/全局上下文未做（接口扩展）。
5. GPU 单次延迟在 5 万位起领先 GMP，但 2 万位不赢；批量吞吐是弱项（多流并发未提升）；压力测试留存 11 轮 21,131 对拍 `fail=0`；历史 2 次间歇对拍不一致（原始失败日志未留存）已按同签名复现并定位为旋转因子表重建时的 H2D 拷贝未与计算流同步，已修复并补充回归测试（见 6.3）；仅本机 RTX 5060 实测，其他 GPU 厂商仅为占位枚举。
6. GMP 冻结基线样本数未达目标（每项 39–46，目标 ≥300；2026-12-27 补采 pilot 仅 12/30 合格、偏差 ×1.14，未追加样本），只能视为初步基线。
7. 统一主头文件本次重跑了 BigFloat 的 6 项 A/B 与功能/差分测试；除 BigFloat 外的其它性能表仍来自合并前各改动的最新记录，未在最新统一头上重跑。
8. 阈值集中配置（54 项默认值）来自本机 i5-12600KF 的 AVX2 实测/既有经验值，并支持同名环境变量与 `MYRIAD_FORCE_BACKEND` 运行期覆盖；没有自动基准搜索，不宣称对其他 CPU 最优。ARM64 已合入 NEON 加/减/xor/移位内核（真机微基准 add 1551.7→1345.8 µs 约 1.15×、sub 1972.3→1374.0 µs 约 1.44×，xor/shl/shr 基本持平），NEON 乘法核未实现。CPU 分档 `MYRIAD_PROFILE=auto|legacy|avx512|generic` 已合入 main，`avx512`/`generic` 档当前继承 legacy 数值并标注未实测，默认阈值未改。
9. 差分 soak（24h 长时间对压）：历史 12 份旧日志均无 `SOAK_END`（死亡点集中在旧 soak 多线程阶段 626.9–765.5 s，根因未唯一确定）；按用户要求本地已停止重复启动，由用户云主机执行 24h soak，**仓库内无 24h 通过记录**；本机 60 秒冒烟 43,963 轮 / 5,231,597 次自检 `fail=0`（见 `tests/logs/`）。CI 仅覆盖 ASan+UBSan，无 TSan；MSVC 原生构建、macOS 原生、32 位、大端、RVV 均未实测；AVX-512：本机 i5-12600KF 无 AVX-512（分派回退 avx2），云主机实测为 AMD EPYC 7Y83（Zen3，无 AVX-512 flags），**AVX-512 仍只编译未真机执行**；早期“Xeon 8457C 具备 AVX-512”的记录与本轮实测不符，不再作为依据。
10. ≥300 样本基线（2026-12-28，当前头，300 轮 × 23 项 = 6,900 样本，`VERIFY 23 OK / 0 FAIL`，`benchmarks/results/gmp_baseline_300/`）：按冻结剔除规则每项**接受样本 0**——233 轮因 `cpu_frac` 被剔除（中位 0.955），67 轮因哨兵阈值被剔除（绑核 12 哨兵中位 1.671 ns > 阈值 1.069 ns，疑似 E 核/共享核）；未过冻结过滤的描述性 raw 中位（不当作达标依据）：`pow_3e300k` 约 655.8×，`parseDec`/`toDec`/`toBase36`/`parseBase36`/`sqrt`/`divmod` 约 4.5–7.3× 需优先复核，`gcd`/`parseHex`/`toHex` 接近或更快。是否换 P 核复跑待评审拍板。另：性能修好 A/B 两条线（BigFloat/mid-sqr、fac FFT 阈值、GPU 分流分析）均未保留改动（负结果，无可合入收益）。
## 11. BigFloat 大精度除法缩放（BF-DEF-08 补，2026-12-30）

- 改动：`divSigToPrecBF` 改为 **1 位十进制保护位 + 只求商**（`shift = p+1+db-da`，对 `Q=floor(A*10^shift/B)` 仅按 `drop=1/2` 比较末位与 5/50），不再计算精确余数与余数半值比较；商通过已有预倒数近似商除法 `gjdiv::divVecApprox`（`bzDivApprN`，guard limb 安全区间外自动回退精确 `divmod`）获得。
- 同时修复 `divVecApproxRaw` 的 guard limb 边界缺陷：当 `Qlow[0]` 落在 `[0,4096)` 或 `(2^64-4096, 2^64)` 时返回 false 回退精确除法。旧头在 `A=q*B-k`（小 guard）时会把近似商返回为 `floor(A/B)+1`（`tests/test_bigfloat_div_guard.cpp` 旧头 `checks=2594 fails=111`；新头 `checks=2539 fails=0`）。
- 单线程绑核 CPU6，min-of-7（`MYRIAD_DISABLE_PAR=1`，`probe_div_perf.cpp`，日志 `div_perf_before.log` / `div_perf_after.log`）：

| p | 改前公开除法 ns | 改后公开除法 ns | 改前 divSig ns | 改后 divSig ns | 改前缩放乘法 ns | 改后缩放乘法 ns |
|---:|---:|---:|---:|---:|---:|---:|
| 500 | 1432.5 | 985.0 | 1260.0 | 906.2 | 235.0 | 233.8 |
| 1000 | 2650.0 | 1874.0 | 2618.0 | 1828.0 | 560.0 | 560.0 |
| 2000 | 7496.0 | 5572.0 | 6888.0 | 5016.0 | 1728.0 | 1720.0 |
| 5000 | 32150.0 | 24800.0 | 32441.7 | 24425.0 | 9525.0 | 9525.0 |
| 10000 | 91233.3 | 74016.7 | 90900.0 | 76800.0 | 28333.3 | 29716.7 |
| 20000 | 247800.0 | 210333.3 | 246933.3 | 209300.0 | 61700.0 | 67666.7 |

- 结论：缩放乘法仍是最大单项（p=20000 约 67 µs，占公开除法约 32%）；本轮从除法侧取得约 1.16–1.45× 加速，p=20000 公开 `A/B` 247.8→210.3 µs（-15.1%），p=10000 91.2→74.0 µs（-18.9%），p=5000 32.2→24.8 µs（-22.9%）。未改默认阈值/接口；`divSigToPrec` 与 `roundSig` 未改。
- 口径补充：`probe_div_perf.cpp` 的 `scale_mul_ns` 列固定按 `p+2+db-da` 测缩放乘法（改前口径）；改后当前 `p+1` 口径的补充分层测量见 `logs/div_perf_after_layers.log`，p=20000 full 209033.3 ns / divSig 208433.3 ns / scale 67033.3 ns（32.1%），与下表缩放项一致，仍为最大单项。按上表精确比值，本轮公开除法加速为 1.18–1.45×（p=500 1.45× 至 p=20000 1.18×）。
