/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One-line edit boxes that scroll sideways, in what Q97EDIT's trace does not
 * have. A line of 600 letters pasted into one with ES_AUTOHSCROLL goes in
 * whole and shows its end; one without the style takes as many as fit, and
 * one with a limit no more than that; the clipboard's second line never. In
 * the scrolled text a click puts the caret by what is shown, and EM_UNDO shows
 * the text before from its start. The box draws whole letters alone, and the
 * highlight ends with the last of them. EM_POSFROMCHAR and EM_CHARFROMPOS
 * answer -1 for what is not there. A double click takes the word that is
 * under it as shown, and an EM_SETSEL or a key that scrolls draws the whole
 * box again. It reports through its exit status (ADR-029).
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

__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, long *lpRect);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOHSCROLL 0x0080UL
#define SW_SHOW 5
#define PM_REMOVE 0x0001
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define WM_SETTEXT 0x000C
#define WM_GETTEXTLENGTH 0x000E
#define EM_GETSEL 0x00B0
#define EM_SETSEL 0x00B1
#define EM_LIMITTEXT 0x00C5
#define EM_UNDO 0x00C7
#define EM_GETFIRSTVISIBLELINE 0x00CE
#define EM_POSFROMCHAR 0x00D6
#define EM_CHARFROMPOS 0x00D7
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_LBUTTONDBLCLK 0x0203
#define WM_COPY 0x0301
#define WM_PASTE 0x0302
#define MK_LBUTTON 0x0001
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_SHIFT 0x10
#define VK_END 0x23
#define VK_HOME 0x24

/* The boxes' width, in which the last letter would be cut. */
#define BOX 154
#define LETTERS 600
#define LIMIT 25

/* The columns from an H's left edge that its first stem is in. */
#define STEM 3
/* The word before the blank, and the one after it. */
#define LONG_WORD 40
#define LAST_WORD 5

static char letters[LETTERS + 16];
static char words[LONG_WORD + 1 + LAST_WORD + 1];

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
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

static void key(unsigned char vk, int with_shift)
{
    if (with_shift) {
        keybd_event(VK_SHIFT, 0, 0, 0);
    }
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
    if (with_shift) {
        keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    }
    pump();
}

static void *make_edit(void *window, unsigned long style, int top)
{
    return CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | style, 10, top,
                           BOX, 24, window, 0, GetModuleHandleA(0), 0);
}

static unsigned long length_of(void *edit)
{
    return (unsigned long) SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0);
}

static unsigned long first_of(void *edit)
{
    return (unsigned long) SendMessageA(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
}

static int caret_at(void *edit, unsigned long at)
{
    return (unsigned long) SendMessageA(edit, EM_GETSEL, 0, 0) == ((at << 16) | at);
}

/* How wide a letter is in the boxes' font, SYSTEM_FONT, which every DC starts with. */
static long letter_width(void *window)
{
    long size[2] = {0, 0};
    void *dc = GetDC(window);

    (void) GetTextExtentPoint32A(dc, letters, 1, size);
    (void) ReleaseDC(window, dc);

    return size[0];
}

/* The highlight in every column up to @p end, and in none from there to the client's edge. */
static int highlight_to(void *edit, long end, long width)
{
    unsigned long lit = GetSysColor(COLOR_HIGHLIGHT);
    unsigned long plain = GetSysColor(COLOR_WINDOW);
    void *dc = GetDC(edit);
    int right = GetPixel(dc, 0, 1) == plain;
    long x;

    /* The line's first row, over every letter; the caret is on its first columns. */
    for (x = 3; x < width; x++) {
        right = right && GetPixel(dc, x, 1) == (x < end ? lit : plain);
    }
    (void) ReleaseDC(edit, dc);

    return right;
}

/* Whether anything of a letter is in the cell from @p left on, half way down the line. */
static int written(void *edit, long left, long wide)
{
    void *dc = GetDC(edit);
    int ink = 0;
    long x;

    for (x = left; x < left + wide; x++) {
        ink = ink || GetPixel(dc, x, 9) == 0;
    }
    (void) ReleaseDC(edit, dc);

    return ink;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    long client[4] = {0, 0, 0, 0};
    unsigned long shown;
    unsigned long first;
    long end;
    long gap;
    long rest;
    long wide;
    void *window;
    void *source;
    void *scrolls;
    void *stays;
    void *limited;
    int at;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_EDIT_SCROLL";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_EDIT_SCROLL", "scroll", WS_OVERLAPPEDWINDOW, 20, 20, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    source = make_edit(window, ES_MULTILINE | ES_AUTOHSCROLL, 10);
    scrolls = make_edit(window, ES_AUTOHSCROLL, 40);
    stays = make_edit(window, 0, 70);
    limited = make_edit(window, ES_AUTOHSCROLL, 100);
    (void) ShowWindow(window, SW_SHOW);

    for (at = 0; at < LETTERS; at++) {
        letters[at] = 'H';
    }
    letters[at++] = '\r';
    letters[at++] = '\n';
    letters[at++] = 'x';
    letters[at] = '\0';
    (void) SendMessageA(source, WM_SETTEXT, 0, (long) letters);
    (void) SendMessageA(source, EM_SETSEL, 0, -1);
    (void) SendMessageA(source, WM_COPY, 0, 0);
    (void) GetClientRect(scrolls, client);
    wide = letter_width(window);
    /* The line is the client but for a pixel on either side. */
    shown = (unsigned long) ((client[2] - 2) / wide);
    rest = (client[2] - 2) % wide;

    (void) SetFocus(scrolls);
    (void) SendMessageA(scrolls, WM_SETTEXT, 0, (long) "before");
    (void) SendMessageA(scrolls, EM_SETSEL, 0, -1);
    (void) SendMessageA(scrolls, WM_PASTE, 0, 0);
    pump();
    first = first_of(scrolls);
    if (length_of(scrolls) == LETTERS && caret_at(scrolls, LETTERS) && first == LETTERS - shown) {
        checks |= APP_GUI_EDIT_SCROLL_PASTE;
    }

    /* Three letters into what is shown, and nothing moves. */
    at = (int) (1 + 3 * wide);
    (void) SendMessageA(scrolls, WM_LBUTTONDOWN, MK_LBUTTON, at | (8L << 16));
    (void) SendMessageA(scrolls, WM_LBUTTONUP, 0, at | (8L << 16));
    if (caret_at(scrolls, first + 3) && first_of(scrolls) == first) {
        checks |= APP_GUI_EDIT_SCROLL_CLICK;
    }
    if (SendMessageA(scrolls, EM_CHARFROMPOS, 0, at | (8L << 16)) == (long) (first + 3) &&
        SendMessageA(scrolls, EM_CHARFROMPOS, 0, client[2] | (8L << 16)) == -1 &&
        SendMessageA(scrolls, EM_CHARFROMPOS, 0, at | (client[3] << 16)) == -1 &&
        SendMessageA(scrolls, EM_POSFROMCHAR, first + 3, 0) == at &&
        (short) SendMessageA(scrolls, EM_POSFROMCHAR, first - 1, 0) == 1 - wide &&
        SendMessageA(scrolls, EM_POSFROMCHAR, LETTERS, 0) == -1) {
        checks |= APP_GUI_EDIT_SCROLL_ASKED;
    }

    /*
     * From the text's start, long before the first letter shown, to its end,
     * where the caret is; then the other way round.
     */
    end = 1 + (long) shown * wide;
    (void) SendMessageA(scrolls, EM_SETSEL, 0, -1);
    at = highlight_to(scrolls, end, end);
    key(VK_END, 0);
    key(VK_HOME, 1);
    if (at && first_of(scrolls) == 0 && highlight_to(scrolls, end, client[2])) {
        checks |= APP_GUI_EDIT_SCROLL_HIGHLIGHT;
    }
    key(VK_HOME, 0);
    if (rest >= STEM && written(scrolls, end - wide, STEM) && !written(scrolls, end, rest)) {
        checks |= APP_GUI_EDIT_SCROLL_WHOLE;
    }

    key(VK_END, 0);
    (void) SendMessageA(scrolls, EM_UNDO, 0, 0);
    pump();
    if (length_of(scrolls) == 6 && first_of(scrolls) == 0 && caret_at(scrolls, 0)) {
        checks |= APP_GUI_EDIT_SCROLL_UNDO;
    }

    for (at = 0; at < LONG_WORD + 1 + LAST_WORD; at++) {
        words[at] = at == LONG_WORD ? ' ' : 'H';
    }
    (void) SendMessageA(scrolls, WM_SETTEXT, 0, (long) words);
    key(VK_END, 0);
    gap = SendMessageA(scrolls, EM_POSFROMCHAR, LONG_WORD, 0);
    at = (int) SendMessageA(scrolls, EM_POSFROMCHAR, LONG_WORD + 3, 0) + 2;
    (void) SendMessageA(scrolls, WM_LBUTTONDBLCLK, MK_LBUTTON, at | (8L << 16));
    (void) SendMessageA(scrolls, WM_LBUTTONUP, 0, at | (8L << 16));
    if (SendMessageA(scrolls, EM_GETSEL, 0, 0) ==
        (((long) (LONG_WORD + 1 + LAST_WORD) << 16) | (LONG_WORD + 1))) {
        checks |= APP_GUI_EDIT_SCROLL_WORD;
    }
    /* Where the blank is while the end is shown, a letter is from the start. */
    key(VK_END, 0);
    if (!written(scrolls, gap, STEM)) {
        (void) SendMessageA(scrolls, EM_SETSEL, 0, 0);
        if (first_of(scrolls) == 0 && written(scrolls, gap, STEM)) {
            checks |= APP_GUI_EDIT_SCROLL_SETSEL;
        }
    }
    key(VK_END, 0);
    if (!written(scrolls, gap, STEM)) {
        key(VK_HOME, 0);
        if (first_of(scrolls) == 0 && written(scrolls, gap, STEM)) {
            checks |= APP_GUI_EDIT_SCROLL_KEY;
        }
    }

    (void) SetFocus(stays);
    (void) SendMessageA(stays, WM_PASTE, 0, 0);
    pump();
    if (length_of(stays) == shown && first_of(stays) == 0) {
        checks |= APP_GUI_EDIT_SCROLL_STAYS;
    }
    (void) SendMessageA(stays, WM_SETTEXT, 0, (long) words);
    key(VK_END, 0);
    if (length_of(stays) == LONG_WORD + 1 + LAST_WORD && first_of(stays) == 0) {
        checks |= APP_GUI_EDIT_SCROLL_LONGER;
    }

    (void) SetFocus(limited);
    (void) SendMessageA(limited, EM_LIMITTEXT, LIMIT, 0);
    (void) SendMessageA(limited, WM_PASTE, 0, 0);
    key('H', 0);
    if (length_of(limited) == LIMIT) {
        checks |= APP_GUI_EDIT_SCROLL_LIMIT;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
