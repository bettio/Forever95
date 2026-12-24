/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built
 * by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

#include "sound_out.h"

#include "win32.h"

#include <stddef.h>

#include "sound_ring.h"

/* kernel/win32/user_startup.h, which a program does not include. */
#define BUFFER_CALL 0xF070UL
#define BUFFER_MAKE 0UL
#define BUFFER_SET 1UL
#define BUFFER_OK 0UL
#define BUFFER_NO_DEVICE 1UL
#define BUFFER_STOP 0UL
#define BUFFER_LOOP 2UL
#define FM_CALL 0xF0F0UL
#define FM_VOICES 0UL
#define FM_OPEN 1UL
#define FM_WRITE 2UL
#define FM_CLOSE 3UL
#define FM_OK 0UL

#define RING_BYTES (SOUND_RING_FRAMES * SOUND_RING_SIDES * sizeof(int16_t))
#define FRAME_BYTES (SOUND_RING_SIDES * sizeof(int16_t))

/* A tick of the scheduler's, and how long the mixer is waited for at most, in milliseconds. */
#define TICK 10
#define FINISH_MOST 300

/* Where a buffer is, and how it is played: user_startup.h's SoundBufferPlace and -Settings. */
typedef struct
{
    int16_t *samples;
    DWORD bytes;
    volatile DWORD *status;
} BufferPlace;

typedef struct
{
    DWORD rate;
    DWORD channels;
    DWORD bits;
    DWORD play;
    DWORD position;
    LONG volume;
    LONG pan;
    DWORD frequency;
} BufferSettings;

static SoundRing ring;
/* The ring's frames, NULL until something is played. */
static int16_t *ring_memory;
/* The kernel's: a sequence, odd while it writes, the mixer's place in bytes, and two more. */
static volatile DWORD ring_status[4];

static DWORD private_call(DWORD call, DWORD operation, DWORD first, DWORD second, DWORD *value)
{
    DWORD id = call;
    DWORD op = operation;
    DWORD out = first;
    DWORD other = second;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(op), "+d"(out), "+b"(other)
                         :
                         : "memory", "cc");
    *value = out;

    return id;
}

uint32_t sound_fm_open(void)
{
    DWORD voices;
    DWORD none;

    if (private_call(FM_CALL, FM_OPEN, 0, 0, &none) != FM_OK ||
        private_call(FM_CALL, FM_VOICES, 0, 0, &voices) != FM_OK) {
        return 0;
    }

    return voices;
}

bool sound_fm_write(uint16_t number, uint8_t value)
{
    DWORD write = (DWORD) number << 8 | value;
    DWORD taken = 0;

    while (private_call(FM_CALL, FM_WRITE, (DWORD) &write, 1, &taken) == FM_OK) {
        if (taken != 0) {
            return true;
        }
        /* The driver has a thousand writes to give the chip first: some milliseconds. */
        Sleep(1);
    }

    return false;
}

void sound_fm_close(void)
{
    DWORD none;

    (void) private_call(FM_CALL, FM_CLOSE, 0, 0, &none);
}

/* A buffer nowhere is refused for that only where there is a card for one. */
bool sound_wave_present(void *context)
{
    BufferPlace nowhere = {NULL, 0, NULL};
    DWORD none;

    (void) context;

    return private_call(BUFFER_CALL, BUFFER_MAKE, (DWORD) &nowhere, 0, &none) != BUFFER_NO_DEVICE;
}

static uint32_t timer_counts(void)
{
    DWORD count[2] = {0, 0};

    (void) QueryPerformanceCounter(count);

    return count[0];
}

static bool ring_plays(DWORD play)
{
    BufferSettings settings = {SOUND_RING_RATE, SOUND_RING_SIDES, 16, play, 0, 0, 0, 0};
    DWORD none;

    return private_call(BUFFER_CALL, BUFFER_SET, (DWORD) ring_status, (DWORD) &settings, &none) ==
           BUFFER_OK;
}

static bool wave_open(void *context)
{
    (void) context;
    if (ring_memory == NULL) {
        int16_t *memory =
            VirtualAlloc(NULL, RING_BYTES, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        BufferPlace place = {memory, RING_BYTES, ring_status};
        DWORD none;

        if (memory == NULL) {
            return false;
        }
        if (private_call(BUFFER_CALL, BUFFER_MAKE, (DWORD) &place, 0, &none) != BUFFER_OK) {
            (void) VirtualFree(memory, 0, MEM_RELEASE);
            return false;
        }
        ring_memory = memory;
    }
    sound_ring_start(&ring, ring_memory, timer_counts());

    return ring_plays(BUFFER_LOOP);
}

/* The mixer's place, in frames, read between two sequences that say nobody was writing it. */
static uint32_t mixer_place(void)
{
    DWORD sequence;
    DWORD place;

    do {
        sequence = ring_status[0];
        place = ring_status[1];
    } while ((sequence & 1U) != 0 || sequence != ring_status[0]);

    return place / FRAME_BYTES;
}

static int32_t wave_due(void *context)
{
    (void) context;

    return sound_ring_due(&ring, mixer_place(), timer_counts());
}

static void wave_play(void *context, const int16_t *frames, uint32_t count)
{
    (void) context;
    sound_ring_play(&ring, frames, count);
}

static void wave_close(void *context)
{
    (void) context;
    (void) ring_plays(BUFFER_STOP);
}

void sound_wave_finish(void)
{
    if (ring_memory == NULL) {
        return;
    }
    for (DWORD waited = 0; waited < FINISH_MOST && sound_ring_left(&ring) != 0; waited += TICK) {
        Sleep(TICK);
        (void) wave_due(NULL);
    }
    /* A window that stays for what the program left keeps this process, with nobody at the ring. */
    (void) ring_plays(BUFFER_STOP);
}

const SoundBlasterHost sound_wave = {sound_wave_present, wave_open, wave_due, wave_play,
                                     wave_close};
