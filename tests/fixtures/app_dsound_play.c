/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * dsound.play and dsound.stream: C major's arpeggio (tests/sound/arpeggio_s16.txt)
 * played through our DSOUND.DLL (ADR-494), as a game plays its sounds, so the
 * harness holds what the card played to the tune sample for sample. Both set the
 * primary's format and play it, as a game does.
 *   - dsound.play: the whole tune in a buffer with a game's controls, played
 *     once, its volume, pan and frequency set again and again as it plays
 *     (none may break the sound), stopping by itself at its end;
 *   - dsound.stream (STREAM): the tune streamed through a looping buffer of
 *     the size and flags a common movie player uses, 45,056 bytes of
 *     22,050 Hz stereo, refilled behind its play cursor across its end, then
 *     silence until it is stopped.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "dsound.h"

__declspec(dllimport) HRESULT WINAPI DirectSoundCreate(GUID *lpGuid, IDirectSound **ppDS,
                                                       IUnknown *pUnkOuter);
__declspec(dllimport) void WINAPI Sleep(DWORD dwMilliseconds);
__declspec(dllimport) void WINAPI ExitProcess(UINT uExitCode);

#define WINDOW ((HWND) 0x1234)
/* tests/sound/arpeggio_s16.txt: its notes' frames and phase steps, at 22050 Hz, amplitude 12000. */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define EFFECT_FLAGS 0x000100E8UL
#define STREAM_FLAGS 0x00018000UL
#define STREAM_BYTES 45056UL
#define STREAM_FRAMES (STREAM_BYTES / 4UL)
/* Ten seconds for a tune of a second and a quarter. */
#define POLLS 1000
#define POLL_MS 10UL

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static short tune[TUNE_FRAMES];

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
            tune[at++] = (short) triangle(phase);
            phase += note_steps[note];
        }
    }
}

static WAVEFORMATEX format_of(WORD channels)
{
    WAVEFORMATEX format;

    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = channels;
    format.nSamplesPerSec = 22050;
    format.wBitsPerSample = 16;
    format.nBlockAlign = (WORD) (channels * 2);
    format.nAvgBytesPerSec = 22050UL * format.nBlockAlign;
    format.cbSize = 0;
    return format;
}

static IDirectSoundBuffer *made(IDirectSound *ds, DWORD flags, DWORD bytes, WAVEFORMATEX *format)
{
    DSBUFFERDESC description = {sizeof(DSBUFFERDESC), flags, bytes, 0, format};
    IDirectSoundBuffer *buffer = NULL;

    if (ds->lpVtbl->CreateSoundBuffer(ds, &description, &buffer, NULL) != DS_OK) {
        return NULL;
    }
    return buffer;
}

/* A game's start: the priority level, the primary at 22,050 Hz stereo 16-bit, playing. */
static IDirectSoundBuffer *primary_playing(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(2);
    IDirectSoundBuffer *primary;

    if (ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, DSSCL_PRIORITY) != DS_OK) {
        return NULL;
    }
    primary = made(ds, DSBCAPS_PRIMARYBUFFER, 0, NULL);
    if (primary == NULL || primary->lpVtbl->SetFormat(primary, &format) != DS_OK ||
        primary->lpVtbl->Play(primary, 0, 0, DSBPLAY_LOOPING) != DS_OK) {
        return NULL;
    }
    return primary;
}

#ifndef STREAM

static unsigned long played_once(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(1);
    IDirectSoundBuffer *buffer = made(ds, EFFECT_FLAGS, TUNE_FRAMES * 2UL, &format);
    unsigned long checks = 0;
    DWORD last = 0;
    int controlled = 1;
    int moved = 0;
    int ended = 0;
    void *piece = NULL;
    DWORD bytes = 0;

    if (buffer == NULL ||
        buffer->lpVtbl->Lock(buffer, 0, TUNE_FRAMES * 2UL, &piece, &bytes, NULL, NULL, 0) !=
            DS_OK ||
        bytes != TUNE_FRAMES * 2UL) {
        return 0;
    }
    for (unsigned long frame = 0; frame < TUNE_FRAMES; frame++) {
        ((short *) piece)[frame] = tune[frame];
    }
    if (buffer->lpVtbl->Unlock(buffer, piece, bytes, NULL, 0) == DS_OK &&
        buffer->lpVtbl->Play(buffer, 0, 0, 0) == DS_OK) {
        checks |= APP_DSOUND_PLAY_MADE;
    }
    for (int poll = 0; poll < POLLS && !ended; poll++) {
        DWORD status = 0;
        DWORD play = 0;

        Sleep(POLL_MS);
        if (buffer->lpVtbl->GetStatus(buffer, &status) != DS_OK ||
            buffer->lpVtbl->GetCurrentPosition(buffer, &play, NULL) != DS_OK) {
            break;
        }
        if ((status & DSBSTATUS_PLAYING) == 0) {
            ended = play == 0;
            break;
        }
        moved = moved || play > last;
        last = play;
        /* The same values again: each is a new setting, which must not break the sound. */
        controlled = controlled && buffer->lpVtbl->SetVolume(buffer, 0) == DS_OK &&
                     buffer->lpVtbl->SetPan(buffer, 0) == DS_OK &&
                     buffer->lpVtbl->SetFrequency(buffer, DSBFREQUENCY_ORIGINAL) == DS_OK;
    }
    if (moved) {
        checks |= APP_DSOUND_PLAY_MOVED;
    }
    if (ended) {
        checks |= APP_DSOUND_PLAY_ENDED;
    }
    if (controlled && moved) {
        checks |= APP_DSOUND_PLAY_CONTROLLED;
    }
    if (buffer->lpVtbl->Stop(buffer) == DS_OK && buffer->lpVtbl->Release(buffer) == 0) {
        checks |= APP_DSOUND_PLAY_STOPPED;
    }
    return checks;
}

#else

/* The tune's next frames into a piece, both channels alike; silence once it has all gone. */
static void fed(short *piece, DWORD bytes, unsigned long *next)
{
    for (DWORD frame = 0; frame < bytes / 4UL; frame++) {
        short value = *next < TUNE_FRAMES ? tune[*next] : 0;

        piece[frame * 2UL] = value;
        piece[frame * 2UL + 1UL] = value;
        (*next)++;
    }
}

static unsigned long streamed(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(2);
    IDirectSoundBuffer *buffer = made(ds, STREAM_FLAGS, STREAM_BYTES, &format);
    unsigned long checks = 0;
    unsigned long next = 0;
    DWORD written = 0;
    DWORD last = 0;
    int refilled = 0;
    int wrapped = 0;
    int moved = 0;
    int failed = 0;
    void *first = NULL;
    void *second = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;

    if (buffer == NULL || buffer->lpVtbl->Lock(buffer, 0, STREAM_BYTES, &first, &first_bytes,
                                               &second, &second_bytes, 0) != DS_OK) {
        return 0;
    }
    fed((short *) first, first_bytes, &next);
    if (buffer->lpVtbl->Unlock(buffer, first, first_bytes, second, second_bytes) == DS_OK &&
        buffer->lpVtbl->Play(buffer, 0, 0, DSBPLAY_LOOPING) == DS_OK) {
        checks |= APP_DSOUND_PLAY_MADE;
    }
    /* Until a whole buffer of silence has been written after the tune. */
    for (int poll = 0; poll < POLLS && next < TUNE_FRAMES + 2UL * STREAM_FRAMES; poll++) {
        DWORD play = 0;
        DWORD free_bytes;

        Sleep(POLL_MS);
        if (buffer->lpVtbl->GetCurrentPosition(buffer, &play, NULL) != DS_OK) {
            failed = 1;
            break;
        }
        moved = moved || play != last;
        last = play;
        free_bytes = (play + STREAM_BYTES - written) % STREAM_BYTES;
        if (free_bytes == 0) {
            continue;
        }
        if (buffer->lpVtbl->Lock(buffer, written, free_bytes, &first, &first_bytes, &second,
                                 &second_bytes, 0) != DS_OK ||
            first_bytes + second_bytes != free_bytes) {
            failed = 1;
            break;
        }
        fed((short *) first, first_bytes, &next);
        if (second != NULL) {
            fed((short *) second, second_bytes, &next);
            wrapped = 1;
        }
        if (buffer->lpVtbl->Unlock(buffer, first, first_bytes, second, second_bytes) != DS_OK) {
            failed = 1;
            break;
        }
        written = (written + free_bytes) % STREAM_BYTES;
        refilled = 1;
    }
    if (moved) {
        checks |= APP_DSOUND_PLAY_MOVED;
    }
    if (refilled && !failed && next >= TUNE_FRAMES + 2UL * STREAM_FRAMES) {
        checks |= APP_DSOUND_PLAY_REFILLED;
    }
    if (wrapped) {
        checks |= APP_DSOUND_PLAY_WRAPPED;
    }
    if (buffer->lpVtbl->Stop(buffer) == DS_OK && buffer->lpVtbl->Release(buffer) == 0) {
        checks |= APP_DSOUND_PLAY_STOPPED;
    }
    return checks;
}

#endif

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectSound *ds = NULL;
    IDirectSoundBuffer *primary;

    make_tune();
    if (DirectSoundCreate(NULL, &ds, NULL) == DS_OK && (primary = primary_playing(ds)) != NULL) {
#ifndef STREAM
        checks = played_once(ds);
#else
        checks = streamed(ds);
#endif
        if (primary->lpVtbl->Release(primary) != 0 || ds->lpVtbl->Release(ds) != 0) {
            checks &= ~(unsigned long) APP_DSOUND_PLAY_STOPPED;
        }
    }
    /* What is queued at the driver, about 0.37 s, plays out before the end. */
    Sleep(1000);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
