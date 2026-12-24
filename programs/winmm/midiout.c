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
 * midiOut over the one MIDI device there is, the sound card's FM chip
 * (ADR-733). What a call looks at, in which order, and what it answers are
 * meant to be Windows 95's (PROVISIONAL, but for what Q104DEV measured). A
 * message is played before the call returns: no buffer ever waits, and its
 * notice comes from inside the call that sent it. The chip has one player at a
 * time, MCI's sequencer or an open handle, so there is one handle.
 */

#include "winmm.h"

#include "fm_output.h"

#include <stddef.h>

#define DEVICE_VERSION 0x0400U
/* What Windows 95's driver says, whatever the chip plays at once. */
#define DEVICE_VOICES 18U
#define EVERY_CHANNEL 0xFFFFU

/* The makers' and the products' numbers (MMREG.H): Creative's FM chips and Microsoft's mapper. */
#define MM_MICROSOFT 1U
#define MM_MIDI_MAPPER 1U
#define MM_CREATIVE 2U
#define MM_CREATIVE_FMSYNTH_MONO 301U
#define MM_CREATIVE_FMSYNTH_STEREO 302U
/* A YMF262's voices; a YM3812 has half as many, and one side. */
#define STEREO_VOICES 18U

/* The flags of an open's low half that are taken; none changes anything here. */
#define OPEN_FLAGS_LET_THROUGH 0x400CUL
#define OPEN_FLAG_FOR_A_DEVICE 0x8000UL

#define PATCH_BYTES 256U

/* What a driver is asked by midiOutMessage (MMDDK.H). */
#define MODM_GETNUMDEVS 1U
#define MODM_GETVOLUME 10U
#define MODM_SETVOLUME 11U
#define DRVM_MAPPER_FIRST 0x100U
#define DRVM_MAPPER_LAST 0x104U
#define DRV_QUERY_FIRST 0x801U
#define DRV_QUERY_LAST 0x805U
#define DRVM_DRIVERS_OWN 0x2000U

#define STATUS_BIT 0x80U
#define FIRST_SYSTEM_STATUS 0xF0U
#define FIRST_REAL_TIME_STATUS 0xF8U

typedef struct
{
    /* 0 or MIDI_MAPPER, as it was opened. */
    UINT device;
    DWORD kind;
    DWORD callback;
    DWORD instance;
    /* The last status, for a message that comes without one; 0 for none. */
    BYTE status;
} MidiOut;

/* The handle that is open, NULL for none: read and changed with winmm_midi_lock held. */
static MidiOut *opened;

static BOOL is_open(HANDLE handle)
{
    return handle != 0 && handle == (HANDLE) opened;
}

/* The same for a call that then plays nothing. */
static BOOL is_open_now(HANDLE handle)
{
    BOOL open;

    EnterCriticalSection(&winmm_midi_lock);
    open = is_open(handle);
    LeaveCriticalSection(&winmm_midi_lock);

    return open;
}

static BOOL is_device(UINT device)
{
    return (device == 0 || device == MIDI_MAPPER) && winmm_fm_voices() != 0;
}

/* Whether a call that takes a device's number or a handle was given a number. */
static BOOL is_number(DWORD which)
{
    return which >> 16 == 0 || which == MIDI_MAPPER;
}

/* The device's number behind @p which: the same number, or the one its handle was opened with. */
static MMRESULT device_of(DWORD which, UINT *device)
{
    MMRESULT answer = MMSYSERR_NOERROR;

    *device = which;
    if (!is_number(which)) {
        EnterCriticalSection(&winmm_midi_lock);
        if (is_open((HANDLE) which)) {
            *device = opened->device;
        } else {
            answer = MMSYSERR_INVALHANDLE;
        }
        LeaveCriticalSection(&winmm_midi_lock);
    }

    return answer;
}

/* Whether the program can be told so. A thread's number is taken as it is. */
static BOOL callback_there(DWORD kind, DWORD callback)
{
    switch (kind) {
    case CALLBACK_NULL:
    case CALLBACK_THREAD:
    case CALLBACK_EVENT:
        return TRUE;
    case CALLBACK_WINDOW:
        return IsWindow((HWND) callback);
    case CALLBACK_FUNCTION:
        return !IsBadCodePtr((const void *) callback);
    default:
        return FALSE;
    }
}

UINT WINAPI midiOutGetNumDevs(void)
{
    return winmm_fm_voices() != 0 ? 1 : 0;
}

MMRESULT WINAPI midiOutGetDevCapsA(UINT which, MIDIOUTCAPSA *caps, UINT size)
{
    static const char card[] = "Sound Blaster 16 FM Synthesizer";
    static const char mapper[] = "MIDI Mapper";
    MIDIOUTCAPSA answer;
    BYTE *to = (BYTE *) caps;
    const BYTE *from = (const BYTE *) &answer;
    DWORD voices = winmm_fm_voices();
    const char *name;
    UINT device;

    if (size == 0) {
        return MMSYSERR_NOERROR;
    }
    if (device_of(which, &device) != MMSYSERR_NOERROR) {
        return MMSYSERR_INVALHANDLE;
    }
    if (IsBadWritePtr(caps, size)) {
        return MMSYSERR_INVALPARAM;
    }
    if (!is_device(device)) {
        return MMSYSERR_BADDEVICEID;
    }
    for (UINT i = 0; i < sizeof(answer); i++) {
        ((BYTE *) &answer)[i] = 0;
    }
    if (device == MIDI_MAPPER) {
        name = mapper;
        answer.wMid = MM_MICROSOFT;
        answer.wPid = MM_MIDI_MAPPER;
        answer.wTechnology = MOD_MAPPER;
    } else {
        name = card;
        answer.wMid = MM_CREATIVE;
        answer.wPid =
            voices == STEREO_VOICES ? MM_CREATIVE_FMSYNTH_STEREO : MM_CREATIVE_FMSYNTH_MONO;
        answer.wTechnology = MOD_FMSYNTH;
        answer.wVoices = DEVICE_VOICES;
        answer.wNotes = (WORD) voices;
    }
    answer.vDriverVersion = DEVICE_VERSION;
    for (int i = 0; name[i] != '\0' && i < MAXPNAMELEN - 1; i++) {
        answer.szPname[i] = name[i];
    }
    answer.wChannelMask = EVERY_CHANNEL;
    /* The mapper's says that it plays streams too: ours will once midiStreamOpen does. */
    answer.dwSupport = MIDICAPS_VOLUME;
    for (UINT i = 0; i < size && i < sizeof(answer); i++) {
        to[i] = from[i];
    }

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutOpen(HANDLE *handle, UINT device, DWORD callback, DWORD instance,
                            DWORD flags)
{
    DWORD kind = flags & CALLBACK_TYPEMASK;
    DWORD let_through =
        OPEN_FLAGS_LET_THROUGH | (device != MIDI_MAPPER ? OPEN_FLAG_FOR_A_DEVICE : 0);
    MidiOut *midi;
    MMRESULT answer;

    if (IsBadWritePtr(handle, sizeof(*handle)) || !callback_there(kind, callback)) {
        return MMSYSERR_INVALPARAM;
    }
    if ((flags & 0xFFFFUL & ~let_through) != 0) {
        return MMSYSERR_INVALFLAG;
    }
    if (!is_device(device)) {
        return MMSYSERR_BADDEVICEID;
    }
    midi = (MidiOut *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*midi));
    if (midi == 0) {
        return MMSYSERR_NOMEM;
    }
    midi->device = device;
    midi->kind = kind;
    midi->callback = callback;
    midi->instance = instance;
    EnterCriticalSection(&winmm_midi_lock);
    answer = winmm_fm_open();
    if (answer == MMSYSERR_NOERROR) {
        opened = midi;
    }
    LeaveCriticalSection(&winmm_midi_lock);
    if (answer != MMSYSERR_NOERROR) {
        HeapFree(GetProcessHeap(), 0, midi);
        return answer;
    }
    *handle = (HANDLE) midi;
    winmm_tell(kind, callback, (HANDLE) midi, MM_MOM_OPEN, instance, 0);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutClose(HANDLE handle)
{
    MidiOut *midi = 0;

    EnterCriticalSection(&winmm_midi_lock);
    if (is_open(handle)) {
        midi = opened;
        opened = 0;
        winmm_fm_close();
    }
    LeaveCriticalSection(&winmm_midi_lock);
    if (midi == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    winmm_tell(midi->kind, midi->callback, handle, MM_MOM_CLOSE, midi->instance, 0);
    HeapFree(GetProcessHeap(), 0, midi);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutShortMsg(HANDLE handle, DWORD message)
{
    MMRESULT answer = MMSYSERR_INVALHANDLE;

    EnterCriticalSection(&winmm_midi_lock);
    if (is_open(handle)) {
        if ((message & STATUS_BIT) != 0) {
            opened->status = (BYTE) message;
        } else {
            message = message << 8 | opened->status;
        }
        winmm_fm_message(message);
        winmm_fm_flush();
        answer = MMSYSERR_NOERROR;
    }
    LeaveCriticalSection(&winmm_midi_lock);

    return answer;
}

/* The data bytes that follow a channel's status. */
static DWORD data_after(BYTE status)
{
    return (status & 0xE0U) == 0xC0U ? 1 : 2;
}

/*
 * A buffer's messages. The FM synthesizer plays none of the system's, so those
 * go by unplayed: one for the clock changes nothing, whatever it stands in the
 * middle of, and any other ends the running status, its data dropped as all
 * data is that has no status.
 */
static void play_buffer(const BYTE *bytes, DWORD count)
{
    BYTE status = 0;
    DWORD message = 0;
    DWORD data = 0;

    for (DWORD i = 0; i < count; i++) {
        BYTE byte = bytes[i];

        if (byte >= FIRST_REAL_TIME_STATUS) {
            continue;
        }
        if ((byte & STATUS_BIT) != 0) {
            status = byte < FIRST_SYSTEM_STATUS ? byte : 0;
            opened->status = status;
            message = status;
            data = 0;
        } else if (status != 0) {
            data++;
            message |= (DWORD) byte << (8 * data);
            if (data == data_after(status)) {
                winmm_fm_message(message);
                message = status;
                data = 0;
            }
        }
    }
    winmm_fm_flush();
}

/* A header's bytes that every program has: Windows 95 takes one without the rest. */
static BOOL header_there(MIDIHDR *header, UINT size)
{
    return size >= offsetof(MIDIHDR, dwOffset) &&
           !IsBadWritePtr(header, offsetof(MIDIHDR, dwOffset));
}

/*
 * What stands in its reserved field makes a header a prepared one, not its flag
 * (PROVISIONAL): a program that clears the flags before each use still plays.
 */
MMRESULT WINAPI midiOutPrepareHeader(HANDLE handle, MIDIHDR *header, UINT size)
{
    if (!is_open_now(handle)) {
        return MMSYSERR_INVALHANDLE;
    }
    if (!header_there(header, size) || IsBadReadPtr(header->lpData, header->dwBufferLength)) {
        return MMSYSERR_INVALPARAM;
    }
    if ((header->dwFlags & MHDR_PREPARED) != 0) {
        return header->reserved == (DWORD) handle ? MMSYSERR_NOERROR : MMSYSERR_INVALPARAM;
    }
    header->reserved = (DWORD) handle;
    header->dwFlags |= MHDR_PREPARED;

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutUnprepareHeader(HANDLE handle, MIDIHDR *header, UINT size)
{
    if (!is_open_now(handle)) {
        return MMSYSERR_INVALHANDLE;
    }
    if (!header_there(header, size)) {
        return MMSYSERR_INVALPARAM;
    }
    if ((header->dwFlags & MHDR_INQUEUE) != 0) {
        return MIDIERR_STILLPLAYING;
    }
    header->dwFlags &= ~MHDR_PREPARED;
    if (header->reserved == (DWORD) handle) {
        header->reserved = 0;
    }

    return MMSYSERR_NOERROR;
}

/* The buffer's messages, played with the lock held: what the call answers. */
static MMRESULT send_buffer(HANDLE handle, MIDIHDR *header, UINT size)
{
    if (!is_open(handle)) {
        return MMSYSERR_INVALHANDLE;
    }
    if (size < offsetof(MIDIHDR, dwOffset) || IsBadWritePtr(header, size)) {
        return MMSYSERR_INVALPARAM;
    }
    if (header->reserved != (DWORD) handle) {
        return MIDIERR_UNPREPARED;
    }
    if ((header->dwFlags & MHDR_INQUEUE) != 0) {
        return MIDIERR_STILLPLAYING;
    }
    header->dwFlags = (header->dwFlags & ~MHDR_DONE) | MHDR_PREPARED;
    if (header->dwBufferLength == 0) {
        return MMSYSERR_INVALPARAM;
    }
    play_buffer((const BYTE *) header->lpData, header->dwBufferLength);
    header->dwFlags |= MHDR_DONE;

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutLongMsg(HANDLE handle, MIDIHDR *header, UINT size)
{
    DWORD kind = CALLBACK_NULL;
    DWORD callback = 0;
    DWORD instance = 0;
    MMRESULT answer;

    EnterCriticalSection(&winmm_midi_lock);
    answer = send_buffer(handle, header, size);
    if (answer == MMSYSERR_NOERROR) {
        kind = opened->kind;
        callback = opened->callback;
        instance = opened->instance;
    }
    LeaveCriticalSection(&winmm_midi_lock);
    /* Told without the lock: its function may send the next. */
    winmm_tell(kind, callback, handle, MM_MOM_DONE, instance, (DWORD) header);

    return answer;
}

MMRESULT WINAPI midiOutReset(HANDLE handle)
{
    MMRESULT answer = MMSYSERR_INVALHANDLE;

    EnterCriticalSection(&winmm_midi_lock);
    if (is_open(handle)) {
        winmm_fm_reset();
        answer = MMSYSERR_NOERROR;
    }
    LeaveCriticalSection(&winmm_midi_lock);

    return answer;
}

MMRESULT WINAPI midiOutGetVolume(HANDLE which, DWORD *volume)
{
    UINT device;

    if (device_of((DWORD) which, &device) != MMSYSERR_NOERROR) {
        return MMSYSERR_INVALHANDLE;
    }
    if (IsBadWritePtr(volume, sizeof(*volume))) {
        return MMSYSERR_INVALPARAM;
    }
    if (!is_device(device)) {
        return MMSYSERR_BADDEVICEID;
    }
    *volume = winmm_fm_volume();

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutSetVolume(HANDLE which, DWORD volume)
{
    UINT device;

    if (device_of((DWORD) which, &device) != MMSYSERR_NOERROR) {
        return MMSYSERR_INVALHANDLE;
    }
    if (!is_device(device)) {
        return MMSYSERR_BADDEVICEID;
    }
    EnterCriticalSection(&winmm_midi_lock);
    winmm_fm_set_volume(volume);
    LeaveCriticalSection(&winmm_midi_lock);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutGetID(HANDLE handle, UINT *device)
{
    UINT number;

    if (is_number((DWORD) handle) || device_of((DWORD) handle, &number) != MMSYSERR_NOERROR) {
        return MMSYSERR_INVALHANDLE;
    }
    if (IsBadWritePtr(device, sizeof(*device))) {
        return MMSYSERR_INVALPARAM;
    }
    *device = number;

    return MMSYSERR_NOERROR;
}

/* Every instrument is there at once: the driver has none to load ahead, and says so last. */
static MMRESULT cache_patches(HANDLE handle, const WORD *patches, UINT flags)
{
    if (!is_open_now(handle)) {
        return MMSYSERR_INVALHANDLE;
    }
    if (IsBadReadPtr(patches, PATCH_BYTES)) {
        return MMSYSERR_INVALPARAM;
    }

    return flags > MIDI_CACHE_LAST ? MMSYSERR_INVALFLAG : MMSYSERR_NOTSUPPORTED;
}

MMRESULT WINAPI midiOutCachePatches(HANDLE handle, UINT bank, WORD *patches, UINT flags)
{
    (void) bank;

    return cache_patches(handle, patches, flags);
}

MMRESULT WINAPI midiOutCacheDrumPatches(HANDLE handle, UINT patch, WORD *keys, UINT flags)
{
    (void) patch;

    return cache_patches(handle, keys, flags);
}

/* What a program asks the driver itself: the volume by a handle, and how many devices it has. */
MMRESULT WINAPI midiOutMessage(HANDLE which, UINT message, DWORD first, DWORD second)
{
    (void) second;
    if (is_number((DWORD) which)) {
        if (message >= DRV_QUERY_FIRST && message <= DRV_QUERY_LAST) {
            return MMSYSERR_NOTSUPPORTED;
        }
        if (message != MODM_GETNUMDEVS || IsBadWritePtr((void *) first, sizeof(DWORD))) {
            return MMSYSERR_INVALPARAM;
        }
        *(DWORD *) first = midiOutGetNumDevs();
        return MMSYSERR_NOERROR;
    }
    if (!is_open_now(which)) {
        return MMSYSERR_INVALHANDLE;
    }
    if (message == MODM_GETVOLUME) {
        return midiOutGetVolume(which, (DWORD *) first);
    }
    if (message == MODM_SETVOLUME) {
        return midiOutSetVolume(which, first);
    }

    return (message >= DRVM_MAPPER_FIRST && message <= DRVM_MAPPER_LAST) ||
                   message >= DRVM_DRIVERS_OWN
               ? MMSYSERR_NOTSUPPORTED
               : MMSYSERR_INVALPARAM;
}
