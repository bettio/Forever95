#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/make_sounds.py, held to the bytes of our Glass scheme (ADR-393).

Each of the seven files is a WAV file of signed 16-bit mono at 22050 Hz, as
long as its event's motif, and its SHA-256 is the one tests/sound/glass.sha256
pins: the files are made at every build, so a host whose arithmetic gave
other bytes would be caught here, as would a change to the synthesis.

  test_make_sounds.py TOOLS_DIR PINS
"""

import hashlib
import importlib.util
import os
import struct
import sys
import tempfile

sys.dont_write_bytecode = True


def load(directory, name):
    sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    make_sounds = load(sys.argv[1], "make_sounds")
    pins = {}
    for line in open(sys.argv[2]):
        if line.strip():
            digest, name = line.split()
            pins[name] = digest
    failures = []

    with tempfile.TemporaryDirectory() as directory:
        sys.argv = [sys.argv[0], directory]
        if make_sounds.main() != 0:
            failures.append("the tool failed")
        made = sorted(os.listdir(directory))
        wanted = sorted("GLASS_%s.WAV" % event for event in make_sounds.EVENTS)
        if made != wanted or sorted(pins) != wanted:
            failures.append(f"files {made}, pins {sorted(pins)}, not {wanted}")
        for name in made:
            data = open(os.path.join(directory, name), "rb").read()
            event = name[len("GLASS_"):-len(".WAV")]
            frames = make_sounds.MOTIFS[event][0] * 22050 // 1000
            fmt = struct.unpack_from("<4sI4s4sIHHIIHH4sI", data)
            if fmt != (b"RIFF", len(data) - 8, b"WAVE", b"fmt ", 16, 1, 1, 22050, 44100, 2, 16,
                       b"data", 2 * frames):
                failures.append(f"{name}: a header of {fmt}")
            digest = hashlib.sha256(data).hexdigest()
            if digest != pins.get(name):
                failures.append(f"{name}: SHA-256 {digest}, not {pins.get(name)}")

    for failure in failures:
        print(f"make_sounds: FAIL {failure}")
    print("make_sounds: FAIL" if failures else "make_sounds: PASS")


if __name__ == "__main__":
    main()
