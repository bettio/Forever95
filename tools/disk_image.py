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
  fill W95T\\S1M.TXT 1048576 x64
                          a file of that many bytes: x64 is SHOTS' 'x' with
                          CR LF ending every 64, zero is zeros
  bytes W95T\\INFO 0000000001000000
                          a file of exactly those bytes, in hexadecimal
  link "WINDOWS\\Start Menu\\Programs\\Calculator.lnk" WINDOWS\\CALC.EXE
                          a shortcut to a file the disk holds, as Windows 95's
                          shell writes one (tools/shell_link.py, ADR-221)
  include ../w95t.txt     another manifest's entries, in this place
  drop W95T\\BIN\\A.TXT     a file an earlier line made taken out again, so that a
                          later line makes it anew after the others: a folder's
                          entries in the order a session left them (SHOTSW22)

A name with a space in it is written in double quotes. After its own fields
an entry other than include may take

  time=1996-08-24T10:30[:SS]   its stamps, creation, access and write, as a
                          FAT entry keeps them (local time); a link records
                          its target's and its folders' stamps
  attr=RH                 its attribute byte exactly, from A (archive), H
                          (hidden), R (read-only) and S (system); attr= alone
                          is none of them. Without it a file is archive, as
                          mcopy makes it, and a directory has nothing more.

A line for a path an earlier line named takes that line's place, so a
manifest that includes another can stamp or replace what the other made;
a directory stays a directory. A file dropped is made again only by a
line after the drop, in that line's place.

mtools writes the volume (it is on the PATH through tools/env.sh), with
every time it writes fixed by SOURCE_DATE_EPOCH unless an entry gives its
own, and the volume's serial fixed, so the same manifest always makes the
same disk. Each disk is made in a scratch folder, in memory when there is
room there, and put in OUT's place only when its bytes differ from what OUT
holds (tools/media_files.py): an unchanged disk keeps its file and its date,
so nothing made from it is made again.

With --ide, the same files also go on a disk for an IDE drive (ADR-194): a
raw file of 64 MiB, small enough to copy, one FAT32 partition at sector 63
with a sector a cluster, and an MBR whose code asks the BIOS for its next
device (int 18h), so a boot from a CD-ROM beside it needs no boot order.
--ide-mib makes it another size, from 64 MiB to 8 GiB, its clusters as
Windows 95's FORMAT chooses them for FAT32: a sector below 260 MB, 4 KiB from
there (ADR-512). It stays sparse: what is written is what the files fill.

With --fat12, OUT is instead the second IDE disk Q72FLOP measured D: on
(ADR-195), as w95tests/HOST/DISK2.SH made it for the reference machine: 4 MB
as 8 cylinders of 16 heads and 63 sectors, one FAT12 partition (type 1, not
active, an MBR with no code) from sector 63 to the end of cylinder 2,
formatted as a 1.44 MB floppy is: a sector a cluster, 224 root entries, the
label W95TFLOP and the serial 1995-0824.

  disk_image.py MANIFEST OUT [--raw RAW] [--ide IDE [--ide-mib MIB]]
  disk_image.py --fat12 MANIFEST OUT
"""

import argparse
import calendar
import datetime
import os
import re
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import media_files  # noqa: E402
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
# Its other sizes (ADR-512): Windows 95's FORMAT gives FAT32 a sector a cluster below 260 MB,
# then 4 KiB to 8 GB; a partition entry's CHS stops at cylinder 1023, head 254, sector 63.
IDE_MIB = 64
IDE_MIB_MOST = 8192
IDE_SMALL_SECTORS = 260 * 1000 * 1000 // SECTOR
IDE_LARGE_CLUSTER_SECTORS = 8
CHS_MOST = bytes([0xFE, 0xFF, 0xFF])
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


# The entries that take a file's place, and how many fields each has before its options.
FILE_KINDS = {"file": 2, "fill": 3, "bytes": 2, "link": 2}
FILL_PATTERNS = ("x64", "zero")
ATTRIBUTE_LETTERS = "AHRS"
TIME_FORMAT = re.compile(r"^(\d{4})-(\d\d)-(\d\d)T(\d\d):(\d\d)(?::(\d\d))?$")
# The years a FAT entry's date can hold.
FIRST_YEAR = 1980
LAST_YEAR = 2107


class Entry:
    """One thing the disk holds, as its manifest line named it."""

    def __init__(self, kind, name, where):
        self.kind = kind
        self.name = name
        self.where = where
        # file: the file copied; link: the DOS path of the file it reaches.
        self.source = None
        self.size = 0
        self.pattern = None
        self.data = b""
        # Seconds since 1970 of the local time FAT keeps; None for the fixed one.
        self.time = None
        # The attribute letters to set exactly; None for what mtools makes.
        self.attributes = None

    def stamp(self):
        return EPOCH if self.time is None else self.time

    def length(self):
        if self.kind == "file":
            return os.path.getsize(self.source)
        if self.kind == "fill":
            return self.size
        return len(self.data)


def read_time(text, where):
    match = TIME_FORMAT.match(text)
    if match is None:
        raise DiskError("%s: a time is YYYY-MM-DDTHH:MM or YYYY-MM-DDTHH:MM:SS, not %s" %
                        (where, text))
    numbers = [int(part or 0) for part in match.groups()]
    try:
        when = datetime.datetime(*numbers)
    except ValueError:
        raise DiskError("%s: %s is no time" % (where, text))
    if not FIRST_YEAR <= when.year <= LAST_YEAR:
        raise DiskError("%s: a FAT entry keeps the years %d to %d, not %d" %
                        (where, FIRST_YEAR, LAST_YEAR, when.year))
    return calendar.timegm(when.timetuple())


def read_attributes(text, where):
    letters = text.upper()
    unknown = any(letter not in ATTRIBUTE_LETTERS for letter in letters)
    if unknown or len(set(letters)) != len(letters):
        raise DiskError("%s: attributes are each of A, H, R and S at most once, not %s" %
                        (where, text))
    return letters


def read_options(entry, options, where):
    for option in options:
        key, equals, value = option.partition("=")
        if not equals or key not in ("time", "attr"):
            raise DiskError("%s: %s is not time= or attr=" % (where, option))
        if key == "time":
            entry.time = read_time(value, where)
        else:
            entry.attributes = read_attributes(value, where)


def read_entry(fields, base, where):
    """The entry a line's fields name, its source found beside its manifest."""
    kind = fields[0]
    count = 1 if kind == "dir" else FILE_KINDS.get(kind)
    if count is None or len(fields) < 1 + count:
        raise DiskError("%s: an entry is \"dir PATH\", \"file PATH SOURCE\", "
                        "\"fill PATH SIZE x64|zero\", \"bytes PATH HEX\", \"link PATH TARGET\", "
                        "\"drop PATH\" or \"include MANIFEST\", then time= and attr=" % where)
    entry = Entry(kind, fields[1], where)
    if kind == "file":
        entry.source = os.path.join(base, fields[2])
        if not os.path.isfile(entry.source):
            raise DiskError("%s: no file %s" % (where, entry.source))
    elif kind == "fill":
        if not fields[2].isdigit() or fields[3] not in FILL_PATTERNS:
            raise DiskError("%s: a fill is a size in bytes and x64 or zero" % where)
        entry.size = int(fields[2])
        entry.pattern = fields[3]
    elif kind == "bytes":
        try:
            entry.data = bytes.fromhex(fields[2])
        except ValueError:
            raise DiskError("%s: %s is not bytes in hexadecimal" % (where, fields[2]))
    elif kind == "link":
        entry.source = fields[2]
    read_options(entry, fields[1 + count:], where)
    name = entry.name
    if name.startswith("\\") or "/" in name or ".." in name.split("\\"):
        raise DiskError("%s: %s is not a path below the root" % (where, name))
    return entry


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
            if fields[0] == "drop" and len(fields) == 2:
                entries.append(Entry("drop", fields[1], where))
                continue
            if fields[0] == "include" and len(fields) == 2:
                included = os.path.abspath(os.path.join(base, fields[1]))
                if included in including:
                    raise DiskError("%s: %s includes itself" % (where, fields[1]))
                if not os.path.isfile(included):
                    raise DiskError("%s: no manifest %s" % (where, included))
                entries.extend(read_entries(included, including + (included,)))
                continue
            entries.append(read_entry(fields, base, where))
    return entries


def read_manifest(path):
    """[Entry], each path once, with every directory before what it holds.

    "include MANIFEST" puts another manifest's entries in its place, each source
    found beside the manifest that names it: a test's disk is a shared one and
    its own files (forever95_add_w95t_test's DISK). A later line for a path
    takes the earlier line's place, where the path was first named.
    """
    entries = []
    places = {}
    for entry in read_entries(path, (os.path.abspath(path),)):
        key = entry.name.upper()
        if entry.kind == "drop":
            if key not in places or entries[places[key]].kind == "dir":
                raise DiskError("%s: %s is no file a line before made" % (entry.where, entry.name))
            entries[places.pop(key)] = None
            continue
        if key not in places:
            places[key] = len(entries)
            entries.append(entry)
            continue
        earlier = entries[places[key]]
        if (earlier.kind == "dir") != (entry.kind == "dir"):
            raise DiskError("%s: %s is a %s already (%s)" % (
                entry.where, entry.name, "directory" if earlier.kind == "dir" else "file",
                earlier.where))
        entries[places[key]] = entry
    entries = [entry for entry in entries if entry is not None]
    made = set()
    files = set()
    for entry in entries:
        name = entry.name
        parent = name.rsplit("\\", 1)[0] if "\\" in name else ""
        if parent and parent.upper() not in made:
            raise DiskError("%s: %s comes before its directory %s" % (path, name, parent))
        if entry.kind == "dir":
            made.add(name.upper())
        elif entry.kind != "link":
            files.add(name.upper())
        elif entry.source.upper() not in files:
            raise DiskError("%s: %s links to %s, which no file before it is" %
                            (path, name, entry.source))
    return entries


def dos_stamp(seconds):
    """A time as a FAT entry keeps it: its DOS date and its DOS time."""
    when = time.gmtime(seconds)
    date = ((when.tm_year - 1980) << 9) | (when.tm_mon << 5) | when.tm_mday
    return date, (when.tm_hour << 11) | (when.tm_min << 5) | (when.tm_sec // 2)


def link_for(entries, link):
    """The bytes of @p link to the file it names, both as the disk holds them.

    Every folder and file on the way carries the stamps the disk gives it, and the link
    reaches the 8.3 names, which all of the disks' programs have (PROVISIONAL for others).
    """
    named = {entry.name.upper(): entry for entry in entries}
    target = named[link.source.upper()]
    parts = link.source.split("\\")
    components = []
    for depth, part in enumerate(parts[:-1]):
        folder = named.get("\\".join(parts[:depth + 1]).upper())
        date, clock = dos_stamp(folder.stamp() if folder is not None else EPOCH)
        components.append((part, 0, date, clock, True))
    size = target.length()
    date, clock = dos_stamp(target.stamp())
    components.append((parts[-1], size, date, clock, False))
    folder = "C:\\" + link.name.rsplit("\\", 1)[0] if "\\" in link.name else "C:\\"
    stamp = (target.stamp() + 11644473600) * 10000000
    whole = "C:\\" + link.source.upper()
    return shell_link.link_bytes(whole, components, folder, whole.rsplit("\\", 1)[0],
                                 int(SERIAL, 16), (stamp, stamp, stamp), size)


def contents(entries, entry):
    """The bytes a file entry puts on the disk."""
    if entry.kind == "file":
        with open(entry.source, "rb") as handle:
            return handle.read()
    if entry.kind == "fill":
        if entry.pattern == "zero":
            return bytes(entry.size)
        line = b"x" * 62 + b"\r\n"
        return (line * (entry.size // len(line) + 1))[:entry.size]
    if entry.kind == "bytes":
        return entry.data
    return link_for(entries, entry)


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


def ide_shape(mib):
    """An IDE disk's sectors, its partition's and its clusters' (ADR-194, ADR-512)."""
    sectors = mib * 1024 * 1024 // SECTOR
    partition = sectors - PARTITION_START
    cluster = IDE_CLUSTER_SECTORS if partition < IDE_SMALL_SECTORS else IDE_LARGE_CLUSTER_SECTORS
    return sectors, partition, cluster


def ide_boot_record(partition=IDE_PARTITION_SECTORS):
    """The IDE disk's MBR: code that hands the boot on, one active FAT32 (LBA) partition."""
    record = bytearray(SECTOR)
    record[0:len(IDE_BOOT_CODE)] = IDE_BOOT_CODE
    last = PARTITION_START + partition - 1
    end = chs(last) if last // (HEADS * TRACK_SECTORS) <= 1023 else CHS_MOST
    entry = (bytes([0x80]) + chs(PARTITION_START) + bytes([0x0C]) + end +
             struct.pack("<II", PARTITION_START, partition))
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


def set_attributes(volume, entry, environment):
    """The entry's attribute byte exactly as its manifest gave it, archive included."""
    if entry.attributes is None:
        return
    flags = [("+" if letter in entry.attributes else "-") + letter.lower()
             for letter in ATTRIBUTE_LETTERS]
    run(["mattrib", "-i", volume] + flags + ["::/" + entry.name.replace("\\", "/")], environment)


def folder_of(entry):
    return entry.name.rsplit("\\", 1)[0] if "\\" in entry.name else ""


def batches(entries):
    """A directory alone, and each run of file entries in a row into one directory together."""
    run_of = []
    for entry in entries:
        moved = run_of and folder_of(entry).upper() != folder_of(run_of[0]).upper()
        if run_of and (entry.kind == "dir" or moved):
            yield run_of
            run_of = []
        if entry.kind == "dir":
            yield [entry]
        else:
            run_of.append(entry)
    if run_of:
        yield run_of


def write_volume(raw, entries, work, ide=False, fat12=False, ide_mib=IDE_MIB):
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
            _sectors, partition, cluster = ide_shape(ide_mib)
            shape = ["-T", str(partition), "-c", str(cluster)]
        else:
            shape = ["-T", str(PARTITION_SECTORS), "-c", str(CLUSTER_SECTORS), "-L",
                     str(FAT_SECTORS)]
        command = (["mformat", "-i", volume, "-F"] + shape +
                   ["-h", str(HEADS), "-s", str(TRACK_SECTORS), "-H", str(PARTITION_START),
                    "-N", SERIAL, "::"])
    run(command, environment)
    # A disk and its IDE twin are written in one work directory: each stages apart.
    work = tempfile.mkdtemp(dir=work)
    for number, batch in enumerate(batches(entries)):
        first = batch[0]
        if first.kind == "dir":
            # mmd stamps a directory, and its . and .., with SOURCE_DATE_EPOCH.
            stamped = dict(environment, SOURCE_DATE_EPOCH=str(first.stamp()))
            run(["mmd", "-i", volume, "::/" + first.name.replace("\\", "/")], stamped)
            set_attributes(volume, first, environment)
            continue
        # mcopy -m keeps each source's time: the staged copies carry the stamps.
        stage = os.path.join(work, "batch%d" % number)
        os.mkdir(stage)
        staged = []
        for entry in batch:
            path = os.path.join(stage, entry.name.rsplit("\\", 1)[-1])
            with open(path, "wb") as handle:
                handle.write(contents(entries, entry))
            os.utime(path, (entry.stamp(), entry.stamp()))
            staged.append(path)
        folder = folder_of(first).replace("\\", "/")
        if len(staged) == 1:
            target = "::/" + first.name.replace("\\", "/")
        else:
            target = "::/" + folder + ("/" if folder else "")
        run(["mcopy", "-m", "-i", volume] + staged + [target], environment)
        for entry in batch:
            set_attributes(volume, entry, environment)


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


def write_sparse(raw, out, work):
    pages = kept_pages(raw)
    header = MAGIC + struct.pack("<IIIIIII", VERSION, SECTOR, PAGE, DISK_SECTORS, len(pages), 0, 0)
    made = os.path.join(work, "disk.f95d")
    with open(made, "wb") as handle:
        handle.write(header)
        handle.write(b"".join(struct.pack("<I", number) for number, _ in pages))
        for _, data in pages:
            handle.write(data)
    media_files.install(made, out)
    return len(pages)


def scratch(out):
    """A folder to make a disk in: the 4 GiB disk is sparse, and what it, its IDE
    twin and the files staged for each hold is far less than 256 MiB."""
    return media_files.scratch_dir("disk_image-", 256 << 20, os.path.dirname(os.path.abspath(out)))


def make(manifest, out, raw_out=None, ide_out=None, ide_mib=IDE_MIB):
    entries = read_manifest(manifest)
    work = scratch(out)
    try:
        raw = raw_out or os.path.join(work, "disk.img")
        with open(raw, "wb") as handle:
            handle.write(master_boot_record())
            handle.truncate(DISK_SECTORS * SECTOR)
        write_volume(raw, entries, work)
        if ide_out is not None:
            make_ide(entries, ide_out, work, ide_mib)
        return write_sparse(raw, out, work)
    finally:
        media_files.remove(work)


def make_ide(entries, out, work, mib=IDE_MIB):
    """The same files on the IDE disk: a raw image a drive serves as it is, its holes kept."""
    sectors, partition, _cluster = ide_shape(mib)
    made = os.path.join(work, "ide.img")
    with open(made, "wb") as handle:
        handle.write(ide_boot_record(partition))
        handle.truncate(sectors * SECTOR)
    write_volume(made, entries, work, ide=True, ide_mib=mib)
    media_files.install(made, out)


def make_fat12(manifest, out):
    """DISK2.SH's disk with the manifest's files on it, written whole."""
    entries = read_manifest(manifest)
    work = scratch(out)
    try:
        made = os.path.join(work, "fat12.img")
        with open(made, "wb") as handle:
            handle.write(fat12_boot_record())
            handle.truncate(FAT12_SECTORS * SECTOR)
        write_volume(made, entries, work, fat12=True)
        media_files.install(made, out)
    finally:
        media_files.remove(work)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("manifest")
    parser.add_argument("out")
    parser.add_argument("--raw", help="also keep the whole disk, sparse, at this path")
    parser.add_argument("--ide", help="also make the 64 MiB disk an IDE drive serves, here")
    parser.add_argument("--ide-mib", type=int, default=IDE_MIB,
                        help="the IDE disk's size in MiB, %d to %d" % (IDE_MIB, IDE_MIB_MOST))
    parser.add_argument("--fat12", action="store_true",
                        help="make OUT the FAT12 second disk Q72FLOP measured D: on")
    args = parser.parse_args(argv)
    if args.fat12 and (args.raw or args.ide):
        parser.error("--fat12 makes one raw disk, and takes neither --raw nor --ide")
    if not IDE_MIB <= args.ide_mib <= IDE_MIB_MOST:
        parser.error("--ide-mib %d: an IDE disk is %d to %d MiB" % (args.ide_mib, IDE_MIB,
                                                                     IDE_MIB_MOST))
    try:
        if args.fat12:
            make_fat12(args.manifest, args.out)
        else:
            make(args.manifest, args.out, args.raw, args.ide, args.ide_mib)
    except DiskError as error:
        print("disk_image: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
