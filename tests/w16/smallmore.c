/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Small calls that a few programs make: letters' widths, how polygons are
 * filled and pictures shrunk, fonts from files that are not there, the kind of
 * keyboard, what waits in the queue, network drives where there are none, and
 * pointers into a block of more than 64 KB.
 */
#include "kit.h"

const char w16_name[] = "W16SMORE";

static void drawing(HDC dc)
{
    int widths[4];
    int at;
    BOOL same = TRUE;

    w16_line("widths");
    w16_dec("done", GetCharWidth(dc, 'A', 'D', widths));
    for (at = 0; at < 4; at++) {
        char letter = (char) ('A' + at);

        same = same && widths[at] == LOWORD(GetTextExtent(dc, &letter, 1));
    }
    w16_dec("same", same);
    w16_dec("nodc", GetCharWidth(NULL, 'A', 'D', widths));
    w16_flush();
    w16_line("modes");
    w16_dec("fill", GetPolyFillMode(dc));
    w16_dec("was", SetPolyFillMode(dc, WINDING));
    w16_dec("is", GetPolyFillMode(dc));
    w16_dec("nodc", GetPolyFillMode(NULL));
    w16_dec("stretch", GetStretchBltMode(dc));
    (void) SetStretchBltMode(dc, COLORONCOLOR);
    w16_dec("set", GetStretchBltMode(dc));
    w16_dec("nodc", GetStretchBltMode(NULL));
    w16_flush();
    w16_line("colours");
    w16_dec("updated", UpdateColors(dc));
    w16_hex("ratio", GetAspectRatioFilter(dc), 8);
    w16_flush();
}

static void fonts(void)
{
    w16_line("fonts");
    w16_dec("added", AddFontResource("C:\\NOSUCH.FON"));
    w16_dec("removed", RemoveFontResource("C:\\NOSUCH.FON"));
    w16_dec("made", CreateScalableFontResource(0, "C:\\NOSUCH.FOT", "C:\\NOSUCH.TTF", NULL));
    w16_flush();
}

static void network(const char *name)
{
    char remote[32];
    UINT size = sizeof(remote);

    remote[0] = '\0';
    w16_line("network");
    w16_text("of", name);
    w16_hex("answer", WNetGetConnection((LPSTR) name, remote, &size), 4);
    w16_text("is", remote);
    w16_flush();
}

static void queue(void)
{
    HWND window = CreateWindow("STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                               (HINSTANCE) w16_init[5], NULL);
    MSG message;
    DWORD first, second;

    while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
    }
    (void) GetQueueStatus(QS_ALLINPUT);
    PostMessage(window, WM_USER, 0, 0L);
    first = GetQueueStatus(QS_POSTMESSAGE);
    second = GetQueueStatus(QS_POSTMESSAGE);
    w16_line("queue");
    w16_hex("first", first, 8);
    w16_hex("second", second, 8);
    while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
    }
    w16_hex("after", GetQueueStatus(QS_POSTMESSAGE), 8);
    w16_dec("extra", GetMessageExtraInfo());
    w16_flush();
    DestroyWindow(window);
}

static WORD own_cs(void);
#pragma aux own_cs = "mov ax, cs" value[ax];

static void pointers(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, 100000L);
    BYTE _huge *at = (BYTE _huge *) GlobalLock(block);

    w16_line("pointers");
    w16_dec("all", IsBadHugeReadPtr(at, 100000L));
    w16_dec("write", IsBadHugeWritePtr(at, 100000L));
    w16_dec("over", IsBadHugeReadPtr(at, 200000L));
    w16_dec("second", IsBadHugeReadPtr(MAKELP(HIWORD((DWORD) at) + 8, 0), 34000L));
    w16_dec("past", IsBadHugeReadPtr(MAKELP(HIWORD((DWORD) at) + 8, 0), 40000L));
    w16_dec("null", IsBadHugeReadPtr(NULL, 1L));
    w16_dec("none", IsBadHugeReadPtr(NULL, 0L));
    w16_dec("code", IsBadHugeReadPtr(MAKELP(own_cs(), 0), 16L));
    w16_dec("codewrite", IsBadHugeWritePtr(MAKELP(own_cs(), 0), 16L));
    w16_flush();
    GlobalUnlock(block);
    GlobalFree(block);
}

int w16_main(void)
{
    HDC dc = CreateCompatibleDC(NULL);

    drawing(dc);
    DeleteDC(dc);
    fonts();
    w16_line("keyboard");
    w16_dec("type", GetKeyboardType(0));
    w16_dec("kind", GetKeyboardType(1));
    w16_dec("keys", GetKeyboardType(2));
    w16_dec("other", GetKeyboardType(3));
    w16_dec("page", GetKBCodePage());
    w16_flush();
    network("C:");
    network("D:");
    network("Z:");
    network("LPT1:");
    network("LPT1");
    network("nothing");
    queue();
    pointers();
    DirectedYield(GetCurrentTask());
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
