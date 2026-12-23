#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Refuse any instruction an 80386 does not have.

QEMU has no 80386 model, so nothing at run time can show that the kernel or a
test program depends on a later CPU. This reads the disassembly instead and
fails on every instruction and register introduced after the 80386.

It is a list of what is forbidden rather than of what is allowed. Data in a
code section still decodes as something, and an allowlist would trip over it;
a later-CPU instruction that data happens to decode as is rare enough to be
worth a look when it happens, and the report names where it is.
"""

import argparse
import re
import subprocess
import sys

# Canonical name, then the mnemonics that belong to it. AT&T size suffixes are
# stripped before matching, and GNU and LLVM spell some of these differently.
#
# ud2 is deliberately absent. Its encoding, 0F 0B, is an undefined opcode on an
# 80386 as well, so it raises the same #UD there, and the fault-report suite
# executes it on purpose.
FORBIDDEN_MNEMONICS = [
    # Intel486
    ("bswap", r"bswap"),
    ("cmpxchg", r"cmpxchg"),
    ("xadd", r"xadd"),
    ("invd", r"invd"),
    ("wbinvd", r"wbinvd"),
    ("invlpg", r"invlpg"),
    # Pentium
    ("cpuid", r"cpuid"),
    ("rdtsc", r"rdtscp?"),
    ("msr", r"rdmsr|wrmsr"),
    ("rdpmc", r"rdpmc"),
    ("rsm", r"rsm"),
    ("cmpxchg8b", r"cmpxchg8b"),
    # Pentium Pro and later
    ("cmov", r"cmov[a-z]+"),
    ("fcmov", r"fcmov[a-z]+"),
    ("fcomi", r"f(u)?comip?"),
    ("sysenter", r"sysenter|sysexit"),
    ("syscall", r"syscall|sysret"),
    ("fxsave", r"fxsave|fxrstor"),
    ("fence", r"[lms]fence"),
    ("clflush", r"clflush(opt)?"),
    ("prefetch", r"prefetch[a-z0-9]*"),
    ("movnti", r"movnti"),
    ("popcnt", r"popcnt|lzcnt|tzcnt"),
    ("movbe", r"movbe"),
    ("rdrand", r"rdrand|rdseed"),
    ("xsave", r"xgetbv|xsetbv|xsave[a-z]*|xrstor[a-z]*"),
    ("emms", r"f?emms"),
    ("mxcsr", r"ldmxcsr|stmxcsr"),
]

FORBIDDEN_REGISTERS = [
    ("xmm", re.compile(r"%[xyz]mm[0-9]+")),
    ("mmx", re.compile(r"%mm[0-7]\b")),
    ("cr4", re.compile(r"%cr4\b")),
]

# The places a later CPU's instructions may stand (ADR-400, 416, 661 and 785):
# the functions whose names start so, and only the names given. cpu_vme_ runs
# CPUID once EFLAGS.ID has been seen to change, and touches CR4 only where
# CPUID reports VME; cpu_tsc_ the same, and reads the timestamp counter only
# where CPUID reports one; cpu_sse_ the same, for the SSE registers; cpu_wc_
# the same, for write combining. An 80386 never reaches any of them.
GUARDED = [
    ("cpu_sse_", {"cpuid", "cr4", "fxsave"}),
    ("cpu_tsc_", {"cpuid", "rdtsc"}),
    ("cpu_vme_", {"cpuid", "cr4"}),
    ("cpu_wc_", {"cpuid", "msr", "wbinvd"}),
]

# The same for a test program, whose C names carry an underscore: the one that
# checks what a program finds in the SSE registers.
GUARDED_PE = [
    ("_cpu_sse_", {"xmm", "mxcsr"}),
]

PREFIXES = {
    "lock", "rep", "repe", "repz", "repne", "repnz", "data16", "data32",
    "addr16", "addr32", "cs", "ds", "es", "fs", "gs", "ss",
}

INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\s+(.*)$")
SYMBOL = re.compile(r"^[0-9a-f]+ <(.*)>:$")
SIZE_SUFFIX = re.compile(r"^(.*?)[bwlq]$")


def compile_mnemonics():
    return [(name, re.compile(r"^(?:" + pattern + r")$")) for name, pattern in FORBIDDEN_MNEMONICS]


def guarded(symbol, name, places):
    return any(symbol.startswith(prefix) and name in names for prefix, names in places)


def classify(mnemonic, patterns):
    candidates = [mnemonic]
    match = SIZE_SUFFIX.match(mnemonic)
    if match:
        candidates.append(match.group(1))

    for name, pattern in patterns:
        if any(pattern.match(candidate) for candidate in candidates):
            return name

    return None


def has_section(objdump, path, name):
    """Whether an ELF file has a section of that name, as objdump -h lists them."""
    result = subprocess.run([objdump, "-h", path], capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"{objdump} failed on {path}: {result.stderr.strip()}")
    return any(line.split()[1:2] == [name] for line in result.stdout.splitlines())


def audit(objdump, path, patterns, options=(), places=GUARDED):
    """Return (name, where, text) for every forbidden instruction in path."""
    result = subprocess.run([objdump, "-d", "--no-show-raw-insn", *options, path],
                            capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise RuntimeError(f"{objdump} failed on {path}: {result.stderr.strip()}")

    hits = []
    symbol = "?"

    for line in result.stdout.splitlines():
        header = SYMBOL.match(line)
        if header:
            symbol = header.group(1)
            continue

        match = INSTRUCTION.match(line)
        if not match:
            continue

        text = match.group(2).split("#", 1)[0].strip()
        words = text.split()
        while words and words[0] in PREFIXES:
            words = words[1:]
        if not words or words[0].startswith("("):
            continue

        where = f"{path} {symbol} {match.group(1)}"
        name = classify(words[0], patterns)
        if name is not None:
            if not guarded(symbol, name, places):
                hits.append((name, where, text))
            continue

        operands = " ".join(words[1:])
        for register_name, pattern in FORBIDDEN_REGISTERS:
            if pattern.search(operands):
                if not guarded(symbol, register_name, places):
                    hits.append((register_name, where, text))
                break

    return hits


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--objdump", required=True, help="objdump for ELF files")
    parser.add_argument("--elf", nargs="*", action="extend", default=[],
                        help="ELF files to audit; given again, more of them")
    parser.add_argument("--elf16", nargs="*", action="extend", default=[],
                        help="ELF files of real-mode code (F95.COM's and SETUP.EXE's, ADR-450, "
                             "ADR-454): .text read as 16-bit code, .text32, where there is one, "
                             "as 32-bit")
    parser.add_argument("--pe-objdump", help="objdump that reads PE/COFF files")
    parser.add_argument("--pe", nargs="*", default=[], help="PE files to audit")
    args = parser.parse_args()

    if args.pe and not args.pe_objdump:
        parser.error("--pe needs --pe-objdump")

    patterns = compile_mnemonics()
    hits = []
    audited = 0

    try:
        for path in args.elf:
            hits.extend(audit(args.objdump, path, patterns))
            audited += 1
        for path in args.pe:
            hits.extend(audit(args.pe_objdump, path, patterns, places=GUARDED_PE))
            audited += 1
        for path in args.elf16:
            hits.extend(audit(args.objdump, path, patterns, ("-m", "i8086", "-j", ".text")))
            if has_section(args.objdump, path, ".text32"):
                hits.extend(audit(args.objdump, path, patterns, ("-j", ".text32")))
            audited += 1
    except RuntimeError as error:
        print(f"I386_AUDIT: ERROR {error}")
        return 2

    for name, where, text in hits:
        print(f"I386_AUDIT: {name} at {where}: {text}")

    if hits:
        names = ",".join(sorted({name for name, _, _ in hits}))
        print(f"I386_AUDIT: FAIL forbidden={names}")
        return 1

    print(f"I386_AUDIT: PASS files={audited}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
