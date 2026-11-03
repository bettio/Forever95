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
 * MDI, the core: the MDICLIENT class, children made three ways, activation,
 * the keys TranslateMDISysAccel takes, and destruction.
 *
 * Window f (a WS_OVERLAPPEDWINDOW at 10,10 600x400 with menu Q40MENU) makes
 * its MDI client cl in WM_CREATE, with the menu's second popup as the Window
 * menu and 500 as the first child id; cl is subclassed. Children a (made by
 * WM_MDICREATE), b (CreateMDIWindowA) and d (CreateWindowExA with
 * WS_EX_MDICHILD) and later x and y are of class W95T_Q40C, whose procedure
 * is DefMDIChildProcA. The message loop hands TranslateMDISysAccel every
 * message first. Trace kinds: S, D, G and R as in every probe; WM_TIMER and
 * WM_SYSTIMER are never traced. "act" lines say which child WM_MDIGETACTIVE
 * names after each step; "wm" lines list the Window menu.
 *
 * Steps, one a tick of 500 ms: the three children made; their places,
 * styles and ids; activation by WM_MDIACTIVATE, by a click on a caption and
 * on a client; WM_MDINEXT both ways; Ctrl+F6, Ctrl+Shift+F6, Ctrl+Tab;
 * Alt+- and Escape; Ctrl+F4; WM_MDIDESTROY; DestroyWindow; a child placed
 * partly outside the client, and the client's scroll bars.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q40_ID "Q40MDI"
#define Q40_TIMER 1
#define Q40_TICK_MS 500
#define Q40_FIRST_CHILD 500

static HINSTANCE q40_instance;
static HWND q40_f;
static HWND q40_cl;
static HWND q40_a;
static HWND q40_b;
static HWND q40_d;
static HWND q40_x;
static HMENU q40_window_menu;
static DWORD q40_step;

/* ---- helpers --------------------------------------------------------------- */

static void q40_active(const char *when)
{
    BOOL maximized = FALSE;
    HWND active = (HWND) probe_ask(q40_cl, WM_MDIGETACTIVE, 0, (LPARAM) &maximized);

    probe_start("act");
    probe_str("when", when);
    probe_window("is", active);
    probe_u32("max", (DWORD) maximized);
    probe_window("focus", GetFocus());
    probe_window("fg", GetForegroundWindow());
    probe_end();
}

static void q40_window_items(const char *when)
{
    int count = GetMenuItemCount(q40_window_menu);
    int index;

    probe_start("wmcount");
    probe_str("when", when);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count; index++) {
        char text[32];
        UINT id = GetMenuItemID(q40_window_menu, index);
        UINT state = GetMenuState(q40_window_menu, (UINT) index, MF_BYPOSITION);

        text[0] = '\0';
        GetMenuStringA(q40_window_menu, (UINT) index, text, sizeof(text), MF_BYPOSITION);
        probe_start("wm");
        probe_s32("i", index);
        probe_s32("id", (long) id);
        probe_hex("st", state);
        probe_str("t", text[0] != '\0' ? text : "-");
        probe_end();
    }
}

static void q40_child_line(const char *name, HWND child)
{
    RECT rect;
    char title[32];

    if (child == NULL || !IsWindow(child)) {
        probe_start("child");
        probe_str("f", name);
        probe_str("gone", "yes");
        probe_end();
        return;
    }
    GetWindowRect(child, &rect);
    MapWindowPoints(NULL, q40_cl, (POINT *) &rect, 2);
    title[0] = '\0';
    GetWindowTextA(child, title, sizeof(title));
    probe_start("child");
    probe_str("f", name);
    probe_rect("rc", &rect);
    probe_hex("style", (DWORD) GetWindowLongA(child, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(child, GWL_EXSTYLE));
    probe_s32("id", GetDlgCtrlID(child));
    probe_str("t", title);
    probe_end();
}

static HWND q40_mdicreate(const char *title, int x, int y, int width, int height, LPARAM data)
{
    MDICREATESTRUCTA create;

    probe_zero(&create, sizeof(create));
    create.szClass = "W95T_Q40C";
    create.szTitle = title;
    create.hOwner = q40_instance;
    create.x = x;
    create.y = y;
    create.cx = width;
    create.cy = height;
    create.style = 0;
    create.lParam = data;
    return (HWND) SendMessageA(q40_cl, WM_MDICREATE, 0, (LPARAM) &create);
}

static void q40_caption_point(HWND child, POINT *point)
{
    RECT rect;

    GetWindowRect(child, &rect);
    point->x = rect.left + 40;
    point->y = rect.top + GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;
}

/* ---- steps ------------------------------------------------------------------- */

static int q40_mk_a(void)
{
    probe_phase("mk_a");
    q40_a = q40_mdicreate("a", CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0x11);
    return 1;
}

static int q40_mk_b(void)
{
    q40_active("mk_a");
    probe_phase("mk_b");
    q40_b = CreateMDIWindowA("W95T_Q40C", "b", 0, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                             CW_USEDEFAULT, q40_cl, q40_instance, 0x22);
    return 1;
}

static int q40_mk_d(void)
{
    q40_active("mk_b");
    probe_phase("mk_d");
    q40_d = CreateWindowExA(WS_EX_MDICHILD, "W95T_Q40C", "d", 0, CW_USEDEFAULT, CW_USEDEFAULT,
                            CW_USEDEFAULT, CW_USEDEFAULT, q40_cl, NULL, q40_instance,
                            (LPVOID) 0x33);
    return 1;
}

static int q40_places(void)
{
    RECT client;

    q40_active("mk_d");
    probe_phase("places");
    GetClientRect(q40_cl, &client);
    probe_start("client");
    probe_rect("rc", &client);
    probe_hex("style", (DWORD) GetWindowLongA(q40_cl, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q40_cl, GWL_EXSTYLE));
    probe_s32("id", GetDlgCtrlID(q40_cl));
    probe_end();
    q40_child_line("a", q40_a);
    q40_child_line("b", q40_b);
    q40_child_line("d", q40_d);
    q40_window_items("made");
    return 1;
}

static int q40_act_msg(void)
{
    probe_phase("act_msg");
    SendMessageA(q40_cl, WM_MDIACTIVATE, (WPARAM) q40_a, 0);
    return 1;
}

static int q40_act_caption(void)
{
    POINT point;

    q40_active("act_msg");
    q40_window_items("act_msg");
    probe_phase("act_cap");
    q40_caption_point(q40_b, &point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q40_act_client(void)
{
    RECT rect;

    q40_active("act_cap");
    probe_phase("act_client");
    GetWindowRect(q40_d, &rect);
    probe_in_click(rect.right - 20, rect.bottom - 20);
    return 1;
}

static int q40_next(void)
{
    q40_active("act_client");
    probe_phase("next");
    SendMessageA(q40_cl, WM_MDINEXT, 0, 0);
    q40_active("next0");
    SendMessageA(q40_cl, WM_MDINEXT, 0, 1);
    return 1;
}

static int q40_ctrl_f6(void)
{
    q40_active("next1");
    probe_phase("ctrl_f6");
    probe_in_chord(VK_CONTROL, VK_F6);
    return 1;
}

static int q40_ctrl_shift_f6(void)
{
    q40_active("ctrl_f6");
    probe_phase("ctrl_sf6");
    probe_in_key_down(VK_CONTROL);
    probe_in_chord(VK_SHIFT, VK_F6);
    probe_in_key_up(VK_CONTROL);
    return 1;
}

static int q40_ctrl_tab(void)
{
    q40_active("ctrl_sf6");
    probe_phase("ctrl_tab");
    probe_in_chord(VK_CONTROL, VK_TAB);
    return 1;
}

static int q40_sysmenu(void)
{
    q40_active("ctrl_tab");
    probe_phase("sysmenu");
    probe_in_watch(2500);
    probe_in_chord(VK_MENU, 0xBD);
    return 1;
}

static int q40_sysmenu_esc(void)
{
    probe_phase("sysmenu_esc");
    probe_in_key(VK_ESCAPE);
    probe_in_key(VK_ESCAPE);
    return 1;
}

static int q40_close_key(void)
{
    probe_in_watch_off();
    q40_active("sysmenu");
    probe_phase("ctrl_f4");
    probe_in_chord(VK_CONTROL, VK_F4);
    return 1;
}

static int q40_destroy_msg(void)
{
    HWND victim;

    q40_active("ctrl_f4");
    q40_window_items("ctrl_f4");
    probe_phase("mdidestroy");
    victim = IsWindow(q40_b) ? q40_b : (IsWindow(q40_a) ? q40_a : q40_d);
    SendMessageA(q40_cl, WM_MDIDESTROY, (WPARAM) victim, 0);
    return 1;
}

static int q40_destroy_window(void)
{
    q40_active("mdidestroy");
    q40_window_items("mdidestroy");
    probe_phase("destroywin");
    if (IsWindow(q40_d)) {
        DestroyWindow(q40_d);
    } else if (IsWindow(q40_a)) {
        DestroyWindow(q40_a);
    }
    return 1;
}

static int q40_outside(void)
{
    q40_active("destroywin");
    q40_window_items("destroywin");
    probe_phase("outside");
    q40_x = q40_mdicreate("x", 450, 220, 200, 150, 0x44);
    probe_name_window(q40_x, "x");
    return 1;
}

static int q40_scroll(void)
{
    int minimum = 0;
    int maximum = 0;
    int vminimum = 0;
    int vmaximum = 0;

    GetScrollRange(q40_cl, SB_HORZ, &minimum, &maximum);
    GetScrollRange(q40_cl, SB_VERT, &vminimum, &vmaximum);
    probe_start("bars");
    probe_hex("style", (DWORD) GetWindowLongA(q40_cl, GWL_STYLE));
    probe_s32("hmin", minimum);
    probe_s32("hmax", maximum);
    probe_s32("vmin", vminimum);
    probe_s32("vmax", vmaximum);
    probe_end();
    q40_child_line("x", q40_x);
    probe_phase("moved_in");
    MoveWindow(q40_x, 10, 10, 200, 150, TRUE);
    return 1;
}

static int q40_scroll2(void)
{
    int minimum = 0;
    int maximum = 0;

    GetScrollRange(q40_cl, SB_HORZ, &minimum, &maximum);
    probe_start("bars2");
    probe_hex("style", (DWORD) GetWindowLongA(q40_cl, GWL_STYLE));
    probe_s32("hmin", minimum);
    probe_s32("hmax", maximum);
    probe_end();
    return 1;
}

static int q40_end(void)
{
    q40_active("end");
    probe_phase("end_f");
    probe_in_park();
    KillTimer(q40_f, Q40_TIMER);
    probe_env("end");
    DestroyWindow(q40_f);
    return 1;
}

typedef int (*Q40Step)(void);

static const Q40Step q40_steps[] = {
    q40_mk_a,        q40_mk_b,        q40_mk_d,       q40_places,      q40_act_msg,
    q40_act_caption, q40_act_client,  q40_next,       q40_ctrl_f6,     q40_ctrl_shift_f6,
    q40_ctrl_tab,    q40_sysmenu,     q40_sysmenu_esc, q40_close_key,  q40_destroy_msg,
    q40_destroy_window, q40_outside,  q40_scroll,     q40_scroll2,     q40_end,
};

static void q40_tick(void)
{
    if (q40_step < sizeof(q40_steps) / sizeof(q40_steps[0]) && q40_steps[q40_step]()) {
        q40_step++;
    }
}

/* ---- procedures and program ------------------------------------------------ */

static LRESULT CALLBACK q40_frame_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && q40_f == NULL) {
        probe_name_window(window, "f");
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_CREATE) {
        CLIENTCREATESTRUCT client;

        q40_window_menu = GetSubMenu(GetMenu(window), 1);
        client.hWindowMenu = q40_window_menu;
        client.idFirstChild = Q40_FIRST_CHILD;
        q40_cl = CreateWindowExA(0, "MDICLIENT", NULL,
                                 WS_CHILD | WS_CLIPCHILDREN | WS_VISIBLE | WS_VSCROLL |
                                     WS_HSCROLL,
                                 0, 0, 0, 0, window, (HMENU) 0xCAC, q40_instance, &client);
        probe_subclass(q40_cl, "cl");
        result = q40_cl != NULL ? 0 : -1;
    } else if (message == WM_TIMER && wparam == Q40_TIMER) {
        q40_tick();
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefFrameProcA(window, q40_cl, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q40_child_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && lparam != 0) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;

        if (create->lpszName != NULL && create->lpszName[0] == 'a') {
            probe_name_window(window, "a");
        } else if (create->lpszName != NULL && create->lpszName[0] == 'b') {
            probe_name_window(window, "b");
        } else if (create->lpszName != NULL && create->lpszName[0] == 'd') {
            probe_name_window(window, "d");
        } else if (create->lpszName != NULL && create->lpszName[0] == 'x') {
            probe_name_window(window, "x");
        }
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefMDIChildProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q40_register(const char *name, WNDPROC proc, HBRUSH background, LPCSTR menu)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = q40_instance;
    wc.hIcon = LoadIconA(q40_instance, "Q40I");
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = background;
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_begin(Q40_ID);
    probe_in_init(Q40_ID);
    q40_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();
    q40_register("W95T_Q40F", q40_frame_proc, (HBRUSH) (COLOR_APPWORKSPACE + 1), "Q40MENU");
    q40_register("W95T_Q40C", q40_child_proc, (HBRUSH) (COLOR_WINDOW + 1), NULL);

    probe_phase("create");
    q40_f = CreateWindowExA(0, "W95T_Q40F", "Q40", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 10, 10,
                            600, 400, NULL, NULL, q40_instance, NULL);
    probe_phase("show");
    ShowWindow(q40_f, SW_SHOW);
    UpdateWindow(q40_f);
    SetForegroundWindow(q40_f);
    probe_phase("settle");
    SetTimer(q40_f, Q40_TIMER, Q40_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        if (q40_cl != NULL && TranslateMDISysAccel(q40_cl, &message)) {
            continue;
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q40_f), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
