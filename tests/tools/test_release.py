#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold what release/ gets: the release targets' files only, none from local/.

  test_release.py NINJA BUILD_DIR SOURCE_DIR

Each release is a folder of <tree>/release/ (ADR-418), made by its
release-<name> target, part of releases, which the default build leaves out.
The build's own graph says what each target reaches:
  - release-<name> reaches the files RELEASES names for it, and releases
    reaches them too;
  - the default build reaches nothing in release/;
  - whatever writes into release/ waits for release_guard, which lets only
    master's tip make a release;
  - nothing a release reaches comes from local/, where Microsoft's files are,
    by either name local/ has (a worktree's link, or where it leads), but
    for a release's own local/ part and the releases LOCAL_RELEASES names,
    made to carry local/'s programs.
"""
import os
import subprocess
import sys

RELEASES = {
    "setup": ("forever95-setup.iso", "run-qemu.sh", "run-kvm.sh", "README.txt"),
    "qemu": ("run-qemu.sh", "run-kvm.sh", "README.txt", "c.img", "boot/forever95.elf",
             "boot/MODULES.TXT", "boot/INIT.EXE", "boot/START.LST", "boot/C.DSK",
             "boot/CONSOLE.EXE", "boot/builtin.dll"),
    "live": ("forever95-live.iso", "run-qemu.sh", "run-kvm.sh", "README.txt"),
    "preinstalled-assets": ("forever95.iso", "c.img", "run-qemu.sh", "run-kvm.sh", "README.txt"),
}
# The releases made with local/'s programs on them, never shared: the only ones
# that may reach local/.
LOCAL_RELEASES = ("preinstalled-assets",)

# What a release has to carry for the programs it is made for: the desktop with
# a person's own programs on D: runs DirectX games, which import our DirectDraw
# and DirectSound, and WINMM beneath them.
CARRIES = {
    "preinstalled-assets": ("programs/DDRAW.DLL", "programs/DSOUND.DLL", "programs/WINMM.DLL"),
}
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


def from_local(source, build, path):
    """Whether @p path, as build.ninja names it, is a file under local/."""
    local = os.path.join(source, "local")
    roots = {local + os.sep, os.path.realpath(local) + os.sep}
    absolute = path if os.path.isabs(path) else os.path.join(build, path)
    return any(name.startswith(root) for name in (absolute, os.path.realpath(absolute))
               for root in roots)


def main():
    ninja, build, source = sys.argv[1], sys.argv[2], sys.argv[3]
    failures = []
    default = inputs(ninja, build, "all")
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
        for path in CARRIES.get(name, ()):
            if path not in reached:
                failures.append(f"release-{name} does not carry {path}")
        if name not in LOCAL_RELEASES:
            public |= reached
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
