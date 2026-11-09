/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console shots program, for shots.console_k: a windowed program that
 * makes itself a console and brings it to the states Q57CON's screenshots
 * K01 to K04 show, with Q57CON's own calls. Its console's window is placed at
 * 40,40 and titled as Q57CON's was. It holds each state until F12 is typed
 * into the window: the fresh console (K01), then the text Q57CON wrote (K02,
 * over which the steps open the system menu for K03), then a line typed and
 * read with its echo (K04), which it keeps.
 */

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
    char AsciiChar;
    char pad;
    unsigned short Attributes;
} CHAR_INFO;

typedef struct
{
    unsigned short EventType;
    unsigned short pad;
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short uChar;
    unsigned long dwControlKeyState;
} INPUT_RECORD;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall SetConsoleTitleA(const char *lpConsoleTitle);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall SetConsoleCursorPosition(void *hConsoleOutput,
                                                            COORD dwCursorPosition);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                 unsigned long nNumberOfCharsToWrite,
                                                 unsigned long *lpNumberOfCharsWritten,
                                                 void *lpReserved);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall FillConsoleOutputCharacterA(void *hConsoleOutput, char cCharacter,
                                                               unsigned long nLength,
                                                               COORD dwWriteCoord,
                                                               unsigned long *lpWritten);
__declspec(dllimport) int __stdcall FillConsoleOutputAttribute(void *hConsoleOutput,
                                                              unsigned short wAttribute,
                                                              unsigned long nLength,
                                                              COORD dwWriteCoord,
                                                              unsigned long *lpWritten);
__declspec(dllimport) int __stdcall ScrollConsoleScreenBufferA(void *hConsoleOutput,
                                                              const SMALL_RECT *lpScrollRectangle,
                                                              const SMALL_RECT *lpClipRectangle,
                                                              COORD dwDestinationOrigin,
                                                              const CHAR_INFO *lpFill);
__declspec(dllimport) int __stdcall WriteConsoleOutputA(void *hConsoleOutput,
                                                       const CHAR_INFO *lpBuffer,
                                                       COORD dwBufferSize, COORD dwBufferCoord,
                                                       SMALL_RECT *lpWriteRegion);
__declspec(dllimport) int __stdcall FlushConsoleInputBuffer(void *hConsoleInput);
__declspec(dllimport) int __stdcall ReadConsoleInputA(void *hConsoleInput, INPUT_RECORD *lpBuffer,
                                                     unsigned long nLength,
                                                     unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) int __stdcall ReadConsoleA(void *hConsoleInput, void *lpBuffer,
                                                unsigned long nNumberOfCharsToRead,
                                                unsigned long *lpNumberOfCharsRead,
                                                void *lpReserved);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define OPEN_EXISTING 3UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define VK_F12 0x7BU
#define KEY_EVENT 1U
/* Processed, line and echo input, as Q57CON's reader read its line. */
#define COOKED_MODE 0x0007UL

#define TITLE "Q57 console"

void mainCRTStartup(void);

static void *out;
static void *in;

static COORD coord(short x, short y)
{
    COORD at;

    at.X = x;
    at.Y = y;

    return at;
}

/* Q57CON's console window, found by its title, placed and brought forward. */
static void place_window(void)
{
    void *window = 0;
    int tries;

    for (tries = 0; window == 0 && tries < 200; tries++) {
        window = FindWindowA(0, TITLE);
        if (window == 0) {
            Sleep(10);
        }
    }
    if (window != 0) {
        SetWindowPos(window, 0, 40, 40, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
        SetForegroundWindow(window);
    }
}

/* The state holds until F12 is typed; nothing typed meanwhile is echoed. */
static void hold_until_f12(void)
{
    INPUT_RECORD record;
    unsigned long read;

    SetConsoleMode(in, 0);
    FlushConsoleInputBuffer(in);
    for (;;) {
        if (!ReadConsoleInputA(in, &record, 1, &read)) {
            return;
        }
        if (read == 1 && record.EventType == KEY_EVENT && record.bKeyDown &&
            record.wVirtualKeyCode == VK_F12) {
            return;
        }
    }
}

/* Q57CON's write phase: text, fills, two scrolls and a block of cells (K02). */
static void write_text(void)
{
    static const char text1[] = "Hello\r\nTab\there\a!\bX\r\n";
    static const char text2[] = "Written by WriteFile\nLF only\r\n";
    CHAR_INFO cells[8];
    SMALL_RECT region;
    SMALL_RECT clip;
    CHAR_INFO fill;
    unsigned long written;
    int i;

    SetConsoleCursorPosition(out, coord(0, 0));
    WriteConsoleA(out, text1, sizeof(text1) - 1, &written, 0);
    WriteFile(out, text2, sizeof(text2) - 1, &written, 0);
    FillConsoleOutputCharacterA(out, '#', 30, coord(5, 8), &written);
    FillConsoleOutputAttribute(out, 0x1F, 30, coord(5, 8), &written);
    FillConsoleOutputCharacterA(out, '=', 10, coord(75, 9), &written);

    region.Left = 0;
    region.Top = 0;
    region.Right = 19;
    region.Bottom = 2;
    fill.AsciiChar = '.';
    fill.pad = 0;
    fill.Attributes = 0x07;
    ScrollConsoleScreenBufferA(out, &region, 0, coord(0, 12), &fill);
    region.Top = 12;
    region.Bottom = 14;
    clip.Left = 0;
    clip.Top = 12;
    clip.Right = 9;
    clip.Bottom = 20;
    ScrollConsoleScreenBufferA(out, &region, &clip, coord(4, 13), &fill);

    for (i = 0; i < 8; i++) {
        cells[i].AsciiChar = (char) ('a' + i);
        cells[i].pad = 0;
        cells[i].Attributes = (unsigned short) (0x20 + i);
    }
    region.Left = 50;
    region.Top = 1;
    region.Right = 53;
    region.Bottom = 2;
    WriteConsoleOutputA(out, cells, coord(4, 2), coord(0, 0), &region);
}

/* Q57CON's cooked phase: a line typed at row 16, edited and echoed (K04). */
static void read_line(void)
{
    char line[64];
    unsigned long count;

    SetConsoleMode(in, COOKED_MODE);
    FlushConsoleInputBuffer(in);
    SetConsoleCursorPosition(out, coord(0, 16));
    ReadConsoleA(in, line, sizeof(line), &count, 0);
}

void mainCRTStartup(void)
{
    char line[4];
    unsigned long count;

    if (!AllocConsole()) {
        ExitProcess(1);
    }
    out = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                      0, OPEN_EXISTING, 0, 0);
    in = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                     OPEN_EXISTING, 0, 0);
    SetConsoleTitleA(TITLE);
    place_window();

    hold_until_f12();
    write_text();
    hold_until_f12();
    read_line();

    /* K04 stays: the next line is never typed. */
    SetConsoleMode(in, COOKED_MODE);
    ReadConsoleA(in, line, sizeof(line), &count, 0);
    ExitProcess(0);
}
