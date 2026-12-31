/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WH_CALLWNDPROC: what is sent to a window of the program's, to a control and
 * to a dialog, shown to the hook before the window has it; what a loop
 * dispatches and what CallWindowProc hands on, not shown; what the hook
 * changes, and a procedure that it puts before the window's.
 */
#include "kit.h"

const char w16_name[] = "W16SENT";

/* The hook's structure, which this kit's windows.h lacks. */
typedef struct
{
    LPARAM lParam;
    WPARAM wParam;
    UINT message;
    HWND hwnd;
} Sent;

#define ASKED (WM_USER + 5)
#define ENDED (WM_USER + 9)

static HHOOK hook;
static HHOOK second;
static HINSTANCE instance;
static HWND parent;
static HWND edit;
static FARPROC edit_proc;
/* Whether what is seen is told, and only one message of all, or every one for 0. */
static int listening;
static UINT only;
static int seen;
/* The message the hook changes, and how. */
static UINT changed;
static WPARAM changed_wparam;
static LPARAM changed_lparam;
/* The procedure it puts before the next window's, and whether it then goes. */
static FARPROC put;
static int goes;

/*
 * Who has a message, the hook, the window's procedure, the dialog's or the one
 * put before it, and whose it is: the parent's, else the first letter of the
 * window's class.
 */
static void told(char how, HWND hwnd, UINT message)
{
    char key[16];

    if (listening && (only == 0 || message == only)) {
        key[0] = how;
        key[1] = 'P';
        key[2] = '\0';
        if (hwnd != parent) {
            GetClassName(hwnd, key + 1, sizeof(key) - 1);
            key[2] = '\0';
        }
        w16_hex(key, message, 4);
    }
}

static void begin(const char *tag)
{
    w16_line(tag);
    listening = 1;
}

static void done(void)
{
    listening = 0;
    w16_flush();
}

LRESULT FAR PASCAL __export W16SentProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    told('p', hwnd, msg);
    if (listening && msg == ASKED) {
        w16_hex("w", wp, 4);
        w16_hex("l", lp, 8);
    }

    return msg == ASKED ? 0x12345678L : DefWindowProc(hwnd, msg, wp, lp);
}

LRESULT FAR PASCAL __export W16SentPut(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    told('x', hwnd, msg);

    return edit_proc != NULL ? CallWindowProc(edit_proc, hwnd, msg, wp, lp)
                             : DefWindowProc(hwnd, msg, wp, lp);
}

LRESULT FAR PASCAL __export W16SentHook(int code, WPARAM wp, LPARAM lp)
{
    Sent FAR *sent = (Sent FAR *) lp;

    seen++;
    told('h', sent->hwnd, sent->message);
    if (listening && (code != 0 || wp != 0)) {
        w16_dec("code", code);
        w16_dec("wparam", wp);
    }
    if (listening && sent->message == ASKED) {
        w16_hex("w", sent->wParam, 4);
        w16_hex("l", sent->lParam, 8);
    }
    if (changed != 0 && sent->message == changed) {
        sent->wParam = changed_wparam;
        sent->lParam = changed_lparam;
    }
    if (put != NULL && sent->message == WM_NCCREATE) {
        edit_proc = (FARPROC) SetWindowLong(sent->hwnd, GWL_WNDPROC, (LONG) put);
        put = NULL;
    }
    if (goes) {
        goes = 0;
        UnhookWindowsHookEx(hook);
    }

    return CallNextHookEx(hook, code, wp, lp);
}

LRESULT FAR PASCAL __export W16SentSecond(int code, WPARAM wp, LPARAM lp)
{
    told('s', ((Sent FAR *) lp)->hwnd, ((Sent FAR *) lp)->message);

    return CallNextHookEx(second, code, wp, lp);
}

BOOL FAR PASCAL __export W16SentDialog(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    (void) lp;
    told('d', hwnd, msg);
    if (msg == WM_INITDIALOG) {
        PostMessage(hwnd, ENDED, 1, 2L);
        SendMessage(hwnd, ENDED - 1, 1, 2L);
    }
    if (msg == ENDED) {
        EndDialog(hwnd, 5);
    }

    return msg == WM_INITDIALOG || msg == ENDED;
}

static HHOOK hooked(HOOKPROC proc)
{
    return SetWindowsHookEx(WH_CALLWNDPROC, proc, instance, GetCurrentTask());
}

static HWND made(const char *class_name, DWORD style, int id)
{
    return CreateWindow(class_name, "t", style, 10, 10, 60, 40, id != 0 ? parent : NULL, (HMENU) id,
                        instance, NULL);
}

/* The program's own window, by each way a message comes to it. */
static void own_window(void)
{
    HWND hwnd;
    MSG msg;

    begin("made");
    hwnd = made("W16Sent", WS_POPUP, 0);
    done();
    begin("sent");
    w16_hex("answer", SendMessage(hwnd, ASKED, 0x1111, 0x22223333L), 8);
    done();
    changed = ASKED;
    changed_wparam = 0x7777;
    changed_lparam = 0x88889999L;
    begin("changed");
    SendMessage(hwnd, ASKED, 0x1111, 0x22223333L);
    done();
    changed = 0;
    PostMessage(hwnd, ASKED, 0x1111, 0x22223333L);
    begin("posted");
    while (PeekMessage(&msg, hwnd, ASKED, ASKED, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
    done();
    msg.wParam = 0x2222;
    begin("own_msg");
    DispatchMessage(&msg);
    SendMessage(hwnd, ASKED, 0x2222, 0x22223333L);
    done();
    begin("called");
    CallWindowProc((FARPROC) W16SentProc, hwnd, ASKED, 0x1111, 0x22223333L);
    done();
    second = hooked((HOOKPROC) W16SentSecond);
    only = WM_USER;
    begin("two");
    SendMessage(hwnd, WM_USER, 0, 0L);
    w16_dec("gone", UnhookWindowsHookEx(second));
    SendMessage(hwnd, WM_USER, 0, 0L);
    done();
    only = 0;
    begin("end_of_it");
    DestroyWindow(hwnd);
    done();
}

/* Controls: one that was there before the hook, and two made under it. */
static void controls(void)
{
    HWND button;
    char text[16];
    MSG msg;

    begin("before");
    SetWindowText(edit, "abc");
    GetWindowText(edit, text, sizeof(text));
    SendMessage(edit, EM_SETSEL, 0, MAKELPARAM(1, 2));
    done();
    begin("destroyed");
    DestroyWindow(edit);
    done();
    edit = NULL;
    begin("edit");
    edit = made("EDIT", WS_CHILD, 1);
    done();
    begin("shown");
    ShowWindow(edit, SW_SHOWNA);
    done();
    begin("button");
    button = made("BUTTON", WS_CHILD, 2);
    done();
    begin("text");
    SetDlgItemText(parent, 1, "hello");
    done();
    begin("focus");
    SetFocus(edit);
    done();
    begin("press");
    SendMessage(button, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 3));
    done();
    begin("release");
    SendMessage(button, WM_LBUTTONUP, 0, MAKELPARAM(3, 3));
    done();
    PostMessage(edit, WM_CHAR, 'x', 1L);
    begin("key");
    while (PeekMessage(&msg, edit, WM_CHAR, WM_CHAR, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
    done();
    begin("off");
    EnableWindow(button, FALSE);
    done();
    changed = WM_SETTEXT;
    changed_wparam = 0;
    changed_lparam = (LPARAM) (LPSTR) "other";
    SetWindowText(edit, "given");
    changed = 0;
    GetWindowText(edit, text, sizeof(text));
    w16_line("other_text");
    w16_text("text", text);
    w16_flush();
}

/* The hook puts a procedure before a window's as that is made: the program's own, and EDIT's. */
static void procedures(void)
{
    WNDCLASS wc;
    HWND hwnd;
    char text[16];

    GetClassInfo(NULL, "EDIT", &wc);
    w16_line("procedure");
    w16_dec("own", (LONG) wc.lpfnWndProc == GetWindowLong(edit, GWL_WNDPROC));
    w16_flush();
    put = (FARPROC) W16SentPut;
    only = WM_NCCREATE;
    begin("put");
    hwnd = made("W16Sent", WS_POPUP, 0);
    only = WM_USER;
    SendMessage(hwnd, WM_USER, 0, 0L);
    done();
    w16_line("old");
    w16_dec("own", edit_proc == (FARPROC) W16SentProc);
    w16_flush();
    edit_proc = NULL;
    DestroyWindow(hwnd);
    put = (FARPROC) W16SentPut;
    only = WM_NCCREATE;
    goes = 1;
    seen = 0;
    begin("put_edit");
    hwnd = made("EDIT", WS_CHILD, 3);
    done();
    only = 0;
    w16_line("then");
    w16_dec("seen", seen);
    w16_dec("own", edit_proc == (FARPROC) wc.lpfnWndProc);
    SetWindowText(hwnd, "works");
    GetWindowText(hwnd, text, sizeof(text));
    w16_text("text", text);
    w16_flush();
    hook = hooked((HOOKPROC) W16SentHook);
    SetWindowLong(hwnd, GWL_WNDPROC, (LONG) edit_proc);
    only = WM_SETTEXT;
    begin("put_back");
    SetWindowText(hwnd, "back");
    done();
    only = 0;
    DestroyWindow(hwnd);
}

static void put_word(BYTE FAR *FAR *at, WORD value)
{
    *(WORD FAR *) *at = value;
    *at += 2;
}

/* A dialog with nothing in it: what is sent to it is shown, what its own loop dispatches is not. */
static void dialog(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 64);
    BYTE FAR *at = (BYTE FAR *) GlobalLock(block);

    *(DWORD FAR *) at = WS_POPUP | WS_BORDER;
    at += 5;
    put_word(&at, 10);
    put_word(&at, 10);
    put_word(&at, 100);
    put_word(&at, 50);
    GlobalUnlock(block);
    only = ENDED;
    begin("loop");
    w16_dec("answer", DialogBoxIndirect(instance, block, parent, (DLGPROC) W16SentDialog));
    done();
    only = ENDED - 1;
    begin("to_dialog");
    DialogBoxIndirect(instance, block, parent, (DLGPROC) W16SentDialog);
    done();
    only = 0;
    GlobalFree(block);
}

int w16_main(void)
{
    WNDCLASS wc = {0};

    instance = (HINSTANCE) w16_init[5];
    wc.lpfnWndProc = W16SentProc;
    wc.hInstance = instance;
    wc.lpszClassName = "W16Sent";
    RegisterClass(&wc);
    parent = made("W16Sent", WS_POPUP | WS_VISIBLE, 0);
    edit = made("EDIT", WS_CHILD, 1);
    hook = hooked((HOOKPROC) W16SentHook);
    w16_line("set");
    w16_dec("made", hook != NULL);
    w16_flush();
    own_window();
    controls();
    procedures();
    dialog();
    seen = 0;
    w16_line("unset");
    w16_dec("gone", UnhookWindowsHookEx(hook));
    w16_dec("again", UnhookWindowsHookEx(hook));
    SetWindowText(edit, "z");
    SendMessage(parent, WM_USER, 0, 0L);
    w16_dec("seen", seen);
    w16_dec("own", GetWindowLong(edit, GWL_WNDPROC) != 0L);
    w16_flush();
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
