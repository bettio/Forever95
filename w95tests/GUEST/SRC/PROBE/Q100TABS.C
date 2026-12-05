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
 * Where an LBS_USETABSTOPS list box sends the text after each tab, in
 * pixels. Our list box takes LB_SETTABSTOPS' stops in quarters of its face's
 * average width, counted from the text's start, one every 32 until the
 * message comes, and refuses a list of more than 16 stops or a box without
 * the style (listbox.c:126, 405 and 2304, PROVISIONAL: Win32's
 * documentation), and the default with no stops and the stops past the last
 * follow TabbedTextOutA's rule (draw.c:222).
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 620x440) holds three list boxes
 * with LBS_USETABSTOPS and LBS_NOINTEGRALHEIGHT, 600 wide, nothing selected
 * and never focused, each holding the same eight rows:
 *   r0 "X"   r1 "\tX"   r2 "\t\tX"   r3 "ii\tX"   r4 "WWWWWWWWWWWW\tX"
 *   r5 four tabs and X   r6 seven tabs and X   r7 eighteen tabs and X
 * l1 in the System font (no WM_SETFONT), l2 in DEFAULT_GUI_FONT, l3 in a
 * fixed-pitch Courier, so that the three faces' averages differ; a fourth,
 * l4, has the rows r0 and r1 and no LBS_USETABSTOPS.
 *
 * Each face gets a "font" line: tmAveCharWidth (ave), tmMaxCharWidth, the
 * width of the 52 letters A-Z a-z (a52, from which Windows 95's dialog
 * units take their average), the X's width and its left bearing as TextOutA
 * draws it alone at x 0 (xw, xb), the twelve W's width, the height, and
 * GetDialogBaseUnits once. Then each set of stops is sent to l1, l2 and l3
 * alike, in a child process of its own that builds window m and its boxes
 * afresh, and each box is read back as a "tab" line: LB_SETTABSTOPS' answer,
 * the first and last ink column of r0 (s0, e0: where the X lands with no
 * tab, the text's start plus xb) and the last ink column of every other row
 * (e1 to e7: its X's right edge, whatever text came before it). The sets:
 *   def   none sent;  zero  LB_SETTABSTOPS(0, NULL);  one20  one stop of 20;
 *   one6  one of 6 (the rounding);  three  10, 30, 50 (r5 to r7 go past the
 *   last);  long17, long20, big300  17, 20 and 300 stops 4 apart (r7's X
 *   says how many were kept, and a refused list leaves the last set);
 *   font  l2 alone: one stop of 20 set in its own face, then Courier given
 *   it by WM_SETFONT (converted when set, or when drawn?).
 * l4's line says what LB_SETTABSTOPS answers without the style and where its
 * tab and X are drawn (runs of ink in r1); the font change and l4 have a
 * child each too. A "kid" line gives each child's exit code (0xFFFFFFFF: it
 * faulted) and whether it had to be ended. Every send hands LB_SETTABSTOPS a
 * fresh writable copy of its stops, and "wr" counts the stops it left
 * changed (-1: none sent): on run 12's first copy A every set sent from this
 * program's read-only constants faulted, Windows 95 writing into the array
 * it is handed. Ink is anything but COLOR_WINDOW, read from one BitBlt of
 * each box's client. About 15 s.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define TAB_ID "Q100TABS"
#define TAB_CLASS "W95T_TABS"
#define TAB_ROWS 8
#define TAB_LISTS 3
#define TAB_LATE_MS 30000
#define TAB_PAINT_MS 150
#define TAB_BIG 300
#define TAB_LETTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
#define TAB_WIDE "WWWWWWWWWWWW"
#define TAB_SYSTIMER 0x0118
#define TAB_KID "/tabk"
#define TAB_KID_MS 8000UL

/* Newer than the VC++ 2.0 headers. */
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
#ifndef LB_SETTABSTOPS
#define LB_SETTABSTOPS 0x0192
#endif

static const char *const tab_rows[TAB_ROWS] = {
    "X",
    "\tX",
    "\t\tX",
    "ii\tX",
    TAB_WIDE "\tX",
    "\t\t\t\tX",
    "\t\t\t\t\t\t\tX",
    "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tX",
};

/* A set of stops, as sent; a NULL list with a count of -1 means none is sent. */
typedef struct TabSet
{
    const char *name;
    int count;
    const int *stops;
} TabSet;

static const int tab_stop20[1] = {20};
static const int tab_stop6[1] = {6};
static const int tab_stops3[3] = {10, 30, 50};
static int tab_stops_long[TAB_BIG];

static const TabSet tab_sets[] = {
    {"def", -1, NULL},          {"zero", 0, NULL},          {"one20", 1, tab_stop20},
    {"one6", 1, tab_stop6},     {"three", 3, tab_stops3},   {"long17", 17, tab_stops_long},
    {"long20", 20, tab_stops_long}, {"big300", TAB_BIG, tab_stops_long},
};

#define TAB_SETS (sizeof(tab_sets) / sizeof(tab_sets[0]))
/* The stop the font change and l4 are sent. */
static const TabSet tab_set_f20 = {"f20", 1, tab_stop20};
/* What each send hands over, and how many of its stops came back changed. */
static int tab_stops_sent[TAB_BIG];
static long tab_written;
/* A child's role: one of the sets, then the font change, then l4. */
#define TAB_ROLE_FONT TAB_SETS
#define TAB_ROLE_PLAIN (TAB_SETS + 1)
#define TAB_ROLES (TAB_SETS + 2)

/* One box's grab: its client in a DIB section, bottom-up rows. */
typedef struct TabGrab
{
    HDC memory;
    HBITMAP section;
    HGDIOBJ old;
    const BYTE *bits;
    long width;
    long height;
    DWORD stride;
} TabGrab;

static HINSTANCE tab_instance;
static DWORD tab_started;
static HWND tab_m;
static HWND tab_lists[TAB_LISTS];
static HWND tab_plain;
static HFONT tab_courier;
static const char *const tab_list_names[TAB_LISTS] = {"l1", "l2", "l3"};

/* ---- helpers --------------------------------------------------------------- */

/* Nothing new starts past 30 s, so that PROBEIN's 50 s never cuts a case short. */
static int tab_late(const char *what)
{
    if (GetTickCount() - tab_started < TAB_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void tab_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int tab_grab_dc(TabGrab *grab, HDC source, long width, long height)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    probe_zero(grab, sizeof(*grab));
    grab->width = width;
    grab->height = height;
    grab->stride = ((DWORD) width * 3 + 3) & ~3UL;
    grab->memory = CreateCompatibleDC(screen);
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = grab->stride * (DWORD) height;
    if (width > 0 && height > 0 && grab->memory != NULL) {
        grab->section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (grab->section != NULL && bits != NULL) {
        grab->old = SelectObject(grab->memory, grab->section);
        if (source != NULL) {
            BitBlt(grab->memory, 0, 0, (int) width, (int) height, source, 0, 0, SRCCOPY);
        }
        GdiFlush();
        grab->bits = (const BYTE *) bits;
    }
    ReleaseDC(NULL, screen);
    return grab->bits != NULL;
}

static void tab_grab_free(TabGrab *grab)
{
    if (grab->old != NULL) {
        SelectObject(grab->memory, grab->old);
    }
    if (grab->section != NULL) {
        DeleteObject(grab->section);
    }
    if (grab->memory != NULL) {
        DeleteDC(grab->memory);
    }
    probe_zero(grab, sizeof(*grab));
}

static COLORREF tab_pixel(const TabGrab *grab, long x, long y)
{
    const BYTE *at = grab->bits + (DWORD) (grab->height - 1 - y) * grab->stride + (DWORD) x * 3;

    return RGB(at[2], at[1], at[0]);
}

/* A column of a band has ink when any of its pixels is not the background. */
static int tab_column_inked(const TabGrab *grab, long x, long top, long bottom,
                            COLORREF background)
{
    long y;

    for (y = top; y < bottom; y++) {
        if (y >= 0 && y < grab->height && tab_pixel(grab, x, y) != background) {
            return 1;
        }
    }
    return 0;
}

/* The band's first and last inked column (-1 when none) and its runs of ink. */
static void tab_ink(const TabGrab *grab, long top, long bottom, COLORREF background, long *first,
                    long *last, long *runs)
{
    long x;
    int inside = 0;

    *first = -1;
    *last = -1;
    *runs = 0;
    for (x = 0; x < grab->width; x++) {
        if (tab_column_inked(grab, x, top, bottom, background)) {
            if (*first < 0) {
                *first = x;
            }
            *last = x;
            if (!inside) {
                (*runs)++;
            }
            inside = 1;
        } else {
            inside = 0;
        }
    }
}

static HFONT tab_font_of(HWND window)
{
    return (HFONT) SendMessageA(window, WM_GETFONT, 0, 0);
}

/* The face's numbers, and where TextOutA puts an X's ink when drawn alone at 0. */
static void tab_font_line(const char *name, HFONT font)
{
    TEXTMETRICA metrics;
    SIZE letters;
    SIZE x_size;
    SIZE wide;
    TabGrab grab;
    HGDIOBJ old;
    RECT all;
    long first = -1;
    long last = -1;
    long runs = 0;

    probe_zero(&metrics, sizeof(metrics));
    probe_zero(&letters, sizeof(letters));
    probe_zero(&x_size, sizeof(x_size));
    probe_zero(&wide, sizeof(wide));
    if (tab_grab_dc(&grab, NULL, 64, 40)) {
        old = SelectObject(grab.memory,
                           font != NULL ? (HGDIOBJ) font : GetStockObject(SYSTEM_FONT));
        GetTextMetricsA(grab.memory, &metrics);
        GetTextExtentPoint32A(grab.memory, TAB_LETTERS, 52, &letters);
        GetTextExtentPoint32A(grab.memory, "X", 1, &x_size);
        GetTextExtentPoint32A(grab.memory, TAB_WIDE, 12, &wide);
        all.left = 0;
        all.top = 0;
        all.right = 64;
        all.bottom = 40;
        FillRect(grab.memory, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
        SetBkMode(grab.memory, TRANSPARENT);
        SetTextColor(grab.memory, RGB(0, 0, 0));
        TextOutA(grab.memory, 0, 0, "X", 1);
        GdiFlush();
        tab_ink(&grab, 0, 40, RGB(255, 255, 255), &first, &last, &runs);
        SelectObject(grab.memory, old);
        tab_grab_free(&grab);
    }
    probe_start("font");
    probe_str("l", name);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("max", metrics.tmMaxCharWidth);
    probe_s32("a52", letters.cx);
    probe_s32("xw", x_size.cx);
    probe_s32("xb", first);
    probe_s32("xr", last);
    probe_s32("ww", wide.cx);
    probe_s32("h", metrics.tmHeight);
    probe_u32("pitch", (DWORD) metrics.tmPitchAndFamily);
    probe_end();
}

/* A box's client, as drawn now, with every row's ink. */
static void tab_read(HWND list, const char *list_name, const char *set_name, long answer,
                     long written)
{
    static const char *const keys[TAB_ROWS] = {"e0", "e1", "e2", "e3", "e4", "e5", "e6", "e7"};
    TabGrab grab;
    RECT client;
    HDC dc;
    COLORREF background = GetSysColor(COLOR_WINDOW);
    long first[TAB_ROWS];
    long last[TAB_ROWS];
    long runs[TAB_ROWS];
    long row;

    for (row = 0; row < TAB_ROWS; row++) {
        first[row] = -2;
        last[row] = -2;
        runs[row] = 0;
    }
    GetClientRect(list, &client);
    dc = GetDC(list);
    if (tab_grab_dc(&grab, dc, client.right, client.bottom)) {
        for (row = 0; row < TAB_ROWS; row++) {
            RECT item;

            probe_zero(&item, sizeof(item));
            if (SendMessageA(list, LB_GETITEMRECT, (WPARAM) row, (LPARAM) &item) != LB_ERR) {
                tab_ink(&grab, item.top, item.bottom, background, &first[row], &last[row],
                        &runs[row]);
            }
        }
        tab_grab_free(&grab);
    }
    ReleaseDC(list, dc);
    probe_start("tab");
    probe_str("c", set_name);
    probe_str("l", list_name);
    probe_s32("ans", answer);
    probe_s32("wr", written);
    probe_s32("s0", first[0]);
    for (row = 0; row < TAB_ROWS; row++) {
        probe_s32(keys[row], last[row]);
    }
    probe_end();
}

static void tab_redraw(HWND list)
{
    InvalidateRect(list, NULL, TRUE);
    UpdateWindow(list);
}

static long tab_send_stops(HWND list, const TabSet *set)
{
    long answer;
    int index;

    tab_written = -1;
    if (set->count < 0) {
        return -7;
    }
    for (index = 0; index < set->count && index < TAB_BIG; index++) {
        tab_stops_sent[index] = set->stops[index];
    }
    SetLastError(0);
    answer = (long) SendMessageA(list, LB_SETTABSTOPS, (WPARAM) set->count,
                                 set->stops != NULL ? (LPARAM) tab_stops_sent : (LPARAM) NULL);
    tab_written = 0;
    for (index = 0; index < set->count && index < TAB_BIG; index++) {
        tab_written += tab_stops_sent[index] != set->stops[index];
    }
    return answer;
}

/* ---- the steps -------------------------------------------------------------------- */

static HWND tab_make(int left, int top, int height, DWORD style, const char *name)
{
    HWND list = CreateWindowExA(0, "LISTBOX", "",
                                WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOINTEGRALHEIGHT | style,
                                left, top, 600, height, tab_m, NULL, tab_instance, NULL);

    if (list != NULL) {
        probe_name_window(list, name);
    }
    return list;
}

static void tab_fill(HWND list, DWORD rows)
{
    DWORD row;

    for (row = 0; row < rows; row++) {
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) tab_rows[row]);
    }
}

static void tab_set_run(const TabSet *set)
{
    long answers[TAB_LISTS];
    long written[TAB_LISTS];
    DWORD index;

    probe_phase(set->name);
    for (index = 0; index < TAB_LISTS; index++) {
        answers[index] = -9;
        written[index] = -1;
        if (tab_lists[index] != NULL) {
            answers[index] = tab_send_stops(tab_lists[index], set);
            written[index] = tab_written;
            tab_redraw(tab_lists[index]);
        }
    }
    tab_pump(TAB_PAINT_MS);
    for (index = 0; index < TAB_LISTS; index++) {
        if (tab_lists[index] != NULL) {
            tab_read(tab_lists[index], tab_list_names[index], set->name, answers[index],
                     written[index]);
        }
    }
}

/* Stops set in one face, then the box given another: when were they converted? */
static void tab_font_change(void)
{
    HWND list = tab_lists[1];
    HFONT own;
    long answer;

    probe_phase("font");
    if (list == NULL || tab_courier == NULL || tab_late("font")) {
        return;
    }
    own = tab_font_of(list);
    answer = tab_send_stops(list, &tab_set_f20);
    tab_redraw(list);
    tab_pump(TAB_PAINT_MS);
    tab_read(list, "l2", "f20own", answer, tab_written);
    SendMessageA(list, WM_SETFONT, (WPARAM) tab_courier, TRUE);
    tab_redraw(list);
    tab_pump(TAB_PAINT_MS);
    tab_read(list, "l2", "f20cour", -7, -1);
    answer = tab_send_stops(list, &tab_set_f20);
    tab_redraw(list);
    tab_pump(TAB_PAINT_MS);
    tab_read(list, "l2", "f20again", answer, tab_written);
    SendMessageA(list, WM_SETFONT, (WPARAM) own, TRUE);
}

/* No LBS_USETABSTOPS: the answer, and what a tab is drawn as. */
static void tab_plain_run(void)
{
    TabGrab grab;
    RECT client;
    RECT item;
    HDC dc;
    long answer;
    long first[2];
    long last[2];
    long runs[2];
    long row;

    probe_phase("plain");
    if (tab_plain == NULL || tab_late("plain")) {
        return;
    }
    answer = tab_send_stops(tab_plain, &tab_set_f20);
    tab_redraw(tab_plain);
    tab_pump(TAB_PAINT_MS);
    for (row = 0; row < 2; row++) {
        first[row] = -2;
        last[row] = -2;
        runs[row] = 0;
    }
    GetClientRect(tab_plain, &client);
    dc = GetDC(tab_plain);
    if (tab_grab_dc(&grab, dc, client.right, client.bottom)) {
        for (row = 0; row < 2; row++) {
            probe_zero(&item, sizeof(item));
            if (SendMessageA(tab_plain, LB_GETITEMRECT, (WPARAM) row, (LPARAM) &item) != LB_ERR) {
                tab_ink(&grab, item.top, item.bottom, GetSysColor(COLOR_WINDOW), &first[row],
                        &last[row], &runs[row]);
            }
        }
        tab_grab_free(&grab);
    }
    ReleaseDC(tab_plain, dc);
    probe_start("nost");
    probe_s32("ans", answer);
    probe_s32("wr", tab_written);
    probe_hex("st", (DWORD) GetWindowLongA(tab_plain, GWL_STYLE));
    probe_s32("s0", first[0]);
    probe_s32("e0", last[0]);
    probe_s32("k0", runs[0]);
    probe_s32("s1", first[1]);
    probe_s32("e1", last[1]);
    probe_s32("k1", runs[1]);
    probe_end();
}

static LRESULT CALLBACK tab_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Window m and its four boxes, filled, each in its face, m in front; answers whether m was
 * made. The parent and every child build the same. */
static int tab_build(void)
{
    WNDCLASSA wc;
    DWORD index;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = tab_proc;
    wc.hInstance = tab_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = TAB_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");
    tab_courier = CreateFontA(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN,
                              "Courier");

    tab_m = CreateWindowExA(0, TAB_CLASS, "Q100TABS", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 620,
                            440, NULL, NULL, tab_instance, NULL);
    probe_check(tab_m != NULL, "window");
    if (tab_m == NULL) {
        return 0;
    }
    probe_name_window(tab_m, "m");
    tab_lists[0] = tab_make(5, 5, 132, LBS_USETABSTOPS, "l1");
    tab_lists[1] = tab_make(5, 142, 108, LBS_USETABSTOPS, "l2");
    tab_lists[2] = tab_make(5, 255, 108, LBS_USETABSTOPS, "l3");
    tab_plain = tab_make(5, 368, 36, 0, "l4");
    if (tab_lists[1] != NULL) {
        SendMessageA(tab_lists[1], WM_SETFONT, (WPARAM) GetStockObject(DEFAULT_GUI_FONT), FALSE);
    }
    if (tab_lists[2] != NULL && tab_courier != NULL) {
        SendMessageA(tab_lists[2], WM_SETFONT, (WPARAM) tab_courier, FALSE);
    }
    for (index = 0; index < TAB_LISTS; index++) {
        if (tab_lists[index] != NULL) {
            tab_fill(tab_lists[index], TAB_ROWS);
        }
    }
    if (tab_plain != NULL) {
        tab_fill(tab_plain, 2);
    }
    SetForegroundWindow(tab_m);
    SetFocus(tab_m);
    tab_pump(300);
    return 1;
}

static void tab_unbuild(void)
{
    if (tab_m != NULL) {
        DestroyWindow(tab_m);
        tab_m = NULL;
    }
    tab_pump(100);
    if (tab_courier != NULL) {
        DeleteObject(tab_courier);
        tab_courier = NULL;
    }
}

/* A child: its one role on boxes of its own, then its end (1: no window m). */
static void tab_kid(DWORD role)
{
    probe_begin(TAB_ID);
    tab_started = GetTickCount();
    if (!tab_build()) {
        ExitProcess(1);
    }
    if (role < TAB_SETS) {
        tab_set_run(&tab_sets[role]);
    } else if (role == TAB_ROLE_FONT) {
        tab_font_change();
    } else if (role == TAB_ROLE_PLAIN) {
        tab_plain_run();
    }
    tab_unbuild();
    ExitProcess(0);
}

/* Each role in a child, one at a time; a child still there after TAB_KID_MS is ended. */
static void tab_kids_run(void)
{
    PROCESS_INFORMATION process;
    char arguments[32];
    const char *name;
    DWORD role;
    DWORD code;
    int killed;
    BOOL spawned;

    for (role = 0; role < TAB_ROLES; role++) {
        name = role < TAB_SETS ? tab_sets[role].name : (role == TAB_ROLE_FONT ? "font" : "plain");
        if (tab_late(name)) {
            break;
        }
        lstrcpyA(arguments, TAB_KID " ");
        probe_format_hex(arguments, (DWORD) lstrlenA(arguments), role);
        code = 0;
        killed = 0;
        spawned = probe_spawn_self(arguments, &process);
        if (spawned) {
            if (WaitForSingleObject(process.hProcess, TAB_KID_MS) != WAIT_OBJECT_0) {
                TerminateProcess(process.hProcess, 0xDEAD);
                WaitForSingleObject(process.hProcess, 3000);
                killed = 1;
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        probe_start("kid");
        probe_str("c", name);
        probe_u32("spawned", (DWORD) spawned);
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_end();
    }
}

void w95t_entry(void)
{
    DWORD index;
    DWORD units;

    probe_no_fault_box();
    tab_instance = GetModuleHandleA(NULL);
    for (index = 0; index < TAB_BIG; index++) {
        tab_stops_long[index] = (int) (4 * (index + 1));
    }
    if (probe_has_argument(TAB_KID)) {
        tab_kid(probe_argument_hex(TAB_KID));
    }
    probe_begin(TAB_ID);
    probe_in_init(TAB_ID);
    tab_started = GetTickCount();
    probe_env("start");
    probe_in_park();
    if (tab_build()) {
        units = (DWORD) GetDialogBaseUnits();
        probe_start("dbu");
        probe_u32("x", LOWORD(units));
        probe_u32("y", HIWORD(units));
        probe_window("foc", GetFocus());
        probe_set("cour", tab_courier);
        probe_end();
        for (index = 0; index < TAB_LISTS; index++) {
            if (tab_lists[index] != NULL) {
                tab_font_line(tab_list_names[index], tab_font_of(tab_lists[index]));
            }
        }
        /* The children's boxes take m's place on the screen: m goes first. */
        tab_unbuild();
        tab_kids_run();
    }
    probe_phase("end_m");
    probe_env("end");
    tab_unbuild();
    probe_finish();
}
