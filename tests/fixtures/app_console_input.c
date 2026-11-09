/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console input program: records written into its own console's input
 * with WriteConsoleInputA, counted, peeked, read and flushed; the input
 * waited on; Q57CON's cooked line typed to a reader thread, read whole and
 * echoed with its backspace; characters read without a line; a line that
 * starts with ^Z read as the end by ReadFile and as itself by ReadConsoleA;
 * and the console's code pages and mouse. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short EventType;
    unsigned short Reserved;
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short uChar;
    unsigned long dwControlKeyState;
} Record;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall ReadConsoleA(void *hConsoleInput, void *lpBuffer,
                                                 unsigned long nNumberOfCharsToRead,
                                                 unsigned long *lpNumberOfCharsRead,
                                                 void *lpReserved);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                  unsigned long *lpNumber);
__declspec(dllimport) int __stdcall PeekConsoleInputA(void *hConsoleInput, Record *lpBuffer,
                                                      unsigned long nLength,
                                                      unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) int __stdcall ReadConsoleInputA(void *hConsoleInput, Record *lpBuffer,
                                                      unsigned long nLength,
                                                      unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) int __stdcall WriteConsoleInputA(void *hConsoleInput, const Record *lpBuffer,
                                                       unsigned long nLength,
                                                       unsigned long *lpNumberOfEventsWritten);
__declspec(dllimport) int __stdcall FlushConsoleInputBuffer(void *hConsoleInput);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char *lpCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwReadCoord,
                                                                unsigned long *lpRead);
__declspec(dllimport) int __stdcall GetNumberOfConsoleMouseButtons(unsigned long *lpButtons);
__declspec(dllimport) unsigned int __stdcall GetConsoleCP(void);
__declspec(dllimport) unsigned int __stdcall GetConsoleOutputCP(void);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define WAIT_OBJECT_0 0UL
#define WAIT_TIMEOUT 0x102UL
#define WAIT_FAILED 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6
#define KEY_EVENT 1
#define LINE_ECHO_PROCESSED 0x7UL
#define KEPT 0xF00DUL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static void *console_in = INVALID_HANDLE;
static void *console_out = INVALID_HANDLE;
static char line[64];
static unsigned long line_count;
static int line_answer;
static unsigned long line_error;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *open_console(const char *name)
{
    void *handle;

    CALL(handle = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0));

    return handle;
}

static Record key(unsigned short vk, int down, unsigned short ch)
{
    Record record;

    record.EventType = KEY_EVENT;
    record.Reserved = 0;
    record.bKeyDown = down;
    record.wRepeatCount = 1;
    record.wVirtualKeyCode = vk;
    record.wVirtualScanCode = 0;
    record.uChar = ch;
    record.dwControlKeyState = 0;

    return record;
}

/* Each character as a pressed key and its release. */
static int type_text(const char *text)
{
    Record records[2];
    unsigned long written = 0;
    int ok = 1;

    while (*text != '\0') {
        records[0] = key((unsigned short) *text, 1, (unsigned char) *text);
        records[1] = key((unsigned short) *text, 0, (unsigned char) *text);
        CALL(ok = ok && WriteConsoleInputA(console_in, records, 2, &written) && written == 2);
        text++;
    }

    return ok;
}

static int same(const char *a, const char *b, unsigned long count)
{
    unsigned long i;

    for (i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

/* Written, counted, peeked without taking, read, and flushed. */
static int records_right(void)
{
    Record written[3];
    Record read[5];
    unsigned long count = 0;
    int ok;
    int right;

    written[0] = key('A', 1, 'a');
    written[1] = key('A', 0, 'a');
    written[2] = key(0x70, 1, 0);
    SetLastError(KEPT);
    CALL(ok = WriteConsoleInputA(console_in, written, 3, &count));
    right = ok && count == 3 && GetLastError() == KEPT;
    CALL(ok = GetNumberOfConsoleInputEvents(console_in, &count));
    right = right && ok && count == 3;
    CALL(ok = PeekConsoleInputA(console_in, read, 2, &count));
    right = right && ok && count == 2 && read[1].bKeyDown == 0 && read[1].uChar == 'a';
    CALL(ok = GetNumberOfConsoleInputEvents(console_in, &count));
    right = right && ok && count == 3;
    CALL(ok = ReadConsoleInputA(console_in, read, 5, &count));
    right = right && ok && count == 3 && read[2].wVirtualKeyCode == 0x70 &&
            read[0].EventType == KEY_EVENT && read[0].bKeyDown == 1;
    CALL(ok = GetNumberOfConsoleInputEvents(console_in, &count));
    right = right && ok && count == 0;
    CALL(right = right && WriteConsoleInputA(console_in, written, 3, &count));
    CALL(ok = FlushConsoleInputBuffer(console_in));
    CALL(right = right && ok && GetNumberOfConsoleInputEvents(console_in, &count));

    return right && count == 0;
}

/* The input is signalled while a record waits in it; a screen buffer is not waitable. */
static int wait_right(void)
{
    Record pressed = key('Q', 1, 'q');
    unsigned long count = 0;
    unsigned long waited;
    int right;

    CALL(waited = WaitForSingleObject(console_in, 0));
    right = waited == WAIT_TIMEOUT;
    CALL(waited = WaitForSingleObject(console_in, 30));
    right = right && waited == WAIT_TIMEOUT;
    CALL(right = right && WriteConsoleInputA(console_in, &pressed, 1, &count));
    CALL(waited = WaitForSingleObject(console_in, 0));
    right = right && waited == WAIT_OBJECT_0;
    CALL(waited = WaitForSingleObject(console_out, 0));
    right = right && waited == WAIT_FAILED && GetLastError() == ERROR_INVALID_HANDLE;
    CALL(right = right && FlushConsoleInputBuffer(console_in));

    return right;
}

static unsigned long __stdcall reader(void *unused)
{
    (void) unused;
    SetLastError(KEPT);
    line_answer = ReadConsoleA(console_in, line, sizeof(line) - 1, &line_count, 0);
    line_error = GetLastError();

    return 0;
}

/* Q57CON cooked: "abc", Backspace, "d", Enter, to a thread already reading. */
static int cooked_right(void)
{
    char row[8];
    unsigned long count = 0;
    unsigned long id = 0;
    unsigned long waited;
    void *thread;
    int right;

    CALL(right = SetConsoleMode(console_in, LINE_ECHO_PROCESSED));
    CALL(thread = CreateThread(0, 0, reader, 0, 0, &id));
    right = right && thread != 0;
    CALL(waited = WaitForSingleObject(thread, 50));
    right = right && waited == WAIT_TIMEOUT && type_text("abc\bd\r");
    CALL(waited = WaitForSingleObject(thread, 3000));
    right = right && waited == WAIT_OBJECT_0 && line_answer && line_count == 5 &&
            same(line, "abd\r\n", 5) && line_error == KEPT;
    CALL(right = right && ReadConsoleOutputCharacterA(console_out, row, 4, 0, &count));
    CALL(right = right && CloseHandle(thread));

    return right && count == 4 && same(row, "abd ", 4);
}

/* Without a line, what characters the records hold, as they come. */
static int raw_right(void)
{
    char chars[8];
    unsigned long count = 0;
    int right;

    CALL(right = SetConsoleMode(console_in, 0));
    right = right && type_text("xy");
    CALL(right = right && ReadConsoleA(console_in, chars, sizeof(chars), &count, 0));
    right = right && count == 2 && same(chars, "xy", 2);
    right = right && type_text("z");
    CALL(right = right && ReadFile(console_in, chars, 1, &count, 0));

    return right && count == 1 && chars[0] == 'z';
}

/* A line that starts with ^Z: the end of the input to ReadFile, itself to ReadConsoleA. */
static int end_right(void)
{
    static const char ctrl_z[3] = {0x1A, '\r', '\0'};
    char chars[8];
    unsigned long count = 9;
    int right;

    CALL(right = SetConsoleMode(console_in, LINE_ECHO_PROCESSED));
    right = right && type_text(ctrl_z);
    CALL(right = right && ReadFile(console_in, chars, sizeof(chars), &count, 0));
    right = right && count == 0;
    right = right && type_text(ctrl_z);
    CALL(right = right && ReadConsoleA(console_in, chars, sizeof(chars), &count, 0));

    return right && count == 3 && chars[0] == 0x1A;
}

static int constants_right(void)
{
    unsigned long buttons = 0;
    unsigned int page;
    int right;

    CALL(page = GetConsoleCP());
    right = page == 437;
    CALL(page = GetConsoleOutputCP());
    right = right && page == 437;
    CALL(right = right && GetNumberOfConsoleMouseButtons(&buttons));

    return right && buttons == 2;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    console_in = open_console("CONIN$");
    console_out = open_console("CONOUT$");
    if (console_in != INVALID_HANDLE && console_out != INVALID_HANDLE) {
        if (records_right()) {
            checks |= APP_CONSOLE_INPUT_RECORDS;
        }
        if (wait_right()) {
            checks |= APP_CONSOLE_INPUT_WAIT;
        }
        if (cooked_right()) {
            checks |= APP_CONSOLE_INPUT_COOKED;
        }
        if (raw_right()) {
            checks |= APP_CONSOLE_INPUT_RAW;
        }
        if (end_right()) {
            checks |= APP_CONSOLE_INPUT_END;
        }
    }
    if (constants_right()) {
        checks |= APP_CONSOLE_INPUT_CONSTANTS;
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_INPUT_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
