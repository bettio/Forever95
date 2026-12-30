/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Controls under classes of the program's own, each with a procedure that
 * passes everything on to the system's: their messages keep Windows 3.1's
 * numbers and parameters on the way, whatever the class is called. And lists
 * of the system's classes with such a procedure put before theirs.
 */
#include "kit.h"

const char w16_name[] = "W16SUPER";

static WNDPROC edit_proc;
static WNDPROC list_proc;
static UINT heard;
static int calls;

LRESULT FAR PASCAL __export W16SuperEdit(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg >= WM_USER) {
        heard = msg;
        calls++;
    }

    return CallWindowProc((FARPROC) edit_proc, hwnd, msg, wp, lp);
}

LRESULT FAR PASCAL __export W16SuperList(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg >= WM_USER) {
        heard = msg;
        calls++;
    }

    return CallWindowProc((FARPROC) list_proc, hwnd, msg, wp, lp);
}

static WNDPROC over(const char *control, const char *name, WNDPROC proc)
{
    WNDCLASS wc;
    WNDPROC was;

    GetClassInfo(NULL, control, &wc);
    was = wc.lpfnWndProc;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = name;
    wc.lpszMenuName = NULL;
    wc.hInstance = (HINSTANCE) w16_init[5];
    RegisterClass(&wc);

    return was;
}

static LRESULT sent(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT answer;

    heard = 0;
    calls = 0;
    answer = SendMessage(hwnd, msg, wp, lp);
    w16_dec("number", (int) (heard - WM_USER));
    w16_dec("calls", calls);

    return answer;
}

static void edit(HWND parent)
{
    HWND hwnd = CreateWindow("W16OverEdit", "one two three", WS_CHILD | WS_VISIBLE, 10, 10, 150, 20,
                             parent, 5, (HINSTANCE) w16_init[5], NULL);
    DWORD range;
    char line[20];

    w16_line("select");
    sent(hwnd, EM_SETSEL, 0, MAKELONG(4, 7));
    range = SendMessage(hwnd, EM_GETSEL, 0, 0L);
    w16_dec("from", LOWORD(range));
    w16_dec("to", HIWORD(range));
    w16_flush();
    w16_line("replace");
    sent(hwnd, EM_REPLACESEL, 0, (LPARAM) (LPSTR) "2");
    GetWindowText(hwnd, line, sizeof(line));
    w16_text("text", line);
    w16_flush();
    w16_line("limit");
    sent(hwnd, EM_LIMITTEXT, 5, 0L);
    SendMessage(hwnd, WM_SETTEXT, 0, (LPARAM) (LPSTR) "abc");
    w16_dec("modified", (int) SendMessage(hwnd, EM_GETMODIFY, 0, 0L));
    w16_flush();
    DestroyWindow(hwnd);
}

static void list(HWND parent)
{
    HWND hwnd = CreateWindow("W16OverList", "", WS_CHILD | WS_VISIBLE | LBS_SORT, 10, 40, 100, 80,
                             parent, 6, (HINSTANCE) w16_init[5], NULL);
    char text[20];

    w16_line("add");
    w16_dec("at", (int) sent(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "pear"));
    w16_dec("before", (int) SendMessage(hwnd, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "apple"));
    w16_dec("count", (int) SendMessage(hwnd, LB_GETCOUNT, 0, 0L));
    w16_flush();
    w16_line("text");
    w16_dec("length", (int) sent(hwnd, LB_GETTEXT, 1, (LPARAM) (LPSTR) text));
    w16_text("is", text);
    w16_flush();
    w16_line("data");
    sent(hwnd, LB_SETITEMDATA, 1, 0x12345678L);
    w16_hex("is", SendMessage(hwnd, LB_GETITEMDATA, 1, 0L), 8);
    w16_dec("none", (int) SendMessage(hwnd, LB_GETITEMDATA, 9, 0L));
    w16_flush();
    w16_line("choose");
    w16_dec("at", (int) sent(hwnd, LB_SELECTSTRING, (WPARAM) -1, (LPARAM) (LPSTR) "pe"));
    w16_dec("is", (int) SendMessage(hwnd, LB_GETCURSEL, 0, 0L));
    w16_flush();
    DestroyWindow(hwnd);
}

static void before(const char *tag, HWND hwnd, UINT add, UINT set, UINT get)
{
    list_proc = (WNDPROC) SetWindowLong(hwnd, GWL_WNDPROC, (LONG) W16SuperList);
    SendMessage(hwnd, add, 0, (LPARAM) (LPSTR) "one");
    SendMessage(hwnd, add, 0, (LPARAM) (LPSTR) "two");
    w16_line(tag);
    sent(hwnd, set, 1, 0x12345678L);
    w16_hex("is", SendMessage(hwnd, get, 1, 0L), 8);
    w16_hex("first", SendMessage(hwnd, get, 0, 0L), 8);
    w16_hex("none", SendMessage(hwnd, get, 9, 0L), 8);
    w16_flush();
    DestroyWindow(hwnd);
}

static void lists(HWND parent)
{
    before("list", CreateWindow("LISTBOX", "", WS_CHILD | WS_VISIBLE, 10, 40, 100, 80, parent, 7,
                                (HINSTANCE) w16_init[5], NULL),
           LB_ADDSTRING, LB_SETITEMDATA, LB_GETITEMDATA);
    before("combo", CreateWindow("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 10, 40,
                                 100, 80, parent, 8, (HINSTANCE) w16_init[5], NULL),
           CB_ADDSTRING, CB_SETITEMDATA, CB_GETITEMDATA);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND parent;

    wc.lpfnWndProc = DefWindowProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = "W16Super";
    RegisterClass(&wc);
    edit_proc = over("EDIT", "W16OverEdit", W16SuperEdit);
    list_proc = over("LISTBOX", "W16OverList", W16SuperList);
    parent = CreateWindow("W16Super", "", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL,
                          wc.hInstance, NULL);
    edit(parent);
    list(parent);
    lists(parent);
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
