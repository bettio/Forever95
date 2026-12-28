/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M18 LoadLibraryA and FreeLibrary program. It loads the LIBC and LIBD
 * chain itself, twice over, frees it, loads it again, and tries the loads that
 * must fail. Each DllMain in the chain records its attach in LIBD and writes
 * its letter at detach, lower case because a load the program asked for passes
 * a NULL lpReserved. The verdict is its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall LibBTwice(unsigned long value);

#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define ERROR_DLL_NOT_FOUND 1157
#define ERROR_BAD_EXE_FORMAT 193
#define ERROR_DLL_INIT_FAILED 1114

#define INFINITE 0xFFFFFFFFUL

#define KERNEL32_HANDLE ((void *) 0xBFF70000UL)

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

static void *out;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* What LIBD has recorded, read through the handle a fresh GetModuleHandleA gives. */
static int attached_dependency_first(void)
{
    void *libd = CALL(GetModuleHandleA("LIBD.DLL"));
    volatile unsigned long *sequence =
        (volatile unsigned long *) CALL(GetProcAddress(libd, "LibDSequence"));
    volatile unsigned long *length =
        (volatile unsigned long *) CALL(GetProcAddress(libd, "LibDSequenceLen"));

    return sequence != 0 && length != 0 && *length == 2 && sequence[0] == 'd' && sequence[1] == 'c';
}

static void write_text(const char *text)
{
    unsigned long written;
    CALL(WriteFile(out, text, app_strlen(text), &written, 0));
}

/*
 * Twenty-four DLLs held at once, more than a process's module table once
 * took (16): LIBB.DLL's bytes under twenty-four names, each moved from the
 * base the first of them took.
 */
static int load_many(void)
{
    char name[] = "MANY00.DLL";
    void *held[24];
    int right = 1;
    int i;

    for (i = 0; i < 24; i++) {
        name[4] = (char) ('0' + (i + 1) / 10);
        name[5] = (char) ('0' + (i + 1) % 10);
        held[i] = CALL(LoadLibraryA(name));
        right = right && held[i] != 0;
    }
    for (i = 0; i < 24; i++) {
        if (held[i] != 0) {
            CALL(FreeLibrary(held[i]));
        }
    }
    return right;
}

/* The library is let go by a thread in its own code, which ends there with the code it gave. */
static int freed_by_its_thread(void)
{
    unsigned long code = 0;
    unsigned long id;
    void *libd = CALL(LoadLibraryA("LIBD.DLL"));
    void *leave = CALL(GetProcAddress(libd, "LibDLeave"));

    write_text("THREAD=");
    void *thread = CALL(CreateThread(0, 0, leave, libd, 0, &id));
    CALL(WaitForSingleObject(thread, INFINITE));
    CALL(GetExitCodeThread(thread, &code));
    write_text("\r\n");
    CALL(CloseHandle(thread));

    void *left = CALL(GetModuleHandleA("LIBD.DLL"));

    return leave != 0 && code == 7 && left == 0;
}

void mainCRTStartup(void)
{
    out = CALL(GetStdHandle(STD_OUTPUT_HANDLE));

    void *none = CALL(LoadLibraryA(0));
    unsigned long none_error = CALL(GetLastError());

    if (none == 0 && none_error == ERROR_INVALID_PARAMETER) {
        checks |= APP_LOADLIB_LOAD_NULL;
    }

    void *missing = CALL(LoadLibraryA("NOPE.DLL"));
    unsigned long missing_error = CALL(GetLastError());

    if (missing == 0 && missing_error == ERROR_DLL_NOT_FOUND) {
        checks |= APP_LOADLIB_LOAD_MISSING;
    }

    /* A file that is there but is not a PE image at all. */
    void *text = CALL(LoadLibraryA("TEXT.DLL"));
    unsigned long text_error = CALL(GetLastError());
    void *text_left = CALL(GetModuleHandleA("TEXT.DLL"));

    if (text == 0 && text_error == ERROR_BAD_EXE_FORMAT && text_left == 0) {
        checks |= APP_LOADLIB_LOAD_NOT_DLL;
    }

    void *refused = CALL(LoadLibraryA("LIBF.DLL"));
    unsigned long refused_error = CALL(GetLastError());
    void *refused_left = CALL(GetModuleHandleA("LIBF.DLL"));

    if (refused == 0 && refused_error == ERROR_DLL_INIT_FAILED && refused_left == 0) {
        checks |= APP_LOADLIB_LOAD_INIT_FAILED;
    }

    void *first = CALL(LoadLibraryA("LIBC.DLL"));

    if (first != 0 && attached_dependency_first()) {
        checks |= APP_LOADLIB_LOAD_ATTACH;
    }

    /* The same module, counted twice and attached once. */
    void *second = CALL(LoadLibraryA("libc"));

    if (second == first && attached_dependency_first()) {
        checks |= APP_LOADLIB_LOAD_TWICE_SAME;
    }

    int freed_once = CALL(FreeLibrary(second));
    void *still = CALL(GetModuleHandleA("LIBC.DLL"));

    if (freed_once && still == first) {
        checks |= APP_LOADLIB_FREE_KEEPS_LOADED;
    }

    /* The detaches write between these two, so the line shows their order. */
    write_text("FREE=");
    int freed = CALL(FreeLibrary(first));
    write_text("\r\n");

    void *gone_c = CALL(GetModuleHandleA("LIBC.DLL"));
    void *gone_d = CALL(GetModuleHandleA("LIBD.DLL"));

    if (freed && gone_c == 0 && gone_d == 0) {
        checks |= APP_LOADLIB_FREE_UNLOADS;
    }

    /* A fresh image: LIBD's record starts empty again rather than at four. */
    void *again = CALL(LoadLibraryA("LIBC.DLL"));

    if (again != 0 && attached_dependency_first()) {
        checks |= APP_LOADLIB_RELOAD_AFTER_FREE;
    }

    write_text("AGAIN=");
    CALL(FreeLibrary(again));
    write_text("\r\n");

    /* LIBB came with the program, so loading it finds it and freeing it cannot unload it. */
    void *static_libb = CALL(GetModuleHandleA("LIBB.DLL"));
    void *loaded_libb = CALL(LoadLibraryA("LIBB.DLL"));
    void *twice = CALL(GetProcAddress(loaded_libb, "LibBTwice"));

    if (loaded_libb != 0 && loaded_libb == static_libb && twice == (void *) LibBTwice) {
        checks |= APP_LOADLIB_LOAD_STATIC_SAME;
    }

    int freed_static = CALL(FreeLibrary(loaded_libb));
    int freed_static_again = CALL(FreeLibrary(loaded_libb));
    void *static_left = CALL(GetModuleHandleA("LIBB.DLL"));
    unsigned long doubled = CALL(LibBTwice(21));

    if (freed_static && freed_static_again && static_left == static_libb && doubled == 42) {
        checks |= APP_LOADLIB_FREE_STATIC_STAYS;
    }

    int stray = CALL(FreeLibrary((void *) 0x12340000UL));
    unsigned long stray_error = CALL(GetLastError());

    if (!stray && stray_error == ERROR_INVALID_HANDLE) {
        checks |= APP_LOADLIB_FREE_BAD;
    }

    void *kernel32 = CALL(LoadLibraryA("kernel32.dll"));
    int kernel32_freed = CALL(FreeLibrary(kernel32));

    if (kernel32 == KERNEL32_HANDLE && kernel32_freed) {
        checks |= APP_LOADLIB_LOAD_KERNEL32;
    }

    if (load_many()) {
        checks |= APP_LOADLIB_LOAD_MANY;
    }
    if (freed_by_its_thread()) {
        checks |= APP_LOADLIB_FREE_BY_THREAD;
    }
    if (stack_balanced) {
        checks |= APP_LOADLIB_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
