#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The 16-bit test programs (ADR-274), built again and held to their bytes.

Each program is built twice more, in two directories of its own, from the
arguments file the build used, and all three must be the same bytes: no
path, time or other accident of a build may reach a file the tests hold
line by line. The built program must name neither the source tree nor the
build tree anywhere in it, and must keep the shape make_ne_fixture.py's
verify holds it to.

Usage: test_ne_fixtures.py TOOL SOURCE_DIR BUILD_DIR (ARGUMENTS_FILE PROGRAM)...
"""

import os
import subprocess
import struct
import sys
import tempfile

# Windows' own number for each mark that a module may have, not the tool's.
MARKS = {"3.10": 0x030A, "4.0": 0x0400}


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


def verifier_options(arguments_file):
    """The verifier's --import for each test library the build's --import named, its
    --module where the build gave the module a name of its own, and its --marked where the
    module is for another Windows than 3.10."""
    with open(arguments_file) as stream:
        lines = stream.read().split("\n")
    options = []
    for at, line in enumerate(lines):
        if line == "--import" and at + 2 < len(lines):
            options += ["--import", lines[at + 2]]
        if line == "--module" and at + 1 < len(lines):
            options += ["--module", lines[at + 1]]
        if line == "--marked" and at + 1 < len(lines):
            options += ["--marked", lines[at + 1]]
    return options


def main():
    tool, source_dir, build_dir = sys.argv[1:4]
    pairs = sys.argv[4:]
    faults = []
    for index in range(0, len(pairs), 2):
        arguments_file, program = pairs[index], pairs[index + 1]
        with open(program, "rb") as stream:
            built = stream.read()
        options = verifier_options(arguments_file)
        marked = options[options.index("--marked") + 1] if "--marked" in options else "3.10"
        header = struct.unpack_from("<I", built, 0x3C)[0]
        if struct.unpack_from("<H", built, header + 0x3E)[0] != MARKS[marked]:
            faults.append("%s is not marked for Windows %s" % (os.path.basename(program), marked))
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
        result = subprocess.run([sys.executable, "-I", tool, "verify", program, "--name",
                                 os.path.basename(program)[:-len(".EXE")]] + options,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(result.stdout.strip())
        if result.returncode != 0:
            faults.append(result.stdout.strip())
    for fault in faults:
        print("FAULT: " + fault)
    print("ne_fixtures: %s" % ("FAIL" if faults else "PASS"))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
