/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An index of -1 in the messages of lists, combo boxes and edit boxes: the
 * end, none, all, the edit part or the line with the caret, and an error where
 * it means nothing.
 */
#include "kit.h"

const char w16_name[] = "W16MINUS";

#define NONE ((WPARAM) -1)

static HWND made(const char *control, DWORD style, HWND parent)
{
    return CreateWindow(control, "", WS_CHILD | WS_VISIBLE | style, 10, 10, 120, 90, parent, 5,
                        (HINSTANCE) w16_init[5], NULL);
}

static void ask(const char *key, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    w16_dec(key, (int) SendMessage(hwnd, msg, wp, lp));
}

static void lists(HWND parent)
{
    HWND hwnd = made("LISTBOX", 0, parent);

    SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "b");
    w16_line("list");
    ask("insert", hwnd, LB_INSERTSTRING, NONE, (LPARAM) (LPSTR) "a");
    ask("insert_first", hwnd, LB_INSERTSTRING, 0, (LPARAM) (LPSTR) "c");
    ask("find", hwnd, LB_FINDSTRING, NONE, (LPARAM) (LPSTR) "a");
    ask("exact", hwnd, LB_FINDSTRINGEXACT, NONE, (LPARAM) (LPSTR) "b");
    ask("select", hwnd, LB_SELECTSTRING, NONE, (LPARAM) (LPSTR) "b");
    ask("choose", hwnd, LB_SETCURSEL, NONE, 0L);
    ask("chosen", hwnd, LB_GETCURSEL, 0, 0L);
    w16_flush();
    w16_line("list_wrong");
    ask("remove", hwnd, LB_DELETESTRING, NONE, 0L);
    ask("length", hwnd, LB_GETTEXTLEN, NONE, 0L);
    ask("data", hwnd, LB_GETITEMDATA, NONE, 0L);
    ask("is", hwnd, LB_GETSEL, NONE, 0L);
    ask("count", hwnd, LB_GETCOUNT, 0, 0L);
    w16_flush();
    DestroyWindow(hwnd);
    hwnd = made("LISTBOX", LBS_MULTIPLESEL, parent);
    SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "a");
    SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "b");
    w16_line("list_all");
    SendMessage(hwnd, LB_SETSEL, TRUE, MAKELPARAM(-1, 0));
    ask("chosen", hwnd, LB_GETSELCOUNT, 0, 0L);
    SendMessage(hwnd, LB_SETSEL, FALSE, -1L);
    ask("left", hwnd, LB_GETSELCOUNT, 0, 0L);
    w16_flush();
    DestroyWindow(hwnd);
}

static void combos(HWND parent)
{
    HWND hwnd = made("COMBOBOX", CBS_DROPDOWNLIST, parent);

    SendMessage(hwnd, CB_ADDSTRING, 0, (LPARAM) (LPSTR) "b");
    w16_line("combo");
    ask("insert", hwnd, CB_INSERTSTRING, NONE, (LPARAM) (LPSTR) "a");
    ask("find", hwnd, CB_FINDSTRING, NONE, (LPARAM) (LPSTR) "a");
    ask("exact", hwnd, CB_FINDSTRINGEXACT, NONE, (LPARAM) (LPSTR) "b");
    ask("select", hwnd, CB_SELECTSTRING, NONE, (LPARAM) (LPSTR) "a");
    ask("choose", hwnd, CB_SETCURSEL, NONE, 0L);
    ask("chosen", hwnd, CB_GETCURSEL, 0, 0L);
    w16_flush();
    w16_line("combo_wrong");
    ask("remove", hwnd, CB_DELETESTRING, NONE, 0L);
    ask("length", hwnd, CB_GETLBTEXTLEN, NONE, 0L);
    ask("data", hwnd, CB_GETITEMDATA, NONE, 0L);
    ask("count", hwnd, CB_GETCOUNT, 0, 0L);
    w16_flush();
    w16_line("combo_edit");
    ask("set", hwnd, CB_SETITEMHEIGHT, NONE, 30L);
    ask("is", hwnd, CB_GETITEMHEIGHT, NONE, 0L);
    w16_flush();
    DestroyWindow(hwnd);
}

static void edits(HWND parent)
{
    HWND hwnd = made("EDIT", ES_MULTILINE | ES_AUTOVSCROLL, parent);

    SetWindowText(hwnd, "one\r\nthree\r\nfour");
    SendMessage(hwnd, EM_SETSEL, 0, MAKELPARAM(7, 7));
    w16_line("edit");
    ask("line_starts", hwnd, EM_LINEINDEX, NONE, 0L);
    ask("line_is", hwnd, EM_LINEFROMCHAR, NONE, 0L);
    ask("unchosen", hwnd, EM_LINELENGTH, NONE, 0L);
    SendMessage(hwnd, EM_LIMITTEXT, 0xFFFF, 0L);
    SetWindowText(hwnd, "still");
    ask("length", hwnd, WM_GETTEXTLENGTH, 0, 0L);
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
