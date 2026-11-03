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
 * A window moved partly off the screen, or partly under another, and back:
 * what it and its children are sent inside SetWindowPos, and what they owe
 * afterwards.
 *
 * Window p (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, a class with no redraw
 * styles, at 100,100 300x200) has children k1 (top left) and k2 (bottom
 * right); window q is the same with CS_HREDRAW | CS_VREDRAW and without
 * WS_CLIPCHILDREN. t is a topmost popup. Every message p, q and the
 * children get is traced, during the calls too (S as sent, D, G and R as in
 * every probe); each paint writes a "ps" line with rcPaint and fErase.
 * After each call a "upd" line gives GetUpdateRect of the window and its
 * children; the paints owed come in the next tick.
 *
 * Steps: moved past the right, bottom, left and top edges and back; moved
 * under t and back; a move that stays on the screen; q past the right edge
 * and back; MoveWindow with and without repainting; SWP_NOCOPYBITS.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q44_ID "Q44PLACE"
#define Q44_TIMER 1
#define Q44_TICK_MS 500
#define Q44_HOME_X 100
#define Q44_HOME_Y 100

static HINSTANCE q44_instance;
static HWND q44_p;
static HWND q44_q;
static HWND q44_k1;
static HWND q44_k2;
static HWND q44_k3;
static HWND q44_t;
static DWORD q44_step;

/* ---- helpers --------------------------------------------------------------- */

static void q44_update_line(const char *when, HWND window, HWND first, HWND second)
{
    RECT own;
    RECT one;
    RECT two;
    BOOL has_own;
    BOOL has_one;
    BOOL has_two;

    own.left = own.top = own.right = own.bottom = 0;
    one = own;
    two = own;
    has_own = GetUpdateRect(window, &own, FALSE);
    has_one = first != NULL ? GetUpdateRect(first, &one, FALSE) : FALSE;
    has_two = second != NULL ? GetUpdateRect(second, &two, FALSE) : FALSE;
    probe_start("upd");
    probe_str("when", when);
    probe_u32("w", (DWORD) has_own);
    probe_rect("wr", &own);
    probe_u32("a", (DWORD) has_one);
    probe_rect("ar", &one);
    probe_u32("b", (DWORD) has_two);
    probe_rect("br", &two);
    probe_end();
}

static void q44_move(const char *phase, HWND window, int x, int y, UINT extra)
{
    probe_phase(phase);
    SetWindowPos(window, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | extra);
    if (window == q44_p) {
        q44_update_line(phase, q44_p, q44_k1, q44_k2);
    } else {
        q44_update_line(phase, q44_q, q44_k3, NULL);
    }
}

/* ---- steps ------------------------------------------------------------------- */

static int q44_right(void)
{
    q44_move("right", q44_p, 500, Q44_HOME_Y, 0);
    return 1;
}

static int q44_right_back(void)
{
    q44_move("right_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_bottom(void)
{
    q44_move("bottom", q44_p, Q44_HOME_X, 380, 0);
    return 1;
}

static int q44_bottom_back(void)
{
    q44_move("bottom_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_left(void)
{
    q44_move("left", q44_p, -200, Q44_HOME_Y, 0);
    return 1;
}

static int q44_left_back(void)
{
    q44_move("left_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_top(void)
{
    q44_move("top", q44_p, Q44_HOME_X, -120, 0);
    return 1;
}

static int q44_top_back(void)
{
    q44_move("top_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_under(void)
{
    probe_phase("t_show");
    SetWindowPos(q44_t, HWND_TOPMOST, 360, 60, 200, 300, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    return 1;
}

static int q44_under_move(void)
{
    q44_move("under", q44_p, 200, Q44_HOME_Y, 0);
    return 1;
}

static int q44_under_back(void)
{
    q44_move("under_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_t_hide(void)
{
    probe_phase("t_hide");
    SetWindowPos(q44_t, NULL, 0, 0, 0, 0,
                 SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return 1;
}

static int q44_onscreen(void)
{
    q44_move("onscreen", q44_p, Q44_HOME_X + 20, Q44_HOME_Y + 10, 0);
    return 1;
}

static int q44_onscreen_back(void)
{
    q44_move("onscreen_back", q44_p, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_q_show(void)
{
    probe_phase("q_show");
    SetWindowPos(q44_p, NULL, 0, 0, 0, 0,
                 SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(q44_q, SW_SHOW);
    UpdateWindow(q44_q);
    return 1;
}

static int q44_q_right(void)
{
    q44_move("q_right", q44_q, 500, Q44_HOME_Y, 0);
    return 1;
}

static int q44_q_back(void)
{
    q44_move("q_back", q44_q, Q44_HOME_X, Q44_HOME_Y, 0);
    return 1;
}

static int q44_q_hide(void)
{
    probe_phase("q_hide");
    ShowWindow(q44_q, SW_HIDE);
    ShowWindow(q44_p, SW_SHOWNA);
    return 1;
}

static int q44_movewindow(void)
{
    probe_phase("mw_right");
    MoveWindow(q44_p, 500, Q44_HOME_Y, 300, 200, TRUE);
    q44_update_line("mw_right", q44_p, q44_k1, q44_k2);
    return 1;
}

static int q44_movewindow_back(void)
{
    probe_phase("mw_back");
    MoveWindow(q44_p, Q44_HOME_X, Q44_HOME_Y, 300, 200, TRUE);
    q44_update_line("mw_back", q44_p, q44_k1, q44_k2);
    return 1;
}

static int q44_movewindow_quiet(void)
{
    probe_phase("mw_norepaint");
    MoveWindow(q44_p, 500, Q44_HOME_Y, 300, 200, FALSE);
    q44_update_line("mw_norepaint", q44_p, q44_k1, q44_k2);
    MoveWindow(q44_p, Q44_HOME_X, Q44_HOME_Y, 300, 200, FALSE);
    q44_update_line("mw_norepaint_back", q44_p, q44_k1, q44_k2);
    return 1;
}

static int q44_nocopy(void)
{
    q44_move("nocopy", q44_p, 500, Q44_HOME_Y, SWP_NOCOPYBITS);
    return 1;
}

static int q44_nocopy_back(void)
{
    q44_move("nocopy_back", q44_p, Q44_HOME_X, Q44_HOME_Y, SWP_NOCOPYBITS);
    return 1;
}

static int q44_end(void)
{
    probe_phase("end_p");
    probe_in_park();
    KillTimer(q44_p, Q44_TIMER);
    probe_env("end");
    DestroyWindow(q44_t);
    DestroyWindow(q44_q);
    DestroyWindow(q44_p);
    return 1;
}

typedef int (*Q44Step)(void);

static const Q44Step q44_steps[] = {
    q44_right,       q44_right_back,  q44_bottom,      q44_bottom_back,  q44_left,
    q44_left_back,   q44_top,         q44_top_back,    q44_under,        q44_under_move,
    q44_under_back,  q44_t_hide,      q44_onscreen,    q44_onscreen_back, q44_q_show,
    q44_q_right,     q44_q_back,      q44_q_hide,      q44_movewindow,   q44_movewindow_back,
    q44_movewindow_quiet, q44_nocopy, q44_nocopy_back, q44_end,
};

static void q44_tick(void)
{
    if (q44_step < sizeof(q44_steps) / sizeof(q44_steps[0]) && q44_steps[q44_step]()) {
        q44_step++;
    }
}

/* ---- procedures and program ------------------------------------------------ */

static void q44_paint(HWND window)
{
    PAINTSTRUCT paint;

    BeginPaint(window, &paint);
    probe_start("ps");
    probe_window("w", window);
    probe_u32("erase", (DWORD) paint.fErase);
    probe_rect("rc", &paint.rcPaint);
    probe_end();
    EndPaint(window, &paint);
}

static LRESULT CALLBACK q44_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118 && window != q44_t;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q44_TIMER) {
        q44_tick();
        result = 0;
    } else if (message == WM_PAINT && window != q44_t) {
        q44_paint(window);
        result = 0;
    } else if (message == WM_DESTROY && window == q44_p) {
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

static void q44_register(const char *name, UINT style, HBRUSH background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = style;
    wc.lpfnWndProc = q44_proc;
    wc.hInstance = q44_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = background;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q44_child(HWND parent, const char *name, int x, int y)
{
    HWND child = CreateWindowExA(0, "W95T_Q44K", name, WS_CHILD | WS_VISIBLE | WS_BORDER, x, y, 80,
                                 40, parent, NULL, q44_instance, NULL);

    probe_name_window(child, name);
    return child;
}

void w95t_entry(void)
{
    MSG message;

    probe_begin(Q44_ID);
    probe_in_init(Q44_ID);
    q44_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    q44_register("W95T_Q44", 0, (HBRUSH) (COLOR_BTNFACE + 1));
    q44_register("W95T_Q44R", CS_HREDRAW | CS_VREDRAW, (HBRUSH) (COLOR_BTNFACE + 1));
    q44_register("W95T_Q44K", 0, (HBRUSH) (COLOR_WINDOW + 1));
    q44_register("W95T_Q44T", 0, (HBRUSH) GetStockObject(GRAY_BRUSH));

    probe_phase("create");
    q44_p = CreateWindowExA(0, "W95T_Q44", "p", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, Q44_HOME_X,
                            Q44_HOME_Y, 300, 200, NULL, NULL, q44_instance, NULL);
    probe_name_window(q44_p, "p");
    q44_k1 = q44_child(q44_p, "k1", 10, 10);
    q44_k2 = q44_child(q44_p, "k2", 200, 120);
    q44_q = CreateWindowExA(0, "W95T_Q44R", "q", WS_OVERLAPPEDWINDOW, Q44_HOME_X, Q44_HOME_Y, 300,
                            200, NULL, NULL, q44_instance, NULL);
    probe_name_window(q44_q, "q");
    q44_k3 = q44_child(q44_q, "k3", 200, 120);
    q44_t = CreateWindowExA(WS_EX_TOPMOST, "W95T_Q44T", "t", WS_POPUP | WS_BORDER, 360, 60, 200,
                            300, NULL, NULL, q44_instance, NULL);
    probe_name_window(q44_t, "t");
    probe_phase("show");
    ShowWindow(q44_p, SW_SHOW);
    UpdateWindow(q44_p);
    SetForegroundWindow(q44_p);
    probe_phase("settle");
    SetTimer(q44_p, Q44_TIMER, Q44_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118 &&
            message.hwnd != q44_t) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q44_p), "closed");
    probe_finish();
}
