#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold the QEMU commands a release's scripts start its machine with (ADR-418).

  test_release_scripts.py TEMPLATES WORK_DIR

Each release's run-qemu.sh and the shared run-kvm.sh are copied into a
folder of WORK_DIR beside stand-ins for the release's files, and run with
--print, which prints the command instead of running it. For release/setup:
  - the machine's disk is snapshot=on, so a run never writes it, and no
    -snapshot covers every drive (a disk of the person's own could not keep
    what it is given);
  - the Setup CD is read only in the secondary master, --cd FILE puts a
    second CD read only in the secondary slave, and a --cd without a file
    that exists is refused;
  - run-kvm.sh asks for KVM and run-qemu.sh does not; QEMU= and MEMORY= are
    used; any other option goes to QEMU after the script's own;
  - the serial line is logged and QEMU's control socket made in the
    release's folder, or in RUN_DIR when it is given.
"""
import os
import shlex
import shutil
import subprocess
import sys


def run(folder, script, *arguments, environment=None):
    """The command @p script prints for @p arguments, as words, and its exit status."""
    env = {"PATH": os.environ.get("PATH", "/usr/bin:/bin")}
    env.update(environment or {})
    result = subprocess.run([os.path.join(folder, script), "--print", *arguments],
                            capture_output=True, text=True, env=env, cwd="/")
    return shlex.split(result.stdout), result.returncode


def drives(words):
    """The values of each -drive option in @p words, as dictionaries."""
    found = []
    for index, word in enumerate(words[:-1]):
        if word == "-drive":
            values = {}
            for part in words[index + 1].split(","):
                key, _, value = part.partition("=")
                values[key] = value
            found.append(values)
    return found


def check_setup(templates, work, failures):
    folder = os.path.join(work, "setup")
    os.makedirs(folder)
    for name, source in (("run-qemu.sh", "setup/run-qemu.sh"), ("run-kvm.sh", "run-kvm.sh")):
        shutil.copy(os.path.join(templates, source), os.path.join(folder, name))
        os.chmod(os.path.join(folder, name), 0o755)
    for name in ("machine-freedos.img", "forever95-setup.iso"):
        open(os.path.join(folder, name), "wb").close()
    second = os.path.join(work, "second.iso")
    open(second, "wb").close()

    def expect(condition, message):
        if not condition:
            failures.append(f"setup: {message}")

    words, status = run(folder, "run-qemu.sh")
    expect(status == 0, f"run-qemu.sh --print ended with {status}")
    expect(words[:1] == ["qemu-system-i386"], f"the QEMU run is {words[:1]}")
    expect("-snapshot" not in words, "-snapshot covers every drive")
    expect("-accel" not in words, "run-qemu.sh asks for an accelerator")
    by_index = {drive.get("index"): drive for drive in drives(words)}
    disk = by_index.get("0", {})
    expect(disk.get("file") == os.path.join(folder, "machine-freedos.img"),
           f"the disk is {disk.get('file')}")
    expect(disk.get("snapshot") == "on", "the machine's disk is written")
    cd = by_index.get("2", {})
    expect(cd.get("file") == os.path.join(folder, "forever95-setup.iso"),
           f"the CD in the secondary master is {cd.get('file')}")
    expect(cd.get("media") == "cdrom" and cd.get("readonly") == "on",
           "the Setup CD is not a read-only CD")
    expect("3" not in by_index, "a second CD with no --cd")
    expect(words[words.index("-m") + 1] == "64" if "-m" in words else False,
           "the machine's memory is not 64 MB")
    expect(f"stdio,id=serial0,logfile={folder}/serial.log" in words,
           "the serial line is not logged in the release's folder")
    expect(f"unix:{folder}/qmp.sock,server=on,wait=off" in words,
           "QEMU's control socket is not in the release's folder")

    words, status = run(folder, "run-qemu.sh", "--cd", second, "-display", "sdl",
                        environment={"QEMU": "/opt/qemu/bin/qemu-system-i386", "MEMORY": "128"})
    expect(status == 0, f"run-qemu.sh --cd ended with {status}")
    expect(words[:1] == ["/opt/qemu/bin/qemu-system-i386"], "QEMU= is not used")
    expect(words[words.index("-m") + 1] == "128" if "-m" in words else False,
           "MEMORY= is not used")
    slave = {drive.get("index"): drive for drive in drives(words)}.get("3", {})
    expect(slave.get("file") == os.path.realpath(second), f"--cd put {slave.get('file')}")
    expect(slave.get("media") == "cdrom" and slave.get("readonly") == "on",
           "the second CD is not a read-only CD")
    expect(words[-2:] == ["-display", "sdl"], f"the options passed on end in {words[-2:]}")

    elsewhere = os.path.join(work, "run")
    words, status = run(folder, "run-qemu.sh", environment={"RUN_DIR": elsewhere})
    expect(f"stdio,id=serial0,logfile={elsewhere}/serial.log" in words
           and f"unix:{elsewhere}/qmp.sock,server=on,wait=off" in words,
           "RUN_DIR= does not move the serial log and the control socket")

    words, status = run(folder, "run-kvm.sh", "-full-screen")
    expect(status == 0, f"run-kvm.sh --print ended with {status}")
    expect(words[1:3] == ["-accel", "kvm"], f"run-kvm.sh asks for {words[1:3]}")
    expect(words[-1:] == ["-full-screen"], "run-kvm.sh does not pass options on")

    _, status = run(folder, "run-qemu.sh", "--cd", os.path.join(work, "missing.iso"))
    expect(status != 0, "a --cd without a file is taken")
    _, status = run(folder, "run-qemu.sh", "--cd")
    expect(status != 0, "a --cd with nothing after it is taken")


def main():
    templates, work = sys.argv[1], sys.argv[2]
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    failures = []
    check_setup(templates, work, failures)
    shutil.rmtree(work, ignore_errors=True)
    for failure in failures:
        print(f"FAIL {failure}")
    print("release_scripts: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
