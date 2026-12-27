# myriad.h 阈值接入映射（行号 → 集中宏）

> **现状**：集中头已接入单头生成流程（`scripts/build_single_header.py` 内联），
> `src/` 模块中的重复 `#ifndef/#define` 阈值块已删除，调用点改为
> `::myriad::tuning::<accessor>()`（`src/05_tuning.h`，支持同名环境变量运行期覆盖）。
> 本文原先基于基线 head `8fcb838` 的行号已漂移，**仅保留作历史映射表，以符号 / 用途为准**；
> 其中“后续阶段执行”字样为当时计划，现已执行。

## 一、接入方式（后续阶段执行）

1. 在 `src/` 模块首个阈值被使用之前包含集中头：
   `#include "myriad_thresholds.h"`（路径随模块 include 配置调整）。
2. 删除 `myriad.h`（及拆分后对应模块）中重复的 `#ifndef X / #define X 默认 / #endif` 块，
   引用处直接使用集中宏；集中头的 `#ifndef` 仍允许 `-DX=value` 编译期覆盖。
3. 下表“内联字面量”类条目，当前是裸数字，接入时先提为宏再替换。
4. 行为不变性校验：默认配置（不覆盖任何宏）下，集中头默认值与被删旧值逐一相等；
   可用 `tools/calibrate_thresholds.cpp --emit-defaults` 与本表默认值比对。
5. 运行期不做自动测量；配置只在编译期/手动覆盖时确定。

## 二、已具名宏的映射（myriad.h → 集中头）

| myriad.h 行号 | 现有宏 | 集中宏（myriad_thresholds.h） | 默认值 | 备注 |
|---:|---|---|---:|---|
| 187 | GJ_NTT_THRESHOLD | GJ_NTT_THRESHOLD | 224 | 旧 GJ 命名空间 |
| 199 | GJ_CUDA_MIN_LIMBS | GJ_CUDA_MIN_LIMBS | 4096 | GPU |
| 202 | GJ_CUDA_BATCH_MAX | GJ_CUDA_BATCH_MAX | 32 | GPU |
| 3403 | GJ_BZ_THRESHOLD | GJ_BZ_THRESHOLD | 2000 | 除法 |
| 3406 | GJ_BZ_BASE | GJ_BZ_BASE | 32 | 除法参数 |
| 3562 | GJ_DIVNEWTON_MIN | GJ_DIVNEWTON_MIN | 2000 | 除法 |
| 4022 | KARA_TH（namespace GJ_MPN） | GJ_MPN_KARA_TH | 24 | 接入时注意保留命名空间限定 |
| 16888 | MYRIAD_TOOM_THRESH | MYRIAD_TOOM_THRESH | 384 | 乘法 |
| 16893 | MYRIAD_TOOM4_THRESH | MYRIAD_TOOM4_THRESH | 1000000000 | 默认禁用 |
| 16896 | MYRIAD_TOOM_MUL_THRESH | MYRIAD_TOOM_MUL_THRESH | 560 | 乘法 |
| 16899 | MYRIAD_KARA_THRESH | MYRIAD_KARA_THRESH | 48 | 乘法 |
| 16902 | MYRIAD_KPAR_MIN | MYRIAD_KPAR_MIN | 112 | 并行 |
| 16905 | MYRIAD_KPAR_MAX | MYRIAD_KPAR_MAX | 220 | 并行 |
| 16915 | MYRIAD_SQR_KARA_THRESH | MYRIAD_SQR_KARA_THRESH | 56 | 平方 |
| 16921 | MYRIAD_NTT_THRESH | MYRIAD_NTT_THRESH | 2048 | 乘法 |
| 16930 | MYRIAD_FFT_THRESH | MYRIAD_FFT_THRESH | 960 | 乘法 |
| 16935 | MYRIAD_FFT_MAX_N | MYRIAD_FFT_MAX_N | 262144 | 正确性边界 |
| 17390 | MYRIAD_PAR_MIN | MYRIAD_PAR_MIN | 200 | 并行 |
| 17393 | MYRIAD_PAR_MAX | MYRIAD_PAR_MAX | 1500 | 并行 |
| 21523 | MYRIAD_DIV_DC_MIN | MYRIAD_DIV_DC_MIN | 48 | 除法 |
| 21731 | MYRIAD_BZ_BASE | MYRIAD_BZ_BASE | 131 | 除法参数 |
| 22591 | MYRIAD_PARSE_PAR_MIN_K | MYRIAD_PARSE_PAR_MIN_K | 10 | 并行 |
| 22596 | MYRIAD_PARSE_LEAF | MYRIAD_PARSE_LEAF | 6 | 解析 |
| 22766 | MYRIAD_DEC_LEAF | MYRIAD_DEC_LEAF | 20 | 格式化 |
| 22769 | MYRIAD_DEC_PAR_MIN | MYRIAD_DEC_PAR_MIN | 160 | 并行 |
| 24200 | MYRIAD_EGCD_HALF_STOP | MYRIAD_EGCD_HALF_STOP | 192 | GCD |
| 24203 | MYRIAD_EGCD_HALF_MIN | MYRIAD_EGCD_HALF_MIN | 2300 | GCD |
| 24650 | MYRIAD_EGCD_HALF_NUM | MYRIAD_EGCD_HALF_NUM | 52 | GCD 比例 |
| 24653 | MYRIAD_EGCD_HALF_DEN | MYRIAD_EGCD_HALF_DEN | 100 | GCD 比例 |
| 24905 | MYRIAD_HGCD_BASE | MYRIAD_HGCD_BASE | 192 | GCD |
| 24908 | MYRIAD_HGCD_ONE_STEP_MIN | MYRIAD_HGCD_ONE_STEP_MIN | 1950 | GCD |
| 25088 | MYRIAD_HGCD_FIXED_SWITCH | MYRIAD_HGCD_FIXED_SWITCH | 2190 | GCD |
| 25096 | MYRIAD_HGCD_ONE_NUM | MYRIAD_HGCD_ONE_NUM | 3 | GCD 比例 |
| 25097 | MYRIAD_HGCD_ONE_DEN | MYRIAD_HGCD_ONE_DEN | 4 | GCD 比例 |
| 25135 | MYRIAD_HGCD_TARGET_NUM | MYRIAD_HGCD_TARGET_NUM | 54 | GCD 比例 |
| 25138 | MYRIAD_HGCD_TARGET_DEN | MYRIAD_HGCD_TARGET_DEN | 100 | GCD 比例 |
| 25162 | MYRIAD_GCD_FIXED_MAX | MYRIAD_GCD_FIXED_MAX | 4380 | GCD |
| 8448 | MYRIAD_CUDA_MIN_LIMBS | MYRIAD_CUDA_MIN_LIMBS | 16384 | GPU |
| 8451 | MYRIAD_CUDA_BATCH_MAX | MYRIAD_CUDA_BATCH_MAX | 32 | GPU |
| 8861 | MYRIAD_SSE2_MIN（static const） | MYRIAD_SSE2_MIN | 64 | SIMD |
| 8862 | MYRIAD_AVX2_MIN（static const） | MYRIAD_AVX2_MIN | 1024 | SIMD |
| 8863 | MYRIAD_AVX512_MIN（static const） | MYRIAD_AVX512_MIN | 256 | SIMD |
| 8864 | MYRIAD_XOR_SSE2_MIN（static const） | MYRIAD_XOR_SSE2_MIN | 32 | SIMD |
| 8865 | MYRIAD_XOR_AVX1_MIN（static const） | MYRIAD_XOR_AVX1_MIN | 32 | SIMD |
| 8866 | MYRIAD_XOR_AVX2_MIN（static const） | MYRIAD_XOR_AVX2_MIN | 64 | SIMD |
| 8867 | MYRIAD_XOR_AVX512_MIN（static const） | MYRIAD_XOR_AVX512_MIN | 64 | SIMD |
| 8868 | MYRIAD_SHIFT_SSE2_MIN（static const） | MYRIAD_SHIFT_SSE2_MIN | 64 | SIMD |
| 8869 | MYRIAD_SHIFT_AVX2_MIN（static const） | MYRIAD_SHIFT_AVX2_MIN | 1024 | SIMD |
| 8870 | MYRIAD_SHIFT_AVX512_MIN（static const） | MYRIAD_SHIFT_AVX512_MIN | 256 | SIMD |

## 三、内联字面量 → 提宏映射（接入时先提为宏）

| myriad.h 行号 | 裸数字 / 表达式 | 集中宏 | 默认值 | 备注 |
|---:|---|---|---:|---|
| 22775 | `chunks <= 3` | DEC_REC_MIN_CHUNKS | 3 | 格式化递归下限 |
| 25090 | `asize <= 2190` | MYRIAD_HGCD_FIXED_SWITCH | 2190 | 与 25088 同一阈值，替换内联字面量 |
| 25112 | `asize <= 2190 && bsize <= 2190` | MYRIAD_HGCD_FIXED_SWITCH | 2190 | 同上 |
| 25126 | `na.d.size() <= 2190 && nb.d.size() <= 2190` | MYRIAD_HGCD_FIXED_SWITCH | 2190 | 同上 |
| 25130 | `a.d.size() <= MYRIAD_HGCD_FIXED_SWITCH` | MYRIAD_HGCD_FIXED_SWITCH | 2190 | 已用宏，核对一致 |
| 24478 | `nb >= 900` | （待提宏，GCD 专用 FFT 门限） | 900 | 清单记为 auxiliary；本阶段未纳入集中头 |
| 39297 / 39316 / 39351 / 39392 | `prec > 200` / `prec > 200` | MYRIAD_BFDEC_PREC_MAX | 200 | BigFloat 快路径 |
| 39404 | `p > 120` | MYRIAD_BFDEC_DIV_PREC_MAX | 120 | BigFloat 快路径除法 |
| 39357 | `diff > 420` | MYRIAD_BFDEC_EXP_DIFF_MAX | 420 | BigFloat 快路径指数差 |
| 38877 | `DC_MAX = 56` | MYRIAD_BFDEC_DC_MAX | 56 | BigFloat 固定容量 |

## 四、不纳入集中编译期宏的项

| 位置 | 现状 | 处理 |
|---|---|---|
| 739 `gjdecParThreshold()` | 运行期静态变量，可经函数调整 | 保留运行期可调；集中头不提供编译期默认覆盖，仅在清单登记默认 200000 |
| 158/161/164/582/192/1041/1670/1054/19536 | 容量上限 / 正确性边界 | 本阶段不集中，见 inventory 第九节 |
| 18974–20405 / 24486 | 代价模型系数与分档表 | 标定参数，本阶段不集中，见 inventory 第十节 |
| 4782/35897/4900/4905/5328/5452/1849/18182/18183 | 派生 / 功能参数 | 不集中，见 inventory 第十一节 |
