/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINSPOOL.DRV, ours (ADR-251), loaded from its file as a program's DLL: with
 * no printer, EnumPrintersA lists no local one and finds no default one,
 * OpenPrinterA names none, as run 12's Q100PRN found Windows 95 answering,
 * ClosePrinter has no handle to close, and DocumentPropertiesA has nothing
 * to describe. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) int __stdcall OpenPrinterA(char *pPrinterName, void **phPrinter,
                                                 void *pDefault);
__declspec(dllimport) int __stdcall ClosePrinter(void *hPrinter);
__declspec(dllimport) int __stdcall EnumPrintersA(unsigned long Flags, char *Name,
                                                  unsigned long Level, unsigned char *pPrinterEnum,
                                                  unsigned long cbBuf, unsigned long *pcbNeeded,
                                                  unsigned long *pcReturned);
__declspec(dllimport) long __stdcall DocumentPropertiesA(void *hWnd, void *hPrinter,
                                                         char *pDeviceName, void *pDevModeOutput,
                                                         void *pDevModeInput,
                                                         unsigned long fMode);

#define PRINTER_ENUM_DEFAULT 0x00000001UL
#define PRINTER_ENUM_LOCAL 0x00000002UL

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    static char name[] = "HP LaserJet";
    void *printer = (void *) 0x1234;
    unsigned char buffer[64];
    unsigned long needed = 0x1234;
    unsigned long returned = 0x1234;
    int listed;
    int opened;
    unsigned long open_error;
    int closed;
    unsigned long close_error;
    long properties;

    SetLastError(0);
    CALL(opened = OpenPrinterA(name, &printer, 0));
    open_error = GetLastError();
    if (!opened && open_error == 87 && printer == (void *) 0x1234) {
        checks |= APP_WINSPOOL_OPEN;
    }

    SetLastError(0);
    CALL(listed = EnumPrintersA(PRINTER_ENUM_LOCAL, 0, 2, buffer, sizeof(buffer), &needed,
                                &returned));
    if (listed && GetLastError() == 0 && needed == 0 && returned == 0) {
        CALL(listed = EnumPrintersA(PRINTER_ENUM_DEFAULT, 0, 2, buffer, sizeof(buffer), &needed,
                                    &returned));
        if (!listed && GetLastError() == 123) {
            checks |= APP_WINSPOOL_ENUM;
        }
    }

    SetLastError(0);
    CALL(closed = ClosePrinter(0));
    close_error = GetLastError();
    CALL(properties = DocumentPropertiesA(0, 0, name, 0, 0, 0));
    if (!closed && close_error == 6 && properties == -1) {
        checks |= APP_WINSPOOL_CLOSE_PROPERTIES;
    }

    if (stack_balanced) {
        checks |= APP_WINSPOOL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
