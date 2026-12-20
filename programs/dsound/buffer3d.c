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
 * IDirectSound3DBuffer (ADR-494): the other face of a buffer made with
 * DSBCAPS_CTRL3D, sharing its reference count, as DirectX 6 handed it out on
 * the reference's card. Its parameters start at DirectSound3D's defaults and
 * are kept as set; positions are not heard: the buffer plays with its own
 * volume and pan, and the first setting says so once.
 */

#include <stddef.h>

#include "directsound.h"
#include "dll_stub.h"

#define FULL_CIRCLE 360UL

static const GUID iid_unknown = DSOUND_IID_IUNKNOWN;
static const GUID iid_buffer = DSOUND_IID_IDIRECTSOUNDBUFFER;
static const GUID iid_3d_buffer = DSOUND_IID_IDIRECTSOUND3DBUFFER;

static SoundBufferObject *buffer_of(IDirectSound3DBuffer *self)
{
    return (SoundBufferObject *) ((BYTE *) self - offsetof(SoundBufferObject, face3d));
}

/* A buffer whose object has gone answers nothing (PROVISIONAL, as its other face). */
static HRESULT entered(IDirectSound3DBuffer *self)
{
    EnterCriticalSection(&directsound_lock);
    if (buffer_of(self)->owner == NULL) {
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

/* What is set is kept and read back; what it would do to the sound is not built. */
static HRESULT kept(IDirectSound3DBuffer *self, DWORD dwApply)
{
    static unsigned char said;

    if (dwApply != DS3D_IMMEDIATE && dwApply != DS3D_DEFERRED) {
        return DSERR_INVALIDPARAM;
    }
    dll_stub_said("DSOUND!IDirectSound3DBuffer positions", &said);
    return entered(self);
}

static HRESULT WINAPI three_d_query_interface(IDirectSound3DBuffer *self, REFIID riid,
                                              void **ppvObj)
{
    IDirectSoundBuffer *buffer = &buffer_of(self)->face;

    if (riid == NULL || ppvObj == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (directsound_same_guid(riid, &iid_3d_buffer)) {
        buffer->lpVtbl->AddRef(buffer);
        *ppvObj = self;
        return DS_OK;
    }
    if (directsound_same_guid(riid, &iid_unknown) || directsound_same_guid(riid, &iid_buffer)) {
        buffer->lpVtbl->AddRef(buffer);
        *ppvObj = buffer;
        return DS_OK;
    }
    /* IKsPropertySet among them: no property sets, so a program finds no EAX. */
    return E_NOINTERFACE;
}

static ULONG WINAPI three_d_add_ref(IDirectSound3DBuffer *self)
{
    IDirectSoundBuffer *buffer = &buffer_of(self)->face;

    return buffer->lpVtbl->AddRef(buffer);
}

static ULONG WINAPI three_d_release(IDirectSound3DBuffer *self)
{
    IDirectSoundBuffer *buffer = &buffer_of(self)->face;

    return buffer->lpVtbl->Release(buffer);
}

static HRESULT WINAPI three_d_get_all_parameters(IDirectSound3DBuffer *self,
                                                 DS3DBUFFER *lpDs3dBuffer)
{
    if (lpDs3dBuffer == NULL || IsBadReadPtr(lpDs3dBuffer, sizeof(DWORD)) ||
        lpDs3dBuffer->dwSize != sizeof(DS3DBUFFER) ||
        IsBadWritePtr(lpDs3dBuffer, sizeof(DS3DBUFFER))) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(self) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    *lpDs3dBuffer = buffer_of(self)->three_d;
    return left(DS_OK);
}

/* One value out: the caller's place checked, the buffer's value copied under the lock. */
static HRESULT value_read(IDirectSound3DBuffer *self, void *into, const void *from, DWORD bytes)
{
    if (into == NULL || IsBadWritePtr(into, bytes)) {
        return DSERR_INVALIDPARAM;
    }
    if (entered(self) != DS_OK) {
        return DSERR_INVALIDCALL;
    }
    for (DWORD index = 0; index < bytes; index++) {
        ((BYTE *) into)[index] = ((const BYTE *) from)[index];
    }
    return left(DS_OK);
}

static HRESULT WINAPI three_d_get_cone_angles(IDirectSound3DBuffer *self,
                                              DWORD *lpdwInsideConeAngle,
                                              DWORD *lpdwOutsideConeAngle)
{
    const DS3DBUFFER *values = &buffer_of(self)->three_d;

    if (lpdwInsideConeAngle == NULL && lpdwOutsideConeAngle == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (lpdwInsideConeAngle != NULL &&
        value_read(self, lpdwInsideConeAngle, &values->dwInsideConeAngle, sizeof(DWORD)) != DS_OK) {
        return DSERR_INVALIDPARAM;
    }
    if (lpdwOutsideConeAngle != NULL) {
        return value_read(self, lpdwOutsideConeAngle, &values->dwOutsideConeAngle, sizeof(DWORD));
    }
    return DS_OK;
}

static HRESULT WINAPI three_d_get_cone_orientation(IDirectSound3DBuffer *self,
                                                   D3DVECTOR *lpvOrientation)
{
    return value_read(self, lpvOrientation, &buffer_of(self)->three_d.vConeOrientation,
                      sizeof(D3DVECTOR));
}

static HRESULT WINAPI three_d_get_cone_outside_volume(IDirectSound3DBuffer *self,
                                                      LONG *lplConeOutsideVolume)
{
    return value_read(self, lplConeOutsideVolume, &buffer_of(self)->three_d.lConeOutsideVolume,
                      sizeof(LONG));
}

static HRESULT WINAPI three_d_get_max_distance(IDirectSound3DBuffer *self,
                                               D3DVALUE *lpflMaxDistance)
{
    return value_read(self, lpflMaxDistance, &buffer_of(self)->three_d.flMaxDistance,
                      sizeof(D3DVALUE));
}

static HRESULT WINAPI three_d_get_min_distance(IDirectSound3DBuffer *self,
                                               D3DVALUE *lpflMinDistance)
{
    return value_read(self, lpflMinDistance, &buffer_of(self)->three_d.flMinDistance,
                      sizeof(D3DVALUE));
}

static HRESULT WINAPI three_d_get_mode(IDirectSound3DBuffer *self, DWORD *lpdwMode)
{
    return value_read(self, lpdwMode, &buffer_of(self)->three_d.dwMode, sizeof(DWORD));
}

static HRESULT WINAPI three_d_get_position(IDirectSound3DBuffer *self, D3DVECTOR *lpvPosition)
{
    return value_read(self, lpvPosition, &buffer_of(self)->three_d.vPosition, sizeof(D3DVECTOR));
}

static HRESULT WINAPI three_d_get_velocity(IDirectSound3DBuffer *self, D3DVECTOR *lpvVelocity)
{
    return value_read(self, lpvVelocity, &buffer_of(self)->three_d.vVelocity, sizeof(D3DVECTOR));
}

/* PROVISIONAL: DirectX 6's checks of the values themselves. */
static HRESULT WINAPI three_d_set_all_parameters(IDirectSound3DBuffer *self,
                                                 const DS3DBUFFER *lpcDs3dBuffer, DWORD dwApply)
{
    DS3DBUFFER values;

    if (lpcDs3dBuffer == NULL || IsBadReadPtr(lpcDs3dBuffer, sizeof(DS3DBUFFER)) ||
        lpcDs3dBuffer->dwSize != sizeof(DS3DBUFFER)) {
        return DSERR_INVALIDPARAM;
    }
    values = *lpcDs3dBuffer;
    if (values.dwInsideConeAngle > FULL_CIRCLE || values.dwOutsideConeAngle > FULL_CIRCLE ||
        values.dwMode > DS3DMODE_DISABLE) {
        return DSERR_INVALIDPARAM;
    }
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    buffer_of(self)->three_d = values;
    return left(DS_OK);
}

static HRESULT WINAPI three_d_set_cone_angles(IDirectSound3DBuffer *self, DWORD dwInsideConeAngle,
                                              DWORD dwOutsideConeAngle, DWORD dwApply)
{
    if (dwInsideConeAngle > FULL_CIRCLE || dwOutsideConeAngle > FULL_CIRCLE) {
        return DSERR_INVALIDPARAM;
    }
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    buffer_of(self)->three_d.dwInsideConeAngle = dwInsideConeAngle;
    buffer_of(self)->three_d.dwOutsideConeAngle = dwOutsideConeAngle;
    return left(DS_OK);
}

static HRESULT vector_set(IDirectSound3DBuffer *self, D3DVECTOR *into, D3DVALUE x, D3DVALUE y,
                          D3DVALUE z, DWORD dwApply)
{
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    into->x = x;
    into->y = y;
    into->z = z;
    return left(DS_OK);
}

static HRESULT WINAPI three_d_set_cone_orientation(IDirectSound3DBuffer *self, D3DVALUE x,
                                                   D3DVALUE y, D3DVALUE z, DWORD dwApply)
{
    return vector_set(self, &buffer_of(self)->three_d.vConeOrientation, x, y, z, dwApply);
}

static HRESULT WINAPI three_d_set_cone_outside_volume(IDirectSound3DBuffer *self,
                                                      LONG lConeOutsideVolume, DWORD dwApply)
{
    if (lConeOutsideVolume < DSBVOLUME_MIN || lConeOutsideVolume > DSBVOLUME_MAX) {
        return DSERR_INVALIDPARAM;
    }
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    buffer_of(self)->three_d.lConeOutsideVolume = lConeOutsideVolume;
    return left(DS_OK);
}

static HRESULT distance_set(IDirectSound3DBuffer *self, D3DVALUE *into, D3DVALUE distance,
                            DWORD dwApply)
{
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    *into = distance;
    return left(DS_OK);
}

static HRESULT WINAPI three_d_set_max_distance(IDirectSound3DBuffer *self, D3DVALUE flMaxDistance,
                                               DWORD dwApply)
{
    return distance_set(self, &buffer_of(self)->three_d.flMaxDistance, flMaxDistance, dwApply);
}

static HRESULT WINAPI three_d_set_min_distance(IDirectSound3DBuffer *self, D3DVALUE flMinDistance,
                                               DWORD dwApply)
{
    return distance_set(self, &buffer_of(self)->three_d.flMinDistance, flMinDistance, dwApply);
}

static HRESULT WINAPI three_d_set_mode(IDirectSound3DBuffer *self, DWORD dwMode, DWORD dwApply)
{
    if (dwMode > DS3DMODE_DISABLE) {
        return DSERR_INVALIDPARAM;
    }
    if (kept(self, dwApply) != DS_OK) {
        return dwApply > DS3D_DEFERRED ? DSERR_INVALIDPARAM : DSERR_INVALIDCALL;
    }
    buffer_of(self)->three_d.dwMode = dwMode;
    return left(DS_OK);
}

static HRESULT WINAPI three_d_set_position(IDirectSound3DBuffer *self, D3DVALUE x, D3DVALUE y,
                                           D3DVALUE z, DWORD dwApply)
{
    return vector_set(self, &buffer_of(self)->three_d.vPosition, x, y, z, dwApply);
}

static HRESULT WINAPI three_d_set_velocity(IDirectSound3DBuffer *self, D3DVALUE x, D3DVALUE y,
                                           D3DVALUE z, DWORD dwApply)
{
    return vector_set(self, &buffer_of(self)->three_d.vVelocity, x, y, z, dwApply);
}

static const IDirectSound3DBufferVtbl three_d_vtable = {
    three_d_query_interface,
    three_d_add_ref,
    three_d_release,
    three_d_get_all_parameters,
    three_d_get_cone_angles,
    three_d_get_cone_orientation,
    three_d_get_cone_outside_volume,
    three_d_get_max_distance,
    three_d_get_min_distance,
    three_d_get_mode,
    three_d_get_position,
    three_d_get_velocity,
    three_d_set_all_parameters,
    three_d_set_cone_angles,
    three_d_set_cone_orientation,
    three_d_set_cone_outside_volume,
    three_d_set_max_distance,
    three_d_set_min_distance,
    three_d_set_mode,
    three_d_set_position,
    three_d_set_velocity,
};

/* DirectSound3D's defaults: at the listener, still, a full cone, one unit to a billion. */
void directsound_buffer_3d_start(SoundBufferObject *buffer)
{
    DS3DBUFFER *values = &buffer->three_d;

    buffer->face3d.lpVtbl = &three_d_vtable;
    values->dwSize = sizeof(DS3DBUFFER);
    values->dwInsideConeAngle = DS3D_DEFAULTCONEANGLE;
    values->dwOutsideConeAngle = DS3D_DEFAULTCONEANGLE;
    values->vConeOrientation.z = 1.0F;
    values->lConeOutsideVolume = DSBVOLUME_MAX;
    values->flMinDistance = 1.0F;
    values->flMaxDistance = 1000000000.0F;
    values->dwMode = DS3DMODE_NORMAL;
}
