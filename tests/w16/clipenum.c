/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What the clipboard holds, counted and format by format, and whose it is:
 * empty, with two formats of the program's own, closed, and its owner gone.
 */
#include "kit.h"

const char w16_name[] = "W16CLPEN";

static UINT first;
static UINT second;

static const char *which(UINT format)
{
    return format == 0        ? "none"
           : format == first  ? "first"
           : format == second ? "second"
                              : "another";
}

static void put(UINT format)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 16);

    lstrcpy(GlobalLock(block), "data");
    GlobalUnlock(block);
    SetClipboardData(format, block);
}

static void told(const char *tag, HWND owner)
{
    w16_line(tag);
    w16_dec("count", CountClipboardFormats());
    w16_text("next", which(EnumClipboardFormats(0)));
    w16_text("then", which(EnumClipboardFormats(first)));
    w16_text("last", which(EnumClipboardFormats(second)));
    w16_text("owner", GetClipboardOwner() == NULL    ? "none"
                      : GetClipboardOwner() == owner ? "window"
                                                     : "another");
    w16_flush();
}

int w16_main(void)
{
    HWND hwnd = CreateWindow("STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                             (HINSTANCE) w16_init[5], NULL);

    first = RegisterClipboardFormat("W16First");
    second = RegisterClipboardFormat("W16Second");
    OpenClipboard(hwnd);
    EmptyClipboard();
    told("empty", hwnd);
    put(first);
    put(second);
    told("two", hwnd);
    CloseClipboard();
    told("closed", hwnd);
    DestroyWindow(hwnd);
    OpenClipboard(NULL);
    told("gone", hwnd);
    EmptyClipboard();
    CloseClipboard();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
