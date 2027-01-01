#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""What Windows 95's about box and confirmation boxes say, for a local build that says it too.

    shell32_about.py registry SYSTEM.DAT OUT
    shell32_about.py include SHELL32.DLL REGISTRY OUT

ShellAboutA's box is SHELL32's DIALOG 14352. Its labels are the template's
own texts, its numbers are formatted by the strings 62 and 63 of the same
DLL, the system's line by string 60 (the name, then what a debugging build
adds, nothing in a retail one), and the system's name and whom it is
licensed to come from the registry's HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion
(Version, RegisteredOwner, RegisteredOrganization).

SHFileOperationA's confirmation boxes are DIALOGs 1011-1014: their
headlines are the templates' texts, with places the strings 64-68 and 4113
complete. Its box for what could not be done says one of the strings 6017 to
6020 or 4096, completed by the reason; the one that asks for a folder 4128.

"registry" takes those three values out of a Windows 95 SYSTEM.DAT into a
small text file, so that the rest of the registry never leaves the disk
image. "include" writes the C include kernel/win32/shell32/about.c and
file_op.c read in place of their own texts (FOREVER95_WIN95_ABOUT). The
texts are Microsoft's: both files belong in the directory
tools/win95-assets.sh fills, which git ignores.
"""
import struct
import sys

ABOUT_DIALOG = 14352
# The template's controls, in order, as about.c lays them out: a mismatch
# would put Windows 95's texts in the wrong places.
ABOUT_IDS = [12297, 13568, 13579, 0xFFFF, 13581, 0xFFFF, 13575, 13576, 13095,
             13570, 13571, 13580, 13572, 1]
STRING_SYSTEM = 60
STRING_KB = 62
STRING_FREE = 63
REGISTRY_VALUES = ["Version", "RegisteredOwner", "RegisteredOrganization"]
# The confirmation boxes' words file_op.c fills in: each a template's
# control's text, by the template and the control...
CONFIRM_TEXTS = [
    ("CONFIRM_RECYCLE_ONE", 1011, 12291),
    ("CONFIRM_READ_ONLY", 1011, 12292),
    ("CONFIRM_SYSTEM", 1011, 12293),
    ("CONFIRM_PROGRAM", 1011, 12294),
    ("CONFIRM_DELETE_ONE", 1011, 12295),
    ("CONFIRM_FOLDER", 1012, 12291),
    ("CONFIRM_RECYCLE_MANY", 1013, 12291),
    ("CONFIRM_DELETE_MANY", 1013, 12295),
    ("REPLACE_FILE", 1014, 12291),
    ("REPLACE_READ_ONLY", 1014, 12292),
    ("REPLACE_SYSTEM", 1014, 12293),
]
# ...box 1014's two lines without an id of their own, in order...
REPLACE_LINES = ["REPLACE_THERE", "REPLACE_WITH"]
# ...and the strings that complete them.
CONFIRM_STRINGS = [
    ("REPLACE_DESCRIBED", 64),
    ("CONFIRM_DELETE_IT", 65),
    ("CONFIRM_FOLDER_DELETE", 66),
    ("CONFIRM_RECYCLE_IT", 67),
    ("CONFIRM_FOLDER_RECYCLE", 68),
    ("REPLACE_BYTES", 4113),
    # What could not be done, "Cannot copy %2: %1", and the reasons: 6144 and
    # the error's number, or SHFileOperationA's own.
    ("CANNOT_COPY", 6018),
    ("CANNOT_MOVE", 6017),
    ("CANNOT_RENAME", 6020),
    ("CANNOT_DELETE", 6019),
    ("CANNOT_REPLACE", 4096),
    ("SAME_FILE", 6257),
    ("SAME_FOLDER", 6269),
    ("IN_ITSELF", 6262),
    ("RENAME_ONE", 6258),
    ("NAME_TAKEN", 6267),
    ("FILE_IN_WAY", 6270),
    ("BAD_NAME", 6268),
    ("REASON_MISSING", 6146),
    ("REASON_DENIED", 6149),
    ("REASON_IN_USE", 6176),
    ("REASON_DISK_FULL", 6256),
    ("REASON_FAILED", 6173),
    # A folder that a copy needs and that is not there.
    ("MAKE_FOLDER", 4128),
]


def fail(message):
    sys.stderr.write("shell32_about: " + message + "\n")
    sys.exit(1)


# ---- Windows 95's registry: CREG, its keys' values in RGDB blocks ----------------------------

def registry_values(data):
    """The values of the CurrentVersion key that holds RegisteredOwner, by name."""
    if data[:4] != b"CREG":
        fail("not a Windows 95 registry (no CREG)")
    found = None
    at = data.find(b"RGDB")
    while at >= 0:
        size = struct.unpack_from("<I", data, at + 4)[0]
        end = min(at + size, len(data))
        record = at + 0x20
        while record + 20 <= end:
            record_size, _, used, name_length, count, _ = struct.unpack_from(
                "<IIIHHI", data, record)
            if record_size < 20 or record + record_size > end:
                break
            # A record's values end where its used bytes do, inside the record.
            limit = record + min(used, record_size)
            name = data[record + 20:record + 20 + name_length]
            values = {}
            value = record + 20 + name_length
            for _ in range(count):
                if value + 12 > limit:
                    break
                kind, _, value_name_length, value_length = struct.unpack_from(
                    "<IIHH", data, value)
                start = value + 12
                value = start + value_name_length + value_length
                if value > limit:
                    break
                value_name = data[start:start + value_name_length]
                values[value_name.decode("cp1252", "replace")] = (
                    kind, data[start + value_name_length:value])
            if name == b"CurrentVersion" and "RegisteredOwner" in values:
                if found is not None:
                    fail("two CurrentVersion keys hold RegisteredOwner")
                found = values
            record += record_size
        at = data.find(b"RGDB", at + 4)
    if found is None:
        fail("no CurrentVersion key with RegisteredOwner")
    texts = {}
    for name in REGISTRY_VALUES:
        kind, content = found.get(name, (1, b""))
        if kind != 1:
            fail(name + " is not a string")
        texts[name] = content.split(b"\0")[0].decode("cp1252")
    return texts


def write_registry(system_dat, out):
    texts = registry_values(open(system_dat, "rb").read())
    with open(out, "w", encoding="utf-8") as handle:
        for name in REGISTRY_VALUES:
            if "\n" in texts[name]:
                fail(name + " runs over a line")
            handle.write("%s=%s\n" % (name, texts[name]))


def read_registry(path):
    texts = {}
    for line in open(path, encoding="utf-8").read().splitlines():
        name, _, value = line.partition("=")
        texts[name] = value
    for name in REGISTRY_VALUES:
        if name not in texts:
            fail("no %s in %s" % (name, path))
    return texts


# ---- a PE32's resources: the about box's template and string table --------------------------

class Image:
    def __init__(self, data):
        if data[:2] != b"MZ":
            fail("not an executable")
        self.data = data
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            fail("not a PE image")
        sections = struct.unpack_from("<H", data, pe + 6)[0]
        optional = pe + 24
        optional_size = struct.unpack_from("<H", data, pe + 20)[0]
        self.sections = []
        for index in range(sections):
            entry = optional + optional_size + 40 * index
            virtual_size, rva, raw_size, raw = struct.unpack_from("<IIII", data, entry + 8)
            self.sections.append((rva, max(virtual_size, raw_size), raw))
        self.resources = struct.unpack_from("<I", data, optional + 112)[0]
        if self.resources == 0:
            fail("no resources")

    def offset(self, rva):
        for start, size, raw in self.sections:
            if start <= rva < start + size:
                return rva - start + raw
        fail("RVA %08X is in no section" % rva)

    def entries(self, directory):
        at = self.offset(self.resources + directory)
        named, numbered = struct.unpack_from("<HH", self.data, at + 12)
        for index in range(named + numbered):
            name, target = struct.unpack_from("<II", self.data, at + 16 + 8 * index)
            yield name, target

    def resource(self, kind, number):
        """The first language's bytes of resource @p number of type @p kind."""
        for name, target in self.entries(0):
            if name != kind or not target & 0x80000000:
                continue
            for name2, target2 in self.entries(target & 0x7FFFFFFF):
                if name2 != number or not target2 & 0x80000000:
                    continue
                for _, leaf in self.entries(target2 & 0x7FFFFFFF):
                    at = self.offset(self.resources + leaf)
                    rva, size = struct.unpack_from("<II", self.data, at)
                    start = self.offset(rva)
                    return self.data[start:start + size]
        fail("no resource %d of type %d" % (number, kind))


def unicode_string(data, at):
    end = at
    while data[end:end + 2] != b"\0\0":
        end += 2
    return data[at:end].decode("utf-16-le"), end + 2


def name_or_number(data, at):
    if data[at:at + 2] == b"\xff\xff":
        return struct.unpack_from("<H", data, at + 2)[0], at + 4
    return unicode_string(data, at)


def dialog(data):
    """A DLGTEMPLATE's title and its controls' (id, text), in order."""
    style, _, count, _, _, _, _ = struct.unpack_from("<IIHhhhh", data, 0)
    at = 18
    _, at = name_or_number(data, at)
    _, at = name_or_number(data, at)
    title, at = unicode_string(data, at)
    if style & 0x40:
        # The point size, then the face.
        _, at = unicode_string(data, at + 2)
    controls = []
    for _ in range(count):
        at = (at + 3) & ~3
        control_id = struct.unpack_from("<H", data, at + 16)[0]
        at += 18
        _, at = name_or_number(data, at)
        text, at = name_or_number(data, at)
        extra = struct.unpack_from("<H", data, at)[0]
        at += 2 + extra
        controls.append((control_id, text if isinstance(text, str) else ""))
    return title, controls


def string(image, number):
    block = image.resource(6, number // 16 + 1)
    at = 0
    for index in range(16):
        length = struct.unpack_from("<H", block, at)[0]
        text = block[at + 2:at + 2 + 2 * length].decode("utf-16-le")
        if index == number % 16:
            return text
        at += 2 + 2 * length
    fail("no string %d" % number)


# ---- the include ----------------------------------------------------------------------------

def c_string(text):
    out = '"'
    hex_before = False
    for byte in text.encode("cp1252"):
        if byte in (0x22, 0x5C):
            out += "\\" + chr(byte)
            hex_before = False
        elif 0x20 <= byte < 0x7F:
            if hex_before and chr(byte) in "0123456789abcdefABCDEF":
                out += '" "'
            out += chr(byte)
            hex_before = False
        else:
            out += "\\x%02X" % byte
            hex_before = True
    return out + '"'


def write_include(shell32, registry, out):
    image = Image(open(shell32, "rb").read())
    title, controls = dialog(image.resource(5, ABOUT_DIALOG))
    if [control_id for control_id, _ in controls] != ABOUT_IDS:
        fail("DIALOG %d's controls are not the ones about.c lays out" % ABOUT_DIALOG)
    texts = [text for _, text in controls]
    values = read_registry(registry)
    macros = [
        ("ABOUT_CAPTION", title),
        ("ABOUT_PRODUCT", texts[1]),
        ("ABOUT_SYSTEM", string(image, STRING_SYSTEM).replace("%s", values["Version"], 1)
         .replace("%s", "", 1)),
        ("ABOUT_COPYRIGHT", texts[3]),
        ("ABOUT_LICENSED", texts[5]),
        ("ABOUT_USER", values["RegisteredOwner"]),
        ("ABOUT_ORGANIZATION", values["RegisteredOrganization"]),
        ("ABOUT_MEMORY", texts[9]),
        ("ABOUT_RESOURCES", texts[11]),
        ("ABOUT_KB", string(image, STRING_KB)),
        ("ABOUT_FREE", string(image, STRING_FREE)),
    ]
    templates = {}
    for name, number, control in CONFIRM_TEXTS:
        if number not in templates:
            templates[number] = dialog(image.resource(5, number))[1]
        texts = [text for control_id, text in templates[number] if control_id == control]
        if len(texts) != 1 or texts[0] == "":
            fail("DIALOG %d has no one text for control %d" % (number, control))
        macros.append((name, texts[0]))
    lines = [text for control_id, text in templates[1014] if control_id == 0xFFFF and text]
    if len(lines) != len(REPLACE_LINES):
        fail("DIALOG 1014 has %d lines of its own, not %d" % (len(lines), len(REPLACE_LINES)))
    macros += list(zip(REPLACE_LINES, lines))
    for name, number in CONFIRM_STRINGS:
        macros.append((name, string(image, number)))
    with open(out, "w", encoding="ascii") as handle:
        handle.write("/* Generated by tools/shell32_about.py from Windows 95's SHELL32.DLL and\n"
                     " * registry. Never commit it. */\n")
        for name, text in macros:
            handle.write("#define %s %s\n" % (name, c_string(text)))


def main():
    if len(sys.argv) == 4 and sys.argv[1] == "registry":
        write_registry(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 5 and sys.argv[1] == "include":
        write_include(sys.argv[2], sys.argv[3], sys.argv[4])
    else:
        sys.stderr.write(__doc__)
        sys.exit(2)


if __name__ == "__main__":
    main()
