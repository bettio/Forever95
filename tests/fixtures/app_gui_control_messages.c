/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What Windows 95's 4.70 common controls ask of the window system, answered as
 * Q48CCA saw Windows 95 answer it: a control asks its parent at creation
 * which form its notices take, and DefWindowProcA says ANSI; a control that
 * changes its own style, as the progress bar does in its WM_CREATE, is told
 * before and after; a property set by its name is found by the name's
 * global atom, as COMCTL32's subclassing reads the one it set; a control's
 * frame is what it made itself in WM_NCCREATE, and after WM_CREATE it is
 * told its new size and its old place; a child that goes is told it is
 * hidden first; a child placed is told it is activated once its frame is
 * calculated; and a static edge is drawn outside a thin border. It reports
 * what it found in its exit status (ADR-029).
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
    void *hwndFrom;
    unsigned int idFrom;
    unsigned int code;
} NMHDR;

typedef struct
{
    unsigned long styleOld;
    unsigned long styleNew;
} STYLESTRUCT;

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
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall SetPropA(void *hWnd, const char *lpString, void *hData);
__declspec(dllimport) void *__stdcall GetPropA(void *hWnd, const char *lpString);
__declspec(dllimport) void *__stdcall RemovePropA(void *hWnd, const char *lpString);
__declspec(dllimport) unsigned short __stdcall GlobalAddAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall GlobalFindAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall GlobalDeleteAtom(unsigned short nAtom);

#define MAKEINTATOM(atom) ((const char *) (unsigned long) (unsigned short) (atom))
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);

#define WM_CREATE 0x0001U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_SHOWWINDOW 0x0018U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_NCCREATE 0x0081U
#define WM_CHILDACTIVATE 0x0022U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCALCSIZE 0x0083U
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_FRAMECHANGED 0x0020U
#define WM_NOTIFY 0x004EU
#define WM_NOTIFYFORMAT 0x0055U
#define WM_STYLECHANGING 0x007CU
#define WM_STYLECHANGED 0x007DU
#define GWL_EXSTYLE (-20)
#define GWL_STYLE (-16)
#define GWL_ID (-12)
#define GWL_USERDATA (-21)
#define WS_EX_STATICEDGE 0x00020000UL
#define NF_QUERY 3
#define NF_REQUERY 4
#define NFR_ANSI 1
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define NM_CLICK (-2)

#define SEEN_MAX 8

/* What a style window was told: the message, its index, the structure, and its style then. */
typedef struct
{
    unsigned int message;
    unsigned int index;
    unsigned long old_style;
    unsigned long new_style;
    unsigned long style_then;
} Seen;

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned long formats_asked;
static Seen seen[SEEN_MAX];
static unsigned int seen_count;
static unsigned long created_seen;
static int rewrite;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_NOTIFYFORMAT) {
        formats_asked++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/*
 * A window that records what it is told of its style changes. In its
 * WM_CREATE it gives itself WS_EX_STATICEDGE as COMCTL32's progress bar does,
 * and with rewrite set it adds 0x0002 to whatever style it is about to get.
 */
static long __stdcall style_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if (message == WM_CREATE) {
        SetWindowLongA(hwnd, GWL_EXSTYLE, (long) WS_EX_STATICEDGE);
        created_seen = seen_count;
        return 0;
    }
    if ((message == WM_STYLECHANGING || message == WM_STYLECHANGED) && lparam != 0) {
        STYLESTRUCT *change = (STYLESTRUCT *) lparam;

        if (message == WM_STYLECHANGING && rewrite) {
            change->styleNew |= 0x0002UL;
        }
        if (seen_count < SEEN_MAX) {
            seen[seen_count].message = message;
            seen[seen_count].index = wparam;
            seen[seen_count].old_style = change->styleOld;
            seen[seen_count].new_style = change->styleNew;
            seen[seen_count].style_then = (unsigned long) GetWindowLongA(hwnd, (int) wparam);
        }
        seen_count++;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int seen_is(unsigned int at, unsigned int message, int index, unsigned long old_style,
                   unsigned long new_style, unsigned long style_then)
{
    return at < SEEN_MAX && seen[at].message == message && seen[at].index == (unsigned int) index &&
           seen[at].old_style == old_style && seen[at].new_style == new_style &&
           seen[at].style_then == style_then;
}

/* A control that gives itself a client edge in WM_NCCREATE and answers it alone, as the hot key does. */
static long __stdcall edged_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_NCCREATE) {
        SetWindowLongA(hwnd, GWL_EXSTYLE,
                       GetWindowLongA(hwnd, GWL_EXSTYLE) | (long) WS_EX_CLIENTEDGE);
        return 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long last_move;
static long last_size;

/* A control that gives itself a static edge in WM_CREATE, as the progress bar does. */
static long __stdcall framed_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CREATE) {
        SetWindowLongA(hwnd, GWL_EXSTYLE,
                       GetWindowLongA(hwnd, GWL_EXSTYLE) | (long) WS_EX_STATICEDGE);
        SetWindowPos(hwnd, 0, 0, 0, 0, 0,
                     SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        return 0;
    }
    if (message == WM_MOVE) {
        last_move = lparam;
    } else if (message == WM_SIZE) {
        last_size = lparam;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

#define SEEN_GOING_MAX 4

static unsigned int going[SEEN_GOING_MAX];
static unsigned long going_flags[SEEN_GOING_MAX];
static unsigned int going_count;

/* A window that writes down how it is told it goes: WM_SHOWWINDOW, then the placement. */
static long __stdcall going_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if ((message == WM_SHOWWINDOW || message == WM_WINDOWPOSCHANGING) &&
        going_count < SEEN_GOING_MAX) {
        going[going_count] = message;
        going_flags[going_count] = message == WM_SHOWWINDOW
                                       ? wparam
                                       : ((const WINDOWPOS *) lparam)->flags;
        going_count++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

#define ORDER_MAX 8

static unsigned int order[ORDER_MAX];
static unsigned int order_count;

/* A window that writes down the placement messages it gets, in order. */
static long __stdcall order_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if ((message == WM_WINDOWPOSCHANGING || message == WM_NCCALCSIZE ||
         message == WM_CHILDACTIVATE || message == WM_WINDOWPOSCHANGED) &&
        order_count < ORDER_MAX) {
        order[order_count++] = message;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA wc;

    wc.style = 0;
    wc.lpfnWndProc = procedure;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(0);
    wc.hIcon = 0;
    wc.hCursor = 0;
    wc.hbrBackground = 0;
    wc.lpszMenuName = 0;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/*
 * Asked, an ANSI window says so, whether DefWindowProcA is called directly or
 * a control's question reaches it through the parent's own procedure; the
 * control names itself in wParam.
 */
static unsigned long check_format(void *parent, void *child)
{
    long direct;
    long sent;

    CALL(direct = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_QUERY));
    CALL(sent = SendMessageA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_QUERY));

    return direct == NFR_ANSI && sent == NFR_ANSI && formats_asked == 1
               ? APP_GUI_CTLMSG_FORMAT_QUERY
               : 0;
}

/* Anything else it is asked answers nothing, and so does a notice nobody handles. */
static unsigned long check_format_other(void *parent, void *child)
{
    NMHDR header;
    long requery;
    long none;
    long notice;

    header.hwndFrom = child;
    header.idFrom = 7;
    header.code = (unsigned int) NM_CLICK;
    CALL(requery = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, NF_REQUERY));
    CALL(none = DefWindowProcA(parent, WM_NOTIFYFORMAT, (unsigned int) child, 0));
    CALL(notice = DefWindowProcA(parent, WM_NOTIFY, 7, (long) &header));

    return requery == 0 && none == 0 && notice == 0 ? APP_GUI_CTLMSG_FORMAT_OTHER : 0;
}

/*
 * Told in its WM_CREATE: both messages come before CREATE returns, with the
 * extended style as it was, then as it is, and the window's own style
 * changing between them.
 */
static unsigned long check_style_in_create(void *style_window)
{
    return style_window != 0 && created_seen == 2 && seen_count == 2 &&
                   seen_is(0, WM_STYLECHANGING, GWL_EXSTYLE, 0, WS_EX_STATICEDGE, 0) &&
                   seen_is(1, WM_STYLECHANGED, GWL_EXSTYLE, 0, WS_EX_STATICEDGE,
                           WS_EX_STATICEDGE) &&
                   GetWindowLongA(style_window, GWL_EXSTYLE) == (long) WS_EX_STATICEDGE
               ? APP_GUI_CTLMSG_STYLE_IN_CREATE
               : 0;
}

/* The window style the same way, and the old value answered. */
static unsigned long check_style_window(void *style_window)
{
    unsigned long before = (unsigned long) GetWindowLongA(style_window, GWL_STYLE);
    long answered;

    seen_count = 0;
    CALL(answered = SetWindowLongA(style_window, GWL_STYLE, (long) (before | 0x0001UL)));

    return (unsigned long) answered == before && seen_count == 2 &&
                   seen_is(0, WM_STYLECHANGING, GWL_STYLE, before, before | 0x0001UL, before) &&
                   seen_is(1, WM_STYLECHANGED, GWL_STYLE, before, before | 0x0001UL,
                           before | 0x0001UL)
               ? APP_GUI_CTLMSG_STYLE_WINDOW
               : 0;
}

/* A new style written into the structure is the one kept, and the one told after. */
static unsigned long check_style_rewritten(void *style_window)
{
    unsigned long before = (unsigned long) GetWindowLongA(style_window, GWL_STYLE);
    unsigned long after;

    seen_count = 0;
    rewrite = 1;
    CALL(SetWindowLongA(style_window, GWL_STYLE, (long) (before | 0x0004UL)));
    rewrite = 0;
    after = (unsigned long) GetWindowLongA(style_window, GWL_STYLE);

    return after == (before | 0x0006UL) && seen_count == 2 &&
                   seen_is(1, WM_STYLECHANGED, GWL_STYLE, before, before | 0x0006UL, after)
               ? APP_GUI_CTLMSG_STYLE_REWRITTEN
               : 0;
}

/* Other longs are changed without a word. */
static unsigned long check_other_longs(void *style_window)
{
    seen_count = 0;
    CALL(SetWindowLongA(style_window, GWL_ID, 9));
    CALL(SetWindowLongA(style_window, GWL_USERDATA, 0x1234));

    return seen_count == 0 && GetWindowLongA(style_window, GWL_ID) == 9 &&
                   GetWindowLongA(style_window, GWL_USERDATA) == 0x1234
               ? APP_GUI_CTLMSG_OTHER_LONGS
               : 0;
}

/*
 * Set by name, found by the name's global atom, which the setting made; set
 * by a global atom, found by its name, in any case.
 */
static unsigned long check_property_atoms(void *window)
{
    unsigned short made;
    unsigned short own = GlobalAddAtomA("F95Other");
    void *by_atom;
    void *by_name;

    CALL(SetPropA(window, "F95SubclassInfo", (void *) 0x1234));
    made = GlobalFindAtomA("F95SubclassInfo");
    CALL(by_atom = GetPropA(window, MAKEINTATOM(made)));
    CALL(SetPropA(window, MAKEINTATOM(own), (void *) 0x5678));
    CALL(by_name = GetPropA(window, "f95OTHER"));

    return made >= 0xC000 && by_atom == (void *) 0x1234 && own >= 0xC000 &&
                   by_name == (void *) 0x5678
               ? APP_GUI_CTLMSG_PROP_ATOMS
               : 0;
}

/*
 * The reference a name's property holds goes with it, taken off or with its
 * window, while a program's own reference stays (PROVISIONAL: NT's counts).
 */
static unsigned long check_property_references(void *window, void *doomed)
{
    unsigned short own = GlobalFindAtomA("F95Other");
    void *taken;

    CALL(taken = RemovePropA(window, MAKEINTATOM(GlobalFindAtomA("F95SubclassInfo"))));
    unsigned short after_remove = GlobalFindAtomA("F95SubclassInfo");

    CALL(RemovePropA(window, "F95Other"));
    unsigned short own_kept = GlobalFindAtomA("F95Other");

    GlobalDeleteAtom(own);

    CALL(SetPropA(doomed, "F95Doomed", (void *) 1));
    unsigned short doomed_atom = GlobalFindAtomA("F95Doomed");

    DestroyWindow(doomed);

    return taken == (void *) 0x1234 && after_remove == 0 && own_kept == own &&
                   GlobalFindAtomA("F95Other") == 0 && doomed_atom != 0 &&
                   GlobalFindAtomA("F95Doomed") == 0
               ? APP_GUI_CTLMSG_PROP_REFERENCES
               : 0;
}

/* The client is reckoned from the styles WM_NCCREATE left: a border and a client edge. */
static unsigned long check_nccreate_frame(void *parent)
{
    RECT client = {0, 0, 0, 0};
    void *edged = CreateWindowExA(0, "F95_CTLMSG_E", "", WS_CHILD | WS_BORDER, 20, 20, 160, 22,
                                  parent, (void *) 9, GetModuleHandleA(0), 0);

    if (edged != 0) {
        GetClientRect(edged, &client);
        DestroyWindow(edged);
    }

    return edged != 0 && client.right == 154 && client.bottom == 16 ? APP_GUI_CTLMSG_NCCREATE_FRAME
                                                                     : 0;
}

/* Told its new size, inside its new edge, and the place it had before WM_CREATE. */
static unsigned long check_create_move(void *parent)
{
    void *framed = CreateWindowExA(0, "F95_CTLMSG_F", "", WS_CHILD | WS_BORDER, 20, 50, 300, 18,
                                   parent, (void *) 10, GetModuleHandleA(0), 0);

    if (framed != 0) {
        DestroyWindow(framed);
    }

    return framed != 0 && last_size == ((14L << 16) | 296) && last_move == ((51L << 16) | 21)
               ? APP_GUI_CTLMSG_CREATE_MOVE
               : 0;
}

/* A visible child is told it is hidden before it goes; a top-level window is not. */
static unsigned long check_destroy_hidden(void *parent)
{
    void *child = CreateWindowExA(0, "F95_CTLMSG_G", "", WS_CHILD | WS_VISIBLE, 10, 100, 40, 20,
                                  parent, (void *) 11, GetModuleHandleA(0), 0);
    int child_told;
    int top_told;

    going_count = 0;
    DestroyWindow(child);
    child_told = going_count == 2 && going[0] == WM_SHOWWINDOW && going_flags[0] == 0 &&
                 going[1] == WM_WINDOWPOSCHANGING && going_flags[1] == 0x97;

    void *top = CreateWindowExA(0, "F95_CTLMSG_G", "", WS_POPUP | WS_VISIBLE, 300, 300, 40, 20, 0,
                                0, GetModuleHandleA(0), 0);
    going_count = 0;
    DestroyWindow(top);
    top_told = going_count >= 1 && going[0] == WM_WINDOWPOSCHANGING;

    return child != 0 && top != 0 && child_told && top_told ? APP_GUI_CTLMSG_DESTROY_HIDDEN : 0;
}

/*
 * A child given a new size is told it is activated after its frame is
 * calculated; one only moved, with no frame to calculate, right after it
 * is asked.
 */
static unsigned long check_child_activate(void *parent)
{
    void *child = CreateWindowExA(0, "F95_CTLMSG_O", "", WS_CHILD, 10, 130, 40, 20, parent,
                                  (void *) 12, GetModuleHandleA(0), 0);
    int sized;
    int moved;

    order_count = 0;
    SetWindowPos(child, 0, 0, 0, 60, 30, SWP_NOMOVE | SWP_NOZORDER);
    sized = order_count == 4 && order[0] == WM_WINDOWPOSCHANGING && order[1] == WM_NCCALCSIZE &&
            order[2] == WM_CHILDACTIVATE && order[3] == WM_WINDOWPOSCHANGED;

    order_count = 0;
    SetWindowPos(child, 0, 15, 135, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    moved = order_count == 3 && order[0] == WM_WINDOWPOSCHANGING &&
            order[1] == WM_CHILDACTIVATE && order[2] == WM_WINDOWPOSCHANGED;

    DestroyWindow(child);

    return child != 0 && sized && moved ? APP_GUI_CTLMSG_CHILD_ACTIVATE : 0;
}

/*
 * A thin border inside a static edge, as the vertical progress bar shows on
 * Windows 95: going out from the client, black, then the edge's white below
 * and right, its grey above and left.
 */
static unsigned long check_static_edge(void)
{
    void *shown = CreateWindowExA(0, "F95_CTLMSG_C", "", WS_POPUP | WS_VISIBLE, 400, 300, 120, 80,
                                  0, 0, GetModuleHandleA(0), 0);
    void *edged = CreateWindowExA(WS_EX_STATICEDGE, "F95_CTLMSG_C", "",
                                  WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 40, 30, shown,
                                  (void *) 13, GetModuleHandleA(0), 0);
    void *dc;
    int right;
    int bottom;
    int top_left;

    if (shown == 0 || edged == 0) {
        return 0;
    }
    UpdateWindow(shown);
    dc = GetWindowDC(edged);
    right = GetPixel(dc, 39, 15) == 0x00FFFFFFUL && GetPixel(dc, 38, 15) == 0;
    bottom = GetPixel(dc, 20, 29) == 0x00FFFFFFUL && GetPixel(dc, 20, 28) == 0;
    top_left = GetPixel(dc, 0, 15) == 0x00808080UL && GetPixel(dc, 1, 15) == 0 &&
               GetPixel(dc, 20, 0) == 0x00808080UL && GetPixel(dc, 20, 1) == 0;
    ReleaseDC(edged, dc);
    DestroyWindow(shown);

    return right && bottom && top_left ? APP_GUI_CTLMSG_STATIC_EDGE : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *parent;
    void *child;
    void *style_window;

    register_class("F95_CTLMSG_P", (void *) parent_proc);
    register_class("F95_CTLMSG_C", (void *) DefWindowProcA);
    register_class("F95_CTLMSG_S", (void *) style_proc);
    register_class("F95_CTLMSG_E", (void *) edged_proc);
    register_class("F95_CTLMSG_F", (void *) framed_proc);
    register_class("F95_CTLMSG_G", (void *) going_proc);
    register_class("F95_CTLMSG_O", (void *) order_proc);
    parent = CreateWindowExA(0, "F95_CTLMSG_P", "p", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    child = parent != 0 ? CreateWindowExA(0, "F95_CTLMSG_C", "", WS_CHILD, 10, 10, 50, 20, parent,
                                          (void *) 7, GetModuleHandleA(0), 0)
                        : 0;
    if (parent == 0 || child == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_format(parent, child);
    checks |= check_format_other(parent, child);
    checks |= check_nccreate_frame(parent);
    checks |= check_create_move(parent);
    checks |= check_destroy_hidden(parent);
    checks |= check_child_activate(parent);
    checks |= check_static_edge();

    style_window = CreateWindowExA(0, "F95_CTLMSG_S", "", WS_CHILD, 10, 40, 50, 20, parent,
                                   (void *) 8, GetModuleHandleA(0), 0);
    checks |= check_style_in_create(style_window);
    if (style_window != 0) {
        checks |= check_style_window(style_window);
        checks |= check_style_rewritten(style_window);
        checks |= check_other_longs(style_window);
        checks |= check_property_atoms(style_window);
        checks |= check_property_references(style_window, child);
    }
    if (stack_balanced) {
        checks |= APP_GUI_CTLMSG_STACK_BALANCE;
    }

    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
