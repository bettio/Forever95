/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Hooks set by 16-bit code: message filters by Windows 3.0's calls and by
 * 3.1's, two on one chain, the message a GetMessage hook sees and changes,
 * and what a computer-based-training hook is told of a window's life.
 */
#include "kit.h"

const char w16_name[] = "W16HOOK";

static HOOKPROC old_next;
static HHOOK next;
static int filter_answer;
static int refuse;
static HWND watched;

/* What a filter was given; a message from the queue has a time and a place of its own each run. */
static void show_filter(const char *tag, int code, WPARAM wp, LPARAM lp)
{
    MSG FAR *msg = (MSG FAR *) lp;

    w16_line(tag);
    w16_dec("code", code);
    w16_dec("wparam", wp);
    w16_hex("message", msg->message, 4);
    w16_hex("mwparam", msg->wParam, 4);
    w16_hex("mlparam", msg->lParam, 8);
    if (msg->message != WM_USER + 7) {
        w16_dec("time", msg->time);
        w16_dec("x", msg->pt.x);
        w16_dec("y", msg->pt.y);
    }
    w16_flush();
}

LRESULT FAR PASCAL __export W16HookFirst(int code, WPARAM wp, LPARAM lp)
{
    show_filter("first", code, wp, lp);

    return filter_answer;
}

LRESULT FAR PASCAL __export W16HookSecond(int code, WPARAM wp, LPARAM lp)
{
    show_filter("second", code, wp, lp);

    return DefHookProc(code, wp, lp, (HOOKPROC FAR *) &old_next);
}

LRESULT FAR PASCAL __export W16HookEx(int code, WPARAM wp, LPARAM lp)
{
    LRESULT answer;

    show_filter("ex", code, wp, lp);
    answer = CallNextHookEx(next, code, wp, lp);
    w16_line("next");
    w16_dec("answer", answer);
    w16_flush();

    return 3;
}

LRESULT FAR PASCAL __export W16HookGet(int code, WPARAM wp, LPARAM lp)
{
    MSG FAR *msg = (MSG FAR *) lp;

    if (msg->message == WM_USER + 7) {
        show_filter("got", code, wp, lp);
        msg->wParam = 0x4321;
        msg->lParam = 0x01020304L;
    }

    return CallNextHookEx(next, code, wp, lp);
}

LRESULT FAR PASCAL __export W16HookCbt(int code, WPARAM wp, LPARAM lp)
{
    w16_line("cbt");
    w16_dec("code", code);
    if (code == HCBT_CREATEWND) {
        CBT_CREATEWND FAR *made = (CBT_CREATEWND FAR *) lp;

        watched = (HWND) wp;
        w16_dec("x", made->lpcs->x);
        w16_dec("y", made->lpcs->y);
        w16_dec("cx", made->lpcs->cx);
        w16_dec("cy", made->lpcs->cy);
        w16_text("name", made->lpcs->lpszName);
        w16_text("class", made->lpcs->lpszClass);
        w16_dec("after", (int) made->hwndInsertAfter);
        w16_hex("params", (DWORD) made->lpcs->lpCreateParams, 8);
    } else if (code == HCBT_ACTIVATE) {
        CBTACTIVATESTRUCT FAR *told = (CBTACTIVATESTRUCT FAR *) lp;

        w16_dec("watched", (HWND) wp == watched);
        w16_dec("mouse", told->fMouse);
        w16_dec("was", told->hWndActive != NULL);
    } else if (code == HCBT_MOVESIZE) {
        RECT FAR *to = (RECT FAR *) lp;

        w16_dec("watched", (HWND) wp == watched);
        w16_dec("left", to->left);
        w16_dec("top", to->top);
        w16_dec("right", to->right);
        w16_dec("bottom", to->bottom);
    } else if (code == HCBT_SYSCOMMAND) {
        w16_hex("command", wp, 4);
        w16_hex("lparam", lp, 8);
    } else if (code == HCBT_SETFOCUS) {
        w16_dec("watched", (HWND) wp == watched);
        w16_dec("was", LOWORD(lp) != 0);
        w16_dec("high", HIWORD(lp));
    } else {
        w16_dec("watched", (HWND) wp == watched);
        w16_hex("lparam", lp, 8);
    }
    w16_flush();

    return code == refuse ? 1 : CallNextHookEx(next, code, wp, lp);
}

static void filters(void)
{
    MSG msg;
    HOOKPROC answer;
    int called;
    int seven;

    msg.hwnd = NULL;
    msg.message = WM_USER + 5;
    msg.wParam = 0x1234;
    msg.lParam = 0x56789ABCL;
    msg.time = 77;
    msg.pt.x = 5;
    msg.pt.y = -6;
    w16_line("none");
    w16_dec("answer", CallMsgFilter(&msg, 9));
    w16_flush();
    answer = (HOOKPROC) SetWindowsHook(WH_MSGFILTER, (HOOKPROC) W16HookFirst);
    w16_line("set");
    w16_dec("null", answer == NULL);
    w16_dec("own", answer == (HOOKPROC) W16HookFirst);
    w16_flush();
    called = CallMsgFilter(&msg, 9);
    filter_answer = 7;
    seven = CallMsgFilter(&msg, 0x1234);
    w16_line("called");
    w16_dec("answer", called);
    w16_dec("seven", seven);
    w16_flush();
    old_next = (HOOKPROC) SetWindowsHook(WH_MSGFILTER, (HOOKPROC) W16HookSecond);
    w16_line("set2");
    w16_dec("null", old_next == NULL);
    w16_dec("first", old_next == (HOOKPROC) W16HookFirst);
    w16_flush();
    called = CallMsgFilter(&msg, 2);
    w16_line("chained");
    w16_dec("answer", called);
    w16_flush();
    w16_line("unhooked");
    w16_dec("second", UnhookWindowsHook(WH_MSGFILTER, (HOOKPROC) W16HookSecond));
    w16_dec("again", UnhookWindowsHook(WH_MSGFILTER, (HOOKPROC) W16HookSecond));
    w16_dec("kind", UnhookWindowsHook(WH_CBT, (HOOKPROC) W16HookFirst));
    w16_dec("first", UnhookWindowsHook(WH_MSGFILTER, (HOOKPROC) W16HookFirst));
    w16_dec("answer", CallMsgFilter(&msg, 2));
    w16_flush();
}

static void filters_ex(void)
{
    MSG msg;
    HHOOK under = SetWindowsHookEx(WH_MSGFILTER, (HOOKPROC) W16HookFirst, (HINSTANCE) w16_init[5],
                                   GetCurrentTask());
    int called;

    msg.hwnd = NULL;
    msg.message = WM_KEYDOWN;
    msg.wParam = VK_F1;
    msg.lParam = 1;
    msg.time = 78;
    msg.pt.x = 1;
    msg.pt.y = 2;
    next = SetWindowsHookEx(WH_MSGFILTER, (HOOKPROC) W16HookEx, (HINSTANCE) w16_init[5],
                            GetCurrentTask());
    w16_line("ex_set");
    w16_dec("made", under != NULL);
    w16_dec("other", next != under);
    w16_dec("bad", SetWindowsHookEx(77, (HOOKPROC) W16HookEx, (HINSTANCE) w16_init[5],
                                    GetCurrentTask()) != NULL);
    w16_dec("noproc", SetWindowsHookEx(WH_MSGFILTER, NULL, (HINSTANCE) w16_init[5],
                                       GetCurrentTask()) != NULL);
    w16_flush();
    called = CallMsgFilter(&msg, MSGF_MENU);
    w16_line("ex_called");
    w16_dec("answer", called);
    w16_flush();
    w16_line("ex_gone");
    w16_dec("top", UnhookWindowsHookEx(next));
    w16_dec("twice", UnhookWindowsHookEx(next));
    w16_dec("under", UnhookWindowsHookEx(under));
    w16_dec("null", UnhookWindowsHookEx(NULL));
    w16_flush();
}

static void messages(HWND hwnd)
{
    MSG msg;
    int answer;

    next = SetWindowsHookEx(WH_GETMESSAGE, (HOOKPROC) W16HookGet, (HINSTANCE) w16_init[5],
                            GetCurrentTask());
    PostMessage(hwnd, WM_USER + 7, 0x1111, 0x22223333L);
    answer = PeekMessage(&msg, hwnd, WM_USER + 7, WM_USER + 7, PM_NOREMOVE);
    w16_line("peeked");
    w16_dec("answer", answer);
    w16_hex("wparam", msg.wParam, 4);
    w16_flush();
    answer = GetMessage(&msg, hwnd, WM_USER + 7, WM_USER + 7);
    w16_line("message");
    w16_dec("answer", answer);
    w16_hex("wparam", msg.wParam, 4);
    w16_hex("lparam", msg.lParam, 8);
    w16_dec("gone", UnhookWindowsHookEx(next));
    w16_flush();
}

static void training(HINSTANCE instance)
{
    HWND hwnd;

    refuse = -1;
    next = SetWindowsHookEx(WH_CBT, (HOOKPROC) W16HookCbt, instance, GetCurrentTask());
    hwnd = CreateWindow("W16Hook", "Trained", WS_OVERLAPPEDWINDOW, 30, 40, 200, 100, NULL, NULL,
                        instance, (LPSTR) 0x12345678L);
    w16_line("made");
    w16_dec("same", hwnd == watched);
    w16_flush();
    ShowWindow(hwnd, SW_SHOWNA);
    w16_line("activate");
    w16_flush();
    SetActiveWindow(hwnd);
    w16_line("minimize");
    w16_flush();
    SendMessage(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0L);
    w16_line("destroy");
    w16_flush();
    DestroyWindow(hwnd);
    refuse = HCBT_CREATEWND;
    hwnd = CreateWindow("W16Hook", "Refused", WS_POPUP, 1, 2, 3, 4, NULL, NULL, instance, NULL);
    w16_line("refused");
    w16_dec("made", hwnd != NULL);
    w16_dec("gone", UnhookWindowsHookEx(next));
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HWND hwnd;

    wc.lpfnWndProc = DefWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "W16Hook";
    RegisterClass(&wc);
    filters();
    filters_ex();
    hwnd = CreateWindow("W16Hook", "Hook", WS_POPUP, 10, 20, 200, 150, NULL, NULL, instance, NULL);
    messages(hwnd);
    DestroyWindow(hwnd);
    training(instance);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
