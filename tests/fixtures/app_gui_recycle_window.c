/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The Recycle Bin's window in SHELL.EXE (ADR-227, ADR-229; run 11's SHOTSB4,
 * SHOTSB5, SHOTSW12): opened from the desktop, in Details with Name 120,
 * Original Location 120, Date Deleted 108, Type 120 and Size 48; two files
 * deleted into the bin while it is open come within seconds, by name, with
 * their folder, date, type and size, and the status bar counts them; opened
 * again on the full bin, a third, which turns nothing full, comes as the
 * window follows RECYCLED itself; Restore
 * puts one back; Delete removes the other for good after its box; Empty
 * Recycle Bin empties a new one after its box; and the desktop's bin offers
 * Empty only while the bin holds something. It reports what it found in its
 * exit status (ADR-029).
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
    long x;
    long y;
} POINT;

#pragma pack(push, 1)
typedef struct
{
    void *hwnd;
    unsigned int wFunc;
    const char *pFrom;
    const char *pTo;
    unsigned short fFlags;
    int fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;
#pragma pack(pop)

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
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
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                         unsigned int uFlags);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);

#define GWL_STYLE (-16)
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define MN_GETHMENU 0x01E1U
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define KEYEVENTF_KEYUP 0x0002UL
#define IDYES 6
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define NO_FILE 0xFFFFFFFFUL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FO_DELETE 3U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define MF_BYPOSITION 0x0400U
#define MF_GRAYED 0x0001U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETITEMRECT 0x100EU
#define LVM_GETCOLUMNWIDTH 0x101DU
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMTEXTA 0x102DU
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define LVS_REPORT 0x0001UL
#define LVS_TYPEMASK 0x0003UL
#define SB_GETTEXTA 0x0402U
#define COMMAND_DELETE 28689U
#define COMMAND_EMPTY_BIN 29298U
#define COMMAND_RESTORE 29299U
#define WAIT_MS 6000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"

static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int holds(const char *text, const char *part)
{
    for (; *text != '\0'; text++) {
        const char *a = text;
        const char *b = part;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
    }

    return 0;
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

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

static const char *item_text(void *list, unsigned long item, unsigned long sub)
{
    char *text = (char *) (page + 64);

    page[0] = 0;
    page[1] = item;
    page[2] = sub;
    page[5] = (unsigned long) text;
    page[6] = 128;
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page);

    return text;
}

static const char *status_text(void *status, unsigned long part)
{
    char *text = (char *) (page + 64);

    text[0] = '\0';
    SendMessageA(status, SB_GETTEXTA, part, (long) text);

    return text;
}

static void choose(void *list, long item)
{
    page[3] = 0;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) -1, (long) page);
    if (item >= 0) {
        page[3] = LVIS_FOCUSED | LVIS_SELECTED;
        SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) item, (long) page);
    }
}

static int count_becomes(void *list, long count)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == count) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/* The box SHELL32 asks, answered Yes as the keyboard gives it. */
static int box_said_yes(void)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *box = FindWindowA("#32770", 0);

        if (box != 0 && IsWindowVisible(box)) {
            PostMessageA(box, WM_COMMAND, IDYES, 0);
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static int made(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file == (void *) -1) {
        return 0;
    }
    CloseHandle(file);

    return 1;
}

static int recycled(const char *from)
{
    char names[64];
    int at = 0;
    SHFILEOPSTRUCTA operation = {0};

    for (; from[at] != '\0'; at++) {
        names[at] = from[at];
    }
    names[at] = '\0';
    names[at + 1] = '\0';
    operation.wFunc = FO_DELETE;
    operation.pFrom = names;
    operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION;

    return SHFileOperationA(&operation) == 0;
}

/* The desktop's bin's menu at the pointer: whether its Empty Recycle Bin is offered. */
static int desktop_offers_empty(void *desktop_list)
{
    POINT corner = {0, 0};
    unsigned long dx;
    unsigned long dy;
    void *popup = 0;
    int offered = -1;

    page[0] = 0;
    if (!SendMessageA(desktop_list, LVM_GETITEMRECT, 1, (long) page) ||
        !ClientToScreen(desktop_list, &corner)) {
        return -1;
    }
    dx = ((unsigned long) (corner.x + (long) page[0] + 20) * 65536UL + 639UL) / 640UL;
    dy = ((unsigned long) (corner.y + (long) page[1] + 10) * 65536UL + 479UL) / 480UL;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    for (unsigned long waited = 0; waited < WAIT_MS && popup == 0; waited += POLL_MS) {
        popup = FindWindowA("#32768", 0);
        popup = popup != 0 && IsWindowVisible(popup) ? popup : 0;
        Sleep(POLL_MS);
    }
    if (popup != 0) {
        void *menu = (void *) SendMessageA(popup, MN_GETHMENU, 0, 0);

        /* Open / Explore / Empty Recycle Bin (SD:194-201). */
        offered = menu != 0 && (GetMenuState(menu, 2, MF_BYPOSITION) & MF_GRAYED) == 0;
        keybd_event(VK_ESCAPE, 0, 0, 0);
        keybd_event(VK_ESCAPE, 0, KEYEVENTF_KEYUP, 0);
        for (unsigned long waited = 0; waited < WAIT_MS && IsWindowVisible(popup);
             waited += POLL_MS) {
            Sleep(POLL_MS);
        }
    }

    return offered;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    void *desktop;
    void *window;
    void *list;
    void *status;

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
    desktop = list_of(FindWindowA("Progman", 0));

    /* The desktop's bin, empty: no Empty offered; opened, Details with its five columns. */
    int empty_grayed = desktop != 0 && desktop_offers_empty(desktop) == 0;

    choose(desktop, 1);
    PostMessageA(desktop, WM_KEYDOWN, VK_RETURN, 0);
    window = shown("Recycle Bin");
    list = list_of(window);
    status = window != 0 ? FindWindowExA(window, 0, "msctls_statusbar32", 0) : 0;
    if (list == 0 || status == 0) {
        TerminateProcess(shell.hProcess, 0);
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    /* Away from the desktop's icons, which the second look at the bin's menu clicks. */
    SetWindowPos(window, 0, 300, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    if (((unsigned long) GetWindowLongA(list, GWL_STYLE) & LVS_TYPEMASK) == LVS_REPORT &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == 120 &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 1, 0) == 120 &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 2, 0) == 108 &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 3, 0) == 120 &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 4, 0) == 48 &&
        SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 0) {
        checks |= APP_RECYCLE_WINDOW_OPENED;
    }

    /* Two deleted meanwhile come, by name, with their folder, date, type and size (SB5). */
    if (recycled("C:\\FOLD\\README.TXT") && recycled("C:\\FOLD\\DATA.Q85") &&
        count_becomes(list, 2) && same(item_text(list, 0, 0), "Data.q85") &&
        same(item_text(list, 0, 1), "C:\\FOLD") && holds(item_text(list, 0, 2), "/") &&
        same(item_text(list, 0, 3), "Q85 File") && same(item_text(list, 0, 4), "0KB") &&
        same(item_text(list, 1, 0), "Readme") && same(item_text(list, 1, 3), "Text Document") &&
        same(item_text(list, 1, 4), "1KB") && same(status_text(status, 0), "2 object(s)") &&
        same(status_text(status, 1), "120 bytes")) {
        checks |= APP_RECYCLE_WINDOW_LISTED;
    }

    /* Full: the desktop's bin offers Empty. */
    if (empty_grayed && desktop_offers_empty(desktop) == 1) {
        checks |= APP_RECYCLE_WINDOW_DESKTOP;
    }

    /*
     * Opened again on the full bin, RECYCLED there already, then a third,
     * which tells the desktop nothing: the window follows RECYCLED itself.
     * Put back at once (More sorts second).
     */
    PostMessageA(window, WM_CLOSE, 0, 0);
    for (unsigned long waited = 0; waited < WAIT_MS && IsWindow(window); waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    choose(desktop, 1);
    PostMessageA(desktop, WM_KEYDOWN, VK_RETURN, 0);
    window = shown("Recycle Bin");
    list = list_of(window);
    if (list == 0) {
        TerminateProcess(shell.hProcess, 0);
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    SetWindowPos(window, 0, 300, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    if (count_becomes(list, 2) && made("C:\\FOLD\\MORE.TXT") && recycled("C:\\FOLD\\MORE.TXT") &&
        count_becomes(list, 3)) {
        checks |= APP_RECYCLE_WINDOW_FOLLOWED;
    }
    choose(list, 1);
    SendMessageA(window, WM_COMMAND, COMMAND_RESTORE, 0);
    count_becomes(list, 2);

    /* Restore: README.TXT back in FOLD, one left. */
    choose(list, 1);
    SendMessageA(window, WM_COMMAND, COMMAND_RESTORE, 0);
    if (GetFileAttributesA("C:\\FOLD\\README.TXT") != NO_FILE && count_becomes(list, 1) &&
        same(item_text(list, 0, 0), "Data.q85")) {
        checks |= APP_RECYCLE_WINDOW_RESTORED;
    }

    /* Delete: its box, Yes, gone for good. */
    choose(list, 0);
    PostMessageA(window, WM_COMMAND, COMMAND_DELETE, 0);
    if (box_said_yes() && count_becomes(list, 0) &&
        GetFileAttributesA("C:\\FOLD\\DATA.Q85") == NO_FILE) {
        checks |= APP_RECYCLE_WINDOW_DELETED;
    }

    /* Empty Recycle Bin: a new one in, its box, Yes, none left. */
    if (recycled("C:\\FOLD\\BIG.TXT") && count_becomes(list, 1)) {
        PostMessageA(window, WM_COMMAND, COMMAND_EMPTY_BIN, 0);
        if (box_said_yes() && count_becomes(list, 0) &&
            GetFileAttributesA("C:\\FOLD\\BIG.TXT") == NO_FILE) {
            checks |= APP_RECYCLE_WINDOW_EMPTIED;
        }
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
