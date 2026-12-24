/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window given both WS_CHILD and WS_POPUP is a popup (PROVISIONAL). It needs
 * no parent, one it is given owns it and hears nothing of it, it takes the
 * activation and the focus, and it lies on the screen, a dialog too. As with a
 * child, though, it is told that it is hidden before it is destroyed. WS_CHILD
 * alone still needs a parent and tells it. Each style is put inside another
 * window by SetParent too, and pressed there.
 */

#include "app_answers.h"

#define WM_ACTIVATE 0x0006U
#define WM_SHOWWINDOW 0x0018U
#define WM_GETMINMAXINFO 0x0024U
#define WM_PARENTNOTIFY 0x0210U

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define BOTH (WS_POPUP | WS_CHILD | WS_CAPTION | WS_VISIBLE)

#define DS_CENTER 0x0800UL
#define WA_ACTIVE 1U

#define SWP_NOMOVE 0x0002U
#define PM_REMOVE 1U
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL

#define GWL_STYLE (-16)
#define GW_OWNER 4U
#define GW_CHILD 5U

#define LEFT 170
#define TOP 30
#define WIDTH 300
#define HEIGHT 100

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int style;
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

/* A DLGTEMPLATE with no controls, no menu, the dialog class and an empty title. */
typedef struct
{
    unsigned long style;
    unsigned long dwExtendedStyle;
    unsigned short cdit;
    short x;
    short y;
    short cx;
    short cy;
    unsigned short menu;
    unsigned short window_class;
    unsigned short title;
    unsigned short pad;
} Template;

__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);

__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const Template *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpmsg);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall IsChild(void *hWndParent, void *hWnd);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                unsigned long dy, unsigned long dwData,
                                                unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall SetParent(void *hWndChild, void *hWndNewParent);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);

static void *instance;
/* What the windows have heard since it was last forgotten. */
static unsigned long hidden;
static unsigned long notified;
static unsigned long limits_asked;

static long __stdcall window_procedure(void *window, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    if (message == WM_SHOWWINDOW && wparam == 0) {
        hidden++;
    }
    if (message == WM_PARENTNOTIFY) {
        notified++;
    }
    if (message == WM_GETMINMAXINFO) {
        limits_asked++;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static int __stdcall dialog_procedure(void *box, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    (void) box;
    (void) message;
    (void) wparam;
    (void) lparam;

    return 0;
}

static void *make(unsigned long style, void *parent)
{
    return CreateWindowExA(0, "PopupChild", "popup", style, LEFT, TOP, WIDTH, HEIGHT, parent, 0,
                           instance, 0);
}

static void expect_place(const char *what, void *window, long left, long top)
{
    RECT place = {0, 0, 0, 0};

    GetWindowRect(window, &place);
    expect(what, (unsigned long) place.left, (unsigned long) left);
    expect(what, (unsigned long) place.top, (unsigned long) top);
    expect(what, (unsigned long) (place.right - place.left), WIDTH);
    expect(what, (unsigned long) (place.bottom - place.top), HEIGHT);
}

static unsigned long as_number(const void *handle)
{
    return (unsigned long) handle;
}

static void with_no_parent(void)
{
    void *both = make(BOTH, 0);

    expect("made with no parent", both != 0, 1);
    expect("its parent", as_number(GetParent(both)), 0);
    expect("its owner", as_number(GetWindow(both, GW_OWNER)), 0);
    expect("its style", (unsigned long) GetWindowLongA(both, GWL_STYLE), BOTH | WS_CLIPSIBLINGS);
    expect_place("its place", both, LEFT, TOP);
    expect("the active window", as_number(GetActiveWindow()), as_number(both));
    expect("the focus", as_number(GetFocus()), as_number(both));
    SetFocus(0);
    SendMessageA(both, WM_ACTIVATE, WA_ACTIVE, 0);
    expect("the focus as it is told", as_number(GetFocus()), as_number(both));

    SetWindowLongA(both, GWL_STYLE, (long) BOTH);
    expect("its style set again", (unsigned long) GetWindowLongA(both, GWL_STYLE),
           BOTH | WS_CLIPSIBLINGS);

    hidden = 0;
    expect("destroyed", (unsigned long) DestroyWindow(both), 1);
    expect("told that it is hidden", hidden, 1);

    both = make(WS_POPUP | WS_VISIBLE, 0);
    hidden = 0;
    DestroyWindow(both);
    expect("a popup told the same", hidden, 0);

    both = make(BOTH | WS_THICKFRAME, 0);
    limits_asked = 0;
    SetWindowPos(both, 0, 0, 0, WIDTH + 20, HEIGHT, SWP_NOMOVE);
    expect("its limits as it is sized", limits_asked, 1);
    DestroyWindow(both);

    expect("a child with no parent", as_number(make(WS_CHILD | WS_VISIBLE, 0)), 0);
}

static void with_a_parent(void)
{
    void *parent = CreateWindowExA(0, "PopupChild", "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   60, 200, 150, 0, 0, instance, 0);
    void *both;
    void *child;

    notified = 0;
    both = make(BOTH, parent);
    expect("made with a parent", both != 0, 1);
    expect("the parent as its owner", as_number(GetWindow(both, GW_OWNER)), as_number(parent));
    expect("the parent asked for", as_number(GetParent(both)), as_number(parent));
    expect("the parent's children", as_number(GetWindow(parent, GW_CHILD)), 0);
    expect("a child of it", (unsigned long) IsChild(parent, both), 0);
    expect_place("its place beside a parent", both, LEFT, TOP);
    DestroyWindow(both);
    expect("told to the parent", notified, 0);

    child = make(WS_CHILD | WS_VISIBLE, parent);
    expect("a child told to it", notified, 1);
    DestroyWindow(child);

    DestroyWindow(parent);
}

/* How often its parent hears of a press on a window that SetParent put there. */
static unsigned long told_of_a_press(unsigned long style)
{
    void *parent = CreateWindowExA(0, "PopupChild", "parent", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   60, 400, 250, 0, 0, instance, 0);
    void *other = make(style, style == BOTH ? 0 : parent);
    RECT place = {0, 0, 0, 0};
    MSG message;

    SetParent(other, parent);
    GetWindowRect(other, &place);
    notified = 0;
    SetCursorPos(place.left + 20, place.top + 60);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    unsigned long told = notified;

    DestroyWindow(parent);

    return told;
}

/* From its owner's client, as any owned dialog, not inside it; or in the middle of the screen. */
static void as_a_dialog(unsigned long placed)
{
    const Template popup = {WS_POPUP | WS_VISIBLE | placed, 0, 0, 20, 20, 100, 50, 0, 0, 0, 0};
    const Template both = {WS_POPUP | WS_CHILD | WS_VISIBLE | placed, 0, 0, 20, 20, 100, 50, 0, 0,
                           0, 0};
    void *parent = CreateWindowExA(0, "PopupChild", "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   60, 200, 150, 0, 0, instance, 0);
    void *box = CreateDialogIndirectParamA(instance, &popup, parent, dialog_procedure, 0);
    RECT wanted = {0, 0, 0, 0};
    RECT got = {0, 0, 0, 0};

    GetWindowRect(box, &wanted);
    DestroyWindow(box);
    box = CreateDialogIndirectParamA(instance, &both, parent, dialog_procedure, 0);
    GetWindowRect(box, &got);
    expect("a dialog's left", (unsigned long) got.left, (unsigned long) wanted.left);
    expect("a dialog's top", (unsigned long) got.top, (unsigned long) wanted.top);
    DestroyWindow(box);
    DestroyWindow(parent);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0, window_procedure, 0, 0, 0, 0, 0, 0, 0, "PopupChild"};

    instance = GetModuleHandleA(0);
    window_class.hInstance = instance;
    RegisterClassA(&window_class);

    with_no_parent();
    with_a_parent();
    expect("a press on it told where it was put", told_of_a_press(BOTH), 0);
    expect("a press on a child told", told_of_a_press(WS_CHILD | WS_VISIBLE), 1);
    as_a_dialog(0);
    as_a_dialog(DS_CENTER);

    answers_end();
}
