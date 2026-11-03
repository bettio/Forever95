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
 * The scroll bar as a control of its own, the SCROLLBAR class, and the focus
 * rectangle of a check box and a radio button.
 *
 * Window m (a WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN at 40,40 360x280 with a
 * white client) holds four bars it makes itself: h (SBS_HORZ | WS_TABSTOP,
 * 10,10 200x16), v (SBS_VERT, 230,10 16x150), x (SBS_SIZEBOX, 280,10 16x16)
 * and g (SBS_SIZEGRIP in the client's bottom right corner). Each is
 * subclassed, so that every message it is sent is traced under its name; the
 * SBM_ messages that carry a SCROLLINFO or a range also say what they carry.
 * m answers WM_CTLCOLORSCROLLBAR with DefWindowProcA's brush, a red one or
 * none, as each phase asks; its WM_HSCROLL and WM_VSCROLL either only say
 * what came, or move the bar as a program does.
 *
 * Trace kinds: S, D, G and R as in every probe, X for the dialog's DLGPROC.
 * WM_TIMER and the caret's WM_SYSTIMER are never traced: their count is the
 * clock's. Pointers in messages print as 1 (or 0), never their value.
 *
 * Each tick of the step timer does one step:
 *   - class: the system classes' GetClassInfoA and atoms;
 *   - align: bars made with each alignment style, where they end up;
 *   - initial: a new bar's state and pixels;
 *   - calls_range, calls_info, calls_bad: the scroll calls with SB_CTL, what
 *     reaches the bar, what they answer and leave;
 *   - sbm: the SBM_ messages sent straight to the bar;
 *   - esb, showbar, winenable: EnableScrollBar, ShowScrollBar and
 *     EnableWindow, with pixels;
 *   - brush_def, brush_red, brush_zero: the track in each brush;
 *   - short, thick: bars too short for two arrows, and thicker or thinner
 *     than the system's;
 *   - grip_px: the size box and grip, and WM_NCHITTEST on them;
 *   - arrow_pass ... box_press: presses with mouse_event, held ones driven
 *     from inside the bar's loop as Q23SCROL drives them;
 *   - keys_h, keys_v: a bar with the focus, its caret and its keys;
 *   - dlg, focus_rect: the dialog's bars, and the focus rectangles of a check
 *     box, a radio button and a label longer than its control;
 *   - notbar: the scroll calls with SB_CTL on a window that is no bar.
 * Pixels are one character each, with Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 */

#include "PROBE.H"

#define Q32_SCREEN_W 640
#define Q32_SCREEN_H 480
#define Q32_TICK_MS 500
#define Q32_TIMER 1
#define Q32_RELEASE_MS 4500
#define Q32_HOLD_LIMIT_MS 6000
#define Q32_LONG_BLINK 5000

/* Newer than the VC++ 2.0 headers, or spelled here to be sure of them. */
#define Q32_WM_SYSTIMER 0x0118
#define Q32_WM_STYLECHANGING 0x007C
#define Q32_WM_STYLECHANGED 0x007D
#define Q32_WM_CAPTURECHANGED 0x0215
#define Q32_WM_ENTERSIZEMOVE 0x0231
#define Q32_WM_EXITSIZEMOVE 0x0232
#define Q32_SBS_SIZEGRIP 0x0010L
#define Q32_SBM_SETSCROLLINFO 0x00E9
#define Q32_SBM_GETSCROLLINFO 0x00EA
#define Q32_SIF_RANGE 0x0001
#define Q32_SIF_PAGE 0x0002
#define Q32_SIF_POS 0x0004
#define Q32_SIF_DISABLENOSCROLL 0x0008
#define Q32_SIF_TRACKPOS 0x0010
#define Q32_SIF_ALL 0x0017

#define Q32_SCAN_ESCAPE 0x01
#define Q32_SCAN_HOME 0x47
#define Q32_SCAN_UP 0x48
#define Q32_SCAN_PRIOR 0x49
#define Q32_SCAN_LEFT 0x4B
#define Q32_SCAN_RIGHT 0x4D
#define Q32_SCAN_END 0x4F
#define Q32_SCAN_DOWN 0x50
#define Q32_SCAN_NEXT 0x51

#define Q32_ID_H 101
#define Q32_ID_V 102
#define Q32_ID_G 103
#define Q32_ID_X 104
#define Q32_ID_N 105
#define Q32_ID_CHECK 303
#define Q32_ID_RADIO 304
#define Q32_ID_LONG 305

typedef struct Q32ScrollInfo
{
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} Q32ScrollInfo;

__declspec(dllimport) int WINAPI SetScrollInfo(HWND window, int bar, const Q32ScrollInfo *info,
                                               BOOL redraw);
__declspec(dllimport) BOOL WINAPI GetScrollInfo(HWND window, int bar, Q32ScrollInfo *info);

/* What m's WM_CTLCOLORSCROLLBAR answers. */
#define Q32_BRUSH_DEFAULT 0
#define Q32_BRUSH_RED 1
#define Q32_BRUSH_ZERO 2

/* What a press in progress waits for, and does, inside the bar's loop. */
#define Q32_GESTURE_NONE 0
#define Q32_GESTURE_ARROW 1
#define Q32_GESTURE_PAGE 2
#define Q32_GESTURE_THUMB 3
#define Q32_GESTURE_SIZE 4

#define Q32_SUBCLASSED 8

static HINSTANCE q32_instance;
static HWND q32_m;
static HWND q32_h;
static HWND q32_v;
static HWND q32_g;
static HWND q32_x;
static HWND q32_d;
static HWND q32_k;
static HWND q32_r;
static const char *q32_next_name;
static HWND *q32_next_slot;
static DWORD q32_step;
static int q32_depth;
static int q32_dispatching;
static int q32_quiet;
static int q32_active;
static int q32_brush_mode;
static int q32_brush_told;
static HBRUSH q32_red;
static int q32_gesture;
static int q32_held;
static DWORD q32_count;
static DWORD q32_start_tick;
static POINT q32_pointer;
static DWORD q32_serial;
static volatile DWORD q32_live;
static volatile DWORD q32_fired;
static UINT q32_saved_blink;

static HWND q32_subclassed[Q32_SUBCLASSED];
static WNDPROC q32_originals[Q32_SUBCLASSED];
static DWORD q32_subclass_count;

/* ---- input ---------------------------------------------------------------- */

static DWORD q32_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q32_move(long x, long y)
{
    q32_pointer.x = x;
    q32_pointer.y = y;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q32_absolute(x, Q32_SCREEN_W),
                q32_absolute(y, Q32_SCREEN_H), 0, 0);
}

static void q32_button(int down)
{
    mouse_event(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q32_click(long x, long y)
{
    q32_move(x, y);
    q32_button(1);
    q32_button(0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q32_park(void)
{
    q32_move(Q32_SCREEN_W - 1, Q32_SCREEN_H - 1);
}

static void q32_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

/* The release a held press gets if nothing released it before. */
static DWORD WINAPI q32_release_thread(LPVOID parameter)
{
    DWORD serial = (DWORD) parameter;

    Sleep(Q32_RELEASE_MS);
    if (q32_live == serial) {
        q32_live = 0;
        q32_fired = serial;
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    return 0;
}

static void q32_press(int gesture, long x, long y)
{
    HANDLE thread;
    DWORD id;

    q32_gesture = gesture;
    q32_held = 1;
    q32_count = 0;
    q32_serial++;
    q32_live = q32_serial;
    q32_start_tick = GetTickCount();
    thread = CreateThread(NULL, 0, q32_release_thread, (LPVOID) q32_serial, 0, &id);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    q32_move(x, y);
    q32_button(1);
}

static void q32_release(void)
{
    q32_live = 0;
    q32_gesture = Q32_GESTURE_NONE;
    q32_button(0);
}

/* ---- pixels --------------------------------------------------------------- */

typedef struct Q32Colour
{
    COLORREF colour;
    char code;
} Q32Colour;

static const Q32Colour q32_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q32_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q32_colours) / sizeof(q32_colours[0]); index++) {
        if (q32_colours[index].colour == colour) {
            return q32_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q32_FIELD 24
#define Q32_CHUNK 72

/*
 * Rows top..bottom-1 of the screen's columns left..left+count-1, one
 * character a pixel; a row wider than a line is written as several, each with
 * the column it starts at.
 */
static void q32_pixels(const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q32_FIELD + 1];
    HDC dc = GetDC(NULL);
    long y;
    long chunk;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        for (chunk = 0; chunk < count; chunk += Q32_CHUNK) {
            long width = count - chunk < Q32_CHUNK ? count - chunk : Q32_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q32_FIELD) {
                for (index = 0; index < Q32_FIELD && start + index < width; index++) {
                    COLORREF colour = GetPixel(dc, left + chunk + start + index, y);

                    field[index] = q32_colour_char(colour);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = colour;
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / Q32_FIELD], field);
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
    ReleaseDC(NULL, dc);
}

static DWORD q32_put_count(char *text, DWORD length, DWORD count)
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

#define Q32_RUNS_CAP 400

/* A column of the screen from (x, top), @p length pixels, as runs "<colour><count>". */
static void q32_runs(const char *name, long x, long top, long length)
{
    static char runs[Q32_RUNS_CAP + 16];
    HDC dc = GetDC(NULL);
    DWORD used = 0;
    long done = 0;
    DWORD part = 0;
    DWORD start;

    while (done < length && used < Q32_RUNS_CAP) {
        char code = q32_colour_char(GetPixel(dc, x, top + done));
        DWORD count = 0;

        while (done < length && q32_colour_char(GetPixel(dc, x, top + done)) == code) {
            done++;
            count++;
        }
        runs[used++] = code;
        used = q32_put_count(runs, used, count);
    }
    ReleaseDC(NULL, dc);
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

/* Every pixel of a window, a row at a time. */
static void q32_strip(const char *name, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    q32_pixels(name, rect.left, rect.right - rect.left, rect.top, rect.bottom);
}

/* One row through the middle of a horizontal bar. */
static void q32_row(const char *name, HWND window)
{
    RECT rect;
    long middle;

    GetWindowRect(window, &rect);
    middle = (rect.top + rect.bottom) / 2;
    q32_pixels(name, rect.left, rect.right - rect.left, middle, middle + 1);
}

/* A vertical bar: its top and bottom 18 rows, and a column down its middle. */
static void q32_vstrip(const char *name, HWND window)
{
    char label[12];
    DWORD length = 0;
    RECT rect;

    GetWindowRect(window, &rect);
    while (name[length] != '\0' && length < 8) {
        label[length] = name[length];
        length++;
    }
    label[length] = '_';
    label[length + 2] = '\0';
    label[length + 1] = 't';
    q32_pixels(label, rect.left, rect.right - rect.left, rect.top, rect.top + 18);
    label[length + 1] = 'b';
    q32_pixels(label, rect.left, rect.right - rect.left, rect.bottom - 18, rect.bottom);
    label[length + 1] = 'c';
    q32_runs(label, (rect.left + rect.right) / 2, rect.top, rect.bottom - rect.top);
}

/* ---- tracing -------------------------------------------------------------- */

static int q32_traced(UINT message)
{
    return message != WM_TIMER && message != Q32_WM_SYSTIMER;
}

static char q32_kind(void)
{
    return q32_dispatching && q32_depth == 1 ? 'D' : 'S';
}

/* A pointer argument prints as whether it is there, never as its value. */
static int q32_pointer_w(UINT message)
{
    return message == SBM_GETRANGE || message == WM_SETFONT;
}

static int q32_pointer_l(UINT message)
{
    return message == WM_GETDLGCODE || message == SBM_GETRANGE ||
           message == Q32_SBM_SETSCROLLINFO || message == Q32_SBM_GETSCROLLINFO ||
           message == Q32_WM_STYLECHANGING || message == Q32_WM_STYLECHANGED ||
           message == WM_GETTEXT;
}

static void q32_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WPARAM w = q32_pointer_w(message) ? (WPARAM) (wparam != 0 ? 1 : 0) : wparam;
    LPARAM l = q32_pointer_l(message) ? (LPARAM) (lparam != 0 ? 1 : 0) : lparam;

    probe_trace(kind, window, message, w, l);
}

static void q32_result(UINT message, LRESULT result)
{
    if (message == WM_GETFONT) {
        result = result != 0 ? 1 : 0;
    }
    probe_result(message, result);
}

static void q32_info_line(const char *tag, const char *name, const Q32ScrollInfo *info)
{
    probe_start(tag);
    probe_str("f", name);
    probe_hex("mask", info->fMask);
    probe_s32("min", info->nMin);
    probe_s32("max", info->nMax);
    probe_u32("page", info->nPage);
    probe_s32("pos", info->nPos);
    probe_s32("track", info->nTrackPos);
    probe_end();
}

static WNDPROC q32_original_of(HWND window)
{
    DWORD index;

    for (index = 0; index < q32_subclass_count; index++) {
        if (q32_subclassed[index] == window) {
            return q32_originals[index];
        }
    }
    return NULL;
}

/* A subclassed control: everything it is sent, around its own procedure. */
static LRESULT CALLBACK q32_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WNDPROC original = q32_original_of(window);
    int traced = q32_traced(message) && !q32_quiet;
    LRESULT result;

    if (original == NULL) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    q32_depth++;
    if (traced) {
        q32_trace(q32_kind(), window, message, wparam, lparam);
        if (message == Q32_SBM_SETSCROLLINFO && lparam != 0) {
            q32_info_line("sbi", "set", (const Q32ScrollInfo *) lparam);
        }
    }
    result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    if (traced) {
        if (message == Q32_SBM_GETSCROLLINFO && lparam != 0) {
            q32_info_line("sbi", "got", (const Q32ScrollInfo *) lparam);
        }
        if (message == SBM_GETRANGE) {
            probe_start("rng");
            probe_s32("lo", wparam != 0 ? (long) *(const int *) wparam : -999);
            probe_s32("hi", lparam != 0 ? (long) *(const int *) lparam : -999);
            probe_end();
        }
        q32_result(message, result);
    }
    q32_depth--;
    return result;
}

static void q32_subclass(HWND window)
{
    if (window == NULL || q32_subclass_count >= Q32_SUBCLASSED || q32_original_of(window) != NULL) {
        return;
    }
    q32_subclassed[q32_subclass_count] = window;
    q32_originals[q32_subclass_count] =
        (WNDPROC) SetWindowLongA(window, GWL_WNDPROC, (LONG) q32_control);
    q32_subclass_count++;
}

/* ---- what a bar holds ----------------------------------------------------- */

static void q32_get(HWND window, Q32ScrollInfo *info)
{
    probe_zero(info, sizeof(*info));
    info->cbSize = sizeof(*info);
    info->fMask = Q32_SIF_ALL;
    q32_quiet++;
    GetScrollInfo(window, SB_CTL, info);
    q32_quiet--;
}

/* The bar's state, read without tracing what reaching it takes. */
static void q32_info(const char *name, HWND window)
{
    Q32ScrollInfo info;
    int low = -1;
    int high = -1;
    long position;

    q32_get(window, &info);
    q32_quiet++;
    GetScrollRange(window, SB_CTL, &low, &high);
    position = (long) GetScrollPos(window, SB_CTL);
    q32_quiet--;
    probe_start("info");
    probe_str("f", name);
    probe_s32("min", info.nMin);
    probe_s32("max", info.nMax);
    probe_u32("page", info.nPage);
    probe_s32("pos", info.nPos);
    probe_s32("track", info.nTrackPos);
    probe_s32("lo", (long) low);
    probe_s32("hi", (long) high);
    probe_s32("p", position);
    probe_end();
}

static void q32_set_quietly(HWND window, UINT mask, int low, int high, UINT page, int pos)
{
    Q32ScrollInfo info;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.nMin = low;
    info.nMax = high;
    info.nPage = page;
    info.nPos = pos;
    q32_quiet++;
    SetScrollInfo(window, SB_CTL, &info, TRUE);
    q32_quiet--;
}

static void q32_visible(const char *name, HWND window)
{
    probe_start("vis");
    probe_str("f", name);
    probe_u32("v", (DWORD) IsWindowVisible(window));
    probe_u32("en", (DWORD) IsWindowEnabled(window));
    probe_end();
}

/* A call's answer, and the last error it left. The call is made first. */
static void q32_call(const char *name, long result)
{
    DWORD error = GetLastError();

    probe_start("call");
    probe_str("f", name);
    probe_s32("r", result);
    probe_u32("err", error);
    probe_end();
}

static long q32_set_info(HWND window, UINT mask, int low, int high, UINT page, int pos,
                         BOOL redraw)
{
    Q32ScrollInfo info;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.nMin = low;
    info.nMax = high;
    info.nPage = page;
    info.nPos = pos;
    SetLastError(0);
    return (long) SetScrollInfo(window, SB_CTL, &info, redraw);
}

/* A window's rectangle in m's client. */
static void q32_rect_in_m(HWND window, RECT *rect)
{
    GetWindowRect(window, rect);
    MapWindowPoints(HWND_DESKTOP, q32_m, (POINT *) rect, 2);
}

static void q32_made(const char *name, HWND window)
{
    RECT rect;

    q32_rect_in_m(window, &rect);
    probe_start("made");
    probe_str("f", name);
    probe_rect("rc", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(window, GWL_EXSTYLE));
    probe_u32("id", (DWORD) GetDlgCtrlID(window));
    probe_end();
}

/* ---- steps ---------------------------------------------------------------- */

static void q32_class_line(const char *label, const char *name)
{
    WNDCLASSA info;
    BOOL found;

    probe_zero(&info, sizeof(info));
    found = GetClassInfoA(NULL, name, &info);
    probe_start("cls");
    probe_str("n", label);
    probe_u32("r", (DWORD) (found != 0));
    probe_hex("style", info.style);
    probe_s32("cls", (long) info.cbClsExtra);
    probe_s32("wnd", (long) info.cbWndExtra);
    if ((DWORD) info.hbrBackground < 0x100) {
        probe_u32("brush", (DWORD) info.hbrBackground);
    } else {
        probe_str("brush", "h");
    }
    probe_u32("arrow", (DWORD) (info.hCursor == LoadCursorA(NULL, IDC_ARROW)));
    probe_set("icon", info.hIcon);
    probe_set("menu", info.lpszMenuName);
    probe_end();
}

/* A hidden window of a system class, for its atom. */
static void q32_atom_of(const char *label, const char *name, DWORD style)
{
    HWND window = CreateWindowExA(WS_EX_NOPARENTNOTIFY, name, "", WS_CHILD | style, 0, 0, 40, 20,
                                  q32_m, (HMENU) 199, q32_instance, NULL);

    probe_start("atom");
    probe_str("f", label);
    probe_set("made", window);
    probe_hex("r", window != NULL ? (DWORD) GetClassLongA(window, GCW_ATOM) : 0);
    probe_end();
    if (window != NULL) {
        DestroyWindow(window);
    }
}

static int q32_class(void)
{
    probe_phase("class");
    q32_class_line("ScrollBar", "ScrollBar");
    q32_class_line("Button", "Button");
    q32_class_line("Edit", "Edit");
    q32_class_line("Static", "Static");
    q32_class_line("ListBox", "ListBox");
    q32_class_line("#32770", "#32770");
    probe_start("gcl");
    probe_str("f", "h");
    probe_hex("style", (DWORD) GetClassLongA(q32_h, GCL_STYLE));
    probe_s32("wnd", (long) GetClassLongA(q32_h, GCL_CBWNDEXTRA));
    probe_hex("atom", (DWORD) GetClassLongA(q32_h, GCW_ATOM));
    probe_end();
    q32_atom_of("Button", "Button", 0);
    q32_atom_of("Edit", "Edit", 0);
    q32_atom_of("Static", "Static", 0);
    q32_atom_of("ListBox", "ListBox", 0);
    return 1;
}

typedef struct Q32Align
{
    const char *name;
    DWORD style;
    long width;
    long height;
} Q32Align;

static int q32_align(void)
{
    static const Q32Align aligns[] = {
        {"h", SBS_HORZ, 100, 30},
        {"h_top", SBS_HORZ | SBS_TOPALIGN, 100, 30},
        {"h_bot", SBS_HORZ | SBS_BOTTOMALIGN, 100, 30},
        {"v", SBS_VERT, 30, 100},
        {"v_left", SBS_VERT | SBS_LEFTALIGN, 30, 100},
        {"v_right", SBS_VERT | SBS_RIGHTALIGN, 30, 100},
        {"box", SBS_SIZEBOX, 30, 30},
        {"box_tl", SBS_SIZEBOX | SBS_SIZEBOXTOPLEFTALIGN, 30, 30},
        {"box_br", SBS_SIZEBOX | SBS_SIZEBOXBOTTOMRIGHTALIGN, 30, 30},
        {"grip", Q32_SBS_SIZEGRIP, 30, 30},
        {"grip_tl", Q32_SBS_SIZEGRIP | SBS_SIZEBOXTOPLEFTALIGN, 30, 30},
        {"grip_br", Q32_SBS_SIZEGRIP | SBS_SIZEBOXBOTTOMRIGHTALIGN, 30, 30},
    };
    DWORD index;

    probe_phase("align");
    for (index = 0; index < sizeof(aligns) / sizeof(aligns[0]); index++) {
        HWND window = CreateWindowExA(WS_EX_NOPARENTNOTIFY, "ScrollBar", "",
                                      WS_CHILD | aligns[index].style, 20, 100, aligns[index].width,
                                      aligns[index].height, q32_m, (HMENU) 198, q32_instance, NULL);
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        if (window != NULL) {
            q32_rect_in_m(window, &rect);
        }
        probe_start("align");
        probe_str("f", aligns[index].name);
        probe_set("made", window);
        probe_rect("rc", &rect);
        probe_hex("st", window != NULL ? (DWORD) GetWindowLongA(window, GWL_STYLE) : 0);
        probe_end();
        if (window != NULL) {
            DestroyWindow(window);
        }
    }
    return 1;
}

static int q32_initial(void)
{
    probe_phase("initial");
    q32_info("h", q32_h);
    q32_info("v", q32_v);
    q32_visible("h", q32_h);
    q32_park();
    q32_strip("h_init", q32_h);
    q32_vstrip("v_init", q32_v);
    return 1;
}

static int q32_calls(void)
{
    Q32ScrollInfo info;
    long result;

    probe_phase("calls_range");
    SetLastError(0);
    result = (long) SetScrollRange(q32_h, SB_CTL, 0, 50, TRUE);
    q32_call("range", result);
    q32_info("range", q32_h);
    SetLastError(0);
    result = (long) SetScrollPos(q32_h, SB_CTL, 25, TRUE);
    q32_call("pos25", result);
    SetLastError(0);
    result = (long) SetScrollPos(q32_h, SB_CTL, 99, TRUE);
    q32_call("pos99", result);
    SetLastError(0);
    result = (long) SetScrollPos(q32_h, SB_CTL, -5, TRUE);
    q32_call("pos_neg", result);
    q32_info("pos", q32_h);
    SetLastError(0);
    result = (long) GetScrollPos(q32_h, SB_CTL);
    q32_call("getpos", result);

    probe_phase("calls_info");
    result = q32_set_info(q32_h, Q32_SIF_RANGE | Q32_SIF_PAGE | Q32_SIF_POS, 0, 99, 25, 10, TRUE);
    q32_call("rpp", result);
    q32_info("rpp", q32_h);
    result = q32_set_info(q32_h, Q32_SIF_POS, 0, 0, 0, 90, TRUE);
    q32_call("pos90", result);
    result = q32_set_info(q32_h, Q32_SIF_PAGE, 0, 0, 0, 0, TRUE);
    q32_call("page0", result);
    q32_info("page0", q32_h);
    result = q32_set_info(q32_h, Q32_SIF_PAGE, 0, 0, 200, 0, TRUE);
    q32_call("page200", result);
    q32_info("page200", q32_h);
    q32_visible("page200", q32_h);
    result = q32_set_info(q32_h, Q32_SIF_PAGE | Q32_SIF_DISABLENOSCROLL, 0, 0, 200, 0, TRUE);
    q32_call("page_dns", result);
    q32_info("page_dns", q32_h);
    q32_visible("page_dns", q32_h);
    result = q32_set_info(q32_h, Q32_SIF_ALL, 0, 99, 10, 20, FALSE);
    q32_call("all_quiet", result);
    q32_info("all_quiet", q32_h);
    result = q32_set_info(q32_h, 0, 0, 0, 0, 33, TRUE);
    q32_call("mask0", result);
    probe_zero(&info, sizeof(info));
    info.fMask = Q32_SIF_POS;
    info.nPos = 44;
    SetLastError(0);
    result = (long) SetScrollInfo(q32_h, SB_CTL, &info, TRUE);
    q32_call("size0", result);
    result = q32_set_info(q32_h, Q32_SIF_TRACKPOS, 0, 0, 0, 55, TRUE);
    q32_call("trackpos", result);
    q32_info("after", q32_h);

    probe_phase("calls_bad");
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q32_SIF_TRACKPOS;
    info.nTrackPos = -7;
    SetLastError(0);
    result = (long) GetScrollInfo(q32_h, SB_CTL, &info);
    q32_call("get_track", result);
    q32_info_line("got", "track", &info);
    probe_zero(&info, sizeof(info));
    info.fMask = Q32_SIF_ALL;
    SetLastError(0);
    result = (long) GetScrollInfo(q32_h, SB_CTL, &info);
    q32_call("get_size0", result);
    SetLastError(0);
    result = (long) SetScrollRange(q32_h, SB_CTL, 0, 40000, TRUE);
    q32_call("range_big", result);
    q32_info("range_big", q32_h);
    SetLastError(0);
    result = (long) SetScrollRange(q32_h, SB_CTL, 50, 10, TRUE);
    q32_call("range_back", result);
    q32_info("range_back", q32_h);
    SetLastError(0);
    result = (long) SetScrollRange(q32_h, SB_CTL, 0, 0, TRUE);
    q32_call("range0", result);
    q32_info("range0", q32_h);
    q32_visible("range0", q32_h);
    q32_park();
    q32_strip("h_empty", q32_h);
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 25, 10);
    return 1;
}

/* One message sent straight to h, and its answer. */
static LRESULT q32_sbm(const char *name, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = SendMessageA(q32_h, message, wparam, lparam);

    probe_start("sbm");
    probe_str("f", name);
    probe_hex("w", q32_pointer_w(message) ? (DWORD) (wparam != 0) : (DWORD) wparam);
    probe_hex("l", q32_pointer_l(message) ? (DWORD) (lparam != 0) : (DWORD) lparam);
    probe_s32("r", (long) answer);
    probe_end();
    return answer;
}

static int q32_sbm_step(void)
{
    static int low;
    static int high;
    static Q32ScrollInfo info;

    probe_phase("sbm");
    q32_sbm("setpos30", SBM_SETPOS, 30, TRUE);
    q32_sbm("getpos", SBM_GETPOS, 0, 0);
    q32_sbm("setrange", SBM_SETRANGE, 0, 60);
    low = -1;
    high = -1;
    q32_sbm("getrange", SBM_GETRANGE, (WPARAM) &low, (LPARAM) &high);
    q32_sbm("rangedraw", SBM_SETRANGEREDRAW, 5, 80);
    q32_info("rangedraw", q32_h);
    q32_sbm("arrows1", SBM_ENABLE_ARROWS, ESB_DISABLE_LTUP, 0);
    q32_sbm("arrows1b", SBM_ENABLE_ARROWS, ESB_DISABLE_LTUP, 0);
    q32_sbm("arrows0", SBM_ENABLE_ARROWS, ESB_ENABLE_BOTH, 0);
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q32_SIF_RANGE | Q32_SIF_PAGE | Q32_SIF_POS;
    info.nMin = 0;
    info.nMax = 99;
    info.nPage = 20;
    info.nPos = 40;
    q32_sbm("setinfo", Q32_SBM_SETSCROLLINFO, TRUE, (LPARAM) &info);
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q32_SIF_ALL;
    q32_sbm("getinfo", Q32_SBM_GETSCROLLINFO, 0, (LPARAM) &info);
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    q32_sbm("getinfo0", Q32_SBM_GETSCROLLINFO, 0, (LPARAM) &info);
    q32_sbm("setpos1000", SBM_SETPOS, 1000, TRUE);
    q32_sbm("getpos_big", SBM_GETPOS, 0, 0);
    q32_sbm("setrange_back", SBM_SETRANGE, 10, 5);
    low = -1;
    high = -1;
    q32_sbm("getrange_back", SBM_GETRANGE, (WPARAM) &low, (LPARAM) &high);
    q32_info("sbm_end", q32_h);
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 25, 10);
    return 1;
}

static int q32_esb(void)
{
    long first;
    long second;
    RECT rect;

    probe_phase("esb");
    SetLastError(0);
    first = (long) EnableScrollBar(q32_h, SB_CTL, ESB_DISABLE_BOTH);
    second = (long) EnableScrollBar(q32_h, SB_CTL, ESB_DISABLE_BOTH);
    probe_start("esb");
    probe_str("f", "both");
    probe_s32("r", first);
    probe_s32("again", second);
    probe_u32("en", (DWORD) IsWindowEnabled(q32_h));
    probe_end();
    q32_info("both", q32_h);
    q32_park();
    q32_strip("h_disb", q32_h);
    first = (long) EnableScrollBar(q32_h, SB_CTL, ESB_ENABLE_BOTH);
    q32_call("enable", first);
    q32_visible("enabled", q32_h);
    first = (long) EnableScrollBar(q32_h, SB_CTL, ESB_DISABLE_LTUP);
    q32_call("ltup", first);
    GetWindowRect(q32_h, &rect);
    q32_pixels("h_dislt", rect.left, 18, rect.top, rect.bottom);
    q32_call("enable_lt", (long) EnableScrollBar(q32_h, SB_CTL, ESB_ENABLE_BOTH));
    first = (long) EnableScrollBar(q32_h, SB_CTL, ESB_DISABLE_RTDN);
    q32_call("rtdn", first);
    q32_pixels("h_disrt", rect.right - 18, 18, rect.top, rect.bottom);
    q32_call("enable_rt", (long) EnableScrollBar(q32_h, SB_CTL, ESB_ENABLE_BOTH));
    first = (long) EnableScrollBar(q32_v, SB_CTL, ESB_DISABLE_UP);
    q32_call("v_up", first);
    GetWindowRect(q32_v, &rect);
    q32_pixels("v_disup", rect.left, rect.right - rect.left, rect.top, rect.top + 18);
    q32_call("v_enable", (long) EnableScrollBar(q32_v, SB_CTL, ESB_ENABLE_BOTH));
    return 1;
}

static int q32_show(void)
{
    long result;

    probe_phase("showbar");
    SetLastError(0);
    result = (long) ShowScrollBar(q32_h, SB_CTL, FALSE);
    q32_call("hide", result);
    q32_visible("hidden", q32_h);
    SetLastError(0);
    result = (long) ShowScrollBar(q32_h, SB_CTL, TRUE);
    q32_call("show", result);
    q32_visible("shown", q32_h);

    probe_phase("winenable");
    EnableWindow(q32_h, FALSE);
    q32_visible("disabled", q32_h);
    UpdateWindow(q32_h);
    q32_park();
    q32_strip("h_wsdis", q32_h);
    EnableWindow(q32_h, TRUE);
    q32_visible("enabled", q32_h);
    return 1;
}

static void q32_brush_line(HBRUSH brush, HDC dc)
{
    LOGBRUSH logical;
    int got;

    probe_zero(&logical, sizeof(logical));
    got = brush != NULL ? GetObjectA(brush, sizeof(logical), &logical) : 0;
    probe_start("brush");
    probe_u32("mode", (DWORD) q32_brush_mode);
    probe_s32("r", (long) got);
    probe_u32("style", logical.lbStyle);
    probe_hex("color", logical.lbColor);
    probe_set("hatch", (const void *) logical.lbHatch);
    probe_hex("text", GetTextColor(dc));
    probe_hex("bk", GetBkColor(dc));
    probe_end();
}

static void q32_repaint(HWND window)
{
    InvalidateRect(window, NULL, TRUE);
    UpdateWindow(window);
}

/* Every paint owed to m and its bars done, before their pixels are read. */
static void q32_flush(void)
{
    UpdateWindow(q32_m);
    UpdateWindow(q32_h);
    UpdateWindow(q32_v);
    UpdateWindow(q32_g);
    UpdateWindow(q32_x);
}

static int q32_brush_default(void)
{
    probe_phase("brush_def");
    q32_brush_mode = Q32_BRUSH_DEFAULT;
    q32_brush_told = 0;
    q32_repaint(q32_h);
    q32_park();
    q32_row("h_def", q32_h);
    MoveWindow(q32_h, 11, 10, 200, 16, TRUE);
    q32_flush();
    q32_row("h_def1", q32_h);
    MoveWindow(q32_h, 10, 11, 200, 16, TRUE);
    q32_flush();
    q32_row("h_def2", q32_h);
    MoveWindow(q32_h, 10, 10, 200, 16, TRUE);
    q32_flush();
    return 1;
}

static int q32_brush_red(void)
{
    probe_phase("brush_red");
    q32_brush_mode = Q32_BRUSH_RED;
    q32_brush_told = 0;
    q32_repaint(q32_h);
    q32_repaint(q32_v);
    q32_park();
    q32_strip("h_red", q32_h);
    q32_vstrip("v_red", q32_v);
    return 1;
}

static int q32_brush_zero(void)
{
    probe_phase("brush_zero");
    q32_brush_mode = Q32_BRUSH_ZERO;
    q32_brush_told = 0;
    q32_repaint(q32_h);
    q32_park();
    q32_row("h_zero", q32_h);
    q32_brush_mode = Q32_BRUSH_DEFAULT;
    q32_brush_told = 1;
    q32_repaint(q32_h);
    q32_repaint(q32_v);
    return 1;
}

static int q32_short(void)
{
    static const long lengths[] = {40, 32, 30, 20};
    static const char *const names[] = {"h_40", "h_32", "h_30", "h_20"};
    DWORD index;

    probe_phase("short");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 25, 10);
    q32_park();
    for (index = 0; index < sizeof(lengths) / sizeof(lengths[0]); index++) {
        MoveWindow(q32_h, 10, 10, lengths[index], 16, TRUE);
        q32_flush();
        q32_strip(names[index], q32_h);
    }
    MoveWindow(q32_h, 10, 10, 200, 16, TRUE);
    MoveWindow(q32_v, 230, 10, 16, 20, TRUE);
    q32_flush();
    q32_strip("v_20", q32_v);
    MoveWindow(q32_v, 230, 10, 16, 150, TRUE);
    q32_flush();
    return 1;
}

static int q32_thick(void)
{
    probe_phase("thick");
    q32_park();
    MoveWindow(q32_h, 10, 10, 100, 30, TRUE);
    q32_flush();
    q32_strip("h_t30", q32_h);
    MoveWindow(q32_h, 10, 10, 100, 10, TRUE);
    q32_flush();
    q32_strip("h_t10", q32_h);
    MoveWindow(q32_h, 10, 10, 200, 16, TRUE);
    q32_flush();
    return 1;
}

static void q32_hit(const char *name, HWND window)
{
    RECT rect;
    LRESULT hit;

    GetWindowRect(window, &rect);
    hit = SendMessageA(window, WM_NCHITTEST, 0,
                       MAKELPARAM((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2));
    probe_start("hit");
    probe_str("f", name);
    probe_s32("r", (long) hit);
    probe_end();
}

static int q32_grip_px(void)
{
    probe_phase("grip_px");
    q32_park();
    q32_strip("g", q32_g);
    q32_strip("x", q32_x);
    q32_hit("g", q32_g);
    q32_hit("x", q32_x);
    q32_hit("h", q32_h);
    return 1;
}

/* ---- presses -------------------------------------------------------------- */

static void q32_after(const char *name, HWND window)
{
    Q32ScrollInfo info;

    q32_get(window, &info);
    probe_start("after");
    probe_str("f", name);
    probe_s32("pos", info.nPos);
    probe_s32("track", info.nTrackPos);
    probe_window("focus", GetFocus());
    probe_window("cap", GetCapture());
    probe_u32("n", q32_count);
    probe_u32("wd", q32_fired != 0 ? 1 : 0);
    probe_end();
    q32_fired = 0;
}

static long q32_mid_y(HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    return (rect.top + rect.bottom) / 2;
}

/* A point a share of the way along h's track, between its arrows. */
static long q32_track_x(long percent)
{
    RECT rect;

    GetWindowRect(q32_h, &rect);
    return rect.left + 16 + (rect.right - rect.left - 32) * percent / 100;
}

static void q32_ready(int active)
{
    SetFocus(q32_m);
    q32_active = active;
    q32_count = 0;
}

static int q32_arrow_pass(void)
{
    RECT rect;

    probe_phase("arrow_pass");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 10, 50);
    q32_ready(0);
    GetWindowRect(q32_h, &rect);
    q32_click(rect.right - 8, q32_mid_y(q32_h));
    return 1;
}

static int q32_page_up(void)
{
    q32_after("arrow_pass", q32_h);
    probe_phase("page_up");
    q32_ready(1);
    q32_click(q32_track_x(20), q32_mid_y(q32_h));
    return 1;
}

static int q32_arrow_act(void)
{
    RECT rect;

    q32_after("page_up", q32_h);
    probe_phase("arrow_act");
    q32_ready(1);
    GetWindowRect(q32_h, &rect);
    q32_click(rect.right - 8, q32_mid_y(q32_h));
    return 1;
}

static int q32_page_down(void)
{
    q32_after("arrow_act", q32_h);
    probe_phase("page_down");
    q32_ready(1);
    q32_click(q32_track_x(80), q32_mid_y(q32_h));
    return 1;
}

static int q32_arrow_hold(void)
{
    RECT rect;

    q32_after("page_down", q32_h);
    probe_phase("arrow_hold");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 10, 10);
    q32_ready(1);
    GetWindowRect(q32_h, &rect);
    q32_press(Q32_GESTURE_ARROW, rect.right - 8, q32_mid_y(q32_h));
    return 1;
}

static int q32_page_hold(void)
{
    q32_after("arrow_hold", q32_h);
    probe_phase("page_hold");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 10, 0);
    q32_ready(1);
    q32_press(Q32_GESTURE_PAGE, q32_track_x(75), q32_mid_y(q32_h));
    return 1;
}

static int q32_thumb_drag(void)
{
    q32_after("page_hold", q32_h);
    probe_phase("thumb_drag");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 50, 0);
    q32_ready(1);
    q32_press(Q32_GESTURE_THUMB, q32_track_x(25), q32_mid_y(q32_h));
    return 1;
}

static int q32_v_click(void)
{
    RECT rect;

    q32_after("thumb_drag", q32_h);
    q32_park();
    q32_strip("h_drag", q32_h);
    probe_phase("v_click");
    q32_set_quietly(q32_v, Q32_SIF_ALL, 0, 99, 10, 10);
    q32_ready(1);
    GetWindowRect(q32_v, &rect);
    q32_click((rect.left + rect.right) / 2, rect.bottom - 8);
    return 1;
}

static int q32_dis_arrow(void)
{
    RECT rect;

    q32_after("v_click", q32_v);
    probe_phase("dis_arrow");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 10, 50);
    q32_quiet++;
    EnableScrollBar(q32_h, SB_CTL, ESB_DISABLE_LTUP);
    q32_quiet--;
    q32_ready(1);
    GetWindowRect(q32_h, &rect);
    q32_click(rect.left + 8, q32_mid_y(q32_h));
    return 1;
}

static void q32_rects(void)
{
    RECT rect;

    GetWindowRect(q32_m, &rect);
    probe_start("rect");
    probe_str("f", "m");
    probe_rect("rc", &rect);
    probe_end();
    q32_rect_in_m(q32_g, &rect);
    probe_start("rect");
    probe_str("f", "g");
    probe_rect("rc", &rect);
    probe_end();
    q32_rect_in_m(q32_x, &rect);
    probe_start("rect");
    probe_str("f", "x");
    probe_rect("rc", &rect);
    probe_end();
}

/* m, g and x where they were made, should a press have moved them; untouched otherwise. */
static void q32_put_back(void)
{
    RECT rect;
    RECT client;

    GetWindowRect(q32_m, &rect);
    if (rect.left != 40 || rect.top != 40 || rect.right != 400 || rect.bottom != 320) {
        MoveWindow(q32_m, 40, 40, 360, 280, TRUE);
    }
    GetClientRect(q32_m, &client);
    q32_rect_in_m(q32_g, &rect);
    if (rect.left != client.right - 16 || rect.top != client.bottom - 16) {
        MoveWindow(q32_g, client.right - 16, client.bottom - 16, 16, 16, TRUE);
    }
    q32_rect_in_m(q32_x, &rect);
    if (rect.left != 280 || rect.top != 10 || rect.right != 296 || rect.bottom != 26) {
        MoveWindow(q32_x, 280, 10, 16, 16, TRUE);
    }
}

static int q32_grip_press(void)
{
    RECT rect;

    q32_after("dis_arrow", q32_h);
    q32_quiet++;
    EnableScrollBar(q32_h, SB_CTL, ESB_ENABLE_BOTH);
    q32_quiet--;
    probe_phase("grip_press");
    q32_ready(1);
    GetWindowRect(q32_g, &rect);
    q32_press(Q32_GESTURE_SIZE, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q32_box_press(void)
{
    RECT rect;

    q32_after("grip_press", q32_h);
    q32_rects();
    q32_put_back();
    probe_phase("box_press");
    q32_ready(1);
    GetWindowRect(q32_x, &rect);
    q32_press(Q32_GESTURE_SIZE, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

/* ---- keys ----------------------------------------------------------------- */

static void q32_caret(const char *name)
{
    POINT point;
    BOOL got;

    point.x = -1;
    point.y = -1;
    got = GetCaretPos(&point);
    probe_start("caret");
    probe_str("f", name);
    probe_u32("r", (DWORD) (got != 0));
    probe_point("pt", point.x, point.y);
    probe_window("focus", GetFocus());
    probe_end();
}

static void q32_dlgcode(const char *name, HWND window)
{
    static MSG message;
    LRESULT plain;
    LRESULT with;

    probe_zero(&message, sizeof(message));
    message.hwnd = window;
    message.message = WM_KEYDOWN;
    message.wParam = VK_DOWN;
    plain = SendMessageA(window, WM_GETDLGCODE, 0, 0);
    with = SendMessageA(window, WM_GETDLGCODE, VK_DOWN, (LPARAM) &message);
    probe_start("dlgc");
    probe_str("f", name);
    probe_hex("null", (DWORD) plain);
    probe_hex("msg", (DWORD) with);
    probe_end();
}

static void q32_keys(void)
{
    q32_key(VK_RIGHT, Q32_SCAN_RIGHT);
    q32_key(VK_LEFT, Q32_SCAN_LEFT);
    q32_key(VK_NEXT, Q32_SCAN_NEXT);
    q32_key(VK_PRIOR, Q32_SCAN_PRIOR);
    q32_key(VK_END, Q32_SCAN_END);
    q32_key(VK_HOME, Q32_SCAN_HOME);
    q32_key(VK_DOWN, Q32_SCAN_DOWN);
    q32_key(VK_UP, Q32_SCAN_UP);
}

static int q32_keys_h(void)
{
    q32_after("box_press", q32_h);
    q32_rects();
    q32_put_back();
    probe_phase("keys_h");
    q32_set_quietly(q32_h, Q32_SIF_ALL, 0, 99, 10, 40);
    q32_ready(1);
    q32_saved_blink = GetCaretBlinkTime();
    SetCaretBlinkTime(Q32_LONG_BLINK);
    q32_park();
    SetFocus(q32_h);
    q32_caret("h");
    q32_dlgcode("h", q32_h);
    q32_strip("h_caret", q32_h);
    SetCaretBlinkTime(q32_saved_blink);
    probe_start("blink");
    probe_u32("before", q32_saved_blink);
    probe_u32("now", GetCaretBlinkTime());
    probe_end();
    q32_keys();
    return 1;
}

static int q32_keys_h2(void)
{
    q32_after("keys_h", q32_h);
    probe_phase("keys_h2");
    q32_caret("keys");
    SetScrollPos(q32_h, SB_CTL, 30, TRUE);
    q32_caret("setpos");
    SetFocus(q32_m);
    q32_caret("killed");
    return 1;
}

static int q32_keys_v(void)
{
    probe_phase("keys_v");
    q32_set_quietly(q32_v, Q32_SIF_ALL, 0, 99, 10, 40);
    q32_ready(1);
    SetFocus(q32_v);
    q32_caret("v");
    q32_dlgcode("v", q32_v);
    q32_keys();
    return 1;
}

static int q32_keys_v2(void)
{
    q32_after("keys_v", q32_v);
    probe_phase("keys_v2");
    q32_caret("vkeys");
    SetFocus(q32_m);
    q32_caret("vkilled");
    return 1;
}

/* ---- the dialog ----------------------------------------------------------- */

static BOOL CALLBACK q32_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q32_item(UINT id)
{
    HWND item = GetDlgItem(q32_d, (int) id);
    char name[16];
    RECT rect;

    probe_zero(name, sizeof(name));
    probe_zero(&rect, sizeof(rect));
    if (item != NULL) {
        GetClassNameA(item, name, sizeof(name) - 1);
        GetWindowRect(item, &rect);
        MapWindowPoints(HWND_DESKTOP, q32_d, (POINT *) &rect, 2);
    }
    probe_start("item");
    probe_u32("id", id);
    probe_set("made", item);
    probe_rect("rc", &rect);
    probe_hex("st", item != NULL ? (DWORD) GetWindowLongA(item, GWL_STYLE) : 0);
    probe_hex("ex", item != NULL ? (DWORD) GetWindowLongA(item, GWL_EXSTYLE) : 0);
    probe_str("cls", name);
    probe_end();
}

static int q32_dialog(void)
{
    HWND made;

    probe_phase("dlg");
    made = CreateDialogParamA(q32_instance, "Q32D", NULL, (DLGPROC) q32_dialog_proc, 0);
    probe_start("dmade");
    probe_window("r", made);
    probe_end();
    probe_check(made != NULL, "dialog");
    if (made == NULL) {
        return 1;
    }
    ShowWindow(made, SW_SHOWNORMAL);
    UpdateWindow(made);
    q32_item(301);
    q32_item(302);
    q32_item(Q32_ID_CHECK);
    q32_item(Q32_ID_RADIO);
    q32_item(Q32_ID_LONG);
    probe_start("atom");
    probe_str("f", "dialog");
    probe_hex("r", (DWORD) GetClassLongA(made, GCW_ATOM));
    probe_end();
    return 1;
}

#define Q32_GRAB_W 128
#define Q32_GRAB_H 24

static COLORREF q32_grabbed[Q32_GRAB_H][Q32_GRAB_W];

/* A control's client as it is now. */
static void q32_grab(HWND control)
{
    RECT client;
    HDC dc;
    long x;
    long y;

    GetClientRect(control, &client);
    dc = GetDC(control);
    for (y = 0; y < Q32_GRAB_H; y++) {
        for (x = 0; x < Q32_GRAB_W; x++) {
            q32_grabbed[y][x] =
                x < client.right && y < client.bottom ? GetPixel(dc, x, y) : CLR_INVALID;
        }
    }
    ReleaseDC(control, dc);
}

/*
 * What changed in a control's client since it was grabbed: the box round the
 * changed pixels, the label's extent in the control's font, the first changed
 * pixel and its colour, then each row of the box, '.' where nothing changed.
 */
static void q32_focus_diff(const char *name, HWND control)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char text[32];
    char field[Q32_FIELD + 1];
    RECT client;
    SIZE extent;
    HDC dc;
    HFONT font;
    HGDIOBJ old;
    long left = Q32_GRAB_W;
    long top = Q32_GRAB_H;
    long right = -1;
    long bottom = -1;
    long first_x = -1;
    long first_y = -1;
    COLORREF first = 0;
    long x;
    long y;
    long chunk;
    long start;
    long index;

    GetClientRect(control, &client);
    dc = GetDC(control);
    for (y = 0; y < Q32_GRAB_H && y < client.bottom; y++) {
        for (x = 0; x < Q32_GRAB_W && x < client.right; x++) {
            COLORREF now = GetPixel(dc, x, y);

            if (now != q32_grabbed[y][x]) {
                if (first_x < 0) {
                    first_x = x;
                    first_y = y;
                    first = now;
                }
                left = x < left ? x : left;
                top = y < top ? y : top;
                right = x > right ? x : right;
                bottom = y > bottom ? y : bottom;
            }
            q32_grabbed[y][x] = now == q32_grabbed[y][x] ? CLR_INVALID : now;
        }
    }
    probe_zero(text, sizeof(text));
    GetWindowTextA(control, text, sizeof(text) - 1);
    extent.cx = 0;
    extent.cy = 0;
    font = (HFONT) SendMessageA(control, WM_GETFONT, 0, 0);
    old = font != NULL ? SelectObject(dc, font) : NULL;
    GetTextExtentPointA(dc, text, lstrlenA(text), &extent);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(control, dc);

    probe_start("focus");
    probe_str("f", name);
    probe_s32("l", left);
    probe_s32("t", top);
    probe_s32("r", right);
    probe_s32("b", bottom);
    probe_s32("cw", client.right);
    probe_s32("ch", client.bottom);
    probe_s32("tw", extent.cx);
    probe_s32("th", extent.cy);
    probe_end();
    probe_start("focus1");
    probe_str("f", name);
    probe_point("at", first_x, first_y);
    probe_hex("c", (DWORD) first);
    probe_s32("dw", right - left + 1 - extent.cx);
    probe_s32("dh", bottom - top + 1 - extent.cy);
    probe_end();
    if (right < 0) {
        return;
    }
    for (y = top; y <= bottom; y++) {
        for (chunk = 0; chunk <= right - left; chunk += Q32_CHUNK) {
            long width = right - left + 1 - chunk < Q32_CHUNK ? right - left + 1 - chunk : Q32_CHUNK;

            probe_start("fdiff");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q32_FIELD) {
                for (index = 0; index < Q32_FIELD && start + index < width; index++) {
                    COLORREF colour = q32_grabbed[y][left + chunk + start + index];

                    field[index] = colour == CLR_INVALID ? '.' : q32_colour_char(colour);
                }
                field[index] = '\0';
                probe_str(keys[start / Q32_FIELD], field);
            }
            probe_end();
        }
    }
}

static int q32_focus_rect(void)
{
    HWND long_label;

    probe_phase("focus_rect");
    if (q32_d == NULL) {
        return 1;
    }
    long_label = GetDlgItem(q32_d, Q32_ID_LONG);
    q32_park();
    SetFocus(q32_r);
    UpdateWindow(q32_d);
    q32_grab(q32_k);
    SetFocus(q32_k);
    UpdateWindow(q32_d);
    q32_focus_diff("k", q32_k);
    q32_grab(q32_r);
    SetFocus(q32_r);
    UpdateWindow(q32_d);
    q32_focus_diff("r", q32_r);
    q32_grab(long_label);
    SetFocus(long_label);
    UpdateWindow(q32_d);
    q32_focus_diff("k2", long_label);
    return 1;
}

static int q32_dialog_close(void)
{
    probe_phase("dlg_close");
    if (q32_d != NULL) {
        DestroyWindow(q32_d);
    }
    SetFocus(q32_m);
    return 1;
}

/* ---- no bar --------------------------------------------------------------- */

static void q32_nb(const char *name, long result, HWND window)
{
    DWORD error = GetLastError();

    probe_start("nb");
    probe_str("f", name);
    probe_s32("r", result);
    probe_u32("err", error);
    probe_u32("en", (DWORD) IsWindowEnabled(window));
    probe_u32("vis", (DWORD) IsWindowVisible(window));
    probe_end();
}

static int q32_notbar(void)
{
    HWND window;
    HWND label;
    Q32ScrollInfo info;
    int low = -1;
    int high = -1;
    long result;
    int index;

    probe_phase("notbar");
    window = CreateWindowExA(WS_EX_NOPARENTNOTIFY, "W95T_Q32N", "", WS_CHILD | WS_VISIBLE, 300, 60,
                             20, 20, q32_m, (HMENU) Q32_ID_N, q32_instance, NULL);
    if (window == NULL) {
        probe_start("nb");
        probe_str("f", "noclass");
        probe_end();
        return 1;
    }
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q32_SIF_ALL;
    SetLastError(0);
    result = (long) GetScrollInfo(window, SB_CTL, &info);
    q32_nb("getinfo", result, window);
    SetLastError(0);
    result = (long) GetScrollPos(window, SB_CTL);
    q32_nb("getpos", result, window);
    SetLastError(0);
    result = (long) GetScrollRange(window, SB_CTL, &low, &high);
    q32_nb("getrange", result, window);
    probe_start("nbr");
    probe_s32("lo", (long) low);
    probe_s32("hi", (long) high);
    probe_end();
    SetLastError(0);
    result = (long) SetScrollRange(window, SB_CTL, 0, 10, FALSE);
    q32_nb("setrange", result, window);
    SetLastError(0);
    result = (long) SetScrollPos(window, SB_CTL, 5, FALSE);
    q32_nb("setpos", result, window);
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q32_SIF_RANGE | Q32_SIF_POS;
    info.nMax = 20;
    info.nPos = 7;
    SetLastError(0);
    result = (long) SetScrollInfo(window, SB_CTL, &info, FALSE);
    q32_nb("setinfo", result, window);
    SetLastError(0);
    result = (long) EnableScrollBar(window, SB_CTL, ESB_DISABLE_BOTH);
    q32_nb("disable", result, window);
    SetLastError(0);
    result = (long) EnableScrollBar(window, SB_CTL, ESB_ENABLE_BOTH);
    q32_nb("enable", result, window);
    for (index = 0; index < 10; index++) {
        LONG value = GetWindowLongA(window, index * 4);

        if (value != 0) {
            probe_start("nbx");
            probe_s32("i", (long) index);
            probe_hex("v", (DWORD) value);
            probe_end();
        }
    }
    label = CreateWindowExA(WS_EX_NOPARENTNOTIFY, "Static", "", WS_CHILD | WS_VISIBLE, 300, 90, 20,
                            20, q32_m, (HMENU) 106, q32_instance, NULL);
    if (label != NULL) {
        SetLastError(0);
        result = (long) ShowScrollBar(label, SB_CTL, FALSE);
        q32_nb("show0", result, label);
        SetLastError(0);
        result = (long) ShowScrollBar(label, SB_CTL, TRUE);
        q32_nb("show1", result, label);
        DestroyWindow(label);
    }
    DestroyWindow(window);
    return 1;
}

static int q32_end(void)
{
    probe_phase("end_m");
    q32_park();
    KillTimer(q32_m, Q32_TIMER);
    DestroyWindow(q32_m);
    return 1;
}

typedef int (*Q32Step)(void);

static const Q32Step q32_steps[] = {
    q32_class,      q32_align,       q32_initial,     q32_calls,      q32_sbm_step,
    q32_esb,        q32_show,        q32_brush_default, q32_brush_red, q32_brush_zero,
    q32_short,      q32_thick,       q32_grip_px,     q32_arrow_pass, q32_page_up,
    q32_arrow_act,  q32_page_down,   q32_arrow_hold,  q32_page_hold,  q32_thumb_drag,
    q32_v_click,    q32_dis_arrow,   q32_grip_press,  q32_box_press,  q32_keys_h,
    q32_keys_h2,    q32_keys_v,      q32_keys_v2,     q32_dialog,     q32_focus_rect,
    q32_dialog_close, q32_notbar,    q32_end,
};

static void q32_tick(void)
{
    /*
     * A bar's own loop dispatches this timer while a press is held, so no
     * step may start until the loop has said SB_ENDSCROLL, or a sizing loop
     * WM_EXITSIZEMOVE. The limit is for a press that started neither.
     */
    if (q32_held && GetTickCount() - q32_start_tick < Q32_HOLD_LIMIT_MS) {
        return;
    }
    if (q32_held) {
        probe_start("stuck");
        probe_u32("gesture", (DWORD) q32_gesture);
        probe_end();
        q32_release();
    }
    q32_held = 0;
    q32_gesture = Q32_GESTURE_NONE;
    if (q32_step < sizeof(q32_steps) / sizeof(q32_steps[0]) && q32_steps[q32_step]()) {
        q32_step++;
    }
}

/* ---- what m does with what its bars tell it ------------------------------- */

static void q32_gesture_step(HWND bar, UINT code)
{
    if (bar != q32_h) {
        return;
    }
    switch (q32_gesture) {
        case Q32_GESTURE_ARROW:
            if (code == SB_LINEDOWN && q32_count == 4) {
                RECT rect;

                GetWindowRect(q32_h, &rect);
                q32_pixels("h_held", rect.right - 18, 18, rect.top, rect.bottom);
                q32_release();
            }
            break;

        case Q32_GESTURE_PAGE:
            if (code == SB_PAGEDOWN && q32_count == 2) {
                q32_row("h_heldpg", q32_h);
                q32_release();
            }
            break;

        case Q32_GESTURE_THUMB:
            if (code != SB_THUMBTRACK) {
                break;
            }
            if (q32_count == 1) {
                q32_move(q32_pointer.x + 10, q32_pointer.y);
            } else if (q32_count == 2) {
                q32_move(q32_pointer.x, q32_pointer.y + 150);
            } else if (q32_count == 3) {
                q32_move(q32_pointer.x + 10, q32_pointer.y - 150);
            } else if (q32_count == 4) {
                q32_row("h_heldth", q32_h);
                q32_release();
            }
            break;

        default:
            break;
    }
}

static void q32_scrolled(WPARAM wparam, LPARAM lparam)
{
    HWND bar = (HWND) lparam;
    UINT code = LOWORD(wparam);
    Q32ScrollInfo info;
    long position;
    long page;
    long result = -1;

    q32_get(bar, &info);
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
    if (code == SB_ENDSCROLL) {
        probe_start("ended");
        probe_window("c", bar);
        probe_window("cap", GetCapture());
        probe_end();
        if (q32_gesture != Q32_GESTURE_SIZE) {
            q32_held = 0;
        }
        return;
    }
    if (q32_active) {
        result = (long) SetScrollPos(bar, SB_CTL, (int) position, TRUE);
    }
    q32_count++;
    probe_start("moved");
    probe_window("c", bar);
    probe_u32("code", code);
    probe_s32("hi", (long) (short) HIWORD(wparam));
    probe_s32("from", info.nPos);
    probe_s32("track", info.nTrackPos);
    probe_s32("to", position);
    probe_s32("r", result);
    probe_window("cap", GetCapture());
    probe_end();
    q32_gesture_step(bar, code);
}

static LRESULT CALLBACK q32_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;
    int traced = q32_traced(message);

    if (message == WM_NCCREATE && q32_m == NULL) {
        probe_name_window(window, "m");
    }
    if (message == WM_PARENTNOTIFY && LOWORD(wparam) == WM_CREATE && q32_next_name != NULL) {
        probe_name_window((HWND) lparam, q32_next_name);
        *q32_next_slot = (HWND) lparam;
        q32_subclass((HWND) lparam);
        q32_next_name = NULL;
    }
    q32_depth++;
    if (traced) {
        q32_trace(q32_kind(), window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q32_TIMER) {
        q32_tick();
    } else if (message == WM_CTLCOLORSCROLLBAR) {
        if (q32_brush_mode == Q32_BRUSH_RED) {
            result = (LRESULT) q32_red;
        } else if (q32_brush_mode == Q32_BRUSH_ZERO) {
            result = 0;
        } else {
            result = DefWindowProcA(window, message, wparam, lparam);
        }
        if (!q32_brush_told) {
            q32_brush_told = 1;
            q32_brush_line((HBRUSH) result, (HDC) wparam);
        }
    } else if (message == WM_HSCROLL || message == WM_VSCROLL) {
        q32_scrolled(wparam, lparam);
    } else if (message == Q32_WM_ENTERSIZEMOVE) {
        if (q32_gesture == Q32_GESTURE_SIZE) {
            q32_key(VK_ESCAPE, Q32_SCAN_ESCAPE);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    } else if (message == Q32_WM_EXITSIZEMOVE) {
        result = DefWindowProcA(window, message, wparam, lparam);
        if (q32_gesture == Q32_GESTURE_SIZE) {
            q32_release();
            q32_held = 0;
        }
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
    } else {
        if (message == WM_DESTROY && window == q32_m) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        q32_result(message, result);
    }
    q32_depth--;
    return result;
}

static BOOL CALLBACK q32_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    int traced = q32_traced(message);

    if (q32_d == NULL) {
        q32_d = window;
        probe_name_window(window, "d");
    }
    if (message == WM_INITDIALOG) {
        q32_k = GetDlgItem(window, Q32_ID_CHECK);
        q32_r = GetDlgItem(window, Q32_ID_RADIO);
        probe_name_window(q32_k, "k");
        probe_name_window(q32_r, "r");
    }
    q32_depth++;
    if (traced) {
        q32_trace('X', window, message, wparam, lparam);
    }
    if (message == WM_NCDESTROY) {
        q32_d = NULL;
    }
    if (traced) {
        q32_result(message, message == WM_INITDIALOG ? TRUE : FALSE);
    }
    q32_depth--;
    return message == WM_INITDIALOG ? TRUE : FALSE;
}

static int q32_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q32_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q32_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q32";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    /* Windows 95's most extra bytes, for a window the scroll calls are pointed at by mistake. */
    window_class.lpfnWndProc = DefWindowProcA;
    window_class.cbWndExtra = 40;
    window_class.lpszClassName = "W95T_Q32N";
    RegisterClassA(&window_class);
    return 1;
}

static HWND q32_make(const char *name, HWND *slot, DWORD style, long x, long y, long width,
                     long height, UINT id)
{
    HWND window;

    q32_next_name = name;
    q32_next_slot = slot;
    window = CreateWindowExA(0, "ScrollBar", "", WS_CHILD | WS_VISIBLE | style, x, y, width,
                             height, q32_m, (HMENU) id, q32_instance, NULL);
    q32_next_name = NULL;
    /* Named from m's WM_PARENTNOTIFY, so that its line names it; here should none come. */
    if (window != NULL && *slot == NULL) {
        *slot = window;
        probe_name_window(window, name);
        q32_subclass(window);
    }
    return window;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    RECT client;
    int registered;

    q32_instance = GetModuleHandleA(NULL);
    probe_begin("Q32SBAR");
    probe_trace_mouse(1);
    q32_brush_told = 1;
    q32_red = CreateSolidBrush(RGB(255, 0, 0));
    registered = q32_register();
    q32_park();

    probe_phase("create");
    q32_m = CreateWindowExA(0, "W95T_Q32", "Q32M", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 40, 40,
                            360, 280, NULL, NULL, q32_instance, NULL);
    probe_check(registered && q32_m != NULL, "created");
    if (!registered || q32_m == NULL) {
        probe_finish();
    }
    GetClientRect(q32_m, &client);
    q32_make("h", &q32_h, SBS_HORZ | WS_TABSTOP, 10, 10, 200, 16, Q32_ID_H);
    q32_make("v", &q32_v, SBS_VERT, 230, 10, 16, 150, Q32_ID_V);
    q32_make("x", &q32_x, SBS_SIZEBOX, 280, 10, 16, 16, Q32_ID_X);
    q32_make("g", &q32_g, Q32_SBS_SIZEGRIP, client.right - 16, client.bottom - 16, 16, 16,
             Q32_ID_G);
    probe_check(q32_h != NULL && q32_v != NULL && q32_x != NULL && q32_g != NULL, "bars");
    if (q32_h == NULL || q32_v == NULL || q32_x == NULL || q32_g == NULL) {
        probe_finish();
    }
    q32_made("h", q32_h);
    q32_made("v", q32_v);
    q32_made("x", q32_x);
    q32_made("g", q32_g);

    probe_phase("show");
    ShowWindow(q32_m, SW_SHOW);
    UpdateWindow(q32_m);
    probe_phase("settle");
    SetTimer(q32_m, Q32_TIMER, Q32_TICK_MS, NULL);

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        if (q32_traced(message.message)) {
            probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        q32_dispatching = 1;
        DispatchMessageA(&message);
        q32_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    DeleteObject(q32_red);
    probe_check(!IsWindow(q32_m), "closed");
    probe_finish();
}
