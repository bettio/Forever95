/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-315: a DOS program driven through the console it shares with this
 * program, as D1 ran Windows 95's EDIT and CHOICE in its runner's console.
 * Each line of STDIN.TXT is a step:
 *
 *   buffer ROWS      the console's buffer made 80 by ROWS (D1's runner had 24)
 *   echo TEXT        TEXT and a line's end written into the console, as D1's
 *                    runner wrote "D1RUN key NAME" before each program
 *   type TEXT        TEXT's keys into the console, a press and a release
 *                    each, Shift where asked
 *   key NAME         enter, esc, space, tab, bs, f1 to f9, alt, alt+LETTER or ctrl+LETTER
 *   run COMMAND      COMMAND started with the console as its handles
 *   wait TEXT        until a row of the console holds TEXT (20 s at most)
 *   pause MS         a pause
 *   size             the console's buffer, and the first and last cell of its window
 *   rows FIRST LAST  the rows printed, their ends trimmed, other bytes as \xHH,
 *                    four or more of one such byte as \xHH*COUNT
 *   end CODE         until the program ends (20 s at most), with CODE
 *   file PATH        the file's size, then its lines' bytes, a line each
 *   name PATH        the file's long and short names, as a search finds them
 *
 * Keys are written before the program they are for starts: a DOS program
 * gets the records its console held at its start, typed in as it asks, and
 * none written after (ADR-309, D1RDK). It reports in its exit status
 * (ADR-029): every step done.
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
    union
    {
        unsigned short UnicodeChar;
        char AsciiChar;
    } Char;
    unsigned short Attributes;
} CHAR_INFO;

typedef struct
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
} FILETIME;

typedef struct
{
    unsigned long dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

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
__declspec(dllimport) int __stdcall ReadConsoleOutputA(void *hConsoleOutput, CHAR_INFO *lpBuffer,
                                                       COORD dwBufferSize, COORD dwBufferCoord,
                                                       SMALL_RECT *lpReadRegion);
__declspec(dllimport) int __stdcall GetConsoleScreenBufferInfo(
    void *hConsoleOutput, CONSOLE_SCREEN_BUFFER_INFO *lpConsoleScreenBufferInfo);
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
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                     WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) int __stdcall SetConsoleScreenBufferSize(void *hConsoleOutput, COORD dwSize);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
#define KEY_EVENT 1U
#define SHIFT_PRESSED 0x0010UL
#define LEFT_ALT_PRESSED 0x0002UL
#define LEFT_CTRL_PRESSED 0x0008UL
#define WAIT_OBJECT_0 0UL
#define STARTF_USESTDHANDLES 0x100UL
#define STEP_MS 100UL
#define STEPS_MAX 200UL
#define COLUMNS 80
#define ROWS_MAX 50

void mainCRTStartup(void);

static char script[4096];
static CHAR_INFO screen[COLUMNS * ROWS_MAX];
static char text[4096];
static char out[512];
static void *input;
static void *output;
static void *printed;
static PROCESS_INFORMATION process;
static SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};

/* Each letter's scan code, a to z, and each digit's, 0 to 9. */
static const unsigned char letter_scans[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                               0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                               0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
static const unsigned char digit_scans[10] = {0x0B, 0x02, 0x03, 0x04, 0x05,
                                              0x06, 0x07, 0x08, 0x09, 0x0A};

static void say(const char *line)
{
    app_write(printed, line, app_strlen(line));
    app_write(printed, "\n", 1);
}

static void put(char *at, unsigned long *length, const char *piece)
{
    while (*piece != '\0' && *length + 1 < sizeof(out)) {
        at[(*length)++] = *piece++;
    }
    at[*length] = '\0';
}

static void put_number(char *at, unsigned long *length, unsigned long value)
{
    char digits[12];
    int count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0 && *length + 1 < sizeof(out)) {
        at[(*length)++] = digits[--count];
    }
    at[*length] = '\0';
}

/* A byte as it is, or as \xHH when it is no printable ASCII. */
static void put_byte(char *at, unsigned long *length, unsigned char byte)
{
    static const char hex[] = "0123456789ABCDEF";
    char piece[5] = {(char) byte, 0, 0, 0, 0};

    if (byte < 0x20 || byte > 0x7E || byte == '\\') {
        piece[0] = '\\';
        piece[1] = 'x';
        piece[2] = hex[byte >> 4];
        piece[3] = hex[byte & 0x0F];
    }
    put(at, length, piece);
}

static int send(unsigned short vk, unsigned short scan, int down, unsigned long state,
                unsigned short ascii)
{
    INPUT_RECORD record;
    unsigned long written = 0;

    app_fill(&record, 0, sizeof(record));
    record.EventType = KEY_EVENT;
    record.KeyEvent.bKeyDown = down;
    record.KeyEvent.wRepeatCount = 1;
    record.KeyEvent.wVirtualKeyCode = vk;
    record.KeyEvent.wVirtualScanCode = scan;
    record.KeyEvent.UnicodeChar = ascii;
    record.KeyEvent.dwControlKeyState = state;

    return WriteConsoleInputA(input, &record, 1, &written) && written == 1;
}

/* A key's press and release, Shift, Alt or Ctrl around it when asked. */
static int tap(unsigned short vk, unsigned short scan, unsigned long state, unsigned short ascii)
{
    int ok = 1;

    if ((state & SHIFT_PRESSED) != 0) {
        ok = ok && send(0x10, 0x2A, 1, state, 0);
    }
    if ((state & LEFT_ALT_PRESSED) != 0) {
        ok = ok && send(0x12, 0x38, 1, state, 0);
    }
    if ((state & LEFT_CTRL_PRESSED) != 0) {
        ok = ok && send(0x11, 0x1D, 1, state, 0);
    }
    ok = ok && send(vk, scan, 1, state, ascii) && send(vk, scan, 0, state, ascii);
    if ((state & LEFT_CTRL_PRESSED) != 0) {
        ok = ok && send(0x11, 0x1D, 0, 0, 0);
    }
    if ((state & LEFT_ALT_PRESSED) != 0) {
        ok = ok && send(0x12, 0x38, 0, 0, 0);
    }
    if ((state & SHIFT_PRESSED) != 0) {
        ok = ok && send(0x10, 0x2A, 0, 0, 0);
    }
    Sleep(20);

    return ok;
}

static int type_char(char c)
{
    if (c >= 'a' && c <= 'z') {
        return tap((unsigned short) (c - 'a' + 'A'), letter_scans[c - 'a'], 0, (unsigned short) c);
    }
    if (c >= 'A' && c <= 'Z') {
        return tap((unsigned short) c, letter_scans[c - 'A'], SHIFT_PRESSED, (unsigned short) c);
    }
    if (c >= '0' && c <= '9') {
        return tap((unsigned short) c, digit_scans[c - '0'], 0, (unsigned short) c);
    }
    switch (c) {
    case ' ':
        return tap(0x20, 0x39, 0, ' ');
    case ':':
        return tap(0xBA, 0x27, SHIFT_PRESSED, ':');
    case '\\':
        return tap(0xDC, 0x2B, 0, '\\');
    case '.':
        return tap(0xBE, 0x34, 0, '.');
    case '-':
        return tap(0xBD, 0x0C, 0, '-');
    case '/':
        return tap(0xBF, 0x35, 0, '/');
    default:
        return 0;
    }
}

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int named_key(const char *name)
{
    if (same(name, "enter")) {
        return tap(0x0D, 0x1C, 0, '\r');
    }
    if (same(name, "esc")) {
        return tap(0x1B, 0x01, 0, 0x1B);
    }
    if (same(name, "space")) {
        return tap(0x20, 0x39, 0, ' ');
    }
    if (same(name, "tab")) {
        return tap(0x09, 0x0F, 0, '\t');
    }
    if (same(name, "bs")) {
        return tap(0x08, 0x0E, 0, 0x08);
    }
    if (name[0] == 'f' && name[1] >= '1' && name[1] <= '9' && name[2] == '\0') {
        return tap((unsigned short) (0x70 + name[1] - '1'), (unsigned short) (0x3B + name[1] - '1'),
                   0, 0);
    }
    if (same(name, "alt")) {
        return send(0x12, 0x38, 1, LEFT_ALT_PRESSED, 0) && send(0x12, 0x38, 0, 0, 0);
    }
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 't' && name[3] == '+' && name[4] >= 'a' &&
        name[4] <= 'z' && name[5] == '\0') {
        return tap((unsigned short) (name[4] - 'a' + 'A'), letter_scans[name[4] - 'a'],
                   LEFT_ALT_PRESSED, 0);
    }
    if (name[0] == 'c' && name[1] == 't' && name[2] == 'r' && name[3] == 'l' && name[4] == '+' &&
        name[5] >= 'a' && name[5] <= 'z' && name[6] == '\0') {
        return tap((unsigned short) (name[5] - 'a' + 'A'), letter_scans[name[5] - 'a'],
                   LEFT_CTRL_PRESSED, (unsigned short) (name[5] - 'a' + 1));
    }

    return 0;
}

/* The console's rows into screen; how many there are. */
static int read_screen(void)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    COORD size;
    COORD origin = {0, 0};
    SMALL_RECT region;

    if (!GetConsoleScreenBufferInfo(output, &info) || info.dwSize.X != COLUMNS) {
        return 0;
    }
    size.X = COLUMNS;
    size.Y = info.dwSize.Y < ROWS_MAX ? info.dwSize.Y : ROWS_MAX;
    region.Left = 0;
    region.Top = 0;
    region.Right = COLUMNS - 1;
    region.Bottom = (short) (size.Y - 1);

    return ReadConsoleOutputA(output, screen, size, origin, &region) ? size.Y : 0;
}

static int row_holds(int row, const char *wanted)
{
    for (int start = 0; start < COLUMNS; start++) {
        int at = 0;

        while (wanted[at] != '\0' && start + at < COLUMNS &&
               screen[row * COLUMNS + start + at].Char.AsciiChar == wanted[at]) {
            at++;
        }
        if (wanted[at] == '\0') {
            return 1;
        }
    }

    return 0;
}

static int wait_for(const char *wanted)
{
    for (unsigned long step = 0; step < STEPS_MAX; step++) {
        int rows = read_screen();

        for (int row = 0; row < rows; row++) {
            if (row_holds(row, wanted)) {
                return 1;
            }
        }
        Sleep(STEP_MS);
    }
    say("SESSION:timeout");
    say(wanted);

    return 0;
}

/* Whether put_byte writes @p byte as an escape. */
static int escaped(unsigned char byte)
{
    return byte < 0x20 || byte > 0x7E || byte == '\\';
}

static void show_rows(int first, int last)
{
    int rows = read_screen();

    for (int row = first; row <= last && row < rows; row++) {
        unsigned long length = 0;
        int end = COLUMNS;

        while (end > 0 && screen[row * COLUMNS + end - 1].Char.AsciiChar == ' ') {
            end--;
        }
        put(out, &length, "SESSION:row|");
        if (row < 10) {
            put(out, &length, "0");
        }
        put_number(out, &length, (unsigned long) row);
        put(out, &length, "|");
        for (int column = 0; column < end;) {
            unsigned char byte = (unsigned char) screen[row * COLUMNS + column].Char.AsciiChar;
            int run = 1;

            while (column + run < end &&
                   (unsigned char) screen[row * COLUMNS + column + run].Char.AsciiChar == byte) {
                run++;
            }
            put_byte(out, &length, byte);
            if (escaped(byte) && run >= 4) {
                put(out, &length, "*");
                put_number(out, &length, (unsigned long) run);
                column += run;
            } else {
                column++;
            }
        }
        say(out);
    }
}

static void show_size(void)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    unsigned long length = 0;
    int numbers[6];

    if (!GetConsoleScreenBufferInfo(output, &info)) {
        say("SESSION:size|none");
        return;
    }
    numbers[0] = info.dwSize.X;
    numbers[1] = info.dwSize.Y;
    numbers[2] = info.srWindow.Left;
    numbers[3] = info.srWindow.Top;
    numbers[4] = info.srWindow.Right;
    numbers[5] = info.srWindow.Bottom;
    put(out, &length, "SESSION:size|buffer=");
    for (int i = 0; i < 6; i++) {
        put(out, &length, i == 2 ? "|window=" : i == 4 ? "-" : i != 0 ? "," : "");
        put_number(out, &length, (unsigned long) numbers[i]);
    }
    say(out);
}

static int ended(unsigned long wanted)
{
    unsigned long code = 0;
    unsigned long length = 0;

    if (WaitForSingleObject(process.hProcess, STEPS_MAX * STEP_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(process.hProcess, &code)) {
        say("SESSION:end|running");
        return 0;
    }
    put(out, &length, "SESSION:end|code=");
    put_number(out, &length, code);
    say(out);

    return code == wanted;
}

static void show_file(const char *path)
{
    void *file = CreateFileA(path, GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
    unsigned long got = 0;
    unsigned long length = 0;

    put(out, &length, "SESSION:file|");
    put(out, &length, path);
    if (file == (void *) -1) {
        put(out, &length, "|none");
        say(out);
        return;
    }
    ReadFile(file, text, sizeof(text), &got, 0);
    CloseHandle(file);
    put(out, &length, "|size=");
    put_number(out, &length, got);
    say(out);
    length = 0;
    for (unsigned long at = 0; at < got; at++) {
        if (length == 0) {
            put(out, &length, "SESSION:text|");
        }
        put_byte(out, &length, (unsigned char) text[at]);
        if (text[at] == '\n' || at + 1 == got) {
            say(out);
            length = 0;
        }
    }
}

static void show_name(const char *path)
{
    WIN32_FIND_DATAA found;
    void *search = FindFirstFileA(path, &found);
    unsigned long length = 0;

    put(out, &length, "SESSION:name|");
    put(out, &length, path);
    if (search == (void *) -1) {
        put(out, &length, "|none");
    } else {
        FindClose(search);
        put(out, &length, "|long=");
        put(out, &length, found.cFileName);
        put(out, &length, "|short=");
        put(out, &length, found.cAlternateFileName);
    }
    say(out);
}

static unsigned long number_of(const char *at)
{
    unsigned long value = 0;

    while (*at >= '0' && *at <= '9') {
        value = value * 10 + (unsigned long) (*at++ - '0');
    }

    return value;
}

static int start(char *command)
{
    STARTUPINFOA startup;

    if (process.hProcess != 0) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        process.hProcess = 0;
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = output;
    startup.hStdError = output;

    return CreateProcessA(0, command, 0, 0, 1, 0, 0, 0, &startup, &process);
}

static int echo(const char *line)
{
    unsigned long written = 0;

    return WriteConsoleA(output, line, app_strlen(line), &written, 0) &&
           WriteConsoleA(output, "\r\n", 2, &written, 0);
}

/* One step of the script; false when it could not be done. */
static int step(char *line)
{
    char *argument = line;

    while (*argument != '\0' && *argument != ' ') {
        argument++;
    }
    if (*argument == ' ') {
        *argument++ = '\0';
    }
    if (same(line, "buffer")) {
        COORD size = {COLUMNS, (short) number_of(argument)};

        return SetConsoleScreenBufferSize(output, size);
    }
    if (same(line, "echo")) {
        return echo(argument);
    }
    if (same(line, "run")) {
        return start(argument);
    }
    if (same(line, "wait")) {
        return wait_for(argument);
    }
    if (same(line, "pause")) {
        Sleep(number_of(argument));
        return 1;
    }
    if (same(line, "type")) {
        for (; *argument != '\0'; argument++) {
            if (!type_char(*argument)) {
                return 0;
            }
        }
        return 1;
    }
    if (same(line, "key")) {
        return named_key(argument);
    }
    if (same(line, "rows")) {
        char *last = argument;

        while (*last != '\0' && *last != ' ') {
            last++;
        }
        show_rows((int) number_of(argument), (int) number_of(*last == ' ' ? last + 1 : argument));
        return 1;
    }
    if (same(line, "size")) {
        show_size();
        return 1;
    }
    if (same(line, "end")) {
        return ended(number_of(argument));
    }
    if (same(line, "file")) {
        show_file(argument);
        return 1;
    }
    if (same(line, "name")) {
        show_name(argument);
        return 1;
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long got = 0;
    unsigned long checks = 0;
    char *next = script;
    int ok = 1;

    printed = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), script, sizeof(script) - 1, &got, 0)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    script[got] = '\0';
    for (unsigned long at = 0; at < got; at++) {
        if (script[at] == '\r' || script[at] == '\n') {
            script[at] = '\0';
        }
    }
    AllocConsole();
    input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, &inherited,
                        OPEN_EXISTING, 0, 0);
    output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, &inherited,
                         OPEN_EXISTING, 0, 0);
    while (ok) {
        char *line;

        while (next < script + got && *next == '\0') {
            next++;
        }
        if (next >= script + got) {
            break;
        }
        line = next;
        while (*next != '\0') {
            next++;
        }
        ok = step(line);
    }
    if (ok) {
        checks |= APP_DOS_SESSION_DONE;
    }
    if (process.hProcess != 0) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
