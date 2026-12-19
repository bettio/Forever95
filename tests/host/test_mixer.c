/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "../../components/audio/mixer.h"
#include "host_test.h"

#define OUTPUT_RATE 22050U
#define UNTOUCHED 0x5A5A5A5A

static MixerStream started(uint32_t rate, uint32_t channels, uint32_t bits)
{
    MixerFormat format = {rate, channels, bits};
    MixerStream stream;

    host_expect("started", mixer_stream_start(&stream, &format, OUTPUT_RATE));
    return stream;
}

static void put16(uint8_t *at, int32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) ((uint32_t) value >> 8);
}

static int32_t get16(const uint8_t *at)
{
    return (int32_t) (int16_t) (uint16_t) ((uint32_t) at[0] | ((uint32_t) at[1] << 8));
}

static void test_refused(void)
{
    MixerFormat slow = {3999, 2, 16};
    MixerFormat fast = {48001, 2, 16};
    MixerFormat three = {22050, 3, 16};
    MixerFormat twelve = {22050, 2, 12};
    MixerFormat fine = {22050, 2, 16};
    MixerStream stream;

    host_expect("too slow", !mixer_stream_start(&stream, &slow, OUTPUT_RATE));
    host_expect("too fast", !mixer_stream_start(&stream, &fast, OUTPUT_RATE));
    host_expect("three channels", !mixer_stream_start(&stream, &three, OUTPUT_RATE));
    host_expect("twelve bits", !mixer_stream_start(&stream, &twelve, OUTPUT_RATE));
    host_expect("an output too fast", !mixer_stream_start(&stream, &fine, 48001));
    host_expect("the slowest", mixer_stream_start(&stream, &(MixerFormat) {4000, 1, 8}, 4000));
    host_expect("the fastest", mixer_stream_start(&stream, &(MixerFormat) {48000, 2, 16}, 48000));
}

/* A stream at the output's format, in two pieces, comes out as it went in, its last frame too. */
static void test_passes_through(void)
{
    static const int32_t values[] = {0, 1, -1, 32767, -32768, 12345, -54, 300};
    MixerStream stream = started(OUTPUT_RATE, 2, 16);
    uint8_t piece[sizeof(values) / sizeof(values[0]) * 2U];
    int32_t sum[8] = {0};
    uint8_t out[16];
    uint32_t used = 0;
    uint32_t made;

    for (uint32_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        put16(piece + i * 2U, values[i]);
    }
    made = mixer_add(&stream, piece, 6, sum, 4, &used);
    host_expect_u32("the first piece's frames", made, 1);
    host_expect_u32("its whole frames taken", used, 4);
    made = mixer_add(&stream, piece + 4, 12, sum + 2, 3, &used);
    host_expect_u32("the second piece's frames", made, 3);
    host_expect_u32("all of it taken", used, 12);
    mixer_out(sum, 4, out);
    for (uint32_t i = 0; i < 8U; i++) {
        host_expect("each value as it was", get16(out + i * 2U) == values[i]);
    }
}

/* Eight bits are unsigned and widened; one channel goes to both sides. */
static void test_widens(void)
{
    static const uint8_t piece[] = {0x80, 0xFF, 0x00, 0x81};
    MixerStream stream = started(OUTPUT_RATE, 1, 8);
    int32_t sum[8] = {0};
    uint32_t used = 0;

    host_expect_u32("four frames", mixer_add(&stream, piece, 4, sum, 4, &used), 4);
    host_expect("silence", sum[0] == 0 && sum[1] == 0);
    host_expect("the loudest up", sum[2] == 32512 && sum[3] == 32512);
    host_expect("the loudest down", sum[4] == -32768 && sum[5] == -32768);
    host_expect("one step up", sum[6] == 256 && sum[7] == 256);
}

/* Half the output's rate: each frame, then the point halfway to the next. */
static void test_slower(void)
{
    uint8_t piece[8];
    MixerStream stream = started(11025, 1, 16);
    int32_t sum[10] = {0};
    uint32_t used = 0;

    put16(piece, 0);
    put16(piece + 2, 1000);
    put16(piece + 4, -1000);
    put16(piece + 6, 2000);
    host_expect_u32("frames between the four", mixer_add(&stream, piece, 8, sum, 5, &used), 5);
    host_expect_u32("all four taken", used, 8);
    host_expect("the first frame", sum[0] == 0 && sum[1] == 0);
    host_expect("halfway up", sum[2] == 500 && sum[3] == 500);
    host_expect("the second frame", sum[4] == 1000);
    host_expect("halfway down", sum[6] == 0);
    host_expect("the third frame", sum[8] == -1000);
}

/* Twice the output's rate: every other frame. */
static void test_faster(void)
{
    uint8_t piece[16];
    MixerStream stream = started(44100, 2, 16);
    int32_t sum[4] = {0};
    uint32_t used = 0;

    for (uint32_t i = 0; i < 8U; i++) {
        put16(piece + i * 2U, (int32_t) i * 100);
    }
    host_expect_u32("two frames from four", mixer_add(&stream, piece, 16, sum, 2, &used), 2);
    host_expect("the first", sum[0] == 0 && sum[1] == 100);
    host_expect("the third", sum[2] == 400 && sum[3] == 500);
}

/* Several streams add up, and the sum is held to 16 bits on the way out. */
static void test_sums(void)
{
    uint8_t loud[4];
    uint8_t out[8];
    MixerStream first = started(OUTPUT_RATE, 2, 16);
    MixerStream second = started(OUTPUT_RATE, 2, 16);
    int32_t sum[4] = {0, 0, UNTOUCHED, UNTOUCHED};
    uint32_t used = 0;

    put16(loud, 30000);
    put16(loud + 2, -30000);
    host_expect_u32("the first stream", mixer_add(&first, loud, 4, sum, 1, &used), 1);
    host_expect_u32("the second stream", mixer_add(&second, loud, 4, sum, 1, &used), 1);
    host_expect("the sum", sum[0] == 60000 && sum[1] == -60000);
    host_expect("nothing past the frames asked for", sum[2] == UNTOUCHED);
    mixer_out(sum, 1, out);
    host_expect("held up", get16(out) == 32767);
    host_expect("held down", get16(out + 2) == -32768);
}

/* Volume and pan in hundredths of a decibel; -6 dB is about half. */
static void test_gains(void)
{
    MixerStream stream = started(OUTPUT_RATE, 2, 16);

    mixer_stream_gains(&stream, 0, 0);
    host_expect("whole", stream.gain[0] == MIXER_UNIT && stream.gain[1] == MIXER_UNIT);
    mixer_stream_gains(&stream, -600, 0);
    host_expect("-6 dB about half", stream.gain[0] > 32700 && stream.gain[0] < 32900);
    host_expect("both sides", stream.gain[0] == stream.gain[1]);
    mixer_stream_gains(&stream, -2000, 0);
    host_expect("-20 dB a tenth", stream.gain[0] > 6500 && stream.gain[0] < 6600);
    mixer_stream_gains(&stream, MIXER_VOLUME_MIN, 0);
    host_expect("silence", stream.gain[0] == 0 && stream.gain[1] == 0);
    mixer_stream_gains(&stream, 0, 600);
    host_expect("a pan right lowers the left",
                stream.gain[0] < 32900 && stream.gain[1] == MIXER_UNIT);
    mixer_stream_gains(&stream, 0, -10000);
    host_expect("a pan all left silences the right",
                stream.gain[1] == 0 && stream.gain[0] == MIXER_UNIT);
    mixer_stream_gains(&stream, -600, -600);
    host_expect("volume and pan together", stream.gain[1] > 16300 && stream.gain[1] < 16500);
}

/* A piece that ends inside a frame leaves that frame for the next piece. */
static void test_pieces(void)
{
    uint8_t piece[6];
    MixerStream stream = started(OUTPUT_RATE, 1, 16);
    int32_t sum[6] = {0};
    uint32_t used = 0;

    put16(piece, 7);
    put16(piece + 2, 8);
    host_expect_u32("a frame and a half", mixer_add(&stream, piece, 3, sum, 3, &used), 1);
    host_expect_u32("the whole frame taken", used, 2);
    host_expect_u32("nothing in an empty piece", mixer_add(&stream, piece, 0, sum, 3, &used), 0);
    host_expect_u32("nothing taken", used, 0);
}

void test_mixer_streams(void)
{
    test_refused();
    test_passes_through();
    test_widens();
    test_slower();
    test_faster();
    test_sums();
    test_gains();
    test_pieces();
}
