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
def payload(text: str) -> bytes:
    """Single-header bytes: strictly pure ASCII, no BOM.

    Pure ASCII decodes identically under UTF-8, GBK and the compiler default
    input charset, so including myriad.h never triggers a charset conversion
    error regardless of the caller's source encoding (same approach as GMP).
    """
    try:
        return text.encode("ascii")
    except UnicodeEncodeError as e:
        line = text.count("\n", 0, e.start) + 1
        snippet = text[e.start:e.start + 40].splitlines()[0]
        raise SystemExit(
            "error: generated myriad.h contains non-ASCII character at output line %d: %r "
            "(single header must be pure ASCII; translate it in src/ or config/)" % (line, snippet)
        )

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
    "87_gpu_multivendor.h",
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
    data = payload(text)
    out = Path(args.output)
    if args.check:
        if not out.exists():
            print("missing: " + str(out), file=sys.stderr)
            return 1
        current = out.read_bytes().replace(b"\r\n", b"\n")
        if not current.isascii() or current.startswith(b"\xef\xbb\xbf"):
            print("myriad.h must be pure ASCII with no BOM; run scripts/build_single_header.py", file=sys.stderr)
            return 1
        if current != data:
            print("myriad.h is out of date; run scripts/build_single_header.py", file=sys.stderr)
            return 1
        print("myriad.h is up to date (%d bytes, pure ASCII, no BOM)" % len(data))
        return 0
    out.write_bytes(data)
    print("wrote %s (%d bytes, pure ASCII, no BOM)" % (out, len(data)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
