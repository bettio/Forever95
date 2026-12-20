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
 * DirectSound's buffers (ADR-494). A secondary buffer is the program's own
 * memory and a record in the kernel (private call 0xF070, ADR-492): Play,
 * Stop and every control hand the kernel the buffer's settings, and the audio
 * server mixes it from there (ADR-493). The play cursor is where the mixer
 * reads next, which the kernel writes into the buffer's status area. The
 * primary buffer is the server's own stream: its format is kept, nothing is
 * written into it.
 */

#include "directsound.h"
#include "dll_stub.h"

/* What the kernel takes for a buffer's settings (kernel/win32/user_startup.h). */
typedef struct
{
    DWORD samples;
    DWORD bytes;
    DWORD status;
} SoundPlace;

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
} SoundSettings;

/* The primary's size, in frames of its format. PROVISIONAL: the server's queue. */
#define PRIMARY_FRAMES 8192UL

static const GUID iid_unknown = DSOUND_IID_IUNKNOWN;
static const GUID iid_buffer = DSOUND_IID_IDIRECTSOUNDBUFFER;
static const GUID iid_3d_buffer = DSOUND_IID_IDIRECTSOUND3DBUFFER;

static const IDirectSoundBufferVtbl buffer_vtable;

static SoundBufferObject *buffer_of(IDirectSoundBuffer *self)
{
    return (SoundBufferObject *) self;
}

static DWORD buffer_call(DWORD operation, DWORD first, DWORD second)
{
    DWORD id = SOUND_BUFFER_CALL;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(operation), "+d"(first), "+b"(second)
                         :
                         : "memory", "cc");
    return id;
}

static void status_read(const SoundBufferObject *buffer, DWORD *position, DWORD *state)
{
    DWORD sequence;

    do {
        sequence = buffer->status.sequence;
        *position = buffer->status.position;
        *state = buffer->status.state;
    } while ((sequence & 1UL) != 0 || sequence != buffer->status.sequence);
}

static DWORD rate_of(const SoundBufferObject *buffer)
{
    return buffer->frequency != 0 ? buffer->frequency : buffer->format.nSamplesPerSec;
}

/* The buffer's settings to the kernel: the play state and position kept unless given. */
static HRESULT settings_given(SoundBufferObject *buffer, DWORD play, DWORD position)
{
    SoundSettings settings;

    settings.rate = buffer->format.nSamplesPerSec;
    settings.channels = buffer->format.nChannels;
    settings.bits = buffer->format.wBitsPerSample;
    settings.play = play;
    settings.position = position;
    settings.volume = buffer->volume;
    settings.pan = buffer->pan;
    settings.frequency = dsound_rules_mixer_frequency(buffer->frequency);
    switch (buffer_call(SOUND_BUFFER_SET, (DWORD) &buffer->status, (DWORD) &settings)) {
    case SOUND_BUFFER_OK:
        return DS_OK;
    case SOUND_BUFFER_BAD_FORMAT:
        return DSERR_BADFORMAT;
    default:
        return DSERR_GENERIC;
    }
}

static void cursors(const SoundBufferObject *buffer, DWORD *play, DWORD *write)
{
    DWORD position;
    DWORD state;
    DWORD lead = dsound_rules_lead(rate_of(buffer), buffer->shape.block, buffer->shape.bytes);

    status_read(buffer, &position, &state);
    if (position >= buffer->shape.bytes) {
        position = 0;
    }
    *play = position;
    *write =
        dsound_rules_write_cursor(position, lead, buffer->shape.bytes, state != SOUND_BUFFER_STOP);
}

/* A PCM format's 16 bytes: its cbSize is never read. */
static void format_copied(WAVEFORMATEX *format, const WAVEFORMATEX *from)
{
    for (DWORD index = 0; index < DSOUND_RULES_FORMAT_BYTES; index++) {
        ((BYTE *) format)[index] = ((const BYTE *) from)[index];
    }
    format->cbSize = 0;
}

static DWORD primary_bytes(const SoundBufferObject *buffer)
{
    return PRIMARY_FRAMES * buffer->owner->primary_format.nBlockAlign;
}

/*
 * A buffer whose DirectSound object has gone answers nothing.
 * PROVISIONAL: DirectX's answer to such a call.
 */
static HRESULT entered(SoundBufferObject *buffer)
{
    EnterCriticalSection(&directsound_lock);
    if (buffer->owner == NULL) {
        LeaveCriticalSection(&directsound_lock);
        return DSERR_INVALIDCALL;
    }
    return DS_OK;
}

static HRESULT left(HRESULT answer)
{
    LeaveCriticalSection(&directsound_lock);
    return answer;
}

static HRESULT WINAPI buffer_query_interface(IDirectSoundBuffer *self, REFIID riid, void **ppvObj)
{
    if (riid == NULL || ppvObj == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (directsound_same_guid(riid, &iid_unknown) || directsound_same_guid(riid, &iid_buffer)) {
        self->lpVtbl->AddRef(self);
        *ppvObj = self;
        return DS_OK;
    }
    /*
     * A buffer made with DSBCAPS_CTRL3D hands out its 3D face, as DirectX 6
     * did: a program that probes it calls into it whatever the answer.
     */
    if (directsound_same_guid(riid, &iid_3d_buffer) &&
        (buffer_of(self)->shape.flags & DSOUND_RULES_3D) != 0 && !buffer_of(self)->shape.primary) {
        self->lpVtbl->AddRef(self);
        *ppvObj = &buffer_of(self)->face3d;
        return DS_OK;
    }
    /* Property sets and notifications are not built: a program goes on without them. */
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_add_ref(IDirectSoundBuffer *self)
{
    ULONG count;

    EnterCriticalSection(&directsound_lock);
    count = (ULONG) ++buffer_of(self)->references;
    LeaveCriticalSection(&directsound_lock);
    return count;
}

static void samples_released(SoundSamples *samples)
{
    if (samples != NULL && --samples->references == 0) {
        HeapFree(directsound_heap, 0, samples->data);
        HeapFree(directsound_heap, 0, samples);
    }
}

/* The kernel forgets the buffer: it reads its memory no more. */
void directsound_buffer_orphan(SoundBufferObject *buffer)
{
    if (buffer->made) {
        buffer_call(SOUND_BUFFER_GIVE, (DWORD) &buffer->status, 0);
        buffer->made = FALSE;
    }
    if (buffer->owner != NULL && buffer->owner->primary == buffer) {
        buffer->owner->primary = NULL;
    }
    buffer->owner = NULL;
}

static ULONG WINAPI buffer_release(IDirectSoundBuffer *self)
{
    SoundBufferObject *buffer = buffer_of(self);
    ULONG count;

    EnterCriticalSection(&directsound_lock);
    count = (ULONG) --buffer->references;
    if (count == 0) {
        if (buffer->owner != NULL) {
            SoundBufferObject **link = &buffer->owner->buffers;

            while (*link != NULL && *link != buffer) {
                link = &(*link)->next;
            }
            if (*link == buffer) {
                *link = buffer->next;
            }
        }
        directsound_buffer_orphan(buffer);
        samples_released(buffer->samples);
        HeapFree(directsound_heap, 0, buffer);
    }
    LeaveCriticalSection(&directsound_lock);
    return count;
}

/* DirectX 3's size only. PROVISIONAL: the primary's flags and size. */
static HRESULT WINAPI buffer_get_caps(IDirectSoundBuffer *self, DSBCAPS *lpDSBufferCaps)
{
    SoundBufferObject *buffer = buffer_of(self);
    DSBCAPS caps;

    if (lpDSBufferCaps == NULL || IsBadReadPtr(lpDSBufferCaps, sizeof(DWORD)) ||
        lpDSBufferCaps->dwSize != DSOUND_RULES_BUFFER_CAPS_BYTES ||
        IsBadWritePtr(lpDSBufferCaps, DSOUND_RULES_BUFFER_CAPS_BYTES)) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    caps.dwSize = DSOUND_RULES_BUFFER_CAPS_BYTES;
    caps.dwFlags = buffer->shape.flags;
    caps.dwBufferBytes = buffer->shape.primary ? primary_bytes(buffer) : buffer->shape.bytes;
    caps.dwUnlockTransferRate = 0;
    caps.dwPlayCpuOverhead = 0;
    *lpDSBufferCaps = caps;
    return left(DS_OK);
}

/* PROVISIONAL: the primary's cursors, which no program here reads. */
static HRESULT WINAPI buffer_get_current_position(IDirectSoundBuffer *self,
                                                  DWORD *lpdwCurrentPlayCursor,
                                                  DWORD *lpdwCurrentWriteCursor)
{
    SoundBufferObject *buffer = buffer_of(self);
    DWORD play = 0;
    DWORD write = 0;

    if ((lpdwCurrentPlayCursor == NULL && lpdwCurrentWriteCursor == NULL) ||
        (lpdwCurrentPlayCursor != NULL && IsBadWritePtr(lpdwCurrentPlayCursor, sizeof(DWORD))) ||
        (lpdwCurrentWriteCursor != NULL && IsBadWritePtr(lpdwCurrentWriteCursor, sizeof(DWORD)))) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (!buffer->shape.primary) {
        cursors(buffer, &play, &write);
    }
    if (lpdwCurrentPlayCursor != NULL) {
        *lpdwCurrentPlayCursor = play;
    }
    if (lpdwCurrentWriteCursor != NULL) {
        *lpdwCurrentWriteCursor = write;
    }
    return left(DS_OK);
}

/* DirectX 6 wrote a PCM format's 16 bytes, and told a program with no room so. */
static HRESULT WINAPI buffer_get_format(IDirectSoundBuffer *self, WAVEFORMATEX *lpwfxFormat,
                                        DWORD dwSizeAllocated, DWORD *lpdwSizeWritten)
{
    SoundBufferObject *buffer = buffer_of(self);
    const WAVEFORMATEX *format;

    if (lpwfxFormat == NULL) {
        if (lpdwSizeWritten == NULL || IsBadWritePtr(lpdwSizeWritten, sizeof(DWORD))) {
            return DSERR_INVALIDPARAM;
        }
        *lpdwSizeWritten = DSOUND_RULES_FORMAT_BYTES;
        return DS_OK;
    }
    if (dwSizeAllocated < DSOUND_RULES_FORMAT_BYTES ||
        IsBadWritePtr(lpwfxFormat, DSOUND_RULES_FORMAT_BYTES) ||
        (lpdwSizeWritten != NULL && IsBadWritePtr(lpdwSizeWritten, sizeof(DWORD)))) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    format = buffer->shape.primary ? &buffer->owner->primary_format : &buffer->format;
    for (DWORD index = 0; index < DSOUND_RULES_FORMAT_BYTES; index++) {
        ((BYTE *) lpwfxFormat)[index] = ((const BYTE *) format)[index];
    }
    if (lpdwSizeWritten != NULL) {
        *lpdwSizeWritten = DSOUND_RULES_FORMAT_BYTES;
    }
    return left(DS_OK);
}

/* A control a buffer was not made with is DSERR_CONTROLUNAVAIL (a game's SetPan(-7)). */
static HRESULT control_read(IDirectSoundBuffer *self, DWORD control, void *into)
{
    SoundBufferObject *buffer = buffer_of(self);

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if ((buffer->shape.flags & control) == 0) {
        return left(DSERR_CONTROLUNAVAIL);
    }
    if (into == NULL || IsBadWritePtr(into, sizeof(DWORD))) {
        return left(DSERR_INVALIDPARAM);
    }
    switch (control) {
    case DSOUND_RULES_VOLUME:
        *(LONG *) into = buffer->volume;
        break;
    case DSOUND_RULES_PAN:
        *(LONG *) into = buffer->pan;
        break;
    default:
        *(DWORD *) into =
            buffer->shape.primary ? buffer->owner->primary_format.nSamplesPerSec : rate_of(buffer);
        break;
    }
    return left(DS_OK);
}

static HRESULT WINAPI buffer_get_volume(IDirectSoundBuffer *self, LONG *lplVolume)
{
    return control_read(self, DSOUND_RULES_VOLUME, lplVolume);
}

static HRESULT WINAPI buffer_get_pan(IDirectSoundBuffer *self, LONG *lplPan)
{
    return control_read(self, DSOUND_RULES_PAN, lplPan);
}

static HRESULT WINAPI buffer_get_frequency(IDirectSoundBuffer *self, DWORD *lpdwFrequency)
{
    return control_read(self, DSOUND_RULES_FREQUENCY, lpdwFrequency);
}

/* The state the kernel last wrote: a buffer played once has stopped by itself at its end. */
static HRESULT WINAPI buffer_get_status(IDirectSoundBuffer *self, DWORD *lpdwStatus)
{
    SoundBufferObject *buffer = buffer_of(self);
    DWORD position;
    DWORD state;

    if (lpdwStatus == NULL || IsBadWritePtr(lpdwStatus, sizeof(DWORD))) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        state = buffer->primary_play;
    } else {
        status_read(buffer, &position, &state);
    }
    switch (state) {
    case SOUND_BUFFER_ONCE:
        *lpdwStatus = DSBSTATUS_PLAYING;
        break;
    case SOUND_BUFFER_LOOP:
        *lpdwStatus = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
        break;
    default:
        *lpdwStatus = 0;
        break;
    }
    return left(DS_OK);
}

static HRESULT WINAPI buffer_initialize(IDirectSoundBuffer *self, IDirectSound *lpDirectSound,
                                        const DSBUFFERDESC *lpcDSBufferDesc)
{
    (void) self;
    (void) lpDirectSound;
    (void) lpcDSBufferDesc;

    return DSERR_ALREADYINITIALIZED;
}

/*
 * The primary is written only at DSSCL_WRITEPRIMARY, where the server would
 * have to stop mixing for it: not built.
 */
static HRESULT primary_written(SoundBufferObject *buffer)
{
    static unsigned char said;

    if (buffer->owner->level < DSSCL_WRITEPRIMARY) {
        return DSERR_PRIOLEVELNEEDED;
    }
    dll_stub_said("DSOUND!IDirectSoundBuffer::Lock(primary)", &said);
    return DSERR_UNSUPPORTED;
}

static HRESULT WINAPI buffer_lock(IDirectSoundBuffer *self, DWORD dwOffset, DWORD dwBytes,
                                  void **ppvAudioPtr1, DWORD *pdwAudioBytes1, void **ppvAudioPtr2,
                                  DWORD *pdwAudioBytes2, DWORD dwFlags)
{
    SoundBufferObject *buffer = buffer_of(self);
    DsoundRulesLock lock;
    DWORD play;
    DWORD write;

    if (ppvAudioPtr1 == NULL || pdwAudioBytes1 == NULL ||
        IsBadWritePtr(ppvAudioPtr1, sizeof(void *)) ||
        IsBadWritePtr(pdwAudioBytes1, sizeof(DWORD)) ||
        (ppvAudioPtr2 != NULL &&
         (pdwAudioBytes2 == NULL || IsBadWritePtr(ppvAudioPtr2, sizeof(void *)) ||
          IsBadWritePtr(pdwAudioBytes2, sizeof(DWORD))))) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        return left(primary_written(buffer));
    }
    cursors(buffer, &play, &write);
    if (dsound_rules_lock(buffer->shape.bytes, dwOffset, dwBytes, dwFlags, write,
                          ppvAudioPtr2 != NULL, &lock) != DsoundRulesOk) {
        return left(DSERR_INVALIDPARAM);
    }
    *ppvAudioPtr1 = buffer->samples->data + lock.offset;
    *pdwAudioBytes1 = lock.first;
    if (ppvAudioPtr2 != NULL) {
        *ppvAudioPtr2 = lock.second != 0 ? buffer->samples->data : NULL;
        *pdwAudioBytes2 = lock.second;
    }
    return left(DS_OK);
}

/*
 * The primary plays only looping, as DirectX documents it, and only says so:
 * the server mixes whether or not it plays.
 * PROVISIONAL until Q106DSND's play cases: Play's argument checks.
 */
static HRESULT WINAPI buffer_play(IDirectSoundBuffer *self, DWORD dwReserved1, DWORD dwPriority,
                                  DWORD dwFlags)
{
    SoundBufferObject *buffer = buffer_of(self);

    if (dwReserved1 != 0 || dwPriority != 0 || (dwFlags & ~DSBPLAY_LOOPING) != 0) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        if ((dwFlags & DSBPLAY_LOOPING) == 0) {
            return left(DSERR_INVALIDPARAM);
        }
        buffer->primary_play = SOUND_BUFFER_LOOP;
        return left(DS_OK);
    }
    return left(settings_given(
        buffer, (dwFlags & DSBPLAY_LOOPING) != 0 ? SOUND_BUFFER_LOOP : SOUND_BUFFER_ONCE,
        SOUND_BUFFER_POSITION_KEPT));
}

static HRESULT WINAPI buffer_set_current_position(IDirectSoundBuffer *self, DWORD dwNewPosition)
{
    SoundBufferObject *buffer = buffer_of(self);

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        return left(DSERR_INVALIDCALL);
    }
    if (dwNewPosition >= buffer->shape.bytes) {
        return left(DSERR_INVALIDPARAM);
    }
    return left(settings_given(buffer, SOUND_BUFFER_PLAY_KEPT, dwNewPosition));
}

/*
 * Only the primary has a format to set, at the priority level; every buffer
 * is mixed into the server's own stream, whatever it says.
 * PROVISIONAL until Q106DSND's SetFormat cases: the checks and their order.
 */
static HRESULT WINAPI buffer_set_format(IDirectSoundBuffer *self, const WAVEFORMATEX *lpcfxFormat)
{
    SoundBufferObject *buffer = buffer_of(self);
    WAVEFORMATEX format;

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (!buffer->shape.primary) {
        return left(DSERR_INVALIDCALL);
    }
    if (buffer->owner->level < DSSCL_PRIORITY) {
        return left(DSERR_PRIOLEVELNEEDED);
    }
    if (lpcfxFormat == NULL || IsBadReadPtr(lpcfxFormat, DSOUND_RULES_FORMAT_BYTES)) {
        return left(DSERR_INVALIDPARAM);
    }
    format_copied(&format, lpcfxFormat);
    if (format.wFormatTag != WAVE_FORMAT_PCM || (format.nChannels != 1 && format.nChannels != 2) ||
        (format.wBitsPerSample != 8 && format.wBitsPerSample != 16) ||
        format.nSamplesPerSec < DSOUND_RULES_FREQUENCY_MIN ||
        format.nSamplesPerSec > DSOUND_RULES_FREQUENCY_MAX) {
        return left(DSERR_BADFORMAT);
    }
    format.nBlockAlign = (WORD) (format.nChannels * format.wBitsPerSample / 8);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    format.cbSize = 0;
    buffer->owner->primary_format = format;
    return left(DS_OK);
}

/*
 * PROVISIONAL: the primary's volume and pan are kept and read back, the mix
 * unchanged by them.
 */
static HRESULT control_written(IDirectSoundBuffer *self, DWORD control, LONG value)
{
    SoundBufferObject *buffer = buffer_of(self);

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if ((buffer->shape.flags & control) == 0) {
        return left(DSERR_CONTROLUNAVAIL);
    }
    switch (control) {
    case DSOUND_RULES_VOLUME:
        if (value < DSBVOLUME_MIN || value > DSBVOLUME_MAX) {
            return left(DSERR_INVALIDPARAM);
        }
        buffer->volume = value;
        break;
    case DSOUND_RULES_PAN:
        if (value < DSBPAN_LEFT || value > DSBPAN_RIGHT) {
            return left(DSERR_INVALIDPARAM);
        }
        buffer->pan = value;
        break;
    default:
        if (buffer->shape.primary) {
            return left(DSERR_CONTROLUNAVAIL);
        }
        if (value != 0 && ((DWORD) value < DSOUND_RULES_FREQUENCY_MIN ||
                           (DWORD) value > DSOUND_RULES_FREQUENCY_MAX)) {
            return left(DSERR_INVALIDPARAM);
        }
        buffer->frequency = (DWORD) value;
        break;
    }
    if (buffer->shape.primary) {
        return left(DS_OK);
    }
    return left(settings_given(buffer, SOUND_BUFFER_PLAY_KEPT, SOUND_BUFFER_POSITION_KEPT));
}

static HRESULT WINAPI buffer_set_volume(IDirectSoundBuffer *self, LONG lVolume)
{
    return control_written(self, DSOUND_RULES_VOLUME, lVolume);
}

static HRESULT WINAPI buffer_set_pan(IDirectSoundBuffer *self, LONG lPan)
{
    return control_written(self, DSOUND_RULES_PAN, lPan);
}

static HRESULT WINAPI buffer_set_frequency(IDirectSoundBuffer *self, DWORD dwFrequency)
{
    return control_written(self, DSOUND_RULES_FREQUENCY, (LONG) dwFrequency);
}

/* The cursors stay where the mixer stopped reading (Q106DPOS's stop). */
static HRESULT WINAPI buffer_stop(IDirectSoundBuffer *self)
{
    SoundBufferObject *buffer = buffer_of(self);

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        buffer->primary_play = SOUND_BUFFER_STOP;
        return left(DS_OK);
    }
    return left(settings_given(buffer, SOUND_BUFFER_STOP, SOUND_BUFFER_POSITION_KEPT));
}

/*
 * The kernel reads the samples where they are, so an Unlock has nothing to
 * hand on; it only checks the pieces are the buffer's.
 * PROVISIONAL until Q106DSND's lock cases: which wrong lengths are refused.
 */
static HRESULT WINAPI buffer_unlock(IDirectSoundBuffer *self, void *pvAudioPtr1,
                                    DWORD dwAudioBytes1, void *pvAudioPtr2, DWORD dwAudioBytes2)
{
    SoundBufferObject *buffer = buffer_of(self);
    BYTE *start;
    BYTE *first = (BYTE *) pvAudioPtr1;
    DWORD bytes;

    if (entered(buffer) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    if (buffer->shape.primary) {
        return left(primary_written(buffer));
    }
    start = buffer->samples->data;
    bytes = buffer->shape.bytes;
    if (first < start || first >= start + bytes ||
        dwAudioBytes1 > (DWORD) (start + bytes - first) ||
        (pvAudioPtr2 != NULL && ((BYTE *) pvAudioPtr2 != start || dwAudioBytes2 > bytes))) {
        return left(DSERR_INVALIDPARAM);
    }
    return left(DS_OK);
}

/* A buffer in memory is never lost. */
static HRESULT WINAPI buffer_restore(IDirectSoundBuffer *self)
{
    (void) self;

    return DS_OK;
}

static const IDirectSoundBufferVtbl buffer_vtable = {
    buffer_query_interface,
    buffer_add_ref,
    buffer_release,
    buffer_get_caps,
    buffer_get_current_position,
    buffer_get_format,
    buffer_get_volume,
    buffer_get_pan,
    buffer_get_frequency,
    buffer_get_status,
    buffer_initialize,
    buffer_lock,
    buffer_play,
    buffer_set_current_position,
    buffer_set_format,
    buffer_set_volume,
    buffer_set_pan,
    buffer_set_frequency,
    buffer_stop,
    buffer_unlock,
    buffer_restore,
};

static SoundBufferObject *buffer_object(DirectSoundObject *owner)
{
    SoundBufferObject *buffer =
        (SoundBufferObject *) HeapAlloc(directsound_heap, HEAP_ZERO_MEMORY, sizeof(*buffer));

    if (buffer != NULL) {
        buffer->face.lpVtbl = &buffer_vtable;
        buffer->references = 1;
        buffer->owner = owner;
        directsound_buffer_3d_start(buffer);
    }
    return buffer;
}

/* The kernel's record for a secondary buffer, stopped at its start. */
static HRESULT buffer_recorded(SoundBufferObject *buffer)
{
    SoundPlace place = {(DWORD) buffer->samples->data, buffer->shape.bytes,
                        (DWORD) &buffer->status};

    switch (buffer_call(SOUND_BUFFER_MAKE, (DWORD) &place, 0)) {
    case SOUND_BUFFER_OK:
        break;
    case SOUND_BUFFER_NO_DEVICE:
        return DSERR_NODRIVER;
    case SOUND_BUFFER_NO_MEMORY:
        return DSERR_OUTOFMEMORY;
    default:
        return DSERR_GENERIC;
    }
    buffer->made = TRUE;
    return settings_given(buffer, SOUND_BUFFER_STOP, 0);
}

static void buffer_linked(DirectSoundObject *owner, SoundBufferObject *buffer,
                          IDirectSoundBuffer **made)
{
    buffer->next = owner->buffers;
    owner->buffers = buffer;
    *made = &buffer->face;
}

/* A second CreateSoundBuffer for the primary hands out the one it has. PROVISIONAL. */
static HRESULT primary_made(DirectSoundObject *owner, const DsoundRulesBuffer *shape,
                            IDirectSoundBuffer **made)
{
    SoundBufferObject *buffer;

    if (owner->primary != NULL) {
        owner->primary->references++;
        *made = &owner->primary->face;
        return DS_OK;
    }
    buffer = buffer_object(owner);
    if (buffer == NULL) {
        return DSERR_OUTOFMEMORY;
    }
    buffer->shape = *shape;
    owner->primary = buffer;
    buffer_linked(owner, buffer, made);
    return DS_OK;
}

HRESULT directsound_buffer_make(DirectSoundObject *owner, const DSBUFFERDESC *description,
                                IDirectSoundBuffer **made)
{
    DsoundRulesRequest request;
    DsoundRulesBuffer shape;
    DSBUFFERDESC copy;
    WAVEFORMATEX format = {0, 0, 0, 0, 0, 0, 0};
    SoundBufferObject *buffer;
    HRESULT answer;

    if (IsBadReadPtr(description, sizeof(DWORD))) {
        return DSERR_INVALIDPARAM;
    }
    request.size = description->dwSize;
    if (request.size != DSOUND_RULES_DESC_BYTES || IsBadReadPtr(description, sizeof(copy))) {
        return DSERR_INVALIDPARAM;
    }
    copy = *description;
    request.flags = copy.dwFlags;
    request.bytes = copy.dwBufferBytes;
    request.has_format = copy.lpwfxFormat != NULL;
    if (request.has_format) {
        /* Movies made with a common player leave a PCM format's cbSize stray. */
        if (IsBadReadPtr(copy.lpwfxFormat, DSOUND_RULES_FORMAT_BYTES)) {
            return DSERR_INVALIDPARAM;
        }
        format_copied(&format, copy.lpwfxFormat);
        request.tag = format.wFormatTag;
        request.channels = format.nChannels;
        request.rate = format.nSamplesPerSec;
        request.bits = format.wBitsPerSample;
    }
    switch (dsound_rules_buffer(&request, &shape)) {
    case DsoundRulesOk:
        break;
    case DsoundRulesBadFormat:
        return DSERR_BADFORMAT;
    case DsoundRulesNoHardware:
        /* DirectX 6's answer for a hardware buffer on the reference's card (Q106DSND's f4). */
        return DSERR_BUFFERLOST;
    default:
        return DSERR_INVALIDPARAM;
    }
    if (shape.primary) {
        return primary_made(owner, &shape, made);
    }
    buffer = buffer_object(owner);
    if (buffer == NULL) {
        return DSERR_OUTOFMEMORY;
    }
    buffer->shape = shape;
    buffer->format = format;
    buffer->format.nBlockAlign = (WORD) shape.block;
    buffer->format.nAvgBytesPerSec = format.nSamplesPerSec * shape.block;
    buffer->format.cbSize = 0;
    buffer->samples =
        (SoundSamples *) HeapAlloc(directsound_heap, HEAP_ZERO_MEMORY, sizeof(SoundSamples));
    if (buffer->samples != NULL) {
        buffer->samples->references = 1;
        buffer->samples->bytes = shape.bytes;
        buffer->samples->data = (BYTE *) HeapAlloc(directsound_heap, 0, shape.bytes);
    }
    if (buffer->samples == NULL || buffer->samples->data == NULL) {
        if (buffer->samples != NULL) {
            HeapFree(directsound_heap, 0, buffer->samples);
        }
        HeapFree(directsound_heap, 0, buffer);
        return DSERR_OUTOFMEMORY;
    }
    /* Silence, as each depth has it. */
    for (DWORD index = 0; index < shape.bytes; index++) {
        buffer->samples->data[index] = format.wBitsPerSample == 8 ? 0x80 : 0;
    }
    answer = buffer_recorded(buffer);
    if (answer != DS_OK) {
        directsound_buffer_orphan(buffer);
        samples_released(buffer->samples);
        HeapFree(directsound_heap, 0, buffer);
        return answer;
    }
    buffer_linked(owner, buffer, made);
    return DS_OK;
}

/*
 * A duplicate plays the same samples with cursors, controls and a state of
 * its own; the primary has none. PROVISIONAL until a probe duplicates.
 */
HRESULT directsound_buffer_duplicate(DirectSoundObject *owner, SoundBufferObject *original,
                                     IDirectSoundBuffer **made)
{
    SoundBufferObject *buffer;
    HRESULT answer;

    if (original->owner != owner || original->shape.primary) {
        return DSERR_INVALIDCALL;
    }
    buffer = buffer_object(owner);
    if (buffer == NULL) {
        return DSERR_OUTOFMEMORY;
    }
    buffer->shape = original->shape;
    buffer->format = original->format;
    buffer->volume = original->volume;
    buffer->pan = original->pan;
    buffer->frequency = original->frequency;
    buffer->samples = original->samples;
    buffer->samples->references++;
    answer = buffer_recorded(buffer);
    if (answer != DS_OK) {
        directsound_buffer_orphan(buffer);
        samples_released(buffer->samples);
        HeapFree(directsound_heap, 0, buffer);
        return answer;
    }
    buffer_linked(owner, buffer, made);
    return DS_OK;
}
