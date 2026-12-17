/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-332: 0Ah's template keys with keys written into a console before its
 * DOS program starts. This program makes a console, writes into its input
 * the keys TEMPLATE.EXE's lines read, and runs C:\DOS\TEMPLATE.EXE with the
 * console as its standard handles, so that DOS echoes onto the screen.
 * TEMPLATE.EXE writes each line DOS gave it into C:\TEMPLATE.TXT, which this
 * program then prints. It reports in its exit status (ADR-029):
 * TEMPLATE.EXE's end with its 10.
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
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

typedef struct
{
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short UnicodeChar;
    unsigned long dwControlKeyState;
} KEY_EVENT_RECORD;

typedef struct
{
    unsigned short EventType;
    KEY_EVENT_RECORD KeyEvent;
} INPUT_RECORD;

__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteConsoleInputA(void *hConsoleInput,
                                                       const INPUT_RECORD *lpBuffer,
                                                       unsigned long nLength,
                                                       unsigned long *lpNumberOfEventsWritten);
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
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
#define KEY_EVENT 1U
#define ENHANCED_KEY 0x0100UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define TEMPLATE_CODE 10UL
#define STARTF_USESTDHANDLES 0x100UL

void mainCRTStartup(void);

/* A key's press or release: its virtual key, its scan code, whether it is a grey key. */
typedef struct
{
    unsigned char vk;
    unsigned char scan;
    unsigned char grey;
    unsigned char down;
} Typed;

/*
 * The template keys, a line each: "dir"; F3; F1 F1; "x" F3; Del F3; "abc";
 * F2 "c"; F4 "b" F3; Ins "x" F3; "zz" Esc F3; "pq" F5 F3. Del and Ins are the
 * keypad's, with Num Lock off.
 */
#define KEY(vk, scan) {vk, scan, 0, 1}, {vk, scan, 0, 0}
#define ENTER KEY(0x0D, 0x1C)
/* clang-format off */
static const Typed typed[] = {
    KEY(0x44, 0x20), KEY(0x49, 0x17), KEY(0x52, 0x13), ENTER,
    KEY(0x72, 0x3D), ENTER,
    KEY(0x70, 0x3B), KEY(0x70, 0x3B), ENTER,
    KEY(0x58, 0x2D), KEY(0x72, 0x3D), ENTER,
    KEY(0x2E, 0x53), KEY(0x72, 0x3D), ENTER,
    KEY(0x41, 0x1E), KEY(0x42, 0x30), KEY(0x43, 0x2E), ENTER,
    KEY(0x71, 0x3C), KEY(0x43, 0x2E), ENTER,
    KEY(0x73, 0x3E), KEY(0x42, 0x30), KEY(0x72, 0x3D), ENTER,
    KEY(0x2D, 0x52), KEY(0x58, 0x2D), KEY(0x72, 0x3D), ENTER,
    KEY(0x5A, 0x2C), KEY(0x5A, 0x2C), KEY(0x1B, 0x01), KEY(0x72, 0x3D), ENTER,
    KEY(0x50, 0x19), KEY(0x51, 0x10), KEY(0x74, 0x3F), KEY(0x72, 0x3D), ENTER,
};
/* clang-format on */

#define TYPED (sizeof(typed) / sizeof(typed[0]))

static INPUT_RECORD records[TYPED];
static char lines[2048];

void mainCRTStartup(void)
{
    static char line[] = "C:\\DOS\\TEMPLATE.EXE /O:C:\\TEMPLATE.TXT";
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};
    unsigned long got = 0;
    void *printed;
        STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long written = 0;
    unsigned long code = 0;
    unsigned long checks = 0;
    void *input;
    void *output;

    AllocConsole();
    input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, &inherited,
                        OPEN_EXISTING, 0, 0);
    output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, &inherited,
                         OPEN_EXISTING, 0, 0);
    app_fill(records, 0, sizeof(records));
    for (unsigned long i = 0; i < TYPED; i++) {
        records[i].EventType = KEY_EVENT;
        records[i].KeyEvent.bKeyDown = typed[i].down;
        records[i].KeyEvent.wRepeatCount = 1;
        records[i].KeyEvent.wVirtualKeyCode = typed[i].vk;
        records[i].KeyEvent.wVirtualScanCode = typed[i].scan;
        records[i].KeyEvent.dwControlKeyState = typed[i].grey ? ENHANCED_KEY : 0;
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = output;
    startup.hStdError = output;
    if (WriteConsoleInputA(input, records, TYPED, &written) && written == TYPED &&
        CreateProcessA(0, line, 0, 0, 1, 0, 0, 0, &startup, &process)) {
        if (WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == TEMPLATE_CODE) {
            checks |= APP_DOS_TEMPLATE_RAN;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    printed = CreateFileA("C:\\TEMPLATE.TXT", GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
    if (printed != (void *) -1) {
        if (ReadFile(printed, lines, sizeof(lines), &got, 0)) {
            app_write(GetStdHandle(STD_OUTPUT_HANDLE), lines, got);
        }
        CloseHandle(printed);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
