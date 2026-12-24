#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/freedos_set.py says of FreeDOS's packages what is in them, and takes
FreeDOS's boot code out of its programs, held on packages made here.

Each made package has its own list line, its SHA-256 the made zip's: its
files' bytes and its sources' are counted apart, in the group the list puts
it in; a zip that is not the listed one, a name DOS cannot use, a group
nobody knows and a package asked for that the list lacks are refused, and
nothing is written. A set made again from the same packages is left as it
was. The unpacking is held on a program packed here by hand: a match, a
repeated offset and a long length, through 8 bits and through 16, and the
calls UPX makes absolute.

  test_freedos_set.py TOOLS_DIR LIST NAMES CACHE WORK_DIR

Where CACHE holds FreeDOS's own packages, the whole list is read too: every
package is the pinned one, each that is a choice has its name and a line on
what it is, and the three sectors start and end as boot sectors do.
"""
import hashlib
import importlib.util
import io
import os
import shutil
import struct
import subprocess
import sys
import time
import zipfile
import zlib
from pathlib import Path

sys.dont_write_bytecode = True

failures = []


def expect(name, condition):
    if not condition:
        failures.append(name)


def refused(name, call, *arguments):
    try:
        call(*arguments)
    except (ValueError, OSError):
        return
    failures.append(name)


class BitWriter:
    """NRV2B's stream, its bits and bytes in the order the unpacker takes them."""

    def __init__(self, bits):
        self.bits = bits
        self.out = bytearray()
        self.word_at = None
        self.used = 0

    def bit(self, value):
        if self.used == 0:
            self.word_at = len(self.out)
            self.out += bytes(self.bits // 8)
        place = self.bits - 1 - self.used
        word = int.from_bytes(self.out[self.word_at:self.word_at + self.bits // 8], "little")
        word |= value << place
        self.out[self.word_at:self.word_at + self.bits // 8] = word.to_bytes(self.bits // 8,
                                                                             "little")
        self.used = (self.used + 1) % self.bits

    def literal(self, byte):
        self.bit(1)
        self.out.append(byte)

    def number(self, value):
        """A number from 2 up, each bit but its first one followed by a stop bit."""
        digits = bin(value)[3:]
        for index, digit in enumerate(digits):
            self.bit(int(digit))
            self.bit(1 if index == len(digits) - 1 else 0)

    def match(self, offset, length, last):
        self.bit(0)
        if offset == last:
            self.number(2)
        else:
            coded = offset - 1
            self.number((coded >> 8) + 3)
            self.out.append(coded & 0xFF)
        length -= 1 + (1 if offset > 0xD00 else 0)
        if length < 4:
            self.bit(length >> 1)
            self.bit(length & 1)
        else:
            self.bit(0)
            self.bit(0)
            self.number(length - 2)

    def end(self):
        self.bit(0)
        self.number(0xFFFFFF + 3)
        self.out.append(0xFF)


def packed_sample(bits):
    """What a packed stream stands for, and the stream."""
    writer = BitWriter(bits)
    plain = b"FreeDOS "
    for byte in plain:
        writer.literal(byte)
    writer.match(8, 3, 1)
    plain += plain[-8:][:3]
    writer.literal(0x21)
    plain += b"!"
    writer.match(8, 2, 8)
    plain += plain[-8:][:2]
    writer.match(1, 40, 8)
    plain += plain[-1:] * 40
    writer.end()
    return plain, bytes(writer.out)


def check_unpacking(freedos_set):
    for bits in (8, 16):
        plain, packed = packed_sample(bits)
        expect(f"NRV2B unpacks through {bits} bits", freedos_set.nrv2b(packed, bits) == plain)

    # A call and a jump, each to a place of its own; a byte that is neither stays.
    code = bytes.fromhex("90 e8 1234 e9 0110 c3")
    undone = freedos_set.calls_relative(code, 0x100)
    expect("a call goes back to its distance, low byte first",
           undone[2:4] == struct.pack("<H", (0x1234 - 2 - 0x100) & 0xFFFF))
    expect("and a jump", undone[5:7] == struct.pack("<H", (0x0110 - 5 - 0x100) & 0xFFFF))
    expect("what is neither stays", undone[0] == 0x90 and undone[7] == 0xC3)

    plain, packed = packed_sample(16)
    header = b"UPX!" + bytes([10, 1, 4, 10]) + struct.pack(
        "<II", zlib.adler32(plain), zlib.adler32(packed)) + struct.pack(
        "<HHHBB", len(plain), len(packed), 0, 0, 0)
    # The header's last three fields are the file's own size and the filter.
    program = b"\x81\xfc" + header[:20] + bytes([0, 0]) + packed
    expect("a packed .COM is unpacked", freedos_set.unpack_upx(program) == plain)
    broken = bytearray(program)
    broken[-3] ^= 1
    refused("a packed .COM with other bytes is refused", freedos_set.unpack_upx, bytes(broken))
    refused("a program UPX did not pack is refused", freedos_set.unpack_upx, b"MZ" + bytes(64))


def make_package(cache, name, entries):
    """A package's zip in the cache under its hash; its line for the list, without the folder and the group."""
    path = cache / "made.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for entry, data in entries:
            archive.writestr(entry, data)
    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    path.rename(cache / f"freedos-{name}-{digest}.zip")
    return f"{name} {digest} {len(data)}"


# What the wizard calls the packages made here.
NAMES = {name: (name.capitalize(), f"What {name} is.")
         for name in ("beta", "gamma", "delta", "omega")}


def check_part(freedos_set, cache, listed):
    """A package with something in it that is not free: the CD carries the rest, which says so."""
    inner = io.BytesIO()
    with zipfile.ZipFile(inner, "w") as sources:
        for name in ("Free.c", "Rar/Bound.c", "License.txt"):
            sources.writestr(name, name)
    whole = make_package(cache, "omega", [("BIN/OMEGA.EXE", b"o" * 40), ("BIN/OMEGARAR.EXE", b"r"),
                                          ("SOURCE/OMEGA/SOURCES.ZIP", inner.getvalue())])
    listed.write_text(f"{whole} archiver DISK part\n")
    refused("a part of a package nobody knows is refused", freedos_set.read_list, str(listed))
    freedos_set.LEFT_OUT["omega"] = {
        "files": r"BIN/OMEGARAR\.EXE", "sources": "SOURCE/OMEGA/SOURCES.ZIP",
        "in_sources": r"Rar/[^/]*", "licences": {"License.txt": "DOC/OMEGA/LICENSE.TXT"},
        "note": "DOC/OMEGA/README.CD", "text": ("Without RAR.",)}
    package = freedos_set.read_list(str(listed))[0]
    archive = freedos_set.open_package(str(cache), package)
    data = freedos_set.free_part(archive, "omega")
    expect("a part is the same each time it is made",
           data == freedos_set.free_part(archive, "omega"))
    part = zipfile.ZipFile(io.BytesIO(data))
    expect("the package without what is not free, and with its licence and a note",
           sorted(part.namelist()) == ["BIN/OMEGA.EXE", "DOC/OMEGA/LICENSE.TXT",
                                       "DOC/OMEGA/README.CD", "SOURCE/OMEGA/SOURCES.ZIP"])
    sources = zipfile.ZipFile(io.BytesIO(part.read("SOURCE/OMEGA/SOURCES.ZIP")))
    expect("nor is it in the sources", sources.namelist() == ["Free.c", "License.txt"])
    expect("the note says what it lacks", part.read("DOC/OMEGA/README.CD") == b"Without RAR.\r\n")
    expect("the sizes are the part's", "OMEGA=DISK 67 6 " in
           freedos_set.set_text(str(cache), [package], NAMES).decode("ascii"))
    freedos_set.LEFT_OUT["omega"]["files"] = "BIN/OTHER.EXE"
    refused("a rule that leaves out nothing is refused", freedos_set.free_part, archive, "omega")
    del freedos_set.LEFT_OUT["omega"]


def check_set(freedos_set, work):
    cache = work / "cache"
    cache.mkdir()
    first = make_package(cache, "alpha", [("BIN/ALPHA.COM", b"a" * 100), ("SOURCE/ALPHA/A.C", b"s" * 7),
                                          ("APPINFO/ALPHA.LSM", b"i" * 11)])
    second = make_package(cache, "beta", [("BIN/BETA.EXE", b"b" * 1000)])
    long_name = make_package(cache, "gamma", [("BIN/TOOLONGNAME.COM", b"c")])
    listed = work / "list.txt"
    listed.write_text(f"# two packages\n{first} base ALWAYS\n\n{second} disk DISK\n")

    packages = freedos_set.read_list(str(listed))
    expect("the list's packages in its order", [p.dos_name for p in packages] == ["ALPHA", "BETA"])
    text = freedos_set.set_text(str(cache), packages, NAMES).decode("ascii")
    lines = text.split("\r\n")
    expect("a package's files and its sources, counted apart", "ALPHA=ALWAYS 111 4 7 3" in lines)
    expect("a package without sources, and its name", "BETA=DISK 1000 2 0 0 Beta" in lines)
    name, about = next(group[1:] for group in freedos_set.GROUPS if group[0] == "DISK")
    at = lines.index("[Groups]")
    expect("the groups the packages are in, and no other",
           lines[at:at + 3] == ["[Groups]", f"DISK={name}", ""])
    at = lines.index("[About]")
    expect("what each group and each package that is a choice is",
           lines[at:] == ["[About]", f"DISK={about}", "BETA=What beta is.", ""])
    expect("no need where there is none", "[Needs]" not in lines)
    refused("a package with no name for the wizard is refused", freedos_set.set_text, str(cache),
            packages, {})

    listed.write_text(f"{first} base DISK needs=beta\n{second} disk DISK\n")
    packages = freedos_set.read_list(str(listed))
    lines = freedos_set.set_text(str(cache), packages,
                                 dict(NAMES, alpha=("Alpha", "It."))).decode("ascii").split("\r\n")
    at = lines.index("[Needs]")
    expect("what a package needs", lines[at:at + 3] == ["[Needs]", "ALPHA=BETA", ""])
    refused("a CD without what a package on it needs is refused", freedos_set.set_text, str(cache),
            packages[:1], dict(NAMES, alpha=("Alpha", "It.")))
    listed.write_text(f"{first} base DISK needs=gamma\n{second} disk DISK\n")
    refused("a need of a package that is not listed is refused", freedos_set.read_list,
            str(listed))
    listed.write_text(f"{first} base DISK needs=beta\n{second} disk DISK needs=alpha\n")
    refused("a need of one that needs another is refused", freedos_set.read_list, str(listed))
    listed.write_text(f"{first} base DISK whole\n")
    refused("a mark nobody knows is refused", freedos_set.read_list, str(listed))
    expect("each line ends CR LF", "\n" not in text.replace("\r\n", ""))
    expect("no command where there is none", "[Commands]" not in lines)

    # A package whose program is in a folder of its own, with a link to it.
    game = make_package(cache, "delta", [("GAMES/DELTA/DELTA.EXE", b"d" * 500),
                                         ("LINKS/DELTA.BAT", b"games\\delta\\delta.exe")])
    listed.write_text(f"{game} games HELP\n")
    packages = freedos_set.read_list(str(listed))
    lines = freedos_set.set_text(str(cache), packages, NAMES, {
        "delta": [("PLAY", "FOLDER", "GAMES/DELTA/DELTA.EXE")]}).decode("ascii").split("\r\n")
    expect("its command's batch file counts and its link does not",
           "DELTA=HELP 628 4 0 0 Delta" in lines)
    expect("the command, after all the packages",
           lines[-4:] == ["", "[Commands]", "DELTA=PLAY FOLDER GAMES/DELTA/DELTA.EXE", ""])
    refused("a command for a program the package lacks is refused", freedos_set.set_text,
            str(cache), packages, NAMES, {"delta": [("PLAY", "FOLDER", "GAMES/DELTA/OTHER.EXE")]})
    refused("a command that starts nowhere is refused", freedos_set.set_text, str(cache),
            packages, NAMES, {"delta": [("PLAY", "THERE", "GAMES/DELTA/DELTA.EXE")]})

    check_part(freedos_set, cache, listed)
    check_names(freedos_set, work)

    listed.write_text(f"{long_name} base DISK\n")
    refused("a name DOS cannot use is refused", freedos_set.set_text, str(cache),
            freedos_set.read_list(str(listed)), NAMES)
    listed.write_text(f"{first} base NOWHERE\n")
    refused("a group nobody knows is refused", freedos_set.read_list, str(listed))
    listed.write_text(f"{first}\n")
    refused("a line without a group is refused", freedos_set.read_list, str(listed))
    listed.write_text(f"{first} base ALWAYS\n")
    alpha = freedos_set.read_list(str(listed))[0]
    path = Path(freedos_set.package_path(str(cache), alpha))
    path.write_bytes(path.read_bytes() + b"\0")
    refused("a zip that is not the pinned one is refused", freedos_set.open_package, str(cache),
            alpha)


def check_names(freedos_set, work):
    """The names' file: a package once, its name and its line no longer than the wizard has room for."""
    names = work / "names.txt"
    names.write_text("# names\n\nalpha | Alpha, a letter | The first.\n7beta|B|b\n")
    expect("each package's name and line", freedos_set.read_names(str(names)) ==
           {"alpha": ["Alpha, a letter", "The first."], "7beta": ["B", "b"]})
    long_name, long_line = freedos_set.NAME_LENGTH + 1, freedos_set.ABOUT_LENGTH + 1
    for what, line in (("named twice", "alpha | A | a\nalpha | B | b"), ("with no line", "alpha | A |"),
                       ("with no name", "alpha | The first."),
                       ("with a name too long", f"alpha | {'n' * long_name} | a"),
                       ("with a line too long", f"alpha | A | {'l' * long_line}")):
        names.write_text(line + "\n")
        refused(f"a package {what} is refused", freedos_set.read_names, str(names))


def check_real(tools, listed, names, cache, freedos_set, work):
    """FreeDOS's own packages, where bootstrap fetched them."""
    out = work / "set"
    command = [sys.executable, "-I", os.path.join(tools, "freedos_set.py"), "--list", listed,
               "--names", names, "--cache", cache, "--out", str(out)]
    result = subprocess.run(command, capture_output=True, text=True)
    expect(f"the set is made: {result.stderr.strip()}", result.returncode == 0)
    if result.returncode != 0:
        return
    boot = (out / "BOOT.BIN").read_bytes()
    expect("three sectors, each ended as a boot sector", len(boot) == 3 * 512 and
           all(boot[at + 510:at + 512] == b"\x55\xaa" for at in (0, 512, 1024)))
    expect("the record's own room is empty", boot[440:510] == bytes(70))
    expect("the FAT sectors start with their jump over the parameters",
           boot[512:515] == b"\xeb\x3c\x90" and boot[1024:1027] == b"\xeb\x58\x90")
    text = (out / "FREEDOS.INI").read_text()
    packages = freedos_set.read_list(listed)
    expect("every package of the list is in it",
           all(f"\n{package.dos_name}={package.group} " in text for package in packages))
    expect("what starts FreeDOS is no choice",
           {p.name for p in packages if p.group == freedos_set.ALWAYS} ==
           {"kernel", "freecom", "himemx"})
    expect("every other one has its name, and no name is of a package that is not listed",
           set(freedos_set.read_names(names)) ==
           {p.name for p in packages if p.group != freedos_set.ALWAYS})

    written = [os.stat(out / name).st_ctime_ns for name in ("FREEDOS.INI", "BOOT.BIN")]
    time.sleep(0.05)
    subprocess.run(command, check=True)
    expect("the same packages leave the set as it was",
           written == [os.stat(out / name).st_ctime_ns for name in ("FREEDOS.INI", "BOOT.BIN")])

    few = subprocess.run(command + ["--package", "kernel", "--package", "edit"], capture_output=True)
    text = (out / "FREEDOS.INI").read_text()
    expect("a set of two packages names those two", few.returncode == 0 and
           "KERNEL=ALWAYS" in text and "EDIT=EDITORS" in text and "FDISK" not in text and
           "DISK=" not in text)
    expect("and still has the boot code", (out / "BOOT.BIN").read_bytes() == boot)
    missing = subprocess.run(command + ["--package", "nowhere"], capture_output=True)
    expect("a package the list lacks is refused", missing.returncode != 0)

    taken = out / "COMMAND.COM"

    def take(package, member):
        return subprocess.run([*command[:5], "--cache", cache, "--take", package, member, str(taken)],
                              capture_output=True).returncode

    freecom = next(p for p in packages if p.name == "freecom")
    expect("one file is taken out of a package", take("freecom", "BIN/COMMAND.COM") == 0 and
           taken.read_bytes() == freedos_set.open_package(cache, freecom).read("BIN/COMMAND.COM"))
    expect("which has its sources", "SOURCE/FREECOM/SOURCES.ZIP" in
           freedos_set.open_package(cache, freecom).namelist())
    expect("one that is not there is refused", take("freecom", "BIN/NOTHING.COM") != 0)
    expect("and so is another package", take("nowhere", "BIN/COMMAND.COM") != 0)


def main():
    tools, listed, names, cache, work = *sys.argv[1:5], Path(sys.argv[5])
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    spec = importlib.util.spec_from_file_location("freedos_set",
                                                  os.path.join(tools, "freedos_set.py"))
    freedos_set = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(freedos_set)

    check_unpacking(freedos_set)
    check_set(freedos_set, work)
    packages = freedos_set.read_list(listed)
    if all(os.path.exists(freedos_set.package_path(cache, package)) for package in packages):
        check_real(tools, listed, names, cache, freedos_set, work)
    else:
        print("freedos_set: FreeDOS's own packages are not in the cache; run bootstrap-tools.sh")
    for failure in failures:
        print(f"freedos_set: {failure}: FAIL")
    print(f"freedos_set: {'PASS' if not failures else 'FAIL'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
