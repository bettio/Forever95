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
 * Where the pointer's messages go, and what is painted in which order:
 *
 *   - corner: a child that answers HTBOTTOMRIGHT everywhere, placed away
 *     from its parent's corner, at the corner of a parent with no sizing
 *     border, and as a grandchild at its grandparent's corner: the hit code
 *     the parent's WM_SETCURSOR carries, the cursor shown, and which window a
 *     press, a move and a release resize;
 *   - transparent: a top-level window that answers HTTRANSPARENT over
 *     another of this program, and a child that answers it over a disabled
 *     sibling: which window the move and the press reach;
 *   - vanish: the pointer resting on a child that is hidden, and on a
 *     window whose parent is destroyed: what the window below hears with no
 *     pointer moving;
 *   - paint: a framed child shrunk in place in a clipping parent, a child
 *     moved while it owes a paint, three overlapping siblings repainted: the
 *     order of WM_NCPAINT, WM_ERASEBKGND and WM_PAINT;
 *   - maxbox: a press on the maximize box a window without WS_MAXIMIZEBOX
 *     shows embossed;
 *   - grown: a window of a class without CS_HREDRAW and CS_VREDRAW,
 *     maximized: which of its client's pixels Windows 95 keeps and where.
 * Clicks and moves go out only where this program's windows are (PROBEIN's
 * guards); presses, moves and releases of one gesture are queued together.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q68_ID "Q68HIT"
#define Q68_LOG 96
#define Q68_GROWN_W 160
#define Q68_GROWN_H 120

typedef struct Q68Seen
{
    DWORD moves;
    DWORD presses;
    DWORD cursors;
    int cursor_hit;
} Q68Seen;

static HINSTANCE q68_instance;
static HWND q68_m;
static HWND q68_n;
static HWND q68_c;
static HWND q68_d;
static HWND q68_g;
static HWND q68_t;
static HWND q68_x;
static HWND q68_y;
static HWND q68_z;
static HWND q68_w;
static Q68Seen q68_seen_m;
static Q68Seen q68_seen_n;
static Q68Seen q68_seen_c;
static Q68Seen q68_seen_t;
static Q68Seen q68_seen_x;
static Q68Seen q68_seen_y;
static char q68_log[Q68_LOG];
static DWORD q68_log_length;
static int q68_grown_painted;

/* ---- helpers --------------------------------------------------------------- */

static void q68_settle(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

static Q68Seen *q68_seen(HWND window)
{
    if (window == q68_m) {
        return &q68_seen_m;
    }
    if (window == q68_n) {
        return &q68_seen_n;
    }
    if (window == q68_c || window == q68_g) {
        return &q68_seen_c;
    }
    if (window == q68_t) {
        return &q68_seen_t;
    }
    if (window == q68_x) {
        return &q68_seen_x;
    }
    if (window == q68_y) {
        return &q68_seen_y;
    }
    return NULL;
}

static void q68_forget(void)
{
    probe_zero(&q68_seen_m, sizeof(q68_seen_m));
    probe_zero(&q68_seen_n, sizeof(q68_seen_n));
    probe_zero(&q68_seen_c, sizeof(q68_seen_c));
    probe_zero(&q68_seen_t, sizeof(q68_seen_t));
    probe_zero(&q68_seen_x, sizeof(q68_seen_x));
    probe_zero(&q68_seen_y, sizeof(q68_seen_y));
    q68_seen_m.cursor_hit = q68_seen_n.cursor_hit = q68_seen_c.cursor_hit = -99;
    q68_seen_t.cursor_hit = q68_seen_x.cursor_hit = q68_seen_y.cursor_hit = -99;
}

static void q68_seen_line(const char *tag, const char *name, const Q68Seen *seen)
{
    probe_start("seen");
    probe_str("case", tag);
    probe_str("w", name);
    probe_u32("moves", seen->moves);
    probe_u32("presses", seen->presses);
    probe_u32("cursors", seen->cursors);
    probe_s32("hit", (long) seen->cursor_hit);
    probe_end();
}

static void q68_log_char(char letter)
{
    if (q68_log_length + 1 < Q68_LOG) {
        q68_log[q68_log_length++] = letter;
        q68_log[q68_log_length] = '\0';
    }
}

static void q68_log_clear(void)
{
    q68_log_length = 0;
    q68_log[0] = '\0';
}

/* The paint log in pieces of 20, each its own field. */
static void q68_log_line(const char *tag)
{
    static const char *keys[4] = {"s1", "s2", "s3", "s4"};
    char piece[24];
    DWORD at;
    DWORD index;
    DWORD part = 0;

    probe_start("paint");
    probe_str("case", tag);
    probe_u32("n", q68_log_length);
    for (at = 0; at < q68_log_length && part < 4; at += 20, part++) {
        for (index = 0; index < 20 && at + index < q68_log_length; index++) {
            piece[index] = q68_log[at + index];
        }
        piece[index] = '\0';
        probe_str(keys[part], piece);
    }
    probe_end();
}

static int q68_cursor_is(LPCSTR shape)
{
    return GetCursor() == LoadCursorA(NULL, shape);
}

static const char *q68_cursor_name(void)
{
    if (q68_cursor_is(IDC_SIZENWSE)) {
        return "nwse";
    }
    if (q68_cursor_is(IDC_ARROW)) {
        return "arrow";
    }
    return "other";
}

static void q68_rect_line(const char *tag, const char *name, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_start("rect");
    probe_str("case", tag);
    probe_str("w", name);
    probe_rect("r", &rect);
    probe_end();
}

/* ---- window procedures ------------------------------------------------------- */

static LRESULT q68_common(HWND window, UINT message, WPARAM wparam, LPARAM lparam, char letter)
{
    Q68Seen *seen = q68_seen(window);

    if (seen != NULL) {
        if (message == WM_MOUSEMOVE || message == WM_NCMOUSEMOVE) {
            seen->moves++;
        } else if (message == WM_LBUTTONDOWN || message == WM_NCLBUTTONDOWN) {
            seen->presses++;
        } else if (message == WM_SETCURSOR) {
            /* A child's DefWindowProcA hands it to the parent with the
             * child's handle and hit code: counted at both. */
            seen->cursors++;
            seen->cursor_hit = (int) (short) LOWORD(lparam);
        }
    }
    if (letter != 0) {
        if (message == WM_NCPAINT) {
            q68_log_char(letter);
            q68_log_char('N');
        } else if (message == WM_ERASEBKGND) {
            q68_log_char(letter);
            q68_log_char('E');
        } else if (message == WM_PAINT) {
            q68_log_char(letter);
            q68_log_char('P');
        }
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static char q68_letter(HWND window)
{
    if (window == q68_m) {
        return 'p';
    }
    if (window == q68_c) {
        return 'a';
    }
    if (window == q68_x) {
        return 'x';
    }
    if (window == q68_y) {
        return 'y';
    }
    if (window == q68_z) {
        return 'z';
    }
    return 0;
}

static LRESULT CALLBACK q68_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY && window == q68_m) {
        PostQuitMessage(0);
        return 0;
    }
    return q68_common(window, message, wparam, lparam, q68_letter(window));
}

/* A child that says every point is its bottom-right corner. */
static LRESULT CALLBACK q68_corner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCHITTEST) {
        return HTBOTTOMRIGHT;
    }
    return q68_common(window, message, wparam, lparam, 0);
}

/* A window that lets the pointer through. */
static LRESULT CALLBACK q68_glass_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    return q68_common(window, message, wparam, lparam, 0);
}

/* A window that paints nothing of its own: what is left shows. */
static LRESULT CALLBACK q68_grown_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;
    HDC dc;
    int x;
    int y;

    if (message == WM_ERASEBKGND) {
        return 1;
    }
    if (message == WM_PAINT) {
        dc = BeginPaint(window, &paint);
        if (!q68_grown_painted) {
            /* Each pixel's colour says where it was: red x, green y. */
            for (y = 0; y < Q68_GROWN_H; y++) {
                for (x = 0; x < Q68_GROWN_W; x++) {
                    SetPixel(dc, x, y, RGB(x, y, 0x80));
                }
            }
            q68_grown_painted = 1;
        }
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q68_register(const char *name, WNDPROC procedure, UINT style)
{
    WNDCLASSA kind;

    probe_zero(&kind, sizeof(kind));
    kind.style = style;
    kind.lpfnWndProc = procedure;
    kind.hInstance = q68_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = name;
    RegisterClassA(&kind);
}

static HWND q68_make(const char *kind, const char *title, DWORD style, int x, int y, int w, int h,
                     HWND parent)
{
    return CreateWindowExA(0, kind, title, style, x, y, w, h, parent, NULL, q68_instance, NULL);
}

/* ---- corner ------------------------------------------------------------------ */

/* A press on the screen point, a move of 12,8 and a release, queued together. */
static void q68_drag(long x, long y)
{
    probe_in_watch(4000);
    probe_in_press(x, y, 3000);
    probe_in_move(x + 12, y + 8);
    probe_in_release();
    q68_settle(800);
    probe_in_watch_off();
    probe_in_park();
}

static void q68_corner_case(const char *tag, HWND parent, const char *parent_name,
                            HWND corner)
{
    RECT rect;
    long x;
    long y;

    q68_forget();
    SetForegroundWindow(parent);
    q68_settle(300);
    GetWindowRect(corner, &rect);
    x = (rect.left + rect.right) / 2;
    y = (rect.top + rect.bottom) / 2;
    probe_in_move(x, y);
    q68_settle(300);
    probe_start("corner");
    probe_str("case", tag);
    probe_str("cursor", q68_cursor_name());
    probe_end();
    q68_seen_line(tag, parent_name, q68_seen(parent));
    q68_seen_line(tag, "c", &q68_seen_c);
    q68_drag(x, y);
    q68_rect_line(tag, parent_name, parent);
    q68_rect_line(tag, "c", corner);
}

static void q68_corner(void)
{
    RECT client;

    probe_phase("corner");
    /* Away from m's corner. */
    GetClientRect(q68_m, &client);
    q68_c = q68_make("W95T_Q68K", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 60, 60, 40, 30, q68_m);
    q68_settle(200);
    q68_corner_case("mid", q68_m, "m", q68_c);
    DestroyWindow(q68_c);
    /* At the corner of n, which has no sizing border. */
    GetClientRect(q68_n, &client);
    q68_c = q68_make("W95T_Q68K", "", WS_CHILD | WS_VISIBLE, client.right - 16, client.bottom - 16,
                     16, 16, q68_n);
    q68_settle(200);
    q68_corner_case("fixed", q68_n, "n", q68_c);
    DestroyWindow(q68_c);
    /* A grandchild at m's corner: d fills the bottom right, g its corner. */
    GetClientRect(q68_m, &client);
    q68_d = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE, client.right - 80, client.bottom - 60,
                     80, 60, q68_m);
    q68_g = q68_make("W95T_Q68K", "", WS_CHILD | WS_VISIBLE, 64, 44, 16, 16, q68_d);
    q68_c = q68_g;
    q68_settle(200);
    q68_corner_case("grand", q68_m, "m", q68_g);
    DestroyWindow(q68_d);
    q68_c = NULL;
    q68_g = NULL;
    q68_d = NULL;
    SetWindowPos(q68_m, NULL, 40, 40, 360, 280, SWP_NOZORDER);
    SetWindowPos(q68_n, NULL, 420, 40, 200, 160, SWP_NOZORDER);
}

/* ---- transparent --------------------------------------------------------------- */

static void q68_through(const char *tag, long x, long y)
{
    probe_in_move(x, y);
    q68_settle(200);
    probe_in_watch(3000);
    probe_in_click_any(x, y);
    q68_settle(300);
    probe_in_watch_off();
    q68_seen_line(tag, "m", &q68_seen_m);
    q68_seen_line(tag, "t", &q68_seen_t);
    q68_seen_line(tag, "x", &q68_seen_x);
    q68_seen_line(tag, "y", &q68_seen_y);
    probe_in_park();
}

static void q68_transparent(void)
{
    RECT rect;

    probe_phase("transparent");
    /* A top-level window of glass over m. */
    GetWindowRect(q68_m, &rect);
    q68_t = q68_make("W95T_Q68T", "t", WS_POPUP | WS_VISIBLE | WS_BORDER, rect.left + 100,
                     rect.top + 100, 80, 60, NULL);
    SetForegroundWindow(q68_m);
    SetWindowPos(q68_t, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    q68_settle(300);
    q68_forget();
    q68_through("top_glass", rect.left + 140, rect.top + 130);
    DestroyWindow(q68_t);
    q68_t = NULL;
    /* A child of glass over a disabled sibling. */
    q68_y = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 20, 120, 120, 80, q68_m);
    q68_x = q68_make("W95T_Q68T", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 40, 140, 120, 80, q68_m);
    SetWindowPos(q68_x, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    EnableWindow(q68_y, FALSE);
    q68_settle(300);
    GetWindowRect(q68_x, &rect);
    q68_forget();
    q68_through("over_disabled", rect.left + 30, rect.top + 30);
    DestroyWindow(q68_x);
    DestroyWindow(q68_y);
    q68_x = NULL;
    q68_y = NULL;
}

/* ---- vanish --------------------------------------------------------------------- */

static void q68_vanish(void)
{
    RECT rect;
    HWND top;
    HWND inner;

    probe_phase("vanish");
    /* The pointer rests on x; x is hidden. */
    q68_x = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 30, 30, 100, 80, q68_m);
    SetForegroundWindow(q68_m);
    q68_settle(300);
    GetWindowRect(q68_x, &rect);
    probe_in_move(rect.left + 50, rect.top + 40);
    q68_settle(400);
    q68_forget();
    ShowWindow(q68_x, SW_HIDE);
    q68_settle(500);
    q68_seen_line("hidden", "m", &q68_seen_m);
    q68_seen_line("hidden", "x", &q68_seen_x);
    DestroyWindow(q68_x);
    q68_x = NULL;
    /* The pointer rests on a child of a small top-level window; that window
     * is destroyed. */
    GetWindowRect(q68_m, &rect);
    top = q68_make("W95T_Q68", "", WS_POPUP | WS_VISIBLE | WS_BORDER, rect.left + 60,
                   rect.top + 80, 120, 90, q68_m);
    inner = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE, 10, 10, 90, 60, top);
    q68_x = inner;
    q68_settle(300);
    probe_in_move(rect.left + 100, rect.top + 110);
    q68_settle(400);
    q68_forget();
    DestroyWindow(top);
    q68_x = NULL;
    q68_settle(500);
    q68_seen_line("parent_gone", "m", &q68_seen_m);
    probe_in_park();
}

/* ---- paint ---------------------------------------------------------------------- */

static void q68_paint(void)
{
    HWND parent;

    probe_phase("paint");
    parent = q68_make("W95T_Q68", "q", WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE | WS_CLIPCHILDREN,
                      300, 200, 260, 200, NULL);
    q68_m = parent;
    q68_c = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 80, parent);
    q68_settle(400);

    q68_log_clear();
    SetWindowPos(q68_c, NULL, 0, 0, 60, 40, SWP_NOMOVE | SWP_NOZORDER);
    q68_log_char('|');
    UpdateWindow(parent);
    q68_settle(300);
    q68_log_line("shrink");

    InvalidateRect(q68_c, NULL, TRUE);
    q68_log_clear();
    SetWindowPos(q68_c, NULL, 40, 30, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q68_log_char('|');
    q68_settle(300);
    q68_log_line("moved_owing");
    DestroyWindow(q68_c);

    q68_x = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 80, parent);
    q68_y = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 40, 30, 100, 80, parent);
    q68_z = q68_make("W95T_Q68", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 70, 50, 100, 80, parent);
    q68_settle(400);
    q68_log_clear();
    RedrawWindow(parent, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    q68_log_char('|');
    q68_settle(300);
    q68_log_line("siblings");
    q68_log_clear();
    InvalidateRect(q68_x, NULL, TRUE);
    InvalidateRect(q68_y, NULL, TRUE);
    InvalidateRect(q68_z, NULL, TRUE);
    q68_log_char('|');
    q68_settle(300);
    q68_log_line("siblings_inv");
    DestroyWindow(parent);
    q68_c = NULL;
    q68_x = NULL;
    q68_y = NULL;
    q68_z = NULL;
}

/* ---- maxbox --------------------------------------------------------------------- */

static void q68_maxbox(void)
{
    RECT rect;
    HWND window;
    long x;
    long y;
    long found = -1;
    LRESULT hit;

    probe_phase("maxbox");
    window = q68_make("W95T_Q68", "e", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX |
                      WS_VISIBLE, 100, 100, 240, 120, NULL);
    q68_n = window;
    SetForegroundWindow(window);
    q68_settle(300);
    GetWindowRect(window, &rect);
    y = rect.top + GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;
    for (x = rect.right - 4; x > rect.left + 40; x--) {
        hit = SendMessageA(window, WM_NCHITTEST, 0, MAKELPARAM((WORD) x, (WORD) y));
        if (hit == HTMAXBUTTON) {
            found = x;
            break;
        }
    }
    probe_start("maxbox");
    probe_s32("x", found < 0 ? -1 : (long) (found - rect.left));
    probe_end();
    if (found >= 0) {
        q68_forget();
        probe_in_watch(3000);
        probe_in_click_any(found - 4, y);
        q68_settle(500);
        probe_in_watch_off();
        probe_start("maxbox_after");
        probe_u32("zoomed", (DWORD) IsZoomed(window));
        probe_u32("presses", q68_seen_n.presses);
        probe_end();
        q68_rect_line("maxbox", "e", window);
    }
    DestroyWindow(window);
    q68_n = NULL;
    probe_in_park();
}

/* ---- grown ---------------------------------------------------------------------- */

static void q68_pixel_line(const char *tag, HDC dc, int x, int y)
{
    COLORREF colour = GetPixel(dc, x, y);

    probe_start("px");
    probe_str("case", tag);
    probe_point("at", x, y);
    probe_hex("c", colour);
    probe_end();
}

static void q68_grown(void)
{
    static const int points[8][2] = {{0, 0}, {5, 5}, {80, 60}, {159, 119}, {160, 0},
                                     {0, 120}, {300, 200}, {600, 400}};
    RECT before;
    RECT after;
    HDC dc;
    DWORD index;

    probe_phase("grown");
    q68_grown_painted = 0;
    q68_w = CreateWindowExA(0, "W95T_Q68G", "g", WS_OVERLAPPEDWINDOW, 50, 50, 0, 0, NULL, NULL,
                            q68_instance, NULL);
    before.left = 0;
    before.top = 0;
    before.right = Q68_GROWN_W;
    before.bottom = Q68_GROWN_H;
    AdjustWindowRect(&before, WS_OVERLAPPEDWINDOW, FALSE);
    SetWindowPos(q68_w, NULL, 50, 50, before.right - before.left, before.bottom - before.top,
                 SWP_NOZORDER);
    ShowWindow(q68_w, SW_SHOW);
    UpdateWindow(q68_w);
    SetForegroundWindow(q68_w);
    q68_settle(400);
    GetClientRect(q68_w, &before);
    dc = GetDC(q68_w);
    q68_pixel_line("before", dc, 10, 20);
    ReleaseDC(q68_w, dc);
    ShowWindow(q68_w, SW_MAXIMIZE);
    UpdateWindow(q68_w);
    q68_settle(500);
    GetClientRect(q68_w, &after);
    probe_start("grown");
    probe_rect("before", &before);
    probe_rect("after", &after);
    probe_end();
    dc = GetDC(q68_w);
    for (index = 0; index < 8; index++) {
        q68_pixel_line("after", dc, points[index][0], points[index][1]);
    }
    ReleaseDC(q68_w, dc);
    DestroyWindow(q68_w);
    q68_w = NULL;
}

/* ---- the program ------------------------------------------------------------------- */

void w95t_entry(void)
{
    MSG message;

    probe_no_fault_box();
    probe_begin(Q68_ID);
    probe_in_init(Q68_ID);
    q68_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    q68_register("W95T_Q68", q68_proc, 0);
    q68_register("W95T_Q68K", q68_corner_proc, 0);
    q68_register("W95T_Q68T", q68_glass_proc, 0);
    q68_register("W95T_Q68G", q68_grown_proc, 0);
    q68_m = q68_make("W95T_Q68", "m", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 360, 280, NULL);
    q68_n = q68_make("W95T_Q68", "n", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 420,
                     40, 200, 160, NULL);
    SetForegroundWindow(q68_m);
    q68_settle(500);

    q68_corner();
    q68_transparent();
    q68_vanish();
    DestroyWindow(q68_n);
    q68_n = NULL;
    DestroyWindow(q68_m);
    q68_m = NULL;
    q68_settle(200);
    q68_paint();
    q68_maxbox();
    q68_grown();

    probe_env("end");
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
