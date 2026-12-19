/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "mixer.h"

#define FRACTION_BITS 16U
#define FRACTION_ONE (1U << FRACTION_BITS)
#define FRACTION_MASK (FRACTION_ONE - 1U)

/*
 * A hundredth of a decibel as a power of two, in 65536ths and then
 * thousandths: log2(10) / 2000 * 65536 is 108.853. Within 32 bits: the
 * quietest side that is not silence, 9,999 hundredths, gives 1,088,421,147.
 */
#define CENTIBEL_POWER_THOUSANDTHS 108853U

/* ln 2 in 65536ths. */
#define LN2 45426U

/* The terms of e's series that keep a gain within a few parts in ten thousand. */
#define SERIES_TERMS 5U

static int32_t sample_of(const uint8_t *at, uint32_t bits)
{
    if (bits == 8U) {
        return ((int32_t) at[0] - 128) * 256;
    }
    return (int32_t) (int16_t) (uint16_t) ((uint32_t) at[0] | ((uint32_t) at[1] << 8));
}

static void take(MixerStream *stream, const uint8_t *at)
{
    int32_t left = sample_of(at, stream->format.bits);
    int32_t right = stream->format.channels == 2U
                        ? sample_of(at + stream->format.bits / 8U, stream->format.bits)
                        : left;

    stream->before[0] = stream->after[0];
    stream->before[1] = stream->after[1];
    stream->after[0] = left;
    stream->after[1] = right;
}

bool mixer_stream_start(MixerStream *stream, const MixerFormat *format, uint32_t output_rate)
{
    if (format->rate < MIXER_RATE_MIN || format->rate > MIXER_RATE_MAX ||
        (format->channels != 1U && format->channels != 2U) ||
        (format->bits != 8U && format->bits != 16U) || output_rate < MIXER_RATE_MIN ||
        output_rate > MIXER_RATE_MAX) {
        return false;
    }
    stream->format = *format;
    stream->frame_bytes = format->channels * format->bits / 8U;
    stream->step = (format->rate << FRACTION_BITS) / output_rate;
    stream->phase = 0;
    /*
     * At the output's rate each output frame is the frame just taken, so a
     * stream's last frame goes out with the piece that holds it; otherwise the
     * output lies between two frames, and the first two are taken first.
     */
    stream->pending = stream->step == FRACTION_ONE ? 1U : 2U;
    stream->before[0] = 0;
    stream->before[1] = 0;
    stream->after[0] = 0;
    stream->after[1] = 0;
    stream->gain[0] = MIXER_UNIT;
    stream->gain[1] = MIXER_UNIT;
    return true;
}

/* 2 to the power of minus @p power, given in 65536ths, in the mixer's fixed point. */
static int32_t two_to_minus(uint32_t power)
{
    uint32_t whole = power >> FRACTION_BITS;
    /* 2^-f is e^-(f ln 2): its series, each term from the one before. */
    uint32_t exponent = ((power & FRACTION_MASK) * LN2) >> FRACTION_BITS;
    uint32_t term = FRACTION_ONE;
    int32_t value = MIXER_UNIT;

    for (uint32_t n = 1; n <= SERIES_TERMS; n++) {
        term = ((term * exponent) >> FRACTION_BITS) / n;
        value += (n & 1U) != 0 ? -(int32_t) term : (int32_t) term;
    }
    return whole >= 31U ? 0 : value >> whole;
}

static int32_t gain_of(int32_t centibels)
{
    if (centibels >= 0) {
        return MIXER_UNIT;
    }
    if (centibels <= MIXER_VOLUME_MIN) {
        return 0;
    }
    return two_to_minus(((uint32_t) (-centibels) * CENTIBEL_POWER_THOUSANDTHS) / 1000U);
}

/*
 * DirectSound's documented mapping: the volume lowers both sides, a pan
 * lowers the side away from it; PROVISIONAL until DirectX 6's mix (Q106DMIX)
 * is fitted.
 */
void mixer_stream_gains(MixerStream *stream, int32_t volume, int32_t pan)
{
    stream->gain[0] = gain_of(volume - (pan > 0 ? pan : 0));
    stream->gain[1] = gain_of(volume + (pan < 0 ? pan : 0));
}

uint32_t mixer_add(MixerStream *stream, const uint8_t *piece, uint32_t bytes, int32_t *sum,
                   uint32_t frames, uint32_t *used)
{
    bool direct = stream->step == FRACTION_ONE;
    uint32_t at = 0;
    uint32_t made = 0;

    while (made < frames) {
        while (stream->pending != 0) {
            if (bytes - at < stream->frame_bytes) {
                *used = at;
                return made;
            }
            take(stream, piece + at);
            at += stream->frame_bytes;
            stream->pending--;
        }
        for (uint32_t channel = 0; channel < 2U; channel++) {
            /* Halves keep both products within 32 bits; a whole gain still multiplies exactly. */
            int32_t value = direct ? stream->after[channel]
                                   : stream->before[channel] +
                                         (((stream->after[channel] - stream->before[channel]) *
                                           (int32_t) (stream->phase >> 1)) >>
                                          15);

            sum[made * 2U + channel] += (value * (stream->gain[channel] >> 1)) >> 15;
        }
        made++;
        stream->phase += stream->step;
        stream->pending = stream->phase >> FRACTION_BITS;
        stream->phase &= FRACTION_MASK;
    }
    *used = at;
    return made;
}

void mixer_out(const int32_t *sum, uint32_t frames, uint8_t *out)
{
    for (uint32_t i = 0; i < frames * 2U; i++) {
        int32_t value = sum[i] > 32767 ? 32767 : (sum[i] < -32768 ? -32768 : sum[i]);

        out[i * 2U] = (uint8_t) value;
        out[i * 2U + 1U] = (uint8_t) ((uint32_t) value >> 8);
    }
}
