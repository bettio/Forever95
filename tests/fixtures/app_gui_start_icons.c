/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The pictures of the Start menu's rows (ADR-637). SHELL.EXE's menu is opened
 * by Ctrl+Esc and its Programs by P, as a person opens it, and two rows of each
 * entry's icon are read off the screen, '#' for black and 'o' for any other
 * colour: the middle, which tells the pictures apart, and the last but one,
 * where a shortcut's arrow would be. The menu is opened twice and has the same
 * pictures. A PIF chosen by its letter starts its program, a DOS one the
 * fixture wrote, which makes the folder C:\RAN.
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_CONTROL 0x11
#define VK_ESCAPE 0x1B
#define WAIT_MS 5000UL
#define POLL_MS 20UL
/* A menu's frame, and a cascade's rows with their icon at 6,3 (start.c). */
#define FRAME 3
#define ROW 22
#define ICON_X (FRAME + 6)
#define ICON_Y (FRAME + 3)
#define ICON 16
#define ENTRIES 6

void mainCRTStartup(void);

static char line[128];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
}

static void end_line(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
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

/* An icon of 16 pixels, black in its middle six columns, clear beside them. */
static void write_icon(const char *path)
{
    static unsigned char bytes[22 + 48 + 2 * 64];
    unsigned char *dib = bytes + 22;

    put16(bytes + 2, 1);
    put16(bytes + 4, 1);
    bytes[6] = bytes[7] = ICON;
    bytes[8] = 2;
    put16(bytes + 10, 1);
    put16(bytes + 12, 1);
    put32(bytes + 14, sizeof(bytes) - 22);
    put32(bytes + 18, 22);
    put32(dib, 40);
    put32(dib + 4, ICON);
    put32(dib + 8, 2 * ICON);
    put16(dib + 12, 1);
    put16(dib + 14, 1);
    dib[44] = dib[45] = dib[46] = 0xFF;
    for (int row = 0; row < ICON; row++) {
        dib[48 + 64 + 4 * row] = 0xF8;
        dib[48 + 64 + 4 * row + 1] = 0x1F;
    }
    write_file(path, bytes, sizeof(bytes));
}

/* A .COM program that makes the folder C:\RAN and ends: mov ah,39h; mov dx,text; int 21h; ... */
static const char ran_com[] = "\xB4\x39\xBA\x0C\x01\xCD\x21\xB8\x00\x4C\xCD\x21"
                              "C:\\RAN";

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

/* The rightmost menu once @p count of them are open, or NULL. */
static void *menu_of(int count)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *found = 0;
        void *last = 0;
        long left = -1;
        int seen = 0;

        while ((found = FindWindowExA(0, found, "#32768", 0)) != 0) {
            RECT rect;

            if (IsWindowVisible(found) && GetWindowRect(found, &rect)) {
                seen++;
                if (rect.left > left) {
                    left = rect.left;
                    last = found;
                }
            }
        }
        if (seen == count) {
            return last;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/* The Start menu by Ctrl+Esc and its Programs by their letter, painted; or NULL. */
static void *open_programs(void)
{
    void *menu;

    keybd_event(VK_CONTROL, 0, 0, 0);
    key(VK_ESCAPE);
    keybd_event(VK_CONTROL, 0, KEYEVENTF_KEYUP, 0);
    if (menu_of(1) == 0) {
        return 0;
    }
    key('P');
    menu = menu_of(2);
    Sleep(200);

    return menu;
}

static void put_rows(void *menu)
{
    RECT rect;
    void *screen = GetDC(0);

    GetWindowRect(menu, &rect);
    for (int entry = 0; entry < ENTRIES; entry++) {
        char number[2] = {(char) ('0' + entry), '\0'};

        put(number);
        for (int row = 6; row <= 14; row += 8) {
            put(" ");
            for (int x = 0; x < ICON; x++) {
                put(GetPixel(screen, (int) rect.left + ICON_X + x,
                             (int) rect.top + ICON_Y + entry * ROW + row) == 0
                        ? "#"
                        : "o");
            }
        }
        end_line();
    }
    ReleaseDC(0, screen);
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;

    write_icon("C:\\ICONS\\SUN.ICO");
    DeleteFileA("C:\\ICONS\\GONE.EXE");
    write_file("C:\\ICONS\\RAN.COM", ran_com, sizeof(ran_com));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(1);
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    for (int time = 0; time < 2; time++) {
        void *menu = open_programs();

        put(menu != 0 ? "programs" : "no menu");
        end_line();
        if (menu != 0) {
            put_rows(menu);
        }
        key(VK_ESCAPE);
        key(VK_ESCAPE);
        menu_of(0);
    }
    if (open_programs() != 0) {
        key('P');
    }
    for (unsigned long waited = 0;
         waited < WAIT_MS && GetFileAttributesA("C:\\RAN") == 0xFFFFFFFFUL; waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    put(GetFileAttributesA("C:\\RAN") != 0xFFFFFFFFUL ? "the PIF ran" : "the PIF did not run");
    end_line();
    Sleep(500);
    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    ExitProcess(0);
}
