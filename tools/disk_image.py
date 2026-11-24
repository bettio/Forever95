# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make the C: drive a boot carries: a FAT32 disk, kept sparse (ADR-180).

The disk has the reference guest's own shape, read from its boot sector: 4
GiB, one FAT32 partition at sector 63 of 8,385,867 sectors, 8 sectors a
cluster, 32 reserved sectors, two FATs of 8182 sectors. A boot cannot carry
4 GiB, nor even the 8 MiB of its FATs, so the disk is written as the pages
that hold anything (F95D):

  header, 32 bytes, little-endian: "F95D", version 1, the sector size (512),
      the page size (4096), the disk's sectors, the number of pages kept,
      two words of zeros
  the kept pages' numbers, ascending, a 32-bit word each
  the kept pages, 4096 bytes each

A page the image leaves out holds zeros. The RAM disk serves it so, and
keeps the pages written since in memory of its own.

The manifest says what the disk holds, one entry a line:

  dir  W95T\\TMP          a directory, its parents first
  file W95T\\REV.TXT rev.txt   a file, copied from beside the manifest
  link "WINDOWS\\Start Menu\\Programs\\Calculator.lnk" WINDOWS\\CALC.EXE
                          a shortcut to a file the disk holds, as Windows 95's
                          shell writes one (tools/shell_link.py, ADR-221)

A name with a space in it is written in double quotes.

mtools writes the volume (it is on the PATH through tools/env.sh), with
every time it writes fixed by SOURCE_DATE_EPOCH, and the volume's serial
fixed, so the same manifest always makes the same disk.

With --ide, the same files also go on a disk for an IDE drive (ADR-194): a
raw file of 64 MiB, small enough to copy, one FAT32 partition at sector 63
with a sector a cluster, and an MBR whose code asks the BIOS for its next
device (int 18h), so a boot from a CD-ROM beside it needs no boot order.

With --fat12, OUT is instead the second IDE disk Q72FLOP measured D: on
(ADR-195), as w95tests/HOST/DISK2.SH made it for the reference machine: 4 MB
as 8 cylinders of 16 heads and 63 sectors, one FAT12 partition (type 1, not
active, an MBR with no code) from sector 63 to the end of cylinder 2,
formatted as a 1.44 MB floppy is: a sector a cluster, 224 root entries, the
label W95TFLOP and the serial 1995-0824.

  disk_image.py MANIFEST OUT [--raw RAW] [--ide IDE]
  disk_image.py --fat12 MANIFEST OUT
"""

import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import shell_link  # noqa: E402

SECTOR = 512
PAGE = 4096
DISK_SECTORS = 8388608
PARTITION_START = 63
PARTITION_SECTORS = 8385867
CLUSTER_SECTORS = 8
# Each FAT's length in sectors, the guest's: mformat's own reckoning comes out 8174.
FAT_SECTORS = 8182
HEADS = 255
TRACK_SECTORS = 63
# What the guest's partition entry says of the partition's ends, in the CHS form a BIOS reads.
PARTITION_CHS_START = bytes([0x01, 0x01, 0x00])
PARTITION_CHS_END = bytes([0xFE, 0xBF, 0x08])
# The IDE disk's shape (ADR-194): 64 MiB, the partition at sector 63, a sector a cluster.
IDE_SECTORS = 131072
IDE_PARTITION_SECTORS = IDE_SECTORS - PARTITION_START
IDE_CLUSTER_SECTORS = 1
# int 18h, then a loop: a BIOS whose int 18h returns is given nothing to run.
IDE_BOOT_CODE = bytes([0xCD, 0x18, 0xEB, 0xFE])
SERIAL = "19951108"
# DISK2.SH's disk (ADR-195).
FAT12_HEADS = 16
FAT12_CYLINDERS = 8
FAT12_SECTORS = FAT12_CYLINDERS * FAT12_HEADS * TRACK_SECTORS
FAT12_PARTITION_SECTORS = 3 * FAT12_HEADS * TRACK_SECTORS - PARTITION_START
FAT12_ROOT_SECTORS = 14
FAT12_LABEL = "W95TFLOP"
FAT12_SERIAL = "19950824"
# 1996-01-01 12:00:00 UTC: one fixed time for every entry mtools writes.
EPOCH = 820497600
MAGIC = b"F95D"
VERSION = 1


class DiskError(Exception):
    """A manifest or a tool run that cannot make the disk."""


def split_fields(text):
    """A line's fields, split at spaces outside double quotes, the quotes dropped."""
    fields = []
    field = None
    quoted = False
    for character in text:
        if character == '"':
            quoted = not quoted
            field = field or ""
        elif character.isspace() and not quoted:
            if field is not None:
                fields.append(field)
            field = None
        else:
            field = (field or "") + character
    if quoted:
        raise DiskError("a quote is not closed")
    if field is not None:
        fields.append(field)
    return fields


def read_entries(path, including):
    """A manifest's entries, each included manifest's in its place; @p including holds the chain."""
    entries = []
    base = os.path.dirname(os.path.abspath(path))
    with open(path, encoding="utf-8") as handle:
        for number, line in enumerate(handle, 1):
            where = "%s:%d" % (path, number)
            try:
                fields = split_fields(line.split("#", 1)[0])
            except DiskError as error:
                raise DiskError("%s: %s" % (where, error))
            if not fields:
                continue
            if fields[0] == "include" and len(fields) == 2:
                included = os.path.abspath(os.path.join(base, fields[1]))
                if included in including:
                    raise DiskError("%s: %s includes itself" % (where, fields[1]))
                if not os.path.isfile(included):
                    raise DiskError("%s: no manifest %s" % (where, included))
                entries.extend(read_entries(included, including + (included,)))
                continue
            if fields[0] == "dir" and len(fields) == 2:
                entries.append(("dir", fields[1], None))
            elif fields[0] == "file" and len(fields) == 3:
                source = os.path.join(base, fields[2])
                if not os.path.isfile(source):
                    raise DiskError("%s: no file %s" % (where, source))
                entries.append(("file", fields[1], source))
            elif fields[0] == "link" and len(fields) == 3:
                entries.append(("link", fields[1], fields[2]))
            else:
                raise DiskError("%s: an entry is \"dir PATH\", \"file PATH SOURCE\", "
                                "\"link PATH TARGET\" or \"include MANIFEST\"" % where)
            name = fields[1]
            if name.startswith("\\") or "/" in name or ".." in name.split("\\"):
                raise DiskError("%s: %s is not a path below the root" % (where, name))
    return entries


def read_manifest(path):
    """[(kind, dos path, source path or None)], with every directory before what it holds.

    "include MANIFEST" puts another manifest's entries in its place, each source
    found beside the manifest that names it: a test's disk is a shared one and
    its own files (forever95_add_w95t_test's DISK).
    """
    entries = read_entries(path, (os.path.abspath(path),))
    made = set()
    files = set()
    for kind, name, source in entries:
        parent = name.rsplit("\\", 1)[0] if "\\" in name else ""
        if parent and parent.upper() not in made:
            raise DiskError("%s: %s comes before its directory %s" % (path, name, parent))
        if kind == "dir":
            made.add(name.upper())
        elif kind == "file":
            files.add(name.upper())
        elif source.upper() not in files:
            raise DiskError("%s: %s links to %s, which no file before it is" % (path, name, source))
    return entries


def dos_stamp(seconds):
    """A time as a FAT entry keeps it: its DOS date and its DOS time."""
    when = time.gmtime(seconds)
    date = ((when.tm_year - 1980) << 9) | (when.tm_mon << 5) | when.tm_mday
    return date, (when.tm_hour << 11) | (when.tm_min << 5) | (when.tm_sec // 2)


def link_for(entries, name, target):
    """The bytes of a link at @p name to the file @p target, both as the disk holds them.

    Every folder and file on the way has the fixed time mtools gives the disk, and the link
    reaches the 8.3 names, which all of the disks' programs have (PROVISIONAL for others).
    """
    sizes = {entry_name.upper(): os.path.getsize(source)
             for kind, entry_name, source in entries if kind == "file"}
    date, clock = dos_stamp(EPOCH)
    parts = target.split("\\")
    components = [(part, 0, date, clock, True) for part in parts[:-1]]
    components.append((parts[-1], sizes[target.upper()], date, clock, False))
    folder = "C:\\" + name.rsplit("\\", 1)[0] if "\\" in name else "C:\\"
    stamp = (EPOCH + 11644473600) * 10000000
    whole = "C:\\" + target.upper()
    return shell_link.link_bytes(whole, components, folder, whole.rsplit("\\", 1)[0],
                                 int(SERIAL, 16), (stamp, stamp, stamp), sizes[target.upper()])


def master_boot_record():
    """An MBR with no code, one active FAT32 (LBA) partition, as the guest's says."""
    record = bytearray(SECTOR)
    entry = (bytes([0x80]) + PARTITION_CHS_START + bytes([0x0C]) + PARTITION_CHS_END +
             struct.pack("<II", PARTITION_START, PARTITION_SECTORS))
    record[446:462] = entry
    record[510:512] = b"\x55\xaa"
    return bytes(record)


def chs(sector, heads=HEADS):
    """A sector's place as a partition entry gives it to a BIOS: head, sector, cylinder."""
    cylinder = sector // (heads * TRACK_SECTORS)
    head = sector // TRACK_SECTORS % heads
    in_track = sector % TRACK_SECTORS + 1
    return bytes([head, in_track | (cylinder >> 2 & 0xC0), cylinder & 0xFF])


def ide_boot_record():
    """The IDE disk's MBR: code that hands the boot on, one active FAT32 (LBA) partition."""
    record = bytearray(SECTOR)
    record[0:len(IDE_BOOT_CODE)] = IDE_BOOT_CODE
    last = PARTITION_START + IDE_PARTITION_SECTORS - 1
    entry = (bytes([0x80]) + chs(PARTITION_START) + bytes([0x0C]) + chs(last) +
             struct.pack("<II", PARTITION_START, IDE_PARTITION_SECTORS))
    record[446:462] = entry
    record[510:512] = b"\x55\xaa"
    return bytes(record)


def fat12_boot_record():
    """DISK2.SH's MBR: no code, one FAT12 partition, not active."""
    record = bytearray(SECTOR)
    last = PARTITION_START + FAT12_PARTITION_SECTORS - 1
    entry = (bytes([0x00]) + chs(PARTITION_START, FAT12_HEADS) + bytes([0x01]) +
             chs(last, FAT12_HEADS) + struct.pack("<II", PARTITION_START, FAT12_PARTITION_SECTORS))
    record[446:462] = entry
    record[510:512] = b"\x55\xaa"
    return bytes(record)


def run(arguments, environment):
    result = subprocess.run(arguments, env=environment, capture_output=True, text=True)
    if result.returncode != 0:
        raise DiskError("%s failed: %s" % (" ".join(arguments), result.stderr.strip()))


def write_volume(raw, entries, work, ide=False, fat12=False):
    environment = dict(os.environ)
    environment.update({"MTOOLS_SKIP_CHECK": "1", "MTOOLSRC": os.devnull,
                        "SOURCE_DATE_EPOCH": str(EPOCH), "TZ": "UTC"})
    volume = "%s@@%d" % (raw, PARTITION_START * SECTOR)
    if fat12:
        # DISK2.SH's mformat line, as the reference machine's D: was made.
        command = ["mformat", "-i", volume, "-T", str(FAT12_PARTITION_SECTORS),
                   "-h", str(FAT12_HEADS), "-n", str(TRACK_SECTORS), "-H", str(PARTITION_START),
                   "-c", "1", "-r", str(FAT12_ROOT_SECTORS), "-v", FAT12_LABEL,
                   "-N", FAT12_SERIAL, "::"]
    else:
        if ide:
            shape = ["-T", str(IDE_PARTITION_SECTORS), "-c", str(IDE_CLUSTER_SECTORS)]
        else:
            shape = ["-T", str(PARTITION_SECTORS), "-c", str(CLUSTER_SECTORS), "-L",
                     str(FAT_SECTORS)]
        command = (["mformat", "-i", volume, "-F"] + shape +
                   ["-h", str(HEADS), "-s", str(TRACK_SECTORS), "-H", str(PARTITION_START),
                    "-N", SERIAL, "::"])
    run(command, environment)
    for index, (kind, name, source) in enumerate(entries):
        target = "::/" + name.replace("\\", "/")
        if kind == "dir":
            run(["mmd", "-i", volume, target], environment)
            continue
        # mcopy -m keeps the source's time: a copy of it carries the fixed one.
        staged = os.path.join(work, "%d" % index)
        if kind == "link":
            with open(staged, "wb") as handle:
                handle.write(link_for(entries, name, source))
        else:
            shutil.copyfile(source, staged)
        os.utime(staged, (EPOCH, EPOCH))
        run(["mcopy", "-m", "-i", volume, staged, target], environment)


def kept_pages(raw):
    """[(page number, its bytes)] of the pages holding anything, from the file's data extents."""
    pages = []
    with open(raw, "rb") as handle:
        descriptor = handle.fileno()
        end = os.fstat(descriptor).st_size
        offset = 0
        while offset < end:
            try:
                start = os.lseek(descriptor, offset, os.SEEK_DATA)
            except OSError:
                break
            stop = os.lseek(descriptor, start, os.SEEK_HOLE)
            page = start // PAGE
            while page * PAGE < stop:
                handle.seek(page * PAGE)
                data = handle.read(PAGE)
                if data.strip(b"\0"):
                    pages.append((page, data.ljust(PAGE, b"\0")))
                page += 1
            offset = max(stop, page * PAGE)
    return pages


def write_sparse(raw, out):
    pages = kept_pages(raw)
    header = MAGIC + struct.pack("<IIIIIII", VERSION, SECTOR, PAGE, DISK_SECTORS, len(pages), 0, 0)
    partial = out + ".part"
    with open(partial, "wb") as handle:
        handle.write(header)
        handle.write(b"".join(struct.pack("<I", number) for number, _ in pages))
        for _, data in pages:
            handle.write(data)
    os.replace(partial, out)
    return len(pages)


def make(manifest, out, raw_out=None, ide_out=None):
    entries = read_manifest(manifest)
    with tempfile.TemporaryDirectory() as work:
        raw = raw_out or os.path.join(work, "disk.img")
        with open(raw, "wb") as handle:
            handle.write(master_boot_record())
            handle.truncate(DISK_SECTORS * SECTOR)
        write_volume(raw, entries, work)
        if ide_out is not None:
            make_ide(entries, ide_out, work)
        return write_sparse(raw, out)


def make_ide(entries, out, work):
    """The same files on the IDE disk, written whole: a raw image a drive serves as it is."""
    partial = out + ".part"
    with open(partial, "wb") as handle:
        handle.write(ide_boot_record())
        handle.truncate(IDE_SECTORS * SECTOR)
    write_volume(partial, entries, work, ide=True)
    os.replace(partial, out)


def make_fat12(manifest, out):
    """DISK2.SH's disk with the manifest's files on it, written whole."""
    entries = read_manifest(manifest)
    with tempfile.TemporaryDirectory() as work:
        partial = out + ".part"
        with open(partial, "wb") as handle:
            handle.write(fat12_boot_record())
            handle.truncate(FAT12_SECTORS * SECTOR)
        write_volume(partial, entries, work, fat12=True)
        os.replace(partial, out)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("manifest")
    parser.add_argument("out")
    parser.add_argument("--raw", help="also keep the whole disk, sparse, at this path")
    parser.add_argument("--ide", help="also make the 64 MiB disk an IDE drive serves, here")
    parser.add_argument("--fat12", action="store_true",
                        help="make OUT the FAT12 second disk Q72FLOP measured D: on")
    args = parser.parse_args(argv)
    if args.fat12 and (args.raw or args.ide):
        parser.error("--fat12 makes one raw disk, and takes neither --raw nor --ide")
    try:
        if args.fat12:
            make_fat12(args.manifest, args.out)
        else:
            make(args.manifest, args.out, args.raw, args.ide)
    except DiskError as error:
        print("disk_image: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
