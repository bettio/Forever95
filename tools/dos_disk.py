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

  dos_disk.py --kind msdos --msdos DIR | --kind freedos --freedos DIR
              --grub-boot BOOT.IMG --grub-core CORE.IMG
              --base IDE.IMG --out OUT.IMG --f95 F95.COM --boot-list BOOT.TXT
              --file NAME=PATH...
"""

import argparse
import os
import shutil
import subprocess
import sys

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
# Copied a block at a time, a block of zeros left a hole.
BLOCK = 0x10000
MBR_CODE_MSDOS = 446
# boot.img's word for where core.img starts: the sector after the MBR.
GRUB_KERNEL_SECTOR = 0x5C
CORE_FIRST = 1
# 1996-01-01 12:00:00 UTC, as disk_image.py writes every time.
EPOCH = 820497600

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


class DiskError(Exception):
    """A disk this cannot make."""


def run(arguments):
    environment = dict(os.environ, MTOOLS_SKIP_CHECK="1", SOURCE_DATE_EPOCH=str(EPOCH))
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


def chs(sector):
    """A sector's place as a partition entry gives it to a BIOS: head, sector, cylinder."""
    cylinder = min(sector // (HEADS * TRACK_SECTORS), 1023)
    head = sector // TRACK_SECTORS % HEADS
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


class Volume:
    """The disk's FAT32 volume, which mtools reaches at its partition's first byte."""

    def __init__(self, image, start, work):
        self.name = f"{image}@@{start * SECTOR}"
        self.work = work

    def put(self, source, target, attributes=None):
        run(["mcopy", "-o", "-i", self.name, source, f"::/{target}"])
        if attributes:
            run(["mattrib", "-i", self.name, *attributes, f"::/{target}"])

    def put_text(self, name, text, target, attributes=None):
        path = os.path.join(self.work, name)
        with open(path, "w", encoding="ascii", newline="") as out:
            out.write(text)
        self.put(path, target, attributes)

    def folder(self, path):
        listing = subprocess.run(["mdir", "-i", self.name, f"::/{path}"], capture_output=True,
                                 env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
        if listing.returncode != 0:
            run(["mmd", "-i", self.name, f"::/{path}"])


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--kind", choices=("msdos", "freedos"), required=True)
    parser.add_argument("--msdos", help="the folder tools/msdos-files.sh filled")
    parser.add_argument("--freedos", help="the folder with FreeDOS's KERNEL.SYS and COMMAND.COM")
    parser.add_argument("--grub-boot", help="GRUB's boot.img")
    parser.add_argument("--grub-core", help="a core.img whose embedded commands start FreeDOS")
    parser.add_argument("--base", required=True, help="the IDE disk to start from")
    parser.add_argument("--out", required=True)
    parser.add_argument("--f95", required=True, help="F95.COM")
    parser.add_argument("--boot-list", required=True, help="F95's BOOT.TXT")
    parser.add_argument("--file", action="append", default=[], metavar="NAME=PATH",
                        help="a file for C:\\WINDOWS\\SYSTEM\\F95, under its short name")
    args = parser.parse_args()

    if args.kind == "msdos" and not args.msdos:
        parser.error("--kind msdos needs --msdos")
    if args.kind == "freedos" and not (args.freedos and args.grub_boot and args.grub_core):
        parser.error("--kind freedos needs --freedos, --grub-boot and --grub-core")

    work = args.out + ".work"
    try:
        shutil.rmtree(work, ignore_errors=True)
        os.makedirs(work)
        if args.kind == "msdos":
            start = PARTITION
            moved_copy(args.base, args.out, start)
            with open(args.out, "r+b") as disk:
                msdos_boot(disk, args.msdos)
        else:
            start = MOVED_PARTITION
            moved_copy(args.base, args.out, start)
            with open(args.out, "r+b") as disk:
                grub_boot(disk, args.grub_boot, args.grub_core, start)
        volume = Volume(args.out, start, work)

        if args.kind == "msdos":
            volume.put(os.path.join(args.msdos, "IO.SYS"), "IO.SYS", ["+h", "+s", "+r"])
            volume.put_text("MSDOS.SYS", MSDOS_SYS + MSDOS_SYS_PAD * 12, "MSDOS.SYS",
                            ["+h", "+s", "+r"])
            volume.put(os.path.join(args.msdos, "COMMAND.COM"), "COMMAND.COM")
            volume.put(os.path.join(args.msdos, "COMMAND.COM"), "WINDOWS/COMMAND.COM")
            volume.put(os.path.join(args.msdos, "HIMEM.SYS"), "WINDOWS/HIMEM.SYS")
            volume.put(os.path.join(args.msdos, "IFSHLP.SYS"), "WINDOWS/IFSHLP.SYS")
            volume.put(args.f95, "WINDOWS/WIN.COM")
        else:
            volume.put(os.path.join(args.freedos, "KERNEL.SYS"), "KERNEL.SYS", ["+s", "+r"])
            volume.put(os.path.join(args.freedos, "COMMAND.COM"), "COMMAND.COM")
            volume.put_text("FDCONFIG.SYS", FDCONFIG_SYS, "FDCONFIG.SYS")
            volume.put_text("AUTOEXEC.BAT", AUTOEXEC_BAT, "AUTOEXEC.BAT")

        volume.put(args.f95, "WINDOWS/F95.COM")
        volume.folder("WINDOWS/SYSTEM")
        volume.folder("WINDOWS/SYSTEM/F95")
        volume.put(args.boot_list, "WINDOWS/SYSTEM/F95/BOOT.TXT")
        for entry in args.file:
            name, equals, path = entry.partition("=")
            if not equals or not name or not path:
                raise DiskError(f"--file takes NAME=PATH, not {entry}")
            volume.put(path, f"WINDOWS/SYSTEM/F95/{name}")
    except (DiskError, OSError) as error:
        print(f"dos_disk: {error}", file=sys.stderr)
        if os.path.exists(args.out):
            os.unlink(args.out)
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
