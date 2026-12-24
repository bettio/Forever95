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

A tune that names silences (ADR-370) is held but for these: as long as they
like between two notes, so many inside them, and no frame lost by any.

A tune that is heard (ADR-729) is held by its pitches, their order and their
lengths: a recording that is late or early by less than the slack passes, and
one with another pitch, a pitch out of tune, an octave too low, one too many
or too few, a part too long, too short, missing or before its turn, sound in a
silence or after the end is refused.

  test_sound_check.py TOOLS_DIR
"""
import importlib.util
import math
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


PAUSED = MONO.replace("note 900", "pause\nnote 900") + "stalls 1\n"


HEARD = """# what an FM chip is heard to play
rate 44100
only 300 440
only 300 554.4
quiet 260
heard 300 440 659.3
"""


def tones(*parts):
    """A recording of parts, each its milliseconds and its pure tones, pitch and loudness."""
    samples = []
    for milliseconds, chord in parts:
        for index in range(44100 * milliseconds // 1000):
            value = int(sum(loud * math.sin(2 * math.pi * pitch * index / 44100)
                            for pitch, loud in chord))
            samples += [value, value]
    return samples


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

        # Silences that a tune names, of any length: between its notes and, so many, inside them.
        paused = path("paused.txt", PAUSED)
        whole = [played[:1600], played[1600:]]
        check("a tune with a pause, played on", played, None, tune_path=paused)
        check("with its pause", whole[0] + [0] * 5000 + whole[1], None, tune_path=paused)
        check("with its pause and a stall", played[:900] + [0] * 64 + played[900:1600] +
              [0] * 10 + whole[1], None, tune_path=paused)
        check("with two stalls", played[:900] + [0] * 64 + played[900:2000] + [0] * 64 +
              played[2000:], "frame 1000", tune_path=paused)
        check("with a frame lost in its pause", whole[0] + [0] * 50 + whole[1][2:], "frame 800",
              tune_path=paused)
        check("with a frame lost in a stall", played[:900] + [0] * 64 + played[902:], "frame 450",
              tune_path=paused)
        check("with a frame twice", played[:900] + played[898:], "frame 450", tune_path=paused)
        check("with its end cut", whole[0] + [0] * 64 + whole[1][:600],
              "the recording ends at frame 1100", tune_path=paused)
        try:
            sound_check.section(sound_check.read_tune(paused))
            failures.append("a section of a tune with silences: made")
        except sound_check.TuneError:
            pass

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

        # What is heard: pure tones where only they may be, others beside them where not.
        heard_path = path("heard.txt", HEARD)
        low, high, top, brass = (440, 9000), (554.4, 9000), (659.3, 9000), (1318.6, 6000)
        first, second, rest, last = (300, [low]), (300, [high]), (260, []), (300, [low, top, brass])

        def hear(what, words, *parts):
            check(what, tones((90, []), *parts, (200, [])), words, rate=44100,
                  tune_path=heard_path)

        hear("parts as heard", None, first, second, rest, last)
        hear("parts a little late and early", None, (360, [low]), (230, [high]), (330, []), last)
        hear("another pitch", "part 1, only 440: ", (300, [(494, 9000)]), second, rest, last)
        hear("another pitch between two", "where 740 Hz is the loudest", first,
             (300, [(740, 9000)]), rest, last)
        hear("a pitch out of tune", "part 4, heard 440 659.3: 440 Hz is heard 50 cents off",
             first, second, rest, (300, [(452.9, 9000), top]))
        hear("a note an octave too low", "part 4, heard 440 659.3: is the overtone of a note at",
             first, second, rest, (300, [(220, 6000), low, top]))
        hear("another tone in a pure part", "part 1, only 440: is", (300, [low, brass]), second,
             rest, last)
        hear("a chord with a pitch missing", "part 4, heard 440 659.3: ", first, second, rest,
             (300, [low, brass]))
        hear("a part too long", "part 2, only 554.4: lasts", first, (480, [high]), rest, last)
        hear("a part too short", "part 2, only 554.4: lasts", first, (140, [high]), rest, last)
        hear("a part missing", "part 2, only 554.4: lasts", first, rest, last)
        hear("parts the other way round", "part 1, only 440: lasts", second, first, rest, last)
        hear("sound in a silence", "part 3, quiet: ", first, second,
             (260, [(300, 900)]), last)
        hear("sound after the end", "goes on after the tune", first, second, rest, last,
             (100, []), (300, [low]))
        check("nothing to hear", silence, "silent", rate=44100, tune_path=heard_path)
        check("heard at another rate", played, "not 2 at the tune's 44100", tune_path=heard_path)
        heard = sound_check.read_tune(heard_path)
        for what, function in (("a section", sound_check.section), ("a WAV", sound_check.wav)):
            try:
                function(heard)
                failures.append(f"{what} of a tune that is heard: made")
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
                ("twenty notes", MONO + "note 10 1\n" * 17, "20 notes"),
                ("a pause before every note", "pause\n" + MONO, "is not a tune's line"),
                ("a pause of a length", MONO + "pause 10\n", "is not a tune's line"),
                ("a heard tune with no rate", HEARD.replace("rate 44100\n", ""), "None Hz"),
                ("a silence with a pitch", HEARD.replace("quiet 260", "quiet 260 440"),
                 "is not a line of a tune that is heard"),
                ("a tone with no pitch", HEARD.replace("only 300 440", "only 300"),
                 "is not a line of a tune that is heard"),
                ("a part too short to be sure of", HEARD.replace("quiet 260", "quiet 100"),
                 "is not a line of a tune that is heard"),
                ("a note among what is heard", HEARD + "note 10 1\n",
                 "is not a line of a tune that is heard"),
                ("a word for a pitch", HEARD + "only 300 x\n", "is not all numbers")):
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
