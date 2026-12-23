/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHELL.EXE's folder windows show (ADR-227; run 11's SHOTSW4, SHOTSW6,
 * SHOTSW9, SHOTSW12): FOLD in Details has Name 120, Size 60, Type 120 and
 * Modified 120, its rows "Sub Folder", "Big", "Data.q85" and "Readme" with
 * their sizes in whole KB, their types ("File Folder", "Q85 File", "Text
 * Document") and their times; a click on Size's header sorts by bytes,
 * folders first, and a second turns the whole order round; Arrange Icons by
 * Type and by Name order them so; the four views and Auto Arrange follow
 * View's commands; the status bar counts four objects, and a selected file's
 * bytes; Refresh finds a file made meanwhile; My Computer, opened from the
 * desktop, shows " (C:)" as a Local Disk with its sizes under Name 120, Type
 * 150, Total Size and Free Space 90, and its free space and capacity when
 * selected. The wheel scrolls a folder's window. The windows are asked with
 * pointers into a shared mapping, and
 * the commands sent as the menus give them. It reports what it found in its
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
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetScrollPos(void *hWnd, int nBar);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define SW_SHOWNORMAL 1
/* What ShellExecuteA answers for a folder the shell opened, as Explorer did (ADR-664). */
#define FOLDER_OPENED 7207UL
#define GWL_STYLE (-16)
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_RETURN 0x0D
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_WHEEL 0x0800UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SWP_NOZORDER 0x0004U
#define SB_VERT 1
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETCOLUMNWIDTH 0x101DU
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMTEXTA 0x102DU
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define LVS_ICON 0x0000UL
#define LVS_REPORT 0x0001UL
#define LVS_SMALLICON 0x0002UL
#define LVS_LIST 0x0003UL
#define LVS_TYPEMASK 0x0003UL
#define LVS_AUTOARRANGE 0x0100UL
#define LVS_EDITLABELS 0x0200UL
#define SB_GETTEXTA 0x0402U
/* The commands of a folder window's View menu (SW12). */
#define COMMAND_LARGE_ICONS 28713U
#define COMMAND_SMALL_ICONS 28714U
#define COMMAND_LIST 28715U
#define COMMAND_DETAILS 28716U
#define COMMAND_AUTO_ARRANGE 28721U
#define COMMAND_BY_NAME 29232U
#define COMMAND_BY_TYPE 29234U
#define COMMAND_REFRESH 41061U
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"

/* A page every process sees at one address, for the pointers the windows are asked with. */
static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int starts(const char *text, const char *start)
{
    while (*start != '\0' && *text == *start) {
        text++;
        start++;
    }

    return *start == '\0';
}

static int holds(const char *text, const char *part)
{
    for (; *text != '\0'; text++) {
        if (starts(text, part)) {
            return 1;
        }
    }

    return 0;
}

static int ends_in_b(const char *text)
{
    const char *at = text;

    while (*at != '\0') {
        at++;
    }

    return at - text >= 2 && at[-1] == 'B';
}

/* "M/D/YY h:mm AM" or PM, as Details writes Modified. */
static int date_like(const char *text)
{
    return holds(text, "/") && holds(text, ":") && (holds(text, " AM") || holds(text, " PM"));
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

    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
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

/* An item focused and selected alone, as a click would leave it; -1 for none. */
static void choose(void *list, long item)
{
    /* LV_ITEM: state at 12, stateMask at 16. */
    page[3] = 0;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) -1, (long) page);
    if (item >= 0) {
        page[3] = LVIS_FOCUSED | LVIS_SELECTED;
        SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) item, (long) page);
    }
}

static int order_now(void *list, const char *const names[4])
{
    if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) != 4) {
        return 0;
    }
    for (unsigned long index = 0; index < 4; index++) {
        if (!same(item_text(list, index, 0), names[index])) {
            return 0;
        }
    }

    return 1;
}

static int order_is(void *list, const char *const names[4])
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (order_now(list, names)) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static unsigned long style_of(void *list)
{
    return (unsigned long) GetWindowLongA(list, GWL_STYLE);
}

static int widths_are(void *list, long first, long second, long third, long fourth)
{
    return SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == first &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 1, 0) == second &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 2, 0) == third &&
           SendMessageA(list, LVM_GETCOLUMNWIDTH, 3, 0) == fourth;
}

static void click(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static int view_after(void *window, void *list, unsigned int command, unsigned long view)
{
    SendMessageA(window, WM_COMMAND, command, 0);

    return (style_of(list) & LVS_TYPEMASK) == view;
}

static unsigned long check_fold(void)
{
    static const char *const by_name[4] = {"Sub Folder", "Big", "Data.q85", "Readme"};
    static const char *const by_size[4] = {"Sub Folder", "Data.q85", "Readme", "Big"};
    static const char *const size_reversed[4] = {"Big", "Readme", "Data.q85", "Sub Folder"};
    static const char *const by_type[4] = {"Sub Folder", "Data.q85", "Big", "Readme"};
    unsigned long checks = 0;
    void *window;
    void *list;
    void *header;
    void *status;
    RECT size_column;

    if ((unsigned long) ShellExecuteA(0, "open", "C:\\FOLD", 0, 0, SW_SHOWNORMAL) !=
            FOLDER_OPENED ||
        (window = shown("Fold")) == 0 || (list = list_of(window)) == 0) {
        return 0;
    }
    status = FindWindowExA(window, 0, "msctls_statusbar32", 0);
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    if ((style_of(list) & LVS_TYPEMASK) == LVS_REPORT && widths_are(list, 120, 60, 120, 120)) {
        checks |= APP_FOLDER_VIEWS_COLUMNS;
    }

    /* Folders first, then files by name; sizes in whole KB, types, times (SW4:141-170). */
    if (order_now(list, by_name) && same(item_text(list, 0, 1), "") &&
        same(item_text(list, 0, 2), "File Folder") && date_like(item_text(list, 0, 3)) &&
        holds(item_text(list, 1, 1), "KB") && same(item_text(list, 1, 2), "Text Document") &&
        same(item_text(list, 2, 1), "0KB") && same(item_text(list, 2, 2), "Q85 File") &&
        same(item_text(list, 3, 1), "1KB") && date_like(item_text(list, 3, 3))) {
        checks |= APP_FOLDER_VIEWS_TEXTS;
    }

    /* Size's header, then again: by bytes, then the whole order turned round (SW4:233-241). */
    header = FindWindowExA(list, 0, "SysHeader32", 0);
    if (header != 0 && GetWindowRect(header, &size_column)) {
        click(size_column.left + 150, size_column.top + 8);

        int ascending = order_is(list, by_size);

        Sleep(700);
        click(size_column.left + 150, size_column.top + 8);
        if (ascending && order_is(list, size_reversed)) {
            checks |= APP_FOLDER_VIEWS_SORTED;
        }
    }

    /* Arrange Icons by Type, then by Name (SW9:19-23). */
    PostMessageA(window, WM_COMMAND, COMMAND_BY_TYPE, 0);

    int typed = order_is(list, by_type);

    PostMessageA(window, WM_COMMAND, COMMAND_BY_NAME, 0);
    if (typed && order_is(list, by_name)) {
        checks |= APP_FOLDER_VIEWS_ARRANGED;
    }

    /* The four views by View's radio rows, and Auto Arrange set and cleared (SW12:85-98). */
    int auto_set;
    int auto_cleared;

    SendMessageA(window, WM_COMMAND, COMMAND_AUTO_ARRANGE, 0);
    auto_set = (style_of(list) & LVS_AUTOARRANGE) != 0;
    SendMessageA(window, WM_COMMAND, COMMAND_AUTO_ARRANGE, 0);
    auto_cleared = (style_of(list) & LVS_AUTOARRANGE) == 0;
    if (view_after(window, list, COMMAND_LARGE_ICONS, LVS_ICON) &&
        view_after(window, list, COMMAND_SMALL_ICONS, LVS_SMALLICON) &&
        view_after(window, list, COMMAND_LIST, LVS_LIST) &&
        view_after(window, list, COMMAND_DETAILS, LVS_REPORT) && auto_set && auto_cleared) {
        checks |= APP_FOLDER_VIEWS_MODES;
    }

    /* Four objects and their bytes; Readme selected, its 120 bytes (SW6:5-15). */
    int counted = status != 0 && same(status_text(status, 0), "4 object(s)") &&
                  holds(status_text(status, 1), "KB");

    choose(list, 3);
    if (counted && same(status_text(status, 0), "1 object(s) selected") &&
        same(status_text(status, 1), "120 bytes")) {
        checks |= APP_FOLDER_VIEWS_STATUS;
    }

    /* A file made meanwhile, found by Refresh. */
    void *made = CreateFileA("C:\\FOLD\\NEW.TXT", GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);

    if (made != (void *) -1) {
        CloseHandle(made);
        SendMessageA(window, WM_COMMAND, COMMAND_REFRESH, 0);
        if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 5 &&
            same(status_text(status, 0), "5 object(s)")) {
            checks |= APP_FOLDER_VIEWS_REFRESH;
        }
    }

    return checks;
}

/* My Computer from the desktop's first icon: its drive in Details, and selected (SW6). */
static unsigned long check_drives(void)
{
    void *desktop = list_of(FindWindowA("Progman", 0));
    void *window;
    void *list;
    void *status;

    if (desktop == 0) {
        return 0;
    }
    choose(desktop, 0);
    PostMessageA(desktop, WM_KEYDOWN, VK_RETURN, 0);
    if ((window = shown("My Computer")) == 0 || (list = list_of(window)) == 0) {
        return 0;
    }
    status = FindWindowExA(window, 0, "msctls_statusbar32", 0);
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    choose(list, 0);
    if (status != 0 && widths_are(list, 120, 150, 90, 90) && same(item_text(list, 0, 0), " (C:)") &&
        same(item_text(list, 0, 1), "Local Disk") && ends_in_b(item_text(list, 0, 2)) &&
        ends_in_b(item_text(list, 0, 3)) && same(status_text(status, 0), "1 object(s) selected") &&
        starts(status_text(status, 1), "Free Space: ") &&
        holds(status_text(status, 1), ",  Capacity: ")) {
        return APP_FOLDER_VIEWS_DRIVES;
    }

    return 0;
}

/*
 * Only a file folder's items take names typed in place: a file folder's list is 0x52200240,
 * My Computer's 0x52000040 and the bin's 0x52000041, no LVS_EDITLABELS (SW6, SW12, SB5).
 */
static unsigned long check_styles(void)
{
    void *desktop = list_of(FindWindowA("Progman", 0));
    void *fold = list_of(FindWindowA(CABINET, "Fold"));
    void *computer = list_of(FindWindowA(CABINET, "My Computer"));
    void *bin;

    if (desktop == 0 || fold == 0 || computer == 0) {
        return 0;
    }
    choose(desktop, 1);
    PostMessageA(desktop, WM_KEYDOWN, VK_RETURN, 0);
    if ((bin = list_of(shown("Recycle Bin"))) == 0) {
        return 0;
    }
    if ((style_of(fold) & LVS_EDITLABELS) != 0 && (style_of(computer) & LVS_EDITLABELS) == 0 &&
        (style_of(bin) & LVS_EDITLABELS) == 0) {
        return APP_FOLDER_VIEWS_STYLES;
    }

    return 0;
}

/*
 * A notch of the wheel for a folder's window too low for its rows: they move,
 * since their list has the focus, wherever the pointer is (ADR-634).
 */
static unsigned long check_wheel(void)
{
    void *window = FindWindowA(CABINET, "Fold");
    void *list = list_of(window);
    RECT rect;

    if (list == 0) {
        return 0;
    }
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    SetWindowPos(window, 0, 40, 40, 300, 150, SWP_NOZORDER);
    SetForegroundWindow(window);
    /* The window lays its list out on its own thread, a moment later. */
    for (unsigned long waited = 0; !GetWindowRect(list, &rect) || rect.bottom > 190;
         waited += POLL_MS) {
        if (waited >= WAIT_MS) {
            return 0;
        }
        Sleep(POLL_MS);
    }
    if (GetScrollPos(list, SB_VERT) != 0) {
        return 0;
    }
    /* A click in a corner of the list gives it the focus; the pointer then goes to the desktop. */
    click(rect.left + 3, rect.bottom - 5);
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, 65000, 40000, 0, 0);
    mouse_event(MOUSEEVENTF_WHEEL, 0, 0, (unsigned long) -120, 0);
    for (unsigned long waited = 0; waited < WAIT_MS && GetScrollPos(list, SB_VERT) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    return GetScrollPos(list, SB_VERT) > 0 ? APP_FOLDER_VIEWS_WHEEL : 0;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);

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

    checks |= check_fold();
    checks |= check_drives();
    checks |= check_styles();
    checks |= check_wheel();

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
