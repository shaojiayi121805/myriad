# `benchmarks/results/` 数据说明

本目录保存发布时仓库内可提供的最新基准原始日志、整理 CSV 和基线样本。

## 文件清单

| 文件 | 说明 |
|---|---|
| `cpu_serial_vs_gmp.log` / `.csv` | 单核单线程 10 项对比 GMP 6.2.1，4 轮中位 |
| `cpu_parallel_vs_gmp.log` / `.csv` | 默认线程池 10 项对比单线程 GMP，`.csv` 额外给出并行加速比 |
| `mid_size_mul_sqr_probe.log` / `.csv` | 125–1298 limb 的 MUL/SQR 探针（`PROBE_TOTAL|fail=0`，噪声大） |
| `bigfloat_step05a_ab.log` / `.csv` | BigFloat `step04 -> step05a` 加/乘/除 @ 精度 50/200，7 轮交替 |
| `parse_base36_ab.log` | 36 进制解析/输出 3 项 7 轮 A/B |
| `gpu_single_call.csv`、`gpu_batch.csv`、`gpu_final_report.md` | RTX 5060 单次延迟、批量吞吐与最终 GPU 报告摘录 |
| `gpu_stress_20261227.log` | GPU 压力测试 11 轮留存汇总（脱敏；每轮 1921 对拍 `fail=0`；历史 2 次间歇不一致与未测项说明） |
| `gmp_baseline/` | GMP 冻结基线的汇总与逐样本原始 CSV（样本不足，仅为初步基线） |
| `gmp_baseline/ADDENDUM_20261227.md` | 2026-12-27 补采 pilot 说明：30 轮仅 12/30 达 `cpu_frac ≥ 0.97`，合格轮相对冻结基线加权几何均值 ×1.142，未追加样本，冻结 CSV 未改 |
| `thresholds_calibration_20261227.log` / `.csv` | `tools/calibrate_thresholds.cpp` 本机 i5-12600KF 标定输出（人读表 / CSV） |
| `thresholds_probe_20261227.log` | 同次标定探针原始记录 |

## 已知问题与数据来源备注

1. **串行/并行日志首行标签**：`cpu_serial_vs_gmp.log` 与 `cpu_parallel_vs_gmp.log` 首行均由旧版 `bench_final.cpp` 硬编码为 `threads=1|GJBIN_DISABLE_PAR=1`（改名前旧宏名，对应现在的 `MYRIAD_DISABLE_PAR`），不代表并行日志的真实构建。源码已修正为按编译宏输出 `parallel=off(...)` / `parallel=on(...)`；归档原始日志保持原样。并行日志实际来自未定义 `MYRIAD_DISABLE_PAR` 的默认线程池构建。
2. **BigFloat A/B 日志**：逐轮 stdout 所在临时目录在后续清理中丢失；仓库中的 `bigfloat_step05a_ab.log` 是按当轮终端实测汇总落盘的记录，文件内已注明。
3. **GPU 数据**：`gpu_single_call.csv` 与 `gpu_batch.csv` 由最终 GPU 报告整理；完整环境、未测项与限制见 `gpu_final_report.md`。`gpu_stress_20261227.log` 为 2026-12-27 压力测试（`tests/gpu_stress.cpp`）留存 11 轮的脱敏汇总，原始逐轮输出未入库；历史 2 次间歇对拍不一致（`n=32768`，多 1 个 limb）未复现、根因未定位，不写为已修复。仅本机 RTX 5060 实测。
4. **阈值标定数据**：`thresholds_calibration_20261227.*` 来自本机 i5-12600KF 的独立标定运行，默认值写入 `config/myriad_thresholds.h`；运行期可用同名环境变量覆盖，不宣称对其他 CPU 最优。
5. **版本对应**：单核/并行/中档探针来自默认二进制内核最新记录，BigFloat A/B 来自大数优化分支最新记录；统一主头文件（`myriad.h`，由 `scripts/build_single_header.py` 生成）已重跑功能测试与新增分派/选择器测试，但未重跑全部性能基准。详见仓库 `docs/BENCHMARKS.md`。

## 整理 CSV 的生成方式

- `cpu_serial_vs_gmp.csv`：解析 `cpu_serial_vs_gmp.log` 中的 `ITEM|` 行，取 `native_us`、`gmp_us`、`native_ratio`。
- `cpu_parallel_vs_gmp.csv`：解析并行日志的 `ITEM|` 行，并用同批单核日志的 `native_us` 计算 `parallel_speedup = 单核 / 并行`（保留 3 位小数）。
- `mid_size_mul_sqr_probe.csv`：直接解析 `PROBE|` 行中的 `nat`、`gmp`、`med`、`best`。
- `bigfloat_step05a.csv`：解析 `bigfloat_step05a_ab.log` 的 6 行数据。
- `gpu_single_call.csv` / `gpu_batch.csv`：按 `gpu_final_report.md` 中表格逐项录入。