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
 * Windows placed in batches, held to their limits and placed by default. Two
 * entries share this program:
 *
 *   Q100MOVE (/move): MFC's RecalcLayout, as Paint's colour box goes and
 *     comes back. A frame f holds a bottom dock d (WS_CLIPSIBLINGS and
 *     WS_CLIPCHILDREN, grey) with the bar b in it two pixels past the dock's
 *     corner (blue), and a tool dock k beside (grey). The bar is hidden by
 *     SetWindowPos (phase <case>h); one DeferWindowPos batch, the bottom dock
 *     first, makes d nothing high at the bottom and k tall (<case>0); the
 *     paints follow (<case>q); the bar is shown again inside the dock still
 *     nothing high (<case>s); one batch gives d its height back, moving it
 *     up, and k its own, shrinking it out of d's way (<case>1); the paints
 *     follow (<case>p). Each step's messages to f, d, k and b are traced,
 *     with what each window owes after it ("upd"), its place ("wr"), and
 *     before and after it all ten rows across d's client against b's blue
 *     ("ink": b leaves the dock's last twelve columns grey). Cases: rl,
 *     Paint's; rc, the frame clipping its children; rg, the bar left shown
 *     while d goes to nothing and comes back; rm, d moved up and back with
 *     its size kept, k shrinking and growing beside it. Then mm: which
 *     windows WM_GETMINMAXINFO is sent to and which are held to the limits
 *     their procedure answers (150x120 to 300x250), made 60x40 and then sized
 *     to 400x350 and to 60x40 by SetWindowPos: a popup, a bordered one, a
 *     captioned one (the Color box's), a sizable one, an overlapped window
 *     without a sizing frame and one with; each MINMAXINFO as Windows 95
 *     fills it in ("mmi", "mmi2") and each size that results ("mmr").
 *
 *   Q100CWUD (/places): CW_USEDEFAULT under Program Manager, the whole screen
 *     a work area. Eighteen hidden overlapped windows placed and sized by
 *     default, all alive at once (cw s=a), so that two wraps show how many
 *     places there are; six with a size of their own (s=b: does the size
 *     change the count?); three with a place of their own and a default size
 *     (s=c), then three placed by default (s=d: did s=c move the count on?); a
 *     popup placed by default (s=e) and one window after it (s=f); nine made
 *     and destroyed one at a time (s=g). The default places go on from one
 *     program to the next, so the entry then makes and destroys default
 *     windows until the next one would land where the first did ("cwr",
 *     restored=1).
 *
 * They answer gui/gui_frame.h:69 (eight places on the whole screen),
 * window.c:3564 (a window whose client moved without its pixels: each child
 * owes all of itself) and defproc.c:793 (who is asked for and held to the
 * tracking sizes). Nothing outside this probe's windows changes but the count
 * of default places, which /places puts back.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q100M_MOVE_ID "Q100MOVE"
#define Q100M_PLACES_ID "Q100CWUD"
#define Q100M_PLACES_WORD "/places"

#define Q100M_CLASS "W95T_Q100M"
#define Q100M_DOCK_CLASS "W95T_Q100MD"
#define Q100M_BAR_CLASS "W95T_Q100MB"
#define Q100M_LIMIT_CLASS "W95T_Q100ML"
#define Q100M_PLACE_CLASS "W95T_Q100MP"

/* Past this a case is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q100M_LATE_MS 30000UL
#define Q100M_SETTLE_MS 200
#define Q100M_PUMP_MS 300
#define Q100M_PUMP_CAP 400
#define Q100M_WM_SYSTIMER 0x0118

/* In the frame's client: the tool dock left, the bottom dock under it, the bar in that. */
#define Q100M_TOOLS_W 60
#define Q100M_DOCK_TOP 200
#define Q100M_DOCK_H 50
#define Q100M_DOCK_W 300
#define Q100M_MOVED_TOP 180

/* What the limits' procedure answers. */
#define Q100M_MIN_W 150
#define Q100M_MIN_H 120
#define Q100M_MAX_W 300
#define Q100M_MAX_H 250

#define Q100M_PLACES_A 18
#define Q100M_PLACES_KEEP 18

/* Newer than the VC++ 2.0 headers. */
#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 0x0030
#endif

#define Q100M_WHITE RGB(255, 255, 255)
#define Q100M_GREY RGB(192, 192, 192)
#define Q100M_BLUE RGB(0, 0, 255)

typedef HWND(WINAPI *Q100MWindowFromDC)(HDC dc);

typedef struct Q100MLayout
{
    const char *tag;
    DWORD frame_style;
    int hides;
    int moves;
} Q100MLayout;

static const Q100MLayout q100m_layouts[] = {
    {"rl", WS_OVERLAPPEDWINDOW, 1, 0},
    {"rc", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 1, 0},
    {"rg", WS_OVERLAPPEDWINDOW, 0, 0},
    {"rm", WS_OVERLAPPEDWINDOW, 0, 1},
};

typedef struct Q100MLimit
{
    const char *tag;
    DWORD style;
} Q100MLimit;

static const Q100MLimit q100m_limits[] = {
    {"pp", WS_POPUP},
    {"pb", WS_POPUP | WS_BORDER},
    {"pc", WS_POPUP | WS_CAPTION | WS_SYSMENU},
    {"pt", WS_POPUP | WS_THICKFRAME},
    {"oc", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU},
    {"ot", WS_OVERLAPPEDWINDOW},
};

static HINSTANCE q100m_instance;
static DWORD q100m_started;
static HWND q100m_f;
static HWND q100m_d;
static HWND q100m_k;
static HWND q100m_b;
static Q100MWindowFromDC q100m_window_from_dc;
static const char *q100m_pending;
static BYTE q100m_data[1024];
static char q100m_names[64][8];
static DWORD q100m_name_count;
static HWND q100m_kept[Q100M_PLACES_KEEP];
static RECT q100m_first;

/* ---- lines ----------------------------------------------------------------------- */

static int q100m_late(const char *tag)
{
    if (GetTickCount() - q100m_started < Q100M_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

/* A phase named <tag><step>, each in a slot of its own: probe_phase keeps the pointer. */
static void q100m_phase(const char *tag, const char *step)
{
    char *name = q100m_names[q100m_name_count < 63 ? q100m_name_count++ : 63];
    DWORD length = 0;
    DWORD index;

    for (index = 0; tag[index] != '\0' && length < 4; index++) {
        name[length++] = tag[index];
    }
    for (index = 0; step[index] != '\0' && length < 7; index++) {
        name[length++] = step[index];
    }
    name[length] = '\0';
    probe_phase(name);
}

static void q100m_region_line(HWND window, HRGN region)
{
    RGNDATA *data = (RGNDATA *) q100m_data;
    RECT frame;
    RECT box;
    DWORD size;
    DWORD count = 0;
    int kind;

    probe_zero(&frame, sizeof(frame));
    probe_zero(&box, sizeof(box));
    GetWindowRect(window, &frame);
    kind = GetRgnBox(region, &box);
    size = GetRegionData(region, 0, NULL);
    if (size != 0 && size <= sizeof(q100m_data) && GetRegionData(region, size, data) != 0) {
        count = data->rdh.nCount;
    }
    box.left -= frame.left;
    box.right -= frame.left;
    box.top -= frame.top;
    box.bottom -= frame.top;
    probe_start("ncr");
    probe_window("w", window);
    probe_s32("t", kind);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_end();
}

static void q100m_erase_line(HWND window, HDC dc)
{
    HWND owner = NULL;
    RECT box;
    int kind;

    probe_zero(&box, sizeof(box));
    kind = GetClipBox(dc, &box);
    if (q100m_window_from_dc != NULL) {
        owner = q100m_window_from_dc(dc);
    }
    probe_start("eb");
    probe_window("w", window);
    if (q100m_window_from_dc != NULL) {
        probe_window("dcw", owner);
    } else {
        probe_str("dcw", "na");
    }
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
}

static void q100m_update_line(const char *tag, HWND window)
{
    RECT rect;
    HRGN region;
    BOOL answer;
    int kind = -1;

    probe_zero(&rect, sizeof(rect));
    answer = GetUpdateRect(window, &rect, FALSE);
    region = CreateRectRgn(0, 0, 0, 0);
    if (region != NULL) {
        kind = GetUpdateRgn(window, region, FALSE);
        DeleteObject(region);
    }
    probe_start("upd");
    probe_str("c", tag);
    probe_window("w", window);
    probe_u32("r", (DWORD) answer);
    probe_rect("rc", &rect);
    probe_s32("k", kind);
    probe_end();
}

/* A window's rectangle in its parent's client, or on the screen. */
static void q100m_place_line(const char *tag, HWND window)
{
    RECT rect;
    HWND parent = GetParent(window);
    BOOL visible = IsWindowVisible(window);

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    if (parent != NULL && (GetWindowLongA(window, GWL_STYLE) & WS_CHILD) != 0) {
        MapWindowPoints(NULL, parent, (POINT *) &rect, 2);
    }
    probe_start("wr");
    probe_str("c", tag);
    probe_window("w", window);
    probe_rect("rc", &rect);
    probe_u32("vis", (DWORD) visible);
    probe_end();
}

/* ---- the windows ------------------------------------------------------------------ */

static void q100m_minmax_lines(HWND window, const MINMAXINFO *limits)
{
    probe_start("mmi");
    probe_window("w", window);
    probe_point("ms", limits->ptMaxSize.x, limits->ptMaxSize.y);
    probe_point("mp", limits->ptMaxPosition.x, limits->ptMaxPosition.y);
    probe_end();
    probe_start("mmi2");
    probe_window("w", window);
    probe_point("mn", limits->ptMinTrackSize.x, limits->ptMinTrackSize.y);
    probe_point("mx", limits->ptMaxTrackSize.x, limits->ptMaxTrackSize.y);
    probe_end();
}

static LRESULT q100m_paint(HWND window, int traced)
{
    PAINTSTRUCT paint;
    RECT box;
    HDC dc = BeginPaint(window, &paint);
    int kind = -1;

    probe_zero(&box, sizeof(box));
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
    }
    if (traced) {
        probe_start("ps");
        probe_window("w", window);
        probe_rect("rc", &paint.rcPaint);
        probe_u32("er", (DWORD) paint.fErase);
        probe_s32("ct", kind);
        probe_rect("cb", &box);
        probe_end();
    }
    EndPaint(window, &paint);
    return 0;
}

static LRESULT q100m_handle(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int limits,
                            int traced)
{
    LRESULT result;

    if (message == WM_PAINT) {
        return q100m_paint(window, traced);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (limits && message == WM_GETMINMAXINFO && lparam != 0) {
        MINMAXINFO *answer = (MINMAXINFO *) lparam;

        if (traced) {
            q100m_minmax_lines(window, answer);
        }
        answer->ptMinTrackSize.x = Q100M_MIN_W;
        answer->ptMinTrackSize.y = Q100M_MIN_H;
        answer->ptMaxTrackSize.x = Q100M_MAX_W;
        answer->ptMaxTrackSize.y = Q100M_MAX_H;
        result = 0;
    }
    return result;
}

static LRESULT q100m_traced(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int limits)
{
    char kind;
    int traced;
    LRESULT result;

    /* A window made inside a traced phase is named at its first message. */
    if (q100m_pending != NULL && (message == WM_NCCREATE || message == WM_GETMINMAXINFO)) {
        probe_name_window(window, q100m_pending);
        q100m_pending = NULL;
    }
    kind = probe_ms_enter();
    traced = probe_quiet == 0 && message != WM_TIMER && message != Q100M_WM_SYSTIMER;
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NCPAINT && wparam > 1) {
            q100m_region_line(window, (HRGN) wparam);
        } else if (message == WM_ERASEBKGND && wparam != 0) {
            q100m_erase_line(window, (HDC) wparam);
        }
    }
    result = q100m_handle(window, message, wparam, lparam, limits, traced);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q100m_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100m_traced(window, message, wparam, lparam, 0);
}

static LRESULT CALLBACK q100m_limit_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100m_traced(window, message, wparam, lparam, 1);
}

static LRESULT CALLBACK q100m_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q100m_register(const char *name, WNDPROC proc, COLORREF colour)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q100m_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(colour);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q100m_make(const char *name, DWORD style, HWND parent, long x, long y, long width,
                       long height, UINT id)
{
    return CreateWindowExA(0, name, "Q100", style, x, y, width, height, parent, (HMENU) id,
                           q100m_instance, NULL);
}

static void q100m_pump(DWORD ms, int traced)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    if (!traced) {
        probe_quiet++;
    }
    for (;;) {
        while (count < Q100M_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q100M_WM_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
    if (!traced) {
        probe_quiet--;
    }
}

/* ---- Q100MOVE: RecalcLayout's batches ---------------------------------------------- */

/* One batch, as RecalcLayout's: the bottom dock first, then the tool dock. */
static void q100m_lay_out(const char *tag, long dock_top, long dock_height, long tools_height)
{
    HDWP batch = BeginDeferWindowPos(2);
    BOOL ended = FALSE;

    if (batch != NULL) {
        batch = DeferWindowPos(batch, q100m_d, NULL, 0, dock_top, Q100M_DOCK_W, dock_height,
                               SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (batch != NULL) {
        batch = DeferWindowPos(batch, q100m_k, NULL, 0, 0, Q100M_TOOLS_W, tools_height,
                               SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (batch != NULL) {
        ended = EndDeferWindowPos(batch);
    }
    probe_start("dwp");
    probe_str("c", tag);
    probe_u32("r", (DWORD) ended);
    probe_end();
}

static void q100m_owed_lines(const char *tag)
{
    q100m_update_line(tag, q100m_f);
    q100m_update_line(tag, q100m_d);
    q100m_update_line(tag, q100m_k);
    q100m_update_line(tag, q100m_b);
}

/* The bar hidden or shown as MFC's ShowControlBar does it, the answer read after. */
static void q100m_bar_shown(const char *tag, int shown)
{
    BOOL answer = SetWindowPos(q100m_b, NULL, 0, 0, 0, 0,
                               SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE |
                                   (shown ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));

    probe_start("bar");
    probe_str("c", tag);
    probe_u32("r", (DWORD) answer);
    probe_end();
}

/*
 * Ten rows across the middle of the dock's client on the screen, against the
 * bar's blue: where it is not blue. The bar covers all but the dock's last
 * twelve columns when it is drawn whole.
 */
static void q100m_ink(const char *tag)
{
    char name[8];
    HDC screen;
    RECT rect;
    POINT corner;
    DWORD length = 0;

    while (tag[length] != '\0' && length < 4) {
        name[length] = tag[length];
        length++;
    }
    name[length++] = 'b';
    name[length] = '\0';
    probe_zero(&rect, sizeof(rect));
    GetClientRect(q100m_d, &rect);
    corner.x = 0;
    corner.y = 0;
    ClientToScreen(q100m_d, &corner);
    rect.left += corner.x;
    rect.right += corner.x;
    rect.top = corner.y + Q100M_DOCK_H / 2 - 5;
    rect.bottom = rect.top + 10;
    screen = GetDC(NULL);
    if (screen != NULL) {
        probe_px_ink(name, screen, &rect, Q100M_BLUE);
        ReleaseDC(NULL, screen);
    }
}

static void q100m_layout_case(const Q100MLayout *c)
{
    long top = c->moves ? Q100M_MOVED_TOP : Q100M_DOCK_TOP + Q100M_DOCK_H;
    long height = c->moves ? Q100M_DOCK_H : 0;

    if (q100m_late(c->tag)) {
        return;
    }
    probe_forget_windows(0);
    probe_quiet++;
    q100m_f = q100m_make(Q100M_CLASS, c->frame_style, NULL, 40, 40, 360, 320, 0);
    q100m_d = q100m_f != NULL ? q100m_make(Q100M_DOCK_CLASS,
                                           WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |
                                               WS_CLIPCHILDREN,
                                           q100m_f, 0, Q100M_DOCK_TOP, Q100M_DOCK_W, Q100M_DOCK_H,
                                           1)
                              : NULL;
    q100m_k = q100m_f != NULL ? q100m_make(Q100M_DOCK_CLASS,
                                           WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |
                                               WS_CLIPCHILDREN,
                                           q100m_f, 0, 0, Q100M_TOOLS_W, Q100M_DOCK_TOP, 2)
                              : NULL;
    q100m_b = q100m_d != NULL ? q100m_make(Q100M_BAR_CLASS, WS_CHILD | WS_VISIBLE, q100m_d, -2, -2,
                                           Q100M_DOCK_W - 10, Q100M_DOCK_H + 2, 3)
                              : NULL;
    if (q100m_f != NULL) {
        ShowWindow(q100m_f, SW_SHOW);
        UpdateWindow(q100m_f);
        SetForegroundWindow(q100m_f);
    }
    probe_quiet--;
    probe_name_window(q100m_f, "f");
    probe_name_window(q100m_d, "d");
    probe_name_window(q100m_k, "k");
    probe_name_window(q100m_b, "b");
    probe_check(q100m_b != NULL && q100m_k != NULL, "windows made");
    if (q100m_b == NULL || q100m_k == NULL) {
        if (q100m_f != NULL) {
            DestroyWindow(q100m_f);
        }
        q100m_f = NULL;
        return;
    }
    q100m_pump(Q100M_SETTLE_MS, 0);
    q100m_owed_lines(c->tag);
    q100m_place_line(c->tag, q100m_d);
    q100m_place_line(c->tag, q100m_b);
    q100m_ink(c->tag);

    if (c->hides) {
        q100m_phase(c->tag, "h");
        q100m_bar_shown(c->tag, 0);
        q100m_owed_lines(c->tag);
    }
    q100m_phase(c->tag, "0");
    q100m_lay_out(c->tag, top, height, top);
    q100m_owed_lines(c->tag);
    q100m_place_line(c->tag, q100m_d);
    q100m_place_line(c->tag, q100m_k);
    q100m_phase(c->tag, "q");
    q100m_pump(Q100M_PUMP_MS, 1);
    q100m_owed_lines(c->tag);

    if (c->hides) {
        q100m_phase(c->tag, "s");
        q100m_bar_shown(c->tag, 1);
        q100m_owed_lines(c->tag);
        q100m_place_line(c->tag, q100m_b);
    }
    q100m_phase(c->tag, "1");
    q100m_lay_out(c->tag, Q100M_DOCK_TOP, Q100M_DOCK_H, Q100M_DOCK_TOP);
    q100m_owed_lines(c->tag);
    q100m_place_line(c->tag, q100m_d);
    q100m_place_line(c->tag, q100m_k);
    q100m_phase(c->tag, "p");
    q100m_pump(Q100M_PUMP_MS, 1);
    q100m_owed_lines(c->tag);
    q100m_ink(c->tag);

    probe_phase("drop");
    probe_quiet++;
    DestroyWindow(q100m_f);
    q100m_f = NULL;
    q100m_d = NULL;
    q100m_k = NULL;
    q100m_b = NULL;
    q100m_pump(Q100M_SETTLE_MS, 0);
    probe_quiet--;
}

static void q100m_size_line(const char *tag, const char *step, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_start("mmr");
    probe_str("c", tag);
    probe_str("s", step);
    probe_point("sz", rect.right - rect.left, rect.bottom - rect.top);
    probe_end();
}

/* A hidden window of @p c->style made 60x40, then sized to 400x350 and to 60x40. */
static void q100m_limit_case(const Q100MLimit *c)
{
    HWND window;

    if (q100m_late(c->tag)) {
        return;
    }
    probe_forget_windows(0);
    q100m_phase(c->tag, "m");
    q100m_pending = "w";
    window = q100m_make(Q100M_LIMIT_CLASS, c->style, NULL, 420, 60, 60, 40, 0);
    q100m_pending = NULL;
    probe_name_window(window, "w");
    probe_check(window != NULL, "limits window made");
    if (window == NULL) {
        return;
    }
    q100m_size_line(c->tag, "made", window);
    q100m_phase(c->tag, "b");
    SetWindowPos(window, NULL, 0, 0, 400, 350, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q100m_size_line(c->tag, "big", window);
    q100m_phase(c->tag, "s");
    SetWindowPos(window, NULL, 0, 0, 60, 40, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q100m_size_line(c->tag, "small", window);
    probe_phase("drop");
    probe_quiet++;
    DestroyWindow(window);
    q100m_pump(50, 0);
    probe_quiet--;
}

static void q100m_move(void)
{
    DWORD index;

    q100m_register(Q100M_CLASS, q100m_proc, Q100M_WHITE);
    q100m_register(Q100M_DOCK_CLASS, q100m_proc, Q100M_GREY);
    q100m_register(Q100M_BAR_CLASS, q100m_proc, Q100M_BLUE);
    q100m_register(Q100M_LIMIT_CLASS, q100m_limit_proc, Q100M_WHITE);
    for (index = 0; index < sizeof(q100m_layouts) / sizeof(q100m_layouts[0]); index++) {
        q100m_layout_case(&q100m_layouts[index]);
    }
    for (index = 0; index < sizeof(q100m_limits) / sizeof(q100m_limits[0]); index++) {
        q100m_limit_case(&q100m_limits[index]);
    }
}

/* ---- Q100CWUD: CW_USEDEFAULT ------------------------------------------------------- */

static HWND q100m_place_window(DWORD style, long x, long y, long width, long height)
{
    return CreateWindowExA(0, Q100M_PLACE_CLASS, "Q100", style, x, y, width, height, NULL, NULL,
                           q100m_instance, NULL);
}

static void q100m_place_rect_line(const char *sequence, DWORD index, HWND window, RECT *rect)
{
    probe_zero(rect, sizeof(*rect));
    if (window != NULL) {
        GetWindowRect(window, rect);
    }
    probe_start("cw");
    probe_str("s", sequence);
    probe_u32("n", index);
    probe_u32("ok", (DWORD) (window != NULL));
    probe_rect("rc", rect);
    probe_end();
}

/* One window placed and sized by default, read and destroyed; its rectangle in @p rect. */
static void q100m_default_once(const char *sequence, DWORD index, RECT *rect, int printed)
{
    HWND window = q100m_place_window(WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, CW_USEDEFAULT, 0);

    probe_zero(rect, sizeof(*rect));
    if (printed) {
        q100m_place_rect_line(sequence, index, window, rect);
    } else if (window != NULL) {
        GetWindowRect(window, rect);
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
}

static int q100m_same(const RECT *a, const RECT *b)
{
    return a->left == b->left && a->top == b->top && a->right == b->right &&
           a->bottom == b->bottom;
}

static void q100m_metrics_line(void)
{
    RECT work;

    probe_zero(&work, sizeof(work));
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    probe_start("met");
    probe_s32("cap", GetSystemMetrics(SM_CYCAPTION));
    probe_s32("fx", GetSystemMetrics(SM_CXFRAME));
    probe_s32("fy", GetSystemMetrics(SM_CYFRAME));
    probe_s32("isx", GetSystemMetrics(SM_CXICONSPACING));
    probe_s32("isy", GetSystemMetrics(SM_CYICONSPACING));
    probe_s32("iy", GetSystemMetrics(SM_CYICON));
    probe_end();
    probe_start("met2");
    probe_rect("work", &work);
    probe_end();
}

static void q100m_places(void)
{
    RECT places[Q100M_PLACES_A];
    RECT rect;
    DWORD index;
    DWORD period = 0;
    DWORD sought = 0;
    DWORD more = 0;
    int found = 0;

    q100m_register(Q100M_PLACE_CLASS, q100m_plain_proc, Q100M_WHITE);
    q100m_metrics_line();
    probe_quiet++;

    /* a: all alive at once, placed and sized by default. */
    for (index = 0; index < Q100M_PLACES_A; index++) {
        q100m_kept[index] =
            q100m_place_window(WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, CW_USEDEFAULT, 0);
        q100m_place_rect_line("a", index, q100m_kept[index], &places[index]);
    }
    for (index = 0; index < Q100M_PLACES_A; index++) {
        if (q100m_kept[index] != NULL) {
            DestroyWindow(q100m_kept[index]);
        }
        q100m_kept[index] = NULL;
    }
    q100m_first = places[0];
    for (index = 1; index < Q100M_PLACES_A && period == 0; index++) {
        if (q100m_same(&places[index], &q100m_first)) {
            period = index;
        }
    }

    /* b: placed by default, with a size of their own. */
    for (index = 0; index < 6; index++) {
        q100m_kept[index] = q100m_place_window(WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, 200, 100);
        q100m_place_rect_line("b", index, q100m_kept[index], &rect);
    }
    for (index = 0; index < 6; index++) {
        if (q100m_kept[index] != NULL) {
            DestroyWindow(q100m_kept[index]);
        }
        q100m_kept[index] = NULL;
    }

    /* c: a place of their own, sized by default; d: placed by default after them. */
    for (index = 0; index < 3; index++) {
        q100m_kept[index] = q100m_place_window(WS_OVERLAPPEDWINDOW, 30, 40, CW_USEDEFAULT, 0);
        q100m_place_rect_line("c", index, q100m_kept[index], &rect);
    }
    for (index = 0; index < 3; index++) {
        q100m_kept[3 + index] =
            q100m_place_window(WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, CW_USEDEFAULT, 0);
        q100m_place_rect_line("d", index, q100m_kept[3 + index], &rect);
    }
    for (index = 0; index < 6; index++) {
        if (q100m_kept[index] != NULL) {
            DestroyWindow(q100m_kept[index]);
        }
        q100m_kept[index] = NULL;
    }

    /* e: a popup placed by default; f: the default window after it. */
    q100m_kept[0] = q100m_place_window(WS_POPUP | WS_CAPTION, CW_USEDEFAULT, 0, CW_USEDEFAULT, 0);
    q100m_place_rect_line("e", 0, q100m_kept[0], &rect);
    q100m_default_once("f", 0, &rect, 1);
    if (q100m_kept[0] != NULL) {
        DestroyWindow(q100m_kept[0]);
    }
    q100m_kept[0] = NULL;

    /* g: one at a time, each destroyed before the next is made. */
    for (index = 0; index < 9; index++) {
        q100m_default_once("g", index, &rect, 1);
    }

    /*
     * Back to where the count stood: default windows until one lands where the
     * first did, then one period less one, so that the next would land there
     * again.
     */
    if (period != 0) {
        for (sought = 0; sought < 2 * period + 2 && !found; sought++) {
            q100m_default_once("r", sought, &rect, 0);
            found = q100m_same(&rect, &q100m_first);
        }
        if (found) {
            for (more = 0; more + 1 < period; more++) {
                q100m_default_once("r", more, &rect, 0);
            }
        }
    }
    probe_quiet--;
    probe_start("cwr");
    probe_u32("p", period);
    probe_u32("seek", sought);
    probe_u32("more", more);
    probe_u32("restored", (DWORD) found);
    probe_end();
}

void w95t_entry(void)
{
    HMODULE user;
    int places = probe_has_argument(Q100M_PLACES_WORD);
    const char *id = places ? Q100M_PLACES_ID : Q100M_MOVE_ID;

    probe_no_fault_box();
    q100m_instance = GetModuleHandleA(NULL);
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    probe_in_park();
    q100m_started = GetTickCount();

    user = GetModuleHandleA("USER32.DLL");
    q100m_window_from_dc =
        user != NULL ? (Q100MWindowFromDC) GetProcAddress(user, "WindowFromDC") : NULL;
    probe_start("bind");
    probe_u32("wfdc", (DWORD) (q100m_window_from_dc != NULL));
    probe_end();

    if (places) {
        q100m_places();
    } else {
        q100m_move();
    }
    probe_env("end");
    probe_finish();
}
