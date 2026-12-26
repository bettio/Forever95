/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * IDirectDrawClipper: where a surface's blits may draw, a window's visible
 * part or a list of rectangles a program gives, as DirectX 3 answers for it
 * (Q123KEY).
 */

#include "directdraw.h"

#include "dll_stub.h"

/* Room for a window's pieces, and how much more is taken when they are more. */
#define ROOM_STEP 16U

/* A list longer than this is no region a program made. */
#define LIST_MAX 0x00100000UL

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_clipper = DDRAW_IID_IDIRECTDRAWCLIPPER;

struct ClipperObject
{
    const IDirectDrawClipperVtbl *vtable;
    LONG references;
    /* The window whose visible part it is, or NULL. */
    HWND window;
    /* A program's own list was given. */
    BOOL listed;
    RECT *rects;
    DWORD count;
    DWORD room;
};

static const IDirectDrawClipperVtbl clipper_methods;

ClipperObject *directdraw_clipper_of(void *self)
{
    ClipperObject *clipper = (ClipperObject *) self;

    if (self == NULL || IsBadWritePtr(self, sizeof(*clipper)) ||
        clipper->vtable != &clipper_methods) {
        return NULL;
    }
    return clipper;
}

IDirectDrawClipper *directdraw_clipper_hold(ClipperObject *clipper)
{
    clipper->references++;
    return (IDirectDrawClipper *) clipper;
}

LONG directdraw_clipper_let_go(ClipperObject *clipper)
{
    LONG left = --clipper->references;

    if (left == 0) {
        clipper->vtable = NULL;
        if (clipper->rects != NULL) {
            HeapFree(directdraw_heap, 0, clipper->rects);
        }
        HeapFree(directdraw_heap, 0, clipper);
    }
    return left;
}

/* Room for @p count rectangles, what was there not kept. */
static BOOL make_room(ClipperObject *clipper, DWORD count)
{
    RECT *rects;

    if (count <= clipper->room) {
        return TRUE;
    }
    rects = (RECT *) HeapAlloc(directdraw_heap, 0, (count + ROOM_STEP) * sizeof(*rects));
    if (rects == NULL) {
        return FALSE;
    }
    if (clipper->rects != NULL) {
        HeapFree(directdraw_heap, 0, clipper->rects);
    }
    clipper->rects = rects;
    clipper->room = count + ROOM_STEP;
    return TRUE;
}

/*
 * A window's part is read at every use: windows move with no word to a
 * clipper. PROVISIONAL: a window gone since answers DDERR_NOCLIPLIST, as none.
 */
HRESULT directdraw_clipper_rects(ClipperObject *clipper, const RECT **rects, DWORD *count)
{
    DWORD wanted = 1;

    if (clipper->window == NULL) {
        *rects = clipper->rects;
        *count = clipper->count;
        return clipper->listed ? DD_OK : DDERR_NOCLIPLIST;
    }
    do {
        if (!make_room(clipper, wanted)) {
            return DDERR_OUTOFMEMORY;
        }
        wanted = directdraw_display_visible(clipper->window, clipper->rects, clipper->room);
        if (wanted == DIRECTDRAW_DISPLAY_NO_WINDOW) {
            return DDERR_NOCLIPLIST;
        }
    } while (wanted > clipper->room);
    *rects = clipper->rects;
    *count = wanted;
    return DD_OK;
}

HRESULT directdraw_clipper_create(DWORD flags, IDirectDrawClipper **out, IUnknown *outer)
{
    ClipperObject *clipper;

    if (IsBadWritePtr(out, sizeof(*out))) {
        return DDERR_INVALIDPARAMS;
    }
    *out = NULL;
    if (outer != NULL) {
        return CLASS_E_NOAGGREGATION;
    }
    if (flags != 0) {
        return DDERR_INVALIDPARAMS;
    }
    clipper = (ClipperObject *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, sizeof(*clipper));
    if (clipper == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    clipper->vtable = &clipper_methods;
    clipper->references = 1;
    *out = (IDirectDrawClipper *) clipper;
    return DD_OK;
}

/* A clipper of no DirectDraw object's, for programs that make one before the other. */
HRESULT WINAPI DirectDrawCreateClipper(DWORD dwFlags, IDirectDrawClipper **lplpDDClipper,
                                       IUnknown *pUnkOuter)
{
    HRESULT answer;

    EnterCriticalSection(&directdraw_lock);
    answer = directdraw_clipper_create(dwFlags, lplpDDClipper, pUnkOuter);
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static HRESULT WINAPI clipper_query_interface(IDirectDrawClipper *self, REFIID riid, void **ppvObj)
{
    ClipperObject *clipper;
    HRESULT answer = E_NOINTERFACE;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(ppvObj, sizeof(*ppvObj)) || IsBadReadPtr(riid, sizeof(GUID))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        *ppvObj = NULL;
        if (directdraw_same_guid(riid, &iid_unknown) || directdraw_same_guid(riid, &iid_clipper)) {
            *ppvObj = directdraw_clipper_hold(clipper);
            answer = DD_OK;
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static ULONG WINAPI clipper_add_ref(IDirectDrawClipper *self)
{
    ClipperObject *clipper;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper != NULL) {
        directdraw_clipper_hold(clipper);
        count = (ULONG) clipper->references;
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

static ULONG WINAPI clipper_release(IDirectDrawClipper *self)
{
    ClipperObject *clipper;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper != NULL) {
        count = (ULONG) directdraw_clipper_let_go(clipper);
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

/* The pieces of @p rects within @p limit, or all of them, written as a region; how many. */
static DWORD write_list(const RECT *rects, DWORD count, const RECT *limit, RGNDATA *list)
{
    RECT *to = (RECT *) (void *) list->Buffer;
    RECT bound = {0, 0, 0, 0};
    DWORD kept = 0;

    for (DWORD index = 0; index < count; index++) {
        DdrawRect piece;

        if (!ddraw_clip_meet((const DdrawRect *) &rects[index], (const DdrawRect *) limit,
                             &piece)) {
            continue;
        }
        to[kept].left = piece.left;
        to[kept].top = piece.top;
        to[kept].right = piece.right;
        to[kept].bottom = piece.bottom;
        if (kept == 0 || piece.left < bound.left) {
            bound.left = piece.left;
        }
        if (kept == 0 || piece.top < bound.top) {
            bound.top = piece.top;
        }
        if (kept == 0 || piece.right > bound.right) {
            bound.right = piece.right;
        }
        if (kept == 0 || piece.bottom > bound.bottom) {
            bound.bottom = piece.bottom;
        }
        kept++;
    }
    list->rdh.dwSize = sizeof(list->rdh);
    list->rdh.iType = RDH_RECTANGLES;
    list->rdh.nCount = kept;
    list->rdh.nRgnSize = kept * sizeof(RECT);
    list->rdh.rcBound = bound;
    return kept;
}

/*
 * The size asked with no list is of every piece, whatever the rectangle
 * leaves; a list that fits leaves the size as the program said it (Q123KEY).
 * PROVISIONAL: too small a one gets the size it needs with
 * DDERR_REGIONTOOSMALL.
 */
static HRESULT WINAPI clipper_get_clip_list(IDirectDrawClipper *self, RECT *lpRect,
                                            RGNDATA *lpClipList, DWORD *lpdwSize)
{
    static const RECT everywhere = {-0x7FFFFFFF, -0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF};
    ClipperObject *clipper;
    const RECT *rects;
    DWORD count;
    DWORD size;
    HRESULT answer;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(lpdwSize, sizeof(*lpdwSize)) ||
               (lpRect != NULL && IsBadReadPtr(lpRect, sizeof(*lpRect)))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        answer = directdraw_clipper_rects(clipper, &rects, &count);
    }
    if (answer == DD_OK) {
        size = sizeof(RGNDATAHEADER) + count * sizeof(RECT);
        if (lpClipList == NULL) {
            *lpdwSize = size;
        } else if (*lpdwSize < size) {
            *lpdwSize = size;
            answer = DDERR_REGIONTOOSMALL;
        } else if (IsBadWritePtr(lpClipList, size)) {
            answer = DDERR_INVALIDPARAMS;
        } else {
            write_list(rects, count, lpRect != NULL ? lpRect : &everywhere, lpClipList);
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static HRESULT WINAPI clipper_get_hwnd(IDirectDrawClipper *self, HWND *lphWnd)
{
    ClipperObject *clipper = directdraw_clipper_of(self);

    if (clipper == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lphWnd, sizeof(*lphWnd))) {
        return DDERR_INVALIDPARAMS;
    }
    *lphWnd = clipper->window;
    return DD_OK;
}

/* A clipper that CreateClipper made is initialized already, as every one is. */
static HRESULT WINAPI clipper_initialize(IDirectDrawClipper *self, IDirectDraw *lpDD, DWORD dwFlags)
{
    (void) lpDD;
    (void) dwFlags;
    return directdraw_clipper_of(self) != NULL ? DDERR_ALREADYINITIALIZED : DDERR_INVALIDOBJECT;
}

/* DirectX 3 answers that it changed whenever it is asked, a window or none (Q123KEY). */
static HRESULT WINAPI clipper_is_clip_list_changed(IDirectDrawClipper *self, BOOL *lpbChanged)
{
    if (directdraw_clipper_of(self) == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpbChanged, sizeof(*lpbChanged))) {
        return DDERR_INVALIDPARAMS;
    }
    *lpbChanged = TRUE;
    return DD_OK;
}

static BOOL list_readable(const RGNDATA *list)
{
    return !IsBadReadPtr(list, sizeof(list->rdh)) && list->rdh.dwSize == sizeof(list->rdh) &&
           list->rdh.iType == RDH_RECTANGLES && list->rdh.nCount <= LIST_MAX &&
           !IsBadReadPtr(list->Buffer, list->rdh.nCount * sizeof(RECT));
}

/*
 * A program's own list, or none with NULL. PROVISIONAL: a clipper with a
 * window takes no list (DDERR_CLIPPERISUSINGHWND).
 */
static HRESULT WINAPI clipper_set_clip_list(IDirectDrawClipper *self, RGNDATA *lpClipList,
                                            DWORD dwFlags)
{
    ClipperObject *clipper;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0 || (lpClipList != NULL && !list_readable(lpClipList))) {
        answer = DDERR_INVALIDPARAMS;
    } else if (clipper->window != NULL) {
        answer = DDERR_CLIPPERISUSINGHWND;
    } else if (lpClipList == NULL) {
        clipper->listed = FALSE;
        clipper->count = 0;
    } else if (!make_room(clipper, lpClipList->rdh.nCount)) {
        answer = DDERR_OUTOFMEMORY;
    } else {
        const RECT *from = (const RECT *) (const void *) lpClipList->Buffer;

        for (DWORD index = 0; index < lpClipList->rdh.nCount; index++) {
            clipper->rects[index] = from[index];
        }
        clipper->count = lpClipList->rdh.nCount;
        clipper->listed = TRUE;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* PROVISIONAL: what is no window is refused; NULL lets go of one; a list given before is gone. */
static HRESULT WINAPI clipper_set_hwnd(IDirectDrawClipper *self, DWORD dwFlags, HWND hWnd)
{
    ClipperObject *clipper;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    clipper = directdraw_clipper_of(self);
    if (clipper == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0 || (hWnd != NULL && !IsWindow(hWnd))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        clipper->window = hWnd;
        clipper->listed = FALSE;
        clipper->count = 0;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static const IDirectDrawClipperVtbl clipper_methods = {
    .QueryInterface = clipper_query_interface,
    .AddRef = clipper_add_ref,
    .Release = clipper_release,
    .GetClipList = clipper_get_clip_list,
    .GetHWnd = clipper_get_hwnd,
    .Initialize = clipper_initialize,
    .IsClipListChanged = clipper_is_clip_list_changed,
    .SetClipList = clipper_set_clip_list,
    .SetHWnd = clipper_set_hwnd,
};
