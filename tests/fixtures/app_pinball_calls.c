/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The calls NT 4.0's 3D Pinball needs before it can run, answered as Windows
 * 95 answers with no MIDI device (ADR-395): MCI's open of the sequencer with
 * Pinball's own song is refused, no device installed, and gives no device;
 * playing and closing a device no open gave are refused, no such device.
 * The screen keeps its one mode (ADR-396): no mode, and its own 640 by 480
 * at 32 bits, are taken, while 8 bits or 800 by 600 are a bad mode; and the
 * static colours of a palette it does not have cannot be given up. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long dwCallback;
    unsigned int wDeviceID;
    const char *lpstrDeviceType;
    const char *lpstrElementName;
    const char *lpstrAlias;
} MCI_OPEN_PARMSA;

__declspec(dllimport) unsigned long __stdcall mciSendCommandA(unsigned int IDDevice,
                                                              unsigned int uMsg,
                                                              unsigned long fdwCommand,
                                                              unsigned long dwParam);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned int __stdcall SetSystemPaletteUse(void *hdc, unsigned int uUsage);

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_OPEN_TYPE 0x00002000UL
#define MCI_OPEN_ELEMENT 0x00000200UL
#define MCIERR_INVALID_DEVICE_ID 257UL
#define MCIERR_DEVICE_NOT_INSTALLED 306UL
#define NO_DEVICE 0xD0D0U

/* DEVMODEA as Windows 95 lays it out: 148 bytes, dmSize at 36, dmFields at 40, the mode at 104. */
#define DEVMODE_BYTES 148
#define DM_BITSPERPEL 0x00040000UL
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define CDS_TEST 0x00000002UL
#define DISP_CHANGE_SUCCESSFUL 0L
#define DISP_CHANGE_BADMODE (-2L)
#define SYSPAL_ERROR 0U
#define SYSPAL_NOSTATIC 2U

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

/* ChangeDisplaySettingsA's answer for a mode of @p width by @p height at @p bits, tested only. */
static long tried(unsigned long width, unsigned long height, unsigned long bits)
{
    unsigned char mode[DEVMODE_BYTES];
    long answer;

    app_fill(mode, 0, sizeof(mode));
    mode[36] = DEVMODE_BYTES;
    put32(mode + 40, DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT);
    put32(mode + 104, bits);
    put32(mode + 108, width);
    put32(mode + 112, height);
    CALL(answer = ChangeDisplaySettingsA(mode, CDS_TEST));

    return answer;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    MCI_OPEN_PARMSA open;
    unsigned long answer;
    unsigned long played;
    unsigned long closed;

    app_fill(&open, 0, sizeof(open));
    open.wDeviceID = NO_DEVICE;
    open.lpstrDeviceType = "sequencer";
    open.lpstrElementName = "PINBALL.MID";
    CALL(answer = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT,
                                  (unsigned long) &open));
    if (answer == MCIERR_DEVICE_NOT_INSTALLED && open.wDeviceID == NO_DEVICE) {
        checks |= APP_PINBALL_MCI_OPEN;
    }
    CALL(played = mciSendCommandA(1, MCI_PLAY, 0, 0));
    CALL(closed = mciSendCommandA(1, MCI_CLOSE, 0, 0));
    if (played == MCIERR_INVALID_DEVICE_ID && closed == MCIERR_INVALID_DEVICE_ID) {
        checks |= APP_PINBALL_MCI_NO_DEVICE;
    }
    CALL(answer = ChangeDisplaySettingsA(0, 0));
    if (answer == DISP_CHANGE_SUCCESSFUL && tried(640, 480, 32) == DISP_CHANGE_SUCCESSFUL &&
        tried(640, 480, 8) == DISP_CHANGE_BADMODE && tried(800, 600, 32) == DISP_CHANGE_BADMODE) {
        checks |= APP_PINBALL_DISPLAY;
    }
    {
        void *screen;
        unsigned int usage;

        CALL(screen = GetDC(0));
        CALL(usage = SetSystemPaletteUse(screen, SYSPAL_NOSTATIC));
        CALL(ReleaseDC(0, screen));
        if (screen != 0 && usage == SYSPAL_ERROR) {
            checks |= APP_PINBALL_PALETTE;
        }
    }
    if (stack_balanced) {
        checks |= APP_PINBALL_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
