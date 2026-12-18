#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold that the default build leaves pc-installer's media to that target.

  test_pc_installer.py NINJA BUILD_DIR

pc-installer makes Setup's CD as it is published and the machines a person
installs it on; no test needs them, and each is tens or hundreds of MiB. The
build's own graph says what each target reaches: every medium below that
pc-installer reaches must be out of what `all` reaches, and the published CD
must be in. The machines are there only when their inputs are (FreeDOS from
bootstrap, Windows 95's files from local/).
"""
import subprocess
import sys

PUBLISHED = ("tests/f95setup.iso", "disks/setup/setup_published/F95SETUP.ISO")
MACHINES = ("disks/setup/setup_freedos_hand/C.IMG", "tests/hand.f95setup.img",
            "disks/setup/setup_win95_hand/C.IMG", "tests/hand.f95win95.img")


def inputs(ninja, build, target):
    """Everything @p target reaches, as build.ninja names it."""
    result = subprocess.run([ninja, "-C", build, "-t", "inputs", target],
                            capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"ninja -t inputs {target}: {result.stderr.strip()}")
    return set(result.stdout.split())


def main():
    ninja, build = sys.argv[1], sys.argv[2]
    failures = []
    default = inputs(ninja, build, "all")
    try:
        installer = inputs(ninja, build, "pc-installer")
    except RuntimeError as error:
        installer = set()
        failures.append(str(error))
    for medium in PUBLISHED:
        if medium not in installer:
            failures.append(f"pc-installer does not make {medium}")
    for medium in PUBLISHED + MACHINES:
        if medium in default:
            failures.append(f"the default build makes {medium}")
    machines = [medium for medium in MACHINES if medium in installer]
    print(f"pc_installer: {len(machines)} machine media in pc-installer")
    for failure in failures:
        print(f"FAIL {failure}")
    print("pc_installer: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
