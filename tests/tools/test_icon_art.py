#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Character art that names its own colours.

Writes a 32x32 and a 16x16 picture in dozens of colours of their own, keyed
by digits and letters as the high-colour icons are, and follows each way the
art leaves the tree: icon_gen.py reads every pixel's colour and the mask and
takes the picture as 8 bits deep; program_art.py makes an icon of two 8-bit
pictures, each with a table of only the colours its art names, which reads
back pixel for pixel, and of a third, 48x48, where there is one; a clear
pixel is black, which no colour of the art has to be;
icon_gen.picture_file does the same for one picture, and program_art.py's
ico16 for a small one alone.
Art in the 16 standard colours keeps its 4-bit form everywhere. Art whose
colours no blank line ends, that names a character twice or uses one it
never named, is refused, and so is own-colour art for a bitmap.

  test_icon_art.py TOOLS_DIR
"""
import importlib.util
import os
import struct
import sys
import tempfile

sys.dont_write_bytecode = True

KEYS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def own_palette(count, standard):
    """count colours, none of them standard, each keyed by a character of its own."""
    palette = {}
    rgb = 0x102030
    for key in KEYS[:count]:
        while rgb in standard:
            rgb += 0x030507
        palette[key] = rgb
        rgb += 0x030507
    return palette


def rows_using(size, keys):
    """A clear border round a field that goes through every key."""
    rows = []
    for y in range(size):
        row = ""
        for x in range(size):
            border = x in (0, size - 1) or y in (0, size - 1)
            row += "." if border else keys[(x + 3 * y) % len(keys)]
        rows.append(row)
    return rows


def write_art(path, palette, rows, blank=True):
    with open(path, "w", encoding="ascii") as out:
        for key, rgb in palette.items():
            out.write(f"{key} #{rgb:06X}\n")
        if palette and blank:
            out.write("\n")
        out.write("\n".join(rows) + "\n")


def matches(picture, palette, rows):
    """The picture is the art: clear, and black, where the art is clear, the named colour
    elsewhere."""
    for y, row in enumerate(rows):
        for x, key in enumerate(row):
            if key == "." and (picture.mask[y][x] != 1 or picture.xor[y][x] != 0):
                return False
            if key != "." and (picture.mask[y][x] != 0 or picture.xor[y][x] != palette[key]):
                return False
    return True


def refused(attempt):
    try:
        attempt()
    except SystemExit:
        return True
    return False


def main():
    tools = sys.argv[1]
    gen = load(tools, "icon_gen")
    art = load(tools, "program_art")
    failures = []

    def check(name, condition):
        if not condition:
            failures.append(name)

    def checked(name, attempt):
        try:
            return attempt()
        except (SystemExit, Exception) as error:
            failures.append(f"{name}: {error}")
            return None

    standard_colours = set(gen.PALETTE.values())
    large_colours = own_palette(58, standard_colours)
    small_colours = own_palette(22, standard_colours)
    large_rows = rows_using(32, list(large_colours))
    small_rows = rows_using(16, list(small_colours))
    plain_rows = rows_using(32, ["k", "w", "y", "Y"])
    plain16_rows = rows_using(16, ["k", "w"])

    with tempfile.TemporaryDirectory() as scratch:
        large, small = os.path.join(scratch, "own.txt"), os.path.join(scratch, "own16.txt")
        plain, plain16 = os.path.join(scratch, "std.txt"), os.path.join(scratch, "std16.txt")
        write_art(large, large_colours, large_rows)
        write_art(small, small_colours, small_rows)
        write_art(plain, {}, plain_rows)
        write_art(plain16, {}, plain16_rows)

        picture = checked("own colours read", lambda: gen.icon_from_art(large, 32))
        if picture is not None:
            check("every pixel of the 32x32 is its named colour",
                  matches(picture, large_colours, large_rows))
            check("own colours make an 8-bit picture", picture.bits == 8)
        picture16 = checked("own colours read at 16", lambda: gen.icon_from_art(small, 16))
        if picture16 is not None:
            check("every pixel of the 16x16 is its named colour",
                  matches(picture16, small_colours, small_rows))
        standard = checked("standard art read", lambda: gen.icon_from_art(plain, 32))
        if standard is not None:
            check("standard art stays a 4-bit picture", standard.bits == 4)
            check("standard art keeps its colours", matches(standard, gen.PALETTE, plain_rows))

        icon = os.path.join(scratch, "own.ico")
        if checked("an icon of own colours made", lambda: art.ico(large, small, icon)) is None \
                and os.path.exists(icon):
            data = open(icon, "rb").read()
            entries = [struct.unpack_from("<BBBBHHII", data, 6 + 16 * at) for at in range(2)]
            check("both pictures are 8-bit, colour count 0",
                  [(e[0], e[2], e[5]) for e in entries] == [(32, 0, 8), (16, 0, 8)])
            used = [struct.unpack_from("<I", data, e[7] + 32)[0] for e in entries]
            check("each table holds only its art's colours, and black", used == [59, 23])
            for size, palette, rows in ((32, large_colours, large_rows),
                                        (16, small_colours, small_rows)):
                back = checked(f"the {size}x{size} read back", lambda: gen.icon_from_file(icon, size))
                check(f"the {size}x{size} comes back pixel for pixel",
                      back is not None and matches(back, palette, rows))

        huge_rows = rows_using(48, list(small_colours))
        huge = os.path.join(scratch, "own48.txt")
        write_art(huge, small_colours, huge_rows)
        three = os.path.join(scratch, "three.ico")
        if checked("an icon of three pictures made",
                   lambda: art.ico(large, small, huge, three)) is None and os.path.exists(three):
            check("it has its three pictures", struct.unpack_from("<HHH", open(three, "rb").read(), 0)
                  == (0, 1, 3))
            for size, palette, rows in ((48, small_colours, huge_rows),
                                        (32, large_colours, large_rows),
                                        (16, small_colours, small_rows)):
                back = checked(f"the {size}x{size} of three read back",
                               lambda: gen.icon_from_file(three, size))
                check(f"the {size}x{size} of three comes back pixel for pixel",
                      back is not None and matches(back, palette, rows))
        check("a third picture of another size refused",
              refused(lambda: art.ico(large, small, large, os.path.join(scratch, "wrong3.ico"))))

        plain_icon = os.path.join(scratch, "std.ico")
        if checked("an icon of standard art made",
                   lambda: art.ico(plain, plain16, plain_icon)) is None and os.path.exists(plain_icon):
            data = open(plain_icon, "rb").read()
            entries = [struct.unpack_from("<BBBBHHII", data, 6 + 16 * at) for at in range(2)]
            check("standard art stays 4-bit, colour count 16",
                  [(e[2], e[5]) for e in entries] == [(16, 4), (16, 4)])
            back = checked("the standard icon read back", lambda: gen.icon_from_file(plain_icon, 32))
            check("the standard icon comes back pixel for pixel",
                  back is not None and matches(back, gen.PALETTE, plain_rows))

        small_icon = os.path.join(scratch, "small.ico")
        if checked("an icon of a small picture alone made",
                   lambda: art.ico16(small, small_icon)) is None and os.path.exists(small_icon):
            data = open(small_icon, "rb").read()
            check("it has one picture, 16 pixels", struct.unpack_from("<HHHBB", data, 0) ==
                  (0, 1, 1, 16, 16))
            back = checked("the small icon read back", lambda: gen.icon_from_file(small_icon, 16))
            check("the small icon comes back pixel for pixel",
                  back is not None and matches(back, small_colours, small_rows))
        check("a large picture refused for a small icon",
              refused(lambda: art.ico16(large, os.path.join(scratch, "wrong.ico"))))

        if picture is not None:
            one = os.path.join(scratch, "one.ico")
            with open(one, "wb") as out:
                out.write(checked("one picture's file made", lambda: gen.picture_file(picture)) or b"")
            back = checked("one picture's file read back", lambda: gen.icon_from_file(one, 32))
            check("one picture's file is 8-bit", os.path.getsize(one) > 22 and
                  struct.unpack_from("<H", open(one, "rb").read(), 22 + 14)[0] == 8)
            check("one picture's file comes back pixel for pixel",
                  back is not None and matches(back, large_colours, large_rows))
        if standard is not None:
            one = os.path.join(scratch, "one_std.ico")
            with open(one, "wb") as out:
                out.write(checked("a standard picture's file made",
                                  lambda: gen.picture_file(standard)) or b"")
            check("a standard picture's file stays 4-bit", os.path.getsize(one) > 22 and
                  struct.unpack_from("<H", open(one, "rb").read(), 22 + 14)[0] == 4)

        no_blank = os.path.join(scratch, "no_blank.txt")
        write_art(no_blank, small_colours, small_rows, blank=False)
        twice = os.path.join(scratch, "twice.txt")
        with open(twice, "w", encoding="ascii") as out:
            out.write("a #102030\na #405060\n\n" + "\n".join(rows_using(16, ["a"])) + "\n")
        unnamed = os.path.join(scratch, "unnamed.txt")
        write_art(unnamed, {"a": 0x102030}, rows_using(16, ["a", "b"]))
        for name, path in (("colours no blank line ends", no_blank),
                           ("a character named twice", twice),
                           ("a character never named", unnamed)):
            check(f"{name} refused by icon_gen", refused(lambda: gen.icon_from_art(path, 16)))
            check(f"{name} refused by program_art", refused(lambda: art.read_art(path, True)))
        bitmap = os.path.join(scratch, "own.bmp")
        check("own-colour art refused for a bitmap", refused(lambda: art.bmp(small, bitmap)))

    for failure in failures:
        print("FAIL:", failure)
    print("icon_art:", "FAIL" if failures else "PASS")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
