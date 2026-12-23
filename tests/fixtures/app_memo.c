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
 * EM_FMTLINES. Then more boxes at once than a form has, a text that grows
 * from nothing to the most a box holds, a parent that takes a box's text
 * away as it is told of an undo, texts and a box that no memory is left for,
 * and lines in the middle and on the right. A last box is left as the
 * program ends. It reports what it found in its exit status (ADR-029).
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

typedef struct
{
    long x;
    long y;
} POINT;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_EX_RIGHT 0x00001000UL
#define GWL_STYLE (-16)
#define ES_CENTER 0x0001UL
#define ES_RIGHT 0x0002UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOHSCROLL 0x0080UL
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
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_COPY 0x0301U
#define WM_PASTE 0x0302U
#define WM_DESTROYCLIPBOARD 0x0307U
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define EM_GETRECT 0x00B2U
#define EM_GETMODIFY 0x00B8U
#define EM_SETMODIFY 0x00B9U
#define EM_GETLINECOUNT 0x00BAU
#define EM_LINEINDEX 0x00BBU
#define EM_GETHANDLE 0x00BDU
#define EM_LINELENGTH 0x00C1U
#define EM_REPLACESEL 0x00C2U
#define EM_LIMITTEXT 0x00C5U
#define EM_CANUNDO 0x00C6U
#define EM_UNDO 0x00C7U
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
#define MANY_ID 100
#define MANY_BOXES 24
#define ALIGN_ID 17
#define ALIGN_WIDTH 90
#define ALIGN_HEIGHT 80

/* The most characters a box holds, and a buffer for them and some more. */
#define TEXT_MOST 65535
#define LONG_TEXT (TEXT_MOST + 100)

/* What the room for a text of LONG_NAME characters takes, and larger pieces to fill the memory with. */
#define LONG_NAME 40000
#define ROOM_BLOCK 0x10000UL
#define MIDDLE_BLOCK 0x40000UL
#define LARGE_BLOCK 0x400000UL
#define BLOCKS 256
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_RELEASE 0x8000UL
#define PAGE_READWRITE 0x04UL

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetCaretPos(POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall EmptyClipboard(void);
__declspec(dllimport) int __stdcall CloseClipboard(void);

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
static char long_text[LONG_TEXT + 1];
static char read_back[LONG_TEXT + 1];
static unsigned long updates;
static unsigned long changes;
static unsigned long maxed;
static unsigned long wrap_hscrolls;
static unsigned long vscrolls;
static unsigned long hscrolls;
/* The box whose text the parent changes when the clipboard is taken from it, and to how much. */
static void *changed;
static long changed_length;
/* The box whose text the parent takes away when it is told of a change. */
static void *emptied;

/* A box given the first @p length characters of the long text. */
static int set_long(void *box, long length)
{
    char cut = long_text[length];
    int set;

    long_text[length] = '\0';
    set = (int) SendMessageA(box, WM_SETTEXT, 0, (long) long_text);
    long_text[length] = cut;

    return set;
}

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
    if (message == WM_DESTROYCLIPBOARD && changed != 0) {
        set_long(changed, changed_length);
    }
    if (message == WM_COMMAND && emptied != 0 && (void *) lparam == emptied &&
        (wparam >> 16) == EN_CHANGE) {
        emptied = 0;
        SetWindowTextA((void *) lparam, "");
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

/* The @p count characters of the long text from @p at, as a string of their own. */
static const char *piece(unsigned long at, unsigned long count)
{
    unsigned long index;

    for (index = 0; index < count; index++) {
        read_back[index] = long_text[at + index];
    }
    read_back[count] = '\0';

    return read_back;
}

static void *make_box(unsigned int id)
{
    return CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 40, 20,
                           window, (void *) id, GetModuleHandleA(0), 0);
}

/* Box @p index's text: its letter, a digit more of them for each box before it. */
static void name_box(unsigned int index)
{
    unsigned int at;

    for (at = 0; at <= index; at++) {
        text[at] = (char) ('a' + index);
    }
    text[at] = '\0';
}

static int holds_name(void *box, unsigned int index)
{
    char held[MANY_BOXES + 8];

    name_box(index);
    return send(box, WM_GETTEXT, sizeof(held), (long) held) == (long) index + 1 &&
           app_bytes_equal(held, text, index + 2);
}

/*
 * A form's boxes all at once, each with a text and a handle of its own; one
 * that goes leaves the others theirs, and one made in its place starts empty.
 */
static int check_many(void)
{
    static void *boxes[MANY_BOXES];
    unsigned int index;
    unsigned int other;
    int ok = 1;

    for (index = 0; index < MANY_BOXES; index++) {
        boxes[index] = make_box(MANY_ID + index);
        name_box(index);
        ok = ok && boxes[index] != 0 && SetWindowTextA(boxes[index], text);
    }
    for (index = 0; index < MANY_BOXES; index++) {
        ok = ok && holds_name(boxes[index], index);
        for (other = 0; other < index; other++) {
            ok = ok && send(boxes[index], EM_GETHANDLE, 0, 0) !=
                           send(boxes[other], EM_GETHANDLE, 0, 0);
        }
    }

    DestroyWindow(boxes[MANY_BOXES / 2]);
    boxes[MANY_BOXES / 2] = make_box(MANY_ID);
    ok = ok && boxes[MANY_BOXES / 2] != 0 &&
         send(boxes[MANY_BOXES / 2], WM_GETTEXTLENGTH, 0, 0) == 0;
    for (index = 0; index < MANY_BOXES; index++) {
        ok = ok && (index == MANY_BOXES / 2 || holds_name(boxes[index], index));
        DestroyWindow(boxes[index]);
    }

    return ok;
}

/* Whether a box's text is the first @p length characters of the long one. */
static int holds_long(void *box, long length)
{
    app_fill(read_back, 'X', sizeof(read_back));

    return send(box, WM_GETTEXTLENGTH, 0, 0) == length &&
           send(box, WM_GETTEXT, sizeof(read_back), (long) read_back) == length &&
           read_back[length] == '\0' && app_bytes_equal(read_back, long_text, length);
}

/*
 * A text of every size around those a box's room may have, set whole; one put
 * into a new box piece by piece, taken out at once and brought back; a change
 * that its undo needs more room for than the text it leaves; and typing in
 * place of a selection, whose undo needs room that no change before it did.
 */
static int check_room(void)
{
    static const long sizes[] = {1,    1000, 1800, 1900, 2000,  2047,  2048,  4094,  4095,
                                 4096, 8191, 8192, 9000, 16384, 32767, 32768, 65534, 65535};
    void *box;
    unsigned int index;
    long length;
    int ok = 1;

    for (index = 0; index < LONG_TEXT; index++) {
        long_text[index] = (char) (index % 61 == 60 ? ' ' : 'a' + (index / 61 + index % 61) % 26);
    }
    long_text[LONG_TEXT] = '\0';

    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++) {
        box = make_box(MANY_ID);
        ok = ok && set_long(box, sizes[index]) && holds_long(box, sizes[index]);
        DestroyWindow(box);
    }

    box = make_box(MANY_ID);
    ok = ok && SetWindowTextA(box, long_text) && holds_long(box, TEXT_MOST) && set_long(box, 0) &&
         holds_long(box, 0);
    DestroyWindow(box);

    box = make_box(MANY_ID);
    send(box, EM_LIMITTEXT, 0, 0);
    for (length = 0; length < 60000; length += 1500) {
        send(box, EM_SETSEL, length, length);
        send(box, EM_REPLACESEL, 0, (long) piece(length, 1500));
    }
    ok = ok && holds_long(box, 60000);
    send(box, EM_SETSEL, 0, -1);
    send(box, WM_CHAR, 'x', 0);
    ok = ok && send(box, WM_GETTEXTLENGTH, 0, 0) == 1 && send(box, EM_UNDO, 0, 0) != 0 &&
         holds_long(box, 60000);
    DestroyWindow(box);

    box = make_box(MANY_ID);
    set_long(box, 1700);
    send(box, EM_SETSEL, 100, 1600);
    send(box, WM_CHAR, 'x', 0);
    ok = ok && send(box, WM_GETTEXTLENGTH, 0, 0) == 201 && send(box, EM_UNDO, 0, 0) != 0 &&
         holds_long(box, 1700);
    send(box, EM_SETSEL, 100, 1600);
    send(box, EM_REPLACESEL, 1, (long) piece(0, 1400));
    ok = ok && send(box, WM_GETTEXTLENGTH, 0, 0) == 1600 && send(box, EM_UNDO, 0, 0) != 0 &&
         holds_long(box, 1700);
    DestroyWindow(box);

    /* A box's room is a power of two: 4,090 characters less 100 leave some for the ten typed. */
    box = make_box(MANY_ID);
    set_long(box, 4090);
    send(box, EM_SETSEL, 200, 300);
    for (index = 0; index < 10; index++) {
        send(box, WM_CHAR, 'x', 0);
    }
    ok = ok && send(box, WM_GETTEXTLENGTH, 0, 0) == 4000 && send(box, EM_UNDO, 0, 0) != 0 &&
         holds_long(box, 4090);
    DestroyWindow(box);

    return ok;
}

/*
 * A copy empties the clipboard first, and the owner before, told so, may
 * change the box: what is copied is as much of its text as was selected, as
 * it is by then, and never more than the box has left.
 */
static int check_copy(void)
{
    void *box = make_box(MANY_ID);
    long length;
    int ok;

    set_long(box, 5000);
    ok = OpenClipboard(window) && EmptyClipboard() && CloseClipboard();
    send(box, EM_SETSEL, 4000, 4900);
    changed = box;
    changed_length = TEXT_MOST;
    length = send(box, WM_COPY, 0, 0);
    ok = ok && length == 900 && holds_long(box, TEXT_MOST);
    changed = 0;
    SetWindowTextA(wrap, "");
    send(wrap, WM_PASTE, 0, 0);
    ok = ok && holds_long(wrap, 900);

    ok = ok && OpenClipboard(window) && EmptyClipboard() && CloseClipboard();
    send(box, EM_SETSEL, 4000, 4900);
    changed = box;
    changed_length = 300;
    send(box, WM_COPY, 0, 0);
    changed = 0;
    SetWindowTextA(wrap, "");
    send(wrap, WM_PASTE, 0, 0);
    ok = ok && holds_long(box, 300) && holds_long(wrap, 300);
    DestroyWindow(box);

    return ok;
}

/*
 * An undo is told as a change, and a parent that takes the text away then
 * leaves nothing for the undo to select.
 */
static int check_told(void)
{
    void *box = make_box(MANY_ID);
    int ok;

    set_long(box, 1000);
    send(box, EM_SETSEL, 400, 700);
    send(box, WM_CHAR, 'x', 0);
    emptied = box;
    ok = send(box, EM_UNDO, 0, 0) != 0 && emptied == 0 && send(box, WM_GETTEXTLENGTH, 0, 0) == 0 &&
         send(box, EM_GETSEL, 0, 0) == 0 && send(box, WM_COPY, 0, 0) == 0;
    DestroyWindow(box);

    return ok;
}

static void *blocks[BLOCKS];
static unsigned int blocks_len;

static void take_all(unsigned long size)
{
    while (blocks_len < BLOCKS &&
           (blocks[blocks_len] = VirtualAlloc(0, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) !=
               0) {
        blocks_len++;
    }
}

static void give_last(void)
{
    blocks_len--;
    VirtualFree(blocks[blocks_len], 0, MEM_RELEASE);
}

static int made_with_long_name(void)
{
    char cut = long_text[LONG_NAME];
    void *box;

    long_text[LONG_NAME] = '\0';
    box = CreateWindowExA(0, "EDIT", long_text, WS_CHILD | ES_MULTILINE, 0, 0, 90, 80, window, 0,
                          GetModuleHandleA(0), 0);
    long_text[LONG_NAME] = cut;
    if (box != 0) {
        DestroyWindow(box);
    }

    return box != 0;
}

/*
 * With the program holding all the memory there is, a box keeps the text it
 * has when a longer one finds no room, and none is made with a long name. So
 * too with room for the text and none for its undo: that room is given back,
 * and the program can take it again.
 */
static int check_short(void)
{
    void *box = make_box(MANY_ID);
    unsigned int most;
    int ok;

    set_long(box, 500);
    take_all(LARGE_BLOCK);
    take_all(MIDDLE_BLOCK);
    give_last();
    take_all(ROOM_BLOCK);
    most = blocks_len;
    ok = most > 1 && most < BLOCKS && !set_long(box, LONG_NAME) && holds_long(box, 500);

    give_last();
    ok = ok && !set_long(box, LONG_NAME) && holds_long(box, 500) && !made_with_long_name();
    take_all(ROOM_BLOCK);
    ok = ok && blocks_len == most;

    while (blocks_len != 0) {
        give_last();
    }
    ok = ok && set_long(box, LONG_NAME) && holds_long(box, LONG_NAME) && made_with_long_name();
    DestroyWindow(box);

    return ok;
}

/* Where the ink of a box's first line starts, and the pixel after its last. */
static void ink_of(void *box, long *first, long *end)
{
    void *dc = GetDC(box);
    int x;
    int y;

    *first = *end = -1;
    for (x = 0; x < ALIGN_WIDTH; x++) {
        for (y = 1; y < 16; y++) {
            if (GetPixel(dc, x, y) == 0) {
                *first = *first < 0 ? x : *first;
                *end = x + 1;
                break;
            }
        }
    }
    ReleaseDC(box, dc);
}

/* The caret's index after a press on the first line, @p x pixels into the client. */
static long pressed_at(void *box, long x)
{
    send(box, WM_LBUTTONDOWN, 1, (8L << 16) | x);
    send(box, WM_LBUTTONUP, 0, (8L << 16) | x);

    return send(box, EM_GETSEL, 0, 0) & 0xFFFF;
}

static long caret_x(void *box, long index)
{
    POINT point = {-1, -1};

    send(box, EM_SETSEL, index, index);
    GetCaretPos(&point);

    return point.x;
}

typedef struct
{
    unsigned long ex_style;
    unsigned long style;
    /* What comes before a line of two characters and before an empty one. */
    long two;
    long none;
} Alignment;

/*
 * Lines at the left, in the middle and on the right of the 88 pixels a box 90
 * wide has for them, 8 a character: what a line leaves free is halved, or all
 * of it but a pixel comes before it. The ink, the caret, which stays two
 * pixels inside, and a click all go by that. A box whose lines are not at the
 * left wraps and has no bar, though it asks for both.
 */
static int check_align(void)
{
    static const Alignment alignments[] = {{0, 0, 0, 0},
                                           {0, ES_CENTER, 36, 44},
                                           {0, ES_RIGHT, 71, 87},
                                           {WS_EX_RIGHT, 0, 71, 87},
                                           {WS_EX_RIGHT, ES_CENTER, 36, 44}};
    long left_first = 0;
    long left_end = 0;
    unsigned int index;
    int ok = 1;

    for (index = 0; index < sizeof(alignments) / sizeof(alignments[0]); index++) {
        const Alignment *at = &alignments[index];
        int left = at->two == 0;
        long start = 1 + at->two;
        long none = 1 + at->none;
        RECT client = {0, 0, 0, 0};
        long first;
        long end;
        void *box = CreateWindowExA(at->ex_style, "EDIT", "12\r\n\r\nabc",
                                    WS_CHILD | WS_VISIBLE | WS_HSCROLL | ES_MULTILINE |
                                        ES_AUTOHSCROLL | at->style,
                                    210, 10, ALIGN_WIDTH, ALIGN_HEIGHT, window, (void *) ALIGN_ID,
                                    GetModuleHandleA(0), 0);

        send(box, WM_SETFONT, (unsigned int) GetStockObject(SYSTEM_FIXED_FONT), 0);
        GetClientRect(box, &client);
        ok = ok && ((GetWindowLongA(box, GWL_STYLE) & WS_HSCROLL) != 0) == left &&
             client.right == ALIGN_WIDTH && client.bottom == ALIGN_HEIGHT - (left ? 16 : 0);

        UpdateWindow(box);
        ink_of(box, &first, &end);
        if (left) {
            left_first = first;
            left_end = end;
        }
        ok = ok && first > at->two && end <= start + 16 && first == left_first + at->two &&
             end == left_end + at->two;

        ok = ok && pressed_at(box, 2) == 0 && pressed_at(box, start + 4) == 0 &&
             pressed_at(box, start + 5) == 1 && pressed_at(box, start + 13) == 2;
        ok = ok && caret_x(box, 0) == start && caret_x(box, 1) == start + 8 &&
             caret_x(box, 4) == (none > ALIGN_WIDTH - 3 ? ALIGN_WIDTH - 3 : none);

        SetWindowTextA(box, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
        ok = ok && send(box, EM_GETLINECOUNT, 0, 0) == (left ? 1 : 3);
        /* Past the edge, behind the spaces a full line ends with, the caret stays in sight. */
        SetWindowTextA(box, "aaaaaaaaaaa      ");
        ok = ok && (left || caret_x(box, 17) == ALIGN_WIDTH - 3);
        DestroyWindow(box);
    }

    return ok;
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
        if (check_many()) {
            bits |= APP_MEMO_MANY;
        }
        if (check_room()) {
            bits |= APP_MEMO_ROOM;
        }
        if (check_copy()) {
            bits |= APP_MEMO_COPY;
        }
        if (check_align()) {
            bits |= APP_MEMO_ALIGN;
        }
        if (check_told()) {
            bits |= APP_MEMO_TOLD;
        }
        if (check_short()) {
            bits |= APP_MEMO_SHORT;
        }
    }
    DestroyWindow(window);
    /* What this one holds goes with the program (gui_released, space_destroyed). */
    SetWindowTextA(CreateWindowExA(0, "EDIT", "", WS_OVERLAPPEDWINDOW | ES_MULTILINE, 0, 0, 90, 80,
                                   0, 0, GetModuleHandleA(0), 0),
                   long_text);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
