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
 * The DirectDraw object and its IDirectDraw and IDirectDraw2 interfaces
 * (ADR-481). Each interface is held and counted apart, as DirectX hands out
 * one per table of methods, made at the first QueryInterface for it; the
 * object lives while any is held. A later table, IDirectDraw4's, is one more
 * interface over the same bodies. PROVISIONAL until Q106DDRW's counts.
 */

#include "directdraw.h"

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_first = DDRAW_IID_IDIRECTDRAW;
static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;

static DirectDrawObject *objects;

static const void *methods_of(const DirectDrawObject *object, const DirectDrawInterface *held)
{
    if (held == &object->first) {
        return &directdraw_first_methods;
    }
    return &directdraw_second_methods;
}

/*
 * The interface behind a method's first argument, or NULL when it is none
 * of ours or one no longer held, which DirectX answers as an invalid object.
 */
static DirectDrawInterface *interface_of(void *self)
{
    DirectDrawInterface *held = (DirectDrawInterface *) self;

    if (self == NULL || IsBadWritePtr(self, sizeof(*held))) {
        return NULL;
    }
    if (held->vtable != &directdraw_first_methods && held->vtable != &directdraw_second_methods) {
        return NULL;
    }
    return held;
}

static void hold(DirectDrawInterface *held)
{
    if (held->references == 0) {
        held->vtable = methods_of(held->object, held);
    }
    held->references++;
    held->object->references++;
}

static void destroy(DirectDrawObject *object)
{
    DirectDrawObject **link = &objects;

    while (*link != NULL && *link != object) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        *link = object->next;
    }
    HeapFree(directdraw_heap, 0, object);
}

IDirectDraw *directdraw_object_create(DWORD created_as)
{
    DirectDrawObject *object;

    object = (DirectDrawObject *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, sizeof(*object));
    if (object == NULL) {
        return NULL;
    }
    object->first.object = object;
    object->second.object = object;
    object->created_as = created_as;
    hold(&object->first);
    object->next = objects;
    objects = object;
    return (IDirectDraw *) &object->first;
}

BOOL directdraw_objects_alive(void)
{
    return objects != NULL;
}

static HRESULT WINAPI query_interface(IDirectDraw *self, REFIID riid, void **ppvObj)
{
    DirectDrawInterface *held;
    DirectDrawInterface *answer = NULL;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held == NULL) {
        LeaveCriticalSection(&directdraw_lock);
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(ppvObj, sizeof(*ppvObj)) || IsBadReadPtr(riid, sizeof(GUID))) {
        LeaveCriticalSection(&directdraw_lock);
        return DDERR_INVALIDPARAMS;
    }
    *ppvObj = NULL;
    if (directdraw_same_guid(riid, &iid_unknown) || directdraw_same_guid(riid, &iid_first)) {
        answer = &held->object->first;
    } else if (directdraw_same_guid(riid, &iid_second)) {
        answer = &held->object->second;
    }
    if (answer != NULL) {
        hold(answer);
        *ppvObj = answer;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer != NULL ? DD_OK : E_NOINTERFACE;
}

static ULONG WINAPI add_ref(IDirectDraw *self)
{
    DirectDrawInterface *held;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        hold(held);
        count = (ULONG) held->references;
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

/*
 * An interface no one holds loses its table; the object goes with its last
 * interface.
 */
static ULONG WINAPI release(IDirectDraw *self)
{
    DirectDrawInterface *held;
    DirectDrawObject *object;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        object = held->object;
        held->references--;
        object->references--;
        count = (ULONG) held->references;
        if (count == 0) {
            held->vtable = NULL;
        }
        if (object->references == 0) {
            destroy(object);
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

/* An object DirectDrawCreate made is initialized already, as every one is. */
static HRESULT WINAPI initialize(IDirectDraw *self, GUID *lpGUID)
{
    HRESULT answer;

    (void) lpGUID;
    EnterCriticalSection(&directdraw_lock);
    answer = interface_of(self) != NULL ? DDERR_ALREADYINITIALIZED : DDERR_INVALIDOBJECT;
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

#define FIRST(field, function) DIRECTDRAW_ENTRY(IDirectDrawVtbl, field, function)
#define SECOND(field, function) DIRECTDRAW_ENTRY(IDirectDraw2Vtbl, field, function)

const IDirectDrawVtbl directdraw_first_methods = {
    FIRST(QueryInterface, query_interface),
    FIRST(AddRef, add_ref),
    FIRST(Release, release),
    FIRST(Compact, directdraw_stub_IDirectDraw_Compact),
    FIRST(CreateClipper, directdraw_stub_IDirectDraw_CreateClipper),
    FIRST(CreatePalette, directdraw_stub_IDirectDraw_CreatePalette),
    FIRST(CreateSurface, directdraw_stub_IDirectDraw_CreateSurface),
    FIRST(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    FIRST(EnumDisplayModes, directdraw_stub_IDirectDraw_EnumDisplayModes),
    FIRST(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    FIRST(FlipToGDISurface, directdraw_stub_IDirectDraw_FlipToGDISurface),
    FIRST(GetCaps, directdraw_stub_IDirectDraw_GetCaps),
    FIRST(GetDisplayMode, directdraw_stub_IDirectDraw_GetDisplayMode),
    FIRST(GetFourCCCodes, directdraw_stub_IDirectDraw_GetFourCCCodes),
    FIRST(GetGDISurface, directdraw_stub_IDirectDraw_GetGDISurface),
    FIRST(GetMonitorFrequency, directdraw_stub_IDirectDraw_GetMonitorFrequency),
    FIRST(GetScanLine, directdraw_stub_IDirectDraw_GetScanLine),
    FIRST(GetVerticalBlankStatus, directdraw_stub_IDirectDraw_GetVerticalBlankStatus),
    FIRST(Initialize, initialize),
    FIRST(RestoreDisplayMode, directdraw_stub_IDirectDraw_RestoreDisplayMode),
    FIRST(SetCooperativeLevel, directdraw_stub_IDirectDraw_SetCooperativeLevel),
    FIRST(SetDisplayMode, directdraw_stub_IDirectDraw_SetDisplayMode),
    FIRST(WaitForVerticalBlank, directdraw_stub_IDirectDraw_WaitForVerticalBlank),
};

const IDirectDraw2Vtbl directdraw_second_methods = {
    SECOND(QueryInterface, query_interface),
    SECOND(AddRef, add_ref),
    SECOND(Release, release),
    SECOND(Compact, directdraw_stub_IDirectDraw_Compact),
    SECOND(CreateClipper, directdraw_stub_IDirectDraw_CreateClipper),
    SECOND(CreatePalette, directdraw_stub_IDirectDraw_CreatePalette),
    SECOND(CreateSurface, directdraw_stub_IDirectDraw_CreateSurface),
    SECOND(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    SECOND(EnumDisplayModes, directdraw_stub_IDirectDraw_EnumDisplayModes),
    SECOND(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    SECOND(FlipToGDISurface, directdraw_stub_IDirectDraw_FlipToGDISurface),
    SECOND(GetCaps, directdraw_stub_IDirectDraw_GetCaps),
    SECOND(GetDisplayMode, directdraw_stub_IDirectDraw_GetDisplayMode),
    SECOND(GetFourCCCodes, directdraw_stub_IDirectDraw_GetFourCCCodes),
    SECOND(GetGDISurface, directdraw_stub_IDirectDraw_GetGDISurface),
    SECOND(GetMonitorFrequency, directdraw_stub_IDirectDraw_GetMonitorFrequency),
    SECOND(GetScanLine, directdraw_stub_IDirectDraw_GetScanLine),
    SECOND(GetVerticalBlankStatus, directdraw_stub_IDirectDraw_GetVerticalBlankStatus),
    SECOND(Initialize, initialize),
    SECOND(RestoreDisplayMode, directdraw_stub_IDirectDraw_RestoreDisplayMode),
    SECOND(SetCooperativeLevel, directdraw_stub_IDirectDraw_SetCooperativeLevel),
    SECOND(SetDisplayMode, directdraw_stub_IDirectDraw2_SetDisplayMode),
    SECOND(WaitForVerticalBlank, directdraw_stub_IDirectDraw_WaitForVerticalBlank),
    SECOND(GetAvailableVidMem, directdraw_stub_IDirectDraw2_GetAvailableVidMem),
};
