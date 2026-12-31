#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Build and verify a 16-bit Windows test program with Open Watcom.

  make_ne_fixture.py build [@ARGS] --watcom DIR --name NAME --out FILE --objdir DIR
                           [--module MODULE] [--stack N] [--heap N] [--cut N]
                           [--no-data] [--export NAME]...
                           [--include DIR]... SOURCE...
  make_ne_fixture.py verify FILE --name NAME [--module MODULE] [--marked 4.0]
                            [--import MODULE]...

"build" compiles each .c with wcc and each .asm with wasm, links the objects
with wlink, binds the resources of a .rc (at most one, compiled by wrc), marks
the module for Windows 3.10 or what --marked says, zeroes a version block's file date (wrc writes
the time it ran there) and verifies it. An .icon, a .cursor, a .bitmap or
a .corebitmap (OS/2 1.x's header) source is a picture drawn as character art,
in icon_gen.py's form (a bitmap's rows any length, all one), written as the
.ico, .cur or .bmp file of its name in the object directory, where the .rc
finds it; a .wav source goes there as it is. Every flag
lives here, so the test that rebuilds a program to compare its bytes runs the
very command the build ran: CMake writes a build's arguments to a file and
names it with @.

The program links no Watcom runtime: the kit's own startup is its entry, and
the only library wlink reads is the import library of KERNEL, USER, GDI and
KEYBOARD. Its description is its name, because wlink otherwise writes the
output's path there and two trees would build two different files.

"verify" holds a built file to the shape the tests rely on: an NE module for
Windows marked 3.10 (as Acrobat's SETUP.EXE is, which Windows 95 treats as a
3.x program) or what --marked says, its module name and description both NAME,
unless --module gives the module another, and imports from no module but
KERNEL, USER, GDI, KEYBOARD and those --import adds.
"""

import argparse
import os
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icon_gen  # noqa: E402

# -fr: no error file beside wherever the build runs; -we: a warning fails it.
C_FLAGS = ["-q", "-bt=windows", "-ms", "-zWs", "-zl", "-s", "-2", "-wx", "-we", "-d0", "-fr"]
# -fpi87: a coprocessor instruction stays itself, not an emulator's interrupt.
ASM_FLAGS = ["-q", "-2", "-fpi87", "-fr"]
# -k: the segments stay in wlink's order; -x: only the include paths given.
RC_FLAGS = ["-q", "-bt=windows", "-x"]
BIND_FLAGS = ["-q", "-bt=windows", "-k", "-x"]
STARTUP = "w16start"
# Character art and the file each becomes for a .rc.
PICTURES = {".icon": ".ico", ".cursor": ".cur", ".bitmap": ".bmp", ".corebitmap": ".bmp"}
# Files a .rc names that are taken as they are, as a WAVE resource's sound.
AS_THEY_ARE = (".wav",)
# A library's code runs on its callers' stacks, so its DS is not SS (-zu), and
# its exported functions' prologs load DS from AX, which KERNEL sets (-zW).
LIBRARY_C_FLAGS = ["-q", "-bt=windows", "-ms", "-zW", "-zu", "-zl", "-s", "-2", "-wx", "-we",
                   "-d0", "-fr"]
LIBRARY_ENTRY = "w16libentry"
LIBRARY_SYSTEM = [
    "option osname='Windows 16-bit'",
    "libpath '%WATCOM%/lib286'",
    "libpath '%WATCOM%/lib286/win'",
    "library windows",
    "option nocaseexact",
    "format windows dll",
]

DOS_SIGNATURE = b"MZ"
NE_SIGNATURE = b"NE"
LFANEW_OFFSET = 0x3C
NE_ENTRY_TABLE = 0x04
NE_SEGMENT_COUNT = 0x1C
NE_NONRESIDENT_SIZE = 0x20
NE_SEGMENT_TABLE = 0x22
NE_ALIGNMENT = 0x32
NE_RESIDENT_NAMES = 0x26
NE_MODULE_REFERENCES = 0x28
NE_IMPORTED_NAMES = 0x2A
NE_NONRESIDENT_NAMES = 0x2C
NE_MODULE_REFERENCE_COUNT = 0x1E
NE_TARGET_OS = 0x36
NE_EXPECTED_VERSION = 0x3E
NE_RESOURCE_TABLE = 0x24
# A version block's fixed part: its signature, 20 bytes in, then its file date 44 bytes on.
RT_VERSION = 0x8010
VERSION_SIGNATURE = 0xFEEF04BD
VERSION_FIXED_AT = 20
VERSION_DATE_AT = 44
TARGET_WINDOWS = 2
# The Windows a module may be marked for, as its header has it.
MARKS = {"3.10": 0x030A, "4.0": 0x0400}
SYSTEM_MODULES = ("KERNEL", "USER", "GDI", "KEYBOARD")


def fail(message):
    print("make_ne_fixture: " + message, file=sys.stderr)
    sys.exit(1)


def run(command, env):
    result = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True)
    if result.returncode != 0:
        fail("%s failed:\n%s" % (os.path.basename(command[0]), result.stdout))


def counted_string(data, at):
    length = data[at]
    return data[at + 1:at + 1 + length].decode("ascii"), at + 1 + length


def read_header(data):
    if data[:2] != DOS_SIGNATURE:
        fail("no MZ header")
    ne = struct.unpack_from("<I", data, LFANEW_OFFSET)[0]
    if ne + 0x40 > len(data) or data[ne:ne + 2] != NE_SIGNATURE:
        fail("no NE header")
    return ne


def imported_modules(data, ne):
    count = struct.unpack_from("<H", data, ne + NE_MODULE_REFERENCE_COUNT)[0]
    references = ne + struct.unpack_from("<H", data, ne + NE_MODULE_REFERENCES)[0]
    names = ne + struct.unpack_from("<H", data, ne + NE_IMPORTED_NAMES)[0]
    modules = []
    for index in range(count):
        offset = struct.unpack_from("<H", data, references + 2 * index)[0]
        modules.append(counted_string(data, names + offset)[0])
    return modules


def unstamp_versions(data, ne):
    """Zeroes each version block's file date, the time wrc ran, as Windows 95's own modules
    have it, so the same sources build the same bytes."""
    table = ne + struct.unpack_from("<H", data, ne + NE_RESOURCE_TABLE)[0]
    # A module with no resources has its resource table where its resident names start.
    if table == ne + struct.unpack_from("<H", data, ne + NE_RESIDENT_NAMES)[0]:
        return
    shift = struct.unpack_from("<H", data, table)[0]
    at = table + 2
    while True:
        kind, count = struct.unpack_from("<HH", data, at)
        if kind == 0:
            return
        for index in range(count):
            fixed = (struct.unpack_from("<H", data, at + 8 + 12 * index)[0] << shift) + \
                VERSION_FIXED_AT
            if kind == RT_VERSION and struct.unpack_from("<I", data, fixed)[0] == VERSION_SIGNATURE:
                struct.pack_into("<II", data, fixed + VERSION_DATE_AT, 0, 0)
        at += 8 + 12 * count


def rename_module(data, ne, module):
    """Gives the module its name in the resident names, as other linkers do: wlink cuts one at
    eight characters. The tables after it move, and the segments when the room before them ends."""
    at = ne + struct.unpack_from("<H", data, ne + NE_RESIDENT_NAMES)[0]
    if at != ne + struct.unpack_from("<H", data, ne + NE_RESOURCE_TABLE)[0]:
        fail("a module with resources keeps the name wlink gave it")
    grown = len(module) - data[at]
    nonresident = struct.unpack_from("<I", data, ne + NE_NONRESIDENT_NAMES)[0]
    end = nonresident + struct.unpack_from("<H", data, ne + NE_NONRESIDENT_SIZE)[0]
    shift = struct.unpack_from("<H", data, ne + NE_ALIGNMENT)[0]
    segments = [ne + struct.unpack_from("<H", data, ne + NE_SEGMENT_TABLE)[0] + 8 * index
                for index in range(struct.unpack_from("<H", data, ne + NE_SEGMENT_COUNT)[0])]
    first = min(struct.unpack_from("<H", data, segment)[0] for segment in segments
                if struct.unpack_from("<H", data, segment)[0] != 0) << shift
    units = max(0, -(-(end + grown - first) >> shift))
    tables = bytes([len(module)]) + module.encode("ascii") + data[at + 1 + data[at]:end]
    body = data[first:]
    for offset in (NE_MODULE_REFERENCES, NE_IMPORTED_NAMES, NE_ENTRY_TABLE):
        struct.pack_into("<H", data, ne + offset,
                         struct.unpack_from("<H", data, ne + offset)[0] + grown)
    struct.pack_into("<I", data, ne + NE_NONRESIDENT_NAMES, nonresident + grown)
    for segment in segments:
        sector = struct.unpack_from("<H", data, segment)[0]
        if sector != 0:
            struct.pack_into("<H", data, segment, sector + units)
    data[at:] = tables.ljust(first + (units << shift) - at, b"\0") + body


def mark(path, module, cut, marked):
    with open(path, "rb") as stream:
        data = bytearray(stream.read())
    ne = read_header(data)
    if module is not None:
        rename_module(data, ne, module)
    struct.pack_into("<H", data, ne + NE_EXPECTED_VERSION, MARKS[marked])
    unstamp_versions(data, ne)
    with open(path, "wb") as stream:
        stream.write(data[:len(data) - cut])


def verify(path, name, described, imports, marked):
    with open(path, "rb") as stream:
        data = stream.read()
    ne = read_header(data)
    if data[ne + NE_TARGET_OS] != TARGET_WINDOWS:
        fail("%s: not for Windows" % path)
    if struct.unpack_from("<H", data, ne + NE_EXPECTED_VERSION)[0] != MARKS[marked]:
        fail("%s: not marked for Windows %s" % (path, marked))
    module = counted_string(data, ne + struct.unpack_from("<H", data, ne + NE_RESIDENT_NAMES)[0])[0]
    if module != name:
        fail("%s: module name %r, not %r" % (path, module, name))
    nonresident = struct.unpack_from("<I", data, ne + NE_NONRESIDENT_NAMES)[0]
    description = counted_string(data, nonresident)[0]
    if description != described:
        fail("%s: description %r, not %r" % (path, description, described))
    allowed = set(SYSTEM_MODULES) | set(imports)
    modules = imported_modules(data, ne)
    strays = [module for module in modules if module not in allowed]
    if strays:
        fail("%s: imports from %s" % (path, ", ".join(strays)))
    print("ne_fixture: %s size=%d imports=%s" % (name, len(data), ",".join(modules)))


def build(arguments):
    watcom = os.path.abspath(arguments.watcom)
    env = dict(os.environ)
    env["WATCOM"] = watcom
    env["PATH"] = os.path.join(watcom, "binl64") + os.pathsep + env.get("PATH", "")
    env["INCLUDE"] = os.path.join(watcom, "h", "win") + os.pathsep + os.path.join(watcom, "h")
    os.makedirs(arguments.objdir, exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(arguments.out)), exist_ok=True)

    includes = ["-i=" + os.path.join(watcom, "h", "win"), "-i=" + os.path.join(watcom, "h")]
    includes += ["-i=" + directory for directory in arguments.include]
    for source in arguments.sources:
        stem, extension = os.path.splitext(os.path.basename(source))
        if extension in (".bitmap", ".corebitmap"):
            data = icon_gen.bitmap_file(source, core=extension == ".corebitmap")
        elif extension in PICTURES:
            data = icon_gen.picture_file(icon_gen.icon_from_art(source, 32)
                                         if extension == ".icon"
                                         else icon_gen.cursor_from_art(source))
        elif extension in AS_THEY_ARE:
            with open(source, "rb") as stream:
                data = stream.read()
        else:
            continue
        with open(os.path.join(arguments.objdir, stem + PICTURES.get(extension, extension)),
                  "wb") as stream:
            stream.write(data)
    objects = []
    resources = None
    for source in arguments.sources:
        stem, extension = os.path.splitext(os.path.basename(source))
        target = os.path.join(arguments.objdir, stem + ".obj")
        if extension in PICTURES or extension in AS_THEY_ARE:
            continue
        if extension == ".rc":
            if resources is not None:
                fail("%s: a module takes one .rc" % source)
            resources = os.path.join(arguments.objdir, stem + ".res")
            run(["wrc"] + RC_FLAGS + includes + ["-i=" + os.path.abspath(arguments.objdir), "-r",
                                                 "-fo=" + resources, source], env)
            continue
        if target in objects:
            fail("two sources named %s" % stem)
        if extension == ".c":
            flags = LIBRARY_C_FLAGS if arguments.library else C_FLAGS
            run(["wcc"] + flags + includes + ["-fo=" + target, source], env)
        elif extension == ".asm":
            run(["wasm"] + ASM_FLAGS + ["-fo=" + target, source], env)
        else:
            fail("%s: not a .c, an .asm, an .rc, a picture or a sound" % source)
        objects.append(target)

    directives = [
        "option quiet",
    ]
    # A library is Watcom's windows_dll system without its own libentry.obj,
    # which would bring its C runtime: the kit's LibEntry is the entry.
    directives += LIBRARY_SYSTEM if arguments.library else ["system windows"]
    directives += [
        "name '%s'" % os.path.abspath(arguments.out),
        "option description '%s'" % arguments.name,
    ]
    if not arguments.library:
        directives.append("option stack=%d" % arguments.stack)
    if arguments.no_data:
        directives.append("option noautodata")
    directives += ["export " + name for name in arguments.exports]
    directives += [
        "option heapsize=%d" % arguments.heap,
        "option start=" + (LIBRARY_ENTRY if arguments.library else STARTUP),
        "file " + ",".join("'%s'" % target for target in objects),
    ]
    directives += ["import %s %s.%s" % (entry, module, entry) for entry, module in arguments.imports]
    script = os.path.join(arguments.objdir, arguments.name + ".lnk")
    with open(script, "w") as stream:
        stream.write("\n".join(directives) + "\n")
    run(["wlink", "@" + script], env)
    if resources is not None:
        run(["wrc"] + BIND_FLAGS + [resources, os.path.abspath(arguments.out)], env)

    mark(arguments.out, arguments.module, arguments.cut, arguments.marked)
    verify(arguments.out, arguments.module or arguments.name, arguments.name,
           [module for _, module in arguments.imports], arguments.marked)


def main(argv):
    parser = argparse.ArgumentParser(fromfile_prefix_chars="@")
    commands = parser.add_subparsers(dest="command", required=True)

    builder = commands.add_parser("build", fromfile_prefix_chars="@")
    builder.add_argument("--watcom", required=True)
    builder.add_argument("--name", required=True)
    builder.add_argument("--out", required=True)
    builder.add_argument("--objdir", required=True)
    builder.add_argument("--stack", type=int, default=16384)
    builder.add_argument("--heap", type=int, default=4096)
    builder.add_argument("--include", action="append", default=[])
    builder.add_argument("--library", action="store_true")
    builder.add_argument("--no-data", action="store_true", help="a library without a DGROUP")
    builder.add_argument("--export", dest="exports", action="append", default=[],
                         help="an assembler routine to export")
    builder.add_argument("--module", help="the module's name, where it is not NAME")
    builder.add_argument("--marked", choices=sorted(MARKS), default="3.10",
                         help="the Windows the module is marked for")
    builder.add_argument("--cut", type=int, default=0, help="bytes the file lacks at its end")
    builder.add_argument("--import", dest="imports", nargs=2, action="append", default=[],
                         metavar=("ENTRY", "MODULE"))
    builder.add_argument("sources", nargs="+")

    verifier = commands.add_parser("verify")
    verifier.add_argument("file")
    verifier.add_argument("--name", required=True)
    verifier.add_argument("--module")
    verifier.add_argument("--marked", choices=sorted(MARKS), default="3.10")
    verifier.add_argument("--import", dest="imports", action="append", default=[])

    arguments = parser.parse_args(argv)
    if arguments.command == "build":
        build(arguments)
    else:
        verify(arguments.file, arguments.module or arguments.name, arguments.name,
               arguments.imports, arguments.marked)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
