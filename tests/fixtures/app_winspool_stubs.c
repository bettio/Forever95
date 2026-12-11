/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINSPOOL.DRV's printer-installing calls, which ours does not build
 * (ADR-251), each called twice with buffers it could write: each answers a
 * failure, writes nothing, and says once that it was reached. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall AddPortA(char *pName, void *hWnd, char *pMonitorName);
__declspec(dllimport) void *__stdcall AddPrinterA(char *pName, unsigned long Level,
                                                  unsigned char *pPrinter);
__declspec(dllimport) int __stdcall AddPrinterDriverA(char *pName, unsigned long Level,
                                                      unsigned char *pDriverInfo);
__declspec(dllimport) int __stdcall DeletePrinter(void *hPrinter);
__declspec(dllimport) int __stdcall DeletePrinterDriverA(char *pName, char *pEnvironment,
                                                         char *pDriverName);
__declspec(dllimport) int __stdcall EnumPortsA(char *pName, unsigned long Level,
                                               unsigned char *pPorts, unsigned long cbBuf,
                                               unsigned long *pcbNeeded,
                                               unsigned long *pcReturned);
__declspec(dllimport) int __stdcall EnumPrinterDriversA(char *pName, char *pEnvironment,
                                                        unsigned long Level,
                                                        unsigned char *pDriverInfo,
                                                        unsigned long cbBuf,
                                                        unsigned long *pcbNeeded,
                                                        unsigned long *pcReturned);
__declspec(dllimport) int __stdcall GetPrinterDriverDirectoryA(char *pName, char *pEnvironment,
                                                               unsigned long Level,
                                                               unsigned char *pDriverDirectory,
                                                               unsigned long cbBuf,
                                                               unsigned long *pcbNeeded);

#define SENTINEL 0xA5U
#define BUFFER_SIZE 64

static unsigned char buffer[BUFFER_SIZE];
static unsigned long needed;
static unsigned long returned;
static unsigned long before_call;
static int stack_balanced = 1;
static int failed = 1;
static int written_nothing = 1;

static void arm(void)
{
    for (int index = 0; index < BUFFER_SIZE; index++) {
        buffer[index] = SENTINEL;
    }
    needed = 0x5A5A5A5AUL;
    returned = 0x5A5A5A5AUL;
}

static int untouched(void)
{
    for (int index = 0; index < BUFFER_SIZE; index++) {
        if (buffer[index] != SENTINEL) {
            return 0;
        }
    }
    return needed == 0x5A5A5A5AUL && returned == 0x5A5A5A5AUL;
}

#define STUB(expression)                                                                           \
    do {                                                                                           \
        unsigned long answer;                                                                      \
        arm();                                                                                     \
        before_call = app_stack_pointer();                                                         \
        answer = (unsigned long) (expression);                                                     \
        stack_balanced = stack_balanced && before_call == app_stack_pointer();                     \
        failed = failed && answer == 0;                                                            \
        written_nothing = written_nothing && untouched();                                          \
    } while (0)

static void every_call(void)
{
    STUB(AddPortA(0, 0, "Local Port"));
    STUB(AddPrinterA(0, 2, buffer));
    STUB(AddPrinterDriverA(0, 2, buffer));
    STUB(DeletePrinter((void *) 1));
    STUB(DeletePrinterDriverA(0, 0, "Driver"));
    STUB(EnumPortsA(0, 1, buffer, BUFFER_SIZE, &needed, &returned));
    STUB(EnumPrinterDriversA(0, 0, 1, buffer, BUFFER_SIZE, &needed, &returned));
    STUB(GetPrinterDriverDirectoryA(0, 0, 1, buffer, BUFFER_SIZE, &needed));
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    every_call();
    every_call();
    if (failed) {
        checks |= APP_WINSPOOL_STUBS_FAILED;
    }
    if (written_nothing) {
        checks |= APP_WINSPOOL_STUBS_UNWRITTEN;
    }
    if (stack_balanced) {
        checks |= APP_WINSPOOL_STUBS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
