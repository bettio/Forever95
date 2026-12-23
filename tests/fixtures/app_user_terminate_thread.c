/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Threads ended by TerminateThread where Q113THW has nothing to say: in a
 * message box's loop; in a dialog's procedure, which its loop had called; in
 * a menu's loop; and waiting for a window that is slow to answer. What each
 * had open goes with it, and the next box, dialog, menu and send work.
 */

#include "app_support.h"

#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_USER 0x0400U
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define MB_OKCANCEL 0x00000001U
#define IDOK 1
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define INFINITE 0xFFFFFFFFUL

#define STAY 7U
#define ANSWER_LATE (WM_USER + 1U)
#define ANSWER_NOW (WM_USER + 2U)
#define RESULT 0x4321L
#define SLOW_MS 400UL
#define SETTLE_MS 100UL
#define STEP_MS 20UL
#define FIND_MS 3000UL
#define WAIT_MS 15000UL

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
} Template;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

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

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateThread(void *hThread, unsigned long dwExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance, const Template *box,
                                                            void *hWndParent, void *lpDialogFunc,
                                                            long dwInitParam);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClass, const char *lpWindow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);

static void *output;
static void *volatile dialog;
static void *volatile slow;
static volatile int inside;
static volatile int answers;

static void report(const char *what, int right)
{
    app_report(output, what, right ? "yes" : "no");
}

static void *start(void *work, void *parameter)
{
    unsigned long tid;

    return CreateThread(0, 0, work, parameter, 0, &tid);
}

/* Ends a thread, which must not have ended by itself, and waits until it has. */
static int end_thread(void *thread)
{
    unsigned long code = 0;
    int right = WaitForSingleObject(thread, 0) != 0 && TerminateThread(thread, 0x66) == 1 &&
                WaitForSingleObject(thread, WAIT_MS) == 0 && GetExitCodeThread(thread, &code) &&
                code == 0x66;

    CloseHandle(thread);

    return right;
}

/* What a thread returned by itself. */
static unsigned long returned(void *thread)
{
    unsigned long code = 0;

    if (WaitForSingleObject(thread, WAIT_MS) == 0) {
        GetExitCodeThread(thread, &code);
    }
    CloseHandle(thread);

    return code;
}

static void *find(const char *window_class, const char *title)
{
    void *window = 0;

    for (unsigned long waited = 0; waited < FIND_MS; waited += STEP_MS) {
        window = FindWindowA(window_class, title);
        if (window != 0 && IsWindowVisible(window)) {
            Sleep(SETTLE_MS);
            return window;
        }
        Sleep(STEP_MS);
    }

    return 0;
}

static unsigned long __stdcall open_box(void *title)
{
    return (unsigned long) MessageBoxA(0, "Yes?", title, MB_OKCANCEL);
}

static void message_boxes(void)
{
    void *thread = start(open_box, "first");
    void *box = find(0, "first");

    report("message box: ended ", box != 0 && end_thread(thread));
    report("message box: gone ", !IsWindow(box));
    thread = start(open_box, "second");
    box = find(0, "second");
    SendMessageA(box, WM_COMMAND, IDOK, 0);
    report("message box: another answers ", box != 0 && returned(thread) == IDOK);
}

static int __stdcall dialog_procedure(void *box, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_INITDIALOG) {
        dialog = box;
        PostMessageA(box, WM_USER, (unsigned int) lparam, 0);
        return 1;
    }
    if (message == WM_USER && wparam == STAY) {
        inside = 1;
        Sleep(INFINITE);
    }
    if (message == WM_USER) {
        EndDialog(box, (int) wparam);
        return 1;
    }

    return 0;
}

static unsigned long __stdcall open_dialog(void *what)
{
    static const Template template = {WS_POPUP | WS_VISIBLE, 0, 0, 20, 20, 100, 50, 0, 0, 0, 0};

    return (unsigned long) DialogBoxIndirectParamA(GetModuleHandleA(0), &template, 0,
                                                   dialog_procedure, (long) what);
}

static void dialogs(void)
{
    void *thread = start(open_dialog, (void *) STAY);

    for (unsigned long waited = 0; !inside && waited < FIND_MS; waited += STEP_MS) {
        Sleep(STEP_MS);
    }
    report("dialog: ended inside its procedure ", inside && end_thread(thread));
    report("dialog: gone ", dialog != 0 && !IsWindow(dialog));
    report("dialog: another answers ", returned(start(open_dialog, (void *) 9)) == 9);
}

static long __stdcall window_procedure(void *window, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    if (message == ANSWER_LATE) {
        inside = 1;
        Sleep(SLOW_MS);
        answers++;
        return RESULT;
    }
    if (message == ANSWER_NOW) {
        return RESULT + 1;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void *make_window(const char *title)
{
    return CreateWindowExA(0, "ended", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, 0,
                           CW_USEDEFAULT, 0, 0, 0, GetModuleHandleA(0), 0);
}

static unsigned long __stdcall open_menu(void *title)
{
    void *window = make_window(title);
    void *menu = CreatePopupMenu();

    AppendMenuA(menu, 0, 101, "One");
    AppendMenuA(menu, 0, 102, "Two");

    return (unsigned long) TrackPopupMenu(menu, 0, 60, 60, 0, window, 0) + 1UL;
}

/* The system's menu window is always there, and shown only while a menu is open. */
static int menu_shown(void)
{
    void *menu = FindWindowA("#32768", 0);

    return menu != 0 && IsWindowVisible(menu);
}

static void menus(void)
{
    void *thread = start(open_menu, "first menu");
    void *menu = find("#32768", 0);

    report("menu: ended ", menu != 0 && end_thread(thread));
    report("menu: gone ", !menu_shown() && FindWindowA(0, "first menu") == 0);
    thread = start(open_menu, "second menu");
    menu = find("#32768", 0);
    report("menu: another opens ", menu != 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
    report("menu: and closes ", returned(thread) != 0 && !menu_shown());
}

static unsigned long __stdcall take_messages(void *title)
{
    MSG message;

    slow = make_window(title);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }

    return 0;
}

static unsigned long __stdcall send_to_slow(void *parameter)
{
    (void) parameter;

    return (unsigned long) SendMessageA(slow, ANSWER_LATE, 0, 0);
}

static void sends(void)
{
    void *receiver = start(take_messages, "slow");
    void *sender;

    (void) find(0, "slow");
    inside = 0;
    sender = start(send_to_slow, 0);
    for (unsigned long waited = 0; !inside && waited < FIND_MS; waited += STEP_MS) {
        Sleep(STEP_MS);
    }
    report("send: its sender ended ", inside && end_thread(sender) && answers == 0);
    Sleep(SLOW_MS + SETTLE_MS);
    report("send: the answer was finished ", answers == 1);
    report("send: another is answered ", SendMessageA(slow, ANSWER_NOW, 0, 0) == RESULT + 1 &&
                                             SendMessageA(slow, ANSWER_LATE, 0, 0) == RESULT);
    end_thread(receiver);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "ended";
    RegisterClassA(&window_class);
    message_boxes();
    dialogs();
    menus();
    sends();

    ExitProcess(0);
}
