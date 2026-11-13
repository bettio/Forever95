/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell program: Notepad's SHELL32 calls. ShellExecuteA answers a file
 * not found for a program the boot does not carry; a window can say it takes
 * dropped files, though none can come. It reports what it found in its exit status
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

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define GWL_EXSTYLE (-20)
#define WS_EX_ACCEPTFILES 0x00000010UL
#define SE_ERR_FNF 2

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) void __stdcall DragAcceptFiles(void *hWnd, int fAccept);
__declspec(dllimport) unsigned int __stdcall DragQueryFileA(void *hDrop, unsigned int iFile,
                                                            char *lpszFile, unsigned int cch);
__declspec(dllimport) void __stdcall DragFinish(void *hDrop);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;
    void *started;
    long marked;
    long unmarked;
    unsigned int files;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_SHELL";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_SHELL", "shell", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0, 0,
                             GetModuleHandleA(0), 0);

    CALL(started = ShellExecuteA(window, "open", "WORDPAD.EXE", 0, 0, 1));
    if (started == (void *) SE_ERR_FNF) {
        bits |= APP_SHELL_EXECUTE;
    }

    CALL(DragAcceptFiles(window, 1));
    CALL(marked = GetWindowLongA(window, GWL_EXSTYLE));
    CALL(DragAcceptFiles(window, 0));
    CALL(unmarked = GetWindowLongA(window, GWL_EXSTYLE));
    if ((marked & WS_EX_ACCEPTFILES) != 0 && (unmarked & WS_EX_ACCEPTFILES) == 0) {
        bits |= APP_SHELL_ACCEPT;
    }

    CALL(files = DragQueryFileA((void *) 0x1234, 0xFFFFFFFFU, 0, 0));
    CALL(DragFinish((void *) 0x1234));
    if (files == 0) {
        bits |= APP_SHELL_NO_DROP;
    }
    if (stack_balanced) {
        bits |= APP_SHELL_STACK_BALANCE;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
