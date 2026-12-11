/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-310: DOS's character input with keys written into a console before
 * its DOS program starts. This program makes a console, writes two rows into
 * it as D1CHR's runner had, writes into its input the keys CHARS.EXE's calls
 * read, and runs C:\DOS\CHARS.EXE with the console as its standard handles,
 * so that DOS echoes onto the screen, as on Windows 95. CHARS.EXE writes
 * what DOS gave it and where the echo went into C:\CHARS.TXT, which this
 * program then prints. It reports in its exit status (ADR-029): CHARS.EXE's
 * end with its 10.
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
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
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
#define CHARS_CODE 10UL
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
 * 01h a, 08h c, 07h e, 06h g; 0Ah "abc", BS, "d", Enter; 0Ah "xy", Esc, "z",
 * Enter; 0Ah "1234567", Enter; 3Fh "line", Enter; 08h F1; 3Fh Ctrl+Z, Enter.
 */
#define KEY(vk, scan) {vk, scan, 0, 1}, {vk, scan, 0, 0}
/* clang-format off */
static const Typed typed[] = {
    KEY(0x41, 0x1E), KEY(0x43, 0x2E), KEY(0x45, 0x12), KEY(0x47, 0x22),
    KEY(0x41, 0x1E), KEY(0x42, 0x30), KEY(0x43, 0x2E), KEY(0x08, 0x0E), KEY(0x44, 0x20),
    KEY(0x0D, 0x1C),
    KEY(0x58, 0x2D), KEY(0x59, 0x15), KEY(0x1B, 0x01), KEY(0x5A, 0x2C), KEY(0x0D, 0x1C),
    KEY(0x31, 0x02), KEY(0x32, 0x03), KEY(0x33, 0x04), KEY(0x34, 0x05), KEY(0x35, 0x06),
    KEY(0x36, 0x07), KEY(0x37, 0x08), KEY(0x0D, 0x1C),
    KEY(0x4C, 0x26), KEY(0x49, 0x17), KEY(0x4E, 0x31), KEY(0x45, 0x12), KEY(0x0D, 0x1C),
    KEY(0x70, 0x3B),
    {0x11, 0x1D, 0, 1}, KEY(0x5A, 0x2C), {0x11, 0x1D, 0, 0}, KEY(0x0D, 0x1C),
};
/* clang-format on */

#define TYPED (sizeof(typed) / sizeof(typed[0]))

static INPUT_RECORD records[TYPED];
static char lines[2048];

void mainCRTStartup(void)
{
    static char line[] = "C:\\DOS\\CHARS.EXE /O:C:\\CHARS.TXT";
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};
    unsigned long got = 0;
    void *printed;
    static const char rows[] = "CHARS row A\r\nCHARS row B\r\n";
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
    WriteConsoleA(output, rows, sizeof(rows) - 1, &written, 0);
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
            GetExitCodeProcess(process.hProcess, &code) && code == CHARS_CODE) {
            checks |= APP_DOS_CHARS_RAN;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    printed = CreateFileA("C:\\CHARS.TXT", GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
    if (printed != (void *) -1) {
        if (ReadFile(printed, lines, sizeof(lines), &got, 0)) {
            app_write(GetStdHandle(STD_OUTPUT_HANDLE), lines, got);
        }
        CloseHandle(printed);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
