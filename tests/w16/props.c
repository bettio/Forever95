/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The properties of a window gone through: each by its name, one that was
 * given by an atom too, to the end and until the function has had enough.
 */
#include "kit.h"

const char w16_name[] = "W16PROPS";

static int walked;
static int last;
static ATOM atom;

int FAR PASCAL __export W16EachProp(HWND hwnd, LPCSTR name, HANDLE data)
{
    char key[16];

    (void) hwnd;
    walked++;
    w16_text("name", HIWORD(name) != 0 ? name : "(an atom)");
    wsprintf(key, "data%d", walked);
    w16_hex(key, (WORD) data, 4);

    return walked == last ? 0 : 100 + walked;
}

static void properties(HWND hwnd)
{
    int answer;

    atom = GlobalAddAtom("W16AtomProp");
    w16_line("none");
    w16_dec("answer", EnumProps(hwnd, (PROPENUMPROC) W16EachProp));
    w16_dec("walked", walked);
    w16_flush();
    SetProp(hwnd, "First", (HANDLE) 0x1111);
    SetProp(hwnd, MAKEINTRESOURCE(atom), (HANDLE) 0x2222);
    SetProp(hwnd, "Third", (HANDLE) 0xF333);
    w16_line("all");
    answer = EnumProps(hwnd, (PROPENUMPROC) W16EachProp);
    w16_dec("answer", answer);
    w16_flush();
    walked = 0;
    last = 2;
    w16_line("two");
    answer = EnumProps(hwnd, (PROPENUMPROC) W16EachProp);
    w16_dec("answer", answer);
    w16_flush();
    walked = 0;
    last = 0;
    w16_line("nobody");
    w16_dec("answer", EnumProps(NULL, (PROPENUMPROC) W16EachProp));
    w16_dec("walked", walked);
    w16_flush();
    RemoveProp(hwnd, "First");
    RemoveProp(hwnd, MAKEINTRESOURCE(atom));
    RemoveProp(hwnd, "Third");
    GlobalDeleteAtom(atom);
}

int w16_main(void)
{
    HWND hwnd = CreateWindow("STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                             (HINSTANCE) w16_init[5], NULL);

    properties(hwnd);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
