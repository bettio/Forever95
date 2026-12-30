/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DC of its own that a window of a CS_OWNDC class has: the same one at
 * every GetDC and BeginPaint, which keeps what was selected into it and
 * draws after EndPaint too, as Visual Basic's forms draw their labels and
 * their lines (run.w16_owndc). STAND-IN: USER32 gives such a class DCs like
 * any other's, so one is kept here for each window. A DC of USER32's stays
 * where its window was when it was made, so once a window has moved the kept
 * one is made anew with the old one's state, but for what SaveDC put away.
 */

#include "w16_win32.h"

#define CS_OWN_OR_CLASS_DC 0x0060U

typedef struct OwnDc OwnDc;

struct OwnDc
{
    OwnDc *next;
    HWND hwnd;
    /* The first, whose low word is the program's handle, kept so that no other DC has it. */
    HDC named;
    /* The one that is drawn into. */
    HDC current;
    POINT origin;
    RECT client;
    /* BeginPaint's own, for EndPaint, and the program's clip meanwhile. */
    HDC painting;
    HGDIOBJ clip;
};

static OwnDc *own_dcs;

/* Where the window's client is on the screen, and how large. */
static void place_of(HWND hwnd, POINT *origin, RECT *client)
{
    *origin = (POINT) {0, 0};
    *client = (RECT) {0, 0, 0, 0};
    (void) ClientToScreen(hwnd, origin);
    (void) GetClientRect(hwnd, client);
}

/* What a program may have set in a DC, set in another. */
static void copy_state(HDC to, HDC from)
{
    static const UINT selected[] = {OBJ_PEN, OBJ_BRUSH, OBJ_FONT};
    HGDIOBJ clip = CreateRectRgn(0, 0, 0, 0);
    POINT point;
    SIZE size;

    for (uint32_t index = 0; index < sizeof(selected) / sizeof(selected[0]); index++) {
        (void) SelectObject(to, GetCurrentObject(from, selected[index]));
    }
    (void) SelectPalette(to, GetCurrentObject(from, OBJ_PAL), FALSE);
    (void) SetTextColor(to, GetTextColor(from));
    (void) SetBkColor(to, GetBkColor(from));
    (void) SetBkMode(to, GetBkMode(from));
    (void) SetROP2(to, GetROP2(from));
    (void) SetPolyFillMode(to, GetPolyFillMode(from));
    (void) SetStretchBltMode(to, GetStretchBltMode(from));
    (void) SetTextAlign(to, GetTextAlign(from));
    (void) SetMapMode(to, GetMapMode(from));
    if (GetWindowExtEx(from, &size)) {
        (void) SetWindowExtEx(to, size.cx, size.cy, NULL);
    }
    if (GetViewportExtEx(from, &size)) {
        (void) SetViewportExtEx(to, size.cx, size.cy, NULL);
    }
    if (GetWindowOrgEx(from, &point)) {
        (void) SetWindowOrgEx(to, point.x, point.y, NULL);
    }
    if (GetViewportOrgEx(from, &point)) {
        (void) SetViewportOrgEx(to, point.x, point.y, NULL);
    }
    if (GetBrushOrgEx(from, &point)) {
        (void) SetBrushOrgEx(to, point.x, point.y, NULL);
    }
    if (GetCurrentPositionEx(from, &point)) {
        (void) MoveToEx(to, point.x, point.y, NULL);
    }
    if (GetClipRgn(from, clip) == 1) {
        (void) SelectClipRgn(to, clip);
    }
    (void) DeleteObject(clip);
}

/* The DC of @p own where its window is now. */
static HDC current_of(OwnDc *own)
{
    POINT origin;
    RECT client;
    HDC made;

    place_of(own->hwnd, &origin, &client);
    if (origin.x == own->origin.x && origin.y == own->origin.y &&
        client.right == own->client.right && client.bottom == own->client.bottom) {
        return own->current;
    }
    made = GetDC(own->hwnd);
    if (made != NULL) {
        copy_state(made, own->current);
        if (own->current != own->named) {
            (void) ReleaseDC(own->hwnd, own->current);
        }
        own->current = made;
        own->origin = origin;
        own->client = client;
    }

    return own->current;
}

/* The DC that @p full, the one a 16-bit handle names, stands for. */
static uint32_t current_dc(uint32_t full)
{
    for (OwnDc *own = own_dcs; own != NULL; own = own->next) {
        if ((uint32_t) (uintptr_t) own->named == full) {
            return (uint32_t) (uintptr_t) current_of(own);
        }
    }

    return full;
}

/* The kept DCs of windows that are gone. */
static void forget_gone(void)
{
    OwnDc **link = &own_dcs;

    while (*link != NULL) {
        OwnDc *own = *link;

        if (IsWindow(own->hwnd)) {
            link = &own->next;
            continue;
        }
        *link = own->next;
        if (own->current != own->named) {
            (void) ReleaseDC(NULL, own->current);
        }
        (void) ReleaseDC(NULL, own->named);
        (void) HeapFree(GetProcessHeap(), 0, own);
    }
}

static OwnDc *own_of(W16Host *host, HWND hwnd)
{
    OwnDc *own;

    if (hwnd == NULL || (GetClassLongA(hwnd, GCL_STYLE) & CS_OWN_OR_CLASS_DC) == 0) {
        return NULL;
    }
    for (own = own_dcs; own != NULL; own = own->next) {
        if (own->hwnd == hwnd) {
            return own;
        }
    }
    forget_gone();
    own = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*own));
    if (own == NULL) {
        return NULL;
    }
    own->hwnd = hwnd;
    own->named = GetDC(hwnd);
    own->current = own->named;
    place_of(hwnd, &own->origin, &own->client);
    own->next = own_dcs;
    own_dcs = own;
    host->current_dc = current_dc;

    return own;
}

HDC w16_own_dc(W16Host *host, HWND hwnd)
{
    const OwnDc *own = own_of(host, hwnd);

    return own != NULL ? own->named : NULL;
}

bool w16_is_own_dc(HDC hdc)
{
    for (const OwnDc *own = own_dcs; own != NULL; own = own->next) {
        if (own->current == hdc || own->named == hdc) {
            return true;
        }
    }

    return false;
}

HDC w16_own_begin_paint(W16Host *host, HWND hwnd, PAINTSTRUCT *paint)
{
    OwnDc *own = own_of(host, hwnd);
    HGDIOBJ update = own != NULL ? CreateRectRgn(0, 0, 0, 0) : NULL;
    HDC hdc;

    if (own != NULL) {
        (void) GetUpdateRgn(hwnd, update, FALSE);
    }
    hdc = BeginPaint(hwnd, paint);
    if (own == NULL || hdc == NULL) {
        (void) (update != NULL && DeleteObject(update));
        return hdc;
    }
    own->painting = hdc;
    own->clip = CreateRectRgn(0, 0, 0, 0);
    if (GetClipRgn(current_of(own), own->clip) != 1) {
        (void) DeleteObject(own->clip);
        own->clip = NULL;
    }
    (void) SelectClipRgn(own->current, update);
    (void) DeleteObject(update);

    return own->named;
}

void w16_own_end_paint(HWND hwnd, PAINTSTRUCT *paint)
{
    for (OwnDc *own = own_dcs; own != NULL; own = own->next) {
        if ((own->named == paint->hdc || own->current == paint->hdc) && own->painting != NULL) {
            (void) SelectClipRgn(own->current, own->clip);
            if (own->clip != NULL) {
                (void) DeleteObject(own->clip);
                own->clip = NULL;
            }
            paint->hdc = own->painting;
            own->painting = NULL;
        }
    }
    (void) EndPaint(hwnd, paint);
}
