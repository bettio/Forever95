/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SetClassLong: a class given another procedure, which the windows made from
 * then on have and the ones there keep theirs; a class's own bytes; and what
 * it answers for a wrong window and a wrong index. And a class whose name
 * is given as an atom's number, which Windows 95 does not take.
 */
#include "kit.h"

const char w16_name[] = "W16CLASS";

static WNDPROC first;
static int seen_first;
static int seen_second;

LRESULT FAR PASCAL __export W16ClassFirst(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_USER) {
        seen_first++;
        return 0x11110001L;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

LRESULT FAR PASCAL __export W16ClassSecond(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_USER) {
        seen_second++;
    }

    return CallWindowProc((FARPROC) first, hwnd, msg, wp, lp);
}

static HWND made(void)
{
    return CreateWindow("W16Class", "", WS_POPUP, 0, 0, 50, 50, NULL, NULL,
                        (HINSTANCE) w16_init[5], NULL);
}

static void told(const char *tag, HWND hwnd)
{
    LRESULT answer;

    seen_first = 0;
    seen_second = 0;
    answer = SendMessage(hwnd, WM_USER, 0, 0L);
    w16_line(tag);
    w16_hex("answer", answer, 8);
    w16_dec("first", seen_first);
    w16_dec("second", seen_second);
    w16_flush();
}

static HWND window_of(LPCSTR name)
{
    return CreateWindow(name, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, (HINSTANCE) w16_init[5], NULL);
}

static void by_atom(WNDCLASS *wc)
{
    ATOM number = GlobalAddAtom("W16ByAtom");

    wc->cbClsExtra = 0;
    wc->lpszClassName = MAKEINTATOM(number);
    w16_line("atom");
    w16_dec("made", RegisterClass(wc) != 0);
    w16_dec("name", window_of("W16ByAtom") != NULL);
    w16_dec("gone", UnregisterClass("W16ByAtom", wc->hInstance));
    w16_flush();
    GlobalDeleteAtom(number);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND before;
    HWND after;
    LONG was;

    wc.lpfnWndProc = W16ClassFirst;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.cbClsExtra = 8;
    wc.lpszClassName = "W16Class";
    RegisterClass(&wc);
    before = made();
    was = GetClassLong(before, GCL_WNDPROC);
    first = (WNDPROC) SetClassLong(before, GCL_WNDPROC, (LONG) W16ClassSecond);
    w16_line("set");
    w16_dec("known", was == (LONG) W16ClassFirst);
    w16_dec("answer", (LONG) first == was);
    w16_dec("now", GetClassLong(before, GCL_WNDPROC) == (LONG) W16ClassSecond);
    w16_dec("window", GetWindowLong(before, GWL_WNDPROC) == was);
    w16_flush();
    after = made();
    told("before", before);
    told("after", after);

    w16_line("bytes");
    w16_hex("old", SetClassLong(before, 0, 0x12345678L), 8);
    w16_hex("next", SetClassLong(before, 4, 0x9ABCDEF0L), 8);
    w16_hex("old", SetClassLong(after, 0, 1L), 8);
    w16_hex("next", GetClassLong(after, 4), 8);
    w16_hex("past", SetClassLong(after, 6, 1L), 8);
    w16_flush();
    w16_line("wrong");
    w16_hex("window", SetClassLong(NULL, GCL_WNDPROC, 1L), 8);
    w16_hex("index", SetClassLong(before, -50, 1L), 8);
    w16_flush();

    SetClassLong(before, GCL_WNDPROC, was);
    DestroyWindow(after);
    after = made();
    told("back", after);
    DestroyWindow(after);
    DestroyWindow(before);
    by_atom(&wc);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
