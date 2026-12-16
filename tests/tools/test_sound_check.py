#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/sound_check.py, held on tunes and recordings of my own (ADR-382).

A recording that holds the tune passes, wherever in it the tune starts; one
with a gap in the tune, a stretch of it played twice, its end cut off, sound
after it, another rate, one channel, or nothing at all is refused for that
reason. A tune's section is laid out as the player reads it, and a tune file
the player could not play is refused.

  test_sound_check.py TOOLS_DIR
"""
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


MONO = """# a test's tune
rate 22050
channels 1
format s16
amplitude 12000
note 800 101920470
note 900 128411750   # E5
note 700 152708176
"""

STEREO = """rate 11025
channels 2
format u8
amplitude 12000
note 500 152708156 228803718
note 400 192400238 288274621
"""


def wav(samples, rate=22050, channels=2):
    data = struct.pack(f"<{len(samples)}h", *samples)
    return (b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVE" + b"fmt " +
            struct.pack("<IHHIIHH", 16, 1, channels, rate, rate * channels * 2, channels * 2, 16) +
            b"data" + struct.pack("<I", len(data)) + data)


def main():
    sound_check = load(sys.argv[1], "sound_check")
    failures = []

    with tempfile.TemporaryDirectory() as directory:
        def path(name, content):
            name = os.path.join(directory, name)
            with open(name, "wb" if isinstance(content, bytes) else "w") as stream:
                stream.write(content)
            return name

        mono = path("mono.txt", MONO)
        stereo = path("stereo.txt", STEREO)
        tune = sound_check.read_tune(mono)
        played = sound_check.played(tune)
        if len(played) != 2 * 2400 or played[0] != -12000 or played[0] != played[1]:
            failures.append(f"a mono tune's recording starts {played[:4]}, {len(played)} samples")

        def check(what, samples, words, rate=22050, channels=2, tune_path=mono):
            failed, summary = sound_check.check(tune_path, path("rec.wav", wav(samples, rate,
                                                                               channels)))
            if words is None and failed:
                failures.append(f"{what}: refused: {failed}")
            elif words is not None and not any(words in failure for failure in failed):
                failures.append(f"{what}: {failed or 'passed'}")
            if words is None and (summary is None or "as played" not in summary):
                failures.append(f"{what}: says {summary}")

        silence = [0] * 600
        check("the tune as played", played, None)
        check("after silence and before more", silence + played + silence, None)
        check("a gap", played[:1000] + [0] * 64 + played[1000:], "frame 500")
        check("a stretch twice", played[:2000] + played[1200:2000] + played[2000:], "frame 1000")
        check("its end cut", played[:3000], "the recording ends at frame 1500")
        check("sound after it", played + played[:200], "goes on after the tune")
        check("another rate", played, "not 2 at the tune's 22050", rate=11025)
        check("one channel", played[::2], "the recording is 1 channels", channels=1)
        check("nothing", silence, "silent")

        u8 = sound_check.read_tune(stereo)
        played_u8 = sound_check.played(u8)
        # Both channels start at phase 0; from the second frame on each follows its own note.
        if len(played_u8) != 2 * 900 or played_u8[2] == played_u8[3]:
            failures.append(f"a stereo tune's channels are not its own: {played_u8[:6]}")
        if any(sample % 256 for sample in played_u8):
            failures.append("an 8-bit tune's samples are not widened as the driver widens them")
        check("an 8-bit stereo tune", silence + played_u8, None, rate=11025, tune_path=stereo)

        # A WAV a program plays: the tune's own format, read back as the samples it played.
        for what, held, rate, channels, width in (("mono 16-bit", tune, 22050, 1, 2),
                                                  ("stereo 8-bit", u8, 11025, 2, 1)):
            fmt, samples = sound_check.read_wav(path("tune.wav", sound_check.wav(held)))
            frames = [value for frame in sound_check.frames_of(held) for value in frame]
            if fmt != (1, channels, rate, rate * channels * width, channels * width, 8 * width):
                failures.append(f"a {what} WAV's format {fmt}")
            if width == 2 and samples != frames:
                failures.append(f"a {what} WAV's samples are not the tune's")
            if width == 1 and len(samples) != len(frames) // 2:
                failures.append(f"a {what} WAV holds {len(samples) * 2} bytes, not {len(frames)}")

        # A WAV file's sound in a tune's place: held from its first sample that is not 0,
        # however many zeros it starts with, and refused with a gap as a tune is.
        sound_path = path("sound.wav", wav([0, 0, 0] + played[::2] + [0], channels=1))
        sound = sound_check.read_tune(sound_path)
        if sound.rate != 22050 or sound.channels != 1 or sound.frames() != 2400 + 4:
            failures.append(f"a WAV file read as {sound.rate} Hz, {sound.channels} channels, "
                            f"{sound.frames()} frames")
        check("a WAV file's sound", silence + played + silence, None, tune_path=sound_path)
        check("a WAV file's sound with a gap", played[:1000] + [0] * 64 + played[1000:],
              "frame 503", tune_path=sound_path)
        check("a WAV file's sound cut", played[:3000], "the recording ends at frame 1503",
              tune_path=sound_path)
        for what, function in (("a section", sound_check.section), ("a WAV", sound_check.wav)):
            try:
                function(sound)
                failures.append(f"{what} of a WAV file's sound: made")
            except sound_check.TuneError:
                pass

        data = sound_check.section(tune)
        if len(data) != sound_check.SECTION_SIZE:
            failures.append(f"a section of {len(data)} bytes")
        if struct.unpack_from("<4sIIIII", data) != (b"TUNE", 22050, 1, 1, 12000, 3):
            failures.append(f"a section's header {struct.unpack_from('<4sIIIII', data)}")
        if struct.unpack_from("<III", data, 24 + 12) != (900, 128411750, 128411750):
            failures.append("a mono note's steps are not its own for both channels")
        if struct.unpack_from("<III", sound_check.section(u8), 24) != (500, 152708156, 228803718):
            failures.append("a stereo note's steps are not its own")

        for what, text, words in (
                ("no rate", MONO.replace("rate 22050\n", ""), "no rate"),
                ("three channels", MONO.replace("channels 1", "channels 3"), "3 channels"),
                ("a float format", MONO.replace("format s16", "format f32"), "not u8 or s16"),
                ("no amplitude", MONO.replace("amplitude 12000", "amplitude 0"), "amplitude 0"),
                ("a note short of a step", STEREO.replace(" 228803718", ""), "a step for each"),
                ("a line of another kind", MONO + "tempo 120\n", "is not a tune's line"),
                ("a word for a number", MONO + "note 10 x\n", "not a number"),
                ("a rate sDDF does not name", MONO.replace("22050", "22000"), "22000 Hz"),
                ("twenty notes", MONO + "note 10 1\n" * 17, "20 notes")):
            try:
                sound_check.read_tune(path("bad.txt", text))
                failures.append(f"{what}: accepted")
            except sound_check.TuneError as error:
                if words not in str(error):
                    failures.append(f"{what}: refused as {error}")

    for failure in failures:
        print(f"sound_check: FAIL {failure}")
    print("sound_check: FAIL" if failures else "sound_check: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
