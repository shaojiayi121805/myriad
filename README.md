# Myriad（万象）

**C++11 单头文件高性能任意精度数值库**

`myriad.h` 一个头文件即可提供 `BigInt`（任意精度整数）、`BigRat`（精确分数）和 `BigFloat`（十进制浮点），CPU 核心零外部依赖，并带可选 CUDA 乘法后端。面向高要求大数计算场景：以 GMP 为直接性能标尺，融合手写 SIMD、进位链汇编、自适应算法路由、NTT 成本模型与线程感知。

> **作者声明**：本项目的整体架构与核心设计思想由人类作者提出，DeepSeek-V flash 1214 辅助实现。

## 真实性能

环境：Intel Xeon Platinum 8457C（2 vCPU，Linux x86-64，支持 AVX-512 / BMI2 / ADX），g++ 11.4，`-O3 -march=native -DMYRIAD_DISABLE_PAR=1`，对照 GMP 6.2.1，单线程。比值 = Myriad / GMP，**小于 1 表示 Myriad 更快**。更多原始数据见 [docs/BENCHMARKS_20270101.md](docs/BENCHMARKS_20270101.md)。

### 大整数乘法

| 位宽（bits） | Myriad | GMP | Myriad / GMP |
|---:|---:|---:|---:|
| 16,384 | 0.0381 ms | 0.0191 ms | 2.00× |
| 32,768 | 0.0639 ms | 0.0383 ms | 1.67× |
| 65,536 | 0.1774 ms | 0.1069 ms | 1.66× |
| 131,072 | 0.3058 ms | 0.2659 ms | 1.15× |
| 262,144 | 0.6104 ms | 0.6972 ms | **0.88×** |
| 524,288 | 1.3951 ms | 1.8834 ms | **0.74×** |
| 1,048,576 | 3.1660 ms | 3.5570 ms | **0.89×** |

### 除法

同宽纯商 `div()`（只求商，对照 GMP `tdiv_q`）：

| 位宽 | Myriad / GMP |
|---:|---:|
| 65,536 / 65,536 | **0.86×** |
| 262,144 / 262,144 | **0.39×** |
| 1,048,576 / 1,048,576 | **0.50×** |

超大被除数 ÷ 单 limb 除数（精确商余，`divmod`）：

| 用例 | 耗时 | Myriad / GMP | 结果 |
|---|---:|---:|---|
| 1,000 万十进制位 / 7 | 3.351 ms | 1.23× | 余数 2，对拍通过 |
| 1,000 万十进制位 / 10 | 3.329 ms | 1.22× | 余数 3，对拍通过 |
| 2,000 万十进制位 / 最大 64 位奇数 | 5.611 ms | 1.08× | 对拍通过 |
| 4,000 万十进制位 / 2 | 5.120 ms | **0.47×** | 余数 0，对拍通过 |

### 手写 SIMD 与进位链汇编

- **AVX-512 小尺寸核**：add 256 limb 52.8 ns vs scalar 181.6 ns（**3.44×**）；xor 256 limb 29.4 ns vs 40.0 ns（**1.36×**）；shift 256 limb 41.4 ns vs 58.9 ns（**1.42×**）。
- **POSIX x86-64 SysV 汇编 schoolbook 叶核**：n=8 limb 93.9 → 58.5 ns（**1.61×**），n=128 limb 18.37 → 13.56 µs（**1.36×**）；端到端 `BigInt` 4096 bit 乘法 4.04 → 3.00 µs（**1.35×**），8192 bit 12.68 → 9.58 µs（**1.32×**）。
- **Win64 BMI2+ADX 汇编**：`mulx/adcx/adox` 进位链，覆盖 basecase、平方、Karatsuba 收尾与 Lehmer 矩阵更新。

### CUDA 后端（RTX 5060，单次完整延迟）

| 十进制位 | GPU | 单核 GMP | GMP / GPU |
|---:|---:|---:|---:|
| 20,000 | 0.154 ms | 0.115 ms | 0.75× |
| 50,000 | 0.165 ms | 0.419 ms | **2.54×** |
| 100,000 | 0.197 ms | 0.899 ms | **4.56×** |
| 200,000 | 0.483 ms | 3.037 ms | **6.29×** |

## 核心能力

- **三大数值类型**：`BigInt`（加减乘除、取模、乘方、位运算、多进制打印）、`BigRat`（精确分数，自动约分，分母恒正）、`BigFloat`（`sig * 10^exp10`，有效十进制位可调，默认 50 位，舍入为“恰好一半时远离零”）。十进制 `BigFloat` 是 GMP 没有的差异化能力。
- **大数算法全家桶**：Schoolbook → Karatsuba → Toom-3 → AVX2 double-FFT → 多素数 NTT；由成本模型按输入规模自动路由。NTT 成本模型的 fallback 项经实测校准（系数 3.2e-3），32,768 limb 档自动选择 NTT。
- **除法全路径**：按商长度分流；单 limb 除数固定走 O(n) 预逆元通道，支持千万到亿级十进制位除以一位数；纯商 `div()` 采用顶部截断证书，短商、同宽纯商都有专用路径。
- **运行时自适应**：x86-64 按 CPUID/XGETBV 自动选择 `scalar` / `sse2` / `avx1` / `avx2` / `avx512`；AVX-512 profile 阈值实测标定为 add/sub 16 limb、xor 16 limb、shift 32 limb；线程数综合硬件并发、Linux `sched_getaffinity()` 与 cgroup v1/v2 配额，容器里不会误开宿主机核数。可用 `MYRIAD_FORCE_BACKEND`、`MYRIAD_PROFILE`、`MYRIAD_THREADS` 等环境变量覆盖。
- **数论与进制**：`divmod`、`gcd`、`egcd`、`modInverse`、`powMod`（Montgomery）、`isProbablePrime`/`nextPrime`、`Isqrt`；`ToBase`/`FromBase` 支持 2–36 进制；`EvalStr`/`EvalFrac` 表达式求值。
- **ARM64 NEON**：add/sub/xor/左右移位拥有独立 NEON 内核与分派表（真机 CI 6936 checks / 0 fail，add 1.15×、sub 1.44×）。
- **CUDA 后端**（`myriad_cuda.cu`，默认关闭，需 `-DMYRIAD_ENABLE_CUDA=1` 并链接）：3 素数 NTT + Garner CRT，支持单次与批量乘法，运行期按显存、共享内存与 NTT 容量自动规划或回退 CPU。

## 正确性验证

- Schoolbook 叶核对拍（u128 参考实现，含全 1 进位链、边界模式、随机、屏障哨兵）：11,750 组，`-O3` 与 `-O0` 均 `fails=0`。
- 随机乘法路由对拍 GMP（相同操作数、极端进位、512/256 limb 档）：2,000 组，`fails=0`。
- AVX-512 vs scalar 小尺寸核（n=1..320，add/sub/xor/shl/shr）：1,920 组，`fails=0`。
- 除法回归：`test_div_opt` 21,444 checks / 0 fail，`test_div_bigq` 248 checks / 0 fail。
- 24H 套件验证：`RESULT=PASS checks=64377 fail=0`。
- 仓库测试：`test_basic` 15 checks、`test_bigtypes` 95 checks、`random_gmp_test` 14,328 checks、`verify_radix` 840 checks 全部通过（日志见 `tests/logs/`）。

## 快速开始

```cpp
#include "myriad.h"
using namespace myriad;

BigInt a("123456789012345678901234567890");
BigInt b("98765432109876543210");
BigInt p = a * b;
```

```bash
g++ -O3 -march=native -std=c++11 -I . examples/quickstart.cpp -o quickstart
./quickstart
```

更多接口与宏开关见 [docs/API.md](docs/API.md)，完整性能数据与口径见 [docs/BENCHMARKS_20270101.md](docs/BENCHMARKS_20270101.md) 与 [docs/BENCHMARKS.md](docs/BENCHMARKS.md)。

## 仓库内容

| 路径 | 说明 |
|---|---|
| `myriad.h` | 单头文件发布版：默认二进制内核、`BigInt`/`BigRat`/`BigFloat`、表达式求值、数论与进制工具、手写 SIMD 与汇编分派。 |
| `src/`、`scripts/build_single_header.py` | 模块化源码与单头构建脚本。 |
| `config/myriad_thresholds.h` | 算法阈值集中配置，支持同名环境变量运行期覆盖。 |
| `myriad_cuda.cu` | 可选 CUDA 乘法后端（默认不编译、不启用）。 |
| `docs/API.md` | 接口、宏开关与异常行为。 |
| `docs/BENCHMARKS_20270101.md` | 2027-01-01 云主机实测数据、口径与原始记录。 |
| `tests/`、`tests/logs/` | 正确性、对拍、后端分派、GPU 选择器与 24H 套件测试。 |
| `benchmarks/` | 基准源码、日志与 CSV。 |
| `examples/quickstart.cpp` | 最小可运行示例。 |
| `LICENSE` | MIT 许可证。 |

## 边界约定

- `BigFloat` 不提供 NaN / Infinity；除零、非法格式和指数越界抛出标准异常。
- CUDA 后端只覆盖 NVIDIA CUDA，负责大整数乘法/平方（及批量乘法）。
- ARM64 NEON 已覆盖 limb 级加、减、异或、移位，乘法与其余运算走标量路径。

## 许可证

[MIT](LICENSE)
