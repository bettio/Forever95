/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINSPOOL.DRV, our own, in ring 3 (ADR-251), with Windows 95's ordinals for
 * the calls MFC30 imports. There is no printer here, so each answers as
 * Windows 95 answers when it has none (PROVISIONAL: B7's Q100PRN).
 */

#include "win32.h"

#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PRINTER_NAME 1801

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

/* No printer has any name: FALSE, the handle left as it was. */
BOOL WINAPI OpenPrinterA(char *pPrinterName, HANDLE *phPrinter, void *pDefault)
{
    (void) pPrinterName;
    (void) phPrinter;
    (void) pDefault;
    SetLastError(ERROR_INVALID_PRINTER_NAME);

    return FALSE;
}

/* No handle OpenPrinterA gave can exist. */
BOOL WINAPI ClosePrinter(HANDLE hPrinter)
{
    (void) hPrinter;
    SetLastError(ERROR_INVALID_HANDLE);

    return FALSE;
}

/* With no printer there are no properties: -1, as for a failure. */
LONG WINAPI DocumentPropertiesA(HWND hWnd, HANDLE hPrinter, char *pDeviceName, void *pDevModeOutput,
                                void *pDevModeInput, DWORD fMode)
{
    (void) hWnd;
    (void) hPrinter;
    (void) pDeviceName;
    (void) pDevModeOutput;
    (void) pDevModeInput;
    (void) fMode;
    SetLastError(ERROR_INVALID_HANDLE);

    return -1;
}
