/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window procedure that reads page 0 while CreateWindowExA is sending it
 * WM_CREATE: a fault in ring 3 three calls deep in the window system, which
 * has to end this process and nothing else, taking its window, class and
 * queue with it.
 */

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WM_CREATE 0x0001U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CREATE) {
        __asm__ __volatile__("movl 0, %%eax" : : : "eax", "memory");
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_FAULT";

    RegisterClassA(&window_class);
    CreateWindowExA(0, "F95_FAULT", "fault", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0,
                    GetModuleHandleA(0), 0);
    ExitProcess(0);
}
