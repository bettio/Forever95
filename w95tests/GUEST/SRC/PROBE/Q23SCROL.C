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
 * A window's own scroll bars, as Notepad's text box has them: window p is a
 * WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL at 40,40 320x240 whose class
 * has CS_DBLCLKS. Its window procedure scrolls as a program does: each
 * WM_VSCROLL and WM_HSCROLL moves the position by a line, a page or to the
 * thumb, and says where it went. Every message p receives is traced, and
 * every one GetMessageA returns, mouse messages included: the probe places
 * the pointer itself.
 *
 * Each tick of a timer does one step:
 *   - created: the client, the bars' geometry, what GetScrollInfo,
 *     GetScrollRange and GetScrollPos answer for a new window, the scroll
 *     and double-click metrics, and the bars' pixels;
 *   - range, pos, info, clamp, page0, pagebig, disablenoscroll, range0:
 *     SetScrollRange, SetScrollPos and SetScrollInfo, their answers and what
 *     they leave, a column through the vertical bar after each, and the
 *     client when a bar comes or goes;
 *   - enable and show: EnableScrollBar and ShowScrollBar, their answers, and
 *     the arrows' pixels when disabled;
 *   - hittest: WM_NCHITTEST over both bars, the size box and their edges;
 *   - frames: DrawFrameControl(DFC_SCROLL) for each arrow, the size grip and
 *     the combo box arrow, normal, pushed, inactive and flat, read back one
 *     pixel wider on every side;
 *   - arrow_click, arrow_hold, page_hold, thumb_drag, hbar_click,
 *     disabled_click: gestures with mouse_event. A held press is driven from
 *     inside the bar's own loop: each WM_VSCROLL counts, reads the bar at
 *     some point, and queues the release or the next move. That loop
 *     dispatches the step timer too, so the next step waits for the loop's
 *     SB_ENDSCROLL. A watchdog thread releases the button after 4 seconds,
 *     should the loop wait for more than it was given, and says so;
 *   - dbl_client, apart, dbl_arrow, dbl_caption: double-clicks on the
 *     client, two clicks too far apart, a double-click on an arrow and one
 *     on the caption.
 * Pixels are one character each, with Q15NCWIN's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Times between repeats are on "tick" lines; they depend on the machine.
 */

#include "PROBE.H"

#define Q23_SCREEN_W 640
#define Q23_SCREEN_H 480
#define Q23_TICK_MS 300
#define Q23_TIMER 1
#define Q23_WATCHDOG_MS 4000
#define Q23_HOLD_LIMIT_MS 6000

/* Newer than the VC++ 2.0 headers; USER32.LIB has the functions. */
#define Q23_SIF_RANGE 0x0001
#define Q23_SIF_PAGE 0x0002
#define Q23_SIF_POS 0x0004
#define Q23_SIF_DISABLENOSCROLL 0x0008
#define Q23_SIF_TRACKPOS 0x0010
#define Q23_SIF_ALL 0x0017
#define Q23_DFC_SCROLL 3
#define Q23_DFCS_SCROLLUP 0x0000
#define Q23_DFCS_SCROLLDOWN 0x0001
#define Q23_DFCS_SCROLLLEFT 0x0002
#define Q23_DFCS_SCROLLRIGHT 0x0003
#define Q23_DFCS_SCROLLCOMBOBOX 0x0005
#define Q23_DFCS_SCROLLSIZEGRIP 0x0008
#define Q23_DFCS_INACTIVE 0x0100
#define Q23_DFCS_PUSHED 0x0200
#define Q23_DFCS_FLAT 0x4000

typedef struct Q23ScrollInfo
{
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} Q23ScrollInfo;

__declspec(dllimport) int WINAPI SetScrollInfo(HWND window, int bar, const Q23ScrollInfo *info,
                                               BOOL redraw);
__declspec(dllimport) BOOL WINAPI GetScrollInfo(HWND window, int bar, Q23ScrollInfo *info);
__declspec(dllimport) BOOL WINAPI DrawFrameControl(HDC dc, RECT *rect, UINT type, UINT state);

/* What a press in progress waits for, and does, inside the bar's loop. */
#define Q23_GESTURE_NONE 0
#define Q23_GESTURE_ARROW 1
#define Q23_GESTURE_PAGE 2
#define Q23_GESTURE_THUMB 3

static HWND q23_p;
static int q23_depth;
static int q23_dispatching;
static DWORD q23_step;
static int q23_gesture;
static int q23_held;
static DWORD q23_count;
static DWORD q23_start_tick;
static DWORD q23_last_tick;
static POINT q23_pointer;
static DWORD q23_serial;
static volatile DWORD q23_live;
static volatile DWORD q23_fired;

/* Where the bars are in p's window, from its client. */
static RECT q23_window;
static POINT q23_client_origin;
static RECT q23_client;

static DWORD q23_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q23_move(long x, long y)
{
    q23_pointer.x = x;
    q23_pointer.y = y;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q23_absolute(x, Q23_SCREEN_W),
                q23_absolute(y, Q23_SCREEN_H), 0, 0);
}

static void q23_button(int down)
{
    mouse_event(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q23_click(long x, long y)
{
    q23_move(x, y);
    q23_button(1);
    q23_button(0);
}

static void q23_double_click(long x, long y)
{
    q23_click(x, y);
    q23_button(1);
    q23_button(0);
}

/* The release the watchdog sends if a held press is still held. */
static DWORD WINAPI q23_watchdog(LPVOID parameter)
{
    DWORD serial = (DWORD) parameter;

    Sleep(Q23_WATCHDOG_MS);
    if (q23_live == serial) {
        q23_live = 0;
        q23_fired = serial;
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    return 0;
}

static void q23_press(int gesture, long x, long y)
{
    HANDLE thread;
    DWORD id;

    q23_gesture = gesture;
    q23_held = 1;
    q23_count = 0;
    q23_serial++;
    q23_live = q23_serial;
    q23_start_tick = GetTickCount();
    q23_last_tick = q23_start_tick;
    thread = CreateThread(NULL, 0, q23_watchdog, (LPVOID) q23_serial, 0, &id);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    q23_move(x, y);
    q23_button(1);
}

static void q23_release(void)
{
    q23_live = 0;
    q23_gesture = Q23_GESTURE_NONE;
    q23_button(0);
}

/* ---- pixels ---------------------------------------------------------------- */

typedef struct Q23Colour
{
    COLORREF colour;
    char code;
} Q23Colour;

static const Q23Colour q23_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q23_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q23_colours) / sizeof(q23_colours[0]); index++) {
        if (q23_colours[index].colour == colour) {
            return q23_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q23_FIELD 24
#define Q23_CHUNK 72

/*
 * Rows top..bottom-1 of columns left..left+count-1 of @p dc, one character a
 * pixel. A row wider than a line is written as several, each with the column
 * it starts at.
 */
static void q23_pixels(HDC dc, const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q23_FIELD + 1];
    long y;
    long chunk;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        for (chunk = 0; chunk < count; chunk += Q23_CHUNK) {
            long width = count - chunk < Q23_CHUNK ? count - chunk : Q23_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q23_FIELD) {
                for (index = 0; index < Q23_FIELD && start + index < width; index++) {
                    COLORREF colour = GetPixel(dc, left + chunk + start + index, y);

                    field[index] = q23_colour_char(colour);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = colour;
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / Q23_FIELD], field);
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

static DWORD q23_put_count(char *text, DWORD length, DWORD count)
{
    char digits[12];
    int number = 0;

    do {
        digits[number++] = (char) ('0' + count % 10);
        count /= 10;
    } while (count != 0);
    while (number > 0) {
        text[length++] = digits[--number];
    }
    return length;
}

#define Q23_RUNS_CAP 400

/*
 * A line of pixels from (x, y), @p length of them, stepping by (dx, dy), as
 * runs "<colour><count>", two 24-character values to a trace line.
 */
static void q23_runs(HDC dc, const char *name, long x, long y, long dx, long dy, long length)
{
    static char runs[Q23_RUNS_CAP + 16];
    DWORD used = 0;
    long done = 0;
    DWORD part = 0;
    DWORD start;

    while (done < length && used < Q23_RUNS_CAP) {
        char code = q23_colour_char(GetPixel(dc, x + dx * done, y + dy * done));
        DWORD count = 0;

        while (done < length && q23_colour_char(GetPixel(dc, x + dx * done, y + dy * done)) == code) {
            done++;
            count++;
        }
        runs[used++] = code;
        used = q23_put_count(runs, used, count);
    }
    for (start = 0; start < used; start += 48) {
        static const char *const keys[] = {"r0", "r1"};
        char field[25];
        DWORD offset;
        DWORD index;

        probe_start("run");
        probe_str("f", name);
        probe_u32("part", part++);
        for (offset = start; offset < start + 48 && offset < used; offset += 24) {
            for (index = 0; index < 24 && offset + index < used && offset + index < start + 48;
                 index++) {
                field[index] = runs[offset + index];
            }
            field[index] = '\0';
            probe_str(keys[(offset - start) / 24], field);
        }
        probe_end();
    }
}

/* ---- the bars ------------------------------------------------------------- */

/* p's client and window rectangles, and where the client sits in the window. */
static void q23_geometry(const char *at)
{
    POINT origin;

    GetWindowRect(q23_p, &q23_window);
    GetClientRect(q23_p, &q23_client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q23_p, &origin);
    q23_client_origin.x = origin.x - q23_window.left;
    q23_client_origin.y = origin.y - q23_window.top;
    probe_start("geometry");
    probe_str("at", at);
    probe_rect("window", &q23_window);
    probe_rect("client", &q23_client);
    probe_point("origin", q23_client_origin.x, q23_client_origin.y);
    probe_end();
}

/* The vertical bar's column x and its top, in window coordinates. */
static long q23_vbar_x(void)
{
    return q23_client_origin.x + q23_client.right;
}

static long q23_hbar_y(void)
{
    return q23_client_origin.y + q23_client.bottom;
}

static void q23_info(const char *at, int bar)
{
    Q23ScrollInfo info;
    BOOL result;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q23_SIF_ALL;
    result = GetScrollInfo(q23_p, bar, &info);
    probe_start("info");
    probe_str("at", at);
    probe_str("bar", bar == SB_VERT ? "v" : "h");
    probe_u32("r", (DWORD) result);
    probe_s32("min", info.nMin);
    probe_s32("max", info.nMax);
    probe_u32("page", info.nPage);
    probe_s32("pos", info.nPos);
    probe_s32("track", info.nTrackPos);
    probe_end();
}

static void q23_old_api(const char *at, int bar)
{
    int low = -1;
    int high = -1;

    GetScrollRange(q23_p, bar, &low, &high);
    probe_start("old");
    probe_str("at", at);
    probe_str("bar", bar == SB_VERT ? "v" : "h");
    probe_s32("min", (long) low);
    probe_s32("max", (long) high);
    probe_s32("pos", (long) GetScrollPos(q23_p, bar));
    probe_end();
}

static void q23_column(const char *at)
{
    HDC dc = GetWindowDC(q23_p);

    q23_runs(dc, at, q23_vbar_x() + 8, q23_client_origin.y, 0, 1, q23_client.bottom);
    ReleaseDC(q23_p, dc);
}

static void q23_vbar_strip(const char *at, long top, long bottom)
{
    HDC dc = GetWindowDC(q23_p);

    q23_pixels(dc, at, q23_vbar_x(), 16, q23_client_origin.y + top, q23_client_origin.y + bottom);
    ReleaseDC(q23_p, dc);
}

static void q23_bars_pixels(const char *at)
{
    char name[24];
    DWORD length = 0;
    HDC dc;

    while (at[length] != '\0' && length < 16) {
        name[length] = at[length];
        length++;
    }
    name[length] = '_';
    name[length + 2] = '\0';
    dc = GetWindowDC(q23_p);
    name[length + 1] = 'v';
    q23_pixels(dc, name, q23_vbar_x(), 16, q23_client_origin.y,
               q23_client_origin.y + q23_client.bottom);
    name[length + 1] = 'h';
    q23_pixels(dc, name, q23_client_origin.x, 40, q23_hbar_y(), q23_hbar_y() + 16);
    name[length + 1] = 'H';
    q23_pixels(dc, name, q23_client_origin.x + q23_client.right - 40, 40, q23_hbar_y(),
               q23_hbar_y() + 16);
    name[length + 1] = 'x';
    q23_pixels(dc, name, q23_vbar_x(), 16, q23_hbar_y(), q23_hbar_y() + 16);
    q23_runs(dc, "hrow", q23_client_origin.x, q23_hbar_y() + 8, 1, 0, q23_client.right);
    ReleaseDC(q23_p, dc);
}

/*
 * A line for what a call answered. The call is made before the line starts:
 * one that shows or hides a bar sends p WM_SIZE and the rest, whose trace
 * lines would otherwise be written over the half-built one.
 */
static void q23_answer(const char *name, const char *key, long value)
{
    probe_start(name);
    probe_s32(key, value);
    probe_end();
}

static void q23_set(const char *at, int bar, UINT mask, int low, int high, UINT page, int pos)
{
    Q23ScrollInfo info;
    long result;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.nMin = low;
    info.nMax = high;
    info.nPage = page;
    info.nPos = pos;
    result = (long) SetScrollInfo(q23_p, bar, &info, TRUE);
    probe_start("setinfo");
    probe_str("at", at);
    probe_hex("mask", mask);
    probe_s32("r", result);
    probe_end();
}

/* ---- steps ---------------------------------------------------------------- */

static int q23_created(void)
{
    static const int metrics[] = {SM_CXVSCROLL, SM_CYHSCROLL, SM_CYVSCROLL, SM_CXHSCROLL,
                                  SM_CYVTHUMB,  SM_CXHTHUMB,  SM_CXDOUBLECLK, SM_CYDOUBLECLK};
    DWORD index;

    probe_phase("created");
    q23_geometry("created");
    q23_info("created", SB_VERT);
    q23_info("created", SB_HORZ);
    q23_old_api("created", SB_VERT);
    q23_old_api("created", SB_HORZ);
    probe_start("metrics");
    for (index = 0; index < sizeof(metrics) / sizeof(metrics[0]); index++) {
        char key[4];

        key[0] = 'm';
        key[1] = (char) ('0' + index);
        key[2] = '\0';
        probe_s32(key, (long) GetSystemMetrics(metrics[index]));
    }
    probe_u32("dblclk", (DWORD) GetDoubleClickTime());
    probe_end();
    q23_bars_pixels("created");
    return 1;
}

static int q23_range(void)
{
    probe_phase("range");
    q23_answer("setrange", "r", (long) SetScrollRange(q23_p, SB_VERT, 0, 50, TRUE));
    q23_info("range", SB_VERT);
    q23_column("range");

    probe_phase("pos");
    q23_answer("setpos", "r", (long) SetScrollPos(q23_p, SB_VERT, 25, TRUE));
    q23_info("pos", SB_VERT);
    q23_column("pos");

    probe_phase("info");
    q23_set("info", SB_VERT, Q23_SIF_RANGE | Q23_SIF_PAGE | Q23_SIF_POS, 0, 99, 25, 10);
    q23_info("info", SB_VERT);
    q23_old_api("info", SB_VERT);
    q23_column("info");
    q23_vbar_strip("info_v", 0, q23_client.bottom);

    probe_phase("clamp");
    q23_set("clamp", SB_VERT, Q23_SIF_POS, 0, 0, 0, 90);
    q23_info("clamp", SB_VERT);
    q23_column("clamp");

    probe_phase("page0");
    q23_set("page0", SB_VERT, Q23_SIF_PAGE, 0, 0, 0, 0);
    q23_info("page0", SB_VERT);
    q23_column("page0");
    return 1;
}

static int q23_pagebig(void)
{
    probe_phase("pagebig");
    q23_set("pagebig", SB_VERT, Q23_SIF_PAGE, 0, 0, 100, 0);
    q23_info("pagebig", SB_VERT);
    q23_geometry("pagebig");

    probe_phase("disablenoscroll");
    q23_set("disablenoscroll", SB_VERT, Q23_SIF_PAGE | Q23_SIF_DISABLENOSCROLL, 0, 0, 100, 0);
    q23_info("disablenoscroll", SB_VERT);
    q23_geometry("disablenoscroll");
    q23_column("disablenoscroll");
    q23_vbar_strip("disablenoscroll_v", 0, 20);

    probe_phase("restore");
    q23_set("restore", SB_VERT, Q23_SIF_ALL, 0, 99, 25, 10);
    q23_info("restore", SB_VERT);
    q23_geometry("restore");
    return 1;
}

static int q23_range0(void)
{
    probe_phase("range0");
    q23_answer("setrange", "r", (long) SetScrollRange(q23_p, SB_HORZ, 0, 0, TRUE));
    q23_info("range0", SB_HORZ);
    q23_geometry("range0");

    probe_phase("range100");
    q23_answer("setrange", "r", (long) SetScrollRange(q23_p, SB_HORZ, 0, 100, TRUE));
    q23_info("range100", SB_HORZ);
    q23_geometry("range100");
    return 1;
}

static int q23_enable(void)
{
    DWORD first;
    DWORD second;

    probe_phase("disable_both");
    first = (DWORD) EnableScrollBar(q23_p, SB_VERT, ESB_DISABLE_BOTH);
    second = (DWORD) EnableScrollBar(q23_p, SB_VERT, ESB_DISABLE_BOTH);
    probe_start("enable");
    probe_u32("both", first);
    probe_u32("again", second);
    probe_end();
    q23_info("disable_both", SB_VERT);
    q23_vbar_strip("disabled_top", 0, 18);
    q23_vbar_strip("disabled_bottom", q23_client.bottom - 18, q23_client.bottom);
    q23_column("disabled");

    probe_phase("disable_up");
    first = (DWORD) EnableScrollBar(q23_p, SB_VERT, ESB_ENABLE_BOTH);
    second = (DWORD) EnableScrollBar(q23_p, SB_VERT, ESB_DISABLE_UP);
    probe_start("enable");
    probe_u32("enable", first);
    probe_u32("up", second);
    probe_end();
    q23_vbar_strip("up_off_top", 0, 18);
    q23_vbar_strip("up_off_bottom", q23_client.bottom - 18, q23_client.bottom);

    probe_phase("enable_both");
    q23_answer("enable", "enable", (long) EnableScrollBar(q23_p, SB_VERT, ESB_ENABLE_BOTH));
    q23_column("enabled");
    return 1;
}

static int q23_show(void)
{
    probe_phase("hide_v");
    q23_answer("show", "r", (long) ShowScrollBar(q23_p, SB_VERT, FALSE));
    q23_geometry("hide_v");
    q23_info("hide_v", SB_VERT);
    probe_phase("show_v");
    q23_answer("show", "r", (long) ShowScrollBar(q23_p, SB_VERT, TRUE));
    q23_geometry("show_v");
    probe_phase("hide_both");
    q23_answer("show", "r", (long) ShowScrollBar(q23_p, SB_BOTH, FALSE));
    q23_geometry("hide_both");
    probe_phase("show_both");
    q23_answer("show", "r", (long) ShowScrollBar(q23_p, SB_BOTH, TRUE));
    q23_geometry("show_both");
    return 1;
}

typedef struct Q23Spot
{
    const char *name;
    int from_vbar;
    long dx;
    long dy;
} Q23Spot;

static int q23_hittest(void)
{
    /* x and y from the v-bar's left and the client's top, or the h-bar's top. */
    static const Q23Spot spots[] = {
        {"v_top", 1, 8, 2},       {"v_arrow", 1, 8, 8},      {"v_mid", 1, 8, 90},
        {"v_left", 1, 0, 90},     {"v_right", 1, 15, 90},    {"client_edge", 1, -1, 90},
        {"frame", 1, 16, 90},     {"h_arrow", 0, 8, 8},      {"h_mid", 0, 120, 8},
        {"h_top", 0, 120, 0},     {"h_bottom", 0, 120, 15},  {"box", 2, 8, 8},
        {"box_corner", 2, 15, 15}, {"box_origin", 2, 0, 0},
    };
    DWORD index;

    probe_phase("hittest");
    q23_geometry("hittest");
    for (index = 0; index < sizeof(spots) / sizeof(spots[0]); index++) {
        long x;
        long y;
        LRESULT hit;

        if (spots[index].from_vbar == 1) {
            x = q23_window.left + q23_vbar_x() + spots[index].dx;
            y = q23_window.top + q23_client_origin.y + spots[index].dy;
        } else if (spots[index].from_vbar == 0) {
            x = q23_window.left + q23_client_origin.x + spots[index].dx;
            y = q23_window.top + q23_hbar_y() + spots[index].dy;
        } else {
            x = q23_window.left + q23_vbar_x() + spots[index].dx;
            y = q23_window.top + q23_hbar_y() + spots[index].dy;
        }
        hit = SendMessageA(q23_p, WM_NCHITTEST, 0, MAKELPARAM(x, y));
        probe_start("hit");
        probe_str("at", spots[index].name);
        probe_s32("r", (long) hit);
        probe_end();
    }
    return 1;
}

typedef struct Q23Frame
{
    const char *name;
    UINT state;
} Q23Frame;

static int q23_frames(void)
{
    static const Q23Frame frames[] = {
        {"up", Q23_DFCS_SCROLLUP},
        {"up.pushed", Q23_DFCS_SCROLLUP | Q23_DFCS_PUSHED},
        {"up.inactive", Q23_DFCS_SCROLLUP | Q23_DFCS_INACTIVE},
        {"up.flat", Q23_DFCS_SCROLLUP | Q23_DFCS_FLAT},
        {"down", Q23_DFCS_SCROLLDOWN},
        {"down.pushed", Q23_DFCS_SCROLLDOWN | Q23_DFCS_PUSHED},
        {"down.inactive", Q23_DFCS_SCROLLDOWN | Q23_DFCS_INACTIVE},
        {"left", Q23_DFCS_SCROLLLEFT},
        {"left.pushed", Q23_DFCS_SCROLLLEFT | Q23_DFCS_PUSHED},
        {"left.inactive", Q23_DFCS_SCROLLLEFT | Q23_DFCS_INACTIVE},
        {"right", Q23_DFCS_SCROLLRIGHT},
        {"right.pushed", Q23_DFCS_SCROLLRIGHT | Q23_DFCS_PUSHED},
        {"right.inactive", Q23_DFCS_SCROLLRIGHT | Q23_DFCS_INACTIVE},
        {"combo", Q23_DFCS_SCROLLCOMBOBOX},
        {"combo.pushed", Q23_DFCS_SCROLLCOMBOBOX | Q23_DFCS_PUSHED},
        {"combo.inactive", Q23_DFCS_SCROLLCOMBOBOX | Q23_DFCS_INACTIVE},
        {"grip", Q23_DFCS_SCROLLSIZEGRIP},
        {"up.17", Q23_DFCS_SCROLLUP},
    };
    HDC dc = GetDC(q23_p);
    HBRUSH teal = CreateSolidBrush(RGB(0, 128, 128));
    DWORD index;

    probe_phase("frames");
    for (index = 0; index < sizeof(frames) / sizeof(frames[0]); index++) {
        RECT cell;
        RECT drawn;
        long size = index + 1 == sizeof(frames) / sizeof(frames[0]) ? 17 : 16;
        BOOL result;

        cell.left = 2 + (long) (index % 12) * 22;
        cell.top = 2 + (long) (index / 12) * 22;
        cell.right = cell.left + size + 2;
        cell.bottom = cell.top + size + 2;
        FillRect(dc, &cell, teal);
        drawn.left = cell.left + 1;
        drawn.top = cell.top + 1;
        drawn.right = drawn.left + size;
        drawn.bottom = drawn.top + size;
        result = DrawFrameControl(dc, &drawn, Q23_DFC_SCROLL, frames[index].state);
        probe_start("dfc");
        probe_str("f", frames[index].name);
        probe_hex("state", frames[index].state);
        probe_u32("r", (DWORD) result);
        probe_s32("dl", drawn.left - cell.left - 1);
        probe_s32("dt", drawn.top - cell.top - 1);
        probe_s32("dr", drawn.right - cell.left - 1 - size);
        probe_s32("db", drawn.bottom - cell.top - 1 - size);
        probe_end();
        q23_pixels(dc, frames[index].name, cell.left, size + 2, cell.top, cell.top + size + 2);
    }
    DeleteObject(teal);
    ReleaseDC(q23_p, dc);
    InvalidateRect(q23_p, NULL, TRUE);
    return 1;
}

/* Screen points of the bars' parts. */
static long q23_screen_vbar_x(void)
{
    return q23_window.left + q23_vbar_x() + 8;
}

static long q23_screen_top(void)
{
    return q23_window.top + q23_client_origin.y;
}

static int q23_arrow_click(void)
{
    probe_phase("arrow_click");
    q23_set("arrow_click", SB_VERT, Q23_SIF_ALL, 0, 99, 25, 10);
    q23_geometry("arrow_click");
    q23_count = 0;
    q23_click(q23_screen_vbar_x(), q23_screen_top() + q23_client.bottom - 8);
    return 1;
}

static void q23_after(const char *at)
{
    probe_start("after");
    probe_str("at", at);
    probe_u32("count", q23_count);
    probe_u32("watchdog", q23_fired != 0 ? 1 : 0);
    probe_end();
    q23_fired = 0;
    q23_info(at, SB_VERT);
    q23_info(at, SB_HORZ);
}

static int q23_arrow_hold(void)
{
    q23_after("arrow_click");
    probe_phase("arrow_hold");
    q23_press(Q23_GESTURE_ARROW, q23_screen_vbar_x(), q23_screen_top() + q23_client.bottom - 8);
    return 1;
}

static int q23_page_hold(void)
{
    q23_after("arrow_hold");
    probe_phase("page_hold");
    q23_set("page_hold", SB_VERT, Q23_SIF_POS, 0, 0, 0, 0);
    q23_column("page_hold_before");
    q23_press(Q23_GESTURE_PAGE, q23_screen_vbar_x(), q23_screen_top() + q23_client.bottom - 22);
    return 1;
}

static int q23_thumb_drag(void)
{
    long track;

    q23_after("page_hold");
    probe_phase("thumb_drag");
    q23_set("thumb_drag", SB_VERT, Q23_SIF_ALL, 0, 99, 50, 0);
    q23_column("thumb_before");
    track = q23_client.bottom - 32;
    q23_press(Q23_GESTURE_THUMB, q23_screen_vbar_x(), q23_screen_top() + 16 + track / 4);
    q23_move(q23_pointer.x, q23_pointer.y + 10);
    return 1;
}

static int q23_hbar_click(void)
{
    q23_after("thumb_drag");
    q23_column("thumb_after");
    probe_phase("hbar_click");
    q23_set("hbar_click", SB_HORZ, Q23_SIF_ALL, 0, 99, 25, 10);
    q23_count = 0;
    q23_click(q23_window.left + q23_client_origin.x + q23_client.right - 8,
              q23_window.top + q23_hbar_y() + 8);
    return 1;
}

static int q23_disabled_click(void)
{
    q23_after("hbar_click");
    probe_phase("disabled_click");
    EnableScrollBar(q23_p, SB_VERT, ESB_DISABLE_BOTH);
    q23_count = 0;
    q23_click(q23_screen_vbar_x(), q23_screen_top() + q23_client.bottom - 8);
    return 1;
}

static int q23_dbl_client(void)
{
    q23_after("disabled_click");
    EnableScrollBar(q23_p, SB_VERT, ESB_ENABLE_BOTH);
    probe_phase("dbl_client");
    q23_double_click(q23_window.left + q23_client_origin.x + 100,
                     q23_window.top + q23_client_origin.y + 100);
    return 1;
}

static int q23_apart(void)
{
    probe_phase("apart");
    q23_click(q23_window.left + q23_client_origin.x + 100, q23_window.top + q23_client_origin.y + 100);
    q23_click(q23_window.left + q23_client_origin.x + 108, q23_window.top + q23_client_origin.y + 100);
    return 1;
}

static int q23_dbl_arrow(void)
{
    probe_phase("dbl_arrow");
    q23_set("dbl_arrow", SB_VERT, Q23_SIF_ALL, 0, 99, 25, 10);
    q23_count = 0;
    q23_double_click(q23_screen_vbar_x(), q23_screen_top() + q23_client.bottom - 8);
    return 1;
}

static int q23_dbl_caption(void)
{
    q23_after("dbl_arrow");
    probe_phase("dbl_caption");
    q23_double_click(q23_window.left + 100, q23_window.top + 12);
    return 1;
}

static int q23_restore(void)
{
    probe_start("zoomed");
    probe_u32("r", (DWORD) IsZoomed(q23_p));
    probe_end();
    q23_geometry("dbl_caption");
    probe_phase("restore_window");
    ShowWindow(q23_p, SW_RESTORE);
    q23_geometry("restore_window");
    return 1;
}

static int q23_destroy(void)
{
    probe_phase("destroy");
    q23_move(Q23_SCREEN_W - 1, Q23_SCREEN_H - 1);
    KillTimer(q23_p, Q23_TIMER);
    DestroyWindow(q23_p);
    return 1;
}

typedef int (*Q23Step)(void);

static const Q23Step q23_steps[] = {
    q23_created,     q23_range,      q23_pagebig,        q23_range0,     q23_enable,
    q23_show,        q23_hittest,    q23_frames,         q23_arrow_click, q23_arrow_hold,
    q23_page_hold,   q23_thumb_drag, q23_hbar_click,     q23_disabled_click,
    q23_dbl_client,  q23_apart,      q23_dbl_arrow,      q23_dbl_caption, q23_restore,
    q23_destroy,
};

static void q23_tick(void)
{
    /*
     * The bar's own loop dispatches this timer while a press is held, so no
     * step may start until the loop has said SB_ENDSCROLL. The limit is for a
     * press that never reached a bar, whose loop then never ends one.
     */
    if (q23_held && GetTickCount() - q23_start_tick < Q23_HOLD_LIMIT_MS) {
        return;
    }
    q23_held = 0;
    q23_gesture = Q23_GESTURE_NONE;
    if (q23_step < sizeof(q23_steps) / sizeof(q23_steps[0]) && q23_steps[q23_step]()) {
        q23_step++;
    }
}

/* ---- what the program does with a scroll message -------------------------------- */

static void q23_gesture_step(int bar, UINT code)
{
    DWORD now = GetTickCount();

    if (q23_gesture == Q23_GESTURE_NONE || bar != SB_VERT || code == SB_ENDSCROLL) {
        return;
    }
    probe_start("tick");
    probe_u32("n", q23_count);
    probe_u32("since_press", now - q23_start_tick);
    probe_u32("since_last", now - q23_last_tick);
    probe_end();
    q23_last_tick = now;
    switch (q23_gesture) {
        case Q23_GESTURE_ARROW:
            if (code == SB_LINEDOWN && q23_count == 4) {
                q23_vbar_strip("held_arrow", q23_client.bottom - 18, q23_client.bottom);
                q23_release();
            }
            break;

        case Q23_GESTURE_PAGE:
            if (code == SB_PAGEDOWN && q23_count == 2) {
                q23_column("held_page");
                q23_release();
            }
            break;

        case Q23_GESTURE_THUMB:
            if (code != SB_THUMBTRACK) {
                break;
            }
            if (q23_count == 1) {
                q23_move(q23_pointer.x, q23_pointer.y + 10);
            } else if (q23_count == 2) {
                q23_move(q23_pointer.x - 150, q23_pointer.y);
            } else if (q23_count == 3) {
                q23_move(q23_pointer.x + 150, q23_pointer.y + 10);
            } else if (q23_count == 4) {
                q23_column("held_thumb");
                q23_release();
            }
            break;

        default:
            break;
    }
}

static void q23_scrolled(int bar, WPARAM wparam)
{
    Q23ScrollInfo info;
    UINT code = LOWORD(wparam);
    long position;
    long page;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q23_SIF_ALL;
    GetScrollInfo(q23_p, bar, &info);
    page = info.nPage != 0 ? (long) info.nPage : 10;
    position = info.nPos;
    switch (code) {
        case SB_LINEUP:
            position--;
            break;
        case SB_LINEDOWN:
            position++;
            break;
        case SB_PAGEUP:
            position -= page;
            break;
        case SB_PAGEDOWN:
            position += page;
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            position = (long) (short) HIWORD(wparam);
            break;
        case SB_TOP:
            position = info.nMin;
            break;
        case SB_BOTTOM:
            position = info.nMax;
            break;
        default:
            break;
    }
    if (code != SB_ENDSCROLL) {
        long result = (long) SetScrollPos(q23_p, bar, (int) position, TRUE);

        q23_count++;
        probe_start("moved");
        probe_str("bar", bar == SB_VERT ? "v" : "h");
        probe_u32("code", code);
        probe_s32("from", info.nPos);
        probe_s32("track", info.nTrackPos);
        probe_s32("to", position);
        probe_s32("r", result);
        probe_end();
    } else {
        q23_held = 0;
    }
    q23_gesture_step(bar, code);
}

static LRESULT CALLBACK q23_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;

    q23_depth++;
    probe_trace(q23_dispatching && q23_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_TIMER && wparam == Q23_TIMER) {
        q23_tick();
    } else if (message == WM_VSCROLL) {
        q23_scrolled(SB_VERT, wparam);
    } else if (message == WM_HSCROLL) {
        q23_scrolled(SB_HORZ, wparam);
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
    } else {
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q23_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    BOOL got;

    probe_begin("Q23SCROL");
    probe_trace_mouse(1);
    q23_move(Q23_SCREEN_W - 1, Q23_SCREEN_H - 1);

    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = q23_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q23";
    RegisterClassA(&window_class);

    probe_phase("create");
    q23_p = CreateWindowExA(0, "W95T_Q23", "Q23", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL,
                            40, 40, 320, 240, NULL, NULL, instance, NULL);
    probe_check(q23_p != NULL, "created");
    if (q23_p == NULL) {
        probe_finish();
    }
    probe_name_window(q23_p, "p");
    probe_phase("show");
    ShowWindow(q23_p, SW_SHOW);
    UpdateWindow(q23_p);
    SetTimer(q23_p, Q23_TIMER, Q23_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q23_dispatching = 1;
        DispatchMessageA(&message);
        q23_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_finish();
}
