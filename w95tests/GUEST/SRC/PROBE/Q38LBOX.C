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
 * The list box's other modes: multiple and extended selection, several
 * columns, sorting, and a list that asks its parent about keys.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 620x340) holds five list boxes,
 * each subclassed so that everything it is sent is traced under its name:
 *   a  LBS_MULTIPLESEL, 8 items      e  LBS_EXTENDEDSEL, 10 items
 *   c  LBS_MULTICOLUMN, 20 items     s  LBS_SORT | LBS_WANTKEYBOARDINPUT
 *   n  LBS_NOINTEGRALHEIGHT, with a horizontal bar
 * All have LBS_NOTIFY and a border. Trace kinds: S, D, G and R as in every
 * probe; WM_TIMER and WM_SYSTIMER are never traced. The probe's own
 * questions are asked quietly; each step reports what its input did on "st"
 * lines (GETSEL of every item as a bit string, the count, GETSELITEMS, caret,
 * anchor, GETCURSEL and the top index).
 *
 * Steps, one a tick of 500 ms: clicks and keys on a, the selection calls on
 * a; clicks with Shift and Ctrl, keys, add mode and a drag on e; columns,
 * clicks and keys on c; the sorted order, finding and WM_VKEYTOITEM answers
 * on s; non-integral height, horizontal extent, ITEMFROMPOINT, top index and
 * item height on n; the selection's pixels.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q38_ID "Q38LBOX"
#define Q38_TIMER 1
#define Q38_TICK_MS 500

/* Newer than the VC++ 2.0 headers, or spelled here to be sure of them. */
#define Q38_LB_SELITEMRANGEEX 0x0183
#define Q38_LB_ITEMFROMPOINT 0x01A9
#define Q38_LB_INITSTORAGE 0x01A8
#define Q38_LB_SETCOUNT 0x01A7
#define Q38_LB_GETLISTBOXINFO 0x01B2

static const char *const q38_sorted_in[] = {
    "beta", "Alpha", "alpha", "_under", "10", "9", "Zeta", "\xE9" "clair",
    "a-b",  "ab",    "a b",   "\xE4" "x", "B", "b",
};

static HINSTANCE q38_instance;
static HWND q38_m;
static HWND q38_a;
static HWND q38_e;
static HWND q38_c;
static HWND q38_s;
static HWND q38_n;
static DWORD q38_step;
static DWORD q38_vk_round;

/* ---- helpers --------------------------------------------------------------- */

static HWND q38_list(LPCSTR name, DWORD style, int x, int y, int width, int height, int id)
{
    HWND list = CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY |
                                                      style,
                                x, y, width, height, q38_m, (HMENU) id, q38_instance, NULL);

    probe_subclass(list, name);
    return list;
}

static void q38_fill(HWND list, char letter, int count)
{
    char text[4];
    int index;

    for (index = 0; index < count; index++) {
        text[0] = letter;
        text[1] = (char) ('0' + index / 10);
        text[2] = (char) ('0' + index % 10);
        text[3] = '\0';
        probe_ask(list, LB_ADDSTRING, 0, (LPARAM) text);
    }
}

/* The screen point in the middle of an item, asked quietly. */
static void q38_item_point(HWND list, int item, POINT *point)
{
    RECT rect;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    probe_ask(list, LB_GETITEMRECT, (WPARAM) item, (LPARAM) &rect);
    point->x = (rect.left + rect.right) / 2;
    point->y = (rect.top + rect.bottom) / 2;
    ClientToScreen(list, point);
}

static void q38_click_item(HWND list, int item)
{
    POINT point;

    q38_item_point(list, item, &point);
    probe_in_click(point.x, point.y);
}

static void q38_state(const char *name, HWND list)
{
    char bits[25];
    char items[25];
    int selected[8];
    int count = (int) probe_ask(list, LB_GETCOUNT, 0, 0);
    int selcount = (int) probe_ask(list, LB_GETSELCOUNT, 0, 0);
    int got = (int) probe_ask(list, LB_GETSELITEMS, 8, (LPARAM) selected);
    int caret = (int) probe_ask(list, LB_GETCARETINDEX, 0, 0);
    int anchor = (int) probe_ask(list, LB_GETANCHORINDEX, 0, 0);
    int current = (int) probe_ask(list, LB_GETCURSEL, 0, 0);
    int top = (int) probe_ask(list, LB_GETTOPINDEX, 0, 0);
    int index;
    DWORD used = 0;

    for (index = 0; index < count && index < 24; index++) {
        int is = (int) probe_ask(list, LB_GETSEL, (WPARAM) index, 0);

        bits[index] = is > 0 ? '1' : (is == 0 ? '0' : 'x');
    }
    bits[index] = '\0';
    for (index = 0; index < got && index < 8 && used < 22; index++) {
        if (index != 0) {
            items[used++] = ',';
        }
        if (selected[index] >= 10) {
            items[used++] = (char) ('0' + selected[index] / 10);
        }
        items[used++] = (char) ('0' + selected[index] % 10);
    }
    items[used] = '\0';
    probe_start("st");
    probe_str("f", name);
    probe_str("sel", bits);
    probe_s32("cnt", selcount);
    probe_s32("got", got);
    probe_str("items", used != 0 ? items : "-");
    probe_end();
    probe_start("st2");
    probe_str("f", name);
    probe_s32("caret", caret);
    probe_s32("anchor", anchor);
    probe_s32("cur", current);
    probe_s32("top", top);
    probe_end();
}

static void q38_answer(const char *name, LRESULT result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", (long) result);
    probe_end();
}

/* ---- steps: a, LBS_MULTIPLESEL ------------------------------------------------ */

static int q38_a_click1(void)
{
    probe_phase("a_click1");
    q38_click_item(q38_a, 1);
    return 1;
}

static int q38_a_click3(void)
{
    q38_state("a", q38_a);
    probe_phase("a_click3");
    q38_click_item(q38_a, 3);
    return 1;
}

static int q38_a_click1b(void)
{
    q38_state("a", q38_a);
    probe_phase("a_click1b");
    q38_click_item(q38_a, 1);
    return 1;
}

static int q38_a_keys(void)
{
    q38_state("a", q38_a);
    probe_phase("a_keys");
    probe_in_key(VK_DOWN);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_SPACE);
    probe_in_key(VK_UP);
    probe_in_key(VK_SPACE);
    return 1;
}

static int q38_a_api(void)
{
    int few[2];

    q38_state("a", q38_a);
    probe_phase("a_api");
    q38_answer("setsel_all", SendMessageA(q38_a, LB_SETSEL, TRUE, -1));
    q38_state("a", q38_a);
    q38_answer("setsel_2", SendMessageA(q38_a, LB_SETSEL, FALSE, 2));
    q38_answer("range", SendMessageA(q38_a, LB_SELITEMRANGE, FALSE, MAKELPARAM(4, 6)));
    q38_state("a", q38_a);
    q38_answer("rangeex", SendMessageA(q38_a, Q38_LB_SELITEMRANGEEX, 7, 5));
    q38_state("a", q38_a);
    q38_answer("getitems2", SendMessageA(q38_a, LB_GETSELITEMS, 2, (LPARAM) few));
    q38_answer("setcursel", SendMessageA(q38_a, LB_SETCURSEL, 3, 0));
    q38_answer("setcaret", SendMessageA(q38_a, LB_SETCARETINDEX, 6, FALSE));
    q38_answer("setanchor", SendMessageA(q38_a, LB_SETANCHORINDEX, 2, 0));
    q38_answer("setsel_bad", SendMessageA(q38_a, LB_SETSEL, TRUE, 40));
    q38_state("a", q38_a);
    return 1;
}

/* ---- steps: e, LBS_EXTENDEDSEL ----------------------------------------------- */

static int q38_e_click2(void)
{
    probe_phase("e_click2");
    q38_click_item(q38_e, 2);
    return 1;
}

static int q38_e_shift5(void)
{
    POINT point;

    q38_state("e", q38_e);
    probe_phase("e_shift5");
    q38_item_point(q38_e, 5, &point);
    probe_in_key_down(VK_SHIFT);
    probe_in_click(point.x, point.y);
    probe_in_key_up(VK_SHIFT);
    return 1;
}

static int q38_e_ctrl7(void)
{
    POINT point;

    q38_state("e", q38_e);
    probe_phase("e_ctrl7");
    q38_item_point(q38_e, 7, &point);
    probe_in_key_down(VK_CONTROL);
    probe_in_click(point.x, point.y);
    probe_in_key_up(VK_CONTROL);
    return 1;
}

static int q38_e_ctrlshift9(void)
{
    POINT point;

    q38_state("e", q38_e);
    probe_phase("e_cshift9");
    q38_item_point(q38_e, 9, &point);
    probe_in_key_down(VK_CONTROL);
    probe_in_key_down(VK_SHIFT);
    probe_in_click(point.x, point.y);
    probe_in_key_up(VK_SHIFT);
    probe_in_key_up(VK_CONTROL);
    return 1;
}

static int q38_e_keys(void)
{
    q38_state("e", q38_e);
    probe_phase("e_keys");
    probe_in_key(VK_UP);
    probe_in_chord(VK_SHIFT, VK_UP);
    probe_in_chord(VK_SHIFT, VK_UP);
    return 1;
}

static int q38_e_ctrlkeys(void)
{
    q38_state("e", q38_e);
    probe_phase("e_ctrlkeys");
    probe_in_chord(VK_CONTROL, VK_DOWN);
    probe_in_chord(VK_CONTROL, VK_DOWN);
    probe_in_chord(VK_CONTROL, VK_SPACE);
    return 1;
}

static int q38_e_addmode(void)
{
    q38_state("e", q38_e);
    probe_phase("e_addmode");
    probe_in_chord(VK_SHIFT, VK_F8);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_SPACE);
    probe_in_chord(VK_SHIFT, VK_F8);
    return 1;
}

static int q38_e_press(void)
{
    POINT point;

    q38_state("e", q38_e);
    probe_phase("e_drag");
    q38_item_point(q38_e, 1, &point);
    probe_in_press(point.x, point.y, 3000);
    return 1;
}

static int q38_e_move(void)
{
    POINT point;

    q38_item_point(q38_e, 4, &point);
    probe_in_move(point.x, point.y);
    return 1;
}

static int q38_e_release(void)
{
    probe_in_release();
    return 1;
}

static int q38_e_home_end(void)
{
    q38_state("e", q38_e);
    probe_phase("e_homeend");
    probe_in_key(VK_HOME);
    probe_in_chord(VK_SHIFT, VK_END);
    return 1;
}

/* ---- steps: c, LBS_MULTICOLUMN ----------------------------------------------- */

static void q38_columns(const char *name)
{
    static const int items[5] = {0, 3, 4, 5, 19};
    static const char *const keys[5] = {"r0", "r3", "r4", "r5", "r19"};
    RECT rects[5];
    int index;
    int position = GetScrollPos(q38_c, SB_HORZ);
    int minimum = 0;
    int maximum = 0;

    GetScrollRange(q38_c, SB_HORZ, &minimum, &maximum);
    for (index = 0; index < 5; index++) {
        rects[index].left = rects[index].top = rects[index].right = rects[index].bottom = 0;
        probe_ask(q38_c, LB_GETITEMRECT, (WPARAM) items[index], (LPARAM) &rects[index]);
    }
    probe_start("cols");
    probe_str("f", name);
    for (index = 0; index < 5; index++) {
        probe_rect(keys[index], &rects[index]);
    }
    probe_end();
    probe_start("colbar");
    probe_str("f", name);
    probe_s32("pos", position);
    probe_s32("min", minimum);
    probe_s32("max", maximum);
    probe_end();
}

static int q38_c_rects(void)
{
    q38_state("e", q38_e);
    probe_phase("c_rects");
    q38_columns("before");
    q38_answer("colwidth", SendMessageA(q38_c, LB_SETCOLUMNWIDTH, 60, 0));
    q38_columns("w60");
    return 1;
}

static int q38_c_click(void)
{
    probe_phase("c_click");
    q38_click_item(q38_c, 5);
    return 1;
}

static int q38_c_keys(void)
{
    q38_state("c", q38_c);
    probe_phase("c_keys");
    probe_in_key(VK_RIGHT);
    probe_in_key(VK_RIGHT);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_END);
    return 1;
}

static int q38_c_after(void)
{
    q38_state("c", q38_c);
    q38_columns("after");
    probe_phase("c_left");
    probe_in_key(VK_LEFT);
    probe_in_key(VK_HOME);
    return 1;
}

/* ---- steps: s, LBS_SORT | LBS_WANTKEYBOARDINPUT --------------------------------- */

static int q38_s_order(void)
{
    char text[32];
    int count;
    int index;

    q38_state("c", q38_c);
    q38_columns("left");
    probe_phase("s_order");
    count = (int) probe_ask(q38_s, LB_GETCOUNT, 0, 0);
    for (index = 0; index < count; index++) {
        text[0] = '\0';
        probe_ask(q38_s, LB_GETTEXT, (WPARAM) index, (LPARAM) text);
        probe_start("sorted");
        probe_s32("i", index);
        probe_str("t", text);
        probe_end();
    }
    q38_answer("find_a", probe_ask(q38_s, LB_FINDSTRING, (WPARAM) -1, (LPARAM) "a"));
    q38_answer("find_A", probe_ask(q38_s, LB_FINDSTRING, (WPARAM) -1, (LPARAM) "A"));
    q38_answer("exact_ALPHA",
               probe_ask(q38_s, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "ALPHA"));
    q38_answer("find_1_from9", probe_ask(q38_s, LB_FINDSTRING, 9, (LPARAM) "1"));
    q38_answer("find_none", probe_ask(q38_s, LB_FINDSTRING, (WPARAM) -1, (LPARAM) "q"));
    q38_answer("insert", SendMessageA(q38_s, LB_INSERTSTRING, 1, (LPARAM) "zzz"));
    q38_answer("selstr", SendMessageA(q38_s, LB_SELECTSTRING, (WPARAM) -1, (LPARAM) "b"));
    q38_state("s", q38_s);
    return 1;
}

static int q38_s_focus(void)
{
    probe_phase("s_focus");
    SetFocus(q38_s);
    q38_vk_round = 0;
    probe_in_key(VK_DOWN);
    return 1;
}

static int q38_s_keys(void)
{
    q38_state("s", q38_s);
    probe_phase("s_keys");
    q38_vk_round = 1;
    probe_in_key(VK_DOWN);
    return 1;
}

static int q38_s_keys2(void)
{
    q38_state("s", q38_s);
    probe_phase("s_keys2");
    q38_vk_round = 2;
    probe_in_key(VK_END);
    return 1;
}

static int q38_s_letter(void)
{
    q38_state("s", q38_s);
    probe_phase("s_letter");
    q38_vk_round = 1;
    probe_in_key('Z');
    return 1;
}

/* ---- steps: n, LBS_NOINTEGRALHEIGHT -------------------------------------------- */

static int q38_n_geom(void)
{
    RECT window;
    RECT client;
    int minimum = 0;
    int maximum = 0;

    q38_state("s", q38_s);
    probe_phase("n_geom");
    GetWindowRect(q38_n, &window);
    GetClientRect(q38_n, &client);
    q38_answer("itemh", probe_ask(q38_n, LB_GETITEMHEIGHT, 0, 0));
    q38_answer("hext0", probe_ask(q38_n, LB_GETHORIZONTALEXTENT, 0, 0));
    SendMessageA(q38_n, LB_SETHORIZONTALEXTENT, 400, 0);
    q38_answer("hext", probe_ask(q38_n, LB_GETHORIZONTALEXTENT, 0, 0));
    GetScrollRange(q38_n, SB_HORZ, &minimum, &maximum);
    probe_start("ngeom");
    probe_point("win", window.right - window.left, window.bottom - window.top);
    probe_rect("client", &client);
    probe_s32("hmin", minimum);
    probe_s32("hmax", maximum);
    probe_end();
    q38_answer("ifp_top", probe_ask(q38_n, Q38_LB_ITEMFROMPOINT, 0, MAKELPARAM(10, 5)));
    q38_answer("ifp_low", probe_ask(q38_n, Q38_LB_ITEMFROMPOINT, 0, MAKELPARAM(10, 300)));
    q38_answer("ifp_mid", probe_ask(q38_n, Q38_LB_ITEMFROMPOINT, 0, MAKELPARAM(10, 40)));
    return 1;
}

static int q38_n_top(void)
{
    RECT rect;

    probe_phase("n_top");
    q38_answer("settop3", SendMessageA(q38_n, LB_SETTOPINDEX, 3, 0));
    q38_answer("gettop", probe_ask(q38_n, LB_GETTOPINDEX, 0, 0));
    q38_answer("settop99", SendMessageA(q38_n, LB_SETTOPINDEX, 99, 0));
    q38_answer("gettop2", probe_ask(q38_n, LB_GETTOPINDEX, 0, 0));
    q38_answer("setitemh", SendMessageA(q38_n, LB_SETITEMHEIGHT, 0, 20));
    q38_answer("itemh2", probe_ask(q38_n, LB_GETITEMHEIGHT, 0, 0));
    rect.left = rect.top = rect.right = rect.bottom = 0;
    probe_ask(q38_n, LB_GETITEMRECT, 4, (LPARAM) &rect);
    probe_start("nrect");
    probe_rect("r4", &rect);
    probe_end();
    return 1;
}

static int q38_n_misc(void)
{
    probe_phase("n_misc");
    q38_answer("initstorage", SendMessageA(q38_n, Q38_LB_INITSTORAGE, 10, 100));
    q38_answer("setcount", SendMessageA(q38_n, Q38_LB_SETCOUNT, 5, 0));
    q38_answer("setdata", SendMessageA(q38_n, LB_SETITEMDATA, 2, 0x1234));
    q38_answer("getdata", probe_ask(q38_n, LB_GETITEMDATA, 2, 0));
    q38_answer("getdata_bad", probe_ask(q38_n, LB_GETITEMDATA, 50, 0));
    q38_answer("textlen_bad", probe_ask(q38_n, LB_GETTEXTLEN, 50, 0));
    q38_answer("setcur", SendMessageA(q38_n, LB_SETCURSEL, 2, 0));
    q38_answer("delete", SendMessageA(q38_n, LB_DELETESTRING, 2, 0));
    q38_answer("cur_after", probe_ask(q38_n, LB_GETCURSEL, 0, 0));
    q38_answer("reset", SendMessageA(q38_n, LB_RESETCONTENT, 0, 0));
    q38_answer("count", probe_ask(q38_n, LB_GETCOUNT, 0, 0));
    return 1;
}

/* ---- steps: pixels, end ----------------------------------------------------- */

static int q38_pixels(void)
{
    probe_phase("pixels");
    SetFocus(q38_e);
    UpdateWindow(q38_m);
    probe_in_park();
    return 1;
}

static int q38_pixels2(void)
{
    RECT rect;

    GetClientRect(q38_a, &rect);
    probe_px_client("a_px", q38_a, 0, 0, rect.right, 50);
    GetClientRect(q38_e, &rect);
    probe_px_client("e_px", q38_e, 0, 0, rect.right, 50);
    return 1;
}

static int q38_end(void)
{
    probe_phase("end_m");
    probe_in_park();
    KillTimer(q38_m, Q38_TIMER);
    probe_env("end");
    DestroyWindow(q38_m);
    return 1;
}

typedef int (*Q38Step)(void);

static const Q38Step q38_steps[] = {
    q38_a_click1, q38_a_click3, q38_a_click1b, q38_a_keys,     q38_a_api,
    q38_e_click2, q38_e_shift5, q38_e_ctrl7,   q38_e_ctrlshift9, q38_e_keys,
    q38_e_ctrlkeys, q38_e_addmode, q38_e_press, q38_e_move,   q38_e_release,
    q38_e_home_end, q38_c_rects, q38_c_click,  q38_c_keys,     q38_c_after,
    q38_s_order,  q38_s_focus,  q38_s_keys,    q38_s_keys2,    q38_s_letter,
    q38_n_geom,   q38_n_top,    q38_n_misc,    q38_pixels,     q38_pixels2,
    q38_end,
};

static void q38_tick(void)
{
    if (q38_step < sizeof(q38_steps) / sizeof(q38_steps[0]) && q38_steps[q38_step]()) {
        q38_step++;
    }
}

/* ---- procedure and program ------------------------------------------------- */

static LRESULT q38_vkeytoitem(void)
{
    /* -2 says the parent did all; -1 lets the list act; an index moves it there. */
    if (q38_vk_round == 0) {
        return -2;
    }
    if (q38_vk_round == 1) {
        return -1;
    }
    return 3;
}

static LRESULT CALLBACK q38_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && q38_m == NULL) {
        probe_name_window(window, "m");
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q38_TIMER) {
        q38_tick();
        result = 0;
    } else if (message == WM_VKEYTOITEM || message == WM_CHARTOITEM) {
        result = q38_vkeytoitem();
    } else if (message == WM_DESTROY && window == q38_m) {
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
    DWORD index;

    probe_begin(Q38_ID);
    probe_in_init(Q38_ID);
    q38_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q38_proc;
    wc.hInstance = q38_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q38";
    RegisterClassA(&wc);

    probe_phase("create");
    q38_m = CreateWindowExA(0, "W95T_Q38", "Q38", WS_OVERLAPPEDWINDOW, 10, 10, 620, 340, NULL,
                            NULL, q38_instance, NULL);
    q38_a = q38_list("a", LBS_MULTIPLESEL | WS_VSCROLL, 10, 10, 120, 120, 1);
    q38_e = q38_list("e", LBS_EXTENDEDSEL | WS_VSCROLL, 140, 10, 120, 120, 2);
    q38_c = q38_list("c", LBS_MULTICOLUMN | WS_HSCROLL, 270, 10, 200, 100, 3);
    q38_s = q38_list("s", LBS_SORT | LBS_WANTKEYBOARDINPUT | WS_VSCROLL, 10, 140, 120, 100, 4);
    q38_n = q38_list("n", LBS_NOINTEGRALHEIGHT | WS_HSCROLL, 140, 140, 120, 97, 5);
    q38_fill(q38_a, 'a', 8);
    q38_fill(q38_e, 'e', 10);
    q38_fill(q38_c, 'c', 20);
    q38_fill(q38_n, 'n', 12);
    for (index = 0; index < sizeof(q38_sorted_in) / sizeof(q38_sorted_in[0]); index++) {
        LRESULT at = SendMessageA(q38_s, LB_ADDSTRING, 0, (LPARAM) q38_sorted_in[index]);

        probe_start("added");
        probe_str("t", q38_sorted_in[index]);
        probe_s32("at", (long) at);
        probe_end();
    }
    probe_phase("show");
    ShowWindow(q38_m, SW_SHOW);
    UpdateWindow(q38_m);
    SetForegroundWindow(q38_m);
    probe_phase("settle");
    SetTimer(q38_m, Q38_TIMER, Q38_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q38_m), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
