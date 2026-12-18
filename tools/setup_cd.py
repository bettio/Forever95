#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make Forever95's Setup CD, a data CD with nothing to boot (ADR-454).

  \\SETUP.EXE   Setup's DOS stage
  \\SETUP.INI   [Setup] FirstStart=, what Forever95's first start runs, and
               [Files], each file SETUP.EXE copies onto C:
  \\F95\\...     those files, each at the path it takes on C:

DOS reads a CD through a driver and an extender that know ISO 9660's own
names only, 8.3 and in capitals, so the CD is level 1, and every path is
checked to be one before anything is written. Each file keeps one date,
1996-01-01 12:00 UTC, as the build's disks do, and SETUP.EXE gives it to
what it copies.

--tree keeps a copy of the CD's files in a folder too: what a Windows user
copies the CD into, on C:, before running SETUP in MS-DOS mode, which reads
no CD.

  setup_cd.py --xorriso XORRISO --setup SETUP.EXE --first-start COMMAND
              --file ENTRY=PATH... --out CD.ISO [--tree DIR]
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True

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


def setup_ini(first_start, entries):
    lines = ["; Forever95's Setup CD: what SETUP.EXE copies onto C: from F95 beside it.",
             "[Setup]", f"FirstStart={first_start}", "", "[Files]", *entries]
    return "\r\n".join(lines) + "\r\n"


def make(args):
    files = []
    for value in args.file:
        entry, equals, path = value.partition("=")
        if not equals or not entry or not path:
            raise ValueError(f"--file takes ENTRY=PATH, not {value}")
        files.append((entry, entry_parts(entry), path))
    entries = [entry for entry, _, _ in files]
    if len(set(entries)) != len(entries):
        raise ValueError("an entry is given twice")

    staging = Path(args.out + ".cd")
    shutil.rmtree(staging, ignore_errors=True)
    try:
        staging.mkdir(parents=True)
        shutil.copyfile(args.setup, staging / "SETUP.EXE")
        (staging / "SETUP.INI").write_bytes(setup_ini(args.first_start, entries).encode("ascii"))
        for _, parts, path in files:
            target = staging.joinpath("F95", *parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
        for root, folders, names in os.walk(staging):
            for name in folders + names:
                os.utime(os.path.join(root, name), (EPOCH, EPOCH))
        Path(args.out).unlink(missing_ok=True)
        result = subprocess.run(
            [args.xorriso, "-as", "mkisofs", "-quiet", "-iso-level", "1", "-V", VOLUME,
             "-o", args.out, str(staging)],
            env=dict(os.environ, SOURCE_DATE_EPOCH=str(EPOCH)), capture_output=True, text=True)
        if result.returncode != 0:
            raise ValueError(f"xorriso: {result.stderr.strip()}")
        if args.tree:
            shutil.rmtree(args.tree, ignore_errors=True)
            shutil.copytree(staging, args.tree)
    finally:
        shutil.rmtree(staging, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--xorriso", required=True)
    parser.add_argument("--setup", required=True, help="SETUP.EXE")
    parser.add_argument("--first-start", required=True,
                        help="what SYSTEM.INI's shell= runs at Forever95's first start")
    parser.add_argument("--file", action="append", default=[], metavar="ENTRY=PATH",
                        help="a file for the F95 folder, ENTRY its path there and on C:")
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
