/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M18 module lookup program. It imports one function from LIBA.DLL, which
 * brings LIBB.DLL in behind it, and asks GetModuleHandleA and GetProcAddress
 * about both, about KERNEL32 and about itself. The verdict is its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall LibAAdd(unsigned long a, unsigned long b);

#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_SUPPORTED 50
#define ERROR_MOD_NOT_FOUND 126
#define ERROR_PROC_NOT_FOUND 127

/* LIBA's .def gives LibASecret this ordinal and no name. */
#define LIBA_SECRET_ORDINAL 5

/* Where Windows 95 keeps KERNEL32, and so what its handle is. */
#define KERNEL32_HANDLE ((void *) 0xBFF70000UL)

typedef unsigned long(__stdcall *Secret)(void);

extern const unsigned char __ImageBase[];

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    void *program = CALL(GetModuleHandleA(0));

    if (program == (void *) __ImageBase) {
        checks |= APP_MODULES_GMH_NULL;
    }

    void *self = CALL(GetModuleHandleA("APP.EXE"));

    if (self == program) {
        checks |= APP_MODULES_GMH_PROGRAM;
    }

    /* The handle is right if the export it leads to is the one the IAT holds. */
    void *liba = CALL(GetModuleHandleA("LIBA.DLL"));
    void *add = CALL(GetProcAddress(liba, "LibAAdd"));

    if (liba != 0 && add == (void *) LibAAdd) {
        checks |= APP_MODULES_GMH_NAME;
    }

    void *bare = CALL(GetModuleHandleA("LIBA"));

    if (bare == liba) {
        checks |= APP_MODULES_GMH_NO_EXTENSION;
    }

    void *lower = CALL(GetModuleHandleA("liba.dll"));
    void *pathed = CALL(GetModuleHandleA("C:\\WINDOWS\\LibA.Dll"));

    if (lower == liba && pathed == liba) {
        checks |= APP_MODULES_GMH_CASE;
    }

    /* Loaded only because LIBA imports it, and still a module of the process. */
    void *libb = CALL(GetModuleHandleA("LIBB.DLL"));

    if (libb != 0 && libb != liba) {
        checks |= APP_MODULES_GMH_DEPENDENCY;
    }

    void *missing = CALL(GetModuleHandleA("NOPE.DLL"));
    unsigned long missing_error = CALL(GetLastError());

    if (missing == 0 && missing_error == ERROR_MOD_NOT_FOUND) {
        checks |= APP_MODULES_GMH_MISSING;
    }

    /* Everything from here succeeds, so the last error must still be that one. */
    Secret secret = (Secret) CALL(GetProcAddress(liba, (const char *) LIBA_SECRET_ORDINAL));
    unsigned long kept_error = CALL(GetLastError());

    if (secret != 0 && secret() == 0x005EC2E7UL) {
        checks |= APP_MODULES_GPA_ORDINAL;
    }

    char name[64];
    unsigned long length = CALL(GetModuleFileNameA(liba, name, sizeof(name)));

    if (length == 11 && app_text_equal(name, "C:\\LIBA.DLL")) {
        checks |= APP_MODULES_FILENAME_DLL;
    }

    unsigned long still_error = CALL(GetLastError());

    if (kept_error == ERROR_MOD_NOT_FOUND && still_error == ERROR_MOD_NOT_FOUND) {
        checks |= APP_MODULES_KEEPS_LAST_ERROR;
    }

    void *by_name = CALL(GetProcAddress(liba, "Nope"));
    unsigned long name_error = CALL(GetLastError());
    void *by_ordinal = CALL(GetProcAddress(liba, (const char *) 99));
    unsigned long ordinal_error = CALL(GetLastError());

    if (by_name == 0 && name_error == ERROR_PROC_NOT_FOUND && by_ordinal == 0 &&
        ordinal_error == ERROR_PROC_NOT_FOUND) {
        checks |= APP_MODULES_GPA_MISSING;
    }

    void *stray = CALL(GetProcAddress((void *) 0x12340000UL, "LibAAdd"));
    unsigned long stray_error = CALL(GetLastError());

    if (stray == 0 && stray_error == ERROR_INVALID_HANDLE) {
        checks |= APP_MODULES_GPA_BAD_HANDLE;
    }

    /*
     * Windows 95's KERNEL32 refuses its own ordinals, whether or not the
     * number is one of its functions: 1 is not one here, 374 is GetProcAddress.
     */
    void *kernel32 = CALL(GetModuleHandleA("KERNEL32"));
    void *exit_process = CALL(GetProcAddress(kernel32, "ExitProcess"));
    void *kernel32_ordinal = CALL(GetProcAddress(kernel32, (const char *) 1));
    unsigned long kernel32_error = CALL(GetLastError());
    void *kernel32_known = CALL(GetProcAddress(kernel32, (const char *) 374));
    unsigned long kernel32_known_error = CALL(GetLastError());

    if (kernel32 == KERNEL32_HANDLE && exit_process == (void *) ExitProcess &&
        kernel32_ordinal == 0 && kernel32_error == ERROR_NOT_SUPPORTED && kernel32_known == 0 &&
        kernel32_known_error == ERROR_NOT_SUPPORTED) {
        checks |= APP_MODULES_GPA_KERNEL32;
    }

    if (stack_balanced) {
        checks |= APP_MODULES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
