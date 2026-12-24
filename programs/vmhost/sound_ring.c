/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The mixer's place moves by two or three pieces of 1024 frames as the PC's
 * card asks for more, so what counts is how much is written ahead of it just
 * after it has read: too little and a gap is heard, too much and everything is
 * heard late. That least amount is held at the ring's lead by letting the
 * card's own time go a little faster or slower, never by touching its
 * samples; the PC's card and its timer have different crystals anyway.
 */
#include "sound_ring.h"

#include <stddef.h>

/* 22050 / 1193182 of 2^32. */
#define STEP 79370984U
/* A step's correction is counted in 4096ths of it, 5.4 frames a second each. */
#define STEP_UNIT (STEP >> 12)
/* A unit for so many frames too many or too few, and for how many looks at eight times as many. */
#define FRAMES_A_UNIT 64
#define FRAMES_A_TRIM 512
#define UNITS_MOST 64
/* The least is judged after so many of the mixer's readings, about a second and a half. */
#define LOOKS 16U
#define LEAST_NONE 0x7FFFFFFF

/* 30 ms, 10 more each time the mixer has found nothing, up to 120. */
#define MILLISECOND_FRAMES 22
#define LEAD_FIRST (30 * MILLISECOND_FRAMES)
#define LEAD_MORE (10 * MILLISECOND_FRAMES)
#define LEAD_MOST (120 * MILLISECOND_FRAMES)

#define COUNTS_A_SECOND 1193182U
/*
 * A fifth of a second: with no mixer by then the card's time begins without
 * one, and a host kept from its work for longer owes no more than that.
 */
#define WAIT_MOST (COUNTS_A_SECOND / 5U)

static void silence(SoundRing *ring, uint32_t from, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        uint32_t at = (from + i) % SOUND_RING_FRAMES * SOUND_RING_SIDES;

        ring->frames[at] = 0;
        ring->frames[at + 1U] = 0;
    }
}

void sound_ring_start(SoundRing *ring, int16_t *frames, uint32_t counts)
{
    ring->frames = frames;
    ring->read = 0;
    ring->written = 0;
    ring->place = 0;
    ring->begun = false;
    ring->waited = 0;
    ring->now = 0;
    ring->fraction = 0;
    ring->counts = counts;
    ring->step = STEP;
    ring->trim = 0;
    ring->lead = LEAD_FIRST;
    ring->least = LEAST_NONE;
    ring->looks = 0;
    ring->sounded = 0;
    silence(ring, 0, SOUND_RING_FRAMES);
}

static int32_t held(int32_t value, int32_t most)
{
    return value > most ? most : (value < -most ? -most : value);
}

/* The card's time begins anew, the ring's lead ahead of what the mixer has read. */
static void begin(SoundRing *ring)
{
    ring->written = ring->read + (uint32_t) ring->lead;
    ring->now = ring->written;
    ring->fraction = 0;
    ring->least = LEAST_NONE;
    ring->looks = 0;
}

/* The mixer has just read: how much it left, and now and then what that asks for. */
static void look(SoundRing *ring)
{
    int32_t ahead = (int32_t) (ring->written - ring->read);
    int32_t wrong;

    if (ahead < ring->least) {
        ring->least = ahead;
    }
    ring->looks++;
    if (ring->looks < LOOKS) {
        return;
    }
    wrong = ring->least - ring->lead;
    ring->trim = held(ring->trim + wrong / FRAMES_A_TRIM, UNITS_MOST);
    ring->step = STEP - (uint32_t) (held(wrong / FRAMES_A_UNIT + ring->trim, UNITS_MOST) *
                                    (int32_t) STEP_UNIT);
    ring->least = LEAST_NONE;
    ring->looks = 0;
}

static void pass(SoundRing *ring, uint32_t counts)
{
    uint32_t gone = counts > WAIT_MOST ? WAIT_MOST : counts;
    uint64_t sum = (uint64_t) gone * ring->step + ring->fraction;

    ring->fraction = (uint32_t) sum;
    ring->now += (uint32_t) (sum >> 32);
}

int32_t sound_ring_due(SoundRing *ring, uint32_t place, uint32_t counts)
{
    uint32_t moved = (place + SOUND_RING_FRAMES - ring->place) % SOUND_RING_FRAMES;
    uint32_t gone = counts - ring->counts;

    ring->counts = counts;
    if (moved != 0) {
        silence(ring, ring->place, moved);
        ring->place = place;
        ring->read += moved;
    }
    if (!ring->begun) {
        ring->waited += gone;
        if (moved != 0 || ring->waited > WAIT_MOST) {
            ring->begun = true;
            begin(ring);
        }
        return 0;
    }
    pass(ring, gone);
    if ((int32_t) (ring->written - ring->read) < 0) {
        /*
         * The mixer has read past the last frame: the time that was missed is
         * nobody's, or all that follows would be heard late by as much.
         */
        if (ring->sounded == ring->written && ring->lead < LEAD_MOST) {
            ring->lead += LEAD_MORE;
        }
        begin(ring);
    } else if (moved != 0) {
        look(ring);
    }

    return (int32_t) (ring->now - ring->written);
}

void sound_ring_play(SoundRing *ring, const int16_t *frames, uint32_t count)
{
    /* A mixer that stands still leaves no room: what comes is lost, as time goes by. */
    if (ring->written - ring->read + count > SOUND_RING_FRAMES) {
        ring->now -= count;
        return;
    }
    if (frames != NULL) {
        for (uint32_t i = 0; i < count; i++) {
            uint32_t at = (ring->place + (ring->written - ring->read) + i) % SOUND_RING_FRAMES *
                          SOUND_RING_SIDES;

            ring->frames[at] = frames[i * SOUND_RING_SIDES];
            ring->frames[at + 1U] = frames[i * SOUND_RING_SIDES + 1U];
        }
        ring->sounded = ring->written + count;
    }
    ring->written += count;
}

uint32_t sound_ring_left(const SoundRing *ring)
{
    int32_t left = (int32_t) (ring->sounded - ring->read);

    return left < 0 ? 0 : (uint32_t) left;
}
