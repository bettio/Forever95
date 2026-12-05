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
 * WM_NCPAINT's two forms and the frame a window keeps of its own (Q100NCP).
 *
 * Windows 95 hands WM_NCPAINT either 1 or a region. COMCTL32's list and tree
 * views (Q51CCD, Q81CCE) fit one reading: 1 only while the window's update
 * is untouched since it became whole, at a creation or a reframe, and a
 * region after any later invalidation. Each case here does one of those
 * things to a bordered child c (grey) of the window p (white), or to a
 * captioned popup q, and paints it with UpdateWindow:
 *
 *   mk   c made visible;            mkp  ...then part of it invalidated;
 *   mkw  ...then all of its client; mkv  ...validated whole, then a part;
 *   fc   a painted c reframed (SWP_FRAMECHANGED);  fcp  ...then a part;
 *   sh   a hidden c shown;          shp  ...then a part;
 *   rf   RedrawWindow with RDW_FRAME on a painted c;
 *   rfe  ...with RDW_ERASE too, then a part invalidated;
 *   rfp  RDW_FRAME with a rectangle of the client;
 *   gr   a painted c made larger;   nb   a frameless c made, then a part;
 *   tf   a painted q reframed;      tfp  ...then a part;
 *   ts   a hidden q shown by SW_SHOWNA, then a part.
 *
 * Phases: <case> (the action), <case>u (UpdateWindow), <case>q (the paints
 * that follow). WM_NCPAINT's region is read on an "ncr" line (its kind, box
 * from the window's corner and rectangles), each WM_ERASEBKGND's DC on an
 * "eb" line, each paint on a "ps" line (rcPaint, fErase, clip box), and what
 * c and p owe after each step on "upd" lines.
 *
 * Then WM_NCCALCSIZE answered by the program itself, against the frame its
 * styles draw: cs0 an overlapped window whose answer is its whole rectangle,
 * cs1 the default answer six pixels in on every side, cs2 the default answer
 * six in at the sides with its top given back over the caption, cs3 a
 * bordered child answering its whole rectangle. Each is made and shown
 * (phase <case>), then reframed (<case>f); after each: its rectangles ("cs":
 * the client's size and its corner from the window's), WM_NCHITTEST at the
 * caption, the left edge and the middle ("ht", DefWindowProcA's answers) and
 * the pixels there ("cpx": the client's red, or the frame).
 *
 * They answer what was open: NCPAINT's form, what it is after a partial
 * invalidation, and whether a side given back to the client keeps the styled
 * frame outside it. Nothing outside this probe's windows changes.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q100N_ID "Q100NCP"

#define Q100N_MAIN_CLASS "W95T_Q100NM"
#define Q100N_CHILD_CLASS "W95T_Q100NC"
#define Q100N_CALC_CLASS "W95T_Q100NK"

#define Q100N_LATE_MS 30000UL
#define Q100N_SETTLE_MS 150
#define Q100N_PUMP_MS 200
#define Q100N_PUMP_CAP 400
#define Q100N_WM_SYSTIMER 0x0118
#define Q100N_INSET 6

#define Q100N_WHITE RGB(255, 255, 255)
#define Q100N_GREY RGB(192, 192, 192)
#define Q100N_RED RGB(255, 0, 0)

/* What each form case does. */
#define Q100N_MADE 1
#define Q100N_MADE_PART 2
#define Q100N_MADE_WHOLE 3
#define Q100N_MADE_VALID 4
#define Q100N_FRAME 5
#define Q100N_FRAME_PART 6
#define Q100N_SHOWN 7
#define Q100N_SHOWN_PART 8
#define Q100N_REDRAW 9
#define Q100N_REDRAW_ERASE_PART 10
#define Q100N_REDRAW_PART 11
#define Q100N_GROWN 12
#define Q100N_BARE_PART 13
#define Q100N_TOP_FRAME 14
#define Q100N_TOP_FRAME_PART 15
#define Q100N_TOP_SHOWN_PART 16

/* How the calculating class answers WM_NCCALCSIZE. */
#define Q100N_CALC_WHOLE 0
#define Q100N_CALC_INSET 1
#define Q100N_CALC_TOP 2

typedef HWND(WINAPI *Q100NWindowFromDC)(HDC dc);

typedef struct Q100NCase
{
    const char *tag;
    const char *updated;
    const char *pumped;
    int how;
} Q100NCase;

/* probe_phase keeps the name it is given, so each phase's name is a literal here. */
static const Q100NCase q100n_cases[] = {
    {"mk", "mku", "mkq", Q100N_MADE},
    {"mkp", "mkpu", "mkpq", Q100N_MADE_PART},
    {"mkw", "mkwu", "mkwq", Q100N_MADE_WHOLE},
    {"mkv", "mkvu", "mkvq", Q100N_MADE_VALID},
    {"fc", "fcu", "fcq", Q100N_FRAME},
    {"fcp", "fcpu", "fcpq", Q100N_FRAME_PART},
    {"sh", "shu", "shq", Q100N_SHOWN},
    {"shp", "shpu", "shpq", Q100N_SHOWN_PART},
    {"rf", "rfu", "rfq", Q100N_REDRAW},
    {"rfe", "rfeu", "rfeq", Q100N_REDRAW_ERASE_PART},
    {"rfp", "rfpu", "rfpq", Q100N_REDRAW_PART},
    {"gr", "gru", "grq", Q100N_GROWN},
    {"nb", "nbu", "nbq", Q100N_BARE_PART},
    {"tf", "tfu", "tfq", Q100N_TOP_FRAME},
    {"tfp", "tfpu", "tfpq", Q100N_TOP_FRAME_PART},
    {"ts", "tsu", "tsq", Q100N_TOP_SHOWN_PART},
};

typedef struct Q100NCalc
{
    const char *tag;
    const char *framed;
    int mode;
    int child;
} Q100NCalc;

static const Q100NCalc q100n_calcs[] = {
    {"cs0", "cs0f", Q100N_CALC_WHOLE, 0},
    {"cs1", "cs1f", Q100N_CALC_INSET, 0},
    {"cs2", "cs2f", Q100N_CALC_TOP, 0},
    {"cs3", "cs3f", Q100N_CALC_WHOLE, 1},
};

static HINSTANCE q100n_instance;
static DWORD q100n_started;
static HWND q100n_p;
static HWND q100n_w;
static const char *q100n_pending;
static int q100n_calc_mode;
static Q100NWindowFromDC q100n_window_from_dc;
static BYTE q100n_data[1024];

/* ---- lines ----------------------------------------------------------------------- */

static int q100n_late(const char *tag)
{
    if (GetTickCount() - q100n_started < Q100N_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

static void q100n_region_line(HWND window, HRGN region)
{
    RGNDATA *data = (RGNDATA *) q100n_data;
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
    if (size != 0 && size <= sizeof(q100n_data) && GetRegionData(region, size, data) != 0) {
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

static void q100n_erase_line(HWND window, HDC dc)
{
    HWND owner = NULL;
    RECT box;
    int kind;

    probe_zero(&box, sizeof(box));
    kind = GetClipBox(dc, &box);
    if (q100n_window_from_dc != NULL) {
        owner = q100n_window_from_dc(dc);
    }
    probe_start("eb");
    probe_window("w", window);
    if (q100n_window_from_dc != NULL) {
        probe_window("dcw", owner);
    } else {
        probe_str("dcw", "na");
    }
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
}

static void q100n_update_line(const char *tag, HWND window)
{
    RECT rect;
    HRGN region;
    BOOL answer;
    int kind = -1;

    if (window == NULL) {
        return;
    }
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

/* ---- the windows ------------------------------------------------------------------ */

static LRESULT q100n_paint(HWND window, int traced)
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

/* The calculating class's answer, in place of the client its styles leave. */
static LRESULT q100n_calc_size(HWND window, WPARAM wparam, LPARAM lparam, int traced)
{
    RECT *rect = (RECT *) lparam;
    RECT proposed;
    LRESULT result;

    if (rect == NULL) {
        return DefWindowProcA(window, WM_NCCALCSIZE, wparam, lparam);
    }
    proposed = *rect;
    result = DefWindowProcA(window, WM_NCCALCSIZE, wparam, lparam);
    if (q100n_calc_mode == Q100N_CALC_WHOLE) {
        *rect = proposed;
        result = 0;
    } else if (q100n_calc_mode == Q100N_CALC_INSET) {
        rect->left += Q100N_INSET;
        rect->top += Q100N_INSET;
        rect->right -= Q100N_INSET;
        rect->bottom -= Q100N_INSET;
    } else {
        rect->left += Q100N_INSET;
        rect->right -= Q100N_INSET;
        rect->top = proposed.top;
    }
    if (traced) {
        probe_start("nca");
        probe_window("w", window);
        probe_s32("m", q100n_calc_mode);
        probe_rect("in", &proposed);
        probe_rect("out", rect);
        probe_hex("r", (DWORD) result);
        probe_end();
    }
    return result;
}

static LRESULT q100n_traced(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int calc)
{
    char kind;
    int traced;
    LRESULT result;

    /* A window made inside a traced phase is named at its first message. */
    if (q100n_pending != NULL && (message == WM_NCCREATE || message == WM_GETMINMAXINFO)) {
        probe_name_window(window, q100n_pending);
        q100n_pending = NULL;
    }
    kind = probe_ms_enter();
    traced = probe_quiet == 0 && message != WM_TIMER && message != Q100N_WM_SYSTIMER;
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NCPAINT && wparam > 1) {
            q100n_region_line(window, (HRGN) wparam);
        } else if (message == WM_ERASEBKGND && wparam != 0) {
            q100n_erase_line(window, (HDC) wparam);
        }
    }
    if (message == WM_PAINT) {
        result = q100n_paint(window, traced);
    } else if (calc && message == WM_NCCALCSIZE) {
        result = q100n_calc_size(window, wparam, lparam, traced);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q100n_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100n_traced(window, message, wparam, lparam, 0);
}

static LRESULT CALLBACK q100n_calc_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100n_traced(window, message, wparam, lparam, 1);
}

static void q100n_register(const char *name, WNDPROC proc, COLORREF colour)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q100n_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(colour);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q100n_pump(DWORD ms, int traced)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    if (!traced) {
        probe_quiet++;
    }
    for (;;) {
        while (count < Q100N_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q100N_WM_SYSTIMER) {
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

static HWND q100n_child(DWORD style)
{
    return CreateWindowExA(0, Q100N_CHILD_CLASS, "Q100", WS_CHILD | style, 20, 20, 160, 100,
                           q100n_p, (HMENU) 1, q100n_instance, NULL);
}

/* A captioned popup clear of p's corner, hidden. */
static HWND q100n_top(void)
{
    return CreateWindowExA(0, Q100N_CHILD_CLASS, "Q100", WS_POPUP | WS_CAPTION | WS_SYSMENU, 330,
                           40, 200, 140, q100n_p, NULL, q100n_instance, NULL);
}

static void q100n_drop(void)
{
    probe_quiet++;
    if (q100n_w != NULL && IsWindow(q100n_w)) {
        DestroyWindow(q100n_w);
    }
    q100n_w = NULL;
    q100n_pump(Q100N_SETTLE_MS, 0);
    probe_quiet--;
}

/* ---- the NCPAINT form cases ------------------------------------------------------- */

static int q100n_made_here(int how)
{
    return how == Q100N_MADE || how == Q100N_MADE_PART || how == Q100N_MADE_WHOLE ||
           how == Q100N_MADE_VALID || how == Q100N_BARE_PART;
}

static int q100n_top_case(int how)
{
    return how == Q100N_TOP_FRAME || how == Q100N_TOP_FRAME_PART || how == Q100N_TOP_SHOWN_PART;
}

/* The window each case starts from, made quietly; NULL for the cases that make it. */
static HWND q100n_set_up(int how)
{
    HWND window = NULL;

    probe_quiet++;
    if (how == Q100N_SHOWN || how == Q100N_SHOWN_PART) {
        window = q100n_child(WS_BORDER);
    } else if (how == Q100N_TOP_SHOWN_PART) {
        window = q100n_top();
    } else if (how == Q100N_TOP_FRAME || how == Q100N_TOP_FRAME_PART) {
        window = q100n_top();
        if (window != NULL) {
            ShowWindow(window, SW_SHOWNA);
            UpdateWindow(window);
        }
    } else if (!q100n_made_here(how)) {
        window = q100n_child(WS_BORDER | WS_VISIBLE);
        if (window != NULL) {
            UpdateWindow(window);
        }
    }
    q100n_pump(Q100N_SETTLE_MS, 0);
    probe_quiet--;
    return window;
}

static void q100n_act(int how, RECT *part)
{
    UINT reframe = SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;

    switch (how) {
        case Q100N_MADE:
        case Q100N_MADE_PART:
        case Q100N_MADE_WHOLE:
        case Q100N_MADE_VALID:
            q100n_pending = "c";
            q100n_w = q100n_child(WS_BORDER | WS_VISIBLE);
            q100n_pending = NULL;
            break;
        case Q100N_BARE_PART:
            q100n_pending = "c";
            q100n_w = q100n_child(WS_VISIBLE);
            q100n_pending = NULL;
            break;
        case Q100N_FRAME:
        case Q100N_FRAME_PART:
        case Q100N_TOP_FRAME:
        case Q100N_TOP_FRAME_PART:
            SetWindowPos(q100n_w, NULL, 0, 0, 0, 0, reframe);
            break;
        case Q100N_SHOWN:
        case Q100N_SHOWN_PART:
            ShowWindow(q100n_w, SW_SHOW);
            break;
        case Q100N_TOP_SHOWN_PART:
            ShowWindow(q100n_w, SW_SHOWNA);
            break;
        case Q100N_REDRAW:
            RedrawWindow(q100n_w, NULL, NULL, RDW_INVALIDATE | RDW_FRAME);
            break;
        case Q100N_REDRAW_ERASE_PART:
            RedrawWindow(q100n_w, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE);
            break;
        case Q100N_REDRAW_PART:
            RedrawWindow(q100n_w, part, NULL, RDW_INVALIDATE | RDW_FRAME);
            break;
        case Q100N_GROWN:
            SetWindowPos(q100n_w, NULL, 0, 0, 200, 130, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            break;
        default:
            break;
    }
    if (q100n_w == NULL) {
        return;
    }
    if (how == Q100N_MADE_WHOLE) {
        InvalidateRect(q100n_w, NULL, TRUE);
    } else if (how == Q100N_MADE_VALID) {
        ValidateRect(q100n_w, NULL);
        InvalidateRect(q100n_w, part, TRUE);
    } else if (how == Q100N_MADE_PART || how == Q100N_FRAME_PART || how == Q100N_SHOWN_PART ||
               how == Q100N_REDRAW_ERASE_PART || how == Q100N_BARE_PART ||
               how == Q100N_TOP_FRAME_PART || how == Q100N_TOP_SHOWN_PART) {
        InvalidateRect(q100n_w, part, TRUE);
    }
}

static void q100n_form_case(const Q100NCase *c)
{
    RECT part;
    const char *name = q100n_top_case(c->how) ? "q" : "c";

    if (q100n_late(c->tag)) {
        return;
    }
    probe_forget_windows(1);
    part.left = 10;
    part.top = 10;
    part.right = 40;
    part.bottom = 30;
    q100n_w = q100n_set_up(c->how);
    if (q100n_w != NULL) {
        probe_name_window(q100n_w, name);
    }
    probe_start("pre");
    probe_str("c", c->tag);
    probe_u32("made", (DWORD) (q100n_w != NULL));
    probe_u32("vis", (DWORD) (q100n_w != NULL && IsWindowVisible(q100n_w)));
    probe_u32("u", (DWORD) (q100n_w != NULL && GetUpdateRect(q100n_w, NULL, FALSE)));
    probe_u32("up", (DWORD) GetUpdateRect(q100n_p, NULL, FALSE));
    probe_end();

    probe_phase(c->tag);
    q100n_act(c->how, &part);
    probe_check(q100n_w != NULL, "case window");
    if (q100n_w == NULL) {
        return;
    }
    q100n_update_line(c->tag, q100n_w);
    q100n_update_line(c->tag, q100n_p);

    probe_phase(c->updated);
    UpdateWindow(q100n_w);
    q100n_update_line(c->tag, q100n_w);

    probe_phase(c->pumped);
    q100n_pump(Q100N_PUMP_MS, 1);
    q100n_update_line(c->tag, q100n_w);
    q100n_update_line(c->tag, q100n_p);
    q100n_drop();
}

/* ---- WM_NCCALCSIZE's own frame ---------------------------------------------------- */

static COLORREF q100n_screen_pixel(long x, long y)
{
    HDC screen = GetDC(NULL);
    COLORREF colour = CLR_INVALID;

    if (screen != NULL) {
        colour = GetPixel(screen, x, y);
        ReleaseDC(NULL, screen);
    }
    return colour;
}

/* The client's size and its corner from the window's; three points' hit tests and pixels. */
static void q100n_calc_lines(const char *tag, HWND window, int child)
{
    RECT frame;
    RECT client;
    POINT corner;
    long width;
    long height;
    long caption_y;
    LRESULT hit_caption;
    LRESULT hit_edge;
    LRESULT hit_middle;
    COLORREF px_caption;
    COLORREF px_edge;
    COLORREF px_middle;

    probe_zero(&frame, sizeof(frame));
    probe_zero(&client, sizeof(client));
    GetWindowRect(window, &frame);
    GetClientRect(window, &client);
    corner.x = 0;
    corner.y = 0;
    ClientToScreen(window, &corner);
    width = frame.right - frame.left;
    height = frame.bottom - frame.top;
    caption_y = child ? 0 : GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;
    hit_caption = probe_ask(window, WM_NCHITTEST, 0,
                            MAKELPARAM(frame.left + width / 2, frame.top + caption_y));
    hit_edge = probe_ask(window, WM_NCHITTEST, 0, MAKELPARAM(frame.left, frame.top + height / 2));
    hit_middle = probe_ask(window, WM_NCHITTEST, 0,
                           MAKELPARAM(frame.left + width / 2, frame.top + height / 2));
    px_caption = q100n_screen_pixel(frame.left + width / 2, frame.top + caption_y);
    px_edge = q100n_screen_pixel(frame.left, frame.top + height / 2);
    px_middle = q100n_screen_pixel(frame.left + width / 2, frame.top + height / 2);

    probe_start("cs");
    probe_str("c", tag);
    probe_point("wsz", width, height);
    probe_point("csz", client.right - client.left, client.bottom - client.top);
    probe_point("at", corner.x - frame.left, corner.y - frame.top);
    probe_end();
    probe_start("ht");
    probe_str("c", tag);
    probe_s32("cap", (long) hit_caption);
    probe_s32("edge", (long) hit_edge);
    probe_s32("mid", (long) hit_middle);
    probe_s32("cy", caption_y);
    probe_end();
    probe_start("cpx");
    probe_str("c", tag);
    probe_hex("cap", px_caption);
    probe_hex("edge", px_edge);
    probe_hex("mid", px_middle);
    probe_end();
}

static void q100n_calc_case(const Q100NCalc *c)
{
    UINT reframe = SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;

    if (q100n_late(c->tag)) {
        return;
    }
    probe_forget_windows(1);
    q100n_calc_mode = c->mode;
    probe_phase(c->tag);
    q100n_pending = "k";
    if (c->child) {
        q100n_w = CreateWindowExA(0, Q100N_CALC_CLASS, "Q100", WS_CHILD | WS_BORDER | WS_VISIBLE,
                                  200, 20, 160, 100, q100n_p, (HMENU) 2, q100n_instance, NULL);
    } else {
        q100n_w = CreateWindowExA(0, Q100N_CALC_CLASS, "Q100", WS_OVERLAPPEDWINDOW, 330, 200, 200,
                                  150, NULL, NULL, q100n_instance, NULL);
        if (q100n_w != NULL) {
            ShowWindow(q100n_w, SW_SHOWNA);
        }
    }
    q100n_pending = NULL;
    probe_check(q100n_w != NULL, "calc window");
    if (q100n_w == NULL) {
        return;
    }
    UpdateWindow(q100n_w);
    q100n_pump(Q100N_SETTLE_MS, 1);
    q100n_calc_lines(c->tag, q100n_w, c->child);

    probe_phase(c->framed);
    SetWindowPos(q100n_w, NULL, 0, 0, 0, 0, reframe);
    UpdateWindow(q100n_w);
    q100n_pump(Q100N_SETTLE_MS, 1);
    q100n_calc_lines(c->framed, q100n_w, c->child);
    q100n_drop();
}

void w95t_entry(void)
{
    HMODULE user;
    DWORD index;

    probe_no_fault_box();
    q100n_instance = GetModuleHandleA(NULL);
    probe_begin(Q100N_ID);
    probe_in_init(Q100N_ID);
    probe_env("start");
    probe_in_park();
    q100n_started = GetTickCount();

    user = GetModuleHandleA("USER32.DLL");
    q100n_window_from_dc =
        user != NULL ? (Q100NWindowFromDC) GetProcAddress(user, "WindowFromDC") : NULL;
    probe_start("bind");
    probe_u32("wfdc", (DWORD) (q100n_window_from_dc != NULL));
    probe_end();

    q100n_register(Q100N_MAIN_CLASS, q100n_proc, Q100N_WHITE);
    q100n_register(Q100N_CHILD_CLASS, q100n_proc, Q100N_GREY);
    q100n_register(Q100N_CALC_CLASS, q100n_calc_proc, Q100N_RED);

    probe_quiet++;
    q100n_p = CreateWindowExA(0, Q100N_MAIN_CLASS, "Q100", WS_OVERLAPPEDWINDOW, 10, 10, 300, 220,
                              NULL, NULL, q100n_instance, NULL);
    if (q100n_p != NULL) {
        ShowWindow(q100n_p, SW_SHOW);
        UpdateWindow(q100n_p);
        SetForegroundWindow(q100n_p);
    }
    q100n_pump(Q100N_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(q100n_p, "p");
    probe_check(q100n_p != NULL, "p made");
    if (q100n_p != NULL) {
        for (index = 0; index < sizeof(q100n_cases) / sizeof(q100n_cases[0]); index++) {
            q100n_form_case(&q100n_cases[index]);
        }
        for (index = 0; index < sizeof(q100n_calcs) / sizeof(q100n_calcs[0]); index++) {
            q100n_calc_case(&q100n_calcs[index]);
        }
        probe_phase("close");
        probe_quiet++;
        DestroyWindow(q100n_p);
        q100n_pump(Q100N_SETTLE_MS, 0);
        probe_quiet--;
    }
    probe_env("end");
    probe_finish();
}
