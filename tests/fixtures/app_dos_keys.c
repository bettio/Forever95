/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-309: keys written into a console before a DOS program starts there,
 * which Windows 95 gave D1RDK. This program makes a console, writes into its
 * input the presses and releases of fourteen keys, and runs C:\DOS\KEYS.EXE,
 * which reads them through INT 16h and prints their codes. It reports in its
 * exit status (ADR-029): KEYS.EXE's end with its 9.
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

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
#define KEY_EVENT 1U
#define ENHANCED_KEY 0x0100UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define KEYS_CODE 9UL

void mainCRTStartup(void);

/* A key's press or release: its virtual key, its scan code, whether it is a grey key. */
typedef struct
{
    unsigned char vk;
    unsigned char scan;
    unsigned char grey;
    unsigned char down;
} Typed;

/* a, Shift+a, Ctrl+a, Alt+a, F1, F12, Up, keypad 5, Ctrl+Left, the grey Enter, Esc; Up, the grey Enter, Esc. */
/* clang-format off */
static const Typed typed[] = {
    {0x41, 0x1E, 0, 1}, {0x41, 0x1E, 0, 0},
    {0x10, 0x2A, 0, 1}, {0x41, 0x1E, 0, 1}, {0x41, 0x1E, 0, 0}, {0x10, 0x2A, 0, 0},
    {0x11, 0x1D, 0, 1}, {0x41, 0x1E, 0, 1}, {0x41, 0x1E, 0, 0}, {0x11, 0x1D, 0, 0},
    {0x12, 0x38, 0, 1}, {0x41, 0x1E, 0, 1}, {0x41, 0x1E, 0, 0}, {0x12, 0x38, 0, 0},
    {0x70, 0x3B, 0, 1}, {0x70, 0x3B, 0, 0},
    {0x7B, 0x58, 0, 1}, {0x7B, 0x58, 0, 0},
    {0x26, 0x48, 1, 1}, {0x26, 0x48, 1, 0},
    {0x0C, 0x4C, 0, 1}, {0x0C, 0x4C, 0, 0},
    {0x11, 0x1D, 0, 1}, {0x25, 0x4B, 1, 1}, {0x25, 0x4B, 1, 0}, {0x11, 0x1D, 0, 0},
    {0x0D, 0x1C, 1, 1}, {0x0D, 0x1C, 1, 0},
    {0x1B, 0x01, 0, 1}, {0x1B, 0x01, 0, 0},
    {0x26, 0x48, 1, 1}, {0x26, 0x48, 1, 0},
    {0x0D, 0x1C, 1, 1}, {0x0D, 0x1C, 1, 0},
    {0x1B, 0x01, 0, 1}, {0x1B, 0x01, 0, 0},
};
/* clang-format on */

#define TYPED (sizeof(typed) / sizeof(typed[0]))

static INPUT_RECORD records[TYPED];

void mainCRTStartup(void)
{
    static char line[] = "C:\\DOS\\KEYS.EXE";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long written = 0;
    unsigned long code = 0;
    unsigned long checks = 0;
    void *input;

    AllocConsole();
    input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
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
    if (WriteConsoleInputA(input, records, TYPED, &written) && written == TYPED &&
        CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        if (WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == KEYS_CODE) {
            checks |= APP_DOS_KEYS_RAN;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
