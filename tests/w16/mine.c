/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Windows 95's WinMine asks of USER and GDI past the rest: the tick
 * count by its old name, GetCurrentTime; an accelerator table from the
 * module's resources, and keys translated through it into the window's
 * WM_COMMAND; and a DIB's rows set onto a memory DC, read back.
 */
#include "kit.h"

const char w16_name[] = "W16MINE";

static WPARAM command;

LRESULT FAR PASCAL __export W16MineWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_COMMAND) {
        command = wp;
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

/* A DIB of 4 by 2 at 4 bits: red, green, blue and white at the bottom, the other way on top. */
static struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colors[16];
} info;
static BYTE bits[8] = {0x01, 0x23, 0, 0, 0x32, 0x10, 0, 0};

static void time_line(void)
{
    DWORD tick = GetTickCount();
    DWORD now = GetCurrentTime();

    w16_line("time");
    w16_dec("current_is_tick", now >= tick && now - tick < 1000);
    w16_flush();
}

static void accel_line(HINSTANCE instance, HWND hwnd)
{
    HACCEL table = LoadAccelerators(instance, "KEYS");
    MSG msg;

    msg.hwnd = hwnd;
    msg.message = WM_KEYDOWN;
    msg.wParam = VK_F2;
    msg.lParam = 0x003C0001L;
    msg.time = 0;
    msg.pt.x = 0;
    msg.pt.y = 0;
    w16_line("accel");
    w16_dec("loaded", table != NULL);
    w16_dec("translated", TranslateAccelerator(hwnd, table, &msg));
    w16_dec("command", command);
    command = 0;
    msg.message = WM_CHAR;
    msg.wParam = 'a';
    w16_dec("char_translated", TranslateAccelerator(hwnd, table, &msg));
    w16_dec("char_command", command);
    w16_flush();
    command = 0;
    msg.message = WM_KEYDOWN;
    msg.wParam = VK_F3;
    w16_line("accel_other");
    w16_dec("other_translated", TranslateAccelerator(hwnd, table, &msg));
    w16_dec("other_command", command);
    w16_dec("none_missing", LoadAccelerators(instance, "NONE") == NULL);
    w16_flush();
}

static void dib_line(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 8, 8);
    HBITMAP old;
    int rows;

    ReleaseDC(NULL, screen);
    old = SelectObject(dc, bitmap);
    info.header.biSize = sizeof(BITMAPINFOHEADER);
    info.header.biWidth = 4;
    info.header.biHeight = 2;
    info.header.biPlanes = 1;
    info.header.biBitCount = 4;
    info.header.biCompression = BI_RGB;
    info.colors[0].rgbRed = 255;
    info.colors[1].rgbGreen = 255;
    info.colors[2].rgbBlue = 255;
    info.colors[3].rgbRed = 255;
    info.colors[3].rgbGreen = 255;
    info.colors[3].rgbBlue = 255;
    rows = SetDIBitsToDevice(dc, 1, 1, 4, 2, 0, 0, 0, 2, bits, (BITMAPINFO FAR *) &info,
                             DIB_RGB_COLORS);
    w16_line("dib");
    w16_dec("rows", rows);
    w16_hex("top_left", GetPixel(dc, 1, 1), 8);
    w16_hex("top_right", GetPixel(dc, 4, 1), 8);
    w16_hex("bottom_left", GetPixel(dc, 1, 2), 8);
    w16_hex("bottom_second", GetPixel(dc, 2, 2), 8);
    w16_flush();
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;

    wc.style = 0;
    wc.lpfnWndProc = W16MineWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16MINE";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16MINE", "W16MINE", WS_OVERLAPPED, 0, 0, 100, 50, NULL, NULL, instance,
                        NULL);
    time_line();
    accel_line(instance, hwnd);
    dib_line();
    DestroyWindow(hwnd);
    return 15;
}
