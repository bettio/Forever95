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
 * The DirectSound object (ADR-494): IDirectSound as DirectX 6 answered on the
 * reference's Sound Blaster 16 (Q106DSND), its buffers made and given back
 * here, and all of them forgotten by the kernel at its last Release.
 */

#include "directsound.h"

/* DirectX 6's caps for the reference's card: what it can play, one primary buffer. */
#define CAPS_FLAGS 0x0000004FUL
#define CAPS_LAST_WORD 0x0004001EUL

static const GUID iid_unknown = DSOUND_IID_IUNKNOWN;
static const GUID iid_directsound = DSOUND_IID_IDIRECTSOUND;

static DirectSoundObject *object_of(IDirectSound *self)
{
    return (DirectSoundObject *) self;
}

/*
 * IUnknown and IDirectSound are the object itself; DirectX 6 left the out
 * pointer as it was for anything else.
 */
static HRESULT WINAPI ds_query_interface(IDirectSound *self, REFIID riid, void **ppvObj)
{
    if (riid == NULL || ppvObj == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (directsound_same_guid(riid, &iid_unknown) ||
        directsound_same_guid(riid, &iid_directsound)) {
        self->lpVtbl->AddRef(self);
        *ppvObj = self;
        return DS_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI ds_add_ref(IDirectSound *self)
{
    DirectSoundObject *object = object_of(self);
    ULONG count;

    EnterCriticalSection(&directsound_lock);
    count = (ULONG) ++object->references;
    LeaveCriticalSection(&directsound_lock);
    return count;
}

/* Its last Release takes every buffer from the kernel; their objects wait for their own. */
static ULONG WINAPI ds_release(IDirectSound *self)
{
    DirectSoundObject *object = object_of(self);
    ULONG count;

    EnterCriticalSection(&directsound_lock);
    count = (ULONG) --object->references;
    if (count == 0) {
        while (object->buffers != NULL) {
            SoundBufferObject *buffer = object->buffers;

            object->buffers = buffer->next;
            directsound_buffer_orphan(buffer);
        }
        HeapFree(directsound_heap, 0, object);
    }
    LeaveCriticalSection(&directsound_lock);
    return count;
}

static HRESULT WINAPI ds_create_sound_buffer(IDirectSound *self,
                                             const DSBUFFERDESC *lpcDSBufferDesc,
                                             IDirectSoundBuffer **lplpDirectSoundBuffer,
                                             IUnknown *pUnkOuter)
{
    HRESULT answer;

    if (lplpDirectSoundBuffer == NULL || IsBadWritePtr(lplpDirectSoundBuffer, sizeof(void *))) {
        return DSERR_INVALIDPARAM;
    }
    *lplpDirectSoundBuffer = NULL;
    if (lpcDSBufferDesc == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (pUnkOuter != NULL) {
        return DSERR_NOAGGREGATION;
    }
    EnterCriticalSection(&directsound_lock);
    answer = directsound_buffer_make(object_of(self), lpcDSBufferDesc, lplpDirectSoundBuffer);
    LeaveCriticalSection(&directsound_lock);
    return answer;
}

/* DirectX 6 wrote every word of a structure of DirectX 3's size, and refused any other. */
static HRESULT WINAPI ds_get_caps(IDirectSound *self, DSCAPS *lpDSCaps)
{
    DSCAPS caps;

    (void) self;
    if (lpDSCaps == NULL || IsBadReadPtr(lpDSCaps, sizeof(DWORD)) ||
        lpDSCaps->dwSize != DSOUND_RULES_CAPS_BYTES ||
        IsBadWritePtr(lpDSCaps, DSOUND_RULES_CAPS_BYTES)) {
        return DSERR_INVALIDPARAM;
    }
    for (DWORD index = 0; index < sizeof(caps); index++) {
        ((BYTE *) &caps)[index] = 0;
    }
    caps.dwSize = DSOUND_RULES_CAPS_BYTES;
    caps.dwFlags = CAPS_FLAGS;
    caps.dwPrimaryBuffers = 1;
    caps.dwReserved2 = CAPS_LAST_WORD;
    *lpDSCaps = caps;
    return DS_OK;
}

static HRESULT WINAPI ds_duplicate_sound_buffer(IDirectSound *self,
                                                IDirectSoundBuffer *lpDsbOriginal,
                                                IDirectSoundBuffer **lplpDsbDuplicate)
{
    HRESULT answer;

    if (lplpDsbDuplicate == NULL || IsBadWritePtr(lplpDsbDuplicate, sizeof(void *))) {
        return DSERR_INVALIDPARAM;
    }
    *lplpDsbDuplicate = NULL;
    if (lpDsbOriginal == NULL) {
        return DSERR_INVALIDPARAM;
    }
    EnterCriticalSection(&directsound_lock);
    answer = directsound_buffer_duplicate(object_of(self), (SoundBufferObject *) lpDsbOriginal,
                                          lplpDsbDuplicate);
    LeaveCriticalSection(&directsound_lock);
    return answer;
}

/*
 * DirectX 6 took any window but none, even one that is not a window, and the
 * four levels.
 * PROVISIONAL: the window's focus is not followed; every buffer plays as if
 * DSBCAPS_GLOBALFOCUS were asked.
 */
static HRESULT WINAPI ds_set_cooperative_level(IDirectSound *self, HWND hwnd, DWORD dwLevel)
{
    DirectSoundObject *object = object_of(self);

    if (hwnd == NULL || dwLevel < DSSCL_NORMAL || dwLevel > DSSCL_WRITEPRIMARY) {
        return DSERR_INVALIDPARAM;
    }
    EnterCriticalSection(&directsound_lock);
    object->window = hwnd;
    object->level = dwLevel;
    LeaveCriticalSection(&directsound_lock);
    return DS_OK;
}

/* DirectX 6 asked for the priority level first (Q106DSND, before any level). */
static HRESULT WINAPI ds_compact(IDirectSound *self)
{
    return object_of(self)->level < DSSCL_PRIORITY ? DSERR_PRIOLEVELNEEDED : DS_OK;
}

static HRESULT WINAPI ds_get_speaker_config(IDirectSound *self, DWORD *lpdwSpeakerConfig)
{
    if (lpdwSpeakerConfig == NULL || IsBadWritePtr(lpdwSpeakerConfig, sizeof(DWORD))) {
        return DSERR_INVALIDPARAM;
    }
    *lpdwSpeakerConfig = object_of(self)->speakers;
    return DS_OK;
}

/* PROVISIONAL: kept and read back, the mix unchanged. */
static HRESULT WINAPI ds_set_speaker_config(IDirectSound *self, DWORD dwSpeakerConfig)
{
    object_of(self)->speakers = dwSpeakerConfig;
    return DS_OK;
}

static HRESULT WINAPI ds_initialize(IDirectSound *self, GUID *lpGuid)
{
    (void) self;
    (void) lpGuid;

    return DSERR_ALREADYINITIALIZED;
}

/* clang-format packs a vtable into columns: its methods stay a line each, in DirectX 3's order. */
/* clang-format off */
static const IDirectSoundVtbl ds_vtable = {
    ds_query_interface,
    ds_add_ref,
    ds_release,
    ds_create_sound_buffer,
    ds_get_caps,
    ds_duplicate_sound_buffer,
    ds_set_cooperative_level,
    ds_compact,
    ds_get_speaker_config,
    ds_set_speaker_config,
    ds_initialize,
};
/* clang-format on */

/* DirectSound's own primary format until a program sets one: 22,050 Hz, 8-bit stereo. */
HRESULT directsound_object_make(IDirectSound **made)
{
    DirectSoundObject *object =
        (DirectSoundObject *) HeapAlloc(directsound_heap, HEAP_ZERO_MEMORY, sizeof(*object));

    if (object == NULL) {
        return DSERR_OUTOFMEMORY;
    }
    object->face.lpVtbl = &ds_vtable;
    object->references = 1;
    object->speakers = DSSPEAKER_STEREO;
    object->primary_format.wFormatTag = WAVE_FORMAT_PCM;
    object->primary_format.nChannels = 2;
    object->primary_format.nSamplesPerSec = 22050;
    object->primary_format.wBitsPerSample = 8;
    object->primary_format.nBlockAlign = 2;
    object->primary_format.nAvgBytesPerSec = 44100;
    *made = &object->face;
    return DS_OK;
}
