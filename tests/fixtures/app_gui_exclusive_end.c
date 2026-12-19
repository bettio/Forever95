/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The exclusive-end program (M4): a window of its own takes the screen and sets
 * 800x600 at 16 bits through DDRAW.DLL's private calls, then the program ends
 * with the mode still set, as one that crashes would. The suite holds that the
 * desktop's mode came back and nothing of the bigger screen stayed. It reports
 * what it found in its exit status (ADR-029).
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
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);

#define EXCLUSIVE_CALL 0xF044UL
#define MODE_CALL 0xF045UL
#define DONE 0UL
#define DDSCL_FULLSCREEN 0x0001UL
#define DDSCL_EXCLUSIVE 0x0010UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx,
                                  unsigned long ebx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx) : : "memory", "cc");

    return id;
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA wc = {0};
    void *window;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "ExclusiveEnd";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "ExclusiveEnd", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                             wc.hInstance, 0);
    SetForegroundWindow(window);
    if (private_call(EXCLUSIVE_CALL, (unsigned long) window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN,
                     0) == DONE &&
        private_call(MODE_CALL, 800, 600, 16) == DONE) {
        checks |= APP_EXCLEND_SET;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
