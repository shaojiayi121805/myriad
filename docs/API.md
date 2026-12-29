# API 说明

主头文件为 `myriad.h`，所有公开接口位于命名空间 `myriad`。默认构建使用二进制内核（base 2^64 limb），C++11 即可编译：

```powershell
g++ -O2 -std=c++11 -I . your.cpp -o your
```

> 说明：本文件描述当前默认二进制内核的公开接口（早期实验性十进制内核已从主分支移除）。`myriad.h` 内部保留了较多历史别名与兼容包装，下面只列出主要且已与实现核对过的入口；未列出的内部函数不属于稳定接口。

## 1. `BigInt`：任意精度整数

### 构造与打印

```cpp
myriad::BigInt a;                 // 0
myriad::BigInt b(123);
myriad::BigInt c(-456LL);
myriad::BigInt d("123456789012345678901234567890");
myriad::BigInt h(std::string("0x18ee90ff6c373e0ee4e3f0ad2")); // 也支持 0x/0X 十六进制
```

- 字符串构造支持可选正负号、十进制，以及 `0x` / `0X` 前缀十六进制；非法字符抛出 `std::invalid_argument`。
- `ParseAuto(s)` / `FromAuto(s)` 另外识别 `0b` / `0B`、`0o` / `0O` 前缀（是否自动识别受 `GJ_AUTO_BASE_DETECT` 影响，默认开启）。
- 打印与查询：
  - `std::string toDec() const;` / `std::string str() const;`：十进制字符串。
  - `std::string toHex() const;`：小写十六进制（不带 `0x` 前缀，负数带负号）。
  - `size_t bitLength() const;`、`bool getBit(size_t i) const;`、`u64 ctz() const;`。
  - `bool isZero()/isOne()/isOdd()/isEven()/isNeg()`。
- 原地操作：`shlBitsInPlace(size_t)`、`shrBitsInPlace(size_t)`、`mulSmallInPlace(u64)`、`addSmallInPlace(u64)`、`addAbsInPlace(const BigInt&)`、`subAbsInPlace(const BigInt&)`、`subSmallAbsInPlace(u64)`。
- 公开成员 `d`（64 位 limb 向量）与 `neg`（符号位）可供少量基准/底层代码访问，但属于实现细节，未来可能变化。

### 算术与比较

```cpp
BigInt add(const BigInt& a, const BigInt& b);
BigInt sub(const BigInt& a, const BigInt& b);
BigInt mul(const BigInt& a, const BigInt& b);
BigInt mulSqr(const BigInt& a);
BigInt div(const BigInt& a, const BigInt& b);
BigInt mod(const BigInt& a, const BigInt& b);
BigInt pow(const BigInt& a, const BigInt& b);       // b 必须 >= 0
void   divmod(const BigInt& a, const BigInt& b, BigInt& q, BigInt& r);
BigInt negate(const BigInt& a);                     // 一元负号
BigInt absVal(const BigInt& a);
int    cmp(const BigInt& a, const BigInt& b);
int    cmpAbs(const BigInt& a, const BigInt& b);
```

- 同时提供运算符 `+ - * / % ^`（`^` 为乘方）、一元 `-`、复合赋值 `+= -= *= /= %= ^=`、自增/自减，以及 `== != < <= > >=`。
- **除法语义**：`divmod` / `/` / `%` 向零截断，余数符号与被除数相同。实测：`divmod(-7, 3)` 得 `q=-2, r=-1`；`divmod(7, -3)` 得 `q=-2, r=1`。
- 除数为零、负指数乘方、结果超出内部上限等情况会抛出 `std::runtime_error` 或 `std::overflow_error`。

### 数论与整数工具

```cpp
BigInt gcd(const BigInt& a, const BigInt& b);
BigInt egcd(const BigInt& a, const BigInt& b, BigInt& x, BigInt& y); // 返回 gcd，并给出系数
bool   modInverse(const BigInt& a, const BigInt& m, BigInt& inv);   // 成功返回 true
BigInt powMod(const BigInt& base, const BigInt& exp, const BigInt& m);
bool   isProbablePrime(const BigInt& n, int rounds = 25);
bool   IsProbablePrime(const BigInt& n, int rounds = 25);
BigInt nextPrime(const BigInt& n);
BigInt Isqrt(const BigInt& n);
```

- `isProbablePrime` / `IsProbablePrime`：概率素性测试；小整数范围使用确定性判定，大整数走 BPSW（base-2 Miller–Rabin + 强 Lucas），`rounds > 24` 时会额外补若干轮 Miller–Rabin。它不是可证明的素性证明。
- `nextPrime(n)` 返回大于 `n` 的下一个素数（输入为负时按绝对值处理）。
- 注意：`lcm`、`fac`、`comb` 目前是表达式求值器里的函数（见 §4），默认内核没有同名的 C++ 自由函数；`decimal` 旧内核曾提供过这些名字的自由函数，但默认内核不能依赖它们。

### 进制转换与表达式

```cpp
std::string ToBase(const BigInt& x, int base);         // 2..36
BigInt      FromBase(const std::string& s, int base);  // 2..36
BigInt      ParseAuto(const std::string& s);
std::string ConvertBase(const std::string& s, int fromBase, int toBase);
std::string ToBinaryString(const BigInt& x);
std::string ToDecimalString(const BigInt& x);

// 表达式求值：成功返回字符串，失败返回 "ERR: ..."（不抛异常）
std::string EvalStr(const std::string& expression);          // 小数形式，默认 50 位
std::string EvalStr(const std::string& expression, int maxDec);
std::string EvalFrac(const std::string& expression);         // 精确分数，如 "1/2"
```

表达式语法要点（实现见 `namespace expr`）：

- 数字支持十进制、`0x` / `0b` / `0o` 前缀，以及数字间的下划线。
- 运算符：`+ - * / %`、`^` 或 `**`（右结合乘方）、后缀 `!`（阶乘）与 `!!`、括号；`div` 表示整数除法。
- 函数名不区分大小写，支持：`gcd`、`lcm`、`pow`、`fac`、`comb`、`isqrt`、`sqrt`、`abs`、`min`、`max`、`mod`、`div`、`powmod`、`isprime`、`digits`。
- 实测：`EvalStr("2+3*4") == "14"`、`EvalStr("(2^10-4)/6") == "170"`、`EvalStr("1/3+1/6") == "0.5"`、`EvalFrac("1/3+1/6") == "1/2"`。

## 2. `BigRat`：精确分数

```cpp
class BigRat {
public:
    BigInt num;   // 分子
    BigInt den;   // 分母，恒为正；初始化为 1

    BigRat();
    BigRat(int v);
    BigRat(long long v);
    BigRat(const BigInt& v);
    BigRat(const BigInt& n, const BigInt& d); // 自动约分
    BigRat(const std::string& s);             // "a/b"、整数或小数/科学计数法
    BigRat(const char* s);

    void normalize();
    void parse(const std::string& s);
    bool isZero() const;
    bool isInt() const;
    int  sign() const;                        // -1 / 0 / 1
    BigInt truncToBigInt() const;             // 向零截断
    BigFloat toBigFloat(int prec = 50) const;
    double toDouble() const;
    std::string toDecimal(int prec = 50) const;
    std::string str() const;                  // 整数时为 "n"，否则为 "n/d"
};
```

- 运算符：`+ - * /`、一元 `-`、`== != < <= > >=`；`absBigRat`；可流式输出 `std::cout << q`。
- 构造或运算中若分母为零，抛出 `std::runtime_error`；非法字符串抛出 `std::invalid_argument`。
- 别名：`BigFrac`、`BigFraction`。

## 3. `BigFloat`：十进制浮点

值表示为 `sig * 10^exp10`，`prec` 为有效十进制位数上限（默认 50）。内部十进制分块快路径只在 `prec <= 200` 的加/乘以及 `prec <= 120` 的除法上尝试，超出范围时退回通用大整数路径；两条路径使用同一舍入规则。

```cpp
class BigFloat {
public:
    BigInt sig;          // 有符号有效数字
    long long exp10;     // 十进制指数
    int prec;            // 有效位数上限

    BigFloat();
    BigFloat(int v, int p = 50);
    BigFloat(long long v, int p = 50);
    BigFloat(const BigInt& v, int p = 50);
    BigFloat(const BigRat& r, int p = 50);
    BigFloat(const std::string& s, int p = 50); // 支持小数与 e/E 指数
    BigFloat(const char* s, int p = 50);

    static BigFloat zero(int p = 50);
    static BigFloat one(int p = 50);

    void parse(const std::string& s);
    void normalize();
    void setPrecision(int p);
    int  precision() const;
    bool isZero() const;
    bool isNeg() const;
    int  sign() const;
    std::string toScientific() const;            // 例："1.23e+4"
    std::string str() const;                     // 普通小数形式（过长时回退科学计数法）
    std::string toDecimal() const;
    double toDouble() const;
    BigInt truncToBigInt() const;                // 向零截断
    BigInt roundToBigInt() const;                // 恰好一半时远离零
    BigRat toBigRat() const;
};
```

- 算术：`operator+ - * /`、一元 `-`；比较 `== != < <= > >=`；`absBigFloat`；支持 `std::cout << f`。
- **能力边界**：当前只提供四则运算、比较、与 `BigInt` / `BigRat` / 字符串 / `double` 的互转；**未提供** `sqrt` / `exp` / `log` / `pow` / 三角函数，也未提供 `floor` / `ceil` / `fmod` / 取模 / 幂运算接口。舍入模式唯一：恰好一半时远离零（`HalfAwayFromZero`），不支持其它舍入模式或按指定精度二次舍入。
- **精度与舍入**：精度按对象保存（无全局精度上下文）；二元加/减/乘/除的结果精度取两操作数 `prec` 的较大值；由 `BigInt` / `BigRat` / 字符串构造时即按 `prec` 舍入；`normalize()` 将有效数字舍入到 `prec` 位。`sig` / `exp10` / `prec` 虽为公开字段，但**直接对其赋值不受支持**：绕过 `normalize()` 可能破坏「有效位数 ≤ `prec`」的内部不变量；需要改精度请用 `setPrecision(int)`。
- **异常**：`prec < 1` 抛出 `std::invalid_argument`；解析 `NaN` / `inf` / `Infinity` 抛出 `std::invalid_argument`；除数为零抛出 `std::runtime_error`；指数越界（内部 `EXP_LIMIT = 4e18`、转换/幂运算的 `POW10_LIMIT = 1e6`）抛出 `std::overflow_error`。
- **指数与转换上限**：`exp10` 可落在 `EXP_LIMIT` 内（例如可构造 `1e2000000`），但 `toBigRat()` / `truncToBigInt()` 以及依赖 `10^k` 的路径在 `|exp10|` 超过 `POW10_LIMIT = 1e6` 时抛 `std::overflow_error`；该范围内只有十进制 I/O 与四则运算可用。
- **不支持特殊值**：没有 NaN、Infinity、负零语义；零统一表示为 `sig == 0`、`exp10 == 0`。`toDouble()` 对超出 double 范围的值返回 `±inf`，对下溢值返回 `0.0`，不再抛异常。
- **字符串输出**：`str()` 在整数侧指数大于 32、或小数侧尾随零位数大于 200 时回退科学计数法，避免为超大指数分配超长字符串；回退前后 `parse(str(x)) == x` 保持一致。
- 别名：`BigDec`、`BigDecimal`。

### 三类型互转

```cpp
BigInt   ToBigInt(const BigRat& r);     // 向零截断
BigInt   ToBigInt(const BigFloat& f);   // 向零截断
BigRat   ToBigRat(const BigInt& x);
BigRat   ToBigRat(const BigFloat& f);
BigFloat ToBigFloat(const BigInt& x, int prec = 50);
BigFloat ToBigFloat(const BigRat& r, int prec = 50);
```

也可以直接使用 `BigFloat(const BigRat&, int)`、`BigRat::toBigFloat(int)`、`BigFloat::toBigRat()`。

## 4. 可选 CUDA 后端

CUDA 后端默认不编译进主头。编译期需要：

- `-DMYRIAD_ENABLE_CUDA=1`；
- 把 `myriad_cuda.cu` 一起编译/链接（其接口为 `extern "C"`，仅接受指针与整数，不依赖 STL ABI）。

运行时默认关闭，所有普通运算仍走 CPU；需要显式启用：

```cpp
if (myriad::Gpu::Available()) {
    myriad::Gpu::Enable();                 // 允许满足阈值的普通乘法自动分流 GPU
    BigInt r = a * b;                     // 失败自动回退 CPU

    // 显式接口不受自动开关影响，失败也回退 CPU
    BigInt x = myriad::Gpu::Mul(a, b);
    std::vector<BigInt> out;
    int ok = myriad::Gpu::MulBatch(A, B, out);

    myriad::Gpu::Disable();                // 切回 CPU
    myriad::Gpu::Release();                // 释放本线程缓存的显存上下文/旋转因子表
}
```

`namespace myriad::Gpu` 主要入口：

- `bool Available()`：探测是否存在可用 NVIDIA 设备；
- `bool Enabled()`、`void Enable()`、`void Disable()`、`void SetEnabled(bool)`、`void ResetState()`、`void Release()`；
- `std::string Info()`：设备信息，无 GPU 时返回 `"GPU: none"`；
- `bool Mul(const BigInt&, const BigInt&, BigInt&)` / `BigInt Mul(const BigInt&, const BigInt&)`：单次 GPU 乘法，失败回退 CPU；
- `int MulBatch(const std::vector<BigInt>& A, const std::vector<BigInt>& B, std::vector<BigInt>& out, int maxJobs = 0)`：按变换长度分组批量乘法，逐任务经 `SelectPlan` 判定（低于阈值/零操作数走 CPU，其余项走 GPU），整批复用一套 GPU 上下文，返回成功个数（空输入返回 -1），失败项由 CPU 兜底；
- 设备能力与后端查询（`MYRIAD_ENABLE_CUDA=0` 时也声明，只返回 NONE 占位）：
  - `struct GpuCaps`：`vendor`、`name`、`ccMajor/ccMinor`、`smCount`、`warpSize`、`integrated`、`totalGlobalMemMB`、`sharedMemPerBlock`、`sharedMemPerBlockOptin`、`coopLaunch`、`maxThreadsPerSM`、`maxNttLog`、`fastPathOk`、`usable`、`note`；
  - `std::vector<GpuCaps> Backends()`、`bool Probe()`、`GpuCaps ActiveCaps()`；
  - `GpuPlan SelectPlan(const GpuCaps&, size_t na, size_t nb)`：纯函数选择器（不链接 CUDA、可离线单测），按零操作数/size_t 溢出保护 → `usable` → 厂商（仅 `GpuVendor::VendorNvidiaCuda` 可用）→ 规模下限（`tuning::cudaMinLimbs()`）→ `maxNttLog` 容量 → `fastPathOk` 逐级判定，否则返回回退 CPU 及原因；
  - `namespace GpuVendor`：`VendorNone`、`VendorNvidiaCuda`、`VendorAmdRocm`、`VendorIntel`、`VendorApple`、`VendorOther`。**除 NVIDIA CUDA 外均为枚举占位：未实现、未验证，探测返回不可用，选择器一律回退 CPU**。

底层 C ABI（声明在头文件的 `extern "C"` 区，由 `myriad_cuda.cu` 导出）：`myriad_cuda_probe`、`myriad_cuda_info`、`myriad_cuda_caps`（算力、SM 数、warpSize、显存、共享内存、协作启动、`maxNttLog`、`fastPathOk`、`usable`）、`myriad_cuda_set_enabled`、`myriad_cuda_enabled`、`myriad_cuda_last_error`、`myriad_cuda_release`、`myriad_cuda_release_all`、`myriad_cuda_env_info`、`myriad_cuda_pool_info`、`myriad_cuda_mul`、`myriad_cuda_mul_direct`、`myriad_cuda_batch_mul`，以及全局开关 `myriad_cuda_g_enabled`。

CUDA 相关编译宏：

| 宏 | 默认 | 含义 |
|---|---:|---|
| `MYRIAD_ENABLE_CUDA` | `0` | 置 1 才把 `Gpu` 接口与 `myriad_cuda_*` 声明编译进头文件 |
| `MYRIAD_CUDA_MIN_LIMBS` | `16384` | 普通乘法自动分流 GPU 的最小 NTT 变换长度（单位 u32 字；`n=16384` 桶覆盖等长操作数约 39k–79k 位，20k 落入 `n=8192` 桶回退 CPU） |
| `MYRIAD_CUDA_BATCH_MAX` | `32` | 批量接口每批默认上限（实现另外截断到 64） |

GPU 后端只做乘法/平方，不覆盖除法、GCD、进制转换等；性能与限制见 [BENCHMARKS.md](BENCHMARKS.md)。

### 4.1 多厂商 GPU 扩展后端（opt-in，全部 `verified=0`）

除既有 CUDA 外，分支新增 `extensions/` 下的 vendor-neutral 扩展后端，共享统一 C ABI（`extensions/common/myriad_gpu_backend.h`，`MYRIAD_GPU_ABI_VERSION=1`），由 `src/87_gpu_multivendor.h` 并入单头：

| 后端 | 源文件 | 编译宏（默认 0） | `caps` 关键值 | 验证状态 |
|---|---|---|---:|---|
| OpenCL | `extensions/opencl/myriad_opencl.cpp` | `MYRIAD_ENABLE_OPENCL` | `api=2, vendor` 按设备名（NVIDIA=1/AMD=6/Intel=3/OTHER=5）, `maxNttLog=21`, `verified=0` | PoCL CPU 逻辑验证 `checks=20 fail=0 fallback=7`；真实 GPU 未实跑 |
| HIP/ROCm | `extensions/hip/myriad_hip.hip` | `MYRIAD_ENABLE_HIP` | `api=3, vendor=2, verified=0, usable=0, fastPathOk=0, coopLaunch=0` | 仅静态检查 + 主机桩语法检查（无 hipcc / 无 AMD GPU） |
| SYCL/oneAPI | `extensions/sycl/myriad_sycl.cpp` | `MYRIAD_ENABLE_SYCL` | `api=4, vendor=Intel→7 否则 5, verified=0, maxNttLog=21` | 仅静态自检（未编译 / 无 Intel GPU） |
| Metal | `extensions/metal/myriad_metal.mm` + `myriad_metal_kernel.metal` | `MYRIAD_ENABLE_METAL` | `api=5, vendor=4(APPLE), verified=0` | 仅静态自检（无 Xcode / Metal） |

- 每后端导出 6 个 `extern "C"` 符号：`myriad_<be>_caps`、`set_enabled`、`enabled`、`mul`、`batch_mul`、`release`。**任何负返回 = 回退 CPU / 下一后端**；批量路径单项失败写 `outLens[i] = -1`。
- `Gpu::Backends()` / `Probe()` / `ActiveCaps()` 依次追加 CUDA → OpenCL → HIP → SYCL → Metal（仅追加已用对应宏编译的后端）。
- 选择器 `GpuPlan SelectPlan(const GpuCaps&, size_t na, size_t nb, bool allowUnverified = false)`：非 CUDA 后端要求 `backendImplemented && backendApi != ApiNone && verified`，否则返回 `reason = "backend not hardware-verified (set MYRIAD_GPU_ALLOW_UNVERIFIED=1 to opt in)"` 并回退 CPU；`gpuAllowUnverified()` 读取环境变量 `MYRIAD_GPU_ALLOW_UNVERIFIED`（`"1"` 为真，只读一次）。**仅 CUDA 分支置 `verified=1`。**
- `GpuVendor` 新增 `VendorAmdOpencl = 6`、`VendorIntelSycl = 7`；`GpuApi` 枚举 `ApiNone / ApiCuda / ApiOpencl / ApiHip / ApiSycl / ApiMetal`；`GpuCaps` 追加 `backendApi / verified / backendImplemented / maxWorkgroupSize / computeUnits`。
- 详细构建、验证日志与回退标注见 [extensions/README.md](../extensions/README.md)。

## 5. 编译宏与运行期开关

| 宏/环境变量 | 默认 | 说明 |
|---|---|---|
| `GJ_AUTO_BASE_DETECT` | `1` | `ParseAuto` / `FromAuto` 是否自动识别 `0b` / `0x` / `0o` 前缀 |
| `MYRIAD_DISABLE_PAR` | `0` | 置 1 关闭默认线程池，所有运算走单线程路径 |
| `GJ_DISABLE_WIN_ASM` | 未定义 | 在 Windows x86-64 上禁用 GNU 内联汇编加速路径，回退 C++ 实现 |
| `GJ_ENABLE_EXTENDED` | `1` | 控制扩展接口（如 `egcd` / `modInverse` / 素性测试等）是否参与编译；关闭裁剪可减小体积，未做本次全覆盖测试 |
| `MYRIAD_ENABLE_CUDA` | `0` | 是否编译 CUDA 接口（还需链接 `myriad_cuda.cu`） |
| `MYRIAD_ENABLE_OPENCL` / `MYRIAD_ENABLE_HIP` / `MYRIAD_ENABLE_SYCL` / `MYRIAD_ENABLE_METAL` | `0` | 是否把对应扩展 GPU 后端的 C ABI 声明与探测编入（还需链接 `extensions/<be>/` 源文件）；均为未真机验证（`verified=0`） |
| `MYRIAD_GPU_ALLOW_UNVERIFIED` | 未设置 | 置 `1` 才允许 `Gpu::SelectPlan` 选中 `verified=0` 的扩展后端；默认一律回退 CPU |
| `MYRIAD_24H_ENABLE_ISA_JIT` | `0` | 24H 测试编译时置 1 才可 `--ext-backends isa,jit`（include `extensions/isa_jit/isa/gj_isa.h`） |
| `MYRIAD_FORCE_BACKEND` | `auto` | x86-64 强制后端：`scalar` / `sse2` / `avx1` / `avx2` / `avx512`；不支持的目标安全回退到实际最高可用后端；旧名 `GJ_FORCE_BACKEND` 兼容 |
| `MYRIAD_THREADS` | 硬件并发数 | 参与运算的线程数上限（`<=0` 或未设置取硬件并发，超过硬件并发被截断） |
| `MYRIAD_MAX_THREADS` | `min(硬件并发, 64)` | 线程池线程数上限（1–256）；旧代码硬编码 16 的限制已移除 |
| `MYRIAD_CUDA_MIN_LIMBS` | `16384` | GPU 自动分流阈值（运行期可覆盖） |
| `MYRIAD_CUDA_BATCH_MAX` | `32` | GPU 批量接口默认分批上限（运行期可覆盖） |

除上表外，`config/myriad_thresholds.h` 中的每个 `MYRIAD_*` 阈值宏都可用同名环境变量在运行期覆盖（首次使用时读取并缓存）；`GJ_*` 历史阈值宏保留同名环境变量兼容。单线程（`MYRIAD_THREADS=1` 或硬件并发为 1）且未显式设置并行阈值环境变量时，`MYRIAD_PAR_MIN`、`MYRIAD_KPAR_MIN`、`MYRIAD_PARSE_PAR_MIN_K`、`MYRIAD_DEC_PAR_MIN` 自动提高到极大值以关闭并行分派。完整阈值清单与默认值见 `config/myriad_thresholds.h` 与 `src/05_tuning.h`。

注意：当前只为 x86-64 编写了 SIMD 内核；ARM64 等其他架构走标量 C++ 路径，由编译器自动向量化，不提供 NEON/SVE 专用内核。运行期阈值/线程自适应的实现见 `src/05_tuning.h`（`namespace myriad::tuning`），独立标定程序为 `tools/calibrate_thresholds.cpp`（运行期不会自动执行标定）。

> 注：`GJ_ENABLE_EXTENDED=0` 的裁剪编译在项目历史待办中曾被记录为存在问题，本次发布没有对裁剪组合逐项验证；遇到编译错误请优先保持默认值。

## 6. 异常与线程安全速查

- 字符串解析失败：`std::invalid_argument`。
- 除数为零（`BigInt` 除法/取模、`BigRat` 分母为零、`BigFloat` 除法）：`std::runtime_error`。
- `EvalStr` / `EvalFrac` 不向外抛异常，失败返回以 `"ERR: "` 开头的字符串。
- 结果超过库内部上限（`pow10` / 指数）：`std::overflow_error`。
- `BigInt` / `BigRat` / `BigFloat` 对象各自独立使用时通常可并发；多个线程**只读**共享同一个 `BigFloat` 对象（`str()` / `toScientific()` / `toDouble()` / 比较 / 四则读取等）是线程安全的，其十进制分块缓存由对象内互斥量保护；但多线程**同时写**同一个对象（赋值、`parse` / `normalize` / `setPrecision` 等）仍需调用方自行加锁。线程池、TLS 缓存与 GPU 上下文池是共享设施，跨线程共享可变对象请自行加锁。