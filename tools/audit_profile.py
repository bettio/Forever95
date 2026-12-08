#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Show that a kernel image links none of the test controller, or no GUI.

The runtime kernel (ADR-063) is only a kernel without test code if nothing of
kernel/test ended up in it, and a stray call is enough to pull a whole file in.
The same holds for a serial build and the graphics code (ADR-068). The symbol
table says what was linked, static functions included, so the audit reads
that rather than the build description.
"""

import argparse
import re
import subprocess
import sys

# Every file in kernel/test defines at least one of these: the controller's
# API, the suite dispatcher, a suite (run_<name>_checks), and the context probe.
TEST_SYMBOL = re.compile(r"^(qemu_test_|suites_|context_probe|run_.*_checks$)")

# The public prefixes of kernel/gfx, kernel/display, and what only they need:
# the hash and the device window; and of the GUI's Win32 side: USER32, GDI32
# and the window system behind them (ADR-072); and of input, which only a
# window system consumes (ADR-080); and of the per-process LDT, which only
# 16-bit Windows programs, and so a window system, need (ADR-267).
GUI_SYMBOL = re.compile(
    r"^(gfx_|memfb_|lfb_|display_|sha256_|device_map_|paging_device_map|user32_|gdi32_|gui_"
    r"|input_|ps2_|i8042_|ldt_)")

PROFILES = {
    "test": ("PROFILE_AUDIT", "test_symbols", TEST_SYMBOL),
    "gui": ("SERIAL_AUDIT", "gui_symbols", GUI_SYMBOL),
}


def linked_symbols(nm, elf):
    output = subprocess.run([nm, elf], check=True, capture_output=True, text=True).stdout
    symbols = []
    for line in output.splitlines():
        fields = line.split()
        if fields:
            symbols.append(fields[-1])
    return symbols


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nm", required=True)
    parser.add_argument("--forbid", choices=sorted(PROFILES), default="test",
                        help="what the image must not link")
    parser.add_argument("elf", nargs="+")
    args = parser.parse_args()

    marker, label, pattern = PROFILES[args.forbid]
    found = set()
    for elf in args.elf:
        found.update(s for s in linked_symbols(args.nm, elf) if pattern.match(s))

    if found:
        print(f"{marker}: FAIL {label}=" + ",".join(sorted(found)[:8]))
        return 1

    print(f"{marker}: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
