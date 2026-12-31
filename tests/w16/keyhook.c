/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A WH_KEYBOARD hook, which hears of each key as a loop looks at it or takes
 * it and may keep it from the program: keys that a program types itself,
 * by keybd_event, one with Alt, one that is looked at first, one posted.
 */
#include "kit.h"

const char w16_name[] = "W16KHOOK";

/* USER's keybd_event, by registers: AL the key, AH 80h as it goes up; BL its scan code, BH 1 for one of the
 * second set; SI and DI for the program. */
void FAR PASCAL Keybd_Event(void);

void key_event(WORD key, WORD scan, WORD low, WORD high);
#pragma aux key_event = "call far ptr Keybd_Event" parm[ax][bx][si][di] modify[ax bx cx dx si di es];

#define UP 0x8000U

typedef struct
{
    int code;
    WORD wparam;
    LONG lparam;
} Heard;

static HHOOK hook;
static Heard heard[20];
static int count;
static WORD kept_back;

LRESULT FAR PASCAL __export key_hook(int code, WPARAM wparam, LPARAM lparam)
{
    if (count < 20) {
        heard[count].code = code;
        heard[count].wparam = wparam;
        heard[count].lparam = lparam;
        count++;
    }
    if (code >= 0 && wparam == kept_back) {
        return 1;
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

static void hooks(const char *tag)
{
    int i;

    for (i = 0; i < count; i++) {
        w16_line(tag);
        w16_dec("code", heard[i].code);
        w16_hex("key", heard[i].wparam, 2);
        w16_hex("lparam", heard[i].lparam, 8);
        w16_flush();
    }
    count = 0;
}

/* What the loop gets until nothing is there, keys alone. */
static void messages(const char *tag)
{
    MSG msg;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST) {
            w16_line(tag);
            w16_hex("message", msg.message, 4);
            w16_hex("key", msg.wParam, 2);
            w16_hex("lparam", msg.lParam, 8);
            w16_flush();
        }
        DispatchMessage(&msg);
    }
}

static void type(WORD key)
{
    WORD scan = (WORD) MapVirtualKey(key, 0);

    key_event(key, scan, 0, 0);
    key_event(key | UP, scan, 0, 0);
}

int w16_main(void)
{
    WNDCLASS wc;
    HWND hwnd;
    MSG msg;

    wc.style = 0;
    wc.lpfnWndProc = DefWindowProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16KHOOK";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16KHOOK", "keys", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 200, 100, NULL, NULL,
                        wc.hInstance, NULL);
    SetFocus(hwnd);
    messages("before");

    type('A');
    messages("nohook");
    hook = SetWindowsHookEx(WH_KEYBOARD, (HOOKPROC) key_hook, wc.hInstance, GetCurrentTask());
    w16_line("set");
    w16_dec("hook", hook != NULL);
    w16_flush();
    type('A');
    messages("got");
    hooks("hook");
    key_event(VK_RIGHT, 0x14D, 0, 0);
    key_event(VK_RIGHT | UP, 0x14D, 0, 0);
    messages("right");
    hooks("hookright");

    kept_back = 'B';
    type('B');
    type('C');
    messages("without");
    hooks("hookkept");
    kept_back = 0;

    type('D');
    w16_line("peek");
    w16_dec("there", PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE));
    w16_hex("key", msg.wParam, 2);
    w16_flush();
    hooks("hookpeek");
    messages("taken");
    hooks("hooktaken");

    PostMessage(hwnd, WM_KEYDOWN, 'E', 0x120001L);
    messages("posted");
    hooks("hookposted");
    w16_line("off");
    w16_dec("unhook", UnhookWindowsHookEx(hook));
    w16_flush();
    type('F');
    messages("last");
    hooks("hooklast");
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
