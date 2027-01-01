/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Which waiting message of the mouse the filter of PeekMessageA and GetMessageA
 * lets through. What the mouse did becomes a client's message or the frame's
 * only where the window says the pointer is, so a program that looks without
 * taking, and then asks for just the kind it saw, has to be given it: one that
 * is told there is none looks again for ever.
 *
 * A line a question: the kinds asked for, in hexadecimal, of one window or of
 * any; whether the message is looked at or taken; what came, with its wParam
 * and its point; then what the windows heard meanwhile:
 *   Wh(250,113)  WM_NCHITTEST, the point
 *   Wc(2,200)    WM_SETCURSOR, the part of the window and the message
 *   Wm Wp        WM_MOUSEACTIVATE, WM_PARENTNOTIFY
 * W is the window, C its child, D a hidden one of C's, T a child of W's that
 * lets the pointer through.
 * Windows 95 prints the same lines.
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

#define IMPORTED __declspec(dllimport)
IMPORTED HANDLE __stdcall GetModuleHandleA(const char *name);
IMPORTED void __stdcall Sleep(DWORD milliseconds);
IMPORTED unsigned short __stdcall RegisterClassA(const WNDCLASSA *window_class);
IMPORTED HWND __stdcall CreateWindowExA(DWORD ex_style, const char *class_name, const char *text,
                                        DWORD style, int x, int y, int width, int height,
                                        HWND parent, HANDLE menu, HANDLE instance, void *data);
IMPORTED int __stdcall DestroyWindow(HWND window);
IMPORTED LONG __stdcall DefWindowProcA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove);
IMPORTED int __stdcall GetMessageA(MSG *message, HWND window, UINT first, UINT last);
IMPORTED LONG __stdcall DispatchMessageA(const MSG *message);
IMPORTED int __stdcall PostMessageA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall SetWindowPos(HWND window, HWND after, int x, int y, int width, int height,
                                    UINT flags);
IMPORTED int __stdcall InvalidateRect(HWND window, const RECT *rect, int erase);
IMPORTED HWND __stdcall SetFocus(HWND window);
IMPORTED UINT __stdcall SetTimer(HWND window, UINT id, UINT milliseconds, void *procedure);
IMPORTED int __stdcall KillTimer(HWND window, UINT id);
IMPORTED HWND __stdcall SetCapture(HWND window);
IMPORTED int __stdcall ReleaseCapture(void);
IMPORTED int __stdcall SetCursorPos(int x, int y);
IMPORTED void __stdcall mouse_event(DWORD flags, DWORD dx, DWORD dy, DWORD buttons, DWORD extra);
IMPORTED void __stdcall keybd_event(unsigned char key, unsigned char scan, DWORD flags,
                                    DWORD extra);

#define CS_DBLCLKS 0x0008U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define HTTRANSPARENT (-1)
#define PM_NOREMOVE 0U
#define PM_REMOVE 1U
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define KEYEVENTF_KEYUP 0x0002UL

#define WM_PAINT 0x000FU
#define WM_SETCURSOR 0x0020U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_NCHITTEST 0x0084U
#define WM_NCMOUSEMOVE 0x00A0U
#define WM_NCLBUTTONDOWN 0x00A1U
#define WM_NCLBUTTONUP 0x00A2U
#define WM_NCLBUTTONDBLCLK 0x00A3U
#define WM_NCMBUTTONDBLCLK 0x00A9U
#define WM_KEYFIRST 0x0100U
#define WM_KEYLAST 0x0108U
#define WM_TIMER 0x0113U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_MOUSELAST 0x0209U
#define WM_PARENTNOTIFY 0x0210U
#define WM_USER 0x0400U

static char line[512];
static unsigned int length;
static char heard[256];
static unsigned int heard_length;
static HWND window;
static HWND child;
static HWND deep;
static HWND through;

static void put(char *at, unsigned int size, unsigned int *used, const char *text)
{
    for (; *text != '\0' && *used < size - 1U; text++) {
        at[(*used)++] = *text;
    }
    at[*used] = '\0';
}

static void say(const char *text)
{
    put(line, sizeof(line), &length, text);
}

static void hear(const char *text)
{
    put(heard, sizeof(heard), &heard_length, text);
}

static const char *decimal(LONG value)
{
    static char digits[4][12];
    static unsigned int turn;
    char *at = digits[turn++ & 3U];

    if (value < 0) {
        at[0] = '-';
        app_dec((unsigned long) -value, at + 1);
    } else {
        app_dec((unsigned long) value, at);
    }

    return at;
}

static const char *hexadecimal(UINT value)
{
    static char digits[2][9];
    static unsigned int turn;
    char *at = digits[turn++ & 1U];

    app_hex8(value, at);
    while (*at == '0' && at[1] != '\0') {
        at++;
    }

    return at;
}

static const char *name_of(HWND which)
{
    return which == window    ? "W"
           : which == child   ? "C"
           : which == deep    ? "D"
           : which == through ? "T"
                              : "?";
}

static int low(LONG pair)
{
    return (short) (pair & 0xFFFF);
}

static int high(LONG pair)
{
    return (short) (pair >> 16 & 0xFFFF);
}

static LONG __stdcall procedure(HWND which, UINT message, UINT wparam, LONG lparam)
{
    switch (message) {
    case WM_NCHITTEST:
        hear(" ");
        hear(name_of(which));
        hear("h(");
        hear(decimal(low(lparam)));
        hear(",");
        hear(decimal(high(lparam)));
        hear(")");
        if (which == through) {
            return HTTRANSPARENT;
        }
        break;
    case WM_SETCURSOR:
        hear(" ");
        hear(name_of(which));
        hear("c(");
        hear(decimal(low(lparam)));
        hear(",");
        hear(hexadecimal((UINT) high(lparam)));
        hear(")");
        break;
    case WM_MOUSEACTIVATE:
    case WM_PARENTNOTIFY:
        hear(" ");
        hear(name_of(which));
        hear(message == WM_MOUSEACTIVATE ? "m" : "p");
        break;
    default:
        break;
    }

    return DefWindowProcA(which, message, wparam, lparam);
}

static void end_line(void)
{
    say("\n");
    (void) app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), line);
    length = 0;
}

static void scene(const char *what)
{
    say(what);
    end_line();
}

static void answer(const char *how, HWND of, UINT first, UINT last, int got, const MSG *message)
{
    say("  ");
    say(how);
    if (of != 0) {
        say(" ");
        say(name_of(of));
    }
    if (last != 0) {
        say(" ");
        say(hexadecimal(first));
        say("-");
        say(hexadecimal(last));
    }
    if (got) {
        say(": ");
        say(name_of(message->hwnd));
        say(" ");
        say(hexadecimal(message->message));
        say(" ");
        say(hexadecimal(message->wParam));
        if (message->message != WM_PAINT && message->message != WM_USER &&
            message->message != WM_TIMER &&
            (message->message < WM_KEYFIRST || message->message > WM_KEYLAST)) {
            say(" at ");
            say(decimal(low(message->lParam)));
            say(",");
            say(decimal(high(message->lParam)));
        }
    } else {
        say(": none");
    }
    say(" /");
    say(heard);
    end_line();
}

static void ask(const char *how, HWND of, UINT first, UINT last, UINT flags)
{
    MSG message;

    heard_length = 0;
    heard[0] = '\0';

    int got = PeekMessageA(&message, of, first, last, flags);

    answer(how, of, first, last, got, &message);
}

static void look(HWND of, UINT first, UINT last)
{
    ask("look", of, first, last, PM_NOREMOVE);
}

static void take(HWND of, UINT first, UINT last)
{
    ask("take", of, first, last, PM_REMOVE);
}

static void get(HWND of, UINT first, UINT last)
{
    MSG message;

    heard_length = 0;
    heard[0] = '\0';

    int got = GetMessageA(&message, of, first, last);

    answer("get", of, first, last, got, &message);
}

/*
 * Everything that waits is taken. Only a paint is given to its window: a press
 * on a frame would begin a loop of the system's.
 */
static void empty(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        if (message.message == WM_PAINT) {
            (void) DispatchMessageA(&message);
        }
    }
}

/* One move of the pointer waits afterwards, to this point, and nothing else. */
static void place(int x, int y)
{
    (void) SetCursorPos(120, 280);
    Sleep(20);
    empty();
    (void) SetCursorPos(x, y);
    Sleep(20);
}

static void button(DWORD what)
{
    mouse_event(what, 0, 0, 0, 0);
    Sleep(20);
}

static void key(unsigned char code, unsigned char scan)
{
    keybd_event(code, scan, 0, 0);
    keybd_event(code, scan, KEYEVENTF_KEYUP, 0);
    Sleep(20);
}

static void moves(void)
{
    scene("a move on the caption");
    place(250, 113);
    look(0, 0, 0);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    look(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, WM_MOUSEMOVE, WM_MOUSELAST);
    take(window, 1, WM_NCMOUSEMOVE - 1U);
    take(window, WM_NCLBUTTONDOWN, WM_NCMBUTTONDBLCLK);
    take(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    take(0, 0, 0);

    scene("a move in the client");
    place(150, 160);
    look(0, 0, 0);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    take(0, WM_NCMOUSEMOVE, WM_NCMBUTTONDBLCLK);
    take(window, WM_LBUTTONDOWN, WM_MOUSELAST);
    take(window, WM_MOUSEMOVE, WM_MOUSEMOVE);
    take(0, 0, 0);

    scene("a move on the caption, with the capture");
    place(250, 113);
    (void) SetCapture(window);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, 0, 0);
    (void) ReleaseCapture();

    scene("a move over a child");
    place(300, 168);
    look(0, 0, 0);
    look(window, WM_MOUSEMOVE, WM_MOUSELAST);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    look(child, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    take(child, WM_MOUSEMOVE, WM_MOUSEMOVE);
    take(0, 0, 0);

    scene("a move over a child that lets it through");
    place(300, 238);
    look(0, 0, 0);
    look(through, WM_MOUSEMOVE, WM_MOUSELAST);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, 0, 0);
}

static void buttons(void)
{
    scene("a press on the caption");
    place(230, 113);
    empty();
    button(MOUSEEVENTF_LEFTDOWN);
    look(0, 0, 0);
    look(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    look(window, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(window, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    button(MOUSEEVENTF_LEFTUP);
    take(window, WM_LBUTTONUP, WM_LBUTTONUP);
    take(window, WM_NCLBUTTONUP, WM_NCLBUTTONUP);
    take(0, 0, 0);

    scene("a second press there");
    button(MOUSEEVENTF_LEFTDOWN);
    look(0, 0, 0);
    look(window, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    look(window, WM_NCLBUTTONDBLCLK, WM_NCLBUTTONDBLCLK);
    take(window, WM_LBUTTONDBLCLK, WM_LBUTTONDBLCLK);
    take(window, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    take(window, WM_NCLBUTTONDBLCLK, WM_NCLBUTTONDBLCLK);
    take(0, 0, 0);
    button(MOUSEEVENTF_LEFTUP);
    take(0, 0, 0);

    scene("a press in the client");
    place(150, 200);
    empty();
    button(MOUSEEVENTF_LEFTDOWN);
    look(window, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    take(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    button(MOUSEEVENTF_LEFTUP);
    look(window, WM_LBUTTONUP, WM_LBUTTONUP);
    take(window, WM_LBUTTONUP, WM_LBUTTONUP);

    scene("a second press there");
    button(MOUSEEVENTF_LEFTDOWN);
    look(0, 0, 0);
    look(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    look(window, WM_LBUTTONDBLCLK, WM_LBUTTONDBLCLK);
    take(window, WM_NCLBUTTONDBLCLK, WM_NCLBUTTONDBLCLK);
    take(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    take(window, WM_LBUTTONDBLCLK, WM_LBUTTONDBLCLK);
    take(0, 0, 0);
    button(MOUSEEVENTF_LEFTUP);
    take(0, 0, 0);
}

static void presses_on_a_child(void)
{
    scene("a press over a child");
    place(300, 180);
    empty();
    button(MOUSEEVENTF_LEFTDOWN);
    look(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    look(child, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    look(through, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    take(window, WM_LBUTTONDOWN, WM_LBUTTONDOWN);
    button(MOUSEEVENTF_LEFTUP);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, 0, 0);

    scene("a message posted to the child");
    (void) PostMessageA(child, WM_USER, 3, 0);
    look(through, WM_USER, WM_USER);
    look(window, WM_USER, WM_USER);
    take(child, WM_USER, WM_USER);
    take(0, 0, 0);

    scene("a message posted to the child's child");
    (void) PostMessageA(deep, WM_USER, 4, 0);
    look(window, WM_USER, WM_USER);
    take(child, WM_USER, WM_USER);
    take(0, 0, 0);

    scene("a paint, a timer and a key of the child's");
    (void) InvalidateRect(child, 0, 0);
    look(through, WM_PAINT, WM_PAINT);
    look(window, WM_PAINT, WM_PAINT);
    empty();
    (void) SetTimer(child, 7, 10, 0);
    Sleep(50);
    look(through, WM_TIMER, WM_TIMER);
    look(window, WM_TIMER, WM_TIMER);
    (void) KillTimer(child, 7);
    empty();
    (void) SetFocus(child);
    key(0x41, 0x1E);
    look(through, WM_KEYFIRST, WM_KEYLAST);
    take(window, WM_KEYFIRST, WM_KEYLAST);
    take(0, 0, 0);
    (void) SetFocus(window);
}

/* What a question refused, and the same asked again with the window somewhere else. */
static void moved(void)
{
    scene("refused on the caption, then the window goes up");
    place(250, 113);
    take(window, WM_MOUSEMOVE, WM_MOUSELAST);
    (void) SetWindowPos(window, 0, 100, 60, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    look(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    look(0, 0, 0);
    take(0, 0, 0);
    take(0, 0, 0);

    scene("refused in the client, then the window comes down");
    (void) SetCursorPos(120, 240);
    Sleep(20);
    empty();
    (void) SetCursorPos(250, 113);
    Sleep(20);
    take(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    (void) SetWindowPos(window, 0, 100, 100, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    look(window, WM_MOUSEMOVE, WM_MOUSELAST);
    look(0, 0, 0);
    take(0, 0, 0);
    take(0, 0, 0);
}

static void behind(void)
{
    scene("a key behind a move on the caption");
    place(250, 113);
    key(0x41, 0x1E);
    look(0, WM_KEYFIRST, WM_KEYLAST);
    look(0, WM_KEYFIRST, WM_MOUSELAST);
    take(0, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, WM_KEYFIRST, WM_MOUSELAST);
    take(0, 0, 0);
    take(0, 0, 0);
    take(0, 0, 0);

    scene("a press behind a move, both on the caption");
    place(270, 113);
    button(MOUSEEVENTF_LEFTDOWN);
    look(0, 0, 0);
    take(0, WM_NCLBUTTONDOWN, WM_NCLBUTTONDOWN);
    take(0, 0, 0);
    take(0, 0, 0);
    button(MOUSEEVENTF_LEFTUP);
    take(0, 0, 0);

    scene("a move in the client behind a click on the caption");
    place(290, 113);
    empty();
    button(MOUSEEVENTF_LEFTDOWN);
    button(MOUSEEVENTF_LEFTUP);
    (void) SetCursorPos(150, 160);
    Sleep(20);
    look(0, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, 0, 0);
    take(0, 0, 0);
    take(0, 0, 0);

    scene("a posted message and a move on the caption");
    place(250, 113);
    (void) PostMessageA(window, WM_USER, 1, 2);
    look(0, WM_MOUSEMOVE, WM_USER);
    take(0, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, WM_MOUSEMOVE, WM_USER);
    take(0, WM_MOUSEMOVE, WM_USER);
    take(0, 0, 0);

    scene("a paint and a move on the caption");
    place(250, 113);
    (void) InvalidateRect(window, 0, 0);
    look(0, 1, WM_NCMOUSEMOVE - 1U);
    look(0, WM_MOUSEMOVE, WM_MOUSELAST);
    look(0, 1, WM_NCMOUSEMOVE);
    take(0, 0, 0);
    take(0, 0, 0);
    empty();
}

/* Last, as one that is not given what waits waits for ever. */
static void waits(void)
{
    scene("GetMessageA");
    place(250, 113);
    get(window, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE);
    place(150, 160);
    get(window, WM_MOUSEMOVE, WM_MOUSELAST);
    take(0, 0, 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (HANDLE) 6;
    window_class.lpszClassName = "Filter";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "Filter", "Filter", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 300,
                             200, 0, 0, window_class.hInstance, 0);
    child = CreateWindowExA(0, "Filter", "", WS_CHILD | WS_VISIBLE, 150, 20, 100, 50, window, 0,
                            window_class.hInstance, 0);
    deep = CreateWindowExA(0, "Filter", "", WS_CHILD, 0, 0, 10, 10, child, 0,
                           window_class.hInstance, 0);
    through = CreateWindowExA(0, "Filter", "", WS_CHILD | WS_VISIBLE, 150, 90, 100, 50, window, 0,
                              window_class.hInstance, 0);
    Sleep(50);

    moves();
    buttons();
    presses_on_a_child();
    moved();
    behind();
    waits();

    (void) DestroyWindow(window);
    empty();
    ExitProcess(0);
}
