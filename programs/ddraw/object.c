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
 * interface over the same bodies. PROVISIONAL until Q106DDRW's counts. Its
 * Direct3D part is direct3d.c's, held with the first interface.
 */

#include "directdraw.h"

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_first = DDRAW_IID_IDIRECTDRAW;
static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;
static const GUID iid_direct3d = DDRAW_IID_IDIRECT3D;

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
    object->direct3d.vtable = &direct3d_methods;
    object->direct3d.object = object;
    object->created_as = created_as;
    hold(&object->first);
    object->next = objects;
    objects = object;
    return (IDirectDraw *) &object->first;
}

IDirectDraw *directdraw_object_hold(DirectDrawObject *object)
{
    hold(&object->first);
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
    } else if (directdraw_same_guid(riid, &iid_direct3d)) {
        answer = &held->object->first;
        *ppvObj = &held->object->direct3d;
    }
    if (answer != NULL) {
        hold(answer);
        if (*ppvObj == NULL) {
            *ppvObj = answer;
        }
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
 * The screen let go of when an exclusive object ends: the level given back,
 * the window left as it was, and the mode it set put back, as DirectX 6 does
 * (Q106FULL). It runs with no lock of ours held, as the kernel's change of
 * mode tells windows, ours among them.
 */
static void let_go(HWND given_back, BOOL restore)
{
    if (given_back != NULL) {
        directdraw_display_exclusive(given_back, 0);
    }
    if (restore) {
        directdraw_display_set_mode(0, 0, 0);
    }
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
    HWND given_back = NULL;
    BOOL restore = FALSE;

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
            if (exclusive_owner == object) {
                given_back = object->window;
            }
            restore = object->mode_set;
            destroy(object);
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    let_go(given_back, restore);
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

/*
 * A mode's description in @p format, as GetDisplayMode hands out the
 * screen's (ddraw_format_of_screen) and EnumDisplayModes the list's
 * (ddraw_format_of_depth).
 */
static void describe_mode(const DdrawMode *mode, ddraw_format_t format, DDSURFACEDESC *desc)
{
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
    return ddraw_caps_video_total(directdraw_display_memory(), mode.width, mode.height,
                                  ddraw_format_bytes(ddraw_format_of_screen(mode.bits)));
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
    describe_mode(&mode, ddraw_format_of_screen(mode.bits), lpDDSurfaceDesc);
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
        describe_mode(&modes[index], ddraw_format_of_depth(modes[index].bits), &described);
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
 * object's at a time, and the screen one process's (ADR-415). Taking it covers
 * the screen with the window, topmost; the normal level gives the screen
 * back and takes the window out of the topmost band, keeping the mode, as
 * DirectX 6 does (Q106FULL). The screen held by another process answers
 * DDERR_EXCLUSIVEMODEALREADYSET, PROVISIONAL until a probe runs two. The
 * system is asked with no lock of ours held: moving a window sends to it.
 */
static HRESULT WINAPI set_cooperative_level(IDirectDraw *self, HWND hWnd, DWORD dwFlags)
{
    BOOL window_valid = hWnd != NULL && IsWindow(hWnd);
    BOOL taking = (dwFlags & DDSCL_EXCLUSIVE) != 0;
    DirectDrawInterface *held;
    DirectDrawObject *object;
    ddraw_level_answer_t answer;
    HWND given_back = NULL;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held == NULL) {
        LeaveCriticalSection(&directdraw_lock);
        return DDERR_INVALIDOBJECT;
    }
    object = held->object;
    answer = ddraw_level_check(dwFlags, hWnd != NULL, window_valid,
                               exclusive_owner != NULL && exclusive_owner != object);
    LeaveCriticalSection(&directdraw_lock);
    if (answer == DdrawLevelExclusiveHeld) {
        return DDERR_EXCLUSIVEMODEALREADYSET;
    }
    if (answer != DdrawLevelTaken) {
        return DDERR_INVALIDPARAMS;
    }
    if (taking && directdraw_display_exclusive(hWnd, dwFlags) != DIRECTDRAW_DISPLAY_DONE) {
        return DDERR_EXCLUSIVEMODEALREADYSET;
    }
    EnterCriticalSection(&directdraw_lock);
    if (!taking && exclusive_owner == object) {
        given_back = object->window;
        exclusive_owner = NULL;
        /* The kernel frees the buffers with the level: its chain is lost. */
        object->screen_state = NULL;
    }
    object->level = dwFlags;
    object->window = hWnd;
    if (taking) {
        exclusive_owner = object;
    }
    LeaveCriticalSection(&directdraw_lock);
    if (taking) {
        directdraw_display_cover(hWnd);
    } else if (given_back != NULL) {
        directdraw_display_exclusive(given_back, 0);
        directdraw_display_uncover(given_back);
    }
    return DD_OK;
}

/*
 * SetDisplayMode, both forms: a mode DirectDraw lists, set by the screen's
 * owner (ADR-415), the window sized to it and kept topmost, as DirectX 6 does
 * (Q106FULL). An unlisted size or depth answers DDERR_INVALIDMODE, as
 * there. Without exclusive mode ours answers DDERR_NOEXCLUSIVEMODE, and a
 * refresh rate the list lacks DDERR_INVALIDMODE, any flag
 * DDERR_INVALIDPARAMS: PROVISIONAL until a probe tries them.
 */
static HRESULT set_mode(void *self, DWORD width, DWORD height, DWORD bits, DWORD refresh,
                        DWORD flags)
{
    DdrawMode modes[DDRAW_MODES_MAX];
    DdrawMode wanted;
    DirectDrawInterface *held;
    DirectDrawObject *object = NULL;
    HWND window = NULL;
    BOOL exclusive = FALSE;
    BOOL listed = FALSE;
    uint32_t count;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        object = held->object;
        exclusive = exclusive_owner == object;
        window = object->window;
    }
    LeaveCriticalSection(&directdraw_lock);
    if (object == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (flags != 0) {
        return DDERR_INVALIDPARAMS;
    }
    wanted.width = width;
    wanted.height = height;
    wanted.bits = bits;
    wanted.refresh = refresh;
    count = directdraw_display_modes(modes, DDRAW_MODES_MAX);
    for (uint32_t index = 0; index < count && !listed; index++) {
        listed = ddraw_modes_match(&modes[index],
                                   DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT |
                                       (refresh != 0 ? DDSD_REFRESHRATE : 0),
                                   &wanted);
    }
    if (!listed) {
        return DDERR_INVALIDMODE;
    }
    if (!exclusive) {
        return DDERR_NOEXCLUSIVEMODE;
    }
    switch (directdraw_display_set_mode(width, height, bits)) {
    case DIRECTDRAW_DISPLAY_DONE:
        break;
    case DIRECTDRAW_DISPLAY_NOT_LISTED:
        return DDERR_INVALIDMODE;
    case DIRECTDRAW_DISPLAY_NOT_OWNER:
        return DDERR_NOEXCLUSIVEMODE;
    case DIRECTDRAW_DISPLAY_NOT_IN_FRONT:
        return DDERR_SURFACELOST;
    default:
        return DDERR_OUTOFVIDEOMEMORY;
    }
    EnterCriticalSection(&directdraw_lock);
    if (interface_of(self) != NULL) {
        object->mode_set = TRUE;
    }
    LeaveCriticalSection(&directdraw_lock);
    directdraw_display_cover(window);
    return DD_OK;
}

static HRESULT WINAPI set_display_mode(IDirectDraw *self, DWORD dwWidth, DWORD dwHeight,
                                       DWORD dwBPP)
{
    return set_mode(self, dwWidth, dwHeight, dwBPP, 0, 0);
}

static HRESULT WINAPI set_display_mode_second(IDirectDraw2 *self, DWORD dwWidth, DWORD dwHeight,
                                              DWORD dwBPP, DWORD dwRefreshRate, DWORD dwFlags)
{
    return set_mode(self, dwWidth, dwHeight, dwBPP, dwRefreshRate, dwFlags);
}

/*
 * The desktop's mode back, when this object set one, the window left where
 * it is (Q106FULL); with none set DirectX 3 answers DD_OK too (Q106DDRW).
 */
static HRESULT WINAPI restore_display_mode(IDirectDraw *self)
{
    DirectDrawInterface *held;
    BOOL restore = FALSE;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        restore = held->object->mode_set;
        held->object->mode_set = FALSE;
    }
    LeaveCriticalSection(&directdraw_lock);
    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    let_go(NULL, restore);
    return DD_OK;
}

/* A palette needs a cooperative level, any, and no 256-colour screen (Q122PAL). */
static HRESULT WINAPI create_palette(IDirectDraw *self, DWORD dwFlags, PALETTEENTRY *lpColorTable,
                                     IDirectDrawPalette **lplpDDPalette, IUnknown *pUnkOuter)
{
    DirectDrawInterface *held;
    HRESULT answer = DDERR_INVALIDOBJECT;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL && held->object->level == 0) {
        answer = DDERR_NOCOOPERATIVELEVELSET;
    } else if (held != NULL) {
        answer = directdraw_palette_create(dwFlags, lpColorTable, lplpDDPalette, pUnkOuter);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static HRESULT WINAPI create_clipper(IDirectDraw *self, DWORD dwFlags,
                                     IDirectDrawClipper **lplpDDClipper, IUnknown *pUnkOuter)
{
    HRESULT answer = DDERR_INVALIDOBJECT;

    EnterCriticalSection(&directdraw_lock);
    if (interface_of(self) != NULL) {
        answer = directdraw_clipper_create(dwFlags, lplpDDClipper, pUnkOuter);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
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
    total = ddraw_caps_video_total(directdraw_display_memory(), screen.width, screen.height,
                                   ddraw_format_bytes(ddraw_format_of_screen(screen.bits)));
    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held != NULL) {
        answer = directdraw_surface_create(held->object, &screen, total, lpDDSurfaceDesc,
                                           lplpDDSurface, pUnkOuter);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static BOOL refresh_now(DdrawRefresh *refresh, uint64_t *now)
{
    DdrawMode mode;
    uint32_t frequency;

    directdraw_display_mode(&mode);
    *now = directdraw_clock(&frequency);
    return ddraw_refresh_make(refresh, frequency, DIRECTDRAW_REFRESH_RATE, mode.height);
}

static HRESULT WINAPI get_monitor_frequency(IDirectDraw *self, DWORD *lpdwFrequency)
{
    if (!held_now(self)) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpdwFrequency, sizeof(*lpdwFrequency))) {
        return DDERR_INVALIDPARAMS;
    }
    *lpdwFrequency = DIRECTDRAW_REFRESH_RATE;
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

/*
 * GetGDISurface (ADR-490): checked here, answered by surface.c under the
 * DLL's lock. NULL goes out first, as DirectX 3 writes it with
 * DDERR_NOTFOUND (Q106DDRW); a pointer it cannot write is
 * DDERR_INVALIDPARAMS, as DirectX 3 answers its other NULLs, PROVISIONAL.
 */
static HRESULT WINAPI get_gdi_surface(IDirectDraw *self, IDirectDrawSurface **lplpGDIDDSSurface)
{
    BOOL writable = !IsBadWritePtr(lplpGDIDDSSurface, sizeof(*lplpGDIDDSSurface));
    DirectDrawInterface *held;
    HRESULT answer;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (!writable) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        *lplpGDIDDSSurface = NULL;
        answer = directdraw_gdi_surface(held->object, lplpGDIDDSSurface);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * FlipToGDISurface (ADR-490): the chain's first front buffer made the front
 * again, and the desktop GDI draws on shown in place of the buffers (the kernel's
 * present of the desktop), so that a program's dialog is seen while it keeps
 * the screen; its next flip shows the chain again. The desktop is shown with
 * no lock of ours held.
 */
static HRESULT WINAPI flip_to_gdi_surface(IDirectDraw *self)
{
    DirectDrawInterface *held;
    BOOL shown = FALSE;
    HRESULT answer;

    EnterCriticalSection(&directdraw_lock);
    held = interface_of(self);
    answer = held == NULL ? DDERR_INVALIDOBJECT : directdraw_flip_to_gdi(held->object, &shown);
    LeaveCriticalSection(&directdraw_lock);
    if (shown) {
        directdraw_display_present(DIRECTDRAW_DISPLAY_PRESENT_DESKTOP, NULL);
    }
    return answer;
}

#define FIRST(field, function) DIRECTDRAW_ENTRY(IDirectDrawVtbl, field, function)
#define SECOND(field, function) DIRECTDRAW_ENTRY(IDirectDraw2Vtbl, field, function)

const IDirectDrawVtbl directdraw_first_methods = {
    FIRST(QueryInterface, query_interface),
    FIRST(AddRef, add_ref),
    FIRST(Release, release),
    FIRST(Compact, directdraw_stub_IDirectDraw_Compact),
    FIRST(CreateClipper, create_clipper),
    FIRST(CreatePalette, create_palette),
    FIRST(CreateSurface, create_surface),
    FIRST(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    FIRST(EnumDisplayModes, enum_display_modes),
    FIRST(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    FIRST(FlipToGDISurface, flip_to_gdi_surface),
    FIRST(GetCaps, get_caps),
    FIRST(GetDisplayMode, get_display_mode),
    FIRST(GetFourCCCodes, get_fourcc_codes),
    FIRST(GetGDISurface, get_gdi_surface),
    FIRST(GetMonitorFrequency, get_monitor_frequency),
    FIRST(GetScanLine, get_scan_line),
    FIRST(GetVerticalBlankStatus, get_vertical_blank_status),
    FIRST(Initialize, initialize),
    FIRST(RestoreDisplayMode, restore_display_mode),
    FIRST(SetCooperativeLevel, set_cooperative_level),
    FIRST(SetDisplayMode, set_display_mode),
    FIRST(WaitForVerticalBlank, wait_for_vertical_blank),
};

const IDirectDraw2Vtbl directdraw_second_methods = {
    SECOND(QueryInterface, query_interface),
    SECOND(AddRef, add_ref),
    SECOND(Release, release),
    SECOND(Compact, directdraw_stub_IDirectDraw_Compact),
    SECOND(CreateClipper, create_clipper),
    SECOND(CreatePalette, create_palette),
    SECOND(CreateSurface, create_surface),
    SECOND(DuplicateSurface, directdraw_stub_IDirectDraw_DuplicateSurface),
    SECOND(EnumDisplayModes, enum_display_modes),
    SECOND(EnumSurfaces, directdraw_stub_IDirectDraw_EnumSurfaces),
    SECOND(FlipToGDISurface, flip_to_gdi_surface),
    SECOND(GetCaps, get_caps),
    SECOND(GetDisplayMode, get_display_mode),
    SECOND(GetFourCCCodes, get_fourcc_codes),
    SECOND(GetGDISurface, get_gdi_surface),
    SECOND(GetMonitorFrequency, get_monitor_frequency),
    SECOND(GetScanLine, get_scan_line),
    SECOND(GetVerticalBlankStatus, get_vertical_blank_status),
    SECOND(Initialize, initialize),
    SECOND(RestoreDisplayMode, restore_display_mode),
    SECOND(SetCooperativeLevel, set_cooperative_level),
    SECOND(SetDisplayMode, set_display_mode_second),
    SECOND(WaitForVerticalBlank, wait_for_vertical_blank),
    SECOND(GetAvailableVidMem, get_available_video_memory),
};
