#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Build and verify a DOS test program with Open Watcom.

  make_dos_fixture.py build [@ARGS] --watcom DIR --name NAME --out FILE --objdir DIR
                            [--com] [--include DIR]... SOURCE...
  make_dos_fixture.py verify FILE [--com]

"build" compiles each .c with wcc and each .asm with wasm, links the objects
with wlink as an MZ program, or with --com as a .COM image, and verifies it.
Every flag lives here, so the test that rebuilds a program to compare its
bytes runs the very command the build ran: CMake writes a build's arguments
to a file and names it with @.

The program links no Watcom runtime and reads no library: the kit's startup,
first among the sources, is its entry. The flags are the ones the programs
were built with when Windows 95 ran them, so the same sources give the same
bytes.

"verify" holds a built file to the shape the tests rely on. An MZ program:
its header's sizes match the file, its entry and stack lie in its image, and
it asks for all memory, which the kit's startup gives back. A .COM image:
no MZ signature (DOS would load it as an MZ program whatever its name), and
room left in its 64 KiB segment for the PSP and a stack.
"""

import argparse
import os
import struct
import subprocess
import sys

# -fr: no error file beside wherever the build runs; -we: a warning fails it;
# -fpi87: the coprocessor's instructions as they are, with no emulator's marks.
C_FLAGS = ["-q", "-bt=dos", "-ms", "-0", "-zl", "-s", "-wx", "-we", "-d0", "-fr"]
ASM_FLAGS = ["-q", "-fr", "-fpi87"]

MZ_SIGNATURES = (b"MZ", b"ZM")
PARAGRAPH = 16
PAGE = 512
MZ_HEADER_SIZE = 0x1C
NO_MAXIMUM = 0xFFFF
# A .COM is loaded at offset 100h of its segment, after the PSP, and its
# stack starts at the segment's top: an image past FF00h leaves it no room.
COM_LIMIT = 0x10000 - 0x100 - 0x100


def fail(message):
    print("make_dos_fixture: " + message, file=sys.stderr)
    sys.exit(1)


def run(command, env):
    result = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True)
    if result.returncode != 0:
        fail("%s failed:\n%s" % (os.path.basename(command[0]), result.stdout))


def verify_mz(path, data):
    if len(data) < MZ_HEADER_SIZE or data[:2] != b"MZ":
        fail("%s: no MZ header" % path)
    (last_page, pages, relocations, header_paragraphs, minimum, maximum, ss, sp, _, ip, cs,
     _) = struct.unpack_from("<HHHHHHHHHHHH", data, 2)
    size = pages * PAGE - ((PAGE - last_page) if last_page else 0)
    if size != len(data):
        fail("%s: the header says %d bytes, the file has %d" % (path, size, len(data)))
    image = size - header_paragraphs * PARAGRAPH
    if image <= 0:
        fail("%s: no image after its header" % path)
    if cs * PARAGRAPH + ip >= image:
        fail("%s: entry %04X:%04X outside its image" % (path, cs, ip))
    if ss * PARAGRAPH + sp > image + minimum * PARAGRAPH:
        fail("%s: stack %04X:%04X outside its memory" % (path, ss, sp))
    if maximum != NO_MAXIMUM:
        fail("%s: asks for %04Xh paragraphs at most, not all memory" % (path, maximum))
    print("dos_fixture: %s size=%d kind=mz entry=%04X:%04X stack=%04X:%04X relocations=%d"
          % (os.path.basename(path), len(data), cs, ip, ss, sp, relocations))


def verify_com(path, data):
    if data[:2] in MZ_SIGNATURES:
        fail("%s: an MZ program, not a .COM image" % path)
    if not data or len(data) > COM_LIMIT:
        fail("%s: %d bytes, not 1 to %d" % (path, len(data), COM_LIMIT))
    print("dos_fixture: %s size=%d kind=com" % (os.path.basename(path), len(data)))


def verify(path, com):
    with open(path, "rb") as stream:
        data = stream.read()
    if com:
        verify_com(path, data)
    else:
        verify_mz(path, data)


def build(arguments):
    watcom = os.path.abspath(arguments.watcom)
    env = dict(os.environ)
    env["WATCOM"] = watcom
    env["PATH"] = os.path.join(watcom, "binl64") + os.pathsep + env.get("PATH", "")
    env["INCLUDE"] = os.path.join(watcom, "h")
    os.makedirs(arguments.objdir, exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(arguments.out)), exist_ok=True)
    includes = ["-i=" + directory for directory in arguments.include]
    objects = []
    for source in arguments.sources:
        stem, extension = os.path.splitext(os.path.basename(source))
        target = os.path.join(arguments.objdir, stem + ".obj")
        if target in objects:
            fail("two sources named %s" % stem)
        if extension == ".c":
            run(["wcc"] + C_FLAGS + includes + ["-fo=" + target, source], env)
        elif extension == ".asm":
            run(["wasm"] + ASM_FLAGS + ["-fo=" + target, source], env)
        else:
            fail("%s: not a .c or an .asm" % source)
        objects.append(target)

    directives = [
        "option quiet",
        "format dos com" if arguments.com else "format dos",
        "name '%s'" % os.path.abspath(arguments.out),
        "option map='%s'" % os.path.join(arguments.objdir, arguments.name + ".map"),
        "file " + ",".join("'%s'" % target for target in objects),
    ]
    script = os.path.join(arguments.objdir, arguments.name + ".lnk")
    with open(script, "w") as stream:
        stream.write("\n".join(directives) + "\n")
    run(["wlink", "@" + script], env)
    verify(arguments.out, arguments.com)


def main(argv):
    parser = argparse.ArgumentParser(fromfile_prefix_chars="@")
    commands = parser.add_subparsers(dest="command", required=True)

    builder = commands.add_parser("build", fromfile_prefix_chars="@")
    builder.add_argument("--watcom", required=True)
    builder.add_argument("--name", required=True)
    builder.add_argument("--out", required=True)
    builder.add_argument("--objdir", required=True)
    builder.add_argument("--com", action="store_true")
    builder.add_argument("--include", action="append", default=[])
    builder.add_argument("sources", nargs="+")

    verifier = commands.add_parser("verify")
    verifier.add_argument("file")
    verifier.add_argument("--com", action="store_true")

    arguments = parser.parse_args(argv)
    if arguments.command == "build":
        build(arguments)
    else:
        verify(arguments.file, arguments.com)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
