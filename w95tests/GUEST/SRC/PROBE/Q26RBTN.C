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
 * What the right and middle buttons do, and the context menus they open, as
 * Notepad's text box and the Calculator's "What's This?" meet them.
 *
 * Window a is a WS_OVERLAPPEDWINDOW at 40,40 360x260 of a CS_DBLCLKS class.
 * Its client holds:
 *   - c, a child of the probe's own class at 220,10 100x60;
 *   - e, a single-line edit at 10,10 160x22;
 *   - m, a multi-line edit at 10,50 180x110.
 * The edits are of a superclass of "EDIT" whose procedure traces every
 * message and then hands it to the system's, so the menu loop an edit runs
 * for its own context menu is seen from inside: its WM_ENTERIDLE reaches the
 * probe there.
 *
 * Every menu loop is driven from inside itself, as in Q20MENU: an idle the
 * script has nothing more for gets Esc. The timer that starts each phase is
 * stopped while a loop is expected and started again when one ends. A loop
 * that never opens would leave it stopped, so a watchdog timer starts it again
 * (or presses Esc, if a loop did open but sends no idle).
 *
 * Phases:
 *   - client_r, client_m: a right and a middle click on a's client;
 *   - child_r: a right click on c;
 *   - dbl_r: two right clicks in a row; left_right: a left then a right;
 *   - caption_r, border_r: a right click on the caption and on the border;
 *   - keys_a: Shift+F10, then the Applications key, with a holding the focus;
 *   - edit_copy: e, unfocused, with "alpha" selected, right-clicked; Copy by
 *     its mnemonic;
 *   - edit_all: Select All by a right click on its item;
 *   - edit_paste: the caret at the end, Paste by its mnemonic;
 *   - edit_undo: Undo by its mnemonic;
 *   - edit_empty: no text, an empty clipboard, then Esc;
 *   - memo_keys: Shift+F10 with m holding the focus;
 *   - memo_cut: m right-clicked with "two" selected; Cut by its mnemonic;
 *   - track_right, track_left, track_outside, track_held: TrackPopupMenuEx
 *     and the right button, with and without TPM_RIGHTBUTTON.
 * A context menu's pixels are read in a strip 72 columns wide down from where
 * it was opened, with Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Text is drawn in the reference machine's font, so those rows only describe
 * that machine; which items are gray, and where the separators are, do not.
 */

#include "PROBE.H"

#define Q26_SCREEN_W 640
#define Q26_SCREEN_H 480
#define Q26_TICK_MS 600
#define Q26_WATCHDOG_MS 3000
#define Q26_TIMER 1
#define Q26_WATCHDOG 2
#define Q26_IDLE_MAX 6
#define Q26_TRACK_X 200
#define Q26_TRACK_Y 200

/* Newer than the VC++ 2.0 headers, or spelled here to be sure of them. */
#define Q26_TPM_RIGHTBUTTON 0x0002
#define Q26_TPM_RETURNCMD 0x0100
#define Q26_WM_CONTEXTMENU 0x007B
#define Q26_MOUSE_RIGHTDOWN 0x0008
#define Q26_MOUSE_RIGHTUP 0x0010
#define Q26_MOUSE_MIDDLEDOWN 0x0020
#define Q26_MOUSE_MIDDLEUP 0x0040
#define Q26_VK_APPS 0x5D
#define Q26_KEY_EXTENDED 0x0001

__declspec(dllimport) BOOL WINAPI TrackPopupMenuEx(HMENU menu, UINT flags, int x, int y,
                                                   HWND owner, void *params);

#define Q26_SCAN_ESCAPE 0x01
#define Q26_SCAN_SHIFT 0x2A
#define Q26_SCAN_F10 0x44
#define Q26_SCAN_APPS 0x5D
#define Q26_SCAN_A 0x1E
#define Q26_SCAN_C 0x2E
#define Q26_SCAN_P 0x19
#define Q26_SCAN_T 0x14
#define Q26_SCAN_U 0x16

#define Q26_EDIT_ID 20
#define Q26_MEMO_ID 21
#define Q26_CHILD_ID 22

/* Where things are, in a's client. */
#define Q26_EMPTY_X 250
#define Q26_EMPTY_Y 180
#define Q26_EDIT_X 40
#define Q26_EDIT_Y 11
#define Q26_MEMO_X 60
#define Q26_MEMO_Y 80

/*
 * An edit's context menu, opened at the press: Undo, a separator, Cut, Copy,
 * Paste, Delete, a separator and Select All, each item 17 rows and each
 * separator 9 below a 3-row top edge (Q20MENU's measures). Select All's middle
 * is 3 + 5*17 + 2*9 + 8 rows down.
 */
#define Q26_SELECT_ALL_DY 114
#define Q26_ITEM_DX 20
#define Q26_STRIP_ROWS 150

static HWND q26_a;
static HWND q26_c;
static HWND q26_e;
static HWND q26_m;
static HMENU q26_popup_menu;
static FARPROC q26_edit_base;
static int q26_depth;
static int q26_dispatching;
static int q26_step;
static int q26_idle;
static int q26_script;
static int q26_timer_on;
static int q26_watchdog_on;
static int q26_in_tick;
static int q26_in_loop;
static long q26_menu_x;
static long q26_menu_y;

static DWORD q26_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q26_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q26_absolute(x, Q26_SCREEN_W),
                q26_absolute(y, Q26_SCREEN_H), 0, 0);
}

static void q26_button(DWORD flag)
{
    mouse_event(flag, 0, 0, 0, 0);
}

static void q26_left_click(long x, long y)
{
    q26_move(x, y);
    q26_button(MOUSEEVENTF_LEFTDOWN);
    q26_button(MOUSEEVENTF_LEFTUP);
}

static void q26_right_click(long x, long y)
{
    q26_move(x, y);
    q26_button(Q26_MOUSE_RIGHTDOWN);
    q26_button(Q26_MOUSE_RIGHTUP);
}

static void q26_middle_click(long x, long y)
{
    q26_move(x, y);
    q26_button(Q26_MOUSE_MIDDLEDOWN);
    q26_button(Q26_MOUSE_MIDDLEUP);
}

/* A point of @p window's client, on the screen. */
static POINT q26_screen(HWND window, long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    return point;
}

static void q26_right_click_in(HWND window, long x, long y)
{
    POINT point = q26_screen(window, x, y);

    q26_right_click(point.x, point.y);
}

static void q26_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q26_escape(void)
{
    q26_key(VK_ESCAPE, Q26_SCAN_ESCAPE);
}

static void q26_shift_f10(void)
{
    keybd_event(VK_SHIFT, Q26_SCAN_SHIFT, 0, 0);
    q26_key(VK_F10, Q26_SCAN_F10);
    keybd_event(VK_SHIFT, Q26_SCAN_SHIFT, KEYEVENTF_KEYUP, 0);
}

static void q26_apps(void)
{
    keybd_event(Q26_VK_APPS, Q26_SCAN_APPS, Q26_KEY_EXTENDED, 0);
    keybd_event(Q26_VK_APPS, Q26_SCAN_APPS, Q26_KEY_EXTENDED | KEYEVENTF_KEYUP, 0);
}

/*
 * A loop that ends inside a tick (TrackPopupMenuEx) must not start the timer:
 * the next loop in the same tick would dispatch its WM_TIMER.
 */
static void q26_arm(void)
{
    if (!q26_timer_on && !q26_in_tick) {
        SetTimer(q26_a, Q26_TIMER, Q26_TICK_MS, NULL);
        q26_timer_on = 1;
    }
}

static void q26_disarm(void)
{
    if (q26_timer_on) {
        KillTimer(q26_a, Q26_TIMER);
        q26_timer_on = 0;
    }
}

static void q26_watch(int on)
{
    if (on && !q26_watchdog_on) {
        SetTimer(q26_a, Q26_WATCHDOG, Q26_WATCHDOG_MS, NULL);
        q26_watchdog_on = 1;
    } else if (!on && q26_watchdog_on) {
        KillTimer(q26_a, Q26_WATCHDOG);
        q26_watchdog_on = 0;
    }
}

typedef struct Q26Colour
{
    COLORREF colour;
    char code;
} Q26Colour;

static const Q26Colour q26_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q26_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q26_colours) / sizeof(q26_colours[0]); index++) {
        if (q26_colours[index].colour == colour) {
            return q26_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q26_FIELD 24
#define Q26_STRIP 72

/* A context menu's left 72 columns, from one row and column above where it opened. */
static void q26_strip(const char *name)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q26_FIELD + 1];
    HDC dc = GetDC(NULL);
    long left = q26_menu_x - 1;
    long top = q26_menu_y - 1;
    long y;
    long start;
    long index;

    for (y = 0; y < Q26_STRIP_ROWS; y++) {
        COLORREF unknown = 0;
        int has_unknown = 0;

        probe_start("px");
        probe_str("f", name);
        probe_s32("y", y);
        for (start = 0; start < Q26_STRIP; start += Q26_FIELD) {
            for (index = 0; index < Q26_FIELD; index++) {
                COLORREF colour = GetPixel(dc, left + start + index, top + y);

                field[index] = q26_colour_char(colour);
                if (field[index] == '?' && !has_unknown) {
                    unknown = colour;
                    has_unknown = 1;
                }
            }
            field[index] = '\0';
            probe_str(keys[start / Q26_FIELD], field);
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

/* An edit's selection, whether it can undo, and its first characters. */
static void q26_edit_state(const char *name, HWND edit)
{
    DWORD start = 0;
    DWORD end = 0;
    char text[25];

    SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
    probe_zero(text, sizeof(text));
    GetWindowTextA(edit, text, sizeof(text));
    probe_start("edit");
    probe_str("f", name);
    probe_u32("s", start);
    probe_u32("e", end);
    probe_u32("undo", (DWORD) SendMessageA(edit, EM_CANUNDO, 0, 0));
    probe_str("text", text);
    probe_end();
}

/* Who has the focus and the capture, and both edits. */
static void q26_state(const char *name)
{
    probe_start("state");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("capture", GetCapture());
    probe_window("active", GetActiveWindow());
    probe_end();
    q26_edit_state("e", q26_e);
    q26_edit_state("m", q26_m);
}

/*
 * The button states the program sees, at a message: whether each button is
 * down, and its toggle bit, which is history (every press flips it).
 */
static void q26_buttons(const char *at)
{
    short left = GetKeyState(VK_LBUTTON);
    short right = GetKeyState(VK_RBUTTON);
    short middle = GetKeyState(VK_MBUTTON);

    probe_start("btn");
    probe_str("at", at);
    probe_u32("l", left < 0 ? 1 : 0);
    probe_u32("r", right < 0 ? 1 : 0);
    probe_u32("m", middle < 0 ? 1 : 0);
    probe_u32("rt", (DWORD) (right & 1));
    probe_u32("mt", (DWORD) (middle & 1));
    probe_end();
}

/*
 * WM_CONTEXTMENU's point, signed (Shift+F10 sends -1,-1), and where it falls
 * in the window that received it. An edit's menu opens there, so that is
 * where its pixels are read and its items aimed at.
 */
static void q26_context(HWND window, LPARAM lparam)
{
    long x = (long) (short) LOWORD(lparam);
    long y = (long) (short) HIWORD(lparam);
    RECT rect;

    GetWindowRect(window, &rect);
    probe_start("ctx");
    probe_window("to", window);
    probe_s32("x", x);
    probe_s32("y", y);
    probe_s32("wx", x - rect.left);
    probe_s32("wy", y - rect.top);
    probe_end();
    q26_menu_x = x;
    q26_menu_y = y;
}

/* One idle of a menu loop: what the phase's script does at this point. */
static void q26_menu_idle(void)
{
    switch (q26_script * 16 + q26_idle) {
        case 2 * 16 + 1:
            q26_state("open");
            q26_strip("sel");
            q26_key('C', Q26_SCAN_C);
            return;

        case 3 * 16 + 1:
            q26_right_click(q26_menu_x + Q26_ITEM_DX, q26_menu_y + Q26_SELECT_ALL_DY);
            return;

        case 4 * 16 + 1:
            q26_strip("clip");
            q26_key('P', Q26_SCAN_P);
            return;

        case 5 * 16 + 1:
            q26_strip("undo");
            q26_key('U', Q26_SCAN_U);
            return;

        case 6 * 16 + 1:
            q26_state("open");
            q26_strip("empty");
            q26_escape();
            return;

        case 8 * 16 + 1:
            q26_state("open");
            q26_key('T', Q26_SCAN_T);
            return;

        case 10 * 16 + 1:
        case 11 * 16 + 1:
            q26_right_click(Q26_TRACK_X + Q26_ITEM_DX, Q26_TRACK_Y + 8);
            return;

        case 12 * 16 + 1:
            /* Outside the popup but inside a: the desktop has a menu of its own. */
            q26_right_click(Q26_TRACK_X + 150, Q26_TRACK_Y + 60);
            return;

        case 13 * 16 + 1:
            q26_button(Q26_MOUSE_RIGHTUP);
            return;

        default:
            q26_escape();
            return;
    }
}

static void q26_idle_of(HWND to, WPARAM kind, LPARAM lparam)
{
    q26_idle++;
    probe_start("idle");
    probe_window("to", to);
    probe_u32("n", (DWORD) q26_idle);
    probe_u32("kind", (DWORD) kind);
    probe_window("l", (HWND) lparam);
    probe_end();
    if (q26_idle > Q26_IDLE_MAX || kind != MSGF_MENU) {
        q26_escape();
        return;
    }
    q26_menu_idle();
}

/* A menu loop has begun or ended, wherever its owner is. */
static void q26_loop_edges(UINT message)
{
    if (message == WM_ENTERMENULOOP) {
        q26_in_loop = 1;
    } else if (message == WM_EXITMENULOOP) {
        q26_in_loop = 0;
        q26_watch(0);
        q26_arm();
    }
}

/*
 * Start a phase. A phase whose input will open a loop (@p script not 0) keeps
 * the step timer stopped until the loop ends, under the watchdog.
 */
static void q26_begin(const char *name, int script)
{
    probe_phase(name);
    q26_script = script;
    q26_idle = 0;
    q26_watch(script != 0);
}

static void q26_watchdog(void)
{
    q26_watch(0);
    probe_start("watchdog");
    probe_u32("loop", (DWORD) q26_in_loop);
    probe_end();
    if (q26_in_loop) {
        q26_escape();
        q26_escape();
        return;
    }
    q26_script = 0;
    q26_arm();
}

static void q26_track(const char *name, int script, UINT flags)
{
    BOOL result;

    q26_begin(name, script);
    result = TrackPopupMenuEx(GetSubMenu(q26_popup_menu, 0), flags, Q26_TRACK_X, Q26_TRACK_Y,
                              q26_a, NULL);
    probe_start("track");
    probe_hex("flags", flags);
    probe_u32("r", (DWORD) result);
    probe_end();
}

static void q26_empty_clipboard(void)
{
    if (OpenClipboard(q26_a)) {
        EmptyClipboard();
        CloseClipboard();
    }
}

static void q26_tick(void)
{
    POINT point;
    RECT rect;

    q26_disarm();
    q26_step++;
    GetWindowRect(q26_a, &rect);
    switch (q26_step) {
        case 1:
            q26_state("start");
            q26_begin("client_r", 0);
            q26_right_click_in(q26_a, Q26_EMPTY_X, Q26_EMPTY_Y);
            break;
        case 2:
            q26_begin("client_m", 0);
            point = q26_screen(q26_a, Q26_EMPTY_X, Q26_EMPTY_Y);
            q26_middle_click(point.x, point.y);
            break;
        case 3:
            q26_begin("child_r", 0);
            q26_right_click_in(q26_c, 50, 30);
            break;
        case 4:
            q26_begin("dbl_r", 0);
            q26_right_click_in(q26_a, Q26_EMPTY_X, Q26_EMPTY_Y);
            q26_right_click_in(q26_a, Q26_EMPTY_X, Q26_EMPTY_Y);
            break;
        case 5:
            q26_begin("left_right", 0);
            point = q26_screen(q26_a, Q26_EMPTY_X - 30, Q26_EMPTY_Y);
            q26_left_click(point.x, point.y);
            q26_right_click(point.x, point.y);
            break;
        case 6:
            q26_begin("caption_r", 1);
            q26_right_click(rect.left + 120, rect.top + 12);
            return;
        case 7:
            q26_begin("border_r", 1);
            q26_right_click(rect.left + 1, rect.top + 120);
            return;
        case 8:
            SetFocus(q26_a);
            q26_begin("keys_a", 1);
            q26_shift_f10();
            return;
        case 9:
            SetFocus(q26_a);
            q26_begin("apps_a", 1);
            q26_apps();
            return;
        case 10:
            probe_phase("edit_setup");
            q26_empty_clipboard();
            SetWindowTextA(q26_e, "alpha beta");
            SendMessageA(q26_e, EM_SETSEL, 0, 5);
            SendMessageA(q26_e, EM_EMPTYUNDOBUFFER, 0, 0);
            SetFocus(q26_a);
            q26_state("before");
            q26_begin("edit_copy", 2);
            q26_right_click_in(q26_e, Q26_EDIT_X, Q26_EDIT_Y);
            return;
        case 11:
            q26_state("after");
            q26_begin("edit_all", 3);
            q26_right_click_in(q26_e, Q26_EDIT_X, Q26_EDIT_Y);
            return;
        case 12:
            q26_state("after");
            SendMessageA(q26_e, EM_SETSEL, 10, 10);
            q26_begin("edit_paste", 4);
            q26_right_click_in(q26_e, Q26_EDIT_X, Q26_EDIT_Y);
            return;
        case 13:
            q26_state("after");
            q26_begin("edit_undo", 5);
            q26_right_click_in(q26_e, Q26_EDIT_X, Q26_EDIT_Y);
            return;
        case 14:
            q26_state("after");
            probe_phase("empty_setup");
            q26_empty_clipboard();
            SetWindowTextA(q26_e, "");
            q26_begin("edit_empty", 6);
            q26_right_click_in(q26_e, Q26_EDIT_X, Q26_EDIT_Y);
            return;
        case 15:
            q26_state("after");
            probe_phase("memo_setup");
            SetWindowTextA(q26_m, "one two\r\nthree");
            SendMessageA(q26_m, EM_SETSEL, 4, 7);
            SetFocus(q26_m);
            q26_begin("memo_keys", 7);
            q26_shift_f10();
            return;
        case 16:
            q26_state("after");
            q26_begin("memo_cut", 8);
            q26_right_click_in(q26_m, Q26_MEMO_X, Q26_MEMO_Y);
            return;
        case 17:
            q26_state("after");
            q26_track("track_right", 10, Q26_TPM_RIGHTBUTTON | Q26_TPM_RETURNCMD);
            q26_track("track_left", 11, Q26_TPM_RETURNCMD);
            q26_track("track_outside", 12, Q26_TPM_RIGHTBUTTON | Q26_TPM_RETURNCMD);
            break;
        case 18:
            q26_move(Q26_TRACK_X + Q26_ITEM_DX, Q26_TRACK_Y + 8);
            q26_button(Q26_MOUSE_RIGHTDOWN);
            q26_track("track_held", 13, Q26_TPM_RIGHTBUTTON | Q26_TPM_RETURNCMD);
            if (q26_idle == 0) {
                /* The loop never idled: let the button go all the same. */
                q26_button(Q26_MOUSE_RIGHTUP);
            }
            break;
        default:
            q26_state("end");
            probe_phase("close");
            q26_move(Q26_SCREEN_W - 1, Q26_SCREEN_H - 1);
            DestroyWindow(q26_a);
            return;
    }
    q26_begin("settle", 0);
}

/* What both procedures do with a message before passing it on. */
static void q26_observe(HWND window, UINT message, LPARAM lparam)
{
    switch (message) {
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            q26_buttons(probe_message_name(message));
            break;
        case Q26_WM_CONTEXTMENU:
            q26_context(window, lparam);
            break;
        default:
            break;
    }
}

static LRESULT CALLBACK q26_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q26_a == NULL) {
        probe_name_window(window, "a");
    }
    q26_depth++;
    probe_trace(q26_dispatching && q26_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    q26_observe(window, message, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q26_TIMER) {
        q26_in_tick = 1;
        q26_tick();
        q26_in_tick = 0;
        if (q26_script == 0) {
            q26_arm();
        }
        result = 0;
    } else if (message == WM_TIMER && wparam == Q26_WATCHDOG) {
        q26_watchdog();
        result = 0;
    } else if (message == WM_ENTERIDLE) {
        q26_idle_of(window, wparam, lparam);
        result = 0;
    } else {
        q26_loop_edges(message);
        if (message == WM_DESTROY && window == q26_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q26_depth--;
    return result;
}

/* The edits' procedure: traced, observed, then the system's own. */
static LRESULT CALLBACK q26_edit_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    q26_depth++;
    probe_trace(q26_dispatching && q26_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    q26_observe(window, message, lparam);
    q26_loop_edges(message);
    if (message == WM_ENTERIDLE) {
        q26_idle_of(window, wparam, lparam);
    }
    /* Without STRICT these headers take the procedure as a FARPROC. */
    result = CallWindowProcA(q26_edit_base, window, message, wparam, lparam);
    probe_result(message, result);
    q26_depth--;
    return result;
}

static int q26_register(HINSTANCE instance)
{
    WNDCLASSA window_class;

    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = q26_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q26";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.style = 0;
    window_class.lpszClassName = "W95T_Q26C";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    if (!GetClassInfoA(NULL, "EDIT", &window_class)) {
        return 0;
    }
    q26_edit_base = (FARPROC) window_class.lpfnWndProc;
    window_class.lpfnWndProc = q26_edit_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "W95T_Q26E";
    return RegisterClassA(&window_class) != 0;
}

void w95t_entry(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    BOOL got;
    int registered;

    probe_begin("Q26RBTN");
    probe_trace_mouse(1);
    registered = q26_register(instance);
    q26_popup_menu = LoadMenuA(instance, MAKEINTRESOURCE(4));
    q26_empty_clipboard();

    /* Out of the way of every window and every pixel the probe reads. */
    q26_move(Q26_SCREEN_W - 1, Q26_SCREEN_H - 1);

    probe_phase("create");
    q26_a = CreateWindowExA(0, "W95T_Q26", "Q26A", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 40, 40,
                            360, 260, NULL, NULL, instance, NULL);
    q26_c = CreateWindowExA(0, "W95T_Q26C", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 220, 10, 100,
                            60, q26_a, (HMENU) Q26_CHILD_ID, instance, NULL);
    probe_name_window(q26_c, "c");
    q26_e = CreateWindowExA(0, "W95T_Q26E", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                            10, 10, 160, 22, q26_a, (HMENU) Q26_EDIT_ID, instance, NULL);
    probe_name_window(q26_e, "e");
    q26_m = CreateWindowExA(0, "W95T_Q26E", "",
                            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL, 10,
                            50, 180, 110, q26_a, (HMENU) Q26_MEMO_ID, instance, NULL);
    probe_name_window(q26_m, "m");
    probe_check(registered && q26_a != NULL && q26_c != NULL && q26_e != NULL && q26_m != NULL &&
                    q26_popup_menu != NULL,
                "created");
    if (!registered || q26_a == NULL || q26_c == NULL || q26_e == NULL || q26_m == NULL ||
        q26_popup_menu == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q26_a, SW_SHOW);
    UpdateWindow(q26_a);
    q26_begin("settle", 0);
    q26_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q26_dispatching = 1;
        DispatchMessageA(&message);
        q26_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    DestroyMenu(q26_popup_menu);
    probe_check(!IsWindow(q26_a), "closed");
    probe_finish();
}
