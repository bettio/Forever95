/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The USER32 windows program: a window with an EDIT child, and the calls
 * Notepad imports for its dialogs and its printing. GetWindowLongA and
 * SetWindowLongA, a subclassed procedure included; the child's text set and
 * read back by id; the pointer; the child under a point; the foreground; text
 * with tabs; and the two calls that do nothing yet. It reports what it found
 * in its exit status (ADR-029).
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

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_DISABLED 0x08000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_USER 0x0400U
#define WM_SETTEXT 0x000CU
#define GWL_WNDPROC (-4)
#define GWL_ID (-12)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWL_USERDATA (-21)
#define EDIT_ID 42
#define BUTTON_ID 43
#define GW_HWNDFIRST 0
#define GW_HWNDLAST 1
#define GW_HWNDNEXT 2
#define GW_HWNDPREV 3
#define GW_OWNER 4
#define GW_CHILD 5
#define WS_POPUP 0x80000000UL
#define ERROR_INVALID_WINDOW_HANDLE 1400UL
#define ERROR_INVALID_INDEX 1413UL
#define MOST_EXTRA 40

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) unsigned long __stdcall GetClassLongA(void *hWnd, int nIndex);
__declspec(dllimport) unsigned long __stdcall SetClassLongA(void *hWnd, int nIndex,
                                                            long dwNewLong);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall SendDlgItemMessageA(void *hDlg, int nIDDlgItem,
                                                        unsigned int Msg, unsigned int wParam,
                                                        long lParam);
__declspec(dllimport) int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem, char *lpString,
                                                    int nMaxCount);
__declspec(dllimport) int __stdcall GetCursorPos(POINT *lpPoint);
__declspec(dllimport) void *__stdcall ChildWindowFromPoint(void *hWndParent, POINT Point);
__declspec(dllimport) void *__stdcall ChildWindowFromPointEx(void *hWndParent, POINT Point,
                                                             unsigned int uFlags);
__declspec(dllimport) void *__stdcall GetLastActivePopup(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) long __stdcall TabbedTextOutA(void *hDC, int X, int Y, const char *lpString,
                                                   int nCount, int nTabPositions,
                                                   const int *lpnTabStopPositions,
                                                   int nTabOrigin);
__declspec(dllimport) void *__stdcall GetSystemMenu(void *hWnd, int bRevert);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) void *__stdcall GetDesktopWindow(void);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PtInRect(const RECT *lprc, POINT pt);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuItemID(void *hMenu, int nPos);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) int __stdcall GetMenuStringA(void *hMenu, unsigned int uIDItem,
                                                   char *lpString, int nMaxCount,
                                                   unsigned int uFlag);
__declspec(dllimport) unsigned int __stdcall EnableMenuItem(void *hMenu, unsigned int uIDEnableItem,
                                                            unsigned int uEnable);
__declspec(dllimport) int __stdcall EnumChildWindows(void *hWndParent,
                                                     int(__stdcall *lpEnumFunc)(void *, long),
                                                     long lParam);
__declspec(dllimport) int __stdcall SetPropA(void *hWnd, const char *lpString, void *hData);
__declspec(dllimport) void *__stdcall GetPropA(void *hWnd, const char *lpString);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall RedrawWindow(void *hWnd, const RECT *lprcUpdate, void *hrgnUpdate,
                                                 unsigned int flags);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

static void *window;
static void *edit;
static void *button;
static long subclassed_calls;
static long original_procedure;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What the window answers once subclassed: WM_USER is caught, the rest goes on. */
static long __stdcall subclass_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    typedef long(__stdcall * Procedure)(void *, unsigned int, unsigned int, long);

    if (message == WM_USER) {
        subclassed_calls++;
        return 0x1234;
    }
    return ((Procedure) original_procedure)(hwnd, message, wparam, lparam);
}

/* As many extra bytes as Windows 95 gives a class for itself, and as many for each window of it. */
static int most_extras(void)
{
    WNDCLASSA most = {0};
    void *instance = GetModuleHandleA(0);
    void *one;
    int good = 1;
    int at;

    most.lpfnWndProc = (void *) window_proc;
    most.cbClsExtra = MOST_EXTRA;
    most.cbWndExtra = MOST_EXTRA;
    most.hInstance = instance;
    most.lpszClassName = "F95_MOST_EXTRA";
    good = good && RegisterClassA(&most) != 0;
    one = CreateWindowExA(0, "F95_MOST_EXTRA", "", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, 0, 0, instance,
                          0);
    for (at = 0; at < MOST_EXTRA; at += 4) {
        good = good && SetWindowLongA(one, at, 0x1000 + at) == 0 &&
               SetClassLongA(one, at, 0x2000 + at) == 0;
    }
    for (at = 0; at < MOST_EXTRA; at += 4) {
        good = good && GetWindowLongA(one, at) == 0x1000 + at &&
               GetClassLongA(one, at) == 0x2000UL + (unsigned long) at;
    }
    good = good && GetWindowLongA(one, MOST_EXTRA - 3) == 0;

    return DestroyWindow(one) && good;
}

static int check_longs(void)
{
    unsigned long errors[2];
    long values[4];

    values[0] = GetWindowLongA(window, GWL_STYLE);
    values[1] = GetWindowLongA(edit, GWL_ID);
    values[2] = SetWindowLongA(window, GWL_USERDATA, 0x5150);
    values[3] = GetWindowLongA(window, GWL_USERDATA);
    int basics = (values[0] & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW &&
                 (values[0] & WS_VISIBLE) != 0 && values[1] == EDIT_ID && values[2] == 0 &&
                 values[3] == 0x5150;

    /* A new style keeps the window as visible as it was. */
    SetWindowLongA(window, GWL_STYLE, WS_OVERLAPPEDWINDOW);
    int still_visible = (GetWindowLongA(window, GWL_STYLE) & WS_VISIBLE) != 0;

    /* WS_EX_CLIENTEDGE; a window with a caption has WS_EX_WINDOWEDGE whatever it is given. */
    SetWindowLongA(window, GWL_EXSTYLE, 0x200);
    int extended = GetWindowLongA(window, GWL_EXSTYLE) == 0x300;

    SetLastError(0);
    values[0] = GetWindowLongA(window, 64);
    errors[0] = GetLastError();
    values[1] = GetWindowLongA((void *) 0x1234, GWL_STYLE);
    errors[1] = GetLastError();

    /* Extra bytes are the class's cbWndExtra, from index 0, zeroed, four at any offset. */
    WNDCLASSA extra_class;

    extra_class.style = 0;
    extra_class.lpfnWndProc = (void *) window_proc;
    extra_class.cbClsExtra = 0;
    extra_class.cbWndExtra = 8;
    extra_class.hInstance = GetModuleHandleA(0);
    extra_class.hIcon = 0;
    extra_class.hCursor = 0;
    extra_class.hbrBackground = 0;
    extra_class.lpszMenuName = 0;
    extra_class.lpszClassName = "F95_EXTRA";
    RegisterClassA(&extra_class);

    void *extra = CreateWindowExA(0, "F95_EXTRA", "", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, 0, 0,
                                  GetModuleHandleA(0), 0);
    long zero = GetWindowLongA(extra, 4);
    long old = SetWindowLongA(extra, 3, 0x11223344);
    long kept = GetWindowLongA(extra, 4);
    long low = GetWindowLongA(extra, 0);
    SetLastError(0);
    long past = GetWindowLongA(extra, 5);
    unsigned long past_error = GetLastError();
    SetLastError(0);
    long none = GetWindowLongA(window, 0);
    unsigned long none_error = GetLastError();
    int extras = extra != 0 && zero == 0 && old == 0 && kept == 0x112233 &&
                 low == 0x44000000 && past == 0 && past_error == ERROR_INVALID_INDEX &&
                 none == 0 && none_error == ERROR_INVALID_INDEX;

    DestroyWindow(extra);

    return basics && still_visible && extended && extras && most_extras() && values[0] == 0 &&
           errors[0] == ERROR_INVALID_INDEX && values[1] == 0 &&
           errors[1] == ERROR_INVALID_WINDOW_HANDLE;
}

static int check_subclass(void)
{
    long before;
    long answer;
    long after;

    original_procedure = SetWindowLongA(window, GWL_WNDPROC, (long) subclass_proc);
    answer = SendMessageA(window, WM_USER, 0, 0);
    before = SetWindowLongA(window, GWL_WNDPROC, original_procedure);
    after = SendMessageA(window, WM_USER, 0, 0);

    return original_procedure == (long) window_proc && before == (long) subclass_proc &&
           answer == 0x1234 && subclassed_calls == 1 && after == 0;
}

static int check_items(void)
{
    char text[16];
    int length[2];
    long told;

    told = SendDlgItemMessageA(window, EDIT_ID, WM_SETTEXT, 0, (long) "abc");
    length[0] = GetDlgItemTextA(window, EDIT_ID, text, sizeof(text));
    int read_back = told != 0 && length[0] == 3 && text[0] == 'a' && text[3] == '\0';

    text[0] = 'X';
    length[1] = GetDlgItemTextA(window, 99, text, sizeof(text));

    return read_back && length[1] == 0 && text[0] == '\0' &&
           SendDlgItemMessageA(window, 99, WM_SETTEXT, 0, (long) "x") == 0;
}

/*
 * A hidden, a disabled and a transparent child, each found or passed over as
 * the flags say, and a plain one under the disabled one, found when that is
 * passed over; other bits change nothing (Q119USR, Q124USR).
 */
static int check_skipped(void)
{
    static const unsigned int flags[] = {0, 1, 2, 4, 3, 7, 8, 0xFFFF};
    void *children[4];
    int right = 1;

    for (int index = 0; index < 4; index++) {
        static const unsigned long styles[] = {WS_CHILD, WS_CHILD | WS_VISIBLE | WS_DISABLED,
                                               WS_CHILD | WS_VISIBLE, WS_CHILD | WS_VISIBLE};

        children[index] = CreateWindowExA(index == 2 ? 0x20 : 0, "STATIC", "", styles[index],
                                          index == 3 ? 170 : 150 + 20 * index, 100, 10, 10, window, 0, 0, 0);
        right = right && children[index] != 0;
    }
    /* The disabled one on top, moved and sized by nothing. */
    SetWindowPos(children[1], 0, 0, 0, 0, 0, 0x13);
    SetLastError(1234);
    for (int turn = 0; turn < 8; turn++) {
        for (int index = 0; index < 3; index++) {
            POINT at = {155 + 20 * index, 105};
            void *under = index == 1 ? children[3] : window;
            void *wanted = (flags[turn] & (1U << index)) != 0 ? under : children[index];

            right = right && ChildWindowFromPointEx(window, at, flags[turn]) == wanted;
        }
    }
    POINT outside = {2000, 2000};

    right = right && ChildWindowFromPointEx(window, outside, 0) == 0 &&
            ChildWindowFromPointEx((void *) 0x7777, outside, 0) == 0 && GetLastError() == 1234;
    for (int index = 0; index < 4; index++) {
        DestroyWindow(children[index]);
    }

    return right;
}

static int check_points(void)
{
    POINT point;
    POINT inside = {12, 12};
    POINT beside = {200, 100};
    POINT outside = {2000, 2000};

    int cursor = GetCursorPos(&point) && point.x >= 0 && point.x < 640 && point.y >= 0 &&
                 point.y < 480 && !GetCursorPos((POINT *) 0x1000);

    return cursor && ChildWindowFromPoint(window, inside) == edit &&
           ChildWindowFromPoint(window, beside) == window &&
           ChildWindowFromPoint(window, outside) == 0 && check_skipped();
}

static int check_activation(void)
{
    return GetLastActivePopup(window) == window && SetForegroundWindow(edit) &&
           GetActiveWindow() == window;
}

/*
 * The System font: "a" (8 pixels), a tab to 56, eight average character
 * widths (PROVISIONAL), then "bc" (8 and 7); with a stop at 20, "b" ends at 28.
 */
static int check_tabs(void)
{
    static const int stops[] = {20};
    void *dc = GetDC(window);
    long extent[2];

    extent[0] = TabbedTextOutA(dc, 0, 0, "a\tbc", 4, 0, 0, 0);
    extent[1] = TabbedTextOutA(dc, 0, 20, "a\tb", 3, 1, stops, 0);
    ReleaseDC(window, dc);

    return extent[0] == ((16L << 16) | 71) && extent[1] == ((16L << 16) | 28);
}

static int check_end_dialog(void)
{
    return EndDialog(edit, 1) && (GetWindowLongA(edit, GWL_STYLE) & WS_VISIBLE) == 0 &&
           !EndDialog((void *) 0x1234, 1);
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/*
 * The classes' names as Windows 95 spells its own, cut to the buffer; the
 * children in the order they were made; enabled and visible as their styles
 * and their parents' say; and a rectangle's right and bottom edges outside it.
 */
static int check_queries(void)
{
    static const RECT rect = {10, 20, 30, 40};
    POINT points[4] = {{10, 20}, {29, 39}, {30, 20}, {10, 40}};
    char names[3][16];
    int lengths[3];

    lengths[0] = GetClassNameA(edit, names[0], sizeof(names[0]));
    lengths[1] = GetClassNameA(button, names[1], 4);
    lengths[2] = GetClassNameA(window, names[2], sizeof(names[2]));
    int named = lengths[0] == 4 && same_text(names[0], "Edit") && lengths[1] == 3 &&
                same_text(names[1], "But") && lengths[2] == 11 &&
                same_text(names[2], "F95_WINDOWS") &&
                GetClassNameA((void *) 0x1234, names[0], sizeof(names[0])) == 0;

    int family = GetWindow(window, GW_CHILD) == edit && GetWindow(edit, GW_HWNDNEXT) == button &&
                 GetWindow(button, GW_HWNDNEXT) == 0 && GetWindow(button, GW_HWNDPREV) == edit &&
                 GetWindow(button, GW_HWNDFIRST) == edit && GetWindow(edit, GW_HWNDLAST) == button &&
                 GetWindow(edit, GW_CHILD) == 0 && GetWindow((void *) 0x1234, GW_CHILD) == 0 &&
                 GetWindow(GetDesktopWindow(), GW_CHILD) == window;

    int enabled = IsWindowEnabled(edit) && !EnableWindow(button, 0) && !IsWindowEnabled(button) &&
                  EnableWindow(button, 1) && IsWindowEnabled(button) &&
                  !IsWindowEnabled((void *) 0x1234);

    int visible = IsWindowVisible(window) && IsWindowVisible(edit) && !IsWindowVisible(button);
    ShowWindow(window, 0);
    visible = visible && !IsWindowVisible(edit) && !IsWindowVisible((void *) 0x1234);
    ShowWindow(window, SW_SHOW);

    int inside = PtInRect(&rect, points[0]) && PtInRect(&rect, points[1]) &&
                 !PtInRect(&rect, points[2]) && !PtInRect(&rect, points[3]) &&
                 !PtInRect((const RECT *) 0x1000, points[0]);

    return named && family && enabled && visible && inside;
}

/*
 * A top-level window made with a parent is owned by that window's
 * top-level window, even when the parent named is a child, and goes when its
 * owner does.
 */
static void *owned[2];

static int check_owned(void)
{
    owned[0] = CreateWindowExA(0, "F95_WINDOWS", "owned", WS_POPUP, 0, 0, 50, 50, window, 0,
                               GetModuleHandleA(0), 0);
    owned[1] = CreateWindowExA(0, "F95_WINDOWS", "by a child", WS_POPUP, 0, 0, 50, 50, edit, 0,
                               GetModuleHandleA(0), 0);

    return owned[0] != 0 && owned[1] != 0 && GetWindow(owned[0], GW_OWNER) == window &&
           GetWindow(owned[1], GW_OWNER) == window && GetWindow(window, GW_OWNER) == 0 &&
           GetWindow(edit, GW_OWNER) == 0;
}

#define MF_BYPOSITION 0x0400U
#define MF_GRAYED 0x0001U
#define SC_CLOSE 0xF060U
#define RDW_INVALIDATE 0x0001U
#define RDW_UPDATENOW 0x0100U
#define RDW_FRAME 0x0400U

/* The caption's right end around the close box, as the screen shows it. */
static unsigned long close_box_pixels(void)
{
    void *dc = GetWindowDC(window);
    unsigned long sum = 0;
    int x;
    int y;

    for (y = 4; y < 22; y++) {
        for (x = 320 - 26; x < 320 - 4; x++) {
            sum = sum * 31 + GetPixel(dc, x, y);
        }
    }
    ReleaseDC(window, dc);
    return sum;
}

/*
 * The system menu as Windows 95 makes it (Q27KMENU): seven items, every one
 * enabled until it first opens, the same copy each time it is asked for, a
 * change that stays, and a fresh copy once reverted. A child has none. The
 * close box grays with Close at once, stays so through the revert, which
 * draws nothing, and is drawn enabled by the frame's next paint.
 */
static int check_system_menu(void)
{
    char text[24];
    unsigned long enabled_box = close_box_pixels();
    void *menu = GetSystemMenu(window, 0);
    int count = GetMenuItemCount(menu);
    unsigned int close_id = GetMenuItemID(menu, 6);
    unsigned int separator = GetMenuState(menu, 5, MF_BYPOSITION);
    int length = GetMenuStringA(menu, SC_CLOSE, text, sizeof(text), 0);
    int short_length = GetMenuStringA(menu, 0, text, 4, MF_BYPOSITION);
    void *again = GetSystemMenu(window, 0);
    unsigned int before = EnableMenuItem(menu, SC_CLOSE, MF_GRAYED);
    unsigned long grayed_box = close_box_pixels();
    unsigned int grayed = GetMenuState(again, SC_CLOSE, 0);
    void *reverted = GetSystemMenu(window, 1);
    unsigned long reverted_box = close_box_pixels();
    void *fresh = GetSystemMenu(window, 0);
    int redrawn = RedrawWindow(window, 0, 0, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    unsigned long repainted_box = close_box_pixels();

    return menu != 0 && count == 7 && close_id == SC_CLOSE && separator == 0x803 &&
           length == 13 && short_length == 3 && text[0] == '&' && text[1] == 'R' &&
           text[3] == '\0' && again == menu && before == 0 && grayed == MF_GRAYED &&
           reverted == 0 && fresh != 0 && GetMenuState(fresh, SC_CLOSE, 0) == 0 &&
           GetMenuItemCount(menu) == -1 && GetSystemMenu(edit, 0) == 0 &&
           grayed_box != enabled_box && reverted_box == grayed_box && redrawn &&
           repainted_box == enabled_box;
}

static void *walked[3];
static int walk_calls;
static int walk_saw_last;

static int __stdcall walk_proc(void *hwnd, long lparam)
{
    walk_calls++;
    if (hwnd == walked[0]) {
        DestroyWindow(walked[2]);
    }
    if (hwnd == walked[2]) {
        walk_saw_last = 1;
    }

    return lparam == 0x77;
}

/*
 * EnumChildWindows lists the children before it calls anyone: one destroyed
 * by the callback before its turn is not called, and the walk still ends
 * with TRUE. A property is the window's until it goes.
 */
static int check_walk(void)
{
    int index;
    int answer;

    for (index = 0; index < 3; index++) {
        walked[index] = CreateWindowExA(0, "F95_WINDOWS", "w", WS_CHILD, 0, 0, 10, 10, window,
                                        (void *) (0x200 + index), GetModuleHandleA(0), 0);
    }
    SetPropA(walked[1], "Walk", (void *) 5);
    answer = EnumChildWindows(window, walk_proc, 0x77);

    int kept = GetPropA(walked[1], "Walk") == (void *) 5;

    DestroyWindow(walked[1]);

    return walked[0] != 0 && walked[2] != 0 && answer == 1 && !walk_saw_last &&
           !IsWindow(walked[2]) && walk_calls >= 2 && kept && GetPropA(walked[1], "Walk") == 0;
}

/* As deep as calls into a program go (THREAD_USER_CALL_DEPTH). */
#define NESTED_DEPTH 24

static void *nested_child;
static long nested_reached;

static int __stdcall nested_proc(void *hwnd, long depth)
{
    if (hwnd != nested_child) {
        return 1;
    }
    if (depth > nested_reached) {
        nested_reached = depth;
    }
    if (depth < NESTED_DEPTH) {
        return EnumChildWindows(window, nested_proc, depth + 1);
    }

    return 1;
}

/*
 * A walk started from a walk's callback, as deep as calls into a program
 * go: each walk keeps its list of windows on the kernel stack meanwhile,
 * whatever the number of windows the system holds.
 */
static int check_nested(void)
{
    int answer;

    nested_child = CreateWindowExA(0, "F95_WINDOWS", "n", WS_CHILD, 0, 0, 10, 10, window,
                                   (void *) 0x300, GetModuleHandleA(0), 0);
    answer = EnumChildWindows(window, nested_proc, 1);
    DestroyWindow(nested_child);

    return nested_child != 0 && answer == 1 && nested_reached == NESTED_DEPTH;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_WINDOWS";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_WINDOWS", "windows", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 24,
                           window, (void *) EDIT_ID, GetModuleHandleA(0), 0);
    button = CreateWindowExA(0, "BUTTON", "b", WS_CHILD, 10, 40, 100, 24, window,
                             (void *) BUTTON_ID, GetModuleHandleA(0), 0);

    if (window != 0 && edit != 0 && button != 0) {
        ShowWindow(window, SW_SHOW);

        if (check_queries()) {
            bits |= APP_USER_WINDOWS_QUERIES;
        }

        if (check_longs()) {
            bits |= APP_USER_WINDOWS_LONGS;
        }
        if (check_subclass()) {
            bits |= APP_USER_WINDOWS_SUBCLASS;
        }
        if (check_items()) {
            bits |= APP_USER_WINDOWS_ITEMS;
        }
        if (check_points()) {
            bits |= APP_USER_WINDOWS_POINTS;
        }
        if (check_activation()) {
            bits |= APP_USER_WINDOWS_ACTIVATION;
        }
        if (check_tabs()) {
            bits |= APP_USER_WINDOWS_TABS;
        }
        if (check_end_dialog()) {
            bits |= APP_USER_WINDOWS_END_DIALOG;
        }
        if (check_system_menu()) {
            bits |= APP_USER_WINDOWS_SYSTEM_MENU;
        }
        if (check_walk()) {
            bits |= APP_USER_WINDOWS_WALK;
        }
        if (check_nested()) {
            bits |= APP_USER_WINDOWS_NESTED;
        }
        int owned_made = check_owned();

        DestroyWindow(window);
        if (owned_made && !IsWindow(owned[0]) && !IsWindow(owned[1])) {
            bits |= APP_USER_WINDOWS_OWNED;
        }
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
