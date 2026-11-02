/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * The small USER32 surface that Windows 95's accessories call and the
 * window system does not have yet: rectangles, questions about windows,
 * enumeration, properties, class longs, placement, the last message's
 * position and time, menus built at run time, and case conversion.
 *
 * Window m is a WS_OVERLAPPEDWINDOW at 40,40 300x200 whose class has 8
 * class extra bytes; it owns the step timer. Its children: c (id 5) with a
 * grandchild g (id 6), d (id 7) made WS_DISABLED, h (id 8) never shown. o
 * is a captioned pop-up owned by m, shown at once (so it is activated).
 *
 * Phases:
 *   - rects: every rectangle call on ordinary, empty, inverted, disjoint,
 *     contained and overlapping input; the answer and the rectangle out;
 *   - tree: GetParent, IsChild, GetWindowThreadProcessId,
 *     GetWindowTextLengthA, FindWindowA, MapWindowPoints, WindowFromPoint;
 *   - enum: EnumWindows (only the probe's windows are printed, with their
 *     rank among themselves) and EnumChildWindows, both to the end and
 *     stopped early;
 *   - activation: SetActiveWindow both ways, BringWindowToTop,
 *     GetForegroundWindow;
 *   - class: GetClassLongA for every index, SetClassLongA, and the erase a
 *     new background brush gives;
 *   - props: SetPropA/GetPropA/RemovePropA by string and by integer atom;
 *   - place: Get/SetWindowPlacement, maximized and back;
 *   - msgpos: GetMessagePos/GetMessageTime for a posted message and for a
 *     mouse move;
 *   - menus: a bar and popups made with CreateMenu/CreatePopupMenu and
 *     AppendMenuA, set with SetMenu, changed with InsertMenuA, ModifyMenuA,
 *     DeleteMenu and RemoveMenu, read back item by item, GetMenuItemInfoA,
 *     SetMenuDefaultItem, and the bar as pixels;
 *   - chars: CharUpperBuffA and CharLowerA, both forms.
 * Pixels use Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Menu text is drawn in the reference machine's font, so those rows only
 * describe that machine.
 */

#include "PROBE.H"

#define Q29_SCREEN_W 640
#define Q29_SCREEN_H 480
#define Q29_TICK_MS 400
#define Q29_TIMER 1

#define Q29_POSTED (WM_USER + 9)
#define Q29_STRIP 72
#define Q29_FIELD 24

/* Spelled here: newer than the VC++ 2.0 headers. */
#define Q29_MIIM_STATE 0x00000001
#define Q29_MIIM_ID 0x00000002
#define Q29_MIIM_SUBMENU 0x00000004
#define Q29_MIIM_CHECKMARKS 0x00000008
#define Q29_MIIM_TYPE 0x00000010
#define Q29_MIIM_DATA 0x00000020
#define Q29_MF_DEFAULT 0x00001000
#define Q29_GCL_HICONSM (-34)

typedef struct Q29MenuItemInfo
{
    UINT cbSize;
    UINT fMask;
    UINT fType;
    UINT fState;
    UINT wID;
    HMENU hSubMenu;
    HBITMAP hbmpChecked;
    HBITMAP hbmpUnchecked;
    DWORD dwItemData;
    LPSTR dwTypeData;
    UINT cch;
} Q29MenuItemInfo;

__declspec(dllimport) BOOL WINAPI GetMenuItemInfoA(HMENU menu, UINT item, BOOL by_position,
                                                   Q29MenuItemInfo *info);
__declspec(dllimport) BOOL WINAPI SetMenuDefaultItem(HMENU menu, UINT item, UINT by_position);

#define Q29_ID_C 5
#define Q29_ID_G 6
#define Q29_ID_D 7
#define Q29_ID_H 8

#define Q29_ID_NEW 0x101
#define Q29_ID_OPEN 0x102
#define Q29_ID_EXIT 0x103
#define Q29_ID_UNDO 0x201
#define Q29_ID_CUT 0x202
#define Q29_ID_INSERTED 0x203
#define Q29_ID_BEFORE 0x204
#define Q29_ID_MODIFIED 0x205
#define Q29_ID_FAR 0x206
#define Q29_ID_HELP 0x301

static LRESULT CALLBACK q29_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static HINSTANCE q29_instance;
static HWND q29_m;
static HWND q29_c;
static HWND q29_g;
static HWND q29_d;
static HWND q29_h;
static HWND q29_o;
static HMENU q29_bar;
static HMENU q29_file;
static HMENU q29_edit;
static const char *q29_next_name;
static int q29_step;
static int q29_dispatching;
static int q29_timer_on;
static int q29_in_tick;
static int q29_want_pos;
static int q29_enum_rank;
static int q29_enum_stop;
static DWORD q29_posted_time;

static DWORD q29_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q29_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q29_absolute(x, Q29_SCREEN_W),
                q29_absolute(y, Q29_SCREEN_H), 0, 0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q29_park_pointer(void)
{
    q29_move(Q29_SCREEN_W - 1, Q29_SCREEN_H - 1);
}

static void q29_arm(void)
{
    if (!q29_timer_on && !q29_in_tick) {
        SetTimer(q29_m, Q29_TIMER, Q29_TICK_MS, NULL);
        q29_timer_on = 1;
    }
}

static void q29_disarm(void)
{
    if (q29_timer_on) {
        KillTimer(q29_m, Q29_TIMER);
        q29_timer_on = 0;
    }
}

typedef struct Q29Colour
{
    COLORREF colour;
    char code;
} Q29Colour;

static const Q29Colour q29_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q29_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q29_colours) / sizeof(q29_colours[0]); index++) {
        if (q29_colours[index].colour == colour) {
            return q29_colours[index].code;
        }
    }
    return '?';
}

/* @p rows rows of the screen, 72 columns wide, from @p left, @p top. */
static void q29_strip(const char *name, long left, long top, long rows)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q29_FIELD + 1];
    HDC dc = GetDC(NULL);
    long y;
    long start;
    long index;

    for (y = 0; y < rows; y++) {
        COLORREF unknown = 0;
        int has_unknown = 0;

        probe_start("px");
        probe_str("f", name);
        probe_s32("y", y);
        for (start = 0; start < Q29_STRIP; start += Q29_FIELD) {
            for (index = 0; index < Q29_FIELD; index++) {
                COLORREF colour = GetPixel(dc, left + start + index, top + y);

                field[index] = q29_colour_char(colour);
                if (field[index] == '?' && !has_unknown) {
                    unknown = colour;
                    has_unknown = 1;
                }
            }
            field[index] = '\0';
            probe_str(keys[start / Q29_FIELD], field);
        }
        probe_end();
        if (has_unknown) {
            probe_start("pxq");
            probe_str("f", name);
            probe_s32("y", y);
            probe_hex("c", (DWORD) unknown);
            probe_end();
        }
    }
    ReleaseDC(NULL, dc);
}

/* m's menu bar: the rows between the caption and the client, and one more. */
static void q29_strip_bar(const char *name)
{
    RECT window;
    POINT client;

    GetWindowRect(q29_m, &window);
    client.x = 0;
    client.y = 0;
    ClientToScreen(q29_m, &client);
    probe_start("bar");
    probe_str("f", name);
    probe_s32("top", client.y - window.top);
    probe_end();
    q29_strip(name, window.left, client.y - 21, 22);
}

/* Who has the focus and the activation, and the top window. */
static void q29_state(const char *name)
{
    probe_start("state");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_window("fore", GetForegroundWindow());
    probe_window("top", GetTopWindow(NULL));
    probe_end();
}

static void q29_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

/* A rectangle out of a call, after a fill that shows what the call left alone. */
static void q29_poison(RECT *rect)
{
    q29_set_rect(rect, 77, 77, 77, 77);
}

static void q29_rect_line(const char *name, long answer, const RECT *rect)
{
    probe_start("rect");
    probe_str("f", name);
    probe_s32("r", answer);
    if (rect != NULL) {
        probe_rect("out", rect);
    }
    probe_end();
}

static void q29_intersect(const char *name, const RECT *a, const RECT *b)
{
    RECT out;
    BOOL answer;

    q29_poison(&out);
    answer = IntersectRect(&out, a, b);
    q29_rect_line(name, (long) answer, &out);
}

static void q29_union(const char *name, const RECT *a, const RECT *b)
{
    RECT out;
    BOOL answer;

    q29_poison(&out);
    answer = UnionRect(&out, a, b);
    q29_rect_line(name, (long) answer, &out);
}

static void q29_subtract(const char *name, const RECT *a, const RECT *b)
{
    RECT out;
    BOOL answer;

    q29_poison(&out);
    answer = SubtractRect(&out, a, b);
    q29_rect_line(name, (long) answer, &out);
}

static void q29_rects(void)
{
    RECT a;
    RECT b;
    RECT out;
    RECT empty;
    RECT inverted;
    BOOL answer;

    q29_set_rect(&a, 10, 10, 50, 40);
    q29_set_rect(&empty, 20, 20, 20, 30);
    q29_set_rect(&inverted, 50, 40, 10, 10);

    q29_poison(&out);
    answer = SetRectEmpty(&out);
    q29_rect_line("setempty", (long) answer, &out);
    q29_poison(&out);
    answer = CopyRect(&out, &a);
    q29_rect_line("copy", (long) answer, &out);
    answer = CopyRect(&out, &inverted);
    q29_rect_line("copy_inv", (long) answer, &out);

    out = a;
    answer = InflateRect(&out, 5, -3);
    q29_rect_line("inflate", (long) answer, &out);
    out = a;
    answer = InflateRect(&out, -30, -30);
    q29_rect_line("inflate_past", (long) answer, &out);
    out = a;
    answer = OffsetRect(&out, -15, 7);
    q29_rect_line("offset", (long) answer, &out);

    q29_rect_line("isempty_a", (long) IsRectEmpty(&a), NULL);
    q29_rect_line("isempty_empty", (long) IsRectEmpty(&empty), NULL);
    q29_rect_line("isempty_inv", (long) IsRectEmpty(&inverted), NULL);
    q29_set_rect(&out, 5, 5, 6, 5);
    q29_rect_line("isempty_flat", (long) IsRectEmpty(&out), NULL);

    out = a;
    q29_rect_line("equal_same", (long) EqualRect(&a, &out), NULL);
    q29_rect_line("equal_other", (long) EqualRect(&a, &empty), NULL);
    q29_set_rect(&b, 50, 40, 10, 10);
    q29_rect_line("equal_inv", (long) EqualRect(&inverted, &b), NULL);
    q29_set_rect(&out, 0, 0, 0, 0);
    q29_set_rect(&b, 3, 3, 3, 9);
    q29_rect_line("equal_empties", (long) EqualRect(&out, &b), NULL);

    q29_set_rect(&b, 30, 20, 70, 60);
    q29_intersect("inter_overlap", &a, &b);
    q29_set_rect(&b, 60, 60, 70, 70);
    q29_intersect("inter_disjoint", &a, &b);
    q29_set_rect(&b, 50, 10, 60, 40);
    q29_intersect("inter_touch", &a, &b);
    q29_set_rect(&b, 20, 15, 30, 25);
    q29_intersect("inter_inside", &a, &b);
    q29_intersect("inter_empty", &a, &empty);
    q29_intersect("inter_inv", &a, &inverted);

    q29_set_rect(&b, 30, 20, 70, 60);
    q29_union("union_overlap", &a, &b);
    q29_set_rect(&b, 60, 60, 70, 70);
    q29_union("union_disjoint", &a, &b);
    q29_union("union_empty", &a, &empty);
    q29_union("union_empty_first", &empty, &a);
    q29_set_rect(&b, 0, 0, 0, 0);
    q29_union("union_both_empty", &empty, &b);
    q29_union("union_inv", &a, &inverted);

    q29_set_rect(&b, 30, 0, 60, 50);
    q29_subtract("sub_right", &a, &b);
    q29_set_rect(&b, 0, 0, 30, 50);
    q29_subtract("sub_left", &a, &b);
    q29_set_rect(&b, 0, 30, 60, 50);
    q29_subtract("sub_bottom", &a, &b);
    q29_set_rect(&b, 0, 0, 60, 20);
    q29_subtract("sub_top", &a, &b);
    q29_set_rect(&b, 20, 15, 30, 25);
    q29_subtract("sub_hole", &a, &b);
    q29_set_rect(&b, 0, 0, 60, 60);
    q29_subtract("sub_all", &a, &b);
    q29_set_rect(&b, 60, 60, 70, 70);
    q29_subtract("sub_disjoint", &a, &b);
    q29_set_rect(&b, 30, 0, 60, 20);
    q29_subtract("sub_corner", &a, &b);
    q29_subtract("sub_empty", &a, &empty);
}

static void q29_parent(const char *name, HWND window)
{
    HWND parent;

    SetLastError(0);
    parent = GetParent(window);
    probe_start("parent");
    probe_str("f", name);
    probe_window("r", parent);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_is_child(const char *name, HWND parent, HWND window)
{
    probe_start("ischild");
    probe_str("f", name);
    probe_u32("r", (DWORD) IsChild(parent, window));
    probe_end();
}

static void q29_text_length(const char *name, HWND window)
{
    LRESULT length;

    SetLastError(0);
    length = GetWindowTextLengthA(window);
    probe_start("textlen");
    probe_str("f", name);
    probe_s32("r", (long) length);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_find(const char *name, const char *window_class, const char *title)
{
    HWND found;

    SetLastError(0);
    found = FindWindowA(window_class, title);
    probe_start("find");
    probe_str("f", name);
    probe_window("r", found);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_map(const char *name, HWND from, HWND to, long count)
{
    POINT points[2];
    int answer;

    points[0].x = 1;
    points[0].y = 2;
    points[1].x = 30;
    points[1].y = 40;
    SetLastError(0);
    answer = MapWindowPoints(from, to, points, (UINT) count);
    probe_start("map");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_point("p0", points[0].x, points[0].y);
    probe_point("p1", points[1].x, points[1].y);
    probe_u32("err", GetLastError());
    probe_end();
}

/* The window at a point @p dx, @p dy inside @p window's client. */
static void q29_from_point(const char *name, HWND window, long dx, long dy)
{
    POINT point;

    point.x = dx;
    point.y = dy;
    if (window != NULL) {
        ClientToScreen(window, &point);
    }
    probe_start("frompt");
    probe_str("f", name);
    probe_point("at", point.x, point.y);
    probe_window("r", WindowFromPoint(point));
    probe_end();
}

static void q29_tree(void)
{
    DWORD process = 0x77;
    DWORD thread;

    q29_parent("m", q29_m);
    q29_parent("c", q29_c);
    q29_parent("g", q29_g);
    q29_parent("h", q29_h);
    q29_parent("o", q29_o);
    q29_parent("null", NULL);
    q29_parent("bad", (HWND) 0x1234);
    q29_parent("desk", GetDesktopWindow());

    q29_is_child("m_c", q29_m, q29_c);
    q29_is_child("m_g", q29_m, q29_g);
    q29_is_child("m_o", q29_m, q29_o);
    q29_is_child("c_d", q29_c, q29_d);
    q29_is_child("m_m", q29_m, q29_m);
    q29_is_child("desk_m", GetDesktopWindow(), q29_m);

    thread = GetWindowThreadProcessId(q29_m, &process);
    probe_start("tid");
    probe_str("f", "m");
    probe_u32("thread", (DWORD) (thread == GetCurrentThreadId()));
    probe_u32("process", (DWORD) (process == GetCurrentProcessId()));
    probe_end();
    thread = GetWindowThreadProcessId(q29_g, NULL);
    probe_start("tid");
    probe_str("f", "g_null");
    probe_u32("thread", (DWORD) (thread == GetCurrentThreadId()));
    probe_end();
    process = 0x77;
    SetLastError(0);
    thread = GetWindowThreadProcessId((HWND) 0x1234, &process);
    probe_start("tid");
    probe_str("f", "bad");
    probe_hex("thread", thread);
    probe_hex("process", process);
    probe_u32("err", GetLastError());
    probe_end();

    q29_text_length("m", q29_m);
    q29_text_length("c", q29_c);
    q29_text_length("o", q29_o);
    q29_text_length("bad", (HWND) 0x1234);

    q29_find("class", "W95T_Q29", NULL);
    q29_find("class_case", "w95t_q29", NULL);
    q29_find("title", NULL, "Q29M");
    q29_find("title_case", NULL, "q29m");
    q29_find("both", "W95T_Q29", "Q29M");
    q29_find("both_wrong", "W95T_Q29", "Q29O");
    q29_find("popup", "W95T_Q29C", NULL);
    q29_find("child_title", NULL, "Q29C");
    q29_find("no_class", "W95T_NONE", NULL);
    q29_find("empty_title", "W95T_Q29C", "");

    q29_map("c_d", q29_c, q29_d, 2);
    q29_map("g_c", q29_g, q29_c, 1);
    q29_map("c_screen", q29_c, NULL, 2);
    q29_map("screen_c", NULL, q29_c, 2);
    q29_map("m_m", q29_m, q29_m, 2);
    q29_map("bad", (HWND) 0x1234, q29_c, 1);

    q29_from_point("g", q29_g, 5, 5);
    q29_from_point("c", q29_c, 100, 70);
    q29_from_point("d", q29_d, 5, 5);
    q29_from_point("h", q29_m, 225, 105);
    q29_from_point("m", q29_m, 250, 150);
    q29_from_point("o", q29_o, 5, 5);
    q29_from_point("caption", q29_m, 100, -8);
    q29_from_point("desk", NULL, 600, 400);
}

static void q29_enum_line(const char *kind, HWND window)
{
    probe_start(kind);
    probe_s32("rank", q29_enum_rank);
    probe_window("w", window);
    probe_end();
}

/* A window is "other" unless the probe named it; others are only counted. */
static int q29_is_ours(HWND window)
{
    return window == q29_m || window == q29_c || window == q29_g || window == q29_d ||
           window == q29_h || window == q29_o;
}

static BOOL CALLBACK q29_enum_top(HWND window, LPARAM lparam)
{
    if (lparam != 0x5151) {
        probe_check(0, "enum_lparam");
    }
    if (q29_is_ours(window)) {
        q29_enum_line("enumtop", window);
        q29_enum_rank++;
    }
    return TRUE;
}

static BOOL CALLBACK q29_enum_child(HWND window, LPARAM lparam)
{
    q29_enum_line("enumchild", window);
    q29_enum_rank++;
    return q29_enum_stop == 0 || q29_enum_rank < (int) lparam;
}

static void q29_enum_result(const char *name, BOOL answer)
{
    probe_start("enumr");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_s32("seen", q29_enum_rank);
    probe_end();
}

static void q29_enum(void)
{
    BOOL answer;

    q29_enum_rank = 0;
    answer = EnumWindows(q29_enum_top, 0x5151);
    q29_enum_result("top", answer);

    q29_enum_rank = 0;
    q29_enum_stop = 0;
    answer = EnumChildWindows(q29_m, q29_enum_child, 0);
    q29_enum_result("m", answer);

    q29_enum_rank = 0;
    q29_enum_stop = 1;
    answer = EnumChildWindows(q29_m, q29_enum_child, 2);
    q29_enum_result("m_stop", answer);

    q29_enum_rank = 0;
    q29_enum_stop = 0;
    answer = EnumChildWindows(q29_c, q29_enum_child, 0);
    q29_enum_result("c", answer);

    q29_enum_rank = 0;
    answer = EnumChildWindows(q29_o, q29_enum_child, 0);
    q29_enum_result("o", answer);
}

static void q29_class_long(const char *name, HWND window, int index)
{
    DWORD value;

    SetLastError(0);
    value = GetClassLongA(window, index);
    probe_start("gcl");
    probe_str("f", name);
    probe_s32("i", (long) index);
    probe_hex("r", value);
    probe_u32("err", GetLastError());
    probe_end();
}

/* A handle or pointer, said as what it is equal to. */
static void q29_class_handle(const char *name, int index, DWORD expected)
{
    DWORD value = GetClassLongA(q29_m, index);

    probe_start("gclh");
    probe_str("f", name);
    probe_u32("match", (DWORD) (value == expected));
    probe_set("v", (const void *) value);
    probe_end();
}

static void q29_set_class_long(const char *name, HWND window, int index, DWORD value)
{
    DWORD old;

    SetLastError(0);
    old = SetClassLongA(window, index, (LONG) value);
    probe_start("scl");
    probe_str("f", name);
    probe_s32("i", (long) index);
    probe_hex("old", old);
    probe_u32("err", GetLastError());
    probe_end();
}

/* What m's client shows at 280,180 (bottom right, clear of the children). */
static void q29_client_pixel(const char *name)
{
    POINT point;
    HDC dc = GetDC(NULL);
    COLORREF colour;

    point.x = 280;
    point.y = 170;
    ClientToScreen(q29_m, &point);
    colour = GetPixel(dc, point.x, point.y);
    ReleaseDC(NULL, dc);
    probe_start("erase");
    probe_str("f", name);
    probe_hex("c", (DWORD) colour);
    probe_end();
}

static void q29_class(void)
{
    q29_class_handle("hbr", GCL_HBRBACKGROUND, (DWORD) (COLOR_WINDOW + 1));
    q29_class_handle("hcursor", GCL_HCURSOR, (DWORD) LoadCursorA(NULL, IDC_ARROW));
    q29_class_handle("hmodule", GCL_HMODULE, (DWORD) q29_instance);
    q29_class_handle("wndproc", GCL_WNDPROC, (DWORD) q29_proc);
    q29_class_long("menuname", q29_m, GCL_MENUNAME);
    q29_class_long("hicon", q29_m, GCL_HICON);
    q29_class_long("wndextra", q29_m, GCL_CBWNDEXTRA);
    q29_class_long("clsextra", q29_m, GCL_CBCLSEXTRA);
    q29_class_long("style", q29_m, GCL_STYLE);
    q29_class_long("hiconsm", q29_m, Q29_GCL_HICONSM);
    q29_class_long("atom_minus32", q29_m, -32);
    q29_class_long("extra0", q29_m, 0);
    q29_class_long("extra4", q29_m, 4);
    q29_class_long("extra6", q29_m, 6);
    q29_class_long("extra8", q29_m, 8);
    q29_class_long("minus1", q29_m, -1);
    q29_class_long("c_clsextra", q29_c, GCL_CBCLSEXTRA);
    q29_class_long("bad", (HWND) 0x1234, GCL_STYLE);

    q29_set_class_long("extra0", q29_m, 0, 0x11223344);
    q29_class_long("extra0_after", q29_m, 0);
    q29_class_long("extra2_after", q29_m, 2);
    q29_set_class_long("extra4", q29_m, 4, 0x55667788);
    q29_set_class_long("extra8", q29_m, 8, 1);
    q29_set_class_long("style", q29_m, GCL_STYLE, CS_DBLCLKS | CS_HREDRAW);
    q29_class_long("style_after", q29_m, GCL_STYLE);
    q29_set_class_long("style_back", q29_m, GCL_STYLE, 0);
    q29_set_class_long("bad", (HWND) 0x1234, 0, 1);

    q29_client_pixel("before");
    q29_set_class_long("hbr", q29_m, GCL_HBRBACKGROUND, (DWORD) (COLOR_HIGHLIGHT + 1));
    q29_client_pixel("set");
    InvalidateRect(q29_m, NULL, TRUE);
    UpdateWindow(q29_m);
    q29_client_pixel("repainted");
    q29_set_class_long("hbr_back", q29_m, GCL_HBRBACKGROUND, (DWORD) (COLOR_WINDOW + 1));
    InvalidateRect(q29_m, NULL, TRUE);
    UpdateWindow(q29_m);
    q29_client_pixel("back");
}

static void q29_get_prop(const char *name, HWND window, LPCSTR key)
{
    HANDLE value;

    SetLastError(0);
    value = GetPropA(window, key);
    probe_start("getprop");
    probe_str("f", name);
    probe_hex("r", (DWORD) value);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_set_prop(const char *name, HWND window, LPCSTR key, DWORD value)
{
    BOOL answer;

    SetLastError(0);
    answer = SetPropA(window, key, (HANDLE) value);
    probe_start("setprop");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_remove_prop(const char *name, HWND window, LPCSTR key)
{
    HANDLE value;

    SetLastError(0);
    value = RemovePropA(window, key);
    probe_start("rmprop");
    probe_str("f", name);
    probe_hex("r", (DWORD) value);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_props(void)
{
    q29_get_prop("none", q29_m, "Alpha");
    q29_set_prop("alpha", q29_m, "Alpha", 0x1111);
    q29_get_prop("alpha", q29_m, "Alpha");
    q29_get_prop("alpha_case", q29_m, "ALPHA");
    q29_get_prop("alpha_c", q29_c, "Alpha");
    q29_set_prop("alpha_again", q29_m, "alpha", 0x2222);
    q29_get_prop("alpha_again", q29_m, "Alpha");
    q29_set_prop("zero", q29_m, "Zero", 0);
    q29_get_prop("zero", q29_m, "Zero");
    q29_set_prop("beta_c", q29_c, "Beta", 0x3333);
    q29_get_prop("beta_c", q29_c, "Beta");
    q29_get_prop("beta_m", q29_m, "Beta");
    q29_set_prop("atom", q29_m, MAKEINTATOM(0x1234), 0x4444);
    q29_get_prop("atom", q29_m, MAKEINTATOM(0x1234));
    q29_set_prop("empty", q29_m, "", 0x5555);
    q29_get_prop("empty", q29_m, "");
    q29_remove_prop("alpha", q29_m, "ALPHA");
    q29_get_prop("alpha_gone", q29_m, "Alpha");
    q29_remove_prop("alpha_twice", q29_m, "Alpha");
    q29_remove_prop("atom", q29_m, MAKEINTATOM(0x1234));
    q29_remove_prop("zero", q29_m, "Zero");
    q29_remove_prop("empty", q29_m, "");
    q29_set_prop("bad", (HWND) 0x1234, "Alpha", 1);
    q29_get_prop("bad", (HWND) 0x1234, "Alpha");
}

static void q29_placement(const char *name, UINT length)
{
    WINDOWPLACEMENT place;
    BOOL answer;

    probe_zero(&place, sizeof(place));
    place.length = length;
    place.flags = 0x77;
    SetLastError(0);
    answer = GetWindowPlacement(q29_m, &place);
    probe_start("place");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_u32("len", place.length);
    probe_hex("flags", place.flags);
    probe_u32("show", place.showCmd);
    probe_end();
    probe_start("placept");
    probe_str("f", name);
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_point("max", place.ptMaxPosition.x, place.ptMaxPosition.y);
    probe_rect("normal", &place.rcNormalPosition);
    probe_end();
}

static void q29_set_placement(const char *name, UINT show, long left, long top)
{
    WINDOWPLACEMENT place;
    BOOL answer;
    RECT rect;

    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    place.showCmd = show;
    place.ptMinPosition.x = -1;
    place.ptMinPosition.y = -1;
    place.ptMaxPosition.x = -1;
    place.ptMaxPosition.y = -1;
    q29_set_rect(&place.rcNormalPosition, left, top, left + 300, top + 200);
    SetLastError(0);
    answer = SetWindowPlacement(q29_m, &place);
    GetWindowRect(q29_m, &rect);
    probe_start("setplace");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_rect("rect", &rect);
    probe_hex("style", (DWORD) GetWindowLongA(q29_m, GWL_STYLE));
    probe_end();
}

static void q29_message_pos(const char *name)
{
    DWORD position = GetMessagePos();
    DWORD time = (DWORD) GetMessageTime();
    DWORD now = GetTickCount();

    probe_start("msgpos");
    probe_str("f", name);
    probe_point("pt", (long) (short) LOWORD(position), (long) (short) HIWORD(position));
    probe_u32("recent", (DWORD) (now - time < 3000));
    probe_u32("after_post", (DWORD) (q29_posted_time == 0 || time >= q29_posted_time));
    probe_end();
}

/* Every item of @p menu: state, id, text. */
static void q29_menu_dump(const char *name, HMENU menu)
{
    char text[32];
    int count;
    int index;
    int length;

    SetLastError(0);
    count = GetMenuItemCount(menu);
    probe_start("menu");
    probe_str("f", name);
    probe_s32("count", (long) count);
    probe_u32("err", GetLastError());
    probe_u32("is", (DWORD) IsMenu(menu));
    probe_end();
    for (index = 0; index < count && index < 12; index++) {
        probe_zero(text, sizeof(text));
        length = GetMenuStringA(menu, (UINT) index, text, sizeof(text) - 1, MF_BYPOSITION);
        probe_start("item");
        probe_str("f", name);
        probe_s32("i", (long) index);
        probe_hex("state", GetMenuState(menu, (UINT) index, MF_BYPOSITION));
        probe_hex("id", GetMenuItemID(menu, index));
        probe_s32("len", (long) length);
        probe_str("s", text);
        probe_u32("sub", (DWORD) (GetSubMenu(menu, index) == q29_file)
                             + 2 * (DWORD) (GetSubMenu(menu, index) == q29_edit));
        probe_end();
    }
}

static void q29_menu_call(const char *name, BOOL answer)
{
    probe_start("mcall");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q29_item_info(const char *name, HMENU menu, UINT item, BOOL by_position, UINT size,
                          UINT mask, UINT cch)
{
    Q29MenuItemInfo info;
    char text[32];
    BOOL answer;

    probe_zero(&info, sizeof(info));
    probe_zero(text, sizeof(text));
    info.cbSize = size;
    info.fMask = mask;
    info.fType = 0x77;
    info.fState = 0x77;
    info.wID = 0x77;
    info.dwItemData = 0x77;
    info.dwTypeData = cch != 0 ? text : NULL;
    info.cch = cch;
    SetLastError(0);
    answer = GetMenuItemInfoA(menu, item, by_position, &info);
    probe_start("mii");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_hex("type", info.fType);
    probe_hex("state", info.fState);
    probe_hex("id", info.wID);
    probe_end();
    probe_start("mii2");
    probe_str("f", name);
    probe_u32("sub", (DWORD) (info.hSubMenu == q29_file) + 2 * (DWORD) (info.hSubMenu == q29_edit));
    probe_set("subset", info.hSubMenu);
    probe_hex("data", info.dwItemData);
    probe_u32("cch", info.cch);
    probe_set("text_ptr", info.dwTypeData);
    probe_str("s", text);
    probe_end();
}

static void q29_menus_make(void)
{
    RECT client;
    BOOL answer;

    q29_bar = CreateMenu();
    q29_file = CreatePopupMenu();
    q29_edit = CreatePopupMenu();
    probe_start("made");
    probe_set("bar", q29_bar);
    probe_u32("distinct", (DWORD) (q29_bar != q29_file && q29_file != q29_edit));
    probe_end();
    q29_menu_dump("bar_new", q29_bar);
    q29_menu_dump("file_new", q29_file);

    SetLastError(0);
    q29_menu_call("app_new", AppendMenuA(q29_file, MF_STRING, Q29_ID_NEW, "&New"));
    q29_menu_call("app_open",
                  AppendMenuA(q29_file, MF_STRING | MF_CHECKED, Q29_ID_OPEN, "&Open..."));
    q29_menu_call("app_sep", AppendMenuA(q29_file, MF_SEPARATOR, 0, NULL));
    q29_menu_call("app_exit", AppendMenuA(q29_file, MF_STRING | MF_GRAYED, Q29_ID_EXIT, "E&xit"));
    q29_menu_call("app_undo", AppendMenuA(q29_edit, MF_STRING, Q29_ID_UNDO, "&Undo\tCtrl+Z"));
    q29_menu_call("app_cut", AppendMenuA(q29_edit, MF_STRING, Q29_ID_CUT, "Cu&t"));
    q29_menu_call("app_bar_file",
                  AppendMenuA(q29_bar, MF_POPUP | MF_STRING, (UINT) q29_file, "&File"));
    q29_menu_call("app_bar_edit",
                  AppendMenuA(q29_bar, MF_POPUP | MF_STRING, (UINT) q29_edit, "&Edit"));
    q29_menu_call("app_bar_help", AppendMenuA(q29_bar, MF_STRING, Q29_ID_HELP, "&Help"));
    q29_menu_call("app_bad", AppendMenuA((HMENU) 0x1234, MF_STRING, 1, "x"));
    q29_menu_dump("bar", q29_bar);
    q29_menu_dump("file", q29_file);
    q29_menu_dump("edit", q29_edit);

    GetClientRect(q29_m, &client);
    probe_start("client");
    probe_str("f", "no_menu");
    probe_rect("r", &client);
    probe_end();
    answer = SetMenu(q29_m, q29_bar);
    q29_menu_call("setmenu", answer);
    GetClientRect(q29_m, &client);
    probe_start("client");
    probe_str("f", "menu");
    probe_rect("r", &client);
    probe_u32("getmenu", (DWORD) (GetMenu(q29_m) == q29_bar));
    probe_end();
    SetLastError(0);
    q29_menu_call("setmenu_child", SetMenu(q29_c, q29_bar));
    q29_menu_call("drawbar", DrawMenuBar(q29_m));
}

static void q29_menus_change(void)
{
    SetLastError(0);
    q29_menu_call("ins_pos",
                  InsertMenuA(q29_edit, 1, MF_BYPOSITION | MF_STRING, Q29_ID_INSERTED, "&Insert"));
    q29_menu_call("ins_cmd",
                  InsertMenuA(q29_edit, Q29_ID_UNDO, MF_BYCOMMAND | MF_STRING, Q29_ID_BEFORE,
                              "&Before"));
    q29_menu_call("ins_far",
                  InsertMenuA(q29_edit, 40, MF_BYPOSITION | MF_STRING, Q29_ID_FAR, "&Far"));
    SetLastError(0);
    q29_menu_call("ins_missing",
                  InsertMenuA(q29_edit, 0x999, MF_BYCOMMAND | MF_STRING, 0x998, "Missing"));
    q29_menu_call("ins_sub_cmd",
                  InsertMenuA(q29_bar, Q29_ID_CUT, MF_BYCOMMAND | MF_STRING, 0x207, "Deep"));
    q29_menu_dump("edit_ins", q29_edit);
    q29_menu_dump("bar_ins", q29_bar);

    SetLastError(0);
    q29_menu_call("mod", ModifyMenuA(q29_edit, Q29_ID_CUT, MF_BYCOMMAND | MF_STRING | MF_GRAYED,
                                     Q29_ID_MODIFIED, "&Modified"));
    q29_menu_call("mod_pos",
                  ModifyMenuA(q29_bar, 2, MF_BYPOSITION | MF_STRING, Q29_ID_HELP, "&About"));
    SetLastError(0);
    q29_menu_call("mod_missing",
                  ModifyMenuA(q29_edit, 0x999, MF_BYCOMMAND | MF_STRING, 1, "Missing"));
    q29_menu_dump("edit_mod", q29_edit);

    SetLastError(0);
    q29_menu_call("default", SetMenuDefaultItem(q29_file, Q29_ID_OPEN, FALSE));
    q29_menu_call("default_pos", SetMenuDefaultItem(q29_edit, 0, TRUE));
    SetLastError(0);
    q29_menu_call("default_missing", SetMenuDefaultItem(q29_file, 0x999, FALSE));
    q29_menu_dump("file_def", q29_file);

    q29_item_info("file_pos", q29_bar, 0, TRUE, sizeof(Q29MenuItemInfo),
                  Q29_MIIM_STATE | Q29_MIIM_ID | Q29_MIIM_SUBMENU | Q29_MIIM_TYPE | Q29_MIIM_DATA,
                  32);
    q29_item_info("open_cmd", q29_file, Q29_ID_OPEN, FALSE, sizeof(Q29MenuItemInfo),
                  Q29_MIIM_STATE | Q29_MIIM_ID | Q29_MIIM_TYPE | Q29_MIIM_DATA, 32);
    q29_item_info("sep", q29_file, 2, TRUE, sizeof(Q29MenuItemInfo),
                  Q29_MIIM_STATE | Q29_MIIM_ID | Q29_MIIM_TYPE, 32);
    q29_item_info("short_buf", q29_file, Q29_ID_OPEN, FALSE, sizeof(Q29MenuItemInfo),
                  Q29_MIIM_TYPE, 4);
    q29_item_info("no_buf", q29_file, Q29_ID_OPEN, FALSE, sizeof(Q29MenuItemInfo), Q29_MIIM_TYPE,
                  0);
    q29_item_info("state_only", q29_file, Q29_ID_EXIT, FALSE, sizeof(Q29MenuItemInfo),
                  Q29_MIIM_STATE, 32);
    q29_item_info("size0", q29_file, 0, TRUE, 0, Q29_MIIM_ID, 32);
    q29_item_info("bad_pos", q29_file, 9, TRUE, sizeof(Q29MenuItemInfo), Q29_MIIM_ID, 32);
    q29_item_info("bad_menu", (HMENU) 0x1234, 0, TRUE, sizeof(Q29MenuItemInfo), Q29_MIIM_ID, 32);
}

static void q29_menus_remove(void)
{
    HMENU edit = q29_edit;
    HMENU file = q29_file;

    SetLastError(0);
    q29_menu_call("del_edit", DeleteMenu(q29_bar, 1, MF_BYPOSITION));
    probe_start("alive");
    probe_str("f", "edit_deleted");
    probe_u32("is", (DWORD) IsMenu(edit));
    probe_end();
    q29_edit = NULL;
    q29_menu_call("rm_file", RemoveMenu(q29_bar, 0, MF_BYPOSITION));
    probe_start("alive");
    probe_str("f", "file_removed");
    probe_u32("is", (DWORD) IsMenu(file));
    probe_end();
    SetLastError(0);
    q29_menu_call("del_missing", DeleteMenu(q29_bar, 0x999, MF_BYCOMMAND));
    q29_menu_call("del_exit", DeleteMenu(file, Q29_ID_EXIT, MF_BYCOMMAND));
    q29_menu_call("rm_sep", RemoveMenu(file, 2, MF_BYPOSITION));
    q29_menu_dump("bar_rm", q29_bar);
    q29_menu_dump("file_rm", file);
    q29_menu_call("drawbar", DrawMenuBar(q29_m));
}

static void q29_menus_end(void)
{
    RECT client;
    HMENU bar = q29_bar;

    q29_menu_call("setmenu_null", SetMenu(q29_m, NULL));
    GetClientRect(q29_m, &client);
    probe_start("client");
    probe_str("f", "removed");
    probe_rect("r", &client);
    probe_u32("getmenu", (DWORD) (GetMenu(q29_m) == NULL));
    probe_u32("bar_is", (DWORD) IsMenu(bar));
    probe_end();
    q29_menu_call("destroy_bar", DestroyMenu(bar));
    q29_menu_call("destroy_file", DestroyMenu(q29_file));
    probe_start("alive");
    probe_str("f", "destroyed");
    probe_u32("bar", (DWORD) IsMenu(bar));
    probe_u32("file", (DWORD) IsMenu(q29_file));
    probe_u32("null", (DWORD) IsMenu(NULL));
    probe_end();
    q29_bar = NULL;
    q29_file = NULL;
}

static void q29_chars_line(const char *name, DWORD answer, const char *text, int length)
{
    static const char digits[] = "0123456789ABCDEF";
    char hex[40];
    DWORD at = 0;
    int index;

    for (index = 0; index < length && at + 3 < sizeof(hex); index++) {
        BYTE byte = (BYTE) text[index];

        if (index != 0) {
            hex[at++] = '.';
        }
        hex[at++] = digits[byte >> 4];
        hex[at++] = digits[byte & 15];
    }
    hex[at] = '\0';
    probe_start("chars");
    probe_str("f", name);
    probe_hex("r", answer);
    probe_str("bytes", hex);
    probe_end();
}

static void q29_chars(void)
{
    char text[8];
    LPSTR answer;
    DWORD count;

    text[0] = 'a';
    text[1] = 'b';
    text[2] = 'c';
    text[3] = (char) 0xE9;
    text[4] = (char) 0xFF;
    text[5] = 'z';
    text[6] = 'q';
    text[7] = '\0';
    count = CharUpperBuffA(text, 6);
    q29_chars_line("upperbuff", count, text, 7);
    count = CharUpperBuffA(text, 0);
    q29_chars_line("upperbuff0", count, text, 7);

    text[0] = 'A';
    text[1] = 'B';
    text[2] = (char) 0xC9;
    text[3] = (char) 0xD7;
    text[4] = (char) 0xDE;
    text[5] = '1';
    text[6] = '\0';
    answer = CharLowerA(text);
    q29_chars_line("lower", (DWORD) (answer == text), text, 6);

    answer = CharLowerA((LPSTR) 'Q');
    q29_chars_line("lower_char", (DWORD) answer, text, 0);
    answer = CharLowerA((LPSTR) 0xC9);
    q29_chars_line("lower_char_c9", (DWORD) answer, text, 0);
    answer = CharLowerA((LPSTR) 0x1234005A);
    q29_chars_line("lower_char_high", (DWORD) answer, text, 0);
}

static HWND q29_create(const char *name, DWORD ex_style, const char *window_class,
                       const char *title, DWORD style, long x, long y, long width, long height,
                       HWND parent, UINT id)
{
    HWND made;

    q29_next_name = name;
    made = CreateWindowExA(ex_style, window_class, title, style, x, y, width, height, parent,
                           (HMENU) id, q29_instance, NULL);
    q29_next_name = NULL;
    return made;
}

static void q29_tick(void)
{
    q29_disarm();
    q29_step++;
    switch (q29_step) {
        case 1:
            probe_phase("rects");
            q29_rects();
            return;
        case 2:
            probe_phase("tree");
            q29_state("tree");
            q29_tree();
            return;
        case 3:
            probe_phase("enum");
            q29_enum();
            return;
        case 4:
            probe_phase("act_m");
            q29_state("before");
            probe_start("setactive");
            probe_str("f", "m");
            probe_window("r", SetActiveWindow(q29_m));
            probe_end();
            q29_state("m");
            return;
        case 5:
            probe_phase("act_o");
            probe_start("setactive");
            probe_str("f", "o");
            probe_window("r", SetActiveWindow(q29_o));
            probe_end();
            q29_state("o");
            probe_start("setactive");
            probe_str("f", "c");
            probe_window("r", SetActiveWindow(q29_c));
            probe_end();
            q29_state("c");
            return;
        case 6:
            probe_phase("bring");
            probe_start("bring");
            probe_str("f", "m");
            probe_u32("r", (DWORD) BringWindowToTop(q29_m));
            probe_end();
            q29_state("bring_m");
            probe_start("bring");
            probe_str("f", "g");
            probe_u32("r", (DWORD) BringWindowToTop(q29_g));
            probe_window("first", GetWindow(q29_c, GW_CHILD));
            probe_end();
            probe_start("bring");
            probe_str("f", "d");
            probe_u32("r", (DWORD) BringWindowToTop(q29_d));
            probe_window("first", GetWindow(q29_m, GW_CHILD));
            probe_end();
            q29_state("bring_d");
            probe_start("setactive");
            probe_str("f", "m_again");
            probe_window("r", SetActiveWindow(q29_m));
            probe_end();
            q29_state("m_again");
            return;
        case 7:
            probe_phase("class");
            q29_class();
            return;
        case 8:
            probe_phase("props");
            q29_props();
            return;
        case 9:
            probe_phase("place");
            q29_placement("normal", sizeof(WINDOWPLACEMENT));
            q29_placement("len0", 0);
            q29_set_placement("max", SW_SHOWMAXIMIZED, 50, 50);
            q29_placement("maxed", sizeof(WINDOWPLACEMENT));
            return;
        case 10:
            probe_phase("unplace");
            q29_set_placement("normal", SW_SHOWNORMAL, 40, 40);
            q29_placement("back", sizeof(WINDOWPLACEMENT));
            return;
        case 11:
            probe_phase("msgpos");
            q29_message_pos("timer");
            q29_move(250, 200);
            q29_posted_time = (DWORD) GetMessageTime();
            PostMessageA(q29_m, Q29_POSTED, 0, 0);
            q29_want_pos = 1;
            return;
        case 12:
            q29_park_pointer();
            probe_phase("menu_make");
            q29_menus_make();
            return;
        case 13:
            q29_strip_bar("bar");
            probe_phase("menu_change");
            q29_menus_change();
            q29_menu_call("drawbar", DrawMenuBar(q29_m));
            return;
        case 14:
            q29_strip_bar("bar_changed");
            probe_phase("menu_remove");
            q29_menus_remove();
            return;
        case 15:
            q29_strip_bar("bar_removed");
            probe_phase("menu_end");
            q29_menus_end();
            return;
        case 16:
            probe_phase("chars");
            q29_chars();
            return;
        default:
            probe_phase("end");
            q29_park_pointer();
            DestroyWindow(q29_o);
            DestroyWindow(q29_m);
            return;
    }
}

static void q29_name_new(HWND window)
{
    if (q29_next_name == NULL) {
        return;
    }
    probe_name_window(window, q29_next_name);
    switch (q29_next_name[0]) {
        case 'm':
            q29_m = window;
            break;
        case 'c':
            q29_c = window;
            break;
        case 'g':
            q29_g = window;
            break;
        case 'd':
            q29_d = window;
            break;
        case 'h':
            q29_h = window;
            break;
        case 'o':
            q29_o = window;
            break;
        default:
            break;
    }
    q29_next_name = NULL;
}

/* The children's and o's procedure: traced, then left to DefWindowProcA. */
static LRESULT CALLBACK q29_child_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE) {
        q29_name_new(window);
    }
    probe_trace(q29_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_result(message, result);
    return result;
}

static LRESULT CALLBACK q29_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE) {
        q29_name_new(window);
    }
    probe_trace(q29_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    switch (message) {
        case WM_TIMER:
            if (wparam == Q29_TIMER) {
                q29_in_tick = 1;
                q29_tick();
                q29_in_tick = 0;
                if (IsWindow(window)) {
                    q29_arm();
                }
            }
            result = 0;
            break;
        case Q29_POSTED:
            q29_message_pos("posted");
            result = 0;
            break;
        case WM_MOUSEMOVE:
            if (q29_want_pos) {
                q29_want_pos = 0;
                q29_message_pos("mouse");
            }
            result = 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            result = 0;
            break;
        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    probe_result(message, result);
    return result;
}

static int q29_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q29_proc;
    window_class.cbClsExtra = 8;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q29_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q29";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.lpfnWndProc = q29_child_proc;
    window_class.cbClsExtra = 0;
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "W95T_Q29C";
    return RegisterClassA(&window_class) != 0;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int registered;

    q29_instance = GetModuleHandleA(NULL);
    probe_begin("Q29BASE");
    probe_trace_mouse(1);
    registered = q29_register();
    q29_park_pointer();

    probe_phase("create");
    q29_create("m", 0, "W95T_Q29", "Q29M", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL, 0);
    probe_check(registered && q29_m != NULL, "created");
    if (!registered || q29_m == NULL) {
        probe_finish();
    }
    q29_create("c", 0, "W95T_Q29C", "", WS_CHILD | WS_VISIBLE, 10, 10, 120, 80, q29_m, Q29_ID_C);
    q29_create("g", 0, "W95T_Q29C", "Q29G", WS_CHILD | WS_VISIBLE, 5, 5, 40, 30, q29_c,
               Q29_ID_G);
    q29_create("d", 0, "W95T_Q29C", "Q29D", WS_CHILD | WS_VISIBLE | WS_DISABLED, 150, 10, 60, 40,
               q29_m, Q29_ID_D);
    q29_create("h", 0, "W95T_Q29C", "Q29H", WS_CHILD, 220, 100, 40, 30, q29_m, Q29_ID_H);
    probe_check(q29_c != NULL && q29_g != NULL && q29_d != NULL && q29_h != NULL, "children");
    probe_phase("show");
    ShowWindow(q29_m, SW_SHOW);
    UpdateWindow(q29_m);
    probe_phase("popup");
    q29_create("o", 0, "W95T_Q29C", "Q29O", WS_POPUP | WS_CAPTION | WS_VISIBLE, 380, 40, 120, 80,
               q29_m, 0);
    probe_check(q29_o != NULL, "popup");
    probe_phase("settle");
    q29_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q29_dispatching = 1;
        DispatchMessageA(&message);
        q29_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q29_m), "closed");
    probe_finish();
}
