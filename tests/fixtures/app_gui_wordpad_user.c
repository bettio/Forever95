/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The USER32 calls RICHED32 and WordPad import that no program asked before:
 * the OEM buffers, the message's extra information, UnregisterClassA, a
 * window's words, ScrollDC on a memory DC and the keyboard layouts. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall UnregisterClassA(const char *lpClassName, void *hInstance);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall CharToOemBuffA(const char *lpszSrc, char *lpszDst,
                                                   unsigned long cchDstLength);
__declspec(dllimport) int __stdcall OemToCharBuffA(const char *lpszSrc, char *lpszDst,
                                                   unsigned long cchDstLength);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall GetMessageExtraInfo(void);
__declspec(dllimport) long __stdcall SetMessageExtraInfo(long lParam);
__declspec(dllimport) unsigned short __stdcall GetWindowWord(void *hWnd, int nIndex);
__declspec(dllimport) unsigned short __stdcall SetWindowWord(void *hWnd, int nIndex,
                                                             unsigned short wNewWord);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall ScrollDC(void *hDC, int dx, int dy, const RECT *lprcScroll,
                                             const RECT *lprcClip, void *hrgnUpdate,
                                             RECT *lprcUpdate);
__declspec(dllimport) void *__stdcall ActivateKeyboardLayout(void *hkl, unsigned int Flags);
__declspec(dllimport) int __stdcall GetKeyboardLayoutList(int nBuff, void **lpList);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                      unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                   int nBottomRect);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);

#define WS_CHILD 0x40000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define VK_SHIFT 0x10
#define KEYEVENTF_KEYUP 0x0002UL
#define WM_USER 0x0400
#define PM_REMOVE 1
#define GWW_ID (-12)
#define ERROR_CLASS_DOES_NOT_EXIST 1411
#define ERROR_CLASS_HAS_WINDOWS 1412
#define ERROR_INVALID_INDEX 1413
#define US_LAYOUT ((void *) 0x04090409UL)
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

static WNDCLASSA window_class;
static char oem[8];
static char back[8];

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int bytes_are(const char *bytes, const char *expected, int count)
{
    int index;

    for (index = 0; index < count; index++) {
        if (bytes[index] != expected[index]) {
            return 0;
        }
    }

    return 1;
}

/* Every byte of the count, past a NUL too: e-acute is 0x82 in code page 437. */
static int oem_right(void)
{
    static const char ansi[6] = {(char) 0xE9, 'a', 0, 'b', (char) 0xE9, 'c'};
    static const char expected[6] = {(char) 0x82, 'a', 0, 'b', (char) 0x82, 'c'};
    int right;

    oem[6] = 'x';
    right = CharToOemBuffA(ansi, oem, 6) && bytes_are(oem, expected, 6) && oem[6] == 'x';
    right = right && OemToCharBuffA(oem, back, 6) && bytes_are(back, ansi, 6);

    return right && !CharToOemBuffA(0, oem, 1) && !OemToCharBuffA(oem, 0, 1);
}

/*
 * The queue keeps the value; a posted message leaves it, input carries its
 * own: none for a key keybd_event typed into the window, which has the focus.
 */
static int extra_right(void *window)
{
    MSG message;
    int right;

    right = SetMessageExtraInfo(0x1234) == 0 && GetMessageExtraInfo() == 0x1234 &&
            SetMessageExtraInfo(7) == 0x1234;
    PostMessageA(window, WM_USER, 0, 0);
    right = right && PeekMessageA(&message, window, WM_USER, WM_USER, PM_REMOVE) &&
            GetMessageExtraInfo() == 7;
    keybd_event(VK_SHIFT, 0, 0, 0);
    right = right && PeekMessageA(&message, window, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE) &&
            GetMessageExtraInfo() == 0;
    keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    while (PeekMessageA(&message, window, WM_KEYDOWN, WM_KEYUP, PM_REMOVE)) {
    }
    SetMessageExtraInfo(0);

    return right;
}

static int refused(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

/* A class goes only once its windows have; again, or a system class, is no class. */
static int unregister_right(void)
{
    void *instance = GetModuleHandleA(0);
    unsigned short atom;
    void *window;
    int right;

    window_class.lpszClassName = "F95_GONE";
    atom = RegisterClassA(&window_class);
    right = atom != 0 && UnregisterClassA("f95_gone", instance);
    SetLastError(0);
    right = right && refused(UnregisterClassA("F95_GONE", instance), ERROR_CLASS_DOES_NOT_EXIST);

    atom = RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_GONE", "gone", WS_OVERLAPPEDWINDOW, 0, 0, 50, 50, 0, 0,
                             instance, 0);
    right = right && atom != 0 && window != 0 &&
            refused(UnregisterClassA("F95_GONE", instance), ERROR_CLASS_HAS_WINDOWS);
    DestroyWindow(window);
    right = right && UnregisterClassA((const char *) (unsigned long) atom, instance) &&
            CreateWindowExA(0, "F95_GONE", "gone", 0, 0, 0, 50, 50, 0, 0, instance, 0) == 0;

    return right && refused(UnregisterClassA("BUTTON", instance), ERROR_CLASS_DOES_NOT_EXIST);
}

/* A word of the extra bytes is the low half of the long that starts there; the last two bytes are a word too. */
static int words_right(void *window)
{
    void *child;
    int right;

    child = CreateWindowExA(0, "F95_WORDS", "child", WS_CHILD, 0, 0, 10, 10, window,
                            (void *) 0x1234, GetModuleHandleA(0), 0);
    right = child != 0 && SetWindowWord(window, 2, 0xBEEF) == 0 &&
            GetWindowWord(window, 2) == 0xBEEF &&
            (unsigned long) GetWindowLongA(window, 0) == 0xBEEF0000UL &&
            SetWindowWord(window, 2, 0x1111) == 0xBEEF && SetWindowWord(window, 4, 0x5678) == 0 &&
            GetWindowWord(window, 4) == 0x5678 && GetWindowWord(child, GWW_ID) == 0x1234;
    SetLastError(0);
    right = right && GetWindowWord(window, 5) == 0 && GetLastError() == ERROR_INVALID_INDEX;
    DestroyWindow(child);

    return right;
}

/* Four columns to the right on a bitmap of the screen's depth: what moved, and what it left. */
static int scroll_right(void)
{
    RECT whole = {0, 0, 16, 8};
    RECT update;
    RECT box;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 16, 8);
    void *region = CreateRectRgn(0, 0, 0, 0);
    void *old = SelectObject(dc, bitmap);
    int right;
    int x;
    int y;

    ReleaseDC(0, screen);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 16; x++) {
            SetPixel(dc, x, y, x < 8 ? RED : BLUE);
        }
    }
    right = ScrollDC(dc, 4, 0, &whole, &whole, region, &update) && update.left == 0 &&
            update.top == 0 && update.right == 4 && update.bottom == 8 &&
            GetPixel(dc, 11, 3) == RED && GetPixel(dc, 12, 3) == BLUE &&
            GetPixel(dc, 2, 3) == RED && GetRgnBox(region, &box) != 0 && box.left == 0 &&
            box.right == 4 && box.bottom == 8;
    SelectObject(dc, old);
    DeleteObject(region);
    DeleteObject(bitmap);
    DeleteDC(dc);

    return right;
}

static int layouts_right(void)
{
    void *list[4] = {0, 0, 0, 0};

    return GetKeyboardLayoutList(0, 0) == 1 && GetKeyboardLayoutList(4, list) == 1 &&
           list[0] == US_LAYOUT && list[1] == 0 &&
           ActivateKeyboardLayout((void *) 1, 0) == US_LAYOUT &&
           ActivateKeyboardLayout(US_LAYOUT, 0) == US_LAYOUT &&
           ActivateKeyboardLayout((void *) 0x04070407UL, 0) == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 6;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_WORDS";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_WORDS", "words", WS_OVERLAPPEDWINDOW, 20, 20, 200, 100, 0, 0,
                             GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    if (oem_right()) {
        checks |= APP_GUI_WORDPAD_USER_OEM;
    }
    (void) ShowWindow(window, SW_SHOW);
    if (extra_right(window)) {
        checks |= APP_GUI_WORDPAD_USER_EXTRA;
    }
    if (unregister_right()) {
        checks |= APP_GUI_WORDPAD_USER_UNREGISTER;
    }
    if (words_right(window)) {
        checks |= APP_GUI_WORDPAD_USER_WORDS;
    }
    if (scroll_right()) {
        checks |= APP_GUI_WORDPAD_USER_SCROLL;
    }
    if (layouts_right()) {
        checks |= APP_GUI_WORDPAD_USER_LAYOUTS;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
