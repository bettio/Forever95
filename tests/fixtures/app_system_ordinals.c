/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * USER32, GDI32, SHELL32, COMDLG32 and ADVAPI32 imported by Windows 95's own
 * ordinals, as TASKMAN imports SHELL32's unnamed functions, and asked by
 * ordinal through GetProcAddress, as Q80SHL asked them: each import binds
 * where its name does, an ordinal Windows 95 has and nothing here answers is
 * not found, and the second ordinals Windows 95 gives a function (USER32's
 * IsDialogMessage, SHELL32's DragQueryFile and ExtractIconEx, COMDLG32's WEP)
 * name its code. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

/* By ordinal: each DLL's own list numbers these and gives them no name. */
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void __stdcall DragFinish(void *hDrop);
__declspec(dllimport) unsigned long __stdcall CommDlgExtendedError(void);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

/* By name. */
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define SM_CXSCREEN 0
#define WHITE_BRUSH 0
#define ERROR_PROC_NOT_FOUND 127
#define ERROR_NOT_SUPPORTED 50

/* A last error nothing here sets, so a call that keeps it shows. */
#define SENTINEL 0x5A5AUL

#define ORDINAL(n) ((const char *) (unsigned long) (n))

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* GetProcAddress by ordinal: the address, and whether the last error was left alone. */
static void *by_ordinal(void *module, unsigned long ordinal, int *kept)
{
    void *address;

    SetLastError(SENTINEL);
    CALL(address = GetProcAddress(module, ORDINAL(ordinal)));
    *kept = *kept && GetLastError() == SENTINEL;

    return address;
}

/* An ordinal that names nothing here: NULL, and the error asked for. */
static int missing(void *module, unsigned long ordinal, unsigned long error)
{
    void *address;

    SetLastError(SENTINEL);
    CALL(address = GetProcAddress(module, ORDINAL(ordinal)));

    return address == 0 && GetLastError() == error;
}

/* A second ordinal and its name: both the code of the export named after it. */
static int alias(void *module, const char *name, unsigned long ordinal, const char *own)
{
    void *code = GetProcAddress(module, own);
    int kept = 1;

    return code != 0 && GetProcAddress(module, name) == code &&
           by_ordinal(module, ordinal, &kept) == code && kept;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *user32 = GetModuleHandleA("USER32");
    void *gdi32 = GetModuleHandleA("GDI32");
    void *shell32 = LoadLibraryA("SHELL32.DLL");
    void *comdlg32 = LoadLibraryA("COMDLG32.DLL");
    void *advapi32 = GetModuleHandleA("ADVAPI32");
    void *kernel32 = GetModuleHandleA("KERNEL32");
    int kept = 1;
    int metric = 0;
    void *brush = 0;
    unsigned long dialog_error = 1;

    /* Each import bound where its name is, and GetProcAddress by its ordinal finds the same. */
    if ((void *) GetSystemMetrics == GetProcAddress(user32, "GetSystemMetrics") &&
        (void *) GetStockObject == GetProcAddress(gdi32, "GetStockObject") &&
        (void *) DragFinish == GetProcAddress(shell32, "DragFinish") &&
        (void *) CommDlgExtendedError == GetProcAddress(comdlg32, "CommDlgExtendedError") &&
        (void *) RegCloseKey == GetProcAddress(advapi32, "RegCloseKey") &&
        (void *) GetSystemMetrics != 0 && (void *) RegCloseKey != 0) {
        checks |= APP_SYSORD_BOUND;
    }

    CALL(metric = GetSystemMetrics(SM_CXSCREEN));
    CALL(brush = GetStockObject(WHITE_BRUSH));
    CALL(dialog_error = CommDlgExtendedError());
    if (metric == 640 && brush != 0 && dialog_error == 0) {
        checks |= APP_SYSORD_CALLED;
    }

    if (by_ordinal(user32, 289, &kept) == (void *) GetSystemMetrics &&
        by_ordinal(gdi32, 294, &kept) == (void *) GetStockObject &&
        by_ordinal(shell32, 42, &kept) == (void *) DragFinish &&
        by_ordinal(comdlg32, 5, &kept) == (void *) CommDlgExtendedError &&
        by_ordinal(advapi32, 151, &kept) == (void *) RegCloseKey && kept) {
        checks |= APP_SYSORD_BY_ORDINAL;
    }

    /*
     * GDI32 #100 is unnamed, SHELL32 starts at #2 and #253 is an empty slot,
     * ADVAPI32 #1 is AbortSystemShutdownA, which nothing here has; KERNEL32
     * refuses its own ordinals with 50 (Q80SHL ord; ADR-164).
     */
    if (missing(gdi32, 100, ERROR_PROC_NOT_FOUND) && missing(shell32, 1, ERROR_PROC_NOT_FOUND) &&
        missing(shell32, 253, ERROR_PROC_NOT_FOUND) &&
        missing(shell32, 1218, ERROR_PROC_NOT_FOUND) &&
        missing(user32, 581, ERROR_PROC_NOT_FOUND) &&
        missing(comdlg32, 21, ERROR_PROC_NOT_FOUND) &&
        missing(advapi32, 1, ERROR_PROC_NOT_FOUND) && missing(kernel32, 50, ERROR_NOT_SUPPORTED)) {
        checks |= APP_SYSORD_MISSES;
    }

    if (alias(user32, "IsDialogMessage", 341, "IsDialogMessageA") &&
        alias(shell32, "DragQueryFile", 44, "DragQueryFileA") &&
        alias(shell32, "ExtractIconEx", 135, "ExtractIconExA") &&
        alias(shell32, "SHGetPathFromIDList", 221, "SHGetPathFromIDListA") &&
        alias(comdlg32, "WEP", 20, "GetFileTitleA")) {
        checks |= APP_SYSORD_ALIASES;
    }

    if (stack_balanced) {
        checks |= APP_SYSORD_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
