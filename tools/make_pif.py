#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Write a program information file for the DOS tests.

  make_pif.py --out FILE [--shape first|old|new] [--title TEXT] [--program PATH]
              [--directory PATH] [--params TEXT] [--params-386 TEXT]
              [--close-on-exit] [--no-warning] [--icon FILE,INDEX] [--cut SIZE]

The file has one of the three shapes a PIF has: "first", the 171h bytes of
fields every version has; "old", the 545 bytes Windows 3.x wrote, with a 286
section and a 386 one; "new", the default, Windows 95's 967 bytes, with the
386 section and its own. Fields not asked for are zero, but for what a
program's settings start as in Windows 95's own files: 640 KB at most, a
task in the background, both kinds of font with Auto, a toolbar.

--params goes into the first fields and, where there is a 386 section,
into it as well, as Windows writes them; --params-386 gives that section
parameters of its own. --no-warning needs Windows 95's section, which is
where a window's close is told not to ask, and --icon does, where the icon a
shell shows the file by is named. --cut keeps the file's first SIZE
bytes only: a file too short to be one, for the tests of what reads them.
"""

import argparse
import struct
import sys

FIRST_SIZE = 0x171
TITLE = (0x02, 30)
MEMORY_MOST = 0x20
PROGRAM = (0x24, 63)
FLAGS = 0x63
CLOSE_ON_EXIT = 0x10
DIRECTORY = (0x65, 64)
PARAMS = (0xA5, 64)

HEADER_SIZE = 22
LAST = 0xFFFF
SECTION_FIRST = b"MICROSOFT PIFEX"
SECTION_286 = b"WINDOWS 286 3.0"
SECTION_386 = b"WINDOWS 386 3.0"
SECTION_WINDOW = b"WINDOWS VMM 4.0"
SIZE_286 = 6
SIZE_386 = 0x68
SIZE_WINDOW = 0x1AC

PARAMS_386 = (0x28, 64)
ICON_FILE = (0x58, 80)
ICON_INDEX = 0xA8
TASK_FLAGS = 0xAA
TASK_BACKGROUND = 0x0002
TASK_NO_WARNING = 0x0010
FONT_FLAGS = 0xDE
FONT_ANY_AUTO = 0x001C
TOOLBAR_FLAGS = 0x12C
TOOLBAR_SHOWN_SAVED = 0x0003


def fail(message):
    print("make_pif: " + message, file=sys.stderr)
    sys.exit(1)


def put_text(image, field, text, at=0, pad=b"\0"):
    offset, size = field
    raw = text.encode("ascii")
    if len(raw) > size - (1 if pad == b"\0" else 0):
        fail("%r does not fit its %d bytes" % (text, size))
    image[at + offset:at + offset + size] = raw + pad * (size - len(raw))


def put_header(image, at, name, following, data, size):
    image[at:at + 16] = name + b"\0" * (16 - len(name))
    struct.pack_into("<HHH", image, at + 16, following, data, size)


def build(arguments):
    sections = {"first": [], "old": [(SECTION_286, SIZE_286), (SECTION_386, SIZE_386)],
                "new": [(SECTION_386, SIZE_386), (SECTION_WINDOW, SIZE_WINDOW)]}[arguments.shape]
    image = bytearray(FIRST_SIZE)
    places = {}

    put_text(image, TITLE, arguments.title, pad=b" ")
    struct.pack_into("<H", image, MEMORY_MOST, 640)
    put_text(image, PROGRAM, arguments.program)
    put_text(image, DIRECTORY, arguments.directory)
    put_text(image, PARAMS, arguments.params)
    if arguments.close_on_exit:
        image[FLAGS] |= CLOSE_ON_EXIT

    if sections:
        # As Windows lays them: a header for the first fields, then each section's header
        # with its data after it, the next header after that.
        image.extend(bytes(HEADER_SIZE))
        put_header(image, FIRST_SIZE, SECTION_FIRST, len(image), 0, FIRST_SIZE)
        for index, (name, size) in enumerate(sections):
            at = len(image)
            data = at + HEADER_SIZE
            last = index == len(sections) - 1
            image.extend(bytes(HEADER_SIZE + size))
            put_header(image, at, name, LAST if last else data + size, data, size)
            places[name] = data

    if SECTION_386 in places:
        own = arguments.params if arguments.params_386 is None else arguments.params_386
        put_text(image, PARAMS_386, own, at=places[SECTION_386])
    elif arguments.params_386 is not None:
        fail("--params-386 needs a shape with a 386 section")
    if SECTION_WINDOW in places:
        window = places[SECTION_WINDOW]
        task = TASK_BACKGROUND | (TASK_NO_WARNING if arguments.no_warning else 0)
        struct.pack_into("<H", image, window + TASK_FLAGS, task)
        struct.pack_into("<H", image, window + FONT_FLAGS, FONT_ANY_AUTO)
        struct.pack_into("<H", image, window + TOOLBAR_FLAGS, TOOLBAR_SHOWN_SAVED)
        if arguments.icon:
            file, comma, index = arguments.icon.rpartition(",")
            if not comma or not index.isdigit():
                fail("--icon is a file, a comma and an index")
            put_text(image, ICON_FILE, file, at=window)
            struct.pack_into("<H", image, window + ICON_INDEX, int(index))
    elif arguments.no_warning or arguments.icon:
        fail("--no-warning and --icon need Windows 95's shape")

    return bytes(image)


def main():
    parser = argparse.ArgumentParser(description="Write a program information file.")
    parser.add_argument("--out", required=True)
    parser.add_argument("--shape", choices=("first", "old", "new"), default="new")
    parser.add_argument("--title", default="")
    parser.add_argument("--program", default="")
    parser.add_argument("--directory", default="")
    parser.add_argument("--params", default="")
    parser.add_argument("--params-386")
    parser.add_argument("--close-on-exit", action="store_true")
    parser.add_argument("--no-warning", action="store_true")
    parser.add_argument("--icon")
    parser.add_argument("--cut", type=int)
    arguments = parser.parse_args()

    image = build(arguments)
    if arguments.cut is not None:
        if not 0 <= arguments.cut < len(image):
            fail("--cut %d is not inside the file's %d bytes" % (arguments.cut, len(image)))
        image = image[:arguments.cut]
    with open(arguments.out, "wb") as out:
        out.write(image)


if __name__ == "__main__":
    main()
