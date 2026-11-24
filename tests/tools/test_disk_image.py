#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/disk_image.py, held on manifests of my own (ADR-180).

A manifest makes a disk of the guest's shape whose pages are the ones
holding anything, whose entries mtools reads back, and whose bytes are the
same each time; each malformed manifest is refused for its own reason.

  test_disk_image.py TOOLS_DIR
"""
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

        bad = os.path.join(work, "bad.txt")
        write(bad, "dir W95T\nlink W95T\\A.LNK W95T\\NONE.TXT\n")
        refused(tool, bad, out, "which no file before it is", "a link to nothing on the disk")
        write(bad, "dir \"W95T\n")
        refused(tool, bad, out, "a quote is not closed", "an open quote")
        write(bad, "dir W95T\nfile W95T\\A.TXT missing.txt\n")
        refused(tool, bad, out, "no file", "a missing source")
        write(bad, "dir W95T extra\n")
        refused(tool, bad, out, "an entry is", "a malformed entry")
        write(bad, "file W95T\\REV.TXT rev.txt\n")
        refused(tool, bad, out, "comes before its directory", "a file before its directory")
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
