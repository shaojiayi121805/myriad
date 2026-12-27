# Myriad 源码模块（`src/`）

根目录的 `myriad.h` 是发布用的单头文件，由本目录中的模块按顺序拼接生成：

```bash
python3 scripts/build_single_header.py          # 重新生成 myriad.h
python3 scripts/build_single_header.py --check  # 校验 myriad.h 是否与 src/ 同步
```

- `00_prelude.h`：文件头注释、头文件保护宏、标准库/平台头文件、线程局部存储与 x86 CPUID 后端探测；其中 `#include "../config/myriad_thresholds.h"` 在生成单头时被内联替换为集中阈值默认值。
- `05_tuning.h`：运行期自适应配置 `myriad::tuning`：集中阈值的环境变量覆盖、单线程自动关闭并行阈值、线程池上限跟随硬件并发（`MYRIAD_MAX_THREADS`）、CPU 架构名。
- `10_limb_kernel.h`：底层 limb 原语、平台分派与 SIMD 整数内核。
- `20_bigint.h`：`BigInt` 类定义、构造/规范化、十进制辅助与移位。
- `30_mul_schoolbook_asm.h`：schoolbook 乘法与 Win64 汇编乘法内核。
- `35_mul_fast.h`：Karatsuba / Toom / NTT / FFT 与 `mul()` 分派。
- `40_divmod.h`：Knuth 除法、Burnikel–Ziegler 分治除法与 `div`/`mod`/`divmod`。
- `45_decimal_io.h`：分治十进制输出 `toDec`。
- `50_gcd.h`：二进制 GCD、Lehmer、half-GCD 与扩展欧几里得。
- `60_montgomery_ctx.h`、`61_montgomery_asm.h`、`62_montgomery_powmod.h`：Montgomery 上下文、x86-64 内联汇编与模幂。
- `70_worker_pool.h`：线程池 `WorkerPool` / `parallelFor`。
- `75_prime.h`：Miller–Rabin / BPSW 素数判定与素因数分解。
- `80_expr.h`：表达式求值。
- `85_gpu_runtime.h`：GPU 运行接口调度（受 `MYRIAD_ENABLE_CUDA` 控制）。
- `90_compat.h`、`92_radix.h`：旧版/十进制 API 包装与 `GJ_Radix<BASE>` 进制适配。
- `95_bigtypes.h`：高层类型 `BigInt` / `BigRat` / `BigFloat` 与十进制快路径。
- `99_epilogue.h`：关闭头文件保护宏。

除 `00_prelude.h` 与 `99_epilogue.h` 外，各模块都是 `namespace myriad` 内部的源码片段，由拼接脚本统一包上命名空间边界；它们不是可单独编译的翻译单元。修改源码请编辑 `src/` 下对应模块并重新生成 `myriad.h`，不要直接手工编辑生成的单头文件。