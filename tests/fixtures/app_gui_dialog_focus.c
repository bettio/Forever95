/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Where the dialog manager puts the focus when a dialog shows itself inside
 * its WM_INITDIALOG and answers TRUE, as Windows 95's Color box does (run 12's
 * Q100CFND dm1 and dl1). A modal one, its owner disabled by DialogBox and so
 * the focus nowhere, is activated without WM_SETFOCUS; then its first tab
 * stop takes the focus and DM_GETDEFID follows its WM_WINDOWPOSCHANGED (not
 * its end, where Windows 95 too hands the box the focus from the edit). A
 * modeless one, made while its owner has the focus, hears WM_SETFOCUS from
 * the owner, and its first tab stop has the focus when the call returns,
 * also when it answers FALSE: its WM_SETFOCUS passes the focus on (dl2). It
 * reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance,
                                                            const void *hDialogTemplate,
                                                            void *hWndParent, void *lpDialogFunc,
                                                            long dwInitParam);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const void *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define SW_SHOW 5
#define WM_SETFOCUS 0x0007U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_INITDIALOG 0x0110U
#define WM_TIMER 0x0113U
#define DM_GETDEFID 0x0400U
#define IDOK 1
#define ID_EDIT 101
#define FOCUS_TIMER 1U

/*
 * A popup with a caption, not WS_VISIBLE, holding the edit 101, its first
 * tab stop, and an OK button, as Q100CFND's plain dialogs are. Every item
 * starts on a DWORD.
 */
/* clang-format off: one line for the header, one or two for each item. */
__attribute__((aligned(4))) static const unsigned short layout[] = {
    0x0080, 0x80C0, 0x0000, 0x0000, 2, 10, 10, 120, 60, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 5, 60, 12, ID_EDIT, 0xFFFF, 0x0081, 0, 0, 0,
    0x0001, 0x5001, 0x0000, 0x0000, 70, 30, 40, 14, IDOK, 0xFFFF, 0x0080, 'O', 'K', 0, 0,
};
/* clang-format on */

static void *owner;
static int modal_told;
static int modal_ending;
static int modal_placed;
static int modal_asked_after;
static int modal_first;
static int modeless_told;
static int modeless_answer;

static int __stdcall modal_procedure(void *box, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        ShowWindow(box, SW_SHOW);
        SetTimer(box, FOCUS_TIMER, 50, 0);
        return 1;
    }
    if (message == WM_SETFOCUS && !modal_ending) {
        modal_told++;
    } else if (message == WM_WINDOWPOSCHANGED) {
        modal_placed = 1;
    } else if (message == DM_GETDEFID && modal_placed) {
        modal_asked_after = 1;
    } else if (message == WM_TIMER && wparam == FOCUS_TIMER) {
        KillTimer(box, FOCUS_TIMER);
        modal_first = GetFocus() != 0 && GetFocus() == GetDlgItem(box, ID_EDIT);
        modal_ending = 1;
        EndDialog(box, IDOK);
        return 1;
    }

    return 0;
}

static int __stdcall modeless_procedure(void *box, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        ShowWindow(box, SW_SHOW);
        return modeless_answer;
    }
    if (message == WM_SETFOCUS && (void *) wparam == owner) {
        modeless_told = 1;
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_OWNER"};
    unsigned long checks = 0;
    void *box;

    (void) RegisterClassA(&kind);
    owner = CreateWindowExA(0, "F95_OWNER", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10,
                            300, 200, 0, 0, GetModuleHandleA(0), 0);
    if (owner == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    (void) SetFocus(owner);
    if (DialogBoxIndirectParamA(GetModuleHandleA(0), layout, owner, (void *) modal_procedure, 0) ==
        IDOK) {
        if (modal_told == 0) {
            checks |= APP_GUI_DIALOG_FOCUS_QUIET;
        }
        if (modal_first) {
            checks |= APP_GUI_DIALOG_FOCUS_FIRST;
        }
        if (modal_asked_after) {
            checks |= APP_GUI_DIALOG_FOCUS_ASKED;
        }
    }

    (void) SetFocus(owner);
    modeless_answer = 1;
    box = CreateDialogIndirectParamA(GetModuleHandleA(0), layout, owner,
                                     (void *) modeless_procedure, 0);
    if (box != 0) {
        if (modeless_told) {
            checks |= APP_GUI_DIALOG_FOCUS_TOLD;
        }
        if (GetFocus() != 0 && GetFocus() == GetDlgItem(box, ID_EDIT)) {
            checks |= APP_GUI_DIALOG_FOCUS_MODELESS;
        }
        (void) DestroyWindow(box);
    }

    (void) SetFocus(owner);
    modeless_answer = 0;
    box = CreateDialogIndirectParamA(GetModuleHandleA(0), layout, owner,
                                     (void *) modeless_procedure, 0);
    if (box != 0) {
        if (GetFocus() != 0 && GetFocus() == GetDlgItem(box, ID_EDIT)) {
            checks |= APP_GUI_DIALOG_FOCUS_PASSED;
        }
        (void) DestroyWindow(box);
    }
    (void) DestroyWindow(owner);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
