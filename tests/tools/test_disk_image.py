#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/disk_image.py, held on manifests of my own (ADR-180).

A manifest makes a disk of the guest's shape whose pages are the ones
holding anything, whose entries mtools reads back, and whose bytes are the
same each time; the stamps, attribute bytes and contents its entries give
come back slot for slot (tools/fat_entries.py); each malformed manifest is
refused for its own reason. A disk made again from what made it keeps its
file and its date, and one whose files changed is put in its place.

  test_disk_image.py TOOLS_DIR
"""
import calendar
import contextlib
import importlib.util
import io
import os
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


failures = []


def expect(condition, what):
    if not condition:
        failures.append(what)
        print("FAIL: %s" % what)


def refused(tool, manifest, out, reason, what):
    stream = io.StringIO()
    with contextlib.redirect_stderr(stream):
        status = tool.main([manifest, out])
    expect(status == 1 and reason in stream.getvalue(),
           "%s: status %d, said %r" % (what, status, stream.getvalue().strip()))


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(text)


def mtools(arguments):
    environment = dict(os.environ, MTOOLS_SKIP_CHECK="1", MTOOLSRC=os.devnull)
    return subprocess.run(arguments, env=environment, capture_output=True, text=True)


def short_line(lines, name):
    """The slot line of the short entry named @p name, its 11 bytes."""
    found = [line for line in lines if ' short "%s"' % name in line]
    return found[0] if len(found) == 1 else "(%d entries %s)" % (len(found), name)


def copied_out(raw, path):
    """A file's bytes as the disk holds them, copied out by mtools; None if it cannot be."""
    with tempfile.TemporaryDirectory() as out:
        copy = os.path.join(out, "copy")
        if mtools(["mcopy", "-i", raw + "@@32256", path, copy]).returncode != 0:
            return None
        with open(copy, "rb") as handle:
            return handle.read()


def stamps(tool, fat, work):
    """Stamps, exact attributes and made contents, read back slot by slot (folders3)."""
    manifest = os.path.join(work, "stamped.txt")
    write(manifest,
          "dir FOLD time=2026-11-19T09:01\n"
          "file FOLD\\Readme.txt rev.txt time=1996-08-24T10:30\n"
          "fill FOLD\\BIG.TXT 200 x64 time=1996-08-24T10:30 attr=H\n"
          "fill FOLD\\EMPTY.TXT 0 zero\n"
          "bytes FOLD\\INFO 000000000400000007000000 attr=HA\n"
          "file FOLD\\ReadOnly.txt rev.txt time=1996-08-24T10:30:08 attr=R\n"
          "link \"FOLD\\Shortcut to Readme.lnk\" FOLD\\Readme.txt time=1996-08-24T10:30\n"
          "dir RECYCLED attr=HS\n")
    image = os.path.join(work, "STAMPED.IMG")
    made = tool.main(["--fat12", manifest, image]) == 0
    expect(made, "a manifest with stamps and attributes")
    if not made:
        return
    volume = fat.open_volume(image + "@@32256")
    root = fat.describe(fat.directory(volume, ""))
    fold = fat.describe(fat.directory(volume, "FOLD"))
    stamp = "c=1996-08-24 10:30:00+00ms a=1996-08-24 w=1996-08-24 10:30:00"
    fixed = "c=1996-01-01 12:00:00+00ms a=1996-01-01 w=1996-01-01 12:00:00"
    expect("attr=0x10 case=0x00 c=2026-11-19 09:01:00+00ms a=2026-11-19 w=2026-11-19 09:01:00"
           in short_line(root, "FOLD       "),
           "a directory keeps its stamp past the files made in it: %s" %
           short_line(root, "FOLD       "))
    expect("attr=0x16 case=0x00 " + fixed in short_line(root, "RECYCLED   "),
           "a directory hidden and system: %s" % short_line(root, "RECYCLED   "))
    for name, attributes, when, size in (("README  TXT", 0x20, stamp, 9),
                                         ("BIG     TXT", 0x02, stamp, 200),
                                         ("EMPTY   TXT", 0x20, fixed, 0),
                                         ("INFO       ", 0x22, fixed, 12),
                                         ("READONLYTXT", 0x01, stamp.replace(":00", ":08"), 9),
                                         ("SHORTC~1LNK", 0x20, stamp, None)):
        line = short_line(fold, name)
        expect("attr=0x%02X case=0x00 %s " % (attributes, when) in line and
               (size is None or line.endswith(" size=%d" % size)),
               "%s: attributes 0x%02X, its stamps and size: %s" % (name, attributes, line))
    expect(copied_out(image, "::/FOLD/BIG.TXT") == (b"x" * 62 + b"\r\n") * 3 + b"x" * 8,
           "a fill is 'x' with CR LF ending every 64 bytes")
    expect(copied_out(image, "::/FOLD/INFO") == bytes.fromhex("000000000400000007000000"),
           "bytes are written as given")
    shortcut = copied_out(image, "::/FOLD/Shortcut to Readme.lnk") or bytes(0x40)
    target = (calendar.timegm((1996, 8, 24, 10, 30, 0)) + 11644473600) * 10000000
    expect(struct.unpack("<QQQI", shortcut[0x1C:0x38]) == (target, target, target, 9),
           "a link records its target's stamps and size: %r" % (shortcut[0x1C:0x38],))

    # A manifest that includes it stamps its directory again and replaces a file of it, and
    # drops one to make it again after the others.
    again = os.path.join(work, "restamped.txt")
    write(again, "include stamped.txt\ndir FOLD time=2026-11-19T09:05\nfill FOLD\\Readme.txt 5 x64\n"
          "drop FOLD\\BIG.TXT\nfill FOLD\\BIG.TXT 7 zero\n")
    other = os.path.join(work, "RESTAMP.IMG")
    made = tool.main(["--fat12", again, other]) == 0
    expect(made, "a manifest that stamps an included one's")
    if not made:
        return
    volume = fat.open_volume(other + "@@32256")
    root = fat.describe(fat.directory(volume, ""))
    fold = fat.describe(fat.directory(volume, "FOLD"))
    expect("w=2026-11-19 09:05:00" in short_line(root, "FOLD       "),
           "the later line's stamp: %s" % short_line(root, "FOLD       "))
    expect("attr=0x20 case=0x00 %s " % fixed in short_line(fold, "README  TXT") and
           short_line(fold, "README  TXT").endswith(" size=5"),
           "the later line's file, once: %s" % short_line(fold, "README  TXT"))
    order = [line for line in fold if ' short "BIG     TXT"' in line or
             ' short "SHORTC~1LNK"' in line]
    expect(len(order) == 2 and "BIG     TXT" in order[1] and order[1].endswith(" size=7"),
           "a file dropped and made again comes after the others: %r" % order)

    # FAT32 takes the same attributes.
    raw = os.path.join(work, "stamped.img")
    expect(tool.main([manifest, os.path.join(work, "STAMPED.DSK"), "--raw", raw]) == 0,
           "the same manifest on the guest's FAT32 shape")
    for path, letters in (("::/FOLD/BIG.TXT", ["H"]), ("::/RECYCLED", ["SH"]),
                          ("::/FOLD/Readme.txt", ["A"])):
        shown = mtools(["mattrib", "-i", raw + "@@32256", path]).stdout
        expect(shown.split("::")[0].split() == letters, "%s on FAT32: %r" % (path, shown))


def main():
    tool = load(sys.argv[1], "disk_image")
    with tempfile.TemporaryDirectory() as work:
        write(os.path.join(work, "rev.txt"), "fc1a4cc\r\n")
        manifest = os.path.join(work, "c.txt")
        write(manifest, "# a C: of my own\ndir W95T\ndir W95T\\TMP\nfile W95T\\REV.TXT rev.txt\n")
        out = os.path.join(work, "C.DSK")
        raw = os.path.join(work, "raw.img")
        expect(tool.main([manifest, out, "--raw", raw]) == 0, "a manifest that holds makes a disk")

        with open(out, "rb") as handle:
            image = handle.read()
        fields = struct.unpack("<4s7I", image[:32])
        expect(fields[:5] == (b"F95D", 1, 512, 4096, 8388608), "the header: %r" % (fields,))
        pages = fields[5]
        expect(fields[6:] == (0, 0), "the header's last two words are zeros")
        expect(len(image) == 32 + pages * (4 + 4096), "%d pages, %d bytes" % (pages, len(image)))
        index = struct.unpack("<%dI" % pages, image[32:32 + 4 * pages])
        expect(list(index) == sorted(set(index)), "the page numbers ascend")
        expect(0 in index, "the master boot record's page is kept")
        with open(raw, "rb") as handle:
            disk = handle.read(0x900 * 4096)
        for position, number in enumerate(index):
            data = image[32 + 4 * pages + 4096 * position:][:4096]
            expect(any(data), "page %#x holds something" % number)
            if number < 0x900:
                expect(data == disk[number * 4096:(number + 1) * 4096], "page %#x as written" % number)
        kept = set(index)
        for number in range(0x900):
            if number not in kept:
                expect(not any(disk[number * 4096:(number + 1) * 4096]),
                       "page %#x left out holds nothing" % number)

        expect(disk[446:462] == bytes.fromhex("800101000cfebf083f0000004bf57f00"),
               "the partition entry is the guest's")
        boot = disk[63 * 512:64 * 512]
        expect(struct.unpack("<HBHB", boot[11:17]) == (512, 8, 32, 2), "sector, cluster, FATs")
        expect(struct.unpack("<I", boot[36:40])[0] == 8182, "each FAT is 8182 sectors")
        expect(struct.unpack("<I", boot[32:36])[0] == 8385867, "the partition's sectors")

        listing = mtools(["mdir", "-/", "-i", raw + "@@32256", "::"])
        expect(listing.returncode == 0 and "REV      TXT         9 1996-01-01  12:00" in listing.stdout
               and "TMP          <DIR>     1996-01-01  12:00" in listing.stdout,
               "mtools reads the entries back: %r" % listing.stdout)

        # The IDE disk (ADR-194): 64 MiB, a sector a cluster, an MBR that hands the boot on.
        ide = os.path.join(work, "C.IMG")
        expect(tool.main([manifest, os.path.join(work, "IDE.DSK"), "--ide", ide]) == 0,
               "a manifest makes an IDE disk too")
        expect(os.path.getsize(ide) == 64 * 1024 * 1024, "the IDE disk is 64 MiB")
        with open(ide, "rb") as handle:
            drive = handle.read(64 * 512)
        expect(drive[:4] == bytes([0xCD, 0x18, 0xEB, 0xFE]), "its MBR's code asks for int 18h")
        expect(drive[446:462] == bytes.fromhex("800101000c2820083f000000c1ff0100"),
               "its partition entry: %s" % drive[446:462].hex())
        expect(drive[510:512] == b"\x55\xaa", "its MBR's signature")
        boot = drive[63 * 512:64 * 512]
        expect(struct.unpack("<HBHB", boot[11:17]) == (512, 1, 32, 2), "a sector a cluster")
        expect(struct.unpack("<I", boot[32:36])[0] == 131009, "the IDE partition's sectors")
        listing = mtools(["mdir", "-/", "-i", ide + "@@32256", "::"])
        expect(listing.returncode == 0 and "REV      TXT         9 1996-01-01  12:00" in listing.stdout,
               "mtools reads the IDE disk's entries back: %r" % listing.stdout)

        # A bigger IDE disk (ADR-512): 512 MiB, 4 KiB clusters, sparse; the size's bounds.
        big = os.path.join(work, "BIG.IMG")
        expect(tool.main([manifest, os.path.join(work, "BIG.DSK"), "--ide", big,
                          "--ide-mib", "512"]) == 0, "a manifest makes a 512 MiB IDE disk")
        expect(os.path.getsize(big) == 512 * 1024 * 1024, "the bigger disk is 512 MiB")
        expect(os.stat(big).st_blocks * 512 < 8 * 1024 * 1024,
               "the bigger disk keeps its holes: %d bytes" % (os.stat(big).st_blocks * 512))
        with open(big, "rb") as handle:
            drive = handle.read(64 * 512)
        expect(drive[446:462] == bytes.fromhex("800101000c4504413f000000c1ff0f00"),
               "the bigger disk's partition entry: %s" % drive[446:462].hex())
        boot = drive[63 * 512:64 * 512]
        expect(struct.unpack("<HBHB", boot[11:17])[:2] == (512, 8), "4 KiB clusters")
        expect(struct.unpack("<I", boot[32:36])[0] == 1048513, "the bigger partition's sectors")
        listing = mtools(["mdir", "-/", "-i", big + "@@32256", "::"])
        expect(listing.returncode == 0 and "REV      TXT         9 1996-01-01  12:00" in listing.stdout,
               "mtools reads the bigger disk's entries back: %r" % listing.stdout)
        for wrong in ("32", "8193"):
            try:
                tool.main([manifest, os.path.join(work, "NO.DSK"), "--ide", big, "--ide-mib", wrong])
                expect(False, "--ide-mib %s is refused" % wrong)
            except SystemExit as stop:
                expect(stop.code == 2, "--ide-mib %s is refused" % wrong)

        # The second IDE disk Q72FLOP measured D: on (ADR-195), as DISK2.SH made it.
        second = os.path.join(work, "D.IMG")
        expect(tool.main(["--fat12", manifest, second]) == 0, "a manifest makes the FAT12 disk")
        expect(os.path.getsize(second) == 8 * 16 * 63 * 512,
               "the FAT12 disk is 8 cylinders of 16 heads and 63 sectors")
        with open(second, "rb") as handle:
            disk = handle.read(64 * 512)
        expect(disk[:446] == bytes(446), "its MBR has no code")
        expect(disk[446:462] == bytes.fromhex("00010100010f3f023f000000910b0000"),
               "its partition entry, FAT12 and not active: %s" % disk[446:462].hex())
        expect(disk[510:512] == b"\x55\xaa", "its MBR's signature")
        boot = disk[63 * 512:64 * 512]
        expect(boot[3:11] == b"MTOO4049", "the OEM name the reference machine's D: had")
        expect(struct.unpack("<HBHBHHBH", boot[11:24]) == (512, 1, 1, 2, 224, 2961, 0xF8, 9),
               "a sector a cluster, one reserved, two FATs of 9, 224 root entries, 2961 sectors")
        expect(boot[39:43] == struct.pack("<I", 0x19950824), "the serial 1995-0824")
        expect(boot[43:62] == b"W95TFLOP   FAT12   ", "the label and FAT12")
        listing = mtools(["mdir", "-/", "-i", second + "@@32256", "::"])
        expect(listing.returncode == 0 and "REV      TXT         9 1996-01-01  12:00" in listing.stdout
               and "W95TFLOP" in listing.stdout,
               "mtools reads the FAT12 disk's label and entries back: %r" % listing.stdout)
        twice = os.path.join(work, "D2.IMG")
        expect(tool.main(["--fat12", manifest, twice]) == 0, "the FAT12 disk again")
        with open(second, "rb") as first, open(twice, "rb") as other:
            expect(first.read() == other.read(), "the same manifest makes the same FAT12 disk")

        again = os.path.join(work, "AGAIN.DSK")
        expect(tool.main([manifest, again]) == 0, "the same manifest again")
        with open(again, "rb") as handle:
            expect(handle.read() == image, "the same manifest makes the same bytes")

        # Made again from the same files, each disk keeps its file and its date, so
        # nothing made from it is made again; from a changed file, each is replaced.
        write(os.path.join(work, "note.txt"), "one\r\n")
        noted = os.path.join(work, "noted.txt")
        write(noted, "file NOTE.TXT note.txt\n")
        kept = [os.path.join(work, name) for name in ("KEPT.DSK", "KEPT.IMG", "KEPT_D.IMG")]

        def make_kept():
            return (tool.main([noted, kept[0], "--ide", kept[1]]) == 0 and
                    tool.main(["--fat12", noted, kept[2]]) == 0)

        def files_of(paths):
            return [(os.stat(path).st_ino, os.stat(path).st_mtime_ns) for path in paths]

        expect(make_kept(), "the disks to make again")
        first = files_of(kept)
        expect(make_kept(), "the same disks again")
        expect(files_of(kept) == first, "the same files leave each disk's file as it was")
        write(os.path.join(work, "note.txt"), "two\r\n")
        expect(make_kept(), "the disks from a changed file")
        changed = files_of(kept)
        expect(all(old != new for old, new in zip(first, changed)),
               "a changed file puts each disk in its place again")
        listing = mtools(["mtype", "-i", kept[1] + "@@32256", "::/NOTE.TXT"])
        expect(listing.returncode == 0 and listing.stdout.strip() == "two",
               "the IDE disk put in place holds the changed file: %r" % listing.stdout)

        # A manifest that includes another, from a directory of its own.
        sub = os.path.join(work, "sub")
        os.mkdir(sub)
        write(os.path.join(sub, "b.txt"), "own\r\n")
        including = os.path.join(sub, "inc.txt")
        write(including, "include ../c.txt\ndir W95T\\OUT\nfile W95T\\OUT\\B.TXT b.txt\n")
        both = os.path.join(work, "BOTH.DSK")
        both_raw = os.path.join(work, "both.img")
        expect(tool.main([including, both, "--raw", both_raw]) == 0, "a manifest that includes one")
        listing = mtools(["mdir", "-/", "-i", both_raw + "@@32256", "::/W95T"])
        expect(listing.returncode == 0 and "REV      TXT         9" in listing.stdout
               and "TMP          <DIR>" in listing.stdout and "B        TXT         5" in listing.stdout,
               "the included manifest's entries and the including one's: %r" % listing.stdout)

        # A name with a space, in quotes, and a link to a file the disk holds (ADR-221).
        linked = os.path.join(work, "linked.txt")
        write(linked, "include c.txt\ndir \"W95T\\Start Menu\"\n"
              "link \"W95T\\Start Menu\\Rev.lnk\" W95T\\REV.TXT\n")
        linked_raw = os.path.join(work, "linked.img")
        expect(tool.main([linked, os.path.join(work, "LINKED.DSK"), "--raw", linked_raw]) == 0,
               "a manifest with a quoted name and a link")
        copied = os.path.join(work, "Rev.lnk")
        copy = mtools(["mcopy", "-i", linked_raw + "@@32256", "::/W95T/Start Menu/Rev.lnk", copied])
        shortcut = b""
        if copy.returncode == 0:
            with open(copied, "rb") as handle:
                shortcut = handle.read()
        expect(shortcut[:4] == b"\x4c\0\0\0" and b"C:\\W95T\\REV.TXT\0" in shortcut
               and b"..\\REV.TXT" in shortcut,
               "the link names its target and reaches it from its folder: %r" % shortcut)

        stamps(tool, load(sys.argv[1], "fat_entries"), work)

        bad = os.path.join(work, "bad.txt")
        write(bad, "dir W95T\nlink W95T\\A.LNK W95T\\NONE.TXT\n")
        refused(tool, bad, out, "which no file before it is", "a link to nothing on the disk")
        write(bad, "dir \"W95T\n")
        refused(tool, bad, out, "a quote is not closed", "an open quote")
        write(bad, "dir W95T\nfile W95T\\A.TXT missing.txt\n")
        refused(tool, bad, out, "no file", "a missing source")
        write(bad, "dir W95T extra\n")
        refused(tool, bad, out, "is not time= or attr=", "a field past an entry's own")
        write(bad, "dir W95T\nfill W95T\\A.TXT 12\n")
        refused(tool, bad, out, "an entry is", "a malformed entry")
        write(bad, "dir W95T\nfill W95T\\A.TXT 12 dots\n")
        refused(tool, bad, out, "a fill is", "a fill of no pattern")
        write(bad, "dir W95T\nbytes W95T\\INFO 0G\n")
        refused(tool, bad, out, "is not bytes in hexadecimal", "bytes that are not hexadecimal")
        write(bad, "dir W95T time=yesterday\n")
        refused(tool, bad, out, "a time is", "a time of another form")
        write(bad, "dir W95T time=1996-13-01T00:00\n")
        refused(tool, bad, out, "is no time", "a month that is none")
        write(bad, "dir W95T time=1979-12-31T23:59\n")
        refused(tool, bad, out, "keeps the years", "a year before FAT's")
        write(bad, "dir W95T attr=X\n")
        refused(tool, bad, out, "attributes are", "an attribute that is none")
        write(bad, "dir W95T attr=HH\n")
        refused(tool, bad, out, "attributes are", "an attribute twice")
        write(bad, "dir W95T\nfile W95T rev.txt\n")
        refused(tool, bad, out, "is a directory already", "a directory named again as a file")
        write(bad, "file W95T\\REV.TXT rev.txt\n")
        refused(tool, bad, out, "comes before its directory", "a file before its directory")
        write(bad, "fill A.TXT 1 x64\ndrop B.TXT\n")
        refused(tool, bad, out, "is no file a line before made", "a drop of nothing")
        write(bad, "dir A\ndrop A\n")
        refused(tool, bad, out, "is no file a line before made", "a drop of a directory")
        write(bad, "dir W95T\ndir W95T\\..\\X\n")
        refused(tool, bad, out, "is not a path below the root", "a path climbing out")
        write(bad, "dir \\W95T\n")
        refused(tool, bad, out, "is not a path below the root", "a rooted path")
        write(bad, "include missing.txt\n")
        refused(tool, bad, out, "no manifest", "a missing included manifest")
        write(bad, "dir W95T\ninclude bad.txt\n")
        refused(tool, bad, out, "includes itself", "a manifest that includes itself")
        write(bad, "include sub/inc.txt\n")
        write(including, "include ../bad.txt\n")
        refused(tool, bad, out, "includes itself", "two manifests that include each other")

    if failures:
        print("disk_image: FAIL (%d)" % len(failures))
        return 1
    print("disk_image: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
