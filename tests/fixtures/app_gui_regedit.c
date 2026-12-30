/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's REGEDIT.EXE, started from C:\WINDOWS by its name alone and
 * worked as a user works it, its own commands posted and its boxes filled:
 * HKEY_CURRENT_USER opened; a string value made, named in the list's label
 * edit and given its data in the Edit String box; that branch exported to
 * C:\X.REG through the Save box, the value taken away and the file imported
 * back through the Open box; a computer that is none refused by Connect;
 * Print refused for want of a printer; and at its end the value still in
 * the registry. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegDeleteValueA(void *hKey, const char *lpValueName);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WM_SETTEXT 0x000CU
#define WM_CLOSE 0x0010U
#define WM_COMMAND 0x0111U
#define BM_SETCHECK 0x00F1U
#define PM_REMOVE 0x0001U
#define TVM_EXPAND 0x1102U
#define TVM_GETNEXTITEM 0x110AU
#define TVM_SELECTITEM 0x110BU
#define TVGN_ROOT 0x0000U
#define TVGN_NEXT 0x0001U
#define TVGN_CHILD 0x0004U
#define TVGN_CARET 0x0009U
#define TVE_EXPAND 0x0002U
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETEDITCONTROL 0x1018U
#define VK_RETURN 0x0D
#define SCAN_RETURN 0x1C
#define KEYEVENTF_KEYUP 0x0002U
#define IDOK 1
#define IDCANCEL 2
#define SW_SHOWNORMAL 1U
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define REG_SZ 1UL
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define WAIT_MS 15000UL
#define SETTLE_MS 600UL

/* REGEDIT's own: its class, its menus' commands (Q82MEX rgi), and its boxes' controls. */
#define REGEDIT_CLASS "RegEdit_RegEdit"
#define ID_IMPORT 0x0292
#define ID_EXPORT 0x0293
#define ID_CONNECT 0x0291
#define ID_PRINT 0x0294
#define ID_NEW_STRING 0x0298
#define ID_MODIFY 0x0390
#define ID_VALUE_DATA 1001
#define ID_COMPUTER 1100
#define ID_RANGE_ALL 1280
#define ID_RANGE_BRANCH 1281
/* The Save and Open boxes' file name (COMDLG32's edt1). */
#define ID_FILE_NAME 0x0480

#define VALUE_NAME "F95Test"
#define VALUE_DATA "hello"
#define EXPORT_FILE "C:\\X.REG"

static void *regedit;
static void *box;

/* Messages answered, until @p done says so or the time is up. */
static int pump_until(int (*done)(void), unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (done != 0 && done()) {
            return 1;
        }
        if (GetTickCount() - start >= ms) {
            return done == 0;
        }
        Sleep(20);
    }
}

static int regedit_up(void)
{
    regedit = FindWindowA(REGEDIT_CLASS, 0);
    return regedit != 0;
}

static int regedit_gone(void)
{
    return FindWindowA(REGEDIT_CLASS, 0) == 0;
}

static const char *box_title;

/*
 * A box is up once it is shown: it exists, findable, while its controls
 * and a template's own dialog inside it are still being made, until its
 * WM_INITDIALOG has returned.
 */
static int box_up(void)
{
    box = FindWindowA("#32770", box_title);
    return box != 0 && IsWindowVisible(box);
}

static int box_gone(void)
{
    return FindWindowA("#32770", box_title) == 0;
}

/* A box titled @p title up within the time; it is then in box. */
static int wait_box(const char *title)
{
    box_title = title;
    return pump_until(box_up, WAIT_MS);
}

static int wait_box_gone(void)
{
    return pump_until(box_gone, WAIT_MS);
}

static void press_return(void)
{
    keybd_event(VK_RETURN, SCAN_RETURN, 0, 0);
    keybd_event(VK_RETURN, SCAN_RETURN, KEYEVENTF_KEYUP, 0);
}

/* The value's data, as REG_SZ, into @p data; false when it is not there. */
static int value_is(const char *data)
{
    unsigned char found[64];
    unsigned long size = sizeof(found);
    unsigned long type = 0;
    int index;

    if (RegQueryValueExA(HKEY_CURRENT_USER, VALUE_NAME, 0, &type, found, &size) != 0 ||
        type != REG_SZ) {
        return 0;
    }
    for (index = 0; data[index] != '\0'; index++) {
        if (index >= (int) size || found[index] != (unsigned char) data[index]) {
            return 0;
        }
    }
    return index < (int) size && found[index] == 0;
}

static int value_named(void)
{
    return value_is("");
}

static int value_given(void)
{
    return value_is(VALUE_DATA);
}

static int value_back(void)
{
    return value_given();
}

/* The file REGEDIT wrote starts with its header. */
static int exported(void)
{
    char head[8];
    unsigned long read = 0;
    void *file = CreateFileA(EXPORT_FILE, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    int found;

    if (file == INVALID_HANDLE) {
        return 0;
    }
    found = ReadFile(file, head, sizeof(head), &read, 0) && read == sizeof(head) &&
            head[0] == 'R' && head[1] == 'E' && head[2] == 'G' && head[3] == 'E' &&
            head[4] == 'D' && head[5] == 'I' && head[6] == 'T' && head[7] == '4';
    CloseHandle(file);
    return found;
}

static void *tree;
static void *list;

/* Its keys under it in the tree, and its values in the list, which REGEDIT fills a while after. */
static int key_opened(void)
{
    long hkcu = SendMessageA(tree, TVM_GETNEXTITEM, TVGN_CARET, 0);

    return hkcu != 0 && SendMessageA(tree, TVM_GETNEXTITEM, TVGN_CHILD, hkcu) != 0 &&
           SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) >= 1;
}

static void *edit;

static int label_edit_up(void)
{
    edit = (void *) SendMessageA(list, LVM_GETEDITCONTROL, 0, 0);
    return edit != 0;
}

/* HKEY_CURRENT_USER, the second of My Computer's keys, selected and opened. */
static int open_current_user(void)
{
    long computer;
    long classes;
    long user;

    tree = FindWindowExA(regedit, 0, "SysTreeView32", 0);
    list = FindWindowExA(regedit, 0, "SysListView32", 0);
    if (tree == 0 || list == 0) {
        return 0;
    }
    computer = SendMessageA(tree, TVM_GETNEXTITEM, TVGN_ROOT, 0);
    classes = SendMessageA(tree, TVM_GETNEXTITEM, TVGN_CHILD, computer);
    user = SendMessageA(tree, TVM_GETNEXTITEM, TVGN_NEXT, classes);
    if (user == 0) {
        return 0;
    }
    SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, user);
    SendMessageA(tree, TVM_EXPAND, TVE_EXPAND, user);
    return pump_until(key_opened, WAIT_MS);
}

/* Edit > New > String Value, named in the list's label edit as a user types it. */
static int make_value(void)
{
    PostMessageA(regedit, WM_COMMAND, ID_NEW_STRING, 0);
    if (!pump_until(label_edit_up, WAIT_MS)) {
        return 0;
    }
    SendMessageA(edit, WM_SETTEXT, 0, (long) VALUE_NAME);
    press_return();
    return pump_until(value_named, WAIT_MS);
}

/* Modify: the Edit String box, its data given and OK pressed. */
static int modify_value(void)
{
    PostMessageA(regedit, WM_COMMAND, ID_MODIFY, 0);
    if (!wait_box("Edit String")) {
        return 0;
    }
    SendMessageA(GetDlgItem(box, ID_VALUE_DATA), WM_SETTEXT, 0, (long) VALUE_DATA);
    PostMessageA(box, WM_COMMAND, IDOK, 0);
    return wait_box_gone() && pump_until(value_given, WAIT_MS);
}

/*
 * Export, the selected branch: the Save box with REGEDIT's own part below
 * it, a dialog of its own inside the box.
 */
static int export_branch(void)
{
    void *part;

    PostMessageA(regedit, WM_COMMAND, ID_EXPORT, 0);
    if (!wait_box("Export Registry File")) {
        return 0;
    }
    part = FindWindowExA(box, 0, "#32770", 0);
    if (part == 0) {
        return 0;
    }
    SendMessageA(GetDlgItem(part, ID_RANGE_ALL), BM_SETCHECK, 0, 0);
    SendMessageA(GetDlgItem(part, ID_RANGE_BRANCH), BM_SETCHECK, 1, 0);
    SendMessageA(GetDlgItem(box, ID_FILE_NAME), WM_SETTEXT, 0, (long) EXPORT_FILE);
    PostMessageA(box, WM_COMMAND, IDOK, 0);
    return wait_box_gone() && pump_until(exported, WAIT_MS);
}

/* The value taken away, then the file imported back through the Open box. */
static int import_back(void)
{
    if (RegDeleteValueA(HKEY_CURRENT_USER, VALUE_NAME) != 0 || value_given()) {
        return 0;
    }
    PostMessageA(regedit, WM_COMMAND, ID_IMPORT, 0);
    if (!wait_box("Import Registry File")) {
        return 0;
    }
    SendMessageA(GetDlgItem(box, ID_FILE_NAME), WM_SETTEXT, 0, (long) EXPORT_FILE);
    PostMessageA(box, WM_COMMAND, IDOK, 0);
    if (!wait_box_gone() || !wait_box("Registry Editor")) {
        return 0;
    }
    /*
     * "Information in C:\X.REG has been successfully entered into the registry." Its lone OK is numbered
     * IDCANCEL, as every such box's.
     */
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    return wait_box_gone() && pump_until(value_back, WAIT_MS);
}

/* Connect: a computer that is none, refused with REGEDIT's own box. */
static int connect_refused(void)
{
    void *connect;
    int refused;

    PostMessageA(regedit, WM_COMMAND, ID_CONNECT, 0);
    if (!wait_box("Connect Network Registry")) {
        return 0;
    }
    connect = box;
    SendMessageA(GetDlgItem(connect, ID_COMPUTER), WM_SETTEXT, 0, (long) "NOSUCH");
    PostMessageA(connect, WM_COMMAND, IDOK, 0);
    /* "Unable to connect to Nosuch. Make sure that this computer is on the network, ..." */
    refused = wait_box("Error Connecting Network Registry");
    if (refused) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        refused = wait_box_gone();
    }
    if (IsWindow(connect)) {
        PostMessageA(connect, WM_COMMAND, IDCANCEL, 0);
        box_title = "Connect Network Registry";
        refused = refused && wait_box_gone();
    }
    return refused;
}

/* Print: no printer, refused with its box. */
static int print_refused(void)
{
    PostMessageA(regedit, WM_COMMAND, ID_PRINT, 0);
    if (!wait_box("Registry Editor")) {
        return 0;
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    return wait_box_gone();
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (WinExec("REGEDIT.EXE", SW_SHOWNORMAL) > 31 && pump_until(regedit_up, WAIT_MS)) {
        checks |= APP_REGEDIT_STARTED;
    }
    if (regedit != 0) {
        pump_until(0, SETTLE_MS);
        if (open_current_user()) {
            checks |= APP_REGEDIT_OPENED;
        }
        if ((checks & APP_REGEDIT_OPENED) != 0 && make_value()) {
            checks |= APP_REGEDIT_MADE;
        }
        if ((checks & APP_REGEDIT_MADE) != 0 && modify_value()) {
            checks |= APP_REGEDIT_MODIFIED;
        }
        if ((checks & APP_REGEDIT_MODIFIED) != 0 && export_branch()) {
            checks |= APP_REGEDIT_EXPORTED;
        }
        if ((checks & APP_REGEDIT_EXPORTED) != 0 && import_back()) {
            checks |= APP_REGEDIT_IMPORTED;
        }
        if (connect_refused()) {
            checks |= APP_REGEDIT_CONNECT;
        }
        if (print_refused()) {
            checks |= APP_REGEDIT_PRINT;
        }
        PostMessageA(regedit, WM_CLOSE, 0, 0);
        if (pump_until(regedit_gone, WAIT_MS) && value_given()) {
            checks |= APP_REGEDIT_CLOSED;
        }
        /* REGEDIT's process ends just after its window. */
        pump_until(0, SETTLE_MS);
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
