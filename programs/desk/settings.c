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
 * The Settings page (ADR-408), as V1 traced Windows 95's (SHOTSDP DP04):
 * - Color palette: True Color alone, the depth programs see;
 * - Desktop area: a trackbar over EnumDisplaySettingsA's sizes, smallest
 *   first, "W by H pixels" under it, the screen's own size at the start;
 * - Font size, Show settings icon and Advanced Properties grayed (not built:
 *   PROVISIONAL); the Cirrus driver's Screen area group is not there;
 * - Apply with another size, as Windows 95 asked (V1's hand flow): a box
 *   that the screen will change, OK or Cancel; the change; a box asking
 *   whether to keep it, No its default, which says No by itself after 15
 *   seconds and says so; kept, ChangeDisplaySettingsA again with
 *   CDS_UPDATEREGISTRY; not kept, the old size back and the page with it.
 */

#include "desk.h"

#define WM_HSCROLL 0x0114U
#define TBM_GETPOS 0x0400U
#define TBM_SETPOS (0x0400U + 5)
#define TBM_SETRANGE (0x0400U + 6)
#define TBM_SETPAGESIZE (0x0400U + 21)
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define DEVMODE_BYTES 148
#define CDS_UPDATEREGISTRY 0x00000001UL
#define DISP_CHANGE_SUCCESSFUL 0L
#define ID_FONT_SIZE 1209
#define IDNO 7
#define KEEP_TIMER 1
#define ID_KEEP_ICON 1302
#define IDI_QUESTION_ID 32514
#define KEEP_MILLISECONDS 15000U
#define KEEP_TIMED_OUT 100
#define MB_ICONINFORMATION 0x00000040UL
#define SIZES 32
#define TEXT_SIZE 256

__declspec(dllimport) BOOL WINAPI EnumDisplaySettingsA(const char *lpszDeviceName, DWORD iModeNum,
                                                       void *lpDevMode);
__declspec(dllimport) LONG WINAPI ChangeDisplaySettingsA(void *lpDevMode, DWORD dwFlags);

typedef struct
{
    int count;
    int current;
    DWORD widths[SIZES];
    DWORD heights[SIZES];
} Sizes;

static Sizes *sizes_of(HWND page)
{
    return (Sizes *) GetWindowLongA(page, 8);
}

static DWORD read32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/* Every size the display lists, each once, in its order: smallest first. */
static void read_sizes(Sizes *sizes)
{
    BYTE mode[DEVMODE_BYTES];
    DWORD width = (DWORD) GetSystemMetrics(SM_CXSCREEN);
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);

    sizes->count = 0;
    sizes->current = 0;
    for (DWORD index = 0; sizes->count < SIZES; index++) {
        BOOL seen = FALSE;
        DWORD w;
        DWORD h;

        if (!EnumDisplaySettingsA(0, index, mode)) {
            break;
        }
        w = read32(mode + 108);
        h = read32(mode + 112);
        for (int before = 0; before < sizes->count; before++) {
            seen = seen || (sizes->widths[before] == w && sizes->heights[before] == h);
        }
        if (seen) {
            continue;
        }
        if (w == width && h == height) {
            sizes->current = sizes->count;
        }
        sizes->widths[sizes->count] = w;
        sizes->heights[sizes->count] = h;
        sizes->count++;
    }
    if (sizes->count == 0) {
        sizes->widths[0] = width;
        sizes->heights[0] = height;
        sizes->count = 1;
    }
}

static void say_size(HWND page, const Sizes *sizes, int index)
{
    char format[64];
    char text[64];

    LoadStringA(desk_instance, DESK_STRING_PIXELS, format, sizeof(format));
    wsprintfA(text, format, sizes->widths[index], sizes->heights[index]);
    SetDlgItemTextA(page, ID_AREA_TEXT, text);
}

static BOOL change_to(DWORD width, DWORD height, DWORD flags)
{
    BYTE mode[DEVMODE_BYTES];

    for (int at = 0; at < DEVMODE_BYTES; at++) {
        mode[at] = 0;
    }
    mode[36] = DEVMODE_BYTES;
    *(DWORD *) (mode + 40) = DM_PELSWIDTH | DM_PELSHEIGHT;
    *(DWORD *) (mode + 108) = width;
    *(DWORD *) (mode + 112) = height;

    return ChangeDisplaySettingsA(mode, flags) == DISP_CHANGE_SUCCESSFUL;
}

/* The box asking whether to keep the new size: No its default, and its answer after 15 seconds. */
static BOOL WINAPI keep_box(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;
    switch (message) {
    case WM_INITDIALOG:
        SendMessageA(GetDlgItem(box, ID_KEEP_ICON), STM_SETICON,
                     (WPARAM) LoadIconA(0, (const char *) (DWORD) IDI_QUESTION_ID), 0);
        SetTimer(box, KEEP_TIMER, KEEP_MILLISECONDS, 0);
        SetFocus(GetDlgItem(box, IDNO));
        return FALSE;
    case WM_TIMER:
        KillTimer(box, KEEP_TIMER);
        EndDialog(box, KEEP_TIMED_OUT);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) == IDYES || LOWORD(wparam) == IDNO || LOWORD(wparam) == IDCANCEL) {
            KillTimer(box, KEEP_TIMER);
            EndDialog(box, LOWORD(wparam) == IDYES ? IDYES : IDNO);
            return TRUE;
        }
        return FALSE;
    }

    return FALSE;
}

static void say(HWND page, int string, DWORD style)
{
    char text[TEXT_SIZE];
    char title[64];

    LoadStringA(desk_instance, string, text, sizeof(text));
    GetWindowTextA(GetParent(page), title, sizeof(title));
    MessageBoxA(page, text, title, style);
}

/* One of six steps of the hue circle at @p at of @p span, full and bright: red to red again. */
static COLORREF hue_at(int at, int span)
{
    int sixths = span > 0 ? (at * 6 * 255) / span : 0;
    int part = sixths % 255;
    int r = 0;
    int g = 0;
    int b = 0;

    switch (sixths / 255) {
    case 0:
        r = 255, g = part;
        break;
    case 1:
        r = 255 - part, g = 255;
        break;
    case 2:
        g = 255, b = part;
        break;
    case 3:
        g = 255 - part, b = 255;
        break;
    case 4:
        r = part, b = 255;
        break;
    default:
        r = 255, b = 255 - part;
        break;
    }

    return RGB(r, g, b);
}

/*
 * The strip under the colour palette's list: True Color's colours as a hue
 * circle of my own, where Windows 95 shows a strip for each palette (DP04).
 */
static void draw_strip(const DRAWITEMSTRUCT *item)
{
    int width = item->rcItem.right - item->rcItem.left;

    for (int x = 0; x < width; x++) {
        RECT column = {item->rcItem.left + x, item->rcItem.top, item->rcItem.left + x + 1,
                       item->rcItem.bottom};
        HBRUSH brush = CreateSolidBrush(hue_at(x, width));

        FillRect(item->hDC, &column, brush);
        DeleteObject(brush);
    }
}

/* Apply: another size asked for, changed, and kept only when the person says so. */
static LONG apply(HWND page, Sizes *sizes)
{
    int chosen = (int) SendMessageA(GetDlgItem(page, ID_AREA), TBM_GETPOS, 0, 0);
    int was = sizes->current;
    char text[TEXT_SIZE];
    char title[64];
    int kept;
    int length;

    if (chosen == was || chosen < 0 || chosen >= sizes->count) {
        return PSNRET_NOERROR;
    }
    /* Its two parts, a blank between them unless the first ends in one. */
    length = LoadStringA(desk_instance, DESK_STRING_ADJUST, text, sizeof(text) - 1);
    if (length > 0 && text[length - 1] != ' ') {
        text[length++] = ' ';
    }
    LoadStringA(desk_instance, DESK_STRING_ADJUST_MORE, text + length, sizeof(text) - length);
    GetWindowTextA(GetParent(page), title, sizeof(title));
    if (MessageBoxA(page, text, title, MB_OKCANCEL | MB_ICONINFORMATION) == IDCANCEL) {
        return PSNRET_INVALID_NOCHANGEPAGE;
    }
    if (!change_to(sizes->widths[chosen], sizes->heights[chosen], 0)) {
        say(page, DESK_STRING_FAILED, MB_ICONEXCLAMATION);
        return PSNRET_INVALID_NOCHANGEPAGE;
    }
    kept = (int) DialogBoxParamA(desk_instance, (const char *) (DWORD) DESK_BOX_KEEP, page,
                                 (DLGPROC) keep_box, 0);
    if (kept == IDYES) {
        change_to(sizes->widths[chosen], sizes->heights[chosen], CDS_UPDATEREGISTRY);
        sizes->current = chosen;
        SendMessageA(GetParent(page), PSM_UNCHANGED, (WPARAM) page, 0);
        return PSNRET_NOERROR;
    }
    change_to(sizes->widths[was], sizes->heights[was], 0);
    if (kept == KEEP_TIMED_OUT) {
        say(page, DESK_STRING_RESTORED, MB_ICONINFORMATION);
    }
    SendMessageA(GetDlgItem(page, ID_AREA), TBM_SETPOS, TRUE, was);
    say_size(page, sizes, was);
    SendMessageA(GetParent(page), PSM_UNCHANGED, (WPARAM) page, 0);

    return PSNRET_INVALID_NOCHANGEPAGE;
}

BOOL WINAPI desk_settings_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    Sizes *sizes = sizes_of(page);

    switch (message) {
    case WM_INITDIALOG: {
        char text[64];
        HWND area = GetDlgItem(page, ID_AREA);

        sizes = (Sizes *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Sizes));
        if (sizes == 0) {
            return TRUE;
        }
        SetWindowLongA(page, 8, (LONG) sizes);
        read_sizes(sizes);
        SendMessageA(area, TBM_SETRANGE, FALSE, (LPARAM) ((DWORD) (sizes->count - 1) << 16));
        SendMessageA(area, TBM_SETPAGESIZE, 0, 0);
        SendMessageA(area, TBM_SETPOS, TRUE, sizes->current);
        say_size(page, sizes, sizes->current);
        LoadStringA(desk_instance, DESK_STRING_COLOURS, text, sizeof(text));
        SendMessageA(GetDlgItem(page, ID_COLOURS), CB_ADDSTRING, 0, (LPARAM) text);
        SendMessageA(GetDlgItem(page, ID_COLOURS), CB_SETCURSEL, 0, 0);
        SendMessageA(GetDlgItem(page, ID_FONT_SIZE), CB_ADDSTRING, 0, (LPARAM) "Small Fonts");
        SendMessageA(GetDlgItem(page, ID_FONT_SIZE), CB_SETCURSEL, 0, 0);
        return TRUE;
    }
    case WM_HSCROLL:
        if (sizes != 0 && (HWND) lparam == GetDlgItem(page, ID_AREA)) {
            int chosen = (int) SendMessageA((HWND) lparam, TBM_GETPOS, 0, 0);

            if (chosen >= 0 && chosen < sizes->count) {
                say_size(page, sizes, chosen);
            }
            SendMessageA(GetParent(page), chosen != sizes->current ? PSM_CHANGED : PSM_UNCHANGED,
                         (WPARAM) page, 0);
        }
        return TRUE;
    case WM_DRAWITEM:
        if (wparam == ID_STRIP) {
            draw_strip((const DRAWITEMSTRUCT *) lparam);
            return TRUE;
        }
        return FALSE;
    case WM_NOTIFY:
        if (sizes != 0 && ((const NMHDR *) lparam)->code == PSN_APPLY) {
            SetWindowLongA(page, DWL_MSGRESULT, apply(page, sizes));
            return TRUE;
        }
        return FALSE;
    case WM_DESTROY:
        if (sizes != 0) {
            HeapFree(GetProcessHeap(), 0, sizes);
            SetWindowLongA(page, 8, 0);
        }
        return FALSE;
    }
    (void) wparam;

    return FALSE;
}
