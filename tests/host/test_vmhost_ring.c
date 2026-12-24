/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The ring a DOS program's sound goes through (sound_ring.c), with the
 * system's mixer as it reads one: 8192 frames at once, then pieces of 1024 as
 * the PC's card asks for them. Hours of both clocks, one faster than the
 * other, with no gap and no frame lost; a host kept from its work, whose gap
 * is silence and nothing more; and a mixer that comes late, or never.
 */
#include "host_test.h"

#include <string.h>

#include "sound_ring.h"

#define COUNTS_A_SECOND 1193182U
#define STEP_COUNTS (COUNTS_A_SECOND / 100U)
#define PIECE 1024U
#define FIRST_PIECES 8U

static int16_t frames[SOUND_RING_FRAMES * SOUND_RING_SIDES];
static SoundRing ring;

/* The mixer: its card's rate in frames an hour, what it has read, and what it has heard. */
typedef struct
{
    uint32_t rate;
    uint32_t taken;
    /* The number of the frame it has to hear next, how many silent ones it heard, and gaps. */
    uint32_t next;
    uint32_t silent;
    uint32_t gaps;
    bool in_gap;
    uint32_t wrong;
} Mixer;

static Mixer mixer;
/* The time, in hundredths of a second, and the frame the program plays next. */
static uint32_t now;
static uint32_t played;

/* Frame n is n's low 15 bits, never 0: a number and its opposite on the two sides. */
static int16_t value_of(uint32_t number)
{
    return (int16_t) (1U + number % 32000U);
}

static void hear(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        uint32_t at = (mixer.taken + i) % SOUND_RING_FRAMES * SOUND_RING_SIDES;

        if (frames[at] == 0 && frames[at + 1U] == 0) {
            mixer.silent++;
            mixer.gaps += mixer.in_gap ? 0U : 1U;
            mixer.in_gap = true;
            continue;
        }
        mixer.in_gap = false;
        if (frames[at] != value_of(mixer.next) || frames[at + 1U] != -value_of(mixer.next)) {
            mixer.wrong++;
            mixer.next = (uint32_t) frames[at] - 1U;
        }
        mixer.next++;
    }
    mixer.taken += count;
}

/* The mixer reads what its card has asked for by now, whole pieces, eight of them ahead. */
static void mix(uint32_t start)
{
    uint64_t gone = (uint64_t) (now - start) * mixer.rate / 360000U;
    uint32_t wanted = (uint32_t) (gone / PIECE + FIRST_PIECES) * PIECE;

    if (wanted > mixer.taken) {
        hear(wanted - mixer.taken);
    }
}

static int32_t due(void)
{
    return sound_ring_due(&ring, mixer.taken % SOUND_RING_FRAMES, now * STEP_COUNTS);
}

static void play(uint32_t count)
{
    static int16_t piece[PIECE * SOUND_RING_SIDES];

    while (count != 0) {
        uint32_t some = count < 128U ? count : 128U;

        for (uint32_t i = 0; i < some; i++) {
            piece[i * SOUND_RING_SIDES] = value_of(played + i);
            piece[i * SOUND_RING_SIDES + 1U] = (int16_t) -value_of(played + i);
        }
        sound_ring_play(&ring, piece, some);
        played += some;
        count -= some;
    }
}

static void start(uint32_t rate)
{
    memset(&ring, 0xA5, sizeof(ring));
    memset(frames, 0x55, sizeof(frames));
    memset(&mixer, 0, sizeof(mixer));
    mixer.rate = rate;
    now = 1000;
    played = 0;
    sound_ring_start(&ring, frames, now * STEP_COUNTS);
}

/* One step of the host's, a hundredth of a second: what is due is played. */
static void step(uint32_t start_at)
{
    int32_t short_of;

    now++;
    mix(start_at);
    short_of = due();
    if (short_of > 0) {
        play((uint32_t) short_of);
    }
}

/* An hour of sound with the card's clock @p rate frames an hour, the timer's being exact. */
static void run_hour(const char *what, uint32_t rate)
{
    uint32_t started = 1000;
    int32_t least = 0x7FFFFFFF;
    int32_t most = 0;

    start(rate);
    for (uint32_t i = 0; i < 360000U; i++) {
        uint32_t taken = mixer.taken;

        step(started);
        if (i == 6000U) {
            /* The first minute is what the ring has to learn the two clocks by. */
            mixer.gaps = 0;
            mixer.silent = 0;
        }
        if (i > 6000U && mixer.taken != taken) {
            int32_t ahead = (int32_t) (ring.written - ring.read);

            least = ahead < least ? ahead : least;
            most = ahead > most ? ahead : most;
        }
    }
    host_expect(what, mixer.wrong == 0);
    host_expect_u32("with no gap", mixer.gaps, 0);
    host_expect("the mixer never comes near the end of what is written", least > 220);
    host_expect("nor is it far behind", most < 3500);
    host_expect("all that was played is heard but for what is on its way",
                played - mixer.next < 4000U);
}

static void test_hours(void)
{
    run_hour("an hour of two exact clocks", 22050U * 3600U);
    run_hour("an hour of a card a thousandth fast", 22072U * 3600U);
    run_hour("an hour of a card a hundredth slow", 21830U * 3600U);
}

/* The host kept from its work now and then: gaps of silence, every frame still heard once. */
static void test_kept(void)
{
    uint32_t started = 1000;

    start(22050U * 3600U);
    for (uint32_t i = 0; i < 6000U; i++) {
        if (i % 1000U == 500U) {
            /* 0.15 seconds in which the mixer goes on and the host does not. */
            for (uint32_t late = 0; late < 15U; late++) {
                now++;
                mix(started);
            }
        }
        step(started);
    }
    host_expect_u32("no frame wrong, none twice", mixer.wrong, 0);
    host_expect("a gap for each at most, and the first silence", mixer.gaps <= 7);
    host_expect("and the ring keeps more ahead for it", ring.lead > 660 && ring.lead <= 2640);
    host_expect("all that was played is heard but for what is on its way",
                played - mixer.next < 6000U);
}

/* The host kept for so long that the whole ring was read: what is owed is a fifth of a second. */
static void test_kept_long(void)
{
    uint32_t started = 1000;

    start(22050U * 3600U);
    for (uint32_t i = 0; i < 1000U; i++) {
        step(started);
    }
    now += 60;
    host_expect("a fifth of a second at most", due() <= 22050 / 5 + 300);
    mix(started);
    for (uint32_t i = 0; i < 1000U; i++) {
        step(started);
    }
    host_expect_u32("no frame wrong, none twice", mixer.wrong, 0);
    host_expect("one more gap", mixer.gaps <= 2);
}

static void test_begin(void)
{
    static const int16_t loud[SOUND_RING_SIDES] = {5, -5};

    start(22050U * 3600U);
    host_expect("the whole ring is silence",
                frames[0] == 0 && frames[SOUND_RING_FRAMES * 2U - 1U] == 0);
    now++;
    host_expect("nothing is due before the mixer has read", due() == 0);
    now += 5;
    host_expect("however long it takes", due() == 0);
    hear(FIRST_PIECES * PIECE);
    now++;
    host_expect("nor as it begins", due() == 0);
    now++;
    host_expect("then as time goes by", due() == 220 || due() == 221);
    host_expect_u32("nothing is on its way yet", sound_ring_left(&ring), 0);
    sound_ring_play(&ring, loud, 1);
    host_expect("the first frame a little ahead of the mixer's place",
                frames[(FIRST_PIECES * PIECE + 660U) * 2U] == 5 &&
                    frames[(FIRST_PIECES * PIECE + 660U) * 2U + 1U] == -5);
    host_expect_u32("on its way until it is read", sound_ring_left(&ring), 661);
    sound_ring_play(&ring, NULL, 100);
    host_expect_u32("silence is not waited for", sound_ring_left(&ring), 661);
    hear(PIECE);
    (void) due();
    host_expect_u32("read", sound_ring_left(&ring), 0);
    host_expect("and silence again behind it", frames[(FIRST_PIECES * PIECE + 660U) * 2U] == 0);
}

/* A mixer that never reads: the card's time goes on, and what has no room is lost. */
static void test_no_mixer(void)
{
    uint32_t sum = 0;

    start(22050U * 3600U);
    for (uint32_t i = 0; i < 1000U; i++) {
        int32_t short_of;

        now++;
        short_of = due();
        if (short_of > 0) {
            sum += (uint32_t) short_of;
            play((uint32_t) short_of);
        }
    }
    host_expect("ten seconds less a fifth", sum > 22050U * 97U / 10U && sum < 22050U * 99U / 10U);
    host_expect("no more than there is room for", ring.written - ring.read <= SOUND_RING_FRAMES);
}

void test_vmhost_ring(void)
{
    test_hours();
    test_kept();
    test_kept_long();
    test_begin();
    test_no_mixer();
}
