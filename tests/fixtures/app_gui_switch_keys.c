/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The switching keys as run 9's Q84SWCH and Q84HOOK measured them on
 * Windows 95, pressed with keybd_event over three windows of this thread.
 * Alt+Tab: the active window is told WM_CANCELMODE, the system's #32771
 * box comes up 350x107 in the middle of the screen, Tab is never delivered,
 * Alt's release comes to the old window as WM_KEYUP and the next window is
 * activated; with Shift the last one is. Esc before the release cancels.
 * Alt+Esc puts the active window at the bottom and activates the one under
 * it. Ctrl+Esc with minimized windows hidden posts HSHELL_TASKMAN to the
 * task list, and its Esc comes up as WM_SYSKEYUP. A window Alt+Esc lowers
 * where it is leaves what it covered of a window below to that window.
 * A window whose open box has disabled it is switched to by the box, under
 * the window's own icon; by itself, once the box is hidden, or when it is a
 * tool window; and not at all while it is disabled with no box. From a
 * window with no place in the list, the first one is next. What a tool window
 * owns has a place only when it asks for the taskbar.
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
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_APPWINDOW 0x00040000UL
#define WM_SETICON 0x0080U
#define ICON_BIG 1U
#define IDI_HAND ((const char *) 32513)
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_SHOWNA 8
#define WM_CANCELMODE 0x001FU
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSKEYUP 0x0105U
#define VK_TAB 0x09U
#define VK_SHIFT 0x10U
#define VK_CONTROL 0x11U
#define VK_MENU 0x12U
#define VK_ESCAPE 0x1BU
#define KEYEVENTF_KEYUP 0x0002UL
#define GW_HWNDNEXT 2U
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 8
#define HSHELL_TASKMAN 7U
#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
#define BLUE 0x00FF0000UL
/* Under the blue window and over the red one, clear of the green one. */
#define UNDER_X 320
#define UNDER_Y 220
/* The icons of the second and the third of three windows in the switching box, 32 pixels square. */
#define SECOND_ICON_X 305
#define THIRD_ICON_X 348
#define ICON_Y 210
/* How many times the overlap is read, 10 ms apart, before giving up: 2 s. */
#define LOOKS 200

/* What the windows were told, a message and its key or code each. */
#define HEARD_CAPACITY 64

static unsigned int shellhook;
static void *heard_window[HEARD_CAPACITY];
static unsigned int heard_message[HEARD_CAPACITY];
static unsigned int heard_key[HEARD_CAPACITY];
static int heard_count;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (heard_count < HEARD_CAPACITY &&
        (message == WM_CANCELMODE || message == WM_KEYDOWN || message == WM_KEYUP ||
         message == WM_SYSKEYDOWN || message == WM_SYSKEYUP ||
         (message == shellhook && shellhook != 0))) {
        heard_window[heard_count] = hwnd;
        heard_message[heard_count] = message;
        heard_key[heard_count] = wparam;
        heard_count++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void press(unsigned char key)
{
    keybd_event(key, 0, 0, 0);
    pump();
}

static void release(unsigned char key)
{
    keybd_event(key, 0, KEYEVENTF_KEYUP, 0);
    pump();
}

/* Whether a window heard a message for a key, from @p from on. */
static int heard(int from, void *window, unsigned int message, unsigned int key)
{
    for (int index = from; index < heard_count; index++) {
        if (heard_window[index] == window && heard_message[index] == message &&
            heard_key[index] == key) {
            return 1;
        }
    }

    return 0;
}

/* Whether any key message for @p key came, from @p from on. */
static int any_key(int from, unsigned int key)
{
    for (int index = from; index < heard_count; index++) {
        if (heard_message[index] != WM_CANCELMODE && heard_message[index] != shellhook &&
            heard_key[index] == key) {
            return 1;
        }
    }

    return 0;
}

static void *made(const char *title, int x)
{
    void *window = CreateWindowExA(0, "F95_SWITCH", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x,
                                   60, 220, 140, 0, 0, GetModuleHandleA(0), 0);

    pump();

    return window;
}

/* A window of its own class, filled with @p colour, shown and activated. */
static void *coloured(const char *name, unsigned long colour, int x, int y)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(colour);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);

    void *window = CreateWindowExA(0, name, name, WS_POPUP | WS_VISIBLE, x, y, 200, 150, 0, 0,
                                   GetModuleHandleA(0), 0);

    pump();

    return window;
}

/* Whether the screen shows @p colour at a point within two seconds. */
static int shows(int x, int y, unsigned long colour)
{
    for (int look = 0; look < LOOKS; look++) {
        void *screen = GetDC(0);
        unsigned long pixel = GetPixel(screen, x, y);

        ReleaseDC(0, screen);
        if (pixel == colour) {
            return 1;
        }
        pump();
        Sleep(10);
    }

    return 0;
}

/*
 * Alt+Esc lowers the active blue window where it is and raises the green one
 * under it: what the blue one covered of the red one, below both and clear
 * of the green one, is the red one's again.
 */
static unsigned long check_lowered_uncovers(void)
{
    void *red = coloured("F95_RED", RED, 300, 200);
    void *green = coloured("F95_GREEN", GREEN, 60, 60);
    void *blue = coloured("F95_BLUE", BLUE, 250, 150);
    unsigned long checks = 0;

    if (GetForegroundWindow() == blue && shows(UNDER_X, UNDER_Y, BLUE)) {
        press(VK_MENU);
        press(VK_ESCAPE);
        release(VK_ESCAPE);
        release(VK_MENU);
        pump();
        if (GetForegroundWindow() == green && shows(UNDER_X, UNDER_Y, RED)) {
            checks |= APP_SWITCH_LOWERED_UNCOVERS;
        }
    }
    DestroyWindow(blue);
    DestroyWindow(green);
    DestroyWindow(red);
    pump();

    return checks;
}

/* What the screen shows of a 32 pixel square, as one number. */
static unsigned long picture_at(int left, int top)
{
    void *screen = GetDC(0);
    unsigned long sum = 0;

    for (int y = top; y < top + 32; y += 2) {
        for (int x = left; x < left + 32; x += 2) {
            sum = sum * 31UL + GetPixel(screen, x, y);
        }
    }
    ReleaseDC(0, screen);

    return sum;
}

static void bring(void *window)
{
    SetForegroundWindow(window);
    pump();
}

/* Two of the icons that the last switch showed. */
static unsigned long second_icon;
static unsigned long third_icon;

/* What Alt+Tab, pressed once with @p from in front, brings there; Shift+Alt+Tab @p backwards. */
static void *switched(void *from, int backwards)
{
    bring(from);
    if (GetForegroundWindow() != from) {
        return 0;
    }
    press(VK_MENU);
    if (backwards) {
        press(VK_SHIFT);
    }
    press(VK_TAB);
    second_icon = picture_at(SECOND_ICON_X, ICON_Y);
    third_icon = picture_at(THIRD_ICON_X, ICON_Y);
    release(VK_TAB);
    if (backwards) {
        release(VK_SHIFT);
    }
    release(VK_MENU);
    pump();

    return GetForegroundWindow();
}

static void *switched_from(void *from)
{
    return switched(from, 0);
}

static void *owned(const char *title, void *owner, unsigned long ex_style)
{
    void *window = CreateWindowExA(ex_style, "F95_SWITCH", title, WS_POPUP | WS_VISIBLE, 60, 260,
                                   120, 60, owner, 0, GetModuleHandleA(0), 0);

    bring(window);

    return window;
}

/*
 * One place in the list for a window and all it owns. Three groups, from the
 * bottom: a last window; a frame with an icon of its own and two boxes; and
 * the window in front, which the switches start from.
 */
static unsigned long check_owners(void)
{
    void *last = made("last", 160);
    void *frame = made("frame", 100);
    void *other = owned("other", frame, 0);
    void *box = owned("box", frame, 0);
    void *front = made("front", 40);
    unsigned long box_icon;
    unsigned long checks = 0;

    SendMessageA(frame, WM_SETICON, ICON_BIG, (long) LoadIconA(0, IDI_HAND));

    EnableWindow(frame, 0);
    if (switched_from(front) == box) {
        checks |= APP_SWITCH_OPEN_BOX;
    }
    box_icon = second_icon;

    /* Hidden after it was last active, the box leaves its place to its window. */
    bring(front);
    ShowWindow(box, SW_HIDE);
    EnableWindow(frame, 1);
    if (switched_from(front) == frame) {
        checks |= APP_SWITCH_HIDDEN_BOX;
        if (box_icon == second_icon && second_icon != third_icon) {
            checks |= APP_SWITCH_OWNER_ICON;
        }
    }

    /* With the window hidden too, its other box has the place. */
    ShowWindow(box, SW_SHOW);
    bring(front);
    ShowWindow(box, SW_HIDE);
    ShowWindow(frame, SW_HIDE);
    if (switched_from(front) == other) {
        checks |= APP_SWITCH_HIDDEN_OWNER;
    }
    ShowWindow(frame, SW_SHOWNA);
    DestroyWindow(other);

    /* Disabled with no box, a window has no place at all; its own, with a tool window for one. */
    bring(frame);
    EnableWindow(frame, 0);
    if (switched_from(front) == last) {
        void *small = owned("small", frame, WS_EX_TOOLWINDOW);

        if (switched_from(front) == frame) {
            checks |= APP_SWITCH_DISABLED;
        }
        DestroyWindow(small);
    }
    EnableWindow(frame, 1);

    /* A hidden window that is active has its place: the last one comes before it. */
    void *hidden = CreateWindowExA(0, "F95_SWITCH", "hidden", WS_POPUP, 300, 60, 60, 60, 0, 0,
                                   GetModuleHandleA(0), 0);

    if (switched(hidden, 1) == last) {
        checks |= APP_SWITCH_HIDDEN_ACTIVE;
    }
    DestroyWindow(hidden);

    /* From a tool window, which has no place, the first window of the list is next. */
    void *tool = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_SWITCH", "tool", WS_POPUP | WS_VISIBLE, 300,
                                 260, 60, 60, 0, 0, GetModuleHandleA(0), 0);

    bring(front);
    if (switched_from(tool) == front) {
        checks |= APP_SWITCH_FROM_UNLISTED;
    }

    /* What a tool window owns has a place only when it asks for the taskbar. */
    void *asking = owned("asking", tool, WS_EX_TOOLWINDOW | WS_EX_APPWINDOW);
    void *silent = owned("silent", tool, 0);

    if (switched_from(front) == asking && silent != 0) {
        DestroyWindow(asking);
        checks |= switched_from(front) != silent ? APP_SWITCH_TOOL_OWNER : 0;
    }

    DestroyWindow(silent);
    DestroyWindow(tool);
    DestroyWindow(front);
    DestroyWindow(box);
    DestroyWindow(frame);
    DestroyWindow(last);
    pump();

    return checks;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MINIMIZEDMETRICS metrics;
    RECT box;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_SWITCH";
    RegisterClassA(&window_class);
    shellhook = RegisterWindowMessageA("SHELLHOOK");

    void *c = made("c", 160);
    void *b = made("b", 100);
    void *a = made("a", 40);

    /* Alt+Tab from a: the box up, a told to cancel its mode, then b chosen (alttab). */
    int from = heard_count;

    press(VK_MENU);
    press(VK_TAB);

    void *switcher = FindWindowA("#32771", 0);
    int up = switcher != 0 && IsWindowVisible(switcher) && GetWindowRect(switcher, &box) &&
             box.left == 145 && box.top == 186 && box.right == 495 && box.bottom == 293;

    release(VK_TAB);
    release(VK_MENU);
    pump();
    if (up && !IsWindowVisible(switcher)) {
        checks |= APP_SWITCH_BOX;
    }
    if (heard(from, a, WM_CANCELMODE, 0) && heard(from, a, WM_KEYUP, VK_MENU) &&
        !heard(from, a, WM_SYSKEYUP, VK_MENU) && !any_key(from, VK_TAB) &&
        GetForegroundWindow() == b) {
        checks |= APP_SWITCH_TAB;
    }

    /* Shift+Alt+Tab from b: the last window, c (altshtab). */
    press(VK_MENU);
    press(VK_SHIFT);
    press(VK_TAB);
    release(VK_TAB);
    release(VK_SHIFT);
    release(VK_MENU);
    pump();
    if (GetForegroundWindow() == c) {
        checks |= APP_SWITCH_BACK;
    }

    /* Esc before Alt's release cancels, and Alt still comes up as WM_KEYUP (tabesc). */
    from = heard_count;
    press(VK_MENU);
    press(VK_TAB);
    press(VK_ESCAPE);
    release(VK_ESCAPE);
    release(VK_TAB);
    release(VK_MENU);
    pump();
    if (GetForegroundWindow() == c && !IsWindowVisible(switcher) &&
        heard(from, c, WM_KEYUP, VK_MENU) && !any_key(from, VK_ESCAPE)) {
        checks |= APP_SWITCH_CANCEL;
    }

    /*
     * With the box up, Tab steps on and Shift+Tab back: from c, Tab, Tab,
     * Shift+Tab end on b, the second of c, b, a. Alt+Tab then gives c back,
     * as the next case wants it.
     */
    press(VK_MENU);
    press(VK_TAB);
    release(VK_TAB);
    press(VK_TAB);
    release(VK_TAB);
    press(VK_SHIFT);
    press(VK_TAB);
    release(VK_TAB);
    release(VK_SHIFT);
    release(VK_MENU);
    pump();
    {
        int stepped_back = GetForegroundWindow() == b;

        press(VK_MENU);
        press(VK_TAB);
        release(VK_TAB);
        release(VK_MENU);
        pump();
        if (stepped_back && GetForegroundWindow() == c) {
            checks |= APP_SWITCH_STEP_BACK;
        }
    }

    /* Alt+Esc from c: c goes to the bottom, the window under it is activated (altesc1). */
    void *under = GetWindow(c, GW_HWNDNEXT);

    from = heard_count;
    press(VK_MENU);
    press(VK_ESCAPE);
    release(VK_ESCAPE);
    release(VK_MENU);
    pump();
    if (under != 0 && GetForegroundWindow() == under && GetWindow(c, GW_HWNDNEXT) == 0 &&
        heard(from, c, WM_CANCELMODE, 0) && heard(from, under, WM_KEYUP, VK_MENU)) {
        checks |= APP_SWITCH_ALT_ESCAPE;
    }

    /* Ctrl+Esc under a taskbar: HSHELL_TASKMAN to the task list, Esc up as a system key. */
    void *task_list = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_SWITCH", "tray", WS_POPUP, 0, 452,
                                      640, 28, 0, 0, GetModuleHandleA(0), 0);

    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = ARW_HIDE;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    RegisterShellHook(task_list, 3);

    void *front = GetForegroundWindow();

    from = heard_count;
    press(VK_CONTROL);
    press(VK_ESCAPE);
    release(VK_ESCAPE);
    release(VK_CONTROL);
    pump();
    if (heard(from, task_list, shellhook, HSHELL_TASKMAN) &&
        heard(from, front, WM_SYSKEYUP, VK_ESCAPE) && !heard(from, front, WM_KEYDOWN, VK_ESCAPE)) {
        checks |= APP_SWITCH_CONTROL_ESCAPE;
    }

    RegisterShellHook(task_list, 0);
    metrics.iArrange = 0;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    DestroyWindow(task_list);
    DestroyWindow(a);
    DestroyWindow(b);
    DestroyWindow(c);
    pump();
    checks |= check_lowered_uncovers();
    checks |= check_owners();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
