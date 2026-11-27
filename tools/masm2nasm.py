#!/usr/bin/env python3
"""Translate the MASM-flavoured uFMOD x64 sources to NASM syntax.

Only a small set of constructs differ; the translation is deliberately
line-based so the generated files stay readable and easy to diff:

  IF/ELSE/ENDIF/IFDEF/IFNDEF  ->  %if/%else/%endif/%ifdef/%ifndef
  PUBLIC symbol               ->  global symbol
  <size> PTR [mem]            ->  <size> [mem]

Everything else (labels, instructions, dq tables, EQU constants, 0FFh
literals, floating-point data) is accepted by both assemblers.

Usage:
  python masm2nasm.py --out OUT.inc IN1.inc IN2.asm ...
  python masm2nasm.py --dialect fasm --out OUT.inc ...
"""

import argparse
import re
import sys


def convert_line(line: str, dialect: str) -> str:
    stripped = line.lstrip()
    indent = line[: len(line) - len(stripped)]

    # Whole-line comments are copied verbatim.
    if stripped.startswith(";"):
        return line

    if dialect == "fasm":
        m = re.match(r"(?i)^IFDEF\s+(\S+)", stripped)
        if m:
            return f"{indent}if defined {m.group(1)}"
        m = re.match(r"(?i)^IFNDEF\s+(\S+)", stripped)
        if m:
            return f"{indent}if ~ defined {m.group(1)}"
        m = re.match(r"(?i)^IF\s+(.*)", stripped)
        if m:
            return f"{indent}if {m.group(1)}"
        if re.match(r"(?i)^ELSE\b", stripped):
            return f"{indent}else"
        if re.match(r"(?i)^ENDIF\b", stripped):
            return f"{indent}end if"
        m = re.match(r"(?i)^PUBLIC\s+(\S+)", stripped)
        if m:
            return f"{indent}public {m.group(1)}"
    else:
        m = re.match(r"(?i)^IFDEF\s+(\S+)", stripped)
        if m:
            return f"{indent}%ifdef {m.group(1)}"
        m = re.match(r"(?i)^IFNDEF\s+(\S+)", stripped)
        if m:
            return f"{indent}%ifndef {m.group(1)}"
        m = re.match(r"(?i)^IF\s+(.*)", stripped)
        if m:
            return f"{indent}%if {m.group(1)}"
        if re.match(r"(?i)^ELSE\b", stripped):
            return f"{indent}%else"
        if re.match(r"(?i)^ENDIF\b", stripped):
            return f"{indent}%endif"
        m = re.match(r"(?i)^PUBLIC\s+(\S+)", stripped)
        if m:
            return f"{indent}global {m.group(1)}"

    # Split off an inline comment, drop MASM's PTR operator from the code
    # part (NASM writes "qword [mem]" rather than "qword ptr [mem]").
    code, sep, comment = line.partition(";")
    code = re.sub(r"\bPTR\b", "", code, flags=re.I)
    # MASM writes st(0); NASM/FASM write st0.
    code = re.sub(r"\bst\(\s*(\d+)\s*\)", r"st\1", code, flags=re.I)
    # FASM requires brackets around an address expression in LEA.
    if dialect == "fasm":
        m = re.match(r"(?i)^(\s*lea\s+\w+\s*,\s*)(.+?)\s*$", code)
        if m and not m.group(2).startswith("["):
            code = m.group(1) + "[" + m.group(2) + "]"
    code = code.rstrip()
    return code + (sep + comment if sep else "")


def convert(text: str, name: str, dialect: str) -> str:
    body = "\n".join(convert_line(l, dialect) for l in text.splitlines())
    return (
        f"; ------------------------------------------------------------------\n"
        f"; Generated from {name} by tools/masm2nasm.py ({dialect}) -- do not edit.\n"
        f"; ------------------------------------------------------------------\n"
        f"{body}\n"
    )


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dialect", choices=("nasm", "fasm"), default="nasm")
    ap.add_argument("--out", required=True)
    ap.add_argument("inputs", nargs="+")
    args = ap.parse_args()

    parts = []
    for path in args.inputs:
        with open(path, "r", encoding="utf-8", newline="") as f:
            parts.append(convert(f.read(), path, args.dialect))
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(parts))
    return 0


if __name__ == "__main__":
    sys.exit(main())
