/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-271: a process's own low megabyte, which real-mode code addresses. It
 * comes zeroed and writable, ends at 1 MiB, where the kernel's pages begin and
 * a read faults; asked for again, it is the same megabyte; and a child has
 * none of it, so a null pointer there faults as before. Each check is a bit
 * of the exit code (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct
{
    unsigned long ContextFlags;
    unsigned char rest[0xB4];
    unsigned long Eip;
} CONTEXT;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);

#define SYSCALL_LOW_MEGABYTE 0xF02AUL
#define CONTINUE_EXECUTION 0
#define INFINITE 0xFFFFFFFFUL
#define MEGABYTE 0x00100000UL
#define CHILD_EXIT 0x55UL

static unsigned long faults;
static unsigned long fault_address;

static unsigned long low_megabyte(void)
{
    unsigned long answer = SYSCALL_LOW_MEGABYTE;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

/* Every fault here is a two-byte read through EAX: note it and go on past it. */
static unsigned long __cdecl skipping_handler(EXCEPTION_RECORD *record, Frame *frame,
                                              CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    faults++;
    fault_address = record->ExceptionInformation[1];
    context->Eip += 2;

    return CONTINUE_EXECUTION;
}

/* Whether a byte read at @p address faulted. */
static int read_faults(unsigned long address)
{
    unsigned long before = faults;

    __asm__ __volatile__("movb (%%eax), %%cl" : : "a"(address) : "ecx", "memory");

    return faults == before + 1UL && fault_address == address;
}

static int is_child(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    return length >= 6 && app_text_equal(line + length - 6, "/child");
}

static int child_right(void)
{
    static char line[] = "\"C:\\APP.EXE\" /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return code == CHILD_EXIT;
}

void mainCRTStartup(void)
{
    volatile unsigned char *low = (volatile unsigned char *) 0x500UL;
    volatile unsigned char *middle = (volatile unsigned char *) 0x80000UL;
    volatile unsigned long *last = (volatile unsigned long *) (MEGABYTE - 4UL);
    unsigned long checks = 0;
    Frame frame;

    frame.handler = skipping_handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&frame) : "memory");

    if (is_child()) {
        ExitProcess(read_faults(0x500UL) ? CHILD_EXIT : 1UL);
    }

    if (read_faults(0x500UL) && low_megabyte() == 0) {
        checks |= APP_V86L_GIVEN;
    }
    if (*low == 0 && *middle == 0 && *last == 0) {
        checks |= APP_V86L_ZEROED;
    }
    *low = 0x5A;
    *middle = 0xA5;
    *last = 0x12345678UL;
    if (*low == 0x5A && *middle == 0xA5 && *last == 0x12345678UL) {
        checks |= APP_V86L_WRITABLE;
    }
    if (read_faults(MEGABYTE)) {
        checks |= APP_V86L_BOUNDED;
    }
    if (low_megabyte() == 0 && *low == 0x5A && *last == 0x12345678UL) {
        checks |= APP_V86L_AGAIN;
    }
    if (child_right()) {
        checks |= APP_V86L_CHILD;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
