/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The call by which SHELL32's own thread asks every window whether the session
 * may end (ADR-828), made by a program. With a way to end it that there is, the
 * program's window is asked, and its no keeps the session. With any other
 * number the call does nothing and nobody is asked; and so it is with a restart
 * into MS-DOS, for no MS-DOS started this kernel. Each line says what is looked
 * at, and 1 where it is so.
 */

#include "app_support.h"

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostThreadMessageA(unsigned long idThread, unsigned int Msg,
                                                       unsigned int wParam, long lParam);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_QUERYENDSESSION 0x0011U
#define WM_QUIT 0x0012U

/* The call, and the ways there are (kernel/win32/user_startup.h). */
#define SHELL_END_SESSION 0xF120UL
#define NOT_ENDED 0UL
#define LOG_OFF 1UL
#define SHUT_DOWN 2UL
#define RESTART 3UL
#define RESTART_DOS 4UL

static volatile unsigned int asked;
static unsigned long window_thread;

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_QUERYENDSESSION) {
        asked++;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* How many times the window is asked because of one call. */
static unsigned int asked_for(unsigned long how)
{
    unsigned long id = SHELL_END_SESSION;

    asked = 0;
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(how) : : "edx", "memory", "cc");

    return asked;
}

/* A thread without a window, as SHELL32's: a caller's own are not asked. */
static unsigned long __stdcall asker(void *parameter)
{
    (void) parameter;
    say("a log off, a shut down and a restart ask the window",
        asked_for(LOG_OFF) == 1 && asked_for(SHUT_DOWN) == 1 && asked_for(RESTART) == 1);
    say("no end at all asks nobody", asked_for(NOT_ENDED) == 0);
    say("nor does a number past the last", asked_for(RESTART_DOS + 1) == 0);
    say("nor the largest", asked_for(0xFFFFFFFFUL) == 0);
    say("nor a restart into MS-DOS where there is none", asked_for(RESTART_DOS) == 0);
    PostThreadMessageA(window_thread, WM_QUIT, 0, 0);

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned long id;
    MSG message;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "EndSession";
    (void) RegisterClassA(&wc);
    (void) CreateWindowExA(0, "EndSession", "asked", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200,
                           120, 0, 0, GetModuleHandleA(0), 0);
    window_thread = GetCurrentThreadId();
    CloseHandle(CreateThread(0, 0, (void *) asker, 0, 0, &id));
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}
