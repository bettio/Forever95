/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A single-line edit selected with the keys: Home then Shift+End selects
 * all of "hello", Shift+Left gives one back, Right alone goes one past the
 * caret, back at the text's end, Shift+Home selects from the caret to the
 * start, and a letter typed replaces what is selected. A double click inside
 * "beta" of "alpha beta gamma" selects the word with the space after it, as
 * SHOTSPA2's double click took Paint's width box's number whole.
 *
 * Then the arrows alone in that text, from a caret at either end of what is
 * selected: each goes one character from the caret and drops the selection,
 * as Windows 95 has it (Q100ESEL), and only drops it at the text's edges.
 * Down does as Right (Q115READ) and Up as Left, with Shift too. At the end
 * the program replaces what is selected itself. It reports through its exit
 * status (ADR-029).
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                          long *lpSize);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define ES_AUTOHSCROLL 0x0080UL
#define SW_SHOW 5
#define PM_REMOVE 0x0001
#define WM_SETTEXT 0x000C
#define EM_GETSEL 0x00B0
#define EM_SETSEL 0x00B1
#define WM_GETFONT 0x0031
#define WM_LBUTTONDBLCLK 0x0203
#define WM_LBUTTONUP 0x0202
#define MK_LBUTTON 0x0001
#define KEYEVENTF_KEYUP 0x0002UL
#define WM_COMMAND 0x0111
#define EN_CHANGE 0x0300
#define EM_REPLACESEL 0x00C2
#define EM_LIMITTEXT 0x00C5
#define EM_CANUNDO 0x00C6
#define EM_UNDO 0x00C7
#define VK_SHIFT 0x10
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28

/* How often the box said that its text changed. */
static int changes;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_COMMAND && (wparam >> 16) == EN_CHANGE) {
        changes++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Every message waiting taken, the keys translated into characters as a program's loop does. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        (void) TranslateMessage(&message);
        (void) DispatchMessageA(&message);
    }
}

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    pump();
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
    pump();
}

static void shifted(unsigned char vk)
{
    keybd_event(VK_SHIFT, 0, 0, 0);
    pump();
    key(vk);
    keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    pump();
}

/* EM_GETSEL's answer: the start in the low word, the end in the high. */
static int selected(void *edit, unsigned long start, unsigned long end)
{
    return (unsigned long) SendMessageA(edit, EM_GETSEL, 0, 0) == ((end << 16) | start);
}

/* The key @p vk alone, with @p from to @p to selected and the caret at the larger. */
static int from_end(void *edit, int from, int to, unsigned char vk, unsigned long at)
{
    (void) SendMessageA(edit, EM_SETSEL, (unsigned int) from, to);
    key(vk);

    return selected(edit, at, at);
}

/* The same with the caret at the start: Shift+Home from @p to, then Shift+Right to @p from. */
static int from_start(void *edit, int from, int to, unsigned char vk, unsigned long at)
{
    (void) SendMessageA(edit, EM_SETSEL, (unsigned int) to, to);
    shifted(VK_HOME);
    for (int step = 0; step < from; step++) {
        shifted(VK_RIGHT);
    }
    if (!selected(edit, (unsigned long) from, (unsigned long) to)) {
        return 0;
    }
    key(vk);

    return selected(edit, at, at);
}

/*
 * A double click two pixels short of the end of @p before, inside its last
 * letter, measured in the box's own font from the margin its frame leaves.
 */
static int double_click_in(void *edit, const char *before)
{
    long size[2] = {0, 0};
    int length = 0;
    void *dc = GetDC(edit);
    long x;

    if (dc == 0) {
        return 0;
    }
    while (before[length] != 0) {
        length++;
    }
    (void) SelectObject(dc, (void *) SendMessageA(edit, WM_GETFONT, 0, 0));
    (void) GetTextExtentPoint32A(dc, before, length, size);
    (void) ReleaseDC(edit, dc);
    x = size[0];
    (void) SendMessageA(edit, WM_LBUTTONDBLCLK, MK_LBUTTON, (x & 0xFFFF) | (5L << 16));
    (void) SendMessageA(edit, WM_LBUTTONUP, 0, (x & 0xFFFF) | (5L << 16));

    return 1;
}

static int text_is(void *edit, const char *expected)
{
    char text[32];
    int index = 0;

    if (GetWindowTextA(edit, text, sizeof(text)) == 0) {
        return 0;
    }
    while (text[index] != 0 && text[index] == expected[index]) {
        index++;
    }

    return text[index] == expected[index];
}

/*
 * The selection replaced by the program: one change, with the caret after the
 * new text, taken back only when the program said that it could be, and as
 * much of the text as the box may hold.
 */
static int replaced(void *edit)
{
    int before;

    (void) SendMessageA(edit, WM_SETTEXT, 0, (long) "one two three");
    (void) SendMessageA(edit, EM_SETSEL, 4, 7);
    before = changes;
    (void) SendMessageA(edit, EM_REPLACESEL, 0, (long) "2");
    if (changes != before + 1 || !text_is(edit, "one 2 three") || !selected(edit, 5, 5) ||
        SendMessageA(edit, EM_CANUNDO, 0, 0) != 0) {
        return 0;
    }
    (void) SendMessageA(edit, EM_SETSEL, 4, 5);
    (void) SendMessageA(edit, EM_REPLACESEL, 1, (long) "second");
    if (!text_is(edit, "one second three") || SendMessageA(edit, EM_UNDO, 0, 0) == 0 ||
        !text_is(edit, "one 2 three")) {
        return 0;
    }
    (void) SendMessageA(edit, EM_LIMITTEXT, 13, 0);
    (void) SendMessageA(edit, EM_SETSEL, 11, 11);
    (void) SendMessageA(edit, EM_REPLACESEL, 0, (long) "abc");

    return text_is(edit, "one 2 threeab") && selected(edit, 13, 13);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    char text[16];
    void *window;
    void *edit;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_EDIT_SELECT";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_EDIT_SELECT", "select", WS_OVERLAPPEDWINDOW, 20, 20, 320, 120,
                             0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 10,
                           10, 200, 24, window, 0, GetModuleHandleA(0), 0);
    (void) ShowWindow(window, SW_SHOW);
    (void) UpdateWindow(window);
    (void) SendMessageA(edit, WM_SETTEXT, 0, (long) "hello");
    (void) SetFocus(edit);
    pump();

    key(VK_HOME);
    shifted(VK_END);
    if (selected(edit, 0, 5)) {
        checks |= APP_GUI_EDIT_SELECT_END;
    }
    shifted(VK_LEFT);
    if (selected(edit, 0, 4)) {
        checks |= APP_GUI_EDIT_SELECT_LEFT;
    }
    key(VK_RIGHT);
    if (selected(edit, 5, 5)) {
        checks |= APP_GUI_EDIT_SELECT_RIGHT;
    }
    key(VK_LEFT);
    shifted(VK_HOME);
    if (selected(edit, 0, 4)) {
        checks |= APP_GUI_EDIT_SELECT_HOME;
    }
    key('X');
    if (GetWindowTextA(edit, text, sizeof(text)) == 2 && text[0] == 'x' && text[1] == 'o') {
        checks |= APP_GUI_EDIT_SELECT_REPLACE;
    }

    (void) SendMessageA(edit, WM_SETTEXT, 0, (long) "alpha beta gamma");
    if (double_click_in(edit, "alpha be") && selected(edit, 6, 11)) {
        checks |= APP_GUI_EDIT_SELECT_WORD;
    }

    if (from_end(edit, 6, 10, VK_RIGHT, 11) && from_end(edit, 6, 10, VK_LEFT, 9)) {
        checks |= APP_GUI_EDIT_SELECT_FROM_END;
    }
    if (from_start(edit, 1, 6, VK_LEFT, 0) && from_start(edit, 0, 16, VK_RIGHT, 1)) {
        checks |= APP_GUI_EDIT_SELECT_FROM_START;
    }
    if (from_end(edit, 6, 16, VK_RIGHT, 16) && from_start(edit, 0, 6, VK_LEFT, 0)) {
        checks |= APP_GUI_EDIT_SELECT_AT_THE_EDGES;
    }
    if (from_end(edit, 2, 5, VK_DOWN, 6) && from_end(edit, 2, 5, VK_UP, 4) &&
        from_end(edit, 3, 3, VK_DOWN, 4) && from_end(edit, 3, 3, VK_UP, 2)) {
        checks |= APP_GUI_EDIT_SELECT_UP_DOWN;
    }
    (void) SendMessageA(edit, EM_SETSEL, 2, 5);
    shifted(VK_DOWN);
    if (selected(edit, 2, 6)) {
        shifted(VK_UP);
        shifted(VK_UP);
        if (selected(edit, 2, 4)) {
            checks |= APP_GUI_EDIT_SELECT_UP_DOWN_SHIFT;
        }
    }
    if (replaced(edit)) {
        checks |= APP_GUI_EDIT_SELECT_BY_PROGRAM;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
