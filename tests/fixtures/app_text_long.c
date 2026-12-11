/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI's text calls past 256 bytes (ADR-285): a 277-character extent is its
 * two parts' extents together, as Windows 95 measured it (Q102WTXT); the end
 * of a 1,000-character TextOutA lands where it should; ExtTextOutA's 300
 * advances place its last character; TabbedTextOutA's 400 characters are as
 * wide as their extent. And DrawTextA's DT_CALCRECT counts the space a word
 * break takes when the line still fits with it, Q102WTXT's six widths in the
 * default GUI font. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) int __stdcall DrawTextA(void *hdc, const char *lpchText, int cchText,
                                              RECT *lprc, unsigned int format);
__declspec(dllimport) void *__stdcall GetStockObject(int i);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall TabbedTextOutA(void *hDC, int X, int Y, const char *lpString,
                                                    int nCount, int nTabPositions,
                                                    const int *lpnTabStopPositions,
                                                    int nTabOrigin);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int x, int y, int w, int h,
                                           unsigned long rop);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long color);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int mode);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int x, int y, const char *lpString,
                                             int c);
__declspec(dllimport) int __stdcall ExtTextOutA(void *hdc, int x, int y, unsigned int options,
                                                const void *lprect, const char *lpString,
                                                unsigned int c, const int *lpDx);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                          SIZE *psizl);

#define WHITENESS 0x00FF0062UL
#define DEFAULT_GUI_FONT 17
#define DT_WORDBREAK 0x0010U
#define DT_CALCRECT 0x0400U
#define DT_NOPREFIX 0x0800U
#define TRANSPARENT 1
#define BLACK 0x000000UL
#define WIDE 200
#define HIGH 20
#define LONG_TEXT 1000
#define SPACED 300
#define ADVANCE 10
#define TABBED 400

static char text[LONG_TEXT + 1];
static int advances[SPACED];

/* A text of @p length letters, upper case, so that every one leaves ink. */
static const char *letters(int length)
{
    for (int at = 0; at < length; at++) {
        text[at] = (char) ('A' + at % 26);
    }
    text[length] = '\0';

    return text;
}

static int extent(void *dc, const char *string, int count)
{
    SIZE size;

    size.cx = -1;
    size.cy = -1;

    return GetTextExtentPoint32A(dc, string, count, &size) ? (int) size.cx : -1;
}

/* Any ink in the columns [left, right) of the bitmap. */
static int ink_between(void *dc, int left, int right)
{
    for (int x = left; x < right; x++) {
        for (int y = 0; y < HIGH; y++) {
            if ((GetPixel(dc, x, y) & 0xFFFFFFUL) == BLACK) {
                return 1;
            }
        }
    }

    return 0;
}

/*
 * Q102WTXT's breaks, widths from "aaa bbb" and a space as the probe made
 * them: 21 wide in four lines one short of the two words, the two words
 * alone until their space fits, then with it.
 */
static int break_blank_right(void *dc)
{
    void *old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int word2 = extent(dc, "aaa bbb", 7);
    int space = extent(dc, " ", 1);
    int widths[6];
    int rights[6];
    int heights[6];
    int right = word2 > 0 && space > 0;

    widths[0] = word2 - 1;
    widths[1] = word2;
    widths[2] = word2 + 1;
    widths[3] = word2 + space;
    widths[4] = word2 + space + 1;
    widths[5] = word2 + 2 * space;
    for (int index = 0; index < 6; index++) {
        RECT rect = {0, 0, widths[index], 0};

        heights[index] = DrawTextA(dc, "aaa bbb ccc ddd", -1, &rect,
                                   DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        rights[index] = (int) rect.right;
    }
    right = right && rights[0] == extent(dc, "aaa ", 4) && heights[0] == 4 * heights[1] / 2 &&
            rights[1] == word2 && rights[2] == word2 && rights[3] == word2 + space &&
            rights[4] == word2 + space && rights[5] == word2 + space;
    SelectObject(dc, old);

    return right;
}

static void blank(void *dc)
{
    PatBlt(dc, 0, 0, WIDE, HIGH, WHITENESS);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, WIDE, HIGH);
    void *old;
    int whole;
    int head;

    if (screen == 0 || dc == 0 || bitmap == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    old = SelectObject(dc, bitmap);
    SetTextColor(dc, BLACK);
    SetBkMode(dc, TRANSPARENT);

    /* 277 characters: the first 200 and the other 77 side by side, no kerning in a raster face. */
    letters(277);
    whole = extent(dc, text, 277);
    if (whole > 0 && whole == extent(dc, text, 200) + extent(dc, text + 200, 77)) {
        checks |= APP_TEXT_LONG_EXTENT;
    }

    /* The last ten of 1,000 drawn from where the first 990 end, left of the bitmap. */
    letters(LONG_TEXT);
    head = extent(dc, text, LONG_TEXT - 10);
    blank(dc);
    if (head > 0 && TextOutA(dc, 10 - head, 0, text, LONG_TEXT) &&
        ink_between(dc, 10, 10 + extent(dc, text + LONG_TEXT - 10, 10))) {
        checks |= APP_TEXT_LONG_DRAWN;
    }

    /* 300 characters 10 apart: the last one's cell starts 2,990 from the first's, nothing after. */
    for (int at = 0; at < SPACED; at++) {
        advances[at] = ADVANCE;
    }
    blank(dc);
    if (ExtTextOutA(dc, 50 - (SPACED - 1) * ADVANCE, 0, 0, 0, letters(SPACED), SPACED,
                    advances) &&
        ink_between(dc, 50, 50 + ADVANCE) && !ink_between(dc, 50 + 2 * ADVANCE, WIDE)) {
        checks |= APP_TEXT_LONG_DX;
    }

    /* TabbedTextOutA answers its run's width: all 400 characters' with no tabs in them. */
    letters(TABBED);
    blank(dc);
    if ((TabbedTextOutA(dc, -10000, 0, text, TABBED, 0, 0, 0) & 0xFFFF) ==
        (unsigned long) extent(dc, text, TABBED)) {
        checks |= APP_TEXT_LONG_TABBED;
    }

    if (break_blank_right(dc)) {
        checks |= APP_TEXT_LONG_BREAK_BLANK;
    }

    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(0, screen);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
