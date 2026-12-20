/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * dsound.mix: DirectSound's buffers mixed by the audio server (ADR-493), made
 * and played through private call 0xF070 as DSOUND.DLL plays them. A tenth of
 * a second of silence loops in one buffer while C major's arpeggio
 * (tests/sound/arpeggio_s16.txt) plays once from another, so the harness holds
 * what the card played to the tune sample for sample, the silence added in.
 * The arpeggio's position moves on as it plays and is back at 0 when it has
 * stopped at its end; the silence's wraps. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

/* DirectSound's buffers' call (kernel/win32/user_startup.h). */
#define SYSCALL_SOUND_BUFFER 0xF070UL
#define OP_MAKE 0UL
#define OP_SET 1UL
#define OP_GIVE 2UL
#define BUFFER_OK 0UL
#define BUFFER_STOP 0UL
#define BUFFER_ONCE 1UL
#define BUFFER_LOOP 2UL

/* tests/sound/arpeggio_s16.txt: its notes' frames and phase steps, at 22050 Hz, amplitude 12000. */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define SILENCE_BYTES 4410UL
/* Ten seconds for a tune of a second and a quarter. */
#define POLLS 1000
#define POLL_MS 10UL

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

typedef struct
{
    unsigned long samples;
    unsigned long bytes;
    unsigned long status;
} Place;

typedef struct
{
    unsigned long rate;
    unsigned long channels;
    unsigned long bits;
    unsigned long play;
    unsigned long position;
    long volume;
    long pan;
    unsigned long frequency;
} Settings;

typedef struct
{
    unsigned long sequence;
    unsigned long position;
    unsigned long state;
    unsigned long generation;
} Status;

static unsigned char tune[TUNE_FRAMES * 2];
static unsigned char silence[SILENCE_BYTES];
static Status tune_status;
static Status silence_status;

static unsigned long buffer_call(unsigned long operation, unsigned long first,
                                 unsigned long second)
{
    unsigned long id = SYSCALL_SOUND_BUFFER;
    unsigned long out = first;
    unsigned long op = operation;
    unsigned long other = second;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+d"(out), "+c"(op), "+b"(other) : : "memory");

    return id;
}

static Status read_status(const Status *area)
{
    const volatile Status *page = area;
    Status status;

    do {
        status.sequence = page->sequence;
        status.position = page->position;
        status.state = page->state;
        status.generation = page->generation;
    } while ((status.sequence & 1UL) != 0 || status.sequence != page->sequence);

    return status;
}

/* sound_check.py's triangle: a 32-bit phase's top half, two slopes, the amplitude. */
static long triangle(unsigned long phase)
{
    long top = (long) (phase >> 16);
    long value = top < 32768L ? top - 16384L : 49151L - top;

    return (value * TUNE_AMPLITUDE) >> 14;
}

static void make_tune(void)
{
    unsigned long phase = 0;
    unsigned long at = 0;

    for (int note = 0; note < TUNE_NOTES; note++) {
        for (unsigned long frame = 0; frame < note_frames[note]; frame++) {
            long value = triangle(phase);

            tune[at++] = (unsigned char) (value & 0xFF);
            tune[at++] = (unsigned char) ((value >> 8) & 0xFF);
            phase += note_steps[note];
        }
    }
}

static unsigned long made(unsigned char *samples, unsigned long bytes, Status *status)
{
    Place place = {(unsigned long) samples, bytes, (unsigned long) status};

    return buffer_call(OP_MAKE, (unsigned long) &place, 0);
}

static unsigned long played(Status *status, unsigned long play)
{
    Settings settings = {22050, 1, 16, play, 0, 0, 0, 0};

    return buffer_call(OP_SET, (unsigned long) status, (unsigned long) &settings);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long last_tune = 0;
    unsigned long last_silence = 0;
    int moved = 0;
    int wrapped = 0;
    int stopped = 0;
    Status status;

    make_tune();
    if (made(silence, SILENCE_BYTES, &silence_status) == BUFFER_OK &&
        made(tune, sizeof(tune), &tune_status) == BUFFER_OK &&
        played(&silence_status, BUFFER_LOOP) == BUFFER_OK &&
        played(&tune_status, BUFFER_ONCE) == BUFFER_OK) {
        checks |= APP_SOUND_MIX_MADE;
    }
    for (int poll = 0; poll < POLLS && !stopped; poll++) {
        Sleep(POLL_MS);
        status = read_status(&tune_status);
        if (status.state == BUFFER_STOP) {
            stopped = status.position == 0;
            break;
        }
        moved = moved || status.position > last_tune;
        last_tune = status.position;
        status = read_status(&silence_status);
        wrapped = wrapped || status.position < last_silence;
        last_silence = status.position;
    }
    if (moved) {
        checks |= APP_SOUND_MIX_MOVED;
    }
    if (stopped) {
        checks |= APP_SOUND_MIX_ENDED;
    }
    if (wrapped) {
        checks |= APP_SOUND_MIX_WRAPPED;
    }
    if (played(&silence_status, BUFFER_STOP) == BUFFER_OK &&
        read_status(&silence_status).state == BUFFER_STOP &&
        buffer_call(OP_GIVE, (unsigned long) &silence_status, 0) == BUFFER_OK &&
        buffer_call(OP_GIVE, (unsigned long) &tune_status, 0) == BUFFER_OK) {
        checks |= APP_SOUND_MIX_STOPPED;
    }
    /* What is queued at the driver, about 0.37 s, plays out before the end. */
    Sleep(1000);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
