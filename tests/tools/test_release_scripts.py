#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold the QEMU commands a release's scripts start its machine with (ADR-418).

  test_release_scripts.py TEMPLATES WORK_DIR

Each release's run-qemu.sh and the shared run-kvm.sh are copied into a
folder of WORK_DIR beside stand-ins for the release's files, and run with
--print, which prints the command instead of running it. For release/setup:
  - the machine's disk is the empty one, or with --freedos the one that has
    FreeDOS, and the BIOS tries it before the CD;
  - that disk is snapshot=on, so a run never writes it, and no
    -snapshot covers every drive (a disk of the person's own could not keep
    what it is given);
  - the Setup CD is read only in the secondary master, --cd FILE puts a
    second CD read only in the secondary slave, and a --cd without a file
    that exists is refused;
  - run-kvm.sh asks for KVM and run-qemu.sh does not; QEMU= and MEMORY= are
    used; any other option goes to QEMU after the script's own;
  - the serial line is logged and QEMU's control socket made in the
    release's folder, or in RUN_DIR when it is given.
For release/qemu, a program's folder with a space and a comma in its path:
  - the program, its folder's DLLs and MODULES.TXT's modules are the
    kernel's modules, each line short enough and with no space or comma in
    its path, the kernel's command line within 127 bytes; a DLL of the
    program's own takes the place of the boot's of that name; a file that is
    not a DLL stays out; --messages is the kernel's word messages, which the
    guide tells of;
  - SYSTEM.INI starts the program with the arguments after --, and has each
    --setting NAME=VALUE as a line in [Forever95] (ADR-719), of which the
    guide tells; C: is the release's blank disk, snapshot=on; QEMU options
    before the program go to QEMU; sound by PulseAudio unless SOUND=none;
    --cd and KVM as setup's;
  - a folder with two programs, a missing file and no program are refused,
    and --list lists the folders under local/ that hold a program.
For release/live: the CD alone, read only in the secondary master, booted
(-boot d), no hard disk; sound, --cd, KVM and options as above.
For release/preinstalled-assets: C: the release's disk, snapshot=on; the
machine's CD read only and booted; --d FILE the person's own D:, raw or qcow2
by its name, kept (neither snapshot=on nor read only); --cd, KVM, options.
The machines of these three have a network card on a network of QEMU's own
(ADR-699), and none at all with --no-network, which the guide tells of.
Every machine has QEMU's monitor in its window, and a disk that can hold what
the monitor saves: the live CD's PC, which has none, one that it does not see.
Every machine's window is SDL's where the QEMU that starts it lists sdl among
its displays, with the mouse's counts passed on as they are, and QEMU's own
choice where it does not; an option that says where the picture goes, and what
the environment says of the mouse, go first. Every machine has the FM chip
beside its Sound Blaster, on the same sound of the host's, where that QEMU
lists the device adlib, and SOUND=none leaves both out. The QEMUs are
stand-ins.
"""
import os
import shlex
import shutil
import subprocess
import sys


# A QEMU that lists its displays and devices as QEMU does and otherwise says how it was started.
STAND_IN = """#!/bin/sh
case "$*" in
    "-display help")
        printf '%s\\n' 'Available display backend types:' none gtk DISPLAYegl-headless '' \\
            'Some display backends support suboptions, sdl among them.' ;;
    "-device help")
        printf '%s\\n' 'Sound devices:' DEVICE'name "sb16", bus ISA, desc "A card, no adlib"' ;;
    *)
        echo "$SDL_MOUSE_RELATIVE_SCALING $SDL_MOUSE_RELATIVE_SPEED_SCALE $*" ;;
esac
"""
CHIP = """'name "adlib", bus ISA, desc "Yamaha YM3812 (OPL2)"' """
# The PATH that finds each of them first.
PATHS = {}


def make_stand_ins(work):
    for name, display, device in (("sdl", "sdl ", ""), ("no-sdl", "", ""), ("adlib", "", CHIP)):
        folder = os.path.join(work, name)
        os.makedirs(folder)
        program = os.path.join(folder, "qemu-system-i386")
        with open(program, "w", encoding="utf-8") as script:
            script.write(STAND_IN.replace("DISPLAY", display).replace("DEVICE", device))
        os.chmod(program, 0o755)
        PATHS[name] = folder + ":" + os.environ.get("PATH", "/usr/bin:/bin")


def run(folder, script, *arguments, environment=None):
    """The command @p script prints for @p arguments, as words, and its exit status."""
    env = {"PATH": PATHS["no-sdl"]}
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


def check_network(templates, name, folder, expect, *program):
    words, _ = run(folder, "run-qemu.sh", *program)
    at = words.index("-netdev") if "-netdev" in words else 0
    expect(words[at:at + 4] == ["-netdev", "user,id=net0", "-device",
                                "rtl8139,netdev=net0,romfile="] and "-nic" not in words,
           f"no network card on a network of its own: {words}")
    if folder.endswith("qemu"):
        words, status = run(folder, "run-qemu.sh", "--port", "2323", *program)
        expect(status == 0 and "user,id=net0,hostfwd=tcp:127.0.0.1:2323-:2323" in words,
               f"--port 2323 leads to {words}")
        words, status = run(folder, "run-qemu.sh", "--port", "70000", *program)
        expect(status == 2, "a port that is none is taken")
    words, status = run(folder, "run-qemu.sh", "--no-network", *program)
    expect(status == 0 and "-nic" in words and words[words.index("-nic") + 1] == "none"
           and not any("netdev" in word for word in words),
           f"--no-network leaves the machine {words}")
    with open(os.path.join(templates, name, "README.txt"), encoding="utf-8") as guide:
        expect("\n  --no-network\n" in guide.read(), "README.txt does not explain --no-network")


def check_sound(templates, name, folder, expect, *program):
    chip = {"PATH": PATHS["adlib"]}
    card = ["-audiodev", "pa,id=sound0", "-device", "sb16,audiodev=sound0"]
    for environment, cards in ((chip, [*card, "-device", "adlib,audiodev=sound0"]),
                               ({}, card)):
        words, _ = run(folder, "run-qemu.sh", *program, environment=environment)
        at = words.index("-audiodev") if "-audiodev" in words else 0
        expect(words[at:at + len(cards)] == cards
               and any("adlib" in word for word in words) == (environment is chip),
               f"the sound cards are not {cards}: {words}")
    words, _ = run(folder, "run-qemu.sh", *program, environment={**chip, "SOUND": "alsa"})
    expect("alsa,id=sound0" in words and "adlib,audiodev=sound0" in words,
           f"SOUND=alsa gives {words}")
    words, _ = run(folder, "run-qemu.sh", *program, environment={**chip, "SOUND": "none"})
    expect(not any("sound0" in word for word in words), f"SOUND=none leaves a card: {words}")
    words, _ = run(folder, "run-qemu.sh", *program, environment={
        "QEMU": os.path.join(PATHS["adlib"].split(":")[0], "qemu-system-i386")})
    expect("adlib,audiodev=sound0" in words, f"QEMU= is not the one asked for its devices: {words}")
    with open(os.path.join(templates, name, "README.txt"), encoding="utf-8") as guide:
        words = guide.read()
        expect("\nThe sound\n" in words and "adlib" in words, "README.txt does not tell of the chip")


def check_window(templates, name, folder, expect, *program):
    sdl = {"PATH": PATHS["sdl"]}
    words, _ = run(folder, "run-qemu.sh", "-full-screen", *program, environment=sdl)
    expect(words[:4] == ["env", "SDL_MOUSE_RELATIVE_SCALING=0",
                         "SDL_MOUSE_RELATIVE_SPEED_SCALE=1", "qemu-system-i386"],
           f"SDL is not told to pass the mouse's counts on: {words[:4]}")
    # A -display after it would undo -full-screen.
    expect(words.count("-display") == 1 and words[words.index("-display") + 1] == "sdl"
           and words.index("-display") < words.index("-full-screen"),
           f"the window is not SDL's: {words}")
    words, _ = run(folder, "run-qemu.sh", *program, environment={
        **sdl, "SDL_MOUSE_RELATIVE_SCALING": "1", "SDL_MOUSE_RELATIVE_SPEED_SCALE": "2.5"})
    expect(words[1:3] == ["SDL_MOUSE_RELATIVE_SCALING=1", "SDL_MOUSE_RELATIVE_SPEED_SCALE=2.5"],
           f"the environment's own values are lost: {words[1:3]}")
    for options in (["-display", "gtk"], ["-nographic"], ["-vnc", ":5"], ["-spice", "port=5900"],
                    ["--display", "none"], ["--nographic"], ["--vnc", ":5"],
                    ["--spice", "port=5900"]):
        words, _ = run(folder, "run-qemu.sh", *options, *program, environment=sdl)
        at = words.index(options[0]) if options[0] in words else 0
        expect(words[0] == "qemu-system-i386" and "sdl" not in words
               and words[at:at + len(options)] == options, f"{options} becomes {words}")
    words, _ = run(folder, "run-qemu.sh", *program)
    expect(words[0] == "qemu-system-i386" and "-display" not in words,
           f"a QEMU with no SDL is asked for it: {words}")
    words, _ = run(folder, "run-qemu.sh", *program, environment={
        "QEMU": os.path.join(PATHS["sdl"].split(":")[0], "qemu-system-i386")})
    expect("sdl" in words, f"QEMU= is not the one asked for its displays: {words}")
    words, status = run(folder, "run-qemu.sh", *program, environment={"QEMU": "/no/such/qemu"})
    expect(status == 0 and words[:1] == ["/no/such/qemu"] and "-display" not in words,
           f"a QEMU that is not there ends the script with {status}: {words}")
    result = subprocess.run([os.path.join(folder, "run-qemu.sh"), *program], env=sdl,
                            capture_output=True, text=True, cwd="/")
    expect(result.returncode == 0 and result.stdout.startswith("0 1 ")
           and " -display sdl " in result.stdout, f"QEMU is started with {result.stdout}")
    with open(os.path.join(templates, name, "README.txt"), encoding="utf-8") as guide:
        words = guide.read()
        expect("\nThe window\n" in words and "-display gtk" in words
               and "SDL_MOUSE_RELATIVE_SPEED_SCALE" in words, "README.txt does not tell of it")


def check_monitor(folder, expect, *program):
    words, _ = run(folder, "run-qemu.sh", *program)
    expect("-monitor" in words and words[words.index("-monitor") + 1] == "vc",
           f"QEMU's monitor is not in its window: {words}")
    kept = [drive for drive in drives(words) if drive.get("snapshot") == "on"]
    expect(len(kept) == 1, f"no disk, or more than one, for what the monitor saves: {kept}")


def check_setup(templates, work, failures):
    folder = os.path.join(work, "setup")
    os.makedirs(folder)
    for name, source in (("run-qemu.sh", "setup/run-qemu.sh"), ("run-kvm.sh", "run-kvm.sh")):
        shutil.copy(os.path.join(templates, source), os.path.join(folder, name))
        os.chmod(os.path.join(folder, name), 0o755)
    for name in ("machine-empty.img", "machine-freedos.img", "forever95-setup.iso"):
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
    expect(disk.get("file") == os.path.join(folder, "machine-empty.img"),
           f"the disk is {disk.get('file')}")
    expect(disk.get("snapshot") == "on", "the machine's disk is written")
    expect(words[words.index("-boot") + 1] == "order=cd" if "-boot" in words else False,
           "the machine does not try its hard disk, then the CD")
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

    words, status = run(folder, "run-kvm.sh", "--freedos", "--cd", second)
    expect(status == 0, f"run-kvm.sh --freedos ended with {status}")
    by_index = {drive.get("index"): drive for drive in drives(words)}
    disk = by_index.get("0", {})
    expect(disk.get("file") == os.path.join(folder, "machine-freedos.img"),
           f"--freedos gives the disk {disk.get('file')}")
    expect(disk.get("snapshot") == "on", "the FreeDOS machine's disk is written")
    expect(by_index.get("3", {}).get("file") == os.path.realpath(second),
           "--cd after --freedos is lost")
    expect("--freedos" not in words, "--freedos goes to QEMU")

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
    check_monitor(folder, expect)
    check_sound(templates, "setup", folder, expect)
    check_window(templates, "setup", folder, expect)


def check_qemu(templates, work, failures):
    folder = os.path.join(work, "qemu")
    boot = os.path.join(folder, "boot")
    os.makedirs(boot)
    for name, source in (("run-qemu.sh", "qemu/run-qemu.sh"), ("run-kvm.sh", "run-kvm.sh")):
        shutil.copy(os.path.join(templates, source), os.path.join(folder, name))
        os.chmod(os.path.join(folder, name), 0o755)
    modules = ("INIT.EXE INIT.EXE\nSTART.LST START.LST\nbuiltin.dll BUILTIN COMDLG32.DLL\n"
               "COMCTL32.DLL COMCTL32.DLL\nW16HOST.EXE W16HOST.EXE\n")
    with open(os.path.join(boot, "MODULES.TXT"), "w") as listing:
        listing.write(modules)
    for name in ("forever95.elf", "INIT.EXE", "START.LST", "builtin.dll", "COMCTL32.DLL",
                 "W16HOST.EXE"):
        open(os.path.join(boot, name), "wb").close()
    open(os.path.join(folder, "c.img"), "wb").close()
    program = os.path.join(work, "Program Files", "a,b", "game")
    os.makedirs(program)
    for name in ("GAME.EXE", "COMCTL32.DLL", "extra.dll", "README.TXT"):
        open(os.path.join(program, name), "wb").close()
    two = os.path.join(work, "two")
    os.makedirs(two)
    for name in ("ONE.EXE", "TWO.EXE"):
        open(os.path.join(two, name), "wb").close()
    local = os.path.join(folder, "local", "nt4", "winmine")
    os.makedirs(local)
    open(os.path.join(local, "WINMINE.EXE"), "wb").close()
    cd = os.path.join(work, "disc.iso")
    open(cd, "wb").close()

    def expect(condition, message):
        if not condition:
            failures.append(f"qemu: {message}")

    def initrd(words):
        return words[words.index("-initrd") + 1].split(",") if "-initrd" in words else []

    scratch = os.path.join(work, "scratch")
    os.makedirs(scratch)
    result = subprocess.run([os.path.join(folder, "run-qemu.sh"), "--print", "-display", "sdl",
                             program, "--", "/auto", "fast"], capture_output=True, text=True,
                            env={"PATH": os.environ.get("PATH", "/usr/bin:/bin"),
                                 "TMPDIR": scratch}, cwd="/")
    expect(result.returncode == 0, f"run-qemu.sh --print ended with {result.returncode}: "
                                   f"{result.stderr.strip()}")
    lines = result.stdout.splitlines()
    words = shlex.split(lines[0]) if lines else []
    loaded = initrd(words)
    names = [module.split(" ", 1)[1] for module in loaded if " " in module]
    expect("GAME.EXE" in names, f"the program is not a module: {names}")
    expect("extra.dll" in names, "the folder's DLL is not a module")
    expect("README.TXT" not in names, "a file that is not a DLL is a module")
    expect(names.count("COMCTL32.DLL") == 1, "both COMCTL32.DLLs are modules")
    expect("BUILTIN COMDLG32.DLL" in names and "INIT.EXE" in names and "START.LST" in names,
           f"MODULES.TXT's modules are missing: {names}")
    expect("SYSTEM.INI" in names, "no SYSTEM.INI")
    expect(len(loaded) == 8, f"{len(loaded)} modules where the program, its two DLLs, four of "
                             f"MODULES.TXT's and SYSTEM.INI make 8: {loaded}")
    for module in loaded:
        path = module.split(" ", 1)[0]
        expect(len(module) <= 255 and path.startswith(os.path.join(scratch, "forever95.")),
               f"a module not linked into the script's scratch folder: {module!r}")
    kernel = words[words.index("-kernel") + 1] if "-kernel" in words else ""
    expect(len(kernel) + len(" exit=qemu") <= 127, f"the kernel's command line passes 127: {kernel}")
    expect(words[words.index("-append") + 1] == "exit=qemu" if "-append" in words else False,
           "no exit=qemu")
    disk = {drive.get("index"): drive for drive in drives(words)}.get("0", {})
    expect(disk.get("file") == os.path.join(folder, "c.img") and disk.get("snapshot") == "on",
           "C: is not the release's blank disk, never written")
    expect("-snapshot" not in words, "-snapshot covers every drive")
    expect(words[-2:] == ["-display", "sdl"], f"the QEMU options end in {words[-2:]}")
    expect(any(line.strip() == "# SYSTEM.INI: [boot] shell=GAME.EXE /auto fast" for line in lines),
           f"SYSTEM.INI does not start the program with its arguments: {lines[1:]}")
    expect("-audiodev" in words and "pa,id=sound0" in words, "no PulseAudio sound by default")

    words, status = run(folder, "run-qemu.sh", os.path.join(local, "WINMINE.EXE"),
                        environment={"SOUND": "none"})
    expect(status == 0 and "-audiodev" not in words, "SOUND=none still adds a sound card")
    expect([module.split(" ", 1)[1] for module in initrd(words)].count("WINMINE.EXE") == 1,
           "a program file is not its own module")

    words, status = run(folder, "run-qemu.sh", "--messages", local)
    expect(status == 0 and "-append" in words
           and words[words.index("-append") + 1] == "exit=qemu messages"
           and "--messages" not in words, f"--messages leads to {words}")
    result = subprocess.run([os.path.join(folder, "run-qemu.sh"), "--setting", "One=0", "--setting",
                             "Another=a b", "--print", local], capture_output=True, text=True,
                            cwd="/")
    expect(result.stdout.splitlines()[1:] == ["# SYSTEM.INI: [boot] shell=WINMINE.EXE "
                                              " [Forever95] One=0 Another=a b "],
           f"two settings lead to {result.stdout.splitlines()[1:]}")
    expect("--setting" not in result.stdout, "--setting goes to QEMU")
    for wrong in (["--setting", "One", local], ["--setting", "=1", local], ["--setting"]):
        _, status = run(folder, "run-qemu.sh", *wrong)
        expect(status == 2, f"{wrong[:2]} ends with {status}")
    with open(os.path.join(templates, "qemu", "README.txt"), encoding="utf-8") as guide:
        text = guide.read()
    for option in ("--messages", "--setting"):
        expect(f"\n  {option} " in text, f"README.txt does not explain {option}")

    words, status = run(folder, "run-kvm.sh", "--cd", cd, local)
    expect(status == 0 and words[1:3] == ["-accel", "kvm"], "run-kvm.sh asks for no KVM")
    drive = {drive.get("index"): drive for drive in drives(words)}.get("2", {})
    expect(drive.get("file") == os.path.realpath(cd) and drive.get("media") == "cdrom"
           and drive.get("readonly") == "on", "--cd puts no read-only CD in the drive")

    _, status = run(folder, "run-qemu.sh", two)
    expect(status != 0, "a folder with two programs is taken")
    _, status = run(folder, "run-qemu.sh", program, os.path.join(work, "missing.dll"))
    expect(status != 0, "a missing file is taken")
    _, status = run(folder, "run-qemu.sh")
    expect(status != 0, "no program is taken")
    listing = subprocess.run([os.path.join(folder, "run-qemu.sh"), "--list"],
                             capture_output=True, text=True).stdout.split()
    expect(listing == ["local/nt4/winmine"], f"--list lists {listing}")
    check_network(templates, "qemu", folder, expect, local)
    check_monitor(folder, expect, local)
    check_sound(templates, "qemu", folder, expect, local)
    check_window(templates, "qemu", folder, expect, local)


def check_live(templates, work, failures):
    folder = os.path.join(work, "live")
    os.makedirs(folder)
    for name, source in (("run-qemu.sh", "live/run-qemu.sh"), ("run-kvm.sh", "run-kvm.sh")):
        shutil.copy(os.path.join(templates, source), os.path.join(folder, name))
        os.chmod(os.path.join(folder, name), 0o755)
    open(os.path.join(folder, "forever95-live.iso"), "wb").close()
    second = os.path.join(work, "live-second.iso")
    open(second, "wb").close()

    def expect(condition, message):
        if not condition:
            failures.append(f"live: {message}")

    words, status = run(folder, "run-qemu.sh", "-display", "sdl")
    expect(status == 0, f"run-qemu.sh --print ended with {status}")
    by_index = {drive.get("index"): drive for drive in drives(words)}
    cd = by_index.get("2", {})
    expect(cd.get("file") == os.path.join(folder, "forever95-live.iso")
           and cd.get("media") == "cdrom" and cd.get("readonly") == "on",
           "the live CD is not a read-only CD in the secondary master")
    unseen = by_index.pop(None, {})
    expect(set(by_index) == {"2"}, f"drives other than the CD: {sorted(by_index)}")
    expect(unseen.get("if") == "none", f"the PC sees a disk: {unseen}")
    expect(words[words.index("-boot") + 1] == "d" if "-boot" in words else False,
           "the PC does not boot its CD")
    expect("-snapshot" not in words and "-kernel" not in words, "not a boot from the CD alone")
    expect("-audiodev" in words and "pa,id=sound0" in words, "no PulseAudio sound by default")
    expect(words[-2:] == ["-display", "sdl"], f"the options passed on end in {words[-2:]}")

    words, status = run(folder, "run-kvm.sh", "--cd", second, environment={"SOUND": "none"})
    expect(status == 0 and words[1:3] == ["-accel", "kvm"], "run-kvm.sh asks for no KVM")
    expect("-audiodev" not in words, "SOUND=none still adds a sound card")
    slave = {drive.get("index"): drive for drive in drives(words)}.get("3", {})
    expect(slave.get("file") == os.path.realpath(second) and slave.get("readonly") == "on",
           "--cd puts no read-only CD in the secondary slave")
    _, status = run(folder, "run-qemu.sh", "--cd", os.path.join(work, "missing.iso"))
    expect(status != 0, "a --cd without a file is taken")
    check_network(templates, "live", folder, expect)
    check_monitor(folder, expect)
    check_sound(templates, "live", folder, expect)
    check_window(templates, "live", folder, expect)


def check_preinstalled(templates, work, failures):
    folder = os.path.join(work, "preinstalled-assets")
    os.makedirs(folder)
    for name, source in (("run-qemu.sh", "preinstalled-assets/run-qemu.sh"),
                         ("run-kvm.sh", "run-kvm.sh")):
        shutil.copy(os.path.join(templates, source), os.path.join(folder, name))
        os.chmod(os.path.join(folder, name), 0o755)
    for name in ("forever95.iso", "c.img"):
        open(os.path.join(folder, name), "wb").close()
    qcow = os.path.join(work, "Mine.QCOW2")
    raw = os.path.join(work, "mine.img")
    second = os.path.join(work, "pre-second.iso")
    for name in (qcow, raw, second):
        open(name, "wb").close()

    def expect(condition, message):
        if not condition:
            failures.append(f"preinstalled-assets: {message}")

    words, status = run(folder, "run-qemu.sh", "-display", "sdl")
    expect(status == 0, f"run-qemu.sh --print ended with {status}")
    by_index = {drive.get("index"): drive for drive in drives(words)}
    disk = by_index.get("0", {})
    expect(disk.get("file") == os.path.join(folder, "c.img") and disk.get("snapshot") == "on",
           "C: is not the release's disk, never written")
    cd = by_index.get("2", {})
    expect(cd.get("file") == os.path.join(folder, "forever95.iso")
           and cd.get("media") == "cdrom" and cd.get("readonly") == "on",
           "the machine's CD is not a read-only CD in the secondary master")
    expect("1" not in by_index and "3" not in by_index, "a D: or a second CD with no option")
    expect(words[words.index("-boot") + 1] == "d" if "-boot" in words else False,
           "the machine does not boot its CD")
    expect("-snapshot" not in words, "-snapshot covers every drive, the person's D: too")
    expect(words[-2:] == ["-display", "sdl"], f"the options passed on end in {words[-2:]}")

    words, status = run(folder, "run-kvm.sh", "--d", qcow, "--cd", second)
    by_index = {drive.get("index"): drive for drive in drives(words)}
    d_drive = by_index.get("1", {})
    expect(status == 0 and words[1:3] == ["-accel", "kvm"], "run-kvm.sh asks for no KVM")
    expect(d_drive.get("file") == os.path.realpath(qcow) and d_drive.get("format") == "qcow2",
           f"--d with a .qcow2 attaches {d_drive}")
    expect("snapshot" not in d_drive and "readonly" not in d_drive,
           "the person's D: is not kept: it is snapshot=on or read only")
    expect(by_index.get("3", {}).get("file") == os.path.realpath(second),
           "--cd puts no CD in the secondary slave")
    words, status = run(folder, "run-qemu.sh", "--d", raw)
    d_drive = {drive.get("index"): drive for drive in drives(words)}.get("1", {})
    expect(status == 0 and d_drive.get("format") == "raw", f"--d with a raw disk attaches {d_drive}")
    _, status = run(folder, "run-qemu.sh", "--d", os.path.join(work, "missing.qcow2"))
    expect(status != 0, "a --d without a disk is taken")
    check_network(templates, "preinstalled-assets", folder, expect)
    check_monitor(folder, expect)
    check_sound(templates, "preinstalled-assets", folder, expect)
    check_window(templates, "preinstalled-assets", folder, expect)


def main():
    templates, work = sys.argv[1], sys.argv[2]
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    make_stand_ins(work)
    failures = []
    check_setup(templates, work, failures)
    check_qemu(templates, work, failures)
    check_live(templates, work, failures)
    check_preinstalled(templates, work, failures)
    shutil.rmtree(work, ignore_errors=True)
    for failure in failures:
        print(f"FAIL {failure}")
    print("release_scripts: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
