# Myriad 阈值盘点表（thresholds inventory）

- 源文件：`myriad.h`（worktree 分支 `agent/thresholds`，基线 head `8fcb838`）
- 生成日期：2026-12-27
- 配套机器可读清单：`config/thresholds_inventory.json`
- 单位约定：`limb` = 内部 64 位 limb；`chunks`/`log2 chunks` 见用途；`decimal-digit` = 十进制有效位。
- 证据来源：
  - `measured`：源码注释明示在某机器（多为 i5-12600KF）或某次 microbench 实测；
  - `conservative`：注释标注待验/保守估计；
  - `unknown`：注释未注明来源，按保守默认保留。
- 可测性：`indirect` = 公开接口只能测到整体代价曲线，无法在不改源码的情况下隔离单条路径；`no` = 依赖线程/GPU/内部实现，本机无法隔离测量。

> 本阶段不修改 `myriad.h`；下表行号用于后续把集中头接入拆分后的 `src/` 模块。

## 一、乘法 / 平方路径切换阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| GJ_NTT_THRESHOLD | 224 | 187 | GJ_ 旧命名空间 NTT 路由下限 | limb | indirect | unknown |
| MYRIAD_KARA_THRESH | 48 | 16899 | 普通乘法 Karatsuba 递归下限 | limb | indirect | unknown |
| MYRIAD_SQR_KARA_THRESH | 56 | 16915 | 平方 Karatsuba 递归下限 | limb | indirect | unknown |
| MYRIAD_TOOM_THRESH | 384 | 16888 | Toom-3 切换阈值 | limb | indirect | unknown |
| MYRIAD_TOOM_MUL_THRESH | 560 | 16896 | Toom-3 均衡乘上界（`toom3EqWins`） | limb | indirect | unknown |
| MYRIAD_TOOM4_THRESH | 1000000000 | 16893 | Toom-4 启用阈值；默认极大值即禁用 | limb | no | measured（7 路拆分在目标机慢于 Toom-3，需手动覆盖开启） |
| MYRIAD_KPAR_MIN | 112 | 16902 | Karatsuba 并行拆分下限 | limb | no | unknown |
| MYRIAD_KPAR_MAX | 220 | 16905 | Karatsuba 并行拆分上限 | limb | no | unknown |
| MYRIAD_NTT_THRESH | 2048 | 16921 | NTT 路由下限；达到后由代价模型决定是否走 NTT | limb | indirect | measured（2026-12-24 microbench：1024 以下 NTT 劣于 Toom/Kara） |
| MYRIAD_FFT_THRESH | 960 | 16930 | AVX2 double-FFT 路由下限 | limb | indirect | measured（i5-12600KF 绑核、`MYRIAD_DISABLE_PAR=1`，8192 点带 ~1000 limb 起 FFT 胜出） |
| MYRIAD_FFT_MAX_N | 262144 | 16935 | FFT 计划最大 N（17-bit 数字精确性上界） | fft-point | no | measured（最坏系数 <2^51，已对 GMP 验证；正确性边界，非性能阈值） |
| GJ_MPN_KARA_TH | 24 | 4022 | `namespace GJ_MPN` 模乘 Karatsuba 阈值（源码内名 `KARA_TH`） | limb | no | unknown |

## 二、除法阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| GJ_BZ_THRESHOLD | 2000 | 3403 | Burnikel-Ziegler 除法门限 | limb | indirect | unknown |
| GJ_BZ_BASE | 32 | 3406 | BZ 基（参数，非切换阈值） | base | no | unknown |
| MYRIAD_BZ_BASE | 131 | 21731 | `namespace gjdiv` 分治除法 BZ 基 | base | no | unknown |
| GJ_DIVNEWTON_MIN | 2000 | 3562 | Newton 迭代除法最小规模 | limb | indirect | unknown |
| MYRIAD_DIV_DC_MIN | 48 | 21523 | 分治除法最小规模 | limb | indirect | unknown |

## 三、GCD / 扩展 GCD 阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| MYRIAD_EGCD_HALF_STOP | 192 | 24200 | 半 GCD 递归停止规模 | limb | no | unknown |
| MYRIAD_EGCD_HALF_MIN | 2300 | 24203 | 半 GCD 加速启用下限 | limb | no | unknown |
| MYRIAD_EGCD_HALF_NUM | 52 | 24650 | 半 GCD 缩减目标分子（/DEN） | ratio | no | unknown |
| MYRIAD_EGCD_HALF_DEN | 100 | 24653 | 半 GCD 缩减目标分母 | ratio | no | unknown |
| MYRIAD_HGCD_BASE | 192 | 24905 | hgcd 基数 / 停止规模 | limb | no | unknown |
| MYRIAD_HGCD_ONE_STEP_MIN | 1950 | 24908 | 单步 hgcd 启用下限 | limb | no | measured（40k 规模调优，缩减到 ~0.75n 后接固定 Lehmer 尾） |
| MYRIAD_HGCD_FIXED_SWITCH | 2190 | 25088 | 固定 Lehmer 尾切换点；25090/25112/25126/25130 等处仍有 `2190` 内联字面量待替换 | limb | no | measured |
| MYRIAD_HGCD_ONE_NUM | 3 | 25096 | 单步缩减目标分子（/DEN，~0.75n） | ratio | no | measured |
| MYRIAD_HGCD_ONE_DEN | 4 | 25097 | 单步缩减目标分母 | ratio | no | measured |
| MYRIAD_HGCD_TARGET_NUM | 54 | 25135 | hgcd 主循环缩减目标分子（/DEN） | ratio | no | measured |
| MYRIAD_HGCD_TARGET_DEN | 100 | 25138 | hgcd 主循环缩减目标分母 | ratio | no | measured |
| MYRIAD_GCD_FIXED_MAX | 4380 | 25162 | GCD 固定尾部分派上界 | limb | no | measured |

## 四、并行阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| MYRIAD_PAR_MIN | 200 | 17390 | 通用并行下限 | limb | no | unknown |
| MYRIAD_PAR_MAX | 1500 | 17393 | 通用并行上限 | limb | no | unknown |
| MYRIAD_PARSE_PAR_MIN_K | 10 | 22591 | 字符串解析并行下限（k：2^k 个 19 位块） | log2 chunks | no | unknown |
| MYRIAD_DEC_PAR_MIN | 160 | 22769 | 十进制格式化并行下限 | chunks | no | unknown |
| GJDEC_PAR_THRESHOLD | 200000 | 739 | `gjdecParThreshold()` 运行期静态变量；十进制加减并行阈值，运行期可经函数调整，非编译期宏 | limb | no | unknown |

## 五、解析 / 格式化叶阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| MYRIAD_PARSE_LEAF | 6 | 22596 | 解析递归叶阈值（k） | log2 chunks | indirect | unknown |
| MYRIAD_DEC_LEAF | 20 | 22766 | 格式化递归叶阈值 | chunks | indirect | unknown |
| DEC_REC_MIN_CHUNKS | 3 | 22775 | 格式化递归下限 `chunks <= 3`（当前为内联数字，未提宏） | chunks | no | unknown |

## 六、SIMD 后端分派阈值（u64 limbs）

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| MYRIAD_SSE2_MIN | 64 | 8861 | SSE2 加/减下限 | limb | no | measured（SSE2 加/减慢于 Win64 asm 标量，仅强制 sse2 或通用标量路径启用） |
| MYRIAD_AVX2_MIN | 1024 | 8862 | AVX2 加/减下限 | limb | no | measured（n<=512 与标量往返，n>=1024 起稳定胜出） |
| MYRIAD_AVX512_MIN | 256 | 8863 | AVX512 加/减下限 | limb | no | conservative（未在真实 AVX512 机实测，待验，保守阈值） |
| MYRIAD_XOR_SSE2_MIN | 32 | 8864 | SSE2 xor 下限 | limb | no | unknown |
| MYRIAD_XOR_AVX1_MIN | 32 | 8865 | AVX1 xor 下限 | limb | no | unknown |
| MYRIAD_XOR_AVX2_MIN | 64 | 8866 | AVX2 xor 下限 | limb | no | unknown |
| MYRIAD_XOR_AVX512_MIN | 64 | 8867 | AVX512 xor 下限 | limb | no | conservative |
| MYRIAD_SHIFT_SSE2_MIN | 64 | 8868 | SSE2 移位下限 | limb | no | unknown |
| MYRIAD_SHIFT_AVX2_MIN | 1024 | 8869 | AVX2 移位下限 | limb | no | unknown |
| MYRIAD_SHIFT_AVX512_MIN | 256 | 8870 | AVX512 移位下限 | limb | no | conservative |

## 七、GPU / CUDA 阈值

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| GJ_CUDA_MIN_LIMBS | 4096 | 199 | 旧 GJ 命名空间 GPU 乘法下限 | limb | no | unknown |
| GJ_CUDA_BATCH_MAX | 32 | 202 | 旧 GJ 命名空间批量接口分批上限 | count | no | unknown |
| MYRIAD_CUDA_MIN_LIMBS | 16384 | 8448 | GPU 乘法下限 | limb | no | unknown |
| MYRIAD_CUDA_BATCH_MAX | 32 | 8451 | 批量接口分批上限 | count | no | unknown |

## 八、BigFloat 十进制分块快路径门限

| 建议宏名 | 当前默认值 | 行号 | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|
| MYRIAD_BFDEC_PREC_MAX | 200 | 39297 | 快路径 prec 上限（另见 39316/39351/39392） | decimal-digit | indirect | unknown |
| MYRIAD_BFDEC_DIV_PREC_MAX | 120 | 39404 | 快路径除法 prec 上限 | decimal-digit | indirect | unknown |
| MYRIAD_BFDEC_EXP_DIFF_MAX | 420 | 39357 | 快路径允许的指数差上界 | decimal-exponent | no | unknown |
| MYRIAD_BFDEC_DC_MAX | 56 | 38877 | 固定容量 10^8 块数（容量边界，非性能阈值） | chunk | no | unknown |

## 九、容量 / 正确性边界（本阶段不集中，仅备查）

| 宏名 | 当前默认值 | 行号 | 说明 |
|---|---:|---:|---|
| GJ_CAP_DIGITS | 19327352823 | 158 | 精度容量上限 |
| GJ_INPUT_CAP | 19327352823 | 161 | 输入容量上限 |
| GJ_RESULT_CAP | 19327352823 | 164 | 结果容量上限 |
| GJ_HARD_MAX_LIMBS | 0x3fffffff | 582 | `checkCap` 硬上限 |
| GJ_NTT_CACHE_LIMIT | 16777216 | 192 | NTT 缓存规模上限 |
| GJ_MAX_NTT_LOG | 27 | 1041 | NTT 最大长度对数 |
| GJ_SPLIT_CHUNK_LIMBS | (1 << 22) | 1670 | 分块乘法 chunk 大小 |
| GJ_CPU_THREADS | 0 | 1054 | 线程池线程数上限，0=自动 |
| kFftBits | 17 | 19536 | FFT 数字位宽 |

## 十、代价模型系数（非离散阈值，标定参数，记录备查）

| 位置 | 行号 | 取值 | 说明 |
|---|---:|---|---|
| nttCostUs | 18974 | 7.3e-4 | NTT 变换阶段 us/点·log2 系数（i5-12600KF 标定） |
| nttCostUs | 18975 | 0.0075 | CRT 还原阶段 us/need 项系数 |
| nttCostUs | 18981 | 0.62 | 并行因子中位估计（非 DISABLE_PAR 时） |
| nttCostUs | 18989 | 1.05e-3 / 0.585 / 0.9 | Toom/Kara 对比项系数（平方 ×0.9） |
| fftWins（sqr） | 20392 | 40/80/290/620/1600/5700 us | 平方 FFT 分档实测表 |
| fftWins（general） | 20398 | 100/180/320/760/2300/5600 us | 通用 FFT 分档实测表 |
| fftWins | 20405 | 1.35e-3 / 0.585 / 1.35 | Toom/Kara 对比项系数（不等长 ×1.35） |
| binMulGcd | 24486 | 82/160/330/760/2300 us | GCD 专用 FFT 分档表 |

## 十一、其他派生 / 功能参数（不集中，记录备查）

| 位置 | 行号 | 取值 | 说明 |
|---|---:|---|---|
| smallTrialPrimes（GJ_） | 4782 | LIM=2000 | 试除小素数筛法上限 |
| smallTrialPrimes（BigFloat 段） | 35897 | LIM=5000 | 试除小素数筛法上限 |
| NextPrime | 4900 | c<2001 | 小候选直接 Miller-Rabin 分支 |
| NextPrime | 4905 | B=256 | 筛窗口大小 |
| Fac | 5328 | LEAF_LIMBS=128 | 阶乘分块叶大小 |
| Comb | 5452 | LEAF_LIMBS=32 | 组合数分块叶大小 |
| GJ_NTT | 1849 | BP=4096 | NTT 旋转因子批处理块大小 |
| toom3EqWins | 18182 | 150..190 | 嵌入式 Toom-3 胜区间（实测注释） |
| toom3EqWins | 18183 | 300..380 | 嵌入式 Toom-3 胜区间（实测注释） |
| binMulGcd | 24478 | nb>=900 | GCD 专用 FFT 门限（内联字面量） |
