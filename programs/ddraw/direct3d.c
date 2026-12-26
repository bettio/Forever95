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
 * The Direct3D part of a DirectDraw object (ADR-803). DirectX has one on
 * every PC, and holds of it are holds of the object's first interface
 * (Q106DDRW qi, with DirectX 6), so a program that asks whether Direct3D is
 * there finds it. There is no device to draw with: none is listed and none is
 * found, where DirectX lists at least its own drawing by the processor
 * (STAND-IN, ADR-256). Lights, materials and viewports, which only a device
 * uses, are not built and say so.
 */

#include "directdraw.h"

/* The first interface of the object behind @p self, or NULL when it is no part of ours. */
static IDirectDraw *first_of(IDirect3D *self)
{
    Direct3dPart *part = (Direct3dPart *) self;
    IDirectDraw *first = NULL;

    EnterCriticalSection(&directdraw_lock);
    if (self != NULL && !IsBadWritePtr(self, sizeof(*part)) && part->vtable == &direct3d_methods) {
        first = (IDirectDraw *) &part->object->first;
    }
    LeaveCriticalSection(&directdraw_lock);
    return first;
}

static HRESULT WINAPI query_interface(IDirect3D *self, REFIID riid, void **ppvObj)
{
    IDirectDraw *first = first_of(self);

    return first != NULL ? directdraw_first_methods.QueryInterface(first, riid, ppvObj)
                         : DDERR_INVALIDOBJECT;
}

static ULONG WINAPI add_ref(IDirect3D *self)
{
    IDirectDraw *first = first_of(self);

    return first != NULL ? directdraw_first_methods.AddRef(first) : 0;
}

static ULONG WINAPI release(IDirect3D *self)
{
    IDirectDraw *first = first_of(self);

    return first != NULL ? directdraw_first_methods.Release(first) : 0;
}

static HRESULT WINAPI initialize(IDirect3D *self, REFIID riid)
{
    (void) riid;
    return first_of(self) != NULL ? DDERR_ALREADYINITIALIZED : DDERR_INVALIDOBJECT;
}

static HRESULT WINAPI enum_devices(IDirect3D *self, void *lpEnumDevicesCallback, void *lpUserArg)
{
    (void) lpUserArg;
    if (first_of(self) == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    return lpEnumDevicesCallback != NULL ? DD_OK : DDERR_INVALIDPARAMS;
}

static HRESULT WINAPI find_device(IDirect3D *self, void *lpD3DFDS, void *lpD3DFDR)
{
    if (first_of(self) == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    return lpD3DFDS != NULL && lpD3DFDR != NULL ? DDERR_NOTFOUND : DDERR_INVALIDPARAMS;
}

const IDirect3DVtbl direct3d_methods = {
    query_interface,
    add_ref,
    release,
    initialize,
    enum_devices,
    (HRESULT(WINAPI *)(IDirect3D *, void **, IUnknown *)) directdraw_stub_IDirect3D_CreateLight,
    (HRESULT(WINAPI *)(IDirect3D *, void **, IUnknown *)) directdraw_stub_IDirect3D_CreateMaterial,
    (HRESULT(WINAPI *)(IDirect3D *, void **, IUnknown *)) directdraw_stub_IDirect3D_CreateViewport,
    find_device,
};
