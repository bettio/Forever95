#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/fat_entries.py, held on a FAT12 disk of my own.

tools/disk_image.py makes the second IDE disk's volume with a directory and
a file in it. fat_entries reads the volume's shape and each directory's
slots, finds the directory by its name in any case, agrees with a reference
written from its own reading, and names the one slot a changed reference
differs in. Its masks say only that a stamp of the run's own is there,
leave a stamp a program gave alone, and keep a label's name and attributes.

  test_fat_entries.py TOOLS_DIR
"""
import importlib.util
import os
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


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(text)


SHAPE = ("oem=b'MTOO4049' sector=512 cluster=1 reserved=1 fats=2 root=224 sectors=2961 "
         "media=0xF8 fat=9 FAT12")


def main():
    tools = sys.argv[1]
    disk_image = load(tools, "disk_image")
    entries = load(tools, "fat_entries")
    with tempfile.TemporaryDirectory() as work:
        write(os.path.join(work, "a.txt"), "abc")
        manifest = os.path.join(work, "d.txt")
        write(manifest, "dir KEEP\nfile KEEP\\A.TXT a.txt\n")
        image = os.path.join(work, "D.IMG")
        expect(disk_image.main(["--fat12", manifest, image]) == 0, "the disk tool makes D:")
        volume = entries.open_volume(image + "@@32256")

        root = entries.dump(volume, "")
        expect(root[0] == SHAPE, "the volume's shape: %r" % root[0])
        expect(root[1] == "directory \\", "the root's heading: %r" % root[1])
        expect(root[2].startswith('  0 live short "W95TFLOP   " chk=0xD8 attr=0x08 '),
               "the label first: %r" % root[2])
        expect(root[3].startswith('  1 live short "KEEP       " chk=0xFA attr=0x10 '),
               "KEEP after it: %r" % root[3])
        expect(root[4] == "  2 unused (and every slot after it)", "then nothing: %r" % root[4])

        keep = entries.dump(volume, "keep")
        expect(keep[1] == "directory \\keep", "a directory found in another case: %r" % keep[1])
        expect(keep[2].startswith('  0 live short ".          " chk=0x77 attr=0x10 '),
               "its own entry: %r" % keep[2])
        expect(keep[3].startswith('  1 live short "..         " ') and
               keep[3].endswith(" hi=0 cluster=0 size=0"), "its parent, the root: %r" % keep[3])
        expect(keep[4].startswith('  2 live short "A       TXT" chk=0x') and
               keep[4].endswith(" size=3"), "its file: %r" % keep[4])

        # A reference of the root's first two slots and every slot of KEEP, as Q72FLOP's.
        reference = [root[0], root[1], root[2], root[3], "directory \\KEEP"] + keep[2:]
        expect(entries.compare(volume, reference) == [], "the disk agrees with its own reading")
        changed = list(reference)
        changed[-2] = changed[-2].replace("attr=0x20", "attr=0x21")
        differences = entries.compare(volume, changed)
        expect(len(differences) == 3 and differences[0] == "\\KEEP, line 3:" and
               "attr=0x21" in differences[1] and "attr=0x20" in differences[2],
               "a changed attribute is named: %r" % differences)
        longer = reference + ["  4 unused (and every slot after it)"]
        differences = entries.compare(volume, longer)
        expect(len(differences) == 3 and differences[2] == "  here:       (nothing)",
               "a slot the disk lacks: %r" % differences)
        missing = reference[:4] + ["directory \\GONE", "  0 unused (and every slot after it)"]
        expect(entries.compare(volume, missing) == ["\\GONE: no entry 'GONE'"],
               "a directory the disk lacks")

        report = os.path.join(work, "Q.TXT")
        write(report, "\n".join(reference) + "\n")
        expect(entries.main(["compare", image + "@@32256", report]) == 0, "compare agrees")
        write(report, "\n".join(changed) + "\n")
        expect(entries.main(["compare", image + "@@32256", report]) == 1, "compare differs")
        write(report, "directory \\\n")
        expect(entries.main(["compare", image + "@@32256", report]) == 2,
               "a reference without the volume's shape")
        expect(entries.main(["dump", image]) == 2, "an image without the volume's offset")

    run = ('  4 live short "KEEPAL~1TXT" chk=0x11 attr=0x20 case=0x00 '
           'c=2026-11-11 11:31:12+1100ms a=2026-11-11 w=2026-11-11 11:31:14 hi=0 cluster=3 size=1')
    expect(entries.masked(run) == '  4 live short "KEEPAL~1TXT" chk=0x11 attr=0x20 case=0x00 '
                                  'c=set a=set w=set hi=0 cluster=* size=1',
           "the run's stamps and a cluster: %r" % entries.masked(run))
    given = (' 40 live short "LOWER   TXT" chk=0xFC attr=0x20 case=0x00 '
             'c=1995-08-24 09:30:00+1000ms a=2000-02-29 w=1996-07-15 13:45:26 hi=0 cluster=0 size=4')
    expect(entries.masked(given) == given, "stamps a program gave, and cluster 0")
    unset = '  2 live short "A       TXT" chk=0x00 attr=0x20 case=0x00 c=-+00ms a=- w=- hi=0'
    expect(entries.masked(unset) == unset, "stamps that are not there")
    label = ('  0 live short "W95TFLOP   " chk=0xD8 attr=0x08 case=0x00 '
             'c=1996-01-01 12:00:00+00ms a=1996-01-01 w=1996-01-01 12:00:00 hi=0 cluster=0 size=0')
    expect(entries.masked(label) == '  0 live short "W95TFLOP   " attr=0x08', "a label's name")

    if failures:
        print("fat_entries: FAIL (%d)" % len(failures))
        return 1
    print("fat_entries: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
