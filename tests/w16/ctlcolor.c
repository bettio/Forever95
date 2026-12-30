/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a control asks its parent for its colours as: its class, whatever its
 * style or state; and a combo box, which asks for itself alone, until a
 * window procedure over its own hands on what its parts ask.
 */
#include "kit.h"

const char w16_name[] = "W16CTLCO";

/* As many questions as one drawing asks here. */
#define HEARD 12

static int seen;
static int kinds[HEARD];
static HWND from[HEARD];
static BOOL listening;
static WNDPROC was;

LRESULT FAR PASCAL __export W16ColorParent(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CTLCOLOR && listening && seen < HEARD) {
        from[seen] = (HWND) LOWORD(lp);
        kinds[seen++] = HIWORD(lp);
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

/* A combo box's own procedure, but that its parts' questions go to its parent. */
LRESULT FAR PASCAL __export W16ColorHandsOn(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CTLCOLOR) {
        return SendMessage(GetParent(hwnd), msg, wp, lp);
    }

    return CallWindowProc((FARPROC) was, hwnd, msg, wp, lp);
}

static void tell(const char *tag, const char *name, HWND hwnd)
{
    char class_name[20];
    int index;

    listening = FALSE;
    w16_line(tag);
    w16_text("name", name);
    w16_dec("asked", seen);
    for (index = 0; index < seen && index < 5; index++) {
        class_name[0] = 0;
        GetClassName(from[index], class_name, sizeof(class_name));
        w16_dec(from[index] == hwnd ? "own" : class_name, kinds[index]);
    }
    w16_flush();
}

static void drawn(HWND hwnd)
{
    seen = 0;
    listening = TRUE;
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static HWND made(HWND parent, const char *class_name, DWORD style)
{
    HWND hwnd = CreateWindow(class_name, "Text", WS_CHILD | WS_VISIBLE | style, 10, 10, 150, 90,
                             parent, 5, (HINSTANCE) w16_init[5], NULL);

    UpdateWindow(hwnd);

    return hwnd;
}

static void combo(HWND parent, const char *name, DWORD style, BOOL hands_on)
{
    HWND hwnd = made(parent, "COMBOBOX", style);

    SendMessage(hwnd, CB_ADDSTRING, 0, (LPARAM) (LPSTR) "Item");
    if (hands_on) {
        was = (WNDPROC) SetWindowLong(hwnd, GWL_WNDPROC, (LONG) W16ColorHandsOn);
    }
    drawn(hwnd);
    tell("combo", name, hwnd);
    seen = 0;
    listening = TRUE;
    SendMessage(hwnd, CB_SHOWDROPDOWN, TRUE, 0L);
    tell("dropped", name, hwnd);
    SendMessage(hwnd, CB_SHOWDROPDOWN, FALSE, 0L);
    DestroyWindow(hwnd);
}

int w16_main(void)
{
    static const struct
    {
        const char *name;
        const char *class_name;
        DWORD style;
    } controls[] = {
        {"push", "BUTTON", BS_PUSHBUTTON},
        {"check", "BUTTON", BS_AUTOCHECKBOX},
        {"radio", "BUTTON", BS_RADIOBUTTON},
        {"group", "BUTTON", BS_GROUPBOX},
        {"check_off", "BUTTON", BS_CHECKBOX | WS_DISABLED},
        {"static", "STATIC", SS_LEFT},
        {"static_off", "STATIC", SS_LEFT | WS_DISABLED},
        {"edit", "EDIT", ES_LEFT},
        {"edit_off", "EDIT", ES_LEFT | WS_DISABLED},
        {"edit_read", "EDIT", ES_LEFT | ES_READONLY},
        {"lines_read", "EDIT", ES_LEFT | ES_MULTILINE | ES_READONLY},
        {"list", "LISTBOX", LBS_NOTIFY},
        {"scroll", "SCROLLBAR", SBS_VERT},
    };
    WNDCLASS wc = {0};
    HWND parent;
    int index;

    wc.lpfnWndProc = W16ColorParent;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = "W16Color";
    RegisterClass(&wc);
    parent = CreateWindow("W16Color", "", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL,
                          wc.hInstance, NULL);
    UpdateWindow(parent);
    for (index = 0; index < sizeof(controls) / sizeof(controls[0]); index++) {
        HWND hwnd = made(parent, controls[index].class_name, controls[index].style);

        drawn(hwnd);
        tell("control", controls[index].name, hwnd);
        DestroyWindow(hwnd);
    }
    combo(parent, "drop", CBS_DROPDOWN, FALSE);
    combo(parent, "drop_list", CBS_DROPDOWNLIST, FALSE);
    combo(parent, "simple", CBS_SIMPLE, FALSE);
    combo(parent, "handed_on", CBS_DROPDOWN, TRUE);
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
