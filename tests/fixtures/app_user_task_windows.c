/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Which of a program's windows a shell is told of, and so which get a button
 * in the taskbar: that goes by the Windows the program was made for, so this
 * one is linked twice, for Windows 4.0 and for 3.10. It listens as a shell
 * does (RegisterShellHook) and makes windows of every kind, owned by windows
 * of every kind. The lines hold what was heard of each, in the order of the
 * tables below:
 *   1 told that it is there, - not;
 *   then who is said to be active: W the window, T the one at the end of its
 *   owners, 0 nobody, - nothing said.
 * Windows 95 prints the same lines for both.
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
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) unsigned long __stdcall GetProcessVersion(unsigned long dwProcessId);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_BORDER 0x00800000UL
#define WS_DLGFRAME 0x00400000UL
#define WS_SYSMENU 0x00080000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define WS_MAXIMIZEBOX 0x00010000UL
#define USUAL (WS_POPUP | WS_CAPTION | WS_SYSMENU)
#define WS_EX_TOPMOST 0x00000008UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_APPWINDOW 0x00040000UL
#define CS_GLOBALCLASS 0x4000UL
#define GWL_STYLE (-16)
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_SHOWNA 8
#define PM_REMOVE 1U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 0x0008
#define HSHELL_WINDOWCREATED 1U
#define HSHELL_WINDOWDESTROYED 2U
#define HSHELL_WINDOWACTIVATED 4U
#define HSHELL_REDRAW 6U
#define LISTENS 1UL
#define FORGETS 0UL

typedef struct
{
    const char *name;
    unsigned long style;
    /* Less than 0 wide: there is none. */
    int width;
    int height;
    /* The style of the window that owns it in turn, at the usual size; 0 for none. */
    unsigned long owned_by;
} Owner;

static const Owner owners[] = {
    {"nobody", 0, -1, 0, 0},
    {"a window of no size, hidden", WS_POPUP, 0, 0, 0},
    {"the same, shown", WS_POPUP | WS_VISIBLE, 0, 0, 0},
    {"the same with a system menu", WS_POPUP | WS_VISIBLE | WS_SYSMENU, 0, 0, 0},
    {"a usual window, hidden", USUAL, 90, 60, 0},
    {"the same, shown", USUAL | WS_VISIBLE, 90, 60, 0},
    {"a bare window of a size", WS_POPUP, 90, 60, 0},
    {"a caption alone", WS_POPUP | WS_CAPTION, 90, 60, 0},
    {"one of no size, a usual one's", WS_POPUP, 0, 0, USUAL | WS_VISIBLE},
    {"a usual one, a bare one's", USUAL | WS_VISIBLE, 90, 60, WS_POPUP | WS_VISIBLE},
};

typedef struct
{
    unsigned long style;
    unsigned long ex_style;
    int width;
    int height;
} Kind;

/*
 * In the lines' order: with a system menu, a caption alone, a border, a system
 * menu alone, a tool window, three that ask for a button, two of no size,
 * disabled, topmost, a bare tool window.
 */
static const Kind kinds[] = {
    {USUAL, 0, 90, 60},
    {WS_POPUP | WS_CAPTION, 0, 90, 60},
    {WS_POPUP | WS_BORDER, 0, 90, 60},
    {WS_POPUP | WS_SYSMENU, 0, 90, 60},
    {USUAL, WS_EX_TOOLWINDOW, 90, 60},
    {WS_POPUP | WS_CAPTION, WS_EX_APPWINDOW, 90, 60},
    {WS_POPUP | WS_BORDER, WS_EX_APPWINDOW, 90, 60},
    {USUAL, WS_EX_APPWINDOW | WS_EX_TOOLWINDOW, 90, 60},
    {USUAL, 0, 0, 0},
    {WS_POPUP | WS_SYSMENU, WS_EX_APPWINDOW, 0, 0},
    {USUAL | WS_DISABLED, 0, 90, 60},
    {USUAL, WS_EX_TOPMOST, 90, 60},
    {WS_POPUP | WS_BORDER, WS_EX_TOOLWINDOW, 90, 60},
};

static unsigned int shell_message;
static void *looked_at;
static void *end_of_owners;
static void *usual;
static char line[200];
static unsigned int line_length;
/* What was heard since it was last looked at, two characters a notice, and of the window looked at. */
static char heard[16];
static unsigned int heard_length;

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void add(const char *text)
{
    while (*text != '\0' && line_length + 3 < sizeof(line)) {
        line[line_length++] = *text++;
    }
}

static void end_line(void)
{
    line[line_length++] = '\r';
    line[line_length++] = '\n';
    line[line_length] = '\0';
    put(line);
    line_length = 0;
}

static void note(char code, void *hwnd)
{
    if (heard_length + 3 < sizeof(heard)) {
        heard[heard_length++] = code;
        heard[heard_length++] = hwnd == 0               ? '0'
                                : hwnd == looked_at     ? 'W'
                                : hwnd == end_of_owners ? 'T'
                                : hwnd == usual         ? 'U'
                                                        : '?';
        heard[heard_length] = '\0';
    }
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shell_message && message != 0) {
        /* A window's place is asked for as it is minimized (5), and none is here. */
        note((char) ('0' + (wparam & 0xFU)), (void *) lparam);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void listen(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void forget(void)
{
    listen();
    heard_length = 0;
    heard[0] = '\0';
}

static void *make(const char *class_name, unsigned long style, unsigned long ex_style, void *owner,
                  int width, int height, void *instance)
{
    return CreateWindowExA(ex_style, class_name, "", style, 100, 80, width, height, owner, 0,
                           instance, 0);
}

static void *make_usual(unsigned long style, unsigned long ex_style, void *owner, int width,
                        int height)
{
    return make("TaskWindows", style, ex_style, owner, width, height, GetModuleHandleA(0));
}

/* What is heard as the window comes up: whether it is there, and who is active. */
static void show_and_tell(void *hwnd)
{
    char told[4] = " --";
    unsigned int at;

    looked_at = hwnd;
    forget();
    ShowWindow(hwnd, SW_SHOW);
    listen();
    for (at = 0; at + 1 < heard_length; at += 2) {
        if (heard[at] == '1' && heard[at + 1] == 'W') {
            told[1] = '1';
        } else if (heard[at] == '4') {
            told[2] = heard[at + 1];
        }
    }
    add(told);
    DestroyWindow(hwnd);
    forget();
}

static void owned_by_each(void)
{
    unsigned int which;
    unsigned int kind;

    for (which = 0; which < sizeof(owners) / sizeof(owners[0]); which++) {
        const Owner *described = &owners[which];
        void *last = 0;
        void *owner = 0;

        if (described->owned_by != 0) {
            last = make_usual(described->owned_by, 0, 0, 90, 60);
        }
        if (described->width >= 0) {
            owner = make_usual(described->style, 0, last, described->width, described->height);
        }
        end_of_owners = last != 0 ? last : owner;
        add(described->name);
        add(":");
        for (kind = 0; kind < sizeof(kinds) / sizeof(kinds[0]); kind++) {
            show_and_tell(make_usual(kinds[kind].style, kinds[kind].ex_style, owner,
                                     kinds[kind].width, kinds[kind].height));
        }
        end_line();
        if (owner != 0) {
            DestroyWindow(owner);
        }
        if (last != 0) {
            DestroyWindow(last);
        }
        end_of_owners = 0;
        forget();
    }
}

/*
 * All sets of the seven bits that make a frame, a hexadecimal digit for each
 * four, the first the lowest bit: with @p owned they are the owner's, and the
 * window is a usual one.
 */
static void every_frame(const char *what, int owned)
{
    static const unsigned long bits[7] = {WS_BORDER,      WS_DLGFRAME,    WS_SYSMENU, WS_THICKFRAME,
                                          WS_MINIMIZEBOX, WS_MAXIMIZEBOX, WS_POPUP};
    unsigned int digit = 0;
    unsigned int set;

    add(what);
    for (set = 0; set < 128; set++) {
        unsigned long style = 0;
        unsigned int bit;
        void *hwnd;
        void *shown;

        for (bit = 0; bit < 7; bit++) {
            style |= (set >> bit & 1U) != 0 ? bits[bit] : 0;
        }
        hwnd = make_usual(style, 0, 0, 90, 60);
        shown = owned ? make_usual(USUAL, 0, hwnd, 90, 60) : hwnd;
        looked_at = shown;
        forget();
        ShowWindow(shown, SW_SHOWNA);
        listen();
        if (heard_length != 0 && heard[0] == '1') {
            digit |= 1U << (set & 3U);
        }
        if ((set & 3U) == 3U) {
            char text[2] = {"0123456789ABCDEF"[digit], '\0'};

            add(text);
            digit = 0;
        }
        DestroyWindow(hwnd);
        forget();
    }
    end_line();
}

static void step(void)
{
    listen();
    add(" ");
    add(heard_length != 0 ? heard : "-");
    heard_length = 0;
    heard[0] = '\0';
}

/* What a window that changes afterwards is told of: its style is looked at each time. */
static void changed(void)
{
    void *hwnd = make_usual(WS_POPUP | WS_CAPTION, 0, 0, 90, 60);

    looked_at = hwnd;
    forget();
    add("shown, a system menu, another active, active, a title, hidden, shown:");
    ShowWindow(hwnd, SW_SHOW);
    step();
    SetWindowLongA(hwnd, GWL_STYLE, GetWindowLongA(hwnd, GWL_STYLE) | (long) WS_SYSMENU);
    step();
    SetForegroundWindow(usual);
    step();
    SetForegroundWindow(hwnd);
    step();
    SetWindowTextA(hwnd, "a title");
    step();
    ShowWindow(hwnd, SW_HIDE);
    step();
    ShowWindow(hwnd, SW_SHOW);
    step();
    end_line();
    add("no system menu, another active, active, a title, hidden, shown, gone:");
    SetWindowLongA(hwnd, GWL_STYLE, GetWindowLongA(hwnd, GWL_STYLE) & ~(long) WS_SYSMENU);
    step();
    SetForegroundWindow(usual);
    step();
    SetForegroundWindow(hwnd);
    step();
    SetWindowTextA(hwnd, "another");
    step();
    ShowWindow(hwnd, SW_HIDE);
    step();
    ShowWindow(hwnd, SW_SHOW);
    step();
    DestroyWindow(hwnd);
    step();
    end_line();
}

/* A caption alone, made with one module's instance after another. */
static void by_instance(void)
{
    void *shell = GetModuleHandleA("SHELL32.DLL");
    void *controls = LoadLibraryA("COMCTL32.DLL");
    void *own = GetModuleHandleA(0);

    add("the program's instance, none, SHELL32's, COMCTL32's, and of a system class:");
    show_and_tell(make("TaskGlobal", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, own));
    show_and_tell(make("TaskGlobal", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, 0));
    show_and_tell(make("TaskGlobal", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, shell));
    show_and_tell(make("TaskGlobal", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, controls));
    show_and_tell(make("STATIC", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, own));
    show_and_tell(make("STATIC", WS_POPUP | WS_CAPTION, 0, 0, 90, 60, shell));
    end_line();
}

void mainCRTStartup(void)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 154, 0, 0, ARW_HIDE};
    WNDCLASSA wc = {0};
    void *listener;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "TaskWindows";
    (void) RegisterClassA(&wc);
    wc.style = CS_GLOBALCLASS;
    wc.lpszClassName = "TaskGlobal";
    (void) RegisterClassA(&wc);
    /* A shell is told only while minimized windows are hidden, as the taskbar has them. */
    (void) SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    shell_message = RegisterWindowMessageA("SHELLHOOK");
    listener = make_usual(WS_POPUP, 0, 0, 10, 10);
    (void) RegisterShellHook(listener, LISTENS);
    usual = make_usual(USUAL, 0, 0, 120, 80);
    ShowWindow(usual, SW_SHOW);
    add(GetProcessVersion(0) == 0x00040000UL   ? "made for 4.0"
        : GetProcessVersion(0) == 0x0003000AUL ? "made for 3.10"
                                               : "made for another");
    end_line();
    owned_by_each();
    every_frame("frames told of: ", 0);
    every_frame("frames whose window is told of: ", 1);
    changed();
    by_instance();
    DestroyWindow(usual);
    (void) RegisterShellHook(listener, FORGETS);
    DestroyWindow(listener);
    ExitProcess(0);
}
