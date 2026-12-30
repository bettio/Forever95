/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A modal dialog whose owner its caller disabled first, as MFC disables its
 * frame around GetSaveFileNameA: when the dialog ends, the owner is active
 * again, still disabled, rather than another window of the program. A
 * message box over the owner so disabled ends the same way, as MFC's "Save
 * changes?" does. It reports through its exit status (ADR-029).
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

/* A DLGTEMPLATE with no controls, no menu, the dialog class and an empty title. */
typedef struct
{
    unsigned long style;
    unsigned long dwExtendedStyle;
    unsigned short cdit;
    short x;
    short y;
    short cx;
    short cy;
    unsigned short menu;
    unsigned short window_class;
    unsigned short title;
    unsigned short pad;
} TEMPLATE;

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
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance, const void *hDialogTemplate,
                                                            void *hWndParent, void *lpDialogFunc,
                                                            long dwInitParam);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText, const char *lpCaption,
                                                unsigned int uType);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes, unsigned long dwStackSize,
                                                   void *lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define DS_MODALFRAME 0x80UL
#define WM_INITDIALOG 0x0110U
#define WM_USER 0x0400U
#define WM_COMMAND 0x0111U
#define IDOK 1
/* The number of a lone OK. */
#define IDCANCEL 2
#define MB_OK 0U

static void *active_inside;

/* Shown and active first, then ended from its own queue. */
static int __stdcall procedure(void *hDlg, unsigned int message, unsigned int wParam, long lParam)
{
    (void) wParam;
    (void) lParam;
    if (message == WM_INITDIALOG) {
        (void) PostMessageA(hDlg, WM_USER, 0, 0);
        return 1;
    }
    if (message == WM_USER) {
        active_inside = GetActiveWindow();
        (void) EndDialog(hDlg, 7);
        return 1;
    }

    return 0;
}

/* Another thread answers the message box once it is up, as a person would. */
static unsigned long __stdcall answer_box(void *unused)
{
    (void) unused;
    for (int tries = 0; tries < 500; tries++) {
        void *box = FindWindowA("#32770", "F95 box");

        if (box != 0) {
            (void) PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
            return 1;
        }
        Sleep(20);
    }

    return 0;
}

void mainCRTStartup(void)
{
    static const TEMPLATE layout = {WS_POPUP | WS_CAPTION | DS_MODALFRAME, 0, 0, 20, 20, 100, 50,
                                    0, 0, 0, 0};
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_OWNER"};
    unsigned long checks = 0;
    void *other;
    void *owner;
    int answer;

    (void) RegisterClassA(&kind);
    other = CreateWindowExA(0, "F95_OWNER", "Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 10,
                            200, 150, 0, 0, GetModuleHandleA(0), 0);
    owner = CreateWindowExA(0, "F95_OWNER", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10,
                            200, 150, 0, 0, GetModuleHandleA(0), 0);
    (void) EnableWindow(owner, 0);
    answer = DialogBoxIndirectParamA(GetModuleHandleA(0), &layout, owner, (void *) procedure, 0);
    if (answer == 7 && active_inside != 0 && active_inside != owner && active_inside != other) {
        checks |= APP_GUI_END_OWNER_RAN;
    }
    if (GetActiveWindow() == owner && !IsWindowEnabled(owner)) {
        checks |= APP_GUI_END_OWNER_ACTIVE;
    }

    void *answerer = CreateThread(0, 0, (void *) answer_box, 0, 0, 0);

    answer = MessageBoxA(owner, "Save changes?", "F95 box", MB_OK);
    if (answerer != 0 && WaitForSingleObject(answerer, 10000) == 0) {
        if (answer == IDOK && GetActiveWindow() == owner && !IsWindowEnabled(owner)) {
            checks |= APP_GUI_END_OWNER_BOX;
        }
        (void) CloseHandle(answerer);
    }
    (void) EnableWindow(owner, 1);
    (void) DestroyWindow(owner);
    (void) DestroyWindow(other);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
