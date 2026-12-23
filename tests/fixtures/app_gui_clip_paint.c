/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a window that clips its children, and its children, are told of their
 * frames and backgrounds inside the calls that place or destroy them, as
 * Q48CCA saw Windows 95 tell its controls' parent and its controls. A child
 * resized and left owing any of itself has its parent erased first: one of a
 * class that redraws is drawn whole, one of another grown in place by part,
 * and one that never painted owes its whole frame again. One with no frame
 * that only shrank, moved or not, takes its pixels with it and is told
 * nothing. What a child's going uncovers of a
 * sibling is repaired at once, after the parent. A child under what its
 * parent owed is told again when the parent is resized. A sibling under a
 * child drawn after its parent is drawn again with it. Every window is told
 * in painting order, a parent before its children and the sibling on top
 * first. A clipping child shown is drawn with its children inside
 * ShowWindow. A popup shown without the activation is erased inside
 * ShowWindow too. A child placed with its pixels refused, or one that is
 * transparent, is drawn whole; one placed with no redraw tells nobody; one
 * owing two strips keeps what lies between them; one hidden takes no part;
 * and what a parent that does not clip still owes comes first. It reports
 * what it found in its exit status (ADR-029).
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax,
                                                unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_BORDER 0x00800000UL
#define WS_EX_TRANSPARENT 0x00000020UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_NCPAINT 0x0085U
#define WM_ERASEBKGND 0x0014U
#define GWL_ID (-12)
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOREDRAW 0x0008U
#define SWP_NOCOPYBITS 0x0100U
#define SWP_NOACTIVATE 0x0010U
#define PM_REMOVE 0x0001U
#define SW_SHOW 5
#define SW_SHOWNOACTIVATE 4
#define COLOR_WINDOW 5
#define CS_VREDRAW 0x0001UL
#define CS_HREDRAW 0x0002UL

#define TOLD_MAX 16
/* NCPAINT for the whole window, by its wParam of 1, and by a region. */
#define NC_WHOLE 1
#define NC_PART 2
#define ERASED 3

/* The popup check_shown_inactive shows, told apart by this id, as it has none. */
#define POPUP_ID 20

/*
 * What one window was told: which window (0 the parent, the popup by
 * POPUP_ID, a child by its id), and what.
 */
typedef struct
{
    long id;
    int what;
} Told;

static void *parent;
static void *popup;
static int telling;
static Told told[TOLD_MAX];
static unsigned int told_count;

static void note(void *hwnd, unsigned int message, unsigned int wparam)
{
    if (!telling || told_count >= TOLD_MAX) {
        return;
    }
    if (message == WM_NCPAINT) {
        told[told_count].what = wparam == 1 ? NC_WHOLE : NC_PART;
    } else if (message == WM_ERASEBKGND) {
        told[told_count].what = ERASED;
    } else {
        return;
    }
    told[told_count].id = hwnd == parent  ? 0
                          : hwnd == popup ? POPUP_ID
                                          : GetWindowLongA(hwnd, GWL_ID);
    told_count++;
}

static long __stdcall told_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    note(hwnd, message, wparam);
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name, unsigned long style)
{
    WNDCLASSA wc;

    wc.style = style;
    wc.lpfnWndProc = (void *) told_proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(0);
    wc.hIcon = 0;
    wc.hCursor = 0;
    wc.hbrBackground = (void *) (COLOR_WINDOW + 1);
    wc.lpszMenuName = 0;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void *child_of(const char *name, long id, int x, int y, int cx, int cy)
{
    return CreateWindowExA(0, name, "", WS_CHILD | WS_VISIBLE, x, y, cx, cy, parent, (void *) id,
                           GetModuleHandleA(0), 0);
}

static void *child(long id, int x, int y, int cx, int cy)
{
    return child_of("F95_CLIP_K", id, x, y, cx, cy);
}

/* Every paint owed, painted, so that nothing is owed before a step. */
static void pump(void)
{
    MSG message;
    int rounds = 0;

    while (rounds++ < 64 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void listen(void)
{
    told_count = 0;
    telling = 1;
}

/* What was told while listening, exactly: pairs of a window and what it was told. */
static int told_exactly(const long *expected, unsigned int pairs)
{
    telling = 0;
    if (told_count != pairs) {
        return 0;
    }
    for (unsigned int index = 0; index < pairs; index++) {
        if (told[index].id != expected[2 * index] || told[index].what != expected[2 * index + 1]) {
            return 0;
        }
    }
    return 1;
}

/*
 * Moved and narrowed, of a class that redraws, as the controls' (Q48CCA): the
 * parent erased first, then the child drawn whole.
 */
static unsigned long check_moved(void)
{
    static const long expected[] = {0, ERASED, 1, NC_WHOLE, 1, ERASED};
    void *k1 = child_of("F95_CLIP_R", 1, 10, 10, 100, 20);

    pump();
    listen();
    SetWindowPos(k1, 0, 20, 15, 80, 20, SWP_NOZORDER | SWP_NOACTIVATE);

    return k1 != 0 && told_exactly(expected, 3) ? APP_GUI_CLIP_MOVED : 0;
}

/* The same of a class that does not: its pixels go with it, and it is told nothing (PROVISIONAL). */
static unsigned long check_moved_kept(void)
{
    static const long expected[] = {0, ERASED};
    void *k9 = child(9, 150, 10, 100, 20);

    pump();
    listen();
    SetWindowPos(k9, 0, 160, 15, 80, 20, SWP_NOZORDER | SWP_NOACTIVATE);

    return k9 != 0 && told_exactly(expected, 1) ? APP_GUI_CLIP_MOVED_KEPT : 0;
}

/* Grown in place, of a class that does not redraw: the parent first, then the child by part. */
static unsigned long check_grown(void *k2)
{
    static const long expected[] = {0, ERASED, 2, NC_PART, 2, ERASED};

    pump();
    listen();
    SetWindowPos(k2, 0, 0, 0, 140, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return told_exactly(expected, 3) ? APP_GUI_CLIP_GROWN : 0;
}

/* Narrowed in place, owing nothing: only the parent, for the strip it left. */
static unsigned long check_shrunk(void *k2)
{
    static const long expected[] = {0, ERASED};

    pump();
    listen();
    SetWindowPos(k2, 0, 0, 0, 100, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return told_exactly(expected, 1) ? APP_GUI_CLIP_SHRUNK : 0;
}

/* Narrowed before it ever painted: it owes all of itself again, frame and all. */
static unsigned long check_never_painted(void)
{
    static const long expected[] = {0, ERASED, 3, NC_WHOLE, 3, ERASED};
    void *k3;

    pump();
    k3 = child(3, 10, 90, 100, 20);
    listen();
    SetWindowPos(k3, 0, 0, 0, 80, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return k3 != 0 && told_exactly(expected, 3) ? APP_GUI_CLIP_NEVER_PAINTED : 0;
}

/* A child above another goes: the parent, then the strip of the one below, inside the call. */
static unsigned long check_uncovered(void)
{
    static const long expected[] = {0, ERASED, 5, NC_PART, 5, ERASED};
    void *k4 = child(4, 10, 130, 60, 20);
    void *k5 = child(5, 50, 130, 60, 20);

    pump();
    listen();
    DestroyWindow(k4);

    return k4 != 0 && k5 != 0 && told_exactly(expected, 3) ? APP_GUI_CLIP_UNCOVERED : 0;
}

/*
 * The parent owes the area under a child, which owes nothing itself; grown,
 * the parent is told its frame and background, then the child is told again.
 */
static unsigned long check_owed_under(void)
{
    static const long expected[] = {0, NC_PART, 0, ERASED, 6, NC_WHOLE, 6, ERASED};
    RECT under = {10, 170, 110, 190};
    void *k6 = child(6, 10, 170, 100, 20);

    pump();
    InvalidateRect(parent, &under, 1);
    listen();
    SetWindowPos(parent, 0, 0, 0, 420, 320, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return k6 != 0 && told_exactly(expected, 4) ? APP_GUI_CLIP_OWED_UNDER : 0;
}

/*
 * A child placed from nothing onto the edge of one above it: the parent,
 * the one above by the part it covers, then the child placed, whole.
 */
static unsigned long check_sibling(void)
{
    static const long expected[] = {0, ERASED, 7, NC_PART, 7, ERASED, 8, NC_WHOLE, 8, ERASED};
    void *k7 = child(7, 10, 210, 100, 20);
    void *k8 = child(8, 0, 0, 0, 0);

    pump();
    listen();
    SetWindowPos(k8, 0, 105, 210, 30, 20, SWP_NOZORDER | SWP_NOACTIVATE);

    return k7 != 0 && k8 != 0 && told_exactly(expected, 5) ? APP_GUI_CLIP_SIBLING : 0;
}

/*
 * A clipping child under a sibling on top of it, owing the area under its
 * own child, grows: the parent, the sibling on top, the child, then its
 * child, in painting order, though its child was found first.
 */
static unsigned long check_paint_order(void)
{
    static const long expected[] = {0,  ERASED, 11, NC_PART, 11, ERASED,   12,
                                    NC_PART, 12, ERASED, 13, NC_WHOLE, 13, ERASED};
    RECT under = {5, 5, 55, 25};
    void *top = child(11, 10, 240, 200, 50);
    void *clipping = CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                                     20, 250, 100, 40, parent, (void *) 12, GetModuleHandleA(0),
                                     0);
    void *inner = clipping != 0
                      ? CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE, 5, 5, 50, 20,
                                        clipping, (void *) 13, GetModuleHandleA(0), 0)
                      : 0;

    pump();
    InvalidateRect(clipping, &under, 1);
    listen();
    SetWindowPos(clipping, 0, 0, 0, 110, 40, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return top != 0 && inner != 0 && told_exactly(expected, 7) ? APP_GUI_CLIP_ORDER : 0;
}

/*
 * A hidden child that clips its children, with a child of its own, shown:
 * inside ShowWindow the parent's background, the child's frame and
 * background, then its child's, as Windows 95 draws a clipping window's
 * children with it (Q44PLACE, show), and so a list view on a page shown is
 * not erased later over the header it paints over (GALLERY).
 */
static unsigned long check_shown_page(void)
{
    static const long expected[] = {0, ERASED, 14, NC_WHOLE, 14, ERASED, 15, NC_WHOLE, 15, ERASED};
    void *page = CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_CLIPCHILDREN, 250, 10, 120, 60,
                                 parent, (void *) 14, GetModuleHandleA(0), 0);
    void *inner = page != 0 ? CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE, 10, 10,
                                              50, 20, page, (void *) 15, GetModuleHandleA(0), 0)
                            : 0;

    pump();
    listen();
    ShowWindow(page, SW_SHOW);

    return inner != 0 && told_exactly(expected, 5) ? APP_GUI_CLIP_SHOWN : 0;
}

/*
 * A hidden popup that does not clip its children, with a visible child,
 * shown without the activation: its frame and its background drawn inside
 * ShowWindow, as a shown window's are, and its child left to its own
 * paint. Paint's thumbnail is such a popup: its view draws from
 * UpdateWindow, and the popup's erase must not wait for its WM_PAINT, over
 * the view.
 */
static unsigned long check_shown_inactive(void)
{
    static const long expected[] = {POPUP_ID, NC_WHOLE, POPUP_ID, ERASED};
    void *inner;

    popup = CreateWindowExA(0, "F95_CLIP_K", "popup", WS_POPUP | WS_CAPTION, 60, 360, 120, 80,
                            parent, 0, GetModuleHandleA(0), 0);
    inner = popup != 0 ? CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE, 0, 0, 60, 30,
                                         popup, (void *) 21, GetModuleHandleA(0), 0)
                       : 0;

    pump();
    listen();
    ShowWindow(popup, SW_SHOWNOACTIVATE);

    unsigned long found = inner != 0 && told_exactly(expected, 2) ? APP_GUI_CLIP_SHOWN_INACTIVE : 0;

    DestroyWindow(popup);
    return found;
}

/* A child of the parent's with styles of its own. */
static void *styled(long id, unsigned long ex_style, unsigned long style, int x, int y, int cx,
                    int cy)
{
    return CreateWindowExA(ex_style, "F95_CLIP_K", "", WS_CHILD | style, x, y, cx, cy, parent,
                           (void *) id, GetModuleHandleA(0), 0);
}

/*
 * SWP_NOCOPYBITS gives the child's pixels up, and one that is transparent
 * has the parent's among its own (PROVISIONAL): either is drawn whole where
 * it goes.
 */
static unsigned long check_not_copied(void)
{
    static const long refused[] = {0, ERASED, 16, NC_WHOLE, 16, ERASED};
    static const long transparent[] = {0, ERASED, 17, NC_WHOLE, 17, ERASED};
    void *k16 = child(16, 250, 100, 40, 20);
    void *k17 = styled(17, WS_EX_TRANSPARENT, WS_VISIBLE, 300, 100, 40, 20);
    int held;

    pump();
    listen();
    SetWindowPos(k16, 0, 255, 105, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    held = told_exactly(refused, 3);
    pump();
    listen();
    SetWindowPos(k17, 0, 305, 105, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    return k16 != 0 && k17 != 0 && told_exactly(transparent, 3) && held ? APP_GUI_CLIP_NOT_COPIED
                                                                        : 0;
}

/* Placed with SWP_NOREDRAW, nobody is told anything: what shows is the caller's to draw. */
static unsigned long check_not_redrawn(void)
{
    void *k18 = child(18, 250, 130, 40, 20);

    pump();
    listen();
    SetWindowPos(k18, 0, 260, 135, 60, 20, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);

    return k18 != 0 && told_exactly(0, 0) ? APP_GUI_CLIP_NOT_REDRAWN : 0;
}

/*
 * A child owing its two ends, and so nothing of its middle, goes with its
 * middle's pixels and is told of its frame by part. One with no client at
 * all that never painted owes all of itself, as any other does.
 */
static unsigned long check_owed_again(void)
{
    static const long ends[] = {0, ERASED, 19, NC_PART, 19, ERASED};
    static const long all[] = {0, ERASED, 22, NC_WHOLE, 22, ERASED};
    RECT left = {0, 0, 10, 20};
    RECT right = {50, 0, 60, 20};
    void *k19 = child(19, 250, 160, 60, 20);
    void *k22;
    int held;

    pump();
    InvalidateRect(k19, &left, 1);
    InvalidateRect(k19, &right, 1);
    listen();
    SetWindowPos(k19, 0, 255, 165, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    held = told_exactly(ends, 3);

    pump();
    k22 = styled(22, 0, WS_VISIBLE | WS_BORDER, 330, 160, 30, 2);
    listen();
    SetWindowPos(k22, 0, 335, 170, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    return k19 != 0 && k22 != 0 && told_exactly(all, 3) && held ? APP_GUI_CLIP_OWED_AGAIN : 0;
}

/* A hidden child over the place another leaves takes none of it: the parent is erased there. */
static unsigned long check_hidden(void)
{
    static const long expected[] = {0, ERASED};
    void *hidden = styled(23, 0, WS_CLIPSIBLINGS, 250, 190, 60, 20);
    void *k24 = child(24, 250, 190, 60, 20);

    pump();
    listen();
    SetWindowPos(k24, 0, 320, 190, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    return hidden != 0 && k24 != 0 && told_exactly(expected, 1) ? APP_GUI_CLIP_HIDDEN : 0;
}

/*
 * A window that does not clip its children still owes itself, and would
 * draw over whatever its child's children draw now: moved, they wait.
 */
static unsigned long check_waits(void)
{
    void *under = child(25, 250, 220, 120, 60);
    void *clipping = under != 0 ? CreateWindowExA(0, "F95_CLIP_K", "",
                                                  WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 5, 5,
                                                  100, 50, under, (void *) 26,
                                                  GetModuleHandleA(0), 0)
                                : 0;
    void *inner = clipping != 0
                      ? CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE, 5, 5, 40, 20,
                                        clipping, (void *) 27, GetModuleHandleA(0), 0)
                      : 0;

    pump();
    InvalidateRect(under, 0, 1);
    listen();
    SetWindowPos(inner, 0, 20, 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    return inner != 0 && told_exactly(0, 0) ? APP_GUI_CLIP_WAITS : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *k2;

    register_class("F95_CLIP_P", 0);
    register_class("F95_CLIP_K", 0);
    register_class("F95_CLIP_R", CS_HREDRAW | CS_VREDRAW);
    parent = CreateWindowExA(0, "F95_CLIP_P", "clip",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 40, 40, 400, 300,
                             0, 0, GetModuleHandleA(0), 0);
    k2 = parent != 0 ? child(2, 10, 50, 100, 20) : 0;
    if (parent == 0 || k2 == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_moved();
    checks |= check_moved_kept();
    checks |= check_grown(k2);
    checks |= check_shrunk(k2);
    checks |= check_never_painted();
    checks |= check_uncovered();
    checks |= check_owed_under();
    checks |= check_sibling();
    checks |= check_paint_order();
    checks |= check_shown_page();
    checks |= check_shown_inactive();
    checks |= check_not_copied();
    checks |= check_not_redrawn();
    checks |= check_owed_again();
    checks |= check_hidden();
    checks |= check_waits();

    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
