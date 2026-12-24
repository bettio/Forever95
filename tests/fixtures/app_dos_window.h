/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built
 * by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * What the two programs that look at a DOS program's picture in a window
 * share (ADR-362): the window found, and Alt+Enter.
 */

#ifndef APP_DOS_WINDOW_H
#define APP_DOS_WINDOW_H

#include "app_checks.h"
#include "app_dos_view.h"

__declspec(dllimport) void *__stdcall FindWindowExA(void *hWndParent, void *hWndChildAfter,
                                                    const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, long lpRect[4]);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, long lpRect[4]);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, long lpPoint[2]);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define WS_EX_TOPMOST 0x00000008UL
#define WS_HSCROLL 0x00100000UL
#define WS_VSCROLL 0x00200000UL
#define WM_CLOSE 0x0010U
#define VK_RETURN 0x0D
#define VK_MENU 0x12

/* A picture of 320 by 200, each pixel two by two; a window with none has room for as much. */
#define PICTURE_WIDTH 640
#define PICTURE_HEIGHT 400

/* The window of the picture, the part of it that has the picture, and where that begins. */
static void *view;
static void *pane;
static long origin[2];
/* How much of the picture that part shows. */
static long seen[4];

static inline void alt_enter(void)
{
    CALL(keybd_event(VK_MENU, 0x38, 0, 0));
    key(VK_RETURN, 0x1C);
    CALL(keybd_event(VK_MENU, 0x38, KEYEVENTF_KEYUP, 0));
}

static inline int same_place(const long one[4], const long other[4])
{
    return one[0] == other[0] && one[1] == other[1] && one[2] == other[2] && one[3] == other[3];
}

/* Whether the part with the picture has its size, and a bar for just what it does not show. */
static inline int laid_out(void)
{
    unsigned long style;

    CALL(style = (unsigned long) GetWindowLongA(pane, GWL_STYLE));

    return seen[2] > 0 && seen[3] > 0 &&
           ((style & WS_HSCROLL) != 0) == (seen[2] < PICTURE_WIDTH) &&
           ((style & WS_VSCROLL) != 0) == (seen[3] < PICTURE_HEIGHT);
}

/* One look: a window with a frame, where its console's is, that one unseen. */
static inline int framed_now(void)
{
    void *console;
    long place[4] = {0, 0, 0, 0};
    long console_place[4] = {1, 1, 1, 1};
    unsigned long style;
    unsigned long extra;
    int shown;
    int console_shown;

    CALL(view = FindWindowA("DosView", 0));
    CALL(pane = FindWindowExA(view, 0, "DosPicture", 0));
    if (view == 0 || pane == 0) {
        return 0;
    }
    CALL(style = (unsigned long) GetWindowLongA(view, GWL_STYLE));
    CALL(extra = (unsigned long) GetWindowLongA(view, GWL_EXSTYLE));
    CALL(shown = IsWindowVisible(pane));
    CALL(console = FindWindowA("tty", 0));
    CALL(console_shown = IsWindowVisible(console));
    CALL(GetWindowRect(view, place));
    CALL(GetWindowRect(console, console_place));
    origin[0] = 0;
    origin[1] = 0;
    CALL(ClientToScreen(pane, origin));
    CALL(GetClientRect(pane, seen));

    return (style & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW && (extra & WS_EX_TOPMOST) == 0 &&
           shown && !console_shown && same_place(place, console_place) && laid_out();
}

/*
 * Whether the picture gets to be in such a window, which has its frame, its
 * place and what is in it one after the other.
 */
static inline int framed(void)
{
    int ready = 0;

    for (unsigned long tries = 0; tries < TRIES && !ready; tries++) {
        rest();
        ready = framed_now();
    }

    return ready;
}

#endif /* APP_DOS_WINDOW_H */
