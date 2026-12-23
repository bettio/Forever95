/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * CascadeWindows, TileWindows and SHELL32's ArrangeWindows, which Windows 95
 * exports by ordinal only (#184), on Q80SHL's windows, each held to where
 * Windows 95 put them: a1 and a2 sizable, am maximized, an minimized, af with
 * no sizing border, ah hidden; and a parent's children. ArrangeIconicWindows
 * closes a gap in the minimized windows' row. It reports what it found in its
 * exit status (ADR-029).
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
    unsigned int length;
    unsigned int flags;
    unsigned int showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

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
__declspec(dllimport) int __stdcall CloseWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowPlacement(void *hWnd, WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) int __stdcall AdjustWindowRect(RECT *lpRect, unsigned long dwStyle,
                                                     int bMenu);
__declspec(dllimport) int __stdcall ScreenToClient(void *hWnd, POINT *lpPoint);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned short __stdcall CascadeWindows(void *hwndParent, unsigned int wHow,
                                                             const RECT *lpRect, unsigned int cKids,
                                                             void *const *lpKids);
__declspec(dllimport) unsigned short __stdcall TileWindows(void *hwndParent, unsigned int wHow,
                                                          const RECT *lpRect, unsigned int cKids,
                                                          void *const *lpKids);
__declspec(dllimport) unsigned int __stdcall ArrangeIconicWindows(void *hWnd);
/* By ordinal: shell32_arrange.def numbers it and gives it no name, as Windows 95 does. */
__declspec(dllimport) unsigned short __stdcall ArrangeWindows(void *hwndParent, unsigned int wFlags,
                                                             const RECT *lpRect, unsigned int cKids,
                                                             void *const *lpKids);

#define WS_OVERLAPPED 0x00000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_CHILD 0x40000000UL
#define WS_POPUP 0x80000000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define SW_SHOWMAXIMIZED 3
#define SW_SHOWMINNOACTIVE 7
#define SW_RESTORE 9
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define MDITILE_VERTICAL 0x0000U
#define MDITILE_HORIZONTAL 0x0001U
#define MDITILE_SKIPDISABLED 0x0002U
#define COLOR_WINDOW 5

enum
{
    A1,
    A2,
    AM,
    AN,
    AF,
    AH,
    LIST
};

static void *list[LIST];
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *make(unsigned long style, int x, int y, int width, int height, void *parent)
{
    return CreateWindowExA(0, "F95_ARRANGE", "w", style, x, y, width, height, parent, 0,
                           GetModuleHandleA(0), 0);
}

static int at(void *window, long left, long top, long right, long bottom)
{
    RECT rect;

    GetWindowRect(window, &rect);
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/* A child's place in its parent's client. */
static int kid_at(void *parent, void *window, long left, long top, long right, long bottom)
{
    RECT rect;
    POINT corner;
    POINT far;

    GetWindowRect(window, &rect);
    corner.x = rect.left;
    corner.y = rect.top;
    far.x = rect.right;
    far.y = rect.bottom;
    ScreenToClient(parent, &corner);
    ScreenToClient(parent, &far);
    return corner.x == left && corner.y == top && far.x == right && far.y == bottom;
}

/* Every window back where Q80SHL's case started, am maximized again. */
static void reset(void)
{
    SetWindowPos(list[A1], 0, 20, 40, 160, 100, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(list[A2], 0, 60, 80, 160, 100, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(list[AF], 0, 180, 200, 160, 100, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(list[AM], SW_SHOWMAXIMIZED);
    EnableWindow(list[A2], 1);
}

static unsigned long check_desktop(void)
{
    unsigned long checks = 0;
    RECT rect = {80, 60, 560, 400};
    unsigned short placed;

    reset();
    CALL(placed = CascadeWindows(0, 0, 0, LIST, list));
    if (placed == 4 && at(list[A1], 66, 66, 574, 390) && at(list[A2], 44, 44, 552, 368) &&
        at(list[AF], 0, 0, 160, 100) && at(list[AM], 100, 120, 260, 220)) {
        checks |= APP_ARRANGE_CASCADE;
    }

    reset();
    EnableWindow(list[A2], 0);
    CALL(placed = CascadeWindows(0, MDITILE_SKIPDISABLED, &rect, LIST, list));
    if (placed == 3 && at(list[A1], 124, 104, 494, 334) && at(list[A2], 60, 80, 220, 180) &&
        at(list[AF], 80, 60, 240, 160)) {
        checks |= APP_ARRANGE_CASCADE_RECT;
    }

    reset();
    CALL(placed = TileWindows(0, MDITILE_HORIZONTAL, 0, LIST, list));
    if (placed == 4 && at(list[A1], 0, 0, 320, 228) && at(list[A2], 0, 228, 320, 456) &&
        at(list[AF], 320, 228, 480, 328) && at(list[AM], 100, 120, 260, 220)) {
        checks |= APP_ARRANGE_TILE;
    }

    reset();
    EnableWindow(list[A2], 0);
    CALL(placed = TileWindows(0, MDITILE_VERTICAL | MDITILE_SKIPDISABLED, &rect, LIST, list));
    if (placed == 3 && at(list[A1], 80, 60, 240, 400) && at(list[AF], 400, 60, 560, 160)) {
        checks |= APP_ARRANGE_TILE_SKIP;
    }

    reset();
    CALL(placed = ArrangeWindows(0, 0, 0, LIST, list));
    if (placed == 4 && at(list[A1], 0, 0, 640, 80) && at(list[A2], 0, 80, 640, 120) &&
        at(list[AM], 0, 120, 640, 210) && at(list[AF], 180, 200, 340, 300)) {
        checks |= APP_ARRANGE_WINDOWS;
    }

    /* A popup, sizable as it is, is left where it is and not counted (PROVISIONAL). */
    void *pair[2];

    reset();
    pair[0] = list[A1];
    pair[1] = make(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_VISIBLE, 300, 300, 160, 100, 0);
    CALL(placed = ArrangeWindows(0, 0, 0, 2, pair));
    if (placed == 1 && at(pair[1], 300, 300, 460, 400)) {
        checks |= APP_ARRANGE_POPUP;
    }
    DestroyWindow(pair[1]);

    return checks;
}

/*
 * A parent whose client is 412x293, 104 pixels in from the screen's edge, as
 * Q80SHL's was: k1 and k2 sizable, k3 minimized, k4 hidden.
 */
static unsigned long check_kids(void)
{
    unsigned long checks = 0;
    RECT frame = {104, 120, 104 + 412, 120 + 293};
    void *parent;
    void *k1;
    void *k2;
    void *k3;
    unsigned short tiled;
    unsigned short cascaded;
    unsigned short arranged;

    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, 0);
    parent = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, frame.left, frame.top,
                  frame.right - frame.left, frame.bottom - frame.top, 0);
    k1 = make(WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, 10, 10, 120, 80, parent);
    k2 = make(WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, 40, 40, 120, 80, parent);
    k3 = make(WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, 70, 70, 120, 80, parent);
    make(WS_CHILD | WS_OVERLAPPEDWINDOW, 100, 100, 120, 80, parent);
    CloseWindow(k3);

    CALL(tiled = TileWindows(parent, MDITILE_VERTICAL, 0, 0, 0));
    if (tiled == 2 && kid_at(parent, k1, 0, 0, 206, 269) && kid_at(parent, k2, 206, 0, 412, 269)) {
        checks |= APP_ARRANGE_KIDS;
    }

    CALL(cascaded = CascadeWindows(parent, 0, 0, 0, 0));
    if (cascaded == 2 && kid_at(parent, k2, 0, 0, 324, 181) &&
        kid_at(parent, k1, 22, 22, 346, 203)) {
        checks |= APP_ARRANGE_KIDS_CASCADE;
    }

    SetWindowPos(k1, 0, 10, 10, 120, 80, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(k2, 0, 40, 40, 120, 80, SWP_NOZORDER | SWP_NOACTIVATE);
    CALL(arranged = ArrangeWindows(parent, 0, 0, 0, 0));
    if (arranged == 2 && kid_at(parent, k1, 0, 0, 189, 293) &&
        kid_at(parent, k2, 189, 0, 412, 293)) {
        checks |= APP_ARRANGE_WINDOWS_KIDS;
    }

    DestroyWindow(parent);

    return checks;
}

/* A parent's scroll bars take none of the room its children are tiled in. */
static unsigned long check_barred(void)
{
    RECT frame = {104, 120, 104 + 412, 120 + 293};
    void *parent;
    void *k1;
    void *k2;
    unsigned short tiled;
    int right;

    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, 0);
    parent = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL,
                  frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top, 0);
    k1 = make(WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, 10, 10, 120, 80, parent);
    k2 = make(WS_CHILD | WS_VISIBLE | WS_OVERLAPPEDWINDOW, 40, 40, 120, 80, parent);
    CALL(tiled = TileWindows(parent, MDITILE_VERTICAL, 0, 0, 0));
    right = tiled == 2 && kid_at(parent, k1, 0, 0, 206, 293) && kid_at(parent, k2, 206, 0, 412, 293);
    DestroyWindow(parent);

    return right ? APP_ARRANGE_BARRED : 0;
}

/* Three minimized windows, the middle one restored: ArrangeIconicWindows closes the gap. */
static unsigned long check_iconic(void)
{
    WINDOWPLACEMENT place;
    void *first = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 10, 100, 60, 0);
    void *middle = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 310, 20, 100, 60, 0);
    void *last = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 320, 30, 100, 60, 0);
    unsigned int arranged;
    int before;
    int closed;

    CloseWindow(first);
    CloseWindow(middle);
    CloseWindow(last);
    ShowWindow(middle, SW_RESTORE);
    place.length = sizeof(place);
    GetWindowPlacement(last, &place);
    before = place.ptMinPosition.x;

    CALL(arranged = ArrangeIconicWindows(0));
    GetWindowPlacement(last, &place);
    closed = arranged == 3 && before > place.ptMinPosition.x &&
             at(last, place.ptMinPosition.x, place.ptMinPosition.y, place.ptMinPosition.x + 160,
                place.ptMinPosition.y + 24);

    DestroyWindow(first);
    DestroyWindow(middle);
    DestroyWindow(last);

    return closed ? APP_ARRANGE_ICONIC : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_ARRANGE";
    RegisterClassA(&window_class);

    list[A1] = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 40, 160, 100, 0);
    list[A2] = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 80, 160, 100, 0);
    list[AM] = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 120, 160, 100, 0);
    list[AN] = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 140, 160, 160, 100, 0);
    ShowWindow(list[AN], SW_SHOWMINNOACTIVE);
    list[AF] = make(WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 180, 200, 160, 100, 0);
    list[AH] = make(WS_OVERLAPPEDWINDOW, 220, 240, 160, 100, 0);

    checks |= check_desktop();
    checks |= check_kids();
    checks |= check_barred();
    checks |= check_iconic();

    for (int index = 0; index < LIST; index++) {
        DestroyWindow(list[index]);
    }
    if (stack_balanced) {
        checks |= APP_ARRANGE_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
