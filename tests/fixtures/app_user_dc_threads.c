/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What Q113ODC leaves out of who may use a DC: one thread's DCs, a window's
 * and a memory one, drawn into by another; what BeginPaint gives another
 * thread when the background is owed; what ReleaseDC does not take back; and
 * GetWindowDC(NULL), the whole screen's.
 */

#include "app_support.h"

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_ERASEBKGND 0x0014U
#define PM_REMOVE 0x0001U
#define WHITE_BRUSH 0
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
#define BLUE 0x00FF0000UL

#define CLASS_NAME "F95_DC_THREADS"
#define NO_WINDOW ((void *) 0x7FF0UL)
#define WAIT_MS 15000UL

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int style;
    void *procedure;
    int class_extra;
    int window_extra;
    void *instance;
    void *icon;
    void *cursor;
    void *background;
    const char *menu;
    const char *name;
} WindowClass;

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
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle, const char *lpClass,
                                                      const char *lpName, unsigned long dwStyle,
                                                      int x, int y, int nWidth, int nHeight,
                                                      void *hWndParent, void *hMenu,
                                                      void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int uMsg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int uMin,
                                                 unsigned int uMax, unsigned int uRemove);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpWndClass);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);

__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall GetClipBox(void *hdc, RECT *lprc);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hObject);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long crColor);

static void *output;
static void *window;
static void *window_dc;
static void *memory_dc;
static volatile int erases_heard;

static void say(const char *what, int answer)
{
    app_report(output, what, answer ? " yes" : " no");
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ERASEBKGND) {
        erases_heard++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void *make_window(int left)
{
    return CreateWindowExA(0, CLASS_NAME, "", WS_POPUP | WS_VISIBLE, left, 20, 100, 80, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* The other thread, while the one that got the DCs waits and pumps nothing. */
static unsigned long __stdcall other_thread(void *unused)
{
    PAINTSTRUCT paint;

    (void) unused;
    say("other thread reads the memory DC", GetPixel(memory_dc, 1, 1) == RED);
    SetPixel(memory_dc, 2, 2, BLUE);
    SetPixel(window_dc, 3, 3, GREEN);

    say("other thread paints", BeginPaint(window, &paint) != 0);
    say("background left to it", paint.fErase);
    EndPaint(window, &paint);

    return 0;
}

static void check_threads(void)
{
    unsigned long id;
    void *thread;

    memory_dc = CreateCompatibleDC(0);
    window_dc = GetDC(window);
    SelectObject(memory_dc, CreateCompatibleBitmap(window_dc, 8, 8));
    SetPixel(memory_dc, 1, 1, RED);
    erases_heard = 0;
    InvalidateRect(window, 0, 1);

    thread = CreateThread(0, 0, (void *) other_thread, 0, 0, &id);
    WaitForSingleObject(thread, WAIT_MS);
    say("window told to erase", erases_heard != 0);
    say("memory DC drawn into", GetPixel(memory_dc, 2, 2) == BLUE);
    say("window's DC drawn into", GetPixel(window_dc, 3, 3) == GREEN);
}

static void check_release(void)
{
    void *gone = make_window(140);
    void *gone_dc = GetDC(gone);

    say("memory DC released", ReleaseDC(0, memory_dc));
    say("memory DC still there", GetPixel(memory_dc, 1, 1) == RED);
    say("memory DC deleted", DeleteDC(memory_dc));

    say("released with no window's handle", ReleaseDC(NO_WINDOW, window_dc));
    say("window's DC still there", GetPixel(window_dc, 3, 3) == GREEN);
    say("released with another window's", ReleaseDC(gone, window_dc));
    say("window's DC still there", GetPixel(window_dc, 3, 3) == GREEN);

    DestroyWindow(gone);
    say("gone window's DC released", ReleaseDC(gone, gone_dc));
    say("gone window's DC released again", ReleaseDC(0, gone_dc));
}

static void check_screen(void)
{
    void *dc = GetWindowDC(0);
    RECT clip = {0, 0, 0, 0};

    GetClipBox(dc, &clip);
    say("GetWindowDC(NULL) is the screen's",
        clip.left == 0 && clip.top == 0 && clip.right == GetSystemMetrics(SM_CXSCREEN) &&
            clip.bottom == GetSystemMetrics(SM_CYSCREEN));
    say("and is released", ReleaseDC(0, dc));
}

void mainCRTStartup(void)
{
    static WindowClass window_class;

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    window_class.procedure = (void *) procedure;
    window_class.instance = GetModuleHandleA(0);
    window_class.background = GetStockObject(WHITE_BRUSH);
    window_class.name = CLASS_NAME;
    RegisterClassA(&window_class);
    window = make_window(20);
    pump();

    check_threads();
    check_release();
    check_screen();
    ExitProcess(0);
}
