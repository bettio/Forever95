#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The DOS test programs, built again and held to their bytes.

Each program is built twice more, in two directories of its own, from the
arguments file the build used, and all three must be the same bytes: no
path, time or other accident of a build may reach a file whose lines the
tests hold. The built program must name neither the source tree nor the
build tree anywhere in it, and must keep the shape make_dos_fixture.py's
verify holds it to.

Usage: test_dos_fixtures.py TOOL SOURCE_DIR BUILD_DIR (ARGUMENTS_FILE PROGRAM)...
"""

import os
import subprocess
import sys
import tempfile


def rebuild(tool, arguments_file, program, directory):
    name = os.path.basename(arguments_file)[:-len(".args")]
    out = os.path.join(directory, os.path.basename(program))
    result = subprocess.run([sys.executable, "-I", tool, "@" + arguments_file, "--out", out,
                             "--objdir", os.path.join(directory, "obj")],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode != 0:
        return name, None, result.stdout.strip()
    with open(out, "rb") as stream:
        return name, stream.read(), None


def main():
    tool, source_dir, build_dir = sys.argv[1:4]
    pairs = sys.argv[4:]
    faults = []
    for index in range(0, len(pairs), 2):
        arguments_file, program = pairs[index], pairs[index + 1]
        with open(program, "rb") as stream:
            built = stream.read()
        for tree in (source_dir, build_dir):
            if os.path.abspath(tree).encode() in built:
                faults.append("%s names %s" % (os.path.basename(program), tree))
        with tempfile.TemporaryDirectory() as first, tempfile.TemporaryDirectory() as second:
            for directory in (first, second):
                name, data, error = rebuild(tool, arguments_file, program, directory)
                if data is None:
                    faults.append("%s does not build again: %s" % (name, error))
                elif data != built:
                    faults.append("%s built again is not the same bytes" % name)
        shape = ["--com"] if program.upper().endswith(".COM") else []
        result = subprocess.run([sys.executable, "-I", tool, "verify", program] + shape,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(result.stdout.strip())
        if result.returncode != 0:
            faults.append(result.stdout.strip())
    for fault in faults:
        print("FAULT: " + fault)
    print("dos_fixtures: %s" % ("FAIL" if faults else "PASS"))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
