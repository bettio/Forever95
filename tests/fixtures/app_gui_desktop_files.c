/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL.EXE's desktop with files of its own, on a disk whose desktop folder
 * holds NOTE.TXT: the document shown after My Computer and the Recycle Bin
 * as "Note", its registered extension left out; F2 then Enter on a new name
 * renaming it on the disk, the extension put back; New > Folder making "New
 * Folder" and opening its rename; Delete, its box answered Yes, sending the
 * document to the Recycle Bin; Auto Arrange set from the desktop's command.
 * The list is asked with pointers into a shared mapping, and the commands
 * sent as the menus give them. Before the shell starts, the special folders
 * the disk lacks: My Documents leaving the last error as it was, Favorites
 * setting ERROR_FILE_NOT_FOUND, both answering E_OUTOFMEMORY with no list.
 * It reports in its exit status (ADR-029).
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
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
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
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) long __stdcall SHGetSpecialFolderLocation(void *hwndOwner, int nFolder,
                                                                void **ppidl);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define GWL_STYLE (-16)
#define GW_CHILD 5U
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define WM_CHAR 0x0102U
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define VK_DELETE 0x2E
#define VK_F2 0x71
#define IDYES 6
#define KEYEVENTF_KEYUP 0x0002UL
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMTEXTA 0x102DU
#define LVM_GETEDITCONTROL 0x1018U
#define LVIS_FOCUSED 0x0001U
#define LVIS_SELECTED 0x0002U
#define LVS_AUTOARRANGE 0x0100UL
#define NO_FILE 0xFFFFFFFFUL
#define CSIDL_PERSONAL 5
#define CSIDL_FAVORITES 6
#define E_OUTOFMEMORY 0x8007000EL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_KEPT 0x1234UL
/* SHELL.EXE's desktop commands, as its menus number them. */
#define MENU_NEW_FOLDER 10
#define MENU_AUTO_ARRANGE 12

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

    return SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page) > 0 && same_text(text, expected);
}

/* An item focused and selected alone, as a click would leave it. */
static void choose(void *list, unsigned long *page, unsigned long item)
{
    /* LV_ITEM: mask, iItem, iSubItem, state at 12, stateMask at 16. */
    page[3] = 0;
    page[4] = LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) -1, (long) page);
    page[3] = LVIS_FOCUSED | LVIS_SELECTED;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, item, (long) page);
}

static int gone(const char *path)
{
    for (int wait = 0; wait < 200; wait++) {
        if (GetFileAttributesA(path) == NO_FILE) {
            return 1;
        }
        Sleep(20);
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup;
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;

    /* The shell starts once C: is served, as it does after init has mounted it. */
    for (int wait = 0; wait < 500 && GetFileAttributesA("C:\\WINDOWS\\DESKTOP") == NO_FILE; wait++) {
        Sleep(20);
    }

    void *pidl = (void *) 1;
    long personal;
    unsigned long personal_error;
    long favorites;
    unsigned long favorites_error;

    SetLastError(ERROR_KEPT);
    personal = SHGetSpecialFolderLocation(0, CSIDL_PERSONAL, &pidl);
    personal_error = GetLastError();
    if (pidl == 0) {
        pidl = (void *) 1;
        SetLastError(ERROR_KEPT);
        favorites = SHGetSpecialFolderLocation(0, CSIDL_FAVORITES, &pidl);
        favorites_error = GetLastError();
        if (personal == E_OUTOFMEMORY && personal_error == ERROR_KEPT &&
            favorites == E_OUTOFMEMORY && favorites_error == ERROR_FILE_NOT_FOUND && pidl == 0) {
            checks |= APP_DESKTOP_FILES_SPECIAL;
        }
    }

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    void *desktop = find_shown("Progman");
    void *view = desktop != 0 ? GetWindow(desktop, GW_CHILD) : 0;
    void *list = view != 0 ? GetWindow(view, GW_CHILD) : 0;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    unsigned long *page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;

    if (list != 0 && page != 0) {
        if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 3 && item_text(list, page, 2, "Note")) {
            checks |= APP_DESKTOP_FILES_LISTED;
        }

        choose(list, page, 2);
        SendMessageA(list, WM_KEYDOWN, VK_F2, 1);

        void *edit = (void *) SendMessageA(list, LVM_GETEDITCONTROL, 0, 0);

        if (edit != 0) {
            /* Typed over the name, which the edit opens all selected. */
            SendMessageA(edit, WM_CHAR, 'M', 1);
            SendMessageA(edit, WM_CHAR, 'e', 1);
            SendMessageA(edit, WM_CHAR, 'm', 1);
            SendMessageA(edit, WM_CHAR, 'o', 1);
            SendMessageA(edit, WM_KEYDOWN, VK_RETURN, 1);
        }
        if (edit != 0 && GetFileAttributesA("C:\\WINDOWS\\DESKTOP\\Memo.txt") != NO_FILE &&
            GetFileAttributesA("C:\\WINDOWS\\DESKTOP\\NOTE.TXT") == NO_FILE &&
            item_text(list, page, 2, "Memo")) {
            checks |= APP_DESKTOP_FILES_RENAMED;
        }

        SendMessageA(view, WM_COMMAND, MENU_NEW_FOLDER, 0);
        edit = (void *) SendMessageA(list, LVM_GETEDITCONTROL, 0, 0);
        if (edit != 0) {
            SendMessageA(edit, WM_KEYDOWN, VK_ESCAPE, 1);
        }
        if (edit != 0 && SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 4 &&
            (GetFileAttributesA("C:\\WINDOWS\\DESKTOP\\New Folder") & 0x10UL) != 0 &&
            GetFileAttributesA("C:\\WINDOWS\\DESKTOP\\New Folder") != NO_FILE &&
            item_text(list, page, 3, "New Folder")) {
            checks |= APP_DESKTOP_FILES_NEW;
        }

        /* Delete asks first; the box is answered Yes from here. */
        choose(list, page, 2);
        PostMessageA(list, WM_KEYDOWN, VK_DELETE, 1);

        void *box = find_shown("#32770");

        if (box != 0) {
            /* Enter on its Yes, the default button, as the keyboard gives it. */
            SetForegroundWindow(box);
            Sleep(100);
            keybd_event(VK_RETURN, 0, 0, 0);
            keybd_event(VK_RETURN, 0, KEYEVENTF_KEYUP, 0);
        }
        if (box != 0 && gone("C:\\WINDOWS\\DESKTOP\\Memo.txt")) {
            for (int wait = 0; wait < 100 && SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) != 3;
                 wait++) {
                Sleep(20);
            }
            if (SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 3 &&
                GetFileAttributesA("C:\\RECYCLED\\DC0.TXT") != NO_FILE) {
                checks |= APP_DESKTOP_FILES_DELETED;
            }
        }

        SendMessageA(view, WM_COMMAND, MENU_AUTO_ARRANGE, 0);
        if ((GetWindowLongA(list, GWL_STYLE) & LVS_AUTOARRANGE) != 0) {
            checks |= APP_DESKTOP_FILES_ARRANGE;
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
