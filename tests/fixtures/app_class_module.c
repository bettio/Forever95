/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A local class is its module's (ADR-236): the program and CLSMOD.DLL each
 * register SAMECLASS, and each one's windows get its own procedure; a global
 * class of the name serves a module that registered none, and is refused to
 * one that did. One bit per rule that held, with the app_checks signature
 * (ADR-029).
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                 WNDCLASSA *lpWndClass);

__declspec(dllimport) unsigned short __stdcall ClassModuleRegister(void);
__declspec(dllimport) void *__stdcall ClassModuleWindow(void);
__declspec(dllimport) void *__stdcall ClassModuleProcedure(void);

#define WS_POPUP 0x80000000UL
#define GWL_WNDPROC (-4)
#define CS_GLOBALCLASS 0x4000UL

static long __stdcall program_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall global_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned short register_same(void *instance, void *procedure, unsigned long style)
{
    WNDCLASSA window_class;

    window_class.style = style;
    window_class.lpfnWndProc = procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "SAMECLASS";

    return RegisterClassA(&window_class);
}

static void *window_of(void *instance)
{
    return CreateWindowExA(0, "SAMECLASS", "", WS_POPUP, 0, 0, 10, 10, 0, 0, instance, 0);
}

static int procedure_is(void *hwnd, void *procedure)
{
    return hwnd != 0 && GetWindowLongA(hwnd, GWL_WNDPROC) == (long) procedure;
}

static int class_info_is(void *instance, void *procedure)
{
    WNDCLASSA found;

    return GetClassInfoA(instance, "SAMECLASS", &found) && found.lpfnWndProc == procedure;
}

void mainCRTStartup(void)
{
    void *program = GetModuleHandleA(0);
    void *library = GetModuleHandleA("CLSMOD.DLL");
    void *third = GetModuleHandleA("KERNEL32.DLL");
    void *other = GetModuleHandleA("USER32.DLL");
    unsigned long bits = 0;
    unsigned short own = register_same(program, (void *) program_procedure, 0);
    unsigned short library_atom = ClassModuleRegister();

    if (own != 0 && library_atom == own && register_same(program, (void *) global_procedure, 0) ==
                                                0) {
        bits |= APP_CLASS_MODULE_BOTH;
    }

    void *program_window = window_of(program);
    void *library_window = ClassModuleWindow();

    if (procedure_is(program_window, (void *) program_procedure) &&
        procedure_is(library_window, ClassModuleProcedure())) {
        bits |= APP_CLASS_MODULE_OWN;
    }
    if (class_info_is(library, ClassModuleProcedure()) &&
        class_info_is(program, (void *) program_procedure)) {
        bits |= APP_CLASS_MODULE_INFO;
    }

    if (register_same(library, (void *) global_procedure, CS_GLOBALCLASS) == 0 &&
        register_same(third, (void *) global_procedure, CS_GLOBALCLASS) != 0) {
        void *global_window = window_of(other);
        void *still_own = window_of(program);

        if (procedure_is(global_window, (void *) global_procedure) &&
            procedure_is(still_own, (void *) program_procedure) &&
            class_info_is(other, (void *) global_procedure)) {
            bits |= APP_CLASS_MODULE_GLOBAL;
        }
        /* The other way round there is room: the module's own comes beside its global one. */
        if (register_same(third, (void *) program_procedure, 0) == 0 ||
            !class_info_is(third, (void *) program_procedure) ||
            !class_info_is(other, (void *) global_procedure)) {
            bits &= ~APP_CLASS_MODULE_GLOBAL;
        }
        DestroyWindow(global_window);
        DestroyWindow(still_own);
    }

    DestroyWindow(program_window);
    DestroyWindow(library_window);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
