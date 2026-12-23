#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/setup_cd.py writes a CD only where its bytes change, tools/media_files.py
does so for every medium the tools make, and tools/dos_disk.py puts a test's
folders and files on its own copy of a disk, held without QEMU.

A Setup CD made again from the same files is left as it was, and so is each
file of its folder; a changed file makes a new CD and is written again in the
folder, beside files left as they were, and a file no longer on the CD leaves
the folder. "Left as it was" is the file's change time: a file written again
gets a new one, even when its bytes and its date are the same. A CD given a
file to start a PC by has El Torito's record and that file's image, found by
its catalog; one given none has no such record, and a file that is not on the
CD is refused. The files that never take the place of a PC's own are listed in
SETUP.INI by themselves, and must be among those SETUP.EXE copies. put_into()
puts a folder's files and folders into C:\\FOLDER of a disk already made,
beside what the disk holds; put_files_into() puts single files at their
paths, making the folders missing, each dated as the machine's own; both refuse
a disk with no partition.
media_files makes a medium in memory when there is room there, else beside the
output, and install() leaves an output holding the same bytes as it was,
puts a changed one in its place with its zeroed stretches holes, and leaves
nothing of its own behind.

  test_setup_media.py XORRISO TOOLS_DIR WORK_DIR
"""
import importlib.util
import os
import re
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

    expect("a CD with no file of that kind has no list of them",
           b"[IfMissing]" not in (tree / "SETUP.INI").read_bytes())
    command = [sys.executable, "-I", os.path.join(tools, "setup_cd.py"), "--xorriso", xorriso,
               "--setup", str(work / "SETUP.EXE"), "--first-start", "F95SETUP.EXE", "--out",
               str(out), "--tree", str(tree), "--file", f"WINDOWS\\ONE.TXT={one}", "--file",
               f"WINDOWS\\TWO.TXT={two}", "--if-missing"]
    subprocess.run([*command, "WINDOWS\\TWO.TXT"], check=True)
    expect("SETUP.INI lists the file that never replaces a PC's own, beside them all",
           (tree / "SETUP.INI").read_bytes().endswith(
               b"[Files]\r\nWINDOWS\\ONE.TXT\r\nWINDOWS\\TWO.TXT\r\n\r\n"
               b"[IfMissing]\r\nWINDOWS\\TWO.TXT\r\n"))
    result = subprocess.run([*command, "WINDOWS\\THREE.TXT"], capture_output=True)
    expect("one that is not on the CD is refused", result.returncode != 0 and not out.exists())


def check_boot_cd(tools, xorriso, work):
    """What a PC's BIOS reads of a CD: the boot record, its catalog, the image it loads."""
    (work / "SETUP.EXE").write_bytes(b"MZ setup")
    (work / "ONE.TXT").write_bytes(b"first file\r\n")
    image = work / "BOOT.IMG"
    image.write_bytes(bytes(range(256)) * 20)
    out = work / "BOOTCD.ISO"
    command = [sys.executable, "-I", os.path.join(tools, "setup_cd.py"), "--xorriso", xorriso,
               "--setup", str(work / "SETUP.EXE"), "--first-start", "F95SETUP.EXE", "--out",
               str(out), "--file", f"WINDOWS\\ONE.TXT={work / 'ONE.TXT'}"]
    subprocess.run(command, check=True)
    record = out.read_bytes()[17 * 2048:18 * 2048]
    expect("a CD given nothing to start by has no boot record", b"EL TORITO" not in record)

    subprocess.run(command + ["--at", f"BOOT\\BOOT.IMG={image}", "--boot", "BOOT\\BOOT.IMG"],
                   check=True)
    disc = out.read_bytes()
    record = disc[17 * 2048:18 * 2048]
    expect("a CD given one has El Torito's",
           record[:7] == b"\x00CD001\x01" and record[7:30] == b"EL TORITO SPECIFICATION")
    entry = disc[int.from_bytes(record[71:75], "little") * 2048 + 32:][:32]
    expect("a BIOS may start it, with no disk emulated, four sectors first",
           entry[0] == 0x88 and entry[1] == 0 and entry[6:8] == b"\x04\x00")
    first = int.from_bytes(entry[8:12], "little") * 2048
    expect("its image is the file, but for the table a loader finds itself by",
           disc[first:first + 8] == image.read_bytes()[:8] and
           disc[first + 64:first + len(image.read_bytes())] == image.read_bytes()[64:])

    out.unlink()
    result = subprocess.run(command + ["--at", f"BOOT\\BOOT.IMG={image}", "--boot",
                                       "BOOT\\OTHER.IMG"], capture_output=True)
    expect("a boot file the CD does not carry is refused",
           result.returncode != 0 and not out.exists())
    result = subprocess.run(command + ["--at", f"BOOT\\LONGNAMES.IMG={image}"],
                            capture_output=True)
    expect("and a name DOS cannot use", result.returncode != 0 and not out.exists())


def mtools_read(image, start, path):
    """A file of @p image's volume, or None."""
    result = subprocess.run(["mtype", "-i", f"{image}@@{start * 512}", f"::/{path}"],
                            capture_output=True, env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
    return result.stdout if result.returncode == 0 else None


def mtools_day(image, start, path):
    """The day a file of @p image's volume is dated, as mdir writes it."""
    result = subprocess.run(["mdir", "-i", f"{image}@@{start * 512}", f"::/{path}"],
                            capture_output=True, text=True,
                            env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
    found = re.search(r"\b\d{4}-\d\d-\d\d\b", result.stdout)
    return found.group(0) if found else None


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

    boot_list = work / "BOOT.TXT"
    boot_list.write_bytes(b"kernel KERNEL.ELF exit=qemu\r\n")
    dos_disk.put_files_into(str(machine), [f"C:\\WINDOWS\\SYSTEM\\F95\\BOOT.TXT={boot_list}",
                                           f"WINDOWS\\F95.COM={folder / 'SETUP.EXE'}"])
    expect("a file goes to its path, its folders made",
           mtools_read(machine, start, "WINDOWS/SYSTEM/F95/BOOT.TXT") ==
           b"kernel KERNEL.ELF exit=qemu\r\n")
    expect("with or without its drive's name",
           mtools_read(machine, start, "WINDOWS/F95.COM") == b"MZ setup")
    expect("dated as the machine's own", mtools_day(machine, start, "WINDOWS/F95.COM") ==
           "1995-07-11")
    expect("where a copy of the CD keeps the CD's date",
           mtools_day(machine, start, "F95SETUP/SETUP.EXE") == "1996-01-01")

    blank = work / "BLANK.IMG"
    blank.write_bytes(bytes(1 << 20))
    for put, entry in ((dos_disk.put_into, f"{folder}=F95SETUP"),
                       (dos_disk.put_files_into, f"WINDOWS\\F95.COM={boot_list}")):
        try:
            put(str(blank), [entry])
            refused = False
        except dos_disk.DiskError:
            refused = True
        expect(f"{put.__name__} refuses a disk with no partition", refused)


def check_install(tools, work):
    spec = importlib.util.spec_from_file_location("media_files",
                                                  os.path.join(tools, "media_files.py"))
    media_files = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(media_files)

    if os.path.isdir(media_files.MEMORY) and os.access(media_files.MEMORY, os.W_OK):
        scratch = media_files.scratch_dir("test-", 1 << 20, str(work))
        expect("a medium is made in memory when there is room", scratch.startswith(media_files.MEMORY))
        media_files.remove(scratch)
    scratch = media_files.scratch_dir("test-", 1 << 62, str(work))
    expect("and beside its output when there is not", scratch.startswith(str(work)))

    out = work / "OUT.IMG"
    out.write_bytes(b"MBR" + bytes(1 << 20) + b"END")
    written = changed(out)
    made = Path(scratch) / "MADE.IMG"
    made.write_bytes(out.read_bytes())
    settle()
    expect("an unchanged medium is not put in place", media_files.install(str(made), str(out)) is False)
    expect("and its output is left as it was", changed(out) == written)

    memory = None
    if os.path.isdir(media_files.MEMORY) and os.access(media_files.MEMORY, os.W_OK):
        memory = media_files.scratch_dir("test-", 1 << 20, str(work))
    source = Path(memory or scratch) / "NEW.IMG"
    source.write_bytes(b"MBR" + bytes(1 << 20) + b"NEW")
    settle()
    expect("a changed medium is put in place", media_files.install(str(source), str(out)) is True)
    expect("its bytes, its zeroed stretches holes", out.read_bytes() == b"MBR" + bytes(1 << 20) +
           b"NEW" and os.stat(out).st_blocks * 512 < (1 << 20))
    expect("nothing of its own left beside it", not Path(str(out) + ".new").exists())
    media_files.remove(scratch)
    if memory:
        media_files.remove(memory)


def main():
    xorriso, tools, work = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    check_cd(tools, xorriso, work)
    check_boot_cd(tools, xorriso, work)
    check_put(tools, work)
    check_install(tools, work)
    for failure in failures:
        print(f"FAIL {failure}")
    print("setup_media: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
