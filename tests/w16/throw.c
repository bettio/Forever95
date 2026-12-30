/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Throw out of procedures that Windows called: out of one message and out of
 * one inside another, to a Catch in a procedure between, out of a list of
 * windows, and out of a dispatched message; and that all goes on afterwards.
 */
#include "kit.h"

const char w16_name[] = "W16THROW";

#define OUT (WM_USER + 1)
#define DEEPER (WM_USER + 2)
#define CAUGHT (WM_USER + 3)
#define PLAIN (WM_USER + 4)

static CATCHBUF outside;
static CATCHBUF between;
static int left;

LRESULT FAR PASCAL __export W16ThrowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT answer;

    switch (msg) {
    case OUT:
        Throw(outside, (int) wp);
        break;
    case DEEPER:
        SendMessage(hwnd, OUT, wp + 1, 0L);
        left++;
        break;
    case CAUGHT: {
        int value = Catch(between);

        if (value == 0) {
            SendMessage(hwnd, PLAIN + 1, wp, 0L);
            left++;
        }
        return MAKELRESULT(value, 0x55);
    }
    case PLAIN:
        return 0x12345678L;
    case PLAIN + 1:
        Throw(between, (int) wp * 2);
        break;
    default:
        answer = DefWindowProc(hwnd, msg, wp, lp);
        return answer;
    }

    return 0;
}

BOOL FAR PASCAL __export W16ThrowEach(HWND hwnd, LPARAM lp)
{
    if (hwnd == (HWND) LOWORD(lp)) {
        Throw(outside, 90);
    }

    return TRUE;
}

static void told(const char *tag, HWND hwnd, int value, int kept)
{
    w16_line(tag);
    w16_dec("value", value);
    w16_dec("kept", kept);
    w16_dec("left", left);
    w16_hex("next", SendMessage(hwnd, PLAIN, 0, 0L), 8);
    w16_flush();
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND hwnd;
    HWND child;
    MSG msg;
    volatile int kept = 11;
    int value;

    wc.lpfnWndProc = W16ThrowProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = "W16Throw";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16Throw", "", WS_POPUP, 0, 0, 50, 50, NULL, NULL, wc.hInstance, NULL);
    child = CreateWindow("STATIC", "", WS_CHILD, 0, 0, 5, 5, hwnd, 1, wc.hInstance, NULL);

    value = Catch(outside);
    if (value == 0) {
        SendMessage(hwnd, OUT, 5, 0L);
    }
    told("sent", hwnd, value, kept);
    kept++;
    value = Catch(outside);
    if (value == 0) {
        SendMessage(hwnd, DEEPER, 6, 0L);
    }
    told("deeper", hwnd, value, kept);
    w16_line("between");
    w16_hex("answer", SendMessage(hwnd, CAUGHT, 20, 0L), 8);
    w16_dec("left", left);
    w16_flush();
    value = Catch(outside);
    if (value == 0) {
        EnumChildWindows(hwnd, W16ThrowEach, (LPARAM) (WORD) child);
    }
    told("listed", hwnd, value, kept);
    PostMessage(hwnd, OUT, 33, 0L);
    PostMessage(hwnd, PLAIN, 0, 0L);
    value = Catch(outside);
    if (value == 0) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&msg);
        }
    }
    told("posted", hwnd, value, kept);
    w16_line("waiting");
    w16_dec("next", PeekMessage(&msg, hwnd, WM_USER, WM_USER + 9, PM_REMOVE));
    w16_dec("message", msg.message - WM_USER);
    w16_flush();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("window", IsWindow(hwnd));
    w16_flush();

    return 0;
}
