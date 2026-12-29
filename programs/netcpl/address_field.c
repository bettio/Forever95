/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "netcpl.h"

#define PARTS 4
#define DIGITS 3
#define PART_MOST 255U
#define PART_STYLE (WS_CHILD | WS_VISIBLE | ES_CENTER)
/* Between the frame and the numbers, and for a dot. */
#define EDGE 2
#define DOT 5

/* The edit control's own procedure, below ours. */
static WNDPROC edit_procedure;

/* The part that a full number before it led to, until something is typed or clicked. */
static HWND led_to;

static HWND part_of(HWND field, int part)
{
    return GetDlgItem(field, GetWindowLongA(field, GWL_ID) * 10 + 1 + part);
}

static int number_of(HWND part)
{
    char text[DIGITS + 1];
    int number = 0;

    if (GetWindowTextA(part, text, sizeof(text)) == 0) {
        return -1;
    }
    for (const char *at = text; *at != '\0'; at++) {
        number = number * 10 + (*at - '0');
    }

    return number;
}

void address_field_set(HWND field, DWORD address)
{
    char text[DIGITS + 1];

    for (int part = 0; part < PARTS; part++) {
        wsprintfA(text, "%u", address >> (24 - 8 * part) & 0xFFU);
        SetWindowTextA(part_of(field, part), address != 0 ? text : "");
    }
}

BOOL address_field_get(HWND field, DWORD *address)
{
    DWORD value = 0;

    for (int part = 0; part < PARTS; part++) {
        int number = number_of(part_of(field, part));

        if (number < 0) {
            return FALSE;
        }
        value = value << 8 | ((DWORD) number & 0xFFU);
    }
    *address = value;

    return TRUE;
}

/* The focus, and all of its number selected: what is typed next takes its place. */
static void enter(HWND part)
{
    led_to = 0;
    SetFocus(part);
    SendMessageA(part, EM_SETSEL, 0, -1);
}

/* The part @p step from this one, which has the focus then; 0 when there is none. */
static HWND go_to(HWND from, int step)
{
    HWND field = GetParent(from);
    HWND part = GetDlgItem(field, GetWindowLongA(from, GWL_ID) + step);

    if (part != 0) {
        enter(part);
    }

    return part;
}

/* Whether one more digit goes in, or takes the place of some. */
static BOOL has_room(HWND part)
{
    DWORD selected = (DWORD) SendMessageA(part, EM_GETSEL, 0, 0);

    return GetWindowTextLengthA(part) < DIGITS || LOWORD(selected) != HIWORD(selected);
}

/*
 * Digits alone go in, and the third leads to the next number, as a dot does. A
 * dot typed behind a number that was full has been answered then: it does not
 * lead one further. A click that brings the focus selects the number, and the
 * next sets the caret in it (PROVISIONAL: what Windows 95's own field does with
 * either).
 */
static LRESULT WINAPI part_procedure(HWND part, UINT message, WPARAM first, LPARAM second)
{
    LRESULT result;
    BOOL room;

    switch (message) {
    case WM_LBUTTONDOWN:
        if (GetFocus() != part) {
            enter(part);
            return 0;
        }
        break;
    case WM_CHAR:
        if (first == '.' || first == ' ') {
            if (part != led_to && GetWindowTextLengthA(part) != 0) {
                go_to(part, 1);
            }
            led_to = 0;
            return 0;
        }
        led_to = 0;
        if (first == '\b' && GetWindowTextLengthA(part) == 0) {
            go_to(part, -1);
            return 0;
        }
        if (first >= ' ' && (first < '0' || first > '9')) {
            return 0;
        }
        room = has_room(part);
        result = CallWindowProcA(edit_procedure, part, message, first, second);
        if (first >= '0' && room && GetWindowTextLengthA(part) == DIGITS) {
            led_to = go_to(part, 1);
        }
        return result;
    case WM_KILLFOCUS:
        if (number_of(part) > (int) PART_MOST) {
            SetWindowTextA(part, "255");
        }
        break;
    }

    return CallWindowProcA(edit_procedure, part, message, first, second);
}

static void create_parts(HWND field)
{
    LONG id = GetWindowLongA(field, GWL_ID);
    RECT inside;

    GetClientRect(field, &inside);
    for (int part = 0; part < PARTS; part++) {
        LONG width = inside.right - 2 * EDGE;
        LONG left = EDGE + width * part / PARTS;
        LONG right = EDGE + width * (part + 1) / PARTS - (part + 1 < PARTS ? DOT : 0);
        HWND window =
            CreateWindowExA(0, "EDIT", "", PART_STYLE, left, EDGE + 1, right - left,
                            inside.bottom - 2 * EDGE - 1, field, (HMENU) (id * 10 + 1 + part),
                            netcpl_instance, 0);

        SendMessageA(window, EM_LIMITTEXT, DIGITS, 0);
        edit_procedure = (WNDPROC) SetWindowLongA(window, GWL_WNDPROC, (LONG) part_procedure);
    }
}

static LONG inside_width(HWND field)
{
    RECT inside;

    GetClientRect(field, &inside);

    return inside.right;
}

/* A black frame, as Windows 95's has, and the dots between the numbers. */
static void paint(HWND field)
{
    BOOL enabled = IsWindowEnabled(field);
    PAINTSTRUCT paint;
    RECT inside;
    HDC dc = BeginPaint(field, &paint);
    HGDIOBJ font = (HGDIOBJ) SendMessageA(field, WM_GETFONT, 0, 0);

    GetClientRect(field, &inside);
    FrameRect(dc, &inside, GetStockObject(BLACK_BRUSH));
    InflateRect(&inside, -1, -1);
    FillRect(dc, &inside, GetSysColorBrush(enabled ? COLOR_WINDOW : COLOR_3DFACE));
    if (font != 0) {
        SelectObject(dc, font);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
    for (int part = 1; part < PARTS; part++) {
        RECT dot;

        GetWindowRect(part_of(field, part), &dot);
        MapWindowPoints(0, field, (POINT *) &dot, 2);
        TextOutA(dc, dot.left - DOT + 1, dot.top, ".", 1);
    }
    EndPaint(field, &paint);
}

/* A click beside the numbers, on a dot most likely, is meant for the one that is nearest. */
static void clicked(HWND field, LONG x)
{
    LONG nearest = inside_width(field);
    int wanted = 0;

    for (int part = 0; part < PARTS; part++) {
        RECT rect;
        LONG away;

        GetWindowRect(part_of(field, part), &rect);
        MapWindowPoints(0, field, (POINT *) &rect, 2);
        away = x < rect.left ? rect.left - x : x - (rect.right - 1);
        if (away < nearest) {
            nearest = away;
            wanted = part;
        }
    }
    enter(part_of(field, wanted));
}

static LRESULT WINAPI field_procedure(HWND field, UINT message, WPARAM first, LPARAM second)
{
    switch (message) {
    case WM_LBUTTONDOWN:
        clicked(field, (SHORT) LOWORD(second));
        return 0;
    case WM_CREATE:
        create_parts(field);
        return 0;
    case WM_SETFONT:
        for (int part = 0; part < PARTS; part++) {
            SendMessageA(part_of(field, part), WM_SETFONT, first, second);
        }
        SetWindowLongA(field, 0, (LONG) first);
        return 0;
    case WM_GETFONT:
        return GetWindowLongA(field, 0);
    case WM_ENABLE:
        for (int part = 0; part < PARTS; part++) {
            EnableWindow(part_of(field, part), first != 0);
        }
        InvalidateRect(field, 0, FALSE);
        return 0;
    case WM_SETFOCUS:
        enter(part_of(field, 0));
        return 0;
    case WM_COMMAND:
        if (HIWORD(first) == EN_CHANGE) {
            SendMessageA(GetParent(field), WM_COMMAND,
                         MAKEWPARAM(GetWindowLongA(field, GWL_ID), EN_CHANGE), (LPARAM) field);
        }
        return 0;
    case WM_PAINT:
        paint(field);
        return 0;
    }

    return DefWindowProcA(field, message, first, second);
}

BOOL address_field_register(void)
{
    WNDCLASSA class = {.style = CS_GLOBALCLASS,
                       .lpfnWndProc = field_procedure,
                       .cbWndExtra = sizeof(LONG),
                       .hInstance = netcpl_instance,
                       .hCursor = LoadCursorA(0, IDC_ARROW),
                       .lpszClassName = "F95Address"};

    return RegisterClassA(&class) != 0;
}
