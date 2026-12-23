#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make Forever95's Setup CD (ADR-454), which a PC may start from (ADR-603).

  \\SETUP.EXE   Setup's DOS stage
  \\INSTALL.TXT and any other --text, for a person to read, lines ended CR LF
  \\SETUP.INI   [Setup] FirstStart=, what Forever95's first start runs,
               [Files], each file SETUP.EXE copies onto C:, and [IfMissing],
               those of them that never take the place of the PC's own
  \\F95\\...     those files, each at the path it takes on C:
  and each --at file at its path, as what the CD starts from: --boot names the
  one a PC's BIOS loads, by El Torito with no emulation

DOS reads a CD through a driver and an extender that know ISO 9660's own
names only, 8.3 and in capitals, so the CD is level 1, and every path is
checked to be one before anything is written. Each file keeps one date,
1996-01-01 12:00 UTC, as the build's disks do, and SETUP.EXE gives it to
what it copies: by it a later Setup tells an [IfMissing] file of its own from
the PC's.

--tree keeps a copy of the CD's files in a folder too: what a Windows user
copies the CD into, on C:, before running SETUP in MS-DOS mode, which reads
no CD.

Nothing is written for nothing: a CD that already holds the same bytes is
left as it is, date and all, so what is made from it is not made again
(ninja's restat), and the folder's files are written only where they differ.

  setup_cd.py --xorriso XORRISO --setup SETUP.EXE --first-start COMMAND
              --file ENTRY=PATH... [--if-missing ENTRY...]
              [--text NAME=PATH...] [--at ENTRY=PATH...]
              [--boot ENTRY] --out CD.ISO [--tree DIR]
"""
import argparse
import filecmp
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import media_files  # noqa: E402

EPOCH = 820497600
VOLUME = "F95SETUP"
# A short name as DOS and ISO 9660's level 1 both take it.
SHORT_NAME = re.compile(r"^[A-Z0-9_$~!#%&@^'(){}`-]{1,8}(\.[A-Z0-9_$~!#%&@^'(){}`-]{1,3})?$")


def entry_parts(entry):
    """An entry's folders and name, refused unless each is a short name."""
    parts = entry.split("\\")
    if not all(SHORT_NAME.match(part) for part in parts):
        raise ValueError(f"{entry} is not a path of short names in capitals")
    return parts


def setup_ini(first_start, entries, if_missing):
    lines = ["; Forever95's Setup CD: what SETUP.EXE copies onto C: from F95 beside it.",
             "[Setup]", f"FirstStart={first_start}", "", "[Files]", *entries]
    if if_missing:
        lines += ["", "[IfMissing]", *if_missing]
    return "\r\n".join(lines) + "\r\n"


def pairs(values, option):
    """Each ENTRY=PATH of an option: the entry, its parts, the file."""
    files = []
    for value in values:
        entry, equals, path = value.partition("=")
        if not equals or not entry or not path:
            raise ValueError(f"{option} takes ENTRY=PATH, not {value}")
        files.append((entry, entry_parts(entry), path))
    entries = [entry for entry, _, _ in files]
    if len(set(entries)) != len(entries):
        raise ValueError("an entry is given twice")
    return files


def boot_options(boot, others):
    """What makes the CD one a BIOS starts: its image loaded whole, by its first four sectors."""
    if boot is None:
        return []
    if boot not in [entry for entry, _, _ in others]:
        raise ValueError(f"--boot names a file --at puts on the CD, not {boot}")
    path = boot.replace("\\", "/")
    return ["-b", path, "-c", path.rpartition("/")[0] + "/BOOT.CAT", "-no-emul-boot",
            "-boot-load-size", "4", "-boot-info-table"]


def make(args):
    files = pairs(args.file, "--file")
    others = pairs(args.at, "--at")
    entries = [entry for entry, _, _ in files]
    for entry in args.if_missing:
        if entry not in entries:
            raise ValueError(f"--if-missing names a --file's entry, not {entry}")
    boot = boot_options(args.boot, others)
    texts = []
    for value in args.text:
        name, equals, path = value.partition("=")
        if not equals or len(entry_parts(name)) != 1 or name in ("SETUP.EXE", "SETUP.INI", "F95"):
            raise ValueError(f"--text takes a short NAME=PATH for the CD's root, not {value}")
        texts.append((name, path))

    # Made where nothing is written for nothing (media_files): in memory when
    # there is room, the CD put in place only when its bytes change.
    room = 2 * (os.path.getsize(args.setup) +
                sum(os.path.getsize(path) for _, _, path in files + others) +
                sum(os.path.getsize(path) * 2 for _, path in texts))
    scratch = Path(media_files.scratch_dir("setup_cd-", room + (1 << 20),
                                           os.path.dirname(os.path.abspath(args.out))))
    staging = scratch / "cd"
    try:
        staging.mkdir()
        shutil.copyfile(args.setup, staging / "SETUP.EXE")
        (staging / "SETUP.INI").write_bytes(
            setup_ini(args.first_start, entries, args.if_missing).encode("ascii"))
        for name, path in texts:
            lines = Path(path).read_text(encoding="ascii").splitlines()
            (staging / name).write_bytes(("\r\n".join(lines) + "\r\n").encode("ascii"))
        for parts, path in ([(("F95", *parts), path) for _, parts, path in files] +
                            [(parts, path) for _, parts, path in others]):
            target = staging.joinpath(*parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
        for root, folders, names in os.walk(staging):
            for name in folders + names:
                os.utime(os.path.join(root, name), (EPOCH, EPOCH))
        # The root's own date too: the CD records it, in its root's entries and in
        # each folder's "..", and the clock's would make every CD different.
        os.utime(staging, (EPOCH, EPOCH))
        made = str(scratch / "F95SETUP.ISO")
        result = subprocess.run(
            [args.xorriso, "-as", "mkisofs", "-quiet", "-iso-level", "1", "-V", VOLUME, *boot,
             "-o", made, str(staging)],
            env=dict(os.environ, SOURCE_DATE_EPOCH=str(EPOCH)), capture_output=True, text=True)
        if result.returncode != 0:
            raise ValueError(f"xorriso: {result.stderr.strip()}")
        media_files.install(made, args.out)
        if args.tree:
            sync_tree(staging, Path(args.tree))
    finally:
        media_files.remove(str(scratch))


def sync_tree(staging, tree):
    """Make @p tree hold @p staging's files, writing only those whose bytes differ.

    A file written keeps the staged date; one no longer on the CD goes.
    """
    wanted = {tree}
    for root, folders, names in os.walk(staging):
        here = tree / Path(root).relative_to(staging)
        if here.exists() and not here.is_dir():
            here.unlink()
        here.mkdir(parents=True, exist_ok=True)
        wanted.add(here)
        for name in names:
            source = Path(root, name)
            target = here / name
            wanted.add(target)
            if target.is_dir():
                shutil.rmtree(target)
            if not (target.is_file() and filecmp.cmp(source, target, shallow=False)):
                shutil.copy2(source, target)
    for root, folders, names in os.walk(tree, topdown=False):
        for name in names:
            if Path(root, name) not in wanted:
                Path(root, name).unlink()
        for name in folders:
            if Path(root, name) not in wanted:
                Path(root, name).rmdir()
    for root, folders, names in os.walk(tree):
        os.utime(root, (EPOCH, EPOCH))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--xorriso", required=True)
    parser.add_argument("--setup", required=True, help="SETUP.EXE")
    parser.add_argument("--first-start", required=True,
                        help="what SYSTEM.INI's shell= runs at Forever95's first start")
    parser.add_argument("--file", action="append", default=[], metavar="ENTRY=PATH",
                        help="a file for the F95 folder, ENTRY its path there and on C:")
    parser.add_argument("--if-missing", action="append", default=[], metavar="ENTRY",
                        help="a --file that goes only where the PC has none of its own")
    parser.add_argument("--text", action="append", default=[], metavar="NAME=PATH",
                        help="a text for the CD's root, as INSTALL.TXT, its lines ended CR LF")
    parser.add_argument("--at", action="append", default=[], metavar="ENTRY=PATH",
                        help="any other file, ENTRY its path on the CD")
    parser.add_argument("--boot", metavar="ENTRY", help="the --at file a PC's BIOS starts")
    parser.add_argument("--out", required=True)
    parser.add_argument("--tree", help="also the CD's files in this folder")
    args = parser.parse_args()
    try:
        make(args)
    except (OSError, ValueError) as error:
        print(f"setup_cd: {error}", file=sys.stderr)
        Path(args.out).unlink(missing_ok=True)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
