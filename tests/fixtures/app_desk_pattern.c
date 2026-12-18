/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The desktop's pattern (ADR-406): eight numbers set it, each row's set bits
 * black over the desktop's colour from the screen's top left; kept, WIN.INI's
 * [Desktop] Pattern= holds the string, which NULL reads back; "(None)", and a
 * string that is not eight numbers, take it away. It reports what it found
 * in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                                const char *lpKeyName,
                                                                const char *lpDefault,
                                                                char *lpReturnedString,
                                                                unsigned long nSize);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define SPI_SETDESKPATTERN 21U
#define SPIF_UPDATEINIFILE 0x0001U
#define COLOR_BACKGROUND 1
#define BLACK 0x00000000UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long desktop_colour;

static int set(const char *pattern, unsigned int flags)
{
    int done;

    CALL(done = SystemParametersInfoA(SPI_SETDESKPATTERN, 0, (void *) pattern, flags));

    return done;
}

static unsigned long pixel(int x, int y)
{
    void *dc;
    unsigned long seen;

    CALL(dc = GetDC(0));
    CALL(seen = GetPixel(dc, x, y));
    CALL(ReleaseDC(0, dc));

    return seen;
}

static int kept(const char *expected)
{
    char value[64];

    CALL(GetProfileStringA("Desktop", "Pattern", "", value, sizeof(value)));

    return app_text_equal(value, expected);
}

/* Each row's set bits black, the first at the left, from the screen's top left. */
static int sets(void)
{
    return set("170 85 170 85 170 85 170 85", 0) && pixel(0, 0) == BLACK &&
           pixel(1, 0) == desktop_colour && pixel(0, 1) == desktop_colour &&
           pixel(1, 1) == BLACK && pixel(16, 8) == BLACK && kept("");
}

/* Kept, the string is WIN.INI's; a pattern set unkept leaves it; NULL reads it back. */
static int keeps(void)
{
    return set("255 0 0 0 0 0 0 0", SPIF_UPDATEINIFILE) && kept("255 0 0 0 0 0 0 0") &&
           pixel(3, 0) == BLACK && pixel(3, 1) == desktop_colour &&
           set("(None)", 0) && pixel(3, 0) == desktop_colour && kept("255 0 0 0 0 0 0 0") &&
           set(0, 0) && pixel(3, 0) == BLACK;
}

/* "(None)" kept as such; a string that is not eight numbers takes the pattern away too. */
static int takes_away(void)
{
    return set("(None)", SPIF_UPDATEINIFILE) && kept("(None)") && pixel(0, 0) == desktop_colour &&
           set("255 255 255 255 255 255 255 255", 0) && pixel(5, 5) == BLACK &&
           set("1 2 3", 0) && pixel(5, 5) == desktop_colour &&
           set("255 255 255 255 255 255 255 256", 0) && pixel(5, 5) == desktop_colour;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(desktop_colour = GetSysColor(COLOR_BACKGROUND));
    if (sets()) {
        checks |= APP_PATTERN_SET;
    }
    if (keeps()) {
        checks |= APP_PATTERN_KEPT;
    }
    if (takes_away()) {
        checks |= APP_PATTERN_NONE;
    }
    if (stack_balanced) {
        checks |= APP_PATTERN_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
