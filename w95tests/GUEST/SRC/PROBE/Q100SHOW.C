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
 * ShowWindow without the activation (Q100SHOW). Paint shows its thumbnail,
 * a captioned popup owned by its frame that does not clip its children, with
 * ShowWindow(SW_SHOWNOACTIVATE) after the view inside it was made visible,
 * and then draws the view through UpdateWindow before the popup's own
 * WM_PAINT comes. No probe ever traced such a show of a window with a client,
 * so here each case makes a fresh popup t (yellow) holding a visible view v
 * (a green background it paints blue), over and owned by the active window m
 * (white), and shows it:
 *
 *   sna  SW_SHOWNOACTIVATE, Paint's way;
 *   sha  SW_SHOWNA;
 *   snc  SW_SHOWNOACTIVATE, t clipping its children;
 *   snu  SW_SHOWNOACTIVATE, t owned by nothing;
 *   snb  SW_SHOWNOACTIVATE, t a bordered popup with no caption;
 *   sws  SW_SHOW, the activating show, beside them.
 *
 * Each traces the call's messages to m, t and v (phase <case>), what each
 * window owes when it returns ("upd": GetUpdateRect, and GetUpdateRgn's kind),
 * who is active, in front and focused ("st"), this probe's windows from the
 * top of the stack ("z": '+' for any run of other visible windows between
 * them), and three pixels ("px": v's middle, t's client beside v, m's client
 * clear of t). Then v's UpdateWindow (phase <case>u) and the paints that
 * follow (phase <case>p), each followed by the same lines. WM_NCPAINT's
 * region is read on an "ncr" line (its kind, its box from the window's corner
 * and its rectangles), each WM_ERASEBKGND's DC on an "eb" line (the window
 * WindowFromDC names, the clip box) and each paint on a "ps" line (rcPaint,
 * fErase, the clip box).
 *
 * Then what the two commands do to a window that is not hidden: SW_SHOWNA and
 * SW_SHOWNOACTIVATE given to a visible window x lying under m (vna, vno:
 * does it rise?), and to a window y minimized and shown (mna, mno) or
 * minimized and hidden (hna, hno): restored, or left an icon?
 *
 * They answer window.c:1175 (a window shown without the activation is erased
 * inside the call) and window.c:1538 (SW_SHOWNOACTIVATE and SW_SHOWNA as
 * Windows 95 documents them). Nothing outside this probe's windows changes.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q100S_ID "Q100SHOW"

#define Q100S_MAIN_CLASS "W95T_Q100SM"
#define Q100S_POPUP_CLASS "W95T_Q100ST"
#define Q100S_VIEW_CLASS "W95T_Q100SV"
#define Q100S_OTHER_CLASS "W95T_Q100SX"

/* Past this a case is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q100S_LATE_MS 30000UL
#define Q100S_SETTLE_MS 150
#define Q100S_PUMP_MS 300
#define Q100S_PUMP_CAP 400
#define Q100S_WM_SYSTIMER 0x0118

#define Q100S_POPUP_STYLE (WS_POPUP | WS_CAPTION | WS_SYSMENU)

/* Pure colours, which a true-colour screen gives back unchanged. */
#define Q100S_WHITE RGB(255, 255, 255)
#define Q100S_YELLOW RGB(255, 255, 0)
#define Q100S_GREEN RGB(0, 255, 0)
#define Q100S_BLUE RGB(0, 0, 255)
#define Q100S_CYAN RGB(0, 255, 255)

typedef HWND(WINAPI *Q100SWindowFromDC)(HDC dc);

typedef struct Q100SCase
{
    const char *tag;
    const char *updated;
    const char *pumped;
    int command;
    DWORD style;
    int owned;
} Q100SCase;

/* probe_phase keeps the name it is given, so each phase's name is a literal here. */
static const Q100SCase q100s_cases[] = {
    {"sna", "snau", "snap", SW_SHOWNOACTIVATE, Q100S_POPUP_STYLE, 1},
    {"sha", "shau", "shap", SW_SHOWNA, Q100S_POPUP_STYLE, 1},
    {"snc", "sncu", "sncp", SW_SHOWNOACTIVATE, Q100S_POPUP_STYLE | WS_CLIPCHILDREN, 1},
    {"snu", "snuu", "snup", SW_SHOWNOACTIVATE, Q100S_POPUP_STYLE, 0},
    {"snb", "snbu", "snbp", SW_SHOWNOACTIVATE, WS_POPUP | WS_BORDER, 1},
    {"sws", "swsu", "swsp", SW_SHOW, Q100S_POPUP_STYLE, 1},
};

typedef struct Q100SIconCase
{
    const char *tag;
    const char *pumped;
    int command;
    int hidden;
} Q100SIconCase;

static const Q100SIconCase q100s_icon_cases[] = {
    {"mna", "mnap", SW_SHOWNA, 0},
    {"mno", "mnop", SW_SHOWNOACTIVATE, 0},
    {"hna", "hnap", SW_SHOWNA, 1},
    {"hno", "hnop", SW_SHOWNOACTIVATE, 1},
};

static HINSTANCE q100s_instance;
static DWORD q100s_started;
static HWND q100s_m;
static HWND q100s_t;
static HWND q100s_v;
static HWND q100s_x;
static HWND q100s_y;
static HBRUSH q100s_paint_brush;
static Q100SWindowFromDC q100s_window_from_dc;
static BYTE q100s_data[1024];

/* ---- lines ----------------------------------------------------------------------- */

static int q100s_late(const char *tag)
{
    if (GetTickCount() - q100s_started < Q100S_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

/* WM_NCPAINT's region: its kind, its box from the window's corner, its rectangles. */
static void q100s_region_line(HWND window, HRGN region)
{
    RGNDATA *data = (RGNDATA *) q100s_data;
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
    if (size != 0 && size <= sizeof(q100s_data) && GetRegionData(region, size, data) != 0) {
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

/* Whose DC a WM_ERASEBKGND carries, and what of it can be drawn on. */
static void q100s_erase_line(HWND window, HDC dc)
{
    HWND owner = NULL;
    RECT box;
    int kind;

    probe_zero(&box, sizeof(box));
    kind = GetClipBox(dc, &box);
    if (q100s_window_from_dc != NULL) {
        owner = q100s_window_from_dc(dc);
    }
    probe_start("eb");
    probe_window("w", window);
    if (q100s_window_from_dc != NULL) {
        probe_window("dcw", owner);
    } else {
        probe_str("dcw", "na");
    }
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
}

static void q100s_update_line(const char *tag, HWND window)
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

static void q100s_state_line(const char *tag)
{
    HWND active = GetActiveWindow();
    HWND front = GetForegroundWindow();
    HWND focus = GetFocus();

    probe_start("st");
    probe_str("c", tag);
    probe_window("act", active);
    probe_window("fg", front);
    probe_window("foc", focus);
    probe_end();
}

static char q100s_letter(HWND window)
{
    if (window == NULL) {
        return '\0';
    }
    if (window == q100s_m) {
        return 'm';
    }
    if (window == q100s_t) {
        return 't';
    }
    if (window == q100s_x) {
        return 'x';
    }
    if (window == q100s_y) {
        return 'y';
    }
    return '\0';
}

/* This probe's windows from the top: '-' hidden, '_' minimized, '+' others between. */
static void q100s_stack_line(const char *tag)
{
    char order[40];
    DWORD length = 0;
    DWORD guard = 0;
    int others = 0;
    HWND window = GetTopWindow(NULL);

    while (window != NULL && guard < 500 && length + 4 < sizeof(order)) {
        char letter = q100s_letter(window);

        guard++;
        if (letter == '\0') {
            others = others || IsWindowVisible(window);
        } else {
            if (others) {
                order[length++] = '+';
                others = 0;
            }
            order[length++] = letter;
            if (!IsWindowVisible(window)) {
                order[length++] = '-';
            } else if (IsIconic(window)) {
                order[length++] = '_';
            }
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    if (others) {
        order[length++] = '+';
    }
    order[length] = '\0';
    probe_start("z");
    probe_str("c", tag);
    probe_str("z", length != 0 ? order : "none");
    probe_end();
}

/* A pixel of the screen at a point of @p window's client. */
static COLORREF q100s_pixel_at(HWND window, long x, long y)
{
    POINT point;
    HDC screen;
    COLORREF colour = CLR_INVALID;

    if (window == NULL || !IsWindow(window)) {
        return colour;
    }
    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    screen = GetDC(NULL);
    if (screen != NULL) {
        colour = GetPixel(screen, point.x, point.y);
        ReleaseDC(NULL, screen);
    }
    return colour;
}

static void q100s_pixel_line(const char *tag, const char *step)
{
    COLORREF view = q100s_pixel_at(q100s_v, 50, 35);
    COLORREF popup = q100s_pixel_at(q100s_t, 150, 100);
    COLORREF owner = q100s_pixel_at(q100s_m, 20, 20);

    probe_start("px");
    probe_str("c", tag);
    probe_str("s", step);
    probe_hex("v", view);
    probe_hex("t", popup);
    probe_hex("m", owner);
    probe_end();
}

static void q100s_show_line(const char *tag, HWND window, BOOL answer)
{
    RECT rect;
    BOOL visible = IsWindowVisible(window);
    BOOL iconic = IsIconic(window);
    BOOL zoomed = IsZoomed(window);

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_start("sw");
    probe_str("c", tag);
    probe_u32("r", (DWORD) answer);
    probe_u32("vis", (DWORD) visible);
    probe_u32("ic", (DWORD) iconic);
    probe_u32("zm", (DWORD) zoomed);
    probe_rect("wr", &rect);
    probe_end();
}

/* ---- the windows ------------------------------------------------------------------ */

static LRESULT q100s_paint(HWND window, int traced)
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
    /* The view paints over its background, as Paint's BitBlt of the picture does. */
    if (dc != NULL && window == q100s_v && q100s_paint_brush != NULL) {
        FillRect(dc, &paint.rcPaint, q100s_paint_brush);
    }
    EndPaint(window, &paint);
    return 0;
}

static LRESULT CALLBACK q100s_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != Q100S_WM_SYSTIMER;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NCPAINT && wparam > 1) {
            q100s_region_line(window, (HRGN) wparam);
        } else if (message == WM_ERASEBKGND && wparam != 0) {
            q100s_erase_line(window, (HDC) wparam);
        }
    }
    if (message == WM_PAINT) {
        result = q100s_paint(window, traced);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q100s_register(const char *name, COLORREF colour)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100s_proc;
    wc.hInstance = q100s_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(colour);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q100s_make(const char *name, DWORD style, HWND parent, long x, long y, long width,
                       long height)
{
    return CreateWindowExA(0, name, "Q100", style, x, y, width, height, parent, NULL,
                           q100s_instance, NULL);
}

/* Messages for this thread's windows, for @p ms; traced as 'P' and dispatched when traced. */
static void q100s_pump(DWORD ms, int traced)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    if (!traced) {
        probe_quiet++;
    }
    for (;;) {
        while (count < Q100S_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q100S_WM_SYSTIMER) {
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

/* m active and in front again, with nothing left to paint, before each case. */
static void q100s_settle(void)
{
    probe_quiet++;
    SetForegroundWindow(q100s_m);
    SetActiveWindow(q100s_m);
    q100s_pump(Q100S_SETTLE_MS, 0);
    probe_quiet--;
}

static void q100s_drop(HWND *slot)
{
    probe_quiet++;
    if (*slot != NULL && IsWindow(*slot)) {
        DestroyWindow(*slot);
    }
    if (slot == &q100s_t) {
        q100s_v = NULL;
    }
    *slot = NULL;
    q100s_pump(Q100S_SETTLE_MS, 0);
    probe_quiet--;
}

/* ---- the cases -------------------------------------------------------------------- */

static void q100s_pre_line(const char *tag, HWND window)
{
    RECT rect;
    BOOL owes;
    BOOL main_owes;
    LONG style = GetWindowLongA(window, GWL_STYLE);
    HWND active = GetActiveWindow();

    probe_zero(&rect, sizeof(rect));
    owes = GetUpdateRect(window, &rect, FALSE);
    main_owes = GetUpdateRect(q100s_m, NULL, FALSE);
    probe_start("pre");
    probe_str("c", tag);
    probe_window("act", active);
    probe_u32("vis", (DWORD) IsWindowVisible(window));
    probe_u32("ws", (DWORD) ((style & WS_VISIBLE) != 0));
    probe_u32("ic", (DWORD) IsIconic(window));
    probe_u32("u", (DWORD) owes);
    probe_u32("um", (DWORD) main_owes);
    probe_end();
}

/* A hidden popup t holding a visible view v, shown by @p c->command. */
static void q100s_hidden_case(const Q100SCase *c)
{
    LONG view_style;
    BOOL answer;

    if (q100s_late(c->tag)) {
        return;
    }
    probe_forget_windows(1);
    probe_quiet++;
    q100s_t = q100s_make(Q100S_POPUP_CLASS, c->style, c->owned ? q100s_m : NULL, 180, 100, 200,
                         150);
    q100s_v = q100s_t != NULL ? q100s_make(Q100S_VIEW_CLASS, WS_CHILD | WS_VISIBLE, q100s_t, 10,
                                           10, 100, 70)
                              : NULL;
    probe_quiet--;
    probe_name_window(q100s_t, "t");
    probe_name_window(q100s_v, "v");
    probe_check(q100s_t != NULL && q100s_v != NULL, "popup made");
    if (q100s_t == NULL || q100s_v == NULL) {
        q100s_drop(&q100s_t);
        return;
    }
    q100s_settle();
    q100s_pre_line(c->tag, q100s_t);
    view_style = GetWindowLongA(q100s_v, GWL_STYLE);
    probe_start("prev");
    probe_str("c", c->tag);
    probe_u32("ws", (DWORD) ((view_style & WS_VISIBLE) != 0));
    probe_u32("u", (DWORD) GetUpdateRect(q100s_v, NULL, FALSE));
    probe_end();

    probe_phase(c->tag);
    answer = ShowWindow(q100s_t, c->command);
    q100s_show_line(c->tag, q100s_t, answer);
    q100s_state_line(c->tag);
    q100s_stack_line(c->tag);
    q100s_update_line(c->tag, q100s_t);
    q100s_update_line(c->tag, q100s_v);
    q100s_update_line(c->tag, q100s_m);
    q100s_pixel_line(c->tag, "show");

    probe_phase(c->updated);
    UpdateWindow(q100s_v);
    q100s_update_line(c->tag, q100s_t);
    q100s_update_line(c->tag, q100s_v);
    q100s_pixel_line(c->tag, "upd");

    probe_phase(c->pumped);
    q100s_pump(Q100S_PUMP_MS, 1);
    q100s_update_line(c->tag, q100s_t);
    q100s_update_line(c->tag, q100s_v);
    q100s_pixel_line(c->tag, "pump");
    q100s_state_line(c->tag);
    q100s_drop(&q100s_t);
}

/* A visible popup x lying under m, given @p command: is it raised, activated, painted? */
static void q100s_visible_case(const char *tag, const char *pumped, int command)
{
    COLORREF under;
    COLORREF beside;
    BOOL answer;

    if (q100s_late(tag)) {
        return;
    }
    probe_forget_windows(1);
    probe_quiet++;
    q100s_x = q100s_make(Q100S_OTHER_CLASS, WS_POPUP | WS_BORDER | WS_VISIBLE, NULL, 150, 50, 200,
                         120);
    probe_quiet--;
    probe_name_window(q100s_x, "x");
    probe_check(q100s_x != NULL, "x made");
    if (q100s_x == NULL) {
        return;
    }
    q100s_settle();
    q100s_pre_line(tag, q100s_x);
    q100s_stack_line(tag);

    probe_phase(tag);
    answer = ShowWindow(q100s_x, command);
    q100s_show_line(tag, q100s_x, answer);
    q100s_state_line(tag);
    q100s_stack_line(tag);
    q100s_update_line(tag, q100s_x);
    q100s_update_line(tag, q100s_m);

    probe_phase(pumped);
    q100s_pump(Q100S_PUMP_MS, 1);
    /* x's client at (20,20) lies under m; at (180,60) it is clear of m. */
    under = q100s_pixel_at(q100s_x, 20, 20);
    beside = q100s_pixel_at(q100s_x, 180, 60);
    probe_start("pxx");
    probe_str("c", tag);
    probe_hex("under", under);
    probe_hex("beside", beside);
    probe_end();
    q100s_stack_line(tag);
    q100s_drop(&q100s_x);
}

/* A window y minimized, then hidden or not, given @p c->command. */
static void q100s_icon_case(const Q100SIconCase *c)
{
    BOOL answer;

    if (q100s_late(c->tag)) {
        return;
    }
    probe_forget_windows(1);
    probe_quiet++;
    q100s_y = q100s_make(Q100S_OTHER_CLASS, WS_OVERLAPPEDWINDOW, NULL, 330, 40, 220, 160);
    if (q100s_y != NULL) {
        ShowWindow(q100s_y, SW_SHOWMINNOACTIVE);
        if (c->hidden) {
            ShowWindow(q100s_y, SW_HIDE);
        }
    }
    probe_quiet--;
    probe_name_window(q100s_y, "y");
    probe_check(q100s_y != NULL, "y made");
    if (q100s_y == NULL) {
        return;
    }
    q100s_settle();
    q100s_pre_line(c->tag, q100s_y);

    probe_phase(c->tag);
    answer = ShowWindow(q100s_y, c->command);
    q100s_show_line(c->tag, q100s_y, answer);
    q100s_state_line(c->tag);
    q100s_stack_line(c->tag);
    q100s_update_line(c->tag, q100s_y);

    probe_phase(c->pumped);
    q100s_pump(Q100S_PUMP_MS, 1);
    q100s_show_line(c->tag, q100s_y, answer);
    q100s_state_line(c->tag);
    q100s_drop(&q100s_y);
}

void w95t_entry(void)
{
    HMODULE user;
    DWORD index;

    probe_no_fault_box();
    q100s_instance = GetModuleHandleA(NULL);
    probe_begin(Q100S_ID);
    probe_in_init(Q100S_ID);
    probe_env("start");
    probe_in_park();
    q100s_started = GetTickCount();

    /* Not every system has it (VC2's library does): taken by name. */
    user = GetModuleHandleA("USER32.DLL");
    q100s_window_from_dc =
        user != NULL ? (Q100SWindowFromDC) GetProcAddress(user, "WindowFromDC") : NULL;
    probe_start("bind");
    probe_u32("wfdc", (DWORD) (q100s_window_from_dc != NULL));
    probe_end();

    q100s_paint_brush = CreateSolidBrush(Q100S_BLUE);
    q100s_register(Q100S_MAIN_CLASS, Q100S_WHITE);
    q100s_register(Q100S_POPUP_CLASS, Q100S_YELLOW);
    q100s_register(Q100S_VIEW_CLASS, Q100S_GREEN);
    q100s_register(Q100S_OTHER_CLASS, Q100S_CYAN);

    probe_quiet++;
    q100s_m = q100s_make(Q100S_MAIN_CLASS, WS_OVERLAPPEDWINDOW, NULL, 10, 10, 300, 220);
    if (q100s_m != NULL) {
        ShowWindow(q100s_m, SW_SHOW);
        UpdateWindow(q100s_m);
    }
    probe_quiet--;
    probe_name_window(q100s_m, "m");
    probe_check(q100s_m != NULL, "m made");
    if (q100s_m != NULL) {
        q100s_settle();
        q100s_state_line("start");
        for (index = 0; index < sizeof(q100s_cases) / sizeof(q100s_cases[0]); index++) {
            q100s_hidden_case(&q100s_cases[index]);
        }
        q100s_visible_case("vna", "vnap", SW_SHOWNA);
        q100s_visible_case("vno", "vnop", SW_SHOWNOACTIVATE);
        for (index = 0; index < sizeof(q100s_icon_cases) / sizeof(q100s_icon_cases[0]);
             index++) {
            q100s_icon_case(&q100s_icon_cases[index]);
        }
        probe_phase("close");
        probe_forget_windows(0);
        q100s_drop(&q100s_m);
    }
    DeleteObject(q100s_paint_brush);
    probe_env("end");
    probe_finish();
}
