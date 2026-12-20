/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _DSOUND_H_
#define _DSOUND_H_

#include <stddef.h>

#include "ole.h"

/*
 * DirectSound as DirectX 3 declares it, the DirectX Windows 95's reference has
 * (ADR-484, ADR-494): its names, its structures and its interfaces in
 * DirectX 3's order, as far as our DSOUND.DLL and its tests use them, and the
 * later flags programs written for DirectX 5 and 6 pass, each marked.
 */

#define CLASS_E_NOAGGREGATION ((HRESULT) 0x80040110UL)
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT) 0x80040111UL)

#define DS_OK S_OK
#define DSERR_INVALIDPARAM E_INVALIDARG
#define DSERR_NOAGGREGATION CLASS_E_NOAGGREGATION
#define DSERR_NOINTERFACE E_NOINTERFACE
#define DSERR_OUTOFMEMORY E_OUTOFMEMORY
#define DSERR_UNSUPPORTED E_NOTIMPL
#define DSERR_GENERIC E_FAIL
#define DSERR_ALLOCATED ((HRESULT) 0x8878000AUL)
#define DSERR_CONTROLUNAVAIL ((HRESULT) 0x8878001EUL)
#define DSERR_INVALIDCALL ((HRESULT) 0x88780032UL)
#define DSERR_PRIOLEVELNEEDED ((HRESULT) 0x88780046UL)
#define DSERR_BADFORMAT ((HRESULT) 0x88780064UL)
#define DSERR_NODRIVER ((HRESULT) 0x88780078UL)
#define DSERR_ALREADYINITIALIZED ((HRESULT) 0x88780082UL)
#define DSERR_BUFFERLOST ((HRESULT) 0x88780096UL)

/* clang-format breaks a braced list in a macro over six lines. */
/* clang-format off */
#define DSOUND_GUID(name, d1, d2, d3, b0, b1, b2, b3, b4, b5, b6, b7)                              \
    {d1, d2, d3, {b0, b1, b2, b3, b4, b5, b6, b7}}
/* clang-format on */

#define DSOUND_IID_IUNKNOWN                                                                        \
    DSOUND_GUID(IUnknown, 0x00000000UL, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  \
                0x46)
#define DSOUND_IID_IDIRECTSOUND                                                                    \
    DSOUND_GUID(IDirectSound, 0x279AFA83UL, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B,    \
                0xE5, 0x60)
#define DSOUND_IID_IDIRECTSOUNDBUFFER                                                              \
    DSOUND_GUID(IDirectSoundBuffer, 0x279AFA85UL, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF,    \
                0x0B, 0xE5, 0x60)
#define DSOUND_IID_IDIRECTSOUND3DBUFFER                                                            \
    DSOUND_GUID(IDirectSound3DBuffer, 0x279AFA86UL, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF,  \
                0x0B, 0xE5, 0x60)
/* Introduced in DirectX 5; not in Windows 95. Named only to be refused. */
#define DSOUND_IID_IKSPROPERTYSET                                                                  \
    DSOUND_GUID(IKsPropertySet, 0x31EFAC30UL, 0x515C, 0x11D0, 0xA9, 0xAA, 0x00, 0xAA, 0x00, 0x61,  \
                0xBE, 0x93)

/* WAVEFORMATEX, laid out as MMSYSTEM's headers pack it: 18 bytes. */
#pragma pack(push, 1)
typedef struct
{
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX;
#pragma pack(pop)

#define WAVE_FORMAT_PCM 1

#define DSSCL_NORMAL 1UL
#define DSSCL_PRIORITY 2UL
#define DSSCL_EXCLUSIVE 3UL
#define DSSCL_WRITEPRIMARY 4UL

#define DSCAPS_PRIMARYMONO 0x00000001UL
#define DSCAPS_PRIMARYSTEREO 0x00000002UL
#define DSCAPS_PRIMARY8BIT 0x00000004UL
#define DSCAPS_PRIMARY16BIT 0x00000008UL
#define DSCAPS_CERTIFIED 0x00000040UL

#define DSSPEAKER_STEREO 4UL

#define DSBCAPS_PRIMARYBUFFER 0x00000001UL
#define DSBCAPS_STATIC 0x00000002UL
#define DSBCAPS_LOCHARDWARE 0x00000004UL
#define DSBCAPS_LOCSOFTWARE 0x00000008UL
/*
 * DirectX 3's, which Windows 95's reference refuses on its card (Q106DSND's
 * early probe): taken as DirectX 6 takes it, not in Windows 95 as such. Such a
 * buffer hands out IDirectSound3DBuffer, whose positions are kept and not
 * heard: it plays as any other (ADR-494).
 */
#define DSBCAPS_CTRL3D 0x00000010UL
#define DSBCAPS_CTRLFREQUENCY 0x00000020UL
#define DSBCAPS_CTRLPAN 0x00000040UL
#define DSBCAPS_CTRLVOLUME 0x00000080UL
/* Introduced in DirectX 5; not in Windows 95. */
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x00000100UL
#define DSBCAPS_STICKYFOCUS 0x00004000UL
/*
 * Introduced in DirectX 5; not in Windows 95.
 */
#define DSBCAPS_GLOBALFOCUS 0x00008000UL
/* Introduced in DirectX 5; not in Windows 95. */
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000UL
/* Introduced in DirectX 6; not in Windows 95. */
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000UL

#define DSBPLAY_LOOPING 0x00000001UL

#define DSBSTATUS_PLAYING 0x00000001UL
#define DSBSTATUS_BUFFERLOST 0x00000002UL
#define DSBSTATUS_LOOPING 0x00000004UL

#define DSBLOCK_FROMWRITECURSOR 0x00000001UL
/* Introduced in DirectX 5; not in Windows 95. */
#define DSBLOCK_ENTIREBUFFER 0x00000002UL

#define DSBVOLUME_MIN (-10000L)
#define DSBVOLUME_MAX 0L
#define DSBPAN_LEFT (-10000L)
#define DSBPAN_RIGHT 10000L
#define DSBFREQUENCY_ORIGINAL 0UL

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwMinSecondarySampleRate;
    DWORD dwMaxSecondarySampleRate;
    DWORD dwPrimaryBuffers;
    DWORD dwMaxHwMixingAllBuffers;
    DWORD dwMaxHwMixingStaticBuffers;
    DWORD dwMaxHwMixingStreamingBuffers;
    DWORD dwFreeHwMixingAllBuffers;
    DWORD dwFreeHwMixingStaticBuffers;
    DWORD dwFreeHwMixingStreamingBuffers;
    DWORD dwMaxHw3DAllBuffers;
    DWORD dwMaxHw3DStaticBuffers;
    DWORD dwMaxHw3DStreamingBuffers;
    DWORD dwFreeHw3DAllBuffers;
    DWORD dwFreeHw3DStaticBuffers;
    DWORD dwFreeHw3DStreamingBuffers;
    DWORD dwTotalHwMemBytes;
    DWORD dwFreeHwMemBytes;
    DWORD dwMaxContigFreeHwMemBytes;
    DWORD dwUnlockTransferRateHwBuffers;
    DWORD dwPlayCpuOverheadSwBuffers;
    DWORD dwReserved1;
    DWORD dwReserved2;
} DSCAPS;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwUnlockTransferRate;
    DWORD dwPlayCpuOverhead;
} DSBCAPS;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    WAVEFORMATEX *lpwfxFormat;
} DSBUFFERDESC;

/* DirectSound3D's values, as Direct3D's headers give them. */
typedef float D3DVALUE;

typedef struct
{
    D3DVALUE x;
    D3DVALUE y;
    D3DVALUE z;
} D3DVECTOR;

typedef struct
{
    DWORD dwSize;
    D3DVECTOR vPosition;
    D3DVECTOR vVelocity;
    DWORD dwInsideConeAngle;
    DWORD dwOutsideConeAngle;
    D3DVECTOR vConeOrientation;
    LONG lConeOutsideVolume;
    D3DVALUE flMinDistance;
    D3DVALUE flMaxDistance;
    DWORD dwMode;
} DS3DBUFFER;

#define DS3DMODE_NORMAL 0UL
#define DS3DMODE_HEADRELATIVE 1UL
#define DS3DMODE_DISABLE 2UL
#define DS3D_IMMEDIATE 0UL
#define DS3D_DEFERRED 1UL
#define DS3D_DEFAULTCONEANGLE 360UL

typedef struct IDirectSound IDirectSound;
typedef struct IDirectSoundBuffer IDirectSoundBuffer;
typedef struct IDirectSound3DBuffer IDirectSound3DBuffer;

typedef BOOL(WINAPI *LPDSENUMCALLBACKA)(GUID *lpGuid, char *lpcstrDescription, char *lpcstrModule,
                                        void *lpContext);
typedef BOOL(WINAPI *LPDSENUMCALLBACKW)(GUID *lpGuid, unsigned short *lpcstrDescription,
                                        unsigned short *lpcstrModule, void *lpContext);

/* IDirectSound's methods, in DirectX 3's order. */
typedef struct IDirectSoundVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectSound *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectSound *self);
    ULONG(WINAPI *Release)(IDirectSound *self);
    HRESULT(WINAPI *CreateSoundBuffer)(IDirectSound *self, const DSBUFFERDESC *lpcDSBufferDesc,
                                       IDirectSoundBuffer **lplpDirectSoundBuffer,
                                       IUnknown *pUnkOuter);
    HRESULT(WINAPI *GetCaps)(IDirectSound *self, DSCAPS *lpDSCaps);
    HRESULT(WINAPI *DuplicateSoundBuffer)(IDirectSound *self,
                                          IDirectSoundBuffer *lpDsbOriginal,
                                          IDirectSoundBuffer **lplpDsbDuplicate);
    HRESULT(WINAPI *SetCooperativeLevel)(IDirectSound *self, HWND hwnd, DWORD dwLevel);
    HRESULT(WINAPI *Compact)(IDirectSound *self);
    HRESULT(WINAPI *GetSpeakerConfig)(IDirectSound *self, DWORD *lpdwSpeakerConfig);
    HRESULT(WINAPI *SetSpeakerConfig)(IDirectSound *self, DWORD dwSpeakerConfig);
    HRESULT(WINAPI *Initialize)(IDirectSound *self, GUID *lpGuid);
} IDirectSoundVtbl;

struct IDirectSound
{
    const IDirectSoundVtbl *lpVtbl;
};

/* IDirectSoundBuffer's methods, in DirectX 3's order. */
typedef struct IDirectSoundBufferVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectSoundBuffer *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectSoundBuffer *self);
    ULONG(WINAPI *Release)(IDirectSoundBuffer *self);
    HRESULT(WINAPI *GetCaps)(IDirectSoundBuffer *self, DSBCAPS *lpDSBufferCaps);
    HRESULT(WINAPI *GetCurrentPosition)(IDirectSoundBuffer *self, DWORD *lpdwCurrentPlayCursor,
                                        DWORD *lpdwCurrentWriteCursor);
    HRESULT(WINAPI *GetFormat)(IDirectSoundBuffer *self, WAVEFORMATEX *lpwfxFormat,
                               DWORD dwSizeAllocated, DWORD *lpdwSizeWritten);
    HRESULT(WINAPI *GetVolume)(IDirectSoundBuffer *self, LONG *lplVolume);
    HRESULT(WINAPI *GetPan)(IDirectSoundBuffer *self, LONG *lplPan);
    HRESULT(WINAPI *GetFrequency)(IDirectSoundBuffer *self, DWORD *lpdwFrequency);
    HRESULT(WINAPI *GetStatus)(IDirectSoundBuffer *self, DWORD *lpdwStatus);
    HRESULT(WINAPI *Initialize)(IDirectSoundBuffer *self, IDirectSound *lpDirectSound,
                                const DSBUFFERDESC *lpcDSBufferDesc);
    HRESULT(WINAPI *Lock)(IDirectSoundBuffer *self, DWORD dwOffset, DWORD dwBytes,
                          void **ppvAudioPtr1, DWORD *pdwAudioBytes1, void **ppvAudioPtr2,
                          DWORD *pdwAudioBytes2, DWORD dwFlags);
    HRESULT(WINAPI *Play)(IDirectSoundBuffer *self, DWORD dwReserved1, DWORD dwPriority,
                          DWORD dwFlags);
    HRESULT(WINAPI *SetCurrentPosition)(IDirectSoundBuffer *self, DWORD dwNewPosition);
    HRESULT(WINAPI *SetFormat)(IDirectSoundBuffer *self, const WAVEFORMATEX *lpcfxFormat);
    HRESULT(WINAPI *SetVolume)(IDirectSoundBuffer *self, LONG lVolume);
    HRESULT(WINAPI *SetPan)(IDirectSoundBuffer *self, LONG lPan);
    HRESULT(WINAPI *SetFrequency)(IDirectSoundBuffer *self, DWORD dwFrequency);
    HRESULT(WINAPI *Stop)(IDirectSoundBuffer *self);
    HRESULT(WINAPI *Unlock)(IDirectSoundBuffer *self, void *pvAudioPtr1, DWORD dwAudioBytes1,
                            void *pvAudioPtr2, DWORD dwAudioBytes2);
    HRESULT(WINAPI *Restore)(IDirectSoundBuffer *self);
} IDirectSoundBufferVtbl;

struct IDirectSoundBuffer
{
    const IDirectSoundBufferVtbl *lpVtbl;
};

/* IDirectSound3DBuffer's methods, in DirectX 3's order. */
typedef struct IDirectSound3DBufferVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectSound3DBuffer *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectSound3DBuffer *self);
    ULONG(WINAPI *Release)(IDirectSound3DBuffer *self);
    HRESULT(WINAPI *GetAllParameters)(IDirectSound3DBuffer *self, DS3DBUFFER *lpDs3dBuffer);
    HRESULT(WINAPI *GetConeAngles)(IDirectSound3DBuffer *self, DWORD *lpdwInsideConeAngle,
                                   DWORD *lpdwOutsideConeAngle);
    HRESULT(WINAPI *GetConeOrientation)(IDirectSound3DBuffer *self, D3DVECTOR *lpvOrientation);
    HRESULT(WINAPI *GetConeOutsideVolume)(IDirectSound3DBuffer *self, LONG *lplConeOutsideVolume);
    HRESULT(WINAPI *GetMaxDistance)(IDirectSound3DBuffer *self, D3DVALUE *lpflMaxDistance);
    HRESULT(WINAPI *GetMinDistance)(IDirectSound3DBuffer *self, D3DVALUE *lpflMinDistance);
    HRESULT(WINAPI *GetMode)(IDirectSound3DBuffer *self, DWORD *lpdwMode);
    HRESULT(WINAPI *GetPosition)(IDirectSound3DBuffer *self, D3DVECTOR *lpvPosition);
    HRESULT(WINAPI *GetVelocity)(IDirectSound3DBuffer *self, D3DVECTOR *lpvVelocity);
    HRESULT(WINAPI *SetAllParameters)(IDirectSound3DBuffer *self, const DS3DBUFFER *lpcDs3dBuffer,
                                      DWORD dwApply);
    HRESULT(WINAPI *SetConeAngles)(IDirectSound3DBuffer *self, DWORD dwInsideConeAngle,
                                   DWORD dwOutsideConeAngle, DWORD dwApply);
    HRESULT(WINAPI *SetConeOrientation)(IDirectSound3DBuffer *self, D3DVALUE x, D3DVALUE y,
                                        D3DVALUE z, DWORD dwApply);
    HRESULT(WINAPI *SetConeOutsideVolume)(IDirectSound3DBuffer *self, LONG lConeOutsideVolume,
                                          DWORD dwApply);
    HRESULT(WINAPI *SetMaxDistance)(IDirectSound3DBuffer *self, D3DVALUE flMaxDistance,
                                    DWORD dwApply);
    HRESULT(WINAPI *SetMinDistance)(IDirectSound3DBuffer *self, D3DVALUE flMinDistance,
                                    DWORD dwApply);
    HRESULT(WINAPI *SetMode)(IDirectSound3DBuffer *self, DWORD dwMode, DWORD dwApply);
    HRESULT(WINAPI *SetPosition)(IDirectSound3DBuffer *self, D3DVALUE x, D3DVALUE y, D3DVALUE z,
                                 DWORD dwApply);
    HRESULT(WINAPI *SetVelocity)(IDirectSound3DBuffer *self, D3DVALUE x, D3DVALUE y, D3DVALUE z,
                                 DWORD dwApply);
} IDirectSound3DBufferVtbl;

struct IDirectSound3DBuffer
{
    const IDirectSound3DBufferVtbl *lpVtbl;
};

#endif
