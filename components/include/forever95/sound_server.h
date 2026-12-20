/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_SOUND_SERVER_H_
#define _FOREVER95_SOUND_SERVER_H_

/*
 * The audio server's side towards the kernel (ADR-386). The server is a
 * virtualiser in sDDF's sense: towards the driver it is a client of sDDF's
 * sound queues, towards the kernel it serves the same queues, with buffers
 * named by their offset in the data region it shares with the driver. Both
 * sides build from this header.
 *
 * The kernel's queues and what the server says of its streams live in one
 * region of the server's own, at fixed offsets: a header, then each queue in
 * pages of its own. The data region is the one the driver maps too, so the
 * kernel writes samples where the driver reads them.
 */

#include <stdint.h>

#include "sddf/sound/queue.h"
#include "sddf/sound/sound.h"

#define SOUND_SERVER_MAGIC 0x52535346U /* "FSSR" */
#define SOUND_SERVER_VERSION 1U

#define SOUND_SERVER_CMD_REQ 0x1000U
#define SOUND_SERVER_CMD_RES 0x2000U
#define SOUND_SERVER_PCM_REQ 0x3000U
#define SOUND_SERVER_PCM_RES 0x5000U
#define SOUND_SERVER_REGION_SIZE 0x7000U

/* The region's first page: the server writes it before it offers the region. */
typedef struct
{
    uint32_t magic;
    uint32_t version;
    /* The data region's bytes, from the first a buffer may start at. */
    uint32_t data_size;
    uint32_t reserved;
    /* The driver's streams as the server found them, ready set when it found any answer. */
    sound_shared_state_t state;
} SoundServerHeader;

_Static_assert(sizeof(SoundServerHeader) <= SOUND_SERVER_CMD_REQ, "the header fits its page");
_Static_assert(sizeof(sound_cmd_queue_t) + SOUND_CMD_QUEUE_CAPACITY * sizeof(sound_cmd_t) <=
                   SOUND_SERVER_CMD_RES - SOUND_SERVER_CMD_REQ,
               "a command queue fits its page");
_Static_assert(sizeof(sound_pcm_queue_t) + SOUND_PCM_QUEUE_CAPACITY * sizeof(sound_pcm_t) <=
                   SOUND_SERVER_PCM_RES - SOUND_SERVER_PCM_REQ,
               "a buffer queue fits its pages");

/*
 * Offer the server to the kernel: @p region is one of the server's maps,
 * which nobody else maps, laid out as above with its header written; @p data
 * is the data region, one of its maps too; @p channel is one the start list
 * left unused. The kernel then notifies the server on that channel when it
 * queues something, and the server may notify the kernel on it once it has
 * queued answers. 1 when the kernel took it, 0 when it has a sound device
 * already.
 */
uint32_t forever95_offer_sound(SoundServerHeader *region, void *data, uint32_t channel);

/* DirectSound's buffers read through the kernel (ADR-493; component_abi.h's 0xE010 and 0xE011). */
#define SOUND_SERVER_BUFFER_STATE 64U
/* A piece's samples at the most: 1,024 frames at 48 kHz from 22,050 Hz, and two held, stereo
 * 16-bit. */
#define SOUND_SERVER_READ_MAX 9216U
#define SOUND_SERVER_ONCE 1U
#define SOUND_SERVER_LOOP 2U

/* A buffer as 0xE010 answers it, its samples after it. */
typedef struct
{
    uint32_t name;
    /* The rate its samples are mixed at: the format's, or the frequency set. */
    uint32_t rate;
    uint32_t channels;
    uint32_t bits;
    uint32_t play;
    int32_t volume;
    int32_t pan;
    /* Moved by every setting the program makes. */
    uint32_t generation;
    /* The samples copied after the head. */
    uint32_t bytes;
    uint32_t reserved;
    uint8_t state[SOUND_SERVER_BUFFER_STATE];
} SoundServerBuffer;

/** @brief Component call 0xE010: the playing buffer named next after @p after, 0 for none. */
uint32_t forever95_sound_next(uint32_t after, SoundServerBuffer *into, uint32_t room);

/** @brief Component call 0xE011: the buffer mixed, its state back, @p used bytes taken. */
uint32_t forever95_sound_done(uint32_t name, const void *state, uint32_t used);

#endif /* _FOREVER95_SOUND_SERVER_H_ */
