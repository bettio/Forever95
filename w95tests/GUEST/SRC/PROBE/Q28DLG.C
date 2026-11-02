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
 * Dialogs with procedures of their own, and the list box, as the
 * Calculator's Statistics box meets them.
 *
 * Window m is a WS_OVERLAPPEDWINDOW at 40,40 300x200 that owns the step
 * timer. Dialog a (Q28DLG.RC's Q28A) is made modeless with no parent, as the
 * Calculator makes its Statistics box, and the message loop hands it
 * IsDialogMessageA first. Dialog b (Q28B) is modal, owned by m, and has a
 * class of the probe's own whose procedure traces and calls DefDlgProcA.
 *
 * Trace kinds: S, D, G and R as in every probe; X for a dialog procedure
 * (DLGPROC) call, whose R line is the BOOL it returned. The caret's
 * WM_SYSTIMER is never traced: its count is the clock's.
 *
 * Phases:
 *   - modeless: CreateDialogParamA with an init value, then ShowWindow, as
 *     the Calculator does; focus, class name, DWL_DLGPROC/DWL_USER;
 *   - results: what SendMessageA answers when the procedure sets
 *     DWL_MSGRESULT and returns TRUE, returns TRUE alone, returns FALSE;
 *     DM_GETDEFID;
 *   - list_api: every LB_ message the Calculator sends and their neighbours,
 *     with bad indexes;
 *   - list_fill: twelve items, the bar, a selection out of view;
 *   - list_click, list_dbl, list_arrow: a click, Down, a double-click, End,
 *     a click on the bar's lower arrow;
 *   - dlg_keys: Tab, Tab, Enter, Esc; set_defid: DM_SETDEFID, Enter;
 *   - items: Get/SetDlgItemInt, IsDlgButtonChecked, GetNextDlgTabItem;
 *   - close: WM_CLOSE left to DefDlgProcA;
 *   - modal_ok: DialogBoxParamA, a digit and Enter, EndDialog from IDOK;
 *   - modal_init: EndDialog from WM_INITDIALOG;
 *   - modal_close: focus set in WM_INITDIALOG, which answers FALSE; Alt+F4.
 * The list box is read as pixels in strips 72 columns wide, with Q20MENU's
 * letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Text is drawn in the reference machine's font, so those rows only describe
 * that machine; the highlight, the focus rectangle and the bar do not.
 */

#include "PROBE.H"

#define Q28_SCREEN_W 640
#define Q28_SCREEN_H 480
#define Q28_TICK_MS 600
#define Q28_WATCHDOG_MS 4000
#define Q28_TIMER 1
#define Q28_WATCHDOG 2

/* Spelled here: newer than the VC++ 2.0 headers, or to be sure of them. */
#define Q28_WM_SYSTIMER 0x0118
#define Q28_BST_CHECKED 1

#define Q28_SCAN_TAB 0x0F
#define Q28_SCAN_RETURN 0x1C
#define Q28_SCAN_ESCAPE 0x01
#define Q28_SCAN_ALT 0x38
#define Q28_SCAN_F4 0x3E
#define Q28_SCAN_DOWN 0x50
#define Q28_SCAN_END 0x4F
#define Q28_SCAN_5 0x06

#define Q28_ID_LIST 407
#define Q28_ID_STATIC 408
#define Q28_ID_LOAD 410
#define Q28_ID_RET 411
#define Q28_ID_EDIT 412
#define Q28_ID_MARK 413
#define Q28_ID_MODAL_EDIT 300

/* Private messages the results phase sends to a. */
#define Q28_SET_RESULT (WM_USER + 5)
#define Q28_TRUE_ALONE (WM_USER + 6)
#define Q28_FALSE (WM_USER + 7)

/* How b's procedure behaves this time. */
#define Q28_MODAL_OK 1
#define Q28_MODAL_INIT 2
#define Q28_MODAL_CLOSE 3

#define Q28_STRIP 72
#define Q28_FIELD 24
#define Q28_LIST_ROWS 84

static HINSTANCE q28_instance;
static HWND q28_m;
static HWND q28_a;
static HWND q28_list;
static HWND q28_b;
static int q28_step;
static int q28_dispatching;
static int q28_timer_on;
static int q28_watchdog_on;
static int q28_in_tick;
static int q28_close_default;
static int q28_modal_mode;
static int q28_idles;

static DWORD q28_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q28_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q28_absolute(x, Q28_SCREEN_W),
                q28_absolute(y, Q28_SCREEN_H), 0, 0);
}

static void q28_left_click(long x, long y)
{
    q28_move(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q28_park_pointer(void)
{
    q28_move(Q28_SCREEN_W - 1, Q28_SCREEN_H - 1);
}

static void q28_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q28_arm(void)
{
    if (!q28_timer_on && !q28_in_tick) {
        SetTimer(q28_m, Q28_TIMER, Q28_TICK_MS, NULL);
        q28_timer_on = 1;
    }
}

static void q28_disarm(void)
{
    if (q28_timer_on) {
        KillTimer(q28_m, Q28_TIMER);
        q28_timer_on = 0;
    }
}

static void q28_watch(int on)
{
    if (on && !q28_watchdog_on) {
        SetTimer(q28_m, Q28_WATCHDOG, Q28_WATCHDOG_MS, NULL);
        q28_watchdog_on = 1;
    } else if (!on && q28_watchdog_on) {
        KillTimer(q28_m, Q28_WATCHDOG);
        q28_watchdog_on = 0;
    }
}

typedef struct Q28Colour
{
    COLORREF colour;
    char code;
} Q28Colour;

static const Q28Colour q28_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q28_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q28_colours) / sizeof(q28_colours[0]); index++) {
        if (q28_colours[index].colour == colour) {
            return q28_colours[index].code;
        }
    }
    return '?';
}

/* @p rows rows of the screen, 72 columns wide, from @p left, @p top. */
static void q28_strip(const char *name, long left, long top, long rows)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q28_FIELD + 1];
    HDC dc = GetDC(NULL);
    long y;
    long start;
    long index;

    for (y = 0; y < rows; y++) {
        COLORREF unknown = 0;
        int has_unknown = 0;

        probe_start("px");
        probe_str("f", name);
        probe_s32("y", y);
        for (start = 0; start < Q28_STRIP; start += Q28_FIELD) {
            for (index = 0; index < Q28_FIELD; index++) {
                COLORREF colour = GetPixel(dc, left + start + index, top + y);

                field[index] = q28_colour_char(colour);
                if (field[index] == '?' && !has_unknown) {
                    unknown = colour;
                    has_unknown = 1;
                }
            }
            field[index] = '\0';
            probe_str(keys[start / Q28_FIELD], field);
        }
        probe_end();
        if (has_unknown) {
            probe_start("pxq");
            probe_str("f", name);
            probe_s32("y", y);
            probe_hex("c", (DWORD) unknown);
            probe_end();
        }
    }
    ReleaseDC(NULL, dc);
}

/* The list box's left end (text, highlight) and right end (the bar). */
static void q28_strip_list(const char *name)
{
    char right[16];
    DWORD at;
    RECT rect;

    GetWindowRect(q28_list, &rect);
    q28_strip(name, rect.left, rect.top, Q28_LIST_ROWS);
    for (at = 0; name[at] != '\0' && at < sizeof(right) - 3; at++) {
        right[at] = name[at];
    }
    right[at] = '_';
    right[at + 1] = 'r';
    right[at + 2] = '\0';
    q28_strip(right, rect.right - Q28_STRIP, rect.top, Q28_LIST_ROWS);
}

/* Who has the focus, the activation, and whether m takes input. */
static void q28_state(const char *name)
{
    probe_start("state");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_u32("m_enabled", (DWORD) IsWindowEnabled(q28_m));
    probe_end();
}

/* One message sent to the list box, with its answer. */
static LRESULT q28_lb(const char *name, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = SendMessageA(q28_list, message, wparam, lparam);

    probe_start("lb");
    probe_str("f", name);
    probe_hex("w", (DWORD) wparam);
    probe_s32("r", (long) answer);
    probe_end();
    return answer;
}

/* The text of item @p index, and its length as the list box tells it. */
static void q28_lb_text(long index)
{
    char text[32];
    LRESULT length = SendMessageA(q28_list, LB_GETTEXTLEN, (WPARAM) index, 0);
    LRESULT copied;

    probe_zero(text, sizeof(text));
    copied = length >= 0 && length < (LRESULT) sizeof(text)
                 ? SendMessageA(q28_list, LB_GETTEXT, (WPARAM) index, (LPARAM) text)
                 : -9;
    probe_start("lbtext");
    probe_s32("i", index);
    probe_s32("len", (long) length);
    probe_s32("r", (long) copied);
    probe_str("s", text);
    probe_end();
}

static void q28_lb_view(const char *name)
{
    LRESULT selection = SendMessageA(q28_list, LB_GETCURSEL, 0, 0);
    LRESULT top = SendMessageA(q28_list, LB_GETTOPINDEX, 0, 0);
    LRESULT count = SendMessageA(q28_list, LB_GETCOUNT, 0, 0);
    int minimum = -1;
    int maximum = -1;
    int position = GetScrollPos(q28_list, SB_VERT);

    GetScrollRange(q28_list, SB_VERT, &minimum, &maximum);
    probe_start("lbview");
    probe_str("f", name);
    probe_s32("sel", (long) selection);
    probe_s32("top", (long) top);
    probe_s32("count", (long) count);
    probe_s32("min", (long) minimum);
    probe_s32("max", (long) maximum);
    probe_s32("pos", (long) position);
    probe_end();
}

/* A point in item @p index of the list box, on the screen. */
static POINT q28_item_point(long index)
{
    RECT item;
    POINT point;

    probe_zero(&item, sizeof(item));
    SendMessageA(q28_list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) &item);
    point.x = item.left + 20;
    point.y = (item.top + item.bottom) / 2;
    ClientToScreen(q28_list, &point);
    return point;
}

static void q28_item_int(const char *name, BOOL is_signed)
{
    char text[24];
    BOOL translated = 7;
    UINT value = GetDlgItemInt(q28_a, Q28_ID_EDIT, &translated, is_signed);

    probe_zero(text, sizeof(text));
    GetDlgItemTextA(q28_a, Q28_ID_EDIT, text, sizeof(text) - 1);
    probe_start("int");
    probe_str("f", name);
    probe_str("s", text);
    probe_u32("signed", (DWORD) is_signed);
    probe_hex("r", (DWORD) value);
    probe_u32("ok", (DWORD) translated);
    probe_end();
}

static void q28_item_int_of(const char *name, const char *text, BOOL is_signed)
{
    SetDlgItemTextA(q28_a, Q28_ID_EDIT, text);
    q28_item_int(name, is_signed);
}

static void q28_send_a(const char *name, UINT message, WPARAM wparam)
{
    LRESULT answer = SendMessageA(q28_a, message, wparam, 0);
    LONG stored = GetWindowLongA(q28_a, DWL_MSGRESULT);

    probe_start("send");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("dwl", (DWORD) stored);
    probe_end();
}

static void q28_add_items(void)
{
    char text[8];
    int index;

    text[0] = 'i';
    text[1] = 't';
    text[2] = 'e';
    text[3] = 'm';
    text[4] = ' ';
    text[7] = '\0';
    for (index = 0; index < 12; index++) {
        text[5] = (char) ('0' + index / 10);
        text[6] = (char) ('0' + index % 10);
        SendMessageA(q28_list, LB_ADDSTRING, 0, (LPARAM) text);
    }
}

static BOOL CALLBACK q28_modal_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q28_modal(const char *name, int mode)
{
    int answer;

    probe_phase(name);
    q28_modal_mode = mode;
    q28_idles = 0;
    q28_watch(1);
    answer = DialogBoxParamA(q28_instance, "Q28B", q28_m, (DLGPROC) q28_modal_proc,
                             (LPARAM) (0x5670 + mode));
    q28_watch(0);
    probe_start("modal");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    probe_u32("b_alive", (DWORD) IsWindow(q28_b));
    probe_end();
    q28_state(name);
}

static BOOL CALLBACK q28_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q28_tick(void)
{
    POINT point;
    RECT rect;
    char name[16];
    HWND made;
    HWND next;
    LONG old;
    LONG value;
    UINT checked;

    q28_disarm();
    q28_step++;
    switch (q28_step) {
        case 1:
            probe_phase("modeless");
            made = CreateDialogParamA(q28_instance, "Q28A", NULL, (DLGPROC) q28_dialog_proc,
                                      (LPARAM) 0x1234);
            probe_start("made");
            probe_window("r", made);
            probe_u32("visible", (DWORD) IsWindowVisible(made));
            probe_end();
            q28_state("made");
            ShowWindow(made, SW_SHOWNORMAL);
            q28_state("shown");
            probe_zero(name, sizeof(name));
            GetClassNameA(made, name, sizeof(name) - 1);
            value = GetWindowLongA(made, DWL_DLGPROC);
            probe_start("class");
            probe_str("name", name);
            probe_u32("proc_is_dlgproc", (DWORD) (value == (LONG) q28_dialog_proc));
            probe_set("proc", (const void *) value);
            probe_u32("wndproc_is_dlgproc",
                      (DWORD) (GetWindowLongA(made, GWL_WNDPROC) == (LONG) q28_dialog_proc));
            probe_end();
            old = SetWindowLongA(made, DWL_USER, 0x4321);
            value = GetWindowLongA(made, DWL_USER);
            probe_start("user");
            probe_hex("old", (DWORD) old);
            probe_hex("now", (DWORD) value);
            probe_hex("result", (DWORD) GetWindowLongA(made, DWL_MSGRESULT));
            probe_end();
            return;
        case 2:
            probe_phase("results");
            q28_send_a("set", Q28_SET_RESULT, 0);
            q28_send_a("true", Q28_TRUE_ALONE, 0);
            q28_send_a("false", Q28_FALSE, 0);
            q28_send_a("getdefid", DM_GETDEFID, 0);
            return;
        case 3:
            probe_phase("list_api");
            q28_lb("count0", LB_GETCOUNT, 0, 0);
            q28_lb("cursel0", LB_GETCURSEL, 0, 0);
            q28_lb("add_beta", LB_ADDSTRING, 0, (LPARAM) "beta");
            q28_lb("add_alpha", LB_ADDSTRING, 0, (LPARAM) "alpha");
            q28_lb("add_gamma", LB_ADDSTRING, 0, (LPARAM) "gamma");
            q28_lb("ins_delta", LB_INSERTSTRING, 1, (LPARAM) "delta");
            q28_lb("ins_tail", LB_INSERTSTRING, (WPARAM) -1, (LPARAM) "tail");
            q28_lb("ins_far", LB_INSERTSTRING, 40, (LPARAM) "far");
            q28_lb("count", LB_GETCOUNT, 0, 0);
            q28_lb_text(0);
            q28_lb_text(1);
            q28_lb_text(4);
            q28_lb_text(9);
            q28_lb("setcur2", LB_SETCURSEL, 2, 0);
            q28_lb("cursel2", LB_GETCURSEL, 0, 0);
            q28_lb("setcur99", LB_SETCURSEL, 99, 0);
            q28_lb("cursel99", LB_GETCURSEL, 0, 0);
            q28_lb("setcur3", LB_SETCURSEL, 3, 0);
            q28_lb("setcur_none", LB_SETCURSEL, (WPARAM) -1, 0);
            q28_lb("cursel_none", LB_GETCURSEL, 0, 0);
            q28_lb("find_ga", LB_FINDSTRING, (WPARAM) -1, (LPARAM) "ga");
            q28_lb("find_A", LB_FINDSTRING, (WPARAM) -1, (LPARAM) "A");
            q28_lb("find_after", LB_FINDSTRING, 1, (LPARAM) "a");
            q28_lb("find_none", LB_FINDSTRING, (WPARAM) -1, (LPARAM) "zz");
            q28_lb("exact_GAMMA", LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "GAMMA");
            q28_lb("exact_gam", LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "gam");
            q28_lb("setdata", LB_SETITEMDATA, 1, 0x00C0FFEE);
            q28_lb("getdata", LB_GETITEMDATA, 1, 0);
            q28_lb("getdata0", LB_GETITEMDATA, 0, 0);
            q28_lb("getdata99", LB_GETITEMDATA, 99, 0);
            q28_lb("height", LB_GETITEMHEIGHT, 0, 0);
            q28_lb("setcur1", LB_SETCURSEL, 1, 0);
            q28_lb("del0", LB_DELETESTRING, 0, 0);
            q28_lb("cursel_del0", LB_GETCURSEL, 0, 0);
            q28_lb("del_sel", LB_DELETESTRING, 0, 0);
            q28_lb("cursel_delsel", LB_GETCURSEL, 0, 0);
            q28_lb("del99", LB_DELETESTRING, 99, 0);
            q28_lb_text(0);
            q28_lb("top", LB_GETTOPINDEX, 0, 0);
            q28_lb("reset", LB_RESETCONTENT, 0, 0);
            q28_lb("count_reset", LB_GETCOUNT, 0, 0);
            q28_lb("cursel_reset", LB_GETCURSEL, 0, 0);
            q28_lb_view("empty");
            return;
        case 4:
            probe_phase("list_fill");
            q28_add_items();
            q28_lb_view("filled");
            q28_lb("setcur11", LB_SETCURSEL, 11, 0);
            q28_lb_view("cur11");
            q28_lb("settop0", LB_SETTOPINDEX, 0, 0);
            q28_lb("settop99", LB_SETTOPINDEX, 99, 0);
            q28_lb_view("top0");
            q28_lb("setcur0", LB_SETCURSEL, 0, 0);
            q28_lb_view("cur0");
            q28_state("fill");
            q28_strip_list("unfocused");
            return;
        case 5:
            probe_phase("list_click");
            point = q28_item_point(1);
            q28_left_click(point.x, point.y);
            q28_key(VK_DOWN, Q28_SCAN_DOWN);
            return;
        case 6:
            q28_state("clicked");
            q28_lb_view("clicked");
            q28_strip_list("focused");
            probe_phase("list_dbl");
            point = q28_item_point(0);
            q28_left_click(point.x, point.y);
            q28_left_click(point.x, point.y);
            q28_key(VK_END, Q28_SCAN_END);
            return;
        case 7:
            q28_lb_view("end");
            q28_strip_list("end");
            probe_phase("list_arrow");
            GetWindowRect(q28_list, &rect);
            q28_left_click(rect.right - 9, rect.bottom - 9);
            q28_park_pointer();
            return;
        case 8:
            q28_lb_view("arrow");
            probe_phase("dlg_keys");
            q28_key(VK_TAB, Q28_SCAN_TAB);
            q28_key(VK_TAB, Q28_SCAN_TAB);
            q28_key(VK_RETURN, Q28_SCAN_RETURN);
            q28_key(VK_ESCAPE, Q28_SCAN_ESCAPE);
            return;
        case 9:
            q28_state("keys");
            probe_phase("set_defid");
            q28_send_a("setdefid", DM_SETDEFID, Q28_ID_LOAD);
            q28_send_a("getdefid", DM_GETDEFID, 0);
            SetFocus(GetDlgItem(q28_a, Q28_ID_EDIT));
            q28_state("edit");
            q28_key(VK_RETURN, Q28_SCAN_RETURN);
            return;
        case 10:
            probe_phase("items");
            SetDlgItemInt(q28_a, Q28_ID_EDIT, (UINT) -42, TRUE);
            q28_item_int("minus", TRUE);
            q28_item_int("minus_unsigned", FALSE);
            SetDlgItemInt(q28_a, Q28_ID_EDIT, 4000000000U, FALSE);
            q28_item_int("big", FALSE);
            q28_item_int_of("spaces", "  7", FALSE);
            q28_item_int_of("trailing", "12x", FALSE);
            q28_item_int_of("plus", "+5", TRUE);
            q28_item_int_of("overflow", "4294967296", FALSE);
            q28_item_int_of("signed_overflow", "3000000000", TRUE);
            q28_item_int_of("empty", "", FALSE);
            CheckDlgButton(q28_a, Q28_ID_MARK, Q28_BST_CHECKED);
            checked = IsDlgButtonChecked(q28_a, Q28_ID_MARK);
            probe_start("checked");
            probe_u32("mark", (DWORD) checked);
            probe_u32("load", (DWORD) IsDlgButtonChecked(q28_a, Q28_ID_LOAD));
            probe_end();
            next = GetNextDlgTabItem(q28_a, GetDlgItem(q28_a, Q28_ID_EDIT), FALSE);
            probe_start("tab");
            probe_window("after_edit", next);
            probe_window("before_edit",
                         GetNextDlgTabItem(q28_a, GetDlgItem(q28_a, Q28_ID_EDIT), TRUE));
            probe_window("after_mark",
                         GetNextDlgTabItem(q28_a, GetDlgItem(q28_a, Q28_ID_MARK), FALSE));
            probe_window("first", GetNextDlgTabItem(q28_a, NULL, FALSE));
            probe_end();
            q28_strip_list("unfocused_sel");
            return;
        case 11:
            probe_phase("close");
            q28_close_default = 1;
            q28_send_a("close", WM_CLOSE, 0);
            probe_start("closed");
            probe_u32("alive", (DWORD) IsWindow(q28_a));
            probe_end();
            q28_state("closed");
            return;
        case 12:
            q28_modal("modal_ok", Q28_MODAL_OK);
            return;
        case 13:
            q28_modal("modal_init", Q28_MODAL_INIT);
            return;
        case 14:
            q28_modal("modal_close", Q28_MODAL_CLOSE);
            return;
        default:
            probe_phase("end");
            q28_park_pointer();
            DestroyWindow(q28_m);
            return;
    }
}

/* Dialog a's DLGPROC: the Statistics box's role. */
static BOOL CALLBACK q28_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    BOOL result = FALSE;

    if (q28_a == NULL) {
        q28_a = window;
        probe_name_window(window, "a");
    }
    if (message == WM_INITDIALOG) {
        q28_list = GetDlgItem(window, Q28_ID_LIST);
        probe_name_window(q28_list, "lb");
        probe_name_window(GetDlgItem(window, Q28_ID_RET), "ret");
        probe_name_window(GetDlgItem(window, Q28_ID_LOAD), "load");
        probe_name_window(GetDlgItem(window, Q28_ID_EDIT), "ed");
        probe_name_window(GetDlgItem(window, Q28_ID_MARK), "mark");
    }
    if (message == Q28_WM_SYSTIMER) {
        return FALSE;
    }
    probe_trace('X', window, message, wparam, lparam);
    switch (message) {
        case WM_INITDIALOG: {
            char text[16];

            probe_zero(text, sizeof(text));
            GetDlgItemTextA(window, Q28_ID_STATIC, text, sizeof(text) - 1);
            probe_start("init");
            probe_window("focus", GetFocus());
            probe_u32("visible", (DWORD) IsWindowVisible(window));
            probe_str("static", text);
            probe_end();
            result = TRUE;
            break;
        }
        case WM_COMMAND:
            if (q28_close_default && LOWORD(wparam) == IDCANCEL) {
                DestroyWindow(window);
            }
            result = TRUE;
            break;
        case Q28_SET_RESULT:
            SetWindowLongA(window, DWL_MSGRESULT, 0x55);
            result = TRUE;
            break;
        case Q28_TRUE_ALONE:
            result = TRUE;
            break;
        case WM_CLOSE:
            result = !q28_close_default;
            break;
        case WM_DESTROY:
            q28_list = NULL;
            break;
        case WM_NCDESTROY:
            q28_a = NULL;
            break;
        default:
            break;
    }
    probe_result(message, (LRESULT) result);
    return result;
}

/* Dialog b's DLGPROC. */
static BOOL CALLBACK q28_modal_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    BOOL result = FALSE;
    BOOL translated = FALSE;
    UINT value;

    if (message == Q28_WM_SYSTIMER) {
        return FALSE;
    }
    probe_trace('X', window, message, wparam, lparam);
    switch (message) {
        case WM_INITDIALOG:
            probe_start("init");
            probe_window("focus", GetFocus());
            probe_u32("visible", (DWORD) IsWindowVisible(window));
            probe_u32("m_enabled", (DWORD) IsWindowEnabled(q28_m));
            probe_window("owner", GetWindow(window, GW_OWNER));
            probe_end();
            if (q28_modal_mode == Q28_MODAL_INIT) {
                probe_start("end_in_init");
                probe_u32("r", (DWORD) EndDialog(window, 77));
                probe_end();
                result = TRUE;
            } else if (q28_modal_mode == Q28_MODAL_CLOSE) {
                SetFocus(GetDlgItem(window, IDCANCEL));
                result = FALSE;
            } else {
                result = TRUE;
            }
            break;
        case WM_COMMAND:
            if (LOWORD(wparam) == IDOK) {
                value = GetDlgItemInt(window, Q28_ID_MODAL_EDIT, &translated, FALSE);
                EndDialog(window, (int) (value + 100));
                result = TRUE;
            } else if (LOWORD(wparam) == IDCANCEL) {
                EndDialog(window, IDCANCEL);
                result = TRUE;
            }
            break;
        default:
            break;
    }
    probe_result(message, (LRESULT) result);
    return result;
}

/* Dialog b's window procedure: the class's, around DefDlgProcA. */
static LRESULT CALLBACK q28_class_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE) {
        q28_b = window;
        probe_name_window(window, "b");
    }
    if (message == Q28_WM_SYSTIMER) {
        return DefDlgProcA(window, message, wparam, lparam);
    }
    probe_trace(q28_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    result = DefDlgProcA(window, message, wparam, lparam);
    probe_result(message, result);
    return result;
}

static void q28_watchdog(void)
{
    q28_watch(0);
    probe_start("watchdog");
    probe_u32("modal", (DWORD) (q28_b != NULL && IsWindow(q28_b)));
    probe_end();
    if (q28_b != NULL && IsWindow(q28_b)) {
        EndDialog(q28_b, 0xBAD);
        return;
    }
    q28_arm();
}

/* m's first WM_ENTERIDLE of each modal dialog drives it; the rest are quiet. */
static void q28_idle(HWND from)
{
    q28_idles++;
    if (q28_idles != 1) {
        return;
    }
    probe_start("idle");
    probe_window("l", from);
    probe_end();
    q28_state("idle");
    if (q28_modal_mode == Q28_MODAL_OK) {
        q28_key('5', Q28_SCAN_5);
        q28_key(VK_RETURN, Q28_SCAN_RETURN);
    } else if (q28_modal_mode == Q28_MODAL_CLOSE) {
        keybd_event(VK_MENU, Q28_SCAN_ALT, 0, 0);
        q28_key(VK_F4, Q28_SCAN_F4);
        keybd_event(VK_MENU, Q28_SCAN_ALT, KEYEVENTF_KEYUP, 0);
    }
}

static LRESULT CALLBACK q28_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q28_m == NULL) {
        probe_name_window(window, "m");
    }
    if (message == WM_ENTERIDLE && q28_idles >= 1) {
        q28_idle((HWND) lparam);
        return 0;
    }
    probe_trace(q28_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q28_TIMER) {
        q28_in_tick = 1;
        q28_tick();
        q28_in_tick = 0;
        q28_arm();
        result = 0;
    } else if (message == WM_TIMER && wparam == Q28_WATCHDOG) {
        q28_watchdog();
        result = 0;
    } else if (message == WM_ENTERIDLE) {
        q28_idle((HWND) lparam);
        result = 0;
    } else {
        if (message == WM_DESTROY && window == q28_m) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    return result;
}

static int q28_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q28_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q28_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q28";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.lpfnWndProc = q28_class_proc;
    window_class.cbWndExtra = DLGWINDOWEXTRA;
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "W95T_Q28D";
    return RegisterClassA(&window_class) != 0;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int registered;

    q28_instance = GetModuleHandleA(NULL);
    probe_begin("Q28DLG");
    probe_trace_mouse(1);
    registered = q28_register();
    q28_park_pointer();

    probe_phase("create");
    q28_m = CreateWindowExA(0, "W95T_Q28", "Q28M", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q28_instance, NULL);
    probe_check(registered && q28_m != NULL, "created");
    if (!registered || q28_m == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q28_m, SW_SHOW);
    UpdateWindow(q28_m);
    probe_phase("settle");
    q28_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        if (message.message == Q28_WM_SYSTIMER) {
            if (q28_a == NULL || !IsDialogMessageA(q28_a, &message)) {
                DispatchMessageA(&message);
            }
            continue;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (q28_a != NULL && IsDialogMessageA(q28_a, &message)) {
            continue;
        }
        TranslateMessage(&message);
        q28_dispatching = 1;
        DispatchMessageA(&message);
        q28_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q28_m) && q28_a == NULL, "closed");
    probe_finish();
}
