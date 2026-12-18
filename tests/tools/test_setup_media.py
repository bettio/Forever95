#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/setup_cd.py and tools/copy_disk.py write a medium only where its
bytes change, and tools/dos_disk.py puts a test's folders on its own copy of
a machine, held without QEMU.

A Setup CD made again from the same files is left as it was, and so is each
file of its folder; a changed file makes a new CD and is written again in the
folder, beside files left as they were, and a file no longer on the CD leaves
the folder. A hand image's copy holds its disk's bytes, its zeroed stretches
holes, is left as it was when the disk has not changed, and is written again
when it has. "Left as it was" is the file's change time: a file written again
gets a new one, even when its bytes and its date are the same. put_into()
puts a folder's files and folders into C:\\FOLDER of a disk already made,
beside what the disk holds, and refuses a disk with no partition.

  test_setup_media.py XORRISO TOOLS_DIR WORK_DIR
"""
import importlib.util
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

# The tools are imported from the source tree, which must stay free of bytecode.
sys.dont_write_bytecode = True

failures = []


def expect(name, condition):
    if not condition:
        failures.append(name)


def changed(path):
    """What a write changes in @p path, whatever its bytes: its change time."""
    return os.stat(path).st_ctime_ns


def settle():
    """Let the clock that dates files move on, so a write shows in changed()."""
    time.sleep(0.05)


def next_second():
    """Let the clock move into another second, which a CD's dates count in: a date
    taken from the clock instead of from the files would change the CD's bytes."""
    time.sleep(1.1)


def make_cd(tools, xorriso, work, files, out, tree):
    arguments = [sys.executable, "-I", os.path.join(tools, "setup_cd.py"), "--xorriso", xorriso,
                 "--setup", str(work / "SETUP.EXE"), "--first-start", "F95SETUP.EXE",
                 "--out", str(out), "--tree", str(tree)]
    for entry, path in files:
        arguments += ["--file", f"{entry}={path}"]
    result = subprocess.run(arguments, capture_output=True, text=True)
    expect(f"setup_cd.py made the CD: {result.stderr.strip()}", result.returncode == 0)


def copy_disk(tools, disk, copy):
    result = subprocess.run([sys.executable, "-I", os.path.join(tools, "copy_disk.py"),
                             str(disk), str(copy)], capture_output=True, text=True)
    expect(f"copy_disk.py copied: {result.stderr.strip()}", result.returncode == 0)


def check_cd(tools, xorriso, work):
    (work / "SETUP.EXE").write_bytes(b"MZ setup")
    one = work / "ONE.TXT"
    two = work / "TWO.TXT"
    one.write_bytes(b"first file\r\n")
    two.write_bytes(b"second file\r\n")
    out = work / "F95SETUP.ISO"
    tree = work / "TREE"
    files = [("WINDOWS\\ONE.TXT", one), ("WINDOWS\\SYSTEM\\TWO.TXT", two)]
    tree_one = tree / "F95" / "WINDOWS" / "ONE.TXT"
    tree_two = tree / "F95" / "WINDOWS" / "SYSTEM" / "TWO.TXT"

    make_cd(tools, xorriso, work, files, out, tree)
    expect("the CD is made", out.is_file())
    expect("its folder holds its files", tree_one.read_bytes() == one.read_bytes() and
           tree_two.read_bytes() == two.read_bytes())
    cd_bytes = out.read_bytes()
    cd_written, one_written, two_written = changed(out), changed(tree_one), changed(tree_two)

    next_second()
    make_cd(tools, xorriso, work, files, out, tree)
    expect("the same files leave the CD as it was", changed(out) == cd_written and
           out.read_bytes() == cd_bytes)
    expect("and each file of its folder", changed(tree_one) == one_written and
           changed(tree_two) == two_written)
    expect("no new CD is left beside it", not Path(str(out) + ".new").exists())

    settle()
    two.write_bytes(b"second file, changed\r\n")
    make_cd(tools, xorriso, work, files, out, tree)
    expect("a changed file makes a new CD", out.read_bytes() != cd_bytes)
    expect("and is written again in the folder", changed(tree_two) != two_written and
           tree_two.read_bytes() == two.read_bytes())
    expect("beside the file that did not change", changed(tree_one) == one_written)

    make_cd(tools, xorriso, work, files[:1], out, tree)
    expect("a file no longer on the CD leaves the folder", not tree_two.exists() and
           tree_one.is_file())


def check_copy(tools, work):
    disk = work / "C.IMG"
    with open(disk, "wb") as file:
        file.write(b"MBR" + bytes(1 << 20) + b"FAT" + bytes(1 << 20))
    copy = work / "hand.img"
    copy_disk(tools, disk, copy)
    expect("a disk's copy holds its bytes", copy.read_bytes() == disk.read_bytes())
    expect("and its zeroed stretches are holes", os.stat(copy).st_blocks * 512 < (1 << 20))
    written = changed(copy)

    settle()
    copy_disk(tools, disk, copy)
    expect("an unchanged disk leaves its copy as it was", changed(copy) == written)

    settle()
    with open(disk, "r+b") as file:
        file.seek(1 << 19)
        file.write(b"changed")
    copy_disk(tools, disk, copy)
    expect("a changed disk is copied again", changed(copy) != written and
           copy.read_bytes() == disk.read_bytes())
    expect("no new copy is left beside it", not Path(str(copy) + ".new").exists())


def mtools_read(image, start, path):
    """A file of @p image's volume, or None."""
    result = subprocess.run(["mtype", "-i", f"{image}@@{start * 512}", f"::/{path}"],
                            capture_output=True, env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
    return result.stdout if result.returncode == 0 else None


def check_put(tools, work):
    spec = importlib.util.spec_from_file_location("dos_disk", os.path.join(tools, "dos_disk.py"))
    dos_disk = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(dos_disk)
    machine = work / "MACHINE.IMG"
    start = dos_disk.PARTITION
    dos_disk.fresh_disk(str(machine), 64, start)
    volume = dos_disk.Volume(str(machine), start, str(work))
    volume.put_text("AUTOEXEC.BAT", "@ECHO OFF\r\n", "AUTOEXEC.BAT")
    folder = work / "SETUPDIR"
    (folder / "F95").mkdir(parents=True)
    (folder / "SETUP.EXE").write_bytes(b"MZ setup")
    (folder / "F95" / "KERNEL.ELF").write_bytes(b"\x7fELF kernel")

    dos_disk.put_into(str(machine), [f"{folder}=F95SETUP"])
    expect("a folder's files go into C:\\FOLDER",
           mtools_read(machine, start, "F95SETUP/SETUP.EXE") == b"MZ setup")
    expect("and its folders with theirs",
           mtools_read(machine, start, "F95SETUP/F95/KERNEL.ELF") == b"\x7fELF kernel")
    expect("beside what the disk held", mtools_read(machine, start, "AUTOEXEC.BAT") ==
           b"@ECHO OFF\r\n")

    blank = work / "BLANK.IMG"
    blank.write_bytes(bytes(1 << 20))
    try:
        dos_disk.put_into(str(blank), [f"{folder}=F95SETUP"])
        refused = False
    except dos_disk.DiskError:
        refused = True
    expect("a disk with no partition is refused", refused)


def main():
    xorriso, tools, work = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    check_cd(tools, xorriso, work)
    check_copy(tools, work)
    check_put(tools, work)
    for failure in failures:
        print(f"FAIL {failure}")
    print("setup_media: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
