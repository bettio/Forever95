#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Hold the V86 monitor to its size (ADR-270): the bytes its objects add to a kernel.

Every object under kernel/arch/i386/vm86/ among those given is read with
objdump's section headers, and its code, constants, data and zeroed data
are summed. More than the limit is a failure.

Usage: vm86_size.py OBJDUMP LIMIT OBJECT_LIST
OBJECT_LIST is the build's objects, separated by semicolons as CMake lists them.
"""

import re
import subprocess
import sys

COUNTED = re.compile(r"^\.(text|rodata|data|bss)")
MONITOR = "/kernel/arch/i386/vm86/"


def section_bytes(objdump, path):
    output = subprocess.run([objdump, "-h", path], check=True, capture_output=True,
                            text=True).stdout
    total = 0
    for line in output.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[0].isdigit() and COUNTED.match(parts[1]):
            total += int(parts[2], 16)
    return total


def main(argv):
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 2
    objdump, limit = argv[1], int(argv[2])
    objects = [path for path in argv[3].split(";") if MONITOR in path.replace("\\", "/")]
    if not objects:
        print("VM86_SIZE: FAIL no monitor objects")
        return 1
    total = sum(section_bytes(objdump, path) for path in objects)
    verdict = "PASS" if total <= limit else "FAIL"
    print(f"VM86_SIZE: {verdict} {total} bytes in {len(objects)} objects, limit {limit}")
    return 0 if verdict == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
