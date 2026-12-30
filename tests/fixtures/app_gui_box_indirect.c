/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * MessageBoxIndirectA beyond what Q119BOX asked of Windows 95: a box's words
 * by their numbers in the program's string table, Help told to the program's
 * callback and, without one, to the owner by WM_HELP, the box staying and
 * its owner disabled until OK, and what makes no box, the last error left
 * alone. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    unsigned int cbSize;
    int iContextType;
    int iCtrlId;
    void *hItemHandle;
    unsigned long dwContextId;
    POINT MousePos;
} HELPINFO;

typedef void(__stdcall *MSGBOXCALLBACK)(HELPINFO *info);
typedef void(__stdcall *TIMERPROC)(void *hwnd, unsigned int message, unsigned int id,
                                   unsigned long time);

typedef struct
{
    unsigned int cbSize;
    void *hwndOwner;
    void *hInstance;
    const char *lpszText;
    const char *lpszCaption;
    unsigned long dwStyle;
    const char *lpszIcon;
    unsigned long dwContextHelpId;
    MSGBOXCALLBACK lpfnMsgBoxCallback;
    unsigned long dwLanguageId;
} MSGBOXPARAMSA;

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) unsigned long __stdcall GetWindowContextHelpId(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall MessageBoxIndirectA(const MSGBOXPARAMSA *lpMsgBoxParams);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, TIMERPROC lpTimerFunc);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);

#define MARK 0x5A5A5A5AUL
#define MB_OK 0x0000UL
#define MB_USERICON 0x0080UL
#define MB_HELP 0x4000UL
#define IDOK 1
#define IDCANCEL 2
#define IDHELP 9
#define TEXT_ID 0xFFFF
#define WM_HELP 0x0053U
#define WM_COMMAND 0x0111U
#define WS_OVERLAPPED 0x00000000UL
#define GWL_WNDPROC (-4)
#define HELPINFO_WINDOW 1
#define HELP_ID 0x1234UL
#define TICK_MS 50U
#define ROOM 40

static const char *title;
static void *box;
static void *owner;
static int ticks;
static int callback_told;
static int owner_told;
static int stayed;
static int owner_waited;
static unsigned long box_help_id;
static char text_shown[ROOM];

static int about_the_box(const HELPINFO *info)
{
    return info->cbSize == sizeof(*info) && info->iContextType == HELPINFO_WINDOW &&
           info->iCtrlId == IDHELP && info->hItemHandle == box && info->dwContextId == HELP_ID;
}

static void __stdcall help(HELPINFO *info)
{
    callback_told += about_the_box(info) ? 1 : 100;
}

static long __stdcall owner_procedure(void *window, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_HELP) {
        owner_told += about_the_box((const HELPINFO *) lparam) ? 1 : 100;
        return 1;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* Help on the first tick that finds the box, and OK on the third. */
static void __stdcall tick(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *found = FindWindowA(0, title);

    (void) hwnd;
    (void) message;
    (void) id;
    (void) time;

    if (found == 0) {
        return;
    }
    ticks++;
    if (ticks == 1) {
        box = found;
        box_help_id = GetWindowContextHelpId(box);
        owner_waited = owner != 0 && !IsWindowEnabled(owner);
        GetWindowTextA(GetDlgItem(box, TEXT_ID), text_shown, ROOM);
        PostMessageA(box, WM_COMMAND, IDHELP, (long) GetDlgItem(box, IDHELP));
    } else if (ticks == 3) {
        stayed = found == box;
        PostMessageA(box, WM_COMMAND, IDCANCEL, (long) GetDlgItem(box, IDCANCEL));
    }
}

/* The box's answer, or -1 when the last error changed. */
static int show(const MSGBOXPARAMSA *given, const char *named)
{
    unsigned int timer = SetTimer(0, 0, TICK_MS, tick);
    int answer;

    title = named;
    ticks = 0;
    stayed = 0;
    callback_told = 0;
    owner_told = 0;
    SetLastError(MARK);
    answer = MessageBoxIndirectA(given);
    KillTimer(0, timer);

    return GetLastError() == MARK ? answer : -1;
}

void mainCRTStartup(void)
{
    MSGBOXPARAMSA given;
    unsigned long checks = 0;

    app_fill(&given, 0, sizeof(given));
    given.cbSize = sizeof(given);
    given.hInstance = GetModuleHandleA(0);
    given.lpszText = (const char *) 5;
    given.lpszCaption = (const char *) 6;
    given.dwStyle = MB_OK;
    given.dwContextHelpId = HELP_ID;
    given.lpfnMsgBoxCallback = help;
    if (show(&given, "Titled") == IDOK && app_text_equal(text_shown, "Words of a table") &&
        box_help_id == 0 && callback_told == 0 && stayed) {
        checks |= APP_GUI_BOX_INDIRECT_WORDS;
    }

    given.lpszText = "Help me";
    given.lpszCaption = "Helped";
    given.dwStyle = MB_OK | MB_HELP;
    if (show(&given, "Helped") == IDOK && callback_told == 1 && stayed && box_help_id == HELP_ID) {
        checks |= APP_GUI_BOX_INDIRECT_CALLBACK;
    }

    owner = CreateWindowExA(0, "STATIC", "owner", WS_OVERLAPPED, 0, 0, 100, 100, 0, 0,
                            given.hInstance, 0);
    SetWindowLongA(owner, GWL_WNDPROC, (long) owner_procedure);
    given.hwndOwner = owner;
    given.lpfnMsgBoxCallback = 0;
    if (show(&given, "Helped") == IDOK && callback_told == 0 && owner_told == 1 && stayed &&
        owner_waited && IsWindowEnabled(owner)) {
        checks |= APP_GUI_BOX_INDIRECT_OWNER;
    }

    given.dwStyle = MB_OK | MB_USERICON;
    given.lpszIcon = (const char *) 99;
    if (show(&given, "Helped") == 0 && ticks == 0 && IsWindowEnabled(owner)) {
        given.dwStyle = MB_OK;
        given.lpszText = (const char *) 99;
        if (show(&given, "Helped") == 0 && ticks == 0 && show(0, "Helped") == 0) {
            checks |= APP_GUI_BOX_INDIRECT_REFUSED;
        }
    }
    DestroyWindow(owner);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
