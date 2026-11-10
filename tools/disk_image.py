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

mtools writes the volume (it is on the PATH through tools/env.sh), with
every time it writes fixed by SOURCE_DATE_EPOCH, and the volume's serial
fixed, so the same manifest always makes the same disk.

  disk_image.py MANIFEST OUT [--raw RAW]
"""

import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile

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
SERIAL = "19951108"
# 1996-01-01 12:00:00 UTC: one fixed time for every entry mtools writes.
EPOCH = 820497600
MAGIC = b"F95D"
VERSION = 1


class DiskError(Exception):
    """A manifest or a tool run that cannot make the disk."""


def read_manifest(path):
    """[(kind, dos path, source path or None)], with every directory before what it holds."""
    entries = []
    base = os.path.dirname(os.path.abspath(path))
    with open(path, encoding="utf-8") as handle:
        for number, line in enumerate(handle, 1):
            fields = line.split("#", 1)[0].split()
            if not fields:
                continue
            where = "%s:%d" % (path, number)
            if fields[0] == "dir" and len(fields) == 2:
                entries.append(("dir", fields[1], None))
            elif fields[0] == "file" and len(fields) == 3:
                source = os.path.join(base, fields[2])
                if not os.path.isfile(source):
                    raise DiskError("%s: no file %s" % (where, source))
                entries.append(("file", fields[1], source))
            else:
                raise DiskError("%s: an entry is \"dir PATH\" or \"file PATH SOURCE\"" % where)
            name = fields[1]
            if name.startswith("\\") or "/" in name or ".." in name.split("\\"):
                raise DiskError("%s: %s is not a path below the root" % (where, name))
    made = set()
    for kind, name, _ in entries:
        parent = name.rsplit("\\", 1)[0] if "\\" in name else ""
        if parent and parent.upper() not in made:
            raise DiskError("%s: %s comes before its directory %s" % (path, name, parent))
        if kind == "dir":
            made.add(name.upper())
    return entries


def master_boot_record():
    """An MBR with no code, one active FAT32 (LBA) partition, as the guest's says."""
    record = bytearray(SECTOR)
    entry = (bytes([0x80]) + PARTITION_CHS_START + bytes([0x0C]) + PARTITION_CHS_END +
             struct.pack("<II", PARTITION_START, PARTITION_SECTORS))
    record[446:462] = entry
    record[510:512] = b"\x55\xaa"
    return bytes(record)


def run(arguments, environment):
    result = subprocess.run(arguments, env=environment, capture_output=True, text=True)
    if result.returncode != 0:
        raise DiskError("%s failed: %s" % (" ".join(arguments), result.stderr.strip()))


def write_volume(raw, entries, work):
    environment = dict(os.environ)
    environment.update({"MTOOLS_SKIP_CHECK": "1", "MTOOLSRC": os.devnull,
                        "SOURCE_DATE_EPOCH": str(EPOCH), "TZ": "UTC"})
    volume = "%s@@%d" % (raw, PARTITION_START * SECTOR)
    run(["mformat", "-i", volume, "-F", "-T", str(PARTITION_SECTORS), "-h", str(HEADS), "-s",
         str(TRACK_SECTORS), "-H", str(PARTITION_START), "-c", str(CLUSTER_SECTORS), "-L",
         str(FAT_SECTORS), "-N", SERIAL, "::"], environment)
    for index, (kind, name, source) in enumerate(entries):
        target = "::/" + name.replace("\\", "/")
        if kind == "dir":
            run(["mmd", "-i", volume, target], environment)
            continue
        # mcopy -m keeps the source's time: a copy of it carries the fixed one.
        staged = os.path.join(work, "%d" % index)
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


def make(manifest, out, raw_out=None):
    entries = read_manifest(manifest)
    with tempfile.TemporaryDirectory() as work:
        raw = raw_out or os.path.join(work, "disk.img")
        with open(raw, "wb") as handle:
            handle.write(master_boot_record())
            handle.truncate(DISK_SECTORS * SECTOR)
        write_volume(raw, entries, work)
        return write_sparse(raw, out)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("manifest")
    parser.add_argument("out")
    parser.add_argument("--raw", help="also keep the whole disk, sparse, at this path")
    args = parser.parse_args(argv)
    try:
        make(args.manifest, args.out, args.raw)
    except DiskError as error:
        print("disk_image: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
