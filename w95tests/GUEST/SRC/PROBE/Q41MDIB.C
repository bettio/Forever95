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
 * MDI, the frame's side: a maximized child in the frame's caption and menu
 * bar, the Window menu's list, arranging, minimized children, and a
 * minimized frame.
 *
 * Window f (a WS_OVERLAPPEDWINDOW at 10,10 600x400 with menu Q41MENU) makes
 * its MDI client cl in WM_CREATE (Window menu: the second popup; first child
 * id 500). Children a, b, c, d and later seven more are of class W95T_Q41C,
 * whose procedure is DefMDIChildProcA and whose icon is this probe's own.
 * The message loop hands TranslateMDISysAccel every message first. Trace
 * kinds: S, D, G and R as in every probe. "bar" lines list the frame's menu
 * bar (GetMenuItemInfoA of each item), "wm" lines the Window menu, "child"
 * lines the children's places in cl, "act" lines WM_MDIGETACTIVE.
 *
 * Steps, one a tick of 500 ms: three children; maximize, the caption and the
 * bar; WM_MDINEXT and a new child while maximized; Alt+- and Escape; the
 * bar's restore and close buttons clicked; WM_MDIRESTORE; WM_MDISETMENU and
 * WM_MDIREFRESHMENU; ten children and "More Windows"; tiling three ways and
 * TileWindows; cascading and CascadeWindows; two children minimized, icons
 * arranged, an icon clicked and double-clicked; the frame minimized and
 * restored.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q41_ID "Q41MDIB"
#define Q41_TIMER 1
#define Q41_TICK_MS 500
#define Q41_FIRST_CHILD 500
#define Q41_CHILDREN 16

/* Newer than the VC++ 2.0 headers. */
#define Q41_MFT_BITMAP 0x00000004
#define Q41_MFT_RIGHTJUSTIFY 0x00004000

static const char *const q41_names[4] = {"a", "b", "c", "d"};

static HINSTANCE q41_instance;
static HWND q41_f;
static HWND q41_cl;
static HWND q41_children[Q41_CHILDREN];
static DWORD q41_child_count;
static HMENU q41_window_menu;
static DWORD q41_step;

/* ---- helpers --------------------------------------------------------------- */

static void q41_active(const char *when)
{
    BOOL maximized = FALSE;
    HWND active = (HWND) probe_ask(q41_cl, WM_MDIGETACTIVE, 0, (LPARAM) &maximized);
    char caption[48];

    caption[0] = '\0';
    GetWindowTextA(q41_f, caption, sizeof(caption));
    probe_start("act");
    probe_str("when", when);
    probe_window("is", active);
    probe_u32("max", (DWORD) maximized);
    probe_str("cap", caption);
    probe_end();
}

static HWND q41_make(const char *title)
{
    MDICREATESTRUCTA create;
    HWND child;

    probe_zero(&create, sizeof(create));
    create.szClass = "W95T_Q41C";
    create.szTitle = title;
    create.hOwner = q41_instance;
    create.x = CW_USEDEFAULT;
    create.y = CW_USEDEFAULT;
    create.cx = CW_USEDEFAULT;
    create.cy = CW_USEDEFAULT;
    child = (HWND) SendMessageA(q41_cl, WM_MDICREATE, 0, (LPARAM) &create);
    if (child != NULL && q41_child_count < Q41_CHILDREN) {
        q41_children[q41_child_count] = child;
        q41_child_count++;
    }
    return child;
}

static void q41_bar(const char *when)
{
    HMENU menu = GetMenu(q41_f);
    int count = GetMenuItemCount(menu);
    int index;

    probe_start("barcount");
    probe_str("when", when);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count; index++) {
        MENUITEMINFOA info;
        char text[32];
        RECT rect;

        probe_zero(&info, sizeof(info));
        text[0] = '\0';
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU;
        info.dwTypeData = text;
        info.cch = sizeof(text);
        GetMenuItemInfoA(menu, (UINT) index, TRUE, &info);
        rect.left = rect.top = rect.right = rect.bottom = 0;
        GetMenuItemRect(q41_f, menu, (UINT) index, &rect);
        probe_start("bar");
        probe_s32("i", index);
        probe_hex("type", info.fType);
        probe_hex("state", info.fState);
        probe_s32("id", (long) info.wID);
        probe_set("sub", info.hSubMenu);
        probe_str("t", (info.fType & Q41_MFT_BITMAP) != 0 ? "(bitmap)" :
                       (text[0] != '\0' ? text : "-"));
        probe_end();
        probe_start("barrc");
        probe_s32("i", index);
        probe_rect("rc", &rect);
        probe_end();
    }
}

static void q41_window_items(const char *when)
{
    int count = GetMenuItemCount(q41_window_menu);
    int index;

    probe_start("wmcount");
    probe_str("when", when);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count; index++) {
        char text[32];

        text[0] = '\0';
        GetMenuStringA(q41_window_menu, (UINT) index, text, sizeof(text), MF_BYPOSITION);
        probe_start("wm");
        probe_s32("i", index);
        probe_s32("id", (long) GetMenuItemID(q41_window_menu, index));
        probe_hex("st", GetMenuState(q41_window_menu, (UINT) index, MF_BYPOSITION));
        probe_str("t", text[0] != '\0' ? text : "-");
        probe_end();
    }
}

static void q41_children_lines(const char *when)
{
    DWORD index;

    for (index = 0; index < q41_child_count; index++) {
        HWND child = q41_children[index];
        RECT rect;

        if (!IsWindow(child)) {
            continue;
        }
        GetWindowRect(child, &rect);
        MapWindowPoints(NULL, q41_cl, (POINT *) &rect, 2);
        probe_start("child");
        probe_str("when", when);
        probe_u32("n", index);
        probe_rect("rc", &rect);
        probe_u32("icon", (DWORD) IsIconic(child));
        probe_u32("zoom", (DWORD) IsZoomed(child));
        probe_u32("vis", (DWORD) IsWindowVisible(child));
        probe_end();
    }
}

static void q41_bar_click(int from_end)
{
    HMENU menu = GetMenu(q41_f);
    int count = GetMenuItemCount(menu);
    RECT rect;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    GetMenuItemRect(q41_f, menu, (UINT) (count - from_end), &rect);
    probe_in_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
}

static void q41_bar_strips(const char *name)
{
    HMENU menu = GetMenu(q41_f);
    int count = GetMenuItemCount(menu);
    RECT first;
    RECT last;

    first.left = first.top = first.right = first.bottom = 0;
    last = first;
    GetMenuItemRect(q41_f, menu, 0, &first);
    GetMenuItemRect(q41_f, menu, (UINT) (count - 1), &last);
    probe_px_screen(name, first.left, first.top, first.right - first.left,
                    first.bottom - first.top);
    probe_px_screen("bar_end", last.right - 52, last.top, 52, last.bottom - last.top);
}

/* ---- steps ------------------------------------------------------------------- */

static int q41_mk(void)
{
    probe_phase("mk");
    q41_make("a");
    q41_make("b");
    q41_make("c");
    return 1;
}

static int q41_max(void)
{
    q41_active("mk");
    q41_bar("mk");
    probe_phase("max");
    SendMessageA(q41_cl, WM_MDIMAXIMIZE, (WPARAM) q41_children[0], 0);
    return 1;
}

static int q41_max_read(void)
{
    probe_in_park();
    q41_active("max");
    q41_bar("max");
    q41_children_lines("max");
    q41_bar_strips("bar_icon");
    probe_phase("max_next");
    SendMessageA(q41_cl, WM_MDINEXT, 0, 0);
    return 1;
}

static int q41_max_new(void)
{
    q41_active("max_next");
    probe_phase("max_new");
    q41_make("d");
    return 1;
}

static int q41_max_keys(void)
{
    q41_active("max_new");
    q41_bar("max_new");
    probe_phase("max_keys");
    probe_in_watch(2500);
    probe_in_chord(VK_MENU, 0xBD);
    return 1;
}

static int q41_max_escape(void)
{
    probe_phase("max_esc");
    probe_in_key(VK_ESCAPE);
    probe_in_key(VK_ESCAPE);
    return 1;
}

static int q41_restore_button(void)
{
    probe_in_watch_off();
    q41_active("max_esc");
    probe_phase("btn_restore");
    q41_bar_click(2);
    return 1;
}

static int q41_remax(void)
{
    BOOL maximized = FALSE;
    HWND active = (HWND) probe_ask(q41_cl, WM_MDIGETACTIVE, 0, (LPARAM) &maximized);

    q41_active("btn_restore");
    q41_bar("btn_restore");
    probe_phase("remax");
    SendMessageA(q41_cl, WM_MDIMAXIMIZE, (WPARAM) active, 0);
    return 1;
}

static int q41_close_button(void)
{
    q41_active("remax");
    probe_phase("btn_close");
    q41_bar_click(1);
    return 1;
}

static int q41_restore_message(void)
{
    BOOL maximized = FALSE;
    HWND active;

    q41_active("btn_close");
    q41_bar("btn_close");
    probe_phase("mdirestore");
    active = (HWND) probe_ask(q41_cl, WM_MDIGETACTIVE, 0, (LPARAM) &maximized);
    SendMessageA(q41_cl, WM_MDIRESTORE, (WPARAM) active, 0);
    return 1;
}

static int q41_setmenu(void)
{
    HMENU second = LoadMenuA(q41_instance, "Q41MENU2");
    LRESULT old;

    q41_active("mdirestore");
    probe_phase("setmenu");
    old = SendMessageA(q41_cl, WM_MDISETMENU, (WPARAM) second, (LPARAM) GetSubMenu(second, 2));
    DrawMenuBar(q41_f);
    probe_start("setmenu");
    probe_set("old", (const void *) old);
    probe_end();
    q41_window_menu = GetSubMenu(second, 2);
    q41_bar("setmenu");
    q41_window_items("setmenu");
    old = SendMessageA(q41_cl, WM_MDIREFRESHMENU, 0, 0);
    probe_start("refresh");
    probe_set("r", (const void *) old);
    probe_end();
    return 1;
}

static int q41_many(void)
{
    static const char *const titles[7] = {"e", "f2", "g", "h", "i", "j", "k"};
    int index;

    /* Ten children: the Window menu lists nine and then "More Windows". */
    probe_phase("many");
    for (index = 0; index < 7; index++) {
        q41_make(titles[index]);
    }
    return 1;
}

static int q41_more_open(void)
{
    int count = GetMenuItemCount(q41_window_menu);
    UINT more = GetMenuItemID(q41_window_menu, count - 1);

    q41_window_items("many");
    probe_phase("more");
    probe_in_watch(3000);
    PostMessageA(q41_f, WM_COMMAND, more, 0);
    return 1;
}

static int q41_more_read(void)
{
    HWND box = GetForegroundWindow();
    char title[48];
    char class_name[32];
    HWND list;

    title[0] = '\0';
    class_name[0] = '\0';
    if (box != NULL) {
        GetWindowTextA(box, title, sizeof(title));
        GetClassNameA(box, class_name, sizeof(class_name));
    }
    list = box != NULL ? GetWindow(box, GW_CHILD) : NULL;
    while (list != NULL) {
        char kind[16];

        kind[0] = '\0';
        GetClassNameA(list, kind, sizeof(kind));
        if (lstrcmpiA(kind, "ListBox") == 0) {
            break;
        }
        list = GetWindow(list, GW_HWNDNEXT);
    }
    probe_start("morebox");
    probe_str("title", title);
    probe_str("class", class_name);
    probe_s32("items", list != NULL ? (long) probe_ask(list, LB_GETCOUNT, 0, 0) : -1);
    probe_s32("cur", list != NULL ? (long) probe_ask(list, LB_GETCURSEL, 0, 0) : -1);
    probe_end();
    probe_phase("more_esc");
    probe_in_key(VK_ESCAPE);
    return 1;
}

static int q41_tile_v(void)
{
    probe_in_watch_off();
    q41_active("more_esc");
    probe_phase("tile_v");
    SendMessageA(q41_cl, WM_MDITILE, MDITILE_VERTICAL, 0);
    return 1;
}

static int q41_tile_h(void)
{
    q41_children_lines("tile_v");
    probe_phase("tile_h");
    SendMessageA(q41_cl, WM_MDITILE, MDITILE_HORIZONTAL, 0);
    return 1;
}

static int q41_tile_skip(void)
{
    q41_children_lines("tile_h");
    probe_phase("tile_skip");
    EnableWindow(q41_children[2], FALSE);
    SendMessageA(q41_cl, WM_MDITILE, MDITILE_SKIPDISABLED, 0);
    q41_children_lines("tile_skip");
    EnableWindow(q41_children[2], TRUE);
    return 1;
}

static int q41_tile_windows(void)
{
    WORD answer;

    probe_phase("tilewin");
    answer = TileWindows(q41_cl, MDITILE_VERTICAL, NULL, 0, NULL);
    probe_start("tilewin");
    probe_u32("r", answer);
    probe_end();
    q41_children_lines("tilewin");
    return 1;
}

static int q41_cascade(void)
{
    WORD answer;

    probe_phase("cascade");
    SendMessageA(q41_cl, WM_MDICASCADE, 0, 0);
    q41_children_lines("cascade");
    answer = CascadeWindows(q41_cl, 0, NULL, 0, NULL);
    probe_start("cascadewin");
    probe_u32("r", answer);
    probe_end();
    q41_children_lines("cascadewin");
    return 1;
}

static int q41_minimize(void)
{
    probe_phase("minimize");
    ShowWindow(q41_children[0], SW_MINIMIZE);
    ShowWindow(q41_children[1], SW_MINIMIZE);
    return 1;
}

static int q41_minimize_read(void)
{
    MINIMIZEDMETRICS metrics;
    WINDOWPLACEMENT place;

    q41_children_lines("minimize");
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(q41_children[0], &place);
    probe_start("minmet");
    probe_s32("w", metrics.iWidth);
    probe_s32("hgap", metrics.iHorzGap);
    probe_s32("vgap", metrics.iVertGap);
    probe_s32("arr", metrics.iArrange);
    probe_point("min", GetSystemMetrics(SM_CXMINIMIZED), GetSystemMetrics(SM_CYMINIMIZED));
    probe_point("space", GetSystemMetrics(SM_CXMINSPACING), GetSystemMetrics(SM_CYMINSPACING));
    probe_s32("arrange", GetSystemMetrics(SM_ARRANGE));
    probe_end();
    probe_start("place");
    probe_u32("show", place.showCmd);
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_rect("normal", &place.rcNormalPosition);
    probe_end();
    probe_phase("arrange");
    SetWindowPos(q41_children[0], NULL, 200, 100, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    SendMessageA(q41_cl, WM_MDIICONARRANGE, 0, 0);
    q41_children_lines("arrange");
    probe_start("arrangewin");
    probe_u32("r", ArrangeIconicWindows(q41_cl));
    probe_end();
    return 1;
}

static int q41_icon_click(void)
{
    RECT rect;

    probe_in_park();
    probe_phase("icon_click");
    GetWindowRect(q41_children[0], &rect);
    probe_in_watch(2500);
    probe_in_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q41_icon_escape(void)
{
    probe_phase("icon_esc");
    probe_in_key(VK_ESCAPE);
    probe_in_key(VK_ESCAPE);
    return 1;
}

static int q41_icon_double(void)
{
    RECT rect;

    probe_in_watch_off();
    probe_phase("icon_dbl");
    GetWindowRect(q41_children[1], &rect);
    probe_in_dblclick((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q41_frame_minimize(void)
{
    q41_children_lines("icon_dbl");
    probe_phase("mintop");
    ShowWindow(q41_f, SW_MINIMIZE);
    return 1;
}

static int q41_frame_read(void)
{
    RECT rect;
    WINDOWPLACEMENT place;

    GetWindowRect(q41_f, &rect);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(q41_f, &place);
    probe_start("mintop");
    probe_rect("rc", &rect);
    probe_u32("icon", (DWORD) IsIconic(q41_f));
    probe_u32("show", place.showCmd);
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_end();
    probe_phase("restoretop");
    ShowWindow(q41_f, SW_RESTORE);
    SetForegroundWindow(q41_f);
    return 1;
}

static int q41_end(void)
{
    q41_active("end");
    probe_phase("end_f");
    probe_in_park();
    KillTimer(q41_f, Q41_TIMER);
    probe_env("end");
    DestroyWindow(q41_f);
    return 1;
}

typedef int (*Q41Step)(void);

static const Q41Step q41_steps[] = {
    q41_mk,             q41_max,          q41_max_read,     q41_max_new,     q41_max_keys,
    q41_max_escape,     q41_restore_button, q41_remax,      q41_close_button, q41_restore_message,
    q41_setmenu,        q41_many,         q41_more_open,    q41_more_read,   q41_tile_v,
    q41_tile_h,         q41_tile_skip,    q41_tile_windows, q41_cascade,     q41_minimize,
    q41_minimize_read,  q41_icon_click,   q41_icon_escape,  q41_icon_double, q41_frame_minimize,
    q41_frame_read,     q41_end,
};

static void q41_tick(void)
{
    if (q41_step < sizeof(q41_steps) / sizeof(q41_steps[0]) && q41_steps[q41_step]()) {
        q41_step++;
    }
}

/* ---- procedures and program ------------------------------------------------ */

static LRESULT CALLBACK q41_frame_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && q41_f == NULL) {
        probe_name_window(window, "f");
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_CREATE) {
        CLIENTCREATESTRUCT client;

        q41_window_menu = GetSubMenu(GetMenu(window), 1);
        client.hWindowMenu = q41_window_menu;
        client.idFirstChild = Q41_FIRST_CHILD;
        q41_cl = CreateWindowExA(0, "MDICLIENT", NULL,
                                 WS_CHILD | WS_CLIPCHILDREN | WS_VISIBLE | WS_VSCROLL |
                                     WS_HSCROLL,
                                 0, 0, 0, 0, window, (HMENU) 0xCAC, q41_instance, &client);
        probe_subclass(q41_cl, "cl");
        result = q41_cl != NULL ? 0 : -1;
    } else if (message == WM_TIMER && wparam == Q41_TIMER) {
        q41_tick();
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefFrameProcA(window, q41_cl, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q41_child_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && lparam != 0) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;
        int index;

        for (index = 0; index < 4 && create->lpszName != NULL; index++) {
            if (create->lpszName[0] == q41_names[index][0] && create->lpszName[1] == '\0') {
                probe_name_window(window, q41_names[index]);
            }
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

static void q41_register(const char *name, WNDPROC proc, HBRUSH background, LPCSTR menu)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = q41_instance;
    wc.hIcon = LoadIconA(q41_instance, "Q41I");
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = background;
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_begin(Q41_ID);
    probe_in_init(Q41_ID);
    q41_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();
    q41_register("W95T_Q41F", q41_frame_proc, (HBRUSH) (COLOR_APPWORKSPACE + 1), "Q41MENU");
    q41_register("W95T_Q41C", q41_child_proc, (HBRUSH) (COLOR_WINDOW + 1), NULL);

    probe_phase("create");
    q41_f = CreateWindowExA(0, "W95T_Q41F", "Q41", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 10, 10,
                            600, 400, NULL, NULL, q41_instance, NULL);
    probe_phase("show");
    ShowWindow(q41_f, SW_SHOW);
    UpdateWindow(q41_f);
    SetForegroundWindow(q41_f);
    probe_phase("settle");
    SetTimer(q41_f, Q41_TIMER, Q41_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        if (q41_cl != NULL && TranslateMDISysAccel(q41_cl, &message)) {
            continue;
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q41_f), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
