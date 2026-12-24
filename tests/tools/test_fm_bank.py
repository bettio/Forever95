#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/fm_bank.py, on instruments of my own and on Freedoom's (ADR-730).

A configuration of mine, its instrument files pinned as Freedoom's are, comes
back as the records it says: one voice or two, each with its file's registers
in the order the synthesizer reads and its own steps, a detune, a drum's one
pitch by name, and the drum it leaves out as its neighbour. The steps are from
the key itself, an octave above what the configuration says, and a fixed note's
are left out. So are the sides an OPL3 would play a file on. One instrument too
few, one left out, one written another way, a file that is no .sbi file or not
the one pinned are refused. The header is written once, and not again when
nothing changed.

The committed instruments make the bank they always made, in which a piano, a
violin and a flute play the key itself.

  test_fm_bank.py TOOLS_DIR RECORD
"""
import hashlib
import importlib.util
import os
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True

FREEDOOM_SHA256 = "9d88a593b16520d033b97e12d5d007576c51410c29cef53badd91194e671d004"

failures = []


def load(directory, name):
    sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check(name, condition):
    if not condition:
        failures.append(name)
    print(f"{name} {'ok' if condition else 'FAIL'}")


def sbi(first):
    """An instrument file whose registers count up from FIRST, all of them told apart."""
    return b"SBI\x1a" + b"a name".ljust(32, b"\0") + bytes(range(first, first + 11)) + bytes(5)


def voice(first, steps):
    """What the synthesizer reads for sbi(first), registers 20h to C0h by operator."""
    at = {name: first + index for index, name in enumerate(
        ("20m", "20c", "40m", "40c", "60m", "60c", "80m", "80c", "E0m", "E0c", "C0"))}
    return (bytes([at["20m"], at["60m"], at["80m"], at["E0m"], at["40m"] & 0xC0, at["40m"] & 0x3F,
                   at["C0"] & 0x0F, at["20c"], at["60c"], at["80c"], at["E0c"], at["40c"] & 0xC0,
                   at["40c"] & 0x3F, 0]) + steps.to_bytes(2, "little", signed=True))


def folder(directory, files, spoil=None):
    """A third_party folder that holds FILES, each pinned; SPOIL's content is another's then."""
    record = []
    for name, content in files.items():
        path = Path(directory, name)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content if name != spoil else content + b" ")
        record.append(f"sha256 {hashlib.sha256(content).hexdigest()} {name}")
    Path(directory, "SOURCE.txt").write_text("Mine\n\n" + "\n".join(record) + "\n")
    return str(Path(directory, "SOURCE.txt"))


def configuration(first, melodic=128, drum="Instrument('b.sbi', note=On1.As, off1=-7)",
                  cabasa="NullInstrument"):
    drums = [drum] * 47
    drums[69 - 35] = cabasa
    drums[70 - 35] = "Instrument('c.sbi')"
    return ("INSTRUMENTS = [" + ",".join([first] + ["Instrument('a.sbi')"] * (melodic - 1)) + "]\n"
            "PERCUSSION = [" + ",".join(drums) + "]\n").encode()


def main():
    fm_bank = load(sys.argv[1], "fm_bank")
    third_party = sys.modules["third_party"]
    mine = {"instruments/a.sbi": sbi(0x10), "instruments/b.sbi": sbi(0x75),
            "instruments/c.sbi": sbi(0xC5), "instruments/bad.sbi": b"SBN\x1a" + sbi(0)[4:]}

    def bank(first, spoil=None, **others):
        with tempfile.TemporaryDirectory() as directory:
            return fm_bank.bank(folder(directory, {
                "config.py": configuration(first, **others), **mine}, spoil))

    def refused(name, words, *arguments, **others):
        try:
            bank(*arguments, **others)
        except (fm_bank.BankError, third_party.PinError) as error:
            check(name, words in str(error))
            return
        check(name, False)

    two = "Instrument('a.sbi', 'b.sbi', off1=-12, off2=+6, tune=-3)"
    made = bank(two)
    check("a record for each instrument", len(made) == 175 * 36)
    check("two voices, their steps and the second's detune",
          made[:36] == bytes([4, 0, 125, 0]) + voice(0x10, 0) + voice(0x75, 18))
    check("the second file by its name",
          bank("Instrument('a.sbi', file2='b.sbi', off1=-12, off2=+6, tune=-3)") == made)
    check("one voice, nothing for the second",
          made[36:72] == bytes([0, 0, 128, 0]) + voice(0x10, 12) + bytes(16))
    check("a drum's one pitch, whatever its steps", made[128 * 36:129 * 36] ==
          bytes([1, 0, 128, 70]) + voice(0x75, 0) + bytes(16))
    check("a drum left out sounds as its neighbour",
          made[(128 + 34) * 36:(128 + 35) * 36] == made[(128 + 35) * 36:(128 + 36) * 36] ==
          bytes([0, 0, 128, 0]) + voice(0xC5, 12) + bytes(16))

    refused("an instrument too few", "174 instruments", two, melodic=127)
    refused("another one left out", "leaves out instrument 0", "NullInstrument")
    refused("another drum left out", "leaves out instrument 128", two, drum="NullInstrument")
    refused("a word it does not know", "volume", "Instrument('a.sbi', volume=3)")
    refused("three files", "line 1", "Instrument('a.sbi', 'b.sbi', 'c.sbi')")
    refused("another kind of entry", "not an instrument", "Sample('a.sbi')")
    refused("a file that is no .sbi file", "no .sbi file", "Instrument('bad.sbi')")
    refused("a file that is not the one pinned", "instruments/a.sbi", two,
            spoil="instruments/a.sbi")

    freedoom = fm_bank.bank(sys.argv[2])
    for name, program in (("piano", 0), ("violin", 40), ("flute", 73)):
        check(f"Freedoom's {name} plays the key itself",
              freedoom[program * 36 + 18:program * 36 + 20] == bytes(2))

    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory, "made", "fm_bank.h")
        sys.argv[1:] = [sys.argv[2], str(output)]
        fm_bank.main()
        text = output.read_text()
        check("Freedoom's instruments as ever",
              hashlib.sha256(text.encode()).hexdigest() == FREEDOOM_SHA256)
        os.utime(output, (1, 1))
        fm_bank.main()
        check("written once", output.stat().st_mtime == 1)
        output.write_text(text + " ")
        fm_bank.main()
        check("written again when it is another", output.read_text() == text)

    print("fm_bank: FAIL" if failures else "fm_bank: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
