/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The Explorer-style file boxes over files the program makes itself, each
 * looked at and ended by its hook:
 *   - a pattern given in the file name's place is what the list shows, until
 *     another type is chosen: the first type here has a blank after its own
 *     pattern, which no name matches;
 *   - a starting folder written with a backslash at its end is that folder.
 * It reports what held in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long lStructSize;
    void *hwndOwner;
    void *hInstance;
    const char *lpstrFilter;
    char *lpstrCustomFilter;
    unsigned long nMaxCustFilter;
    unsigned long nFilterIndex;
    char *lpstrFile;
    unsigned long nMaxFile;
    char *lpstrFileTitle;
    unsigned long nMaxFileTitle;
    const char *lpstrInitialDir;
    const char *lpstrTitle;
    unsigned long Flags;
    unsigned short nFileOffset;
    unsigned short nFileExtension;
    const char *lpstrDefExt;
    long lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} OPENFILENAMEA;

typedef struct
{
    void *hwndFrom;
    unsigned int idFrom;
    unsigned int code;
} NMHDR;

__declspec(dllimport) int __stdcall GetOpenFileNameA(OPENFILENAMEA *lpofn);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);

#define WM_NOTIFY 0x004EU
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_END 0x23U
#define IDCANCEL 2U
#define CMB1 0x0470
#define LST2 0x0461
#define LVM_GETITEMCOUNT 0x1004U
#define CDN_FOLDERCHANGE (0U - 603U)
#define CDM_GETFOLDERPATH (0x0400U + 102U)
#define OFN_ENABLEHOOK 0x00000020UL
#define OFN_EXPLORER 0x00080000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define NAME_SIZE 260

static char name[NAME_SIZE];
static char folder[NAME_SIZE];
static long listed;
static long listed_after;

static long items_of(void *box)
{
    return SendMessageA(GetDlgItem(GetDlgItem(box, LST2), 1), LVM_GETITEMCOUNT, 0, 0);
}

/* Counts the list as the box comes up, and once its last type is chosen, then cancels it. */
static unsigned int __stdcall looking_hook(void *child, unsigned int message, unsigned int wparam,
                                           long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const NMHDR *) lparam)->code == CDN_FOLDERCHANGE) {
        void *box = GetParent(child);

        SendMessageA(box, CDM_GETFOLDERPATH, sizeof(folder), (long) folder);
        listed = items_of(box);
        SendMessageA(GetDlgItem(box, CMB1), WM_KEYDOWN, VK_END, 0);
        listed_after = items_of(box);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

static int look(const char *pattern, const char *start)
{
    static OPENFILENAMEA box;
    unsigned long at = 0;

    app_fill(&box, 0, sizeof(box));
    for (; pattern[at] != '\0'; at++) {
        name[at] = pattern[at];
    }
    name[at] = '\0';
    folder[0] = '\0';
    listed = -1;
    listed_after = -1;
    box.lStructSize = sizeof(box);
    box.lpstrFilter = "Notes\0 *.not \0Others\0*.oth\0";
    box.nFilterIndex = 1;
    box.lpstrFile = name;
    box.nMaxFile = sizeof(name);
    box.lpstrInitialDir = start;
    box.Flags = OFN_EXPLORER | OFN_ENABLEHOOK;
    box.lpfnHook = (void *) looking_hook;

    return !GetOpenFileNameA(&box);
}

static int make_file(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);

    return file != INVALID_HANDLE_VALUE && CloseHandle(file);
}

static int make_files(void)
{
    return CreateDirectoryA("C:\\BOX", 0) && make_file("C:\\BOX\\ONE.NOT") &&
           make_file("C:\\BOX\\TWO.NOT") && make_file("C:\\BOX\\THREE.NOT") &&
           make_file("C:\\BOX\\FOUR.OTH");
}

/* The same box without a pattern shows none of them: its first type matches nothing. */
static int check_pattern(void)
{
    return look("*.not", "C:\\BOX") && listed == 3 && listed_after == 1 && look("", "C:\\BOX") &&
           listed == 0 && listed_after == 1;
}

static int check_folder(void)
{
    return look("", "C:\\BOX\\") && app_text_equal(folder, "C:\\BOX") && look("", "C:\\") &&
           app_text_equal(folder, "C:\\");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (make_files()) {
        checks |= check_pattern() ? APP_GUI_FILE_BOX_PATTERN : 0;
        checks |= check_folder() ? APP_GUI_FILE_BOX_FOLDER : 0;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
