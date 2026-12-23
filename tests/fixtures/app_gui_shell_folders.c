/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHELL32 tells a shell's desktop (ADR-228), told here to a window of
 * class Progman of the program's own: ShellExecuteA on a folder, spelt three
 * ways and as a drive's root, or on nothing, which is C:\, sends WM_COPYDATA
 * of kind 2 with the show command and the full path, or its 8.3 form when the
 * full one is too long to carry, and answers 7207 at once with the last error
 * 14, as Windows 95's shell did (ADR-664); a
 * desktop that does not take it, and no desktop at all, leave a folder
 * answered as before, 31 with the error 1155. ShellExecuteExA sends the same
 * for a folder's list, and the shell's own names for My Computer's and the
 * Recycle Bin's; asked of the item's menu, it answers 42. SHChangeNotify sends kind 3:
 * the event, the flags, then two paths, a list's path, or two values; and
 * SHFileOperationA's first file into an empty Recycle Bin tells the desktop
 * the bin's icon changed. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    unsigned long dwData;
    unsigned long cbData;
    void *lpData;
} COPYDATASTRUCT;

/* Windows 95 reads it packed into 30 bytes. */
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) unsigned long __stdcall GetShortPathNameA(const char *lpszLongPath,
                                                                char *lpszShortPath,
                                                                unsigned long cchBuffer);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) int __stdcall ShellExecuteExA(void *lpExecInfo);
__declspec(dllimport) void *__stdcall ILCreateFromPath(const char *pszPath);
__declspec(dllimport) void __stdcall SHFree(void *pv);
__declspec(dllimport) void __stdcall SHChangeNotify(long wEventId, unsigned int uFlags,
                                                   const void *dwItem1, const void *dwItem2);
__declspec(dllimport) long __stdcall SHGetSpecialFolderLocation(void *hwndOwner, int nFolder,
                                                               void **ppidl);
__declspec(dllimport) int __stdcall SHGetPathFromIDListA(const void *pidl, char *pszPath);
__declspec(dllimport) int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);

#define WM_COPYDATA 0x004AU
#define WS_POPUP 0x80000000UL
#define SW_SHOWNORMAL 1
#define SW_SHOWMINIMIZED 2
#define SHELL_OPEN_FOLDER 2UL
#define SHELL_CHANGE 3UL
#define SHCNE_RENAMEITEM 0x00000001L
#define SHCNE_UPDATEDIR 0x00001000L
#define SHCNE_UPDATEITEM 0x00002000L
#define SHCNE_UPDATEIMAGE 0x00008000L
#define SHCNF_IDLIST 0x0000U
#define SHCNF_PATH 0x0001U
#define SHCNF_DWORD 0x0003U
#define SHCNF_FLUSH 0x1000U
#define CSIDL_BITBUCKET 0x000A
#define CSIDL_DESKTOPDIRECTORY 0x0010
#define CSIDL_DRIVES 0x0011
#define SEE_MASK_IDLIST 0x0004UL
#define SEE_MASK_INVOKEIDLIST 0x000CUL
#define SEE_MASK_FLAG_NO_UI 0x0400UL
#define FOLDER_OPENED 7207UL
#define MENU_DID 42UL
#define ERROR_OUTOFMEMORY 14UL
#define FO_DELETE 3U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define SE_ERR_NOASSOC 31UL
#define ERROR_NO_ASSOCIATION 1155UL
#define SENTINEL 0x5A5AUL

static volatile long taken = 1;
static volatile int told;
static volatile unsigned long told_kind;
static volatile unsigned long told_size;
static unsigned char told_bytes[256];

static long __stdcall desktop_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                   long lparam)
{
    if (message == WM_COPYDATA) {
        const COPYDATASTRUCT *data = (const COPYDATASTRUCT *) lparam;
        const unsigned char *bytes = data->lpData;

        told++;
        told_kind = data->dwData;
        told_size = data->cbData;
        for (unsigned long index = 0; index < data->cbData && index < sizeof(told_bytes) - 1;
             index++) {
            told_bytes[index] = bytes[index];
            told_bytes[index + 1] = 0;
        }
        return taken;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long told_word(unsigned long at)
{
    return (unsigned long) told_bytes[at] | ((unsigned long) told_bytes[at + 1] << 8) |
           ((unsigned long) told_bytes[at + 2] << 16) | ((unsigned long) told_bytes[at + 3] << 24);
}

static int same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

/* One notice of kind 2, with the show command and the path. */
static int told_to_open(int show, const char *path)
{
    return told == 1 && told_kind == SHELL_OPEN_FOLDER && told_word(0) == (unsigned long) show &&
           same((const char *) told_bytes + 4, path);
}

/* A folder sent: 7207, the error 14, and the notice. */
static int sent(const char *verb, const char *file, int show, const char *path)
{
    unsigned long answer;

    told = 0;
    SetLastError(SENTINEL);
    answer = (unsigned long) ShellExecuteA(0, verb, file, 0, 0, show);

    return answer == FOLDER_OPENED && GetLastError() == ERROR_OUTOFMEMORY &&
           told_to_open(show, path);
}

/* A request by a list alone: its answer, its instance, and what the last error says. */
static int by_list(unsigned long mask, const char *verb, const void *list, int show,
                   unsigned long instance, unsigned long error)
{
    /* SHELLEXECUTEINFOA's fifteen words. */
    static unsigned long words[15];

    words[0] = sizeof(words);
    words[1] = mask | SEE_MASK_FLAG_NO_UI;
    words[3] = (unsigned long) verb;
    words[7] = (unsigned long) show;
    words[8] = SENTINEL;
    words[9] = (unsigned long) list;
    told = 0;
    SetLastError(SENTINEL);

    return ShellExecuteExA(words) == (instance > 32) && words[8] == instance &&
           GetLastError() == error;
}

static unsigned long check_lists(void)
{
    void *drives = 0;
    void *bin = 0;
    void *folder = ILCreateFromPath("C:\\SHELL");
    int right =
        folder != 0 && SHGetSpecialFolderLocation(0, CSIDL_DRIVES, &drives) == 0 &&
        SHGetSpecialFolderLocation(0, CSIDL_BITBUCKET, &bin) == 0 &&
        by_list(SEE_MASK_IDLIST, 0, drives, SW_SHOWNORMAL, FOLDER_OPENED, ERROR_OUTOFMEMORY) &&
        told_to_open(SW_SHOWNORMAL, "::DRIVES") &&
        by_list(SEE_MASK_INVOKEIDLIST, 0, bin, SW_SHOWMINIMIZED, MENU_DID, ERROR_OUTOFMEMORY) &&
        told_to_open(SW_SHOWMINIMIZED, "::BITBUCKET") &&
        by_list(SEE_MASK_INVOKEIDLIST, "Explore", folder, SW_SHOWNORMAL, MENU_DID,
                ERROR_OUTOFMEMORY) &&
        told_to_open(SW_SHOWNORMAL, "C:\\SHELL") &&
        by_list(SEE_MASK_IDLIST, "print", drives, SW_SHOWNORMAL, SE_ERR_NOASSOC,
                ERROR_NO_ASSOCIATION) &&
        told == 0 && sent("open", 0, SW_SHOWNORMAL, "C:\\") &&
        sent(0, "", SW_SHOWNORMAL, "C:\\");

    SHFree(folder);
    SHFree(bin);
    SHFree(drives);

    return right ? APP_SHELL_FOLDERS_LISTS : 0;
}

/*
 * A folder whose path is too long to carry goes in its 8.3 form: C:\SHELL and
 * two names of 118 letters, 246 characters in all.
 */
static int long_sent(void)
{
    static char path[260];
    static char short_path[260];
    int at = 0;

    for (const char *head = "C:\\SHELL\\"; *head != '\0'; head++) {
        path[at++] = *head;
    }
    for (int index = 0; index < 118; index++) {
        path[at++] = 'A';
    }
    path[at] = '\0';
    if (!CreateDirectoryA(path, 0)) {
        return 0;
    }
    path[at++] = '\\';
    for (int index = 0; index < 118; index++) {
        path[at++] = 'B';
    }
    path[at] = '\0';

    return CreateDirectoryA(path, 0) && GetShortPathNameA(path, short_path, sizeof(short_path)) != 0 &&
           sent("open", path, SW_SHOWNORMAL, short_path);
}

/* A change told with two paths: kind 3, the event, the flags, the paths one after the other. */
static int changed(long event, unsigned int flags, const char *first, const char *second)
{
    unsigned long length = 0;

    while (first[length] != '\0') {
        length++;
    }
    told = 0;
    SHChangeNotify(event, flags, first, second);

    return told == 1 && told_kind == SHELL_CHANGE && told_word(0) == (unsigned long) event &&
           told_word(4) == flags && same((const char *) told_bytes + 8, first) &&
           same((const char *) told_bytes + 8 + length + 1, second != 0 ? second : "");
}

static unsigned long check_changes(void)
{
    unsigned long checks = 0;
    void *pidl = 0;
    char path[260];

    if (changed(SHCNE_UPDATEITEM, SHCNF_PATH | SHCNF_FLUSH, "C:\\SHELL\\START.TXT", 0) &&
        changed(SHCNE_RENAMEITEM, SHCNF_PATH, "C:\\SHELL\\A.TXT", "C:\\SHELL\\B.TXT")) {
        checks |= APP_SHELL_FOLDERS_CHANGE_PATH;
    }

    /* A list is told as its path, the flags then saying SHCNF_PATH; two values as they are. */
    told = 0;
    if (SHGetSpecialFolderLocation(0, CSIDL_DESKTOPDIRECTORY, &pidl) == 0 &&
        SHGetPathFromIDListA(pidl, path)) {
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_IDLIST, pidl, 0);
    }
    int listed = told == 1 && told_kind == SHELL_CHANGE && told_word(0) == SHCNE_UPDATEDIR &&
                 told_word(4) == SHCNF_PATH && same((const char *) told_bytes + 8, path);

    told = 0;
    SHChangeNotify(SHCNE_UPDATEIMAGE, SHCNF_DWORD, (const void *) 7, (const void *) 9);
    if (listed && told == 1 && told_word(0) == SHCNE_UPDATEIMAGE && told_word(4) == SHCNF_DWORD &&
        told_word(8) == 7 && told_word(12) == 9) {
        checks |= APP_SHELL_FOLDERS_CHANGE_LIST;
    }

    return checks;
}

/* The desktop's own document into the empty bin: one notice that its icon is now the full one. */
static unsigned long check_bin(void)
{
    SHFILEOPSTRUCTA operation = {0};
    int answer;

    operation.wFunc = FO_DELETE;
    operation.pFrom = "C:\\WINDOWS\\DESKTOP\\NOTE.TXT\0";
    operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;
    told = 0;
    answer = SHFileOperationA(&operation);

    return answer == 0 && told == 1 && told_kind == SHELL_CHANGE &&
                   told_word(0) == SHCNE_UPDATEIMAGE && told_word(4) == SHCNF_DWORD &&
                   told_word(8) == 32
               ? APP_SHELL_FOLDERS_BIN
               : 0;
}

/* A folder answered as before: 31, the error 1155. */
static int as_before(const char *file)
{
    unsigned long answer;

    SetLastError(SENTINEL);
    answer = (unsigned long) ShellExecuteA(0, "open", file, 0, 0, SW_SHOWNORMAL);

    return answer == SE_ERR_NOASSOC && GetLastError() == ERROR_NO_ASSOCIATION;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned long checks = 0;
    void *desktop;

    wc.lpfnWndProc = desktop_proc;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "Progman";
    RegisterClassA(&wc);
    desktop = CreateWindowExA(0, "Progman", "Program Manager", WS_POPUP, 0, 0, 10, 10, 0, 0,
                              GetModuleHandleA(0), 0);

    if (sent("open", "C:\\SHELL", SW_SHOWNORMAL, "C:\\SHELL") &&
        sent(0, "c:\\shell", SW_SHOWMINIMIZED, "c:\\shell") &&
        sent("open", "C:\\SHELL\\", SW_SHOWNORMAL, "C:\\SHELL\\") &&
        sent("open", "C:\\", SW_SHOWNORMAL, "C:\\") && long_sent()) {
        checks |= APP_SHELL_FOLDERS_SENT;
    }

    checks |= check_lists();
    checks |= check_changes();
    checks |= check_bin();

    /* A desktop that does not take the folder, then none at all: answered as before. */
    taken = 0;
    told = 0;

    int refused = as_before("C:\\SHELL") && told == 1;

    DestroyWindow(desktop);
    told = 0;
    if (refused && as_before("C:\\SHELL") && told == 0) {
        checks |= APP_SHELL_FOLDERS_REFUSED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
