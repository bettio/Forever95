/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A tool window's small caption as a frame to hold. AdjustWindowRectEx is
 * asked first about the nine styles Q43USER asked Windows 95 about, then
 * the tool window SHOTSU showed in its shot U06 is made where it was, with
 * a window shown after it to take the activation, as there. Its client and
 * the parts of its frame are checked, and the suite hashes the screen once
 * everything has settled; a timer then ends the program. The exit status
 * names the first check that failed, 0 when none did.
 */

#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall AdjustWindowRectEx(RECT *lpRect, unsigned long dwStyle,
                                                       int bMenu, unsigned long dwExStyle);

#define WM_DESTROY 0x0002U
#define WM_TIMER 0x0113U
#define WM_NCHITTEST 0x0084U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_OVERLAPPED 0x00000000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_BORDER 0x00800000UL
#define WS_SYSMENU 0x00080000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_EX_DLGMODALFRAME 0x00000001UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_WINDOWEDGE 0x00000100UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define WS_EX_STATICEDGE 0x00020000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define HTCAPTION 2
#define HTLEFT 10
#define HTTOPLEFT 13
#define HTCLOSE 20

#define END_TIMER 1U
#define END_MS 300U

#define PACK(x, y) ((long) (((unsigned long) (unsigned short) (x)) | ((unsigned long) (y) << 16)))

/* Q43USER adjust: each style, its extended style, and the rectangle Windows 95 answered. */
static const struct
{
    unsigned long style;
    int menu;
    unsigned long extended;
    RECT answer;
} adjusted[9] = {
    {WS_OVERLAPPEDWINDOW, 0, 0, {-4, -23, 104, 54}},
    {WS_OVERLAPPEDWINDOW, 1, 0, {-4, -42, 104, 54}},
    {WS_OVERLAPPEDWINDOW, 0, WS_EX_CLIENTEDGE, {-6, -25, 106, 56}},
    {WS_POPUP | WS_BORDER, 0, 0, {-1, -1, 101, 51}},
    {WS_POPUP | WS_CAPTION, 0, WS_EX_DLGMODALFRAME, {-3, -22, 103, 53}},
    {WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, WS_EX_TOOLWINDOW, {-3, -19, 103, 53}},
    {WS_CHILD | WS_BORDER, 0, WS_EX_STATICEDGE, {-2, -2, 102, 52}},
    {WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME, 0, WS_EX_WINDOWEDGE, {-4, -23, 104, 54}},
    {WS_POPUP, 0, WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE, {-2, -2, 102, 52}},
};

static void *tool;
static void *active;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER && hwnd == active) {
        DestroyWindow(tool);
        DestroyWindow(active);
        return 0;
    }
    if (message == WM_DESTROY && hwnd == active) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int same(const RECT *a, const RECT *b)
{
    return a->left == b->left && a->top == b->top && a->right == b->right &&
           a->bottom == b->bottom;
}

/* 0, or the number of the first check that failed. */
static unsigned int check_adjust(void)
{
    unsigned long index;
    RECT rect;
    int answer;

    for (index = 0; index < 9; index++) {
        rect.left = 0;
        rect.top = 0;
        rect.right = 100;
        rect.bottom = 50;
        CALL(answer = AdjustWindowRectEx(&rect, adjusted[index].style, adjusted[index].menu,
                                         adjusted[index].extended));
        if (answer != 1 || !same(&rect, &adjusted[index].answer)) {
            return 10 + index;
        }
    }
    CALL(answer = AdjustWindowRectEx((RECT *) 16, WS_OVERLAPPEDWINDOW, 0, 0));
    if (answer != 0) {
        return 20;
    }
    if (!stack_balanced) {
        return 21;
    }

    return 0;
}

/* The tool window's client, and its caption, close box and corner as the frame's parts. */
static unsigned int check_tool(void)
{
    RECT client;

    GetClientRect(tool, &client);
    if (client.left != 0 || client.top != 0 || client.right != 192 || client.bottom != 76) {
        return 30;
    }
    if (SendMessageA(tool, WM_NCHITTEST, 0, PACK(528, 201)) != HTCLOSE) {
        return 31;
    }
    if (SendMessageA(tool, WM_NCHITTEST, 0, PACK(350, 200)) != HTCAPTION) {
        return 32;
    }
    if (SendMessageA(tool, WM_NCHITTEST, 0, PACK(341, 205)) != HTTOPLEFT) {
        return 33;
    }
    if (SendMessageA(tool, WM_NCHITTEST, 0, PACK(341, 210)) != HTLEFT) {
        return 34;
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    unsigned int failed = check_adjust();

    if (failed != 0) {
        ExitProcess(failed);
    }

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_TOOL";
    RegisterClassA(&window_class);

    tool = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_TOOL", "Tool",
                           WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, 340, 190, 200, 100, 0, 0,
                           GetModuleHandleA(0), 0);
    active = CreateWindowExA(0, "F95_TOOL", "Active", WS_OVERLAPPEDWINDOW, 20, 20, 300, 220, 0, 0,
                             GetModuleHandleA(0), 0);
    if (tool == 0 || active == 0) {
        ExitProcess(2);
    }
    ShowWindow(tool, SW_SHOW);
    UpdateWindow(tool);
    ShowWindow(active, SW_SHOW);
    UpdateWindow(active);

    failed = check_tool();
    if (failed != 0) {
        ExitProcess(failed);
    }

    SetTimer(active, END_TIMER, END_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}
