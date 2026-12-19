/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_AUDIO_MIXER_H
#define FOREVER95_AUDIO_MIXER_H

/**
 * @file
 * @brief The audio server's mixer: streams in their own formats summed into one.
 *
 * Each stream's samples become the output's frames, 16-bit stereo at the
 * output's rate, by linear interpolation between the stream's own frames,
 * scaled by the stream's gains and added into a sum of 32-bit frames, which is
 * then written out held to 16 bits. A stream at the output's rate is taken
 * frame for frame, so a lone stream at the output's format at full gain comes
 * out as it went in. Pure: the caller keeps each stream's state.
 */

#include <stdbool.h>
#include <stdint.h>

/** @brief The slowest and the fastest stream the mixer takes, in frames a second. */
#define MIXER_RATE_MIN 4000U
#define MIXER_RATE_MAX 48000U

/** @brief A gain of one in the mixer's fixed point. */
#define MIXER_UNIT 65536

/** @brief The quietest volume DirectSound takes, in hundredths of a decibel: silence. */
#define MIXER_VOLUME_MIN (-10000)

/** @brief The bytes of one output frame: 16-bit left, then 16-bit right. */
#define MIXER_OUT_FRAME_BYTES 4U

/** @brief A stream's samples: its rate, 1 or 2 channels, 8 bits unsigned or 16 signed. */
typedef struct
{
    uint32_t rate;
    uint32_t channels;
    uint32_t bits;
} MixerFormat;

/** @brief One stream's state from one piece of it to the next. */
typedef struct
{
    MixerFormat format;
    uint32_t frame_bytes;
    /* The stream's frames per output frame, in 65536ths. */
    uint32_t step;
    /* Where the next output frame lies past the frame before it, in 65536ths. */
    uint32_t phase;
    /* The stream's frames still to take before the next output frame. */
    uint32_t pending;
    /* The two frames the next output frame lies between, left then right. */
    int32_t before[2];
    int32_t after[2];
    /* Left, then right; MIXER_UNIT is one. */
    int32_t gain[2];
} MixerStream;

/**
 * @brief A stream's state at its start, at full gain
 *
 * @return false for a format the mixer does not take, or an output rate out of its range
 */
bool mixer_stream_start(MixerStream *stream, const MixerFormat *format, uint32_t output_rate);

/**
 * @brief The stream's gains from DirectSound's volume and pan
 *
 * @param volume Hundredths of a decibel, 0 down to MIXER_VOLUME_MIN
 * @param pan Hundredths of a decibel the other side is lowered by: below 0 the right is
 *            lowered, above 0 the left
 */
void mixer_stream_gains(MixerStream *stream, int32_t volume, int32_t pan);

/**
 * @brief Adds into @p sum the output frames a piece of the stream gives
 *
 * @param sum Output frames as 32-bit left and right values, @p frames of them
 * @param used Set to the bytes of the piece taken: whole frames, every one unless the output
 *             frames ran out first
 * @return The output frames added: fewer than @p frames when the piece ran out first
 */
uint32_t mixer_add(MixerStream *stream, const uint8_t *piece, uint32_t bytes, int32_t *sum,
                   uint32_t frames, uint32_t *used);

/** @brief Writes the sum as 16-bit little-endian stereo frames, each value held to 16 bits. */
void mixer_out(const int32_t *sum, uint32_t frames, uint8_t *out);

#endif /* FOREVER95_AUDIO_MIXER_H */
