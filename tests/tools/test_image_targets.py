#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Which build makes each boot image, read from the tree's own build graph
(ninja -t, so nothing is built) and test list (ctest --show-only=json-v1, so
nothing runs). A hand image, or its disk, is made by hand-images, and by the
default build only when a test boots it; and the default build makes every
image and disk a test boots, so that a plain build is all the tests need.
HAND says the tree makes hand images, so that a graph without any fails.

  test_image_targets.py NINJA CTEST BINARY_DIR [HAND]
"""
import json
import os
import re
import subprocess
import sys

HAND_IMAGE = re.compile(r"^tests/(hand|shots_image)\.[^/]*\.(iso|img)$")
BOOTED = ("--iso", "--drive", "--slave-drive", "--cd")


def main():
    ninja, ctest, binary_dir = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3])
    expect_hand = "HAND" in sys.argv[4:]
    failures = []

    def relative(path):
        return os.path.relpath(path, binary_dir) if os.path.isabs(path) else path

    def graph(tool, target):
        shown = subprocess.run([ninja, "-C", binary_dir, "-t", tool, target],
                               capture_output=True, text=True)
        if shown.returncode != 0:
            failures.append(f"ninja -t {tool} {target}: {shown.stderr.strip() or 'failed'}")
            return set()
        return {relative(line.rsplit(": ", 1)[0] if tool == "targets" else line)
                for line in shown.stdout.splitlines() if line.strip()}

    made = graph("targets", "all")
    default = graph("inputs", "all")
    by_hand = graph("inputs", "hand-images")

    shown = subprocess.run([ctest, "--test-dir", binary_dir, "--show-only=json-v1"],
                           capture_output=True, text=True, check=True)
    booted = {}
    for test in json.loads(shown.stdout).get("tests", []):
        command = test.get("command", [])
        for at, word in enumerate(command[:-1]):
            if word in BOOTED:
                booted.setdefault(relative(command[at + 1]), test["name"])

    hand = sorted(path for path in made if HAND_IMAGE.match(path))
    if expect_hand and not hand:
        failures.append("the build makes no hand image")
    for path in hand:
        if path not in by_hand:
            failures.append(f"{path}: not made by hand-images")
        if path in default and path not in booted:
            failures.append(f"{path}: made by the default build, and no test boots it")
    for path, name in sorted(booted.items()):
        if path in made and path not in default:
            failures.append(f"{path}: {name} boots it, and the default build does not make it")

    for failure in failures:
        print(f"FAIL {failure}")
    print("image_targets: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
