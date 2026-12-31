/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Dialogs of a class of the program's, whose procedure hands on to
 * DefDlgProc: with a dialog procedure behind it, and without one. What each
 * hears as the dialog is made, asked for its default button, asked for an
 * answer of its own, and closed.
 */
#include "kit.h"

const char w16_name[] = "W16DLGCL";

static int listening;
static UINT asked;

static void told(const char *who, UINT msg, WPARAM wp)
{
    if (listening && (msg == asked || msg == WM_INITDIALOG || msg == WM_COMMAND)) {
        w16_text("who", who);
        w16_hex("msg", msg, 4);
        w16_hex("wp", msg == WM_INITDIALOG ? 0 : wp, 4);
    }
}

LRESULT FAR PASCAL __export W16DlgClass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    told("class", msg, wp);

    return DefDlgProc(hwnd, msg, wp, lp);
}

BOOL FAR PASCAL __export W16DlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) lp;
    told("dialog", msg, wp);
    if (msg == WM_USER + 9) {
        SetWindowLong(hwnd, DWL_MSGRESULT, 0x12345678L);
        return TRUE;
    }

    return msg == WM_INITDIALOG;
}

static void put_word(BYTE FAR *FAR *at, WORD value)
{
    *(WORD FAR *) *at = value;
    *at += 2;
}

static void put_text(BYTE FAR *FAR *at, LPCSTR text)
{
    lstrcpy((LPSTR) *at, text);
    *at += lstrlen(text) + 1;
}

/* A dialog of the class @p class_name with one push button, number 5, its default one. */
static HGLOBAL template_of(LPCSTR class_name)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 128);
    BYTE FAR *at = (BYTE FAR *) GlobalLock(block);

    *(DWORD FAR *) at = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    at += 4;
    *at++ = 1;
    put_word(&at, 10);
    put_word(&at, 10);
    put_word(&at, 100);
    put_word(&at, 50);
    *at++ = 0;
    put_text(&at, class_name);
    put_text(&at, "title");
    put_word(&at, 5);
    put_word(&at, 5);
    put_word(&at, 40);
    put_word(&at, 14);
    put_word(&at, 5);
    *(DWORD FAR *) at = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON;
    at += 4;
    *at++ = 0x80;
    put_text(&at, "Five");
    *at++ = 0;
    GlobalUnlock(block);

    return block;
}

static LRESULT ask(const char *tag, HWND hwnd, UINT msg, WPARAM wp)
{
    LRESULT answer;

    w16_line(tag);
    asked = msg;
    listening = 1;
    answer = SendMessage(hwnd, msg, wp, 0L);
    listening = 0;

    return answer;
}

static void answered(LRESULT answer)
{
    w16_hex("answer", answer, 8);
    w16_flush();
}

/* The dialog as it is made, asked and closed. */
static void dialog(const char *tag, HINSTANCE instance, HGLOBAL box, DLGPROC proc)
{
    HWND hwnd;
    MSG msg;
    char name[16];

    w16_line(tag);
    asked = 0;
    listening = 1;
    hwnd = CreateDialogIndirect(instance, GlobalLock(box), NULL, proc);
    listening = 0;
    w16_dec("made", hwnd != NULL);
    GetClassName(hwnd, name, sizeof(name));
    w16_text("name", name);
    w16_dec("words", GetWindowWord(hwnd, DLGWINDOWEXTRA));
    w16_dec("own", SetWindowWord(hwnd, DLGWINDOWEXTRA + 2, 77));
    w16_dec("proc", (DLGPROC) GetWindowLong(hwnd, DWL_DLGPROC) == proc);
    w16_flush();
    w16_line("put");
    w16_dec("was", (DLGPROC) SetWindowLong(hwnd, DWL_DLGPROC, (LONG) proc) == proc);
    w16_dec("is", (DLGPROC) GetWindowLong(hwnd, DWL_DLGPROC) == proc);
    w16_flush();
    answered(ask("default", hwnd, DM_GETDEFID, 0));
    answered(ask("change", hwnd, DM_SETDEFID, 6));
    answered(ask("result", hwnd, WM_USER + 9, 0x1234));
    answered(ask("nobodys", hwnd, WM_USER + 10, 0x1234));
    answered(ask("close", hwnd, WM_CLOSE, 0));
    w16_line("posted");
    listening = 1;
    while (PeekMessage(&msg, hwnd, WM_COMMAND, WM_COMMAND, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
    listening = 0;
    w16_dec("word", GetWindowWord(hwnd, DLGWINDOWEXTRA + 2));
    w16_dec("gone", DestroyWindow(hwnd));
    w16_flush();
    GlobalUnlock(box);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HGLOBAL box = template_of("W16OwnBox");

    wc.lpfnWndProc = W16DlgClass;
    wc.cbWndExtra = DLGWINDOWEXTRA + 4;
    wc.hInstance = instance;
    wc.hbrBackground = GetStockObject(LTGRAY_BRUSH);
    wc.lpszClassName = "W16OwnBox";
    RegisterClass(&wc);
    dialog("with", instance, box, (DLGPROC) W16DlgProc);
    dialog("without", instance, box, NULL);
    GlobalFree(box);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
