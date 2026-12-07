/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINSPOOL.DRV, our own, in ring 3 (ADR-251), with Windows 95's ordinals for
 * the calls MFC30 imports and for EnumPrintersA, which programs look up to
 * see whether there is a printer. There is none here, so each answers as
 * Windows 95 answers when it has none (Q100PRN; PROVISIONAL where it did not
 * measure).
 */

#include "win32.h"

#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INVALID_NAME 123
#define PRINTER_ENUM_DEFAULT 0x00000001

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

/* No printer has any name: FALSE, the handle left as it was, ERROR_INVALID_PARAMETER (Q100PRN). */
BOOL WINAPI OpenPrinterA(char *pPrinterName, HANDLE *phPrinter, void *pDefault)
{
    (void) pPrinterName;
    (void) phPrinter;
    (void) pDefault;
    SetLastError(ERROR_INVALID_PARAMETER);

    return FALSE;
}

/*
 * The printers there are: none. The local ones are TRUE with none and the
 * last error 0, the default one FALSE with ERROR_INVALID_NAME, each with
 * both counts 0 (Q100PRN). Other flags answer as the local ones
 * (PROVISIONAL).
 */
BOOL WINAPI EnumPrintersA(DWORD Flags, char *Name, DWORD Level, BYTE *pPrinterEnum, DWORD cbBuf,
                          DWORD *pcbNeeded, DWORD *pcReturned)
{
    (void) Name;
    (void) Level;
    (void) pPrinterEnum;
    (void) cbBuf;
    if (pcbNeeded != 0) {
        *pcbNeeded = 0;
    }
    if (pcReturned != 0) {
        *pcReturned = 0;
    }
    if ((Flags & PRINTER_ENUM_DEFAULT) != 0) {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    SetLastError(0);

    return TRUE;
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
