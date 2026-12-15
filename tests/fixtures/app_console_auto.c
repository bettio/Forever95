/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console start program: a windowed program that makes the work area as
 * high as the number it is given and then makes itself a console. Its
 * window's font list starts at Auto, and Auto takes the cell by the height
 * the window system gives a new window, so the window comes as Windows 95's
 * came on a work area that high (D2's scan): 6 x 12's from 465 up, 6 x 8's
 * under it, down to a work area lower than the window. It reports what it
 * found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_console_pick.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);

#define SPI_SETWORKAREA 47U
#define WORK_WIDTH 640

/* The console's title, the program's name as it is booted. */
#define WINDOW_TITLE "APP"

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/*
 * The window Windows 95 showed on a work area of each height (D2, w4.LOG):
 * 492 wide whatever the height, and 359 high, 6 x 12's, while the window it
 * was first made as held that, else 259, 6 x 8's. 465 is the lowest work
 * area of 6 x 12; it is left out here because the window system's height
 * for a new window is a pixel under Windows 95's at 465, as at every height
 * whose three quarters round up.
 */
static const struct
{
    int work_height;
    long width;
    long height;
} starts[] = {
    {480, 492, 359}, {466, 492, 359}, {464, 492, 259}, {452, 492, 259}, {232, 492, 259},
};

/* The number the command line ends with, or -1 when it ends with none. */
static int height_asked(void)
{
    const char *line = GetCommandLineA();
    unsigned long end = app_strlen(line);
    unsigned long start = end;
    int height = 0;

    while (start > 0 && line[start - 1] >= '0' && line[start - 1] <= '9') {
        start--;
    }
    if (start == end || start == 0 || line[start - 1] != ' ') {
        return -1;
    }
    for (; start < end; start++) {
        height = 10 * height + (line[start] - '0');
    }

    return height;
}

void mainCRTStartup(void)
{
    RECT work = {0, 0, WORK_WIDTH, 0};
    RECT rect = {0, 0, 0, 0};
    unsigned long checks = 0;
    unsigned int index;
    void *window;
    int ok;

    work.bottom = height_asked();
    CALL(ok = SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0));
    if (ok) {
        CALL(ok = AllocConsole());
    }
    window = ok ? console_pick_window(WINDOW_TITLE) : 0;
    if (window != 0) {
        checks |= APP_AUTO_FOUND;
        CALL(ok = GetWindowRect(window, &rect));
        for (index = 0; index < sizeof(starts) / sizeof(starts[0]); index++) {
            if (ok && starts[index].work_height == work.bottom &&
                rect.right - rect.left == starts[index].width &&
                rect.bottom - rect.top == starts[index].height) {
                checks |= APP_AUTO_START;
            }
        }
    }
    if (stack_balanced) {
        checks |= APP_AUTO_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
