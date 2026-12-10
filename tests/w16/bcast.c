/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HWND_BROADCAST from 16-bit code, after W2's Q102BC16: a registered
 * message, its name matched without case, sent to every top-level window,
 * visible, hidden, disabled and owned, never a child, in z-order, the top
 * first, wParam and lParam as given and InSendMessage 0 for the thread's
 * own send; posted, to every one but the owned; each call answering 1.
 * WM_WININICHANGE broadcast with a section's name brings each window the
 * name, converted as a send to one window converts it.
 */
#include "kit.h"

const char w16_name[] = "W16BCAST";

#define WINDOWS 5

static UINT message;
static HWND windows[WINDOWS];
static int got_send[WINDOWS];
static int got_post[WINDOWS];
static int order[WINDOWS];
static int order_count;
static WPARAM seen_wp;
static LPARAM seen_lp;
static BOOL seen_insend = 2;
static int posting;
static int got_section;

static int index_of(HWND hwnd)
{
    int i;

    for (i = 0; i < WINDOWS; i++) {
        if (windows[i] == hwnd) {
            return i;
        }
    }
    return -1;
}

LRESULT FAR PASCAL __export W16BcastProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_WININICHANGE) {
        if (lp != 0 && lstrcmp((LPCSTR) lp, "intl") == 0) {
            got_section++;
        }
        return 0;
    }
    if (msg == message && message != 0) {
        int i = index_of(hwnd);

        if (i >= 0 && posting) {
            got_post[i] = 1;
        } else if (i >= 0) {
            got_send[i] = 1;
            if (order_count < WINDOWS) {
                order[order_count++] = i;
            }
            seen_wp = wp;
            seen_lp = lp;
            seen_insend = InSendMessage();
        }
        return 0x1234;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

static HWND make(DWORD style, HWND parent, int id)
{
    return CreateWindow("W16BCAST", "Broadcast", style, 10 + 20 * id, 10 + 20 * id, 120, 60,
                        parent, (style & WS_CHILD) ? (HMENU) id : NULL, (HINSTANCE) w16_init[5],
                        NULL);
}

int w16_main(void)
{
    WNDCLASS wc;
    MSG m;
    HWND z;
    int k;
    int same = 1;

    wc.style = 0;
    wc.lpfnWndProc = W16BcastProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16BCAST";
    RegisterClass(&wc);
    message = RegisterWindowMessage("W16_BCAST");
    w16_line("registered");
    w16_dec("same", RegisterWindowMessage("w16_bcast") == message);
    w16_flush();

    /* top, hidden, disabled, owned by the top, a child of the top */
    windows[0] = make(WS_OVERLAPPED | WS_VISIBLE, NULL, 0);
    windows[1] = make(WS_OVERLAPPED, NULL, 1);
    windows[2] = make(WS_OVERLAPPED | WS_VISIBLE | WS_DISABLED, NULL, 2);
    windows[3] = make(WS_POPUP | WS_VISIBLE, windows[0], 3);
    windows[4] = make(WS_CHILD | WS_VISIBLE, windows[0], 4);

    w16_line("sent");
    w16_dec("answer", (int) SendMessage(HWND_BROADCAST, message, 0xABCD, 0x12345678L));
    w16_dec("top", got_send[0]);
    w16_dec("hidden", got_send[1]);
    w16_dec("disabled", got_send[2]);
    w16_dec("owned", got_send[3]);
    w16_dec("child", got_send[4]);
    w16_hex("wp", seen_wp, 4);
    w16_hex("lp", seen_lp, 8);
    w16_dec("insend", seen_insend);
    w16_flush();

    /* The order the windows were sent to, against the z-order GetWindow walks. */
    k = 0;
    for (z = GetWindow(GetDesktopWindow(), GW_CHILD); z != NULL; z = GetWindow(z, GW_HWNDNEXT)) {
        int i = index_of(z);

        if (i >= 0 && i < 4) {
            if (k >= order_count || order[k] != i) {
                same = 0;
            }
            k++;
        }
    }
    w16_line("order");
    w16_dec("count", order_count);
    w16_dec("z_order", same && k == order_count);
    w16_flush();

    posting = 1;
    w16_line("posted");
    w16_dec("answer", PostMessage(HWND_BROADCAST, message, 1, 2L));
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
    w16_dec("top", got_post[0]);
    w16_dec("hidden", got_post[1]);
    w16_dec("disabled", got_post[2]);
    w16_dec("owned", got_post[3]);
    w16_dec("child", got_post[4]);
    w16_flush();

    w16_line("section");
    w16_dec("answer", (int) SendMessage(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM) (LPCSTR) "intl"));
    w16_dec("windows", got_section);
    w16_flush();

    DestroyWindow(windows[3]);
    DestroyWindow(windows[2]);
    DestroyWindow(windows[1]);
    DestroyWindow(windows[0]);
    return 16;
}
