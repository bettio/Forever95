/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fm_synth.h"

/* A YMF262's second bank, and the voices each bank has. */
#define BANK_REGISTERS 0x100U
#define BANK_VOICES 9U

#define REGISTER_WAVE_SELECT 0x01U
#define WAVE_SELECT_ON 0x20U
#define REGISTER_KEYBOARD_SPLIT 0x08U
/* The bit of a pitch that splits the keyboard for the envelopes' rates, as the bank's makers had.
 */
#define SPLIT_BY_THE_TOP_BIT 0x40U
#define REGISTER_CHARACTER 0x20U
#define REGISTER_LEVEL 0x40U
#define REGISTER_ATTACK_DECAY 0x60U
#define REGISTER_SUSTAIN_RELEASE 0x80U
#define REGISTER_PITCH_LOW 0xA0U
#define REGISTER_PITCH_HIGH 0xB0U
#define KEY_DOWN 0x20U
#define REGISTER_RHYTHM 0xBDU
#define REGISTER_CONNECTION 0xC0U
#define BOTH_SOUND 0x01U
#define TO_THE_LEFT 0x10U
#define TO_THE_RIGHT 0x20U
#define REGISTER_WAVE 0xE0U
#define REGISTER_FOUR_OPERATORS 0x104U
#define REGISTER_OPL3_MODE 0x105U
#define CARRIER 3U

#define LEVEL_SILENT 0x3FU

/* A bank record's fields. */
#define FLAGS 0U
#define FLAG_ONE_PITCH 0x01U
#define FLAG_SECOND_VOICE 0x04U
#define DETUNE 2U
#define DETUNE_NONE 128
#define ONE_PITCH 3U
#define FIRST_PART 4U
#define SECOND_PART 20U
#define OPERATOR_SIZE 7U
#define PART_CONNECTION 6U
#define PART_TRANSPOSE 14U
#define OPERATOR_LEVELS 4U

#define DRUM_CHANNEL 9U
#define FIRST_DRUM 35U
#define LAST_DRUM 81U
#define MELODIC_INSTRUMENTS 128U
#define DRUM_PITCH 60

#define SEMITONE 256
#define OCTAVE 12
/* The top of the chip's last block, 1023 there: most of a semitone above key 114. */
#define HIGHEST_PITCH (114 * SEMITONE + 211)

#define VOLUME_AT_START 100U
#define MIDDLE 64U
/* From below here and from here on a sound comes from one side alone. */
#define PAN_LEFT 48U
#define PAN_RIGHT 81U
#define WHEEL_MIDDLE 0x2000
#define WHEEL_RANGE_AT_START 2U
#define PARAMETER_NONE 0x7FU

/* In place of a channel's number. */
#define EVERY_CHANNEL FM_SYNTH_CHANNELS

/* The chip's number for the pitch of keys 12 to 24 in block 0, in 64ths. */
static const uint16_t pitches[OCTAVE + 1] = {
    22072, 23385, 24775, 26248, 27809, 29463, 31215, 33071, 35037, 37121, 39328, 41667, 44144,
};

/*
 * How much a velocity or a volume of 7 bits quietens, in the chip's steps of
 * 0.75 dB, one number for every four values. Measured on Windows 95 at the
 * registers of a Sound Blaster 16's FM chip, for every velocity and volume.
 */
static const uint8_t quieter[32] = {
    40, 36, 32, 28, 23, 21, 19, 17, 15, 14, 13, 12, 11, 10, 9, 8,
    7,  6,  5,  5,  4,  4,  3,  3,  2,  2,  1,  1,  1,  0,  0, 0,
};

/*
 * The same for the whole output's volume, one number for every 2,048 of its
 * 65,536 values. Measured too: Windows 95 sets the card's mixer for it, whose
 * levels are 2 dB apart, and these are the chip's steps nearest to them.
 */
static const uint8_t output_quieter[32] = {
    63, 51, 40, 35, 29, 27, 24, 21, 19, 16, 16, 13, 13, 11, 11, 11,
    8,  8,  8,  5,  5,  5,  3,  3,  3,  3,  3,  0,  0,  0,  0,  0,
};

/*
 * The bank was made for the eight waves of an OPL3. A YM3812 has the first
 * four, and would take the rest for them, two bits of a wave's number being
 * all it reads. These stand in for the rest there: with them, the bank's
 * instruments come nearest to their sound on a YMF262. Half a sine for the two
 * that sound for half a period, the sine for the square, the rectified one for
 * the saw.
 */
static const uint8_t nearest_wave[8] = {0, 1, 2, 3, 1, 1, 0, 2};

/* Each voice's modulator among the operators' registers; its carrier is three on. */
static const uint8_t operators[BANK_VOICES] = {0, 1, 2, 8, 9, 10, 16, 17, 18};

static void put(FmSynth *synth, uint32_t number, uint8_t value)
{
    if (synth->registers[number] != value) {
        synth->registers[number] = value;
        synth->write(synth->context, number, value);
    }
}

static uint32_t bank_of(uint32_t voice)
{
    return voice < BANK_VOICES ? 0 : BANK_REGISTERS;
}

static uint32_t operator_of(uint32_t voice)
{
    return bank_of(voice) + operators[voice % BANK_VOICES];
}

static uint32_t voice_register(uint32_t voice, uint32_t number)
{
    return bank_of(voice) + number + voice % BANK_VOICES;
}

/* What a channel's controllers and its wheel set, but not its instrument. */
static void start_channel(FmSynthChannel *channel)
{
    channel->volume = VOLUME_AT_START;
    channel->expression = 127;
    channel->pan = MIDDLE;
    channel->pedal = false;
    channel->wheel = 0;
    channel->wheel_range = WHEEL_RANGE_AT_START;
    channel->parameter_high = PARAMETER_NONE;
    channel->parameter_low = PARAMETER_NONE;
}

/* The steps for a value of 7 bits. Nothing sounds at 0, where Windows 95 still plays 30 dB down. */
static uint32_t quieter_by(uint32_t value)
{
    return value != 0 ? quieter[value >> 2] : LEVEL_SILENT;
}

/* An operator's level register, quieter than the bank's by @p steps. */
static uint8_t level(const uint8_t *operator_bytes, uint32_t steps)
{
    uint32_t quiet = operator_bytes[OPERATOR_LEVELS + 1U] + steps;

    return (uint8_t) (operator_bytes[OPERATOR_LEVELS] |
                      (quiet < LEVEL_SILENT ? quiet : LEVEL_SILENT));
}

static void set_levels(FmSynth *synth, uint32_t index)
{
    const FmSynthVoice *voice = &synth->voices[index];
    const FmSynthChannel *channel = &synth->channels[voice->channel];
    uint32_t steps = quieter_by(voice->velocity) + quieter_by(channel->volume) +
                     quieter_by(channel->expression) + synth->quieter;
    bool both = (voice->part[PART_CONNECTION] & BOTH_SOUND) != 0;
    uint32_t at = operator_of(index) + REGISTER_LEVEL;

    put(synth, at, level(voice->part, both ? steps : 0));
    put(synth, at + CARRIER, level(voice->part + OPERATOR_SIZE, steps));
}

static void set_connection(FmSynth *synth, uint32_t index)
{
    const FmSynthVoice *voice = &synth->voices[index];
    uint8_t pan = synth->channels[voice->channel].pan;
    uint32_t sides = pan < PAN_LEFT     ? TO_THE_LEFT
                     : pan >= PAN_RIGHT ? TO_THE_RIGHT
                                        : TO_THE_LEFT | TO_THE_RIGHT;

    put(synth, voice_register(index, REGISTER_CONNECTION),
        (uint8_t) (voice->part[PART_CONNECTION] | sides));
}

/* The voice's pitch with its channel's wheel, and its key down or up. */
static void set_pitch(FmSynth *synth, uint32_t index)
{
    const FmSynthVoice *voice = &synth->voices[index];
    const FmSynthChannel *channel = &synth->channels[voice->channel];
    int32_t bent = channel->wheel * channel->wheel_range / (WHEEL_MIDDLE / SEMITONE);
    int32_t pitch = voice->pitch + bent;

    while (pitch > HIGHEST_PITCH) {
        pitch -= OCTAVE * SEMITONE;
    }
    if (pitch < 0) {
        pitch = 0;
    }

    uint32_t key = (uint32_t) pitch / SEMITONE;
    uint32_t part = (uint32_t) pitch % SEMITONE;
    uint32_t from = pitches[key % OCTAVE];
    uint32_t number = from + (pitches[key % OCTAVE + 1U] - from) * part / SEMITONE;
    uint32_t octave = key / OCTAVE;
    uint32_t block = octave == 0 ? 0 : octave - 1U;

    if (octave == 0) {
        number /= 2U;
    }
    if (block > 7U) {
        block = 7U;
        number *= 2U;
    }
    number = (number + 32U) / 64U;
    put(synth, voice_register(index, REGISTER_PITCH_LOW), (uint8_t) number);
    put(synth, voice_register(index, REGISTER_PITCH_HIGH),
        (uint8_t) (number >> 8 | block << 2 | (voice->state != FmVoiceUp ? KEY_DOWN : 0)));
}

static void let_go(FmSynth *synth, uint32_t index)
{
    FmSynthVoice *voice = &synth->voices[index];

    voice->state = FmVoiceUp;
    voice->since = ++synth->clock;
    set_pitch(synth, index);
}

/*
 * The voice for a new sound: the one let go longest ago, which has had the
 * longest to die away; for want of one, and only for an instrument's first
 * voice, the oldest second voice, and then the oldest that plays the same
 * instrument, else the oldest of all. The voice count for none.
 */
static uint32_t find_voice(const FmSynth *synth, const uint8_t *part, bool second)
{
    uint32_t found = synth->voice_count;
    uint32_t found_rank = 0;

    for (uint32_t i = 0; i < synth->voice_count; i++) {
        const FmSynthVoice *voice = &synth->voices[i];
        uint32_t rank = voice->state == FmVoiceUp ? 4U
                        : voice->second           ? 3U
                        : voice->part == part     ? 2U
                                                  : 1U;

        if ((second && rank != 4U) || rank < found_rank) {
            continue;
        }
        if (rank > found_rank || voice->since < synth->voices[found].since) {
            found = i;
            found_rank = rank;
        }
    }

    return found;
}

static void press(FmSynth *synth, uint32_t number, uint32_t key, uint32_t velocity,
                  const uint8_t *instrument, bool second)
{
    const uint8_t *part = instrument + (second ? SECOND_PART : FIRST_PART);
    uint32_t index = find_voice(synth, part, second);

    if (index == synth->voice_count) {
        return;
    }

    FmSynthVoice *voice = &synth->voices[index];
    int32_t pitch = (int32_t) key;

    if (voice->state != FmVoiceUp) {
        let_go(synth, index);
    }
    if ((instrument[FLAGS] & FLAG_ONE_PITCH) != 0) {
        pitch = instrument[ONE_PITCH];
    } else if (number == DRUM_CHANNEL) {
        pitch = DRUM_PITCH;
    }
    pitch += (int16_t) (part[PART_TRANSPOSE] | part[PART_TRANSPOSE + 1U] << 8);
    pitch *= SEMITONE;
    if (second) {
        pitch += (instrument[DETUNE] - DETUNE_NONE) * (SEMITONE / 64);
    }
    voice->part = part;
    voice->channel = (uint8_t) number;
    voice->key = (uint8_t) key;
    voice->velocity = (uint8_t) velocity;
    voice->second = second;
    voice->state = FmVoiceDown;
    voice->since = ++synth->clock;
    voice->pitch = pitch;

    for (uint32_t i = 0; i < 2U; i++) {
        const uint8_t *bytes = part + i * OPERATOR_SIZE;
        uint32_t at = operator_of(index) + i * CARRIER;
        uint8_t wave = bytes[3] % 8U;

        put(synth, at + REGISTER_CHARACTER, bytes[0]);
        put(synth, at + REGISTER_ATTACK_DECAY, bytes[1]);
        put(synth, at + REGISTER_SUSTAIN_RELEASE, bytes[2]);
        put(synth, at + REGISTER_WAVE,
            synth->voice_count > BANK_VOICES ? wave : nearest_wave[wave]);
    }
    set_connection(synth, index);
    set_levels(synth, index);
    set_pitch(synth, index);
}

static void note_off(FmSynth *synth, uint32_t number, uint32_t key)
{
    uint8_t *presses = &synth->presses[number][key];

    /* The end of an older press: many files strike a key again before they let go of it. */
    if (*presses > 1U) {
        (*presses)--;
        return;
    }
    *presses = 0;
    for (uint32_t i = 0; i < synth->voice_count; i++) {
        FmSynthVoice *voice = &synth->voices[i];

        if (voice->state != FmVoiceDown || voice->channel != number || voice->key != key) {
            continue;
        }
        if (synth->channels[number].pedal) {
            voice->state = FmVoiceKept;
        } else {
            let_go(synth, i);
        }
    }
}

static void note_on(FmSynth *synth, uint32_t number, uint32_t key, uint32_t velocity)
{
    uint32_t record = synth->channels[number].program;

    if (number == DRUM_CHANNEL) {
        if (key < FIRST_DRUM || key > LAST_DRUM) {
            return;
        }
        record = MELODIC_INSTRUMENTS + key - FIRST_DRUM;
    }
    if (synth->presses[number][key] < UINT8_MAX) {
        synth->presses[number][key]++;
    }
    /* A key pressed again before it is let go sounds once, anew. */
    for (uint32_t i = 0; i < synth->voice_count; i++) {
        const FmSynthVoice *voice = &synth->voices[i];

        if (voice->state != FmVoiceUp && voice->channel == number && voice->key == key) {
            let_go(synth, i);
        }
    }

    const uint8_t *instrument = synth->bank + record * FM_BANK_INSTRUMENT_SIZE;

    press(synth, number, key, velocity, instrument, false);
    if ((instrument[FLAGS] & FLAG_SECOND_VOICE) != 0) {
        press(synth, number, key, velocity, instrument, true);
    }
}

static void forget_presses(FmSynth *synth, uint32_t number)
{
    for (uint32_t key = 0; key < FM_SYNTH_KEYS; key++) {
        synth->presses[number][key] = 0;
    }
}

/* What a channel's change asks of its voices, those dying away too. */
typedef void (*ChangeVoice)(FmSynth *synth, uint32_t index);

static void change_voices(FmSynth *synth, uint32_t number, ChangeVoice change)
{
    for (uint32_t i = 0; i < synth->voice_count; i++) {
        const FmSynthVoice *voice = &synth->voices[i];

        if (voice->part != NULL && (number == EVERY_CHANNEL || voice->channel == number)) {
            change(synth, i);
        }
    }
}

static void let_go_if_down(FmSynth *synth, uint32_t index)
{
    if (synth->voices[index].state != FmVoiceUp) {
        let_go(synth, index);
    }
}

static void let_go_of_the_pedal(FmSynth *synth, uint32_t index)
{
    if (synth->voices[index].state == FmVoiceKept) {
        let_go(synth, index);
    }
}

static void cut(FmSynth *synth, uint32_t index)
{
    uint32_t at = operator_of(index) + REGISTER_LEVEL;

    let_go_if_down(synth, index);
    put(synth, at, LEVEL_SILENT);
    put(synth, at + CARRIER, LEVEL_SILENT);
}

static void controller(FmSynth *synth, uint32_t number, uint32_t which, uint32_t value)
{
    FmSynthChannel *channel = &synth->channels[number];

    switch (which) {
    case 6: /* Data entry: only the wheel's range is kept. */
        if (channel->parameter_high == 0 && channel->parameter_low == 0) {
            channel->wheel_range = (uint8_t) value;
            change_voices(synth, number, set_pitch);
        }
        break;
    case 7:
        channel->volume = (uint8_t) value;
        change_voices(synth, number, set_levels);
        break;
    case 10:
        channel->pan = (uint8_t) value;
        change_voices(synth, number, set_connection);
        break;
    case 11:
        channel->expression = (uint8_t) value;
        change_voices(synth, number, set_levels);
        break;
    case 64:
        channel->pedal = value >= MIDDLE;
        if (!channel->pedal) {
            change_voices(synth, number, let_go_of_the_pedal);
        }
        break;
    case 98: /* A parameter that is not registered: data entry is not for the wheel. */
    case 99:
        channel->parameter_high = PARAMETER_NONE;
        channel->parameter_low = PARAMETER_NONE;
        break;
    case 100:
        channel->parameter_low = (uint8_t) value;
        break;
    case 101:
        channel->parameter_high = (uint8_t) value;
        break;
    case 120: /* All sound off. */
        forget_presses(synth, number);
        change_voices(synth, number, cut);
        break;
    case 121: /* The controllers as at the start, but the volume and the pan. */
        channel->expression = 127;
        channel->pedal = false;
        channel->wheel = 0;
        channel->parameter_high = PARAMETER_NONE;
        channel->parameter_low = PARAMETER_NONE;
        change_voices(synth, number, let_go_of_the_pedal);
        change_voices(synth, number, set_levels);
        change_voices(synth, number, set_pitch);
        break;
    case 123: /* All notes off, and the mode messages after it, which mean it too. */
    case 124:
    case 125:
    case 126:
    case 127:
        forget_presses(synth, number);
        change_voices(synth, number, let_go_if_down);
        break;
    default:
        break;
    }
}

void fm_synth_message(FmSynth *synth, uint32_t message)
{
    uint32_t number = message & 0x0FU;
    uint32_t first = (message >> 8) & 0x7FU;
    uint32_t second = (message >> 16) & 0x7FU;

    switch (message & 0xF0U) {
    case 0x80U:
        note_off(synth, number, first);
        break;
    case 0x90U:
        if (second == 0) {
            note_off(synth, number, first);
        } else {
            note_on(synth, number, first, second);
        }
        break;
    case 0xB0U:
        controller(synth, number, first, second);
        break;
    case 0xC0U:
        synth->channels[number].program = (uint8_t) first;
        break;
    case 0xE0U:
        synth->channels[number].wheel = (int32_t) (second << 7 | first) - WHEEL_MIDDLE;
        change_voices(synth, number, set_pitch);
        break;
    default: /* A key's or a channel's pressure, which no instrument follows, and the system's. */
        break;
    }
}

void fm_synth_set_volume(FmSynth *synth, uint32_t volume)
{
    synth->quieter = output_quieter[volume >> 11];
    change_voices(synth, EVERY_CHANNEL, set_levels);
}

void fm_synth_let_go(FmSynth *synth)
{
    for (uint32_t i = 0; i < FM_SYNTH_CHANNELS; i++) {
        forget_presses(synth, i);
    }
    change_voices(synth, EVERY_CHANNEL, let_go_if_down);
}

void fm_synth_reset(FmSynth *synth)
{
    fm_synth_let_go(synth);
    for (uint32_t i = 0; i < FM_SYNTH_CHANNELS; i++) {
        start_channel(&synth->channels[i]);
    }
}

void fm_synth_start(FmSynth *synth, const uint8_t *bank, uint32_t voices, FmSynthWrite write,
                    void *context)
{
    synth->bank = bank;
    synth->write = write;
    synth->context = context;
    synth->voice_count = voices;
    synth->clock = 0;
    synth->quieter = 0;
    for (uint32_t i = 0; i < sizeof(synth->registers) / sizeof(synth->registers[0]); i++) {
        synth->registers[i] = -1;
    }
    for (uint32_t i = 0; i < FM_SYNTH_CHANNELS; i++) {
        synth->channels[i].program = 0;
        start_channel(&synth->channels[i]);
        forget_presses(synth, i);
    }
    for (uint32_t i = 0; i < voices; i++) {
        synth->voices[i].part = NULL;
        synth->voices[i].state = FmVoiceUp;
        synth->voices[i].since = 0;
    }
    if (synth->voice_count > BANK_VOICES) {
        put(synth, REGISTER_OPL3_MODE, 1);
        put(synth, REGISTER_FOUR_OPERATORS, 0);
    }
    put(synth, REGISTER_WAVE_SELECT, WAVE_SELECT_ON);
    put(synth, REGISTER_KEYBOARD_SPLIT, SPLIT_BY_THE_TOP_BIT);
    put(synth, REGISTER_RHYTHM, 0);
}
