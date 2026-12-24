/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FM synthesizer (ADR-730) over a chip that only keeps its registers. The
 * pitches expected are the chip's own formula worked out by hand: a number n
 * in block b sounds at n * 49716 / 2^(20 - b) Hz, and key 69 is 440 Hz.
 */

#include "../../programs/winmm/fm_synth.h"
#include "host_test.h"

#define OPL2 9U
#define OPL3 18U

#define NOTE_ON 0x90U
#define NOTE_OFF 0x80U
#define CONTROLLER 0xB0U
#define PROGRAM 0xC0U
#define WHEEL 0xE0U
#define DRUMS 9U

/* The test's own instruments, and the drums' records. */
#define PLAIN 0U
#define TWO_VOICES 1U
#define BOTH_HEARD 2U
#define ONE_PITCH 3U
#define LOWER 4U
#define LOUD 5U
#define DRUM_36 (128U + 1U)
#define DRUM_38 (128U + 3U)

static uint8_t bank[FM_BANK_SIZE];
static uint8_t chip[0x200];
static uint32_t sent;
/* Notes begun on a voice whose key was still down: the chip would not start them again. */
static uint32_t slurred;
static FmSynth synth;

static void chip_write(void *context, uint32_t number, uint8_t value)
{
    (void) context;
    host_expect("a register the chip has", number < sizeof(chip));
    if (number < sizeof(chip)) {
        /* A character is written for a new note alone. */
        if ((number & 0xFFU) >= 0x20U && (number & 0xFFU) < 0x36U && (number & 7U) < 3U) {
            uint32_t voice = (number & 0x1FU) / 8U * 3U + (number & 7U);
            uint8_t key = chip[(number & 0x100U) + 0xB0U + voice];

            slurred += key != 0xEE && (key & 0x20U) != 0;
        }
        chip[number] = value;
    }
    sent++;
}

/* A voice whose sixteen bytes all differ, so that none can stand for another. */
static void set_part(uint8_t *part, uint8_t base, uint8_t connection, int32_t transpose)
{
    for (uint32_t i = 0; i < 14U; i++) {
        part[i] = (uint8_t) (base + i);
    }
    part[4] = 0x40; /* The modulator's scaling and level. */
    part[5] = 0x11;
    part[6] = connection;
    part[11] = 0x80; /* The carrier's. */
    part[12] = 0x05;
    part[14] = (uint8_t) transpose;
    part[15] = (uint8_t) ((uint32_t) transpose >> 8);
}

static uint8_t *record(uint32_t index)
{
    return bank + index * FM_BANK_INSTRUMENT_SIZE;
}

static void make_bank(void)
{
    for (uint32_t i = 0; i < FM_BANK_INSTRUMENTS; i++) {
        record(i)[2] = 128;
        set_part(record(i) + 4, 0x20, 0x06, 0);
        set_part(record(i) + 20, 0x50, 0x08, 0);
    }
    record(TWO_VOICES)[0] = 4;
    record(TWO_VOICES)[2] = 128 + 32; /* Half a semitone higher. */
    record(BOTH_HEARD)[4 + 6] = 0x07;
    record(ONE_PITCH)[0] = 1;
    record(ONE_PITCH)[3] = 69;
    set_part(record(LOWER) + 4, 0x20, 0x06, -12);
    set_part(record(LOUD) + 4, 0x70, 0x06, 0);
    record(LOUD)[4 + 12] = 0; /* Its carrier as loud as can be. */
    record(DRUM_38)[0] = 1;
    record(DRUM_38)[3] = 81;
}

static void start(uint32_t voices)
{
    for (uint32_t i = 0; i < sizeof(chip); i++) {
        chip[i] = 0xEE;
    }
    sent = 0;
    fm_synth_start(&synth, bank, voices, chip_write, NULL);
}

static void send(uint32_t status, uint32_t first, uint32_t second)
{
    fm_synth_message(&synth, status | first << 8 | second << 16);
}

/* A voice's pitch as the chip hears it: block, number and key in one. */
static uint32_t pitch_of(uint32_t voice)
{
    uint32_t base = voice < 9U ? 0 : 0x100U;

    return (uint32_t) chip[base + 0xB0U + voice % 9U] << 8 | chip[base + 0xA0U + voice % 9U];
}

static uint32_t sounding(uint32_t block, uint32_t number)
{
    return 0x2000U | block << 10 | number;
}

static uint32_t silent(uint32_t block, uint32_t number)
{
    return block << 10 | number;
}

static uint32_t voices_down(uint32_t voices)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < voices; i++) {
        count += (pitch_of(i) & 0x2000U) != 0 && pitch_of(i) != 0xEEEEU;
    }

    return count;
}

static void test_start(void)
{
    start(OPL2);
    host_expect_u32("waves can be chosen", chip[0x01], 0x20);
    host_expect_u32("the keyboard's split", chip[0x08], 0x40);
    host_expect_u32("no rhythm mode", chip[0xBD], 0);
    host_expect_u32("a YM3812 is not asked for a second bank", chip[0x105], 0xEE);
    host_expect_u32("three registers and no more", sent, 3);
    start(OPL3);
    host_expect_u32("a YMF262 opens its second bank", chip[0x105], 1);
    host_expect_u32("no voice of four operators", chip[0x104], 0);
}

static void test_note(void)
{
    start(OPL2);
    send(CONTROLLER, 7, 127);
    send(NOTE_ON, 60, 127);
    host_expect_u32("the modulator's character", chip[0x20], 0x20);
    host_expect_u32("its attack", chip[0x60], 0x21);
    host_expect_u32("its release", chip[0x80], 0x22);
    host_expect_u32("its wave", chip[0xE0], 3);
    host_expect_u32("its level is the instrument's", chip[0x40], 0x51);
    host_expect_u32("the carrier's character", chip[0x23], 0x27);
    host_expect_u32("its attack", chip[0x63], 0x28);
    host_expect_u32("its release", chip[0x83], 0x29);
    host_expect_u32("its wave", chip[0xE3], 2);
    host_expect_u32("its level at the loudest", chip[0x43], 0x85);
    host_expect_u32("both sides", chip[0xC0], 0x36);
    host_expect_u32("key 60", pitch_of(0), sounding(4, 345));

    uint32_t before = sent;

    send(NOTE_ON | 1U, 72, 127);
    host_expect_u32("the second voice's registers", pitch_of(1), sounding(5, 345));
    host_expect_u32("the first goes on", pitch_of(0), sounding(4, 345));
    send(NOTE_OFF, 60, 64);
    host_expect_u32("let go, it keeps its pitch", pitch_of(0), silent(4, 345));
    send(NOTE_ON | 1U, 72, 0);
    host_expect_u32("a velocity of 0 lets go too", pitch_of(1), silent(5, 345));
    before = sent;
    send(NOTE_OFF, 60, 64);
    host_expect_u32("a key that is not down is nothing", sent, before);

    start(OPL2);
    send(NOTE_ON, 60, 1);
    send(NOTE_ON, 62, 100);
    before = sent;
    send(NOTE_OFF | 1U, 60, 0);
    send(NOTE_OFF, 61, 0);
    host_expect_u32("another channel's key and another key let nothing go", sent, before);
    host_expect_u32("the softest velocity sounds", pitch_of(0), sounding(4, 345));
    send(NOTE_ON, 62, 100);
    host_expect_u32("a key pressed again is let go first", pitch_of(1), silent(4, 387));
    host_expect_u32("and sounds once", voices_down(OPL2), 2);
    host_expect_u32("the other goes on", pitch_of(0), sounding(4, 345));
}

/* A key pressed again before it is let go: the first end is the older press's. */
static void test_pressed_twice(void)
{
    start(OPL2);
    send(NOTE_ON, 62, 100);
    send(NOTE_ON, 62, 100);
    send(NOTE_OFF, 62, 0);
    host_expect_u32("the older press's end lets nothing go", pitch_of(1), sounding(4, 387));
    send(NOTE_OFF, 62, 0);
    host_expect_u32("the newer one's does", pitch_of(1), silent(4, 387));
    send(NOTE_OFF, 62, 0);
    send(NOTE_ON, 62, 100);
    send(NOTE_OFF, 62, 0);
    host_expect_u32("an end too many is not owed to the next press", voices_down(OPL2), 0);

    start(OPL2);
    send(NOTE_ON, 62, 100);
    send(NOTE_ON, 62, 100);
    send(NOTE_ON | 1U, 62, 100);
    send(NOTE_ON, 63, 100);
    send(NOTE_OFF | 1U, 62, 0);
    send(NOTE_OFF, 63, 0);
    host_expect_u32("another channel and another key have presses of their own", voices_down(OPL2),
                    1);
    send(NOTE_ON | DRUMS, 36, 100);
    send(NOTE_ON | DRUMS, 36, 100);
    send(NOTE_OFF | DRUMS, 36, 0);
    host_expect_u32("a drum counts them too", voices_down(OPL2), 2);

    /* What lets go of every key forgets how often each was pressed. */
    for (uint32_t channel = 0; channel < 16U; channel += 5U) {
        for (uint32_t way = 0; way < 4U; way++) {
            start(OPL2);
            send(NOTE_ON | channel, 62, 100);
            send(NOTE_ON | channel, 62, 100);
            if (way == 0) {
                send(CONTROLLER | channel, 120, 0);
            } else if (way == 1U) {
                send(CONTROLLER | channel, 123, 0);
            } else if (way == 2U) {
                fm_synth_let_go(&synth);
            } else {
                start(OPL2);
            }
            send(NOTE_ON | channel, 62, 100);
            send(NOTE_OFF | channel, 62, 0);
            host_expect_u32("nothing is owed after every key was let go", voices_down(OPL2), 0);
        }
    }
    start(OPL2);
    send(NOTE_ON | 1U, 0, 100);
    send(NOTE_ON | 1U, 0, 100);
    send(CONTROLLER, 120, 0);
    send(CONTROLLER, 123, 0);
    send(NOTE_OFF | 1U, 0, 0);
    host_expect_u32("another channel's order forgets nothing here", voices_down(OPL2), 1);

    start(OPL2);
    for (uint32_t i = 0; i < 256U; i++) {
        send(NOTE_ON, 62, 100);
    }
    send(NOTE_OFF, 62, 0);
    host_expect_u32("one end is not enough for 256 presses", voices_down(OPL2), 1);
    for (uint32_t i = 1; i < 256U; i++) {
        send(NOTE_OFF, 62, 0);
    }
    host_expect_u32("as many ends are", voices_down(OPL2), 0);
}

/* A YM3812 has four of the eight waves the bank was made for. */
static void test_waves(void)
{
    static const uint8_t stand_in[8] = {0, 1, 2, 3, 1, 1, 0, 2};

    for (uint32_t wave = 0; wave < 8U; wave++) {
        uint32_t other = 7U - wave;

        record(LOUD)[4 + 3] = (uint8_t) wave;
        record(LOUD)[4 + 10] = (uint8_t) other;
        start(OPL2);
        send(PROGRAM, LOUD, 0);
        send(NOTE_ON, 60, 100);
        host_expect_u32("a YM3812's wave for a modulator", chip[0xE0], stand_in[wave]);
        host_expect_u32("and for a carrier", chip[0xE3], stand_in[other]);
        start(OPL3);
        send(PROGRAM, LOUD, 0);
        send(NOTE_ON, 60, 100);
        host_expect_u32("a YMF262 has them all", chip[0xE0], wave);
        host_expect_u32("the carrier's too", chip[0xE3], other);
    }
    set_part(record(LOUD) + 4, 0x70, 0x06, 0);
    record(LOUD)[4 + 12] = 0;
}

/* Which registers belong to which voice, on both of a YMF262's banks. */
static void test_registers(void)
{
    static const uint8_t used[4] = {0x20, 0x60, 0x80, 0xE0};
    /* What set_part gives them: of the last byte, the wave's three bits. */
    static const uint8_t modulators[4] = {0x20, 0x21, 0x22, 3};
    static const uint8_t carriers[4] = {0x27, 0x28, 0x29, 2};
    uint32_t others = 0;

    start(OPL3);
    for (uint32_t i = 0; i < OPL3; i++) {
        send(NOTE_ON, 40 + i, 100);
    }
    for (uint32_t i = 0; i < OPL3; i++) {
        uint32_t bank_base = i < 9U ? 0 : 0x100U;
        uint32_t modulator = bank_base + i % 9U / 3U * 8U + i % 3U;

        for (uint32_t j = 0; j < 4U; j++) {
            host_expect_u32("a modulator's register", chip[modulator + used[j]], modulators[j]);
            host_expect_u32("a carrier's register", chip[modulator + 3U + used[j]], carriers[j]);
        }
        host_expect_u32("a voice's connection", chip[bank_base + 0xC0U + i % 9U], 0x36);
    }
    for (uint32_t i = 0x20; i < 0x40U; i++) {
        others += (chip[i] != 0xEE) + (chip[0x100U + i] != 0xEE);
    }
    host_expect_u32("and no register more", others, 2U * OPL3);
}

static void test_pitches(void)
{
    static const uint16_t octave[12] = {345, 365, 387, 410, 435, 460, 488, 517, 547, 580, 615, 651};
    static const struct
    {
        uint32_t key;
        uint32_t block;
        uint32_t number;
    } known[] = {{0, 0, 172},   {11, 0, 326},  {12, 0, 345},  {23, 0, 651},
                 {24, 1, 345},  {72, 5, 345},  {107, 7, 651}, {108, 7, 690},
                 {114, 7, 975}, {115, 7, 517}, {127, 7, 517}};

    for (uint32_t i = 0; i < 12U; i++) {
        start(OPL2);
        send(NOTE_ON, 60 + i, 100);
        host_expect_u32("a key of the octave from 60", pitch_of(0), sounding(4, octave[i]));
    }

    for (uint32_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        start(OPL2);
        send(NOTE_ON, known[i].key, 100);
        host_expect_u32("a key's pitch", pitch_of(0), sounding(known[i].block, known[i].number));
    }
    start(OPL2);
    send(PROGRAM, LOWER, 0);
    send(NOTE_ON, 72, 100);
    host_expect_u32("an instrument an octave lower", pitch_of(0), sounding(4, 345));
    send(PROGRAM, ONE_PITCH, 0);
    send(NOTE_ON, 40, 100);
    host_expect_u32("one with a single pitch", pitch_of(1), sounding(4, 580));

    start(OPL2);
    send(PROGRAM, LOWER, 0);
    send(NOTE_ON, 0, 100);
    host_expect_u32("below the lowest key, the lowest", pitch_of(0), sounding(0, 172));
    send(NOTE_OFF, 0, 0);
    host_expect_u32("let go, it keeps that too", pitch_of(0), silent(0, 172));

    /* The chip's highest number, and one 256th of a semitone more. */
    start(OPL2);
    send(NOTE_ON, 114, 100);
    send(WHEEL, 0x30, 0x5A);
    host_expect_u32("the highest pitch there is", pitch_of(0), sounding(7, 1023));
    send(WHEEL, 0x40, 0x5A);
    host_expect_u32("past it, an octave lower", pitch_of(0), sounding(7, 512));
}

static void test_wheel(void)
{
    start(OPL2);
    send(NOTE_ON, 60, 100);
    send(WHEEL, 0x7F, 0x7F);
    host_expect_u32("two semitones up", pitch_of(0), sounding(4, 387));
    send(WHEEL, 0, 0);
    host_expect_u32("two down", pitch_of(0), sounding(3, 615));
    send(WHEEL, 0, 0x40);
    host_expect_u32("and back", pitch_of(0), sounding(4, 345));
    send(CONTROLLER, 101, 0);
    send(CONTROLLER, 100, 0);
    send(CONTROLLER, 6, 12);
    send(WHEEL, 0, 0);
    host_expect_u32("a range of an octave", pitch_of(0), sounding(3, 345));
    send(CONTROLLER, 99, 0);
    send(CONTROLLER, 98, 0);
    send(CONTROLLER, 6, 2);
    host_expect_u32("a parameter of a maker's is not the wheel's", pitch_of(0), sounding(3, 345));
    send(NOTE_ON | 1U, 60, 100);
    host_expect_u32("another channel has its own wheel", pitch_of(1), sounding(4, 345));

    start(OPL2);
    send(NOTE_ON, 60, 100);
    send(CONTROLLER, 101, 0);
    send(CONTROLLER, 100, 1);
    send(CONTROLLER, 6, 12);
    send(WHEEL, 0, 0);
    host_expect_u32("the fine tuning is not the wheel's range", pitch_of(0), sounding(3, 615));
    send(CONTROLLER, 100, 0);
    send(CONTROLLER, 101, 1);
    send(CONTROLLER, 6, 12);
    host_expect_u32("nor is a parameter of another page", pitch_of(0), sounding(3, 615));
    send(CONTROLLER, 101, 0);
    send(CONTROLLER, 6, 127);
    send(WHEEL, 0x40, 0x40);
    host_expect_u32("the widest range", pitch_of(0), sounding(4, 365));
    send(CONTROLLER, 121, 0);
    host_expect_u32("the controllers' reset puts the wheel back", pitch_of(0), sounding(4, 345));
    send(CONTROLLER, 6, 2);
    send(WHEEL, 0x40, 0x40);
    host_expect_u32("not the range, nor is data entry its any more", pitch_of(0), sounding(4, 365));
}

/*
 * How much a value of 7 bits quietens, in steps of 0.75 dB, as measured on
 * Windows 95: each pair is the first value with so many steps.
 */
static uint32_t steps_of(uint32_t value)
{
    static const uint8_t from[][2] = {
        {1, 40},  {4, 36},  {8, 32},  {12, 28}, {16, 23}, {20, 21}, {24, 19}, {28, 17},
        {32, 15}, {36, 14}, {40, 13}, {44, 12}, {48, 11}, {52, 10}, {56, 9},  {60, 8},
        {64, 7},  {68, 6},  {72, 5},  {80, 4},  {88, 3},  {96, 2},  {104, 1}, {116, 0},
    };
    uint32_t steps = 63;

    for (uint32_t i = 0; i < sizeof(from) / sizeof(from[0]); i++) {
        if (value >= from[i][0]) {
            steps = from[i][1];
        }
    }

    return steps;
}

static void test_loudness(void)
{
    for (uint32_t volume = 0; volume <= 127U; volume += 1U + 62U * (volume != 0)) {
        start(OPL2);
        send(PROGRAM, LOUD, 0);
        send(CONTROLLER, 7, volume);
        for (uint32_t velocity = 1; velocity < 128U; velocity++) {
            uint32_t steps = steps_of(velocity) + steps_of(volume);

            send(NOTE_ON, 60, velocity);
            send(CONTROLLER, 120, 0);
            send(CONTROLLER, 11, 126);
            send(CONTROLLER, 11, 127);
            for (uint32_t i = 0; i < OPL2; i++) {
                if (synth.voices[i].part != NULL && synth.voices[i].velocity == velocity) {
                    uint32_t at = 0x43U + i / 3U * 8U + i % 3U;

                    host_expect_u32("a velocity's loudness", chip[at],
                                    0x80U | (steps < 63U ? steps : 63U));
                }
            }
        }
    }
}

static void test_levels(void)
{
    start(OPL2);
    send(CONTROLLER, 7, 127);
    send(NOTE_ON, 60, 64);
    host_expect_u32("half the velocity, 5 decibels", chip[0x43], 0x80 | (5 + 7));
    host_expect_u32("the modulator only colours", chip[0x40], 0x51);
    send(CONTROLLER, 7, 64);
    host_expect_u32("half the volume, 5 more", chip[0x43], 0x80 | (5 + 14));
    send(CONTROLLER, 11, 64);
    host_expect_u32("half the expression, 5 more", chip[0x43], 0x80 | (5 + 21));
    send(CONTROLLER, 7, 1);
    send(CONTROLLER, 11, 1);
    host_expect_u32("never past silence", chip[0x43], 0x80 | 63);
    send(CONTROLLER, 11, 127);
    send(CONTROLLER, 7, 0);
    host_expect_u32("no volume is silence", chip[0x43], 0x80 | 63);
    send(CONTROLLER, 7, 127);
    fm_synth_set_volume(&synth, 0x8000);
    host_expect_u32("half the whole output's volume, 6 decibels", chip[0x43], 0x80 | (5 + 7 + 8));
    send(PROGRAM, BOTH_HEARD, 0);
    fm_synth_set_volume(&synth, 0xFFFF);
    send(NOTE_ON, 62, 64);
    host_expect_u32("a modulator that is heard goes with it", chip[0x41], 0x40 | (0x11 + 7));

    /*
     * What Windows 95 sets a Sound Blaster 16's mixer to, measured there, by the
     * volume's upper five bits: decibels under the loudest. The chip comes within
     * half a step of 0.75 dB of all but the first, which is silence.
     */
    static const uint8_t decibels[32] = {
        62, 38, 30, 26, 22, 20, 18, 16, 14, 12, 12, 10, 10, 8, 8, 8,
        6,  6,  6,  4,  4,  4,  2,  2,  2,  2,  2,  0,  0,  0, 0, 0,
    };
    uint32_t right = 0;

    start(OPL2);
    send(CONTROLLER, 7, 127);
    send(NOTE_ON, 60, 127);

    uint32_t whole = chip[0x43] & 63U;

    fm_synth_set_volume(&synth, 0x7FF);
    host_expect_u32("the lowest volume is silence", chip[0x43] & 63U, 63);
    for (uint32_t i = 1; i < 32; i++) {
        uint32_t first;

        fm_synth_set_volume(&synth, i << 11);
        first = chip[0x43];
        fm_synth_set_volume(&synth, i << 11 | 0x7FF);

        uint32_t eighths = ((chip[0x43] & 63U) - whole) * 6U;

        right += first == chip[0x43] && eighths + 3U >= decibels[i] * 8U &&
                 eighths <= decibels[i] * 8U + 3U;
    }
    host_expect_u32("the others as the mixer's", right, 31);

    /* A start puts back what the last player set. */
    fm_synth_set_volume(&synth, 0x8000);
    start(OPL2);
    send(NOTE_ON, 60, 100);
    host_expect_u32("volume 100 at the start, and velocity 100", chip[0x43], 0x80 | (5 + 4));
}

static void test_sides(void)
{
    start(OPL3);
    send(CONTROLLER, 10, 0);
    send(NOTE_ON, 60, 100);
    host_expect_u32("the left side", chip[0xC0], 0x16);
    send(CONTROLLER, 10, 127);
    host_expect_u32("moved to the right while it sounds", chip[0xC0], 0x26);
    send(CONTROLLER, 10, 64);
    host_expect_u32("the middle", chip[0xC0], 0x36);
    send(CONTROLLER, 10, 47);
    host_expect_u32("the left's up to 47", chip[0xC0], 0x16);
    send(CONTROLLER, 10, 48);
    host_expect_u32("both's from there", chip[0xC0], 0x36);
    send(CONTROLLER, 10, 80);
    host_expect_u32("up to 80", chip[0xC0], 0x36);
    send(CONTROLLER, 10, 81);
    host_expect_u32("the rest is the right's", chip[0xC0], 0x26);
}

static void test_pedal(void)
{
    start(OPL2);
    send(CONTROLLER, 64, 127);
    send(NOTE_ON, 60, 100);
    send(NOTE_ON, 64, 100);
    send(NOTE_OFF, 60, 0);
    host_expect_u32("the pedal holds a key let go", pitch_of(0), sounding(4, 345));
    send(CONTROLLER, 64, 0);
    host_expect_u32("until it is let go", pitch_of(0), silent(4, 345));
    host_expect("a key still down stays down", (pitch_of(1) & 0x2000U) != 0);
    send(CONTROLLER, 64, 127);
    send(NOTE_OFF, 64, 0);
    send(CONTROLLER, 121, 0);
    host_expect("the controllers' reset lets go of the pedal", (pitch_of(1) & 0x2000U) == 0);
    send(NOTE_ON, 65, 100);
    send(NOTE_OFF, 65, 0);
    host_expect_u32("and a key after it is not held", voices_down(OPL2), 0);

    start(OPL2);
    send(CONTROLLER, 64, 63);
    send(NOTE_ON, 60, 100);
    send(NOTE_OFF, 60, 0);
    host_expect_u32("at 63 the pedal is up", voices_down(OPL2), 0);
    send(CONTROLLER, 64, 64);
    send(NOTE_ON, 60, 100);
    send(NOTE_OFF, 60, 0);
    host_expect_u32("at 64 it is down", voices_down(OPL2), 1);
    send(NOTE_ON, 60, 100);
    host_expect_u32("a key that only the pedal holds, pressed again, sounds once",
                    voices_down(OPL2), 1);
    send(CONTROLLER | 1U, 64, 0);
    send(NOTE_OFF, 60, 0);
    host_expect_u32("another channel's pedal is another", voices_down(OPL2), 1);
}

static void test_two_voices(void)
{
    start(OPL2);
    send(PROGRAM, TWO_VOICES, 0);
    send(NOTE_ON, 60, 100);
    host_expect_u32("the first voice", pitch_of(0), sounding(4, 345));
    host_expect_u32("the second, half a semitone higher", pitch_of(1), sounding(4, 355));
    host_expect_u32("with its own sound", chip[0x21], 0x50);
    send(NOTE_OFF, 60, 0);
    host_expect_u32("both are let go", voices_down(OPL2), 0);

    for (uint32_t i = 0; i < 3U; i++) {
        record(TWO_VOICES)[2] = (uint8_t) (127U + i);
        start(OPL2);
        send(PROGRAM, TWO_VOICES, 0);
        send(NOTE_ON, 71, 100);
        host_expect_u32("a 64th of a semitone each", pitch_of(1), sounding(4, 650 + i));
        host_expect_u32("the first is where it was", pitch_of(0), sounding(4, 651));
    }
    record(TWO_VOICES)[2] = 128 + 32;
}

static void test_too_many(void)
{
    start(OPL2);
    for (uint32_t i = 0; i < OPL2; i++) {
        send(NOTE_ON, 48 + i, 100);
    }
    host_expect_u32("nine at once", voices_down(OPL2), 9);
    send(NOTE_OFF, 52, 0);
    send(NOTE_OFF, 50, 0);
    send(NOTE_ON, 72, 100);
    host_expect_u32("the voice let go first is taken first", pitch_of(4), sounding(5, 345));
    send(NOTE_ON, 72 + 12, 100);
    host_expect_u32("then the other", pitch_of(2), sounding(6, 345));
    send(NOTE_ON, 72 + 24, 100);
    host_expect_u32("then the oldest that sounds", pitch_of(0), sounding(7, 345));
    slurred = 0;
    send(PROGRAM, LOUD, 0);
    send(NOTE_ON, 72 + 36, 100);
    host_expect_u32("which is the second now", chip[0x21], 0x70);
    host_expect_u32("let go before it sounds again", slurred, 0);

    /* Four notes of two voices, and one voice more: the ninth. */
    start(OPL2);
    send(PROGRAM, TWO_VOICES, 0);
    for (uint32_t i = 0; i < 4U; i++) {
        send(NOTE_ON, 48 + 12 * i, 100);
    }
    send(NOTE_ON, 24, 100);
    host_expect_u32("a second voice takes none that sounds", pitch_of(1), sounding(3, 355));
    send(NOTE_ON, 36, 100);
    host_expect_u32("a note takes the oldest second voice", pitch_of(1), sounding(2, 345));
    host_expect_u32("not its own instrument's older first one", pitch_of(0), sounding(3, 345));
    send(NOTE_ON | 1U, 60, 100);
    host_expect_u32("another instrument's note the next", pitch_of(3), sounding(4, 345));

    /* The oldest of all plays another instrument, the next oldest the new note's. */
    start(OPL2);
    send(NOTE_ON, 48, 100);
    send(PROGRAM | 1U, LOUD, 0);
    send(NOTE_ON | 1U, 48, 100);
    send(NOTE_ON | 1U, 60, 100);
    for (uint32_t i = 3; i < OPL2; i++) {
        send(NOTE_ON, 48 + i, 100);
    }
    send(NOTE_ON | 1U, 72, 100);
    host_expect_u32("a note takes the oldest of its own instrument", pitch_of(1), sounding(5, 345));
    host_expect_u32("not the oldest of all", pitch_of(0), sounding(3, 345));
    host_expect_u32("nor a younger one of its own", pitch_of(2), sounding(4, 345));
    send(NOTE_OFF, 50 + 5, 0);
    send(NOTE_ON | 1U, 84, 100);
    host_expect_u32("a voice let go goes before it", pitch_of(7), sounding(6, 345));

    start(OPL3);
    for (uint32_t i = 0; i < OPL3; i++) {
        send(NOTE_ON, 40 + i, 100);
    }
    host_expect_u32("eighteen on a YMF262", voices_down(OPL3), 18);
}

static void test_drums(void)
{
    start(OPL2);
    send(NOTE_ON | DRUMS, 34, 100);
    send(NOTE_ON | DRUMS, 82, 100);
    host_expect_u32("no drum outside General MIDI's", voices_down(OPL2), 0);
    send(NOTE_ON | DRUMS, 35, 100);
    send(NOTE_ON | DRUMS, 81, 100);
    host_expect_u32("its first and its last", voices_down(OPL2), 2);
    start(OPL2);
    record(DRUM_36)[4] = 0x99;
    send(NOTE_ON | DRUMS, 36, 100);
    host_expect_u32("a drum is chosen by its key", chip[0x20], 0x99);
    host_expect_u32("and sounds at one pitch", pitch_of(0), sounding(4, 345));
    send(NOTE_ON | DRUMS, 38, 100);
    host_expect_u32("or at its own", pitch_of(1), sounding(5, 580));
    send(PROGRAM | DRUMS, 5, 0);
    send(NOTE_ON | DRUMS, 36, 100);
    host_expect_u32("a program changes no drum", chip[0x22], 0x99);
    host_expect_u32("pressed again, it sounds once", voices_down(OPL2), 2);
    record(DRUM_36)[4] = 0x20;
}

static void test_silence(void)
{
    start(OPL2);
    send(NOTE_ON, 60, 100);
    send(NOTE_ON | 1U, 62, 100);
    send(CONTROLLER, 123, 0);
    host_expect_u32("all notes off is its channel's", voices_down(OPL2), 1);
    send(CONTROLLER | 1U, 120, 0);
    host_expect_u32("all sound off lets go", voices_down(OPL2), 0);
    host_expect_u32("and cuts what dies away", chip[0x44], 0x3F);
    host_expect("the first channel's still dies away", chip[0x43] != 0x3F);

    for (uint32_t i = 123; i < 128U; i++) {
        start(OPL2);
        send(NOTE_ON, 60, 100);
        send(CONTROLLER, i, 0);
        host_expect_u32("the mode messages let go too", voices_down(OPL2), 0);
    }
    start(OPL2);
    send(NOTE_ON, 60, 100);
    send(CONTROLLER, 122, 0);
    host_expect_u32("but for the local keyboard's", voices_down(OPL2), 1);

    for (uint32_t channel = 0; channel < 16U; channel += 5U) {
        start(OPL2);
        send(PROGRAM | channel, LOWER, 0);
        send(CONTROLLER | channel, 64, 127);
        send(NOTE_ON | channel, 72, 100);
        send(NOTE_OFF | channel, 72, 0);
        fm_synth_let_go(&synth);
        host_expect_u32("every key up, a pedal's too", pitch_of(0), silent(4, 345));
        send(NOTE_ON | channel, 72, 100);
        host_expect_u32("the channels stay as they were", pitch_of(1), sounding(4, 345));

        uint32_t level = chip[0x44];

        send(CONTROLLER | channel, 7, 20);
        send(WHEEL | channel, 0x7F, 0x7F);
        fm_synth_reset(&synth);
        host_expect_u32("a reset lets go too", voices_down(OPL2), 0);
        send(NOTE_ON | channel, 72, 100);
        host_expect_u32("the wheel is back, the instrument stays", pitch_of(2), sounding(4, 345));
        host_expect_u32("the volume is back", chip[0x45], level);
        fm_synth_set_volume(&synth, 0);
        host_expect_u32("silent as a whole", chip[0x45], 0x80 | 63);
        send(NOTE_OFF | channel, 72, 0);
        host_expect_u32("and no pedal holds it", pitch_of(2), silent(4, 345));
    }

    /* Opened again, the synthesizer knows nothing of what the chip held or played. */
    start(OPL2);
    send(NOTE_ON, 60, 100);

    uint32_t written = sent;

    start(OPL2);
    send(NOTE_ON, 60, 100);
    host_expect_u32("a new start writes everything again", sent, written);
    host_expect_u32("to the first voice", pitch_of(0), sounding(4, 345));
}

static void test_no_waste(void)
{
    start(OPL2);
    send(NOTE_ON, 60, 100);
    send(NOTE_OFF, 60, 0);

    uint32_t before = sent;

    send(CONTROLLER, 7, 100);
    send(CONTROLLER, 10, 64);
    send(CONTROLLER, 64, 0);
    host_expect_u32("what a register holds is not sent again", sent, before);
    send(0xF0U, 1, 2);
    send(0xA0U, 60, 100);
    send(0xD0U, 100, 0);
    host_expect_u32("pressure and the system's messages do nothing", sent, before);
}

void test_fm_synth(void)
{
    make_bank();
    test_start();
    test_note();
    test_pressed_twice();
    test_waves();
    test_registers();
    test_pitches();
    test_wheel();
    test_loudness();
    test_levels();
    test_sides();
    test_pedal();
    test_two_voices();
    test_too_many();
    test_drums();
    test_silence();
    test_no_waste();
}
