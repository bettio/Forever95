/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows made with WS_MAXIMIZE or WS_MINIMIZE in their style (Q121MADE): what
 * each hears of its place until CreateWindowExA returns and where it is then,
 * what the ways to show a hidden one make of it, and where it goes back to.
 * Windows 95 prints the same lines. What they hear of being activated and drawn
 * is left out, and so are the sizes that WM_GETMINMAXINFO proposes.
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
    LONG x;
    LONG y;
} POINT;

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
    HWND hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    UINT flags;
} WINDOWPOS;

typedef struct
{
    UINT length;
    UINT flags;
    UINT showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

#define IMPORTED __declspec(dllimport)

IMPORTED HANDLE __stdcall GetModuleHandleA(const char *name);
IMPORTED DWORD __stdcall GetCurrentThreadId(void);

IMPORTED unsigned short __stdcall RegisterClassA(const WNDCLASSA *window_class);
IMPORTED HWND __stdcall CreateWindowExA(DWORD ex_style, const char *class_name, const char *text,
                                        DWORD style, int x, int y, int width, int height,
                                        HWND parent, HANDLE menu, HANDLE instance, void *data);
IMPORTED LONG __stdcall DefWindowProcA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall ShowWindow(HWND window, int how);
IMPORTED int __stdcall DestroyWindow(HWND window);
IMPORTED int __stdcall GetWindowRect(HWND window, RECT *rect);
IMPORTED int __stdcall GetClientRect(HWND window, RECT *rect);
IMPORTED LONG __stdcall GetWindowLongA(HWND window, int index);
IMPORTED int __stdcall GetWindowPlacement(HWND window, WINDOWPLACEMENT *place);
IMPORTED int __stdcall MoveWindow(HWND window, int x, int y, int width, int height, int repaint);
IMPORTED int __stdcall IsWindowVisible(HWND window);
IMPORTED HWND __stdcall GetActiveWindow(void);
IMPORTED HANDLE __stdcall SetWindowsHookExA(int kind, LONG(__stdcall *hook)(int, UINT, LONG),
                                            HANDLE module, DWORD thread);
IMPORTED int __stdcall SystemParametersInfoA(UINT action, UINT parameter, void *data, UINT change);

#define WM_CREATE 0x0001U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_QUERYOPEN 0x0013U
#define WM_SHOWWINDOW 0x0018U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U

#define WS_POPUP 0x80000000UL
#define WS_MINIMIZE 0x20000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_MAXIMIZE 0x01000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL

/* SWP_NOSIZE and SWP_NOMOVE: what a window that is only activated is asked. */
#define ACTIVATED_ALONE 0x0003U

#define GWL_STYLE (-16)
#define CW_USEDEFAULT ((int) 0x80000000)

#define SW_SHOWNORMAL 1
#define SW_SHOWMINIMIZED 2
#define SW_SHOWMAXIMIZED 3
#define SW_SHOWNOACTIVATE 4
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_SHOWMINNOACTIVE 7
#define SW_SHOWNA 8
#define SW_RESTORE 9

#define WH_CBT 5
#define HCBT_MINMAX 1

#define SPI_GETMINIMIZEDMETRICS 43U
#define SPI_SETMINIMIZEDMETRICS 44U
#define SPI_SETWORKAREA 47U
/* Minimized windows are put off the screen, as under Windows 95's taskbar. */
#define ARW_HIDE 8

static const struct
{
    UINT message;
    const char *name;
} names[] = {
    {WM_CREATE, "CREATE"},
    {WM_MOVE, "MOVE"},
    {WM_SIZE, "SIZE"},
    {WM_QUERYOPEN, "QUERYOPEN"},
    {WM_SHOWWINDOW, "SHOWWINDOW"},
    {0x0024U, "GETMINMAXINFO"},
    {WM_WINDOWPOSCHANGING, "POSCHANGING"},
    {WM_WINDOWPOSCHANGED, "POSCHANGED"},
    {0x0081U, "NCCREATE"},
    {0x0083U, "NCCALCSIZE"},
};

#define NAMES (sizeof(names) / sizeof(names[0]))

static char line[1024];
static unsigned int length;

static int telling;
/* The window moves itself in WM_CREATE. */
static int moves_itself;
/* It answers WM_QUERYOPEN with FALSE, and the WH_CBT hook lets no window be zoomed. */
static int stays_an_icon;
static int hook_refuses;
/* Where the window was as it heard WM_CREATE. */
static RECT created_at;
/* What was last told of the window: its place, its client's size and its state. */
static RECT told_place;
static RECT told_client;
static DWORD told_state;
static int told_something;

static void put(const char *text)
{
    while (*text != '\0' && length < sizeof(line) - 1) {
        line[length++] = *text++;
    }
}

static void put_number(LONG number)
{
    char digits[11];

    if (number < 0) {
        put("-");
        number = -number;
    }
    app_dec((unsigned long) number, digits);
    put(digits);
}

static void put_hex(DWORD number)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[2] = {0, 0};
    int shift = 28;

    while (shift > 0 && (number >> shift) == 0) {
        shift -= 4;
    }
    for (; shift >= 0; shift -= 4) {
        text[0] = digits[number >> shift & 15U];
        put(text);
    }
}

static void put_two(LONG first, const char *between, LONG second)
{
    put_number(first);
    put(between);
    put_number(second);
}

static void put_rect(const RECT *rect)
{
    put_two(rect->left, ",", rect->top);
    put(",");
    put_two(rect->right, ",", rect->bottom);
}

static void end_line(void)
{
    line[length] = '\0';
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), line);
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "\n");
    length = 0;
}

/* A line goes on in the next one before it is longer than the log keeps whole. */
static void wrap(void)
{
    if (length > 76) {
        end_line();
        put("   ");
    }
}

/* The window's state, place and client, where any of them is new. */
static void put_state(HWND window, int always)
{
    DWORD state = (DWORD) GetWindowLongA(window, GWL_STYLE) & (WS_MINIMIZE | WS_MAXIMIZE);
    RECT place;
    RECT client;

    GetWindowRect(window, &place);
    GetClientRect(window, &client);
    if (!always && told_something && state == told_state &&
        app_bytes_equal(&place, &told_place, sizeof(place)) &&
        app_bytes_equal(&client, &told_client, sizeof(client))) {
        return;
    }
    told_something = 1;
    told_state = state;
    told_place = place;
    told_client = client;
    wrap();
    put(" [");
    put(state == 0 ? "normal " : "");
    put((state & WS_MINIMIZE) != 0 ? "minimized " : "");
    put((state & WS_MAXIMIZE) != 0 ? "maximized " : "");
    put_rect(&place);
    put(" ");
    put_two(client.right, "x", client.bottom);
    put("]");
}

/* The name of a message that tells of the window's place, or NULL for any other. */
static const char *name_of(UINT message, LONG lparam)
{
    if (message == WM_WINDOWPOSCHANGING &&
        ((const WINDOWPOS *) lparam)->flags == ACTIVATED_ALONE) {
        return 0;
    }
    for (unsigned int at = 0; at < NAMES; at++) {
        if (names[at].message == message) {
            return names[at].name;
        }
    }

    return 0;
}

static void put_message(const char *name, UINT message, UINT wparam, LONG lparam)
{
    wrap();
    put(" ");
    put(name);
    if (message == WM_WINDOWPOSCHANGING || message == WM_WINDOWPOSCHANGED) {
        const WINDOWPOS *position = (const WINDOWPOS *) lparam;

        put("(");
        put_hex(position->flags);
        put(" ");
        put_two(position->x, ",", position->y);
        put(" ");
        put_two(position->cx, "x", position->cy);
        put(")");
    } else if (message == WM_SIZE) {
        put("(");
        put_number((LONG) wparam);
        put(" ");
        put_two(lparam & 0xFFFF, "x", lparam >> 16 & 0xFFFF);
        put(")");
    } else if (message == WM_MOVE) {
        put("(");
        put_two((short) (lparam & 0xFFFF), ",", (short) (lparam >> 16 & 0xFFFF));
        put(")");
    } else if (message == WM_SHOWWINDOW) {
        put("(");
        put_hex(wparam);
        put(")");
    }
}

static LONG __stdcall on_cbt(int code, UINT wparam, LONG lparam)
{
    (void) wparam;
    if (code != HCBT_MINMAX) {
        return 0;
    }
    if (telling) {
        wrap();
        put(" MINMAX(");
        put_number(lparam);
        put(")");
    }

    return hook_refuses;
}

static LONG __stdcall window_procedure(HWND window, UINT message, UINT wparam, LONG lparam)
{
    const char *name = telling ? name_of(message, lparam) : 0;

    if (name != 0) {
        if (message == WM_CREATE || told_something) {
            put_state(window, 0);
        }
        put_message(name, message, wparam, lparam);
    }
    if (message == WM_CREATE) {
        GetWindowRect(window, &created_at);
        if (moves_itself) {
            MoveWindow(window, 50, 60, 220, 90, 0);
        }
    }
    if (message == WM_QUERYOPEN && stays_an_icon) {
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void set_work_area(int height)
{
    RECT area = {0, 0, 640, 0};

    area.bottom = height;
    SystemParametersInfoA(SPI_SETWORKAREA, 0, &area, 0);
}

static HWND make(DWORD style, int x, int width)
{
    return CreateWindowExA(0, "Made", "Made", style, x, 100, width, 80, 0, 0, GetModuleHandleA(0),
                           0);
}

static void put_is(HWND window)
{
    put(IsWindowVisible(window) ? " is" : " is hidden");
    put_state(window, 1);
}

/* A window made with its messages told, and where that leaves it. */
static HWND make_told(DWORD style)
{
    WINDOWPLACEMENT place;
    HWND window;

    put("  made:");
    told_something = 0;
    telling = 1;
    window = make(style, 100, 200);
    telling = 0;
    end_line();

    app_fill(&place, 0, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(window, &place);
    put(" ");
    put_is(window);
    end_line();
    put("  placement ");
    put_number((LONG) place.showCmd);
    put(" flags ");
    put_number((LONG) place.flags);
    put(" icon ");
    put_two(place.ptMinPosition.x, ",", place.ptMinPosition.y);
    put(" maximized ");
    put_two(place.ptMaxPosition.x, ",", place.ptMaxPosition.y);
    put(" normal ");
    put_rect(&place.rcNormalPosition);
    end_line();

    return window;
}

static void show_told(HWND window, const char *how_named, int how)
{
    put("  ");
    put(how_named);
    put(":");
    told_something = 0;
    telling = 1;
    ShowWindow(window, how);
    telling = 0;
    wrap();
    put(GetActiveWindow() == window ? ", active," : ", not active,");
    put_is(window);
    end_line();
}

static void show_quietly(HWND window, const char *how_named, int how)
{
    put("  ");
    put(how_named);
    ShowWindow(window, how);
    put_is(window);
    end_line();
}

static const struct
{
    const char *name;
    DWORD style;
    int work_height;
} kinds[] = {
    {"maximized", WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, 452},
    {"minimized", WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 452},
    {"a popup, maximized", WS_POPUP | WS_MAXIMIZE, 452},
    {"a popup, minimized", WS_POPUP | WS_MINIMIZE, 452},
};

#define KINDS (sizeof(kinds) / sizeof(kinds[0]))

/* The ways to show a hidden window, and the state it is made in that each is told for. */
static const struct
{
    const char *name;
    int how;
    DWORD told_for;
} ways[] = {
    {"SW_SHOW", SW_SHOW, WS_MAXIMIZE | WS_MINIMIZE},
    {"SW_SHOWNORMAL", SW_SHOWNORMAL, WS_MAXIMIZE | WS_MINIMIZE},
    {"SW_RESTORE", SW_RESTORE, WS_MAXIMIZE | WS_MINIMIZE},
    {"SW_SHOWNOACTIVATE", SW_SHOWNOACTIVATE, WS_MAXIMIZE | WS_MINIMIZE},
    {"SW_SHOWMAXIMIZED", SW_SHOWMAXIMIZED, WS_MAXIMIZE},
    {"SW_SHOWNA", SW_SHOWNA, 0},
    {"SW_SHOWMINIMIZED", SW_SHOWMINIMIZED, 0},
    {"SW_MINIMIZE", SW_MINIMIZE, 0},
    {"SW_SHOWMINNOACTIVE", SW_SHOWMINNOACTIVE, 0},
};

#define WAYS (sizeof(ways) / sizeof(ways[0]))

static void say_kind(unsigned int kind)
{
    HWND window;

    set_work_area(kinds[kind].work_height);
    put(kinds[kind].name);
    put(", visible");
    end_line();
    window = make_told(kinds[kind].style | WS_VISIBLE);
    show_told(window, "SW_SHOW", SW_SHOW);
    show_told(window, "SW_SHOWNORMAL", SW_SHOWNORMAL);
    DestroyWindow(window);
    window = make(kinds[kind].style | WS_VISIBLE, 100, 200);
    show_told(window, "SW_SHOWNOACTIVATE", SW_SHOWNOACTIVATE);
    DestroyWindow(window);

    put(kinds[kind].name);
    put(", hidden");
    end_line();
    window = make_told(kinds[kind].style);
    DestroyWindow(window);
    for (unsigned int way = 0; way < WAYS; way++) {
        window = make(kinds[kind].style, 100, 200);
        if ((ways[way].told_for & kinds[kind].style) != 0) {
            show_told(window, ways[way].name, ways[way].how);
        } else {
            show_quietly(window, ways[way].name, ways[way].how);
        }
        show_quietly(window, "then SW_RESTORE", SW_RESTORE);
        DestroyWindow(window);
    }
}

/* Made hidden, sized by its program before it is shown, as games make their windows. */
static void say_moved(unsigned int kind, int how, const char *how_named)
{
    HWND window;

    put(kinds[kind].name);
    put(", hidden, moved to 50,60 220x90");
    end_line();
    window = make(kinds[kind].style, 100, 200);
    put("  MoveWindow:");
    told_something = 0;
    telling = 1;
    MoveWindow(window, 50, 60, 220, 90, 1);
    telling = 0;
    put_is(window);
    end_line();
    show_quietly(window, how_named, how);
    show_quietly(window, "then SW_RESTORE", SW_RESTORE);
    DestroyWindow(window);
}

static void say_moves_itself(unsigned int kind)
{
    HWND window;

    put(kinds[kind].name);
    put(", hidden, moves itself to 50,60 220x90 in WM_CREATE");
    end_line();
    moves_itself = 1;
    window = make_told(kinds[kind].style);
    moves_itself = 0;
    show_quietly(window, "SW_SHOW", SW_SHOW);
    show_quietly(window, "then SW_RESTORE", SW_RESTORE);
    DestroyWindow(window);
}

/* A WH_CBT hook is asked before a window that is made so is maximized or minimized. */
static void say_refused(unsigned int kind)
{
    HWND window;

    put(kinds[kind].name);
    put(", hidden, refused by a WH_CBT hook");
    end_line();
    hook_refuses = 1;
    window = make_told(kinds[kind].style);
    hook_refuses = 0;
    show_quietly(window, "SW_SHOW", SW_SHOW);
    show_quietly(window, "then SW_RESTORE", SW_RESTORE);
    DestroyWindow(window);
}

/* As programs that are only an icon do. */
static void say_stays_an_icon(void)
{
    HWND window;

    put("minimized, hidden, and stays so at WM_QUERYOPEN");
    end_line();
    stays_an_icon = 1;
    window = make(WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 100, 200);
    show_told(window, "SW_SHOWNORMAL", SW_SHOWNORMAL);
    show_told(window, "SW_SHOWNORMAL again", SW_SHOWNORMAL);
    DestroyWindow(window);
    window = make(WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 100, 200);
    show_told(window, "SW_RESTORE", SW_RESTORE);
    DestroyWindow(window);
    stays_an_icon = 0;
}

/* A window that is neither hears nothing of being put back, and the hook is not asked. */
static void say_neither(void)
{
    HWND window = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 200);

    put("neither, visible");
    end_line();
    show_told(window, "SW_SHOWNORMAL", SW_SHOWNORMAL);
    show_told(window, "SW_RESTORE", SW_RESTORE);
    show_told(window, "SW_SHOWNOACTIVATE", SW_SHOWNOACTIVATE);
    DestroyWindow(window);
}

/* Windows 95 maximizes this one at the place it was made at, so only its state is told. */
static void say_both(void)
{
    HWND window = make(WS_OVERLAPPEDWINDOW | WS_MINIMIZE | WS_MAXIMIZE, 100, 200);
    DWORD made = (DWORD) GetWindowLongA(window, GWL_STYLE);
    DWORD restored;

    ShowWindow(window, SW_RESTORE);
    restored = (DWORD) GetWindowLongA(window, GWL_STYLE);
    put("minimized and maximized at once: minimized ");
    put((made & (WS_MINIMIZE | WS_MAXIMIZE)) == WS_MINIMIZE ? "yes" : "no");
    put(", then SW_RESTORE maximizes ");
    put((restored & (WS_MINIMIZE | WS_MAXIMIZE)) == WS_MAXIMIZE ? "yes" : "no");
    end_line();
    DestroyWindow(window);
}

/* Where CW_USEDEFAULT puts a window depends on those made before, so it is only compared. */
static void say_default_place(void)
{
    HWND window;
    RECT at;

    put("maximized, hidden, at its default place");
    end_line();
    window = make(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, CW_USEDEFAULT, CW_USEDEFAULT);
    put(" ");
    put_is(window);
    end_line();
    show_quietly(window, "SW_SHOWMAXIMIZED", SW_SHOWMAXIMIZED);
    ShowWindow(window, SW_RESTORE);
    GetWindowRect(window, &at);
    put("  then SW_RESTORE is where it was made: ");
    put(app_bytes_equal(&at, &created_at, sizeof(at)) ? "yes" : "no");
    end_line();
    DestroyWindow(window);
}

void mainCRTStartup(void)
{
    int metrics[5] = {sizeof(metrics), 0, 0, 0, 0};
    WNDCLASSA window_class;
    HWND other;

    SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(metrics), metrics, 0);
    metrics[4] |= ARW_HIDE;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), metrics, 0);

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (HANDLE) 16;
    window_class.lpszClassName = "Made";
    RegisterClassA(&window_class);

    /*
     * A program's first window is shown as who started it says (Q63WIN), so
     * that is another one. It stays, and is active whenever one is made.
     */
    other = make(WS_OVERLAPPEDWINDOW, 300, 200);
    ShowWindow(other, SW_SHOW);

    SetWindowsHookExA(WH_CBT, on_cbt, 0, GetCurrentThreadId());

    for (unsigned int kind = 0; kind < KINDS; kind++) {
        say_kind(kind);
    }
    set_work_area(452);
    say_moved(0, SW_SHOW, "SW_SHOW");
    say_moved(0, SW_SHOWNORMAL, "SW_SHOWNORMAL");
    say_moves_itself(0);
    say_refused(0);
    say_refused(1);
    say_stays_an_icon();
    say_neither();
    say_both();
    say_default_place();
    DestroyWindow(other);

    ExitProcess(0);
}
