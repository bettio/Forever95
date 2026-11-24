/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL.EXE's desktop, read as run 9's SHOTSD read Explorer's (SD:8-30):
 * Progman over the screen at the bottom, 0x96000000 and a tool window;
 * SHELLDLL_DefView over the work area; its SysListView32 numbered 1,
 * 0x52002A40, holding My Computer and the Recycle Bin at Explorer's
 * rectangles, My Computer focused and nothing selected. The list is asked
 * with pointers into a shared mapping, as the probe asked it. The shell is
 * then ended. It reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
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
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void *lpBaseAddress);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);

#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWL_ID (-12)
#define GW_HWNDNEXT 2U
#define GW_CHILD 5U
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETNEXTITEM 0x100CU
#define LVM_GETITEMRECT 0x100EU
#define LVM_GETITEMSTATE 0x102CU
#define LVM_GETITEMTEXTA 0x102DU
#define LVNI_FOCUSED 0x0001U
#define LVIR_BOUNDS 0
#define LVIR_ICON 1
#define LVIR_LABEL 2

static int rect_is(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

static void *find_shown(const char *class_name)
{
    for (int wait = 0; wait < 500; wait++) {
        void *window = FindWindowA(class_name, 0);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(20);
    }

    return 0;
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* An item's rectangle of one kind, asked through the shared page. */
static int item_rect(void *list, RECT *page, unsigned long item, long kind, long left, long top,
                     long right, long bottom)
{
    page->left = kind;
    page->top = 0;
    page->right = 0;
    page->bottom = 0;

    return SendMessageA(list, LVM_GETITEMRECT, item, (long) page) != 0 &&
           rect_is(page, left, top, right, bottom);
}

static int item_text(void *list, unsigned long *page, unsigned long item, const char *expected)
{
    char *text = (char *) (page + 16);

    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    page[0] = 0;
    page[1] = item;
    page[2] = 0;
    page[5] = (unsigned long) text;
    page[6] = 64;
    text[0] = '\0';

    return SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page) == 11 &&
           same_text(text, expected);
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup;
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    void *desktop = find_shown("Progman");
    /* The view is the desktop's one child, and the list the view's. */
    void *view = desktop != 0 ? GetWindow(desktop, GW_CHILD) : 0;
    void *list = view != 0 ? GetWindow(view, GW_CHILD) : 0;
    RECT placed;

    if (desktop != 0 && GetWindowRect(desktop, &placed) && rect_is(&placed, 0, 0, 640, 480) &&
        (unsigned long) GetWindowLongA(desktop, GWL_STYLE) == 0x96000000UL &&
        GetWindowLongA(desktop, GWL_EXSTYLE) == 0x80 && GetWindow(desktop, GW_HWNDNEXT) == 0) {
        checks |= APP_DESKTOP_PROGMAN;
    }
    if (view != 0 && list != 0 && GetWindowRect(view, &placed) &&
        rect_is(&placed, 0, 0, 640, 452) &&
        (unsigned long) GetWindowLongA(list, GWL_STYLE) == 0x52002A40UL &&
        GetWindowLongA(list, GWL_ID) == 1) {
        checks |= APP_DESKTOP_VIEW;
    }

    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    unsigned long *page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;

    if (list != 0 && page != 0) {
        RECT *rect = (RECT *) page;

        if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 2 &&
            item_rect(list, rect, 0, LVIR_BOUNDS, 4, 0, 70, 53) &&
            item_rect(list, rect, 0, LVIR_ICON, 13, 0, 61, 36) &&
            item_rect(list, rect, 0, LVIR_LABEL, 4, 38, 70, 53) &&
            item_rect(list, rect, 1, LVIR_BOUNDS, 7, 75, 68, 128) &&
            item_rect(list, rect, 1, LVIR_LABEL, 7, 113, 68, 128)) {
            checks |= APP_DESKTOP_ITEMS;
        }
        if (item_text(list, page, 0, "My Computer") && item_text(list, page, 1, "Recycle Bin") &&
            SendMessageA(list, LVM_GETNEXTITEM, (unsigned int) -1, LVNI_FOCUSED) == 0 &&
            SendMessageA(list, LVM_GETITEMSTATE, 0, 0x000F) == 1 &&
            SendMessageA(list, LVM_GETITEMSTATE, 1, 0x000F) == 0) {
            checks |= APP_DESKTOP_STATE;
        }
        UnmapViewOfFile(page);
    }
    if (mapping != 0) {
        CloseHandle(mapping);
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, 10000);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
