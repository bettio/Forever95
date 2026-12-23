/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The dialog mnemonics program: a window laid out as Windows 95's Find box
 * is, run through IsDialogMessageA, and worked with Alt and the underlined
 * letters. Alt+C checks the check box; Alt+U picks Up, which starts its
 * group, and takes Down's check away; Alt+O names a disabled button and does
 * nothing; Alt+N names a label, which hands the focus to the text box after
 * it, where "z" goes; Alt+G clicks the push button. The group box is a
 * button that dialogs treat as a label. Enter and Escape name the buttons 1
 * and 2, from the edit and from a push button that is not the default one,
 * and do nothing while those are disabled. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"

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
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define WS_BORDER 0x00800000UL
#define WS_GROUP 0x00020000UL
#define WS_TABSTOP 0x00010000UL
#define BS_PUSHBUTTON 0x0000UL
#define BS_AUTOCHECKBOX 0x0003UL
#define BS_GROUPBOX 0x0007UL
#define BS_AUTORADIOBUTTON 0x0009UL
#define SW_SHOW 5
#define COLOR_BTNFACE 15
#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define WM_GETDLGCODE 0x0087U
#define BM_GETCHECK 0x00F0U
#define BM_SETCHECK 0x00F1U
#define DLGC_STATIC 0x0100L
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_MENU 0x12
#define SCAN_ALT 0x38

#define PM_REMOVE 1U
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define SCAN_ENTER 0x1C
#define SCAN_ESCAPE 0x01

#define ID_YES 1
#define ID_NO 2
#define ID_LABEL 10
#define ID_EDIT 11
#define ID_GROUP 12
#define ID_UP 13
#define ID_DOWN 14
#define ID_CASE 15
#define ID_OFF 16
#define ID_GO 100
#define WATCHDOG_TIMER 1
#define WATCHDOG_MS 3000

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemove);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall IsDialogMessageA(void *hDlg, MSG *lpMsg);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem, char *lpString,
                                                    int nMaxCount);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);

static void *window;
static volatile int finished;
static volatile int off_pressed;
/* The last command, and how many since it was last read. */
static volatile unsigned int commanded;
static volatile long commanded_by;
static volatile int commands;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_COMMAND) {
        commanded = wparam;
        commanded_by = lparam;
        commands++;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFFU) == ID_GO) {
        finished = 1;
        return 0;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFFU) == ID_OFF) {
        off_pressed = 1;
        return 0;
    }
    if (message == WM_TIMER && wparam == WATCHDOG_TIMER) {
        finished = 2;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *control(const char *class_name, const char *text, unsigned long style, int x, int y,
                     int width, int height, int id)
{
    return CreateWindowExA(0, class_name, text, WS_CHILD | style, x, y, width, height, window,
                           (void *) id, GetModuleHandleA(0), 0);
}

static void press(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void alt(unsigned char vk, unsigned char scan)
{
    keybd_event(VK_MENU, SCAN_ALT, 0, 0);
    press(vk, scan);
    keybd_event(VK_MENU, SCAN_ALT, KEYEVENTF_KEYUP, 0);
}

/* A key typed at a control: whether it brings one command, from the button @p id names, or none. */
static int typed(int focused, unsigned char vk, unsigned char scan, unsigned int id)
{
    MSG message;

    SetFocus(GetDlgItem(window, focused));
    commands = 0;
    press(vk, scan);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        if (!IsDialogMessageA(window, &message)) {
            DispatchMessageA(&message);
        }
    }

    return id == 0 ? commands == 0
                   : commands == 1 && commanded == id &&
                         commanded_by == (long) GetDlgItem(window, (int) id);
}

/* Enter and Escape, while the buttons they name are disabled and once they are not. */
static int check_enter(void)
{
    int nothing = typed(ID_EDIT, VK_RETURN, SCAN_ENTER, 0) &&
                  typed(ID_EDIT, VK_ESCAPE, SCAN_ESCAPE, 0) &&
                  typed(ID_GO, VK_RETURN, SCAN_ENTER, 0);

    EnableWindow(GetDlgItem(window, ID_YES), 1);
    EnableWindow(GetDlgItem(window, ID_NO), 1);

    return nothing && typed(ID_EDIT, VK_RETURN, SCAN_ENTER, ID_YES) &&
           typed(ID_EDIT, VK_ESCAPE, SCAN_ESCAPE, ID_NO) &&
           typed(ID_GO, VK_RETURN, SCAN_ENTER, ID_YES);
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    char text[16];
    MSG message;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_KEYS";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_KEYS", "keys", WS_OVERLAPPEDWINDOW, 40, 40, 400, 200, 0, 0,
                             GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    control("STATIC", "&Name:", WS_VISIBLE, 6, 13, 60, 20, ID_LABEL);
    control("EDIT", "", WS_VISIBLE | WS_BORDER | WS_GROUP | WS_TABSTOP, 70, 11, 190, 20, ID_EDIT);
    control("BUTTON", "Direction", WS_VISIBLE | BS_GROUPBOX, 160, 40, 100, 48, ID_GROUP);
    control("BUTTON", "&Up", WS_VISIBLE | WS_GROUP | BS_AUTORADIOBUTTON, 166, 60, 40, 20, ID_UP);
    control("BUTTON", "&Down", WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON, 206, 60, 50, 20,
            ID_DOWN);
    control("BUTTON", "Match &case", WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_AUTOCHECKBOX, 6, 66,
            100, 20, ID_CASE);
    control("BUTTON", "&Off", WS_VISIBLE | WS_DISABLED | WS_GROUP | WS_TABSTOP | BS_PUSHBUTTON,
            280, 40, 75, 20, ID_OFF);
    control("BUTTON", "&Go", WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_PUSHBUTTON, 280, 8, 75, 20,
            ID_GO);
    control("BUTTON", "Yes", WS_VISIBLE | WS_DISABLED | WS_GROUP | BS_PUSHBUTTON, 280, 72, 75, 20,
            ID_YES);
    control("BUTTON", "No", WS_VISIBLE | WS_DISABLED | WS_GROUP | BS_PUSHBUTTON, 280, 104, 75, 20,
            ID_NO);
    SendMessageA(GetDlgItem(window, ID_DOWN), BM_SETCHECK, 1, 0);
    ShowWindow(window, SW_SHOW);
    if (check_enter()) {
        bits |= APP_GUI_DIALOG_KEYS_ENTER;
    }
    SendMessageA(GetDlgItem(window, ID_CASE), BM_SETCHECK, 0, 0);
    finished = 0;
    SetFocus(GetDlgItem(window, ID_GO));
    SetTimer(window, WATCHDOG_TIMER, WATCHDOG_MS, 0);

    alt('C', 0x2E);
    alt('U', 0x16);
    alt('O', 0x18);
    alt('N', 0x31);
    press('Z', 0x2C);
    alt('G', 0x22);

    while (!finished && GetMessageA(&message, 0, 0, 0) > 0) {
        if (!IsDialogMessageA(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }

    if (SendMessageA(GetDlgItem(window, ID_CASE), BM_GETCHECK, 0, 0) == 1) {
        bits |= APP_GUI_DIALOG_KEYS_CHECK;
    }
    if (SendMessageA(GetDlgItem(window, ID_UP), BM_GETCHECK, 0, 0) == 1 &&
        SendMessageA(GetDlgItem(window, ID_DOWN), BM_GETCHECK, 0, 0) == 0) {
        bits |= APP_GUI_DIALOG_KEYS_RADIO;
    }
    text[0] = 'X';
    if (GetDlgItemTextA(window, ID_EDIT, text, sizeof(text)) == 1 && text[0] == 'z') {
        bits |= APP_GUI_DIALOG_KEYS_LABEL;
    }
    if (!off_pressed) {
        bits |= APP_GUI_DIALOG_KEYS_DISABLED;
    }
    if (finished == 1) {
        bits |= APP_GUI_DIALOG_KEYS_PUSH;
    }
    if (GetClassNameA(GetDlgItem(window, ID_GROUP), text, sizeof(text)) == 6 &&
        same_text(text, "Button") &&
        SendMessageA(GetDlgItem(window, ID_GROUP), WM_GETDLGCODE, 0, 0) == DLGC_STATIC) {
        bits |= APP_GUI_DIALOG_KEYS_GROUP;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
