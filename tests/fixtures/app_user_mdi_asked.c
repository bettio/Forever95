/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What an MDI client makes of what a child asks for as it is made. First each
 * style bit alone, and the style that the child has then, in a client that
 * gives its children their style and in one whose children may have any
 * (MDIS_ALLCHILDSTYLES); a pop-up in both, also over a maximized child. Then
 * what a maximized child hears as another comes, and which of the two is
 * maximized after. Last the place and the size of children that leave one of
 * them, or several, to the client. Windows 95 prints the same lines.
 *
 *   R0 R1   WM_SETREDRAW       S0 S1 S2   WM_SIZE, restored, minimized, maximized
 *   m       WM_MOVE            V0 V1      WM_SHOWWINDOW
 *   N0 N1   WM_NCACTIVATE      A- A+      WM_MDIACTIVATE, away from it and to it
 */

#include "app_support.h"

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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
    void *hWindowMenu;
    unsigned int idFirstChild;
} CLIENTCREATESTRUCT;

typedef struct
{
    const char *szClass;
    const char *szTitle;
    void *hOwner;
    int x;
    int y;
    int cx;
    int cy;
    unsigned long style;
    long lParam;
} MDICREATESTRUCTA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefFrameProcA(void *hWnd, void *hWndMDIClient,
                                                  unsigned int uMsg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) long __stdcall DefMDIChildProcA(void *hWnd, unsigned int uMsg,
                                                     unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax,
                                                unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_MAXIMIZE 0x01000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define MDIS_ALLCHILDSTYLES 0x0001UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define GWL_STYLE (-16)
#define PM_REMOVE 1U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_SETREDRAW 0x000BU
#define WM_SHOWWINDOW 0x0018U
#define WM_NCACTIVATE 0x0086U
#define WM_MDICREATE 0x0220U
#define WM_MDIDESTROY 0x0221U
#define WM_MDIACTIVATE 0x0222U

#define CLIENT_LEFT 6
#define CLIENT_TOP 8

static void *frame;
static void *client;
static void *watched;
static char line[200];
static unsigned int length;

static void put(const char *text)
{
    while (*text != '\0' && length < sizeof(line) - 2) {
        line[length++] = *text++;
    }
}

static void put_hex(unsigned long value)
{
    char text[9];

    app_hex8(value, text);
    put(text);
}

static void put_number(long value)
{
    char text[11];

    put(value < 0 ? " -" : " ");
    app_dec((unsigned long) (value < 0 ? -value : value), text);
    put(text);
}

static void end_line(void)
{
    unsigned long written;

    line[length++] = '\r';
    line[length++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, length, &written, 0);
    length = 0;
}

static void hear(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
    case WM_SETREDRAW:
        put(wparam != 0 ? " R1" : " R0");
        break;
    case WM_SIZE:
        put(wparam == 0 ? " S0" : wparam == 1 ? " S1" : wparam == 2 ? " S2" : " S?");
        break;
    case WM_MOVE:
        put(" m");
        break;
    case WM_SHOWWINDOW:
        put(wparam != 0 ? " V1" : " V0");
        break;
    case WM_NCACTIVATE:
        put(wparam != 0 ? " N1" : " N0");
        break;
    case WM_MDIACTIVATE:
        put((void *) lparam == hwnd ? " A+" : " A-");
        break;
    default:
        break;
    }
}

static long __stdcall child_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (hwnd == watched) {
        hear(hwnd, message, wparam, lparam);
    }

    return DefMDIChildProcA(hwnd, message, wparam, lparam);
}

static long __stdcall frame_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    /* The client keeps the place that it was made at. */
    if (message == WM_SIZE) {
        return 0;
    }

    return DefFrameProcA(hwnd, client, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void open_frame(unsigned long client_style)
{
    CLIENTCREATESTRUCT first = {0, 100};

    client = 0;
    frame = CreateWindowExA(0, "MdiAskedFrame", "frame", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20,
                            540, 420, 0, 0, GetModuleHandleA(0), 0);
    client = CreateWindowExA(0, "MDICLIENT", 0,
                             WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | client_style, CLIENT_LEFT,
                             CLIENT_TOP, 500, 340, frame, 0, GetModuleHandleA(0), &first);
    pump();
}

static void close_frame(void)
{
    watched = 0;
    DestroyWindow(frame);
    pump();
}

static void *make(unsigned long style, int x, int y, int width, int height)
{
    MDICREATESTRUCTA asked = {"MdiAskedChild", "child", 0, x, y, width, height, style, 0};

    asked.hOwner = GetModuleHandleA(0);

    return (void *) SendMessageA(client, WM_MDICREATE, 0, (long) &asked);
}

static void destroy(void *child)
{
    if (child != 0) {
        SendMessageA(client, WM_MDIDESTROY, (unsigned int) child, 0);
    }
    pump();
}

static void one_style(unsigned long asked)
{
    void *child = make(asked, 10, 10, 200, 100);

    put_hex(asked);
    put(" ");
    if (child != 0) {
        put_hex((unsigned long) GetWindowLongA(child, GWL_STYLE));
    } else {
        put("no window");
    }
    end_line();
    destroy(child);
}

static void styles(const char *title, unsigned long client_style)
{
    put(title);
    end_line();
    open_frame(client_style);
    one_style(0);
    for (unsigned int bit = 0; bit < 32; bit++) {
        one_style(1UL << bit);
    }
    one_style(WS_POPUP | WS_CHILD);
    one_style(WS_POPUP | WS_VISIBLE);
    one_style(0x7FFFFFFFUL & ~(WS_MAXIMIZE | 0x20000000UL));
    close_frame();
}

/* What a maximized child hears as one that asks for @p style comes. */
static void over_maximized(const char *title, unsigned long client_style, unsigned long style)
{
    void *old;
    void *child;

    open_frame(client_style);
    old = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_MAXIMIZE, 10, 10, 200, 100);
    pump();
    put(title);
    put(":");
    watched = old;
    child = make(style, 30, 30, 200, 100);
    pump();
    watched = 0;
    put(IsZoomed(old) ? " / the old one maximized" : " / the old one not");
    put(child == 0 ? ", no new one" : IsZoomed(child) ? ", the new one maximized" : ", the new one not");
    end_line();
    close_frame();
}

static void one_place(const char *title, int x, int y, int width, int height)
{
    RECT place;
    void *child = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, y, width, height);
    RECT inside;

    GetWindowRect(client, &inside);
    GetWindowRect(child, &place);
    put(title);
    put(":");
    put_number(place.left - inside.left);
    put_number(place.top - inside.top);
    put_number(place.right - place.left);
    put_number(place.bottom - place.top);
    end_line();
    pump();
}

static void places(void)
{
    open_frame(0);
    one_place("all given", 10, 12, 150, 60);
    one_place("a width of 0", 10, 12, 0, 60);
    one_place("a height of 0", 10, 12, 150, 0);
    one_place("both 0", 10, 12, 0, 0);
    one_place("the width left", 10, 12, CW_USEDEFAULT, 60);
    one_place("the height left", 10, 12, 150, CW_USEDEFAULT);
    one_place("the place left", CW_USEDEFAULT, 12, 150, 60);
    one_place("the place left, a width of 0", CW_USEDEFAULT, 0, 0, 60);
    one_place("all left", CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT);
    close_frame();
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};

    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpfnWndProc = (void *) frame_procedure;
    wc.lpszClassName = "MdiAskedFrame";
    (void) RegisterClassA(&wc);
    wc.lpfnWndProc = (void *) child_procedure;
    wc.lpszClassName = "MdiAskedChild";
    (void) RegisterClassA(&wc);

    styles("the client's style", 0);
    styles("any style", MDIS_ALLCHILDSTYLES);
    over_maximized("a plain one comes", 0, WS_VISIBLE);
    over_maximized("a maximized one comes", 0, WS_VISIBLE | WS_MAXIMIZE);
    over_maximized("any style, a plain one", MDIS_ALLCHILDSTYLES, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    over_maximized("any style, a maximized one", MDIS_ALLCHILDSTYLES,
                   WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_MAXIMIZE);
    over_maximized("any style, a hidden one", MDIS_ALLCHILDSTYLES, WS_OVERLAPPEDWINDOW);
    over_maximized("any style, a hidden maximized one", MDIS_ALLCHILDSTYLES,
                   WS_OVERLAPPEDWINDOW | WS_MAXIMIZE);
    over_maximized("any style, a pop-up", MDIS_ALLCHILDSTYLES,
                   WS_POPUP | WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    over_maximized("any style, a maximized pop-up", MDIS_ALLCHILDSTYLES,
                   WS_POPUP | WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_MAXIMIZE);
    over_maximized("the client's style, a pop-up", 0, WS_POPUP | WS_VISIBLE);
    places();
    put("end");
    end_line();
    ExitProcess(0);
}
