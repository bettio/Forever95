/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHELL.EXE's folder windows keep of themselves (ADR-227; run 11's
 * SHOTSV6): FOLD set to Details, arranged by Size, Name widened to 170, moved
 * to 100,60 and sized 520x300, then closed, leaves CabView and ViewView in a
 * numbered subkey of Explorer\Streams with Windows 95's bytes (the ones it
 * left unexplained aside), and DirectoryCols 170,60,120,120; opened again it
 * comes back so; N05, never kept, opens in large icons with its status bar,
 * Details there taking the shared widths; seventeen folders kept, the first
 * is forgotten. It reports what it found in its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

#define GW_CHILD 5U
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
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
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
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
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *hKey, const char *lpSubKey, void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define SW_SHOWNORMAL 1
/* What ShellExecuteA answers for a folder the shell opened, as Explorer did (ADR-664). */
#define FOLDER_OPENED 7207UL
#define GWL_STYLE (-16)
#define WM_CLOSE 0x0010U
#define WM_COMMAND 0x0111U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL
#define REG_BINARY 3UL
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETCOLUMNWIDTH 0x101DU
#define LVM_SETCOLUMNWIDTH 0x101EU
#define LVM_GETITEMTEXTA 0x102DU
#define LVS_ICON 0x0000UL
#define LVS_REPORT 0x0001UL
#define LVS_TYPEMASK 0x0003UL
#define COMMAND_DETAILS 28716U
#define COMMAND_BY_SIZE 29233U
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"
#define EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"

static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int class_is(void *window, const char *name)
{
    char text[32];

    text[0] = '\0';
    return window != 0 && GetClassNameA(window, text, sizeof(text)) != 0 && same(text, name);
}

static void *shown(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(CABINET, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static int gone(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (FindWindowA(CABINET, caption) == 0) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *open_folder(const char *path, const char *caption)
{
    unsigned long answer = (unsigned long) ShellExecuteA(0, "open", path, 0, 0, SW_SHOWNORMAL);

    return answer == FOLDER_OPENED ? shown(caption) : 0;
}

static int close_folder(void *window, const char *caption)
{
    return window != 0 && PostMessageA(window, WM_CLOSE, 0, 0) && gone(caption);
}

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

static const char *item_text(void *list, unsigned long item)
{
    char *text = (char *) (page + 64);

    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    page[0] = 0;
    page[1] = item;
    page[2] = 0;
    page[5] = (unsigned long) text;
    page[6] = 128;
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page);

    return text;
}

static int widths_are(void *list, long first, long second, long third, long fourth)
{
    return SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == first &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 1, 0) == second &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 2, 0) == third &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 3, 0) == fourth;
}

static unsigned long view_of(void *list)
{
    return (unsigned long) GetWindowLongA(list, GWL_STYLE) & LVS_TYPEMASK;
}

static int placed(void *window, long left, long top, long right, long bottom)
{
    RECT rect;

    return window != 0 && GetWindowRect(window, &rect) && rect.left == left && rect.top == top &&
           rect.right == right && rect.bottom == bottom;
}

/* A value's bytes and its length, or 0 when it is not there with the type asked. */
static unsigned long value_of(const char *key_name, const char *name, unsigned long type,
                              unsigned char *bytes, unsigned long room)
{
    void *key = 0;
    unsigned long found = 0;
    unsigned long size = room;

    if (RegOpenKeyA(HKEY_CURRENT_USER, key_name, &key) != 0) {
        return 0;
    }
    if (RegQueryValueExA(key, name, 0, &found, bytes, &size) != 0 || found != type) {
        size = 0;
    }
    RegCloseKey(key);

    return size;
}

static unsigned long dword_at(const unsigned char *bytes, int at)
{
    return bytes[at] | ((unsigned long) bytes[at + 1] << 8) | ((unsigned long) bytes[at + 2] << 16) |
           ((unsigned long) bytes[at + 3] << 24);
}

static unsigned long word_at(const unsigned char *bytes, int at)
{
    return bytes[at] | ((unsigned long) bytes[at + 1] << 8);
}

/* FOLD's stream, by our StreamMRU: its number first in MRUList, its key that number's value. */
static int fold_stream_is_first(char *stream_key)
{
    char list[32];
    char name[2] = {0, 0};
    char kept[260];
    const char *prefix = EXPLORER "\\Streams\\";
    int at = 0;

    if (value_of(EXPLORER "\\StreamMRU", "MRUList", REG_SZ, (unsigned char *) list, 32) == 0) {
        return 0;
    }
    name[0] = list[0];
    if (value_of(EXPLORER "\\StreamMRU", name, REG_SZ, (unsigned char *) kept, 260) == 0 ||
        !same(kept, "C:\\FOLD")) {
        return 0;
    }
    while (prefix[at] != '\0') {
        stream_key[at] = prefix[at];
        at++;
    }
    /* Our StreamMRU names numbers 0-15 by a digit 0-9 or a-f. */
    if (name[0] >= 'a') {
        stream_key[at++] = '1';
        stream_key[at++] = (char) ('0' + (name[0] - 'a'));
    } else {
        stream_key[at++] = name[0];
    }
    stream_key[at] = '\0';

    return 1;
}

static int kept_as_measured(void)
{
    unsigned char cab[64];
    unsigned char view[28];
    unsigned char spare[64];
    char stream_key[128];

    if (!fold_stream_is_first(stream_key) ||
        value_of(stream_key, "CabView", REG_BINARY, cab, 64) != 64 ||
        value_of(stream_key, "ViewView", REG_BINARY, view, 28) != 28 ||
        value_of(EXPLORER "\\Streams", "CabView", REG_BINARY, spare, 64) != 0) {
        return 0;
    }

    /* CabView: 64, 0, SW_SHOWNORMAL, -1s, 100,60,620,360, Details, 0, the bars (SHOTSV6:97-102). */
    if (dword_at(cab, 0) != 64 || dword_at(cab, 4) != 0 || dword_at(cab, 8) != 1) {
        return 0;
    }
    for (int at = 12; at < 28; at += 4) {
        if (dword_at(cab, at) != 0xFFFFFFFFUL) {
            return 0;
        }
    }
    if (dword_at(cab, 28) != 100 || dword_at(cab, 32) != 60 || dword_at(cab, 36) != 620 ||
        dword_at(cab, 40) != 360 || dword_at(cab, 44) != 4 || dword_at(cab, 48) != 0 ||
        (dword_at(cab, 52) & 0x40UL) == 0 || dword_at(cab, 56) != 0) {
        return 0;
    }

    /* ViewView: 28, Details, no widths, no positions, sorted by Size ascending (SHOTSV6:104-106). */
    return word_at(view, 0) == 28 && dword_at(view, 4) == 4 && dword_at(view, 8) == 0 &&
           word_at(view, 12) == 0 && word_at(view, 14) == 28 && dword_at(view, 16) == 1 &&
           dword_at(view, 20) == 1 && dword_at(view, 24) == 1;
}

static int columns_kept(void)
{
    static const unsigned char measured[8] = {0xAA, 0x00, 0x3C, 0x00, 0x78, 0x00, 0x78, 0x00};
    unsigned char bytes[8];

    if (value_of(EXPLORER, "DirectoryCols", REG_BINARY, bytes, 8) != 8) {
        return 0;
    }
    for (int at = 0; at < 8; at++) {
        if (bytes[at] != measured[at]) {
            return 0;
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    /* Sixteen folders beside FOLD, each kept once after it (the seventeenth forgets FOLD). */
    static const char *const paths[16] = {
        "C:\\N00",          "C:\\N05",
        "C:\\N13",          "C:\\N40",
        "C:\\FOLD\\Sub Folder", "C:\\WINDOWS",
        "C:\\WINDOWS\\SYSTEM", "C:\\WINDOWS\\TEMP",
        "C:\\WINDOWS\\Start Menu", "C:\\WINDOWS\\Start Menu\\Programs",
        "C:\\WINDOWS\\Start Menu\\Programs\\Accessories", "C:\\WINDOWS\\Start Menu\\Programs\\StartUp",
        "C:\\WINDOWS\\Recent", "C:\\WINDOWS\\Desktop",
        "C:\\",             "C:\\FOLD\\Sub Folder\\Deeper"};
    static const char *const captions[16] = {
        "N00",     "N05",         "N13",       "N40",      "Sub Folder", "Windows",
        "System",  "Temp",        "Start Menu", "Programs", "Accessories", "StartUp",
        "Recent",  "Desktop",     " (C:)",     "Deeper"};
    static const char *const by_size[4] = {"Sub Folder", "Data.q85", "Readme", "Big"};
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    void *window;
    void *list;

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    /* SHOTSV6's FOLD: Details, by Size, Name 170, at 100,60 520x300, closed. */
    window = open_folder("C:\\FOLD", "Fold");
    list = list_of(window);
    if (list != 0) {
        SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
        SendMessageA(window, WM_COMMAND, COMMAND_BY_SIZE, 0);
        SendMessageA(list, LVM_SETCOLUMNWIDTH, 0, 170);
        SetWindowPos(window, 0, 100, 60, 520, 300, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (close_folder(window, "Fold") && kept_as_measured()) {
        checks |= APP_FOLDER_STREAMS_KEPT;
    }
    if (columns_kept()) {
        checks |= APP_FOLDER_STREAMS_COLUMNS;
    }

    /* Opened again, as it was (SHOTSV6:114-128). */
    window = open_folder("C:\\FOLD", "Fold");
    list = list_of(window);
    if (list != 0 && placed(window, 100, 60, 620, 360) && view_of(list) == LVS_REPORT &&
        widths_are(list, 170, 60, 120, 120) && SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 4 &&
        same(item_text(list, 0), by_size[0]) && same(item_text(list, 1), by_size[1]) &&
        same(item_text(list, 2), by_size[2]) && same(item_text(list, 3), by_size[3])) {
        checks |= APP_FOLDER_STREAMS_AGAIN;
    }
    /* Opened from its stream, its bars came before its view: the status bar first (SHOTSV6 V22). */
    if (window != 0 && class_is(GetWindow(window, GW_CHILD), "msctls_statusbar32")) {
        checks |= APP_FOLDER_STREAMS_BARS_FIRST;
    }
    close_folder(window, "Fold");

    /* Never kept: large icons and the status bar; Details there takes the shared widths. */
    window = open_folder("C:\\N05", "N05");
    list = list_of(window);
    if (list != 0 && view_of(list) == LVS_ICON &&
        IsWindowVisible(FindWindowExA(window, 0, "msctls_statusbar32", 0))) {
        SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
        if (widths_are(list, 170, 60, 120, 120)) {
            checks |= APP_FOLDER_STREAMS_NEW;
        }
    }
    close_folder(window, "N05");

    /* Sixteen more kept: FOLD's number goes to the last, and FOLD opens as new. */
    int all_kept = 1;

    for (int index = 0; index < 16; index++) {
        all_kept = all_kept && close_folder(open_folder(paths[index], captions[index]), captions[index]);
    }
    window = open_folder("C:\\FOLD", "Fold");
    list = list_of(window);
    if (all_kept && list != 0 && view_of(list) == LVS_ICON && !placed(window, 100, 60, 620, 360)) {
        checks |= APP_FOLDER_STREAMS_CAP;
    }
    close_folder(window, "Fold");

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
