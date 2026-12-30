#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Boot a Forever95 image under QEMU and turn its serial log into a test verdict.

The serial log is authoritative. QEMU's own exit status cannot be a plain 0
because isa-debug-exit reports ``(value << 1) | 1``, so this wrapper converts
the guest's behaviour into a conventional status for CTest.
"""

import argparse
import hashlib
import itertools
import json
import os
import re
import shlex
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from pathlib import Path

# The build runs this from the source tree, which must stay free of bytecode.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import dos_disk  # noqa: E402
import net_peer  # noqa: E402
import sound_check  # noqa: E402

PASS_MARKER = "TEST_RESULT: PASS"
FAIL_MARKER = "TEST_RESULT: FAIL"
PANIC_MARKER = "PANIC:"
EXCEPTION_MARKER = "CPU_EXCEPTION:"
USER_EXCEPTION_MARKER = "USER_EXCEPTION:"
STDOUT_PREFIX = "APP_STDOUT: "

# The guest's frame protocol (ADR-070): it reports the hash of what it drew,
# says the frame is ready, and waits for one byte on its serial line.
FRAME_READY_MARKER = "GUI_FRAME_READY:"
FRAME_HASH_LINE = re.compile(r"GUI_FRAME_HASH: scene=(\S+) fmt=rgb24 w=(\d+) h=(\d+) sha256=([0-9a-f]{64})")
FRAME_READY_LINE = re.compile(r"GUI_FRAME_READY: scene=(\S+)")
GOLDEN_MISMATCH = "screendump does not match the golden hash"

# The guest's input protocol (ADR-081): it says it is ready, the host injects
# the script through QMP and then sends one byte on the serial line.
INPUT_READY_MARKER = "INPUT_READY:"
INPUT_PACING_SECONDS = 0.03
EVENT_PREFIX = "INPUT_EVENT: "
# The most counts an axis of one report of QEMU's PS/2 mouse holds: it splits a longer motion.
MOUSE_REPORT_MAX = 127
# The pointer as Windows 95 and Forever95 start it: a report of more counts than this on an axis
# takes it twice as far along that axis.
POINTER_THRESHOLD = 2
# How long a move's last few counts wait behind the rest of it. Reports that reach the guest
# together are one movement to it, and these would then go twice as far with the others.
FEW_COUNTS_APART_SECONDS = 0.1
# The keys that type a character on the US keyboard and are not named after it, alone and with
# Shift held.
TYPED_KEYS = {" ": "spc", "-": "minus", "=": "equal", "[": "bracket_left", "]": "bracket_right",
              ";": "semicolon", "'": "apostrophe", "`": "grave_accent", "\\": "backslash",
              ",": "comma", ".": "dot", "/": "slash"}
TYPED_SHIFTED = dict(zip("!@#$%^&*()_+{}:\"~|<>?", "1234567890-=[];'`\\,./"))
# What --cd takes for a CD drive with no disc in it.
CD_EMPTY = "empty"
# The first PCI slot QEMU's pc machine leaves free: the bridges and the display have those before.
PCI_FIRST_FREE_SLOT = 3
# A test's network (ADR-693): what QEMU calls it, the address of the card on it, and QEMU's own
# one, which answers the guest and reaches nothing outside. Its one server is a program QEMU
# starts for each connection (ADR-699).
NET_ID = "net"
NET_ADDRESS = "52:54:00:95:00:01"
NET_SERVICE = ("10.0.2.100:7", "net_service.py")
# The networks that the harness itself is the other end of, tools/net_peer.py's.
NET_PEERS = ("peer", "busy")


def net_user():
    address, program = NET_SERVICE
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), program)
    command = f"{sys.executable} -I -B {path}".replace(",", ",,")
    return f"user,id={NET_ID},restrict=on,guestfwd=tcp:{address}-cmd:{command}"


# SHOTS' photographs (PROBESH): a probe's line saying it has just taken one, and its name.
# The screen stays as photographed until the probe's next step, so a screendump taken when
# the line comes shows what the probe saw (ADR-231).
SHOT_LINE = re.compile(r"^APP_STDOUT: [A-Z0-9]+\|shot\|f=([A-Za-z0-9]{1,8})\|")


def build_command(args):
    command = [
        args.qemu,
        "-m", str(args.memory),
        "-display", "none",
        "-monitor", "none",
        "-serial", "stdio",
        "-no-reboot",
        "-device", "isa-debug-exit,iobase=0xf4,iosize=0x04",
    ]

    if args.cpu:
        command += ["-cpu", args.cpu]
    if args.vga:
        command += ["-vga", args.vga]

    # A clock started at a known moment, so a program's date can be checked.
    clock = [f"base={args.rtc}"] if args.rtc else []

    # The time a guest only waits through, skipped (ADR-633): whenever the processor has nothing
    # to do, the machine's time jumps to its next timer. The PC's clock, which QEMU otherwise
    # runs by the host's, goes with it. A test that measures time always runs so: the host's own
    # work then neither delays the timer's interrupts nor loses any.
    if getattr(args, "guest_time", False) or (getattr(args, "may_skip_idle", False) and
                                              os.environ.get("FOREVER95_SKIP_IDLE")):
        command += ["-icount", "shift=0,sleep=off"]
        clock.append("clock=vm")
    if clock:
        command += ["-rtc", ",".join(clock)]

    # An engine takes many instructions for one of a program's, so a kernel that has one can have
    # its clocks slower (ADR-962).
    slower = getattr(args, "slow_clock", None)
    if slower:
        command += ["-fw_cfg", f"name=opt/forever95/slow_clock,string={slower}"]

    # A stress run: the kernel cuts every quantum to a fraction of a tick
    # (ADR-354), asked through QEMU since the command line has no room left.
    stress = os.environ.get("FOREVER95_PREEMPT_STRESS")
    if stress:
        command += ["-fw_cfg", f"name=opt/forever95/stress,string={stress}"]

    # -no-shutdown is deliberately absent. It suppresses the exit that
    # isa-debug-exit performs, so every test would run to its timeout instead
    # of terminating when the guest asks to.

    if args.qmp_socket:
        command += ["-qmp", f"unix:{args.qmp_socket},server=on,wait=off"]

    # A card held to a tune records what it plays beside the log (ADR-382); another plays to
    # nothing. A Sound Blaster's FM chip is a device of its own in QEMU, on the same output.
    cards = [args.sound] if getattr(args, "sound", None) else []
    cards += ["adlib"] if getattr(args, "fm", False) else []
    if cards:
        backend = "none,id=sound"
        if getattr(args, "sound_wav", None):
            backend = (f"wav,id=sound,path={args.sound_wav},"
                       f"{sound_check.audiodev_options(args.sound_tune)}")
        command += ["-audiodev", backend]
        for card in cards:
            command += ["-device", f"{card},audiodev=sound"]

    # The PCI cards: the one on the test's network (ADR-693), then those with no network behind
    # them (ADR-690). They take the slots from the first free one on, so that the firmware gives
    # each the same interrupt line at every run. The network card QEMU adds by itself, unless it
    # is told of a network, would take that slot.
    pci_cards = list(getattr(args, "pci_card", None) or [])
    net = getattr(args, "net", None)
    if net:
        backend = net_user()
        if net in NET_PEERS:
            backend = f"stream,id={NET_ID},server=off,addr.type=unix,addr.path={args.net_socket}"
        command += ["-netdev", backend]
        pci_cards.insert(0, f"rtl8139,netdev={NET_ID},mac={NET_ADDRESS}")
    elif pci_cards:
        command += ["-nic", "none"]
    for slot, card in enumerate(pci_cards, start=PCI_FIRST_FREE_SLOT):
        command += ["-device", f"{card},addr={slot},romfile="]

    # The IDE disks (ADR-194, ADR-195): the primary channel's master and its
    # slave, each a copy made for the run, so a run starts from the disk the
    # build made and keeps what it wrote. An ISO boots first whichever is
    # there: a disk whose MBR has no code would otherwise be tried before it.
    # A slave the run only reads (--slave-snapshot) is the build's own, its few
    # writes kept in QEMU's throwaway overlay instead of a copy of all of it; such a
    # slave may be a qcow2 image made outside the build, read in place.
    drive_copy = getattr(args, "drive_copy", None)
    slave_copy = getattr(args, "slave_copy", None)
    if drive_copy:
        command += ["-drive", f"file={drive_copy},format=raw,if=ide,index=0"]
    if slave_copy:
        snapshot = ",snapshot=on" if getattr(args, "slave_snapshot", False) else ""
        command += ["-drive",
                    f"file={slave_copy},format={disk_format(slave_copy)},if=ide,index=1{snapshot}"]
    if (drive_copy or slave_copy) and args.iso:
        command += ["-boot", "d"]

    # A disk boot (ADR-450): the BIOS starts the master's own boot code, as a
    # machine with DOS on its disk starts, and DOS starts the kernel. With
    # --cd-first it starts the CD in the first CD drive before it (ADR-603).
    if getattr(args, "disk_boot", False):
        command += ["-boot", "order=dc" if getattr(args, "cd_first", False) else "c"]
    elif args.iso:
        command += ["-cdrom", args.iso]
    else:
        command += ["-kernel", args.kernel]
        if args.append:
            command += ["-append", args.append]
        if args.initrd:
            command += ["-initrd", args.initrd]

    # The CD drives, on the secondary channel (ADR-459, ADR-468): its master, then its slave,
    # or the slave alone beside a booted ISO, which is in the master's. A disc is read only,
    # so every run shares the build's own; CD_EMPTY is a drive with no disc in it.
    for index, cd in enumerate(getattr(args, "cd", None) or [], 3 if args.iso else 2):
        if cd == CD_EMPTY:
            command += ["-drive", f"if=ide,index={index},media=cdrom"]
        else:
            command += ["-drive", f"file={cd},format=raw,if=ide,index={index},media=cdrom,"
                                  "readonly=on"]

    return command


class Qmp:
    """Just enough of the QEMU Machine Protocol to take a screenshot and inject input."""

    def __init__(self, path, deadline):
        while True:
            try:
                self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.socket.connect(path)
                break
            except OSError:
                self.socket.close()
                if time.monotonic() > deadline:
                    raise
                time.sleep(0.05)
        self.socket.settimeout(max(deadline - time.monotonic(), 0.1))
        self.reader = self.socket.makefile("r", encoding="utf-8")
        self.reply()
        self.execute("qmp_capabilities")

    def reply(self):
        while True:
            message = json.loads(self.reader.readline())
            if "event" not in message:
                return message

    def execute(self, command, arguments=None):
        request = {"execute": command}
        if arguments:
            request["arguments"] = arguments
        self.socket.sendall((json.dumps(request) + "\n").encode("utf-8"))
        reply = self.reply()
        if "error" in reply:
            raise RuntimeError(f"{command}: {reply['error']}")
        return reply

    def close(self):
        self.reader.close()
        self.socket.close()


def save_command(log, command):
    """Write the QEMU command beside the log, as a shell takes it back, so that a
    run, above all a direct one with no image to boot, can be repeated by hand."""
    path = Path(log).with_suffix(".qemu")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(shlex.join(command) + "\n", encoding="utf-8")
    return path


DISK_BLOCK = 4096
QCOW2_MAGIC = b"QFI\xfb"


def disk_format(path):
    """QEMU's format for a disk: qcow2 when the file starts with qcow2's magic, else raw (a
    file not there yet is a raw disk the build will make)."""
    try:
        with open(path, "rb") as reader:
            return "qcow2" if reader.read(4) == QCOW2_MAGIC else "raw"
    except OSError:
        return "raw"


def copy_disk(source, target):
    """Copy a disk for one run writing only its blocks that hold data. A test's
    disk is mostly free space, and a whole copy would write every zero of it
    again for each run; the copy reads back as its source does."""
    zero = bytes(DISK_BLOCK)
    with open(source, "rb") as reader, open(target, "wb") as writer:
        while block := reader.read(DISK_BLOCK):
            if block == zero[: len(block)]:
                writer.seek(len(block), os.SEEK_CUR)
            else:
                writer.write(block)
        # A disk that ends in free space is only as long as its last seek.
        writer.truncate()


def take_screendump(process, qmp_socket, path, deadline):
    """Capture the display once the guest says its frame is ready, then let it go on."""
    qmp = Qmp(qmp_socket, deadline)
    try:
        qmp.execute("screendump", {"filename": str(path)})
    finally:
        qmp.close()
    process.stdin.write(b"\n")
    process.stdin.flush()


def shot_path(directory, stem, name):
    """Where the screendump of a test's shot goes."""
    return Path(directory) / f"{stem}.{name}.ppm"


def clear_shots(directory, stem):
    """Take away the dumps an earlier run of the same test left, and only those."""
    for path in Path(directory).glob(f"{stem}.*.ppm"):
        path.unlink()


class ShotDumper:
    """A screendump at each of SHOTS' shots, over one QMP connection kept for the run."""

    def __init__(self, qmp_socket, directory, stem, deadline):
        self.qmp_socket = qmp_socket
        self.directory = directory
        self.stem = stem
        self.deadline = deadline
        self.qmp = None

    def __call__(self, name):
        if self.qmp is None:
            self.qmp = Qmp(self.qmp_socket, self.deadline)
        self.qmp.execute("screendump", {"filename": str(shot_path(self.directory, self.stem,
                                                                   name))})

    def close(self):
        if self.qmp is not None:
            self.qmp.close()


def key_event(qcode, down):
    return {"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": qcode}}}


def typed_keys(character):
    """The keys that type @p character on the US keyboard, held together, by QEMU qcode."""
    shifted = character.isupper() or character in TYPED_SHIFTED
    key = TYPED_SHIFTED.get(character, character.lower())
    if not (key in TYPED_KEYS or (key.isascii() and key.isalnum())):
        raise ValueError(f"no key types {character!r}")
    return ["shift"] * shifted + [TYPED_KEYS.get(key, key)]


def tap_batches(keys):
    """Batches that press @p keys in order and release them in reverse, as a chord."""
    return ([[key_event(key, True)] for key in keys]
            + [[key_event(key, False)] for key in reversed(keys)])


def button_event(button, down):
    return {"type": "btn", "data": {"down": down, "button": button}}


def motion_events(dx, dy):
    return [{"type": "rel", "data": {"axis": "x", "value": dx}},
            {"type": "rel", "data": {"axis": "y", "value": dy}}]


def wheel_events(notches):
    """One report's turn of the wheel: @p notches, above 0 away from the hand."""
    button = "wheel-up" if notches > 0 else "wheel-down"
    return [button_event(button, True)] * abs(notches)


def raw_report(words):
    """One report of the mouse as a script's counts line gives it, or None for what is none."""
    if len(words) < 2 or any(abs(int(count)) > MOUSE_REPORT_MAX for count in words[:2]):
        return None
    events = motion_events(int(words[0]), int(words[1]))
    rest = words[2:]
    if len(rest) >= 2 and rest[0] in ("press", "release"):
        events.append(button_event(rest[1], rest[0] == "press"))
        rest = rest[2:]
    if len(rest) == 2 and rest[0] == "wheel" and 0 < abs(int(rest[1])) <= MOUSE_REPORT_MAX:
        events += wheel_events(int(rest[1]))
        rest = []
    return None if rest else events


def axis_counts(distance):
    """The counts on one axis, a report each, that take the pointer @p distance pixels."""
    counts = []
    sign = -1 if distance < 0 else 1
    left = abs(distance)
    while left // 2 > POINTER_THRESHOLD:
        count = min(left // 2, MOUSE_REPORT_MAX)
        counts.append(sign * count)
        left -= 2 * count
    while left > 0:
        count = min(left, POINTER_THRESHOLD)
        counts.append(sign * count)
        left -= count
    return counts


def move_reports(dx, dy):
    """The mouse's reports, as (x, y) counts, that take the pointer @p dx, @p dy pixels.

    A long move takes half as many counts, which the pointer's acceleration
    doubles, and an odd pixel a report of its own. It holds while the pointer
    is at the speed it starts with: past a program's SPI_SETMOUSE, only the
    counts themselves say where the pointer goes.
    """
    return list(itertools.zip_longest(axis_counts(dx), axis_counts(dy), fillvalue=0))


def read_input_script(path, media=None):
    """Return one input-send-event batch per script step.

    Each line is a verb and its arguments; '#' starts a comment:
      down QCODE / up QCODE / tap QCODE...   keys, by QEMU qcode; tap presses
                                            them in order and releases them
                                            in reverse, as a chord
      type TEXT                             the text's keys on the US keyboard,
                                            one after the other, without Enter
      move DX DY                            the pointer moved that many pixels,
                                            y down, at the speed it starts with;
                                            after a program sets another, use
                                            counts (move_reports)
      counts DX DY [press|release BUTTON] [wheel N]
                                            one report of the mouse as it is:
                                            its counts, 127 an axis at most,
                                            and a button's change and a turn of
                                            the wheel with them
      press BUTTON / release BUTTON / click BUTTON
      wheel N...                            the wheel turned, a report for each N:
                                            that many notches, away from the hand
                                            when above 0
      wait MS                               a pause before the next step, for
                                            a window to come up that nothing
                                            on the serial line announces
      until TEXT                            a pause until the guest prints TEXT,
                                            after what the step before matched
      cd DRIVE DISC / cd DRIVE eject        the CD drive on the secondary channel's
                                            master (0) or slave (1) given DISC, a
                                            file in @p media, or emptied, as a
                                            person changes a disc
      link down / link up                   the cable of the test's network pulled
                                            out, or put back
    """
    batches = []
    for number, raw in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        words = raw.split("#", 1)[0].split()
        if not words:
            continue
        verb, rest = words[0], words[1:]
        if verb in ("down", "up") and len(rest) == 1:
            batches.append([key_event(rest[0], verb == "down")])
        elif verb == "tap" and rest:
            batches += tap_batches(rest)
        elif verb == "type" and rest:
            for character in raw.split("#", 1)[0].strip()[len(verb):].strip():
                batches += tap_batches(typed_keys(character))
        elif verb == "move" and len(rest) == 2:
            for index, report in enumerate(move_reports(int(rest[0]), int(rest[1]))):
                if index and any(0 < abs(count) <= POINTER_THRESHOLD for count in report):
                    batches.append({"wait": FEW_COUNTS_APART_SECONDS})
                batches.append(motion_events(*report))
        elif verb == "counts" and raw_report(rest) is not None:
            batches.append(raw_report(rest))
        elif verb == "wheel" and rest and all(
                0 < abs(int(notches)) <= MOUSE_REPORT_MAX for notches in rest):
            batches += [wheel_events(int(notches)) for notches in rest]
        elif verb in ("press", "release") and len(rest) == 1:
            batches.append([button_event(rest[0], verb == "press")])
        elif verb == "click" and len(rest) == 1:
            batches += [[button_event(rest[0], True)], [button_event(rest[0], False)]]
        elif verb == "wait" and len(rest) == 1 and rest[0].isdigit():
            batches.append({"wait": int(rest[0]) / 1000})
        elif verb == "until" and rest:
            text = raw.split("#", 1)[0].strip()[len(verb):].strip()
            batches.append({"until": text.encode("utf-8")})
        elif verb == "cd" and len(rest) == 2 and rest[0] in ("0", "1") and (
                rest[1] == "eject" or media is not None):
            disc = None if rest[1] == "eject" else os.path.join(media, rest[1])
            batches.append({"cd": int(rest[0]), "disc": disc})
        elif verb == "link" and rest in (["up"], ["down"]):
            batches.append({"link": rest[0] == "up"})
        else:
            raise ValueError(f"{path}:{number}: cannot read: {raw}")
    return batches


# What QEMU answers to an event between its guest's shutdown and its own end.
GUEST_STOPPED = "VM not running"


def only_releases(step):
    """Whether a script's step lets keys or buttons go, and does nothing else."""
    return isinstance(step, list) and all(
        event["type"] in ("key", "btn") and not event["data"]["down"] for event in step)


def inject_input(process, qmp_socket, batches, deadline, output=None, read_more=None):
    """Send the script once the guest is ready, then tell it the input is complete.

    Each batch is one input-send-event, which QEMU follows with a sync, so a
    mouse step becomes a packet of its own. QEMU's PS/2 device queues only 16
    bytes, and drops what does not fit, so the batches are paced to let a
    guest slowed by a loaded host take each one first. An until step reads
    the guest's output through @p read_more, which gives b"" once the guest
    has ended, until @p output holds its text past what the last one matched;
    QMP is opened only for the first key. The releases a script ends with may
    find QEMU gone, or about to go, when the press before them shut the guest
    down.
    """
    last_press = len(batches)
    while last_press and only_releases(batches[last_press - 1]):
        last_press -= 1
    qmp = None
    seen = len(output()) if output is not None else 0
    try:
        for step, events in enumerate(batches):
            if isinstance(events, dict) and "cd" in events:
                if qmp is None:
                    qmp = Qmp(qmp_socket, deadline)
                drive = f"ide1-cd{events['cd']}"
                if events["disc"] is None:
                    qmp.execute("eject", {"device": drive, "force": True})
                else:
                    qmp.execute("blockdev-change-medium",
                                {"device": drive, "filename": events["disc"], "format": "raw",
                                 "read-only-mode": "read-only"})
                continue
            if isinstance(events, dict) and "link" in events:
                if qmp is None:
                    qmp = Qmp(qmp_socket, deadline)
                qmp.execute("set_link", {"name": NET_ID, "up": events["link"]})
                continue
            if isinstance(events, dict) and "until" in events:
                found = output().find(events["until"], seen)
                while found < 0:
                    if not read_more():
                        raise RuntimeError("the guest ended before it printed "
                                           + events["until"].decode("utf-8", errors="replace"))
                    found = output().find(events["until"], seen)
                seen = found + len(events["until"])
                continue
            if isinstance(events, dict):
                time.sleep(events["wait"])
                continue
            if qmp is None:
                qmp = Qmp(qmp_socket, deadline)
            try:
                qmp.execute("input-send-event", {"events": events})
            except (ConnectionError, RuntimeError, ValueError) as error:
                refused = isinstance(error, RuntimeError) and GUEST_STOPPED not in str(error)
                if step < last_press or refused:
                    raise
                break
            time.sleep(INPUT_PACING_SECONDS)
    finally:
        if qmp is not None:
            qmp.close()
    # The input may have ended the guest already, as a program that quits on
    # a key does, and then nothing is left to read that it is complete.
    try:
        process.stdin.write(b"\n")
        process.stdin.flush()
    except BrokenPipeError:
        pass


def until_line(output, until, prefix=STDOUT_PREFIX):
    """Whether a whole program line holding @p until has been printed."""
    return any(line.startswith(prefix) and until in line
               for line in output.split("\n")[:-1])


def run_guest(command, timeout, screendump=None, qmp_socket=None, input_batches=None,
              input_ready=INPUT_READY_MARKER, until=None, shot_dump=None, end_at=None,
              screendump_at=None):
    """Return (output, timed_out, screendump_error).

    Output is drained on a helper thread so that a guest which never terminates
    still leaves behind everything it managed to print before being killed.
    With @p until, the guest is ended once a whole program line holding it has
    come: what it does after that is not looked at. With @p end_at, it is
    ended once anything it prints holds that text. With @p shot_dump, each
    whole line saying SHOTS took a shot calls it with the shot's name, as the
    line comes. With @p screendump_at, the capture waits for that text instead
    of a ready frame, and the guest is ended with it: what a guest that has
    stopped leaves on its screen.
    """
    capture_at = (screendump_at or FRAME_READY_MARKER).encode()
    deadline = time.monotonic() + timeout
    process = subprocess.Popen(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        stdin=subprocess.PIPE if screendump or input_batches is not None else subprocess.DEVNULL,
    )

    chunks = []
    screendump_errors = []

    def dump_shots(lines):
        for line in lines:
            shot = SHOT_LINE.match(line.decode("utf-8", errors="replace").rstrip("\r"))
            if shot is None:
                continue
            try:
                shot_dump(shot.group(1))
            except (OSError, RuntimeError, ValueError) as error:
                screendump_errors.append(f"shot {shot.group(1)}: screendump failed: {error}")

    def drain():
        captured = False
        injected = False
        partial = b""

        def take(chunk):
            nonlocal partial
            chunks.append(chunk)
            if shot_dump is not None:
                *lines, partial = (partial + chunk).split(b"\n")
                dump_shots(lines)

        # Whether the text that ends the run has come.
        def is_over():
            read = b"".join(chunks)
            return (end_at is not None and end_at.encode() in read) or (
                until is not None and
                until_line(read.decode("utf-8", errors="replace"), until))

        # What an input script waiting for a line reads, on this thread.
        def read_more():
            chunk = process.stdout.read1(4096)
            if chunk:
                take(chunk)
            return chunk

        for chunk in iter(lambda: process.stdout.read1(4096), b""):
            take(chunk)
            if (end_at is not None or b"\n" in chunk) and is_over():
                process.kill()
                break
            if screendump and not captured and capture_at in b"".join(chunks):
                captured = True
                try:
                    take_screendump(process, qmp_socket, screendump, deadline)
                except (OSError, RuntimeError, ValueError) as error:
                    screendump_errors.append(f"screendump failed: {error}")
                if screendump_at is not None:
                    process.kill()
                    break
            if (input_batches is not None and not injected
                    and input_ready.encode() in b"".join(chunks)):
                injected = True
                try:
                    inject_input(process, qmp_socket, input_batches, deadline,
                                 lambda: b"".join(chunks), read_more)
                except (OSError, RuntimeError, ValueError) as error:
                    screendump_errors.append(f"input injection failed: {error}")
                # The script may have read that text itself, and nothing need come after it.
                if is_over():
                    process.kill()
                    break

    reader = threading.Thread(target=drain, daemon=True)
    reader.start()

    timed_out = False
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        timed_out = True
        process.kill()
        process.wait()

    reader.join(timeout=5)
    process.stdout.close()
    if process.stdin:
        # A byte the guest ended too early to read is still buffered here.
        try:
            process.stdin.close()
        except BrokenPipeError:
            pass

    output = b"".join(chunks).decode("utf-8", errors="replace")
    return output, timed_out, screendump_errors


def read_ppm(path):
    """Return (width, height, rgb bytes) of a binary PPM with 8-bit channels."""
    data = Path(path).read_bytes()
    fields = []
    position = 0
    while len(fields) < 4:
        while data[position:position + 1].isspace():
            position += 1
        if data[position:position + 1] == b"#":
            position = data.index(b"\n", position)
            continue
        end = position
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[position:end])
        position = end
    if fields[0] != b"P6" or fields[3] != b"255":
        raise ValueError(f"{path} is not an 8-bit binary PPM")
    width, height = int(fields[1]), int(fields[2])
    pixels = data[position + 1:position + 1 + width * height * 3]
    if len(pixels) != width * height * 3:
        raise ValueError(f"{path} is truncated")
    return width, height, pixels


def write_png(path, width, height, pixels):
    """Write the frame as a PNG, which anything can show, next to the PPM."""
    rows = b"".join(b"\x00" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF))

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                          chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def check_screendump(output, path, golden, hashed=True):
    """Return (failures, summary line) for the captured frame.

    Without @p hashed the guest printed no hash of its own to hold it to.
    """
    failures = []
    # A boot may hash several scenes; the capture is of the one it held.
    ready = FRAME_READY_LINE.search(output)
    reported = None
    for line in FRAME_HASH_LINE.finditer(output):
        if ready is None or line.group(1) == ready.group(1):
            reported = line
            break
    if hashed and not reported:
        return ["no GUI_FRAME_HASH line to compare the screendump with"], None
    if not Path(path).exists():
        return ["no screendump was taken"], None

    width, height, pixels = read_ppm(path)
    write_png(Path(path).with_suffix(".png"), width, height, pixels)
    actual = hashlib.sha256(pixels).hexdigest()
    summary = f"SCREENDUMP: w={width} h={height} sha256={actual}"

    if hashed and (width, height) != (int(reported.group(2)), int(reported.group(3))):
        failures.append(f"screendump is {width}x{height}, the guest drew "
                        f"{reported.group(2)}x{reported.group(3)}")
    if hashed and actual != reported.group(4):
        failures.append("screendump does not match the guest's frame hash")
    # "any" holds the screen to the guest's own hash alone, for a frame no
    # value is pinned for.
    if golden != "any" and actual != golden:
        failures.append(GOLDEN_MISMATCH)

    return failures, summary



PROBE_ORDER = re.compile(r"\|order\|")
PROBE_INDEX = re.compile(r"^([^|]+\|[^|]+\|)[0-9]+\|([SGDRPX]\|)")


def interleave(lines, streams, text=lambda line: line):
    """Put each run of lines the streams match in stream order.

    A run is consecutive lines that each match some stream; within it, the
    first stream's lines come first, then the next stream's, each keeping its
    own order. A line no stream matches stays where it is, and nothing moves
    across it. So only the order the scheduler chose between the streams is
    forgotten, never a stream's own order or a line's place against the rest.
    A line goes to the first stream that matches it.
    """
    if not streams:
        return list(lines)

    def stream_of(line):
        for index, pattern in enumerate(streams):
            if pattern.search(text(line)):
                return index
        return None

    result = []
    run = []
    for line in lines:
        stream = stream_of(line)
        if stream is None:
            result += [entry for _, entry in sorted(run, key=lambda pair: pair[0])]
            run = []
            result.append(line)
        else:
            run.append((stream, line))
    result += [entry for _, entry in sorted(run, key=lambda pair: pair[0])]
    return result


def check_stdout(output, expected_path, skips, prefix=STDOUT_PREFIX, source="program",
                 reference="Windows 95 printed", unindex=False, masks=(), until=None,
                 interleaved=()):
    """Hold the program's output lines to a file of them, in order.

    Each line of the file is "=" and the whole line, "^" and a prefix the line
    has to start with, or "#" and the line's SHA-256, for one whose words are
    not to be repeated. Program lines matching a skip pattern are left out
    before comparing, as the file already left them out, and what a mask's
    pattern matches becomes its text, as it did in the file. Unordered markers
    cannot see a line that repeats one already expected, or one that should
    not be there at all; this can. With @p until, the program's lines end
    before the first that holds it, as the file's did. With @p interleaved,
    both sides go through interleave() first.
    """
    patterns = [re.compile(skip) for skip in skips]
    replacements = [(re.compile(pattern), text) for pattern, text in masks]
    actual = [line[len(prefix):] for line in output.splitlines()
              if line.startswith(prefix)]
    if until is not None:
        ends = [index for index, line in enumerate(actual) if until in line]
        if not ends:
            return [f"{source} output never printed a line holding: {until}"]
        actual = actual[:ends[0]]
    actual = [line for line in actual if not any(p.search(line) for p in patterns)]
    if unindex:
        actual = [PROBE_INDEX.sub(r"\1\2", line) for line in actual
                  if not PROBE_ORDER.search(line)]
    for pattern, text in replacements:
        actual = [pattern.sub(text, line) for line in actual]
    wanted = Path(expected_path).read_text(encoding="latin-1").splitlines()
    streams = [re.compile(pattern) for pattern in interleaved]
    actual = interleave(actual, streams)
    wanted = interleave(wanted, streams, text=lambda line: line[1:])

    for index, line in enumerate(wanted):
        if index >= len(actual):
            return [f"{source} output ended at line {index + 1}, before: {line[1:]}"]
        if line.startswith("^"):
            matched = actual[index].startswith(line[1:])
        elif line.startswith("#"):
            matched = hashlib.sha256(actual[index].encode()).hexdigest() == line[1:]
        else:
            matched = actual[index] == line[1:]
        if not matched:
            return [f"{source} output line {index + 1} is: {actual[index]}",
                    f"where {reference}: {line[1:]}"]

    if len(actual) > len(wanted):
        return [f"{source} output has a line past the reference: {actual[len(wanted)]}"]

    return []


def evaluate(output, timed_out, expect, reject, expect_failure, done_marker,
             allowed_faults=()):
    """Return a list of failure reasons; empty means the test passed.

    A marker named in expect is never also treated as an automatic failure, so
    a test can assert on the very diagnostics that normally end a run. With no
    done marker, as for a run ended at a program line, the guest's own end is
    not looked for. Each of @p allowed_faults lets exactly one USER_EXCEPTION
    line that holds it through, and has to: a fault it does not cover, and
    one that never happened, both fail.
    """
    failures = []

    if timed_out:
        failures.append("HOST_RESULT: TIMEOUT")

    def asserted(marker):
        return any(marker in wanted for wanted in expect)

    for marker in (FAIL_MARKER, PANIC_MARKER, EXCEPTION_MARKER, USER_EXCEPTION_MARKER):
        if marker == USER_EXCEPTION_MARKER and allowed_faults:
            continue
        if marker in output and not asserted(marker) and not expect_failure:
            failures.append(f"guest reported {marker}")

    if allowed_faults:
        faults = [line for line in output.splitlines() if USER_EXCEPTION_MARKER in line]
        for allowed in allowed_faults:
            covered = next((line for line in faults if allowed in line), None)
            if covered is None:
                failures.append(f"missing allowed fault: {allowed}")
            else:
                faults.remove(covered)
        failures += [f"guest reported {fault}" for fault in faults]

    if done_marker is None:
        pass
    elif expect_failure:
        # The guest has to reach a conclusion; it just must not be success.
        if done_marker in output:
            failures.append(f"HOST_RESULT: unexpected {done_marker}")
    elif done_marker not in output:
        failures.append(f"HOST_RESULT: missing {done_marker}")

    for wanted in expect:
        if wanted not in output:
            failures.append(f"missing expected marker: {wanted}")

    for unwanted in reject:
        if unwanted in output:
            failures.append(f"found rejected marker: {unwanted}")

    return failures


def run_boots(args, command):
    """Return (output, timed_out, failures) for the guest booted args.boots times.

    The boots share the --drive copy, so each finds what the one before it
    wrote. Each is held as a run of its own: it has to finish well, with no
    fault and nothing rejected, and to hold the --expect-boot markers given
    its number. The log has each boot's output after a "HOST: boot N" line.
    A boot that runs out of time ends the series.
    """
    output = ""
    failures = []
    timed_out = False
    for boot in range(1, args.boots + 1):
        batches, ready = args.boot_batches.get(boot, (None, INPUT_READY_MARKER))
        end_at = args.boot_done.get(boot)
        text, timed_out, errors = run_guest(command, args.timeout, None,
                                            args.qmp_socket if batches is not None else None,
                                            batches, ready, None, None, end_at)
        output += f"HOST: boot {boot}\n" + text
        wanted = [marker for number, marker in args.expect_boot if number == boot]
        if batches is not None and ready not in text:
            errors.append(f"missing {ready}")
        failures += [f"boot {boot}: {failure}" for failure in
                     errors + evaluate(text, timed_out, wanted, args.reject, args.expect_failure,
                                       end_at or args.done_marker, args.allow_fault)]
        if timed_out:
            break
    failures += [f"--expect-boot names boot {number}, of {args.boots}"
                 for number, _ in args.expect_boot if not 1 <= number <= args.boots]

    return output, timed_out, failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default="qemu-system-i386")
    parser.add_argument("--iso", help="bootable ISO to start through GRUB")
    parser.add_argument("--kernel", help="Multiboot kernel, when booting without GRUB")
    parser.add_argument("--initrd", help="boot module, when booting without GRUB")
    parser.add_argument("--append", help="kernel command line, when booting without GRUB")
    parser.add_argument("--memory", type=int, default=64)
    parser.add_argument("--cpu", help="QEMU CPU model; QEMU's default when absent")
    parser.add_argument("--vga", help="QEMU display card (std, cirrus, none); its default when absent")
    parser.add_argument("--drive", metavar="RAW",
                        help="an IDE disk the guest's primary master serves: a raw image, "
                             "copied beside the log first")
    parser.add_argument("--disk-put", action="append", default=[], metavar="DIR=FOLDER",
                        help="put a folder's files into C:\\FOLDER of the copy of --drive, "
                             "before the guest starts (repeatable), as tools/dos_disk.py's "
                             "--put does when it makes a machine")
    parser.add_argument("--disk-file", action="append", default=[], metavar="PATH=FILE",
                        help="put a file of the host's at C:\\PATH of the copy of --drive, "
                             "its folders made where missing, before the guest starts "
                             "(repeatable): straight from where the build left it")
    parser.add_argument("--slave-drive", metavar="RAW",
                        help="an IDE disk the guest's primary slave serves (ADR-195): a raw "
                             "image, copied beside the log first, as <log>.slave.img")
    parser.add_argument("--slave-snapshot", action="store_true",
                        help="use --slave-drive as it is, not a copy: its writes go to QEMU's "
                             "throwaway overlay and are gone when the run ends, so each boot "
                             "finds the disk the build made; the only way to give a qcow2 "
                             "image as the slave")
    parser.add_argument("--sound", choices=("sb16",),
                        help="a sound card in the machine (ADR-380), its output played to "
                             "nothing")
    parser.add_argument("--fm", action="store_true",
                        help="an FM chip in the machine (ADR-729), QEMU's OPL2 at 388h")
    parser.add_argument("--pci-card", action="append", choices=("rtl8139", "ne2k_pci"),
                        help="put a network card with no network in the machine; repeatable, "
                             "each in the next free PCI slot")
    parser.add_argument("--net", choices=("user", *NET_PEERS),
                        help="an RTL8139 on a network (ADR-693): QEMU's own, which offers an "
                             "address and reaches nothing outside; a peer of the tests that "
                             "sends frames back (tools/net_peer.py); or that one busy, with "
                             "others who talk all the time")
    parser.add_argument("--sound-expect", metavar="TUNE",
                        help="the tune the card must have played (ADR-382): what it played is "
                             "recorded as <log>.wav and held to it")
    parser.add_argument("--boots", type=int, default=1,
                        help="boot the guest this many times on the same --drive, one after "
                             "the other (ADR-194); each boot has to finish well. A single boot "
                             "given --expect-boot, --boot-input or --boot-done is held as such "
                             "a series of one")
    parser.add_argument("--expect-boot", action="append", default=[], nargs=2,
                        metavar=("BOOT", "TEXT"),
                        help="substring that must appear in that boot's output, counted from 1 "
                             "(repeatable)")
    parser.add_argument("--boot-input", action="append", default=[], nargs=3,
                        metavar=("BOOT", "FILE", "READY"),
                        help="input to inject through QMP in that boot once it prints READY "
                             "(repeatable, one a boot)")
    parser.add_argument("--boot-done", action="append", default=[], nargs=2,
                        metavar=("BOOT", "TEXT"),
                        help="end that boot once it prints TEXT, which is then its line for "
                             "having finished well (repeatable, one a boot)")
    parser.add_argument("--cd", action="append", default=[], metavar="ISO",
                        help="a data CD in a CD drive, the secondary channel's master, then "
                             "its slave (the slave alone beside --iso); read only, never "
                             f"copied; {CD_EMPTY} for a drive with no disc (ADR-459, ADR-468)")
    parser.add_argument("--cd-media", metavar="DIR",
                        help="where an input script's cd steps find the discs they name")
    parser.add_argument("--disk-boot", action="store_true",
                        help="boot the --drive disk through the BIOS, with no ISO and no "
                             "kernel of the harness's: the disk's DOS starts the kernel "
                             "(ADR-450)")
    parser.add_argument("--cd-first", action="store_true",
                        help="with --disk-boot, start the first --cd before the disk, as a PC "
                             "whose BIOS looks at the CD-ROM drive first (ADR-603)")
    parser.add_argument("--may-skip-idle", action="store_true",
                        help="nothing outside the guest goes by the host's time: with "
                             "FOREVER95_SKIP_IDLE in the environment, the time the guest only "
                             "waits through is skipped")
    parser.add_argument("--guest-time", action="store_true",
                        help="skip it always: the guest's time goes by the instructions it runs, "
                             "whatever else the host is doing")
    parser.add_argument("--slow-clock", type=int, metavar="TIMES",
                        help="have a kernel whose programs an engine runs count time that many "
                             "times slower (tests/engine/slow_clock.c)")
    parser.add_argument("--rtc", metavar="DATETIME",
                        help="start the guest's clock here, as YYYY-MM-DDTHH:MM:SS")
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--log", required=True, help="where to save the serial log")
    parser.add_argument("--expect", action="append", default=[],
                        help="substring that must appear (repeatable)")
    parser.add_argument("--reject", action="append", default=[],
                        help="substring that must not appear (repeatable)")
    parser.add_argument("--expect-failure", action="store_true",
                        help="the guest must terminate without reporting success")
    parser.add_argument("--screendump", metavar="PPM",
                        help="capture the display here when the guest's frame is ready, "
                             "and hold it to the guest's hash and to --golden")
    parser.add_argument("--screendump-at", metavar="TEXT",
                        help="capture the display once the guest prints this, not at a ready "
                             "frame, end the guest there, and hold the capture to --golden alone")
    parser.add_argument("--golden", help="the SHA-256 the captured frame's pixels must have, "
                                         "or 'any' for only the guest's own hash")
    parser.add_argument("--expect-golden-mismatch", action="store_true",
                        help="pass only when the capture differs from --golden and "
                             "nothing else fails, to show the comparison can fail")
    parser.add_argument("--stdout-exact", metavar="FILE",
                        help="the program's APP_STDOUT lines, in order and nothing else")
    parser.add_argument("--stdout-skip", action="append", default=[], metavar="REGEX",
                        help="program lines that --stdout-exact leaves out (repeatable)")
    parser.add_argument("--stdout-unindex", action="store_true",
                        help="drop probe order lines and message indices before --stdout-exact")
    parser.add_argument("--stdout-until", metavar="TEXT",
                        help="end the run once a program line holds TEXT, and hold "
                             "--stdout-exact only to the lines before it; the guest's "
                             "own end is not looked for")
    parser.add_argument("--stdout-mask", action="append", default=[], nargs=2,
                        metavar=("REGEX", "TEXT"),
                        help="what REGEX matches in a program line becomes TEXT before "
                             "--stdout-exact (repeatable)")
    parser.add_argument("--stdout-interleaved", action="append", default=[], metavar="REGEX",
                        help="a stream of program lines whose runs --stdout-exact compares "
                             "stream by stream, in the order given (repeatable)")
    parser.add_argument("--allow-fault", action="append", default=[], metavar="TEXT",
                        help="let exactly one USER_EXCEPTION line holding TEXT through, "
                             "which must appear (repeatable)")
    parser.add_argument("--input-script", metavar="FILE",
                        help="input to inject through QMP once the guest prints "
                             f"{INPUT_READY_MARKER}")
    parser.add_argument("--input-ready", default=INPUT_READY_MARKER, metavar="LINE",
                        help="what the guest prints when it is ready for the input; "
                             "a kernel without the test controller says it its own way")
    parser.add_argument("--events-exact", metavar="FILE",
                        help="the guest's INPUT_EVENT lines, in order and nothing else")
    parser.add_argument("--shot-dumps", metavar="DIR",
                        help="take a screendump into DIR, as <log's name>.<shot>.ppm, at each "
                             "line saying SHOTS took a shot (ADR-231); FOREVER95_SHOT_DUMPS in "
                             "the environment does the same beside the log")
    parser.add_argument("--done-marker", default=PASS_MARKER,
                        help="what the guest prints when it has finished well; a "
                             "kernel without the test controller has no verdict "
                             "line of its own")
    args = parser.parse_args()

    if args.disk_boot and (args.iso or args.kernel or not args.drive):
        parser.error("--disk-boot needs --drive, and takes no --iso or --kernel")
    if args.cd_first and not (args.disk_boot and args.cd):
        parser.error("--cd-first needs --disk-boot and --cd")
    if (args.disk_put or args.disk_file) and not args.drive:
        parser.error("--disk-put and --disk-file need --drive")
    if len(args.cd) > (1 if args.iso else 2):
        parser.error("--cd takes at most the secondary channel's two drives, the slave alone "
                     "beside --iso")
    if not args.iso and not args.kernel and not args.disk_boot:
        parser.error("one of --iso, --kernel or --disk-boot is required")

    if args.screendump and not args.golden:
        parser.error("--screendump needs --golden")
    if args.screendump_at and not args.screendump:
        parser.error("--screendump-at needs --screendump")

    # A boot that names its own end, as one whose guest never stops by itself, is a series too.
    args.series = args.boots > 1 or bool(args.expect_boot or args.boot_input or args.boot_done)
    if args.boots < 1 or (args.series and (not args.drive or args.screendump or
                                           args.input_script or args.stdout_exact)):
        parser.error("--boots past 1 and each boot's own options need --drive, and take no "
                     "screendump, input or stdout file")
    explicit_dumps = args.shot_dumps is not None
    if not explicit_dumps and os.environ.get("FOREVER95_SHOT_DUMPS"):
        args.shot_dumps = str(Path(args.log).parent)
    if args.shot_dumps and (args.screendump or args.input_script or args.series):
        if explicit_dumps:
            parser.error("--shot-dumps takes no --screendump, --input-script or --boots: "
                         "each needs QMP for itself")
        args.shot_dumps = None
    try:
        args.expect_boot = [(int(number), marker) for number, marker in args.expect_boot]
    except ValueError:
        parser.error("--expect-boot takes a boot's number, then its text")
    done_entries = args.boot_done
    args.boot_batches = {}
    args.boot_done = {}
    try:
        for number, script, ready in args.boot_input:
            args.boot_batches[int(number)] = (read_input_script(script, args.cd_media), ready)
        for number, text in done_entries:
            args.boot_done[int(number)] = text
    except ValueError as error:
        parser.error(f"--boot-input and --boot-done take a boot's number first: {error}")
    except OSError as error:
        parser.error(str(error))

    args.drive_copy = None
    if args.drive:
        args.drive_copy = str(Path(args.log).with_suffix(".img"))
        Path(args.drive_copy).parent.mkdir(parents=True, exist_ok=True)
        copy_disk(args.drive, args.drive_copy)
        try:
            if args.disk_put:
                dos_disk.put_into(args.drive_copy, args.disk_put)
            if args.disk_file:
                dos_disk.put_files_into(args.drive_copy, args.disk_file)
        except (dos_disk.DiskError, OSError) as error:
            parser.error(f"putting files on the disk: {error}")
    if args.slave_snapshot and not args.slave_drive:
        parser.error("--slave-snapshot needs --slave-drive")
    if args.slave_drive and not args.slave_snapshot and disk_format(args.slave_drive) == "qcow2":
        parser.error(f"--slave-drive {args.slave_drive} is a qcow2 image, which a run never "
                     "copies: give --slave-snapshot")
    args.slave_copy = None
    if args.slave_drive and args.slave_snapshot:
        args.slave_copy = args.slave_drive
    elif args.slave_drive:
        args.slave_copy = str(Path(args.log).with_suffix(".slave.img"))
        Path(args.slave_copy).parent.mkdir(parents=True, exist_ok=True)
        copy_disk(args.slave_drive, args.slave_copy)

    args.sound_wav = None
    if args.sound_expect:
        if not (args.sound or args.fm) or args.boots > 1:
            parser.error("--sound-expect needs --sound or --fm, and one boot")
        try:
            args.sound_tune = sound_check.read_tune(args.sound_expect)
        except (OSError, sound_check.TuneError) as error:
            parser.error(str(error))
        args.sound_wav = str(Path(args.log).with_suffix(".wav"))
        Path(args.sound_wav).parent.mkdir(parents=True, exist_ok=True)
        Path(args.sound_wav).unlink(missing_ok=True)

    input_batches = None
    if args.input_script:
        try:
            input_batches = read_input_script(args.input_script, args.cd_media)
        except (OSError, ValueError) as error:
            parser.error(str(error))

    socket_dir = None
    args.qmp_socket = None
    needs_qmp = bool(args.screendump or input_batches is not None or args.shot_dumps or
                     args.boot_batches)
    if needs_qmp or args.net in NET_PEERS:
        # A Unix socket path is short, which a build tree's path may not be.
        socket_dir = tempfile.mkdtemp(prefix="f95-qmp-")
    if needs_qmp:
        args.qmp_socket = os.path.join(socket_dir, "qmp.sock")
    # The peer listens before QEMU starts, which connects to it once a boot.
    peer = None
    if args.net in NET_PEERS:
        args.net_socket = os.path.join(socket_dir, "net.sock")
        peer = net_peer.Peer(args.net_socket, busy=args.net == "busy")
    if args.screendump:
        screendump = Path(args.screendump)
        screendump.parent.mkdir(parents=True, exist_ok=True)
        screendump.unlink(missing_ok=True)

    shot_dumper = None
    if args.shot_dumps:
        Path(args.shot_dumps).mkdir(parents=True, exist_ok=True)
        stem = Path(args.log).stem
        clear_shots(args.shot_dumps, stem)
        shot_dumper = ShotDumper(args.qmp_socket, args.shot_dumps, stem,
                                 time.monotonic() + args.timeout)

    command = build_command(args)
    save_command(args.log, command)
    try:
        if not args.series:
            output, timed_out, failures = run_guest(command, args.timeout, args.screendump,
                                                    args.qmp_socket, input_batches,
                                                    args.input_ready, args.stdout_until,
                                                    shot_dumper,
                                                    screendump_at=args.screendump_at)
        else:
            output, timed_out, failures = run_boots(args, command)
    finally:
        peer_summary = peer.close() if peer is not None else None
        if shot_dumper is not None:
            shot_dumper.close()
        if socket_dir:
            for name in os.listdir(socket_dir):
                os.unlink(os.path.join(socket_dir, name))
            os.rmdir(socket_dir)

    if args.screendump:
        capture_at = args.screendump_at or FRAME_READY_MARKER
        if capture_at not in output:
            failures.append(f"missing {capture_at}")
        elif not failures:
            try:
                frame_failures, summary = check_screendump(output, args.screendump, args.golden,
                                                           not args.screendump_at)
            except ValueError as error:
                frame_failures, summary = [str(error)], None
            failures += frame_failures
            if summary:
                # A guest ended at a text may have left its line open.
                output += ("" if output.endswith("\n") else "\n") + summary + "\n"

    if peer_summary:
        output += peer_summary + "\n"

    if args.sound_wav:
        try:
            sound_failures, summary = sound_check.check(args.sound_expect, args.sound_wav)
        except (OSError, sound_check.TuneError) as error:
            sound_failures, summary = [f"the recording: {error}"], None
        failures += sound_failures
        if summary:
            output += summary + "\n"

    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.write_text(output, encoding="utf-8")

    if not args.series:
        failures += evaluate(output, timed_out, args.expect, args.reject, args.expect_failure,
                             None if args.stdout_until else args.done_marker, args.allow_fault)
    else:
        # Each boot was held as it ended; what is expected may be in any of them.
        failures += [f"missing expected marker: {wanted}" for wanted in args.expect
                     if wanted not in output]

    if args.stdout_exact:
        failures += check_stdout(output, args.stdout_exact, args.stdout_skip,
                                 unindex=args.stdout_unindex, masks=args.stdout_mask,
                                 until=args.stdout_until, interleaved=args.stdout_interleaved)

    if input_batches is not None and args.input_ready not in output:
        failures.append(f"missing {args.input_ready}")

    if args.events_exact:
        failures += check_stdout(output, args.events_exact, [], EVENT_PREFIX, "input event",
                                 "the expected file has")

    if args.expect_golden_mismatch:
        if failures == [GOLDEN_MISMATCH]:
            return 0
        failures.append("expected the screendump to differ from the golden hash, and only that")

    if not failures:
        return 0

    print("command: " + " ".join(command), file=sys.stderr)
    for failure in failures:
        print(f"FAILED: {failure}", file=sys.stderr)
    print(f"--- serial log ({log_path}) ---", file=sys.stderr)
    print(output, file=sys.stderr)

    return 1


if __name__ == "__main__":
    sys.exit(main())
