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
 * Notepad's text box, made the way NOTEPAD.EXE 4.00.950 makes it. Window p is
 * a WS_OVERLAPPEDWINDOW at 40,40 300x200 whose window procedure does this for
 * its edit: WM_SIZE fits it to the client, WM_SETFOCUS and WM_ACTIVATE give it
 * the focus, WM_KILLFOCUS is forwarded to it. Once p exists, and before it is
 * shown, the edit e is made as Notepad makes it: WS_EX_CLIENTEDGE, "EDIT",
 * style 0x50300104 (WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
 * ES_NOHIDESEL | ES_MULTILINE), 600x400, id 15, then WM_SETFONT with
 * SYSTEM_FIXED_FONT and a posted EM_LIMITTEXT(0). Every message p receives is
 * traced, and every one GetMessageA returns.
 *
 * Each tick of a timer does one step, and an action that needs the input
 * queue is read back at the next tick, in its own phase:
 *   - created: e's rectangles and styles read back, its answers for the
 *     dialog code, the limit, the margins and the formatting rectangle, the
 *     fixed font's metrics, the scroll bars and every pixel of e; e is then
 *     fitted to p's client if Notepad's WM_SIZE has not already done so;
 *   - focus and settext: the focus, then a text T1 of five lines (a tab, a
 *     line wider than the box, an empty line), each line's index and
 *     length, and EM_LINEFROMCHAR and EM_LINELENGTH at the line edges;
 *   - sel and scroll: EM_SETSEL and EM_GETSEL in both forms, reversed and
 *     out of range, then EM_SCROLLCARET and EM_LINESCROLL;
 *   - undo: EM_REPLACESEL without and with undo, EM_UNDO twice,
 *     EM_EMPTYUNDOBUFFER and the modified flag;
 *   - type, nav and editkeys: scripts of keys sent with keybd_event, each
 *     followed by the selection, the first visible line, the line count,
 *     the length, the flags, the caret and the scroll bars: typing with
 *     Return and Tab, Backspace and Delete across a line end, Home, End, Up
 *     and Down, Ctrl+arrows, Shift selection, PgUp and PgDn over a 30-line
 *     text T2, then Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z, Shift+Del, Shift+Ins and
 *     Ctrl+Ins;
 *   - mouse: clicks, a drag, a Shift+click and double-clicks, placed from
 *     the font's metrics and the formatting rectangle;
 *   - bars: clicks on e's arrows and track;
 *   - clipboard: WM_COPY, WM_CUT, WM_PASTE and WM_CLEAR, what the clipboard
 *     then holds and in which formats, and a paste of the probe's own text
 *     with a bare LF;
 *   - limit: EM_LIMITTEXT two above the length, then four keys, and
 *     WM_SETTEXT and EM_REPLACESEL past a limit;
 *   - redraw and killfocus: WM_SETREDRAW around a WM_SETTEXT, and
 *     WM_KILLFOCUS sent to e with and without the focus;
 *   - wrap: Notepad's Word Wrap command as it does it (EM_FMTLINES,
 *     WM_GETTEXT, a new child with style 0x50200104, WM_SETTEXT, WM_SETFONT,
 *     DestroyWindow, EM_SETMODIFY, SetFocus), the wrapped lines, the text
 *     after EM_FMTLINES(TRUE), a word longer than a line, short words, and
 *     a narrower box;
 *   - pixels: two lines with a selection across the line end, with and
 *     without the focus, and the bars over T2;
 *   - handle: last, in case it does not survive: EM_GETHANDLE, and what
 *     LocalFlags, LocalSize and LocalLock make of the handle.
 * Text is printed with CR as '~', LF as '^' and tab as '>'. Pixels are one
 * character each, with Q15NCWIN's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Caret positions, horizontal scroll ranges, wrapped lines and the rows
 * through text depend on the font, which is Fixedsys on the reference
 * machine.
 */

#include "PROBE.H"

#define Q22_SCREEN_W 640
#define Q22_SCREEN_H 480
#define Q22_TICK_MS 300
#define Q22_TIMER 1
#define Q22_EDIT_ID 15

/* Notepad creates its edit with these. */
#define Q22_STYLE_PLAIN 0x50300104L
#define Q22_STYLE_WRAP 0x50200104L

/* Newer than the VC++ 2.0 headers, or spelled here to be sure. */
#define Q22_WS_EX_CLIENTEDGE 0x00000200L
#define Q22_WM_GETDLGCODE 0x0087
#define Q22_EM_GETMARGINS 0x00D4
#define Q22_EM_GETLIMITTEXT 0x00D5
#define Q22_SIF_ALL 0x0017

typedef struct Q22ScrollInfo
{
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} Q22ScrollInfo;

__declspec(dllimport) BOOL WINAPI GetScrollInfo(HWND window, int bar, Q22ScrollInfo *info);

#define Q22_SCAN_SHIFT 0x2A
#define Q22_SCAN_CONTROL 0x1D
#define Q22_SCAN_RETURN 0x1C
#define Q22_SCAN_TAB 0x0F
#define Q22_SCAN_BACK 0x0E
#define Q22_SCAN_A 0x1E
#define Q22_SCAN_B 0x30
#define Q22_SCAN_C 0x2E
#define Q22_SCAN_D 0x20
#define Q22_SCAN_V 0x2F
#define Q22_SCAN_X 0x2D
#define Q22_SCAN_Y 0x15
#define Q22_SCAN_Z 0x2C
/* An extended key: the flag rides above the scan code. */
#define Q22_EXT 0x100
#define Q22_SCAN_LEFT (0x4B | Q22_EXT)
#define Q22_SCAN_RIGHT (0x4D | Q22_EXT)
#define Q22_SCAN_UP (0x48 | Q22_EXT)
#define Q22_SCAN_DOWN (0x50 | Q22_EXT)
#define Q22_SCAN_HOME (0x47 | Q22_EXT)
#define Q22_SCAN_END (0x4F | Q22_EXT)
#define Q22_SCAN_PRIOR (0x49 | Q22_EXT)
#define Q22_SCAN_NEXT (0x51 | Q22_EXT)
#define Q22_SCAN_DELETE (0x53 | Q22_EXT)
#define Q22_SCAN_INSERT (0x52 | Q22_EXT)

#define Q22_SHIFT 1
#define Q22_CONTROL 2

/* What a script entry does. */
#define Q22_DO_KEY 0
#define Q22_DO_SETSEL 1
#define Q22_DO_TEXT 2
#define Q22_DO_CLICK 3
#define Q22_DO_DRAG 4
#define Q22_DO_SHIFTCLICK 5
#define Q22_DO_DBLCLICK 6
#define Q22_DO_BAR 7

/* What a script entry's reading shows besides the state. */
#define Q22_SHOW_NONE -1
#define Q22_SHOW_TAIL -2

/* Parts of e's scroll bars that Q22_DO_BAR clicks. */
#define Q22_BAR_UP 0
#define Q22_BAR_DOWN 1
#define Q22_BAR_TRACK 2
#define Q22_BAR_RIGHT 3

typedef struct Q22Act
{
    const char *name;
    int kind;
    BYTE vk;
    WORD scan;
    BYTE mods;
    long a;
    long b;
    long c;
    long d;
    long show;
    int clip;
} Q22Act;

static const char q22_t1[] =
    "First line\r\n\tTab\r\nThe third line is long enough to scroll sideways in the box"
    "\r\n\r\nend";

/* T1 has 84 characters; its lines start at 0, 12, 18, 79 and 81. */
#define Q22_T1_LENGTH 84

static HWND q22_p;
static HWND q22_e;
static HFONT q22_font;
static int q22_depth;
static int q22_dispatching;
static DWORD q22_step;
static DWORD q22_index;
static int q22_bounce = 1;
static const char *q22_naming;
static const Q22Act *q22_pending;
static char q22_t2[300];
static char q22_text_buffer[1024];
static long q22_line_height = 15;
static long q22_char_width = 8;
static RECT q22_format;

static DWORD q22_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q22_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q22_absolute(x, Q22_SCREEN_W),
                q22_absolute(y, Q22_SCREEN_H), 0, 0);
}

static void q22_button(int down)
{
    mouse_event(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q22_key(BYTE vk, WORD scan, int up)
{
    DWORD flags = 0;

    if ((scan & Q22_EXT) != 0) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    if (up) {
        flags |= KEYEVENTF_KEYUP;
    }
    keybd_event(vk, (BYTE) (scan & 0xFF), flags, 0);
}

static void q22_modifiers(BYTE mods, int up)
{
    if ((mods & Q22_CONTROL) != 0) {
        q22_key(VK_CONTROL, Q22_SCAN_CONTROL, up);
    }
    if ((mods & Q22_SHIFT) != 0) {
        q22_key(VK_SHIFT, Q22_SCAN_SHIFT, up);
    }
}

static void q22_press(BYTE vk, WORD scan, BYTE mods)
{
    q22_modifiers(mods, 0);
    q22_key(vk, scan, 0);
    q22_key(vk, scan, 1);
    q22_modifiers(mods, 1);
}

/* ---- pixels ---------------------------------------------------------------- */

typedef struct Q22Colour
{
    COLORREF colour;
    char code;
} Q22Colour;

static const Q22Colour q22_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q22_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q22_colours) / sizeof(q22_colours[0]); index++) {
        if (q22_colours[index].colour == colour) {
            return q22_colours[index].code;
        }
    }
    return '?';
}

static DWORD q22_put_count(char *text, DWORD length, DWORD count)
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

#define Q22_RUNS_CAP 600
#define Q22_CHUNK 48

/*
 * One row of @p width pixels from @p x0, as runs "<colour><count>", in lines
 * of at most two 24-character values, the most the trace writer keeps of one.
 * The first colour the table does not know is reported on a line of its own.
 */
static void q22_row(HDC dc, const char *name, long x0, long y, long width)
{
    static char runs[Q22_RUNS_CAP + 16];
    DWORD length = 0;
    long x = 0;
    DWORD part = 0;
    DWORD start;
    COLORREF unknown = 0;
    int has_unknown = 0;

    while (x < width && length < Q22_RUNS_CAP) {
        COLORREF colour = GetPixel(dc, x0 + x, y);
        char code = q22_colour_char(colour);
        DWORD count = 0;

        if (code == '?' && !has_unknown) {
            unknown = colour;
            has_unknown = 1;
        }
        while (x < width && q22_colour_char(GetPixel(dc, x0 + x, y)) == code) {
            x++;
            count++;
        }
        runs[length++] = code;
        length = q22_put_count(runs, length, count);
    }

    for (start = 0; start < length; start += Q22_CHUNK) {
        static const char *const keys[] = {"r0", "r1"};
        char field[25];
        DWORD offset;
        DWORD index;

        probe_start("px");
        probe_str("w", name);
        probe_s32("y", y);
        probe_u32("part", part++);
        for (offset = start; offset < start + Q22_CHUNK && offset < length; offset += 24) {
            for (index = 0; index < 24 && offset + index < length &&
                            offset + index < start + Q22_CHUNK;
                 index++) {
                field[index] = runs[offset + index];
            }
            field[index] = '\0';
            probe_str(keys[(offset - start) / 24], field);
        }
        probe_end();
    }
    if (has_unknown) {
        probe_start("pxq");
        probe_str("w", name);
        probe_s32("y", y);
        probe_hex("c", (DWORD) unknown);
        probe_end();
    }
}

/* Rows top..bottom-1 of a window, read through its window DC once painted. */
static void q22_rows(HWND window, const char *name, long x0, long width, long top, long bottom)
{
    HDC dc;
    long y;

    UpdateWindow(window);
    dc = GetWindowDC(window);
    for (y = top; y < bottom; y++) {
        q22_row(dc, name, x0, y, width);
    }
    ReleaseDC(window, dc);
}

/*
 * A window's edges and scroll bars without its middle: four rows across the
 * top, twenty across the bottom, and four columns on the left and twenty on
 * the right of every row between, each run-length coded.
 */
static void q22_frame_pixels(HWND window, const char *name)
{
    char part[16];
    DWORD length = 0;
    RECT rect;
    long width;
    long height;

    while (name[length] != '\0' && length < 10) {
        part[length] = name[length];
        length++;
    }
    part[length] = '_';
    GetWindowRect(window, &rect);
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    probe_start("pixels");
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_end();
    part[length + 1] = 't';
    part[length + 2] = '\0';
    q22_rows(window, part, 0, width, 0, 4);
    part[length + 1] = 'l';
    q22_rows(window, part, 0, 4, 4, height - 20);
    part[length + 1] = 'r';
    q22_rows(window, part, width - 20, 20, 4, height - 20);
    part[length + 1] = 'b';
    q22_rows(window, part, 0, width, height - 20, height);
}

/* ---- what e holds and shows ------------------------------------------------ */

static DWORD q22_send(UINT message, WPARAM wparam, LPARAM lparam)
{
    return (DWORD) SendMessageA(q22_e, message, wparam, lparam);
}

/*
 * A line for what a call answered. The call is made before the line starts:
 * one that makes e notify p would otherwise have the notification's trace
 * line written over the half-built one.
 */
static void q22_answer(const char *name, const char *key, DWORD value)
{
    probe_start(name);
    probe_hex(key, value);
    probe_end();
}

static DWORD q22_fetch(void)
{
    DWORD length;

    q22_text_buffer[0] = '\0';
    length = q22_send(WM_GETTEXT, sizeof(q22_text_buffer), (LPARAM) q22_text_buffer);
    if (length >= sizeof(q22_text_buffer)) {
        length = sizeof(q22_text_buffer) - 1;
    }
    q22_text_buffer[length] = '\0';
    return length;
}

static char q22_visible(char value)
{
    if (value == '\r') {
        return '~';
    }
    if (value == '\n') {
        return '^';
    }
    if (value == '\t') {
        return '>';
    }
    return value;
}

/*
 * The text from @p from, at most 72 characters, or the last 48 for SHOW_TAIL.
 * The third 24 goes on a line of its own: with a long step name, one line
 * would pass the trace writer's 120 characters.
 */
static void q22_text(const char *at, long from)
{
    static const char *const keys[] = {"t0", "t1", "t2"};
    char field[25];
    DWORD length = q22_fetch();
    DWORD start;
    DWORD part;
    DWORD index;

    if (from == Q22_SHOW_TAIL) {
        from = length > 48 ? (long) length - 48 : 0;
    }
    start = (DWORD) from;
    probe_start("text");
    probe_str("at", at);
    probe_u32("from", start);
    for (part = 0; part < 3 && start < length; part++) {
        if (part == 2) {
            probe_end();
            probe_start("text");
            probe_str("at", at);
        }
        for (index = 0; index < 24 && start < length; index++) {
            field[index] = q22_visible(q22_text_buffer[start]);
            start++;
        }
        field[index] = '\0';
        probe_str(keys[part], field);
    }
    probe_end();
}

static void q22_state(const char *at)
{
    DWORD start = 0;
    DWORD end = 0;
    DWORD packed = q22_send(EM_GETSEL, (WPARAM) &start, (LPARAM) &end);

    probe_start("state");
    probe_str("at", at);
    probe_point("sel", (long) start, (long) end);
    probe_u32("first", q22_send(EM_GETFIRSTVISIBLELINE, 0, 0));
    probe_u32("lines", q22_send(EM_GETLINECOUNT, 0, 0));
    probe_u32("len", q22_send(WM_GETTEXTLENGTH, 0, 0));
    probe_u32("mod", q22_send(EM_GETMODIFY, 0, 0));
    probe_u32("undo", q22_send(EM_CANUNDO, 0, 0));
    probe_end();
    if (packed != (DWORD) MAKELONG(start, end)) {
        probe_start("packed");
        probe_str("at", at);
        probe_hex("r", packed);
        probe_end();
    }
}

static void q22_caret(const char *at)
{
    POINT caret;

    caret.x = -1;
    caret.y = -1;
    GetCaretPos(&caret);
    probe_start("caret");
    probe_str("at", at);
    probe_point("pos", caret.x, caret.y);
    probe_window("focus", GetFocus());
    probe_end();
}

static void q22_bar(const char *key, int bar, int *result)
{
    Q22ScrollInfo info;
    RECT values;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q22_SIF_ALL;
    *result = GetScrollInfo(q22_e, bar, &info) ? 1 : 0;
    values.left = info.nMin;
    values.top = info.nMax;
    values.right = (long) info.nPage;
    values.bottom = info.nPos;
    probe_rect(key, &values);
}

static void q22_scroll(const char *at)
{
    int vertical;
    int horizontal;

    probe_start("scroll");
    probe_str("at", at);
    q22_bar("v", SB_VERT, &vertical);
    q22_bar("h", SB_HORZ, &horizontal);
    probe_u32("vr", (DWORD) vertical);
    probe_u32("hr", (DWORD) horizontal);
    probe_end();
}

/* Every line's index and length, at most 12 of them, and the two edge cases. */
static void q22_lines(const char *at)
{
    DWORD count = q22_send(EM_GETLINECOUNT, 0, 0);
    DWORD line;

    probe_start("lines");
    probe_str("at", at);
    probe_u32("n", count);
    probe_s32("past", (long) q22_send(EM_LINEINDEX, count, 0));
    probe_s32("current", (long) q22_send(EM_LINEINDEX, (WPARAM) -1, 0));
    probe_end();
    for (line = 0; line < count && line < 12; line++) {
        DWORD index = q22_send(EM_LINEINDEX, line, 0);

        probe_start("line");
        probe_str("at", at);
        probe_u32("i", line);
        probe_s32("index", (long) index);
        probe_u32("len", q22_send(EM_LINELENGTH, index, 0));
        probe_end();
    }
}

static void q22_reading(const char *at, long show)
{
    q22_state(at);
    q22_caret(at);
    q22_scroll(at);
    if (show != Q22_SHOW_NONE) {
        q22_text(at, show);
    }
}

/* ---- the clipboard ----------------------------------------------------------- */

static void q22_clip(const char *at)
{
    static const UINT formats[] = {CF_TEXT, CF_OEMTEXT, 13, 16};
    char list[25];
    DWORD length = 0;
    DWORD available = 0;
    DWORD index;
    UINT format = 0;
    HANDLE data;

    probe_start("clip");
    probe_str("at", at);
    probe_u32("open", (DWORD) OpenClipboard(q22_p));
    for (index = 0; index < sizeof(formats) / sizeof(formats[0]); index++) {
        if (IsClipboardFormatAvailable(formats[index])) {
            available |= (DWORD) 1 << index;
        }
    }
    probe_hex("avail", available);
    probe_u32("count", (DWORD) CountClipboardFormats());
    for (index = 0; index < 4; index++) {
        format = EnumClipboardFormats(format);
        if (format == 0) {
            break;
        }
        if (length != 0) {
            list[length++] = ',';
        }
        length = q22_put_count(list, length, format);
    }
    list[length] = '\0';
    probe_str("enum", list);
    probe_window("owner", GetClipboardOwner());
    probe_end();

    data = GetClipboardData(CF_TEXT);
    probe_start("clip_text");
    probe_str("at", at);
    probe_set("h", data);
    if (data != NULL) {
        const char *text = (const char *) GlobalLock(data);
        char field[25];

        probe_u32("size", (DWORD) GlobalSize(data));
        if (text != NULL) {
            for (index = 0; index < 24 && text[index] != '\0'; index++) {
                field[index] = q22_visible(text[index]);
            }
            field[index] = '\0';
            probe_str("t", field);
            GlobalUnlock(data);
        }
    }
    probe_end();
    CloseClipboard();
}

/* The probe's own CF_TEXT, so the edit has something else to paste. */
static void q22_set_clipboard(const char *text)
{
    DWORD length = 0;
    HGLOBAL block;
    char *bytes;
    DWORD index;

    while (text[length] != '\0') {
        length++;
    }
    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, length + 1);
    bytes = (char *) GlobalLock(block);
    for (index = 0; index <= length; index++) {
        bytes[index] = text[index];
    }
    GlobalUnlock(block);
    probe_start("clip_set");
    probe_u32("open", (DWORD) OpenClipboard(q22_p));
    probe_u32("empty", (DWORD) EmptyClipboard());
    probe_str("same", SetClipboardData(CF_TEXT, block) == block ? "yes" : "no");
    probe_str("again", GetClipboardData(CF_TEXT) == block ? "yes" : "no");
    probe_u32("close", (DWORD) CloseClipboard());
    probe_end();
}

/* ---- scripts ------------------------------------------------------------------ */

static void q22_set_text(long which)
{
    SetWindowTextA(q22_e, which == 2 ? q22_t2 : q22_t1);
}

/* Where column @p column of visible line @p line is on the screen. */
static void q22_cell(long column, long line, int middle, POINT *point)
{
    point->x = q22_format.left + column * q22_char_width + (middle ? q22_char_width / 2 : 1);
    point->y = q22_format.top + line * q22_line_height + q22_line_height / 2;
    ClientToScreen(q22_e, point);
}

static void q22_bar_point(long part, POINT *point)
{
    RECT rect;

    GetWindowRect(q22_e, &rect);
    if (part == Q22_BAR_RIGHT) {
        point->x = rect.right - 2 - 16 - 8;
        point->y = rect.bottom - 2 - 8;
        return;
    }
    point->x = rect.right - 2 - 8;
    if (part == Q22_BAR_UP) {
        point->y = rect.top + 2 + 8;
    } else if (part == Q22_BAR_DOWN) {
        point->y = rect.bottom - 2 - 16 - 8;
    } else {
        point->y = rect.bottom - 2 - 16 - 16 - 4;
    }
}

static void q22_act(const Q22Act *act)
{
    POINT point;

    probe_phase(act->name);
    switch (act->kind) {
        case Q22_DO_KEY:
            q22_press(act->vk, act->scan, act->mods);
            break;

        case Q22_DO_SETSEL:
            q22_send(EM_SETSEL, (WPARAM) act->a, (LPARAM) act->b);
            break;

        case Q22_DO_TEXT:
            q22_set_text(act->a);
            break;

        case Q22_DO_CLICK:
        case Q22_DO_SHIFTCLICK:
        case Q22_DO_DBLCLICK:
            q22_cell(act->a, act->b, 0, &point);
            q22_move(point.x, point.y);
            if (act->kind == Q22_DO_SHIFTCLICK) {
                q22_key(VK_SHIFT, Q22_SCAN_SHIFT, 0);
            }
            q22_button(1);
            q22_button(0);
            if (act->kind == Q22_DO_DBLCLICK) {
                q22_button(1);
                q22_button(0);
            }
            if (act->kind == Q22_DO_SHIFTCLICK) {
                q22_key(VK_SHIFT, Q22_SCAN_SHIFT, 1);
            }
            break;

        case Q22_DO_DRAG:
            q22_cell(act->a, act->b, 0, &point);
            q22_move(point.x, point.y);
            q22_button(1);
            q22_cell(act->c, act->d, 0, &point);
            q22_move(point.x, point.y);
            q22_button(0);
            break;

        case Q22_DO_BAR:
            q22_bar_point(act->a, &point);
            q22_move(point.x, point.y);
            q22_button(1);
            q22_button(0);
            break;

        default:
            break;
    }
}

static void q22_read_back(const Q22Act *act)
{
    q22_reading(act->name, act->show);
    if (act->clip) {
        q22_clip(act->name);
    }
}

/*
 * Runs one entry of @p script per tick; the entry's reading comes at the start
 * of the next tick, so the input it queued has been handled by then.
 */
static int q22_run(const Q22Act *script, DWORD count)
{
    if (q22_index == count) {
        q22_index = 0;
        return 1;
    }
    q22_act(&script[q22_index]);
    q22_pending = &script[q22_index];
    q22_index++;
    return 0;
}

#define Q22_COUNT(table) ((DWORD) (sizeof(table) / sizeof((table)[0])))

static const Q22Act q22_type[] = {
    {"type_end", Q22_DO_SETSEL, 0, 0, 0, Q22_T1_LENGTH, Q22_T1_LENGTH, 0, 0, Q22_SHOW_NONE, 0},
    {"type_x", Q22_DO_KEY, 'X', Q22_SCAN_X, 0, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_return", Q22_DO_KEY, VK_RETURN, Q22_SCAN_RETURN, 0, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_tab", Q22_DO_KEY, VK_TAB, Q22_SCAN_TAB, 0, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_y", Q22_DO_KEY, 'Y', Q22_SCAN_Y, 0, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_home", Q22_DO_KEY, VK_HOME, Q22_SCAN_HOME, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"type_back", Q22_DO_KEY, VK_BACK, Q22_SCAN_BACK, 0, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_shift_y", Q22_DO_KEY, 'Y', Q22_SCAN_Y, Q22_SHIFT, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"type_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"del_first", Q22_DO_KEY, VK_DELETE, Q22_SCAN_DELETE, 0, 0, 0, 0, 0, 0, 0},
    {"at_eol", Q22_DO_SETSEL, 0, 0, 0, 9, 9, 0, 0, Q22_SHOW_NONE, 0},
    {"del_eol", Q22_DO_KEY, VK_DELETE, Q22_SCAN_DELETE, 0, 0, 0, 0, 0, 0, 0},
    {"del_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"at_bol", Q22_DO_SETSEL, 0, 0, 0, 12, 12, 0, 0, Q22_SHOW_NONE, 0},
    {"back_bol", Q22_DO_KEY, VK_BACK, Q22_SCAN_BACK, 0, 0, 0, 0, 0, 0, 0},
    {"back_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
};

static const Q22Act q22_nav[] = {
    {"col5", Q22_DO_SETSEL, 0, 0, 0, 5, 5, 0, 0, Q22_SHOW_NONE, 0},
    {"down1", Q22_DO_KEY, VK_DOWN, Q22_SCAN_DOWN, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"down2", Q22_DO_KEY, VK_DOWN, Q22_SCAN_DOWN, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"up1", Q22_DO_KEY, VK_UP, Q22_SCAN_UP, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"end", Q22_DO_KEY, VK_END, Q22_SCAN_END, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"home", Q22_DO_KEY, VK_HOME, Q22_SCAN_HOME, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"right", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"line2", Q22_DO_SETSEL, 0, 0, 0, 18, 18, 0, 0, Q22_SHOW_NONE, 0},
    {"cright1", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"cright2", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"cright3", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"cleft1", Q22_DO_KEY, VK_LEFT, Q22_SCAN_LEFT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"at_box", Q22_DO_SETSEL, 0, 0, 0, 74, 74, 0, 0, Q22_SHOW_NONE, 0},
    {"cright_eol", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE,
     0},
    {"cright_eol2", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE,
     0},
    {"cleft_bol", Q22_DO_KEY, VK_LEFT, Q22_SCAN_LEFT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"line2b", Q22_DO_SETSEL, 0, 0, 0, 18, 18, 0, 0, Q22_SHOW_NONE, 0},
    {"shift_end", Q22_DO_KEY, VK_END, Q22_SCAN_END, Q22_SHIFT, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"shift_down", Q22_DO_KEY, VK_DOWN, Q22_SCAN_DOWN, Q22_SHIFT, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"shift_cleft", Q22_DO_KEY, VK_LEFT, Q22_SCAN_LEFT, Q22_SHIFT | Q22_CONTROL, 0, 0, 0, 0,
     Q22_SHOW_NONE, 0},
    {"reversed", Q22_DO_SETSEL, 0, 0, 0, 5, 2, 0, 0, Q22_SHOW_NONE, 0},
    {"reversed_right", Q22_DO_KEY, VK_RIGHT, Q22_SCAN_RIGHT, Q22_SHIFT, 0, 0, 0, 0,
     Q22_SHOW_NONE, 0},
    {"left_collapse", Q22_DO_KEY, VK_LEFT, Q22_SCAN_LEFT, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_end", Q22_DO_KEY, VK_END, Q22_SCAN_END, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_home", Q22_DO_KEY, VK_HOME, Q22_SCAN_HOME, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"t2", Q22_DO_TEXT, 0, 0, 0, 2, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"pgdn1", Q22_DO_KEY, VK_NEXT, Q22_SCAN_NEXT, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"pgdn2", Q22_DO_KEY, VK_NEXT, Q22_SCAN_NEXT, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"pgup1", Q22_DO_KEY, VK_PRIOR, Q22_SCAN_PRIOR, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"shift_pgdn", Q22_DO_KEY, VK_NEXT, Q22_SCAN_NEXT, Q22_SHIFT, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_end2", Q22_DO_KEY, VK_END, Q22_SCAN_END, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"up_last", Q22_DO_KEY, VK_UP, Q22_SCAN_UP, 0, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_down", Q22_DO_KEY, VK_DOWN, Q22_SCAN_DOWN, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_home2", Q22_DO_KEY, VK_HOME, Q22_SCAN_HOME, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE,
     0},
    {"nav_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
};

static const Q22Act q22_editkeys[] = {
    {"sel_first", Q22_DO_SETSEL, 0, 0, 0, 0, 5, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_c", Q22_DO_KEY, 'C', Q22_SCAN_C, Q22_CONTROL, 0, 0, 0, 0, 0, 1},
    {"sel_tab", Q22_DO_SETSEL, 0, 0, 0, 12, 16, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_x", Q22_DO_KEY, 'X', Q22_SCAN_X, Q22_CONTROL, 0, 0, 0, 0, 0, 1},
    {"at_end", Q22_DO_SETSEL, 0, 0, 0, 80, 80, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_v", Q22_DO_KEY, 'V', Q22_SCAN_V, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"ctrl_z", Q22_DO_KEY, 'Z', Q22_SCAN_Z, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"ctrl_z2", Q22_DO_KEY, 'Z', Q22_SCAN_Z, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_TAIL, 0},
    {"sel_word", Q22_DO_SETSEL, 0, 0, 0, 0, 5, 0, 0, Q22_SHOW_NONE, 0},
    {"shift_del", Q22_DO_KEY, VK_DELETE, Q22_SCAN_DELETE, Q22_SHIFT, 0, 0, 0, 0, 0, 1},
    {"shift_ins", Q22_DO_KEY, VK_INSERT, Q22_SCAN_INSERT, Q22_SHIFT, 0, 0, 0, 0, 0, 0},
    {"sel_three", Q22_DO_SETSEL, 0, 0, 0, 0, 3, 0, 0, Q22_SHOW_NONE, 0},
    {"ctrl_ins", Q22_DO_KEY, VK_INSERT, Q22_SCAN_INSERT, Q22_CONTROL, 0, 0, 0, 0, Q22_SHOW_NONE,
     1},
    {"ctrl_a", Q22_DO_KEY, 'A', Q22_SCAN_A, Q22_CONTROL, 0, 0, 0, 0, 0, 0},
    {"keys_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
};

static const Q22Act q22_mouse[] = {
    {"click_l2c3", Q22_DO_CLICK, 0, 0, 0, 3, 2, 0, 0, Q22_SHOW_NONE, 0},
    {"drag_l2", Q22_DO_DRAG, 0, 0, 0, 0, 2, 9, 2, Q22_SHOW_NONE, 0},
    {"shift_click", Q22_DO_SHIFTCLICK, 0, 0, 0, 2, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"drag_lines", Q22_DO_DRAG, 0, 0, 0, 6, 0, 2, 1, Q22_SHOW_NONE, 0},
    {"dbl_third", Q22_DO_DBLCLICK, 0, 0, 0, 6, 2, 0, 0, Q22_SHOW_NONE, 0},
    {"dbl_space", Q22_DO_DBLCLICK, 0, 0, 0, 9, 2, 0, 0, Q22_SHOW_NONE, 0},
    {"dbl_tab", Q22_DO_DBLCLICK, 0, 0, 0, 2, 1, 0, 0, Q22_SHOW_NONE, 0},
    {"click_past_eol", Q22_DO_CLICK, 0, 0, 0, 20, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"click_below", Q22_DO_CLICK, 0, 0, 0, 1, 7, 0, 0, Q22_SHOW_NONE, 0},
};

static const Q22Act q22_bars[] = {
    {"bars_t2", Q22_DO_TEXT, 0, 0, 0, 2, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_down", Q22_DO_BAR, 0, 0, 0, Q22_BAR_DOWN, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_down2", Q22_DO_BAR, 0, 0, 0, Q22_BAR_DOWN, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_track", Q22_DO_BAR, 0, 0, 0, Q22_BAR_TRACK, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_up", Q22_DO_BAR, 0, 0, 0, Q22_BAR_UP, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bars_t1", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_right", Q22_DO_BAR, 0, 0, 0, Q22_BAR_RIGHT, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bar_right2", Q22_DO_BAR, 0, 0, 0, Q22_BAR_RIGHT, 0, 0, 0, Q22_SHOW_NONE, 0},
    {"bars_reset", Q22_DO_TEXT, 0, 0, 0, 1, 0, 0, 0, Q22_SHOW_NONE, 0},
};

/* ---- steps -------------------------------------------------------------------- */

static void q22_font_metrics(void)
{
    TEXTMETRICA metrics;
    SIZE size;
    HDC dc = GetDC(q22_e);
    HGDIOBJ old = SelectObject(dc, q22_font);

    probe_zero(&metrics, sizeof(metrics));
    GetTextMetricsA(dc, &metrics);
    probe_start("font");
    probe_s32("h", metrics.tmHeight);
    probe_s32("asc", metrics.tmAscent);
    probe_s32("desc", metrics.tmDescent);
    probe_s32("int", metrics.tmInternalLeading);
    probe_s32("ext", metrics.tmExternalLeading);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("max", metrics.tmMaxCharWidth);
    probe_end();
    probe_start("font_more");
    probe_s32("weight", metrics.tmWeight);
    probe_hex("pitch", (DWORD) metrics.tmPitchAndFamily);
    probe_u32("charset", (DWORD) metrics.tmCharSet);
    size.cx = -1;
    size.cy = -1;
    GetTextExtentPointA(dc, "Wi", 2, &size);
    probe_point("wi", size.cx, size.cy);
    probe_end();
    SelectObject(dc, old);
    ReleaseDC(q22_e, dc);
    if (metrics.tmHeight > 0 && metrics.tmAveCharWidth > 0) {
        q22_line_height = metrics.tmHeight;
        q22_char_width = metrics.tmAveCharWidth;
    }
}

static void q22_format_rect(const char *at)
{
    probe_zero(&q22_format, sizeof(q22_format));
    q22_send(EM_GETRECT, 0, (LPARAM) &q22_format);
    probe_start("format");
    probe_str("at", at);
    probe_rect("rc", &q22_format);
    probe_end();
}

static int q22_created(void)
{
    RECT rect;
    RECT client;
    LONG width;
    LONG height;

    probe_phase("created");
    GetWindowRect(q22_e, &rect);
    probe_start("edit_window");
    probe_rect("rc", &rect);
    probe_end();
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    GetClientRect(q22_e, &rect);
    probe_start("edit_client");
    probe_rect("rc", &rect);
    probe_end();
    GetClientRect(q22_p, &client);
    probe_start("p_client");
    probe_rect("rc", &client);
    probe_end();
    probe_start("styles");
    probe_hex("style", (DWORD) GetWindowLongA(q22_e, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q22_e, GWL_EXSTYLE));
    probe_end();
    probe_start("answers");
    probe_hex("dlgcode", q22_send(Q22_WM_GETDLGCODE, 0, 0));
    probe_hex("limit", q22_send(Q22_EM_GETLIMITTEXT, 0, 0));
    probe_hex("margins", q22_send(Q22_EM_GETMARGINS, 0, 0));
    probe_str("font", (HFONT) q22_send(WM_GETFONT, 0, 0) == q22_font ? "fixed" : "other");
    probe_end();
    q22_format_rect("created");
    q22_font_metrics();
    q22_reading("created", Q22_SHOW_NONE);
    if (width != client.right || height != client.bottom) {
        probe_start("fitted");
        probe_s32("w", width);
        probe_s32("h", height);
        probe_end();
        MoveWindow(q22_e, 0, 0, client.right, client.bottom, TRUE);
        q22_format_rect("fitted");
        q22_scroll("fitted");
    }
    q22_frame_pixels(q22_e, "empty");
    return 1;
}

static int q22_focus(void)
{
    probe_phase("focus");
    SetFocus(q22_e);
    q22_caret("focus");
    return 1;
}

static void q22_line_from_char(const char *at, const long *chars, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        probe_start("lfc");
        probe_str("at", at);
        probe_s32("c", chars[index]);
        probe_s32("line", (long) q22_send(EM_LINEFROMCHAR, (WPARAM) chars[index], 0));
        probe_s32("llen", (long) q22_send(EM_LINELENGTH, (WPARAM) chars[index], 0));
        probe_end();
    }
}

static int q22_settext(void)
{
    static const long chars[] = {0, 9, 10, 11, 12, 16, 17, 18, 76, 77, 78, 79, 80, 81, 84, 85, -1};
    DWORD result;

    probe_phase("settext");
    result = (DWORD) SetWindowTextA(q22_e, q22_t1);
    probe_start("settext");
    probe_u32("r", result);
    probe_end();
    q22_reading("settext", 0);
    probe_check(q22_send(WM_GETTEXTLENGTH, 0, 0) == Q22_T1_LENGTH, "t1_length");
    q22_lines("settext");
    q22_line_from_char("settext", chars, Q22_COUNT(chars));
    q22_send(EM_SETSEL, 20, 30);
    q22_line_from_char("sel20_30", chars + Q22_COUNT(chars) - 1, 1);
    q22_send(EM_SETSEL, 0, 0);
    return 1;
}

static int q22_sel(void)
{
    static const long cases[][2] = {{2, 5}, {5, 2}, {0, -1}, {-1, 0}, {70, 200}, {200, 300}};
    DWORD index;
    DWORD result;

    probe_phase("sel");
    for (index = 0; index < Q22_COUNT(cases); index++) {
        char name[8];

        name[0] = 's';
        name[1] = 'e';
        name[2] = 'l';
        name[3] = (char) ('0' + index);
        name[4] = '\0';
        result = q22_send(EM_SETSEL, (WPARAM) cases[index][0], (LPARAM) cases[index][1]);
        probe_start("setsel");
        probe_s32("a", cases[index][0]);
        probe_s32("b", cases[index][1]);
        probe_hex("r", result);
        probe_end();
        q22_state(name);
        q22_caret(name);
    }
    probe_start("getsel_null");
    probe_hex("r", q22_send(EM_GETSEL, 0, 0));
    probe_end();
    q22_send(EM_SETSEL, 0, 0);
    return 1;
}

static int q22_scrolling(void)
{
    probe_phase("scrollcaret");
    q22_send(EM_SETSEL, 76, 76);
    q22_answer("scrollcaret", "r", q22_send(EM_SCROLLCARET, 0, 0));
    q22_reading("scrollcaret", Q22_SHOW_NONE);
    q22_send(EM_SETSEL, 0, 0);
    q22_send(EM_SCROLLCARET, 0, 0);
    q22_reading("scrollcaret_back", Q22_SHOW_NONE);
    probe_phase("linescroll");
    q22_answer("linescroll", "down2", q22_send(EM_LINESCROLL, 0, 2));
    q22_reading("linescroll_down2", Q22_SHOW_NONE);
    q22_answer("linescroll", "right5", q22_send(EM_LINESCROLL, 5, 0));
    q22_reading("linescroll_right5", Q22_SHOW_NONE);
    q22_answer("linescroll", "back", q22_send(EM_LINESCROLL, (WPARAM) -5, (LPARAM) -2));
    q22_reading("linescroll_back", Q22_SHOW_NONE);
    return 1;
}

static int q22_undo(void)
{
    probe_phase("replace_noundo");
    q22_send(EM_SETSEL, 6, 10);
    q22_answer("replacesel", "r", q22_send(EM_REPLACESEL, 0, (LPARAM) "row"));
    q22_reading("replace_noundo", 0);
    probe_phase("undo1");
    q22_answer("undo", "r", q22_send(EM_UNDO, 0, 0));
    q22_reading("undo1", 0);
    probe_phase("replace_undo");
    q22_set_text(1);
    q22_send(EM_SETSEL, 6, 10);
    q22_send(EM_REPLACESEL, 1, (LPARAM) "row");
    q22_reading("replace_undo", 0);
    probe_phase("undo2");
    q22_answer("undo", "r", q22_send(EM_UNDO, 0, 0));
    q22_reading("undo2", 0);
    probe_phase("undo3");
    q22_answer("undo", "r", q22_send(EM_UNDO, 0, 0));
    q22_reading("undo3", 0);
    probe_phase("emptyundo");
    q22_send(EM_EMPTYUNDOBUFFER, 0, 0);
    q22_send(EM_SETMODIFY, 0, 0);
    q22_reading("emptyundo", Q22_SHOW_NONE);
    q22_set_text(1);
    q22_reading("undo_reset", Q22_SHOW_NONE);
    return 1;
}

static int q22_type_step(void)
{
    return q22_run(q22_type, Q22_COUNT(q22_type));
}

static int q22_nav_step(void)
{
    return q22_run(q22_nav, Q22_COUNT(q22_nav));
}

static int q22_editkeys_step(void)
{
    return q22_run(q22_editkeys, Q22_COUNT(q22_editkeys));
}

static int q22_mouse_step(void)
{
    if (q22_index == 0) {
        q22_send(EM_SETSEL, 0, 0);
        q22_send(EM_SCROLLCARET, 0, 0);
        q22_format_rect("mouse");
    }
    if (q22_run(q22_mouse, Q22_COUNT(q22_mouse))) {
        return 1;
    }
    return 0;
}

static int q22_bars_step(void)
{
    return q22_run(q22_bars, Q22_COUNT(q22_bars));
}

static int q22_clipboard(void)
{
    DWORD length;

    probe_phase("wm_copy");
    q22_send(EM_SETSEL, 0, 5);
    q22_send(WM_COPY, 0, 0);
    q22_reading("wm_copy", Q22_SHOW_NONE);
    q22_clip("wm_copy");

    probe_phase("wm_cut");
    q22_send(EM_SETSEL, 12, 16);
    q22_send(WM_CUT, 0, 0);
    q22_reading("wm_cut", 0);
    q22_clip("wm_cut");

    probe_phase("wm_paste");
    length = q22_send(WM_GETTEXTLENGTH, 0, 0);
    q22_send(EM_SETSEL, length, length);
    q22_send(WM_PASTE, 0, 0);
    q22_reading("wm_paste", Q22_SHOW_TAIL);

    probe_phase("wm_clear");
    q22_send(EM_SETSEL, 0, 1);
    q22_send(WM_CLEAR, 0, 0);
    q22_reading("wm_clear", 0);
    q22_clip("wm_clear");

    probe_phase("own_text");
    q22_set_clipboard("a\nb\r\nc");
    q22_clip("own_text");
    q22_send(EM_SETSEL, 0, 0);
    q22_send(WM_PASTE, 0, 0);
    q22_reading("own_paste", 0);
    q22_lines("own_paste");

    probe_phase("closed_get");
    probe_start("closed_get");
    probe_set("h", GetClipboardData(CF_TEXT));
    probe_end();

    probe_phase("empty_paste");
    OpenClipboard(q22_p);
    EmptyClipboard();
    CloseClipboard();
    q22_send(EM_SETSEL, 0, 0);
    q22_send(WM_PASTE, 0, 0);
    q22_reading("empty_paste", 0);
    q22_clip("empty_paste");
    q22_set_text(1);
    return 1;
}

static int q22_limit(void)
{
    if (q22_index == 0) {
        probe_phase("limit");
        SetFocus(q22_e);
        q22_send(EM_SETSEL, Q22_T1_LENGTH, Q22_T1_LENGTH);
        q22_send(EM_LIMITTEXT, Q22_T1_LENGTH + 2, 0);
        probe_start("limit");
        probe_u32("get", q22_send(Q22_EM_GETLIMITTEXT, 0, 0));
        probe_end();
        q22_press('A', Q22_SCAN_A, 0);
        q22_press('B', Q22_SCAN_B, 0);
        q22_press('C', Q22_SCAN_C, 0);
        q22_press('D', Q22_SCAN_D, 0);
        q22_index = 1;
        return 0;
    }
    q22_index = 0;
    q22_reading("limit_typed", Q22_SHOW_TAIL);

    probe_phase("limit_settext");
    q22_send(EM_LIMITTEXT, 5, 0);
    probe_start("limit");
    probe_u32("get", q22_send(Q22_EM_GETLIMITTEXT, 0, 0));
    probe_end();
    q22_set_text(1);
    q22_reading("limit_settext", Q22_SHOW_NONE);

    probe_phase("limit_replace");
    q22_send(EM_SETSEL, 0, 0);
    q22_send(EM_REPLACESEL, 1, (LPARAM) "zz");
    q22_reading("limit_replace", 0);

    probe_phase("limit_zero");
    q22_send(EM_LIMITTEXT, 0, 0);
    probe_start("limit");
    probe_hex("get", q22_send(Q22_EM_GETLIMITTEXT, 0, 0));
    probe_end();
    q22_set_text(1);
    return 1;
}

static void q22_update_rect(const char *at)
{
    RECT rect;
    BOOL any;

    probe_zero(&rect, sizeof(rect));
    any = GetUpdateRect(q22_e, &rect, FALSE);
    probe_start("update");
    probe_str("at", at);
    probe_u32("any", (DWORD) any);
    probe_rect("rc", &rect);
    probe_end();
}

static int q22_redraw(void)
{
    probe_phase("redraw_off");
    UpdateWindow(q22_e);
    q22_send(WM_SETREDRAW, FALSE, 0);
    q22_set_text(2);
    q22_update_rect("redraw_off");
    probe_phase("redraw_on");
    q22_send(WM_SETREDRAW, TRUE, 0);
    q22_update_rect("redraw_on");
    q22_reading("redraw_on", Q22_SHOW_NONE);
    q22_set_text(1);
    UpdateWindow(q22_e);
    return 1;
}

static int q22_killfocus(void)
{
    probe_phase("kill_focused");
    SetFocus(q22_e);
    q22_send(WM_KILLFOCUS, 0, 0);
    q22_caret("kill_focused");
    probe_phase("focus_p");
    q22_bounce = 0;
    SetFocus(q22_p);
    q22_caret("focus_p");
    probe_phase("kill_unfocused");
    q22_send(WM_KILLFOCUS, 0, 0);
    q22_caret("kill_unfocused");
    probe_phase("focus_back");
    q22_bounce = 1;
    SetFocus(q22_e);
    q22_caret("focus_back");
    return 1;
}

static void q22_long_word(char *text, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        text[index] = (char) ('a' + index % 26);
    }
    text[count] = '\0';
}

static void q22_short_words(char *text, DWORD words)
{
    DWORD index;
    DWORD length = 0;

    for (index = 0; index < words; index++) {
        text[length++] = (char) ('a' + index % 26);
        text[length++] = (char) ('a' + index % 26);
        text[length++] = (char) ('a' + index % 26);
        text[length++] = ' ';
    }
    text[length] = '\0';
}

/* Where every soft break is once EM_FMTLINES has marked them. */
static void q22_breaks(const char *at)
{
    DWORD length = q22_fetch();
    DWORD index;
    DWORD found = 0;

    probe_start("fmtlen");
    probe_str("at", at);
    probe_u32("n", length);
    probe_end();
    for (index = 0; index + 2 < length && found < 12; index++) {
        if (q22_text_buffer[index] == '\r' && q22_text_buffer[index + 1] == '\r' &&
            q22_text_buffer[index + 2] == '\n') {
            probe_start("soft");
            probe_str("at", at);
            probe_u32("c", index);
            probe_end();
            found++;
        }
    }
}

static int q22_wrap(void)
{
    static char text[200];
    HINSTANCE instance = GetModuleHandleA(NULL);
    HLOCAL block;
    char *bytes;
    DWORD length;
    RECT client;
    HWND wrapped;

    probe_phase("wrap_command");
    q22_send(EM_FMTLINES, FALSE, 0);
    length = q22_send(WM_GETTEXTLENGTH, 0, 0);
    block = LocalAlloc(LHND, length + 1);
    bytes = (char *) LocalLock(block);
    q22_send(WM_GETTEXT, length + 1, (LPARAM) bytes);
    GetClientRect(q22_p, &client);
    q22_naming = "w";
    wrapped = CreateWindowExA(Q22_WS_EX_CLIENTEDGE, "EDIT", "", Q22_STYLE_WRAP, 0, 0,
                              client.right, client.bottom, q22_p, (HMENU) Q22_EDIT_ID, instance,
                              NULL);
    q22_naming = NULL;
    probe_check(wrapped != NULL, "wrapped");
    if (wrapped == NULL) {
        LocalUnlock(block);
        LocalFree(block);
        return 1;
    }
    probe_name_window(wrapped, "w");
    q22_answer("wrap_settext", "r", (DWORD) SendMessageA(wrapped, WM_SETTEXT, 0, (LPARAM) bytes));
    LocalUnlock(block);
    SendMessageA(wrapped, WM_SETFONT, (WPARAM) q22_font, FALSE);
    DestroyWindow(q22_e);
    q22_e = wrapped;
    LocalFree(block);
    ShowWindow(q22_p, SW_SHOW);
    if (length != 0) {
        q22_send(EM_SETMODIFY, TRUE, 0);
    }
    SetFocus(q22_e);

    probe_phase("wrap_layout");
    probe_start("styles");
    probe_hex("style", (DWORD) GetWindowLongA(q22_e, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q22_e, GWL_EXSTYLE));
    probe_end();
    q22_format_rect("wrap");
    q22_reading("wrap", Q22_SHOW_NONE);
    q22_lines("wrap");
    probe_phase("wrap_fmtlines");
    q22_answer("fmtlines", "r", q22_send(EM_FMTLINES, TRUE, 0));
    q22_breaks("wrap_fmt");
    q22_text("wrap_fmt", 18);
    q22_send(EM_FMTLINES, FALSE, 0);
    q22_breaks("wrap_unfmt");

    probe_phase("wrap_long_word");
    q22_long_word(text, 60);
    SetWindowTextA(q22_e, text);
    q22_lines("wrap_long_word");
    probe_phase("wrap_short_words");
    q22_short_words(text, 30);
    SetWindowTextA(q22_e, text);
    q22_lines("wrap_short_words");
    q22_send(EM_FMTLINES, TRUE, 0);
    q22_breaks("wrap_short_fmt");
    q22_send(EM_FMTLINES, FALSE, 0);
    probe_phase("wrap_narrow");
    MoveWindow(q22_e, 0, 0, 150, 100, TRUE);
    q22_lines("wrap_narrow");
    MoveWindow(q22_e, 0, 0, client.right, client.bottom, TRUE);
    q22_lines("wrap_wide");
    q22_set_text(1);
    q22_lines("wrap_t1");
    return 1;
}

static int q22_pixels(void)
{
    RECT rect;
    long rows;

    probe_phase("pixels_focus");
    SetWindowTextA(q22_e, "First line\r\n\tTab");
    SetFocus(q22_e);
    q22_send(EM_SETSEL, 6, 14);
    rows = 2 + 2 * q22_line_height + 2;
    GetWindowRect(q22_e, &rect);
    q22_rows(q22_e, "sel_focus", 0, rect.right - rect.left, 0, rows);
    probe_phase("pixels_nofocus");
    q22_bounce = 0;
    SetFocus(q22_p);
    q22_rows(q22_e, "sel_nofocus", 0, rect.right - rect.left, 0, rows);
    q22_bounce = 1;
    SetFocus(q22_e);
    return 1;
}

/* e is back to Notepad's plain style for the bars over T2. */
static int q22_bar_pixels(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    RECT client;
    RECT rect;
    HWND plain;

    probe_phase("bar_pixels");
    GetClientRect(q22_p, &client);
    q22_naming = "e2";
    plain = CreateWindowExA(Q22_WS_EX_CLIENTEDGE, "EDIT", "", Q22_STYLE_PLAIN, 0, 0, client.right,
                            client.bottom, q22_p, (HMENU) Q22_EDIT_ID, instance, NULL);
    q22_naming = NULL;
    probe_check(plain != NULL, "plain");
    if (plain == NULL) {
        return 1;
    }
    probe_name_window(plain, "e2");
    SendMessageA(plain, WM_SETFONT, (WPARAM) q22_font, FALSE);
    DestroyWindow(q22_e);
    q22_e = plain;
    q22_set_text(2);
    q22_send(EM_LINESCROLL, 0, 5);
    q22_reading("bar_pixels", Q22_SHOW_NONE);
    GetWindowRect(q22_e, &rect);
    q22_rows(q22_e, "vbar", rect.right - rect.left - 18, 16, 0, rect.bottom - rect.top);
    q22_set_text(1);
    q22_send(EM_LINESCROLL, 10, 0);
    q22_reading("hbar_pixels", Q22_SHOW_NONE);
    q22_rows(q22_e, "hbar", 0, rect.right - rect.left, rect.bottom - rect.top - 18,
             rect.bottom - rect.top);
    return 1;
}

static int q22_handle(void)
{
    HLOCAL first;
    HLOCAL handle;
    const char *bytes;
    DWORD length;
    DWORD index;
    int same = 1;

    probe_phase("handle");
    q22_set_text(1);
    first = (HLOCAL) q22_send(EM_GETHANDLE, 0, 0);
    q22_send(EM_SETSEL, Q22_T1_LENGTH, Q22_T1_LENGTH);
    q22_send(EM_REPLACESEL, 0, (LPARAM) "0123456789012345678901234567890123456789");
    handle = (HLOCAL) q22_send(EM_GETHANDLE, 0, 0);
    probe_start("raw");
    probe_hex("first", (DWORD) first);
    probe_hex("after", (DWORD) handle);
    probe_end();
    probe_start("handle");
    probe_set("h", (void *) handle);
    probe_str("same", first == handle ? "yes" : "no");
    probe_hex("low", (DWORD) handle & 0xFFFF0003);
    probe_end();
    if (handle == NULL) {
        return 1;
    }
    probe_start("handle_local");
    probe_hex("flags", (DWORD) LocalFlags(handle));
    probe_u32("size", (DWORD) LocalSize(handle));
    probe_u32("error", GetLastError());
    probe_end();
    bytes = (const char *) LocalLock(handle);
    probe_start("handle_lock");
    probe_set("p", bytes);
    if (bytes != NULL) {
        length = q22_fetch();
        for (index = 0; index <= length; index++) {
            if (bytes[index] != q22_text_buffer[index]) {
                same = 0;
                break;
            }
        }
        probe_str("text", same ? "same" : "different");
        probe_hex("flags", (DWORD) LocalFlags(handle));
        LocalUnlock(handle);
    }
    probe_end();
    return 1;
}

static int q22_destroy(void)
{
    probe_phase("destroy");
    KillTimer(q22_p, Q22_TIMER);
    DestroyWindow(q22_p);
    return 1;
}

typedef int (*Q22Step)(void);

static const Q22Step q22_steps[] = {
    q22_created,       q22_focus,      q22_settext,      q22_sel,       q22_scrolling,
    q22_undo,          q22_type_step,  q22_nav_step,     q22_editkeys_step, q22_mouse_step,
    q22_bars_step,     q22_clipboard,  q22_limit,        q22_redraw,    q22_killfocus,
    q22_wrap,          q22_pixels,     q22_bar_pixels,   q22_handle,    q22_destroy,
};

static void q22_tick(void)
{
    if (q22_pending != NULL) {
        q22_read_back(q22_pending);
        q22_pending = NULL;
    }
    if (q22_step < Q22_COUNT(q22_steps) && q22_steps[q22_step]()) {
        q22_step++;
    }
}

static LRESULT CALLBACK q22_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;

    if (message == WM_PARENTNOTIFY && LOWORD(wparam) == WM_CREATE && q22_naming != NULL) {
        probe_name_window((HWND) lparam, q22_naming);
    }
    q22_depth++;
    probe_trace(q22_dispatching && q22_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    switch (message) {
        case WM_TIMER:
            if (wparam == Q22_TIMER) {
                q22_tick();
            }
            break;

        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED) {
                result = DefWindowProcA(window, message, wparam, lparam);
            } else if ((wparam == SIZE_RESTORED || wparam == SIZE_MAXIMIZED) && q22_e != NULL) {
                InvalidateRect(q22_e, NULL, TRUE);
                MoveWindow(q22_e, 0, 0, (int) (short) LOWORD(lparam), (int) (short) HIWORD(lparam),
                           TRUE);
            }
            break;

        case WM_ACTIVATE:
            if ((LOWORD(wparam) == WA_ACTIVE || LOWORD(wparam) == WA_CLICKACTIVE) && q22_bounce &&
                q22_e != NULL && !IsIconic(window)) {
                SetFocus(q22_e);
            }
            break;

        case WM_SETFOCUS:
            if (q22_bounce && q22_e != NULL && !IsIconic(window)) {
                SetFocus(q22_e);
            }
            break;

        case WM_KILLFOCUS:
            if (q22_e != NULL) {
                SendMessageA(q22_e, WM_KILLFOCUS, wparam, lparam);
            }
            break;

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    probe_result(message, result);
    q22_depth--;
    return result;
}

static void q22_make_t2(void)
{
    DWORD line;
    DWORD length = 0;

    for (line = 1; line <= 30; line++) {
        if (line != 1) {
            q22_t2[length++] = '\r';
            q22_t2[length++] = '\n';
        }
        q22_t2[length++] = 'L';
        q22_t2[length++] = 'i';
        q22_t2[length++] = 'n';
        q22_t2[length++] = 'e';
        q22_t2[length++] = ' ';
        q22_t2[length++] = (char) ('0' + line / 10);
        q22_t2[length++] = (char) ('0' + line % 10);
    }
    q22_t2[length] = '\0';
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    BOOL got;

    probe_begin("Q22MEMO");
    probe_trace_mouse(1);
    q22_make_t2();
    q22_move(Q22_SCREEN_W - 1, Q22_SCREEN_H - 1);

    window_class.style = 0;
    window_class.lpfnWndProc = q22_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q22";
    RegisterClassA(&window_class);

    probe_phase("create");
    q22_p = CreateWindowExA(0, "W95T_Q22", "Q22", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, instance, NULL);
    probe_check(q22_p != NULL, "created");
    if (q22_p == NULL) {
        probe_finish();
    }
    probe_name_window(q22_p, "p");

    probe_phase("create_edit");
    q22_naming = "e";
    q22_e = CreateWindowExA(Q22_WS_EX_CLIENTEDGE, "EDIT", "", Q22_STYLE_PLAIN, 0, 0, 600, 400,
                            q22_p, (HMENU) Q22_EDIT_ID, instance, NULL);
    q22_naming = NULL;
    probe_check(q22_e != NULL, "edit");
    if (q22_e == NULL) {
        probe_finish();
    }
    probe_name_window(q22_e, "e");
    q22_font = (HFONT) GetStockObject(SYSTEM_FIXED_FONT);
    SendMessageA(q22_e, WM_SETFONT, (WPARAM) q22_font, FALSE);
    PostMessageA(q22_e, EM_LIMITTEXT, 0, 0);

    probe_phase("show");
    ShowWindow(q22_p, SW_SHOW);
    UpdateWindow(q22_p);
    SetTimer(q22_p, Q22_TIMER, Q22_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q22_dispatching = 1;
        DispatchMessageA(&message);
        q22_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_finish();
}
