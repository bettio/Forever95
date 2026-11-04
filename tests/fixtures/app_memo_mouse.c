/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The memo mouse program: a multi-line EDIT worked with mouse_event through
 * a message loop of its own, aiming at its cells as Q22MEMO aimed at Windows
 * 95's: clicks, drags, a Shift+click and double clicks. Then double clicks
 * themselves: a third press, a late one and a distant one are presses; a
 * push button clicked twice quickly is clicked twice; a double click on the
 * caption maximizes the window and another restores it. The parent counts
 * how often the box asks for its colours, and the loop counts the box's
 * presses and double clicks. One bit per part that ended as Windows 95's
 * did, with the app_checks signature (ADR-029).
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

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_MAXIMIZE 0x01000000UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOVSCROLL 0x0040UL
#define ES_AUTOHSCROLL 0x0080UL
#define ES_NOHIDESEL 0x0100UL
#define BS_PUSHBUTTON 0x00000000UL
#define SW_SHOW 5
#define SW_RESTORE 9
#define WM_SYSCOMMAND 0x0112U
#define SC_MAXIMIZE 0xF030U
#define COLOR_WINDOW 5
#define GWL_STYLE (-16)

#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define WM_CTLCOLOREDIT 0x0133U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_LBUTTONDBLCLK 0x0203U
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define BN_CLICKED 0U

#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_SHIFT 0x10

#define EDIT_ID 15
#define BUTTON_ID 16
#define PUMP_TIMER 7U
#define PUMP_MS 50U
/* The box is in Q22MEMO's font, SYSTEM_FIXED_FONT: 8 pixels a character, 15 a line. */
#define SYSTEM_FIXED_FONT 16
#define WM_SETFONT 0x0030U
#define CELL_WIDTH 8
#define LINE_HEIGHT 15
#define SEL(start, end) ((long) ((unsigned long) (start) | ((unsigned long) (end) << 16)))

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetCaretPos(POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetCapture(void);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

static const char t1[] =
    "First line\r\n\tTab\r\nThe third line is long enough to scroll sideways in the box\r\n\r\nend";

static void *window;
static void *edit;
static void *button;
static unsigned long colours;
static unsigned long presses;
static unsigned long doubles;
static unsigned long parent_presses;
static unsigned long parent_doubles;
static unsigned long releases;
static unsigned long clicked;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CTLCOLOREDIT && (void *) lparam == edit) {
        colours++;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFF) == BUTTON_ID && (wparam >> 16) == BN_CLICKED) {
        clicked++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long send(unsigned int message, unsigned int wparam, long lparam)
{
    return SendMessageA(edit, message, wparam, lparam);
}

static void reset_counts(void)
{
    colours = presses = doubles = parent_presses = parent_doubles = clicked = releases = 0;
}

/* Everything the pointer caused, before the timer comes round. */
static void pump(void)
{
    MSG message;

    SetTimer(window, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window) {
            break;
        }
        if (message.hwnd == edit) {
            presses += message.message == WM_LBUTTONDOWN ? 1 : 0;
            doubles += message.message == WM_LBUTTONDBLCLK ? 1 : 0;
        }
        releases += message.message == WM_LBUTTONUP ? 1 : 0;
        if (message.hwnd == window) {
            parent_presses += message.message == WM_LBUTTONDOWN ? 1 : 0;
            parent_doubles += message.message == WM_LBUTTONDBLCLK ? 1 : 0;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    KillTimer(window, PUMP_TIMER);
}

static unsigned long absolute(long pixel, long extent)
{
    return ((unsigned long) pixel * 65536UL + 32768UL) / (unsigned long) extent;
}

static void place(POINT point)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absolute(point.x, 640),
                absolute(point.y, 480), 0, 0);
}

static void press_and_release(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

/* A pixel into a cell of the box on the screen, half way down its line, as Q22MEMO aimed. */
static POINT cell(long column, long line)
{
    POINT point;

    point.x = 1 + column * CELL_WIDTH + 1;
    point.y = 1 + line * LINE_HEIGHT + LINE_HEIGHT / 2;
    ClientToScreen(edit, &point);

    return point;
}

static void click_at(POINT point, int shift)
{
    place(point);
    if (shift) {
        keybd_event(VK_SHIFT, 0x2A, 0, 0);
    }
    press_and_release();
    if (shift) {
        keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    }
    pump();
}

static void double_click_at(POINT point)
{
    place(point);
    press_and_release();
    press_and_release();
    pump();
}

static void drag(POINT from, POINT to)
{
    place(from);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    place(to);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
}

static long selection(void)
{
    return send(EM_GETSEL, 0, 0);
}

static int caret_at(long column, long line)
{
    POINT point;

    GetCaretPos(&point);
    return point.x == 1 + column * CELL_WIDTH && point.y == 1 + line * LINE_HEIGHT;
}

/* Q22MEMO click_l2c3, click_past_eol, click_below: the nearest place, the line's end, the last line. */
static int check_clicks(void)
{
    int clicked_ok;

    send(EM_SETSEL, 0, 0);
    reset_counts();
    click_at(cell(3, 2), 0);
    clicked_ok = selection() == SEL(21, 21) && caret_at(3, 2) && colours == 0 && presses == 1;
    click_at(cell(20, 0), 0);
    clicked_ok = clicked_ok && selection() == SEL(10, 10);
    click_at(cell(1, 7), 0);

    return clicked_ok && selection() == SEL(82, 82) && caret_at(1, 4) && GetCapture() == 0;
}

/*
 * Q22MEMO drag_l2, shift_click and drag_lines: a drag selects from the press,
 * Shift+click extends from the last press, and a drag into the leading tab
 * ends after it. Each draws once per range it changes.
 */
static int check_drags(void)
{
    int dragged;
    int extended;

    send(EM_SETSEL, 21, 21);
    reset_counts();
    drag(cell(0, 2), cell(9, 2));
    dragged = selection() == SEL(18, 27) && colours == 1 && GetCapture() == 0;

    reset_counts();
    click_at(cell(2, 0), 1);
    extended = selection() == SEL(2, 18) && caret_at(2, 0) && colours == 2;

    reset_counts();
    drag(cell(6, 0), cell(2, 1));

    return dragged && extended && selection() == SEL(6, 13) && caret_at(8, 1) && colours == 2;
}

/*
 * Q22MEMO dbl_third, dbl_space and dbl_tab: the second press is a double
 * click, which takes the word of the character it lands on and the spaces
 * after it, or at a line's start the CR LF before.
 */
static int check_double_clicks(void)
{
    int words;

    reset_counts();
    double_click_at(cell(6, 2));
    words = selection() == SEL(22, 28) && caret_at(10, 2) && presses == 1 && doubles == 1 &&
            colours == 2;
    double_click_at(cell(9, 2));
    words = words && selection() == SEL(22, 28);
    double_click_at(cell(2, 1));

    return words && selection() == SEL(10, 12) && presses == 3 && doubles == 3 &&
           GetCapture() == 0;
}

/* A third press, one too late and one too far away are presses: 500 ms and a 4 by 4 box. */
static int check_timing(void)
{
    POINT point = cell(4, 0);
    POINT far;
    int third;
    int late;

    reset_counts();
    place(point);
    press_and_release();
    press_and_release();
    press_and_release();
    pump();
    third = presses == 2 && doubles == 1;

    /* Each part waits out the last press, which the third one was. */
    Sleep(600);
    reset_counts();
    click_at(point, 0);
    Sleep(600);
    click_at(point, 0);
    late = presses == 2 && doubles == 0;

    Sleep(600);
    reset_counts();
    far = point;
    far.x += 3;
    click_at(point, 0);
    click_at(far, 0);

    return third && late && presses == 2 && doubles == 0;
}

/*
 * A push button clicked twice quickly is clicked twice: its double click is
 * a press. A window whose class does not ask for double clicks gets two
 * presses.
 */
static int check_button(void)
{
    POINT point = {40, 12};
    POINT parent_point = {40, 190};

    ClientToScreen(button, &point);
    reset_counts();
    double_click_at(point);

    ClientToScreen(window, &parent_point);
    double_click_at(parent_point);

    return clicked == 2 && parent_presses == 2 && parent_doubles == 0;
}

/*
 * A double click on the caption maximizes the window, and another restores
 * it. Each press on the caption holds the pointer until it is let go, so
 * neither release reaches the window that is under it afterwards.
 * ShowWindow(SW_RESTORE) restores a maximized window too.
 */
static int check_caption(void)
{
    RECT before;
    RECT rect;
    POINT point;
    int maximized;

    reset_counts();
    GetWindowRect(window, &before);
    point.x = before.left + 100;
    point.y = before.top + 12;
    double_click_at(point);
    maximized = (GetWindowLongA(window, GWL_STYLE) & WS_MAXIMIZE) != 0;

    GetWindowRect(window, &rect);
    point.x = rect.left + 100;
    point.y = rect.top + 12;
    double_click_at(point);
    GetWindowRect(window, &rect);
    maximized = maximized && releases == 0 &&
                (GetWindowLongA(window, GWL_STYLE) & WS_MAXIMIZE) == 0 &&
                rect.left == before.left && rect.top == before.top &&
                rect.right == before.right && rect.bottom == before.bottom;

    SendMessageA(window, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
    maximized = maximized && (GetWindowLongA(window, GWL_STYLE) & WS_MAXIMIZE) != 0;
    ShowWindow(window, SW_RESTORE);
    GetWindowRect(window, &rect);

    return maximized && (GetWindowLongA(window, GWL_STYLE) & WS_MAXIMIZE) == 0 &&
           rect.left == before.left && rect.top == before.top && rect.right == before.right &&
           rect.bottom == before.bottom;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MEMO_MOUSE";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_MEMO_MOUSE", "memo mouse", WS_OVERLAPPEDWINDOW, 40, 40, 320,
                             240, 0, 0, GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "",
                           WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                               ES_NOHIDESEL,
                           0, 0, 280, 170, window, (void *) EDIT_ID, GetModuleHandleA(0), 0);
    button = CreateWindowExA(0, "BUTTON", "Twice", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 200, 178,
                             80, 24, window, (void *) BUTTON_ID, GetModuleHandleA(0), 0);

    if (window != 0 && edit != 0 && button != 0) {
        send(WM_SETFONT, (unsigned int) GetStockObject(SYSTEM_FIXED_FONT), 0);
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        SetWindowTextA(edit, t1);
        SetFocus(edit);
        pump();

        if (check_clicks()) {
            bits |= APP_MEMO_MOUSE_CLICKS;
        }
        if (check_drags()) {
            bits |= APP_MEMO_MOUSE_DRAGS;
        }
        if (check_double_clicks()) {
            bits |= APP_MEMO_MOUSE_DOUBLE_CLICKS;
        }
        if (check_timing()) {
            bits |= APP_MEMO_MOUSE_TIMING;
        }
        if (check_button()) {
            bits |= APP_MEMO_MOUSE_BUTTON;
        }
        if (check_caption()) {
            bits |= APP_MEMO_MOUSE_CAPTION;
        }
    }
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
