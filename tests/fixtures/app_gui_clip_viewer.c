/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The clipboard viewer chain Windows 95's OLEDLG joins in its Paste Special
 * box: two windows join it, each passing on what it hears, as the chain's
 * protocol asks; a change of the data tells the first, an open and close
 * with no change tells nobody, and each leaves it again. It reports what it
 * found in its exit status (ADR-029).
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
__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall SetClipboardViewer(void *hWndNewViewer);
__declspec(dllimport) int __stdcall ChangeClipboardChain(void *hWndRemove, void *hWndNewNext);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) int __stdcall EmptyClipboard(void);
__declspec(dllimport) void *__stdcall SetClipboardData(unsigned int uFormat, void *hMem);

#define WM_DRAWCLIPBOARD 0x0308
#define WM_CHANGECBCHAIN 0x030D
#define CF_TEXT 1
#define GMEM_MOVEABLE 0x0002

static void *first;
static void *second;
/* Each window's next one in the chain, as SetClipboardViewer answered it. */
static void *next_of[2];
static int drawn[2];
static int changed[2];
static void *removed;

static int index_of(void *hwnd)
{
    return hwnd == second ? 1 : 0;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    int at = index_of(hwnd);

    if (message == WM_DRAWCLIPBOARD) {
        drawn[at]++;
        if (next_of[at] != 0) {
            SendMessageA(next_of[at], message, wparam, lparam);
        }
        return 0;
    }
    if (message == WM_CHANGECBCHAIN) {
        changed[at]++;
        removed = (void *) wparam;
        if ((void *) wparam == next_of[at]) {
            next_of[at] = (void *) lparam;
        } else if (next_of[at] != 0) {
            SendMessageA(next_of[at], message, wparam, lparam);
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void put_text(void)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE, 4);
    char *text = (char *) GlobalLock(block);

    text[0] = 'h';
    text[1] = 'i';
    text[2] = 0;
    GlobalUnlock(block);
    OpenClipboard(first);
    EmptyClipboard();
    SetClipboardData(CF_TEXT, block);
    CloseClipboard();
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_VIEWER";
    RegisterClassA(&window_class);
    first = CreateWindowExA(0, "F95_VIEWER", "first", 0, 0, 0, 50, 50, 0, 0, GetModuleHandleA(0), 0);
    second =
        CreateWindowExA(0, "F95_VIEWER", "second", 0, 0, 0, 50, 50, 0, 0, GetModuleHandleA(0), 0);
    if (first == 0 || second == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* Each joins first in line, told at once; the first answered is nobody. */
    next_of[0] = SetClipboardViewer(first);
    next_of[1] = SetClipboardViewer(second);
    if (next_of[0] == 0 && next_of[1] == first && drawn[0] == 1 && drawn[1] == 1) {
        checks |= APP_GUI_CLIP_VIEWER_JOINED;
    }

    put_text();
    OpenClipboard(first);
    CloseClipboard();
    if (drawn[0] == 2 && drawn[1] == 2) {
        checks |= APP_GUI_CLIP_VIEWER_CHANGED;
    }

    /* The last one leaving is told through the first; the first leaving tells nobody. */
    if (!ChangeClipboardChain(first, 0) && changed[1] == 1 && removed == first &&
        next_of[1] == 0 && ChangeClipboardChain(second, 0) == 0 && changed[1] == 1) {
        put_text();
        if (drawn[0] == 2 && drawn[1] == 2) {
            checks |= APP_GUI_CLIP_VIEWER_LEFT;
        }
    }

    DestroyWindow(second);
    DestroyWindow(first);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
