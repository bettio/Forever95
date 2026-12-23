/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console program: a console program has a console of its own, which
 * its standard handles do not reach (they went where TSTRUN's redirections
 * took them on Windows 95), and which CONIN$ and CONOUT$ open. Their type,
 * then Q57CON's phases on its screen buffer, as Q57CON measured them: the
 * modes, the buffer and its cursor, the title, text written by WriteConsoleA
 * and WriteFile and read back, fills, scrolls and blocks of cells; then a
 * second buffer, and the first resized and its window moved. Each
 * handle is refused the other way, and a closed one refused. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle,
                                                    void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                  unsigned long *lpNumber);
__declspec(dllimport) int __stdcall PeekConsoleInputA(void *hConsoleInput, void *lpBuffer,
                                                      unsigned long nLength,
                                                      unsigned long *lpNumberOfEventsRead);
typedef struct
{
    short Left;
    short Top;
    short Right;
    short Bottom;
} Rect;

typedef struct
{
    unsigned short Char;
    unsigned short Attributes;
} CharInfo;

typedef struct
{
    short SizeX;
    short SizeY;
    short CursorX;
    short CursorY;
    unsigned short wAttributes;
    Rect srWindow;
    short MaxX;
    short MaxY;
} BufferInfo;

typedef struct
{
    unsigned long dwSize;
    int bVisible;
} CursorInfo;

__declspec(dllimport) int __stdcall GetConsoleScreenBufferInfo(void *hConsoleOutput,
                                                               BufferInfo *lpInfo);
__declspec(dllimport) int __stdcall SetConsoleCursorPosition(void *hConsoleOutput,
                                                             unsigned long dwCursorPosition);
__declspec(dllimport) int __stdcall GetConsoleCursorInfo(void *hConsoleOutput, CursorInfo *lpInfo);
__declspec(dllimport) int __stdcall SetConsoleCursorInfo(void *hConsoleOutput,
                                                         const CursorInfo *lpInfo);
__declspec(dllimport) int __stdcall SetConsoleTextAttribute(void *hConsoleOutput,
                                                            unsigned short wAttributes);
__declspec(dllimport) unsigned long __stdcall GetLargestConsoleWindowSize(void *hConsoleOutput);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);
__declspec(dllimport) int __stdcall SetConsoleTitleA(const char *lpConsoleTitle);
__declspec(dllimport) int __stdcall FillConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char cCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwWriteCoord,
                                                                unsigned long *lpWritten);
__declspec(dllimport) int __stdcall FillConsoleOutputAttribute(void *hConsoleOutput,
                                                               unsigned short wAttribute,
                                                               unsigned long nLength,
                                                               unsigned long dwWriteCoord,
                                                               unsigned long *lpWritten);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char *lpCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwReadCoord,
                                                                unsigned long *lpRead);
__declspec(dllimport) int __stdcall ReadConsoleOutputAttribute(void *hConsoleOutput,
                                                               unsigned short *lpAttribute,
                                                               unsigned long nLength,
                                                               unsigned long dwReadCoord,
                                                               unsigned long *lpRead);
__declspec(dllimport) int __stdcall WriteConsoleOutputCharacterA(void *hConsoleOutput,
                                                                 const char *lpCharacter,
                                                                 unsigned long nLength,
                                                                 unsigned long dwWriteCoord,
                                                                 unsigned long *lpWritten);
__declspec(dllimport) int __stdcall WriteConsoleOutputAttribute(void *hConsoleOutput,
                                                                const unsigned short *lpAttribute,
                                                                unsigned long nLength,
                                                                unsigned long dwWriteCoord,
                                                                unsigned long *lpWritten);
__declspec(dllimport) int __stdcall ReadConsoleOutputA(void *hConsoleOutput, CharInfo *lpBuffer,
                                                       unsigned long dwBufferSize,
                                                       unsigned long dwBufferCoord,
                                                       Rect *lpReadRegion);
__declspec(dllimport) int __stdcall WriteConsoleOutputA(void *hConsoleOutput,
                                                        const CharInfo *lpBuffer,
                                                        unsigned long dwBufferSize,
                                                        unsigned long dwBufferCoord,
                                                        Rect *lpWriteRegion);
__declspec(dllimport) int __stdcall ScrollConsoleScreenBufferA(void *hConsoleOutput,
                                                               const Rect *lpScrollRectangle,
                                                               const Rect *lpClipRectangle,
                                                               unsigned long dwDestinationOrigin,
                                                               const CharInfo *lpFill);
__declspec(dllimport) void *__stdcall CreateConsoleScreenBuffer(unsigned long dwDesiredAccess,
                                                                unsigned long dwShareMode,
                                                                void *lpSecurityAttributes,
                                                                unsigned long dwFlags,
                                                                void *lpScreenBufferData);
__declspec(dllimport) int __stdcall SetConsoleActiveScreenBuffer(void *hConsoleOutput);
__declspec(dllimport) int __stdcall SetConsoleScreenBufferSize(void *hConsoleOutput,
                                                               unsigned long dwSize);
__declspec(dllimport) int __stdcall SetConsoleWindowInfo(void *hConsoleOutput, int bAbsolute,
                                                         const Rect *lpConsoleWindow);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define OPEN_EXISTING 3UL
#define FILE_TYPE_CHAR 2UL
#define INVALID_HANDLE ((void *) -1)
#define ERROR_ACCESS_DENIED 5
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_INVALID_HANDLE 6
#define DUPLICATE_SAME_ACCESS 2
#define ERROR_INVALID_DATA 13
#define ERROR_INVALID_PARAMETER 87
/* A last error no call here sets, to tell "kept" from "set". */
#define KEPT 0xF00DUL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static void *console_in = INVALID_HANDLE;
static void *console_out = INVALID_HANDLE;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int failed_with(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

static unsigned long coord(int x, int y)
{
    return ((unsigned long) x & 0xFFFFUL) | ((unsigned long) y << 16);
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

/* Row @p y from column 0 is @p text, and blank after it up to @p width. */
static int row_is(int y, const char *text, unsigned long width)
{
    char row[80];
    unsigned long count = 0;
    unsigned long length = 0;
    unsigned long i;
    int ok;

    while (text[length] != '\0') {
        length++;
    }
    CALL(ok = ReadConsoleOutputCharacterA(console_out, row, width, coord(0, y), &count));
    if (!ok || count != width || !same(row, text, length)) {
        return 0;
    }
    for (i = length; i < width; i++) {
        if (row[i] != ' ') {
            return 0;
        }
    }

    return 1;
}

static int cursor_at(int x, int y)
{
    BufferInfo info;
    int ok;

    CALL(ok = GetConsoleScreenBufferInfo(console_out, &info));

    return ok && info.CursorX == x && info.CursorY == y;
}

static void *open_console(const char *name)
{
    void *handle;

    CALL(handle = CreateFileA(name, GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0));

    return handle;
}

/* Q57CON open: both names open, the last error kept, as character files. */
static int open_right(void)
{
    unsigned long type;
    void *again;
    int right;

    SetLastError(KEPT);
    console_out = open_console("CONOUT$");
    right = console_out != INVALID_HANDLE && GetLastError() == KEPT;
    console_in = open_console("CONIN$");
    right = right && console_in != INVALID_HANDLE && GetLastError() == KEPT;
    CALL(type = GetFileType(console_out));
    right = right && type == FILE_TYPE_CHAR;
    CALL(type = GetFileType(console_in));
    right = right && type == FILE_TYPE_CHAR;
    again = open_console("conout$");
    right = right && again != INVALID_HANDLE && again != console_out;
    CALL(right = right && CloseHandle(again));

    return right;
}

static int mode_set(void *handle, unsigned long mode, int answer, unsigned long error,
                    unsigned long back)
{
    unsigned long read_back = 0xFFFF;
    int ok;

    SetLastError(KEPT);
    CALL(ok = SetConsoleMode(handle, mode));
    if (ok != answer || GetLastError() != error) {
        return 0;
    }
    CALL(ok = GetConsoleMode(handle, &read_back));

    return ok && read_back == back;
}

/* Q57CON mode and setmode, case by case. */
static int modes_right(void)
{
    unsigned long mode = 0;
    unsigned long events = 9;
    int ok;
    int right;

    CALL(ok = GetConsoleMode(console_in, &mode));
    right = ok && mode == 0x17;
    CALL(ok = GetConsoleMode(console_out, &mode));
    right = right && ok && mode == 0x3;
    CALL(ok = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    right = right && mode_set(console_in, 0x0, 1, ERROR_INVALID_HANDLE, 0x0);
    right = right && mode_set(console_in, 0x2, 1, ERROR_INVALID_HANDLE, 0x2);
    right = right && mode_set(console_in, 0x4, 0, ERROR_INVALID_PARAMETER, 0x2);
    right = right && mode_set(console_in, 0x80, 0, ERROR_INVALID_PARAMETER, 0x2);
    right = right && mode_set(console_in, 0x17, 1, ERROR_INVALID_HANDLE, 0x17);
    right = right && mode_set(console_out, 0x0, 1, KEPT, 0x0);
    right = right && mode_set(console_out, 0x3, 1, KEPT, 0x3);
    right = right && mode_set(console_out, 0x4, 0, ERROR_INVALID_PARAMETER, 0x3);
    CALL(ok = GetNumberOfConsoleInputEvents(console_in, &events));
    right = right && ok && events == 0;
    events = 9;
    CALL(ok = PeekConsoleInputA(console_in, &mode, 1, &events));

    return right && ok && events == 0;
}

/* Q57CON sbinfo, sbwin, curinfo, setcur and largest, and the attribute and cursor set. */
static int info_right(void)
{
    BufferInfo info;
    CursorInfo cursor;
    CursorInfo set;
    unsigned long largest;
    int ok;
    int right;

    CALL(ok = GetConsoleScreenBufferInfo(console_out, &info));
    right = ok && info.SizeX == 80 && info.SizeY == 24 && info.CursorX == 0 &&
            info.CursorY == 0 && info.wAttributes == 7 && info.srWindow.Left == 0 &&
            info.srWindow.Top == 0 && info.srWindow.Right == 79 && info.srWindow.Bottom == 23 &&
            info.MaxX == 80 && info.MaxY == 24;
    CALL(ok = GetConsoleCursorInfo(console_out, &cursor));
    right = right && ok && cursor.dwSize == 12 && cursor.bVisible == 1;
    SetLastError(KEPT);
    CALL(ok = SetConsoleCursorPosition(console_out, coord(10, 5)));
    right = right && ok && GetLastError() == KEPT && cursor_at(10, 5);
    CALL(ok = SetConsoleCursorPosition(console_out, coord(500, 500)));
    right = right && failed_with(ok, ERROR_INVALID_PARAMETER) && cursor_at(10, 5);
    CALL(largest = GetLargestConsoleWindowSize(console_out));
    right = right && largest == (102UL | (33UL << 16));
    CALL(ok = SetConsoleTextAttribute(console_out, 0x1E));
    CALL(right = right && ok && GetConsoleScreenBufferInfo(console_out, &info));
    right = right && info.wAttributes == 0x1E;
    CALL(ok = SetConsoleTextAttribute(console_out, 7));
    set.dwSize = 25;
    set.bVisible = 0;
    CALL(right = right && ok && SetConsoleCursorInfo(console_out, &set));
    CALL(right = right && GetConsoleCursorInfo(console_out, &cursor));
    right = right && cursor.dwSize == 25 && cursor.bVisible == 0;
    set.dwSize = 0;
    CALL(ok = SetConsoleCursorInfo(console_out, &set));
    right = right && failed_with(ok, ERROR_INVALID_PARAMETER);
    set.dwSize = 12;
    set.bVisible = 1;
    CALL(right = right && SetConsoleCursorInfo(console_out, &set));
    CALL(ok = SetConsoleCursorPosition(console_out, coord(0, 0)));

    return right && ok;
}

/* Q57CON gettitle0, settitle and gettitle: the program's name, then as much as fits. */
static int title_right(void)
{
    static const unsigned long sizes[4] = {64, 12, 11, 1};
    static const unsigned long answers[4] = {11, 11, 11, 1};
    char title[64];
    unsigned long answer;
    int ok;
    int right;
    int i;

    CALL(answer = GetConsoleTitleA(title, sizeof(title)));
    right = answer == 3 && same(title, "APP", 4);
    SetLastError(KEPT);
    CALL(ok = SetConsoleTitleA("Q57 console"));
    right = right && ok && GetLastError() == KEPT;
    for (i = 0; i < 4; i++) {
        unsigned long j;

        for (j = 0; j < sizeof(title); j++) {
            title[j] = 'x';
        }
        CALL(answer = GetConsoleTitleA(title, sizes[i]));
        right = right && answer == answers[i] && same(title, "Q57 console", answers[i]) &&
                title[answers[i]] == (sizes[i] > answers[i] ? '\0' : 'x');
    }

    return right;
}

/* Q57CON wcon and wfile: every byte taken, the last error kept; each handle refuses the other way. */
static int write_right(void)
{
    static const char text1[] = "Hello\r\nTab\there\a!\bX\r\n";
    static const char text2[] = "Written by WriteFile\nLF only\r\n";
    unsigned long count = 0;
    char byte;
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = WriteConsoleA(console_out, text1, sizeof(text1) - 1, &count, 0));
    right = ok && count == sizeof(text1) - 1 && GetLastError() == KEPT;
    count = 0;
    CALL(ok = WriteFile(console_out, text2, sizeof(text2) - 1, &count, 0));
    right = right && ok && count == sizeof(text2) - 1 && GetLastError() == KEPT;
    CALL(ok = WriteConsoleA(console_in, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = WriteFile(console_in, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_ACCESS_DENIED);
    CALL(ok = ReadFile(console_out, &byte, 1, &count, 0));

    return right && failed_with(ok, ERROR_ACCESS_DENIED);
}

/* Q57CON text rows: processed output, as the writes left it. */
static int text_right(void)
{
    return cursor_at(0, 4) && row_is(0, "Hello", 24) && row_is(1, "Tab     hereX", 24) &&
           row_is(2, "Written by WriteFile", 24) && row_is(3, "LF only", 24) && row_is(4, "", 24);
}

/* Q57CON fill: characters and attributes from (5,8), and a fill that runs into the next row. */
static int fill_right(void)
{
    unsigned short attrs[40];
    unsigned long count = 0;
    int ok;
    int right;
    int i;

    CALL(ok = FillConsoleOutputCharacterA(console_out, '#', 30, coord(5, 8), &count));
    right = ok && count == 30;
    CALL(ok = FillConsoleOutputAttribute(console_out, 0x1F, 30, coord(5, 8), &count));
    right = right && ok && count == 30;
    CALL(ok = FillConsoleOutputCharacterA(console_out, '=', 10, coord(75, 9), &count));
    right = right && ok && count == 10 && row_is(10, "=====", 10);
    CALL(ok = ReadConsoleOutputAttribute(console_out, attrs, 40, coord(0, 8), &count));
    right = right && ok && count == 40;
    for (i = 0; i < 40; i++) {
        right = right && attrs[i] == (i >= 5 && i < 35 ? 0x1F : 7);
    }
    CALL(ok = ReadConsoleOutputAttribute(console_out, attrs, 5, coord(75, 9), &count));
    right = right && ok && attrs[0] == 7 && attrs[4] == 7;
    CALL(ok = FillConsoleOutputCharacterA(console_out, '#', 10, coord(80, 0), &count));

    return right && failed_with(ok, ERROR_INVALID_PARAMETER);
}

/* Q57CON scroll and scrollclip. */
static int scroll_right(void)
{
    Rect source = {0, 0, 19, 2};
    Rect clip = {0, 12, 9, 20};
    CharInfo fill = {'.', 7};
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = ScrollConsoleScreenBufferA(console_out, &source, 0, coord(0, 12), &fill));
    right = ok && GetLastError() == KEPT && row_is(0, "....................", 24) &&
            row_is(12, "Hello", 24) && row_is(13, "Tab     hereX", 24);
    source.Top = 12;
    source.Bottom = 14;
    CALL(ok = ScrollConsoleScreenBufferA(console_out, &source, &clip, coord(4, 13), &fill));
    right = right && ok && row_is(12, "......", 24) && row_is(13, "....Hello reX", 24);
    source.Left = 80;
    source.Right = 90;
    CALL(ok = ScrollConsoleScreenBufferA(console_out, &source, 0, coord(0, 0), &fill));

    return right && failed_with(ok, ERROR_INVALID_PARAMETER);
}

/* Q57CON cells, then the same block read back, and a region cut at the page's edge. */
static int cells_right(void)
{
    static const unsigned short two[4] = {0x4E, 0x4E, 0x4E, 0x4E};
    CharInfo cells[8];
    CharInfo back[8];
    Rect region = {50, 1, 53, 2};
    unsigned long count = 0;
    int ok;
    int right;
    int i;

    for (i = 0; i < 8; i++) {
        cells[i].Char = (unsigned short) ('a' + i);
        cells[i].Attributes = (unsigned short) (0x20 + i);
        back[i].Char = 0;
        back[i].Attributes = 0;
    }
    SetLastError(KEPT);
    CALL(ok = WriteConsoleOutputA(console_out, cells, coord(4, 2), coord(0, 0), &region));
    right = ok && GetLastError() == KEPT && region.Left == 50 && region.Top == 1 &&
            region.Right == 53 && region.Bottom == 2;
    CALL(ok = ReadConsoleOutputA(console_out, back, coord(4, 2), coord(0, 0), &region));
    right = right && ok;
    for (i = 0; i < 8; i++) {
        right = right && back[i].Char == cells[i].Char &&
                back[i].Attributes == cells[i].Attributes;
    }
    region.Left = 78;
    region.Top = 0;
    region.Right = 81;
    region.Bottom = 1;
    CALL(ok = WriteConsoleOutputA(console_out, cells, coord(4, 2), coord(0, 0), &region));
    right = right && ok && region.Left == 78 && region.Right == 79 && region.Bottom == 1;
    CALL(ok = WriteConsoleOutputCharacterA(console_out, "zzzz", 4, coord(78, 23), &count));
    right = right && ok && count == 2;
    CALL(ok = WriteConsoleOutputAttribute(console_out, two, 4, coord(78, 23), &count));

    return right && ok && count == 2;
}

static int window_is(int left, int top, int right, int bottom)
{
    BufferInfo info;
    int ok;

    CALL(ok = GetConsoleScreenBufferInfo(console_out, &info));

    return ok && info.srWindow.Left == left && info.srWindow.Top == top &&
           info.srWindow.Right == right && info.srWindow.Bottom == bottom;
}

/*
 * A second screen buffer, written apart from the first and opened by
 * CONOUT$ once active; the first buffer resized and its window moved.
 */
static int buffers_right(void)
{
    BufferInfo info;
    Rect window = {0, 10, 79, 33};
    unsigned long count = 0;
    void *second;
    void *reopened;
    char ch = 0;
    int ok;
    int right;

    CALL(second = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE, 0, 0, 1, 0));
    right = second != INVALID_HANDLE && second != console_out;
    CALL(ok = WriteConsoleOutputCharacterA(second, "S", 1, coord(0, 0), &count));
    right = right && ok && count == 1;
    CALL(ok = ReadConsoleOutputCharacterA(console_out, &ch, 1, coord(0, 0), &count));
    right = right && ok && ch == '.';
    CALL(ok = SetConsoleActiveScreenBuffer(second));
    reopened = open_console("CONOUT$");
    CALL(right = right && ok && ReadConsoleOutputCharacterA(reopened, &ch, 1, coord(0, 0), &count));
    right = right && ch == 'S';
    CALL(right = right && CloseHandle(reopened));
    CALL(right = right && SetConsoleActiveScreenBuffer(console_out));
    CALL(right = right && CloseHandle(second));
    CALL(second = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE, 0, 0, 2, 0));
    right = right && second == INVALID_HANDLE && GetLastError() == ERROR_INVALID_PARAMETER;

    CALL(ok = SetConsoleScreenBufferSize(console_out, coord(80, 50)));
    CALL(right = right && ok && GetConsoleScreenBufferInfo(console_out, &info));
    right = right && info.SizeX == 80 && info.SizeY == 50 && info.MaxX == 80 && info.MaxY == 50 &&
            window_is(0, 0, 79, 23) && row_is(12, "......", 24);
    CALL(ok = SetConsoleScreenBufferSize(console_out, coord(40, 10)));
    right = right && failed_with(ok, ERROR_INVALID_PARAMETER);
    CALL(ok = SetConsoleWindowInfo(console_out, 1, &window));
    right = right && ok && window_is(0, 10, 79, 33);
    window.Top = 40;
    window.Bottom = 63;
    CALL(ok = SetConsoleWindowInfo(console_out, 1, &window));
    right = right && failed_with(ok, ERROR_INVALID_DATA);
    window.Top = 0;
    window.Bottom = 49;
    CALL(ok = SetConsoleWindowInfo(console_out, 1, &window));
    right = right && ok && window_is(0, 0, 79, 49);
    window.Top = 10;
    window.Bottom = 33;
    CALL(ok = SetConsoleWindowInfo(console_out, 1, &window));
    right = right && ok && window_is(0, 10, 79, 33);
    window.Left = 0;
    window.Top = -10;
    window.Right = 0;
    window.Bottom = -10;
    CALL(ok = SetConsoleWindowInfo(console_out, 0, &window));
    right = right && ok && window_is(0, 0, 79, 23);
    CALL(ok = SetConsoleScreenBufferSize(console_out, coord(80, 24)));

    return right && ok && row_is(13, "....Hello reX", 24);
}

/* A closed handle names nothing, the last error kept by the close. */
static int close_right(void)
{
    unsigned long count = 0;
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = CloseHandle(console_out));
    right = ok && GetLastError() == KEPT;
    CALL(ok = WriteConsoleA(console_out, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = CloseHandle(console_in));

    return right && ok;
}

/* A handle opened by a name, asking for one access. */
static void *open_for(const char *name, unsigned long access)
{
    void *handle;

    CALL(handle = CreateFileA(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
                              0, 0));

    return handle;
}

/*
 * Q75FIO2 con: CON below a directory, or with a dot after it, is the console
 * as CON is: its input asked to read, whose mode is answered with error 6 set
 * all the same, and its screen asked to write, which takes what is written
 * and whose mode is refused (6), in a duplicate too; asked for both it is no
 * name at all (2).
 */
static int con_names_right(void)
{
    unsigned long mode = 9;
    unsigned long count = 0;
    void *input = open_for("C:\\W95T\\CON", GENERIC_READ);
    void *output = open_for("con.", GENERIC_WRITE);
    void *copy = INVALID_HANDLE;
    void *both;
    int ok;
    int right = input != INVALID_HANDLE && output != INVALID_HANDLE;

    SetLastError(KEPT);
    CALL(ok = GetConsoleMode(input, &mode));
    right = right && ok && mode == 0x17 && GetLastError() == ERROR_INVALID_HANDLE;
    mode = 9;
    SetLastError(KEPT);
    CALL(ok = GetConsoleMode(output, &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE) && mode == 9;
    CALL(ok = WriteFile(output, "con", 3, &count, 0));
    right = right && ok && count == 3;
    CALL(ok = DuplicateHandle(GetCurrentProcess(), output, GetCurrentProcess(), &copy, 0, 0,
                              DUPLICATE_SAME_ACCESS));
    right = right && ok;
    SetLastError(KEPT);
    CALL(ok = GetConsoleMode(copy, &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    SetLastError(KEPT);
    both = open_for("C:\\W95T\\CON", GENERIC_READ | GENERIC_WRITE);
    right = right && both == INVALID_HANDLE && GetLastError() == ERROR_FILE_NOT_FOUND;
    CALL(right = CloseHandle(input) && CloseHandle(output) && CloseHandle(copy) && right);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (open_right()) {
        checks |= APP_CONSOLE_OPEN;
    }
    if (modes_right()) {
        checks |= APP_CONSOLE_MODES;
    }
    if (info_right()) {
        checks |= APP_CONSOLE_INFO;
    }
    if (title_right()) {
        checks |= APP_CONSOLE_TITLE;
    }
    if (write_right()) {
        checks |= APP_CONSOLE_WRITE;
    }
    if (text_right()) {
        checks |= APP_CONSOLE_TEXT;
    }
    if (fill_right()) {
        checks |= APP_CONSOLE_FILL;
    }
    if (scroll_right()) {
        checks |= APP_CONSOLE_SCROLL;
    }
    if (cells_right()) {
        checks |= APP_CONSOLE_CELLS;
    }
    if (buffers_right()) {
        checks |= APP_CONSOLE_BUFFERS;
    }
    if (con_names_right()) {
        checks |= APP_CONSOLE_CON_NAMES;
    }
    if (close_right()) {
        checks |= APP_CONSOLE_CLOSE;
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
