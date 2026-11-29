/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DLL of gui.class_module: it registers SAMECLASS for itself, as our
 * COMDLG32 registers SysListView32 beside a program's COMCTL32, and makes its
 * windows from it.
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

#define WS_POPUP 0x80000000UL

static long __stdcall library_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *own_instance(void)
{
    return GetModuleHandleA("CLSMOD.DLL");
}

unsigned short __stdcall ClassModuleRegister(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) library_procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = own_instance();
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "SAMECLASS";

    return RegisterClassA(&window_class);
}

void *__stdcall ClassModuleWindow(void)
{
    return CreateWindowExA(0, "SAMECLASS", "", WS_POPUP, 0, 0, 10, 10, 0, 0, own_instance(), 0);
}

void *__stdcall ClassModuleProcedure(void)
{
    return (void *) library_procedure;
}
