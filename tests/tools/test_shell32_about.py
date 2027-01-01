#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The about box's assets path, without Windows 95.

Builds a PE32 of my own whose DIALOG 14352 has the about box's controls
with texts of my own, and whose string table has the two formats; and a
Windows 95 registry of my own with the CurrentVersion key, beside another
key of that name that does not hold the owner. Then takes the values with
shell32_about.py and writes the include, which must say exactly those
texts, as C strings in code page 1252. A template with other controls, and
a file that is not a registry, must be refused.

  test_shell32_about.py TOOLS_DIR
"""
import os
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

IDS = [12297, 13568, 13579, 0xFFFF, 13581, 0xFFFF, 13575, 13576, 13095, 13570, 13571, 13580,
       13572, 1]
TEXTS = ["", "Made by %s", "", "Copyright ©2026 \"Me\"", "", "Licensed to:", "", "", "",
         "Memory:", "", "Tables:", "", "OK"]


def utf16(text):
    return text.encode("utf-16-le") + b"\0\0"


def dialog(ids, texts):
    style = 0x80C800C4
    data = struct.pack("<IIHhhhh", style, 0, len(ids), 20, 20, 228, 159)
    data += b"\0\0" + b"\0\0" + utf16("About %s") + struct.pack("<H", 8) + utf16("MS Sans Serif")
    for control_id, text in zip(ids, texts):
        while len(data) % 4:
            data += b"\0"
        data += struct.pack("<IIhhhhH", 0x50000080, 0, 52, 11, 145, 10, control_id)
        data += b"\xff\xff\x82\x00" + utf16(text) + b"\0\0"
    return data


def strings(block):
    data = b""
    for index in range(16):
        text = block.get(index, "")
        data += struct.pack("<H", len(text)) + text.encode("utf-16-le")
    return data


def pe_of(resources):
    """A PE32 with one section holding a resource tree: {type: {number: bytes}}."""
    rva = 0x1000
    tree = bytearray()
    leaves = []

    def directory(entries):
        start = len(tree)
        tree.extend(struct.pack("<IIHHHH", 0, 0, 0, 0, 0, len(entries)))
        slots = []
        for number in entries:
            slots.append(len(tree))
            tree.extend(struct.pack("<II", number, 0))
        return start, slots

    _, type_slots = directory(list(resources))
    for slot, kind in zip(type_slots, resources):
        start, number_slots = directory(list(resources[kind]))
        struct.pack_into("<I", tree, slot + 4, 0x80000000 | start)
        for number_slot, number in zip(number_slots, resources[kind]):
            language, language_slots = directory([1033])
            struct.pack_into("<I", tree, number_slot + 4, 0x80000000 | language)
            leaves.append((language_slots[0], resources[kind][number]))
    for slot, data in leaves:
        entry = len(tree)
        tree.extend(struct.pack("<IIII", 0, len(data), 0, 0))
        struct.pack_into("<I", tree, slot + 4, entry)
        while len(tree) % 4:
            tree.append(0)
        struct.pack_into("<I", tree, entry, rva + len(tree))
        tree.extend(data)

    header = bytearray(0x200)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    header[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", header, 0x44, 0x14C, 1, 0, 0, 0, 0xE0, 0x2102)
    optional = 0x58
    struct.pack_into("<H", header, optional, 0x10B)
    struct.pack_into("<II", header, optional + 112, rva, len(tree))
    section = optional + 0xE0
    header[section:section + 8] = b".rsrc\0\0\0"
    struct.pack_into("<IIII", header, section + 8, len(tree), rva, len(tree), 0x200)
    return bytes(header) + bytes(tree)


def key(name, values):
    body = name
    for value_name, text in values:
        body += struct.pack("<IIHH", 1, 0, len(value_name), len(text)) + value_name + text
    size = 20 + len(body)
    return struct.pack("<IIIHHI", size, 0, size, len(name), len(values), 0) + body


def registry():
    records = key(b"CurrentVersion", [(b"Version", b"Old")])
    records += key(b"CurrentVersion", [(b"ProductType", b"9"), (b"RegisteredOwner", b"Somebody"),
                                       (b"RegisteredOrganization", b"Somewhere \xe9"),
                                       (b"Version", b"System 9")])
    block = b"RGDB" + struct.pack("<I", 0x20 + len(records)) + b"\0" * 24 + records
    return b"CREG" + struct.pack("<II", 0x00010000, 0x20) + b"\0" * 20 + block


def run(tool, *arguments):
    return subprocess.run([sys.executable, "-I", tool] + list(arguments),
                          capture_output=True).returncode


def main():
    tool = os.path.join(sys.argv[1], "shell32_about.py")
    failures = []
    expected = "\n".join([
        '#define ABOUT_CAPTION "About %s"',
        '#define ABOUT_PRODUCT "Made by %s"',
        '#define ABOUT_SYSTEM "System 9 []"',
        '#define ABOUT_COPYRIGHT "Copyright \\xA9" "2026 \\"Me\\""',
        '#define ABOUT_LICENSED "Licensed to:"',
        '#define ABOUT_USER "Somebody"',
        '#define ABOUT_ORGANIZATION "Somewhere \\xE9"',
        '#define ABOUT_MEMORY "Memory:"',
        '#define ABOUT_RESOURCES "Tables:"',
        '#define ABOUT_KB "%s KiB"',
        '#define ABOUT_FREE "%d%% left"',
        '#define CONFIRM_RECYCLE_ONE "Bin \'%1\'?"',
        '#define CONFIRM_READ_ONLY "RO \'%1\'. %3"',
        '#define CONFIRM_SYSTEM "Sys \'%1\'.\\x0A%3"',
        '#define CONFIRM_PROGRAM "Prog \'%1\'. %3"',
        '#define CONFIRM_DELETE_ONE "Del \'%1\'?"',
        '#define CONFIRM_FOLDER "Folder \'%1\' and %3"',
        '#define CONFIRM_RECYCLE_MANY "Bin %1?"',
        '#define CONFIRM_DELETE_MANY "Del %1?"',
        '#define REPLACE_FILE "Has \'%2\'."',
        '#define REPLACE_READ_ONLY "Has RO \'%2\'."',
        '#define REPLACE_SYSTEM "Has sys \'%2\'."',
        '#define REPLACE_THERE "Swap this"',
        '#define REPLACE_WITH "for that?"',
        '#define REPLACE_DESCRIBED "%s\\x0A" "changed %s, %s"',
        '#define CONFIRM_DELETE_IT "Delete it?"',
        '#define CONFIRM_FOLDER_DELETE "all inside?"',
        '#define CONFIRM_RECYCLE_IT "Bin it?"',
        '#define CONFIRM_FOLDER_RECYCLE "bin all inside?"',
        '#define REPLACE_BYTES "%s B"',
        '#define CANNOT_COPY "No copy of %2: %1"',
        '#define CANNOT_MOVE "No move of %2: %1"',
        '#define CANNOT_RENAME "No rename of %2: %1"',
        '#define CANNOT_DELETE "No delete of %2: %1"',
        '#define CANNOT_REPLACE "No %2 made: %1"',
        '#define SAME_FILE "One file."',
        '#define SAME_FOLDER "One folder."',
        '#define IN_ITSELF "In itself."',
        '#define RENAME_ONE "One at a time."',
        '#define NAME_TAKEN "Taken."',
        '#define FILE_IN_WAY "A file."',
        '#define BAD_NAME "No name.\\x0AOther."',
        '#define REASON_MISSING "None there."',
        '#define REASON_DENIED "Denied.\\x0ALook."',
        '#define REASON_IN_USE "Shared."',
        '#define REASON_DISK_FULL "Full."',
        '#define REASON_FAILED "No write."',
        '#define MAKE_FOLDER "No %1.\\x0AMake it?"',
    ])

    with tempfile.TemporaryDirectory() as scratch:
        def path(name):
            return os.path.join(scratch, name)

        table = strings({12: "%s [%s]", 14: "%s KiB", 15: "%d%% left"})
        completing = {4: table, 5: strings({0: "%s\nchanged %s, %s", 1: "Delete it?",
                                            2: "all inside?", 3: "Bin it?", 4: "bin all inside?"}),
                      257: strings({0: "No %2 made: %1"}),
                      258: strings({1: "%s B"}),
                      259: strings({0: "No %1.\nMake it?"}),
                      377: strings({1: "No move of %2: %1", 2: "No copy of %2: %1",
                                    3: "No delete of %2: %1", 4: "No rename of %2: %1"}),
                      385: strings({2: "None there.", 5: "Denied.\nLook."}),
                      386: strings({13: "No write."}),
                      387: strings({0: "Shared."}),
                      392: strings({0: "Full.", 1: "One file.", 2: "One at a time.", 6: "In itself.",
                                    11: "Taken.", 12: "No name.\nOther.", 13: "One folder.",
                                    14: "A file."})}
        buttons = ([6, 12807, 7, 2], ["&Yes", "Yes to &All", "&No", "Cancel"])
        confirms = {
            1011: dialog(buttons[0] + [12291, 12292, 12293, 12294, 12295],
                         buttons[1] + ["Bin '%1'?", "RO '%1'. %3", "Sys '%1'.\n%3",
                                       "Prog '%1'. %3", "Del '%1'?"]),
            1012: dialog(buttons[0] + [12291], buttons[1] + ["Folder '%1' and %3"]),
            1013: dialog([6, 7, 12291, 12295], ["&Yes", "&No", "Bin %1?", "Del %1?"]),
            1014: dialog(buttons[0] + [12291, 12292, 12293, 0xFFFF, 0xFFFF, 0xFFFF],
                         buttons[1] + ["Has '%2'.", "Has RO '%2'.", "Has sys '%2'.", "",
                                       "Swap this", "for that?"]),
        }
        with open(path("SHELL32.DLL"), "wb") as out:
            out.write(pe_of({5: {14352: dialog(IDS, TEXTS), **confirms}, 6: completing}))
        with open(path("OTHER.DLL"), "wb") as out:
            out.write(pe_of({5: {14352: dialog(IDS[1:], TEXTS[1:]), **confirms},
                             6: completing}))
        one_line = dict(confirms)
        one_line[1014] = dialog([12291, 12292, 12293, 0xFFFF], ["A", "B", "C", "Swap this"])
        with open(path("ONELINE.DLL"), "wb") as out:
            out.write(pe_of({5: {14352: dialog(IDS, TEXTS), **one_line}, 6: completing}))
        no_program = dict(confirms)
        no_program[1011] = dialog([12291, 12292, 12293, 12295], ["A", "B", "C", "E"])
        with open(path("NOPROG.DLL"), "wb") as out:
            out.write(pe_of({5: {14352: dialog(IDS, TEXTS), **no_program}, 6: completing}))
        with open(path("SYSTEM.DAT"), "wb") as out:
            out.write(registry())

        if run(tool, "registry", path("SYSTEM.DAT"), path("REGISTRY")) != 0:
            failures.append("the registry was refused")
        elif open(path("REGISTRY"), encoding="utf-8").read() != (
                "Version=System 9\nRegisteredOwner=Somebody\n"
                "RegisteredOrganization=Somewhere é\n"):
            failures.append("the registry's values are not the CurrentVersion key's that holds the owner")
        if run(tool, "include", path("SHELL32.DLL"), path("REGISTRY"), path("about.inc")) != 0:
            failures.append("the include was not written")
        else:
            lines = open(path("about.inc")).read().splitlines()
            if "\n".join(line for line in lines if line.startswith("#define")) != expected:
                failures.append("the include does not say the template's, the table's and the registry's texts")
        if run(tool, "include", path("OTHER.DLL"), path("REGISTRY"), path("other.inc")) == 0:
            failures.append("a template with other controls was accepted")
        if run(tool, "include", path("ONELINE.DLL"), path("REGISTRY"), path("other.inc")) == 0:
            failures.append("a replace box with one line of its own was accepted")
        if run(tool, "include", path("NOPROG.DLL"), path("REGISTRY"), path("other.inc")) == 0:
            failures.append("a delete box without a program's headline was accepted")
        if run(tool, "registry", path("OTHER.DLL"), path("x")) == 0:
            failures.append("a file that is not a registry was accepted")

    for failure in failures:
        print("FAIL:", failure)
    print("shell32_about:", "FAIL" if failures else "PASS")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
