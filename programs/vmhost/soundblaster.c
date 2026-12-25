/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A Sound Blaster 16 of the first kind, signal processor 4.05, after
 * Creative's Hardware Programming Guide.
 *
 * Time comes in runs: the way out says how many frames it is short of, and
 * that much is played, taken from the program's memory through its DMA
 * channel. A card on a PC never waits. This one does, because its program
 * runs only between two of the host's steps, 10 ms apart at best: a block's
 * end waits until the interrupt of the one before it has been dealt with, so
 * that a program with blocks shorter than a step has every interrupt, one
 * after the other, and what was held back is played at once then. A program
 * that starts each block itself was told late that the last had ended: what
 * was missed meanwhile is kept for the next block, so the two are heard
 * without a gap.
 */
#include "soundblaster.h"

#include <stddef.h>

#define CARD_PORT 0x220U
#define CARD_PORTS_END 0x230U
/* From the card's port; its others are the FM chip's (adlib.c) or nobody's. */
#define PORT_MIXER_INDEX 0x4U
#define PORT_MIXER_DATA 0x5U
#define PORT_RESET 0x6U
#define PORT_ANSWER 0xAU
#define PORT_COMMAND 0xCU
#define PORT_STATUS 0xEU
#define PORT_WORD_STATUS 0xFU

/* What a port nobody answers reads as; a status port's bits but the one that counts. */
#define NOTHING 0xFFU
#define STATUS_REST 0x7FU
/* 22Eh: a byte waits to be read; 22Ch: a command would not be taken now. */
#define STATUS_ANSWER 0x80U
#define STATUS_BUSY 0x80U

#define RESET_ANSWER 0xAAU
#define VERSION_MAJOR 4U
#define VERSION_MINOR 5U

/* The signal processor's commands. */
#define COMMAND_INPUT_BYTE 0x20U
#define COMMAND_PLAY 0x14U
#define COMMAND_PLAY_TOO 0x15U
#define COMMAND_PLAY_AGAIN 0x1CU
#define COMMAND_PLAY_AGAIN_FAST 0x90U
#define COMMAND_PLAY_FAST 0x91U
#define COMMAND_INPUT 0x24U
#define COMMAND_INPUT_AGAIN 0x2CU
#define COMMAND_INPUT_AGAIN_FAST 0x98U
#define COMMAND_INPUT_FAST 0x99U
#define COMMAND_TIME_CONSTANT 0x40U
#define COMMAND_RATE_OUT 0x41U
#define COMMAND_RATE_IN 0x42U
#define COMMAND_GO_ON_AGAIN 0x45U
#define COMMAND_WORDS_GO_ON_AGAIN 0x47U
#define COMMAND_BLOCK 0x48U
#define COMMAND_SILENCE 0x80U
#define COMMAND_WORDS_FIRST 0xB0U
#define COMMAND_BYTES_FIRST 0xC0U
#define COMMAND_BYTES_LAST 0xCFU
#define COMMAND_PAUSE 0xD0U
#define COMMAND_SPEAKER_ON 0xD1U
#define COMMAND_SPEAKER_OFF 0xD3U
#define COMMAND_GO_ON 0xD4U
#define COMMAND_WORDS_PAUSE 0xD5U
#define COMMAND_WORDS_GO_ON 0xD6U
#define COMMAND_SPEAKER 0xD8U
#define COMMAND_WORDS_LAST_ONE 0xD9U
#define COMMAND_LAST_ONE 0xDAU
#define COMMAND_INVERT 0xE0U
#define COMMAND_VERSION 0xE1U
#define COMMAND_COPYRIGHT 0xE3U
#define COMMAND_TEST_WRITE 0xE4U
#define COMMAND_TEST_READ 0xE8U
#define COMMAND_INTERRUPT 0xF2U
#define COMMAND_WORD_INTERRUPT 0xF3U

/* A Bxh's or Cxh's own bits, and its mode's. */
#define START_INPUT 0x08U
#define START_AGAIN 0x04U
#define MODE_STEREO 0x20U
#define MODE_SIGNED 0x10U

#define SPEAKER_IS_ON 0xFFU

/* The mixer's registers that say something here; the rest only keep their byte. */
#define MIXER_RESET 0x00U
#define MIXER_OUTPUT 0x0EU
#define MIXER_INTERRUPT 0x80U
#define MIXER_DMA 0x81U
#define MIXER_STATUS 0x82U
#define OUTPUT_STEREO 0x02U
#define INTERRUPT_CHOICES 0x0FU
#define DMA_CHOICES 0xEBU
/* Interrupt 5, and channels 1 and 5: what BLASTER tells programs. */
#define INTERRUPT_DEFAULT 0x02U
#define DMA_DEFAULT 0x22U
#define STATUS_BYTES 0x01U
#define STATUS_WORDS 0x02U
/* What the status register's high bits read as on this processor's cards. */
#define STATUS_CARD 0x20U

#define NO_LINE 0xFFU
#define NO_CHANNEL 0xFFU
#define LINES 4U
#define BYTE_CHANNELS 4U

/* The rates the processor plays at. */
#define RATE_LEAST 3906U
#define RATE_MOST 45454U
#define RATE_DEFAULT 22050U
#define TIME_CONSTANTS 256U
#define MICROSECONDS 1000000U

#define ONE 65536U
#define FRACTION_BITS 16U

/* Frames out at once, and the most of the program's that they take, at its highest rate. */
#define PIECE 128U
#define PIECE_TAKES 272U
#define SAMPLE_BYTES 2U

/* A megabyte: a channel's page may name more, which a DOS program's memory is not. */
#define LOW_MEMORY 0x100000U
#define PARAGRAPH 16U
#define BYTE_SILENCE 0x80U

/* The steps a program has to deal with an interrupt before the card goes on without it. */
#define STEPS_MOST 10U
/* The most that is kept for a program's next block, and how long: a tenth of a second. */
#define KEPT_MOST (SOUNDBLASTER_OUT_RATE / 10U)
/* A block this short ends as it starts: two milliseconds. */
#define SHORT_BLOCK ((int32_t) (SOUNDBLASTER_OUT_RATE / 500U))
/* After so much silence the way out is closed: five seconds. */
#define REST_MOST (5U * SOUNDBLASTER_OUT_RATE)

static const uint8_t copyright[] = "COPYRIGHT (C) CREATIVE TECHNOLOGY LTD, 1992.";

static const uint8_t interrupt_lines[LINES] = {9, 5, 7, 10};

/*
 * The line the card interrupts on: its mixer's, unless the program has opened
 * another that such a card can have, and later. The first cards were set to
 * 7, and the programs of their time look there and nowhere else, while the
 * one before them may have left the mixer's open at its end. No PC's own
 * device is on these lines here, and all start closed.
 */
static uint8_t line_of(const SoundBlaster *card)
{
    uint8_t line = NO_LINE;

    for (uint32_t i = LINES; i > 0; i--) {
        if ((card->mixer[MIXER_INTERRUPT] & (1U << (i - 1U))) != 0) {
            line = interrupt_lines[i - 1U];
        }
    }
    if (line == NO_LINE) {
        return line;
    }
    for (uint32_t i = 0; i < LINES; i++) {
        if (pc_opened(card->pc, interrupt_lines[i]) > pc_opened(card->pc, line)) {
            line = interrupt_lines[i];
        }
    }

    return line;
}

/* The channel bytes or words come through. */
static uint8_t channel_of(const SoundBlaster *card, bool words)
{
    uint32_t first = words ? BYTE_CHANNELS : 0;

    for (uint32_t i = first; i < first + BYTE_CHANNELS; i++) {
        if ((card->mixer[MIXER_DMA] & (1U << i)) != 0) {
            return (uint8_t) i;
        }
    }

    return NO_CHANNEL;
}

static bool interrupt_up(const SoundBlaster *card)
{
    return card->byte_interrupt || card->word_interrupt;
}

/* The controller sees the line go up: a half that comes under the other one is not told. */
static void interrupt(SoundBlaster *card, bool words)
{
    bool was_up = interrupt_up(card);

    if (words) {
        card->word_interrupt = true;
    } else {
        card->byte_interrupt = true;
    }
    if (was_up) {
        return;
    }
    card->line = line_of(card);
    if (card->line != NO_LINE) {
        card->steps = 0;
        pc_raise(card->pc, card->line);
    }
}

/*
 * Whether the program still deals with the last interrupt: its handler has not
 * come yet or is not at its end, or the card has not been told. One that never
 * tells the card is waited for once.
 */
static bool program_busy(const SoundBlaster *card)
{
    return card->line != NO_LINE && card->steps < STEPS_MOST &&
           (pc_serving(card->pc, card->line) ||
            (interrupt_up(card) && pc_lets(card->pc, card->line)));
}

static void answer(SoundBlaster *card, uint8_t value)
{
    if (card->answers_count < SOUNDBLASTER_ANSWERS) {
        card->answers[(card->answers_head + card->answers_count) % SOUNDBLASTER_ANSWERS] = value;
        card->answers_count++;
    }
}

static uint8_t take_answer(SoundBlaster *card)
{
    if (card->answers_count != 0) {
        card->answered = card->answers[card->answers_head];
        card->answers_head = (card->answers_head + 1U) % SOUNDBLASTER_ANSWERS;
        card->answers_count--;
    }

    return card->answered;
}

/* The program's samples at @p address; silence where no DOS program has memory. */
static void read_memory(SoundBlaster *card, uint32_t address, uint8_t *bytes, uint32_t count)
{
    if (address + count <= LOW_MEMORY &&
        cpu_low_read(card->vm, (uint16_t) (address / PARAGRAPH), address % PARAGRAPH, bytes,
                     count)) {
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        bytes[i] = card->transfer.words || card->transfer.is_signed ? 0 : BYTE_SILENCE;
    }
}

/* What an input with nothing connected gives: silence into the program's memory. */
static void write_memory(SoundBlaster *card, uint32_t address, uint8_t *bytes, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        bytes[i] = card->transfer.words || card->transfer.is_signed ? 0 : BYTE_SILENCE;
    }
    if (address + count <= LOW_MEMORY) {
        (void) cpu_low_write(card->vm, (uint16_t) (address / PARAGRAPH), address % PARAGRAPH,
                             bytes, count);
    }
}

static int16_t sample_of(const SoundBlasterTransfer *transfer, const uint8_t *bytes, uint32_t at)
{
    uint32_t value;

    if (transfer->words) {
        value = (uint32_t) bytes[at * SAMPLE_BYTES] |
                ((uint32_t) bytes[at * SAMPLE_BYTES + 1U] << 8);
    } else {
        value = (uint32_t) bytes[at] << 8;
    }

    return (int16_t) (transfer->is_signed ? value : value ^ 0x8000U);
}

/*
 * The next of the block's frames, up to @p wanted, through its channel: fewer
 * where the block ends or the channel gives no more.
 */
static uint32_t fetch(SoundBlaster *card, int16_t *frames, uint32_t wanted)
{
    static uint8_t bytes[PIECE_TAKES * SOUNDBLASTER_SIDES * SAMPLE_BYTES];
    SoundBlasterTransfer *transfer = &card->transfer;
    uint32_t sides = transfer->stereo ? SOUNDBLASTER_SIDES : 1U;
    uint32_t size = transfer->words ? SAMPLE_BYTES : 1U;
    uint8_t channel = channel_of(card, transfer->words);
    uint32_t samples = wanted * sides;
    uint32_t got = 0;

    if (samples > transfer->left) {
        samples = transfer->left;
    }
    while (!transfer->silent && channel != NO_CHANNEL && got < samples) {
        uint32_t address;
        uint32_t way = transfer->input ? DMA_TO_MEMORY : DMA_FROM_MEMORY;
        uint32_t taken = dma_take(card->dma, channel, way, samples - got, &address);

        if (taken == 0) {
            break;
        }
        if (transfer->input) {
            write_memory(card, address, bytes + got * size, taken * size);
        } else {
            read_memory(card, address, bytes + got * size, taken * size);
        }
        got += taken;
    }
    if (transfer->silent) {
        got = samples;
    }
    transfer->left -= got;

    uint32_t count = (got + sides - 1U) / sides;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t left = i * sides;
        uint32_t right = left + sides - 1U < got ? left + sides - 1U : left;

        frames[i * SOUNDBLASTER_SIDES] =
            transfer->silent || transfer->input ? 0 : sample_of(transfer, bytes, left);
        frames[i * SOUNDBLASTER_SIDES + 1U] =
            transfer->silent || transfer->input ? 0 : sample_of(transfer, bytes, right);
    }

    return count;
}

/* The program's frames that @p count frames out take, the first of them at least. */
static uint32_t taken_for(const SoundBlasterRate *rate, uint32_t count)
{
    return rate->pending + ((rate->phase + rate->step * (count - 1U)) >> FRACTION_BITS);
}

/*
 * Up to @p wanted frames out of the program's @p count: each on the line
 * between the two it lies between, or at the way out's own rate the frame
 * itself. All of the program's are taken, the last ones kept in @p rate.
 */
static uint32_t convert(SoundBlasterRate *rate, const int16_t *frames, uint32_t count, int16_t *out,
                        uint32_t wanted)
{
    uint32_t taken = 0;
    uint32_t made = 0;

    while (made < wanted) {
        for (; rate->pending != 0 && taken < count; taken++, rate->pending--) {
            for (uint32_t side = 0; side < SOUNDBLASTER_SIDES; side++) {
                rate->before[side] = rate->after[side];
                rate->after[side] = frames[taken * SOUNDBLASTER_SIDES + side];
            }
        }
        if (rate->pending != 0) {
            break;
        }
        for (uint32_t side = 0; side < SOUNDBLASTER_SIDES; side++) {
            int32_t across = rate->after[side] - rate->before[side];

            /* Halves of the fraction keep the product within 32 bits. */
            out[made * SOUNDBLASTER_SIDES + side] =
                (int16_t) (rate->step == ONE ? rate->after[side]
                                             : rate->before[side] +
                                                   ((across * (int32_t) (rate->phase >> 1)) >>
                                                    (FRACTION_BITS - 1U)));
        }
        made++;
        rate->phase += rate->step;
        rate->pending = rate->phase >> FRACTION_BITS;
        rate->phase &= ONE - 1U;
    }

    return made;
}

/* The frames a second of what plays now: a time constant counts both sides' samples. */
static uint32_t frame_rate(const SoundBlaster *card)
{
    return card->rate_of_all && card->transfer.stereo ? card->rate / 2U : card->rate;
}

/*
 * A new rate begins with the program's first two frames, or with its first
 * where nothing is between two. The same one goes on, so that blocks started
 * one by one are one sound.
 */
static void set_conversion(SoundBlaster *card)
{
    SoundBlasterRate *rate = &card->conversion;
    uint32_t step = (frame_rate(card) << FRACTION_BITS) / SOUNDBLASTER_OUT_RATE;

    if (rate->step == step && card->rested == 0) {
        return;
    }
    rate->step = step;
    rate->phase = 0;
    rate->pending = step == ONE ? 1U : 2U;
    for (uint32_t side = 0; side < SOUNDBLASTER_SIDES; side++) {
        rate->before[side] = 0;
        rate->after[side] = 0;
    }
}

static uint32_t rest(SoundBlaster *card, uint32_t count)
{
    card->host->play(card->context, NULL, count);
    card->rested += count;

    return count;
}

/*
 * Nothing plays: silence up to now, but for what the next block of a program
 * that was told late has coming, unless it takes its time.
 */
static uint32_t be_silent(SoundBlaster *card, int32_t due)
{
    if (program_busy(card)) {
        return 0;
    }
    if (card->rested >= KEPT_MOST) {
        card->kept = 0;
    }

    return due <= card->kept ? 0 : rest(card, (uint32_t) (due - card->kept));
}

/* A piece of the block, at most @p due frames; 0 only when the block has ended first. */
static uint32_t play_piece(SoundBlaster *card, uint32_t due)
{
    static int16_t frames[PIECE_TAKES * SOUNDBLASTER_SIDES];
    static int16_t out[PIECE * SOUNDBLASTER_SIDES];
    uint32_t wanted = due < PIECE ? due : PIECE;
    uint32_t count = fetch(card, frames, taken_for(&card->conversion, wanted));
    uint32_t made = convert(&card->conversion, frames, count, out, wanted);

    card->transfer.at_end = card->transfer.left == 0;
    if (made != 0) {
        card->host->play(card->context, out, made);
        card->rested = 0;
    } else if (!card->transfer.at_end) {
        /* The channel is masked or has ended: the processor waits for it while time goes by. */
        return rest(card, wanted);
    }

    return made;
}

static void end_block(SoundBlaster *card)
{
    SoundBlasterTransfer *transfer = &card->transfer;

    transfer->at_end = false;
    transfer->left = transfer->block;
    transfer->on = transfer->again;
    card->kept = 0;
    interrupt(card, transfer->words);
}

/* What plays goes on for @p due frames, or to where the program has to catch up. */
static void go_on(SoundBlaster *card, int32_t due)
{
    for (;;) {
        uint32_t made;

        if (card->transfer.at_end) {
            if (program_busy(card)) {
                return;
            }
            end_block(card);
        }
        if (due <= 0 || !card->open) {
            return;
        }
        if (card->transfer.on && !card->transfer.paused) {
            made = play_piece(card, (uint32_t) due);
        } else {
            made = be_silent(card, due);
        }
        if (made == 0 && !card->transfer.at_end) {
            return;
        }
        due -= (int32_t) made;
        if (card->rested >= REST_MOST) {
            card->host->close(card->context);
            card->open = false;
        }
    }
}

/* Up to now, as a program that looks at the card or its channel has to find it. */
static void catch_up(SoundBlaster *card)
{
    if (card->open) {
        go_on(card, card->host->due(card->context));
    }
}

void soundblaster_run(SoundBlaster *card)
{
    card->steps++;
    catch_up(card);
}

bool soundblaster_busy(const SoundBlaster *card)
{
    return card->open && card->transfer.on && !card->transfer.paused;
}

/*
 * A command starts a block of @p samples. One of a few samples is over at
 * once, up to 2 ms ahead of time: programs that look for the card's interrupt
 * and channel play such blocks, and may count turns of a loop, in which the
 * host has no step.
 */
static void start(SoundBlaster *card, uint32_t samples)
{
    SoundBlasterTransfer *transfer = &card->transfer;
    int32_t due = 0;

    transfer->on = true;
    transfer->paused = false;
    transfer->at_end = false;
    transfer->block = samples;
    transfer->left = samples;
    card->kept = 0;
    if (!card->open) {
        card->open = card->host->open(card->context);
        /* Whatever it was is long past. */
        card->rested = 1;
    }
    if (!card->open) {
        return;
    }
    set_conversion(card);
    due = card->host->due(card->context);

    uint32_t frames = samples / (transfer->stereo ? SOUNDBLASTER_SIDES : 1U);

    if (due >= 0 && frames <= (uint32_t) SHORT_BLOCK * RATE_MOST / SOUNDBLASTER_OUT_RATE) {
        int32_t whole =
            (int32_t) (frames * SOUNDBLASTER_OUT_RATE / frame_rate(card)) + 1;

        if (whole <= SHORT_BLOCK && due < whole) {
            due = whole;
        }
    }
    go_on(card, due);
}

/* A command of the first cards' for bytes, in stereo when the mixer says so. */
static void set_bytes(SoundBlaster *card, bool again, bool input)
{
    SoundBlasterTransfer *transfer = &card->transfer;

    transfer->again = again;
    transfer->words = false;
    transfer->stereo = (card->mixer[MIXER_OUTPUT] & OUTPUT_STEREO) != 0;
    transfer->is_signed = false;
    transfer->silent = false;
    transfer->input = input;
}

/* Bxh or Cxh, words or bytes: its own bits, a mode, and the block's samples less one. */
static void start_new(SoundBlaster *card)
{
    SoundBlasterTransfer *transfer = &card->transfer;
    uint8_t mode = card->arguments[0];

    transfer->again = (card->command & START_AGAIN) != 0;
    transfer->input = (card->command & START_INPUT) != 0;
    transfer->words = card->command < COMMAND_BYTES_FIRST;
    transfer->stereo = (mode & MODE_STEREO) != 0;
    transfer->is_signed = (mode & MODE_SIGNED) != 0;
    transfer->silent = false;
    start(card, ((uint32_t) card->arguments[1] | ((uint32_t) card->arguments[2] << 8)) + 1U);
}

static void set_rate(SoundBlaster *card, uint32_t rate, bool of_all)
{
    card->rate = rate < RATE_LEAST ? RATE_LEAST : (rate > RATE_MOST ? RATE_MOST : rate);
    card->rate_of_all = of_all;
}

/* D0h and the like, for bytes or for words: what plays of the other kind goes on. */
static void set_paused(SoundBlaster *card, bool words, bool paused)
{
    if (card->transfer.words == words) {
        card->transfer.paused = paused;
    }
}

static void set_again(SoundBlaster *card, bool words, bool again)
{
    if (card->transfer.words == words) {
        card->transfer.again = again;
    }
}

/* The arguments a command waits for before it does anything. */
static uint8_t arguments_of(uint8_t command)
{
    if (command >= COMMAND_WORDS_FIRST && command <= COMMAND_BYTES_LAST) {
        return 3;
    }
    switch (command) {
    /* 04h, 05h, 08h, 0Eh and 0Fh ask for a second processor, whose socket is empty here. */
    case 0x05:
    case 0x0E:
    case COMMAND_PLAY:
    case COMMAND_PLAY_TOO:
    case 0x16:
    case 0x17:
    case COMMAND_INPUT:
    case COMMAND_RATE_OUT:
    case COMMAND_RATE_IN:
    case COMMAND_BLOCK:
    case 0x74:
    case 0x75:
    case 0x76:
    case 0x77:
    case COMMAND_SILENCE:
        return 2;
    case 0x04:
    case 0x08:
    case 0x0F:
    case 0x10:
    case 0x38:
    case COMMAND_TIME_CONSTANT:
    case COMMAND_INVERT:
    case 0xE2:
    case COMMAND_TEST_WRITE:
        return 1;
    default:
        return 0;
    }
}

static void obey(SoundBlaster *card)
{
    const uint8_t *arguments = card->arguments;
    uint32_t low_first = (uint32_t) arguments[0] | ((uint32_t) arguments[1] << 8);
    uint32_t high_first = (uint32_t) arguments[1] | ((uint32_t) arguments[0] << 8);

    if (card->command >= COMMAND_WORDS_FIRST && card->command <= COMMAND_BYTES_LAST) {
        start_new(card);
        return;
    }
    switch (card->command) {
    case 0x08:
    case 0x0F:
        answer(card, NOTHING);
        break;
    case COMMAND_INPUT_BYTE:
        answer(card, BYTE_SILENCE);
        break;
    case COMMAND_PLAY:
    case COMMAND_PLAY_TOO:
    case COMMAND_INPUT:
        set_bytes(card, false, card->command == COMMAND_INPUT);
        start(card, low_first + 1U);
        break;
    case COMMAND_PLAY_AGAIN:
    case COMMAND_PLAY_AGAIN_FAST:
    case COMMAND_INPUT_AGAIN:
    case COMMAND_INPUT_AGAIN_FAST:
        set_bytes(card, true,
                  card->command == COMMAND_INPUT_AGAIN ||
                      card->command == COMMAND_INPUT_AGAIN_FAST);
        start(card, card->block);
        break;
    case COMMAND_PLAY_FAST:
    case COMMAND_INPUT_FAST:
        set_bytes(card, false, card->command == COMMAND_INPUT_FAST);
        start(card, card->block);
        break;
    case COMMAND_SILENCE:
        set_bytes(card, false, false);
        card->transfer.stereo = false;
        card->transfer.silent = true;
        start(card, low_first + 1U);
        break;
    case COMMAND_TIME_CONSTANT:
        set_rate(card, MICROSECONDS / (TIME_CONSTANTS - arguments[0]), true);
        break;
    case COMMAND_RATE_OUT:
    case COMMAND_RATE_IN:
        set_rate(card, high_first, false);
        break;
    case COMMAND_BLOCK:
        card->block = low_first + 1U;
        break;
    case COMMAND_PAUSE:
    case COMMAND_WORDS_PAUSE:
        set_paused(card, card->command == COMMAND_WORDS_PAUSE, true);
        break;
    case COMMAND_GO_ON:
    case COMMAND_WORDS_GO_ON:
        set_paused(card, card->command == COMMAND_WORDS_GO_ON, false);
        break;
    case COMMAND_LAST_ONE:
    case COMMAND_WORDS_LAST_ONE:
        set_again(card, card->command == COMMAND_WORDS_LAST_ONE, false);
        break;
    case COMMAND_GO_ON_AGAIN:
    case COMMAND_WORDS_GO_ON_AGAIN:
        set_again(card, card->command == COMMAND_WORDS_GO_ON_AGAIN, true);
        break;
    /* The switch of the first cards' output, which this one's mixer has made idle. */
    case COMMAND_SPEAKER_ON:
    case COMMAND_SPEAKER_OFF:
        card->speaker = card->command == COMMAND_SPEAKER_ON;
        break;
    case COMMAND_SPEAKER:
        answer(card, card->speaker ? SPEAKER_IS_ON : 0);
        break;
    case COMMAND_INVERT:
        answer(card, (uint8_t) ~arguments[0]);
        break;
    case COMMAND_VERSION:
        answer(card, VERSION_MAJOR);
        answer(card, VERSION_MINOR);
        break;
    case COMMAND_COPYRIGHT:
        for (uint32_t i = 0; i < sizeof(copyright); i++) {
            answer(card, copyright[i]);
        }
        break;
    case COMMAND_TEST_WRITE:
        card->test = arguments[0];
        break;
    case COMMAND_TEST_READ:
        answer(card, card->test);
        break;
    case COMMAND_INTERRUPT:
    case COMMAND_WORD_INTERRUPT:
        interrupt(card, card->command == COMMAND_WORD_INTERRUPT);
        break;
    default:
        break;
    }
}

static void take_command(SoundBlaster *card, uint8_t value)
{
    if (card->in_reset) {
        return;
    }
    if (card->given == card->wanted) {
        card->command = value;
        card->given = 0;
        card->wanted = arguments_of(value);
    } else {
        card->arguments[card->given++] = value;
    }
    if (card->given == card->wanted) {
        obey(card);
    }
}

/*
 * Nothing plays and nothing is owed to the program: the processor after a
 * reset. The card's line goes down, so that an interrupt which the program has
 * not been given yet does not reach it in the reset: a block may have ended
 * since the host's last step, and on a PC its interrupt would have come before.
 */
static void reset_processor(SoundBlaster *card)
{
    pc_lower(card->pc, card->line);
    card->given = 0;
    card->wanted = 0;
    card->answers_head = 0;
    card->answers_count = 0;
    card->transfer.on = false;
    card->transfer.paused = false;
    card->transfer.at_end = false;
    card->byte_interrupt = false;
    card->word_interrupt = false;
    card->kept = 0;
    card->speaker = false;
    set_rate(card, RATE_DEFAULT, false);
}

static void write_reset(SoundBlaster *card, uint8_t value)
{
    bool was = card->in_reset;

    card->in_reset = (value & 1U) != 0;
    if (card->in_reset) {
        reset_processor(card);
    } else if (was) {
        answer(card, RESET_ANSWER);
    }
}

static void reset_mixer(SoundBlaster *card)
{
    for (uint32_t i = 0; i < sizeof(card->mixer); i++) {
        card->mixer[i] = 0;
    }
    card->mixer[MIXER_INTERRUPT] = INTERRUPT_DEFAULT;
    card->mixer[MIXER_DMA] = DMA_DEFAULT;
}

static uint8_t read_mixer(const SoundBlaster *card)
{
    if (card->mixer_at == MIXER_STATUS) {
        return (uint8_t) (STATUS_CARD | (card->byte_interrupt ? STATUS_BYTES : 0U) |
                          (card->word_interrupt ? STATUS_WORDS : 0U));
    }

    return card->mixer[card->mixer_at];
}

static void write_mixer(SoundBlaster *card, uint8_t value)
{
    switch (card->mixer_at) {
    case MIXER_RESET:
        reset_mixer(card);
        break;
    case MIXER_INTERRUPT:
        card->mixer[MIXER_INTERRUPT] = value & INTERRUPT_CHOICES;
        break;
    case MIXER_DMA:
        card->mixer[MIXER_DMA] = value & DMA_CHOICES;
        break;
    default:
        card->mixer[card->mixer_at] = value;
        break;
    }
}

/*
 * The program has read an interrupt away. What it was told late of its last
 * block's end is the next one's, if it starts it soon.
 */
static void acknowledge(SoundBlaster *card, bool *half)
{
    if (!*half) {
        return;
    }
    if (card->open && !card->transfer.on) {
        int32_t due = card->host->due(card->context);

        card->kept = due < 0 ? 0 : (due < (int32_t) KEPT_MOST ? due : (int32_t) KEPT_MOST);
    }
    *half = false;
    catch_up(card);
}

static uint8_t read_port(SoundBlaster *card, uint32_t at)
{
    uint8_t value = NOTHING;

    switch (at) {
    case PORT_MIXER_INDEX:
        return card->mixer_at;
    case PORT_MIXER_DATA:
        return read_mixer(card);
    case PORT_ANSWER:
        return take_answer(card);
    case PORT_COMMAND:
        return (uint8_t) (STATUS_REST | (card->in_reset ? STATUS_BUSY : 0U));
    case PORT_STATUS:
        value = (uint8_t) (STATUS_REST | (card->answers_count != 0 ? STATUS_ANSWER : 0U));
        acknowledge(card, &card->byte_interrupt);
        return value;
    case PORT_WORD_STATUS:
        acknowledge(card, &card->word_interrupt);
        return value;
    default:
        return value;
    }
}

static void write_port(SoundBlaster *card, uint32_t at, uint8_t value)
{
    switch (at) {
    case PORT_MIXER_INDEX:
        card->mixer_at = value;
        break;
    case PORT_MIXER_DATA:
        write_mixer(card, value);
        break;
    case PORT_RESET:
        write_reset(card, value);
        break;
    case PORT_COMMAND:
        take_command(card, value);
        break;
    default:
        break;
    }
}

static bool there(SoundBlaster *card)
{
    return card->open || card->host->present(card->context);
}

bool soundblaster_port_in(SoundBlaster *card, uint16_t port, uint8_t *value_out)
{
    if (port >= CARD_PORT && port < CARD_PORTS_END) {
        *value_out = NOTHING;
        if (there(card)) {
            catch_up(card);
            *value_out = read_port(card, port - CARD_PORT);
        }
        return true;
    }
    if (!dma_has_port(port)) {
        return false;
    }
    catch_up(card);

    return dma_port_in(card->dma, port, value_out);
}

bool soundblaster_port_out(SoundBlaster *card, uint16_t port, uint8_t value)
{
    if (port >= CARD_PORT && port < CARD_PORTS_END) {
        if (there(card)) {
            catch_up(card);
            write_port(card, port - CARD_PORT, value);
        }
        return true;
    }
    if (!dma_has_port(port)) {
        return false;
    }
    catch_up(card);

    return dma_port_out(card->dma, port, value);
}

void soundblaster_start(SoundBlaster *card, const SoundBlasterHost *host, void *context, Pc *pc,
                        Dma *dma, Vm *vm)
{
    card->host = host;
    card->context = context;
    card->pc = pc;
    card->dma = dma;
    card->vm = vm;
    card->open = false;
    card->rested = 0;
    card->line = NO_LINE;
    card->steps = 0;
    card->in_reset = false;
    card->command = 0;
    card->answered = NOTHING;
    card->block = 1;
    card->test = 0;
    card->transfer.words = false;
    card->transfer.stereo = false;
    card->conversion.step = 0;
    card->mixer_at = 0;
    reset_mixer(card);
    reset_processor(card);
}

void soundblaster_release(SoundBlaster *card)
{
    reset_processor(card);
}
