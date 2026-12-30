#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold what release/ gets: the release targets' files only, none from local/.

  test_release.py [--never FILE]... NINJA BUILD_DIR SOURCE_DIR OWN_FILES [REFUSED...]

Each release is a folder of <tree>/release/ (ADR-418), made by its
release-<name> target, part of releases, which the default build leaves out.
The build's own graph says what each target reaches:
  - release-<name> reaches the files RELEASES names for it, and releases
    reaches them too;
  - the default build reaches nothing in release/;
  - whatever writes into release/ waits for release_guard, which lets only
    main's tip make a release;
  - nothing a release reaches comes from local/, where Microsoft's files are,
    by either name local/ has (a worktree's link, or where it leads), but
    for a release's own local/ part and the releases LOCAL_RELEASES names,
    made to carry local/'s programs;
  - a REFUSED release, one this tree cannot make whole, has its target too,
    which reaches no file of release/<name>/;
  - a CD that is a release itself has what ON_CD names, the licences of what
    others made among it;
  - every file on the way to a release is there or has a rule that makes it:
    ninja's inputs tool names one that has neither, and its dry run ends before
    it starts, as CMake is to look at some folders before every build;
  - each release has every one of Forever95's own files, which OWN_FILES lists
    as forever95_own_files does (ADR-604), a PATH=FILE a line: on its disk or
    its CD, or in boot/ where it starts one program and no desktop;
  - a user finds Forever95's own options (ADR-719): SYSTEM.INI on a desktop's
    disk has the section with them and what they do, but the live CD's, which
    nobody edits and which two more lines can be written behind, and each guide
    tells of them;
  - the Setup CD carries every FreeDOS package tools/freedos-set.txt lists;
  - a release meant to be shared that has FreeDOS's COMMAND.COM on a disk has
    the package it is from on its CD, with the sources (ADR-712);
  - a release's CD waits three seconds in its GRUB menu, whose last entry is
    the first with the word messages, which none but it has (ADR-800);
  - no release reaches a --never file, the DOSHOST.EXE, the W16HOST.EXE and the
    kernel that only tests have (ADR-955, ADR-958, ADR-961).
"""
import argparse
import os
import re
import subprocess
import sys

RELEASES = {
    "setup": ("forever95-setup.iso", "run-qemu.sh", "run-kvm.sh", "README.txt", "LICENSE.txt",
              "NOTICES.txt"),
    "qemu": ("run-qemu.sh", "run-kvm.sh", "README.txt", "LICENSE.txt", "NOTICES.txt", "c.img",
             "boot/forever95.elf", "boot/MODULES.TXT", "boot/INIT.EXE", "boot/START.LST",
             "boot/C.DSK", "boot/CONSOLE.EXE", "boot/builtin.dll", "boot/fm.elf",
             "boot/rtl8139.elf", "boot/tcpip.elf", "programs/ANSWER.EXE",
             "programs/FETCH.EXE", "programs/PING.EXE"),
    "live": ("forever95-live.iso", "run-qemu.sh", "run-kvm.sh", "README.txt", "LICENSE.txt",
             "NOTICES.txt"),
    "preinstalled-assets": ("forever95.iso", "c.img", "run-qemu.sh", "run-kvm.sh", "README.txt"),
}
# What a CD that is a release itself has on it: the FM chip's driver (ADR-729), the network
# (ADR-697), and the licences.
ON_CD = {
    "live/forever95-live.iso": ("components/fm.elf", "components/rtl8139.elf",
                                "components/tcpip.elf", "notices/cd/LICENSE.TXT",
                                "notices/cd/NOTICES.TXT"),
    "preinstalled-assets/forever95.iso": ("components/fm.elf", "components/rtl8139.elf",
                                          "components/tcpip.elf"),
    "setup/forever95-setup.iso": ("components/fm.elf", "components/rtl8139.elf",
                                  "components/tcpip.elf", "notices/cd/LICENSE.TXT",
                                  "notices/cd/NOTICES.TXT"),
}
# The releases made with local/'s programs on them, never shared: the only ones
# that may reach local/.
LOCAL_RELEASES = ("preinstalled-assets",)

# The GRUB menu of each release's CD, as CMake writes it.
MENUS = {
    "live": "tests/iso/live/boot/grub/grub.cfg",
    "preinstalled-assets": "tests/iso/preinstalled/boot/grub/grub.cfg",
    "setup": "disks/setup/setup_published/boot/GRUB.CFG",
}
MENU_ENTRY = re.compile(r'^menuentry "([^"]*)" \{\n(.*?)^\}$', re.MULTILINE | re.DOTALL)

# The releases whose disk has all of Forever95's own files.
WHOLE_DISKS = ("live", "preinstalled-assets")
# The one that starts a single program finds them among its boot's modules, but for the
# built-in library, which has another name there, and the desktop's applet.
MODULE_RELEASE = "qemu"
NO_MODULE = ("COMDLG32.DLL", "DESK.CPL")

# Forever95's own options in SYSTEM.INI, each on where nobody says otherwise.
OPTIONS = ("PopfRestoresInterrupts",)

# A disk a release is made from, as build.ninja names it: made by the release
# alone, never by the default build.
DISK = re.compile(r"^disks/[^/]+/C\.(DSK|IMG)$")

# A manifest's line that puts a file on a disk: a name, then where it comes from.
FILE_LINE = re.compile(r'^file\s+("[^"]*"|\S+)\s+("[^"]*"|\S+)\s*$')


def manifest(build, path):
    """The (name, source) pairs of the disk manifest @p path, or None for another file.

    A manifest's sources are read from it, not from the build's graph: ninja's
    inputs tool was seen to leave such a file out (2026-12-21).
    """
    full = path if os.path.isabs(path) else os.path.join(build, path)
    if not full.endswith(".txt") or not os.path.isfile(full):
        return None
    pairs, kinds = [], set()
    with open(full, encoding="utf-8", errors="replace") as text:
        for line in text:
            words = line.split()
            if not words or words[0].startswith("#"):
                continue
            kinds.add(words[0])
            found = FILE_LINE.match(line.strip())
            if found:
                pairs.append((found.group(1).strip('"'), found.group(2).strip('"')))
    return pairs if kinds and kinds <= {"dir", "file", "link"} else None
GUARD = "release_guard"


def ninja_tool(ninja, build, *arguments):
    """The words a ninja tool prints, or a RuntimeError."""
    result = subprocess.run([ninja, "-C", build, "-t", *arguments], capture_output=True,
                            text=True)
    if result.returncode != 0:
        raise RuntimeError(f"ninja -t {' '.join(arguments)}: {result.stderr.strip()}")
    return result.stdout


def inputs(ninja, build, target):
    """Everything @p target reaches, as build.ninja names it."""
    return set(ninja_tool(ninja, build, "inputs", target).split())


def outputs(ninja, build):
    """Everything the build has a rule for, as build.ninja names it."""
    return {line.rpartition(": ")[0]
            for line in ninja_tool(ninja, build, "targets", "all").splitlines()}


def from_local(source, build, path):
    """Whether @p path, as build.ninja names it, is a file under local/."""
    local = os.path.join(source, "local")
    roots = {local + os.sep, os.path.realpath(local) + os.sep}
    absolute = path if os.path.isabs(path) else os.path.join(build, path)
    return any(name.startswith(root) for name in (absolute, os.path.realpath(absolute))
               for root in roots)


def freedos_packages(source):
    """The file each FreeDOS package of the list is on the Setup CD from: as it was fetched, or
    as freedos_set.py makes it where the CD carries a part."""
    files = []
    with open(os.path.join(source, "tools", "freedos-set.txt"), encoding="ascii") as lines:
        for fields in (line.split() for line in lines if not line.startswith("#")):
            if fields:
                files.append(f"/{fields[0].upper()}.ZIP" if "part" in fields[5:] else
                             f"/freedos-{fields[0]}-{fields[1]}.zip")
    return files


def lacking(name, own, build, carried, reached):
    """Which of our own files, by their paths on C:, release-@p name has nowhere."""
    if name in WHOLE_DISKS:
        return [path for path in own if path.upper() not in carried]
    if name != MODULE_RELEASE:
        # The Setup CD: what it is made of.
        return [path for path, file in own.items()
                if file not in reached and os.path.relpath(file, build) not in reached]
    missing = []
    for path in own:
        folder, _, file = path.rpartition("\\")
        if folder == "WINDOWS\\SYSTEM":
            there = file in NO_MODULE or f"release/{name}/boot/{file}" in reached
        else:
            there = folder != "WINDOWS\\MEDIA" or path.upper() in carried
        if not there:
            missing.append(path)
    return missing


def option_faults(build, source, name, on_disks):
    """What release-@p name does not tell a user of Forever95's own options."""
    faults = []
    guide = os.path.join(source, "tools", "release", name, "README.txt")
    with open(guide, encoding="utf-8") as text:
        lines = text.read()
    told = OPTIONS
    if name == "live":
        told = ["[Forever95]>>c:\\windows\\system.ini",
                *(f"{option}=0>>c:\\windows\\system.ini" for option in OPTIONS)]
    faults.extend(f"release-{name}'s guide does not tell of {words}"
                  for words in told if words not in lines)
    if name in WHOLE_DISKS:
        files = [os.path.join(build, origin) for path, origin in on_disks
                 if path.upper() == "WINDOWS\\SYSTEM.INI"]
        content = b""
        if files:
            with open(files[-1], "rb") as file:
                content = file.read()
        rest = content.removeprefix(b"[boot]\r\nshell=SHELL.EXE\r\n")
        section = "".join(rf"(;[^\r\n]*\r\n)+{option}=1\r\n" for option in OPTIONS)
        whole = re.fullmatch(rb"\r\n\[Forever95\]\r\n" + section.encode(), rest)
        if rest == content or (rest if name == "live" else not whole):
            faults.append(f"release-{name}'s SYSTEM.INI is {content!r}")
    return faults


def menu_faults(build, name):
    """What is wrong with the menu of release-@p name's CD."""
    try:
        with open(os.path.join(build, MENUS[name]), encoding="utf-8") as menu:
            text = menu.read()
    except OSError as error:
        return [f"release-{name} has no menu: {error}"]
    entries = MENU_ENTRY.findall(text)
    faults = []
    if "\nset timeout=3\n" not in "\n" + text:
        faults.append(f"release-{name}'s menu does not wait three seconds")
    asking = [title for title, lines in entries if " messages\n" in lines]
    if len(entries) < 2 or asking != [entries[-1][0]]:
        faults.append(f"release-{name}'s menu offers the messages in {asking}")
    else:
        # The kernel's line ends in a blank where it has no words.
        first = [line.rstrip() for line in entries[0][1].splitlines()]
        last = [line.removesuffix(" messages") for line in entries[-1][1].splitlines()]
        if first != last:
            faults.append(f"release-{name}'s last entry starts something else than its first")
    return faults


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--never", action="append", default=[])
    parser.add_argument("places", nargs=4)
    parser.add_argument("refused", nargs="*")
    options = parser.parse_args()
    ninja, build, source, own_list = options.places
    refused = set(options.refused)
    never = {os.path.relpath(path, build) for path in options.never}
    failures = []
    with open(own_list, encoding="utf-8") as lines:
        own = dict(line.strip().partition("=")[::2] for line in lines if line.strip())
    if not own:
        failures.append(f"{own_list} lists nothing")
    # A file the build does not make would be reached by nothing.
    failures.extend(f"the build does not make {path}, which no release may have"
                    for path in sorted(never - outputs(ninja, build)))
    # The query tool: inputs leaves out what build.ninja itself is made from.
    if not any(line.endswith("/tools/freedos-set.txt")
               for line in ninja_tool(ninja, build, "query", "build.ninja").splitlines()):
        failures.append("a change of tools/freedos-set.txt alone does not configure the build again")
    default = inputs(ninja, build, "all")
    made_here = outputs(ninja, build)
    try:
        everything = inputs(ninja, build, "releases")
    except RuntimeError as error:
        everything = set()
        failures.append(str(error))

    public = set()
    for name, files in RELEASES.items():
        try:
            reached = inputs(ninja, build, f"release-{name}")
        except RuntimeError as error:
            failures.append(str(error))
            continue
        if name in refused:
            failures.extend(f"release-{name} is refused in this tree and makes {path}"
                            for path in sorted(reached) if path.startswith(f"release/{name}/"))
            continue
        failures.extend(f"release-{name} needs {path}, which nothing makes"
                        for path in sorted(reached - made_here)
                        if not os.path.exists(os.path.join(build, path)))
        if name in MENUS:
            failures.extend(menu_faults(build, name))
        failures.extend(f"release-{name} reaches {path}, which only tests may have"
                        for path in sorted(never & reached))
        on_disks = []
        for path in sorted(reached):
            on_disks.extend(manifest(build, path) or ())
        carried = {disk_name.upper() for disk_name, _ in on_disks}
        failures.extend(f"release-{name} does not carry {path}"
                        for path in lacking(name, own, build, carried, reached))
        failures.extend(option_faults(build, source, name, on_disks))
        for path in sorted(reached):
            if DISK.match(path) and path in default:
                failures.append(f"the default build makes {path}, a disk release-{name} uses")
        if name not in LOCAL_RELEASES:
            public |= reached
            for disk_name, origin in on_disks:
                if from_local(source, build, origin):
                    failures.append(f"release-{name} puts {origin}, from local/, on a disk as "
                                    f"{disk_name}")
        # The Setup CD has FreeDOS's packages all together, and is looked at just below.
        if (name not in (*LOCAL_RELEASES, "setup") and
                any(origin.endswith("freedos/COMMAND.COM") for _, origin in on_disks) and
                "freedos/FREECOM.ZIP" not in reached):
            failures.append(f"release-{name} carries FreeDOS's COMMAND.COM without its sources")
        if name == "setup":
            failures.extend(f"the Setup CD lacks FreeDOS's {file[1:]}"
                            for file in freedos_packages(source)
                            if not any(path.endswith(file) for path in reached))
        for file in files:
            path = f"release/{name}/{file}"
            if path not in reached:
                failures.append(f"release-{name} does not make {path}")
            if path not in everything:
                failures.append(f"releases does not make {path}")
    for path in sorted(default):
        if path.startswith("release/"):
            failures.append(f"the default build makes {path}")
    made = sorted(path for path in everything if path.startswith("release/"))
    for path in made:
        try:
            reached = inputs(ninja, build, path)
        except RuntimeError as error:
            failures.append(str(error))
            continue
        if not any(word == GUARD or word.endswith("/" + GUARD) for word in reached):
            failures.append(f"{path} is made without waiting for {GUARD}")
        failures.extend(f"{path} does not have {file} on it"
                        for file in ON_CD.get(path.removeprefix("release/"), ())
                        if file not in reached)
    for path in sorted(public):
        parts = path.split("/")
        own_local = len(parts) > 3 and parts[0] == "release" and parts[2] == "local"
        if not own_local and from_local(source, build, path):
            failures.append(f"a release meant to be shared reaches {path}, from local/")

    print(f"release: {', '.join(made) or 'no release files'}")
    for failure in failures:
        print(f"FAIL {failure}")
    print("release: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
