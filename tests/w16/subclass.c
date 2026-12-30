/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system's controls with a procedure of the program's put before their
 * own: each message with a buffer, a rectangle or a list of numbers reaches it
 * as it was sent, the very pointer too, and comes back filled.
 */
#include "kit.h"

const char w16_name[] = "W16SUBCL";

static WNDPROC own_proc;
static UINT asked;
static LPARAM given;
static int same;
static HWND asked_of;

LRESULT FAR PASCAL __export W16Before(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (hwnd == asked_of && msg == asked) {
        same += lp == given;
        asked_of = NULL;
    }

    return CallWindowProc((FARPROC) own_proc, hwnd, msg, wp, lp);
}

static HWND made(const char *control, DWORD style, HWND parent)
{
    HWND hwnd = CreateWindow(control, "", WS_CHILD | WS_VISIBLE | style, 10, 10, 120, 90, parent, 5,
                             (HINSTANCE) w16_init[5], NULL);

    own_proc = (WNDPROC) SetWindowLong(hwnd, GWL_WNDPROC, (LONG) W16Before);

    return hwnd;
}

static LRESULT sent(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    asked = msg;
    given = lp;
    asked_of = hwnd;
    same = 0;

    return SendMessage(hwnd, msg, wp, lp);
}

/* The answer, and whether the procedure saw the pointer that was given. */
static void told(const char *tag, LRESULT answer)
{
    w16_line(tag);
    w16_dec("answer", (int) answer);
    w16_dec("same", same);
}

/* Only that: EDIT itself answers no such message here yet. */
static void reached(const char *tag, LRESULT answer)
{
    (void) answer;
    w16_line(tag);
    w16_dec("same", same);
    w16_flush();
}

static void rect(const char *key, const RECT *r)
{
    w16_text("rect", key);
    w16_dec("w", r->right - r->left);
    w16_dec("h", r->bottom > r->top);
    w16_dec("x", r->left);
}

static void lists(HWND parent)
{
    static const int stops[] = {10, 40};
    HWND hwnd = made("LISTBOX", LBS_EXTENDEDSEL | LBS_USETABSTOPS, parent);
    char text[20];
    int chosen[4];
    RECT r;

    told("list_add", sent(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "apple"));
    w16_flush();
    SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "pear");
    SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "plum");
    lstrcpy(text, "none");
    told("list_text", sent(hwnd, LB_GETTEXT, 1, (LPARAM) (LPSTR) text));
    w16_text("text", text);
    w16_flush();
    told("list_find", sent(hwnd, LB_FINDSTRING, (WPARAM) -1, (LPARAM) (LPSTR) "PL"));
    w16_flush();
    told("list_rect", sent(hwnd, LB_GETITEMRECT, 1, (LPARAM) (LPRECT) &r));
    w16_dec("high", r.bottom - r.top == r.top);
    w16_flush();
    SendMessage(hwnd, LB_SETSEL, TRUE, MAKELPARAM(0, 0));
    SendMessage(hwnd, LB_SETSEL, TRUE, MAKELPARAM(2, 0));
    chosen[0] = chosen[1] = chosen[2] = -7;
    told("list_chosen", sent(hwnd, LB_GETSELITEMS, 3, (LPARAM) (int FAR *) chosen));
    w16_dec("a", chosen[0]);
    w16_dec("b", chosen[1]);
    w16_dec("c", chosen[2]);
    w16_flush();
    told("list_tabs", sent(hwnd, LB_SETTABSTOPS, 2, (LPARAM) (int FAR *) stops));
    w16_flush();
    DestroyWindow(hwnd);
}

static void combos(HWND parent)
{
    HWND hwnd = made("COMBOBOX", CBS_DROPDOWNLIST, parent);
    char text[20];
    RECT r;

    told("combo_add", sent(hwnd, CB_ADDSTRING, 0, (LPARAM) (LPSTR) "apple"));
    w16_flush();
    SendMessage(hwnd, CB_ADDSTRING, 0, (LPARAM) (LPSTR) "pear");
    lstrcpy(text, "none");
    told("combo_text", sent(hwnd, CB_GETLBTEXT, 1, (LPARAM) (LPSTR) text));
    w16_text("text", text);
    w16_flush();
    told("combo_choose", sent(hwnd, CB_SELECTSTRING, (WPARAM) -1, (LPARAM) (LPSTR) "pe"));
    w16_flush();
    lstrcpy(text, "none");
    told("combo_window", sent(hwnd, WM_GETTEXT, sizeof(text), (LPARAM) (LPSTR) text));
    w16_text("text", text);
    w16_flush();
    told("combo_rect", sent(hwnd, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) (LPRECT) &r));
    rect("drop", &r);
    w16_flush();
    DestroyWindow(hwnd);
}

static void edits(HWND parent)
{
    HWND hwnd = made("EDIT", ES_MULTILINE | ES_AUTOVSCROLL, parent);
    char text[20];
    RECT r;

    told("edit_set", sent(hwnd, WM_SETTEXT, 0, (LPARAM) (LPSTR) "one\r\ntwo"));
    w16_flush();
    *(WORD *) text = sizeof(text);
    reached("edit_line", sent(hwnd, EM_GETLINE, 1, (LPARAM) (LPSTR) text));
    SetRect(&r, 5, 4, 95, 74);
    reached("edit_setrect", sent(hwnd, EM_SETRECT, 0, (LPARAM) (LPRECT) &r));
    reached("edit_getrect", sent(hwnd, EM_GETRECT, 0, (LPARAM) (LPRECT) &r));
    SendMessage(hwnd, EM_SETSEL, 0, MAKELPARAM(0, 3));
    told("edit_replace", sent(hwnd, EM_REPLACESEL, 0, (LPARAM) (LPSTR) "1"));
    lstrcpy(text, "none");
    sent(hwnd, WM_GETTEXT, sizeof(text), (LPARAM) (LPSTR) text);
    text[1] = 0;
    w16_text("text", text);
    w16_flush();
    DestroyWindow(hwnd);
}

int w16_main(void)
{
    HWND parent = CreateWindow("STATIC", "", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL,
                               (HINSTANCE) w16_init[5], NULL);

    lists(parent);
    combos(parent);
    edits(parent);
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
