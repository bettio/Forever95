/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a program hears of things that are not there, a serial port and the
 * outlines of a raster face among them, and small calls beside: capitals,
 * the clipboard's window, a heap's size, a region taken out of a DC.
 */
#include "kit.h"

const char w16_name[] = "W16ABSNT";

static void clip(const char *tag, HDC dc, int kind)
{
    RECT box;
    int left = GetClipBox(dc, &box);

    w16_line(tag);
    w16_dec("kind", kind);
    w16_dec("box", left);
    w16_dec("l", box.left);
    w16_dec("t", box.top);
    w16_dec("r", box.right);
    w16_dec("b", box.bottom);
    w16_flush();
}

int w16_main(void)
{
    static MAT2 as_is = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    COMSTAT stat;
    DCB dcb;
    GLYPHMETRICS metrics;
    KERNINGPAIR pairs[4];
    WNDCLASS wc;
    RECT box;
    HWND hwnd;
    HDC dc;
    UINT size;
    char text[80];
    int i, used = 0;

    w16_line("port");
    w16_dec("open", OpenComm("COM9", 128, 128));
    w16_dec("close", CloseComm(7));
    w16_dec("read", ReadComm(7, text, 4));
    w16_dec("write", WriteComm(7, text, 4));
    w16_dec("error", GetCommError(7, &stat));
    w16_dec("state", GetCommState(7, &dcb));
    dcb.Id = 7;
    w16_dec("set", SetCommState(&dcb));
    w16_dec("flush", FlushComm(7, 0));
    w16_flush();
    w16_line("port2");
    w16_dec("char", TransmitCommChar(7, 'a'));
    w16_dec("unget", UngetCommChar(7, 'a'));
    w16_dec("break", SetCommBreak(7));
    w16_dec("clear", ClearCommBreak(7));
    w16_dec("mask", SetCommEventMask(7, EV_RXCHAR) != NULL);
    w16_dec("events", GetCommEventMask(7, EV_RXCHAR));
    w16_dec("notify", EnableCommNotification(7, NULL, 1, 1));
    w16_flush();
    w16_line("port3");
    w16_hex("escape", EscapeCommFunction(7, SETDTR), 8);
    w16_hex("com", EscapeCommFunction(7, GETMAXCOM), 8);
    w16_hex("lpt", EscapeCommFunction(7, GETMAXLPT), 8);
    w16_dec("cancel", WNetCancelConnection("Q:", FALSE));
    w16_flush();

    dc = GetDC(NULL);
    SelectObject(dc, CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0,
                                VARIABLE_PITCH | FF_SWISS, "MS Sans Serif"));
    w16_line("raster");
    w16_hex("data", GetFontData(dc, 0, 0, NULL, 0), 8);
    w16_hex("glyph", GetGlyphOutline(dc, 'a', GGO_METRICS, &metrics, 0, NULL, &as_is), 8);
    w16_dec("pairs", GetKerningPairs(dc, 4, pairs));
    w16_dec("pens", EnumObjects(dc, OBJ_PEN, (GOBJENUMPROC) DefWindowProc, NULL));
    w16_dec("other", EnumObjects(dc, 5, (GOBJENUMPROC) DefWindowProc, NULL));
    w16_hex("swap", SetSwapAreaSize(0x7000), 8);
    w16_flush();
    ReleaseDC(NULL, dc);

    for (i = 1; i < 256; i++) {
        int upper = IsCharUpper((char) i) != 0;

        if (upper != (i > 1 && IsCharUpper((char) (i - 1)) != 0)) {
            used += wsprintf(text + used, "%d%s", i, (LPSTR) (upper ? "-" : " "));
        }
    }
    w16_line("capitals");
    w16_text("from-past", text);
    w16_flush();

    wc.style = 0;
    wc.lpfnWndProc = DefWindowProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16ABSNT";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16ABSNT", "absent", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 200, NULL, NULL,
                        wc.hInstance, NULL);
    SetWindowPos(hwnd, NULL, 0, 0, 208, 127, SWP_NOMOVE | SWP_NOZORDER);
    UpdateWindow(hwnd);
    dc = GetDC(hwnd);
    clip("clean", dc, ExcludeUpdateRgn(dc, hwnd));
    SetRect(&box, 0, 0, 120, 100);
    InvalidateRect(hwnd, &box, FALSE);
    clip("half", dc, ExcludeUpdateRgn(dc, hwnd));
    InvalidateRect(hwnd, NULL, FALSE);
    clip("all", dc, ExcludeUpdateRgn(dc, hwnd));
    w16_line("still");
    w16_dec("update", GetUpdateRect(hwnd, &box, FALSE));
    w16_dec("bad", ExcludeUpdateRgn(dc, (HWND) 0x7777));
    w16_flush();
    ReleaseDC(hwnd, dc);
    SetRect(&box, 0, 0, 120, 100);
    ValidateRect(hwnd, NULL);
    InvalidateRect(hwnd, &box, FALSE);
    dc = GetWindowDC(hwnd);
    clip("frame", dc, ExcludeUpdateRgn(dc, hwnd));
    w16_line("hole");
    GetWindowRect(hwnd, &box);
    w16_dec("frame", RectVisible(dc, &box) != 0);
    SetRect(&box, 4, 23, 60, 60);
    w16_dec("update", RectVisible(dc, &box) != 0);
    SetRect(&box, 130, 23, 160, 60);
    w16_dec("rest", RectVisible(dc, &box) != 0);
    /* Where the client area lies in the window decides these two. */
    SetRect(&box, 0, 0, 3, 20);
    w16_dec("corner", RectVisible(dc, &box) != 0);
    SetRect(&box, 121, 101, 123, 122);
    w16_dec("edge", RectVisible(dc, &box) != 0);
    w16_flush();
    ReleaseDC(hwnd, dc);

    w16_line("clipboard");
    w16_dec("nobody", GetOpenClipboardWindow() != NULL);
    OpenClipboard(hwnd);
    w16_dec("open", GetOpenClipboardWindow() == hwnd);
    CloseClipboard();
    w16_dec("closed", GetOpenClipboardWindow() != NULL);
    ReplyMessage(5);
    size = LocalShrink(NULL, 0);
    w16_dec("heap", size > 0);
    w16_dec("same", size == LocalShrink(NULL, 0));
    DebugBreak();
    w16_flush();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
