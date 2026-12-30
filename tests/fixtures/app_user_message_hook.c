/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WH_GETMESSAGE where Q113HOOK has nothing to say: a hook that makes a
 * WM_QUIT of another message and the other way round; what the loops of a
 * dialog, a message box and a menu take; and more threads than there is room
 * for hooks, each ending with its own still set.
 */

#include "app_support.h"

#define WM_QUIT 0x0012U
#define WM_KEYDOWN 0x0100U
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_USER 0x0400U
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define WH_GETMESSAGE 3
#define MB_OK 0U
#define IDOK 1
#define IDCANCEL 2
#define VK_ESCAPE 0x1BU
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define PM_NOREMOVE 0U

#define TO_QUIT (WM_USER + 1U)
#define FROM_QUIT (WM_USER + 2U)
#define TO_DIALOG (WM_USER + 3U)
#define IN_DIALOG (WM_USER + 4U)
#define TO_MENU (WM_USER + 5U)
#define THREADS 40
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

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance, const Template *box,
                                                            void *hWndParent, void *lpDialogFunc,
                                                            long dwInitParam);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClass, const char *lpWindow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PostThreadMessageA(unsigned long idThread, unsigned int Msg,
                                                       unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hMod,
                                                        unsigned long dwThreadId);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);

static void *output;
static void *hook;
static volatile int seen_command;
static volatile int seen_escape;
static volatile int seen_posted;
static int dialog_got;

static void report(const char *what, int right)
{
    app_report(output, what, right ? "yes" : "no");
}

static long __stdcall change(int code, unsigned int wparam, long lparam)
{
    MSG *message = (MSG *) lparam;

    if (code == 0 && wparam == 1) {
        if (message->message == TO_QUIT) {
            message->message = WM_QUIT;
            message->wParam = 21;
        } else if (message->message == WM_QUIT) {
            message->message = FROM_QUIT;
        } else if (message->message == TO_DIALOG) {
            message->message = IN_DIALOG;
            message->wParam = 31;
        } else if (message->message == WM_COMMAND) {
            seen_command++;
        } else if (message->message == WM_KEYDOWN && message->wParam == VK_ESCAPE) {
            seen_escape++;
        } else if (message->message == TO_MENU) {
            seen_posted++;
        }
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

static void quits(void)
{
    MSG message;

    PostThreadMessageA(GetCurrentThreadId(), TO_QUIT, 0, 0);
    report("made a quit: the loop ends ",
           GetMessageA(&message, 0, 0, 0) == 0 && message.message == WM_QUIT &&
               message.wParam == 21);
    PostQuitMessage(5);
    report("no quit any more: it goes on ",
           GetMessageA(&message, 0, 0, 0) == 1 && message.message == FROM_QUIT &&
               message.wParam == 5);
}

static int __stdcall dialog_procedure(void *box, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    (void) lparam;

    if (message == WM_INITDIALOG) {
        PostMessageA(box, TO_DIALOG, 30, 0);
        return 1;
    }
    if (message == TO_DIALOG || message == IN_DIALOG) {
        dialog_got = message == IN_DIALOG;
        EndDialog(box, (int) wparam);
        return 1;
    }

    return 0;
}

/* The box with a title, or the menu, once it shows. */
static void *shown(const char *window_class, const char *title)
{
    for (int tries = 0; tries < 300; tries++) {
        void *window = FindWindowA(window_class, title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(10);
    }

    return 0;
}

static unsigned long __stdcall answer_box(void *parameter)
{
    (void) parameter;
    /* A lone OK is numbered IDCANCEL. */
    PostMessageA(shown(0, "hooked"), WM_COMMAND, IDCANCEL, 0);

    return 0;
}

/* @p parameter is the window whose menu is open. */
static unsigned long __stdcall close_menu(void *parameter)
{
    (void) shown("#32768", 0);
    PostMessageA(parameter, TO_MENU, 0, 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);

    return 0;
}

static void loops(void)
{
    static const Template template = {WS_POPUP | WS_VISIBLE, 0, 0, 20, 20, 100, 50, 0, 0, 0, 0};
    unsigned long tid;
    void *thread;
    void *window;
    void *menu = CreatePopupMenu();

    report("a dialog's loop: what the hook made of it ",
           DialogBoxIndirectParamA(GetModuleHandleA(0), &template, 0, dialog_procedure, 0) == 31 &&
               dialog_got);
    thread = CreateThread(0, 0, answer_box, 0, 0, &tid);
    report("a message box's loop: heard ",
           MessageBoxA(0, "Yes?", "hooked", MB_OK) == IDOK && seen_command != 0);
    WaitForSingleObject(thread, WAIT_MS);
    CloseHandle(thread);

    window = CreateWindowExA(0, "STATIC", "menu", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT,
                             0, CW_USEDEFAULT, 0, 0, 0, GetModuleHandleA(0), 0);
    AppendMenuA(menu, 0, 101, "One");
    thread = CreateThread(0, 0, close_menu, window, 0, &tid);
    TrackPopupMenu(menu, 0, 60, 60, 0, window, 0);
    report("a menu's loop: heard ", seen_escape != 0);
    report("what was posted meanwhile: heard ", seen_posted != 0);
    WaitForSingleObject(thread, WAIT_MS);
    CloseHandle(thread);
    DestroyWindow(window);
}

static unsigned long __stdcall set_and_end(void *parameter)
{
    (void) parameter;

    return SetWindowsHookExA(WH_GETMESSAGE, (void *) change, 0, GetCurrentThreadId()) != 0;
}

static void ended_threads(void)
{
    unsigned long tid;
    int set = 0;

    for (int index = 0; index < THREADS; index++) {
        void *thread = CreateThread(0, 0, set_and_end, 0, 0, &tid);
        unsigned long code = 0;

        if (WaitForSingleObject(thread, WAIT_MS) == 0) {
            GetExitCodeThread(thread, &code);
        }
        CloseHandle(thread);
        set += code == 1;
    }
    report("a hook for each thread that ends with one ", set == THREADS);
}

void mainCRTStartup(void)
{
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    hook = SetWindowsHookExA(WH_GETMESSAGE, (void *) change, 0, GetCurrentThreadId());
    quits();
    loops();
    ended_threads();
    report("its own is still there ", UnhookWindowsHookEx(hook) == 1);

    ExitProcess(0);
}
