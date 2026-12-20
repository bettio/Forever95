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
 * DSOUND.DLL's objects (ADR-494): the DirectSound object and its buffers. A
 * secondary buffer's samples are the program's own memory, which the kernel
 * reads for the audio server's mixer while it plays (ADR-492, ADR-493); the
 * kernel writes where the mixer has read to into the buffer's status area.
 * Every object's state is changed under one lock.
 */

#ifndef _DIRECTSOUND_H_
#define _DIRECTSOUND_H_

#include "dsound.h"
#include "dsound_rules.h"

/* DirectSound's buffers' call (kernel/win32/user_startup.h). */
#define SOUND_BUFFER_CALL 0xF070UL
#define SOUND_BUFFER_MAKE 0UL
#define SOUND_BUFFER_SET 1UL
#define SOUND_BUFFER_GIVE 2UL
#define SOUND_BUFFER_OK 0UL
#define SOUND_BUFFER_NO_DEVICE 1UL
#define SOUND_BUFFER_NO_MEMORY 2UL
#define SOUND_BUFFER_BAD_FORMAT 4UL
#define SOUND_BUFFER_STOP 0UL
#define SOUND_BUFFER_ONCE 1UL
#define SOUND_BUFFER_LOOP 2UL
#define SOUND_BUFFER_POSITION_KEPT 0xFFFFFFFFUL
#define SOUND_BUFFER_PLAY_KEPT 0xFFFFFFFFUL

/* What the kernel writes: read between two equal even sequences. */
typedef struct
{
    volatile DWORD sequence;
    volatile DWORD position;
    volatile DWORD state;
    volatile DWORD generation;
} SoundStatus;

/* A buffer's samples, shared with its duplicates until the last is released. */
typedef struct
{
    LONG references;
    DWORD bytes;
    BYTE *data;
} SoundSamples;

typedef struct DirectSoundObject DirectSoundObject;
typedef struct SoundBufferObject SoundBufferObject;

struct SoundBufferObject
{
    /* First, so that the interface pointer is the object. */
    IDirectSoundBuffer face;
    LONG references;
    /* NULL once the DirectSound object has gone: the buffer then answers nothing. */
    DirectSoundObject *owner;
    SoundBufferObject *next;
    DsoundRulesBuffer shape;
    WAVEFORMATEX format;
    /* NULL for the primary, which the server's own stream is. */
    SoundSamples *samples;
    /* Its address names the buffer to the kernel. */
    SoundStatus status;
    BOOL made;
    LONG volume;
    LONG pan;
    DWORD frequency;
    /* The primary's: it plays as long as the program says. */
    DWORD primary_play;
    /* A DSBCAPS_CTRL3D buffer's other face, which shares its reference count. */
    IDirectSound3DBuffer face3d;
    DS3DBUFFER three_d;
};

struct DirectSoundObject
{
    IDirectSound face;
    LONG references;
    DWORD level;
    HWND window;
    DWORD speakers;
    SoundBufferObject *buffers;
    /* The one primary buffer, while it is held. */
    SoundBufferObject *primary;
    /* The primary's format, which every buffer is mixed into. */
    WAVEFORMATEX primary_format;
};

/* KERNEL32's, which win32.h does not declare. */
__declspec(dllimport) HANDLE WINAPI HeapCreate(DWORD flOptions, DWORD dwInitialSize,
                                               DWORD dwMaximumSize);
__declspec(dllimport) BOOL WINAPI HeapDestroy(HANDLE hHeap);
__declspec(dllimport) void WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);

extern CRITICAL_SECTION directsound_lock;
extern HANDLE directsound_heap;

BOOL directsound_same_guid(const GUID *a, const GUID *b);
BOOL directsound_device_present(void);
HRESULT directsound_object_make(IDirectSound **made);
HRESULT directsound_buffer_make(DirectSoundObject *owner, const DSBUFFERDESC *description,
                                IDirectSoundBuffer **made);
HRESULT directsound_buffer_duplicate(DirectSoundObject *owner, SoundBufferObject *original,
                                     IDirectSoundBuffer **made);
void directsound_buffer_orphan(SoundBufferObject *buffer);
void directsound_buffer_3d_start(SoundBufferObject *buffer);

#endif
