/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL.EXE's Program Manager DDE (ADR-230; win95-winrar-measured.md §10),
 * spoken to as an installer speaks: DdeConnect to PROGMAN; CreateGroup of a
 * new group makes its Start menu folder and its window before the answer, of
 * an existing one no second window, and the window shows what comes in the
 * folder after; AddItem writes the shortcut with its
 * arguments, folder and hot key, and ten arguments are refused whole; a
 * command line in quotes is the target whole, one without them its first word;
 * REQUEST "Groups" lists the group, and the group itself its line and its
 * item; DeleteItem removes the shortcut, DeleteGroup the folder, Reload is
 * refused and ExitProgman acknowledged. It reports what it found in its exit
 * status (ADR-029).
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
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) unsigned int __stdcall DdeInitializeA(unsigned long *pidInst,
                                                            void *pfnCallback,
                                                            unsigned long afCmd,
                                                            unsigned long ulRes);
__declspec(dllimport) unsigned long __stdcall DdeCreateStringHandleA(unsigned long idInst,
                                                                     const char *psz,
                                                                     int iCodePage);
__declspec(dllimport) unsigned long __stdcall DdeConnect(unsigned long idInst,
                                                         unsigned long hszService,
                                                         unsigned long hszTopic, void *pCC);
__declspec(dllimport) unsigned long __stdcall DdeClientTransaction(
    unsigned char *pData, unsigned long cbData, unsigned long hConv, unsigned long hszItem,
    unsigned int wFmt, unsigned int wType, unsigned long dwTimeout, unsigned long *pdwResult);
__declspec(dllimport) unsigned long __stdcall DdeGetData(unsigned long hData,
                                                         unsigned char *pDst,
                                                         unsigned long cbMax,
                                                         unsigned long cbOff);
__declspec(dllimport) int __stdcall DdeFreeDataHandle(unsigned long hData);
__declspec(dllimport) int __stdcall DdeDisconnect(unsigned long hConv);
__declspec(dllimport) int __stdcall DdeUninitialize(unsigned long idInst);
__declspec(dllimport) unsigned int __stdcall DdeGetLastError(unsigned long idInst);

#define CF_TEXT 1U
#define APPCMD_CLIENTONLY 0x00000010UL
#define XTYP_EXECUTE 0x4050U
#define XTYP_REQUEST 0x20B0U
#define DDE_FACK 0x8000UL
#define DMLERR_NOTPROCESSED 0x4009U
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define NO_FILE 0xFFFFFFFFUL
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define LVM_GETITEMCOUNT 0x1004U
#define CABINET "CabinetWClass"
#define GROUP "C:\\WINDOWS\\Start Menu\\Programs\\Forever Tools"
#define LINK GROUP "\\Notes.lnk"

static unsigned long instance;
static unsigned long conversation;
static unsigned char bytes[2048];

static unsigned long __stdcall callback(unsigned int type, unsigned int format,
                                         unsigned long conv, unsigned long hsz1,
                                         unsigned long hsz2, unsigned long data,
                                         unsigned long data1, unsigned long data2)
{
    (void) type;
    (void) format;
    (void) conv;
    (void) hsz1;
    (void) hsz2;
    (void) data;
    (void) data1;
    (void) data2;

    return 0;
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

static int cabinets(const char *caption)
{
    int count = 0;
    void *at = 0;

    while ((at = FindWindowExA(0, at, CABINET, caption)) != 0) {
        count++;
    }

    return count;
}

/* An execute's answer: 1 and DDE_FACK done, 0 and DMLERR_NOTPROCESSED refused (98P2:18-26). */
static int executed(const char *text)
{
    unsigned long result = 0;
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return DdeClientTransaction((unsigned char *) text, length + 1, conversation, 0, 0,
                                XTYP_EXECUTE, WAIT_MS, &result) == 1 &&
           (result & 0xFFFFUL) == DDE_FACK;
}

static int refused(const char *text)
{
    unsigned long result = 0;
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return DdeClientTransaction((unsigned char *) text, length + 1, conversation, 0, 0,
                                XTYP_EXECUTE, WAIT_MS, &result) == 0 &&
           DdeGetLastError(instance) == DMLERR_NOTPROCESSED;
}

/* A request's text, in @p out, or "" when none came. */
static const char *requested(const char *item, char *out, unsigned long size)
{
    unsigned long result = 0;
    unsigned long name = DdeCreateStringHandleA(instance, item, 0);
    unsigned long data = DdeClientTransaction(0, 0, conversation, name, CF_TEXT, XTYP_REQUEST,
                                              WAIT_MS, &result);

    out[0] = '\0';
    if (data > 1) {
        unsigned long got = DdeGetData(data, (unsigned char *) out, size - 1, 0);

        out[got < size ? got : size - 1] = '\0';
        DdeFreeDataHandle(data);
    }

    return out;
}

static unsigned long read_link(const char *path)
{
    void *file = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    unsigned long read = 0;

    if (file == (void *) -1) {
        return 0;
    }
    ReadFile(file, bytes, sizeof(bytes), &read, 0);
    CloseHandle(file);

    return read;
}

static unsigned long check_server(void)
{
    static char text[1024];
    unsigned long checks = 0;

    /* CreateGroup: its folder and its window there at the answer; again, no second one. */
    if (executed("[CreateGroup(Forever Tools)]") &&
        GetFileAttributesA(GROUP) != NO_FILE && cabinets("Forever Tools") == 1 &&
        executed("[CreateGroup(Forever Tools)]") && cabinets("Forever Tools") == 1) {
        checks |= APP_PROGMAN_GROUP;
    }

    /* AddItem: Notepad with an argument, its folder, hot key 1601, minimized (98P2:30-45). */
    unsigned long size = 0;

    if (executed("[AddItem(C:\\WINDOWS\\NOTEPAD.EXE C:\\README.TXT,Notes,,,,,C:\\WINDOWS,1601,1)]")) {
        size = read_link(LINK);
    }
    /* The group's window, open since CreateGroup, follows its folder: the shortcut comes in it. */
    void *view = FindWindowExA(FindWindowA(CABINET, "Forever Tools"), 0, "SHELLDLL_DefView", 0);
    void *list = view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
    int shown = 0;

    for (unsigned long waited = 0; list != 0 && waited < WAIT_MS && !shown; waited += POLL_MS) {
        shown = SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 1;
        if (!shown) {
            Sleep(POLL_MS);
        }
    }
    if (shown) {
        checks |= APP_PROGMAN_FOLLOWED;
    }
    if (size > 0x4C && (bytes[0x14] & 0x20) != 0 && bytes[0x3C] == 7 && bytes[0x40] == 0x41 &&
        bytes[0x41] == 0x06 &&
        refused("[AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Ten,,,,,,,,1)]") &&
        GetFileAttributesA(GROUP "\\Ten.lnk") == NO_FILE) {
        checks |= APP_PROGMAN_ITEM;
    }

    /* Requests: the groups; the group's line, then its item's (98P2:6-17). */
    int listed = holds(requested("Groups", text, sizeof(text)), "Forever Tools\r\n");
    const char *group = requested("Forever Tools", text, sizeof(text));

    if (listed && starts(group, "\"Forever Tools\",C:\\WINDOWS\\STARTM~1\\PROGRAMS\\") &&
        holds(group, ",1,1\r\n\"Notes\",\"C:\\WINDOWS\\NOTEPAD.EXE C:\\README.TXT\",") &&
        holds(group, ",C:\\WINDOWS,C:\\WINDOWS\\NOTEPAD.EXE,32,32,0,1601,1\r\n")) {
        checks |= APP_PROGMAN_REQUESTED;
    }

    /*
     * A command line in quotes is the target whole, with no arguments; without
     * them, a long path is cut at its first space (98P2:145-162). An AddItem
     * that names no working directory gets its target's folder (98P2:30-45).
     */
    void *target = 0;

    if (CreateDirectoryA("C:\\Long Folder Name", 0)) {
        target = CreateFileA("C:\\Long Folder Name\\A long target name.txt", GENERIC_WRITE, 0, 0,
                             CREATE_ALWAYS, 0, 0);
    }
    if (target != 0 && target != (void *) -1) {
        CloseHandle(target);
        if (executed("[AddItem(\"C:\\Long Folder Name\\A long target name.txt\",Long)]") &&
            read_link(GROUP "\\Long.lnk") > 0x4C && (bytes[0x14] & 0x20) == 0 &&
            (bytes[0x14] & 0x10) != 0 &&
            executed("[AddItem(C:\\Long Folder Name\\A long target name.txt,Long2)]") &&
            read_link(GROUP "\\Long2.lnk") > 0x4C && (bytes[0x14] & 0x20) != 0) {
            checks |= APP_PROGMAN_QUOTED;
        }
    }

    /* DeleteItem, Reload refused, ExitProgman acknowledged, DeleteGroup (98P2:207-283). */
    if (executed("[DeleteItem(Notes)]") && GetFileAttributesA(LINK) == NO_FILE &&
        refused("[Reload()]") && executed("[ExitProgman(1)]") &&
        executed("[DeleteGroup(Forever Tools)]") && GetFileAttributesA(GROUP) == NO_FILE) {
        checks |= APP_PROGMAN_DELETED;
    }

    return checks;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;

    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    if (DdeInitializeA(&instance, (void *) callback, APPCMD_CLIENTONLY, 0) == 0) {
        unsigned long service = DdeCreateStringHandleA(instance, "PROGMAN", 0);

        conversation = DdeConnect(instance, service, service, 0);
        if (conversation != 0) {
            checks |= APP_PROGMAN_CONNECTED;
            checks |= check_server();
            DdeDisconnect(conversation);
        }
        DdeUninitialize(instance);
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
