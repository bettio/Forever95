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
 * What a message box is and does, as the Calculator shows them: which
 * windows it is made of, where they are, what its owner is sent while it
 * is up, and what it answers. Window a is a WS_OVERLAPPEDWINDOW at 40,40
 * 360x240.
 *
 * A message box's loop sends its owner no WM_ENTERIDLE (Q20MENU's first run
 * waited on one), but it does dispatch the owner's timers. So each box is
 * driven by a second timer set before MessageBoxA: every tick of it reads
 * the box (the active window) and queues the next piece of the gesture with
 * keybd_event or mouse_event. A tick the script has nothing more for sends
 * Enter, so no box can stay up.
 *
 * Phases, each one box:
 *   - mb_ok: MB_OK, Enter;
 *   - mb_okcancel: MB_OKCANCEL | MB_ICONEXCLAMATION, Esc;
 *   - mb_hand: MB_ICONHAND, a click on OK;
 *   - mb_yesno: MB_YESNO | MB_ICONQUESTION, Esc (which it has no button
 *     for), then Enter;
 *   - mb_lines: two lines of text, Enter;
 *   - mb_owner_click: a click on the owner while the box is up, then Enter;
 *   - mb_calc: the Calculator's own box, Esc.
 * Pixels are one character each, with Q15NCWIN's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Text is drawn in the reference machine's font, so rows through it only
 * describe that machine; the frame and the buttons' edges do not.
 */

#include "PROBE.H"

#define Q21_SCREEN_W 640
#define Q21_SCREEN_H 480
#define Q21_TICK_MS 600
#define Q21_TIMER 1
#define Q21_BOX_TIMER 2
#define Q21_BOX_TICK_MS 300
#define Q21_TICKS_MAX 6

#define Q21_SCAN_ESCAPE 0x01
#define Q21_SCAN_RETURN 0x1C

static HWND q21_a;
static int q21_depth;
static int q21_dispatching;
static int q21_step;
static int q21_script;
static int q21_ticks;
static HWND q21_box_window;

static DWORD q21_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q21_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q21_absolute(x, Q21_SCREEN_W),
                q21_absolute(y, Q21_SCREEN_H), 0, 0);
}

static void q21_click(long x, long y)
{
    q21_move(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q21_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q21_escape(void)
{
    q21_key(VK_ESCAPE, Q21_SCAN_ESCAPE);
}

static void q21_enter(void)
{
    q21_key(VK_RETURN, Q21_SCAN_RETURN);
}

typedef struct Q21Colour
{
    COLORREF colour;
    char code;
} Q21Colour;

static const Q21Colour q21_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q21_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q21_colours) / sizeof(q21_colours[0]); index++) {
        if (q21_colours[index].colour == colour) {
            return q21_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q21_FIELD 24
#define Q21_CHUNK 72

/*
 * Rows top..bottom-1 of columns left..left+count-1 of @p dc. A row wider than
 * a line is written as several, each with the column it starts at.
 */
static void q21_pixels(HDC dc, const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q21_FIELD + 1];
    long y;
    long chunk;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        for (chunk = 0; chunk < count; chunk += Q21_CHUNK) {
            long width = count - chunk < Q21_CHUNK ? count - chunk : Q21_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q21_FIELD) {
                for (index = 0; index < Q21_FIELD && start + index < width; index++) {
                    COLORREF colour = GetPixel(dc, left + chunk + start + index, y);

                    field[index] = q21_colour_char(colour);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = colour;
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / Q21_FIELD], field);
            }
            probe_end();
            if (has_unknown) {
                probe_start("pxq");
                probe_str("f", name);
                probe_s32("y", y - top);
                probe_s32("x", chunk);
                probe_hex("c", (DWORD) unknown);
                probe_end();
            }
        }
    }
}

typedef struct Q21Item
{
    const char *name;
    int id;
} Q21Item;

static const Q21Item q21_box_items[] = {
    {"ok", IDOK}, {"cancel", IDCANCEL}, {"yes", IDYES},
    {"no", IDNO}, {"text", 0xFFFF},     {"icon", 20},
};

/* What a message box is made of, in its own coordinates. */
static void q21_box(HWND box, int full)
{
    RECT box_rect;
    RECT rect;
    char text[64];
    DWORD index;
    HDC dc;
    HWND focus = GetFocus();

    GetWindowRect(box, &box_rect);
    probe_start("box");
    probe_rect("rc", &box_rect);
    probe_str("is_a", box == q21_a ? "yes" : "no");
    probe_end();
    GetClientRect(box, &rect);
    probe_start("box_client");
    probe_rect("rc", &rect);
    probe_end();
    text[0] = '\0';
    GetWindowTextA(box, text, sizeof(text));
    probe_start("box_title");
    probe_str("t", text);
    probe_end();
    for (index = 0; index < sizeof(q21_box_items) / sizeof(q21_box_items[0]); index++) {
        HWND item = GetDlgItem(box, q21_box_items[index].id);

        if (item == NULL) {
            continue;
        }
        GetWindowRect(item, &rect);
        rect.left -= box_rect.left;
        rect.right -= box_rect.left;
        rect.top -= box_rect.top;
        rect.bottom -= box_rect.top;
        text[0] = '\0';
        GetWindowTextA(item, text, sizeof(text));
        probe_start("box_item");
        probe_str("i", q21_box_items[index].name);
        probe_rect("rc", &rect);
        probe_str("focus", item == focus ? "yes" : "no");
        probe_str("t", text);
        probe_end();
    }
    if (!full) {
        return;
    }
    dc = GetWindowDC(box);
    q21_pixels(dc, "box_top", 0, 72, 0, 26);
    q21_pixels(dc, "box_bottom", 0, box_rect.right - box_rect.left,
               box_rect.bottom - box_rect.top - 36, box_rect.bottom - box_rect.top);
    ReleaseDC(box, dc);
}

/* One tick of the box timer: what the phase's script does at this point. */
static void q21_box_tick(void)
{
    HWND box = GetActiveWindow();
    HWND button;
    RECT rect;

    q21_ticks++;
    probe_start("box_tick");
    probe_u32("n", (DWORD) q21_ticks);
    probe_window("active", box);
    probe_end();
    if (box != NULL && box != q21_a && q21_box_window == NULL) {
        q21_box_window = box;
    }
    if (q21_ticks > Q21_TICKS_MAX && q21_box_window != NULL) {
        /* Whatever the gesture did, the box must go. */
        PostMessageA(q21_box_window, WM_CLOSE, 0, 0);
        return;
    }
    if (box == NULL || box == q21_a) {
        q21_enter();
        return;
    }
    switch (q21_script * 16 + q21_ticks) {
        case 1 * 16 + 1:
            q21_box(box, 1);
            q21_enter();
            return;
        case 5 * 16 + 1:
            q21_box(box, 0);
            q21_enter();
            return;

        case 2 * 16 + 1:
            q21_box(box, 1);
            q21_escape();
            return;
        case 7 * 16 + 1:
            q21_box(box, 0);
            q21_escape();
            return;

        case 3 * 16 + 1:
            q21_box(box, 0);
            /* A box with one button numbers it IDCANCEL (mb_ok's line). */
            button = GetDlgItem(box, IDOK);
            if (button == NULL) {
                button = GetDlgItem(box, IDCANCEL);
            }
            if (button == NULL) {
                q21_enter();
                return;
            }
            GetWindowRect(button, &rect);
            q21_click(rect.left + 10, rect.top + 5);
            return;

        case 4 * 16 + 1:
            q21_box(box, 1);
            q21_escape();
            return;

        case 6 * 16 + 1:
            q21_box(box, 0);
            GetWindowRect(q21_a, &rect);
            q21_click(rect.left + 200, rect.top + 150);
            return;

        default:
            q21_box(box, 0);
            q21_enter();
            return;
    }
}

static void q21_message_box(const char *name, int script, const char *text, const char *title,
                            UINT type)
{
    int result;

    probe_phase(name);
    q21_script = script;
    q21_ticks = 0;
    q21_box_window = NULL;
    SetTimer(q21_a, Q21_BOX_TIMER, Q21_BOX_TICK_MS, NULL);
    result = MessageBoxA(q21_a, text, title, type);
    KillTimer(q21_a, Q21_BOX_TIMER);
    q21_script = 0;
    probe_start("mb");
    probe_hex("type", type);
    probe_s32("r", (long) result);
    probe_window("active", GetActiveWindow());
    probe_window("focus", GetFocus());
    probe_end();
}

static void q21_tick(void)
{
    KillTimer(q21_a, Q21_TIMER);
    q21_step++;
    switch (q21_step) {
        case 1:
            q21_message_box("mb_ok", 1, "Line one", "Q21 title", MB_OK);
            break;
        case 2:
            q21_message_box("mb_okcancel", 2, "Cannot open Clipboard.", "Calculator",
                            MB_OKCANCEL | MB_ICONEXCLAMATION);
            break;
        case 3:
            q21_message_box("mb_hand", 3, "Out of memory", "Q21 title", MB_OK | MB_ICONHAND);
            break;
        case 4:
            q21_message_box("mb_yesno", 4, "Yes or no?", "Q21 title",
                            MB_YESNO | MB_ICONQUESTION);
            break;
        case 5:
            q21_message_box("mb_lines", 5, "First line\nSecond, a much longer line of text",
                            "Q21 title", MB_OK);
            break;
        case 6:
            q21_message_box("mb_owner_click", 6, "Click the owner", "Q21 title", MB_OK);
            break;
        case 7:
            q21_message_box("mb_calc", 7, "Cannot start Help.", "Calculator",
                            MB_OK | MB_ICONHAND);
            break;
        default:
            probe_phase("close");
            q21_move(Q21_SCREEN_W - 1, Q21_SCREEN_H - 1);
            DestroyWindow(q21_a);
            return;
    }
    probe_phase("settle");
    SetTimer(q21_a, Q21_TIMER, Q21_TICK_MS, NULL);
}

static LRESULT CALLBACK q21_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q21_a == NULL) {
        probe_name_window(window, "a");
    }
    q21_depth++;
    probe_trace(q21_dispatching && q21_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        probe_start("paint");
        probe_window("window", window);
        probe_u32("erase", (DWORD) paint.fErase);
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q21_TIMER) {
        q21_tick();
        result = 0;
    } else if (message == WM_TIMER && wparam == Q21_BOX_TIMER) {
        if (q21_script != 0) {
            q21_box_tick();
        }
        result = 0;
    } else {
        if (message == WM_DESTROY && window == q21_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q21_depth--;
    return result;
}

static void q21_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q21_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BACKGROUND + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q21";
    RegisterClassA(&window_class);
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;

    probe_begin("Q21MBOX");
    probe_trace_mouse(1);
    q21_register();

    /* Out of the way of every window and every pixel the probe reads. */
    q21_move(Q21_SCREEN_W - 1, Q21_SCREEN_H - 1);

    probe_phase("create_a");
    q21_a = CreateWindowExA(0, "W95T_Q21", "Q21A", WS_OVERLAPPEDWINDOW, 40, 40, 360, 240, NULL,
                            NULL, GetModuleHandleA(NULL), NULL);
    probe_check(q21_a != NULL, "created");
    if (q21_a == NULL) {
        probe_finish();
    }
    probe_phase("show_a");
    ShowWindow(q21_a, SW_SHOW);
    UpdateWindow(q21_a);
    probe_phase("settle");
    SetTimer(q21_a, Q21_TIMER, Q21_TICK_MS, NULL);

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q21_dispatching = 1;
        DispatchMessageA(&message);
        q21_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q21_a), "closed");
    probe_finish();
}
