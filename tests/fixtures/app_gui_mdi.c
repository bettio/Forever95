/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A frame window with an MDI client, as a program uses one (Q40MDI, Q41MDIB):
 *   - children are made by WM_MDICREATE and CreateMDIWindowA, each told what
 *     it was made with, and the last one is the active one;
 *   - the Window menu lists them, marks the active one and follows a title;
 *   - Ctrl+F6 goes through them all, with Shift back, and Ctrl+F4 closes one,
 *     by TranslateMDISysAccel, which takes no other key;
 *   - one maximized fills the client, puts its title in the frame's and its
 *     icon and three buttons in the menu bar, and gives all of it back;
 *   - tiled they share the client, cascaded each lies 22 pixels further in;
 *   - one put outside the client brings scroll bars, which go as it is back;
 *   - the tenth stands in the menu for all that it has no line for;
 *   - with every child closed the menu is the program's own again.
 * It reports what held in its exit status (ADR-029).
 *
 * Told "/scene" it shows a frame with one child maximized over another, which
 * the suite hashes once everything has settled; a timer then ends it.
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef struct
{
    void *hWindowMenu;
    unsigned int idFirstChild;
} CLIENTCREATESTRUCT;

typedef struct
{
    void *lpCreateParams;
    void *hInstance;
    void *hMenu;
    void *hwndParent;
    int cy;
    int cx;
    int y;
    int x;
    long style;
    const char *lpszName;
    const char *lpszClass;
    unsigned long dwExStyle;
} CREATESTRUCTA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) void *__stdcall CreateMDIWindowA(const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hInstance, long lParam);
__declspec(dllimport) long __stdcall DefFrameProcA(void *hWnd, void *hWndMDIClient,
                                                   unsigned int uMsg, unsigned int wParam,
                                                   long lParam);
__declspec(dllimport) long __stdcall DefMDIChildProcA(void *hWnd, unsigned int uMsg,
                                                      unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall TranslateMDISysAccel(void *hWndClient, const MSG *lpMsg);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) int __stdcall GetMenuStringA(void *hMenu, unsigned int uIDItem,
                                                   char *lpString, int nMaxCount,
                                                   unsigned int uFlag);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_TIMER 0x0113U
#define WM_MDICREATE 0x0220U
#define WM_MDIDESTROY 0x0221U
#define WM_MDIACTIVATE 0x0222U
#define WM_MDIRESTORE 0x0223U
#define WM_MDIMAXIMIZE 0x0225U
#define WM_MDITILE 0x0226U
#define WM_MDICASCADE 0x0227U
#define WM_MDIGETACTIVE 0x0229U
#define WM_MDIREFRESHMENU 0x0234
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define GWL_ID (-12)
#define GWL_STYLE (-16)
#define SW_SHOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define PM_REMOVE 0x0001U
#define MF_STRING 0x0000U
#define MF_POPUP 0x0010U
#define MF_CHECKED 0x0008U
#define MF_BYCOMMAND 0x0000U
#define COLOR_APPWORKSPACE 12
#define COLOR_WINDOW 5
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_F4 0x73U
#define VK_F6 0x75U
#define KEYEVENTF_KEYUP 0x0002UL

#define FIRST_CHILD 500U
#define CHILDREN 10
#define END_TIMER 1U
#define END_MS 300U

static void *frame;
static void *client;
static void *bar;
static void *window_menu;
static void *children[CHILDREN];
static long told_param;
static int stack_balanced = 1;

/* The caller's own variable keeps the stack pointer: these calls come back in. */
#define CALL(before, expression)                                                                   \
    (before = app_stack_pointer(), (expression));                                                  \
    stack_balanced = stack_balanced && before == app_stack_pointer()

static long __stdcall frame_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long before;
    long answer;

    if (message == WM_TIMER) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    CALL(before, answer = DefFrameProcA(hwnd, client, message, wparam, lparam));

    return answer;
}

/* A child finds what it was made with where its CREATESTRUCT points. */
static long __stdcall child_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long before;
    long answer;

    if (message == WM_CREATE) {
        const CREATESTRUCTA *made = (const CREATESTRUCTA *) lparam;

        told_param = ((const MDICREATESTRUCTA *) made->lpCreateParams)->lParam;
    }
    CALL(before, answer = DefMDIChildProcA(hwnd, message, wparam, lparam));

    return answer;
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void *active(void)
{
    return (void *) SendMessageA(client, WM_MDIGETACTIVE, 0, 0);
}

static void *make_child(const char *title, long param)
{
    MDICREATESTRUCTA create;

    app_fill(&create, 0, sizeof(create));
    create.szClass = "F95_MDI_C";
    create.szTitle = title;
    create.hOwner = GetModuleHandleA(0);
    create.x = CW_USEDEFAULT;
    create.y = CW_USEDEFAULT;
    create.cx = CW_USEDEFAULT;
    create.cy = CW_USEDEFAULT;
    create.lParam = param;

    return (void *) SendMessageA(client, WM_MDICREATE, 0, (long) &create);
}

static int title_is(const char *expected)
{
    char text[64];

    text[0] = '\0';
    GetWindowTextA(frame, text, sizeof(text));

    return app_text_equal(text, expected);
}

/* Whether the Window menu's line for a child, by its id, says that, marked or not. */
static int line_is(unsigned int id, const char *expected, int marked)
{
    char text[64];

    text[0] = '\0';
    GetMenuStringA(window_menu, id, text, sizeof(text), MF_BYCOMMAND);

    return app_text_equal(text, expected) &&
           ((GetMenuState(window_menu, id, MF_BYCOMMAND) & MF_CHECKED) != 0) == marked;
}

static int make_frame(int x, int y, int width, int height)
{
    CLIENTCREATESTRUCT create;
    void *instance = GetModuleHandleA(0);
    void *file = CreatePopupMenu();

    window_menu = CreatePopupMenu();
    bar = CreateMenu();
    AppendMenuA(file, MF_STRING, 100, "E&xit");
    AppendMenuA(window_menu, MF_STRING, 110, "&Tile");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file, "&File");
    AppendMenuA(bar, MF_POPUP, (unsigned int) window_menu, "&Window");
    frame = CreateWindowExA(0, "F95_MDI_F", "frame", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y,
                            width, height, 0, bar, instance, 0);
    create.hWindowMenu = window_menu;
    create.idFirstChild = FIRST_CHILD;
    client = CreateWindowExA(WS_EX_CLIENTEDGE, "MDICLIENT", 0,
                             WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL, 0,
                             0, 0, 0, frame, (void *) 1, instance, &create);
    ShowWindow(frame, SW_SHOW);

    return frame != 0 && client != 0;
}

static int check_made(void)
{
    unsigned long before;
    int first;

    children[0] = make_child("one", 0x1111);
    first = told_param == 0x1111;
    CALL(before, children[1] = CreateMDIWindowA("F95_MDI_C", "two", 0, CW_USEDEFAULT,
                                                CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                                                client, GetModuleHandleA(0), 0x2222));

    return children[0] != 0 && children[1] != 0 && first && told_param == 0x2222 &&
           GetWindowLongA(children[0], GWL_ID) == (long) FIRST_CHILD &&
           GetWindowLongA(children[1], GWL_ID) == (long) FIRST_CHILD + 1 &&
           active() == children[1];
}

/* The program's own item, a line across and the two children. */
static int check_list(void)
{
    int listed = GetMenuItemCount(window_menu) == 4 && line_is(FIRST_CHILD, "&1 one", 0) &&
                 line_is(FIRST_CHILD + 1, "&2 two", 1);

    SendMessageA(client, WM_MDIACTIVATE, (unsigned int) children[0], 0);
    listed = listed && active() == children[0] && line_is(FIRST_CHILD, "&1 one", 1) &&
             line_is(FIRST_CHILD + 1, "&2 two", 0);
    SetWindowTextA(children[0], "1 & 2");

    return listed && line_is(FIRST_CHILD, "&1 1 && 2", 1);
}

static int translated(unsigned int message, unsigned int vk)
{
    MSG key;
    unsigned long before;
    int taken;

    app_fill(&key, 0, sizeof(key));
    key.hwnd = active();
    key.message = message;
    key.wParam = vk;
    key.lParam = 1;
    CALL(before, taken = TranslateMDISysAccel(client, &key));

    return taken;
}

static int check_keys(void)
{
    void *start;
    void *seen[3];
    int plain;
    int through;
    int back;
    int others;
    int closed;

    children[2] = make_child("three", 0);
    start = active();
    plain = !translated(WM_KEYDOWN, VK_F6) && active() == start;

    keybd_event(VK_CONTROL, 0x1D, 0, 0);
    pump();
    through = translated(WM_KEYDOWN, VK_F6);
    seen[0] = active();
    through = translated(WM_KEYDOWN, VK_F6) && through;
    seen[1] = active();
    through = translated(WM_KEYDOWN, VK_F6) && through;
    seen[2] = active();
    through = through && seen[0] != start && seen[1] != start && seen[1] != seen[0] &&
              seen[2] == start;
    others = !translated(WM_KEYUP, VK_F6) && !translated(WM_KEYDOWN, 'A') && active() == start;

    keybd_event(VK_SHIFT, 0x2A, 0, 0);
    pump();
    back = translated(WM_KEYDOWN, VK_F6) && active() == seen[1];
    keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    pump();

    SendMessageA(client, WM_MDIACTIVATE, (unsigned int) children[2], 0);
    closed = translated(WM_KEYDOWN, VK_F4) && !IsWindow(children[2]);
    keybd_event(VK_CONTROL, 0x1D, KEYEVENTF_KEYUP, 0);
    pump();

    return plain && through && others && back && closed;
}

static int check_maximized(void)
{
    RECT inside;
    RECT child;
    int is_maximized = 0;
    int shown;

    SendMessageA(client, WM_MDIMAXIMIZE, (unsigned int) children[1], 0);
    pump();
    SendMessageA(client, WM_MDIGETACTIVE, 0, (long) &is_maximized);
    GetClientRect(client, &inside);
    GetClientRect(children[1], &child);
    shown = is_maximized && active() == children[1] && title_is("frame - [two]") &&
            GetMenuItemCount(bar) == 6 && child.right == inside.right &&
            child.bottom == inside.bottom;
    SetWindowTextA(children[1], "2");
    shown = shown && title_is("frame - [2]");

    SendMessageA(client, WM_MDIRESTORE, (unsigned int) children[1], 0);
    pump();

    return shown && title_is("frame") && GetMenuItemCount(bar) == 2;
}

/* A child's place in the client. */
static RECT place_of(void *child)
{
    RECT place;
    POINT origin = {0, 0};

    GetWindowRect(child, &place);
    ClientToScreen(client, &origin);
    place.left -= origin.x;
    place.right -= origin.x;
    place.top -= origin.y;
    place.bottom -= origin.y;

    return place;
}

/* The active child is the first of the tiled ones, and the last of a cascade. */
static int check_placed(void)
{
    RECT inside;
    RECT first;
    RECT second;
    int tiled;

    SendMessageA(client, WM_MDITILE, 0, 0);
    pump();
    GetClientRect(client, &inside);
    first = place_of(children[1]);
    second = place_of(children[0]);
    tiled = first.left == 0 && first.top == 0 && first.right == second.left &&
            second.right == inside.right / 2 * 2 && first.bottom == inside.bottom &&
            second.top == 0 && second.bottom == inside.bottom;

    SendMessageA(client, WM_MDICASCADE, 0, 0);
    pump();
    first = place_of(children[0]);
    second = place_of(children[1]);

    return tiled && first.left == 0 && first.top == 0 && second.left == 22 && second.top == 22 &&
           active() == children[1];
}

static int check_bars(void)
{
    unsigned long bars = WS_HSCROLL | WS_VSCROLL;
    int before = ((unsigned long) GetWindowLongA(client, GWL_STYLE) & bars) == 0;
    int brought;

    SetWindowPos(children[0], 0, 300, 200, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    pump();
    brought = ((unsigned long) GetWindowLongA(client, GWL_STYLE) & bars) == bars;
    SetWindowPos(children[0], 0, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    pump();

    return before && brought && ((unsigned long) GetWindowLongA(client, GWL_STYLE) & bars) == 0;
}

static void *child_with(long id, void *const *more)
{
    int index;

    for (index = 0; index < CHILDREN + 2; index++) {
        void *child = index < CHILDREN ? children[index] : more[index - CHILDREN];

        if (GetWindowLongA(child, GWL_ID) == id) {
            return child;
        }
    }

    return 0;
}

/* Behind the tenth child a list made again gives nobody another number (PROVISIONAL). */
static int stays_behind(void)
{
    void *more[2];
    void *eleventh;
    void *twelfth;
    int stayed;

    more[0] = make_child("a", 0);
    more[1] = make_child("b", 0);
    eleventh = child_with(FIRST_CHILD + 10, more);
    twelfth = child_with(FIRST_CHILD + 11, more);
    EnableWindow(eleventh, 0);
    SendMessageA(client, WM_MDIREFRESHMENU, 0, 0);
    stayed = eleventh != 0 && twelfth != 0 &&
             GetWindowLongA(eleventh, GWL_ID) == (long) FIRST_CHILD + 10 &&
             GetWindowLongA(twelfth, GWL_ID) == (long) FIRST_CHILD + 11;
    EnableWindow(eleventh, 1);
    SendMessageA(client, WM_MDIDESTROY, (unsigned int) more[0], 0);
    SendMessageA(client, WM_MDIDESTROY, (unsigned int) more[1], 0);

    return stayed;
}

/* The active child takes the ninth line when it has none of its own (Q41MDIB many). */
static int check_more(void)
{
    int index;

    for (index = 2; index < CHILDREN; index++) {
        children[index] = make_child(index == CHILDREN - 1 ? "last" : "more", 0);
    }

    return GetMenuItemCount(window_menu) == 12 && line_is(FIRST_CHILD + 7, "&8 more", 0) &&
           line_is(FIRST_CHILD + 8, "&9 last", 1) &&
           line_is(FIRST_CHILD + 9, "&More Windows...", 0) && stays_behind();
}

static int check_closed(void)
{
    int index;

    for (index = 0; index < CHILDREN; index++) {
        SendMessageA(client, WM_MDIDESTROY, (unsigned int) children[index], 0);
        if (IsWindow(children[index])) {
            return 0;
        }
    }

    return active() == 0 && GetMenuItemCount(window_menu) == 1;
}

static int has_scene(const char *line)
{
    const char *word = "/scene";

    for (; *line != '\0'; line++) {
        unsigned long at = 0;

        while (word[at] != '\0' && line[at] == word[at]) {
            at++;
        }
        if (word[at] == '\0') {
            return 1;
        }
    }

    return 0;
}

/* The suite takes the frame at the program's first wait: nothing here waits before the last line. */
static void show_scene(void)
{
    MSG message;

    make_frame(60, 60, 460, 320);
    make_child("behind", 0);
    children[0] = make_child("in front", 0);
    SendMessageA(client, WM_MDIMAXIMIZE, (unsigned int) children[0], 0);
    SetTimer(frame, END_TIMER, END_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) frame_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_APPWORKSPACE + 1);
    window_class.lpszClassName = "F95_MDI_F";
    RegisterClassA(&window_class);
    window_class.lpfnWndProc = (void *) child_proc;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MDI_C";
    RegisterClassA(&window_class);

    if (has_scene(GetCommandLineA())) {
        show_scene();
        ExitProcess(0);
    }

    if (make_frame(20, 20, 560, 400)) {
        pump();
        checks |= check_made() ? APP_GUI_MDI_MADE : 0;
        checks |= check_list() ? APP_GUI_MDI_LIST : 0;
        checks |= check_keys() ? APP_GUI_MDI_KEYS : 0;
        checks |= check_maximized() ? APP_GUI_MDI_MAXIMIZED : 0;
        checks |= check_placed() ? APP_GUI_MDI_PLACED : 0;
        checks |= check_bars() ? APP_GUI_MDI_BARS : 0;
        checks |= check_more() ? APP_GUI_MDI_MORE : 0;
        checks |= check_closed() ? APP_GUI_MDI_CLOSED : 0;
        DestroyWindow(frame);
    }
    checks |= stack_balanced ? APP_GUI_MDI_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
