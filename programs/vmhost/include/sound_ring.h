/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The sound of a DOS program's card on its way to the PC's (ADR-370): a ring
 * of frames that the system's mixer reads round and round, and the time the
 * card plays by. The mixer takes some thousand frames at once, every tenth of
 * a second, and never waits; so the ring keeps just enough ahead of it, and
 * everything it has read is silence again. Portable C, with the mixer's place
 * and the time given, so the host tests run hours of it. Only DOSHOST links it.
 */

#ifndef _VMHOST_SOUND_RING_H_
#define _VMHOST_SOUND_RING_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frames of two signed 16-bit samples, 22050 a second: three quarters of a second. */
#define SOUND_RING_FRAMES 16384U
#define SOUND_RING_SIDES 2U
#define SOUND_RING_RATE 22050U

typedef struct
{
    int16_t *frames;
    /* Frames counted on from the ring's start: those the mixer took, and those written. */
    uint32_t read;
    uint32_t written;
    /* The mixer's place in the ring when it was last looked at. */
    uint32_t place;
    /* The mixer has begun; the card's time stands still before. */
    bool begun;
    uint32_t waited;
    /* The frame that is due now, its fraction in 2^32ths, and when that was, in timer counts. */
    uint32_t now;
    uint32_t fraction;
    uint32_t counts;
    /* What a timer count makes of a frame, in 2^32ths, and its lasting part's correction. */
    uint32_t step;
    int32_t trim;
    /* What the ring should have ahead of the mixer as it has just read, and the least it had. */
    int32_t lead;
    int32_t least;
    uint32_t looks;
    /* The frame after the last one that was no silence. */
    uint32_t sounded;
} SoundRing;

/** @brief An empty ring in @p frames, which the mixer is about to read from its start */
void sound_ring_start(SoundRing *ring, int16_t *frames, uint32_t counts);

/**
 * @brief How many frames the ring is short of, below 0 when it is ahead
 *
 * @param place The mixer's place, in frames from the ring's start
 * @param counts The time in the PC timer's counts, 1193182 a second
 */
int32_t sound_ring_due(SoundRing *ring, uint32_t place, uint32_t counts);

/** @brief The next @p count frames, silence for NULL */
void sound_ring_play(SoundRing *ring, const int16_t *frames, uint32_t count);

/** @brief How many frames the mixer has to take before all that is no silence is on its way */
uint32_t sound_ring_left(const SoundRing *ring);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_SOUND_RING_H_ */
