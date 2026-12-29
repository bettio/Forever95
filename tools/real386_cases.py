#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Fetch what a real 386 did, instruction by instruction, for host.engine_recorded.

  real386_cases.py OUTPUT

SingleStepTests/80386 has 941 files of single instructions that an Intel 386EX
ran in real mode, with its registers and memory before and after, in the public
domain. Whole they are 590 MB. This takes the first 40 KB of each, up to 120
cases, about 38 MB in all, and writes them as one file that a test in C reads
in one go. It is never committed: local/real386/cases.bin is where the tests
look for it (BUILDING.md).

OUTPUT is, in the byte order of a PC:

  u32          how many instructions there are, then for each
  char[12]     its name: the prefixes 66 and 67, the opcode, and behind a dot
               the group's number, with NULs after it
  then the cases, one after another, each

  u16 u16      its instruction, and its number in that one's file
  u8           1 for a scaled SIB byte without an index, which is undefined
  u8           the exception or interrupt it ends with, 255 for none
  u16          the flags that the instruction defines
  u32          where the exception's flags were pushed
  u32 x 17     the registers before, in the order of REGISTERS
  u32 x 17     and after
  u16 u16      how many bytes of memory it finds, and how many it leaves changed
  (u32, u8)    the address and the value of each of the first, then the others

A case ends once the HLT behind its instruction has run, or the first one that
its exception's handler has.
"""

import concurrent.futures
import csv
import io
import json
import os
import struct
import sys
import time
import urllib.request
import zlib

COMMIT = "96d4dca7dca4111928391204e0bec7b15ebae757"
RAW = f"https://raw.githubusercontent.com/SingleStepTests/80386/{COMMIT}/"
TREE = f"https://api.github.com/repos/SingleStepTests/80386/git/trees/{COMMIT}?recursive=1"
FOLDER = "v1_ex_real_mode/"
FIRST_BYTES = 40 * 1024
CASES_MOST = 120
NO_EXCEPTION = 255
# As the files have them.
RECORDED = ("cr0", "cr3", "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp", "cs", "ds", "es",
            "fs", "gs", "ss", "eip", "eflags", "dr6", "dr7")
REGISTERS = tuple(name for name in RECORDED if name not in ("cr3", "dr6", "dr7"))
PREFIXES = {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3}


def get(url, first=None):
    request = urllib.request.Request(url)
    if first:
        request.add_header("Range", f"bytes=0-{first - 1}")
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=30) as answer:
                return answer.read()
        except OSError:
            if attempt == 3:
                raise
            time.sleep(1 + attempt)


def chunks(data, at, end):
    """Each whole chunk's (name, start, size) between AT and END."""
    while at + 8 <= end:
        size = struct.unpack_from("<I", data, at + 4)[0]
        if at + 8 + size > end:
            return
        yield data[at:at + 4], at + 8, size
        at += 8 + size


def registers(data, at):
    present, found = struct.unpack_from("<I", data, at)[0], {}
    for bit, name in enumerate(RECORDED):
        if present >> bit & 1:
            at += 4
            found[name] = struct.unpack_from("<I", data, at)[0]
    return found


def state(data, at, end):
    found = {"registers": {}, "bytes": []}
    for name, start, _ in chunks(data, at, end):
        if name == b"RG32":
            found["registers"] = registers(data, start)
        elif name == b"RAM ":
            count = struct.unpack_from("<I", data, start)[0]
            found["bytes"] = [struct.unpack_from("<IB", data, start + 4 + 5 * i)
                              for i in range(count)]
    return found


def cases(data):
    """The whole cases of a file, or of its first part."""
    for name, at, size in chunks(data, 0, len(data)):
        if name != b"TEST":
            continue
        case = {"number": struct.unpack_from("<I", data, at)[0], "exception": (NO_EXCEPTION, 0),
                "hash": ""}
        for part, start, length in chunks(data, at + 4, at + size):
            if part == b"INIT":
                case["before"] = state(data, start, start + length)
            elif part == b"FINA":
                case["after"] = state(data, start, start + length)
            elif part == b"EXCP":
                case["exception"] = struct.unpack_from("<BI", data, start)
            elif part == b"HASH":
                case["hash"] = data[start:start + length].hex()
        yield case


def is_odd(case, has_modrm):
    """Whether its address is a scaled SIB byte without an index."""
    found, before = dict(case["before"]["bytes"]), case["before"]["registers"]
    code = [found.get(before["cs"] * 16 + before["eip"] + i, 0) for i in range(18)]
    at = 0
    while at < 15 and code[at] in PREFIXES:
        at += 1
    wide = 0x67 in code[:at]
    at += 2 if code[at] == 0x0F else 1
    modrm, sib = code[at], code[at + 1]
    return (wide and has_modrm and modrm >> 6 != 3 and modrm & 7 == 4 and sib >> 3 & 7 == 4
            and sib >> 6 != 0)


def pack(index, case, row):
    before, after = case["before"], case["after"]
    first = [before["registers"].get(name, 0) for name in REGISTERS]
    last = [after["registers"].get(name, first[i]) for i, name in enumerate(REGISTERS)]
    exception, flags_at = case["exception"]
    defined = int(row["f_umask"], 16) if row.get("f_umask") else 0xFFFF
    packed = struct.pack("<HHBBHI", index, case["number"], is_odd(case, row.get("m") == "1"),
                         exception, defined, flags_at)
    packed += struct.pack("<34I", *first, *last)
    packed += struct.pack("<HH", len(before["bytes"]), len(after["bytes"]))
    return packed + b"".join(struct.pack("<IB", *each) for each in before["bytes"] + after["bytes"])


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    files = [entry["path"][len(FOLDER):] for entry in json.loads(get(TREE))["tree"]
             if entry["path"].startswith(FOLDER) and entry["type"] == "blob"]
    revoked = {line.strip().lower() for line in get(RAW + "revocation_list.txt").decode().split("\n")}
    table = {(row["op"].upper(), row["ex"]): row
             for row in csv.DictReader(io.StringIO(get(RAW + "80386.csv").decode()))}

    def fetch(name):
        data = zlib.decompressobj(31).decompress(get(RAW + FOLDER + name, FIRST_BYTES))
        return [case for case in cases(data) if case["hash"] not in revoked][:CASES_MOST]

    with concurrent.futures.ThreadPoolExecutor(24) as pool:
        found = list(pool.map(fetch, files))
    names = [name.split(".MOO")[0] for name in files]
    output = struct.pack("<I", len(names)) + b"".join(struct.pack("<12s", name.encode())
                                                      for name in names)
    packed = []
    for index, name in enumerate(names):
        opcode, _, group = name.partition(".")
        while opcode[:2] in ("66", "67") and len(opcode) > 2:
            opcode = opcode[2:]
        row = next(row for row in (table.get((opcode, group)), table.get((opcode, "")),
                                   table.get((opcode, "0"))) if row)
        packed += [pack(index, case, row) for case in found[index]]
    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[1])), exist_ok=True)
    with open(sys.argv[1], "wb") as cases_file:
        cases_file.write(output + b"".join(packed))
    print(f"{len(names)} instructions, {len(packed)} cases in {sys.argv[1]}")


if __name__ == "__main__":
    main()
