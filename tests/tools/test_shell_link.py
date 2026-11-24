#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/shell_link.py, held on the two links Windows 95 made for run 10's Q94PM.

Each comes out byte for byte from what it says: its target and the folders
on the way, their DOS dates and times, the target's times and size, the
volume's serial, and the Calculator's icon location.

  test_shell_link.py TOOLS_DIR Q94PM_TRACE
"""
import importlib.util
import os
import re
import sys

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def links_of(trace):
    parts = {}
    with open(trace, encoding="latin-1") as handle:
        for line in handle:
            match = re.match(r"Q94PM\|lnk\|c=(.*?)\|at=(\d+)\|b=([0-9A-F]+)", line)
            if match:
                parts.setdefault(match.group(1), {})[int(match.group(2))] = \
                    bytes.fromhex(match.group(3))
    return {name: b"".join(chunk for _, chunk in sorted(chunks.items()))
            for name, chunks in parts.items()}


def main():
    tools, trace = sys.argv[1], sys.argv[2]
    link = load(tools, "shell_link")
    failures = []
    measured = links_of(trace)
    folder = "C:\\WINDOWS\\Start Menu\\Programs\\W95T Q94"
    windows = ("WINDOWS", 0, 0x5D35, 0x60B9, True)
    times = (0x01BB91ACF42FDB00, 0x01DD77B8EB848000, 0x01BB91ACF42FDB00)

    notepad = link.link_bytes("C:\\WINDOWS\\NOTEPAD.EXE",
                              [windows, ("NOTEPAD.EXE", 0x8600, 0x2118, 0x5965, False)], folder,
                              "C:\\WINDOWS", 0x3D551322, times, 0x8600)
    calculator = link.link_bytes("C:\\WINDOWS\\CALC.EXE",
                                 [windows, ("CALC.EXE", 0xE800, 0x2118, 0x5965, False)], folder,
                                 "C:\\WINDOWS", 0x3D551322, times, 0xE800,
                                 icon_location="C:\\WINDOWS\\CALC.EXE", unused=0x18000073)
    if notepad != measured.get("Q94 Notepad.lnk"):
        failures.append("Notepad's link differs")
    if calculator != measured.get("Q94 Calculator.lnk"):
        failures.append("the Calculator's link differs")
    if link.relative_path("C:\\A\\B", "C:\\A\\X.EXE") != "..\\X.EXE":
        failures.append("a link one folder down reaches up once")

    for failure in failures:
        print("FAIL: " + failure)
    print("shell_link: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
