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

/*
 * The object holding exclusive mode, or NULL. One holds it at a time within
 * a process; another process's exclusive mode comes with the screen's, in
 * the display seam (ADR-483).
 */
static DirectDrawObject *exclusive_owner;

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
    if (exclusive_owner == object) {
        exclusive_owner = NULL;
    }
    directdraw_surfaces_end(object);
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

void directdraw_pixel_format(ddraw_format_t format, DDPIXELFORMAT *pixel_format)
{
    DdrawPixelWords words;

    ddraw_format_words(format, &words);
    pixel_format->dwSize = sizeof(DDPIXELFORMAT);
    pixel_format->dwFlags = words.flags;
    pixel_format->dwFourCC = words.fourcc;
    pixel_format->dwRGBBitCount = words.bits;
    pixel_format->dwRBitMask = words.red;
    pixel_format->dwGBitMask = words.green;
    pixel_format->dwBBitMask = words.blue;
    pixel_format->dwRGBAlphaBitMask = words.alpha;
}

/* A mode's description, as GetDisplayMode and EnumDisplayModes hand it out. */
static void describe_mode(const DdrawMode *mode, DDSURFACEDESC *desc)
{
    ddraw_format_t format = ddraw_format_of_depth(mode->bits);

    directdraw_zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    desc->dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    desc->dwHeight = mode->height;
    desc->dwWidth = mode->width;
    desc->lPitch = (LONG) (mode->width * ddraw_format_bytes(format));
    desc->dwRefreshRate = mode->refresh;
    directdraw_pixel_format(format, &desc->ddpfPixelFormat);
}

/* Whether a method's first argument is an interface of ours still held. */
static BOOL held_now(void *self)
{
    BOOL held;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self) != NULL;
    LeaveCriticalSection(&directdraw_lock);
    return held;
}

/* The video memory the display's mode leaves for surfaces. */
static DWORD video_total(void)
{
    DdrawMode mode;

    directdraw_display_mode(&mode);
    return ddraw_caps_video_total(mode.width, mode.height,
                                  ddraw_format_bytes(ddraw_format_of_depth(mode.bits)));
}

/* NULL, or a DDCAPS of a size GetCaps takes, all of it the program's to write. */
static BOOL caps_writable(DDCAPS *caps)
{
    return caps == NULL ||
           (!IsBadWritePtr(caps, sizeof(DWORD)) && ddraw_caps_size_taken(caps->dwSize) &&
            !IsBadWritePtr(caps, caps->dwSize));
}

/*
 * Both are checked before either is written, and each is written to its own
 * size. A DDCAPS of DirectX 5's size, 0x16C bytes, is taken beside DirectX
 * 3's 0x13C, with its video port and non-local memory fields at 0:
 * Introduced in DirectX 5; not in Windows 95.
 */
static HRESULT WINAPI get_caps(IDirectDraw *self, DDCAPS *lpDDDriverCaps, DDCAPS *lpDDHELCaps)
{
    DWORD total;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if ((lpDDDriverCaps == NULL && lpDDHELCaps == NULL) || !caps_writable(lpDDDriverCaps) ||
        !caps_writable(lpDDHELCaps)) {
        return DDERR_INVALIDPARAMS;
    }
    total = video_total();
    if (lpDDDriverCaps != NULL) {
        ddraw_caps_fill(DdrawCapsDriver, lpDDDriverCaps->dwSize, total,
                        directdraw_video_free(total), (uint32_t *) lpDDDriverCaps);
    }
    if (lpDDHELCaps != NULL) {
        ddraw_caps_fill(DdrawCapsEmulation, lpDDHELCaps->dwSize, 0, 0, (uint32_t *) lpDDHELCaps);
    }
    return DD_OK;
}

/*
 * Video memory is counted for any kind of surface but one in system memory,
 * which has none; what is free is what the process's surfaces leave. Whether DirectX 3 takes no
 * out-pointer at all, and what it answers for system memory, is PROVISIONAL until Q106DDRW's cases.
 */
static HRESULT WINAPI get_available_video_memory(IDirectDraw2 *self, DDSCAPS *lpDDSCaps,
                                                 DWORD *lpdwTotal, DWORD *lpdwFree)
{
    DWORD total;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadReadPtr(lpDDSCaps, sizeof(*lpDDSCaps)) || (lpdwTotal == NULL && lpdwFree == NULL) ||
        (lpdwTotal != NULL && IsBadWritePtr(lpdwTotal, sizeof(*lpdwTotal))) ||
        (lpdwFree != NULL && IsBadWritePtr(lpdwFree, sizeof(*lpdwFree)))) {
        return DDERR_INVALIDPARAMS;
    }
    if ((lpDDSCaps->dwCaps & DDSCAPS_SYSTEMMEMORY) != 0) {
        return DDERR_INVALIDCAPS;
    }
    total = video_total();
    if (lpdwTotal != NULL) {
        *lpdwTotal = total;
    }
    if (lpdwFree != NULL) {
        *lpdwFree = directdraw_video_free(total);
    }
    return DD_OK;
}

static HRESULT WINAPI get_display_mode(IDirectDraw *self, DDSURFACEDESC *lpDDSurfaceDesc)
{
    DdrawMode mode;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpDDSurfaceDesc, sizeof(*lpDDSurfaceDesc)) ||
        lpDDSurfaceDesc->dwSize != sizeof(*lpDDSurfaceDesc)) {
        return DDERR_INVALIDPARAMS;
    }
    directdraw_display_mode(&mode);
    describe_mode(&mode, lpDDSurfaceDesc);
    return DD_OK;
}

/*
 * Each mode the filter asks for, a description of its own each time; a
 * callback that answers DDENUMRET_CANCEL ends the list. The program is
 * called with no lock of ours held.
 */
static HRESULT WINAPI enum_display_modes(IDirectDraw *self, DWORD dwFlags,
                                         DDSURFACEDESC *lpDDSurfaceDesc, void *lpContext,
                                         LPDDENUMMODESCALLBACK lpEnumModesCallback)
{
    DdrawMode modes[DDRAW_MODES_MAX];
    DdrawMode filter;
    DDSURFACEDESC described;
    DWORD filter_flags = 0;
    uint32_t count;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if ((dwFlags & ~DDEDM_REFRESHRATES) != 0 || IsBadCodePtr((const void *) lpEnumModesCallback)) {
        return DDERR_INVALIDPARAMS;
    }
    if (lpDDSurfaceDesc != NULL) {
        if (IsBadReadPtr(lpDDSurfaceDesc, sizeof(*lpDDSurfaceDesc)) ||
            lpDDSurfaceDesc->dwSize != sizeof(*lpDDSurfaceDesc)) {
            return DDERR_INVALIDPARAMS;
        }
        filter_flags = lpDDSurfaceDesc->dwFlags;
        filter.width = lpDDSurfaceDesc->dwWidth;
        filter.height = lpDDSurfaceDesc->dwHeight;
        filter.bits = lpDDSurfaceDesc->ddpfPixelFormat.dwRGBBitCount;
        filter.refresh = lpDDSurfaceDesc->dwRefreshRate;
    }
    count = directdraw_display_modes(modes, DDRAW_MODES_MAX);
    for (uint32_t index = 0; index < count; index++) {
        if (filter_flags != 0 && !ddraw_modes_match(&modes[index], filter_flags, &filter)) {
            continue;
        }
        describe_mode(&modes[index], &described);
        if (lpEnumModesCallback(&described, lpContext) == DDENUMRET_CANCEL) {
            break;
        }
    }
    return DD_OK;
}

/* No surface of ours holds a FOURCC format: none is counted and none written. */
static HRESULT WINAPI get_fourcc_codes(IDirectDraw *self, DWORD *lpNumCodes, DWORD *lpCodes)
{
    (void) lpCodes;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpNumCodes, sizeof(*lpNumCodes))) {
        return DDERR_INVALIDPARAMS;
    }
    *lpNumCodes = 0;
    return DD_OK;
}

/*
 * The level and its window are the object's; exclusive mode is one
 * object's at a time. What exclusive mode does to the window and the screen
 * comes with SetDisplayMode.
 */
static HRESULT WINAPI set_cooperative_level(IDirectDraw *self, HWND hWnd, DWORD dwFlags)
{
    BOOL window_valid = hWnd != NULL && IsWindow(hWnd);
    DirectDrawInterface *held;
    DirectDrawObject *object;
    ddraw_level_answer_t answer;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held == NULL) {
        LeaveCriticalSection(&directdraw_lock);
        return DDERR_INVALIDOBJECT;
    }
    object = held->object;
    answer = ddraw_level_check(dwFlags, hWnd != NULL, window_valid,
                               exclusive_owner != NULL && exclusive_owner != object);
    if (answer == DdrawLevelTaken) {
        object->level = dwFlags;
        object->window = hWnd;
        if ((dwFlags & DDSCL_EXCLUSIVE) != 0) {
            exclusive_owner = object;
        } else if (exclusive_owner == object) {
            exclusive_owner = NULL;
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    if (answer == DdrawLevelExclusiveHeld) {
        return DDERR_EXCLUSIVEMODEALREADYSET;
    }
    return answer == DdrawLevelTaken ? DD_OK : DDERR_INVALIDPARAMS;
}

/* The display's mode is read before the lock is taken: it asks USER32 and GDI32. */
static HRESULT WINAPI create_surface(IDirectDraw *self, DDSURFACEDESC *lpDDSurfaceDesc,
                                     IDirectDrawSurface **lplpDDSurface, IUnknown *pUnkOuter)
{
    DirectDrawInterface *held;
    DdrawMode screen;
    DWORD total;
    HRESULT answer = DDERR_INVALIDOBJECT;

    directdraw_display_mode(&screen);
    total = ddraw_caps_video_total(screen.width, screen.height,
                                   ddraw_format_bytes(ddraw_format_of_depth(screen.bits)));
    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        answer = directdraw_surface_create(held->object, &screen, total, lpDDSurfaceDesc,
                                           lplpDDSurface, pUnkOuter);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * The display's refresh is kept from the clock (ADR-486), at 60 Hz, what
 * DirectX 3's GetMonitorFrequency answers on QEMU's Cirrus card (Q106DDRW).
 */
#define REFRESH_RATE 60U

static BOOL refresh_now(DdrawRefresh *refresh, uint64_t *now)
{
    DdrawMode mode;
    uint32_t frequency;

    directdraw_display_mode(&mode);
    *now = directdraw_clock(&frequency);
    return ddraw_refresh_make(refresh, frequency, REFRESH_RATE, mode.height);
}

static HRESULT WINAPI get_monitor_frequency(IDirectDraw *self, DWORD *lpdwFrequency)
{
    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpdwFrequency, sizeof(*lpdwFrequency))) {
        return DDERR_INVALIDPARAMS;
    }
    *lpdwFrequency = REFRESH_RATE;
    return DD_OK;
}

/* The line drawn now; none while the vertical blank is under way. */
static HRESULT WINAPI get_scan_line(IDirectDraw *self, DWORD *lpdwScanLine)
{
    DdrawRefresh refresh;
    uint64_t now;
    uint32_t line;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpdwScanLine, sizeof(*lpdwScanLine))) {
        return DDERR_INVALIDPARAMS;
    }
    if (!refresh_now(&refresh, &now)) {
        return DDERR_UNSUPPORTED;
    }
    if (!ddraw_refresh_line(&refresh, now, &line)) {
        return DDERR_VERTICALBLANKINPROGRESS;
    }
    *lpdwScanLine = line;
    return DD_OK;
}

static HRESULT WINAPI get_vertical_blank_status(IDirectDraw *self, BOOL *lpbIsInVB)
{
    DdrawRefresh refresh;
    uint64_t now;

    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpbIsInVB, sizeof(*lpbIsInVB))) {
        return DDERR_INVALIDPARAMS;
    }
    if (!refresh_now(&refresh, &now)) {
        return DDERR_UNSUPPORTED;
    }
    *lpbIsInVB = ddraw_refresh_in_blank(&refresh, now) ? TRUE : FALSE;
    return DD_OK;
}

/*
 * Waits for the next vertical blank to begin, or for the one under way, or
 * else the next, to end. DirectX 3 uses no event: the flag that would
 * signal one answers DDERR_UNSUPPORTED there, and an unknown flag
 * DDERR_INVALIDPARAMS (Q106DDRW).
 */
static HRESULT WINAPI wait_for_vertical_blank(IDirectDraw *self, DWORD dwFlags, HANDLE hEvent)
{
    DdrawRefresh refresh;
    uint64_t now;

    (void) hEvent;
    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (dwFlags == DDWAITVB_BLOCKBEGINEVENT) {
        return DDERR_UNSUPPORTED;
    }
    if (dwFlags != DDWAITVB_BLOCKBEGIN && dwFlags != DDWAITVB_BLOCKEND) {
        return DDERR_INVALIDPARAMS;
    }
    if (!refresh_now(&refresh, &now)) {
        return DDERR_UNSUPPORTED;
    }
    directdraw_wait_until(dwFlags == DDWAITVB_BLOCKBEGIN ? ddraw_refresh_blank_begins(&refresh, now)
                                                         : ddraw_refresh_blank_ends(&refresh, now));
    return DD_OK;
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
    FIRST(CreateSurface, create_surface),
    FIRST(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    FIRST(EnumDisplayModes, enum_display_modes),
    FIRST(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    FIRST(FlipToGDISurface, directdraw_stub_IDirectDraw_FlipToGDISurface),
    FIRST(GetCaps, get_caps),
    FIRST(GetDisplayMode, get_display_mode),
    FIRST(GetFourCCCodes, get_fourcc_codes),
    FIRST(GetGDISurface, directdraw_stub_IDirectDraw_GetGDISurface),
    FIRST(GetMonitorFrequency, get_monitor_frequency),
    FIRST(GetScanLine, get_scan_line),
    FIRST(GetVerticalBlankStatus, get_vertical_blank_status),
    FIRST(Initialize, initialize),
    FIRST(RestoreDisplayMode, directdraw_stub_IDirectDraw_RestoreDisplayMode),
    FIRST(SetCooperativeLevel, set_cooperative_level),
    FIRST(SetDisplayMode, directdraw_stub_IDirectDraw_SetDisplayMode),
    FIRST(WaitForVerticalBlank, wait_for_vertical_blank),
};

const IDirectDraw2Vtbl directdraw_second_methods = {
    SECOND(QueryInterface, query_interface),
    SECOND(AddRef, add_ref),
    SECOND(Release, release),
    SECOND(Compact, directdraw_stub_IDirectDraw_Compact),
    SECOND(CreateClipper, directdraw_stub_IDirectDraw_CreateClipper),
    SECOND(CreatePalette, directdraw_stub_IDirectDraw_CreatePalette),
    SECOND(CreateSurface, create_surface),
    SECOND(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    SECOND(EnumDisplayModes, enum_display_modes),
    SECOND(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    SECOND(FlipToGDISurface, directdraw_stub_IDirectDraw_FlipToGDISurface),
    SECOND(GetCaps, get_caps),
    SECOND(GetDisplayMode, get_display_mode),
    SECOND(GetFourCCCodes, get_fourcc_codes),
    SECOND(GetGDISurface, directdraw_stub_IDirectDraw_GetGDISurface),
    SECOND(GetMonitorFrequency, get_monitor_frequency),
    SECOND(GetScanLine, get_scan_line),
    SECOND(GetVerticalBlankStatus, get_vertical_blank_status),
    SECOND(Initialize, initialize),
    SECOND(RestoreDisplayMode, directdraw_stub_IDirectDraw_RestoreDisplayMode),
    SECOND(SetCooperativeLevel, set_cooperative_level),
    SECOND(SetDisplayMode, directdraw_stub_IDirectDraw2_SetDisplayMode),
    SECOND(WaitForVerticalBlank, wait_for_vertical_blank),
    SECOND(GetAvailableVidMem, get_available_video_memory),
};
