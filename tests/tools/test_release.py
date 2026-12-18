#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold that release/ gets only release images, and none made from local/.

  test_release.py NINJA BUILD_DIR SOURCE_DIR

The images meant for release go in <tree>/release/ (ADR-461), made only by
the release target, which the default build leaves out. The build's own
graph says what each target reaches: release must reach the Setup CD in
release/, the default build must reach nothing in release/, and nothing
release reaches may come from local/, where Microsoft's files are, by either
name local/ has (a worktree's link to it, or where the link leads).
"""
import os
import subprocess
import sys

SETUP_CD = "release/forever95-setup.iso"


def inputs(ninja, build, target):
    """Everything @p target reaches, as build.ninja names it."""
    result = subprocess.run([ninja, "-C", build, "-t", "inputs", target],
                            capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"ninja -t inputs {target}: {result.stderr.strip()}")
    return set(result.stdout.split())


def main():
    ninja, build, source = sys.argv[1], sys.argv[2], sys.argv[3]
    failures = []
    default = inputs(ninja, build, "all")
    try:
        release = inputs(ninja, build, "release")
    except RuntimeError as error:
        release = set()
        failures.append(str(error))

    if SETUP_CD not in release:
        failures.append(f"release does not make {SETUP_CD}")
    for path in sorted(default):
        if path.startswith("release/"):
            failures.append(f"the default build makes {path}")
    local = os.path.join(source, "local")
    roots = {local + os.sep, os.path.realpath(local) + os.sep}
    for path in sorted(release):
        absolute = path if os.path.isabs(path) else os.path.join(build, path)
        if any(name.startswith(root) for name in (absolute, os.path.realpath(absolute))
               for root in roots):
            failures.append(f"release reaches {path}, from local/")

    images = sorted(path for path in release if path.startswith("release/"))
    print(f"release: {', '.join(images) or 'no images'}")
    for failure in failures:
        print(f"FAIL {failure}")
    print("release: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
