/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SetWindowPos behind a named window, first for four children that overlap,
 * then for top-level windows, one with a window of its own and one always on
 * top: the order that comes of it, and what each window hears, the paints that
 * are left after a "/". Then a window that is no longer always on top and is to
 * be active, alone and with another in a deferral, over one that stays so. Last
 * the same for a window with one of its own, and all the ways to put either
 * somewhere without the other. Windows 95 prints the same lines, five of them
 * with another end.
 *
 *   a<(c,13)   WM_WINDOWPOSCHANGING, behind c, the flags in hexadecimal
 *   a>(c,1813) WM_WINDOWPOSCHANGED
 *   aN1, aNr   WM_NCPAINT, the whole frame or a region of it
 *   aE aP      WM_ERASEBKGND, WM_PAINT
 *   aK         WM_CHILDACTIVATE
 *   aC aM aS   WM_NCCALCSIZE, WM_MOVE, WM_SIZE
 *   aW1 aA1 aT1 aF+ aF-   WM_SHOWWINDOW, WM_ACTIVATE, WM_NCACTIVATE, the focus
 *
 * In an order "*" follows a window always on top, "-" comes before a hidden one.
 */

#include "app_support.h"

typedef void *HANDLE;
typedef HANDLE HWND;
typedef unsigned int UINT;
typedef unsigned long DWORD;
typedef long LONG;

typedef struct
{
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef struct
{
    UINT style;
    LONG(__stdcall *lpfnWndProc)(HWND, UINT, UINT, LONG);
    int cbClsExtra;
    int cbWndExtra;
    HANDLE hInstance;
    HANDLE hIcon;
    HANDLE hCursor;
    HANDLE hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    HWND hwnd;
    UINT message;
    UINT wParam;
    LONG lParam;
    DWORD time;
    LONG x;
    LONG y;
} MSG;

typedef struct
{
    HANDLE hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

typedef struct
{
    HWND hwnd;
    HWND hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    UINT flags;
} WINDOWPOS;

#define IMPORTED __declspec(dllimport)
IMPORTED void __stdcall ExitProcess(UINT code);
IMPORTED HANDLE __stdcall GetStdHandle(DWORD which);
IMPORTED int __stdcall WriteFile(HANDLE file, const void *bytes, DWORD count, DWORD *written,
                                 void *overlapped);
IMPORTED HANDLE __stdcall GetModuleHandleA(const char *name);
IMPORTED DWORD __stdcall GetLastError(void);
IMPORTED void __stdcall SetLastError(DWORD error);
IMPORTED unsigned short __stdcall RegisterClassA(const WNDCLASSA *window_class);
IMPORTED HWND __stdcall CreateWindowExA(DWORD ex_style, const char *class_name, const char *text,
                                        DWORD style, int x, int y, int width, int height,
                                        HWND parent, HANDLE menu, HANDLE instance, void *data);
IMPORTED int __stdcall DestroyWindow(HWND window);
IMPORTED int __stdcall ShowWindow(HWND window, int command);
IMPORTED LONG __stdcall DefWindowProcA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove);
IMPORTED LONG __stdcall DispatchMessageA(const MSG *message);
IMPORTED int __stdcall SetWindowPos(HWND window, HWND after, int x, int y, int width, int height,
                                    UINT flags);
IMPORTED HANDLE __stdcall BeginDeferWindowPos(int count);
IMPORTED HANDLE __stdcall DeferWindowPos(HANDLE batch, HWND window, HWND after, int x, int y,
                                         int width, int height, UINT flags);
IMPORTED int __stdcall EndDeferWindowPos(HANDLE batch);
IMPORTED HWND __stdcall GetWindow(HWND window, UINT which);
IMPORTED HWND __stdcall GetTopWindow(HWND parent);
IMPORTED LONG __stdcall GetWindowLongA(HWND window, int index);
IMPORTED HANDLE __stdcall BeginPaint(HWND window, PAINTSTRUCT *paint);
IMPORTED int __stdcall EndPaint(HWND window, const PAINTSTRUCT *paint);

#define WS_OVERLAPPED_WINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_POPUP_CAPTION 0x80C00000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_BORDER 0x00800000UL
#define WS_EX_TOPMOST 0x00000008UL
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GW_HWNDNEXT 2U
#define GW_OWNER 4U
#define SW_HIDE 0
#define SW_SHOWNA 8

#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_NOOWNERZORDER 0x0200U
#define SWP_HIDEWINDOW 0x0080U
#define SWP_NOCOPYBITS 0x0100U
#define ORDER_ACTIVE (SWP_NOSIZE | SWP_NOMOVE)
#define ORDER_ALONE (ORDER_ACTIVE | SWP_NOACTIVATE)
/* The window and none of its family. */
#define APART (ORDER_ALONE | SWP_NOOWNERZORDER)
#define HWND_TOP ((HWND) 0)
#define HWND_BOTTOM ((HWND) 1)
#define HWND_TOPMOST ((HWND) (-1L))
#define HWND_NOTOPMOST ((HWND) (-2L))

#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_SHOWWINDOW 0x0018U
#define WM_CHILDACTIVATE 0x0022U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCALCSIZE 0x0083U
#define WM_NCPAINT 0x0085U
#define WM_NCACTIVATE 0x0086U

/*
 * Ours, by letter. a to d are p's children, which clips them, e to g are q's, which does not, and x
 * another of q's; the rest are top-level ones: o and n are t's own, k is o's, m begins on top of all.
 * In the last part n is nobody's, and always on top too.
 * y is the lowest of those that are always on top, and z of all, where Explorer's own would be.
 */
#define WINDOWS 20
static const char letters[WINDOWS + 1] = "abcdefgxpqstuvomnkyz";
static HWND windows[WINDOWS];

static char line[128];
static unsigned int line_length;
static char heard[600];
static unsigned int heard_length;
static int listening;

/* More windows than a page has room for placements of, made for u as n is drawn. */
#define MANY 40
static HWND many[MANY];
static int makes_many;

static void put(char c)
{
    if (line_length < sizeof(line)) {
        line[line_length++] = c;
    }
}

static void say(const char *text)
{
    while (*text != '\0') {
        put(*text++);
    }
}

static void end_line(void)
{
    DWORD written;

    put('\r');
    put('\n');
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, line_length, &written, 0);
    line_length = 0;
}

static void hear(const char *text)
{
    while (*text != '\0' && heard_length < sizeof(heard) - 1) {
        heard[heard_length++] = *text++;
    }
}

static void hear_hex(DWORD value)
{
    char digits[9];
    unsigned int first = 0;

    app_hex8(value, digits);
    while (first < 7 && digits[first] == '0') {
        first++;
    }
    hear(&digits[first]);
}

static char letter_of(HWND window)
{
    unsigned int index;

    for (index = 0; index < WINDOWS; index++) {
        if (windows[index] == window && window != 0) {
            return letters[index];
        }
    }

    return '?';
}

static HWND window_of(char letter)
{
    unsigned int index;

    for (index = 0; index < WINDOWS; index++) {
        if (letters[index] == letter) {
            return windows[index];
        }
    }

    return 0;
}

static void hear_name(HWND window, const char *what)
{
    char name[2] = {letter_of(window), '\0'};

    hear(heard_length != 0 ? " " : "");
    hear(name);
    hear(what);
}

static void hear_position(HWND window, const char *what, const WINDOWPOS *position)
{
    char name[2] = {letter_of(position->hwndInsertAfter), '\0'};

    hear_name(window, what);
    if (position->hwndInsertAfter == HWND_TOP) {
        hear("top");
    } else if (position->hwndInsertAfter == HWND_BOTTOM) {
        hear("bottom");
    } else if (position->hwndInsertAfter == HWND_TOPMOST) {
        hear("topmost");
    } else if (position->hwndInsertAfter == HWND_NOTOPMOST) {
        hear("notopmost");
    } else {
        hear(name);
    }
    hear(",");
    hear_hex(position->flags);
    hear(")");
}

static void listen(HWND window, UINT message, UINT wparam, LONG lparam)
{
    switch (message) {
    case WM_WINDOWPOSCHANGING:
        hear_position(window, "<(", (const WINDOWPOS *) lparam);
        break;
    case WM_WINDOWPOSCHANGED:
        hear_position(window, ">(", (const WINDOWPOS *) lparam);
        break;
    case WM_NCPAINT:
        hear_name(window, wparam == 1 ? "N1" : "Nr");
        break;
    case WM_ERASEBKGND:
        hear_name(window, "E");
        break;
    case WM_PAINT:
        hear_name(window, "P");
        break;
    case WM_CHILDACTIVATE:
        hear_name(window, "K");
        break;
    case WM_NCCALCSIZE:
        hear_name(window, "C");
        break;
    case WM_MOVE:
        hear_name(window, "M");
        break;
    case WM_SIZE:
        hear_name(window, "S");
        break;
    case WM_SHOWWINDOW:
        hear_name(window, wparam != 0 ? "W1" : "W0");
        break;
    case WM_ACTIVATE:
        hear_name(window, (wparam & 0xFFFFU) != 0 ? "A1" : "A0");
        break;
    case WM_NCACTIVATE:
        hear_name(window, wparam != 0 ? "T1" : "T0");
        break;
    case WM_SETFOCUS:
        hear_name(window, "F+");
        break;
    case WM_KILLFOCUS:
        hear_name(window, "F-");
        break;
    default:
        break;
    }
}

static void make_many(void)
{
    unsigned int index;

    makes_many = 0;
    listening = 0;
    for (index = 0; index < MANY; index++) {
        many[index] = CreateWindowExA(0, "PlaceBehind", "", WS_POPUP, 0, 0, 9, 9, window_of('u'), 0,
                                      GetModuleHandleA(0), 0);
    }
    listening = 1;
}

static LONG __stdcall procedure(HWND window, UINT message, UINT wparam, LONG lparam)
{
    if (listening) {
        listen(window, message, wparam, lparam);
    }
    if (makes_many && message == WM_ERASEBKGND && window == window_of('n')) {
        make_many();
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, 1)) {
        DispatchMessageA(&message);
    }
}

/* Ours among the children of @p parent, or the top-level ones, from the top. */
static void say_order(HWND parent)
{
    HWND window;

    say(" order");
    for (window = GetTopWindow(parent); window != 0; window = GetWindow(window, GW_HWNDNEXT)) {
        char letter = letter_of(window);

        if (letter == '?' || letter == 'p' || letter == 'q' || letter == 'y' || letter == 'z') {
            continue;
        }
        put(' ');
        if ((GetWindowLongA(window, GWL_STYLE) & WS_VISIBLE) == 0) {
            put('-');
        }
        put(letter);
        if ((GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0) {
            put('*');
        }
    }
}

static void begin(void)
{
    pump();
    heard_length = 0;
    listening = 1;
    SetLastError(0);
}

/* What came of a call that answered @p answer, then what was heard, in lines of 100. */
static void finish(const char *name, HWND parent, int answer)
{
    DWORD error = GetLastError();
    char number[11];
    unsigned int at = 0;

    hear(" /");
    pump();
    listening = 0;
    say(name);
    say(answer != 0 ? ": 1" : ": 0");
    if (error != 0) {
        say(" error ");
        app_dec(error, number);
        say(number);
    }
    say_order(parent);
    end_line();
    while (at < heard_length) {
        unsigned int end = at + 100 < heard_length ? at + 100 : heard_length;

        while (end < heard_length && heard[end] != ' ') {
            end--;
        }
        say("  ");
        while (at < end) {
            put(heard[at++]);
        }
        end_line();
        while (at < heard_length && heard[at] == ' ') {
            at++;
        }
    }
}

static void place(const char *name, char window, HWND after, int x, int y, int width, int height,
                  UINT flags)
{
    HWND placed = window_of(window);
    HWND parent = window <= 'd' ? window_of('p') : window <= 'g' ? window_of('q') : 0;
    int answer;

    begin();
    answer = SetWindowPos(placed, after, x, y, width, height, flags);
    finish(name, parent, answer);
}

static void behind(const char *name, char window, char after, UINT flags)
{
    place(name, window, window_of(after), 0, 0, 0, 0, ORDER_ALONE | flags);
}

/* The windows named put on top one by one from the last, unheard. */
static void arrange(const char *order)
{
    unsigned int index = app_strlen(order);

    while (index-- > 0) {
        SetWindowPos(window_of(order[index]), HWND_TOP, 0, 0, 0, 0, ORDER_ALONE);
    }
    pump();
}

static void deferred(const char *name, const char *order, HWND parent)
{
    HANDLE batch;
    HWND after = HWND_TOP;
    unsigned int index;
    int answer;

    begin();
    batch = BeginDeferWindowPos((int) app_strlen(order));
    for (index = 0; order[index] != '\0'; index++) {
        batch = DeferWindowPos(batch, window_of(order[index]), after, 0, 0, 0, 0, ORDER_ALONE);
        after = window_of(order[index]);
    }
    answer = EndDeferWindowPos(batch);
    finish(name, parent, answer);
}

static void make(char letter, DWORD ex_style, DWORD style, int x, int y, int width, int height,
                 HWND parent)
{
    unsigned int index = 0;
    char text[2] = {letter, '\0'};

    while (letters[index] != letter) {
        index++;
    }
    windows[index] = CreateWindowExA(ex_style, "PlaceBehind", text, style | WS_CLIPSIBLINGS, x, y,
                                     width, height, parent, 0, GetModuleHandleA(0), 0);
}

static void children(void)
{
    HWND gone;

    make('p', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 60, 40, 320, 260, 0);
    make('q', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 400, 40, 160, 120, 0);
    make('x', 0, WS_CHILD | WS_VISIBLE, 5, 5, 50, 50, window_of('q'));
    make('d', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 80, 80, 100, 60, window_of('p'));
    make('c', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 55, 55, 100, 60, window_of('p'));
    make('b', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 30, 30, 100, 60, window_of('p'));
    make('a', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 5, 5, 100, 60, window_of('p'));
    arrange("abcd");

    behind("a behind c", 'a', 'c', 0);
    behind("a behind c again", 'a', 'c', 0);
    behind("d behind b", 'd', 'b', 0);
    behind("a behind the last", 'a', 'c', 0);
    behind("b behind itself", 'b', 'b', 0);
    behind("b behind a top-level window", 'b', 'q', 0);
    behind("b behind another's child", 'b', 'x', 0);
    gone = CreateWindowExA(0, "PlaceBehind", "", WS_CHILD, 0, 0, 9, 9, window_of('p'), 0,
                           GetModuleHandleA(0), 0);
    DestroyWindow(gone);
    place("b behind one that is gone", 'b', gone, 0, 0, 0, 0, ORDER_ALONE);

    place("b moved, behind itself", 'b', window_of('b'), 35, 30, 100, 60, SWP_NOACTIVATE);
    place("b moved, behind another's child", 'b', window_of('x'), 30, 30, 100, 60, SWP_NOACTIVATE);
    place("b moved, to the topmost", 'b', HWND_TOPMOST, 35, 30, 100, 60, SWP_NOACTIVATE);
    place("b moved, behind one that is gone", 'b', gone, 30, 30, 100, 60, SWP_NOACTIVATE);
    place("b hidden, behind itself", 'b', window_of('b'), 0, 0, 0, 0,
          ORDER_ALONE | SWP_HIDEWINDOW);
    place("b back", 'b', HWND_TOP, 30, 30, 100, 60, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    arrange("abcd");
    place("a moved behind c", 'a', window_of('c'), 40, 8, 90, 70, SWP_NOACTIVATE);
    place("a back", 'a', HWND_TOP, 5, 5, 100, 60, SWP_NOACTIVATE);
    place("a behind c, to be active", 'a', window_of('c'), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    arrange("abcd");
    ShowWindow(window_of('b'), SW_HIDE);
    behind("b, hidden, behind d", 'b', 'd', 0);
    behind("b shown behind a", 'b', 'a', SWP_SHOWWINDOW);
    behind("b hidden behind c", 'b', 'c', SWP_HIDEWINDOW);
    ShowWindow(window_of('b'), SW_SHOWNA);
    arrange("abcd");
    place("a moved to the bottom", 'a', HWND_BOTTOM, 40, 8, 100, 60, SWP_NOACTIVATE);
    place("a to the topmost", 'a', HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    place("a from the topmost", 'a', HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    deferred("d c b a at once", "dcba", window_of('p'));
    deferred("d c b a again", "dcba", window_of('p'));
    behind("d behind a, its picture not kept", 'd', 'a', SWP_NOCOPYBITS);
    behind("d behind a again, not kept", 'd', 'a', SWP_NOCOPYBITS);
    DestroyWindow(window_of('p'));

    make('g', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 50, 50, 80, 40, window_of('q'));
    make('f', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 30, 30, 80, 40, window_of('q'));
    make('e', 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 80, 40, window_of('q'));
    pump();
    behind("e behind x", 'e', 'x', 0);
    behind("e behind g", 'e', 'g', 0);
    behind("g behind x", 'g', 'x', 0);
    place("f moved behind e", 'f', window_of('e'), 40, 20, 80, 40, SWP_NOACTIVATE);
    place("e to the bottom", 'e', HWND_BOTTOM, 0, 0, 0, 0, ORDER_ALONE);
}

static void top_level(void)
{
    HWND lowest = 0;
    HWND window;

    make('y', WS_EX_TOPMOST, WS_POPUP | WS_VISIBLE, -50, -50, 20, 20, 0);
    make('z', 0, WS_POPUP | WS_VISIBLE, -50, -50, 20, 20, 0);
    for (window = GetTopWindow(0); window != 0; window = GetWindow(window, GW_HWNDNEXT)) {
        if ((GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0) {
            lowest = window;
        }
    }
    SetWindowPos(window_of('y'), lowest, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('z'), HWND_BOTTOM, 0, 0, 0, 0, ORDER_ALONE);
    make('v', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 150, 130, 200, 130, 0);
    make('u', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 120, 100, 200, 130, 0);
    make('t', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 90, 70, 200, 130, 0);
    make('o', 0, WS_POPUP_CAPTION | WS_VISIBLE, 200, 90, 160, 80, window_of('t'));
    make('s', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 60, 40, 200, 130, 0);
    make('m', WS_EX_TOPMOST, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 180, 60, 120, 90, 0);
    pump();

    behind("s behind u", 's', 'u', 0);
    behind("s behind u again", 's', 'u', 0);
    behind("v behind o", 'v', 'o', 0);
    behind("t behind s, with o", 't', 's', 0);
    behind("o behind t, its owner", 'o', 't', 0);
    behind("o behind v", 'o', 'v', 0);
    behind("s behind itself", 's', 's', 0);
    behind("s behind a child", 's', 'x', 0);
    behind("s behind m, on top", 's', 'm', 0);
    behind("s behind u", 's', 'u', 0);
    behind("m behind u", 'm', 'u', 0);
    place("m to the topmost", 'm', HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    place("m from the topmost", 'm', HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    place("t to the topmost", 't', HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    behind("t behind u, with o", 't', 'u', 0);
    arrange("stuvm");
    place("s behind u, to be active", 's', window_of('u'), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    place("v behind u, to be active", 'v', window_of('u'), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    place("s moved behind v", 's', window_of('v'), 70, 50, 180, 120, SWP_NOACTIVATE);
    place("s moved behind u", 's', window_of('u'), 60, 40, 180, 120, SWP_NOACTIVATE);
    place("s moved behind v", 's', window_of('v'), 70, 50, 200, 130, SWP_NOACTIVATE);
    ShowWindow(window_of('s'), SW_HIDE);
    behind("s shown behind u", 's', 'u', SWP_SHOWWINDOW);
    behind("s hidden behind v", 's', 'v', SWP_HIDEWINDOW);
    ShowWindow(window_of('s'), SW_SHOWNA);
    arrange("stuvm");
    place("s moved to the bottom", 's', HWND_BOTTOM, 60, 40, 200, 130, SWP_NOACTIVATE);
    deferred("v u t s at once", "vuts", 0);
    deferred("v u t s again", "vuts", 0);

    /* t with three of its own, one of them the first one's. */
    make('n', 0, WS_POPUP_CAPTION | WS_VISIBLE, 210, 120, 160, 80, window_of('t'));
    make('k', 0, WS_POPUP_CAPTION | WS_VISIBLE, 220, 150, 160, 80, window_of('o'));
    arrange("stuvm");
    place("t to the top, with three", 't', HWND_TOP, 0, 0, 0, 0, ORDER_ALONE);
    behind("t behind u, with three", 't', 'u', 0);
    behind("o behind v", 'o', 'v', 0);
    behind("n behind s", 'n', 's', 0);
    behind("k behind m", 'k', 'm', 0);
    behind("t behind k", 't', 'k', 0);
    behind("t behind o", 't', 'o', 0);
    behind("t alone behind s", 't', 's', SWP_NOOWNERZORDER);
    behind("o alone behind v", 'o', 'v', SWP_NOOWNERZORDER);
    behind("s behind n", 's', 'n', 0);
    place("k to the top", 'k', HWND_TOP, 0, 0, 0, 0, ORDER_ALONE);
    place("n to the bottom", 'n', HWND_BOTTOM, 0, 0, 0, 0, ORDER_ALONE);
    place("n to the bottom again", 'n', HWND_BOTTOM, 0, 0, 0, 0, ORDER_ALONE);
    place("n to the top", 'n', HWND_TOP, 0, 0, 0, 0, ORDER_ALONE);
    place("k to the topmost", 'k', HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    behind("n behind u", 'n', 'u', 0);
    place("s moved, behind itself", 's', window_of('s'), 70, 40, 200, 130, SWP_NOACTIVATE);
    place("s moved, behind a child", 's', window_of('x'), 60, 40, 200, 130, SWP_NOACTIVATE);
}

/* A placement for m that takes it from the topmost, and one for u behind v, in a deferral. */
static void both(const char *name, UINT flags, int m_first)
{
    HANDLE batch;
    int step;
    int answer;

    begin();
    batch = BeginDeferWindowPos(2);
    for (step = 0; step < 2; step++) {
        int is_m = step == (m_first ? 0 : 1);

        batch = DeferWindowPos(batch, window_of(is_m ? 'm' : 'u'),
                               is_m ? HWND_NOTOPMOST : window_of('v'), 0, 0, 0, 0,
                               is_m ? SWP_NOMOVE | SWP_NOSIZE | flags : ORDER_ALONE);
    }
    answer = EndDeferWindowPos(batch);
    finish(name, 0, answer);
}

/* m over n, both always on top, and s active under them, over the others. */
static void both_on_top(void)
{
    SetWindowPos(window_of('n'), HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('m'), HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    arrange("stuv");
    SetWindowPos(window_of('s'), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    pump();
}

static void from_the_topmost(void)
{
    unsigned int index;
    unsigned int there = 0;

    DestroyWindow(window_of('m'));
    DestroyWindow(window_of('t'));
    make('t', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 90, 70, 200, 130, 0);
    make('n', WS_EX_TOPMOST, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 200, 90, 160, 80, 0);
    make('m', WS_EX_TOPMOST, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 180, 60, 120, 90, 0);
    pump();

    both_on_top();
    place("m from the topmost, over n", 'm', HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    both_on_top();
    place("m from the topmost, to be active", 'm', HWND_NOTOPMOST, 0, 0, 0, 0,
          SWP_NOMOVE | SWP_NOSIZE);
    both_on_top();
    both("m so, and u behind v", 0, 1);
    both_on_top();
    both("u behind v, and m so", 0, 0);
    both_on_top();
    both("m from the topmost, and u behind v", SWP_NOACTIVATE, 1);
    both_on_top();
    makes_many = 1;
    both("m so, and u behind v, as n makes u forty", 0, 1);
    for (index = 0; index < MANY; index++) {
        there += many[index] != 0 && GetWindow(many[index], GW_OWNER) == window_of('u');
    }
    say(there == MANY ? "u has its forty" : "u has fewer");
    end_line();
}

/* t and its o always on top, over s, which is active, and the others. */
static void family_on_top(void)
{
    SetWindowPos(window_of('t'), HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('m'), HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('t'), HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    arrange("suvm");
    SetWindowPos(window_of('s'), HWND_TOP, 0, 0, 0, 0, ORDER_ACTIVE);
    pump();
}

/* t and o among the others, under s, which is active, and u; m always on top, or not. */
static void family_among_others(int m_on_top)
{
    SetWindowPos(window_of('m'), HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('o'), HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    SetWindowPos(window_of('t'), HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    arrange("utvsm");
    if (m_on_top) {
        SetWindowPos(window_of('m'), HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    }
    SetWindowPos(window_of('s'), HWND_TOP, 0, 0, 0, 0, ORDER_ACTIVE);
    pump();
}

static void with_a_family(void)
{
    static const char ones[] = "mntsuv";
    unsigned int index;

    for (index = 0; ones[index] != '\0'; index++) {
        DestroyWindow(window_of(ones[index]));
    }
    make('v', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 150, 130, 200, 130, 0);
    make('u', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 120, 100, 200, 130, 0);
    make('t', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 90, 70, 200, 130, 0);
    make('o', 0, WS_POPUP_CAPTION | WS_VISIBLE, 200, 90, 160, 80, window_of('t'));
    make('s', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 60, 40, 200, 130, 0);
    make('m', 0, WS_OVERLAPPED_WINDOW | WS_VISIBLE, 180, 60, 120, 90, 0);
    pump();

    family_on_top();
    place("t from the topmost with o, to be active", 't', HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ACTIVE);
    family_on_top();
    place("o from the topmost with t, to be active", 'o', HWND_NOTOPMOST, 0, 0, 0, 0, ORDER_ACTIVE);
    family_on_top();
    place("t moved from the topmost with o, to be active", 't', HWND_NOTOPMOST, 95, 75, 200, 130, 0);
}

/* Each of several goes behind the one before it as t is made active, too. */
static void with_three(void)
{
    make('n', 0, WS_POPUP_CAPTION | WS_VISIBLE, 210, 120, 160, 80, window_of('t'));
    make('k', 0, WS_POPUP_CAPTION | WS_VISIBLE, 220, 150, 160, 80, window_of('o'));
    family_on_top();
    place("t from the topmost with three, to be active", 't', HWND_NOTOPMOST, 0, 0, 0, 0,
          ORDER_ACTIVE);
    DestroyWindow(window_of('k'));
    DestroyWindow(window_of('n'));
    pump();
}

static void without_the_family(void)
{
    HANDLE batch;

    family_on_top();
    place("t alone from the topmost", 't', HWND_NOTOPMOST, 0, 0, 0, 0, APART);
    family_on_top();
    place("o alone from the topmost", 'o', HWND_NOTOPMOST, 0, 0, 0, 0, APART);
    family_on_top();
    place("t alone from the topmost, to be active", 't', HWND_NOTOPMOST, 0, 0, 0, 0,
          ORDER_ACTIVE | SWP_NOOWNERZORDER);
    family_on_top();
    SetWindowPos(window_of('t'), HWND_TOP, 0, 0, 0, 0, ORDER_ACTIVE);
    pump();
    place("t alone from the topmost, active already", 't', HWND_NOTOPMOST, 0, 0, 0, 0,
          ORDER_ACTIVE | SWP_NOOWNERZORDER);
    family_on_top();
    place("t moved alone from the topmost", 't', HWND_NOTOPMOST, 95, 75, 200, 130,
          SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    family_on_top();
    behind("t alone behind u, from the topmost", 't', 'u', SWP_NOOWNERZORDER);
    family_on_top();
    place("t alone to the bottom, from the topmost", 't', HWND_BOTTOM, 0, 0, 0, 0, APART);
    family_on_top();
    SetWindowPos(window_of('m'), HWND_TOPMOST, 0, 0, 0, 0, ORDER_ALONE);
    pump();
    place("m alone from the topmost", 'm', HWND_NOTOPMOST, 0, 0, 0, 0, APART);

    family_among_others(0);
    place("t alone to the topmost", 't', HWND_TOPMOST, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("t alone to the topmost, to be active", 't', HWND_TOPMOST, 0, 0, 0, 0,
          ORDER_ACTIVE | SWP_NOOWNERZORDER);
    family_among_others(0);
    place("o alone to the topmost", 'o', HWND_TOPMOST, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("t alone to the top", 't', HWND_TOP, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("o alone to the top", 'o', HWND_TOP, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("t alone to the bottom", 't', HWND_BOTTOM, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("o alone to the bottom", 'o', HWND_BOTTOM, 0, 0, 0, 0, APART);
    family_among_others(0);
    place("t alone from the topmost, where it is not", 't', HWND_NOTOPMOST, 0, 0, 0, 0, APART);
    family_among_others(1);
    behind("t alone behind m, always on top", 't', 'm', SWP_NOOWNERZORDER);
    family_among_others(1);
    behind("o alone behind m, always on top", 'o', 'm', SWP_NOOWNERZORDER);

    family_among_others(0);
    begin();
    batch = BeginDeferWindowPos(2);
    batch = DeferWindowPos(batch, window_of('u'), window_of('v'), 0, 0, 0, 0, ORDER_ALONE);
    batch = DeferWindowPos(batch, window_of('t'), HWND_TOPMOST, 0, 0, 0, 0, APART);
    finish("u behind v, and t alone to the topmost, at once", 0, EndDeferWindowPos(batch));
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};

    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (HANDLE) 16;
    window_class.lpszClassName = "PlaceBehind";
    RegisterClassA(&window_class);
    children();
    top_level();
    from_the_topmost();
    with_a_family();
    with_three();
    without_the_family();
    say("end");
    end_line();
    ExitProcess(0);
}
