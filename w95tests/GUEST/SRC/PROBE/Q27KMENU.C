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
 * Menus from the keyboard, and the system menu, as Notepad and the
 * Calculator meet them: Alt and F10 alone, Alt+letter, letters in a menu,
 * Alt+Space, the icon in the caption, and Move and Size by keys.
 *
 * Window a is a WS_OVERLAPPEDWINDOW at 40,40 360x260 with a menu bar of three
 * popups (Q27KMENU.RC). Window b, at 420,40 200x150, has no menu bar.
 *
 * Every menu loop is driven from inside itself, as in Q20MENU and Q26RBTN:
 * the keys that open a loop are queued from a tick, and each WM_ENTERIDLE
 * reads what it wants and queues the next keys. An idle the script has
 * nothing more for gets Esc. The step timer is stopped while a loop is
 * expected and started again when it ends; a watchdog starts it again if no
 * loop opens, or presses Esc if one opened and never idled, or is a move or
 * size loop that never ended.
 *
 * Phases:
 *   - alt_tap: Alt alone, then Right, Right, Left, Left, Down, Esc, Esc;
 *   - f10_tap: F10 alone, then F10 again; alt_again: Alt, then Alt again;
 *   - alt_letter: Alt+F, then O twice (Open and Other share it), then Enter;
 *   - alt_nomatch: Alt+Q, which names no bar item;
 *   - armed_letter: Alt alone, then Q, then E, then Down, Down, Enter on a
 *     grayed item;
 *   - alt_space: Alt+Space, then Down, Right, Left;
 *   - sys_max, max_dump: Maximize and Restore by their mnemonics, the system
 *     menu read before and while it is open;
 *   - sys_click: a click on the caption's icon, then another;
 *   - sys_dbl: a double click on the icon (this probe refuses WM_CLOSE);
 *   - caption_close: the caption's right press, then Close by its mnemonic;
 *   - kbd_move, kbd_move_esc, kbd_size: Move and Size from the system menu by
 *     keys alone, queued whole;
 *   - nomenu: Alt alone on b, then Down;
 *   - sys_gray, gray_open, revert: Close grayed through GetSystemMenu, Alt+F4,
 *     the menu open, then GetSystemMenu(TRUE).
 * Every system menu is read item by item (count, id, state, text, with a tab
 * shown as '~').
 * Pixels are read in strips 72 columns wide, with Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Text is drawn in the reference machine's font, so those rows only describe
 * that machine; highlights, gray items and separators do not.
 */

#include "PROBE.H"

#define Q27_SCREEN_W 640
#define Q27_SCREEN_H 480
#define Q27_TICK_MS 600
#define Q27_WATCHDOG_MS 3000
#define Q27_TIMER 1
#define Q27_WATCHDOG 2
#define Q27_IDLE_MAX 12

/* Spelled here: newer than the VC++ 2.0 headers, or to be sure of them. */
#define Q27_WM_MENUCHAR 0x0120
#define Q27_WM_ENTERSIZEMOVE 0x0231
#define Q27_WM_EXITSIZEMOVE 0x0232
#define Q27_WM_MOVING 0x0216
#define Q27_WM_SIZING 0x0214

#define Q27_SCAN_ESCAPE 0x01
#define Q27_SCAN_RETURN 0x1C
#define Q27_SCAN_ALT 0x38
#define Q27_SCAN_SPACE 0x39
#define Q27_SCAN_F4 0x3E
#define Q27_SCAN_F10 0x44
#define Q27_SCAN_LEFT 0x4B
#define Q27_SCAN_RIGHT 0x4D
#define Q27_SCAN_DOWN 0x50
#define Q27_SCAN_C 0x2E
#define Q27_SCAN_E 0x12
#define Q27_SCAN_F 0x21
#define Q27_SCAN_M 0x32
#define Q27_SCAN_O 0x18
#define Q27_SCAN_Q 0x10
#define Q27_SCAN_R 0x13
#define Q27_SCAN_S 0x1F
#define Q27_SCAN_X 0x2D

/* The scripts: what each phase's idles do (q27_menu_idle). */
#define Q27_SCRIPT_NONE 0
#define Q27_SCRIPT_ALT_TAP 1
#define Q27_SCRIPT_AGAIN_F10 2
#define Q27_SCRIPT_AGAIN_ALT 3
#define Q27_SCRIPT_LETTER 4
#define Q27_SCRIPT_NOMATCH 5
#define Q27_SCRIPT_ARMED 6
#define Q27_SCRIPT_SPACE 7
#define Q27_SCRIPT_MAX 8
#define Q27_SCRIPT_RESTORE 9
#define Q27_SCRIPT_ICON 10
#define Q27_SCRIPT_DOUBLE 11
#define Q27_SCRIPT_CLOSE 12
#define Q27_SCRIPT_TRACK 13
#define Q27_SCRIPT_NOMENU 14
#define Q27_SCRIPT_GRAY 15

/* The icon's middle and a caption point, from the window's top left. */
#define Q27_ICON_DX 13
#define Q27_ICON_DY 13
#define Q27_CAPTION_DX 120
#define Q27_CAPTION_DY 12

/* Strips: the caption and menu bar, and a popup below them. */
#define Q27_BAR_ROWS 48
#define Q27_POPUP_TOP 20
#define Q27_POPUP_ROWS 140

static HWND q27_a;
static HWND q27_b;
static HMENU q27_bar;
static int q27_depth;
static int q27_dispatching;
static int q27_step;
static int q27_idle;
static int q27_script;
static int q27_timer_on;
static int q27_watchdog_on;
static int q27_in_tick;
static int q27_in_loop;
static int q27_in_move;
static int q27_closes;

static DWORD q27_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q27_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q27_absolute(x, Q27_SCREEN_W),
                q27_absolute(y, Q27_SCREEN_H), 0, 0);
}

static void q27_left_click(long x, long y)
{
    q27_move(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q27_right_click(long x, long y)
{
    q27_move(x, y);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q27_park_pointer(void)
{
    q27_move(Q27_SCREEN_W - 1, Q27_SCREEN_H - 1);
}

static void q27_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q27_escape(void)
{
    q27_key(VK_ESCAPE, Q27_SCAN_ESCAPE);
}

static void q27_alt_with(BYTE vk, BYTE scan)
{
    keybd_event(VK_MENU, Q27_SCAN_ALT, 0, 0);
    q27_key(vk, scan);
    keybd_event(VK_MENU, Q27_SCAN_ALT, KEYEVENTF_KEYUP, 0);
}

static void q27_alt_space(void)
{
    q27_alt_with(VK_SPACE, Q27_SCAN_SPACE);
}

static void q27_arm(void)
{
    if (!q27_timer_on && !q27_in_tick) {
        SetTimer(q27_a, Q27_TIMER, Q27_TICK_MS, NULL);
        q27_timer_on = 1;
    }
}

static void q27_disarm(void)
{
    if (q27_timer_on) {
        KillTimer(q27_a, Q27_TIMER);
        q27_timer_on = 0;
    }
}

static void q27_watch(int on)
{
    if (on && !q27_watchdog_on) {
        SetTimer(q27_a, Q27_WATCHDOG, Q27_WATCHDOG_MS, NULL);
        q27_watchdog_on = 1;
    } else if (!on && q27_watchdog_on) {
        KillTimer(q27_a, Q27_WATCHDOG);
        q27_watchdog_on = 0;
    }
}

typedef struct Q27Colour
{
    COLORREF colour;
    char code;
} Q27Colour;

static const Q27Colour q27_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q27_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q27_colours) / sizeof(q27_colours[0]); index++) {
        if (q27_colours[index].colour == colour) {
            return q27_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q27_FIELD 24
#define Q27_STRIP 72

/* @p rows rows of the screen, 72 columns wide, from @p left, @p top. */
static void q27_strip(const char *name, long left, long top, long rows)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q27_FIELD + 1];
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
        for (start = 0; start < Q27_STRIP; start += Q27_FIELD) {
            for (index = 0; index < Q27_FIELD; index++) {
                COLORREF colour = GetPixel(dc, left + start + index, top + y);

                field[index] = q27_colour_char(colour);
                if (field[index] == '?' && !has_unknown) {
                    unknown = colour;
                    has_unknown = 1;
                }
            }
            field[index] = '\0';
            probe_str(keys[start / Q27_FIELD], field);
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

/* The caption and menu bar of @p window. */
static void q27_strip_bar(const char *name, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    q27_strip(name, rect.left, rect.top, Q27_BAR_ROWS);
}

/* What hangs below the left of @p window's caption: the system menu, or File. */
static void q27_strip_popup(const char *name, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    q27_strip(name, rect.left, rect.top + Q27_POPUP_TOP, Q27_POPUP_ROWS);
}

/* The right end of @p window's caption: the close box. */
static void q27_strip_buttons(const char *name, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    q27_strip(name, rect.right - Q27_STRIP, rect.top, Q27_BAR_ROWS / 2);
}

/* Every item of @p menu: id, state and text (a tab shown as '~'). */
static void q27_dump(const char *name, HMENU menu)
{
    int count = GetMenuItemCount(menu);
    int index;

    probe_start("menu");
    probe_str("f", name);
    probe_hex("h", (DWORD) menu);
    probe_s32("count", (long) count);
    probe_end();
    for (index = 0; index < count && index < 16; index++) {
        char text[25];
        int length;
        int at;

        probe_zero(text, sizeof(text));
        length = GetMenuStringA(menu, (UINT) index, text, sizeof(text) - 1, MF_BYPOSITION);
        for (at = 0; text[at] != '\0'; at++) {
            if (text[at] == '\t') {
                text[at] = '~';
            }
        }
        probe_start("item");
        probe_str("f", name);
        probe_s32("i", (long) index);
        probe_hex("id", (DWORD) GetMenuItemID(menu, index));
        probe_hex("st", (DWORD) GetMenuState(menu, (UINT) index, MF_BYPOSITION));
        probe_s32("n", (long) length);
        probe_str("s", text);
        probe_end();
    }
}

static void q27_dump_system(const char *name, HWND window)
{
    q27_dump(name, GetSystemMenu(window, FALSE));
}

/* Who has the focus, the capture and the activation, and where a is. */
static void q27_state(const char *name)
{
    RECT rect;

    GetWindowRect(q27_a, &rect);
    probe_start("state");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("capture", GetCapture());
    probe_window("active", GetActiveWindow());
    probe_u32("zoomed", (DWORD) IsZoomed(q27_a));
    probe_rect("rc", &rect);
    probe_end();
}

/* The pointer, at a move or size loop's messages. */
static void q27_cursor(const char *at)
{
    POINT point;

    GetCursorPos(&point);
    probe_start("cursor");
    probe_str("at", at);
    probe_point("pt", point.x, point.y);
    probe_end();
}

/* One idle of a menu loop: what the phase's script does at this point. */
static void q27_menu_idle(HWND to)
{
    switch (q27_script * 16 + q27_idle) {
        case Q27_SCRIPT_ALT_TAP * 16 + 1:
            q27_state("armed");
            q27_strip_bar("armed", q27_a);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 2:
            q27_strip_bar("right", q27_a);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 3:
            q27_key(VK_LEFT, Q27_SCAN_LEFT);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 4:
            q27_key(VK_LEFT, Q27_SCAN_LEFT);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 5:
            q27_strip_bar("left2", q27_a);
            q27_key(VK_LEFT, Q27_SCAN_LEFT);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 6:
            q27_strip_bar("left3", q27_a);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 7:
            q27_strip_popup("down", q27_a);
            q27_escape();
            return;
        case Q27_SCRIPT_ALT_TAP * 16 + 8:
            q27_strip_bar("escaped", q27_a);
            q27_escape();
            return;

        case Q27_SCRIPT_AGAIN_F10 * 16 + 1:
            q27_strip_bar("f10", q27_a);
            q27_key(VK_F10, Q27_SCAN_F10);
            return;
        case Q27_SCRIPT_AGAIN_ALT * 16 + 1:
            q27_key(VK_MENU, Q27_SCAN_ALT);
            return;

        case Q27_SCRIPT_LETTER * 16 + 1:
            q27_strip_popup("file", q27_a);
            q27_key('O', Q27_SCAN_O);
            return;
        case Q27_SCRIPT_LETTER * 16 + 2:
            q27_key('O', Q27_SCAN_O);
            return;
        case Q27_SCRIPT_LETTER * 16 + 3:
            q27_key(VK_RETURN, Q27_SCAN_RETURN);
            return;

        case Q27_SCRIPT_ARMED * 16 + 1:
            q27_key('Q', Q27_SCAN_Q);
            return;
        case Q27_SCRIPT_ARMED * 16 + 2:
            q27_strip_bar("unknown", q27_a);
            q27_key('E', Q27_SCAN_E);
            return;
        case Q27_SCRIPT_ARMED * 16 + 3:
            q27_strip_popup("edit", q27_a);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            return;
        case Q27_SCRIPT_ARMED * 16 + 4:
            q27_key(VK_RETURN, Q27_SCAN_RETURN);
            return;

        case Q27_SCRIPT_SPACE * 16 + 1:
            q27_dump_system("open", q27_a);
            q27_strip_popup("system", q27_a);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            return;
        case Q27_SCRIPT_SPACE * 16 + 2:
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            return;
        case Q27_SCRIPT_SPACE * 16 + 3:
            q27_key(VK_LEFT, Q27_SCAN_LEFT);
            return;

        case Q27_SCRIPT_MAX * 16 + 1:
            q27_key('X', Q27_SCAN_X);
            return;
        case Q27_SCRIPT_RESTORE * 16 + 1:
            q27_dump_system("max_open", q27_a);
            q27_strip_popup("max", q27_a);
            q27_key('R', Q27_SCAN_R);
            return;

        case Q27_SCRIPT_ICON * 16 + 1: {
            RECT rect;

            q27_state("icon");
            q27_strip_popup("icon", q27_a);
            GetWindowRect(q27_a, &rect);
            q27_left_click(rect.left + Q27_ICON_DX, rect.top + Q27_ICON_DY);
            return;
        }

        case Q27_SCRIPT_CLOSE * 16 + 1:
            q27_key('C', Q27_SCAN_C);
            return;

        case Q27_SCRIPT_NOMENU * 16 + 1:
            q27_strip_bar("b_armed", q27_b);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            return;
        case Q27_SCRIPT_NOMENU * 16 + 2:
            q27_strip_popup("b_down", q27_b);
            q27_escape();
            return;

        case Q27_SCRIPT_GRAY * 16 + 1:
            q27_dump_system("gray_open", q27_a);
            q27_strip_popup("gray", q27_a);
            q27_key('C', Q27_SCAN_C);
            return;

        default:
            (void) to;
            q27_escape();
            return;
    }
}

static void q27_idle_of(HWND to, WPARAM kind, LPARAM lparam)
{
    q27_idle++;
    probe_start("idle");
    probe_window("to", to);
    probe_u32("n", (DWORD) q27_idle);
    probe_u32("kind", (DWORD) kind);
    probe_window("l", (HWND) lparam);
    probe_end();
    if (q27_idle > Q27_IDLE_MAX || kind != MSGF_MENU) {
        q27_escape();
        return;
    }
    q27_menu_idle(to);
}

/*
 * A menu loop or a move/size loop has begun or ended. Move and Size are
 * chosen from a menu loop, so the step timer waits for their own end.
 */
static void q27_loop_edges(UINT message)
{
    if (message == WM_ENTERMENULOOP) {
        q27_in_loop = 1;
    } else if (message == WM_EXITMENULOOP) {
        q27_in_loop = 0;
        if (q27_script != Q27_SCRIPT_TRACK) {
            q27_watch(0);
            q27_arm();
        }
    } else if (message == Q27_WM_ENTERSIZEMOVE) {
        q27_in_move = 1;
        q27_cursor("enter");
    } else if (message == Q27_WM_EXITSIZEMOVE) {
        q27_in_move = 0;
        q27_cursor("exit");
        q27_watch(0);
        q27_arm();
    } else if (message == Q27_WM_MOVING || message == Q27_WM_SIZING) {
        q27_cursor(message == Q27_WM_MOVING ? "moving" : "sizing");
    }
}

/*
 * Start a phase. A phase whose input will open a loop (@p script not 0) keeps
 * the step timer stopped until the loop ends, under the watchdog.
 */
static void q27_begin(const char *name, int script)
{
    probe_phase(name);
    q27_script = script;
    q27_idle = 0;
    q27_watch(script != Q27_SCRIPT_NONE);
}

static void q27_watchdog(void)
{
    q27_watch(0);
    probe_start("watchdog");
    probe_u32("loop", (DWORD) q27_in_loop);
    probe_u32("move", (DWORD) q27_in_move);
    probe_end();
    if (q27_in_loop || q27_in_move) {
        q27_escape();
        q27_escape();
        return;
    }
    q27_script = Q27_SCRIPT_NONE;
    q27_arm();
}

static void q27_tick(void)
{
    RECT rect;
    DWORD answer;

    q27_disarm();
    q27_step++;
    GetWindowRect(q27_a, &rect);
    switch (q27_step) {
        case 1:
            q27_state("start");
            q27_dump_system("closed", q27_a);
            q27_begin("alt_tap", Q27_SCRIPT_ALT_TAP);
            q27_key(VK_MENU, Q27_SCAN_ALT);
            return;
        case 2:
            q27_begin("f10_tap", Q27_SCRIPT_AGAIN_F10);
            q27_key(VK_F10, Q27_SCAN_F10);
            return;
        case 3:
            q27_begin("alt_again", Q27_SCRIPT_AGAIN_ALT);
            q27_key(VK_MENU, Q27_SCAN_ALT);
            return;
        case 4:
            q27_begin("alt_letter", Q27_SCRIPT_LETTER);
            q27_alt_with('F', Q27_SCAN_F);
            return;
        case 5:
            q27_begin("alt_nomatch", Q27_SCRIPT_NOMATCH);
            q27_alt_with('Q', Q27_SCAN_Q);
            return;
        case 6:
            q27_begin("armed_letter", Q27_SCRIPT_ARMED);
            q27_key(VK_MENU, Q27_SCAN_ALT);
            return;
        case 7:
            q27_begin("alt_space", Q27_SCRIPT_SPACE);
            q27_alt_space();
            return;
        case 8:
            q27_begin("sys_max", Q27_SCRIPT_MAX);
            q27_alt_space();
            return;
        case 9:
            q27_state("maximized");
            q27_dump_system("max_before", q27_a);
            q27_begin("max_dump", Q27_SCRIPT_RESTORE);
            q27_alt_space();
            return;
        case 10:
            q27_state("restored");
            q27_begin("sys_click", Q27_SCRIPT_ICON);
            q27_left_click(rect.left + Q27_ICON_DX, rect.top + Q27_ICON_DY);
            return;
        case 11:
            q27_state("after_icon");
            q27_begin("sys_dbl", Q27_SCRIPT_DOUBLE);
            q27_left_click(rect.left + Q27_ICON_DX, rect.top + Q27_ICON_DY);
            q27_left_click(rect.left + Q27_ICON_DX, rect.top + Q27_ICON_DY);
            return;
        case 12:
            q27_park_pointer();
            q27_state("after_dbl");
            q27_begin("caption_close", Q27_SCRIPT_CLOSE);
            q27_right_click(rect.left + Q27_CAPTION_DX, rect.top + Q27_CAPTION_DY);
            return;
        case 13:
            q27_park_pointer();
            q27_state("before_move");
            q27_begin("kbd_move", Q27_SCRIPT_TRACK);
            q27_alt_space();
            q27_key('M', Q27_SCAN_M);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            q27_key(VK_RETURN, Q27_SCAN_RETURN);
            return;
        case 14:
            q27_state("moved");
            q27_park_pointer();
            q27_begin("kbd_move_esc", Q27_SCRIPT_TRACK);
            q27_alt_space();
            q27_key('M', Q27_SCAN_M);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            q27_escape();
            return;
        case 15:
            q27_state("cancelled");
            q27_park_pointer();
            q27_begin("kbd_size", Q27_SCRIPT_TRACK);
            q27_alt_space();
            q27_key('S', Q27_SCAN_S);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            q27_key(VK_RIGHT, Q27_SCAN_RIGHT);
            q27_key(VK_DOWN, Q27_SCAN_DOWN);
            q27_key(VK_RETURN, Q27_SCAN_RETURN);
            return;
        case 16:
            q27_state("sized");
            q27_park_pointer();
            /* Put a back where it was, so later strips read the same pixels. */
            MoveWindow(q27_a, 40, 40, 360, 260, TRUE);
            SetForegroundWindow(q27_b);
            q27_begin("nomenu", Q27_SCRIPT_NOMENU);
            q27_key(VK_MENU, Q27_SCAN_ALT);
            return;
        case 17:
            SetForegroundWindow(q27_a);
            q27_state("back");
            q27_begin("sys_gray", Q27_SCRIPT_NONE);
            /* Called before the line is begun: it may redraw the caption. */
            answer = (DWORD) EnableMenuItem(GetSystemMenu(q27_a, FALSE), SC_CLOSE,
                                            MF_BYCOMMAND | MF_GRAYED);
            probe_start("enable");
            probe_hex("r", answer);
            probe_end();
            q27_strip_buttons("gray_now", q27_a);
            q27_alt_with(VK_F4, Q27_SCAN_F4);
            return;
        case 18:
            q27_strip_buttons("gray_later", q27_a);
            q27_begin("gray_open", Q27_SCRIPT_GRAY);
            q27_alt_space();
            return;
        case 19:
            q27_begin("revert", Q27_SCRIPT_NONE);
            answer = (DWORD) GetSystemMenu(q27_a, TRUE);
            probe_start("revert");
            probe_hex("r", answer);
            probe_end();
            q27_strip_buttons("revert_now", q27_a);
            q27_dump_system("reverted", q27_a);
            return;
        case 20:
            q27_begin("revert_later", Q27_SCRIPT_NONE);
            q27_strip_buttons("revert_later", q27_a);
            return;
        default:
            q27_state("end");
            probe_start("closes");
            probe_u32("n", (DWORD) q27_closes);
            probe_end();
            probe_phase("close");
            q27_park_pointer();
            DestroyWindow(q27_b);
            DestroyWindow(q27_a);
            return;
    }
}

static LRESULT CALLBACK q27_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q27_a == NULL) {
        probe_name_window(window, "a");
    }
    q27_depth++;
    probe_trace(q27_dispatching && q27_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q27_TIMER) {
        q27_in_tick = 1;
        q27_tick();
        q27_in_tick = 0;
        if (q27_script == Q27_SCRIPT_NONE) {
            q27_arm();
        }
        result = 0;
    } else if (message == WM_TIMER && wparam == Q27_WATCHDOG) {
        q27_watchdog();
        result = 0;
    } else if (message == WM_ENTERIDLE) {
        q27_idle_of(window, wparam, lparam);
        result = 0;
    } else if (message == WM_CLOSE) {
        /* Refused, so that every way of closing can be tried on one window. */
        q27_closes++;
        result = 0;
    } else {
        q27_loop_edges(message);
        if (message == WM_DESTROY && window == q27_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q27_depth--;
    return result;
}

static int q27_register(HINSTANCE instance)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q27_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = "Q27KMENU";
    window_class.lpszClassName = "W95T_Q27";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q27B";
    return RegisterClassA(&window_class) != 0;
}

void w95t_entry(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    BOOL got;
    int registered;

    probe_begin("Q27KMENU");
    probe_trace_mouse(1);
    registered = q27_register(instance);
    q27_park_pointer();

    probe_phase("create");
    q27_a = CreateWindowExA(0, "W95T_Q27", "Q27A", WS_OVERLAPPEDWINDOW, 40, 40, 360, 260, NULL,
                            NULL, instance, NULL);
    q27_b = CreateWindowExA(0, "W95T_Q27B", "Q27B", WS_OVERLAPPEDWINDOW, 420, 40, 200, 150, NULL,
                            NULL, instance, NULL);
    probe_name_window(q27_b, "b");
    q27_bar = GetMenu(q27_a);
    probe_check(registered && q27_a != NULL && q27_b != NULL && q27_bar != NULL, "created");
    if (!registered || q27_a == NULL || q27_b == NULL || q27_bar == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q27_b, SW_SHOW);
    UpdateWindow(q27_b);
    ShowWindow(q27_a, SW_SHOW);
    UpdateWindow(q27_a);
    q27_begin("settle", Q27_SCRIPT_NONE);
    q27_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q27_dispatching = 1;
        DispatchMessageA(&message);
        q27_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q27_a) && !IsWindow(q27_b), "closed");
    probe_finish();
}
