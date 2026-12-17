#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""What a configure writes. The build's own list files (the top one, those in
cmake/, and each directory an add_subdirectory names) write a file only
through forever95_write_if_changed, never with file(WRITE) or file(APPEND),
so that a configure leaves a file whose text has not changed as it was. The
function itself, run by cmake -P, writes a missing file, leaves one that holds
its text alone, writes one that differs, and keeps the text whole: its parts
joined, semicolons, @ and ${} as they are, line ends, an empty text.

  test_cmake_writes.py CMAKE SOURCE_DIR WORK_DIR
"""
import os
import re
import subprocess
import sys
from pathlib import Path

WRITE = re.compile(r"\bfile\(\s*(WRITE|APPEND)\b", re.IGNORECASE)
SUBDIRECTORY = re.compile(r"\badd_subdirectory\(\s*([^\s)$]+)", re.IGNORECASE)
HELPER = Path("cmake", "WriteIfChanged.cmake")
OLD = 1e9

SCRIPT = """include("${SOURCE}/cmake/WriteIfChanged.cmake")
set(file "${WORK}/written.txt")
if(STEP STREQUAL "plain")
    forever95_write_if_changed("${file}" "first\\n")
elseif(STEP STREQUAL "parts")
    forever95_write_if_changed("${file}" "a;b" " @SOURCE@ \\${SOURCE}" "\\r\\n" "")
elseif(STEP STREQUAL "empty")
    forever95_write_if_changed("${file}" "")
endif()
"""


def code(text):
    """The text without its comments: from a # outside a quoted argument to the line's end."""
    kept, at, quoted = [], 0, False
    while at < len(text):
        char = text[at]
        if quoted:
            if char == "\\":
                kept.append(text[at:at + 2])
                at += 2
                continue
            quoted = char != '"'
        elif char == '"':
            quoted = True
        elif char == "#":
            end = text.find("\n", at)
            at = len(text) if end < 0 else end
            continue
        kept.append(char)
        at += 1
    return "".join(kept)


def list_files(source):
    files = [source / "CMakeLists.txt"] + sorted((source / "cmake").glob("*.cmake"))
    for path in files:
        for directory in SUBDIRECTORY.findall(code(path.read_text(encoding="utf-8"))):
            listed = path.parent / directory / "CMakeLists.txt"
            if listed.exists() and listed not in files:
                files.append(listed)
    return files


def main():
    cmake, source, work = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
    failures = []

    for path in list_files(source):
        writes = len(WRITE.findall(code(path.read_text(encoding="utf-8"))))
        allowed = 1 if path == source / HELPER else 0
        if writes != allowed:
            failures.append(f"{path.relative_to(source)}: {writes} file(WRITE|APPEND), "
                            f"{allowed} allowed")

    work.mkdir(parents=True, exist_ok=True)
    script = work / "write.cmake"
    script.write_text(SCRIPT, encoding="utf-8")
    written = work / "written.txt"
    written.unlink(missing_ok=True)

    def step(name):
        done = subprocess.run([cmake, f"-DSOURCE={source}", f"-DWORK={work}", f"-DSTEP={name}",
                               "-P", str(script)], capture_output=True, text=True)
        if done.returncode != 0:
            failures.append(f"{name}: cmake -P failed: {done.stderr.strip()}")
        return done.returncode == 0

    def expect(what, condition):
        if not condition:
            failures.append(what)

    def kept(name, text):
        os.utime(written, (OLD, OLD))
        if step(name):
            expect(f"{name}: the same text written again", os.stat(written).st_mtime == OLD)
            expect(f"{name}: the text changed", written.read_bytes() == text)

    if step("plain"):
        expect("a missing file written", written.read_bytes() == b"first\n")
        kept("plain", b"first\n")
    parts = b"a;b @SOURCE@ ${SOURCE}\r\n"
    if step("parts"):
        expect("a file that differs written, its text whole", written.read_bytes() == parts)
        expect("a file that differs written anew", os.stat(written).st_mtime != OLD)
        kept("parts", parts)
    if step("empty"):
        expect("an empty text written", written.read_bytes() == b"")
        kept("empty", b"")

    for failure in failures:
        print(f"FAIL {failure}")
    print("cmake_writes: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
