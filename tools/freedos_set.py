#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make what Setup's CD says of the FreeDOS it carries (ADR-603).

  FREEDOS.INI  [FreeDOS] Version=; [Groups], what the wizard offers, each
               GROUP=its name; [Packages], each PACKAGE=GROUP, its files'
               bytes and how many they are with their folders, the same of
               its sources, then its name. The packages of the group ALWAYS
               are no choice: they start FreeDOS. [Needs], each PACKAGE=the
               one it does not work without; [About], each GROUP= and
               PACKAGE=what the wizard says of it; [Commands], each
               PACKAGE=what is typed at the prompt, FOLDER or HERE, and the
               program in the package.
  BOOT.BIN     three sectors: the master boot record's code FreeDOS's FDISK
               writes, then the FAT16 and the FAT32 boot sector its SYS writes,
               the one that reads by sector number

The packages are FreeDOS's own zips, as tools/bootstrap-tools.sh fetched them,
each pinned by tools/freedos-set.txt; the CD carries them as they are, with
their sources, but for one the list marks "part", which has something in it
that is not free software: PACKAGE.ZIP is made here of the rest, and says so
(LEFT_OUT). The boot code is inside FDISK.EXE and SYS.COM, which UPX
packed: it is unpacked here, each checked against the sums UPX keeps, and
each sector against the hash it has below.

  freedos_set.py --list LIST --names NAMES --cache DIR --out DIR [--package NAME...]
  freedos_set.py --list LIST --cache DIR --take PACKAGE MEMBER FILE

The second takes one file out of a package.
"""
import argparse
import hashlib
import io
import os
import re
import struct
import sys
import zipfile
import zlib

VERSION = "1.4"
ALWAYS = "ALWAYS"
# What the wizard lists, in this order: each group's name, and what the page says of it in a line.
GROUPS = [
    ("DISK", "Disk tools", "Programs that check, repair, copy and format disks."),
    ("FILES", "File and text commands", "Commands that copy, find, compare and sort files."),
    ("MEMORY", "Memory and drivers", "Memory managers, and drivers for a mouse and more."),
    ("KEYBOARD", "Keyboards and languages", "Keyboard layouts and characters of other languages."),
    ("EDITORS", "Editors and programming", "Text editors, and a debugger."),
    ("HELP", "Help and examples", "FreeDOS's help, and examples of its start files."),
    ("GAMES", "Games", "Five small games for FreeDOS's prompt."),
    ("EXTRA", "Extra tools", "Archives, lost files, a file manager and more."),
]
# What Setup makes a program in a folder of its own start by from any folder:
# each package's commands, each its name, FOLDER for a program that looks for
# its other files where one is, so that it starts in its own, or HERE for one
# that takes the names of files, and the program in the package.
COMMANDS = {
    "vitetris": [("VITETRIS", "FOLDER", "GAMES/VITETRIS/TETRIS.EXE")],
    "zmiy": [("ZMIY", "FOLDER", "GAMES/ZMIY/ZMIY.EXE")],
    "empong": [("EMPONG", "FOLDER", "GAMES/EMPONG/EMPONG.EXE")],
    "flpybird": [("FLPYBIRD", "FOLDER", "GAMES/FLPYBIRD/FLPYBIRD.COM")],
    "gnuchess": [("GNUCHESS", "FOLDER", "GAMES/GNUCHESS/GNUCHESS.EXE")],
    "testdisk": [("TESTDISK", "FOLDER", "UTIL/TESTDISK/TESTDISK.EXE"),
                 ("PHOTOREC", "FOLDER", "UTIL/TESTDISK/PHOTOREC.EXE")],
    "uhex": [("UHEX", "HERE", "EDIT/UHEX/UHEX.COM")],
    "dosmid": [("DOSMID", "HERE", "SOUND/DOSMID/DOSMID.EXE")],
}
# What is left out of a package marked "part": its files, by their names, then
# those of the archive its sources are in; the texts of its licences, which
# are in that archive alone, and where they go; and what the package then says.
# 7-Zip's RAR unpacker may not be used to make a packer, which is no free
# software: 7ZA.EXE has it, 7ZR.EXE and 7ZM.EXE do not (what 7ZR I lists).
LEFT_OUT = {
    "7zip": {
        "files": r"BIN/7ZA\.EXE",
        "sources": "SOURCE/7ZIP/SOURCES.ZIP",
        "in_sources": r"CPP/7zip/Compress/Rar[^/]*|DOC/unRarLicense\.txt",
        "licences": {"DOC/License.txt": "DOC/7ZIP/LICENSE.TXT",
                     "DOC/copying.txt": "DOC/7ZIP/COPYING.TXT"},
        "note": "DOC/7ZIP/README.CD",
        "text": ("This is FreeDOS 1.4's package 7zip without 7-Zip's RAR unpacker, whose",
                 "licence is not one of free software. Left out: BIN\\7ZA.EXE, and from the",
                 "sources CPP/7zip/Compress/Rar* and that licence's text. 7ZR.EXE is 7-Zip",
                 "without RAR: it knows 7z, zip, gzip, bzip2, xz, lzma and tar."),
    },
}
# What the wizard has room for: a name in its row, and two lines in the box below them.
NAME_LENGTH = 30
ABOUT_LENGTH = 90
# A command's batch file is no longer than this.
COMMAND_BYTES = 128
SHORT_NAME = re.compile(r"^[A-Z0-9_$~!#%&@^'(){}`-]{1,8}(\.[A-Z0-9_$~!#%&@^'(){}`-]{1,3})?$")

SECTOR = 512
# Each boot sector's place in its program once unpacked, and what it is there.
MBR = ("fdisk", "BIN/FDISK.EXE", 0xD5B2,
       "b3dd99593c7f7e1a5f5b3d01bb65c757385a168c6de04f6f181f297027c5ef92")
FAT16 = ("kernel", "BIN/SYS.COM", 0x2EC8,
         "39586cd0f55f7732791a990770163d4af9827623e418203921d6f23819b94cb5")
FAT32 = ("kernel", "BIN/SYS.COM", 0x32C8,
         "eb86f238f70d559f3dc66d082fc55c8459c77b4fe9e2fa9d48c440cf4a7c9a74")

# What UPX says of its packing: a .COM's NRV2B through 16 bits at a time, an .EXE's through 8.
UPX_DOS_COM = 1
UPX_DOS_EXE = 3
UPX_NRV2B_LE16 = 4
UPX_NRV2B_8 = 3
# The filter that makes calls and jumps absolute, their high byte first.
UPX_FILTER_CALLS = 6
COM_START = 0x100


class Package:
    def __init__(self, name, digest, size, group, part=False, needs=None):
        self.name = name
        self.digest = digest
        self.size = size
        self.group = group
        self.part = part
        self.needs = needs

    @property
    def dos_name(self):
        return self.name.upper()


def read_list(path):
    """The pinned packages, in the list's order."""
    packages = []
    with open(path, encoding="ascii") as lines:
        for number, line in enumerate(lines, 1):
            fields = line.split()
            if not fields or fields[0].startswith("#"):
                continue
            marks = [mark for mark in fields[5:] if mark == "part" or mark.startswith("needs=")]
            if len(fields) < 5 or marks != fields[5:]:
                raise ValueError(f"{path}:{number}: a package, its SHA-256, its size, its folder, "
                                 "its group, part for one the CD carries a part of, and needs= the "
                                 "one it does not work without")
            package = Package(fields[0], fields[1], int(fields[2]), fields[4], "part" in marks,
                              next((mark[6:] for mark in marks if mark != "part"), None))
            if package.part and package.name not in LEFT_OUT:
                raise ValueError(f"{path}:{number}: what {package.name} is a part of is not said")
            if package.group != ALWAYS and package.group not in [group for group, _, _ in GROUPS]:
                raise ValueError(f"{path}:{number}: no group is called {package.group}")
            packages.append(package)
    by_name = {package.name: package for package in packages}
    for package in packages:
        if package.needs and (package.needs not in by_name or by_name[package.needs].needs):
            raise ValueError(f"{path}: {package.name} needs {package.needs}, which is not listed, or "
                             "needs another itself")
    return packages


def read_names(path):
    """What the wizard calls each package, and what it says of it."""
    names = {}
    with open(path, encoding="ascii") as lines:
        for number, line in enumerate(lines, 1):
            if not line.strip() or line.startswith("#"):
                continue
            fields = [field.strip() for field in line.split("|")]
            if len(fields) != 3 or not all(fields) or fields[0] in names:
                raise ValueError(f"{path}:{number}: a package, its name, and what it is, once")
            if len(fields[1]) > NAME_LENGTH or len(fields[2]) > ABOUT_LENGTH:
                raise ValueError(f"{path}:{number}: the wizard has no room for this of {fields[0]}")
            names[fields[0]] = fields[1:]
    return names


def package_path(cache, package):
    return os.path.join(cache, f"freedos-{package.name}-{package.digest}.zip")


def open_package(cache, package):
    """The package's zip, its bytes the pinned ones, every name in it one DOS can use."""
    path = package_path(cache, package)
    with open(path, "rb") as file:
        digest = hashlib.sha256(file.read()).hexdigest()
    if digest != package.digest:
        raise ValueError(f"{path} does not hold the pinned package")
    archive = zipfile.ZipFile(path)
    for entry in archive.infolist():
        parts = entry.filename.rstrip("/").split("/")
        if not all(SHORT_NAME.match(part.upper()) for part in parts):
            raise ValueError(f"{package.name}: {entry.filename} is no DOS path")
        if entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
            raise ValueError(f"{package.name}: {entry.filename} is packed in a way Setup cannot read")
    return archive


def without(archive, unwanted, add=()):
    """A zip's bytes again, less the files whose whole names @p unwanted matches, more those of
    @p add; the dates stay, so the same package always gives the same."""
    out = io.BytesIO()
    pattern = re.compile(unwanted)
    entries = archive.infolist()
    left = [entry for entry in entries if pattern.fullmatch(entry.filename)]
    if not left:
        raise ValueError(f"nothing in it is called {unwanted}")
    replaced = dict(add)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as made:
        for entry in entries:
            if entry in left:
                continue
            data = replaced.pop(entry.filename, None)
            again = zipfile.ZipInfo(entry.filename, entry.date_time)
            again.compress_type = zipfile.ZIP_STORED if entry.is_dir() else zipfile.ZIP_DEFLATED
            again.external_attr = entry.external_attr
            made.writestr(again, archive.read(entry) if data is None else data)
        for name, data in replaced.items():
            again = zipfile.ZipInfo(name, max(entry.date_time for entry in entries))
            again.compress_type = zipfile.ZIP_DEFLATED
            made.writestr(again, data)
    return out.getvalue()


def free_part(archive, name):
    """The zip the CD carries of a package marked "part"."""
    rule = LEFT_OUT[name]
    sources = zipfile.ZipFile(io.BytesIO(archive.read(rule["sources"])))
    add = {rule["sources"]: without(sources, rule["in_sources"]),
           rule["note"]: ("\r\n".join(rule["text"]) + "\r\n").encode("ascii")}
    for text, place in rule["licences"].items():
        lines = sources.read(text).decode("ascii", "replace").splitlines()
        add[place] = ("\r\n".join(lines) + "\r\n").encode("ascii", "replace")
    return without(archive, rule["files"], add)


def carried_package(cache, package):
    """The package as the CD carries it."""
    archive = open_package(cache, package)
    if not package.part:
        return archive
    return zipfile.ZipFile(io.BytesIO(free_part(archive, package.name)))


def is_source(name):
    return name.upper().startswith("SOURCE/")


def is_link(name):
    """Whether a package's file only starts its program from elsewhere: Setup writes its own."""
    return name.upper().startswith(("LINKS/", "BATLINKS/"))


def sizes(archive):
    """The bytes of the package's files and how many they are, folders with them;
    then the same of its sources."""
    answer = []
    for sources in (False, True):
        entries = [entry for entry in archive.infolist()
                   if not entry.is_dir() and is_source(entry.filename) == sources and
                   not is_link(entry.filename)]
        folders = {entry.filename[:at].upper() for entry in entries
                   for at, char in enumerate(entry.filename) if char == "/"}
        answer += [sum(entry.file_size for entry in entries), len(entries) + len(folders)]
    return answer


class PackedCopy:
    """An item that repeats bytes which the result has already."""

    def __init__(self, distance, length):
        self.distance = distance
        self.length = length


def whole_byte(source):
    """Take the next byte of the stream, or complain that there is none."""
    for byte in source:
        return byte
    raise ValueError("stream stops before its end")


def single_bits(source, size):
    """Yield the single bits of the stream, taking a group only when a bit of it is needed."""
    while True:
        group = 0
        for shift in range(0, size, 8):
            group |= whole_byte(source) << shift
        for place in reversed(range(size)):
            yield group >> place & 1


def long_number(flags):
    """Read a number written as pairs of a digit and a flag that tells whether it is complete."""
    number = 1
    complete = False
    while not complete:
        number = number * 2 + next(flags)
        complete = next(flags)
    return number


def copy_length(flags, distance):
    """Read the length of a copy, which depends in part on how far back the copy reaches."""
    high = next(flags)
    short = high * 2 + next(flags)
    length = short + 1 if short else long_number(flags) + 3
    return length + 1 if distance > 3328 else length


def read_items(source, flags):
    """Yield the items up to the end mark: an int for a plain byte, a PackedCopy for a repeat."""
    distance = 1
    while True:
        if next(flags):
            yield whole_byte(source)
            continue
        number = long_number(flags)
        if number != 2:
            distance = (number - 3) * 256 + whole_byte(source) + 1
            # The end mark is a distance of 0 in 32 bits, but Python's numbers do not wrap.
            if distance & 0xFFFFFFFF == 0:
                return
        yield PackedCopy(distance, copy_length(flags, distance))


def nrv2b(packed, bits):
    """Unpack an NRV2B stream whose single bits come in groups of 8 or 16.

    Raises ValueError if the stream is cut short or refers to bytes before the result.
    """
    # Both readers must share one iterator, since whole bytes lie between the groups of bits.
    source = iter(packed)
    flags = single_bits(source, bits)
    result = bytearray()
    for item in read_items(source, flags):
        if isinstance(item, PackedCopy):
            if item.distance > len(result):
                raise ValueError("distance reaches before the beginning")
            # Byte by byte, because a copy may go on into bytes that it has itself added.
            for _ in range(item.length):
                result.append(result[-item.distance])
        else:
            result.append(item)
    return bytes(result)


def calls_relative(code, start):
    """Undo UPX's filter 6: each call's and jump's operand relative again, low byte first.

    UPX added to each operand its own place, the byte after the opcode's.
    """
    out = bytearray(code)
    at = 0
    while at + 3 <= len(out):
        if out[at] in (0xE8, 0xE9):
            absolute = out[at + 1] << 8 | out[at + 2]
            struct.pack_into("<H", out, at + 1, (absolute - (at + 1) - start) & 0xFFFF)
            at += 3
        else:
            at += 1
    return bytes(out)


def unpack_upx(program):
    """A DOS program as it was before UPX packed it."""
    header = program.find(b"UPX!")
    if header < 0:
        raise ValueError("not packed by UPX")
    kind, method = program[header + 5], program[header + 6]
    unpacked_sum, packed_sum = struct.unpack_from("<II", program, header + 8)
    if (kind, method) == (UPX_DOS_COM, UPX_NRV2B_LE16):
        size, packed_size = struct.unpack_from("<HH", program, header + 16)
        filter_id, places, bits = program[header + 20], [header + 22], 16
    elif (kind, method) == (UPX_DOS_EXE, UPX_NRV2B_8):
        size = int.from_bytes(program[header + 16:header + 19], "little")
        packed_size = int.from_bytes(program[header + 19:header + 22], "little")
        filter_id, places, bits = program[header + 25], range(header + 27, header + 48), 8
    else:
        raise ValueError(f"packed by UPX as {kind}, {method}, which this does not know")
    start = next((place for place in places
                  if zlib.adler32(program[place:place + packed_size]) == packed_sum), None)
    if start is None:
        raise ValueError("UPX's packed bytes are not what their sum says")
    unpacked = nrv2b(program[start:start + packed_size], bits)
    if len(unpacked) != size or zlib.adler32(unpacked) != unpacked_sum:
        raise ValueError("UPX's unpacked bytes are not what their sum says")
    # The sum is the filtered bytes': the filter is undone after it.
    if filter_id == UPX_FILTER_CALLS:
        return calls_relative(unpacked, COM_START)
    if filter_id != 0:
        raise ValueError(f"UPX's filter {filter_id}, which this does not know")
    return unpacked


def boot_code(cache, packages):
    """BOOT.BIN's three sectors, whichever packages the CD offers."""
    by_name = {package.name: package for package in packages}
    unpacked = {}
    sectors = b""
    for name, path, at, digest in (MBR, FAT16, FAT32):
        if path not in unpacked:
            unpacked[path] = unpack_upx(open_package(cache, by_name[name]).read(path))
        sector = unpacked[path][at:at + SECTOR]
        if hashlib.sha256(sector).hexdigest() != digest:
            raise ValueError(f"{path} has another boot sector at {at:#x}")
        sectors += sector
    return sectors


def command_lines(package, archive, commands):
    """[Commands]'s lines for a package: each program one that is in it."""
    lines = []
    for name, where, program in commands.get(package.name, ()):
        if program not in [entry.upper() for entry in archive.namelist()]:
            raise ValueError(f"{package.name}: no {program} for the command {name}")
        if where not in ("FOLDER", "HERE") or not re.fullmatch(r"[A-Z0-9]{1,8}", name):
            raise ValueError(f"{package.name}: {name} {where} is no command")
        lines.append(f"{package.dos_name}={name} {where} {program}")
    return lines


def set_text(cache, packages, names, commands=None):
    """FREEDOS.INI, for the packages the CD carries."""
    used = [group for group in GROUPS if group[0] in {package.group for package in packages}]
    typed = []
    needs = []
    abouts = [f"{group}={about}" for group, _, about in used]
    lines = ["; The FreeDOS packages this CD carries, for Setup's wizard.",
             "[FreeDOS]", f"Version={VERSION}", "", "[Groups]",
             *(f"{group}={name}" for group, name, _ in used), "", "[Packages]"]
    for package in packages:
        archive = carried_package(cache, package)
        its_commands = command_lines(package, archive, COMMANDS if commands is None else commands)
        numbers = sizes(archive)
        numbers[0] += COMMAND_BYTES * len(its_commands)
        numbers[1] += len(its_commands)
        line = f"{package.dos_name}={package.group} {' '.join(map(str, numbers))}"
        if package.group != ALWAYS:
            if package.name not in names:
                raise ValueError(f"{package.name} has no name for the wizard")
            line += f" {names[package.name][0]}"
            abouts.append(f"{package.dos_name}={names[package.name][1]}")
        lines.append(line)
        if package.needs:
            if package.needs not in [carried.name for carried in packages]:
                raise ValueError(f"{package.name} needs {package.needs}, which the CD lacks")
            needs.append(f"{package.dos_name}={package.needs.upper()}")
        typed += its_commands
    if needs:
        lines += ["", "[Needs]", *needs]
    lines += ["", "[About]", *abouts]
    if typed:
        lines += ["", "[Commands]", *typed]
    return ("\r\n".join(lines) + "\r\n").encode("ascii")


def write_if_changed(path, data):
    try:
        with open(path, "rb") as file:
            if file.read() == data:
                return
    except FileNotFoundError:
        pass
    with open(path, "wb") as file:
        file.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--list", required=True, help="tools/freedos-set.txt")
    parser.add_argument("--names", help="tools/freedos-names.txt")
    parser.add_argument("--cache", required=True, help="where the packages' zips are")
    parser.add_argument("--out", help="the folder FREEDOS.INI and BOOT.BIN go to")
    parser.add_argument("--take", nargs=3, metavar=("PACKAGE", "MEMBER", "FILE"),
                        help="write one file of a package, and nothing else")
    parser.add_argument("--package", action="append",
                        help="a package the CD carries; every one of the list when none is named")
    args = parser.parse_args()
    if not args.take and not (args.names and args.out):
        parser.error("--names and --out, or --take")
    try:
        every = read_list(args.list)
        if args.take:
            name, member, path = args.take
            package = next((package for package in every if package.name == name), None)
            if package is None:
                raise ValueError(f"{name} is not in the list")
            if member not in open_package(args.cache, package).namelist():
                raise ValueError(f"{name} has no {member}")
            write_if_changed(path, open_package(args.cache, package).read(member))
            return 0
        names = args.package or [package.name for package in every]
        carried = [package for package in every if package.name in names]
        if len(carried) != len(set(names)):
            raise ValueError("a package asked for is not in the list")
        os.makedirs(args.out, exist_ok=True)
        for package in carried:
            if package.part:
                write_if_changed(os.path.join(args.out, package.dos_name + ".ZIP"),
                                 free_part(open_package(args.cache, package), package.name))
        write_if_changed(os.path.join(args.out, "FREEDOS.INI"),
                         set_text(args.cache, carried, read_names(args.names)))
        write_if_changed(os.path.join(args.out, "BOOT.BIN"), boot_code(args.cache, every))
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        print(f"freedos_set: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
