#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Put a release's own files in its folder (ADR-418).

  release_files.py --dir DIR --commit-file FILE
                   [--program NAME=PATH]... [--file NAME=PATH]... [--text NAME=PATH]...

Each NAME (it may name a folder below DIR) becomes a copy of PATH: a
--program executable, a --text with @COMMIT@ replaced by COMMIT_FILE's words.
A copy is made beside the old file and renamed over it, and only when its
bytes differ (media_files.install), so a person running a release keeps the
file they started with: a shell reads a script as it runs it, and QEMU keeps
its disks open. Nothing is ever written in place, and a copy leaves its
source's zeroed stretches as holes, so a blank disk takes no room.
"""
import argparse
import os
import stat
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import media_files  # noqa: E402


def entry(text):
    """NAME=PATH as a pair, NAME relative and below the release's folder."""
    name, separator, path = text.partition("=")
    if not separator or not name or not path:
        raise argparse.ArgumentTypeError(f"{text}: not NAME=PATH")
    if os.path.isabs(name) or ".." in name.replace("\\", "/").split("/"):
        raise argparse.ArgumentTypeError(f"{name}: not a name below the release's folder")
    return name, path


def place(directory, name, source, data, executable):
    """Put @p source's bytes, or @p data when it is given, at @p directory/@p name unless it
    holds them already; whether it did. A file is compared before anything is written, and
    copied with its zeroed stretches left holes (media_files.copy_sparse), so a blank disk
    costs no writes."""
    out = os.path.join(directory, name)
    folder = os.path.dirname(out)
    os.makedirs(folder, exist_ok=True)
    mode = 0o755 if executable else 0o644
    placed = False
    if data is not None or not media_files.same_bytes(source, out):
        handle, made = tempfile.mkstemp(prefix=".release-", dir=folder)
        try:
            if data is None:
                os.close(handle)
                media_files.copy_sparse(source, made)
            else:
                with os.fdopen(handle, "wb") as writer:
                    writer.write(data)
            os.chmod(made, mode)
            placed = media_files.install(made, out)
        finally:
            if os.path.exists(made):
                os.unlink(made)
    if not placed and stat.S_IMODE(os.stat(out).st_mode) != mode:
        os.chmod(out, mode)
    return placed


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dir", required=True)
    parser.add_argument("--commit-file", required=True)
    parser.add_argument("--program", type=entry, action="append", default=[])
    parser.add_argument("--file", type=entry, action="append", default=[])
    parser.add_argument("--text", type=entry, action="append", default=[])
    args = parser.parse_args()

    commit = ""
    if args.text:
        with open(args.commit_file, encoding="utf-8") as words:
            commit = words.read().strip()
    placed = []
    for items, executable, filled in ((args.program, True, False), (args.file, False, False),
                                      (args.text, False, True)):
        for name, path in items:
            data = None
            if filled:
                with open(path, "rb") as source:
                    data = source.read().replace(b"@COMMIT@", commit.encode("utf-8"))
            if place(args.dir, name, path, data, executable):
                placed.append(name)
    print(f"release_files: {len(placed)} of {sum(map(len, (args.program, args.file, args.text)))} "
          f"placed in {args.dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
