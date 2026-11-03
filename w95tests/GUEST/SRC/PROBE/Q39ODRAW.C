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
 * Owner draw, and the STATIC control's other kinds.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 620x360) owns:
 *   lf  a list box, LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 18-pixel items;
 *   lv  a list box, LBS_OWNERDRAWVARIABLE | LBS_SORT | LBS_WANTKEYBOARDINPUT,
 *       no strings: items are numbers, compared by WM_COMPAREITEM, 10, 20 or
 *       30 pixels high by their number;
 *   cf  a combo box, CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED, no strings, as
 *       CDPLAYER's are;
 *   p   a plain list box whose items carry data;
 *   bo  a BS_OWNERDRAW button; so an SS_OWNERDRAW static;
 * then fifteen statics, one of each kind. m answers WM_MEASUREITEM,
 * WM_DRAWITEM (a fill by state, and the focus rectangle), WM_COMPAREITEM and
 * WM_DELETEITEM, and the structures go on lines of their own (mi, mi2 as
 * filled in, di, ci, de). A popup menu and the menu bar get MF_OWNERDRAW
 * items too. Trace kinds: S, D, G and R as in every probe.
 *
 * Steps, one a tick of 500 ms: the lists and the combo filled; clicks, keys
 * and focus on lf; heights and WM_CHARTOITEM on lv; deleting from lf, lv and
 * p; the combo dropped, moved and closed; the button pressed, released and
 * double-clicked; the static redrawn; the popup and the menu bar; the
 * statics' sizes, images and ink.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q39_ID "Q39ODRAW"
#define Q39_TIMER 1
#define Q39_TICK_MS 500
#define Q39_LF 1
#define Q39_LV 2
#define Q39_CF 3
#define Q39_P 4
#define Q39_BO 5
#define Q39_SO 6
#define Q39_KINDS 15

typedef struct Q39Kind
{
    const char *name;
    DWORD style;
    const char *text;
} Q39Kind;

static const Q39Kind q39_kinds[Q39_KINDS] = {
    {"icon", SS_ICON, "Q39I"},
    {"bitmap", SS_BITMAP, "Q39B"},
    {"bmpctr", SS_BITMAP | SS_CENTERIMAGE, "Q39B"},
    {"blkrect", SS_BLACKRECT, ""},
    {"grayrect", SS_GRAYRECT, ""},
    {"whtrect", SS_WHITERECT, ""},
    {"blkframe", SS_BLACKFRAME, ""},
    {"grayfrm", SS_GRAYFRAME, ""},
    {"whtframe", SS_WHITEFRAME, ""},
    {"etchh", SS_ETCHEDHORZ, ""},
    {"etchv", SS_ETCHEDVERT, ""},
    {"etchf", SS_ETCHEDFRAME, ""},
    {"simple", SS_SIMPLE, "Simple"},
    {"nowrap", SS_LEFTNOWORDWRAP, "No wrap of a long line"},
    {"sunken", SS_SUNKEN | SS_LEFT, "Sunken"},
};

static HINSTANCE q39_instance;
static HWND q39_m;
static HWND q39_lf;
static HWND q39_lv;
static HWND q39_cf;
static HWND q39_p;
static HWND q39_bo;
static HWND q39_so;
static HWND q39_statics[Q39_KINDS];
static DWORD q39_step;
static DWORD q39_char_round;

/* ---- helpers --------------------------------------------------------------- */

static HWND q39_child(LPCSTR class_name, LPCSTR text, DWORD style, int x, int y, int width,
                      int height, int id, LPCSTR name)
{
    HWND child = CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, width,
                                 height, q39_m, (HMENU) id, q39_instance, NULL);

    if (name != NULL) {
        probe_name_window(child, name);
    }
    return child;
}

static void q39_answer(const char *name, LRESULT result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", (long) result);
    probe_end();
}

static void q39_click_item(HWND list, int item)
{
    RECT rect;
    POINT point;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    probe_ask(list, LB_GETITEMRECT, (WPARAM) item, (LPARAM) &rect);
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2;
    ClientToScreen(list, &point);
    probe_in_click(point.x, point.y);
}

static void q39_center(HWND window, POINT *point)
{
    RECT rect;

    GetWindowRect(window, &rect);
    point->x = (rect.left + rect.right) / 2;
    point->y = (rect.top + rect.bottom) / 2;
}

static void q39_list_state(const char *name, HWND list)
{
    probe_start("st");
    probe_str("f", name);
    probe_s32("cur", (long) probe_ask(list, LB_GETCURSEL, 0, 0));
    probe_s32("caret", (long) probe_ask(list, LB_GETCARETINDEX, 0, 0));
    probe_s32("count", (long) probe_ask(list, LB_GETCOUNT, 0, 0));
    probe_end();
}

/* ---- owner-draw answers ------------------------------------------------------ */

static void q39_measure(MEASUREITEMSTRUCT *item)
{
    if (item->CtlType == ODT_MENU) {
        item->itemWidth = 60 + 10 * (item->itemID % 3);
        item->itemHeight = 20;
    } else if (item->CtlID == Q39_LV) {
        item->itemHeight = 10 + 10 * (UINT) (item->itemData % 3);
    } else if (item->CtlID == Q39_CF) {
        item->itemHeight = item->itemID == (UINT) -1 ? 20 : 15;
    } else {
        item->itemHeight = 18;
    }
}

static void q39_draw(const DRAWITEMSTRUCT *item)
{
    HBRUSH brush;
    RECT rect = item->rcItem;

    brush = CreateSolidBrush((item->itemState & ODS_SELECTED) ? RGB(0, 0, 128)
                                                              : RGB(255, 255, 255));
    FillRect(item->hDC, &rect, brush);
    DeleteObject(brush);
    if (item->CtlType != ODT_MENU && (int) item->itemID >= 0) {
        RECT mark;

        mark.left = rect.left + 2;
        mark.top = rect.top + 2;
        mark.right = rect.left + 2 + (int) (item->itemData % 8) * 2 + 2;
        mark.bottom = rect.top + 6;
        FillRect(item->hDC, &mark, (HBRUSH) GetStockObject(GRAY_BRUSH));
    }
    if (item->itemState & ODS_FOCUS) {
        DrawFocusRect(item->hDC, &rect);
    }
}

/* ---- steps ------------------------------------------------------------------- */

static int q39_lf_fill(void)
{
    static const char *const texts[6] = {"one", "two", "three", "four", "five", "six"};
    int index;

    probe_phase("lf_fill");
    for (index = 0; index < 6; index++) {
        q39_answer("lf_add", SendMessageA(q39_lf, LB_ADDSTRING, 0, (LPARAM) texts[index]));
    }
    return 1;
}

static int q39_lv_fill(void)
{
    static const int data[6] = {5, 2, 4, 0, 3, 1};
    int index;

    probe_phase("lv_fill");
    for (index = 0; index < 6; index++) {
        q39_answer("lv_add", SendMessageA(q39_lv, LB_ADDSTRING, 0, (LPARAM) data[index]));
    }
    return 1;
}

static int q39_p_fill(void)
{
    probe_phase("p_fill");
    q39_answer("p_add", SendMessageA(q39_p, LB_ADDSTRING, 0, (LPARAM) "data"));
    q39_answer("p_add", SendMessageA(q39_p, LB_ADDSTRING, 0, (LPARAM) "nodata"));
    q39_answer("p_set", SendMessageA(q39_p, LB_SETITEMDATA, 0, 0x55));
    return 1;
}

static int q39_cf_fill(void)
{
    int index;

    probe_phase("cf_fill");
    for (index = 1; index <= 4; index++) {
        q39_answer("cf_add", SendMessageA(q39_cf, CB_ADDSTRING, 0, (LPARAM) index));
    }
    q39_answer("cf_sel", SendMessageA(q39_cf, CB_SETCURSEL, 1, 0));
    q39_answer("cf_ih_f", probe_ask(q39_cf, CB_GETITEMHEIGHT, (WPARAM) -1, 0));
    q39_answer("cf_ih_i", probe_ask(q39_cf, CB_GETITEMHEIGHT, 0, 0));
    return 1;
}

static int q39_paint(void)
{
    probe_phase("paint");
    UpdateWindow(q39_m);
    return 1;
}

static int q39_lf_click(void)
{
    probe_phase("lf_click2");
    q39_click_item(q39_lf, 2);
    return 1;
}

static int q39_lf_keys(void)
{
    q39_list_state("lf", q39_lf);
    probe_phase("lf_keys");
    probe_in_key(VK_DOWN);
    probe_in_key(VK_DOWN);
    return 1;
}

static int q39_lf_blur(void)
{
    q39_list_state("lf", q39_lf);
    probe_phase("lf_blur");
    SetFocus(q39_m);
    return 1;
}

static int q39_lv_click(void)
{
    int index;

    probe_phase("lv_click");
    for (index = 0; index < 6; index++) {
        q39_answer("lv_ih", probe_ask(q39_lv, LB_GETITEMHEIGHT, (WPARAM) index, 0));
        q39_answer("lv_data", probe_ask(q39_lv, LB_GETITEMDATA, (WPARAM) index, 0));
    }
    q39_click_item(q39_lv, 1);
    return 1;
}

static int q39_lv_char(void)
{
    q39_list_state("lv", q39_lv);
    probe_phase("lv_char");
    q39_char_round = 0;
    probe_in_key('C');
    return 1;
}

static int q39_lv_char2(void)
{
    q39_list_state("lv", q39_lv);
    probe_phase("lv_char2");
    q39_char_round = 1;
    probe_in_key('X');
    return 1;
}

static int q39_delete(void)
{
    q39_list_state("lv", q39_lv);
    probe_phase("delete");
    q39_answer("lf_del", SendMessageA(q39_lf, LB_DELETESTRING, 1, 0));
    q39_answer("lv_reset", SendMessageA(q39_lv, LB_RESETCONTENT, 0, 0));
    q39_answer("p_del0", SendMessageA(q39_p, LB_DELETESTRING, 0, 0));
    q39_answer("p_del1", SendMessageA(q39_p, LB_DELETESTRING, 0, 0));
    return 1;
}

static int q39_cf_drop(void)
{
    RECT rect;

    probe_phase("cf_drop");
    GetWindowRect(q39_cf, &rect);
    probe_in_click(rect.right - 8, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q39_cf_down(void)
{
    probe_phase("cf_down");
    probe_in_key(VK_DOWN);
    return 1;
}

static int q39_cf_enter(void)
{
    probe_phase("cf_enter");
    probe_in_key(VK_RETURN);
    return 1;
}

static int q39_bo_press(void)
{
    POINT point;

    q39_answer("cf_cur", probe_ask(q39_cf, CB_GETCURSEL, 0, 0));
    probe_phase("bo_press");
    q39_center(q39_bo, &point);
    probe_in_press(point.x, point.y, 3000);
    return 1;
}

static int q39_bo_release(void)
{
    probe_phase("bo_release");
    probe_in_release();
    return 1;
}

static int q39_bo_double(void)
{
    POINT point;

    probe_phase("bo_dbl");
    q39_center(q39_bo, &point);
    probe_in_dblclick(point.x, point.y);
    return 1;
}

static int q39_so_redraw(void)
{
    probe_phase("so_redraw");
    SetWindowTextA(q39_so, "redrawn");
    InvalidateRect(q39_so, NULL, TRUE);
    UpdateWindow(q39_so);
    return 1;
}

static int q39_menu_popup(void)
{
    HMENU popup = CreatePopupMenu();
    UINT index;
    BOOL chosen;

    probe_phase("menu_popup");
    for (index = 0; index < 3; index++) {
        AppendMenuA(popup, MF_OWNERDRAW, 300 + index, (LPCSTR) (10 + index));
    }
    probe_in_watch(3000);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_RETURN);
    chosen = TrackPopupMenuEx(popup, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, 200, 200,
                              q39_m, NULL);
    probe_in_watch_off();
    q39_answer("chosen", (LRESULT) chosen);
    DestroyMenu(popup);
    return 1;
}

static int q39_menu_bar(void)
{
    HMENU bar = CreateMenu();

    probe_phase("menu_bar");
    AppendMenuA(bar, MF_STRING, 400, "&Plain");
    AppendMenuA(bar, MF_OWNERDRAW, 401, (LPCSTR) 20);
    SetMenu(q39_m, bar);
    DrawMenuBar(q39_m);
    UpdateWindow(q39_m);
    return 1;
}

static int q39_kinds_make(void)
{
    int index;

    probe_phase("kinds");
    for (index = 0; index < Q39_KINDS; index++) {
        q39_statics[index] = q39_child("Static", q39_kinds[index].text, q39_kinds[index].style,
                                       320 + (index % 5) * 56, 120 + (index / 5) * 44, 50, 30,
                                       100 + index, NULL);
    }
    UpdateWindow(q39_m);
    probe_in_park();
    return 1;
}

static int q39_kinds_read(void)
{
    int index;
    HDC screen = GetDC(NULL);

    probe_phase("kinds_read");
    for (index = 0; index < Q39_KINDS; index++) {
        RECT rect;
        LRESULT icon = probe_ask(q39_statics[index], STM_GETICON, 0, 0);
        LRESULT image = probe_ask(q39_statics[index], STM_GETIMAGE, IMAGE_BITMAP, 0);

        GetWindowRect(q39_statics[index], &rect);
        probe_start("kind");
        probe_str("f", q39_kinds[index].name);
        probe_point("size", rect.right - rect.left, rect.bottom - rect.top);
        probe_hex("style", (DWORD) GetWindowLongA(q39_statics[index], GWL_STYLE));
        probe_set("icon", (const void *) icon);
        probe_set("image", (const void *) image);
        probe_end();
        probe_px_ink(q39_kinds[index].name, screen, &rect, GetSysColor(COLOR_BTNFACE));
    }
    ReleaseDC(NULL, screen);
    probe_px_window("etchf", q39_statics[11]);
    probe_px_window("blkframe", q39_statics[6]);
    return 1;
}

static int q39_end(void)
{
    probe_phase("end_m");
    probe_in_park();
    KillTimer(q39_m, Q39_TIMER);
    probe_env("end");
    DestroyWindow(q39_m);
    return 1;
}

typedef int (*Q39Step)(void);

static const Q39Step q39_steps[] = {
    q39_lf_fill,    q39_lv_fill,   q39_p_fill,     q39_cf_fill,   q39_paint,
    q39_lf_click,   q39_lf_keys,   q39_lf_blur,    q39_lv_click,  q39_lv_char,
    q39_lv_char2,   q39_delete,    q39_cf_drop,    q39_cf_down,   q39_cf_enter,
    q39_bo_press,   q39_bo_release, q39_bo_double, q39_so_redraw, q39_menu_popup,
    q39_menu_bar,   q39_kinds_make, q39_kinds_read, q39_end,
};

static void q39_tick(void)
{
    if (q39_step < sizeof(q39_steps) / sizeof(q39_steps[0]) && q39_steps[q39_step]()) {
        q39_step++;
    }
}

/* ---- procedure and program ------------------------------------------------- */

static LRESULT CALLBACK q39_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result = 0;

    if (message == WM_NCCREATE && q39_m == NULL) {
        probe_name_window(window, "m");
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    switch (message) {
        case WM_TIMER:
            if (wparam == Q39_TIMER) {
                q39_tick();
            }
            break;

        case WM_MEASUREITEM:
            q39_measure((MEASUREITEMSTRUCT *) lparam);
            result = TRUE;
            break;

        case WM_DRAWITEM:
            q39_draw((const DRAWITEMSTRUCT *) lparam);
            result = TRUE;
            break;

        case WM_COMPAREITEM: {
            const COMPAREITEMSTRUCT *item = (const COMPAREITEMSTRUCT *) lparam;

            result = item->itemData1 < item->itemData2 ? -1
                                                       : (item->itemData1 > item->itemData2 ? 1
                                                                                            : 0);
            break;
        }

        case WM_DELETEITEM:
            result = TRUE;
            break;

        case WM_CHARTOITEM:
        case WM_VKEYTOITEM:
            result = q39_char_round == 0 ? -1 : 2;
            break;

        case WM_DESTROY:
            if (window == q39_m) {
                PostQuitMessage(0);
            }
            break;

        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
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

    probe_begin(Q39_ID);
    probe_in_init(Q39_ID);
    q39_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q39_proc;
    wc.hInstance = q39_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q39";
    RegisterClassA(&wc);

    probe_phase("create");
    q39_m = CreateWindowExA(0, "W95T_Q39", "Q39", WS_OVERLAPPEDWINDOW, 10, 10, 620, 360, NULL,
                            NULL, q39_instance, NULL);
    q39_lf = q39_child("ListBox", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
                                           LBS_HASSTRINGS,
                       10, 10, 120, 100, Q39_LF, "lf");
    q39_lv = q39_child("ListBox", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWVARIABLE |
                                           LBS_SORT | LBS_WANTKEYBOARDINPUT,
                       140, 10, 120, 120, Q39_LV, "lv");
    q39_cf = q39_child("ComboBox", "", WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED, 270, 10,
                       120, 120, Q39_CF, "cf");
    q39_p = q39_child("ListBox", "", WS_BORDER | LBS_NOTIFY, 10, 140, 120, 60, Q39_P, "p");
    q39_bo = q39_child("Button", "Owner", BS_OWNERDRAW, 140, 140, 80, 30, Q39_BO, "bo");
    q39_so = q39_child("Static", "static", SS_OWNERDRAW, 140, 180, 80, 30, Q39_SO, "so");
    probe_phase("show");
    ShowWindow(q39_m, SW_SHOW);
    UpdateWindow(q39_m);
    SetForegroundWindow(q39_m);
    probe_phase("settle");
    SetTimer(q39_m, Q39_TIMER, Q39_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q39_m), "closed");
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
