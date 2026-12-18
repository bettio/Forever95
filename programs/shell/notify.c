/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What the tray answers to SHELL32's Shell_NotifyIconA and SHAppBarMessage,
 * which reach it as WM_COPYDATA (ADR-217), as Explorer's tray answered run
 * 9's Q85TRAY (85T:18-60). The icons are kept by window and id; drawing them
 * in the notification area waits for a program that shows one (PROVISIONAL).
 */

#include "shell.h"

#define KIND_APPBAR 0UL
#define KIND_NOTIFY 1UL
#define NOTIFY_SIGNATURE 0x34753423UL

#define NIM_ADD 0UL
#define NIM_MODIFY 1UL
#define NIM_DELETE 2UL

#define ABM_NEW 0UL
#define ABM_REMOVE 1UL
#define ABM_QUERYPOS 2UL
#define ABM_SETPOS 3UL
#define ABM_GETSTATE 4UL
#define ABM_GETTASKBARPOS 5UL
#define ABM_ACTIVATE 6UL
#define ABM_GETAUTOHIDEBAR 7UL
#define ABM_WINDOWPOSCHANGED 9UL
#define ABS_ALWAYSONTOP 2UL

#define ICONS_MAX 16
#define BARS_MAX 8

typedef struct
{
    HWND window;
    UINT id;
} NotifyIcon;

static NotifyIcon icons[ICONS_MAX];
static int icon_count;
static HWND bars[BARS_MAX];
static RECT bar_places[BARS_MAX];

static int icon_of(HWND window, UINT id)
{
    for (int index = 0; index < icon_count; index++) {
        if (icons[index].window == window && icons[index].id == id) {
            return index;
        }
    }

    return -1;
}

/* NIM_ADD 1 for a new id, 0 for one there or a cbSize of 0; MODIFY and DELETE 1 for a known id. */
static LRESULT notify_icon(const DWORD *words)
{
    DWORD message = words[1];
    DWORD size = words[2];
    HWND window = (HWND) words[3];
    UINT id = (UINT) words[4];
    int index = icon_of(window, id);

    if (message == NIM_ADD) {
        if (size == 0 || index >= 0 || icon_count >= ICONS_MAX) {
            return 0;
        }
        icons[icon_count].window = window;
        icons[icon_count].id = id;
        icon_count++;
        shell_tray_icons_changed(icon_count);
        return 1;
    }
    if (message == NIM_MODIFY) {
        return index >= 0 ? 1 : 0;
    }
    if (message == NIM_DELETE) {
        if (index < 0) {
            return 0;
        }
        icons[index] = icons[icon_count - 1];
        icon_count--;
        shell_tray_icons_changed(icon_count);
        return 1;
    }

    return 0;
}

static int bar_of(HWND window)
{
    for (int index = 0; index < BARS_MAX; index++) {
        if (bars[index] == window && window != 0) {
            return index;
        }
    }

    return -1;
}

/* The work area: the screen above the taskbar, less what the application bars took. */
void shell_work_area_place(void)
{
    RECT work = {0, 0, shell_screen_width(), shell_bar_top()};

    for (int index = 0; index < BARS_MAX; index++) {
        const RECT *place = &bar_places[index];

        if (bars[index] == 0 || place->right <= place->left) {
            continue;
        }
        if (place->left > work.left && place->right >= work.right) {
            work.right = place->left;
        } else if (place->right < work.right && place->left <= work.left) {
            work.left = place->right;
        } else if (place->top > work.top && place->bottom >= work.bottom) {
            work.bottom = place->top;
        } else if (place->bottom < work.bottom && place->top <= work.top) {
            work.top = place->bottom;
        }
    }
    SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0);
    shell_desktop_fit(&work);
}

/*
 * The request cut at the taskbar (85T: 620,0,640,480 came back 620,0,640,452).
 * Other bars are not stood aside for (PROVISIONAL).
 */
static void cut_at_taskbar(RECT *rect)
{
    if (rect->bottom > shell_bar_top()) {
        rect->bottom = shell_bar_top();
    }
}

static LRESULT appbar(const DWORD *words)
{
    HWND window = (HWND) words[1];
    DWORD message = words[9];
    RECT *shared = (RECT *) words[10];
    int index = bar_of(window);

    switch (message) {
    case ABM_NEW:
        if (index >= 0) {
            return 0;
        }
        for (int free = 0; free < BARS_MAX && index < 0; free++) {
            if (bars[free] == 0) {
                index = free;
            }
        }
        if (index < 0) {
            return 0;
        }
        bars[index] = window;
        bar_places[index].left = 0;
        bar_places[index].top = 0;
        bar_places[index].right = 0;
        bar_places[index].bottom = 0;
        return 1;
    case ABM_REMOVE:
        if (index >= 0) {
            bars[index] = 0;
            shell_work_area_place();
        }
        return 1;
    case ABM_QUERYPOS:
    case ABM_SETPOS:
        if (shared == 0) {
            return 0;
        }
        cut_at_taskbar(shared);
        if (message == ABM_SETPOS && index >= 0) {
            bar_places[index] = *shared;
            shell_work_area_place();
        }
        return 1;
    case ABM_GETSTATE:
        return ABS_ALWAYSONTOP;
    case ABM_GETTASKBARPOS:
        if (shared == 0) {
            return 0;
        }
        shared->left = -2;
        shared->top = shell_bar_top();
        shared->right = shell_screen_width() + 2;
        shared->bottom = shell_screen_height() + 2;
        return 1;
    case ABM_ACTIVATE:
    case ABM_WINDOWPOSCHANGED:
        return 1;
    case ABM_GETAUTOHIDEBAR:
    default:
        return 0;
    }
}

LRESULT shell_tray_copydata(const COPYDATASTRUCT *copy)
{
    const DWORD *words = (const DWORD *) copy->lpData;

    if (copy->dwData == KIND_NOTIFY && copy->cbData >= 96 && words[0] == NOTIFY_SIGNATURE) {
        return notify_icon(words);
    }
    if (copy->dwData == KIND_APPBAR && copy->cbData >= 44) {
        return appbar(words);
    }

    return 0;
}
