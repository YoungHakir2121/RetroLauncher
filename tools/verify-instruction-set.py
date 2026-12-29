#!/usr/bin/env python3
"""Decode the executable with GNU objdump and reject non-SSE1 XMM opcodes."""

import re
import subprocess
import sys

SSE1_MNEMONICS = {
    "addps", "addss", "andnps", "andps", "cmpps", "cmpss", "comiss",
    "cvtpi2ps", "cvtps2pi", "cvtss2si", "cvttps2pi", "cvttss2si",
    "divps", "divss", "maxps", "maxss", "minps", "minss", "movaps",
    "movhlps", "movhps", "movlhps", "movlps", "movmskps", "movntps",
    "movss", "movups", "mulps", "mulss", "orps", "rcpps", "rsqrtps",
    "shufps", "sqrtps", "sqrtss", "subps", "subss", "ucomiss",
    "unpckhps", "unpcklps", "xorps",
}
INSTRUCTION = re.compile(
    r"^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+([a-z][a-z0-9.]*)\s*(.*)$",
    re.IGNORECASE,
)


def verify(executable):
    output = subprocess.check_output(
        ["objdump", "-d", "-M", "intel", executable],
        stderr=subprocess.STDOUT, text=True, errors="replace"
    )
    violations = []
    decoded = 0
    for line in output.splitlines():
        match = INSTRUCTION.match(line)
        if not match:
            continue
        decoded += 1
        mnemonic, operands = match.groups()
        if re.search(r"\bxmm[0-9]+\b", operands, re.IGNORECASE):
            if mnemonic.lower() not in SSE1_MNEMONICS:
                violations.append(line.strip())
    if not decoded:
        raise RuntimeError("objdump decoded no instructions")
    if violations:
        raise RuntimeError("SSE2-or-newer/unknown XMM instruction(s):\n"
                           + "\n".join(violations[:40]))
    print("PASS: decoder inspected %d instructions; no non-SSE1 XMM opcode found"
          % decoded)


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise RuntimeError("usage: verify-instruction-set.py <executable>")
        verify(sys.argv[1])
    except (OSError, subprocess.CalledProcessError, RuntimeError) as error:
        print("FAIL:", error, file=sys.stderr)
        sys.exit(1)
