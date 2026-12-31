/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window put where a WINDOWPLACEMENT says and shown as it says, the place
 * of the large window with it; the arrows of its scroll bars put out; its DC
 * by each kind of flag; and what a class has as words, set. Where an icon
 * lies is its shell's to say, and no line has it.
 */
#include "kit.h"

const char w16_name[] = "W16WPLC";

static void place_of(const char *tag, HWND hwnd)
{
    WINDOWPLACEMENT place;
    RECT rect;

    place.length = sizeof(place);
    GetWindowPlacement(hwnd, &place);
    GetWindowRect(hwnd, &rect);
    w16_line(tag);
    w16_dec("flags", place.flags);
    w16_dec("show", place.showCmd);
    w16_dec("max", place.ptMaxPosition.y);
    w16_dec("left", place.rcNormalPosition.left);
    w16_dec("bottom", place.rcNormalPosition.bottom);
    w16_dec("there", IsIconic(hwnd) || rect.left == place.rcNormalPosition.left);
    w16_dec("icon", IsIconic(hwnd));
    w16_dec("zoom", IsZoomed(hwnd));
    w16_dec("seen", IsWindowVisible(hwnd));
    w16_flush();
}

static BOOL put(HWND hwnd, UINT length, UINT flags, UINT show, int left, int bottom)
{
    WINDOWPLACEMENT place;

    place.length = length;
    place.flags = flags;
    place.showCmd = show;
    place.ptMinPosition.x = 30;
    place.ptMinPosition.y = 40;
    place.ptMaxPosition.x = -1;
    place.ptMaxPosition.y = -1;
    SetRect(&place.rcNormalPosition, left, 20, left + 150, bottom);

    return SetWindowPlacement(hwnd, &place);
}

static void placed(HWND hwnd)
{
    w16_line("refused");
    w16_dec("small", put(hwnd, 20, 0, SW_SHOWNORMAL, 11, 99));
    w16_dec("nought", put(hwnd, 0, 0, SW_SHOWNORMAL, 11, 99));
    w16_dec("none", put(NULL, sizeof(WINDOWPLACEMENT), 0, SW_SHOWNORMAL, 11, 99));
    w16_dec("null", SetWindowPlacement(hwnd, NULL));
    w16_flush();
    w16_line("answers");
    w16_dec("hidden", put(hwnd, sizeof(WINDOWPLACEMENT), 0, SW_HIDE, 60, 120));
    w16_flush();
    place_of("hidden", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), 0, SW_SHOWNOACTIVATE, 70, 130);
    place_of("shown", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), WPF_SETMINPOSITION, SW_SHOWMINNOACTIVE, 80, 140);
    place_of("icon", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), 0, SW_SHOWNORMAL, 90, 150);
    place_of("back", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), 0, SW_MINIMIZE, 100, 160);
    place_of("minimize", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), WPF_RESTORETOMAXIMIZED, SW_SHOWMINIMIZED, 90, 150);
    place_of("to_large", hwnd);
    put(hwnd, sizeof(WINDOWPLACEMENT), 0, SW_SHOWNORMAL, 90, 150);
    place_of("normal", hwnd);
}

static void arrows(HWND hwnd)
{
    HWND bar = CreateWindow("SCROLLBAR", "", WS_CHILD | SBS_VERT, 0, 0, 16, 60, hwnd, (HMENU) 7,
                            (HINSTANCE) w16_init[5], NULL);

    SetScrollRange(bar, SB_CTL, 0, 10, FALSE);
    w16_line("arrows");
    w16_dec("off", EnableScrollBar(bar, SB_CTL, ESB_DISABLE_BOTH) != 0);
    w16_dec("window_off", IsWindowEnabled(bar));
    w16_dec("again", EnableScrollBar(bar, SB_CTL, ESB_DISABLE_BOTH));
    w16_dec("on", EnableScrollBar(bar, SB_CTL, ESB_ENABLE_BOTH));
    w16_dec("window_on", IsWindowEnabled(bar));
    w16_dec("on_again", EnableScrollBar(bar, SB_CTL, ESB_ENABLE_BOTH));
    w16_dec("frame", EnableScrollBar(hwnd, SB_VERT, ESB_DISABLE_UP));
    w16_dec("frame_again", EnableScrollBar(hwnd, SB_VERT, ESB_DISABLE_UP));
    w16_dec("null", EnableScrollBar(NULL, SB_VERT, ESB_DISABLE_UP));
    w16_flush();
}

/* Where a DC's origin lies in the window, and what it may draw on. */
static void dc_of(const char *tag, HWND hwnd, HRGN region, DWORD flags)
{
    HDC hdc = GetDCEx(hwnd, region, flags);
    RECT window;
    RECT box;
    DWORD origin;

    w16_line(tag);
    w16_dec("made", hdc != NULL);
    if (hdc != NULL) {
        GetWindowRect(hwnd, &window);
        origin = GetDCOrg(hdc);
        w16_dec("x", (int) LOWORD(origin) - window.left);
        w16_dec("y", (int) HIWORD(origin) - window.top);
        w16_dec("kind", GetClipBox(hdc, &box));
        w16_dec("left", box.left);
        w16_dec("top", box.top);
        w16_dec("right", box.right);
        w16_dec("bottom", box.bottom);
        w16_dec("gone", ReleaseDC(hwnd, hdc));
    }
    w16_flush();
}

static void contexts(HINSTANCE instance)
{
    HWND hwnd = CreateWindow("W16Wplc", "d", WS_POPUP | WS_BORDER | WS_VISIBLE | WS_CLIPCHILDREN,
                             200, 100, 102, 52, NULL, NULL, instance, NULL);
    HWND child = CreateWindow("W16Wplc", "", WS_CHILD | WS_VISIBLE, 60, 0, 40, 50, hwnd, (HMENU) 1,
                              instance, NULL);
    RECT at;
    HRGN part;

    dc_of("client", hwnd, NULL, DCX_CACHE);
    dc_of("whole", hwnd, NULL, DCX_CACHE | DCX_WINDOW);
    dc_of("children", hwnd, NULL, DCX_CACHE | DCX_CLIPCHILDREN);
    dc_of("child", child, NULL, DCX_CACHE | DCX_CLIPSIBLINGS);
    GetWindowRect(hwnd, &at);
    part = CreateRectRgn(at.left + 11, at.top + 6, at.left + 31, at.top + 26);
    dc_of("inside", hwnd, part, DCX_CACHE | DCX_INTERSECTRGN);
    dc_of("nobody", NULL, NULL, DCX_CACHE | DCX_WINDOW);
    DestroyWindow(hwnd);
}

static void class_words(HWND hwnd)
{
    HBRUSH gray = GetStockObject(GRAY_BRUSH);
    HCURSOR cross = LoadCursor(NULL, IDC_CROSS);

    w16_line("class");
    w16_dec("brush", SetClassWord(hwnd, GCW_HBRBACKGROUND, (WORD) gray) == COLOR_WINDOW + 1);
    w16_dec("brush_now", GetClassWord(hwnd, GCW_HBRBACKGROUND) == (WORD) gray);
    w16_dec("cursor", SetClassWord(hwnd, GCW_HCURSOR, (WORD) cross));
    w16_dec("cursor_now", GetClassWord(hwnd, GCW_HCURSOR) == (WORD) cross);
    w16_dec("icon", SetClassWord(hwnd, GCW_HICON, (WORD) LoadIcon(NULL, IDI_HAND)));
    w16_dec("icon_now", GetClassWord(hwnd, GCW_HICON) == (WORD) LoadIcon(NULL, IDI_HAND));
    w16_hex("style", SetClassWord(hwnd, GCW_STYLE, CS_DBLCLKS), 4);
    w16_hex("style_now", GetClassWord(hwnd, GCW_STYLE), 4);
    w16_flush();
    w16_line("own_words");
    w16_hex("first", SetClassWord(hwnd, 0, 0x1234), 4);
    w16_hex("third", SetClassWord(hwnd, 4, 0x5678), 4);
    w16_hex("second", SetClassWord(hwnd, 2, 0x9ABC), 4);
    w16_hex("long", GetClassLong(hwnd, 0), 8);
    w16_hex("last", GetClassWord(hwnd, 4), 4);
    w16_hex("again", SetClassWord(hwnd, 2, 0), 4);
    w16_hex("first", GetClassWord(hwnd, 0), 4);
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HWND hwnd;

    wc.style = CS_HREDRAW;
    wc.lpfnWndProc = DefWindowProc;
    wc.cbClsExtra = 6;
    wc.cbWndExtra = 4;
    wc.hInstance = instance;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W16Wplc";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16Wplc", "w", WS_OVERLAPPEDWINDOW | WS_VSCROLL, 40, 50, 200, 100, NULL,
                        NULL, instance, NULL);
    placed(hwnd);
    arrows(hwnd);
    contexts(instance);
    class_words(hwnd);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
