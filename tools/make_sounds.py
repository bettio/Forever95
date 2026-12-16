# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Our own sound scheme, Glass: its seven events as WAV files (ADR-393).

  make_sounds.py OUT_DIR

writes GLASS_START.WAV, GLASS_DEFAULT.WAV, GLASS_ASTERISK.WAV,
GLASS_EXCLAMATION.WAV, GLASS_CRITICAL.WAV, GLASS_QUESTION.WAV and
GLASS_EXIT.WAV into OUT_DIR, each signed 16-bit mono at 22050 Hz. Each event
is a few notes struck on a two-operator FM bell, the start-up and exit sounds
with a soft chord under them.

Every sample is an integer computed from integers. The few constants that
are not, the sine table, each note's phase step and each decay, are worked
out in decimal arithmetic to 40 digits and rounded half to even, so the files
are the same bytes on every host, whatever its floating point; their SHA-256s
are held by tools.make_sounds.
"""

import decimal
import os
import struct
import sys

RATE = 22050
TABLE_SIZE = 4096
NYQUIST_GUARD = RATE * 45 // 100
PRECISION = 40

EVENTS = ("START", "DEFAULT", "ASTERISK", "EXCLAMATION", "CRITICAL", "QUESTION", "EXIT")

# Each event: its length (ms), its strikes (ms, MIDI note, level Q15), an optional
# chord (start ms, notes, attack, hold, release) and its peak (Q15 of full scale).
MOTIFS = {
    "START": (3600, [(0, 60, 20000), (110, 67, 20000), (220, 72, 20000), (330, 76, 20000),
                     (440, 79, 20000), (620, 86, 16000)],
              (200, [60, 64, 67, 71, 74], 600, 1800, 900), 21000),
    "DEFAULT": (700, [(0, 81, 26000)], None, 18000),
    "ASTERISK": (800, [(0, 84, 22000), (45, 88, 22000), (90, 91, 20000)], None, 17000),
    "EXCLAMATION": (700, [(0, 88, 26000), (130, 88, 26000)], None, 18000),
    "CRITICAL": (900, [(0, 76, 24000), (160, 73, 24000), (160, 61, 18000)], None, 18000),
    "QUESTION": (800, [(0, 72, 24000), (140, 81, 24000)], None, 17000),
    "EXIT": (2400, [(0, 79, 20000), (150, 76, 20000), (300, 72, 20000), (450, 67, 20000),
                    (600, 60, 22000)],
             (300, [60, 64, 67], 300, 1000, 700), 20000),
}

D = decimal.Decimal


def nearest(value):
    """The integer nearest a decimal, a half to the even one, as round() takes a float's."""
    return int(value.to_integral_value(rounding=decimal.ROUND_HALF_EVEN))


def decimal_pi():
    """Pi to the context's precision (the decimal module's own recipe)."""
    context = decimal.getcontext()
    context.prec += 2
    three = D(3)
    last, t, s, n, na, d, da = 0, three, 3, 1, 0, 0, 24
    while s != last:
        last = s
        n, na = n + na, na + 8
        d, da = d + da, da + 32
        t = (t * n) / d
        s += t
    context.prec -= 2
    return +s


def decimal_sin(x):
    """The sine of a decimal, by its Taylor series to the context's precision."""
    context = decimal.getcontext()
    context.prec += 2
    i, last, s, factorial, power, sign = 1, 0, x, 1, x, 1
    while s != last:
        last = s
        i += 2
        factorial *= i * (i - 1)
        power *= x * x
        sign = -sign
        s += power / factorial * sign
    context.prec -= 2
    return +s


class Constants:
    """What the synthesis takes from real numbers, each already an integer."""

    def __init__(self):
        with decimal.localcontext() as context:
            context.prec = PRECISION
            pi = decimal_pi()
            self.sine = [nearest(32767 * decimal_sin(2 * pi * i / TABLE_SIZE))
                         for i in range(TABLE_SIZE)]
            self.phase_to_radian = nearest(D(1 << 32) / (2 * pi))
            self.ln2 = D(2).ln()
        self.steps = {}
        self.decays = {}

    def hertz(self, note, cents=0, times=1):
        """A note's frequency, @p times over, as a decimal."""
        with decimal.localcontext() as context:
            context.prec = PRECISION
            exponent = (D(note - 69) + D(cents) / 100) / 12
            return 440 * (self.ln2 * exponent).exp() * times

    def step(self, hertz):
        """The 32-bit phase step of @p hertz."""
        with decimal.localcontext() as context:
            context.prec = PRECISION
            return nearest(hertz * (1 << 32) / RATE)

    def decay(self, tau_ms):
        """The per-sample factor, Q30, of a decay to 1/e in @p tau_ms."""
        if tau_ms not in self.decays:
            with decimal.localcontext() as context:
                context.prec = PRECISION
                self.decays[tau_ms] = nearest((D(-1) / (D(tau_ms) / 1000 * RATE)).exp() *
                                              (1 << 30))
        return self.decays[tau_ms]


def frames(milliseconds):
    return milliseconds * RATE // 1000


def fm_voice(constants, bus, start, carrier, amplitude, ratio, index_q16, tau=520,
             index_tau=180, attack_ms=2):
    """A two-operator FM bell, its modulator's index decaying faster than its tone."""
    sine = constants.sine
    modulator = carrier * ratio[0] // ratio[1]
    amplitude_factor = constants.decay(tau)
    index_factor = constants.decay(index_tau)
    envelope = 1 << 30
    index_envelope = 1 << 30
    attack = max(1, frames(attack_ms))
    carrier_phase = 0
    modulator_phase = 0
    length = min(len(bus) - start, frames(tau * 7))
    for i in range(length):
        deviation = (sine[(modulator_phase >> 20) & (TABLE_SIZE - 1)] *
                     ((index_q16 * index_envelope) >> 30) * constants.phase_to_radian) >> 31
        value = (sine[((carrier_phase + deviation) >> 20) & (TABLE_SIZE - 1)] * envelope) >> 30
        if i < attack:
            value = value * i // attack
        bus[start + i] += (value * amplitude) >> 15
        carrier_phase = (carrier_phase + carrier) & 0xFFFFFFFF
        modulator_phase = (modulator_phase + modulator) & 0xFFFFFFFF
        envelope = (envelope * amplitude_factor) >> 30
        index_envelope = (index_envelope * index_factor) >> 30


def glass(constants, bus, start, note, amplitude):
    """A struck glass: a bell at the note, and a quieter, shorter one an octave up."""
    hertz = constants.hertz(note)
    fm_voice(constants, bus, start, constants.step(hertz), amplitude, (7, 5),
             104858 if hertz < 1000 else 65536)
    fm_voice(constants, bus, start, constants.step(constants.hertz(note, times=2)),
             amplitude // 5, (1, 1), 39322, tau=260)


def chord(constants, bus, start, notes, amplitude, attack_ms, hold_ms, release_ms):
    """A soft chord: each note two sines 5 cents apart, and a quiet octave above."""
    sine = constants.sine
    attack = frames(attack_ms)
    hold = frames(hold_ms)
    release = frames(release_ms)
    total = min(len(bus) - start, attack + hold + release)
    for note in notes:
        for hertz, level in ((constants.hertz(note, -5), 11000),
                             (constants.hertz(note, 5), 11000),
                             (constants.hertz(note + 12), 4000)):
            if hertz >= NYQUIST_GUARD:
                continue
            step = constants.step(hertz)
            phase = 0
            for i in range(total):
                if i < attack:
                    gain = (i << 15) // attack
                elif i < attack + hold:
                    gain = 1 << 15
                else:
                    gain = ((total - i) << 15) // release
                value = (sine[(phase >> 20) & (TABLE_SIZE - 1)] * level) >> 15
                bus[start + i] += (((value * gain) >> 15) * amplitude) >> 15
                phase = (phase + step) & 0xFFFFFFFF


def render(constants, event):
    """An event's samples: its strikes and chord, faded out at its end and brought to its peak."""
    length_ms, strikes, pad, peak_q15 = MOTIFS[event]
    bus = [0] * frames(length_ms)
    for at_ms, note, level in strikes:
        glass(constants, bus, frames(at_ms), note, level)
    if pad is not None:
        pad_start, notes, attack, hold, release = pad
        chord(constants, bus, frames(pad_start), notes, 9000, attack, hold, release)
    fade = frames(25)
    for i in range(fade):
        bus[len(bus) - 1 - i] = bus[len(bus) - 1 - i] * i // fade
    peak = max(1, max(abs(value) for value in bus))
    target = 32767 * peak_q15 >> 15
    return [value * target // peak for value in bus]


def wav(samples):
    """The samples as a WAV file's bytes: signed 16-bit mono at RATE."""
    data = b"".join(struct.pack("<h", max(-32768, min(32767, value))) for value in samples)
    header = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(data), b"WAVE", b"fmt ", 16, 1,
                         1, RATE, RATE * 2, 2, 16, b"data", len(data))
    return header + data


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    os.makedirs(sys.argv[1], exist_ok=True)
    constants = Constants()
    for event in EVENTS:
        with open(os.path.join(sys.argv[1], "GLASS_%s.WAV" % event), "wb") as stream:
            stream.write(wav(render(constants, event)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
