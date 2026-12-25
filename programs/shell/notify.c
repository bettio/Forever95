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
 * which reach it as WM_COPYDATA (ADR-217), as Explorer's tray answered run 9's
 * Q85TRAY (85T:18-60); and the notification area's icons, kept by window and
 * id, drawn, and their programs told of the pointer over them (ADR-675), as
 * run 11's Q95ICON (95I) saw.
 */

#include "shell.h"

#define KIND_APPBAR 0UL
#define KIND_NOTIFY 1UL
#define NOTIFY_SIGNATURE 0x34753423UL

#define NIM_ADD 0UL
#define NIM_MODIFY 1UL
#define NIM_DELETE 2UL
#define NIF_MESSAGE 1UL
#define NIF_ICON 2UL
#define NIF_TIP 4UL
/* The request's words: its message, then the program's NOTIFYICONDATAA. */
#define WORD_MESSAGE 1
#define WORD_SIZE 2
#define WORD_WINDOW 3
#define WORD_ID 4
#define WORD_FLAGS 5
#define WORD_CALLBACK 6
#define WORD_ICON 7
#define WORD_TIP 8
#define NOTIFY_DATA_SIZE 88UL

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

#define WM_MOUSEFIRST_ID 0x0200U
#define WM_RBUTTONUP_ID 0x0205U
#define WM_MOUSELAST_ID 0x0209U

/* The first icon's corner in the area's client, and an icon's place: a pixel more than it (95I). */
#define ICON_X 2
#define ICON_Y 2
#define ICON_SIZE 16
#define ICON_PLACE 17

#define ICONS_MORE 8
#define BARS_MAX 8

typedef struct
{
    HWND window;
    UINT id;
    /* What its window is told of the pointer with, 0 for nothing. */
    UINT callback;
    /* A copy of the program's, 0 for none. */
    HICON picture;
    char tip[64];
} NotifyIcon;

/* In the order they were added, which is their order from the left. */
static NotifyIcon *icons;
static int icon_count;
static int icon_room;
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

/*
 * What a request gives an icon, as its flags say. FALSE, with nothing
 * changed, for a picture that is no icon.
 */
static BOOL take_request(NotifyIcon *icon, const DWORD *words)
{
    DWORD flags = words[WORD_FLAGS];

    if ((flags & NIF_ICON) != 0) {
        HICON given = (HICON) words[WORD_ICON];
        HICON copy = 0;

        if (given != 0) {
            copy = (HICON) CopyImage(given, IMAGE_ICON, ICON_SIZE, ICON_SIZE, 0);
            if (copy == 0) {
                return FALSE;
            }
        }
        if (icon->picture != 0) {
            DestroyIcon(icon->picture);
        }
        icon->picture = copy;
    }
    if ((flags & NIF_MESSAGE) != 0) {
        icon->callback = words[WORD_CALLBACK];
    }
    if ((flags & NIF_TIP) != 0) {
        lstrcpynA(icon->tip, (const char *) &words[WORD_TIP], sizeof(icon->tip));
    }

    return TRUE;
}

/* Room for one icon more, FALSE where there is no memory for it. */
static BOOL grow_icons(void)
{
    DWORD size = (DWORD) (icon_room + ICONS_MORE) * sizeof(NotifyIcon);
    NotifyIcon *larger;

    if (icon_count < icon_room) {
        return TRUE;
    }
    larger = icons == 0 ? HeapAlloc(GetProcessHeap(), 0, size)
                        : HeapReAlloc(GetProcessHeap(), 0, icons, size);
    if (larger == 0) {
        return FALSE;
    }
    icons = larger;
    icon_room += ICONS_MORE;

    return TRUE;
}

static BOOL add_icon(HWND window, UINT id, const DWORD *words)
{
    NotifyIcon icon = {window, id, 0, 0, ""};

    if (!grow_icons() || !take_request(&icon, words)) {
        return FALSE;
    }
    icons[icon_count] = icon;
    icon_count++;
    shell_tray_icons_changed();

    return TRUE;
}

/* The icons after it go one place to the left (95I, d2). */
static void remove_icon(int index)
{
    if (icons[index].picture != 0) {
        DestroyIcon(icons[index].picture);
    }
    icon_count--;
    for (int next = index; next < icon_count; next++) {
        icons[next] = icons[next + 1];
    }
    shell_tray_icons_changed();
}

/*
 * NIM_ADD answers 1 for a new id, NIM_MODIFY and NIM_DELETE for a known one;
 * each 0 otherwise, and for data shorter than Windows 95's (Q85TRAY, ni) or a
 * picture that is no icon (PROVISIONAL).
 */
static LRESULT notify_icon(const DWORD *words)
{
    HWND window = (HWND) words[WORD_WINDOW];
    UINT id = (UINT) words[WORD_ID];
    int index = icon_of(window, id);

    if (words[WORD_SIZE] < NOTIFY_DATA_SIZE) {
        return 0;
    }
    if (words[WORD_MESSAGE] == NIM_ADD) {
        return index < 0 && add_icon(window, id, words) ? 1 : 0;
    }
    if (index < 0) {
        return 0;
    }
    if (words[WORD_MESSAGE] == NIM_MODIFY) {
        if (!take_request(&icons[index], words)) {
            return 0;
        }
        shell_tray_icons_changed();
        return 1;
    }
    if (words[WORD_MESSAGE] == NIM_DELETE) {
        remove_icon(index);
        return 1;
    }

    return 0;
}

/* How much the icons widen the area: 18 pixels for the first, 17 for each after it (95I). */
int shell_notify_icons_width(void)
{
    return icon_count > 0 ? icon_count * ICON_PLACE + 1 : 0;
}

/* The icon whose place a point of the area's client is in, or -1 (PROVISIONAL). */
int shell_notify_icon_at(int x, int y)
{
    int index;

    if (x < ICON_X || y < ICON_Y || y >= ICON_Y + ICON_PLACE) {
        return -1;
    }
    index = (x - ICON_X) / ICON_PLACE;

    return index < icon_count ? index : -1;
}

const char *shell_notify_tip(int index)
{
    return icons[index].tip;
}

/*
 * A mouse message over an icon goes to its window as the icon's own, with its
 * id and the mouse message (95I). An icon whose window is gone goes away then
 * (PROVISIONAL). Whether an icon took it.
 */
static BOOL tell_icon(UINT message, LPARAM lparam)
{
    int index = shell_notify_icon_at((short) LOWORD(lparam), (short) HIWORD(lparam));

    if (index < 0 || icons[index].callback == 0) {
        return FALSE;
    }
    if (IsWindow(icons[index].window)) {
        SendNotifyMessageA(icons[index].window, icons[index].callback, (WPARAM) icons[index].id,
                           (LPARAM) message);
    } else {
        remove_icon(index);
    }

    return TRUE;
}

static void draw_icons(HWND area)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(area, &paint);

    for (int index = 0; index < icon_count; index++) {
        if (icons[index].picture != 0) {
            DrawIconEx(dc, ICON_X + index * ICON_PLACE, ICON_Y, icons[index].picture, ICON_SIZE,
                       ICON_SIZE, 0, 0, DI_NORMAL);
        }
    }
    EndPaint(area, &paint);
}

LRESULT WINAPI shell_notify_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        draw_icons(hwnd);
        return 0;
    }
    /* A right click on an icon asks its program for a menu, never the bar. */
    if (message >= WM_MOUSEFIRST_ID && message <= WM_MOUSELAST_ID && tell_icon(message, lparam) &&
        message == WM_RBUTTONUP_ID) {
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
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
