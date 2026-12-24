/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_FM_SYNTH_H
#define FOREVER95_FM_SYNTH_H

/*
 * A General MIDI synthesizer over an FM chip (ADR-730): MIDI messages in,
 * register writes out. It touches nothing of Windows' and nothing of the
 * chip's own, so that the host tests run it as it is.
 *
 * The instruments are a bank of 175 records of 36 bytes, 128 melodic ones by
 * program and then the drums of keys 35 to 81, each as the games of 1993 kept
 * them:
 *   0 flags, 16 bits: 1 one pitch whatever the key, 4 a second voice
 *   2 the second voice's detune, 128 for none, a 64th of a semitone each
 *   3 the pitch of a sound with one
 *   4 the first voice, 16 bytes, and at 20 the second:
 *     0 the modulator's registers 20h, 60h, 80h, E0h, 40h's scaling and level
 *     6 register C0h, but for the sides an OPL3 plays it on
 *     7 the carrier's six, as the modulator's
 *    14 semitones added to the key, 16 bits, signed
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define FM_BANK_INSTRUMENTS 175U
#define FM_BANK_INSTRUMENT_SIZE 36U
#define FM_BANK_SIZE (FM_BANK_INSTRUMENTS * FM_BANK_INSTRUMENT_SIZE)

#define FM_SYNTH_VOICES 18U
#define FM_SYNTH_CHANNELS 16U
#define FM_SYNTH_KEYS 128U

typedef void (*FmSynthWrite)(void *context, uint32_t number, uint8_t value);

typedef struct
{
    uint8_t program;
    uint8_t volume;
    uint8_t expression;
    uint8_t pan;
    bool pedal;
    /* The wheel from its middle, -8192 to 8191, and how far its ends bend, in semitones. */
    int32_t wheel;
    uint8_t wheel_range;
    /* The registered parameter that data entry sets, 7 bits of each half. */
    uint8_t parameter_high;
    uint8_t parameter_low;
} FmSynthChannel;

typedef enum
{
    /* Silent, or dying away. */
    FmVoiceUp,
    FmVoiceDown,
    /* Its key is up already, and the pedal keeps it down. */
    FmVoiceKept,
} fm_voice_t;

typedef struct
{
    /* Its 16 bytes in the bank; NULL until its first note. */
    const uint8_t *part;
    uint8_t channel;
    uint8_t key;
    uint8_t velocity;
    /* An instrument's second voice: the first to go when a note needs one. */
    bool second;
    fm_voice_t state;
    /* When it was last pressed or let go, by the synthesizer's count. */
    uint32_t since;
    /* In 256ths of a semitone from MIDI key 0, without the wheel. */
    int32_t pitch;
} FmSynthVoice;

typedef struct
{
    const uint8_t *bank;
    FmSynthWrite write;
    void *context;
    uint32_t voice_count;
    uint32_t clock;
    /* How much the whole output's volume quietens every voice, in the chip's steps. */
    uint8_t quieter;
    FmSynthChannel channels[FM_SYNTH_CHANNELS];
    /* How often each key was pressed and not let go of yet. */
    uint8_t presses[FM_SYNTH_CHANNELS][FM_SYNTH_KEYS];
    FmSynthVoice voices[FM_SYNTH_VOICES];
    /* What each register holds, -1 until it is written: the same value is not sent twice. */
    int16_t registers[0x200];
} FmSynth;

/**
 * Set the chip up, freshly reset, and every channel as General MIDI starts
 * it. @p voices is the chip's: 9 for a YM3812, 18 for a YMF262.
 */
void fm_synth_start(FmSynth *synth, const uint8_t *bank, uint32_t voices, FmSynthWrite write,
                    void *context);

/** One MIDI message, its status in the lowest byte, as midiOutShortMsg takes it. */
void fm_synth_message(FmSynth *synth, uint32_t message);

/** The whole output's volume, 0 to FFFFh: a side of midiOutSetVolume's. */
void fm_synth_set_volume(FmSynth *synth, uint32_t volume);

/** Every key up, what the pedals hold too; the channels stay as they are. */
void fm_synth_let_go(FmSynth *synth);

/** Every key up, and every channel as at the start but for its instrument, which it keeps. */
void fm_synth_reset(FmSynth *synth);

#endif /* FOREVER95_FM_SYNTH_H */
