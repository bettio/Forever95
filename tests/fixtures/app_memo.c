/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The memo program: a multi-line EDIT made as Notepad makes its own, told
 * what Q22MEMO told Windows 95's and asked what it answered there. Its
 * parent counts the notifications the box sends. A second box wraps, for
 * EM_FMTLINES. It reports what it found in its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define ES_MULTILINE 0x0004UL
#define ES_NOHIDESEL 0x0100UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define SYSTEM_FIXED_FONT 16

#define WM_COMMAND 0x0111U
#define WM_SETTEXT 0x000CU
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_SETFONT 0x0030U
#define WM_GETFONT 0x0031U
#define WM_CHAR 0x0102U
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define EM_GETRECT 0x00B2U
#define EM_GETMODIFY 0x00B8U
#define EM_SETMODIFY 0x00B9U
#define EM_GETLINECOUNT 0x00BAU
#define EM_LINEINDEX 0x00BBU
#define EM_GETHANDLE 0x00BDU
#define EM_LINELENGTH 0x00C1U
#define EM_LIMITTEXT 0x00C5U
#define EM_CANUNDO 0x00C6U
#define EM_FMTLINES 0x00C8U
#define EM_LINEFROMCHAR 0x00C9U
#define EM_EMPTYUNDOBUFFER 0x00CDU
#define EM_GETLIMITTEXT 0x00D5U
#define EN_CHANGE 0x0300U
#define EN_UPDATE 0x0400U
#define EN_MAXTEXT 0x0501U
#define EN_HSCROLL 0x0601U
#define EM_LINESCROLL 0x00B6U
#define EM_GETFIRSTVISIBLELINE 0x00CEU
#define EN_VSCROLL 0x0602U
#define WM_HSCROLL 0x0114U
#define WM_VSCROLL 0x0115U
#define SB_HORZ 0
#define SB_VERT 1
#define SB_LINEDOWN 1
#define SB_THUMBPOSITION 4
#define SIF_ALL 0x0017U
#define SB_BOTH 3
#define ESB_ENABLE_BOTH 0
#define ESB_DISABLE_BOTH 3

#define EDIT_ID 15
#define WRAP_ID 16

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);

typedef struct
{
    unsigned int cbSize;
    unsigned int fMask;
    int nMin;
    int nMax;
    unsigned int nPage;
    int nPos;
    int nTrackPos;
} SCROLLINFO;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} BOX_RECT;

__declspec(dllimport) int __stdcall GetScrollInfo(void *hWnd, int fnBar, SCROLLINFO *lpsi);
__declspec(dllimport) int __stdcall EnableScrollBar(void *hWnd, unsigned int wSBflags,
                                                   unsigned int wArrows);

static const char t1[] =
    "First line\r\n\tTab\r\nThe third line is long enough to scroll sideways in the box\r\n\r\nend";

static void *window;
static void *edit;
static void *wrap;
static char text[2048];
static unsigned long updates;
static unsigned long changes;
static unsigned long maxed;
static unsigned long wrap_hscrolls;
static unsigned long vscrolls;
static unsigned long hscrolls;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_COMMAND && (wparam & 0xFFFF) == EDIT_ID) {
        unsigned int code = wparam >> 16;

        updates += code == EN_UPDATE ? 1 : 0;
        changes += code == EN_CHANGE ? 1 : 0;
        maxed += code == EN_MAXTEXT ? 1 : 0;
        vscrolls += code == EN_VSCROLL ? 1 : 0;
        hscrolls += code == EN_HSCROLL ? 1 : 0;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFF) == WRAP_ID && (wparam >> 16) == EN_HSCROLL) {
        wrap_hscrolls++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long send(void *box, unsigned int message, unsigned int wparam, long lparam)
{
    return SendMessageA(box, message, wparam, lparam);
}

static SCROLLINFO bar_of(void *box, int bar)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    info.nMin = info.nMax = info.nPos = -1;
    info.nPage = 0;
    GetScrollInfo(box, bar, &info);
    return info;
}

static int bar_is(void *box, int bar, int min, int max, unsigned int page, int pos)
{
    SCROLLINFO info = bar_of(box, bar);

    return info.nMin == min && info.nMax == max && info.nPage == page && info.nPos == pos;
}

/*
 * The box's own bars as Windows 95's box keeps them (Q22MEMO): an empty
 * box's are 0..0 with a page of one; lines count lines and the widest line
 * counts pixels, a page being what is shown; with nothing to scroll a bar
 * is disabled, not hidden; an arrow or a thumb on the
 * box scrolls it and tells the parent. A box that wraps, with no bars,
 * leaves a new bar's 0..100.
 */
static int check_bars(void)
{
    SCROLLINFO info;
    BOX_RECT rect;
    int ok = bar_is(edit, SB_VERT, 0, 0, 1, 0) && bar_is(edit, SB_HORZ, 0, 0, 1, 0) &&
             EnableScrollBar(edit, SB_BOTH, ESB_DISABLE_BOTH) == 0;
    unsigned int index;
    long count;
    long cell;
    long width;

    for (index = 0; index < 20; index++) {
        text[index * 3] = 'a';
        text[index * 3 + 1] = '\r';
        text[index * 3 + 2] = '\n';
    }
    text[60] = 'z';
    text[61] = '\0';
    SetWindowTextA(edit, text);
    count = send(edit, EM_GETLINECOUNT, 0, 0);
    info = bar_of(edit, SB_VERT);
    ok = ok && count == 21 && info.nMin == 0 && info.nMax == 20 && info.nPage > 1 &&
         info.nPage < 21 && info.nPos == 0 &&
         EnableScrollBar(edit, SB_VERT, ESB_ENABLE_BOTH) == 0;

    vscrolls = 0;
    send(edit, WM_VSCROLL, SB_LINEDOWN, 0);
    ok = ok && vscrolls == 1 && send(edit, EM_GETFIRSTVISIBLELINE, 0, 0) == 1 &&
         bar_of(edit, SB_VERT).nPos == 1;
    send(edit, WM_VSCROLL, (11 << 16) | SB_THUMBPOSITION, 0);
    ok = ok && vscrolls == 2 && send(edit, EM_GETFIRSTVISIBLELINE, 0, 0) == 11 &&
         bar_of(edit, SB_VERT).nPos == 11;

    /* The bar reaches as far as the widest line, whose characters each draw their own width. */
    SetWindowTextA(edit, "x");
    width = bar_of(edit, SB_HORZ).nMax;
    for (index = 0; index < 60; index++) {
        text[index] = 'x';
    }
    text[60] = '\0';
    SetWindowTextA(edit, text);
    send(edit, EM_GETRECT, 0, (long) &rect);
    hscrolls = 0;
    send(edit, WM_HSCROLL, SB_LINEDOWN, 0);
    info = bar_of(edit, SB_HORZ);
    cell = info.nPos;
    ok = ok && hscrolls == 1 && cell > 0 && width > 0 && info.nMax == 60 * width &&
         info.nPage == (unsigned int) (rect.right - rect.left) &&
         bar_is(edit, SB_VERT, 0, 0, 1, 0);
    ok = ok && bar_is(wrap, SB_HORZ, 0, 100, 0, 0);

    SetWindowTextA(edit, "");
    return ok;
}

static int check_text(void)
{
    int length[2];
    long whole[2];
    unsigned int index;

    SetWindowTextA(edit, t1);
    whole[0] = send(edit, WM_GETTEXTLENGTH, 0, 0);
    app_fill(text, 'X', sizeof(text));
    length[0] = (int) send(edit, WM_GETTEXT, sizeof(text), (long) text);
    int round_trip = whole[0] == 84 && length[0] == 84 && app_bytes_equal(text, t1, 85);

    /* Longer than any title, so the box's own text is what answers. */
    for (index = 0; index < 1000; index++) {
        text[index] = (char) ('a' + index % 26);
    }
    text[1000] = '\0';
    SetWindowTextA(edit, text);
    whole[1] = send(edit, WM_GETTEXTLENGTH, 0, 0);
    app_fill(text, 'X', sizeof(text));
    length[1] = GetWindowTextA(edit, text, sizeof(text));

    return round_trip && whole[1] == 1000 && length[1] == 1000 && text[999] == 'l' &&
           text[1000] == '\0' && send(edit, EM_GETMODIFY, 0, 0) == 0;
}

static int check_lines(void)
{
    long answer[8];

    SetWindowTextA(edit, t1);
    answer[0] = send(edit, EM_GETLINECOUNT, 0, 0);
    answer[1] = send(edit, EM_LINEINDEX, 2, 0);
    answer[2] = send(edit, EM_LINEINDEX, 9, 0);
    answer[3] = send(edit, EM_LINELENGTH, 18, 0);
    answer[4] = send(edit, EM_LINEFROMCHAR, 11, 0);
    answer[5] = send(edit, EM_LINEFROMCHAR, 12, 0);
    send(edit, EM_SETSEL, 20, 30);
    answer[6] = send(edit, EM_LINELENGTH, (unsigned int) -1, 0);
    answer[7] = send(edit, EM_LINEFROMCHAR, (unsigned int) -1, 0);

    return answer[0] == 5 && answer[1] == 18 && answer[2] == -1 && answer[3] == 59 &&
           answer[4] == 0 && answer[5] == 1 && answer[6] == 49 && answer[7] == 2;
}

static int check_selection(void)
{
    unsigned long start = 0;
    unsigned long end = 0;
    long packed[4];
    long answer;

    SetWindowTextA(edit, t1);
    answer = send(edit, EM_SETSEL, 5, 2);
    packed[0] = send(edit, EM_GETSEL, (unsigned int) &start, (long) &end);
    send(edit, EM_SETSEL, 0, -1);
    packed[1] = send(edit, EM_GETSEL, 0, 0);
    send(edit, EM_SETSEL, (unsigned int) -1, 0);
    packed[2] = send(edit, EM_GETSEL, 0, 0);
    send(edit, EM_SETSEL, 70, 200);
    packed[3] = send(edit, EM_GETSEL, 0, 0);

    return answer == 1 && packed[0] == 0x00050002L && start == 2 && end == 5 &&
           packed[1] == 0x00540000L && packed[2] == 0x00540054L && packed[3] == 0x00540046L;
}

/* Typing reaches the box as WM_CHAR; past the limit it says EN_MAXTEXT and nothing more. */
static int check_typing(void)
{
    long limit[2];
    long length[2];
    unsigned long told;

    limit[0] = send(edit, EM_GETLIMITTEXT, 0, 0);
    send(edit, EM_LIMITTEXT, 0, 0);
    limit[1] = send(edit, EM_GETLIMITTEXT, 0, 0);

    SetWindowTextA(edit, t1);
    SetFocus(edit);
    send(edit, EM_SETSEL, 84, 84);
    updates = changes = maxed = 0;
    send(edit, WM_CHAR, 'x', 0);
    length[0] = send(edit, WM_GETTEXTLENGTH, 0, 0);
    told = updates == 1 && changes == 1 && maxed == 0;

    send(edit, EM_LIMITTEXT, 85, 0);
    send(edit, WM_CHAR, 'y', 0);
    length[1] = send(edit, WM_GETTEXTLENGTH, 0, 0);

    return limit[0] == 0x7FFF && limit[1] == 0xFFFF && length[0] == 85 && told &&
           length[1] == 85 && maxed == 1 && updates == 1 && changes == 1 &&
           send(edit, EM_GETMODIFY, 0, 0) != 0 && send(edit, EM_CANUNDO, 0, 0) != 0;
}

static int check_flags(void)
{
    send(edit, EM_SETMODIFY, 0, 0);
    send(edit, EM_EMPTYUNDOBUFFER, 0, 0);

    return send(edit, EM_GETMODIFY, 0, 0) == 0 && send(edit, EM_CANUNDO, 0, 0) == 0;
}

static int check_font_and_rect(void)
{
    void *font = GetStockObject(SYSTEM_FIXED_FONT);
    RECT rect = {0, 0, 0, 0};
    long handle[2];

    send(edit, WM_SETFONT, (unsigned int) font, 0);
    send(edit, EM_GETRECT, 0, (long) &rect);
    handle[0] = send(edit, EM_GETHANDLE, 0, 0);
    handle[1] = send(edit, EM_GETHANDLE, 0, 0);

    /*
     * 200 by 120 with no frame, less the two bars: a client of 184 by 104,
     * whole lines of 15 below a margin of one.
     */
    return send(edit, WM_GETFONT, 0, 0) == (long) font && rect.left == 1 && rect.top == 1 &&
           rect.right == 183 && rect.bottom == 1 + 6 * 15 && handle[0] != 0 &&
           (handle[0] & 3) == 2 && handle[1] == handle[0];
}

/*
 * The System font in 120 pixels: words of three letters and a space, four or
 * five to a line, seven lines, each wrap read as CR CR LF.
 */
static int check_format_lines(void)
{
    unsigned int index;
    long length[3];
    long lines;

    for (index = 0; index < 30; index++) {
        text[index * 4] = text[index * 4 + 1] = text[index * 4 + 2] = (char) ('a' + index % 26);
        text[index * 4 + 3] = ' ';
    }
    text[120] = '\0';
    SetWindowTextA(wrap, text);
    lines = send(wrap, EM_GETLINECOUNT, 0, 0);
    length[0] = send(wrap, WM_GETTEXTLENGTH, 0, 0);
    send(wrap, EM_FMTLINES, 1, 0);
    length[1] = send(wrap, WM_GETTEXTLENGTH, 0, 0);
    app_fill(text, 'X', sizeof(text));
    send(wrap, WM_GETTEXT, sizeof(text), (long) text);
    int marked = app_bytes_equal(text + 16, "\r\r\neee ", 7);
    send(wrap, EM_FMTLINES, 0, 0);
    length[2] = send(wrap, WM_GETTEXTLENGTH, 0, 0);

    /* It never moves sideways, however far the spaces typed at a line's end ride past its edge. */
    SetWindowTextA(wrap, "a");
    send(wrap, EM_SETSEL, 1, 1);
    for (index = 0; index < 30; index++) {
        send(wrap, WM_CHAR, ' ', 0);
    }
    send(wrap, EM_LINESCROLL, 5, 0);

    return lines == 7 && length[0] == 120 && length[1] == 138 && marked && length[2] == 120 &&
           send(wrap, WM_GETTEXTLENGTH, 0, 0) == 31 && send(wrap, EM_GETLINECOUNT, 0, 0) == 1 &&
           wrap_hscrolls == 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MEMO";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_MEMO", "memo", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0, 0,
                             GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
                                              ES_MULTILINE | ES_NOHIDESEL,
                           0, 0, 200, 120, window, (void *) EDIT_ID, GetModuleHandleA(0), 0);
    wrap = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 130, 122, 60,
                           window, (void *) WRAP_ID, GetModuleHandleA(0), 0);

    if (window != 0 && edit != 0 && wrap != 0) {
        ShowWindow(window, SW_SHOW);

        if (check_bars()) {
            bits |= APP_MEMO_BARS;
        }
        if (check_text()) {
            bits |= APP_MEMO_TEXT;
        }
        if (check_lines()) {
            bits |= APP_MEMO_LINES;
        }
        if (check_selection()) {
            bits |= APP_MEMO_SELECTION;
        }
        if (check_typing()) {
            bits |= APP_MEMO_TYPING;
        }
        if (check_flags()) {
            bits |= APP_MEMO_FLAGS;
        }
        if (check_font_and_rect()) {
            bits |= APP_MEMO_FONT_RECT;
        }
        if (check_format_lines()) {
            bits |= APP_MEMO_FORMAT_LINES;
        }
    }
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
