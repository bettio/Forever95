/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * waveOut over the kernel's wave device (ADR-387). An open handle is a block
 * of ours, with a thread that waits in the kernel for the buffers it wrote:
 * as each finishes, in the order written, its header is marked done and the
 * program is told as it asked: a message to a window or a thread, an event,
 * or its function called on that thread. The kernel takes no more than its
 * slots hold, and a write past them would wait until the card plays some,
 * for ever while the stream is paused. So a header goes to the kernel in
 * parts, only as far as the slots free take them; the rest waits here, and
 * that thread writes it as parts come back. waveOutWrite never waits, as
 * Windows 95's does not. A looped header is written as many times as it
 * loops (PROVISIONAL: waveOutBreakLoop is not built). What A1 measures of
 * Windows 95 with its Sound Blaster 16 driver may change any answer here;
 * until then the documented answers stand, each PROVISIONAL.
 */

#include "winmm.h"

#define WAVE_OUT_MAGIC 0x54554F57UL
#define WAVE_OUTS 4
#define WAVE_QUEUE 64
#define WAIT_ROOM 16
/*
 * The most slots one part takes. A part's slots come back only when all of
 * them have played, so small parts let the next follow while the card still
 * has plenty queued.
 */
#define PART_SLOTS 4
/* Parts in the kernel at once, below the 64 buffers it keeps (wave.c). */
#define PARTS 48

/* sDDF's numbers (sound.h): its rates' and formats' bits. */
#define RATE_11025 2
#define RATE_22050 4
#define RATE_44100 6
#define FORMAT_U8 4
#define FORMAT_S16 5

/* WAVEOUTCAPSA's formats: 11.025, 22.05 and 44.1 kHz, mono and stereo, 8 and 16 bits. */
#define WAVE_FORMAT_1M08 0x00000001UL

typedef struct
{
    WAVEHDR *header;
    /* The times it is written: more than once only for a header that loops on itself. */
    DWORD passes;
} Queued;

typedef struct
{
    DWORD id;
    DWORD slots;
    /* Its header's last part, of the last pass: the header is done when it comes back. */
    BOOL last;
} Part;

typedef struct
{
    DWORD magic;
    DWORD kind;
    DWORD callback;
    DWORD instance;
    PCMWAVEFORMAT format;
    CRITICAL_SECTION lock;
    Queued queue[WAVE_QUEUE];
    DWORD first;
    DWORD count;
    /* The next header to write, counted from the first; those before it are written whole. */
    DWORD cursor;
    /* How far that header is written: its pass, and the bytes of that pass. */
    DWORD pass;
    DWORD offset;
    /* The parts in the kernel, in the order written. */
    Part parts[PARTS];
    DWORD part_first;
    DWORD part_count;
    /* The bytes a slot holds, as the open told them, and the slots free as the parts leave them. */
    DWORD slot_size;
    DWORD slots_free;
    /* Set by waveOutReset until every header has come back. */
    BOOL resetting;
    /* Set while the queue is empty and the program has heard of every header, for waveOutReset. */
    HANDLE drained;
    HANDLE waiter;
    volatile BOOL closing;
} WaveOut;

static WaveOut *opened[WAVE_OUTS];

static const DWORD rates[] = {5512, 8000, 11025, 16000, 22050, 32000, 44100, 48000};

static WaveOut *wave_out_of(HANDLE handle)
{
    WaveOut *found = 0;

    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < WAVE_OUTS; i++) {
        if (opened[i] != 0 && (HANDLE) opened[i] == handle) {
            found = opened[i];
        }
    }
    LeaveCriticalSection(&winmm_lock);

    return found;
}

static void tell(WaveOut *wave, UINT message, DWORD first)
{
    switch (wave->kind) {
    case CALLBACK_WINDOW:
        PostMessageA((HWND) wave->callback, message, (WPARAM) wave, (LPARAM) first);
        break;
    case CALLBACK_THREAD:
        PostThreadMessageA(wave->callback, message, (WPARAM) wave, (LPARAM) first);
        break;
    case CALLBACK_FUNCTION:
        ((WAVECALLBACK) wave->callback)((HANDLE) wave, message, wave->instance, first, 0);
        break;
    case CALLBACK_EVENT:
        SetEvent((HANDLE) wave->callback);
        break;
    default:
        break;
    }
}

/*
 * Writes the queue's samples to the kernel, in order, as far as the free
 * slots take them, with the lock held, so that no write waits for a slot.
 * Answers the first write that took nothing, else WINMM_WAVE_OK.
 */
static DWORD feed(WaveOut *wave)
{
    while (!wave->resetting && wave->cursor < wave->count && wave->part_count < PARTS) {
        Queued *queued = &wave->queue[(wave->first + wave->cursor) % WAVE_QUEUE];
        DWORD length = queued->header->dwBufferLength;
        DWORD take = length - wave->offset;
        DWORD slots;
        DWORD id = 0;
        DWORD result;
        Part *part;

        if (take > PART_SLOTS * wave->slot_size) {
            take = PART_SLOTS * wave->slot_size;
        }
        slots = (take + wave->slot_size - 1) / wave->slot_size;
        if (slots > wave->slots_free) {
            break;
        }
        result =
            winmm_wave(WINMM_WAVE_WRITE, (DWORD) queued->header->lpData + wave->offset, take, &id);
        if (id == 0) {
            return result;
        }
        part = &wave->parts[(wave->part_first + wave->part_count) % PARTS];
        part->id = id;
        part->slots = slots;
        part->last = FALSE;
        wave->part_count++;
        wave->slots_free -= slots;
        wave->offset += take;
        if (wave->offset == length) {
            wave->offset = 0;
            if (++wave->pass == queued->passes) {
                part->last = TRUE;
                wave->pass = 0;
                wave->cursor++;
            }
        }
    }

    return WINMM_WAVE_OK;
}

/* The front header off the queue, done. */
static WAVEHDR *take_front(WaveOut *wave)
{
    WAVEHDR *done = wave->queue[wave->first].header;

    wave->first = (wave->first + 1) % WAVE_QUEUE;
    wave->count--;
    if (wave->cursor != 0) {
        wave->cursor--;
    } else {
        wave->pass = 0;
        wave->offset = 0;
    }
    done->dwFlags = (done->dwFlags & ~WHDR_INQUEUE) | WHDR_DONE;

    return done;
}

/* The front part back from the kernel: its slots free, and its header, if it was its last part. */
static WAVEHDR *part_back(WaveOut *wave, DWORD id)
{
    Part *part = &wave->parts[wave->part_first];

    if (wave->part_count == 0 || part->id != id) {
        return 0;
    }
    wave->part_first = (wave->part_first + 1) % PARTS;
    wave->part_count--;
    wave->slots_free += part->slots;

    return part->last ? take_front(wave) : 0;
}

static DWORD WINAPI waiter(void *parameter)
{
    WaveOut *wave = (WaveOut *) parameter;
    DWORD ids[WAIT_ROOM];
    WAVEHDR *done[WAVE_QUEUE];

    for (;;) {
        DWORD count = 0;
        DWORD finished = 0;
        DWORD result = winmm_wave(WINMM_WAVE_WAIT, (DWORD) ids, WAIT_ROOM, &count);

        if (result != WINMM_WAVE_OK || (count == 0 && wave->closing)) {
            return 0;
        }
        EnterCriticalSection(&wave->lock);
        for (DWORD i = 0; i < count; i++) {
            WAVEHDR *header = part_back(wave, ids[i]);

            if (header != 0) {
                done[finished++] = header;
            }
        }
        if (!wave->resetting) {
            feed(wave);
        } else if (wave->part_count == 0) {
            /* Every part written is back: the headers not written whole are done too, in order. */
            while (wave->count != 0) {
                done[finished++] = take_front(wave);
            }
        }
        LeaveCriticalSection(&wave->lock);
        for (DWORD i = 0; i < finished; i++) {
            tell(wave, MM_WOM_DONE, (DWORD) done[i]);
        }
        EnterCriticalSection(&wave->lock);
        if (wave->count == 0) {
            SetEvent(wave->drained);
        }
        LeaveCriticalSection(&wave->lock);
    }
}

/* The stream's rates, formats and channels, from the kernel: false with no device. */
static BOOL stream_caps(DWORD caps[3])
{
    return winmm_wave(WINMM_WAVE_CAPS, (DWORD) caps, 0, 0) == WINMM_WAVE_OK;
}

/* A PCM format the stream plays, as the kernel's open packs it; 0 for one it does not. */
static DWORD stream_params(const PCMWAVEFORMAT *format, const DWORD caps[3])
{
    DWORD rate = 0;
    DWORD sample_format;

    if (format->wFormatTag != WAVE_FORMAT_PCM) {
        return 0;
    }
    while (rate < sizeof(rates) / sizeof(rates[0]) && rates[rate] != format->nSamplesPerSec) {
        rate++;
    }
    if (rate == sizeof(rates) / sizeof(rates[0]) || (caps[0] & (1UL << rate)) == 0) {
        return 0;
    }
    if (format->wBitsPerSample == 8) {
        sample_format = FORMAT_U8;
    } else if (format->wBitsPerSample == 16) {
        sample_format = FORMAT_S16;
    } else {
        return 0;
    }
    if ((caps[1] & (1UL << sample_format)) == 0 || format->nChannels < (caps[2] & 0xFF) ||
        format->nChannels > (caps[2] >> 8)) {
        return 0;
    }

    return (DWORD) format->nChannels | sample_format << 8 | rate << 16;
}

static MMRESULT result_of(DWORD result)
{
    switch (result) {
    case WINMM_WAVE_OK:
        return MMSYSERR_NOERROR;
    case WINMM_WAVE_BUSY:
        return MMSYSERR_ALLOCATED;
    case WINMM_WAVE_BAD_FORMAT:
        return WAVERR_BADFORMAT;
    case WINMM_WAVE_NO_DEVICE:
        return MMSYSERR_NODRIVER;
    default:
        return MMSYSERR_INVALHANDLE;
    }
}

UINT WINAPI waveOutGetNumDevs(void)
{
    DWORD devices = 0;

    winmm_wave(WINMM_WAVE_DEVICES, 0, 0, &devices);

    return (UINT) devices;
}

/* PROVISIONAL until A1: the card's name and ids, and the mapper's. */
MMRESULT WINAPI waveOutGetDevCapsA(UINT device, WAVEOUTCAPSA *caps, UINT size)
{
    static const char card[] = "Sound Blaster 16 Wave Out";
    static const char mapper[] = "Sound Mapper";
    WAVEOUTCAPSA answer;
    DWORD stream[3];
    const char *name = device == WAVE_MAPPER ? mapper : card;
    BYTE *to = (BYTE *) caps;
    const BYTE *from = (const BYTE *) &answer;

    if (device != 0 && device != WAVE_MAPPER) {
        return MMSYSERR_BADDEVICEID;
    }
    if (!stream_caps(stream)) {
        return device == WAVE_MAPPER ? MMSYSERR_NODRIVER : MMSYSERR_BADDEVICEID;
    }
    if (caps == 0) {
        return MMSYSERR_INVALPARAM;
    }
    for (UINT i = 0; i < sizeof(answer); i++) {
        ((BYTE *) &answer)[i] = 0;
    }
    answer.wMid = device == WAVE_MAPPER ? 1 : 2;
    answer.wPid = device == WAVE_MAPPER ? 2 : 104;
    answer.vDriverVersion = 0x0400;
    for (int i = 0; name[i] != '\0' && i < MAXPNAMELEN - 1; i++) {
        answer.szPname[i] = name[i];
    }
    for (DWORD rate = 0; rate < 3; rate++) {
        static const DWORD rate_bits[3] = {RATE_11025, RATE_22050, RATE_44100};

        if ((stream[0] & (1UL << rate_bits[rate])) == 0) {
            continue;
        }
        for (DWORD shape = 0; shape < 4; shape++) {
            DWORD channels = shape & 1 ? 2 : 1;
            DWORD sample_format = shape & 2 ? FORMAT_S16 : FORMAT_U8;

            if ((stream[1] & (1UL << sample_format)) != 0 && channels >= (stream[2] & 0xFF) &&
                channels <= (stream[2] >> 8)) {
                answer.dwFormats |= WAVE_FORMAT_1M08 << (rate * 4 + shape);
            }
        }
    }
    answer.wChannels = (WORD) (stream[2] >> 8);
    for (UINT i = 0; i < size && i < sizeof(answer); i++) {
        to[i] = from[i];
    }

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutOpen(HANDLE *handle, UINT device, const PCMWAVEFORMAT *format,
                            DWORD callback, DWORD instance, DWORD flags)
{
    DWORD kind = flags & CALLBACK_TYPEMASK;
    DWORD caps[3];
    DWORD params;
    DWORD thread;
    WaveOut *wave;
    int slot = -1;

    if (device != 0 && device != WAVE_MAPPER) {
        return MMSYSERR_BADDEVICEID;
    }
    if (!stream_caps(caps)) {
        return MMSYSERR_NODRIVER;
    }
    if (format == 0) {
        return MMSYSERR_INVALPARAM;
    }
    params = stream_params(format, caps);
    if (params == 0) {
        return WAVERR_BADFORMAT;
    }
    if ((flags & WAVE_FORMAT_QUERY) != 0) {
        return MMSYSERR_NOERROR;
    }
    if (handle == 0) {
        return MMSYSERR_INVALPARAM;
    }
    if (kind != CALLBACK_NULL && kind != CALLBACK_WINDOW && kind != CALLBACK_THREAD &&
        kind != CALLBACK_FUNCTION && kind != CALLBACK_EVENT) {
        return MMSYSERR_INVALFLAG;
    }
    wave = (WaveOut *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*wave));
    if (wave == 0) {
        return MMSYSERR_NOMEM;
    }
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < WAVE_OUTS && slot < 0; i++) {
        if (opened[i] == 0) {
            slot = i;
        }
    }

    DWORD room = 0;
    DWORD result = slot < 0 ? WINMM_WAVE_BUSY : winmm_wave(WINMM_WAVE_OPEN, params, 0, &room);

    if (result != WINMM_WAVE_OK) {
        LeaveCriticalSection(&winmm_lock);
        HeapFree(GetProcessHeap(), 0, wave);
        return result_of(result);
    }
    wave->magic = WAVE_OUT_MAGIC;
    wave->kind = kind;
    wave->callback = callback;
    wave->instance = instance;
    wave->format.wFormatTag = format->wFormatTag;
    wave->format.nChannels = format->nChannels;
    wave->format.nSamplesPerSec = format->nSamplesPerSec;
    wave->format.nAvgBytesPerSec = format->nAvgBytesPerSec;
    wave->format.nBlockAlign = format->nBlockAlign;
    wave->format.wBitsPerSample = format->wBitsPerSample;
    /* The kernel's slots, and the bytes each holds << 16 (user_startup.h's WAVE_OP_OPEN). */
    wave->slot_size = room >> 16;
    wave->slots_free = room & 0xFFFFUL;
    InitializeCriticalSection(&wave->lock);
    wave->drained = CreateEventA(0, TRUE, TRUE, 0);
    opened[slot] = wave;
    LeaveCriticalSection(&winmm_lock);
    wave->waiter = CreateThread(0, 0, waiter, wave, 0, &thread);
    *handle = (HANDLE) wave;
    tell(wave, MM_WOM_OPEN, 0);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutPrepareHeader(HANDLE handle, WAVEHDR *header, UINT size)
{
    if (wave_out_of(handle) == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (header == 0 || size < sizeof(WAVEHDR)) {
        return MMSYSERR_INVALPARAM;
    }
    header->dwFlags |= WHDR_PREPARED;

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutUnprepareHeader(HANDLE handle, WAVEHDR *header, UINT size)
{
    if (wave_out_of(handle) == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (header == 0 || size < sizeof(WAVEHDR)) {
        return MMSYSERR_INVALPARAM;
    }
    if ((header->dwFlags & WHDR_INQUEUE) != 0) {
        return WAVERR_STILLPLAYING;
    }
    header->dwFlags &= ~WHDR_PREPARED;

    return MMSYSERR_NOERROR;
}

/*
 * Queued, and written as far as the kernel's free slots take it; the waiter
 * writes the rest as parts come back. Only a write that took nothing of it
 * at once, the device gone, is refused, as the kernel's own answer.
 */
MMRESULT WINAPI waveOutWrite(HANDLE handle, WAVEHDR *header, UINT size)
{
    WaveOut *wave = wave_out_of(handle);
    DWORD passes;
    DWORD result;
    DWORD at;

    if (wave == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (header == 0 || size < sizeof(WAVEHDR)) {
        return MMSYSERR_INVALPARAM;
    }
    if ((header->dwFlags & WHDR_PREPARED) == 0) {
        return WAVERR_UNPREPARED;
    }
    if ((header->dwFlags & WHDR_INQUEUE) != 0) {
        return WAVERR_STILLPLAYING;
    }
    passes =
        (header->dwFlags & (WHDR_BEGINLOOP | WHDR_ENDLOOP)) == (WHDR_BEGINLOOP | WHDR_ENDLOOP) &&
                header->dwLoops > 1
            ? header->dwLoops
            : 1;
    EnterCriticalSection(&wave->lock);
    if (wave->count == WAVE_QUEUE) {
        LeaveCriticalSection(&wave->lock);
        return MMSYSERR_NOMEM;
    }
    header->dwFlags = (header->dwFlags & ~WHDR_DONE) | WHDR_INQUEUE;
    at = wave->count;
    wave->queue[(wave->first + at) % WAVE_QUEUE].header = header;
    wave->queue[(wave->first + at) % WAVE_QUEUE].passes = passes;
    wave->count++;
    ResetEvent(wave->drained);
    result = feed(wave);
    if (result != WINMM_WAVE_OK && wave->cursor == at && wave->pass == 0 && wave->offset == 0) {
        wave->count--;
        header->dwFlags &= ~WHDR_INQUEUE;
        if (wave->count == 0) {
            SetEvent(wave->drained);
        }
        LeaveCriticalSection(&wave->lock);
        return result_of(result);
    }
    LeaveCriticalSection(&wave->lock);

    return MMSYSERR_NOERROR;
}

/*
 * Every header back, done, before it answers, those never written whole
 * among them: the waiter tells the program of each, in order, once the
 * kernel has given back every part written.
 */
MMRESULT WINAPI waveOutReset(HANDLE handle)
{
    WaveOut *wave = wave_out_of(handle);
    MMRESULT answer;

    if (wave == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    EnterCriticalSection(&wave->lock);
    wave->resetting = TRUE;
    LeaveCriticalSection(&wave->lock);
    answer = result_of(winmm_wave(WINMM_WAVE_RESET, 0, 0, 0));
    WaitForSingleObject(wave->drained, INFINITE);
    EnterCriticalSection(&wave->lock);
    wave->resetting = FALSE;
    /* A header written meanwhile, by another thread, waits for no part to come back first. */
    feed(wave);
    LeaveCriticalSection(&wave->lock);

    return answer;
}

MMRESULT WINAPI waveOutClose(HANDLE handle)
{
    WaveOut *wave = wave_out_of(handle);

    if (wave == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    EnterCriticalSection(&wave->lock);
    if (wave->count != 0) {
        LeaveCriticalSection(&wave->lock);
        return WAVERR_STILLPLAYING;
    }
    wave->closing = TRUE;
    LeaveCriticalSection(&wave->lock);
    winmm_wave(WINMM_WAVE_CLOSE, 0, 0, 0);
    WaitForSingleObject(wave->waiter, INFINITE);
    CloseHandle(wave->waiter);
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < WAVE_OUTS; i++) {
        if (opened[i] == wave) {
            opened[i] = 0;
        }
    }
    LeaveCriticalSection(&winmm_lock);
    tell(wave, MM_WOM_CLOSE, 0);
    CloseHandle(wave->drained);
    DeleteCriticalSection(&wave->lock);
    wave->magic = 0;
    HeapFree(GetProcessHeap(), 0, wave);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutPause(HANDLE handle)
{
    if (wave_out_of(handle) == 0) {
        return MMSYSERR_INVALHANDLE;
    }

    return result_of(winmm_wave(WINMM_WAVE_PAUSE, 0, 0, 0));
}

MMRESULT WINAPI waveOutRestart(HANDLE handle)
{
    if (wave_out_of(handle) == 0) {
        return MMSYSERR_INVALHANDLE;
    }

    return result_of(winmm_wave(WINMM_WAVE_RESTART, 0, 0, 0));
}

/*
 * The bytes the card has played, whole pieces of 4096 at a time
 * (PROVISIONAL), in the kind of time asked for when it is bytes, samples or
 * milliseconds, else in bytes, with the kind said.
 */
MMRESULT WINAPI waveOutGetPosition(HANDLE handle, MMTIME *time, UINT size)
{
    WaveOut *wave = wave_out_of(handle);
    DWORD played = 0;
    DWORD result;

    if (wave == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (time == 0 || size < sizeof(MMTIME)) {
        return MMSYSERR_INVALPARAM;
    }
    result = winmm_wave(WINMM_WAVE_POSITION, 0, 0, &played);
    if (result != WINMM_WAVE_OK) {
        return result_of(result);
    }
    if (time->wType == TIME_SAMPLES && wave->format.nBlockAlign != 0) {
        time->u.sample = played / wave->format.nBlockAlign;
    } else if (time->wType == TIME_MS && wave->format.nAvgBytesPerSec != 0) {
        DWORD rate = wave->format.nAvgBytesPerSec;

        /* In two steps, so that no product passes 32 bits: a remainder times 1000 fits. */
        time->u.ms = played / rate * 1000 + played % rate * 1000 / rate;
    } else {
        time->wType = TIME_BYTES;
        time->u.cb = played;
    }

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutGetID(HANDLE handle, UINT *device)
{
    if (wave_out_of(handle) == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (device == 0) {
        return MMSYSERR_INVALPARAM;
    }
    *device = 0;

    return MMSYSERR_NOERROR;
}

/* The card's driver changes neither volume, pitch nor rate: its caps say so (PROVISIONAL). */
MMRESULT WINAPI waveOutGetVolume(HANDLE handle, DWORD *volume)
{
    (void) handle;
    (void) volume;

    return MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutSetVolume(HANDLE handle, DWORD volume)
{
    (void) handle;
    (void) volume;

    return MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutGetPitch(HANDLE handle, DWORD *pitch)
{
    (void) pitch;

    return wave_out_of(handle) == 0 ? MMSYSERR_INVALHANDLE : MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutSetPitch(HANDLE handle, DWORD pitch)
{
    (void) pitch;

    return wave_out_of(handle) == 0 ? MMSYSERR_INVALHANDLE : MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutGetPlaybackRate(HANDLE handle, DWORD *rate)
{
    (void) rate;

    return wave_out_of(handle) == 0 ? MMSYSERR_INVALHANDLE : MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutSetPlaybackRate(HANDLE handle, DWORD rate)
{
    (void) rate;

    return wave_out_of(handle) == 0 ? MMSYSERR_INVALHANDLE : MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI waveOutMessage(HANDLE handle, UINT message, DWORD first, DWORD second)
{
    (void) message;
    (void) first;
    (void) second;

    return wave_out_of(handle) == 0 ? MMSYSERR_INVALHANDLE : MMSYSERR_NOTSUPPORTED;
}
