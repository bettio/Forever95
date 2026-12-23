#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Read the disk Setup prepared from its own CD, with nothing of Forever95's
(ADR-603): the partition record and the boot sectors byte by byte, the files
with mtools.

  check_setup_disk.py IMAGE --boot BOOT.BIN --cache DIR --list LIST --cd CD.ISO
      --cd-file PATH[=ON_CD]... --fat 16|32 --chs HEADS SECTORS --package NAME...
      --without NAME... [--aside IMAGE] [--file PATH=FILE]... --own LIST
      [--there PATH...] [--missing PATH...]

The record holds FreeDOS's code, one active partition from 1 MiB to the
disk's end and its ends as a BIOS of that geometry counts them; the volume's
first sector is FreeDOS's boot sector but for the volume's own fields. Each
package's files are on the disk as its zip has them, listed in FreeDOS's
PACKAGES folder, its sources not; a package left out has left nothing.
KERNEL.SYS is FreeDOS's for a 386, its start files start F95, and SYSTEM.INI
the desktop. Each --cd-file is as the CD has it in its F95 folder, there or
at ON_CD, which xorriso reads. With --aside the disk had its volume before, as that image
shows: its record's table and its volume's fields are the same, and the
sectors Setup replaced are kept in C:\\F95OLD. Each --file is a file of
those bytes: one the disk had, or one of Windows' programs. LIST has all of
Forever95's own files, a PATH=FILE a line as forever95_own_files gives them:
each is there under its long name, but where a --file is in its place, and
none by the short name it came by. Each --there is on the disk, whatever its
bytes, and no --missing is.
"""
import argparse
import mmap
import os
import re
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

SECTOR = 512
FIRST = 2048
failures = []


def expect(name, condition):
    if not condition:
        failures.append(name)


def mapped(path):
    """A disk's bytes, read where they are looked at: an image is mostly holes."""
    with open(path, "rb") as file:
        return mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ)


class Volume:
    """C: of a disk image, read by mtools."""

    def __init__(self, image, first):
        self.drive = f"{image}@@{first * SECTOR}"
        self.env = dict(os.environ, MTOOLS_SKIP_CHECK="1", MTOOLS_NO_VFAT="0")

    def read(self, path):
        result = subprocess.run(["mtype", "-i", self.drive, "::/" + path.replace("\\", "/")],
                                capture_output=True, env=self.env)
        return result.stdout if result.returncode == 0 else None

    def has(self, path):
        result = subprocess.run(["mattrib", "-i", self.drive, "::/" + path.replace("\\", "/")],
                                capture_output=True, env=self.env)
        return result.returncode == 0

    def names(self, folder):
        """The names in a folder of its, long ones where they have one."""
        result = subprocess.run(["mdir", "-b", "-i", self.drive, f"::/{folder}"],
                                capture_output=True, env=self.env)
        return {line.rstrip("/").rpartition("/")[2]
                for line in result.stdout.decode("ascii", "replace").splitlines()}

    def places(self):
        """Each name in its root folder with its place there: the order they were made in."""
        result = subprocess.run(["mdir", "-b", "-i", self.drive, "::/"], capture_output=True,
                                env=self.env)
        names = result.stdout.decode("ascii", "replace").upper().splitlines()
        return {name.strip(":/"): place for place, name in enumerate(names)}


def chs(sector, heads, track):
    """A sector's place as a partition entry gives it."""
    cylinder, rest = divmod(sector, heads * track)
    head, place = divmod(rest, track)
    if cylinder > 1023:
        cylinder, head, place = 1023, heads - 1, track - 1
    return bytes([head, (place + 1) | (cylinder >> 2 & 0xC0), cylinder & 0xFF])


def check_record(image, boot, args, before):
    record = image[:SECTOR]
    total = len(image) // SECTOR
    expect("the record has FreeDOS's code", record[:440] == boot[:440])
    expect("and its boot sign", record[510:] == b"\x55\xaa")
    if before is not None:
        expect("the table and the signature are the disk's own but for the active mark",
               record[440:446] == before[440:446] and record[447:510] == before[447:510] and
               record[446] == 0x80)
        return struct.unpack_from("<I", record, 454)[0]
    heads, track = args.chs
    entry = record[446:462]
    expect("a signature of its own", record[440:444] != bytes(4))
    expect("one partition, active", entry[0] == 0x80 and record[462:510] == bytes(48))
    expect("of its FAT's type", entry[4] == (0x0C if args.fat == 32 else 0x0E))
    expect("from 1 MiB to the disk's end",
           struct.unpack_from("<II", entry, 8) == (FIRST, total - FIRST))
    expect("its start as the BIOS counts it", entry[1:4] == chs(FIRST, heads, track))
    expect("and its end", entry[5:8] == chs(total - 1, heads, track))
    return FIRST


def check_boot(image, first, boot, args, before):
    at = first * SECTOR
    sector = image[at:at + SECTOR]
    code = boot[(2 if args.fat == 32 else 1) * SECTOR:][:SECTOR]
    tail = 64 if args.fat == 32 else 36
    expect("the volume starts by FreeDOS's boot code",
           sector[:3] == code[:3] and sector[tail + 26:] == code[tail + 26:])
    expect("from the first hard disk", sector[tail] == 0x80)
    expect("by its FAT's name", sector[tail + 18:tail + 26] == f"FAT{args.fat}   ".encode())
    expect("made by FreeDOS", sector[3:11] == b"FRDOS5.1")
    if args.fat == 32:
        backup = struct.unpack_from("<H", sector, 50)[0]
        expect("its copy is the same", image[at + backup * SECTOR:at + (backup + 1) * SECTOR] == sector)
    if before is not None:
        old = before[at:at + SECTOR]
        expect("the volume's own fields stay",
               sector[11:tail] == old[11:tail] and sector[tail + 1:tail + 18] == old[tail + 1:tail + 18])
        return
    heads, track = args.chs
    expect("it says where the volume is", struct.unpack_from("<HHI", sector, 24) ==
           (track, heads, first))
    few, big = struct.unpack_from("<H", sector, 19)[0], struct.unpack_from("<I", sector, 32)[0]
    expect("and how large", (few or big) == len(image) // SECTOR - first)
    if args.fat == 32:
        for name, place in (("its info sector", 1), ("that one's copy", backup + 1)):
            info = image[at + place * SECTOR:at + (place + 1) * SECTOR]
            expect(name, info[:4] == b"RRaA" and info[484:488] == b"rrAa" and
                   info[508:] == b"\0\0\x55\xAA")


def place(name):
    """Where a package's file goes: FreeDOS's folder, or the one its package manager has for it."""
    first, _, rest = name.upper().replace("/", "\\").partition("\\")
    folder = {"GAMES": "GAMES", "APPS": "APPS", "EDIT": "APPS", "SOUND": "APPS",
              "UTIL": "UTIL"}.get(first)
    return f"C:\\{folder}\\{rest}" if folder else f"C:\\FREEDOS\\{first}\\{rest}"


def batch_file(where, program):
    """What starts a program from any folder."""
    folder, _, name = place(program).rpartition("\\")
    arguments = " ".join(f"%{number}" for number in range(1, 10))
    if where == "HERE":
        return f"@{folder}\\{name} {arguments}\r\n"
    return f"@ECHO OFF\r\nPUSHD {folder}\r\n{name} {arguments}\r\nPOPD\r\n"


def commands(args):
    """The CD's [Commands], by the package: each command's name, how it starts, its program."""
    with tempfile.TemporaryDirectory(prefix="setup_disk-") as folder:
        listing = os.path.join(folder, "FREEDOS.INI")
        subprocess.run([args.xorriso, "-osirrox", "on", "-indev", args.cd, "-extract",
                        "/FREEDOS/FREEDOS.INI", listing], capture_output=True, check=True)
        text = Path(listing).read_text(encoding="ascii")
    found = {}
    for line in text.partition("[Commands]")[2].split("\n"):
        package, equals, command = line.strip().partition("=")
        if equals:
            found.setdefault(package.lower(), []).append(command.split(" "))
    return found


def check_packages(volume, args):
    pins = {}
    typed = commands(args)
    for line in Path(args.list).read_text(encoding="ascii").splitlines():
        fields = line.split()
        if fields and not fields[0].startswith("#"):
            pins[fields[0]] = fields[1]
    for name in args.package:
        archive = zipfile.ZipFile(os.path.join(args.cache, f"freedos-{name}-{pins[name]}.zip"))
        files = [entry for entry in archive.infolist() if not entry.is_dir() and
                 not entry.filename.upper().startswith(("SOURCE/", "LINKS/", "BATLINKS/"))]
        wanted = [place(entry.filename) for entry in files]
        batches = {f"C:\\FREEDOS\\LINKS\\{command}.BAT": batch_file(where, program)
                   for command, where, program in typed.get(name, ())}
        listed = volume.read(f"FREEDOS/PACKAGES/{name.upper()}.LST")
        expect(f"{name}: its list", listed is not None and
               sorted(listed.decode("ascii").split("\r\n")) == sorted([*wanted, *batches, ""]))
        for path, text in batches.items():
            expect(f"{name}: {path}", volume.read(path[3:]) == text.encode("ascii"))
        wrong = [path for entry, path in zip(files, wanted)
                 if volume.read(path[3:]) != archive.read(entry)]
        expect(f"{name}: every file as its zip has it, but {wrong[:3]}", not wrong)
        if name == "kernel":
            expect("KERNEL.SYS is FreeDOS's for a 386",
                   volume.read("KERNEL.SYS") == archive.read("BIN/KERNL386.SYS"))
    for name in args.without:
        expect(f"{name}: left out", not volume.has(f"FREEDOS/PACKAGES/{name.upper()}.LST"))
    expect("no sources", not volume.has("FREEDOS/SOURCE"))


def check_system(volume, args):
    config = volume.read("FDCONFIG.SYS") or b""
    expect("FDCONFIG.SYS offers Forever95 first", b"MENU 1 - Start Forever95\r\n" in config)
    expect("and loads the ANSI driver at the prompt, where it is installed",
           (b"\r\n2?DEVICE=C:\\FREEDOS\\BIN\\NANSI.SYS\r\n" in config) ==
           ("nansi" in args.package))
    expect("FDAUTO.BAT starts F95", b"\r\nC:\\WINDOWS\\F95.COM\r\n" in
           (volume.read("FDAUTO.BAT") or b""))
    system = volume.read("WINDOWS/SYSTEM.INI") or b""
    expect("SYSTEM.INI starts the desktop", re.search(rb"(?m)^shell=SHELL\.EXE\r?$", system))
    expect("and Setup no more", b"setup=" not in system)
    with tempfile.TemporaryDirectory(prefix="setup_disk-") as folder:
        places = [entry.partition("=")[::2] for entry in args.cd_file]
        extract = [word for path, on_cd in places
                   for word in ("-extract", f"/F95/{on_cd or path}", os.path.join(folder, path))]
        subprocess.run([args.xorriso, "-osirrox", "on", "-indev", args.cd, *extract],
                       capture_output=True, check=True)
        wrong = [path for path, _ in places
                 if volume.read(path) != Path(folder, path).read_bytes()]
    expect(f"Forever95's files as the CD has them, but {wrong[:3]}", args.cd_file and not wrong)


def check_own(volume, args):
    kept = {entry.partition("=")[0].replace("\\", "/").upper() for entry in args.file}
    lines = Path(args.own).read_text(encoding="utf-8").splitlines()
    own = [line.partition("=")[::2] for line in lines]
    wrong = [path for path, file in own if path.replace("\\", "/").upper() not in kept and
             volume.read(path) != Path(file).read_bytes()]
    expect(f"all of Forever95's own files are there, but {wrong[:3]}", own and not wrong)
    media = {path.rpartition("\\")[2] for path, _ in own if path.startswith("WINDOWS\\MEDIA\\")}
    taken = {path.rpartition("/")[2] for path in kept if path.startswith("WINDOWS/MEDIA/")}
    expect("the sounds by their long names alone", volume.names("WINDOWS/MEDIA") == media | taken)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("image")
    parser.add_argument("--boot", required=True)
    parser.add_argument("--cache", required=True)
    parser.add_argument("--list", required=True)
    parser.add_argument("--xorriso", default="xorriso")
    parser.add_argument("--cd", required=True)
    parser.add_argument("--cd-file", action="append", default=[])
    parser.add_argument("--fat", type=int, choices=(16, 32), required=True)
    parser.add_argument("--chs", type=int, nargs=2, default=(16, 63))
    parser.add_argument("--package", nargs="+", default=[])
    parser.add_argument("--without", nargs="+", default=[])
    parser.add_argument("--aside")
    parser.add_argument("--file", action="append", default=[])
    parser.add_argument("--there", nargs="+", default=[])
    parser.add_argument("--missing", nargs="+", default=[])
    parser.add_argument("--own", required=True)
    args = parser.parse_args()

    image = mapped(args.image)
    boot = Path(args.boot).read_bytes()
    before = mapped(args.aside) if args.aside else None
    first = check_record(image, boot, args, before)
    check_boot(image, first, boot, args, before)
    volume = Volume(args.image, first)
    check_packages(volume, args)
    check_system(volume, args)
    check_own(volume, args)
    if before is not None:
        expect("the record Setup replaced is kept",
               volume.read("F95OLD/MBR.BIN") == before[:SECTOR])
        expect("and the boot sector",
               volume.read("F95OLD/BOOTSECT.BIN") == before[first * SECTOR:(first + 1) * SECTOR])
        places = volume.places()
        expect("FreeDOS's kernel comes after both, as Setup could not try again with it there",
               places.get("F95OLD", 512) < places.get("KERNEL.SYS", -1))
    for entry in args.file:
        path, _, source = entry.partition("=")
        expect(f"{path} is as it was", volume.read(path) == Path(source).read_bytes())
    for path in args.there:
        expect(f"{path} is there", volume.has(path))
    for path in args.missing:
        expect(f"{path} is not", not volume.has(path))
    for failure in failures:
        print(f"setup_disk: {failure}: FAIL")
    print(f"setup_disk: {'PASS' if not failures else 'FAIL'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
