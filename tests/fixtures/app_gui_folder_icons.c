/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The pictures a folder window keeps (ADR-637). C:\MANY holds 120 icon files,
 * each its own picture, and ten texts, which share one. The machine's icons are
 * counted by making them until none is left: SHELL.EXE's window takes one for
 * each picture, no more after it was read again five times, as many in Details,
 * where they are the small ones, and none once it is closed. With almost none
 * left, the items that get none of their own still show a document's. One line
 * a finding.
 */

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

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                        unsigned long flProtect,
                                                        unsigned long dwMaximumSizeHigh,
                                                        unsigned long dwMaximumSizeLow,
                                                        const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                   unsigned long dwDesiredAccess,
                                                   unsigned long dwFileOffsetHigh,
                                                   unsigned long dwFileOffsetLow,
                                                   unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(void *lpBaseAddress);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                unsigned char cPlanes, unsigned char cBitsPixel,
                                                const unsigned char *lpbANDbits,
                                                const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define SW_SHOWNORMAL 1
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_F5 0x74
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETITEMPOSITION 0x1010U
#define LVM_ENSUREVISIBLE 0x1013U
#define COMMAND_LARGE_ICONS 28713U
#define COMMAND_DETAILS 28716U
#define WAIT_MS 30000UL
#define POLL_MS 20UL
#define ICON_FILES 120
#define TEXT_FILES 10
#define ICONS_MOST 2000
/* What is left for the folder window when almost every icon is taken. */
#define ICONS_LEFT 40
#define WHITE 0x00FFFFFFUL
/* The icon in a sizing window's caption, from the window's corner. */
#define CAPTION_ICON_X 6
#define CAPTION_ICON_Y 5

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

void mainCRTStartup(void);

/* The icons held, and after them those made to count what is left. */
static void *taken[ICONS_MOST];
static int held;
static long *page;
static char line[128];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
}

static void put_number(long value)
{
    char digits[12];
    int at = sizeof(digits) - 1;

    if (value < 0) {
        put("-");
        value = -value;
    }
    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(digits + at);
}

static void end_line(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static void finding(const char *what, long value)
{
    put(what);
    put(" ");
    put_number(value);
    end_line();
}

/* As many more icons held as there is room for, @p most at most. */
static void hold_icons(int most)
{
    static const unsigned char bits[2] = {0, 0};

    while (most-- > 0 && held < ICONS_MOST &&
           (taken[held] = CreateIcon(0, 1, 1, 1, 1, bits, bits)) != 0) {
        held++;
    }
}

/* All but @p count of them let go. */
static void keep_icons(int count)
{
    while (held > count) {
        DestroyIcon(taken[--held]);
    }
}

/* How many more icons the machine has room for. */
static int room(void)
{
    int had = held;
    int count;

    hold_icons(ICONS_MOST);
    count = held - had;
    keep_icons(had);

    return count;
}

static void put16(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
}

static void put32(unsigned char *at, unsigned long value)
{
    put16(at, value & 0xFFFFUL);
    put16(at + 2, value >> 16);
}

/* A black box across a picture of @p side pixels but @p margin of them at each side. */
static unsigned long put_picture(unsigned char *at, unsigned long side, unsigned long margin)
{
    unsigned long row_bytes = ((side + 31UL) / 32UL) * 4UL;
    unsigned long image_bytes = row_bytes * side;
    unsigned char *mask = at + 48 + image_bytes;

    put32(at, 40);
    put32(at + 4, side);
    put32(at + 8, 2 * side);
    put16(at + 12, 1);
    put16(at + 14, 1);
    put32(at + 20, 2 * image_bytes);
    at[44] = at[45] = at[46] = 0xFF;
    for (unsigned long y = 0; y < side; y++) {
        for (unsigned long x = 0; x < side; x++) {
            if (x < margin || x >= side - margin) {
                mask[y * row_bytes + x / 8] |= (unsigned char) (0x80U >> (x % 8));
            }
        }
    }

    return 48 + 2 * image_bytes;
}

static void write_file(const char *path, const void *bytes, unsigned long length)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written;

    if (file == (void *) -1) {
        put("not written: ");
        put(path);
        end_line();
        return;
    }
    WriteFile(file, bytes, length, &written, 0);
    CloseHandle(file);
}

/* Icon files of a wide box at 32 pixels and a narrow one at 16, then the texts. */
static void write_files(void)
{
    static unsigned char bytes[600];
    char path[] = "C:\\MANY\\I000.ICO";
    char text[] = "C:\\MANY\\T0.TXT";
    unsigned long large;
    unsigned long small;

    put16(bytes + 2, 1);
    put16(bytes + 4, 2);
    large = put_picture(bytes + 38, 32, 3);
    small = put_picture(bytes + 38 + large, 16, 5);
    for (int index = 0; index < 2; index++) {
        unsigned char *entry = bytes + 6 + 16 * index;

        entry[0] = entry[1] = index == 0 ? 32 : 16;
        entry[2] = 2;
        put16(entry + 4, 1);
        put16(entry + 6, 1);
        put32(entry + 8, index == 0 ? large : small);
        put32(entry + 12, index == 0 ? 38 : 38 + large);
    }
    CreateDirectoryA("C:\\MANY", 0);
    for (int index = 0; index < ICON_FILES; index++) {
        path[9] = (char) ('0' + index / 100);
        path[10] = (char) ('0' + index / 10 % 10);
        path[11] = (char) ('0' + index % 10);
        write_file(path, bytes, 38 + large + small);
    }
    for (int index = 0; index < TEXT_FILES; index++) {
        text[9] = (char) ('0' + index);
        write_file(text, "text", 4);
    }
}

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

/* The folder's window, opened and full, or NULL. */
static void *open_folder(void)
{
    ShellExecuteA(0, "open", "C:\\MANY", 0, 0, SW_SHOWNORMAL);
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA("CabinetWClass", "Many");

        if (window != 0 && IsWindowVisible(window) &&
            SendMessageA(list_of(window), LVM_GETITEMCOUNT, 0, 0) == ICON_FILES + TEXT_FILES) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void close_folder(void *window)
{
    SendMessageA(window, WM_CLOSE, 0, 0);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("CabinetWClass", "Many") != 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
}

/* A row across an item's icon as it stands on the screen: '#' black, '.' white, 'o' another. */
static void put_row(const char *what, void *list, unsigned int item, int side)
{
    void *dc;

    SendMessageA(list, LVM_ENSUREVISIBLE, item, 0);
    UpdateWindow(list);
    page[0] = page[1] = -1;
    SendMessageA(list, LVM_GETITEMPOSITION, item, (long) page);
    dc = GetDC(list);
    put(what);
    put(" ");
    for (int x = 0; x < side; x++) {
        unsigned long color = GetPixel(dc, page[0] + x, page[1] + side / 2 - 2);

        put(color == 0 ? "#" : color == WHITE ? "." : "o");
    }
    end_line();
    ReleaseDC(list, dc);
}

/* Two rows of the icon in the window's caption: '#' black, 'o' another colour. */
static void put_caption_icon(void *window)
{
    RECT frame;
    void *screen = GetDC(0);

    GetWindowRect(window, &frame);
    put("caption");
    for (int row = 6; row <= 14; row += 8) {
        put(" ");
        for (int x = 0; x < 16; x++) {
            put(GetPixel(screen, (int) frame.left + CAPTION_ICON_X + x,
                         (int) frame.top + CAPTION_ICON_Y + row) == 0
                    ? "#"
                    : "o");
        }
    }
    end_line();
    ReleaseDC(0, screen);
}

static void look(void)
{
    void *window = open_folder();
    void *list = list_of(window);
    int before;

    if (list == 0) {
        put("no window");
        end_line();
        return;
    }
    /* Once shown and closed, the shell has made what it keeps for good. */
    close_folder(window);
    before = room();
    window = open_folder();
    list = list_of(window);
    finding("open", before - room());
    put_row("large", list, 0, 32);
    put_caption_icon(window);
    for (int time = 0; time < 5; time++) {
        SendMessageA(list, WM_KEYDOWN, VK_F5, 0);
    }
    finding("read again five times", before - room());
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    finding("in details", before - room());
    put_row("small", list, 0, 16);
    SendMessageA(window, WM_COMMAND, COMMAND_LARGE_ICONS, 0);
    finding("in large icons again", before - room());
    close_folder(window);
    finding("closed", before - room());

    /* Room for forty: the first files have their own, and the last a document's. */
    hold_icons(before - ICONS_LEFT);
    window = open_folder();
    list = list_of(window);
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    finding("room for", ICONS_LEFT);
    put_row("the first", list, 0, 16);
    put_row("the last", list, ICON_FILES - 1, 16);
    close_folder(window);
    keep_icons(0);
    finding("closed after it", before - room());
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    write_files();
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(1);
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    look();
    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(0);
}
