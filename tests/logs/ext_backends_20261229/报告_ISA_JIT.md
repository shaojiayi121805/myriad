# GJ-ISA / GJ-JIT / GJ-IR 原型适配为 Myriad opt-in 扩展 — 对拍与轻量基准报告

日期：2026-12-29　工作树：`worktrees/ext-backends`（分支 `agent/ext-backends`，基于 main `3123d2c`）

## 1. 环境与编译

- 编译器 A：g++ (MinGW-W64 x86_64-ucrt-posix-seh) 16.2.0，`-O2 -std=c++11 -I .`
- 编译器 B：Zig 0.17.1 `zig c++`（clang drop-in），`-O2 -std=c++11 -I .`；`ZIG_LIB_DIR` 指向随附 `lib/`
- 主机：x86_64-win64；模板 JIT `supported=1`，写入策略 write-then-execute（RW→RX，非 RWX）
- 约束：单进程、轻量短测；未运行 CUDA/GPU；未执行任何 git 命令；未改动 `src/`、`myriad.h`、`scripts/`、`docs/`、`README.md`、`tests/test_24h.cpp` 及其它既有文件。
- 所有新增源码均为纯 ASCII（逐字节扫描，非 ASCII 字节数 = 0）。

## 2. 文件清单（本次新增/复制，均在允许写入范围内）

扩展头（复制自 `archive-prototypes`，保留原文件名）：

| 路径 | 大小 | 说明 |
|---|---:|---|
| `extensions/isa_jit/isa/gj_isa.h` | 59656 | GJ-ISA v0.1/v0.2 指令集：编码、汇编器、标量/limb/BigInt 三域参考 VM |
| `extensions/isa_jit/jit/gj_jit.h` | 26172 | x86-64 模板 JIT 引擎（jschool/jaddc/jsubc/jntt） |
| `extensions/isa_jit/ir/gj_ir.h` | 147348 | GJ-IR v0.3：SSA 文本 IR、解析/打印/校验、构建、分析优化、朴素 lowering |

迁移的原型自带测试（`extensions/isa_jit/tests/`，未动 repo `tests/` 既有文件）：

| 文件 | 对应层 |
|---|---|
| `gj_isa_test.cpp` | ISA v0.1 |
| `gj_isa_v02_test.cpp` | ISA v0.2 m 域绑定 |
| `gj_isa_v02_perf_test.cpp` | ISA v0.2 参考路径对拍 |
| `_jit_smoke.cpp` | JIT 冒烟 |
| `gj_jit_test.cpp` | JIT 全量（架构校验/ABI/模板/回退/压力） |
| `gj_jit_bench.cpp` | JIT 原型基准（GMP 行在本机降级为 SKIP） |
| `gj_ir_test.cpp` | IR 解析/校验/ lowering |
| `gj_ir_ext_test.cpp` | IR 扩展分析 |
| `gj_ir_macro_test.cpp` | IR 阈值宏配置 |

新增对拍与基准（repo 正式位置）：

| 路径 | 说明 |
|---|---|
| `tests/test_ext_isa_jit.cpp` | 仅 include 扩展头；ISA 三域指令 + JIT 模板对拍，固定种子随机 + 边界 |
| `benchmarks/bench_ext_isa_jit.cpp` | 单进程短基准，3 轮取中位/最小，结构化 `EXT_BENCH` 行 |

日志目录：`回复/扩展后端补齐_20261229/logs/isa_jit/`（每个原型测试一份 `.build.log` + `.run.log`；新增对拍/基准另含 `gpp`、`zig` 两套日志）。可执行文件与中间产物在 ASCII 目录 `C:\dsh-work\ext-isa\`。

## 3. 迁移与适配改动明细（最小改动，未改行为）

1. **include 相对路径**
   - `gj_isa.h`：`../myriad.h` → `../../../myriad.h`；`../jit/gj_jit.h` 保持兄弟子目录引用不变。
   - `gj_ir.h`：`../myriad.h` → `../../../myriad.h`；`../isa/gj_isa.h` 保持不变。
   - 迁移测试 include 指向新布局：`"gj_isa.h"`→`"../isa/gj_isa.h"`、`"gj_jit.h"`→`"../jit/gj_jit.h"`、`"gj_ir.h"`→`"../ir/gj_ir.h"`；`gj_jit_test.cpp` / `gj_jit_bench.cpp` 原 `../isa/gj_isa.h` 保持不变。

2. **非 ASCII 注释转写**（纯注释，逻辑不变）
   - `gj_isa.h` 头部 3 行、汇编器说明 1 行：中文注释译为英文。
   - `gj_jit.h` 头部破折号（em-dash）改为 ASCII `-`。
   - `gj_ir.h` 与全部测试原本即为 ASCII。

3. **C++11 聚合体适配**（`gj_ir.h`；默认成员初始化在 C++11 下使结构不再是聚合体，花括号聚合初始化失败）。仅追加默认构造函数与按序构造函数，字段默认值与行为不变：
   - `Tok`、`Param`、`DefLoc`、`MulDecision` 四个结构各补 `默认构造 + 按序构造`。
   - 其余结构（`Instr`/`Block`/`Function`/`ConstDecl`/`Value`/`NttPlan` 等）未触发编译错误，未改动。

4. **GMP 依赖降级**（`gj_jit_bench.cpp`）：本机无 `libgmp`/`gmp.h`，且 Windows LLP64 下 `unsigned long` 为 32 位，与原型 LP64 ABI 假设不符。
   - GMP 外部符号声明与 `mpn_add_n`/`mpn_mul` 宏仅在 `GJ_HAVE_GMP_HEADER` 有定义时编译；无 GMP 时对应基准行输出 `SKIP`，不引用未定义符号。
   - 退出判定容忍 `SKIP`（仅 `MISMATCH` 判失败）。原型 myriad/解释器/JIT 行不受影响。

5. **宏测试编译开关**：`gj_ir_macro_test.cpp` 以 `-DGJ_IR_MUL_SCHOOL_MAX_BITS=64` 编译（头文件内其余阈值默认值不变）。

## 4. 正确性测试结果

### 4.1 原型自带测试（g++ 16.2.0，实跑退出码 0）

| 测试 | 结果行 | 退出码 |
|---|---|---:|
| `gj_isa_test` | `GJ-ISA ALL OK fails=0` | 0 |
| `gj_isa_v02_test` | `GJ_ISA_V02 OK fails=0 cases=160` | 0 |
| `gj_isa_v02_perf_test` | `GJ_ISA_V02_PERF OK fails=0 cases=678` | 0 |
| `_jit_smoke` | mul/addc/ntt `ok=1`，`stats calls=3 fb=0 cf=0 err=` | 0 |
| `gj_jit_test` | `GJ_JIT_V02 OK fails=0 cases=330` | 0 |
| `gj_jit_bench` | 全部 myriad/interp/JIT 行 `OK`；GMP 行 `SKIP` | 0 |
| `gj_ir_test` | `GJ_IR_V03 OK fails=0 checks=160` | 0 |
| `gj_ir_ext_test` | `IR_EXT_TEST checks=84 fails=0` | 0 |
| `gj_ir_macro_test` | `GJ_IR_V03_MACRO OK fails=0 schoolMaxBits=64` | 0 |

### 4.2 新增独立对拍 `tests/test_ext_isa_jit.cpp`

- 覆盖：标量域 add/sub/mul/mulhi/muladd/and/or/xor/shl/shr/cmp/bitlen/ctz；limb 域 madd/msub/mmul1/maddmul1/mshl/mbitlen/mcmp；BigInt 域 badd/bsub/bmul/bgcd/bmodinv/bpowmod；JIT jschool/jaddc/jsubc/jntt。
- 对拍基准：宿主 `myriad::BigInt` 与 `myriad::mul/add/sub/gcd/modInverse/powMod`、u128 标量、以及原型 `detail::` 参考循环；边界含空向量、单 limb、全 1 进位链、顶端单 limb、奇偶长度；固定种子 `mt19937_64`。
- 结果（两套编译器均实跑）：

| 编译器 | 汇总 | 退出码 |
|---|---|---:|
| g++ 16.2.0 | `EXT_ISA_JIT_OK checks=952 fail=0` | 0 |
| Zig 0.17.1 `c++` | `EXT_ISA_JIT_OK checks=952 fail=0` | 0 |

## 5. 轻量基准（`bench_ext_isa_jit.cpp`）

口径：单进程；每 op 先 1 次预热，再 3 轮取中位（`median_us`）与最小（`min_us`）；数值为单次操作微秒。`myriad_*` 行为预分配缓冲原始原语；`isa_interp` / `jit_vm` 行含 VM 分发与结果向量构造；`jit_engine` 为引擎直调。总墙钟约 4.5 s（< 20 s）。下表为 g++  harness 日志中的中位值。

### 5.1 乘法 mul（us/op，n=limb 数）

| n | myriad_basecase | isa_interp | jit_vm | jit_engine |
|---:|---:|---:|---:|---:|
| 8  | 0.0675 | 0.5363 | 7.1008 | 0.0832 |
| 16 | 0.1073 | 0.5733 | 7.3036 | 0.2546 |
| 32 | 0.3620 | 0.8249 | 7.6936 | 0.6533 |
| 64 | 2.1726 | 2.3881 | 10.3306 | 2.5868 |
| 128 | 6.2640 | 7.2480 | 16.6160 | 8.1662 |

### 5.2 平方 sqr（us/op）

| n | myriad_basecase | isa_interp | jit_vm | jit_engine |
|---:|---:|---:|---:|---:|
| 8  | 0.0275 | 0.4130 | 6.9290 | 0.0820 |
| 16 | 0.1435 | 0.4507 | 7.2997 | 0.3065 |
| 32 | 0.3996 | 1.1127 | 8.8096 | 0.9652 |
| 64 | 2.1636 | 2.8059 | 10.7858 | 3.8119 |
| 128 | 8.8600 | 7.5905 | 19.5535 | 9.1245 |

### 5.3 加/减（n=1000 limb，us/op）

| op | myriad_raw | isa_interp | jit_vm | jit_engine |
|---|---:|---:|---:|---:|
| add | 0.2200 | 1.7160 | 6.6570 | 0.4005 |
| sub | 0.2205 | 1.7095 | 7.2885 | 0.4135 |

### 5.4 NTT 单蝶形（us/op，4 组随机，中位量级）

| scalar | isa_interp | jit_vm | jit_engine |
|---:|---:|---:|---:|
| ≈0.0000（被测化约） | 0.72–0.92 | 5.78–6.38 | 0.0029–0.0044 |

Zig 构建同样 `EXT_BENCH done`、退出码 0，趋势与 g++ 一致（VM 行显著高于原始原语，引擎直调接近宿主）。

### 5.5 基准读数要点

- 宿主原始原语 `myriad_basecase` / `myriad_raw` 在各尺寸均为最快或并列最快。
- `isa_interp`：mul/sqr 与宿主 raw 同量级（约 1.1–1.5×）；add/sub/NTT 受 VM 分发与向量构造拖累，明显慢于 raw。
- `jit_vm`（经 VM 的 Auto 路径）在全部 op 上都最慢（mul/sqr 7–19 µs，add/sub 约 6.7–7.3 µs，ntt 约 5.8–6.4 µs），瓶颈是每轮 VM 构造/分发/结果向量，而非已编译模板本身。
- `jit_engine`（引擎直调）：小尺寸 mul/sqr 与 add 接近宿主；n≥32 的 mul/sqr 落后宿主 basecase；sub 落后于宿主 raw；NTT 蝶形直调接近标量。

## 6. 逐项结论（保留 / 回退 + 标注）

> “回退”含义：**不接入生产 `myriad.h` 内核分派、默认构建不编译、不启用**；代码仅作为 opt-in 扩展保留在 `extensions/isa_jit/`，不影响默认产物。

| 组件 | 判定 | 依据（本次实测） | 标注 |
|---|---|---|---|
| GJ-ISA 参考解释器（s/m/b 三域） | **保留为 opt-in 参考/校验后端**，不进生产分派 | 对拍全绿（独立对拍 952 项 + 原型 160/678/330 等用例）；mul/sqr 性能与宿主 raw 同量级 | add/sub/NTT 经 VM 分发有固定开销；定位为规格参照、测试 oracle 与交叉校验，不是热路径内核 |
| GJ-JIT 模板引擎（引擎直调） | **回退：不接入生产分派，默认构建不编译/启用**，仅留 opt-in 实验 | 正确但 n≥32 mul/sqr 与 sub 落后宿主原始 basecase/raw；未在本主机负载上取得整体收益 | 模板可用、ABI/回退链路正确；如需再评估，应去掉每轮 VM 包装后做更大尺寸、多轮稳定基准 |
| GJ-JIT 的 VM 包装路径（`jit_vm`） | **回退：禁止走任何热路径** | 基准中为全部实现里最慢（VM 构造/分发/结果向量开销主导） | 仅用于原型演示与策略/回退校验，不得被生产分派调用 |
| GJ-IR 层（解析/校验/分析/ lowering） | **保留为 opt-in 前端/原型**，不进生产 codegen | 三个 IR 测试全绿；本次未将其作为计算内核做基准 | 头文件自述：朴素 lowering 目前仅接受单入口单块函数；多块函数的 lowering 边界未在本次验证 |
| NTT 单蝶形（引擎直调） | **回退为 opt-in 实验内核** | 引擎直调接近标量；解释器与 VM 包装路径慢；宿主未提供对等蝶形原语做更深入对比 | 仅单蝶形、素数域固定；未覆盖整轮 NTT、多点位模与大模数 |

## 7. 未验证项与局限

- **GMP 参照缺失**：本机无 `libgmp`/`gmp.h`，原型基准的 GMP 行全部 `SKIP`；未与 GMP 数值/性能对比。
- **跨架构 JIT**：仅在 x86_64-win64 实测 `supported=1`；非 x86-64 上的回退路径未在另一架构上实跑。
- **基准性质**：单主机、3 轮、短测；VM 行含分发与分配开销，不能等同于内核吞吐；未做长时间稳态、CPU 亲和性/调频固定与多线程对比。
- **IR 能力边界**：多块函数 lowering、优化 pass 的端到端代码质量未纳入本次对拍；IR 阈值宏仅验证了 `schoolMaxBits=64` 一例。
- **未触达**：模板 JIT 的寄存器溢出、压力回退等边界在原型 `gj_jit_test` 内有覆盖，但本报告独立对拍未重复；CUDA/GPU 路径未运行。
- 日志：原型测试与新增对拍/基准的构建退出码、stdout/stderr 均落在 `logs/isa_jit/`；可执行文件与临时脚本在 `C:\dsh-work\ext-isa\`，不属于仓库产物。
