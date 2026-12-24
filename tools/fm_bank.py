#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make one table of Freedoom's FM instruments for WINMM.DLL's synthesizer.

  fm_bank.py RECORD OUTPUT

RECORD is third_party/freedoom-genmidi/SOURCE.txt; every file it pins is held to
its hash. OUTPUT is a C header with the array fm_bank: 175 records of 36 bytes,
as programs/winmm/fm_synth.h describes them, which is also how Doom's GENMIDI
lump keeps them, but for their pitches: MIDI's keys here, DMX's notes there.
Freedoom's config.py, which says what each instrument is made of, is read as
text and never run. OUTPUT is written only when it changes.
"""
import ast
import os
import struct
import sys

sys.dont_write_bytecode = True

import third_party  # noqa: E402

INSTRUMENTS = 175
FIRST_DRUM_KEY = 35
CABASA = 69
MARACAS = 70
FIXED_PITCH = 1
TWO_VOICES = 4
NO_DETUNE = 128
# DMX, the player these instruments are made for, counts its notes from MIDI's key 12, so nearly
# every instrument goes down by 12 there; and it plays a fixed note as it is, whatever its offsets.
FIRST_KEY = 12
SBI_MARK = b"SBI\x1a"
SBI_REGISTERS = 36

# config.py's names for notes: an octave's O0 to O5, or On1 to On5 below them, and a step's.
OCTAVES = {"On5": 0, "On4": 12, "On3": 24, "On2": 36, "On1": 48,
           "O0": 60, "O1": 72, "O2": 84, "O3": 96, "O4": 108, "O5": 120}
STEPS = {"C": 0, "Cs": 1, "Db": 1, "D": 2, "Ds": 3, "Eb": 3, "E": 4, "F": 5, "Fs": 6, "Gb": 6,
         "G": 7, "Gs": 8, "Ab": 8, "A": 9, "As": 10, "Bb": 10, "B": 11}


class BankError(Exception):
    """An instrument written in a way this tool does not know."""


def value(node):
    """A plain value of config.py's: a number, a file's name, or a note."""
    if isinstance(node, ast.Attribute):
        return OCTAVES[node.value.id] + STEPS[node.attr]
    return ast.literal_eval(node)


def voice(sbi, name, offset):
    """
    One voice's 16 bytes from an .sbi file's registers, modulator and carrier in
    turn. What each file says of an OPL3's sides is left out: a channel's pan
    decides them.
    """
    if sbi[:4] != SBI_MARK or len(sbi) < SBI_REGISTERS + 11:
        raise BankError(f"{name} is no .sbi file")
    tremolo_m, tremolo_c, level_m, level_c, attack_m, attack_c, sustain_m, sustain_c, wave_m, \
        wave_c, feedback = sbi[SBI_REGISTERS:SBI_REGISTERS + 11]
    return struct.pack("<14Bh", tremolo_m, attack_m, sustain_m, wave_m, level_m & 0xC0,
                       level_m & 0x3F, feedback & 0x0F, tremolo_c, attack_c, sustain_c, wave_c,
                       level_c & 0xC0, level_c & 0x3F, 0, offset)


def instrument(node, read):
    """One record from config.py's Instrument(file1, [file2,] ...), or None for a NullInstrument."""
    if isinstance(node, ast.Name) and node.id == "NullInstrument":
        return None
    if not isinstance(node, ast.Call) or node.func.id != "Instrument":
        raise BankError(f"config.py, line {node.lineno}: not an instrument")
    files = [value(argument) for argument in node.args]
    said = {keyword.arg: value(keyword.value) for keyword in node.keywords}
    files += [said.pop("file2")] if "file2" in said else []
    note = said.pop("note", None)
    detune = NO_DETUNE + said.pop("tune", 0)
    offsets = [said.pop("off1", 0), said.pop("off2", 0)]
    if said or not 1 <= len(files) <= 2:
        raise BankError(f"config.py, line {node.lineno}: {', '.join(said) or 'its files'}")

    flags = (FIXED_PITCH if note is not None else 0) | (TWO_VOICES if len(files) == 2 else 0)
    record = struct.pack("<HBB", flags, detune, 0 if note is None else FIRST_KEY + note)
    for name, offset in zip(files, offsets):
        record += voice(read(f"instruments/{name}"), name,
                        FIRST_KEY + offset if note is None else 0)
    return record.ljust(36, b"\0")


def bank(record):
    """The whole table, from the files RECORD pins."""
    pins = third_party.read_record(record)
    lists = {}
    for node in ast.parse(third_party.check(record, pins, "config.py").decode("utf-8")).body:
        if isinstance(node, ast.Assign):
            lists[node.targets[0].id] = node.value.elts
    records = [instrument(node, lambda name: third_party.check(record, pins, name))
               for node in lists["INSTRUMENTS"] + lists["PERCUSSION"]]
    if len(records) != INSTRUMENTS:
        raise BankError(f"config.py has {len(records)} instruments")

    # The drum Freedoom leaves out sounds as its neighbour.
    first_drum = len(lists["INSTRUMENTS"])
    records[first_drum + CABASA - FIRST_DRUM_KEY] = records[first_drum + MARACAS - FIRST_DRUM_KEY]
    if None in records:
        raise BankError(f"config.py leaves out instrument {records.index(None)}")
    return b"".join(records)


def header(data):
    lines = ["/* Made by tools/fm_bank.py from third_party/freedoom-genmidi. */", "",
             "static const unsigned char fm_bank[%d] = {" % len(data)]
    for at in range(0, len(data), 12):
        lines.append("    " + ", ".join("0x%02X" % byte for byte in data[at:at + 12]) + ",")
    return "\n".join(lines + ["};", ""])


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    record, output = sys.argv[1:]
    try:
        text = header(bank(record))
    except (BankError, third_party.PinError) as error:
        sys.exit(f"fm_bank: {error}")
    if os.path.exists(output):
        with open(output, encoding="ascii") as file:
            if file.read() == text:
                return
    os.makedirs(os.path.dirname(os.path.abspath(output)), exist_ok=True)
    with open(output, "w", encoding="ascii") as file:
        file.write(text)


if __name__ == "__main__":
    main()
