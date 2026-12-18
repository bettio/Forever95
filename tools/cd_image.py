#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make a data CD's image from a manifest, written only where its bytes change.

The manifest is tools/disk_image.py's: dir, file, fill and bytes lines with
their time= stamps. The CD holds the same tree as ISO 9660 at --level (1, the
default, keeps 8.3 names, as Windows 95's own CD had them), with Joliet's
long names beside it when --joliet asks, under the volume label --label. Its
files keep their stamps as the wall clock they name, and the volume's own
dates are the manifest's epoch, so a manifest always makes the same bytes.
xorriso makes the disc in a scratch folder, in memory when there is room,
and tools/media_files.py puts it in OUT's place only when it differs
(ADR-468).

  cd_image.py --xorriso XORRISO --label LABEL [--level N] [--joliet] MANIFEST OUT
"""
import argparse
import os
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import disk_image  # noqa: E402
import media_files  # noqa: E402


def host_path(root, entry):
    return os.path.join(root, *entry.name.split("\\"))


def write_tree(entries, root):
    """The manifest's directories and files under @p root, each stamped as it asks."""
    for entry in entries:
        path = host_path(root, entry)
        if entry.kind == "dir":
            os.makedirs(path, exist_ok=True)
        elif entry.kind == "link":
            raise disk_image.DiskError("%s: a CD holds no shortcut made here" % entry.where)
        else:
            with open(path, "wb") as handle:
                handle.write(disk_image.contents(entries, entry))
    # Writing into a directory moves its stamp, so each is set once all is written; the root
    # takes the manifest's epoch.
    for entry in entries:
        os.utime(host_path(root, entry), (entry.stamp(), entry.stamp()))
    os.utime(root, (disk_image.EPOCH, disk_image.EPOCH))


def make(manifest, out, xorriso, label, level=1, joliet=False):
    entries = disk_image.read_manifest(manifest)
    work = media_files.scratch_dir("cd_image-", 64 << 20, os.path.dirname(os.path.abspath(out)))
    try:
        tree = os.path.join(work, "tree")
        os.mkdir(tree)
        write_tree(entries, tree)
        made = os.path.join(work, "disc.iso")
        epoch = time.strftime("%Y%m%d%H%M%S00", time.gmtime(disk_image.EPOCH))
        # No Rock Ridge, which Windows 95 never read: its records keep each file's change
        # time, which a build cannot set, and the same manifest would make other bytes.
        command = [xorriso, "-as", "mkisofs", "-quiet", "--norock", "-iso-level", str(level),
                   "-V", label, "--modification-date=" + epoch]
        if joliet:
            command.append("-J")
        command += ["-o", made, tree]
        # The stamps are local times as FAT keeps them: recorded as they are, offset 0.
        result = subprocess.run(command, env=dict(os.environ, TZ="UTC"), capture_output=True,
                                text=True)
        if result.returncode != 0:
            raise disk_image.DiskError("xorriso: %s" % result.stderr.strip())
        return media_files.install(made, out)
    finally:
        media_files.remove(work)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("manifest")
    parser.add_argument("out")
    parser.add_argument("--xorriso", required=True)
    parser.add_argument("--label", required=True)
    parser.add_argument("--level", type=int, choices=(1, 2, 3), default=1)
    parser.add_argument("--joliet", action="store_true")
    args = parser.parse_args(argv)
    try:
        make(args.manifest, args.out, args.xorriso, args.label, args.level, args.joliet)
    except disk_image.DiskError as error:
        print("cd_image: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
