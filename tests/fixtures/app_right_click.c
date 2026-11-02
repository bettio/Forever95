/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The right button program: a window of a CS_DBLCLKS class with a child,
 * clicked with the right and middle buttons through mouse_event as Q26RBTN
 * clicks them. It logs what its procedures are given and reports what it
 * found in its exit status (ADR-029):
 *   - a right click on the client: RBUTTONDOWN with MK_RBUTTON, RBUTTONUP
 *     with nothing held, at the client point;
 *   - a middle click: MBUTTONDOWN with MK_MBUTTON, MBUTTONUP;
 *   - GetKeyState of both buttons, down at the press and up at the release;
 *   - two right clicks in a row: the second press is RBUTTONDBLCLK; a left
 *     click then a right click: the right press is a press;
 *   - a right click on the child: WM_PARENTNOTIFY and WM_MOUSEACTIVATE name
 *     WM_RBUTTONDOWN;
 *   - a right click on the left border: NCRBUTTONDOWN and NCRBUTTONUP with
 *     HTLEFT; one on the caption: NCRBUTTONDOWN alone, as the system menu
 *     its press opens takes the release;
 *   - DefWindowProcA's WM_CONTEXTMENU: one after each right release in the
 *     client, at the screen point; the child's request also reaches the
 *     window, still naming the child; none for the middle button or the
 *     border; one from a right press on the caption, after a capture change;
 *     Shift+F10 sends one with -1, and the Applications key posts one; Esc
 *     closes the system menu the caption opens and the keyboard menu F10
 *     opens;
 *   - a single-line EDIT's undo: a deletion undone, and two characters typed
 *     undone as one change.
 * The clicks are all queued before the message loop runs; a timer, which
 * comes after every input record, ends it.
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
    long x;
    long y;
} POINT;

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
    POINT pt;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define CS_DBLCLKS 0x0008UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_TIMER 0x0113U
#define WM_CHAR 0x0102U
#define WM_CLEAR 0x0303U
#define WM_UNDO 0x0304U
#define WM_CAPTURECHANGED 0x0215U
#define WM_NCRBUTTONDOWN_CAPTION 2U
#define EM_SETSEL 0x00B1U
#define EM_CANUNDO 0x00C6U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_CONTEXTMENU 0x007BU
#define WM_NCRBUTTONDOWN 0x00A4U
#define WM_NCRBUTTONUP 0x00A5U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define WM_RBUTTONDBLCLK 0x0206U
#define WM_MBUTTONDOWN 0x0207U
#define WM_MBUTTONUP 0x0208U
#define WM_PARENTNOTIFY 0x0210U
#define MK_RBUTTON 0x0002U
#define MK_MBUTTON 0x0010U
#define VK_RBUTTON 0x02
#define VK_MBUTTON 0x04
#define VK_SHIFT 0x10
#define VK_ESCAPE 0x1BU
#define VK_F10 0x79
#define VK_APPS 0x5D
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define HTLEFT 10U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_MIDDLEDOWN 0x0020UL
#define MOUSEEVENTF_MIDDLEUP 0x0040UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define END_TIMER 1
#define END_MS 300
#define LOG_CAP 64

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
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
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) short __stdcall GetKeyState(int nVirtKey);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);

/* One message a procedure was given; who is 0 for the window, 1 for the child. */
typedef struct
{
    int who;
    unsigned int message;
    unsigned int wparam;
    long lparam;
    int right_down;
    int middle_down;
} Entry;

static void *window;
static void *child;
static volatile int finished;
static Entry log_entries[LOG_CAP];
static int log_len;

static int logged(unsigned int message)
{
    switch (message) {
    case WM_MOUSEACTIVATE:
    case WM_CONTEXTMENU:
    case WM_NCRBUTTONDOWN:
    case WM_NCRBUTTONUP:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_PARENTNOTIFY:
    case WM_CAPTURECHANGED:
        return 1;
    default:
        return 0;
    }
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (logged(message) && log_len < LOG_CAP) {
        Entry *entry = &log_entries[log_len++];

        entry->who = hwnd == child ? 1 : 0;
        entry->message = message;
        entry->wparam = wparam;
        entry->lparam = lparam;
        entry->right_down = GetKeyState(VK_RBUTTON) < 0;
        entry->middle_down = GetKeyState(VK_MBUTTON) < 0;
    }
    if (message == WM_TIMER && wparam == END_TIMER) {
        finished = 1;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long absolute(long pixel, long extent)
{
    return ((unsigned long) pixel * 65536UL + 32768UL) / (unsigned long) extent;
}

static void click(void *in, long x, long y, unsigned long down, unsigned long up)
{
    POINT point;

    point.x = x;
    point.y = y;
    if (in != 0) {
        ClientToScreen(in, &point);
    }
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absolute(point.x, 640),
                absolute(point.y, 480), 0, 0);
    mouse_event(down, 0, 0, 0, 0);
    mouse_event(up, 0, 0, 0, 0);
}

static void right(void *in, long x, long y)
{
    click(in, x, y, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
}

static void escape(void)
{
    keybd_event(VK_ESCAPE, 0x01, 0, 0);
    keybd_event(VK_ESCAPE, 0x01, KEYEVENTF_KEYUP, 0);
}

static long pack(long x, long y)
{
    return (long) (((unsigned long) y << 16) | ((unsigned long) x & 0xFFFFUL));
}

/* Whether the log holds @p count entries like these, in this order, among others. */
static int has(const Entry *wanted, int count)
{
    int index = 0;
    int found = 0;

    for (; index < log_len && found < count; index++) {
        const Entry *entry = &log_entries[index];
        const Entry *want = &wanted[found];

        if (entry->who == want->who && entry->message == want->message &&
            entry->wparam == want->wparam && entry->lparam == want->lparam) {
            found++;
        }
    }

    return found == count;
}

/* How many entries the log holds of @p message. */
static int count_of(unsigned int message)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == message) {
            count++;
        }
    }

    return count;
}

/* The first entry of @p message with @p wparam, or 0. */
static const Entry *first(unsigned int message, unsigned int wparam)
{
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == message && log_entries[index].wparam == wparam) {
            return &log_entries[index];
        }
    }

    return 0;
}

/* @p screen is where the window's client starts on the screen. */
static unsigned long check_context(POINT screen)
{
    Entry wanted[4];
    unsigned long bits = 0;
    int keyboard = 0;
    int index;

    wanted[0].who = 0;
    wanted[0].message = WM_RBUTTONUP;
    wanted[0].wparam = 0;
    wanted[0].lparam = pack(250, 180);
    wanted[1].who = 0;
    wanted[1].message = WM_CONTEXTMENU;
    wanted[1].wparam = (unsigned int) window;
    wanted[1].lparam = pack(screen.x + 250, screen.y + 180);
    if (has(wanted, 2)) {
        bits |= APP_RIGHT_CLICK_CONTEXT;
    }

    wanted[0].who = 1;
    wanted[0].message = WM_CONTEXTMENU;
    wanted[0].wparam = (unsigned int) child;
    wanted[0].lparam = pack(screen.x + 220 + 1 + 50, screen.y + 10 + 1 + 30);
    wanted[1] = wanted[0];
    wanted[1].who = 0;
    if (has(wanted, 2)) {
        bits |= APP_RIGHT_CLICK_CONTEXT_CHILD;
    }

    /*
     * Four right releases in the window's client and the child's, told twice,
     * the caption's press; the keyboard's two come after.
     */
    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_CONTEXTMENU &&
            log_entries[index].lparam == (long) 0xFFFFFFFFUL && log_entries[index].who == 0 &&
            log_entries[index].wparam == (unsigned int) window) {
            keyboard++;
        }
    }
    if (count_of(WM_CONTEXTMENU) == 7 + keyboard) {
        bits |= APP_RIGHT_CLICK_CONTEXT_ONLY;
    }
    if (keyboard == 2) {
        bits |= APP_RIGHT_CLICK_CONTEXT_KEYS;
    }

    /* The caption: the press asks at once, after a capture change naming no window. */
    {
        int index;

        for (index = 0; index + 2 < log_len; index++) {
            const Entry *press = &log_entries[index];

            if (press->message == WM_NCRBUTTONDOWN && press->wparam == WM_NCRBUTTONDOWN_CAPTION &&
                log_entries[index + 1].message == WM_CAPTURECHANGED &&
                log_entries[index + 1].lparam == 0 &&
                log_entries[index + 2].message == WM_CONTEXTMENU &&
                log_entries[index + 2].wparam == (unsigned int) window &&
                log_entries[index + 2].lparam == press->lparam) {
                bits |= APP_RIGHT_CLICK_CONTEXT_CAPTION;
            }
        }
    }

    return bits;
}

static unsigned long check_buttons(POINT screen)
{
    static const Entry right_click[] = {
        {0, WM_RBUTTONDOWN, MK_RBUTTON, 0, 0, 0},
        {0, WM_RBUTTONUP, 0, 0, 0, 0},
    };
    static const Entry middle_click[] = {
        {0, WM_MBUTTONDOWN, MK_MBUTTON, 0, 0, 0},
        {0, WM_MBUTTONUP, 0, 0, 0, 0},
    };
    Entry wanted[4];
    unsigned long bits = 0;
    const Entry *right_down = first(WM_RBUTTONDOWN, MK_RBUTTON);
    const Entry *right_up = first(WM_RBUTTONUP, 0);
    const Entry *middle_down = first(WM_MBUTTONDOWN, MK_MBUTTON);
    const Entry *middle_up = first(WM_MBUTTONUP, 0);
    int index;

    for (index = 0; index < 2; index++) {
        wanted[index] = right_click[index];
        wanted[index].lparam = pack(250, 180);
        wanted[index + 2] = middle_click[index];
        wanted[index + 2].lparam = pack(250, 180);
    }
    if (has(wanted, 2)) {
        bits |= APP_RIGHT_CLICK_RIGHT;
    }
    if (has(&wanted[2], 2)) {
        bits |= APP_RIGHT_CLICK_MIDDLE;
    }
    if (right_down != 0 && right_up != 0 && middle_down != 0 && middle_up != 0 &&
        right_down->right_down && !right_up->right_down && middle_down->middle_down &&
        !middle_up->middle_down && !right_down->middle_down) {
        bits |= APP_RIGHT_CLICK_KEY_STATE;
    }

    /* The third right press is the second of a double click; the one after a left click is not. */
    wanted[0].who = 0;
    wanted[0].message = WM_RBUTTONDOWN;
    wanted[0].wparam = MK_RBUTTON;
    wanted[0].lparam = pack(250, 180);
    wanted[1] = wanted[0];
    wanted[1].message = WM_RBUTTONDBLCLK;
    wanted[2].who = 0;
    wanted[2].message = WM_LBUTTONDOWN;
    wanted[2].wparam = 1;
    wanted[2].lparam = pack(220, 180);
    wanted[3] = wanted[0];
    wanted[3].lparam = pack(220, 180);
    if (has(wanted, 4) && count_of(WM_RBUTTONDBLCLK) == 1) {
        bits |= APP_RIGHT_CLICK_DOUBLE;
    }

    wanted[0].who = 0;
    wanted[0].message = WM_PARENTNOTIFY;
    wanted[0].wparam = WM_RBUTTONDOWN;
    wanted[0].lparam = pack(220 + 1 + 50, 10 + 1 + 30);
    wanted[1].who = 1;
    wanted[1].message = WM_MOUSEACTIVATE;
    wanted[1].wparam = (unsigned int) window;
    wanted[1].lparam = pack(1, WM_RBUTTONDOWN);
    wanted[2].who = 1;
    wanted[2].message = WM_RBUTTONDOWN;
    wanted[2].wparam = MK_RBUTTON;
    wanted[2].lparam = pack(50, 30);
    if (has(wanted, 3)) {
        bits |= APP_RIGHT_CLICK_CHILD;
    }

    {
        const Entry *down = first(WM_NCRBUTTONDOWN, HTLEFT);
        const Entry *up = first(WM_NCRBUTTONUP, HTLEFT);

        /* The border's and the caption's presses; the caption's release is the system menu's. */
        if (down != 0 && up != 0 && count_of(WM_NCRBUTTONDOWN) == 2 &&
            count_of(WM_NCRBUTTONUP) == 1) {
            bits |= APP_RIGHT_CLICK_NON_CLIENT;
        }
    }

    return bits | check_context(screen);
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* A single-line box undoes a deletion, and two characters typed in a row as one change. */
static unsigned long check_undo(void)
{
    void *edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 160, 150,
                                 22, window, (void *) 23, GetModuleHandleA(0), 0);
    char text[16];
    int ok;

    if (edit == 0) {
        return 0;
    }
    SetWindowTextA(edit, "abc");
    ok = SendMessageA(edit, EM_CANUNDO, 0, 0) == 0;
    SendMessageA(edit, EM_SETSEL, 0, 1);
    SendMessageA(edit, WM_CLEAR, 0, 0);
    GetWindowTextA(edit, text, sizeof(text));
    ok = ok && same_text(text, "bc") && SendMessageA(edit, EM_CANUNDO, 0, 0) == 1;
    SendMessageA(edit, WM_UNDO, 0, 0);
    GetWindowTextA(edit, text, sizeof(text));
    ok = ok && same_text(text, "abc");

    SendMessageA(edit, EM_SETSEL, 3, 3);
    SendMessageA(edit, WM_CHAR, 'x', 0);
    SendMessageA(edit, WM_CHAR, 'y', 0);
    GetWindowTextA(edit, text, sizeof(text));
    ok = ok && same_text(text, "abcxy");
    SendMessageA(edit, WM_UNDO, 0, 0);
    GetWindowTextA(edit, text, sizeof(text));
    ok = ok && same_text(text, "abc");

    return ok ? APP_RIGHT_CLICK_EDIT_UNDO : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    RECT rect;
    POINT origin;
    unsigned long bits;

    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_RIGHT";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_RIGHT", "right", WS_OVERLAPPEDWINDOW, 40, 40, 360, 260, 0, 0,
                             GetModuleHandleA(0), 0);
    child = CreateWindowExA(0, "F95_RIGHT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 220, 10, 100,
                            60, window, (void *) 22, GetModuleHandleA(0), 0);
    if (window == 0 || child == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);

    right(window, 250, 180);
    click(window, 250, 180, MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP);
    right(window, 250, 180);
    right(window, 250, 180);
    click(window, 220, 180, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
    right(window, 220, 180);
    /* The child's border is a pixel; its client starts inside it. */
    right(child, 50, 30);
    GetWindowRect(window, &rect);
    right(0, rect.left + 1, rect.top + 120);
    right(0, rect.left + 120, rect.top + 12);
    escape();
    keybd_event(VK_SHIFT, 0x2A, 0, 0);
    keybd_event(VK_F10, 0x44, 0, 0);
    keybd_event(VK_F10, 0x44, KEYEVENTF_KEYUP, 0);
    keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    escape();
    keybd_event(VK_APPS, 0x5D, KEYEVENTF_EXTENDEDKEY, 0);
    keybd_event(VK_APPS, 0x5D, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
    SetTimer(window, END_TIMER, END_MS, 0);

    while (!finished && GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    origin.x = 0;
    origin.y = 0;
    ClientToScreen(window, &origin);
    bits = check_buttons(origin) | check_undo();
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
