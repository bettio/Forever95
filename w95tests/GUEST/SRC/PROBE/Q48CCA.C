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
 * COMCTL32 4.70, Windows 95's own, first part: loading it, the classes it
 * registers, and its simple controls (progress bar, status bar, trackbar,
 * up-down, hot key). The point is what the system gives those controls and
 * what they ask of it, so a later run of the same DLL here can be compared
 * message for message.
 *
 * Window p (W95T_Q48, WS_OVERLAPPEDWINDOW at 10,10 600x420, menu Q48MENU)
 * holds each phase's controls. Every control is subclassed under a name, so
 * what it is sent is traced; one control of each class is made from a traced
 * copy of the class instead (probe_cc_superclass), so that its creation
 * messages are traced too. p traces S, D, G and R lines as every probe does,
 * WM_NOTIFY with the fields of its code, and answers NM_CUSTOMDRAW with
 * CDRF_DODEFAULT, except in one step that asks for the items' stages. Custom
 * draw notifications are traced only in that step and counted otherwise.
 * Lines: "bind" (CC470.C), "class"/"class2" (GetClassInfoA), "ver"
 * (DllGetVersion), "ans" (a control's answer to one message), "rc" (window
 * and client rectangles in p's client), "sb" (status bar text), "cnt"
 * (counts kept while traces would repeat), "hot" (HKM_GETHOTKEY), and pixel
 * strips and ink boxes. Nothing of COMCTL32's own pictures is stripped.
 *
 * Steps, one a tick of 500 ms: load and classes; three progress bars, their
 * answers and strips; two status bars, parts, styles, owner draw, simple
 * mode, a resize, MenuHelp through a keyboard menu, clicks and the size grip;
 * two trackbars, their answers, custom draw, keys, a page click and a thumb
 * drag; up-down controls with a buddy, a refused change, a held arrow, keys
 * and wrapping; a hot key control typed into. About 25 s.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define Q48_ID "Q48CCA"
#define Q48_TIMER 1
#define Q48_TICK_MS 500
#define Q48_ES_NUMBER 0x2000L

/* Ids in p's menu; the string table holds MenuHelp's text for each. */
#define Q48_ITEM_ONE 401
#define Q48_ITEM_TWO 402

/* Only the first few repeats of a held arrow are traced, the rest counted. */
#define Q48_HELD_TRACED 3

static const char *const q48_classes[] = {
    PROGRESS_CLASSA, STATUSCLASSNAMEA, TRACKBAR_CLASSA,  UPDOWN_CLASSA,
    HOTKEY_CLASSA,   TOOLBARCLASSNAMEA, TOOLTIPS_CLASSA, WC_TABCONTROLA,
    WC_HEADERA,      WC_LISTVIEWA,     WC_TREEVIEWA,     ANIMATE_CLASSA,
    REBARCLASSNAMEA, WC_COMBOBOXEXA,   DATETIMEPICK_CLASSA, MONTHCAL_CLASSA,
};

static HINSTANCE q48_instance;
static HWND q48_p;
static HWND q48_a;
static HWND q48_b;
static HWND q48_c;
static HWND q48_d;
static DWORD q48_step;
static DWORD q48_wait;
static int q48_draw_traced;
static int q48_draw_items;
static DWORD q48_draw_counted;
static int q48_refuse_delta;
static int q48_holding;
static DWORD q48_held_deltas;
static int q48_menu_help;
static int q48_forward_size;
static int q48_muted;
static UINT q48_help_ids[3];

/* ---- helpers --------------------------------------------------------------- */

static void q48_rect(const char *tag, HWND window)
{
    RECT outer;
    RECT inner;

    outer.left = outer.top = outer.right = outer.bottom = 0;
    inner.left = inner.top = inner.right = inner.bottom = 0;
    GetWindowRect(window, &outer);
    MapWindowPoints(NULL, q48_p, (POINT *) &outer, 2);
    GetClientRect(window, &inner);
    probe_start("rc");
    probe_str("of", tag);
    probe_rect("w", &outer);
    probe_rect("c", &inner);
    probe_end();
}

static void q48_answer(const char *what, LRESULT answer)
{
    probe_start("ans");
    probe_str("m", what);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static LRESULT q48_ask(const char *what, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = probe_ask(window, message, wparam, lparam);

    q48_answer(what, answer);
    return answer;
}

/* A control of a real class, subclassed under @p name at once. */
static HWND q48_make(const char *class_name, DWORD style, int x, int y, int cx, int cy, UINT id,
                     const char *name)
{
    HWND window = CreateWindowExA(0, class_name, "", WS_CHILD | WS_VISIBLE | style, x, y, cx, cy,
                                  q48_p, (HMENU) id, q48_instance, NULL);

    probe_subclass(window, name);
    return window;
}

/* A control of a traced copy of its class, named by the copy at WM_NCCREATE. */
static HWND q48_make_traced(const char *class_name, DWORD style, int x, int y, int cx, int cy,
                            UINT id)
{
    return CreateWindowExA(0, class_name, "", WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, q48_p,
                           (HMENU) id, q48_instance, NULL);
}

static void q48_screen(HWND window, long x, long y, POINT *point)
{
    point->x = x;
    point->y = y;
    ClientToScreen(window, point);
}

static void q48_click(HWND window, long x, long y)
{
    POINT point;

    q48_screen(window, x, y, &point);
    probe_in_click(point.x, point.y);
}

static void q48_destroy(HWND *window)
{
    if (*window != NULL) {
        /* A later control may be given this handle, and must be subclassed afresh. */
        probe_unsubclass(*window);
        DestroyWindow(*window);
        *window = NULL;
    }
}

static void q48_destroy_all(void)
{
    q48_destroy(&q48_a);
    q48_destroy(&q48_b);
    q48_destroy(&q48_c);
    q48_destroy(&q48_d);
}

static void q48_counted(const char *what)
{
    probe_start("cnt");
    probe_str("of", what);
    probe_u32("draw", q48_draw_counted);
    probe_end();
    q48_draw_counted = 0;
}

static void q48_phase(const char *name)
{
    probe_phase(name);
    probe_forget_windows(1);
}

static const char *q48_cursor_name(HCURSOR cursor)
{
    if (cursor == NULL) {
        return "null";
    }
    if (cursor == LoadCursorA(NULL, IDC_ARROW)) {
        return "arrow";
    }
    if (cursor == LoadCursorA(NULL, IDC_IBEAM)) {
        return "ibeam";
    }
    if (cursor == LoadCursorA(NULL, IDC_SIZEWE)) {
        return "sizewe";
    }
    if (cursor == LoadCursorA(NULL, IDC_SIZENS)) {
        return "sizens";
    }
    if (cursor == LoadCursorA(NULL, IDC_CROSS)) {
        return "cross";
    }
    return "own";
}

/* ---- load ---------------------------------------------------------------- */

static void q48_class_lines(const char *when)
{
    DWORD index;

    for (index = 0; index < sizeof(q48_classes) / sizeof(q48_classes[0]); index++) {
        WNDCLASSA global;
        WNDCLASSA local;
        const WNDCLASSA *use;
        BOOL by_null;
        BOOL by_module = FALSE;

        probe_zero(&global, sizeof(global));
        probe_zero(&local, sizeof(local));
        by_null = GetClassInfoA(NULL, q48_classes[index], &global);
        if (probe_cc.module != NULL) {
            by_module = GetClassInfoA((HINSTANCE) probe_cc.module, q48_classes[index], &local);
        }
        use = by_module ? &local : &global;
        probe_start("class");
        probe_str("when", when);
        probe_str("n", q48_classes[index]);
        probe_u32("g", (DWORD) by_null);
        probe_u32("m", (DWORD) by_module);
        probe_hex("st", use->style);
        probe_end();
        if (by_null || by_module) {
            DWORD brush = (DWORD) use->hbrBackground;

            probe_start("class2");
            probe_str("n", q48_classes[index]);
            probe_s32("ce", use->cbClsExtra);
            probe_s32("we", use->cbWndExtra);
            probe_str("cur", q48_cursor_name(use->hCursor));
            if (brush == 0) {
                probe_str("br", "null");
            } else if (brush <= 31) {
                probe_u32("br_sys", brush - 1);
            } else {
                probe_str("br", "set");
            }
            probe_set("icon", use->hIcon);
            probe_set("menu", use->lpszMenuName);
            probe_set("inst", use->hInstance);
            probe_u32("same", (DWORD) (use->hInstance == (HINSTANCE) probe_cc.module));
            probe_end();
        }
    }
}

static int q48_load(void)
{
    HMODULE before = GetModuleHandleA("COMCTL32.DLL");
    WNDCLASSA wc;
    BOOL progress_known;
    DLLVERSIONINFO version;
    INITCOMMONCONTROLSEX init;
    LONG answer = -1;

    probe_zero(&wc, sizeof(wc));
    progress_known = GetClassInfoA(NULL, PROGRESS_CLASSA, &wc);
    q48_phase("load");
    probe_start("before");
    probe_set("mod", before);
    probe_u32("progress", (DWORD) progress_known);
    probe_end();
    probe_cc_bind(NULL);
    q48_class_lines("load");

    probe_zero(&version, sizeof(version));
    version.cbSize = sizeof(version);
    if (probe_cc.DllGetVersion != NULL) {
        answer = probe_cc.DllGetVersion(&version);
    }
    probe_start("ver");
    probe_hex("r", (DWORD) answer);
    probe_u32("maj", version.dwMajorVersion);
    probe_u32("min", version.dwMinorVersion);
    probe_u32("build", version.dwBuildNumber);
    probe_u32("plat", version.dwPlatformID);
    probe_end();

    if (probe_cc.InitCommonControls != NULL) {
        probe_cc.InitCommonControls();
    }
    if (probe_cc.InitCommonControlsEx != NULL) {
        init.dwSize = 0;
        init.dwICC = ICC_WIN95_CLASSES;
        q48_answer("iccex_size0", probe_cc.InitCommonControlsEx(&init));
        init.dwSize = sizeof(init);
        init.dwICC = ICC_WIN95_CLASSES | ICC_DATE_CLASSES | ICC_USEREX_CLASSES | ICC_COOL_CLASSES;
        q48_answer("iccex", probe_cc.InitCommonControlsEx(&init));
    }
    q48_class_lines("iccex");
    return 1;
}

/* ---- progress bars ------------------------------------------------------- */

static int q48_progress_make(void)
{
    q48_phase("progress");
    probe_cc_superclass(PROGRESS_CLASSA, "W95T_PB", "pt");
    q48_a = q48_make(PROGRESS_CLASSA, WS_BORDER, 20, 20, 300, 18, 201, "pb");
    q48_b = q48_make_traced("W95T_PB", WS_BORDER | PBS_SMOOTH, 20, 50, 300, 18, 202);
    q48_c = q48_make(PROGRESS_CLASSA, WS_BORDER | PBS_VERTICAL, 340, 20, 18, 120, 203, "pv");
    q48_rect("pb", q48_a);
    q48_rect("pt", q48_b);
    q48_rect("pv", q48_c);
    return 1;
}

static int q48_progress_answers(void)
{
    PBRANGE range;
    DWORD index;

    probe_phase("progress_ans");
    q48_ask("setrange", q48_a, PBM_SETRANGE, 0, MAKELPARAM(0, 200));
    q48_ask("setpos50", q48_a, PBM_SETPOS, 50, 0);
    q48_ask("delta30", q48_a, PBM_DELTAPOS, 30, 0);
    q48_ask("setstep40", q48_a, PBM_SETSTEP, 40, 0);
    for (index = 0; index < 4; index++) {
        q48_ask("stepit", q48_a, PBM_STEPIT, 0, 0);
        q48_ask("getpos", q48_a, PBM_GETPOS, 0, 0);
    }
    q48_ask("setpos_neg", q48_a, PBM_SETPOS, (WPARAM) -5, 0);
    q48_ask("getpos", q48_a, PBM_GETPOS, 0, 0);
    q48_ask("setpos_big", q48_a, PBM_SETPOS, 5000, 0);
    q48_ask("getpos", q48_a, PBM_GETPOS, 0, 0);
    q48_ask("setrange32", q48_a, PBM_SETRANGE32, 0, 1000);
    probe_zero(&range, sizeof(range));
    q48_ask("getrange_lo", q48_a, PBM_GETRANGE, TRUE, (LPARAM) &range);
    probe_start("range");
    probe_s32("lo", range.iLow);
    probe_s32("hi", range.iHigh);
    probe_end();
    q48_ask("getrange_hi", q48_a, PBM_GETRANGE, FALSE, 0);
    q48_ask("setrange_back", q48_a, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    q48_ask("setpos37", q48_a, PBM_SETPOS, 37, 0);
    q48_ask("t_setpos37", q48_b, PBM_SETPOS, 37, 0);
    q48_ask("v_setpos37", q48_c, PBM_SETPOS, 37, 0);
    return 1;
}

static int q48_progress_strips(void)
{
    UpdateWindow(q48_p);
    probe_in_park();
    probe_px_client("pb_top", q48_a, 0, 0, 160, 3);
    probe_px_client("pb_mid", q48_a, 0, 8, 160, 1);
    probe_px_client("pt_mid", q48_b, 0, 8, 160, 1);
    probe_px_client("pv_top", q48_c, 0, 0, 16, 3);
    probe_px_client("pv_mid", q48_c, 0, 70, 16, 3);
    probe_px_client("pv_end", q48_c, 0, 115, 16, 3);
    q48_destroy_all();
    return 1;
}

/* ---- status bars --------------------------------------------------------- */

static int q48_status_make(void)
{
    q48_phase("status");
    probe_cc_superclass(STATUSCLASSNAMEA, "W95T_SB", "st");
    if (probe_cc.CreateStatusWindowA != NULL) {
        q48_a = probe_cc.CreateStatusWindowA(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, "Ready", q48_p,
                                             301);
    }
    probe_subclass(q48_a, "sb");
    q48_b = q48_make_traced("W95T_SB", CCS_TOP, 0, 0, 0, 0, 302);
    q48_forward_size = 1;
    q48_rect("sb", q48_a);
    q48_rect("st", q48_b);
    return 1;
}

static int q48_status_parts(void)
{
    int parts[3];
    int read[4];
    int borders[3];
    DWORD index;

    probe_phase("status_parts");
    parts[0] = 120;
    parts[1] = 260;
    parts[2] = -1;
    q48_ask("setparts", q48_a, SB_SETPARTS, 3, (LPARAM) parts);
    probe_zero(read, sizeof(read));
    q48_ask("getparts", q48_a, SB_GETPARTS, 4, (LPARAM) read);
    probe_start("parts");
    probe_s32("p0", read[0]);
    probe_s32("p1", read[1]);
    probe_s32("p2", read[2]);
    probe_s32("p3", read[3]);
    probe_end();
    probe_zero(borders, sizeof(borders));
    q48_ask("borders", q48_a, SB_GETBORDERS, 0, (LPARAM) borders);
    probe_start("borders");
    probe_s32("h", borders[0]);
    probe_s32("v", borders[1]);
    probe_s32("gap", borders[2]);
    probe_end();
    for (index = 0; index < 3; index++) {
        RECT rect;

        rect.left = rect.top = rect.right = rect.bottom = 0;
        q48_ask("getrect", q48_a, SB_GETRECT, index, (LPARAM) &rect);
        probe_start("part");
        probe_u32("i", index);
        probe_rect("r", &rect);
        probe_end();
    }
    return 1;
}

static void q48_status_text(const char *what, WPARAM part)
{
    char text[64];
    LRESULT answer;
    LRESULT length;

    text[0] = '\0';
    answer = probe_ask(q48_a, SB_GETTEXTA, part, (LPARAM) text);
    length = probe_ask(q48_a, SB_GETTEXTLENGTHA, part, 0);
    probe_start("sb");
    probe_str("of", what);
    probe_u32("part", (DWORD) part);
    probe_hex("r", (DWORD) answer);
    probe_hex("len", (DWORD) length);
    probe_str("t", text[0] != '\0' ? text : "-");
    probe_end();
}

static int q48_status_texts(void)
{
    probe_phase("status_text");
    q48_ask("set0", q48_a, SB_SETTEXTA, 0, (LPARAM) "Part one");
    q48_ask("set1pop", q48_a, SB_SETTEXTA, 1 | SBT_POPOUT, (LPARAM) "Pop");
    q48_ask("set2flat", q48_a, SB_SETTEXTA, 2 | SBT_NOBORDERS, (LPARAM) "Flat");
    q48_status_text("set", 0);
    q48_status_text("set", 1);
    q48_status_text("set", 2);
    probe_phase("status_owner");
    SendMessageA(q48_a, SB_SETTEXTA, 1 | SBT_OWNERDRAW, 0x1234);
    UpdateWindow(q48_a);
    q48_status_text("owner", 1);
    probe_phase("status_simple");
    q48_ask("simple", q48_a, SB_SIMPLE, TRUE, 0);
    q48_ask("issimple", q48_a, SB_ISSIMPLE, 0, 0);
    q48_ask("set255", q48_a, SB_SETTEXTA, SB_SIMPLEID, (LPARAM) "Simple");
    q48_status_text("simple", SB_SIMPLEID);
    q48_status_text("simple", 0);
    q48_ask("simple_off", q48_a, SB_SIMPLE, FALSE, 0);
    q48_status_text("back", 0);
    return 1;
}

static int q48_status_size(void)
{
    int info[6];
    RECT rect;
    RECT text_rect;
    HDC dc;

    probe_phase("status_size");
    q48_ask("minheight", q48_a, SB_SETMINHEIGHT, 30, 0);
    SendMessageA(q48_a, WM_SIZE, 0, 0);
    q48_rect("sb_min", q48_a);
    SetWindowPos(q48_p, NULL, 0, 0, 500, 380, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q48_rect("sb_resized", q48_a);
    q48_rect("st_resized", q48_b);
    info[0] = 1;
    info[1] = 1;
    info[2] = 1;
    info[3] = 301;
    info[4] = 0;
    info[5] = 0;
    rect.left = rect.top = rect.right = rect.bottom = 0;
    if (probe_cc.GetEffectiveClientRect != NULL) {
        probe_cc.GetEffectiveClientRect(q48_p, &rect, info);
    }
    probe_start("effective");
    probe_rect("r", &rect);
    probe_end();
    dc = GetDC(q48_p);
    text_rect.left = 20;
    text_rect.top = 100;
    text_rect.right = 200;
    text_rect.bottom = 122;
    if (probe_cc.DrawStatusTextA != NULL) {
        probe_cc.DrawStatusTextA(dc, &text_rect, "Drawn", 0);
        text_rect.top = 130;
        text_rect.bottom = 152;
        probe_cc.DrawStatusTextA(dc, &text_rect, "Drawn", SBT_POPOUT);
    }
    ReleaseDC(q48_p, dc);
    probe_in_park();
    probe_px_client("drawn_in", q48_p, 20, 100, 24, 3);
    probe_px_client("drawn_out", q48_p, 20, 130, 24, 3);
    text_rect.top = 100;
    text_rect.bottom = 122;
    dc = GetDC(q48_p);
    probe_px_ink("drawn_ink", dc, &text_rect, GetSysColor(COLOR_BTNFACE));
    ReleaseDC(q48_p, dc);
    SetWindowPos(q48_p, NULL, 0, 0, 600, 420, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    return 1;
}

static void q48_simple_state(const char *when)
{
    LRESULT simple = probe_ask(q48_a, SB_ISSIMPLE, 0, 0);
    char text[64];

    text[0] = '\0';
    probe_ask(q48_a, SB_GETTEXTA, SB_SIMPLEID, (LPARAM) text);
    probe_start("help");
    probe_str("when", when);
    probe_hex("simple", (DWORD) simple);
    probe_str("t", text[0] != '\0' ? text : "-");
    probe_end();
}

static int q48_menu_open(void)
{
    probe_phase("status_menu");
    q48_help_ids[0] = 0;
    q48_help_ids[1] = 0;
    q48_help_ids[2] = 0;
    q48_menu_help = 1;
    probe_in_watch(3000);
    probe_in_chord(VK_MENU, 'F');
    return 1;
}

static int q48_menu_next(void)
{
    q48_simple_state("open");
    probe_in_key(VK_DOWN);
    return 1;
}

static int q48_menu_close(void)
{
    q48_simple_state("down");
    probe_in_key(VK_ESCAPE);
    probe_in_key(VK_ESCAPE);
    return 1;
}

static int q48_menu_read(void)
{
    probe_in_watch_off();
    q48_simple_state("closed");
    q48_menu_help = 0;
    return 1;
}

static int q48_status_clicks(void)
{
    RECT part;
    long x;
    long y;

    probe_phase("status_click");
    part.left = part.top = part.right = part.bottom = 0;
    probe_ask(q48_a, SB_GETRECT, 0, (LPARAM) &part);
    x = (part.left + part.right) / 2;
    y = (part.top + part.bottom) / 2;
    q48_click(q48_a, x, y);
    {
        POINT point;

        q48_screen(q48_a, x, y, &point);
        probe_in_rclick(point.x, point.y);
        probe_in_dblclick(point.x, point.y);
    }
    return 1;
}

static int q48_status_grip(void)
{
    RECT client;
    POINT point;

    probe_phase("status_grip");
    probe_in_park();
    client.left = client.top = client.right = client.bottom = 0;
    GetClientRect(q48_a, &client);
    q48_screen(q48_a, client.right - 4, client.bottom - 4, &point);
    probe_in_watch(3000);
    probe_in_press(point.x, point.y, 1000);
    return 1;
}

static int q48_status_grip_end(void)
{
    probe_in_release();
    probe_in_watch_off();
    probe_in_park();
    q48_rect("p_after_grip", q48_p);
    q48_rect("sb_after_grip", q48_a);
    q48_forward_size = 0;
    q48_destroy_all();
    q48_counted("status");
    return 1;
}

/* ---- trackbars ----------------------------------------------------------- */

static int q48_track_make(void)
{
    q48_phase("track");
    probe_cc_superclass(TRACKBAR_CLASSA, "W95T_TB", "tt");
    q48_a = q48_make(TRACKBAR_CLASSA, TBS_AUTOTICKS | TBS_HORZ | TBS_BOTTOM | TBS_ENABLESELRANGE,
                     20, 20, 300, 34, 401, "tb");
    q48_b = q48_make_traced("W95T_TB", TBS_VERT | TBS_BOTH, 340, 20, 40, 150, 402);
    q48_rect("tb", q48_a);
    q48_rect("tt", q48_b);
    return 1;
}

static void q48_thumb_line(const char *when)
{
    RECT thumb;
    RECT channel;
    LRESULT position = probe_ask(q48_a, TBM_GETPOS, 0, 0);

    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    channel.left = channel.top = channel.right = channel.bottom = 0;
    probe_ask(q48_a, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    probe_ask(q48_a, TBM_GETCHANNELRECT, 0, (LPARAM) &channel);
    probe_start("thumb");
    probe_str("when", when);
    probe_s32("pos", (long) position);
    probe_rect("th", &thumb);
    probe_rect("ch", &channel);
    probe_end();
}

static int q48_track_answers(void)
{
    DWORD index;
    DWORD ticks;

    probe_phase("track_ans");
    q48_ask("setrange", q48_a, TBM_SETRANGE, TRUE, MAKELPARAM(0, 20));
    q48_ask("min", q48_a, TBM_GETRANGEMIN, 0, 0);
    q48_ask("max", q48_a, TBM_GETRANGEMAX, 0, 0);
    q48_ask("ticfreq", q48_a, TBM_SETTICFREQ, 5, 0);
    ticks = (DWORD) q48_ask("numtics", q48_a, TBM_GETNUMTICS, 0, 0);
    for (index = 0; index < ticks && index < 6; index++) {
        LRESULT value = probe_ask(q48_a, TBM_GETTIC, index, 0);
        LRESULT where = probe_ask(q48_a, TBM_GETTICPOS, index, 0);

        probe_start("tic");
        probe_u32("i", index);
        probe_s32("v", (long) value);
        probe_s32("x", (long) where);
        probe_end();
    }
    q48_ask("settic7", q48_a, TBM_SETTIC, 0, 7);
    q48_ask("numtics", q48_a, TBM_GETNUMTICS, 0, 0);
    q48_ask("setpos8", q48_a, TBM_SETPOS, TRUE, 8);
    q48_ask("setsel", q48_a, TBM_SETSEL, TRUE, MAKELPARAM(4, 12));
    q48_ask("selstart", q48_a, TBM_GETSELSTART, 0, 0);
    q48_ask("selend", q48_a, TBM_GETSELEND, 0, 0);
    q48_ask("pagesize4", q48_a, TBM_SETPAGESIZE, 0, 4);
    q48_ask("linesize", q48_a, TBM_GETLINESIZE, 0, 0);
    q48_ask("thumblen", q48_a, TBM_GETTHUMBLENGTH, 0, 0);
    q48_ask("setthumblen", q48_a, TBM_SETTHUMBLENGTH, 30, 0);
    q48_ask("thumblen", q48_a, TBM_GETTHUMBLENGTH, 0, 0);
    q48_thumb_line("ans");
    q48_ask("t_setrange", q48_b, TBM_SETRANGE, TRUE, MAKELPARAM(0, 10));
    q48_ask("t_setpos", q48_b, TBM_SETPOS, TRUE, 3);
    return 1;
}

static int q48_track_draw(void)
{
    probe_phase("track_draw");
    q48_draw_traced = 1;
    q48_draw_items = 1;
    InvalidateRect(q48_a, NULL, TRUE);
    UpdateWindow(q48_a);
    q48_draw_items = 0;
    InvalidateRect(q48_a, NULL, TRUE);
    UpdateWindow(q48_a);
    q48_draw_traced = 0;
    return 1;
}

static int q48_track_strips(void)
{
    RECT thumb;
    RECT channel;

    probe_in_park();
    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    channel.left = channel.top = channel.right = channel.bottom = 0;
    probe_ask(q48_a, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    probe_ask(q48_a, TBM_GETCHANNELRECT, 0, (LPARAM) &channel);
    probe_px_client("channel", q48_a, channel.left, channel.top, 72,
                    channel.bottom - channel.top);
    probe_px_client("thumb", q48_a, thumb.left, thumb.top, thumb.right - thumb.left,
                    thumb.bottom - thumb.top);
    probe_px_client("tics", q48_a, 0, thumb.bottom, 144, 4);
    probe_px_client("tt_top", q48_b, 0, 0, 40, 4);
    return 1;
}

static int q48_track_keys(void)
{
    probe_phase("track_keys");
    SetFocus(q48_a);
    probe_in_key(VK_RIGHT);
    probe_in_key(VK_NEXT);
    probe_in_key(VK_HOME);
    probe_in_key(VK_END);
    probe_in_key(VK_LEFT);
    probe_in_key(VK_PRIOR);
    return 1;
}

static int q48_track_page(void)
{
    RECT thumb;
    RECT channel;

    q48_thumb_line("keys");
    probe_phase("track_page");
    probe_ask(q48_a, TBM_SETPOS, TRUE, 8);
    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    channel.left = channel.top = channel.right = channel.bottom = 0;
    probe_ask(q48_a, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    probe_ask(q48_a, TBM_GETCHANNELRECT, 0, (LPARAM) &channel);
    q48_click(q48_a, thumb.right + 40, (channel.top + channel.bottom) / 2);
    return 1;
}

static int q48_track_drag_press(void)
{
    RECT thumb;
    POINT point;

    q48_thumb_line("page");
    probe_phase("track_drag");
    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    probe_ask(q48_a, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    q48_screen(q48_a, (thumb.left + thumb.right) / 2, (thumb.top + thumb.bottom) / 2, &point);
    probe_in_watch(4000);
    probe_in_press(point.x, point.y, 3000);
    return 1;
}

static int q48_track_drag_move(void)
{
    RECT thumb;
    POINT point;

    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    probe_ask(q48_a, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    q48_screen(q48_a, (thumb.left + thumb.right) / 2, (thumb.top + thumb.bottom) / 2, &point);
    probe_in_move(point.x + 20, point.y);
    probe_in_move(point.x + 40, point.y);
    probe_in_move(point.x + 60, point.y);
    return 1;
}

static int q48_track_drag_release(void)
{
    probe_in_release();
    probe_in_watch_off();
    q48_thumb_line("drag");
    return 1;
}

static int q48_track_vertical(void)
{
    RECT thumb;

    probe_phase("track_vert");
    thumb.left = thumb.top = thumb.right = thumb.bottom = 0;
    probe_ask(q48_b, TBM_GETTHUMBRECT, 0, (LPARAM) &thumb);
    q48_click(q48_b, (thumb.left + thumb.right) / 2, thumb.bottom + 30);
    return 1;
}

static int q48_track_end(void)
{
    q48_ask("t_getpos", q48_b, TBM_GETPOS, 0, 0);
    q48_destroy_all();
    q48_counted("track");
    return 1;
}

/* ---- up-down ------------------------------------------------------------- */

static void q48_buddy_line(const char *when)
{
    char text[32];
    LRESULT position = probe_ask(q48_b, UDM_GETPOS, 0, 0);

    text[0] = '\0';
    GetWindowTextA(q48_a, text, sizeof(text));
    probe_start("buddy");
    probe_str("when", when);
    probe_hex("pos", (DWORD) position);
    probe_str("t", text[0] != '\0' ? text : "-");
    probe_end();
}

static int q48_updown_make(void)
{
    probe_phase("updown");
    probe_forget_windows(1);
    probe_cc_superclass(UPDOWN_CLASSA, "W95T_UD", "us");
    q48_a = q48_make("EDIT", WS_BORDER | Q48_ES_NUMBER, 20, 20, 80, 22, 501, "ed");
    if (probe_cc.CreateUpDownControl != NULL) {
        q48_b = probe_cc.CreateUpDownControl(WS_CHILD | WS_VISIBLE | WS_BORDER | UDS_ALIGNRIGHT |
                                                 UDS_SETBUDDYINT | UDS_ARROWKEYS,
                                             0, 0, 0, 0, q48_p, 502, q48_instance, q48_a, 10, 0, 5);
    }
    probe_subclass(q48_b, "ud");
    q48_c = q48_make_traced("W95T_UD", UDS_HORZ | UDS_WRAP, 200, 20, 40, 20, 503);
    q48_rect("ed", q48_a);
    q48_rect("ud", q48_b);
    q48_rect("us", q48_c);
    q48_buddy_line("made");
    return 1;
}

static int q48_updown_answers(void)
{
    UDACCEL accel[2];
    UDACCEL read[4];
    LRESULT count;

    probe_phase("updown_ans");
    q48_ask("getrange", q48_b, UDM_GETRANGE, 0, 0);
    q48_ask("getbase", q48_b, UDM_GETBASE, 0, 0);
    q48_answer("buddy_is_ed", probe_ask(q48_b, UDM_GETBUDDY, 0, 0) == (LRESULT) q48_a);
    q48_ask("setrange", q48_b, UDM_SETRANGE, 0, MAKELPARAM(300, 0));
    q48_ask("setpos50", q48_b, UDM_SETPOS, 0, MAKELPARAM(50, 0));
    q48_buddy_line("pos50");
    SetWindowTextA(q48_a, "abc");
    q48_buddy_line("text_abc");
    q48_ask("setbase16", q48_b, UDM_SETBASE, 16, 0);
    q48_ask("setpos255", q48_b, UDM_SETPOS, 0, MAKELPARAM(255, 0));
    q48_buddy_line("hex");
    q48_ask("setbase10", q48_b, UDM_SETBASE, 10, 0);
    q48_ask("setpos5", q48_b, UDM_SETPOS, 0, MAKELPARAM(5, 0));
    accel[0].nSec = 0;
    accel[0].nInc = 1;
    accel[1].nSec = 1;
    accel[1].nInc = 5;
    q48_ask("setaccel", q48_b, UDM_SETACCEL, 2, (LPARAM) accel);
    probe_zero(read, sizeof(read));
    count = probe_ask(q48_b, UDM_GETACCEL, 4, (LPARAM) read);
    probe_start("accel");
    probe_s32("n", (long) count);
    probe_u32("s0", read[0].nSec);
    probe_u32("i0", read[0].nInc);
    probe_u32("s1", read[1].nSec);
    probe_u32("i1", read[1].nInc);
    probe_end();
    q48_ask("c_setrange", q48_c, UDM_SETRANGE, 0, MAKELPARAM(3, 0));
    q48_ask("c_setpos", q48_c, UDM_SETPOS, 0, MAKELPARAM(3, 0));
    return 1;
}

static void q48_up_arrow(POINT *point)
{
    RECT client;

    client.left = client.top = client.right = client.bottom = 0;

    GetClientRect(q48_b, &client);
    q48_screen(q48_b, client.right / 2, client.bottom / 4, point);
}

static int q48_updown_click(void)
{
    POINT point;

    probe_phase("updown_click");
    q48_up_arrow(&point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q48_updown_refuse(void)
{
    POINT point;

    q48_buddy_line("click");
    probe_phase("updown_refuse");
    q48_refuse_delta = 1;
    q48_up_arrow(&point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q48_updown_hold(void)
{
    POINT point;

    q48_refuse_delta = 0;
    q48_buddy_line("refused");
    probe_phase("updown_hold");
    q48_held_deltas = 0;
    q48_holding = 1;
    q48_up_arrow(&point);
    probe_in_watch(5000);
    probe_in_press(point.x, point.y, 4000);
    q48_wait = 5;
    return 1;
}

static int q48_updown_held(void)
{
    if (q48_wait > 0) {
        q48_wait--;
        return 0;
    }
    probe_in_release();
    probe_in_watch_off();
    if (q48_muted) {
        q48_muted = 0;
        probe_quiet--;
    }
    return 1;
}

static int q48_updown_held_read(void)
{
    q48_holding = 0;
    probe_start("held");
    probe_u32("deltas", q48_held_deltas);
    probe_end();
    q48_buddy_line("held");
    probe_phase("updown_keys");
    SetFocus(q48_a);
    probe_in_key(VK_UP);
    probe_in_key(VK_UP);
    probe_in_key(VK_DOWN);
    return 1;
}

static int q48_updown_wrap(void)
{
    RECT client;
    POINT point;

    q48_buddy_line("keys");
    probe_phase("updown_wrap");
    client.left = client.top = client.right = client.bottom = 0;
    GetClientRect(q48_c, &client);
    q48_screen(q48_c, client.right * 3 / 4, client.bottom / 2, &point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q48_updown_end(void)
{
    q48_ask("c_getpos", q48_c, UDM_GETPOS, 0, 0);
    probe_in_park();
    probe_px_client("ud", q48_b, 0, 0, 16, 11);
    probe_px_client("us", q48_c, 0, 0, 40, 4);
    q48_destroy_all();
    return 1;
}

/* ---- hot key ------------------------------------------------------------- */

static void q48_hot_line(const char *when)
{
    LRESULT key = probe_ask(q48_a, HKM_GETHOTKEY, 0, 0);
    RECT client;
    HDC dc;

    probe_start("hot");
    probe_str("when", when);
    probe_hex("k", (DWORD) key);
    probe_end();
    probe_in_park();
    client.left = client.top = client.right = client.bottom = 0;
    GetClientRect(q48_a, &client);
    dc = GetDC(q48_a);
    probe_px_ink(when, dc, &client, GetSysColor(COLOR_WINDOW));
    ReleaseDC(q48_a, dc);
}

static int q48_hotkey_make(void)
{
    q48_phase("hotkey");
    q48_a = q48_make(HOTKEY_CLASSA, WS_BORDER, 20, 20, 160, 22, 601, "hk");
    q48_rect("hk", q48_a);
    q48_ask("rules", q48_a, HKM_SETRULES, HKCOMB_NONE | HKCOMB_S, MAKELPARAM(HOTKEYF_ALT, 0));
    q48_ask("set", q48_a, HKM_SETHOTKEY, MAKEWORD('Q', HOTKEYF_CONTROL), 0);
    q48_hot_line("set");
    SetFocus(q48_a);
    probe_in_key_down(VK_CONTROL);
    probe_in_key_down(VK_SHIFT);
    probe_in_key('A');
    probe_in_key_up(VK_SHIFT);
    probe_in_key_up(VK_CONTROL);
    return 1;
}

static int q48_hotkey_typed(void)
{
    q48_hot_line("ctrl_shift_a");
    probe_phase("hotkey_rule");
    probe_in_key('B');
    return 1;
}

static int q48_hotkey_end(void)
{
    q48_hot_line("b");
    probe_phase("hotkey_back");
    probe_in_key(VK_BACK);
    return 1;
}

static int q48_end(void)
{
    q48_hot_line("back");
    q48_destroy_all();
    q48_phase("end");
    probe_in_park();
    KillTimer(q48_p, Q48_TIMER);
    probe_env("end");
    DestroyWindow(q48_p);
    return 1;
}

typedef int (*Q48Step)(void);

static const Q48Step q48_steps[] = {
    q48_load,          q48_progress_make,   q48_progress_answers, q48_progress_strips,
    q48_status_make,   q48_status_parts,    q48_status_texts,     q48_status_size,
    q48_menu_open,     q48_menu_next,       q48_menu_close,       q48_menu_read,
    q48_status_clicks, q48_status_grip,     q48_status_grip_end,  q48_track_make,
    q48_track_answers, q48_track_draw,      q48_track_strips,     q48_track_keys,
    q48_track_page,    q48_track_drag_press, q48_track_drag_move, q48_track_drag_release,
    q48_track_vertical, q48_track_end,      q48_updown_make,      q48_updown_answers,
    q48_updown_click,  q48_updown_refuse,   q48_updown_hold,      q48_updown_held,
    q48_updown_held_read, q48_updown_wrap,  q48_updown_end,       q48_hotkey_make,
    q48_hotkey_typed,  q48_hotkey_end,      q48_end,
};

static void q48_tick(void)
{
    if (q48_step < sizeof(q48_steps) / sizeof(q48_steps[0]) && q48_steps[q48_step]()) {
        q48_step++;
    }
}

/* ---- procedure and program ------------------------------------------------- */

/* What p answers, and whether the message is one that is traced. */
static LRESULT q48_notify(HWND window, LPARAM lparam, int *traced)
{
    const NMHDR *header = (const NMHDR *) lparam;

    if (header->code == NM_CUSTOMDRAW) {
        const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *) lparam;

        if (!q48_draw_traced) {
            q48_draw_counted++;
            *traced = 0;
            return CDRF_DODEFAULT;
        }
        if (q48_draw_items && draw->dwDrawStage == CDDS_PREPAINT) {
            return CDRF_NOTIFYITEMDRAW;
        }
        return CDRF_DODEFAULT;
    }
    if (header->code == UDN_DELTAPOS) {
        if (q48_holding) {
            q48_held_deltas++;
            if (q48_held_deltas > Q48_HELD_TRACED) {
                *traced = 0;
                if (!q48_muted) {
                    /* The repeats' count depends on the timer, so nothing they cause is traced. */
                    q48_muted = 1;
                    probe_quiet++;
                }
            }
        }
        if (q48_refuse_delta) {
            q48_refuse_delta = 0;
            return TRUE;
        }
        return FALSE;
    }
    return DefWindowProcA(window, WM_NOTIFY, 0, lparam);
}

static LRESULT CALLBACK q48_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && q48_p == NULL) {
        probe_name_window(window, "p");
    }
    if (message == WM_NOTIFY && lparam != 0) {
        int notify_traced = traced;

        result = q48_notify(window, lparam, &notify_traced);
        if (notify_traced) {
            probe_trace_x(kind, window, message, wparam, lparam);
            probe_cc_notify(lparam);
            probe_result_x(message, result, lparam);
        }
        probe_ms_leave();
        return result;
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q48_TIMER) {
        q48_tick();
        result = 0;
    } else if (message == WM_DRAWITEM && lparam != 0) {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;
        HBRUSH brush = CreateSolidBrush(RGB(0, 128, 0));

        FillRect(item->hDC, &item->rcItem, brush);
        DeleteObject(brush);
        result = TRUE;
    } else if (message == WM_SIZE && q48_forward_size) {
        /* As applications do: a status bar places itself when its parent's size changes. */
        if (q48_a != NULL) {
            SendMessageA(q48_a, WM_SIZE, wparam, lparam);
        }
        if (q48_b != NULL) {
            SendMessageA(q48_b, WM_SIZE, wparam, lparam);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    } else if (message == WM_MENUSELECT && q48_menu_help && q48_a != NULL) {
        if (probe_cc.MenuHelp != NULL) {
            probe_cc.MenuHelp(WM_MENUSELECT, wparam, lparam, GetMenu(window), q48_instance, q48_a,
                              q48_help_ids);
        }
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q48_ID);
    probe_in_init(Q48_ID);
    q48_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q48_proc;
    wc.hInstance = q48_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszMenuName = "Q48MENU";
    wc.lpszClassName = "W95T_Q48";
    RegisterClassA(&wc);

    probe_phase("create");
    q48_p = CreateWindowExA(0, "W95T_Q48", "Q48", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 10, 10,
                            600, 420, NULL, NULL, q48_instance, NULL);
    probe_phase("show");
    ShowWindow(q48_p, SW_SHOW);
    UpdateWindow(q48_p);
    SetForegroundWindow(q48_p);
    probe_phase("settle");
    SetTimer(q48_p, Q48_TIMER, Q48_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_start("fired");
    probe_u32("n", probe_in_fired());
    probe_end();
    probe_check(!IsWindow(q48_p), "closed");
    /* The size grip's press may start the frame's size loop, which only the helper ends. */
    probe_check(probe_in_fired() <= 1, "presses");
    probe_finish();
}
