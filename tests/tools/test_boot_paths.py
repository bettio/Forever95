#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Which way forever95_add_qemu_test boots each test, read from the tree's own
test list (ctest --show-only=json-v1, so nothing runs): through QEMU's
Multiboot loader by default, a screenshot's too since the display driver sets
the mode itself, and from a GRUB image only for a test that takes SHOTS dumps
or says ISO. Each name given as IMAGE=<test> must boot from an image, each
DIRECT=<test> through -kernel; and a test that boots from an image with no
SHOTS dumps must be one of the IMAGE names, so that no test slips back to an
image unseen. The screenshot tests of a local build with Windows 95's assets
replay a hand image, by another script than the harness (forever95_add_shots_test),
and are left out.

  test_boot_paths.py CTEST BINARY_DIR [IMAGE=<test>|DIRECT=<test>]...
"""
import json
import subprocess
import sys


def main():
    ctest, binary_dir = sys.argv[1], sys.argv[2]
    wanted = [argument.split("=", 1) for argument in sys.argv[3:]]
    shown = subprocess.run([ctest, "--test-dir", binary_dir, "--show-only=json-v1"],
                           capture_output=True, text=True, check=True)
    commands = {test["name"]: test.get("command", [])
                for test in json.loads(shown.stdout).get("tests", [])}
    failures = []

    def path_of(name):
        command = commands.get(name)
        if command is None:
            return None
        if "--iso" in command:
            return "IMAGE"
        if "--kernel" in command:
            return "DIRECT"
        return "neither"

    for kind, name in wanted:
        found = path_of(name)
        if found != kind:
            failures.append(f"{name}: {found or 'no such test'}, not {kind}")

    named = {name for kind, name in wanted if kind == "IMAGE"}
    for name, command in sorted(commands.items()):
        if not any(argument.endswith("/run_qemu_test.py") for argument in command):
            continue
        twin_of = name.rsplit(".", 1)[0] if name.endswith(".486") else name
        if "--iso" in command and "--shot-dumps" not in command and twin_of not in named:
            failures.append(f"{name}: boots from an image with no SHOTS dumps, and is not named")

    for failure in failures:
        print(f"FAIL {failure}")
    print("boot_paths: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
