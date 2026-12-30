/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An edit box's text as a block of the program's own local heap: a box of
 * several lines has one, of one line none; the block follows the text, and
 * another block given to the box is its text from then on and goes with it.
 */
#include "kit.h"

const char w16_name[] = "W16EDITH";

static void block(const char *tag, HWND edit)
{
    HLOCAL handle = (HLOCAL) (WORD) SendMessage(edit, EM_GETHANDLE, 0, 0L);

    w16_line(tag);
    w16_dec("handle", handle != NULL);
    if (handle != NULL) {
        w16_dec("room", (int) LocalSize(handle) - lstrlen(LocalLock(handle)) > 0);
        w16_hex("flags", LocalFlags(handle), 4);
        w16_text("text", LocalLock(handle));
        LocalUnlock(handle);
        LocalUnlock(handle);
    }
    w16_dec("length", (int) SendMessage(edit, WM_GETTEXTLENGTH, 0, 0L));
    w16_flush();
}

static void given(HWND edit)
{
    HLOCAL old = (HLOCAL) (WORD) SendMessage(edit, EM_GETHANDLE, 0, 0L);
    HLOCAL handle = LocalAlloc(LMEM_MOVEABLE | LMEM_ZEROINIT, 40);
    char text[60];

    lstrcpy(LocalLock(handle), "from a block");
    LocalUnlock(handle);
    SendMessage(edit, EM_SETHANDLE, (WPARAM) handle, 0L);
    GetWindowText(edit, text, sizeof(text));
    w16_line("given");
    w16_text("text", text);
    w16_dec("same", (HLOCAL) (WORD) SendMessage(edit, EM_GETHANDLE, 0, 0L) == handle);
    w16_dec("old", old != NULL && LocalSize(old) != 0);
    w16_flush();
    if (old != NULL) {
        LocalFree(old);
    }
    DestroyWindow(edit);
    w16_line("gone");
    w16_dec("left", LocalSize(handle) != 0);
    w16_flush();
}

static void box(const char *name, HWND parent, DWORD style)
{
    HWND edit = CreateWindow("EDIT", "abc", WS_CHILD | WS_VISIBLE | style, 10, 10, 150, 60, parent, 5,
                             (HINSTANCE) w16_init[5], NULL);

    w16_line("box");
    w16_text("name", name);
    w16_flush();
    block("made", edit);
    SetWindowText(edit, "a text of some length, longer than before");
    block("set", edit);
    SendMessage(edit, EM_SETSEL, 0, MAKELONG(2, 6));
    SendMessage(edit, EM_REPLACESEL, 0, (LPARAM) (LPSTR) "TEXTS");
    block("replaced", edit);
    given(edit);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND parent;

    wc.lpfnWndProc = DefWindowProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = "W16EditText";
    RegisterClass(&wc);
    parent = CreateWindow("W16EditText", "", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL,
                          wc.hInstance, NULL);
    box("line", parent, ES_LEFT | ES_AUTOHSCROLL);
    box("lines", parent, ES_LEFT | ES_MULTILINE | WS_VSCROLL);
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
