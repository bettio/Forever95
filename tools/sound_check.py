# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""A test's tune, and whether a recording holds it (ADR-382).

A tune is a text file: its rate, channels, format and amplitude, and its
notes, each a number of frames and, for each channel, the step a 32-bit
phase takes at each frame. Every number is an integer, so the component that
plays it and this tool make the same samples: each is a triangle wave read
from the top of its phase, which starts at 0 and runs on from note to note.

  sound_check.py section TUNE OUT    the tune as the player's section holds it
  sound_check.py check TUNE WAV      whether the recording holds the tune
  sound_check.py wav TUNE OUT        the tune as a WAV file a program plays

In place of a tune, check takes a WAV file of signed 16-bit samples, a sound a
program played, which the recording must then hold sample for sample, lined up
on its first sample that is not 0 (ADR-393).

A program that plays by its own clock (ADR-370) is silent now and then, its
samples all there around the silence. Its tune says where, and how often more:
  pause            between two notes, silence for as long as the player likes
  stalls N         N silences at most inside its notes, those a busy host
                   makes among them
The recording is then held sample for sample but for these.

What an FM chip plays is held by ear (ADR-729): its samples are its maker's
own. Such a tune file has the recording's rate and, in place of notes, what
is heard one after the other, each with its length in milliseconds:
  only MS HZ...    these pitches, pure tones, and nothing else
  heard MS HZ...   these pitches, whatever else their instruments add above
                   them: a note an octave too low has its right pitch as an
                   overtone, and is refused for its own
  quiet MS         silence
Each has to come in its turn and last as long as it says, within SLACK_MS,
since the guest's timer and QEMU's sound go by turns of 10 ms and a busy host
makes both late.

What a Sound Blaster 16 plays is always 16-bit (the driver widens 8-bit
samples, ADR-384), so a recording is compared as signed 16-bit samples: an
8-bit tune's sample s is (s - 128) << 8 there. QEMU records it exactly, but
a mono recording holds each sample twice over (its mixer adds the left and
right it keeps), so it records in stereo, a mono tune's sample in both.
"""

import math
import struct
import sys

MAGIC = b"TUNE"
SECTION_SIZE = 256
NOTES_MAX = 19
FORMATS = {"u8": 0, "s16": 1}
# The rates sDDF's sound class names (sddf/sound/sound.h), which a player can ask a driver for.
RATES = (5512, 8000, 11025, 16000, 22050, 32000, 44100, 48000, 64000, 88200, 96000, 176400,
         192000, 384000)
HEADER = struct.Struct("<4sIIIII")
NOTE = struct.Struct("<III")
# A recording holds every sample exactly as the card played it.
TOLERANCE = 0
RECORDED_CHANNELS = 2
# Silence after the tune, in frames, which a half the card played again would break.
QUIET_AFTER = 2048

# How a recording is heard: a slice at a time, each heard over twice its length, with every
# HEARD_STEP samples made one, which leaves pitches up to 2 kHz as they are.
HEARD_WORDS = ("only", "heard", "quiet")
HEARD_STEP = 4
SLICE_MS = 20
SLACK_MS = 120
# At each end of a part, slices that the one before or after it may reach into.
EDGE_SLICES = 2
# A slice this much softer than the loudest is silence.
QUIET_SHARE = 0.02
# What of a part's sound its pitches hold at least, counted as if all were equally loud.
LEAST = {"only": 0.8, "heard": 0.1, "quiet": 1.0}
# A pitch is looked for up to a semitone off, in steps of an eighth of a tone.
CENTS_STEP = 25
CENTS_MOST = 100


class TuneError(Exception):
    """A tune file this tool cannot read, and why."""


class Tune:
    def __init__(self, rate, channels, sample_format, amplitude, notes, pauses=(), stalls=0):
        self.rate = rate
        self.channels = channels
        self.format = sample_format
        self.amplitude = amplitude
        self.notes = notes
        # The frames that silence may come before, and how many more silences may come.
        self.pauses = pauses
        self.stalls = stalls

    def frames(self):
        return sum(frames for frames, _ in self.notes)


class Sound:
    """A WAV file's sound, signed 16-bit, which a recording can be held to as to a tune."""

    def __init__(self, rate, channels, samples):
        self.rate = rate
        self.channels = channels
        self.format = "s16"
        self.samples = samples
        self.pauses = ()
        self.stalls = 0

    def frames(self):
        return len(self.samples) // self.channels


class Heard:
    """What is to be heard, part after part: its word, its milliseconds and its pitches."""

    def __init__(self, rate, parts):
        self.rate = rate
        self.channels = RECORDED_CHANNELS
        self.format = "s16"
        self.parts = parts


def read_heard(path, lines):
    rate = None
    parts = []
    for number, words in lines:
        try:
            values = [float(word) for word in words[1:]]
        except ValueError:
            raise TuneError(f"{path}:{number}: {' '.join(words)!r} is not all numbers") from None
        if words[0] == "rate" and len(values) == 1:
            rate = int(values[0])
        elif words[0] in HEARD_WORDS and values and values[0] >= 2 * SLACK_MS and (
                (len(values) == 1) == (words[0] == "quiet")):
            parts.append((words[0], int(values[0]), values[1:]))
        else:
            raise TuneError(f"{path}:{number}: {' '.join(words)!r} is not a line of a tune "
                            "that is heard")
    if rate not in RATES:
        raise TuneError(f"{path}: {rate} Hz is not a rate sDDF names")
    return Heard(rate, parts)


def read_sound(path):
    try:
        fmt, samples = read_wav(path)
    except TuneError as error:
        raise TuneError(f"{path}: {error}") from None
    tag, channels, rate, _, _, bits = fmt
    if (tag, bits) != (1, 16) or channels not in (1, 2):
        raise TuneError(f"{path}: not signed 16-bit PCM in one or two channels")
    return Sound(rate, channels, samples)


def read_tune(path):
    """A tune file's tune, or, for a .wav, the file's sound (ADR-393)."""
    if path.lower().endswith(".wav"):
        return read_sound(path)
    with open(path, encoding="ascii") as stream:
        lines = [(number, line.split("#", 1)[0].split()) for number, line in enumerate(stream, 1)]
    lines = [(number, words) for number, words in lines if words]
    if any(words[0] in HEARD_WORDS for _, words in lines):
        return read_heard(path, lines)
    fields = {"stalls": 0}
    notes = []
    pauses = []
    for number, words in lines:
        name, values = words[0], words[1:]
        where = f"{path}:{number}"
        if name == "format" and len(values) == 1:
            fields["format"] = values[0]
            continue
        numbers = []
        for value in values:
            try:
                numbers.append(int(value))
            except ValueError:
                raise TuneError(f"{where}: {value!r} is not a number") from None
        if name == "note" and numbers:
            notes.append((numbers[0], numbers[1:]))
        elif name == "pause" and not numbers and notes:
            pauses.append(sum(frames for frames, _ in notes))
        elif name in ("rate", "channels", "amplitude", "stalls") and len(numbers) == 1:
            fields[name] = numbers[0]
        else:
            raise TuneError(f"{where}: {' '.join(words)!r} is not a tune's line")
    for name in ("rate", "channels", "format", "amplitude"):
        if name not in fields:
            raise TuneError(f"{path}: no {name}")
    if fields["rate"] not in RATES:
        raise TuneError(f"{path}: {fields['rate']} Hz is not a rate sDDF names")
    if fields["format"] not in FORMATS:
        raise TuneError(f"{path}: format {fields['format']} is not u8 or s16")
    if fields["channels"] not in (1, 2):
        raise TuneError(f"{path}: {fields['channels']} channels, not 1 or 2")
    if not 0 < fields["amplitude"] <= 16384:
        raise TuneError(f"{path}: amplitude {fields['amplitude']} is not 1 to 16384")
    if not 0 < len(notes) <= NOTES_MAX:
        raise TuneError(f"{path}: {len(notes)} notes, not 1 to {NOTES_MAX}")
    for frames, steps in notes:
        if frames <= 0 or len(steps) != fields["channels"]:
            raise TuneError(f"{path}: a note needs frames and a step for each channel")
    return Tune(fields["rate"], fields["channels"], fields["format"], fields["amplitude"], notes,
                pauses, fields["stalls"])


def section(tune):
    """The bytes the player's .sound_tune section holds."""
    if not isinstance(tune, Tune) or tune.pauses or tune.stalls:
        raise TuneError("only a tune made of notes alone is one for a player")
    data = HEADER.pack(MAGIC, tune.rate, tune.channels, FORMATS[tune.format], tune.amplitude,
                       len(tune.notes))
    for frames, steps in tune.notes:
        data += NOTE.pack(frames, steps[0], steps[-1])
    return data.ljust(SECTION_SIZE, b"\0")


def triangle(phase, amplitude):
    top = phase >> 16
    value = top - 16384 if top < 32768 else 49151 - top
    return (value * amplitude) >> 14


def frames_of(tune):
    """Each frame of the tune, a signed 16-bit sample per channel, before any narrowing."""
    phases = [0] * tune.channels
    for frames, steps in tune.notes:
        for _ in range(frames):
            frame = []
            for channel in range(tune.channels):
                frame.append(triangle(phases[channel], tune.amplitude))
                phases[channel] = (phases[channel] + steps[channel]) & 0xFFFFFFFF
            yield frame


def played(tune):
    """Each sample as the recording holds it: signed 16-bit, left and right interleaved."""
    if isinstance(tune, Sound):
        if tune.channels == RECORDED_CHANNELS:
            return list(tune.samples)
        return [value for value in tune.samples for _ in range(RECORDED_CHANNELS)]
    samples = []
    for frame in frames_of(tune):
        if tune.format == "u8":
            frame = [((128 + (value >> 8)) - 128) << 8 for value in frame]
        samples += frame if tune.channels == RECORDED_CHANNELS else frame * RECORDED_CHANNELS
    return samples


def wav(tune):
    """The tune as a program plays it from a WAV file: its own rate, channels and format."""
    if not isinstance(tune, Tune):
        raise TuneError("only a tune made of notes becomes a WAV file")
    width = 1 if tune.format == "u8" else 2
    body = bytearray()
    for frame in frames_of(tune):
        for value in frame:
            if tune.format == "u8":
                body.append(128 + (value >> 8))
            else:
                body += struct.pack("<h", value)
    fmt = struct.pack("<HHIIHH", 1, tune.channels, tune.rate, tune.rate * tune.channels * width,
                      tune.channels * width, 8 * width)
    return (b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(body)) + b"WAVE" + b"fmt " +
            struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(body)) + bytes(body))


def read_wav(path):
    """A recording's format and its samples; the sizes QEMU left unwritten are not needed."""
    with open(path, "rb") as stream:
        data = stream.read()
    if len(data) < 12 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise TuneError(f"{path} is not a WAV file")
    at = 12
    fmt = None
    while at + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, at)
        if tag == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", data, at + 8)
        elif tag == b"data":
            body = data[at + 8:]
            body = body[:len(body) - len(body) % 2]
            if fmt is None:
                raise TuneError(f"{path} has its data before its format")
            return fmt, list(struct.unpack(f"<{len(body) // 2}h", body))
        at += 8 + size
    raise TuneError(f"{path} has no data")


def audiodev_options(tune):
    """What QEMU's wav backend needs to record the tune with nothing resampled or added."""
    return f"out.frequency={tune.rate},out.channels={RECORDED_CHANNELS},out.format=s16"


def share(samples, rate, pitch):
    """What of the samples' sound one pitch holds: 1 when they are that pure tone."""
    turn = 2 * math.cos(2 * math.pi * pitch / rate)
    last = before = energy = 0.0
    for value in samples:
        last, before = value + turn * last - before, last
        energy += value * value
    power = last * last + before * before - turn * last * before
    return 2 * power / (len(samples) * energy) if energy else 0.0


def loudest(samples, rate):
    """The pitch that holds most of the samples' sound, to an eighth of a tone, from 55 Hz up."""
    return max((55 * 2 ** (step / 48) for step in range(5 * 48)),
               key=lambda pitch: share(samples, rate, pitch), default=0)


def fits(part, shares, quiet):
    """How well a slice fits a part, 0 to 1: a chord as well as its faintest pitch does."""
    word, _, pitches = part
    if word == "quiet" or quiet:
        return 1.0 if quiet and word == "quiet" else 0.0
    return min(1.0, len(pitches) * min(shares[pitch] for pitch in pitches))


def line_up(parts, slices):
    """Where each part ends, as a slice's number, so that all fit best in their order."""
    best = [slices[0][0]] + [-math.inf] * (len(parts) - 1)
    came = []
    for fit in slices[1:]:
        # A tie stays: a part begins where it fits better than the one before it.
        moved = [index > 0 and best[index - 1] > best[index] for index in range(len(parts))]
        best = [(best[index - 1] if moved[index] else best[index]) + fit[index]
                for index in range(len(parts))]
        came.append(moved)
    ends = [len(slices)] * len(parts)
    index = max(range(len(parts)), key=lambda at: best[at])
    for at in range(len(came) - 1, -1, -1):
        if came[at][index]:
            index -= 1
            ends[index] = at + 1
    return ends


def check_heard(tune, samples):
    """check() for a tune that is heard."""
    rate = tune.rate // HEARD_STEP
    left = samples[::RECORDED_CHANNELS]
    heard = [sum(left[at:at + HEARD_STEP]) / HEARD_STEP
             for at in range(0, len(left) - HEARD_STEP + 1, HEARD_STEP)]
    size = rate * SLICE_MS // 1000
    starts = range(0, len(heard) - 2 * size + 1, size)
    loudness = [math.sqrt(sum(value * value for value in heard[at:at + size]) / size)
                for at in starts]
    softest = max(loudness, default=0.0) * QUIET_SHARE
    first = next((index for index, value in enumerate(loudness) if value > softest), None)
    if first is None:
        return ["the recording is silent"], "SOUND: silent"
    # After its last part a tune is silent for as long as the recording goes on.
    parts = tune.parts + [("quiet", 0, [])]
    pitches = sorted({pitch for _, _, chord in parts for pitch in chord})
    slices = []
    for index in range(first, len(starts)):
        at = starts[index]
        shares = {pitch: share(heard[at:at + 2 * size], rate, pitch) for pitch in pitches}
        slices.append([fits(part, shares, loudness[index] <= softest) for part in parts])
    ends = line_up(parts, slices)
    failures = []
    start = 0
    for number, (part, end) in enumerate(zip(parts, ends)):
        word, wanted, chord = part
        lasts = (end - start) * SLICE_MS
        name = f"part {number + 1}, {' '.join([word] + [f'{pitch:g}' for pitch in chord])}"
        inner = slices[start + EDGE_SLICES:end - EDGE_SLICES]
        fit = sum(slice_[number] for slice_ in inner) / len(inner) if inner else 0.0
        window = heard[(first + start + EDGE_SLICES) * size:(first + end - EDGE_SLICES) * size]
        if number == len(tune.parts):
            if inner and fit < LEAST["quiet"]:
                failures.append("the recording goes on after the tune")
        elif abs(lasts - wanted) > SLACK_MS:
            failures.append(f"{name}: lasts {lasts} ms from {start * SLICE_MS} ms on, "
                            f"not {wanted}")
        elif fit < LEAST[word]:
            failures.append(f"{name}: is {fit:.0%} of what is heard from {start * SLICE_MS} ms on, "
                            f"where {loudest(window, rate):.0f} Hz is the loudest")
        elif word == "heard" and share(window, rate, min(chord) / 2) >= LEAST[word]:
            failures.append(f"{name}: is the overtone of a note at {min(chord) / 2:g} Hz")
        else:
            for pitch in chord:
                off = max(range(-CENTS_MOST, CENTS_MOST + 1, CENTS_STEP),
                          key=lambda cents, at=pitch: share(window, rate, at * 2 ** (cents / 1200)))
                if abs(off) > CENTS_STEP:
                    failures.append(f"{name}: {pitch:g} Hz is heard {off} cents off")
        start = end
    summary = (f"SOUND: {len(tune.parts)} parts, from {first * SLICE_MS} ms of the recording: "
               f"{'as played' if not failures else failures[0]}")
    return failures, summary


def frames_silent(samples, at):
    """How many frames of nothing the samples have from there on."""
    end = at
    while end < len(samples) and samples[end] == 0:
        end += 1
    return (end - at) // RECORDED_CHANNELS


def compare(tune, want, lead, samples, first):
    """Where the recording's part of the tune ends, its stalls, and what is wrong, if anything."""
    at = first
    stalls = 0
    for index in range(lead, len(want), RECORDED_CHANNELS):
        frame = index // RECORDED_CHANNELS
        if frame in tune.pauses:
            silent = frames_silent(samples, at) - frames_silent(want, index)
            at += max(silent, 0) * RECORDED_CHANNELS
        wanted = want[index:index + RECORDED_CHANNELS]
        if samples[at:at + RECORDED_CHANNELS] != wanted and stalls < tune.stalls:
            silent = frames_silent(samples, at)
            at += silent * RECORDED_CHANNELS
            stalls += silent > 0
        for side, value in enumerate(wanted):
            if at + side >= len(samples):
                return at, stalls, (f"the recording ends at frame {frame} of the tune's "
                                    f"{tune.frames()}")
            if abs(samples[at + side] - value) > TOLERANCE:
                return at, stalls, (f"frame {frame}, {('left', 'right')[side]}: "
                                    f"{samples[at + side]}, not {value}")
        at += RECORDED_CHANNELS
    return at, stalls, None


def check(tune_path, wav_path):
    """The failures, none when the recording holds the tune, and a line that says what it found."""
    tune = read_tune(tune_path)
    fmt, samples = read_wav(wav_path)
    tag, channels, rate, _, _, bits = fmt
    if (tag, channels, rate, bits) != (1, RECORDED_CHANNELS, tune.rate, 16):
        return ([f"the recording is {channels} channels at {rate} Hz, {bits}-bit, not "
                 f"{RECORDED_CHANNELS} at the tune's {tune.rate}"], None)
    if isinstance(tune, Heard):
        return check_heard(tune, samples)
    want = played(tune)
    first = next((index for index, value in enumerate(samples) if value != 0), None)
    if first is None:
        return (["the recording is silent"], "SOUND: silent")
    # Lined up on the first sound: a WAV file's may begin with an attack from 0, whose
    # zeros the recording need not hold. Frames are still counted from its start.
    lead = next((index for index, value in enumerate(want) if value != 0), 0)
    lead -= lead % RECORDED_CHANNELS
    first -= first % RECORDED_CHANNELS
    end, stalls, wrong = compare(tune, want, lead, samples, first)
    failures = [wrong] if wrong else []
    after = samples[end:end + QUIET_AFTER * RECORDED_CHANNELS]
    if not failures and any(abs(value) > TOLERANCE for value in after):
        failures.append("the recording goes on after the tune")
    summary = (f"SOUND: {tune.frames()} frames, {('mono', 'stereo')[tune.channels - 1]} "
               f"{tune.format} at {tune.rate} Hz, from frame {first // RECORDED_CHANNELS} of the "
               f"recording: {'as played' if not failures else failures[0]}"
               f"{f', {stalls} stalls' if tune.stalls else ''}")
    return failures, summary


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("section", "check", "wav"):
        print(__doc__, file=sys.stderr)
        return 2
    try:
        tune = read_tune(sys.argv[2])
        if sys.argv[1] in ("section", "wav"):
            with open(sys.argv[3], "wb") as stream:
                stream.write(section(tune) if sys.argv[1] == "section" else wav(tune))
            return 0
        failures, summary = check(sys.argv[2], sys.argv[3])
    except (OSError, TuneError) as error:
        print(f"sound_check: {error}", file=sys.stderr)
        return 1
    if summary:
        print(summary)
    for failure in failures:
        print(f"sound_check: {failure}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
