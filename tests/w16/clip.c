/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clipboard for 16-bit code: text and registered formats as blocks that
 * become the clipboard's, a bitmap by its handle, and the chain of viewers.
 */
#include "kit.h"

const char w16_name[] = "W16CLIP";

static char text[80];
static int draws;
static int destroys;

static HGLOBAL block_of(const char *what)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, lstrlen(what) + 1);

    lstrcpy(GlobalLock(block), what);
    GlobalUnlock(block);

    return block;
}

LRESULT FAR PASCAL __export W16ClipProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_DRAWCLIPBOARD:
        draws++;
        return 0;
    case WM_DESTROYCLIPBOARD:
        destroys++;
        return 0;
    case WM_CHANGECBCHAIN:
        w16_line("chain");
        w16_dec("removed", (HWND) wp != NULL);
        w16_dec("next", LOWORD(lp));
        w16_dec("high", HIWORD(lp));
        w16_flush();
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static void texts(HWND hwnd)
{
    HGLOBAL block = block_of("Sixteen bits");
    HGLOBAL got;

    w16_line("opened");
    w16_dec("open", OpenClipboard(hwnd));
    w16_dec("empty", EmptyClipboard());
    w16_dec("before", IsClipboardFormatAvailable(CF_TEXT));
    w16_dec("same", SetClipboardData(CF_TEXT, block) == block);
    w16_dec("after", IsClipboardFormatAvailable(CF_TEXT));
    w16_dec("bitmap", IsClipboardFormatAvailable(CF_BITMAP));
    w16_dec("still", GetClipboardData(CF_TEXT) == block);
    w16_dec("close", CloseClipboard());
    w16_dec("again", CloseClipboard());
    w16_flush();

    w16_line("text");
    w16_dec("shut", GetClipboardData(CF_TEXT) != NULL);
    OpenClipboard(hwnd);
    got = GetClipboardData(CF_TEXT);
    w16_dec("got", got != NULL);
    lstrcpyn(text, GlobalLock(got), sizeof(text));
    GlobalUnlock(got);
    w16_text("text", text);
    w16_dec("twice", GetClipboardData(CF_TEXT) == got);
    got = GetClipboardData(CF_OEMTEXT);
    w16_dec("oem", got != NULL);
    lstrcpyn(text, GlobalLock(got), sizeof(text));
    GlobalUnlock(got);
    w16_text("oemtext", text);
    w16_dec("none", GetClipboardData(CF_DIB) != NULL);
    CloseClipboard();
    w16_flush();
}

static void registered(HWND hwnd)
{
    UINT format = RegisterClipboardFormat("W16 Clip Format");
    HGLOBAL block = block_of("own");
    HGLOBAL got;

    w16_line("format");
    w16_dec("high", format >= 0xC000);
    w16_dec("same", RegisterClipboardFormat("w16 clip format") == format);
    w16_dec("length", GetClipboardFormatName(format, text, sizeof(text)));
    w16_text("name", text);
    w16_dec("short", GetClipboardFormatName(format, text, 5));
    w16_text("part", text);
    w16_dec("text", GetClipboardFormatName(CF_TEXT, text, sizeof(text)));
    OpenClipboard(hwnd);
    w16_dec("set", SetClipboardData(format, block) == block);
    got = GetClipboardData(format);
    lstrcpyn(text, GlobalLock(got), sizeof(text));
    GlobalUnlock(got);
    w16_text("data", text);
    w16_dec("text_kept", IsClipboardFormatAvailable(CF_TEXT));
    CloseClipboard();
    w16_flush();
}

static void bitmaps(HWND hwnd)
{
    HDC screen = GetDC(hwnd);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 20, 10);
    HBITMAP was = SelectObject(hdc, bitmap);
    HBITMAP got;
    BITMAP facts;

    PatBlt(hdc, 0, 0, 20, 10, WHITENESS);
    SetPixel(hdc, 3, 4, RGB(255, 0, 0));
    SelectObject(hdc, was);
    w16_line("bitmap");
    OpenClipboard(hwnd);
    EmptyClipboard();
    w16_dec("same", SetClipboardData(CF_BITMAP, bitmap) == bitmap);
    got = GetClipboardData(CF_BITMAP);
    w16_dec("got", got != NULL);
    GetObject(got, sizeof(facts), &facts);
    w16_dec("width", facts.bmWidth);
    w16_dec("height", facts.bmHeight);
    was = SelectObject(hdc, got);
    w16_hex("pixel", GetPixel(hdc, 3, 4), 6);
    w16_hex("other", GetPixel(hdc, 4, 4), 6);
    SelectObject(hdc, was);
    CloseClipboard();
    w16_dec("dib", IsClipboardFormatAvailable(CF_DIB));
    w16_dec("text", IsClipboardFormatAvailable(CF_TEXT));
    w16_flush();
    DeleteDC(hdc);
    ReleaseDC(hwnd, screen);
}

static void chain(HWND hwnd, HWND second)
{
    HWND next;

    draws = 0;
    next = SetClipboardViewer(hwnd);
    w16_line("viewer");
    w16_dec("next", next != NULL);
    w16_dec("told", draws);
    w16_dec("first", SetClipboardViewer(second) == hwnd);
    w16_dec("told2", draws);
    OpenClipboard(hwnd);
    EmptyClipboard();
    SetClipboardData(CF_TEXT, block_of("seen"));
    CloseClipboard();
    w16_dec("told3", draws);
    w16_flush();
    ChangeClipboardChain(hwnd, next);
    ChangeClipboardChain(second, next);
    w16_line("left");
    w16_dec("destroys", destroys);
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HWND hwnd;
    HWND second;

    wc.lpfnWndProc = W16ClipProc;
    wc.hInstance = instance;
    wc.lpszClassName = "W16Clip";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16Clip", "Clip", WS_POPUP, 10, 20, 200, 150, NULL, NULL, instance, NULL);
    second = CreateWindow("W16Clip", "Two", WS_POPUP, 10, 20, 20, 15, NULL, NULL, instance, NULL);
    texts(hwnd);
    registered(hwnd);
    bitmaps(hwnd);
    chain(hwnd, second);
    DestroyWindow(second);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
