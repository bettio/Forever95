/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-306: a DOS program's screen in a console program's console, as Windows
 * 95's DOS box showed D1SCR in D1CON's. This program makes a console, writes two rows, runs
 * D1SCR.EXE from C:\DOS, and reads its console back: the child's writes to
 * video memory over this program's cells (its "D1" before the child's text
 * on row 0), row 23's attributes, the child's DOS line where it put its
 * cursor, the cursor after that line, the block cursor it left, and the
 * console the size it was, its 25th row gone. Then HELLO.COM, whose text
 * starts at the console's cursor, as Q101DCOC's did on the row after its
 * parent's. It reports in its exit status (ADR-029).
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
    short X;
    short Y;
} COORD;

typedef struct
{
    short Left;
    short Top;
    short Right;
    short Bottom;
} SMALL_RECT;

typedef struct
{
    COORD dwSize;
    COORD dwCursorPosition;
    unsigned short wAttributes;
    SMALL_RECT srWindow;
    COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO;

typedef struct
{
    unsigned long dwSize;
    int bVisible;
} CONSOLE_CURSOR_INFO;

typedef struct
{
    union
    {
        unsigned short UnicodeChar;
        char AsciiChar;
    } Char;
    unsigned short Attributes;
} CHAR_INFO;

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
__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall SetStdHandle(unsigned long nStdHandle, void *hHandle);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) int __stdcall SetConsoleCursorPosition(void *hConsoleOutput,
                                                             COORD dwCursorPosition);
__declspec(dllimport) int __stdcall GetConsoleScreenBufferInfo(
    void *hConsoleOutput, CONSOLE_SCREEN_BUFFER_INFO *lpConsoleScreenBufferInfo);
__declspec(dllimport) int __stdcall GetConsoleCursorInfo(void *hConsoleOutput,
                                                         CONSOLE_CURSOR_INFO *lpConsoleCursorInfo);
__declspec(dllimport) int __stdcall ReadConsoleOutputA(void *hConsoleOutput, CHAR_INFO *lpBuffer,
                                                       COORD dwBufferSize, COORD dwBufferCoord,
                                                       SMALL_RECT *lpReadRegion);

#define STD_OUTPUT_HANDLE ((unsigned long) (-11))
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define OPEN_EXISTING 3UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define CHILD_FAILED 0xFFFFFFFFUL
#define CHILD_CODE 6UL
#define HELLO_CODE 7UL
#define COLUMNS 80

void mainCRTStartup(void);

static CHAR_INFO row[COLUMNS];

/* Row @p y of the console, read back. */
static int read_row(void *output, short y)
{
    COORD size = {COLUMNS, 1};
    COORD origin = {0, 0};
    SMALL_RECT region = {0, y, COLUMNS - 1, y};

    return ReadConsoleOutputA(output, row, size, origin, &region);
}

/* Whether row @p y holds @p text from @p column on, each cell with @p attribute (0: any). */
static int row_holds(void *output, short y, int column, const char *text, unsigned short attribute)
{
    if (!read_row(output, y)) {
        return 0;
    }
    for (int at = 0; text[at] != '\0'; at++) {
        if (row[column + at].Char.AsciiChar != text[at] ||
            (attribute != 0 && row[column + at].Attributes != attribute)) {
            return 0;
        }
    }

    return 1;
}

static unsigned long run(const char *command)
{
    static char line[64];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    unsigned long at = 0;

    while (command[at] != '\0' && at + 1 < sizeof(line)) {
        line[at] = command[at];
        at++;
    }
    line[at] = '\0';
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return CHILD_FAILED;
    }
    if (WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0) {
        GetExitCodeProcess(process.hProcess, &code);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return code;
}

void mainCRTStartup(void)
{
    static const char rows[] = "D1CON row A\r\nD1CON row B\r\n";
    void *output;
    CONSOLE_SCREEN_BUFFER_INFO before;
    CONSOLE_SCREEN_BUFFER_INFO after;
    CONSOLE_CURSOR_INFO look;
    COORD home = {0, 0};
    unsigned long written = 0;
    unsigned long checks = 0;

    /*
     * A console of its own, as D1CON had, made its standard output for the
     * child to inherit: AllocConsole leaves a standard output already set,
     * and the test's is no console.
     */
    AllocConsole();
    output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         0, OPEN_EXISTING, 0, 0);
    SetStdHandle(STD_OUTPUT_HANDLE, output);
    if (!GetConsoleScreenBufferInfo(output, &before) || !SetConsoleCursorPosition(output, home) ||
        !WriteConsoleA(output, rows, sizeof(rows) - 1, &written, 0)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (run("C:\\DOS\\D1SCR.EXE /O:C:\\D1SCR.TXT") == CHILD_CODE) {
        checks |= APP_DOS_SCREEN_RAN;
    }
    if (row_holds(output, 0, 0, "D1", 0) && row_holds(output, 0, 2, "ROW00 B800", 0x1F)) {
        checks |= APP_DOS_SCREEN_MERGED;
    }
    if (row_holds(output, 23, 2, "ROW23 B800", 0x2E)) {
        checks |= APP_DOS_SCREEN_ATTRIBUTES;
    }
    if (row_holds(output, 10, 5, "D1SCR DOS LINE", 0)) {
        checks |= APP_DOS_SCREEN_LINE;
    }
    if (GetConsoleScreenBufferInfo(output, &after) && after.dwCursorPosition.X == 0 &&
        after.dwCursorPosition.Y == 11) {
        checks |= APP_DOS_SCREEN_CURSOR;
    }
    if (GetConsoleCursorInfo(output, &look) && look.dwSize == 100 && look.bVisible) {
        checks |= APP_DOS_SCREEN_SHAPE;
    }
    if (after.dwSize.X == before.dwSize.X && after.dwSize.Y == before.dwSize.Y) {
        checks |= APP_DOS_SCREEN_SIZE;
    }
    if (run("C:\\DOS\\HELLO.COM") == HELLO_CODE && row_holds(output, 11, 0, "Hello, world!", 0) &&
        GetConsoleScreenBufferInfo(output, &after) && after.dwCursorPosition.X == 0 &&
        after.dwCursorPosition.Y == 12) {
        checks |= APP_DOS_SCREEN_AT_CURSOR;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
