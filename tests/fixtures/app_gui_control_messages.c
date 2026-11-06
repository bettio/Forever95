/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What Windows 95's 4.70 common controls ask of the window system, answered as
 * Q48CCA saw Windows 95 answer it: a control asks its parent at creation
 * which form its notices take, and DefWindowProcA says ANSI. It reports what
 * it found in its exit status (ADR-029).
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

typedef struct
{
    void *hwndFrom;
    unsigned int idFrom;
    unsigned int code;
} NMHDR;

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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_NOTIFY 0x004EU
#define WM_NOTIFYFORMAT 0x0055U
#define NF_QUERY 3
#define NF_REQUERY 4
#define NFR_ANSI 1
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define NM_CLICK (-2)

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned long formats_asked;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_NOTIFYFORMAT) {
        formats_asked++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA wc;

    wc.style = 0;
    wc.lpfnWndProc = procedure;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(0);
    wc.hIcon = 0;
    wc.hCursor = 0;
    wc.hbrBackground = 0;
    wc.lpszMenuName = 0;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/*
 * Asked, an ANSI window says so, whether DefWindowProcA is called directly or
 * a control's question reaches it through the parent's own procedure; the
 * control names itself in wParam.
 */
static unsigned long check_format(void *parent, void *child)
{
    long direct;
    long sent;

    CALL(direct = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_QUERY));
    CALL(sent = SendMessageA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_QUERY));

    return direct == NFR_ANSI && sent == NFR_ANSI && formats_asked == 1
               ? APP_GUI_CTLMSG_FORMAT_QUERY
               : 0;
}

/* Anything else it is asked answers nothing, and so does a notice nobody handles. */
static unsigned long check_format_other(void *parent, void *child)
{
    NMHDR header;
    long requery;
    long none;
    long notice;

    header.hwndFrom = child;
    header.idFrom = 7;
    header.code = (unsigned int) NM_CLICK;
    CALL(requery = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_REQUERY));
    CALL(none = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, 0));
    CALL(notice = DefWindowProcA(parent, WM_NOTIFY, 7, (long) &header));

    return requery == 0 && none == 0 && notice == 0 ? APP_GUI_CTLMSG_FORMAT_OTHER : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *parent;
    void *child;

    register_class("F95_CTLMSG_P", (void *) parent_proc);
    register_class("F95_CTLMSG_C", (void *) DefWindowProcA);
    parent = CreateWindowExA(0, "F95_CTLMSG_P", "p", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    child = parent != 0 ? CreateWindowExA(0, "F95_CTLMSG_C", "", WS_CHILD, 10, 10, 50, 20, parent,
                                          (void *) 7, GetModuleHandleA(0), 0)
                        : 0;
    if (parent == 0 || child == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_format(parent, child);
    checks |= check_format_other(parent, child);
    if (stack_balanced) {
        checks |= APP_GUI_CTLMSG_STACK_BALANCE;
    }

    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
