#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make a disk that starts DOS, and Forever95 from DOS through F95 (ADR-450).

The disk starts as an IDE disk tools/disk_image.py made (ADR-194): 64 MiB,
one FAT32 partition at sector 63, the files a hand image's C: holds. This
gives it a DOS that boots, and puts F95 and what it starts beside the
Windows folder:

  C:\\WINDOWS\\F95.COM              the command, as WIN.COM was Windows 95's
  C:\\WINDOWS\\SYSTEM\\F95\\         the kernel, its boot modules, BOOT.TXT

--kind msdos gives it MS-DOS 7.1, Windows 95's own, from the files
tools/msdos-files.sh took into local/: the master boot record's code and
the partition's FAT32 boot code over this disk's own partition table and
BPB, IO.SYS, COMMAND.COM, HIMEM.SYS and IFSHLP.SYS, and an MSDOS.SYS of
ours. IO.SYS starts C:\\WINDOWS\\WIN.COM itself when MSDOS.SYS says
BootGUI=1, as it started Windows 95, so WIN.COM is F95 too, and F8's menu
still offers DOS's prompt. COMMAND.COM is in C:\\WINDOWS as well as the
root, as Windows 95 keeps it: IO.SYS points COMSPEC at the Windows
folder's, and loads HIMEM.SYS and IFSHLP.SYS from there by itself. The
disk is Microsoft's code and never leaves this machine.

--kind freedos gives it FreeDOS: GRUB's boot code in the master boot record
and its core image in the sectors before the partition, whose embedded
commands start FreeDOS's kernel the way FreeDOS's own boot sector does;
then FreeDOS's KERNEL.SYS and FreeCOM's COMMAND.COM, which bootstrap fetched
and pinned, an FDCONFIG.SYS with no memory manager (F95 refuses virtual 8086
mode), and an AUTOEXEC.BAT that starts F95. GRUB's loader for FreeDOS needs
more room than the 62 sectors before a partition at sector 63, so the
partition moves to sector 2048, where disks have put it since: FAT32 keeps
everything relative to its partition but the BPB's hidden sectors.

--machine makes, instead, a machine Setup installs Forever95 on (ADR-459):
a fresh disk of --size MiB, one FAT32 partition as tools/disk_image.py
makes it, its DOS and nothing of Forever95's. Its AUTOEXEC.BAT ends by
saying "DOS: ready" on COM1, so a test knows its prompt is there to type at.
With --kind freedos it is FreeDOS with its XMS manager, HIMEMX, which the CD
driver UDVD2 needs, the driver itself and the CD extender SHSUCDX in
C:\\FDOS\\BIN, so DOS reads a data CD as the next drive letter. With --kind
msdos it is a Windows 95 machine: MS-DOS 7.1 as above, --windows'
C:\\WINDOWS and C:\\Program Files whole (tools/win95-machine.sh), and an
MSDOS.SYS with BootGUI=0, the start MS-DOS mode gives. --put DIR=FOLDER
copies a folder's files into C:\\FOLDER, as a person copies a CD;
put_into() does the same to a disk already made, a test's own copy of one,
and put_files_into() puts single files there. Without --f95 and --boot-list
an F95 disk is its DOS's start on the base disk alone: a test puts F95's
files on its own copy, so the disk is not made again with every kernel.

  dos_disk.py --kind msdos --msdos DIR | --kind freedos --freedos DIR
              --grub-boot BOOT.IMG --grub-core CORE.IMG --out OUT.IMG
              (--base IDE.IMG [--f95 F95.COM --boot-list BOOT.TXT --file NAME=PATH...]
               | --machine --size MIB [--windows DIR] [--put DIR=FOLDER...])
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile

# Its sibling media_files is imported from tools/, which stays free of bytecode.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import media_files  # noqa: E402

SECTOR = 512
PARTITION = 63
# The FAT32 boot sector's BPB lies between its jump and OEM name and its code.
BPB_START = 11
BPB_END = 90
CODE_END = 510
# A FAT32 volume keeps a copy of its boot sector six sectors in; its code goes
# on two sectors in.
BACKUP_BOOT = 6
BOOT_CONTINUES = 2
# The MBR's code ends where the disk signature and the partition table begin.
MBR_CODE = 440
PARTITION_ENTRY = 446
# Where the FreeDOS disk's partition starts, and the BPB's word for it.
MOVED_PARTITION = 2048
BPB_HIDDEN_SECTORS = 0x1C
HEADS = 255
TRACK_SECTORS = 63
# A machine's fresh disk, under 504 MB: QEMU's BIOS gives it 16 heads.
SMALL_HEADS = 16
# Copied a block at a time, a block of zeros left a hole.
BLOCK = 0x10000
MBR_CODE_MSDOS = 446
# boot.img's word for where core.img starts: the sector after the MBR.
GRUB_KERNEL_SECTOR = 0x5C
CORE_FIRST = 1
# 1996-01-01 12:00:00 UTC, as disk_image.py writes every time.
EPOCH = 820497600
# 1995-07-11 09:50:00 UTC, for what a machine has of its own: Windows' files, and
# those a test puts on it. The Setup CD's have the build's date, by which Setup
# tells its own from the machine's.
OWN_DATE = 805456200

MSDOS_SYS = (
    "[Paths]\r\n"
    "WinDir=C:\\WINDOWS\r\n"
    "WinBootDir=C:\\WINDOWS\r\n"
    "HostWinBootDrv=C\r\n"
    "\r\n"
    "[Options]\r\n"
    "BootGUI=1\r\n"
    "Logo=0\r\n"
    "BootMulti=0\r\n"
    ";\r\n"
)
# Programs that read MSDOS.SYS expect more than 1024 bytes of it.
MSDOS_SYS_PAD = ";This line keeps the file longer than 1024 bytes, as programs that read it expect.\r\n"

FDCONFIG_SYS = (
    "FILES=20\r\n"
    "BUFFERS=20\r\n"
    "LASTDRIVE=Z\r\n"
    "SHELL=C:\\COMMAND.COM C:\\ /E:1024 /P=C:\\AUTOEXEC.BAT\r\n"
)
AUTOEXEC_BAT = (
    "@ECHO OFF\r\n"
    "SET PATH=C:\\WINDOWS;C:\\\r\n"
    "C:\\WINDOWS\\F95.COM\r\n"
)
# A FreeDOS machine Setup installs on: its CD driver named as its extender finds it.
MACHINE_FDCONFIG_SYS = (
    "FILES=20\r\n"
    "BUFFERS=20\r\n"
    "LASTDRIVE=Z\r\n"
    "DEVICE=C:\\FDOS\\BIN\\HIMEMX.EXE\r\n"
    "DEVICE=C:\\FDOS\\BIN\\UDVD2.SYS /D:FDCD0001\r\n"
    "SHELL=C:\\COMMAND.COM C:\\ /E:1024 /P=C:\\AUTOEXEC.BAT\r\n"
)
MACHINE_AUTOEXEC_BAT = (
    "@ECHO OFF\r\n"
    "SET PATH=C:\\FDOS\\BIN;C:\\\r\n"
    "C:\\FDOS\\BIN\\SHSUCDX.COM /QQ /D:FDCD0001\r\n"
    "ECHO DOS: ready>COM1\r\n"
)
# A bare FreeDOS (--bare), what FORMAT and SYS leave on a disk a person prepared from a boot
# floppy: the kernel and its shell, no FDCONFIG.SYS, no drivers. Its AUTOEXEC.BAT holds only
# the line that tells a test DOS is ready, which a person's would not.
BARE_AUTOEXEC_BAT = (
    "@ECHO OFF\r\n"
    "ECHO DOS: ready>COM1\r\n"
)
# What Windows 95's own SYS leaves in MSDOS.SYS, measured (ADR-463): a line that is no setting.
BARE_MSDOS_SYS = ";SYS\r\n"
# A Windows 95 machine at the prompt MS-DOS mode gives: Windows is there, and does not start.
WINDOWS_MSDOS_SYS = MSDOS_SYS.replace("BootGUI=1", "BootGUI=0")
WINDOWS_AUTOEXEC_BAT = (
    "@ECHO OFF\r\n"
    "ECHO DOS: ready>COM1\r\n"
)


class DiskError(Exception):
    """A disk this cannot make."""


def run(arguments, date=EPOCH):
    environment = dict(os.environ, MTOOLS_SKIP_CHECK="1", SOURCE_DATE_EPOCH=str(date))
    result = subprocess.run(arguments, env=environment, capture_output=True, text=True)
    if result.returncode != 0:
        raise DiskError(f"{' '.join(arguments)}: {result.stderr.strip()}")


def read(path, size=None):
    with open(path, "rb") as source:
        data = source.read()
    if size is not None and len(data) != size:
        raise DiskError(f"{path} is {len(data)} bytes, not {size}")
    return data


def write_sector(disk, number, data):
    disk.seek(number * SECTOR)
    disk.write(data)


def read_sector(disk, number):
    disk.seek(number * SECTOR)
    return bytearray(disk.read(SECTOR))


def msdos_boot(disk, directory):
    """MS-DOS 7.1's boot code over this disk's own partition table and BPB."""
    mbr = read_sector(disk, 0)
    mbr[0:MBR_CODE_MSDOS] = read(os.path.join(directory, "MBR.BIN"), MBR_CODE_MSDOS)
    write_sector(disk, 0, mbr)

    theirs = read(os.path.join(directory, "VBR.BIN"), SECTOR)
    boot = read_sector(disk, PARTITION)
    if boot[82:90] != b"FAT32   ":
        raise DiskError("the base disk's partition is not FAT32")
    boot[0:BPB_START] = theirs[0:BPB_START]
    boot[BPB_END:CODE_END] = theirs[BPB_END:CODE_END]
    write_sector(disk, PARTITION, boot)
    write_sector(disk, PARTITION + BACKUP_BOOT, boot)
    write_sector(disk, PARTITION + BOOT_CONTINUES,
                 read(os.path.join(directory, "VBR2.BIN"), SECTOR))


def grub_boot(disk, boot_image, core_image, start):
    """GRUB's boot code and core image, as grub-bios-setup lays them out on a hard disk.

    grub-mkimage already set the core image's own list to its sectors past
    the first, starting at sector 2, which is where it lies here; boot.img
    only needs the sector it starts at.
    """
    boot = read(boot_image, SECTOR)
    core = read(core_image)
    sectors = (len(core) + SECTOR - 1) // SECTOR
    if CORE_FIRST + sectors > start:
        raise DiskError(f"{core_image} is {sectors} sectors; {start - CORE_FIRST} fit")
    mbr = read_sector(disk, 0)
    mbr[0:MBR_CODE] = boot[0:MBR_CODE]
    mbr[GRUB_KERNEL_SECTOR:GRUB_KERNEL_SECTOR + 8] = CORE_FIRST.to_bytes(8, "little")
    write_sector(disk, 0, mbr)
    disk.seek(CORE_FIRST * SECTOR)
    disk.write(core + bytes(sectors * SECTOR - len(core)))


def chs(sector, heads=HEADS):
    """A sector's place as a partition entry gives it to a BIOS: head, sector, cylinder."""
    cylinder = min(sector // (heads * TRACK_SECTORS), 1023)
    head = sector // TRACK_SECTORS % heads
    in_track = sector % TRACK_SECTORS + 1
    return bytes([head, in_track | (cylinder >> 2 & 0xC0), cylinder & 0xFF])


def moved_copy(base, out, start):
    """The base disk with its one partition at @p start, moved or not, holes kept."""
    with open(base, "rb") as source:
        mbr = bytearray(source.read(SECTOR))
        entry = mbr[PARTITION_ENTRY:PARTITION_ENTRY + 16]
        old_start = int.from_bytes(entry[8:12], "little")
        count = int.from_bytes(entry[12:16], "little")
        if old_start != PARTITION:
            raise DiskError(f"{base}'s partition starts at {old_start}, not {PARTITION}")
        entry[1:4] = chs(start)
        entry[5:8] = chs(start + count - 1)
        entry[8:12] = start.to_bytes(4, "little")
        mbr[PARTITION_ENTRY:PARTITION_ENTRY + 16] = entry
        with open(out, "wb") as disk:
            disk.truncate((start + count) * SECTOR)
            disk.write(mbr)
            source.seek(old_start * SECTOR)
            for offset in range(0, count * SECTOR, BLOCK):
                block = source.read(min(BLOCK, count * SECTOR - offset))
                if block.strip(b"\0"):
                    disk.seek(start * SECTOR + offset)
                    disk.write(block)
    with open(out, "r+b") as disk:
        for sector in (start, start + BACKUP_BOOT):
            boot = read_sector(disk, sector)
            boot[BPB_HIDDEN_SECTORS:BPB_HIDDEN_SECTORS + 4] = start.to_bytes(4, "little")
            write_sector(disk, sector, boot)


def fresh_disk(out, size_mib, start):
    """A disk of @p size_mib MiB, one active FAT32 (LBA) partition from @p start, empty.

    Its partition entry and BPB give the geometry QEMU's BIOS gives a disk this
    small, 16 heads of 63 sectors, which FreeDOS checks them against.
    """
    sectors = size_mib * 1024 * 1024 // SECTOR
    count = sectors - start
    mbr = bytearray(SECTOR)
    mbr[PARTITION_ENTRY:PARTITION_ENTRY + 16] = (
        bytes([0x80]) + chs(start, SMALL_HEADS) + bytes([0x0C]) +
        chs(start + count - 1, SMALL_HEADS) + start.to_bytes(4, "little") +
        count.to_bytes(4, "little"))
    mbr[510:512] = b"\x55\xaa"
    with open(out, "wb") as disk:
        disk.write(mbr)
        disk.truncate(sectors * SECTOR)
    run(["mformat", "-i", f"{out}@@{start * SECTOR}", "-F", "-T", str(count), "-c", "1",
         "-h", str(SMALL_HEADS), "-s", str(TRACK_SECTORS), "-H", str(start), "-N", "19951108",
         "::"])


class Volume:
    """The disk's FAT32 volume, which mtools reaches at its partition's first byte."""

    def __init__(self, image, start, work):
        self.name = f"{image}@@{start * SECTOR}"
        self.work = work

    def put(self, source, target, attributes=None, date=EPOCH):
        run(["mcopy", "-o", "-i", self.name, source, f"::/{target}"], date)
        if attributes:
            run(["mattrib", "-i", self.name, *attributes, f"::/{target}"])

    def put_text(self, name, text, target, attributes=None):
        path = os.path.join(self.work, name)
        with open(path, "w", encoding="ascii", newline="") as out:
            out.write(text)
        self.put(path, target, attributes)

    def tree(self, source):
        """A folder of Windows', whole, into the root, long names and all."""
        run(["mcopy", "-s", "-o", "-i", self.name, source, "::/"], OWN_DATE)

    def tree_into(self, source, target):
        """A folder's files and folders into a folder of the volume's."""
        for name in sorted(os.listdir(source)):
            run(["mcopy", "-s", "-o", "-i", self.name, os.path.join(source, name), f"::/{target}"])

    def folder(self, path):
        listing = subprocess.run(["mdir", "-i", self.name, f"::/{path}"], capture_output=True,
                                 env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
        if listing.returncode != 0:
            run(["mmd", "-i", self.name, f"::/{path}"])


def put_folders(volume, entries):
    """Each DIR=FOLDER's files and folders into C:\\FOLDER, made when it is missing."""
    for entry in entries:
        folder, equals, name = entry.partition("=")
        if not equals or not folder or not name:
            raise DiskError(f"--put takes DIR=FOLDER, not {entry}")
        volume.folder(name)
        volume.tree_into(folder, name)


def first_partition(image):
    """The first sector of a disk's first partition, which its volume begins at."""
    with open(image, "rb") as disk:
        mbr = disk.read(SECTOR)
    start = int.from_bytes(mbr[PARTITION_ENTRY + 8:PARTITION_ENTRY + 12], "little")
    if len(mbr) != SECTOR or mbr[510:512] != b"\x55\xaa" or start == 0:
        raise DiskError(f"{image} has no partition to put files on")
    return start


def put_into(image, entries):
    """Put folders, as --put does, on the first partition of a disk already made.

    A test puts what it runs into its own copy of a machine, so the machine is
    made once, not again whenever what the test runs changes.
    """
    start = first_partition(image)
    work = tempfile.mkdtemp(prefix="dos_disk-")
    try:
        put_folders(Volume(image, start, work), entries)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def put_files_into(image, entries):
    """Each PATH=FILE, a file of the host's, at C:\\PATH on a disk already made.

    PATH may begin with C:\\; its folders are made where they are missing. The
    file goes straight from where the build left it, with no copy in between, and
    is the machine's own by its date.
    """
    start = first_partition(image)
    volume = Volume(image, start, None)
    made = set()
    for entry in entries:
        path, equals, file = entry.partition("=")
        if path[:3].upper() == "C:\\":
            path = path[3:]
        parts = [part for part in path.split("\\") if part]
        if not equals or not parts or not file:
            raise DiskError(f"a file to put takes PATH=FILE, not {entry}")
        for depth in range(1, len(parts)):
            folder = "/".join(parts[:depth])
            if folder.upper() not in made:
                volume.folder(folder)
                made.add(folder.upper())
        volume.put(file, "/".join(parts), date=OWN_DATE)


def make_disk(args, made, work):
    """The disk the arguments ask for, made at @p made, its own files in @p work."""
    start = PARTITION if args.kind == "msdos" else MOVED_PARTITION
    if args.machine:
        fresh_disk(made, args.size, start)
    else:
        moved_copy(args.base, made, start)
    with open(made, "r+b") as disk:
        if args.kind == "msdos":
            msdos_boot(disk, args.msdos)
        else:
            grub_boot(disk, args.grub_boot, args.grub_core, start)
    volume = Volume(made, start, work)

    if args.kind == "msdos" and not args.machine:
        volume.put(os.path.join(args.msdos, "IO.SYS"), "IO.SYS", ["+h", "+s", "+r"])
        volume.put_text("MSDOS.SYS", MSDOS_SYS + MSDOS_SYS_PAD * 12, "MSDOS.SYS",
                        ["+h", "+s", "+r"])
        volume.put(os.path.join(args.msdos, "COMMAND.COM"), "COMMAND.COM")
        volume.put(os.path.join(args.msdos, "COMMAND.COM"), "WINDOWS/COMMAND.COM")
        volume.put(os.path.join(args.msdos, "HIMEM.SYS"), "WINDOWS/HIMEM.SYS")
        volume.put(os.path.join(args.msdos, "IFSHLP.SYS"), "WINDOWS/IFSHLP.SYS")
        if args.f95:
            volume.put(args.f95, "WINDOWS/WIN.COM")
    if args.kind == "freedos":
        volume.put(os.path.join(args.freedos, "KERNEL.SYS"), "KERNEL.SYS", ["+s", "+r"])
        volume.put(os.path.join(args.freedos, "COMMAND.COM"), "COMMAND.COM")
    if args.machine and args.kind == "freedos" and args.bare:
        volume.put_text("AUTOEXEC.BAT", BARE_AUTOEXEC_BAT, "AUTOEXEC.BAT")
    elif args.machine and args.kind == "freedos":
        volume.folder("FDOS")
        volume.folder("FDOS/BIN")
        volume.put(os.path.join(args.freedos, "HIMEMX.EXE"), "FDOS/BIN/HIMEMX.EXE")
        volume.put(os.path.join(args.freedos, "UDVD2.SYS"), "FDOS/BIN/UDVD2.SYS")
        volume.put(os.path.join(args.freedos, "SHSUCDX.COM"), "FDOS/BIN/SHSUCDX.COM")
        volume.put_text("FDCONFIG.SYS", MACHINE_FDCONFIG_SYS, "FDCONFIG.SYS")
        volume.put_text("AUTOEXEC.BAT", MACHINE_AUTOEXEC_BAT, "AUTOEXEC.BAT")
    if args.machine and args.kind == "msdos" and args.bare:
        # As Windows 95's SYS leaves a disk: the attributes it gives each file, measured.
        volume.put(os.path.join(args.msdos, "IO.SYS"), "IO.SYS", ["+h", "+s", "+r", "-a"])
        volume.put_text("MSDOS.SYS", BARE_MSDOS_SYS, "MSDOS.SYS", ["+h", "+s", "+r", "-a"])
        volume.put(os.path.join(args.msdos, "COMMAND.COM"), "COMMAND.COM", ["+r", "-a"])
        volume.put_text("AUTOEXEC.BAT", BARE_AUTOEXEC_BAT, "AUTOEXEC.BAT")
    elif args.machine and args.kind == "msdos":
        # IO.SYS first in the root, so that the boot sector finds it.
        volume.put(os.path.join(args.msdos, "IO.SYS"), "IO.SYS", ["+h", "+s", "+r"])
        volume.put_text("MSDOS.SYS", WINDOWS_MSDOS_SYS + MSDOS_SYS_PAD * 12, "MSDOS.SYS",
                        ["+h", "+s", "+r"])
        volume.put(os.path.join(args.msdos, "COMMAND.COM"), "COMMAND.COM")
        volume.put_text("AUTOEXEC.BAT", WINDOWS_AUTOEXEC_BAT, "AUTOEXEC.BAT")
        volume.tree(os.path.join(args.windows, "WINDOWS"))
        volume.tree(os.path.join(args.windows, "Program Files"))
    if args.machine:
        put_folders(volume, args.put)
        return
    if args.kind == "freedos":
        volume.put_text("FDCONFIG.SYS", FDCONFIG_SYS, "FDCONFIG.SYS")
        volume.put_text("AUTOEXEC.BAT", AUTOEXEC_BAT, "AUTOEXEC.BAT")

    if args.f95:
        volume.put(args.f95, "WINDOWS/F95.COM")
        volume.folder("WINDOWS/SYSTEM")
        volume.folder("WINDOWS/SYSTEM/F95")
        volume.put(args.boot_list, "WINDOWS/SYSTEM/F95/BOOT.TXT")
        for entry in args.file:
            name, equals, path = entry.partition("=")
            if not equals or not name or not path:
                raise DiskError(f"--file takes NAME=PATH, not {entry}")
            volume.put(path, f"WINDOWS/SYSTEM/F95/{name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--kind", choices=("msdos", "freedos"), required=True)
    parser.add_argument("--msdos", help="the folder tools/msdos-files.sh filled")
    parser.add_argument("--freedos", help="the folder with FreeDOS's KERNEL.SYS and COMMAND.COM")
    parser.add_argument("--grub-boot", help="GRUB's boot.img")
    parser.add_argument("--grub-core", help="a core.img whose embedded commands start FreeDOS")
    parser.add_argument("--base", help="the IDE disk to start from")
    parser.add_argument("--out", required=True)
    parser.add_argument("--f95", help="F95.COM")
    parser.add_argument("--boot-list", help="F95's BOOT.TXT")
    parser.add_argument("--file", action="append", default=[], metavar="NAME=PATH",
                        help="a file for C:\\WINDOWS\\SYSTEM\\F95, under its short name")
    parser.add_argument("--machine", action="store_true",
                        help="a machine Setup installs on: DOS alone, FreeDOS with its CD driver")
    parser.add_argument("--bare", action="store_true",
                        help="a machine with its DOS as FORMAT and SYS leave it: FreeDOS's with "
                             "no drivers and no FDCONFIG.SYS, MS-DOS 7.1's with no Windows")
    parser.add_argument("--size", type=int, default=64, help="a machine's disk, in MiB")
    parser.add_argument("--windows", help="a Windows 95 machine's WINDOWS and Program Files")
    parser.add_argument("--put", action="append", default=[], metavar="DIR=FOLDER",
                        help="a folder's files into C:\\FOLDER on a machine")
    args = parser.parse_args()

    if args.machine and (args.base or args.f95 or args.boot_list or args.file):
        parser.error("--machine is a machine on a fresh disk, and takes no F95 files")
    if args.bare and not args.machine:
        parser.error("--bare is a machine's")
    if args.machine and (args.kind == "msdos" and not args.bare) != bool(args.windows):
        parser.error("a machine takes --windows exactly when it is a Windows 95 one")
    if not args.machine and not args.base:
        parser.error("a disk that starts F95 needs --base")
    if not args.machine and (bool(args.f95) != bool(args.boot_list) or
                             (args.file and not args.f95)):
        parser.error("F95's files go together: --f95 and --boot-list, then any --file")

    if args.kind == "msdos" and not args.msdos:
        parser.error("--kind msdos needs --msdos")
    if args.kind == "freedos" and not (args.freedos and args.grub_boot and args.grub_core):
        parser.error("--kind freedos needs --freedos, --grub-boot and --grub-core")

    # Made where nothing is written for nothing (media_files): a disk whose bytes
    # have not changed leaves the output, and its date, as they were.
    room = (args.size << 20) if args.machine else os.path.getsize(args.base) + (MOVED_PARTITION << 9)
    scratch = media_files.scratch_dir("dos_disk-", room, os.path.dirname(os.path.abspath(args.out)))
    try:
        made = os.path.join(scratch, "C.IMG")
        work = os.path.join(scratch, "work")
        os.makedirs(work)
        make_disk(args, made, work)
        media_files.install(made, args.out)
    except (DiskError, OSError) as error:
        print(f"dos_disk: {error}", file=sys.stderr)
        return 1
    finally:
        media_files.remove(scratch)
    return 0


if __name__ == "__main__":
    sys.exit(main())
