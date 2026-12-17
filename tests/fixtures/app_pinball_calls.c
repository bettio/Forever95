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
 * playing and closing a device no open gave are refused, no such device. It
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

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_OPEN_TYPE 0x00002000UL
#define MCI_OPEN_ELEMENT 0x00000200UL
#define MCIERR_INVALID_DEVICE_ID 257UL
#define MCIERR_DEVICE_NOT_INSTALLED 306UL
#define NO_DEVICE 0xD0D0U

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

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
    if (stack_balanced) {
        checks |= APP_PINBALL_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
