/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Sound Blaster 16 a DOS program finds (ADR-370), but for its FM chip
 * (adlib.h): the digital signal processor that plays samples from memory, and
 * the mixer chip. It is software whatever card the PC has: always at port
 * 220h, interrupt 5 and DMA channels 1 and 5, and its samples go to the
 * host, to be heard with every other program's. It plays by the host's
 * time, a run at a time (soundblaster_run), since nothing here happens by
 * itself. Portable C, so the host tests drive it with a time, a memory and
 * ears of their own. Only DOSHOST links it.
 */

#ifndef _VMHOST_SOUNDBLASTER_H_
#define _VMHOST_SOUNDBLASTER_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dma.h"
#include "pc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the card gives the host: frames of two signed 16-bit samples, so many a second. */
#define SOUNDBLASTER_OUT_RATE 22050U
#define SOUNDBLASTER_SIDES 2U

/* The bytes the processor may owe the program: its copyright line is the most. */
#define SOUNDBLASTER_ANSWERS 64U
/* The most arguments a command takes. */
#define SOUNDBLASTER_ARGUMENTS 3U

/* The card's way out, and the time. */
typedef struct
{
    /* Whether the PC has a sound card to be heard on. */
    bool (*present)(void *context);
    /* The way out opened, its time beginning: false when it cannot be had. */
    bool (*open)(void *context);
    /* How many frames the way out is short of by now; below 0 it has some to spare. */
    int32_t (*due)(void *context);
    /* The next @p count frames; silence for NULL. */
    void (*play)(void *context, const int16_t *frames, uint32_t count);
    /* Nothing more to come for a while. */
    void (*close)(void *context);
} SoundBlasterHost;

/* What a command has set playing. A sample is a byte, or a word where words is set. */
typedef struct
{
    /* It is under way; D0h or D5h has stopped it for a while. */
    bool on;
    bool paused;
    /* Block after block, until told that this one is the last. */
    bool again;
    bool words;
    bool stereo;
    bool is_signed;
    /* 80h: so much silence, with no transfers. */
    bool silent;
    /* The other way, into memory: nothing is connected to the card's input. */
    bool input;
    /* The samples of a block, and how many are left of this one. */
    uint32_t block;
    uint32_t left;
    /* The block's last sample is played, and its interrupt is still to come. */
    bool at_end;
} SoundBlasterTransfer;

/* From the program's rate to the way out's: a line drawn from frame to frame. */
typedef struct
{
    /* The program's frames for each one out, and how far past the frame before, in 65536ths. */
    uint32_t step;
    uint32_t phase;
    /* The program's frames to take before the next one out. */
    uint32_t pending;
    int32_t before[SOUNDBLASTER_SIDES];
    int32_t after[SOUNDBLASTER_SIDES];
} SoundBlasterRate;

typedef struct
{
    const SoundBlasterHost *host;
    void *context;
    Pc *pc;
    Dma *dma;
    Vm *vm;

    /* The way out is open; how long nothing was played, in frames. */
    bool open;
    uint32_t rested;
    /* Frames kept back for a program that was told late that its block had ended. */
    int32_t kept;
    /* The interrupt line that last went up, and the steps the program has had since then. */
    uint8_t line;
    uint32_t steps;

    /* The signal processor: the command under way and what it has been given of it. */
    bool in_reset;
    uint8_t command;
    uint8_t wanted;
    uint8_t given;
    uint8_t arguments[SOUNDBLASTER_ARGUMENTS];
    /* What it has to say, oldest first, and the last byte it said. */
    uint8_t answers[SOUNDBLASTER_ANSWERS];
    uint32_t answers_head;
    uint32_t answers_count;
    uint8_t answered;
    /* The samples a second, of one side when set by 41h, of all when by a time constant. */
    uint32_t rate;
    bool rate_of_all;
    /* 48h's block, for the commands that name none. */
    uint32_t block;
    bool speaker;
    uint8_t test;

    SoundBlasterTransfer transfer;
    SoundBlasterRate conversion;

    /* The two halves of the card's interrupt, up until the program has read them away. */
    bool byte_interrupt;
    bool word_interrupt;

    uint8_t mixer_at;
    uint8_t mixer[0x100];
} SoundBlaster;

/** @brief A card as at power-on, on @p pc's interrupts, @p dma's channels and @p vm's memory */
void soundblaster_start(SoundBlaster *card, const SoundBlasterHost *host, void *context, Pc *pc,
                        Dma *dma, Vm *vm);

/**
 * @brief Read one of the card's ports, or of the DMA controllers', up to date
 *        with what the card has moved: false when the port is none of them
 *
 * With no card in the PC, every one of the card's reads as nothing (FFh).
 */
bool soundblaster_port_in(SoundBlaster *card, uint16_t port, uint8_t *value_out);

/** @brief Write one of those ports: false when the port is none of them */
bool soundblaster_port_out(SoundBlaster *card, uint16_t port, uint8_t value);

/** @brief A step of the host's: play up to now, and raise the interrupt of a block that ends */
void soundblaster_run(SoundBlaster *card);

/** @brief Whether it plays: a run is wanted often then, or what is heard has gaps */
bool soundblaster_busy(const SoundBlaster *card);

/** @brief The program that used the card has ended: nothing plays on, as after a reset */
void soundblaster_release(SoundBlaster *card);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_SOUNDBLASTER_H_ */
