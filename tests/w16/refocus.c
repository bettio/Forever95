/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window whose procedure passes its activation on to another: where the
 * activation and the focus are after SetFocus and SetActiveWindow of it, or of
 * a child of it, and what they answer; and the windows that take no focus.
 */
#include "kit.h"

const char w16_name[] = "W16REFOC";

static HWND first;
static HWND hub;
static HWND other;
static HWND child;
static HWND grand;
static int passing;

static const char *which(HWND hwnd)
{
    return hwnd == NULL    ? "none"
           : hwnd == first ? "first"
           : hwnd == hub   ? "hub"
           : hwnd == other ? "other"
           : hwnd == child ? "child"
           : hwnd == grand ? "grand"
                           : "?";
}

LRESULT FAR PASCAL __export W16HubProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (hwnd == hub && msg == WM_ACTIVATE && wp != WA_INACTIVE && passing == 1) {
        SetActiveWindow(other);
        return 0;
    }
    if (hwnd == hub && msg == WM_ACTIVATE && wp != WA_INACTIVE && passing == 2) {
        SetFocus(other);
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static HWND made(const char *title, DWORD style, HWND parent)
{
    return CreateWindow("W16Hub", title, style | WS_VISIBLE, 10, 10, 60, 40, parent, NULL,
                        (HINSTANCE) w16_init[5], NULL);
}

static void told(const char *tag, HWND answer)
{
    w16_line(tag);
    w16_dec("passing", passing);
    w16_text("answer", which(answer));
    w16_text("active", which(GetActiveWindow()));
    w16_text("focus", which(GetFocus()));
    w16_flush();
    passing = 0;
    SetFocus(first);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    int how;

    wc.lpfnWndProc = W16HubProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = "W16Hub";
    RegisterClass(&wc);
    hub = made("hub", WS_POPUP, NULL);
    child = made("child", WS_CHILD, hub);
    other = made("other", WS_POPUP, hub);
    first = made("first", WS_POPUP, NULL);
    SetFocus(first);
    for (how = 0; how < 3; how++) {
        passing = how;
        told("focus", SetFocus(hub));
        passing = how;
        told("child", SetFocus(child));
        passing = how;
        told("active", SetActiveWindow(hub));
        passing = how;
        BringWindowToTop(hub);
        told("top", NULL);
    }
    /* A window that takes no focus is not activated for it. */
    EnableWindow(hub, FALSE);
    told("disabled", SetFocus(child));
    told("disabled", SetFocus(hub));
    EnableWindow(hub, TRUE);
    EnableWindow(child, FALSE);
    told("child_disabled", SetFocus(child));
    EnableWindow(child, TRUE);
    ShowWindow(hub, SW_SHOWMINNOACTIVE);
    told("icon", SetFocus(child));
    ShowWindow(hub, SW_RESTORE);
    SetFocus(first);

    /* A child that was given to the desktop, and one in it. */
    SetParent(child, NULL);
    grand = made("grand", WS_CHILD, child);
    told("desktop", SetFocus(child));
    told("desktop", SetFocus(grand));
    SetParent(child, hub);
    told("back", SetFocus(grand));
    DestroyWindow(first);
    DestroyWindow(hub);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
