#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold what Setup leaves of a SYSTEM.INI that a PC had before (ADR-719).

  check_system_ini.py IMAGE HAD OURS

IMAGE is the PC's disk after Setup, HAD the file it had and OURS the one of a
disk of our own. The file is byte for byte what it was, but for the program
that [boot]'s shell= names, and behind it stand a blank line and the section
[Forever95] as OURS has it.
"""
import os
import struct
import subprocess
import sys
from pathlib import Path


def main():
    image, had, ours = sys.argv[1:4]
    with open(image, "rb") as disk:
        first = struct.unpack_from("<I", disk.read(512), 454)[0]
    result = subprocess.run(["mtype", "-i", f"{image}@@{first * 512}", "::/WINDOWS/SYSTEM.INI"],
                            capture_output=True, env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
    before = Path(had).read_bytes()
    section = Path(ours).read_bytes().partition(b"[Forever95]")
    wanted = (before.replace(b"\r\nshell=Explorer.exe\r\n", b"\r\nshell=SHELL.EXE\r\n") +
              (b"" if before.endswith(b"\n") else b"\r\n") + b"\r\n" + section[1] + section[2])
    if before == wanted[:len(before)] or not section[1] or result.stdout != wanted:
        print(f"system_ini: FAIL\n{result.stdout!r}\nwhere it should be\n{wanted!r}")
        return 1
    print("system_ini: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
