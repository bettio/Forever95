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
 * A single-line edit's selection by keys: Home, End, Left and Right with
 * Shift, with Ctrl and with both, and alone after a selection; EM_SETSEL
 * given its ends in either order, and 0 to -1; then the same in a drop-down
 * combo box's edit. Our edit runs a Shift selection from its anchor to where
 * the caret went, as EM_SETSEL would set it, and lets a plain Left or Right
 * collapse a selection to its start or end (edit.c:444, PROVISIONAL: Win32's
 * documentation only), and has no word moves at all.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 460x220) holds e, an edit with
 * WS_EX_CLIENTEDGE and ES_AUTOHSCROLL, and c, a CBS_DROPDOWN combo box whose
 * edit is ce, both in DEFAULT_GUI_FONT and holding "alpha beta gamma" (16
 * characters, words at 0, 6 and 11). After each step:
 *   sel  EM_GETSEL's ends (a, b), the caret's x (GetCaretPos) and the index
 *        it stands at (ci: the character EM_POSFROMCHAR puts there, the length
 *        past the last one), EM_POSFROMCHAR of both ends (ps, pe), and how
 *        many WM_COMMANDs m was sent;
 *   rd   what the edit drew: before the step a magenta line is laid across
 *        the client's middle row, outside any paint, the caret hidden; after
 *        it, the row's pixels that are no longer magenta are the ones the
 *        edit drew again (rn of them, from r0 to r1, in rk runs), and those
 *        in the highlight colour show the selection (hl of them, h0 to h1);
 *        pt and er count the WM_PAINT and WM_ERASEBKGND the edit was sent.
 * Keys are sent with keybd_event, Shift and Ctrl held round them. About 10 s.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define ESL_ID "Q100ESEL"
#define ESL_CLASS "W95T_ESEL"
#define ESL_LATE_MS 30000
#define ESL_KEY_MS 100
#define ESL_TEXT "alpha beta gamma"
#define ESL_ROW 640
#define ESL_MAGENTA RGB(255, 0, 255)
#define ESL_SYSTIMER 0x0118

/* Newer than the VC++ 2.0 headers. */
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
#ifndef EM_POSFROMCHAR
#define EM_POSFROMCHAR 0x00D6
#endif

#define ESL_KEY 0
#define ESL_SET 1
#define ESL_SHIFT 1
#define ESL_CTRL 2

typedef struct EslStep
{
    const char *label;
    int kind;
    int mods;
    BYTE vk;
    int start;
    int end;
} EslStep;

/* In order; each starts from where the one before left the edit. */
static const EslStep esl_steps[] = {
    {"set6", ESL_SET, 0, 0, 6, 6},
    {"sr1", ESL_KEY, ESL_SHIFT, VK_RIGHT, 0, 0},
    {"sr2", ESL_KEY, ESL_SHIFT, VK_RIGHT, 0, 0},
    {"sl1", ESL_KEY, ESL_SHIFT, VK_LEFT, 0, 0},
    {"sl2", ESL_KEY, ESL_SHIFT, VK_LEFT, 0, 0},
    {"sl3", ESL_KEY, ESL_SHIFT, VK_LEFT, 0, 0},
    {"send", ESL_KEY, ESL_SHIFT, VK_END, 0, 0},
    {"shome", ESL_KEY, ESL_SHIFT, VK_HOME, 0, 0},
    {"sr3", ESL_KEY, ESL_SHIFT, VK_RIGHT, 0, 0},
    {"left", ESL_KEY, 0, VK_LEFT, 0, 0},
    {"set610", ESL_SET, 0, 0, 6, 10},
    {"right", ESL_KEY, 0, VK_RIGHT, 0, 0},
    {"set106", ESL_SET, 0, 0, 10, 6},
    {"sr4", ESL_KEY, ESL_SHIFT, VK_RIGHT, 0, 0},
    {"set106b", ESL_SET, 0, 0, 10, 6},
    {"left2", ESL_KEY, 0, VK_LEFT, 0, 0},
    {"set6b", ESL_SET, 0, 0, 6, 6},
    {"cr", ESL_KEY, ESL_CTRL, VK_RIGHT, 0, 0},
    {"csr", ESL_KEY, ESL_CTRL | ESL_SHIFT, VK_RIGHT, 0, 0},
    {"csr2", ESL_KEY, ESL_CTRL | ESL_SHIFT, VK_RIGHT, 0, 0},
    {"csl", ESL_KEY, ESL_CTRL | ESL_SHIFT, VK_LEFT, 0, 0},
    {"cl", ESL_KEY, ESL_CTRL, VK_LEFT, 0, 0},
    {"cshome", ESL_KEY, ESL_CTRL | ESL_SHIFT, VK_HOME, 0, 0},
    {"csend", ESL_KEY, ESL_CTRL | ESL_SHIFT, VK_END, 0, 0},
    {"home", ESL_KEY, 0, VK_HOME, 0, 0},
    {"setall", ESL_SET, 0, 0, 0, -1},
    {"sl4", ESL_KEY, ESL_SHIFT, VK_LEFT, 0, 0},
    {"end", ESL_KEY, 0, VK_END, 0, 0},
    {"shome2", ESL_KEY, ESL_SHIFT, VK_HOME, 0, 0},
    {"right2", ESL_KEY, 0, VK_RIGHT, 0, 0},
};

#define ESL_STEPS (sizeof(esl_steps) / sizeof(esl_steps[0]))

static HINSTANCE esl_instance;
static DWORD esl_started;
static HWND esl_m;
static HWND esl_e;
static HWND esl_c;
static HWND esl_ce;
static WNDPROC esl_e_original;
static WNDPROC esl_ce_original;
static DWORD esl_paints;
static DWORD esl_erases;
static DWORD esl_commands;
static int esl_tracing;

/* The row grab: a one-row DIB section, made once. */
static HDC esl_memory;
static HBITMAP esl_section;
static HGDIOBJ esl_old;
static const BYTE *esl_bits;

/* ---- helpers --------------------------------------------------------------- */

static int esl_late(const char *what)
{
    if (GetTickCount() - esl_started < ESL_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void esl_pump(DWORD ms)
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

static void esl_row_open(void)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    esl_memory = CreateCompatibleDC(screen);
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = ESL_ROW;
    info.bmiHeader.biHeight = 1;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = ESL_ROW * 3;
    if (esl_memory != NULL) {
        esl_section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (esl_section != NULL && bits != NULL) {
        esl_old = SelectObject(esl_memory, esl_section);
        esl_bits = (const BYTE *) bits;
    }
    ReleaseDC(NULL, screen);
}

static void esl_row_close(void)
{
    if (esl_old != NULL) {
        SelectObject(esl_memory, esl_old);
    }
    if (esl_section != NULL) {
        DeleteObject(esl_section);
    }
    if (esl_memory != NULL) {
        DeleteDC(esl_memory);
    }
}

static COLORREF esl_pixel(long x)
{
    const BYTE *at = esl_bits + x * 3;

    return RGB(at[2], at[1], at[0]);
}

/* The middle row of an edit's client, and its width. */
static long esl_row_y(HWND edit, long *width)
{
    RECT client;

    GetClientRect(edit, &client);
    *width = client.right < ESL_ROW ? client.right : ESL_ROW;
    return client.bottom / 2;
}

/* A magenta line laid over the row, outside any paint: the edit has no update for it. */
static void esl_mark(HWND edit)
{
    HDC dc = GetDC(edit);
    HBRUSH brush = CreateSolidBrush(ESL_MAGENTA);
    RECT line;
    long width;

    line.top = esl_row_y(edit, &width);
    line.bottom = line.top + 1;
    line.left = 0;
    line.right = width;
    FillRect(dc, &line, brush);
    DeleteObject(brush);
    ReleaseDC(edit, dc);
}

/* What of the line the edit drew over, and where the highlight is. */
static void esl_read_row(HWND edit, const char *who, const char *label)
{
    HDC dc;
    COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    long width;
    long y = esl_row_y(edit, &width);
    long x;
    long first = -1;
    long last = -1;
    long hl_first = -1;
    long hl_last = -1;
    DWORD redrawn = 0;
    DWORD runs = 0;
    DWORD lit = 0;
    int inside = 0;

    if (esl_bits == NULL) {
        return;
    }
    dc = GetDC(edit);
    BitBlt(esl_memory, 0, 0, (int) width, 1, dc, 0, (int) y, SRCCOPY);
    GdiFlush();
    ReleaseDC(edit, dc);
    for (x = 0; x < width; x++) {
        COLORREF colour = esl_pixel(x);

        if (colour != ESL_MAGENTA) {
            redrawn++;
            if (first < 0) {
                first = x;
            }
            last = x;
            if (!inside) {
                runs++;
            }
            inside = 1;
        } else {
            inside = 0;
        }
        if (colour == highlight) {
            lit++;
            if (hl_first < 0) {
                hl_first = x;
            }
            hl_last = x;
        }
    }
    probe_start("rd");
    probe_str("w", who);
    probe_str("s", label);
    probe_u32("pt", esl_paints);
    probe_u32("er", esl_erases);
    probe_u32("rn", redrawn);
    probe_s32("r0", first);
    probe_s32("r1", last);
    probe_u32("rk", runs);
    probe_u32("hl", lit);
    probe_s32("h0", hl_first);
    probe_s32("h1", hl_last);
    probe_end();
}

static long esl_pos(HWND edit, int index)
{
    DWORD answer = (DWORD) SendMessageA(edit, EM_POSFROMCHAR, (WPARAM) index, 0);

    return answer == 0xFFFFFFFFUL ? -32768L : (long) (short) LOWORD(answer);
}

static void esl_pos_value(const char *key, long x)
{
    if (x == -32768L) {
        probe_str(key, "none");
    } else {
        probe_s32(key, x);
    }
}

/* The character the caret stands before: EM_POSFROMCHAR's, or the length past the last. */
static long esl_caret_index(HWND edit, long caret_x, long length)
{
    long index;

    for (index = 0; index < length; index++) {
        if (esl_pos(edit, (int) index) == caret_x) {
            return index;
        }
    }
    if (length > 0 && caret_x > esl_pos(edit, (int) (length - 1))) {
        return length;
    }
    return length == 0 && caret_x >= 0 ? 0 : -1;
}

static void esl_selection_line(HWND edit, const char *who, const char *label)
{
    DWORD selection = (DWORD) SendMessageA(edit, EM_GETSEL, 0, 0);
    long length = (long) SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0);
    long start = (long) LOWORD(selection);
    long end = (long) HIWORD(selection);
    long at_start;
    long at_end;
    long caret_index;
    POINT caret;

    caret.x = -1;
    caret.y = -1;
    GetCaretPos(&caret);
    caret_index = esl_caret_index(edit, caret.x, length);
    at_start = start < length ? esl_pos(edit, (int) start) : -32768L;
    at_end = end < length ? esl_pos(edit, (int) end) : -32768L;
    probe_start("sel");
    probe_str("w", who);
    probe_str("s", label);
    probe_s32("a", start);
    probe_s32("b", end);
    probe_s32("ci", caret_index);
    probe_s32("cx", caret.x);
    esl_pos_value("ps", at_start);
    esl_pos_value("pe", at_end);
    probe_u32("cmd", esl_commands);
    probe_end();
}

static void esl_press(const EslStep *step)
{
    if ((step->mods & ESL_CTRL) != 0) {
        probe_in_key_down(VK_CONTROL);
    }
    if ((step->mods & ESL_SHIFT) != 0) {
        probe_in_chord(VK_SHIFT, step->vk);
    } else {
        probe_in_key(step->vk);
    }
    if ((step->mods & ESL_CTRL) != 0) {
        probe_in_key_up(VK_CONTROL);
    }
}

/* ---- the windows ----------------------------------------------------------------- */

static void esl_count(UINT message)
{
    if (message == WM_PAINT) {
        esl_paints++;
    } else if (message == WM_ERASEBKGND) {
        esl_erases++;
    }
}

static LRESULT CALLBACK esl_e_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    esl_count(message);
    return CallWindowProcA((FARPROC) esl_e_original, window, message, wparam, lparam);
}

static LRESULT CALLBACK esl_ce_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    esl_count(message);
    return CallWindowProcA((FARPROC) esl_ce_original, window, message, wparam, lparam);
}

static LRESULT CALLBACK esl_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = esl_tracing && probe_quiet == 0 && message == WM_COMMAND;
    LRESULT result;

    if (message == WM_COMMAND) {
        esl_commands++;
    }
    if (traced) {
        probe_trace(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result(message, result);
    }
    probe_ms_leave();
    return result;
}

/* ---- the steps ------------------------------------------------------------------- */

static void esl_info(HWND edit, const char *who)
{
    static const int words[4] = {0, 6, 11, 15};
    long positions[4];
    long length;
    DWORD index;
    RECT client;
    TEXTMETRICA metrics;
    HDC dc = GetDC(edit);
    HGDIOBJ old = SelectObject(dc, (HGDIOBJ) SendMessageA(edit, WM_GETFONT, 0, 0));

    probe_zero(&metrics, sizeof(metrics));
    GetTextMetricsA(dc, &metrics);
    SelectObject(dc, old);
    ReleaseDC(edit, dc);
    GetClientRect(edit, &client);
    length = (long) SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0);
    for (index = 0; index < 4; index++) {
        positions[index] = esl_pos(edit, words[index]);
    }
    probe_start("info");
    probe_str("w", who);
    probe_rect("cl", &client);
    probe_hex("st", (DWORD) GetWindowLongA(edit, GWL_STYLE));
    probe_s32("len", length);
    probe_s32("th", metrics.tmHeight);
    probe_s32("p0", positions[0]);
    probe_s32("p6", positions[1]);
    probe_s32("p11", positions[2]);
    probe_s32("p15", positions[3]);
    probe_end();
    probe_start("focus");
    probe_str("w", who);
    probe_window("foc", GetFocus());
    probe_u32("own", (DWORD) probe_in_front());
    probe_end();
}

static void esl_run(HWND edit, const char *who)
{
    DWORD index;

    probe_phase(who);
    esl_info(edit, who);
    for (index = 0; index < ESL_STEPS; index++) {
        const EslStep *step = &esl_steps[index];

        if (esl_late(step->label)) {
            break;
        }
        HideCaret(edit);
        esl_pump(30);
        esl_mark(edit);
        esl_paints = 0;
        esl_erases = 0;
        esl_commands = 0;
        if (step->kind == ESL_SET) {
            SendMessageA(edit, EM_SETSEL, (WPARAM) step->start, (LPARAM) step->end);
        } else {
            esl_press(step);
        }
        esl_pump(ESL_KEY_MS);
        esl_read_row(edit, who, step->label);
        ShowCaret(edit);
        esl_selection_line(edit, who, step->label);
    }
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    HFONT font = (HFONT) GetStockObject(DEFAULT_GUI_FONT);

    probe_no_fault_box();
    probe_begin(ESL_ID);
    probe_in_init(ESL_ID);
    esl_instance = GetModuleHandleA(NULL);
    esl_started = GetTickCount();
    probe_env("start");
    probe_in_park();
    esl_row_open();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = esl_proc;
    wc.hInstance = esl_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = ESL_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");

    esl_m = CreateWindowExA(0, ESL_CLASS, "Q100ESEL", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 460,
                            220, NULL, NULL, esl_instance, NULL);
    if (esl_m != NULL) {
        probe_name_window(esl_m, "m");
        esl_e = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", ESL_TEXT,
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 10, 10, 320,
                                24, esl_m, (HMENU) 101, esl_instance, NULL);
        esl_c = CreateWindowExA(0, "COMBOBOX", "",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN |
                                    CBS_AUTOHSCROLL,
                                10, 60, 320, 150, esl_m, (HMENU) 102, esl_instance, NULL);
    }
    esl_ce = esl_c != NULL ? GetWindow(esl_c, GW_CHILD) : NULL;
    probe_check(esl_e != NULL && esl_c != NULL && esl_ce != NULL, "windows");
    if (esl_e != NULL && esl_c != NULL && esl_ce != NULL) {
        probe_name_window(esl_e, "e");
        probe_name_window(esl_c, "c");
        probe_name_window(esl_ce, "ce");
        if (font != NULL) {
            SendMessageA(esl_e, WM_SETFONT, (WPARAM) font, TRUE);
            SendMessageA(esl_c, WM_SETFONT, (WPARAM) font, TRUE);
        }
        SetWindowTextA(esl_c, ESL_TEXT);
        esl_e_original = (WNDPROC) SetWindowLongA(esl_e, GWL_WNDPROC, (LONG) esl_e_proc);
        esl_ce_original = (WNDPROC) SetWindowLongA(esl_ce, GWL_WNDPROC, (LONG) esl_ce_proc);
        SetForegroundWindow(esl_m);
        SetFocus(esl_e);
        esl_pump(200);
        esl_tracing = 1;
        esl_run(esl_e, "e");
        SetFocus(esl_c);
        esl_pump(200);
        esl_run(esl_ce, "ce");
        esl_tracing = 0;
        SetWindowLongA(esl_e, GWL_WNDPROC, (LONG) esl_e_original);
        SetWindowLongA(esl_ce, GWL_WNDPROC, (LONG) esl_ce_original);
    }
    probe_phase("end_m");
    probe_env("end");
    if (esl_m != NULL) {
        DestroyWindow(esl_m);
    }
    esl_pump(100);
    esl_row_close();
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
