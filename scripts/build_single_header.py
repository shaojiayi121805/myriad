#!/usr/bin/env python3
"""Concatenate src/ modules into the distributable single header myriad.h.

Usage:
    python3 scripts/build_single_header.py          # regenerate myriad.h
    python3 scripts/build_single_header.py --check  # verify myriad.h is up to date
"""
import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

MODULES = [
    "05_tuning.h",
    "10_limb_kernel.h",
    "20_bigint.h",
    "30_mul_schoolbook_asm.h",
    "35_mul_fast.h",
    "40_divmod.h",
    "45_decimal_io.h",
    "50_gcd.h",
    "60_montgomery_ctx.h",
    "61_montgomery_asm.h",
    "62_montgomery_powmod.h",
    "70_worker_pool.h",
    "75_prime.h",
    "80_expr.h",
    "86_gpu_adaptive.h",
    "85_gpu_runtime.h",
    "90_compat.h",
    "92_radix.h",
    "95_bigtypes.h",
]


def _read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8").replace("\r\n", "\n").strip("\n")


def build() -> str:
    prelude = _read("src/00_prelude.h")
    marker = '#include "../config/myriad_thresholds.h"'
    if marker not in prelude:
        raise SystemExit("missing threshold config marker in src/00_prelude.h")
    prelude = prelude.replace(marker, _read("config/myriad_thresholds.h"), 1)
    chunks = [prelude]
    for name in MODULES:
        body = _read("src/" + name)
        chunks.append("namespace myriad {\n\n" + body + "\n\n} // namespace myriad")
    chunks.append(_read("src/99_epilogue.h"))
    return "\n\n".join(chunks) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true", help="exit non-zero if myriad.h differs from generated output")
    ap.add_argument("--output", default=str(ROOT / "myriad.h"), help="output path (ignored with --check)")
    args = ap.parse_args()
    text = build()
    out = Path(args.output)
    if args.check:
        if not out.exists():
            print("missing: " + str(out), file=sys.stderr)
            return 1
        current = out.read_text(encoding="utf-8").replace("\r\n", "\n")
        if current != text:
            print("myriad.h is out of date; run scripts/build_single_header.py", file=sys.stderr)
            return 1
        print("myriad.h is up to date (%d bytes)" % len(text.encode("utf-8")))
        return 0
    out.write_text(text, encoding="utf-8", newline="\n")
    print("wrote %s (%d bytes)" % (out, len(text.encode("utf-8"))))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
