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
 * Dialogs made from templates in memory, placement deferred, and the small
 * calls the accessories make: SystemParametersInfoA, Begin/Defer/
 * EndDeferWindowPos, CreateDialogIndirectParamA, DialogBoxIndirectParamA,
 * DLGTEMPLATEEX, DS_CENTER and DS_CONTROL, arrow keys in a group,
 * GetNextDlgGroupItem, WM_NEXTDLGCTL, SwitchToThisWindow, SetCursorPos and
 * RegisterClipboardFormatA.
 *
 * Window m is a WS_OVERLAPPEDWINDOW at 40,40 300x200 that owns the step
 * timer, with children c1, c2 and c3 (40x30 at 10,10, 60,10, 110,10) for
 * the deferrals. n is a second top-level window at 360,40 200x150. Every
 * dialog is built here, as words in memory, and made with no RC: d is a
 * plain template with a dialog procedure that traces, b the same made
 * modal, e an extended one, g the arrows' dialog, whose controls are
 * subclassed so that what they are sent prints with their ids.
 *
 * Trace kinds: S, D, G and R as in every probe; X for a dialog procedure
 * (DLGPROC) call. Controls' messages print as ctl lines. The caret's
 * WM_SYSTIMER is never traced: when it comes is the clock's.
 *
 * Phases:
 *   - spi: SystemParametersInfoA's GET actions, and an unknown one;
 *   - defer_*: BeginDeferWindowPos's answers, three children moved, sized
 *     and raised at once, one window deferred twice, showing and hiding,
 *     a window that is gone, a child with a top-level window, two
 *     top-level windows, a raise, and the Compact Disc Player's pattern;
 *   - ind_*: CreateDialogIndirectParamA: what is made from a template,
 *     a template that starts on a word, creation data written both ways,
 *     DialogBoxIndirectParamA, DS_CENTER, DS_CONTROL;
 *   - ex_*: the same with DLGTEMPLATEEX: ids past 16 bits, the font's
 *     weight and italic, extended styles, creation data;
 *   - arr_*: Down, Up, Right and Left among radio buttons, check boxes,
 *     push buttons and a text box, and GetNextDlgGroupItem;
 *   - ndc_*: WM_NEXTDLGCTL's forms;
 *   - small_*: SwitchToThisWindow, SetCursorPos, RegisterClipboardFormatA.
 */

#include "PROBE.H"

#define Q31_SCREEN_W 640
#define Q31_SCREEN_H 480
#define Q31_TICK_MS 500
#define Q31_WATCHDOG_MS 4000
#define Q31_TIMER 1
#define Q31_WATCHDOG 2

/* Spelled here: newer than the VC++ 2.0 headers, or to be sure of them. */
#define Q31_WM_SYSTIMER 0x0118
#define Q31_BM_CLICK 0x00F5
#define Q31_DS_3DLOOK 0x0004L
#define Q31_DS_CONTROL 0x0400L
#define Q31_DS_CENTER 0x0800L
#define Q31_WS_EX_CLIENTEDGE 0x00000200L
#define Q31_SPI_GETDRAGFULLWINDOWS 38
#define Q31_SPI_GETNONCLIENTMETRICS 41
#define Q31_SPI_GETMINIMIZEDMETRICS 43
#define Q31_SPI_GETICONMETRICS 45
#define Q31_SPI_GETWORKAREA 48
#define Q31_SPI_UNKNOWN 0x7777

#define Q31_SCAN_DOWN 0x50
#define Q31_SCAN_UP 0x48
#define Q31_SCAN_LEFT 0x4B
#define Q31_SCAN_RIGHT 0x4D
#define Q31_SCAN_RETURN 0x1C

#define Q31_ATOM_BUTTON 0x0080
#define Q31_ATOM_EDIT 0x0081
#define Q31_ATOM_STATIC 0x0082

#define Q31_ID_C1 5
#define Q31_ID_C2 6
#define Q31_ID_C3 7
#define Q31_ID_X 8
#define Q31_ID_NAME 10
#define Q31_ID_TEXT 11
#define Q31_ID_DATA 20
#define Q31_ID_NEXT 21
#define Q31_ID_R1 30
#define Q31_ID_R2 31
#define Q31_ID_R3 32
#define Q31_ID_R4 33
#define Q31_ID_K1 40
#define Q31_ID_K2 41
#define Q31_ID_K3 42
#define Q31_ID_B1 50
#define Q31_ID_B2 51
#define Q31_ID_E1 60
#define Q31_ID_S1 70
#define Q31_ID_WIDE 0x00012345L
#define Q31_ID_WIDE_LOW 0x2345
#define Q31_CONTROLS 11
#define Q31_TEMPLATE_WORDS 600

typedef struct Q31NonClientMetrics
{
    UINT cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    LOGFONT lfCaptionFont;
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    LOGFONT lfSmCaptionFont;
    int iMenuWidth;
    int iMenuHeight;
    LOGFONT lfMenuFont;
    LOGFONT lfStatusFont;
    LOGFONT lfMessageFont;
} Q31NonClientMetrics;

typedef struct Q31IconMetrics
{
    UINT cbSize;
    int iHorzSpacing;
    int iVertSpacing;
    int iTitleWrap;
    LOGFONT lfFont;
} Q31IconMetrics;

typedef struct Q31MinimizedMetrics
{
    UINT cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} Q31MinimizedMetrics;

typedef void(WINAPI *Q31SwitchProc)(HWND window, BOOL alt_tab);

static HINSTANCE q31_instance;
static HWND q31_m;
static HWND q31_n;
static HWND q31_c1;
static HWND q31_c2;
static HWND q31_c3;
static HWND q31_d;
static HWND q31_b;
static HWND q31_g;
static const char *q31_next_name;
static int q31_step;
static int q31_dispatching;
static int q31_timer_on;
static int q31_watchdog_on;
static int q31_in_tick;
static int q31_modal_waiting;
static RECT q31_work_area;
static Q31NonClientMetrics q31_ncm;
static Q31IconMetrics q31_icm;

/* Templates are built here: q31_words on a DWORD, and q31_words + 1 for the WORD-aligned copy. */
static DWORD q31_words[Q31_TEMPLATE_WORDS / 2 + 2];
static WORD *q31_at;

static const UINT q31_control_ids[Q31_CONTROLS] = {
    Q31_ID_R1, Q31_ID_R2, Q31_ID_R3, Q31_ID_R4, Q31_ID_K1, Q31_ID_K2,
    Q31_ID_K3, Q31_ID_B1, Q31_ID_B2, Q31_ID_E1, Q31_ID_S1,
};
static WNDPROC q31_control_procs[Q31_CONTROLS];

static DWORD q31_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q31_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q31_absolute(x, Q31_SCREEN_W),
                q31_absolute(y, Q31_SCREEN_H), 0, 0);
}

/* Out of the way of every window the probe reads. */
static void q31_park_pointer(void)
{
    q31_move(Q31_SCREEN_W - 1, Q31_SCREEN_H - 1);
}

static void q31_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q31_arm(void)
{
    if (!q31_timer_on && !q31_in_tick) {
        SetTimer(q31_m, Q31_TIMER, Q31_TICK_MS, NULL);
        q31_timer_on = 1;
    }
}

static void q31_disarm(void)
{
    if (q31_timer_on) {
        KillTimer(q31_m, Q31_TIMER);
        q31_timer_on = 0;
    }
}

static void q31_watch(int on)
{
    if (on && !q31_watchdog_on) {
        SetTimer(q31_m, Q31_WATCHDOG, Q31_WATCHDOG_MS, NULL);
        q31_watchdog_on = 1;
    } else if (!on && q31_watchdog_on) {
        KillTimer(q31_m, Q31_WATCHDOG);
        q31_watchdog_on = 0;
    }
}

static void q31_name_new(HWND window)
{
    if (q31_next_name == NULL) {
        return;
    }
    probe_name_window(window, q31_next_name);
    if (q31_next_name[0] == 'm') {
        q31_m = window;
    } else if (q31_next_name[0] == 'n') {
        q31_n = window;
    } else if (q31_next_name[0] == 'd') {
        q31_d = window;
    } else if (q31_next_name[0] == 'b') {
        q31_b = window;
    } else if (q31_next_name[0] == 'g') {
        q31_g = window;
    } else if (q31_next_name[1] == '1') {
        q31_c1 = window;
    } else if (q31_next_name[1] == '2') {
        q31_c2 = window;
    } else if (q31_next_name[1] == '3') {
        q31_c3 = window;
    }
    q31_next_name = NULL;
}

/* ---- system parameters --------------------------------------------------- */

static void q31_spi_value(const char *name, UINT action, UINT param)
{
    int value = 77;
    BOOL answer;
    DWORD error;

    SetLastError(0);
    answer = SystemParametersInfoA(action, param, &value, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_s32("v", value);
    probe_end();
}

static void q31_font(const char *name, const LOGFONT *font)
{
    probe_start("font");
    probe_str("f", name);
    probe_s32("h", font->lfHeight);
    probe_s32("w", font->lfWidth);
    probe_s32("weight", font->lfWeight);
    probe_u32("italic", (DWORD) font->lfItalic);
    probe_u32("set", (DWORD) font->lfCharSet);
    probe_u32("pitch", (DWORD) font->lfPitchAndFamily);
    probe_str("face", font->lfFaceName);
    probe_end();
}

static void q31_spi(void)
{
    LOGFONT font;
    Q31MinimizedMetrics minimized;
    int mouse[3];
    BOOL answer;
    DWORD error;

    q31_spi_value("beep", SPI_GETBEEP, 0);
    q31_spi_value("border", SPI_GETBORDER, 0);
    q31_spi_value("kbspeed", SPI_GETKEYBOARDSPEED, 0);
    q31_spi_value("iconhspace", SPI_ICONHORIZONTALSPACING, 0);
    q31_spi_value("saveactive", SPI_GETSCREENSAVEACTIVE, 0);
    q31_spi_value("grid", SPI_GETGRIDGRANULARITY, 0);
    q31_spi_value("kbdelay", SPI_GETKEYBOARDDELAY, 0);
    q31_spi_value("iconvspace", SPI_ICONVERTICALSPACING, 0);
    q31_spi_value("menudrop", SPI_GETMENUDROPALIGNMENT, 0);
    q31_spi_value("fastswitch", SPI_GETFASTTASKSWITCH, 0);
    q31_spi_value("dragfull", Q31_SPI_GETDRAGFULLWINDOWS, 0);
    q31_spi_value("unknown", Q31_SPI_UNKNOWN, 0);

    mouse[0] = 77;
    mouse[1] = 77;
    mouse[2] = 77;
    SetLastError(0);
    answer = SystemParametersInfoA(SPI_GETMOUSE, 0, mouse, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "mouse");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_s32("v0", mouse[0]);
    probe_s32("v1", mouse[1]);
    probe_s32("v2", mouse[2]);
    probe_end();

    SetRect(&q31_work_area, 77, 77, 77, 77);
    SetLastError(0);
    answer = SystemParametersInfoA(Q31_SPI_GETWORKAREA, 0, &q31_work_area, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "workarea");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_rect("rc", &q31_work_area);
    probe_end();

    probe_zero(&font, sizeof(font));
    SetLastError(0);
    answer = SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof(font), &font, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "icontitle");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_end();
    q31_font("icontitle", &font);

    probe_zero(&q31_ncm, sizeof(q31_ncm));
    q31_ncm.cbSize = sizeof(q31_ncm);
    SetLastError(0);
    answer = SystemParametersInfoA(Q31_SPI_GETNONCLIENTMETRICS, sizeof(q31_ncm), &q31_ncm, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "nonclient");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_u32("size", (DWORD) sizeof(q31_ncm));
    probe_s32("border", q31_ncm.iBorderWidth);
    probe_s32("scrw", q31_ncm.iScrollWidth);
    probe_s32("scrh", q31_ncm.iScrollHeight);
    probe_s32("capw", q31_ncm.iCaptionWidth);
    probe_s32("caph", q31_ncm.iCaptionHeight);
    probe_end();
    probe_start("spi");
    probe_str("f", "nonclient2");
    probe_s32("smw", q31_ncm.iSmCaptionWidth);
    probe_s32("smh", q31_ncm.iSmCaptionHeight);
    probe_s32("menuw", q31_ncm.iMenuWidth);
    probe_s32("menuh", q31_ncm.iMenuHeight);
    probe_end();
    q31_font("caption", &q31_ncm.lfCaptionFont);
    q31_font("smcaption", &q31_ncm.lfSmCaptionFont);
    q31_font("menu", &q31_ncm.lfMenuFont);
    q31_font("status", &q31_ncm.lfStatusFont);
    q31_font("message", &q31_ncm.lfMessageFont);

    probe_zero(&q31_ncm, sizeof(q31_ncm));
    q31_ncm.cbSize = 100;
    SetLastError(0);
    answer = SystemParametersInfoA(Q31_SPI_GETNONCLIENTMETRICS, 100, &q31_ncm, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "nonclient_small");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_s32("border", q31_ncm.iBorderWidth);
    probe_end();

    probe_zero(&q31_icm, sizeof(q31_icm));
    q31_icm.cbSize = sizeof(q31_icm);
    SetLastError(0);
    answer = SystemParametersInfoA(Q31_SPI_GETICONMETRICS, sizeof(q31_icm), &q31_icm, 0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "icon");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_s32("h", q31_icm.iHorzSpacing);
    probe_s32("v", q31_icm.iVertSpacing);
    probe_s32("wrap", q31_icm.iTitleWrap);
    probe_end();
    q31_font("icon", &q31_icm.lfFont);

    probe_zero(&minimized, sizeof(minimized));
    minimized.cbSize = sizeof(minimized);
    SetLastError(0);
    answer = SystemParametersInfoA(Q31_SPI_GETMINIMIZEDMETRICS, sizeof(minimized), &minimized,
                                   0);
    error = GetLastError();
    probe_start("spi");
    probe_str("f", "minimized");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_s32("w", minimized.iWidth);
    probe_s32("hgap", minimized.iHorzGap);
    probe_s32("vgap", minimized.iVertGap);
    probe_s32("arrange", minimized.iArrange);
    probe_end();
}

/* ---- deferred placement ------------------------------------------------ */

/* A window's rectangle in its parent's client, or on the screen for a top-level one. */
static void q31_place(const char *name, HWND window)
{
    RECT rect;
    HWND parent = GetParent(window);

    GetWindowRect(window, &rect);
    if (parent != NULL && (GetWindowLongA(window, GWL_STYLE) & WS_CHILD) != 0) {
        MapWindowPoints(NULL, parent, (POINT *) &rect, 2);
    }
    probe_start("place");
    probe_str("f", name);
    probe_rect("rc", &rect);
    probe_u32("vis", (DWORD) IsWindowVisible(window));
    probe_end();
}

static void q31_places(void)
{
    HWND first = GetWindow(q31_m, GW_CHILD);
    HWND second = first != NULL ? GetWindow(first, GW_HWNDNEXT) : NULL;
    HWND third = second != NULL ? GetWindow(second, GW_HWNDNEXT) : NULL;

    q31_place("c1", q31_c1);
    q31_place("c2", q31_c2);
    q31_place("c3", q31_c3);
    probe_start("order");
    probe_window("first", first);
    probe_window("second", second);
    probe_window("third", third);
    probe_end();
}

static void q31_handle(const char *name, HDWP handle, HDWP before)
{
    DWORD error = GetLastError();

    probe_start("hdwp");
    probe_str("f", name);
    probe_set("h", handle);
    probe_u32("same", (DWORD) (handle == before));
    probe_u32("err", error);
    probe_end();
}

static void q31_end_defer(const char *name, HDWP handle)
{
    BOOL answer;

    SetLastError(0);
    answer = EndDeferWindowPos(handle);
    probe_start("enddefer");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q31_defer_begin(void)
{
    HDWP handle;

    SetLastError(0);
    handle = BeginDeferWindowPos(0);
    q31_handle("begin0", handle, NULL);
    if (handle != NULL) {
        q31_end_defer("begin0", handle);
    }
    SetLastError(0);
    handle = BeginDeferWindowPos(3);
    q31_handle("begin3", handle, NULL);
    if (handle != NULL) {
        q31_end_defer("begin3", handle);
    }
    SetLastError(0);
    handle = BeginDeferWindowPos(-1);
    q31_handle("begin_neg", handle, NULL);
    if (handle != NULL) {
        q31_end_defer("begin_neg", handle);
    }
}

static HDWP q31_defer(const char *name, HDWP handle, HWND window, HWND after, int x, int y,
                      int cx, int cy, UINT flags)
{
    HDWP next;

    SetLastError(0);
    next = DeferWindowPos(handle, window, after, x, y, cx, cy, flags);
    q31_handle(name, next, handle);
    return next;
}

static void q31_defer_three(void)
{
    HDWP handle = BeginDeferWindowPos(3);

    handle = q31_defer("c1", handle, q31_c1, NULL, 10, 50, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    handle = q31_defer("c2", handle, q31_c2, NULL, 0, 0, 50, 35,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    handle = q31_defer("c3", handle, q31_c3, HWND_TOP, 110, 50, 45, 35, SWP_NOACTIVATE);
    q31_end_defer("three", handle);
    q31_places();
}

static void q31_defer_merge(void)
{
    HDWP handle = BeginDeferWindowPos(2);

    handle = q31_defer("c1_move", handle, q31_c1, NULL, 20, 60, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    handle = q31_defer("c1_size", handle, q31_c1, NULL, 0, 0, 30, 25,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q31_end_defer("merge", handle);
    q31_places();
}

static void q31_defer_show(void)
{
    HDWP handle;

    ShowWindow(q31_c2, SW_HIDE);
    handle = BeginDeferWindowPos(2);
    handle = q31_defer("c2_show", handle, q31_c2, NULL, 0, 0, 0, 0,
                       SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    handle = q31_defer("c3_hide", handle, q31_c3, NULL, 0, 0, 0, 0,
                       SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q31_end_defer("show", handle);
    q31_places();
}

/* A deferral that names a window already destroyed: what Defer answers. */
static void q31_defer_dead(void)
{
    HWND gone = CreateWindowExA(0, "W95T_Q31N", "", WS_CHILD, 0, 0, 10, 10, q31_m,
                                (HMENU) Q31_ID_X, q31_instance, NULL);
    HDWP handle;
    HDWP next;

    DestroyWindow(gone);
    handle = BeginDeferWindowPos(2);
    handle = q31_defer("c1", handle, q31_c1, NULL, 30, 70, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    next = q31_defer("gone", handle, gone, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (next != NULL) {
        q31_end_defer("dead", next);
    }
    q31_places();
}

/* A child and a top-level window in one deferral. */
static void q31_defer_mixed(void)
{
    HDWP handle = BeginDeferWindowPos(2);
    HDWP next;

    handle = q31_defer("c1", handle, q31_c1, NULL, 10, 10, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    next = q31_defer("n", handle, q31_n, NULL, 360, 60, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (next != NULL) {
        q31_end_defer("mixed", next);
    }
    q31_places();
    q31_place("n", q31_n);
}

static void q31_defer_tops(void)
{
    HDWP handle = BeginDeferWindowPos(2);

    handle = q31_defer("m", handle, q31_m, NULL, 40, 50, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    handle = q31_defer("n", handle, q31_n, NULL, 360, 50, 0, 0,
                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q31_end_defer("tops", handle);
    q31_place("m", q31_m);
    q31_place("n", q31_n);
}

static void q31_state(const char *name);

static void q31_defer_raise(void)
{
    HDWP handle = BeginDeferWindowPos(1);

    handle = q31_defer("n", handle, q31_n, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    q31_end_defer("raise", handle);
    q31_state("raised");
}

/* The Compact Disc Player's: each window moved, nothing else, in one deferral of 20. */
static void q31_defer_cdplayer(void)
{
    HDWP handle = BeginDeferWindowPos(20);

    handle = q31_defer("c1", handle, q31_c1, NULL, 10, 90, 0, 0, 0x15);
    handle = q31_defer("c2", handle, q31_c2, NULL, 60, 90, 0, 0, 0x15);
    handle = q31_defer("c3", handle, q31_c3, NULL, 110, 90, 0, 0, 0x15);
    q31_end_defer("cdplayer", handle);
    q31_places();
}

/* ---- templates ---------------------------------------------------------- */

static void q31_word(WORD value)
{
    *q31_at++ = value;
}

static void q31_dword(DWORD value)
{
    q31_word(LOWORD(value));
    q31_word(HIWORD(value));
}

static void q31_text(const char *text)
{
    while (*text != '\0') {
        q31_word((WORD) (BYTE) *text);
        text++;
    }
    q31_word(0);
}

/* An item starts on a DWORD of memory, wherever the template started. */
static void q31_align(void)
{
    if (((DWORD) q31_at & 2) != 0) {
        q31_word(0);
    }
}

/*
 * A DLGTEMPLATE at @p at: no menu, no class, a title, and MS Sans Serif 8 if
 * DS_SETFONT. The buffer is cleared first, so that a reader that goes wrong
 * finds zeros and not an earlier template.
 */
static void q31_begin(WORD *at, DWORD style, WORD count, short x, short y, short cx, short cy,
                      const char *title)
{
    probe_zero(q31_words, sizeof(q31_words));
    q31_at = at;
    q31_dword(style);
    q31_dword(0);
    q31_word(count);
    q31_word((WORD) x);
    q31_word((WORD) y);
    q31_word((WORD) cx);
    q31_word((WORD) cy);
    q31_word(0);
    q31_word(0);
    q31_text(title);
    if ((style & DS_SETFONT) != 0) {
        q31_word(8);
        q31_text("MS Sans Serif");
    }
}

/* A DLGTEMPLATEEX, its font of @p weight and @p italic. */
static void q31_begin_ex(WORD *at, DWORD help, DWORD style, WORD count, short x, short y,
                         short cx, short cy, const char *title, WORD weight, BYTE italic)
{
    probe_zero(q31_words, sizeof(q31_words));
    q31_at = at;
    q31_word(1);
    q31_word(0xFFFF);
    q31_dword(help);
    q31_dword(0);
    q31_dword(style);
    q31_word(count);
    q31_word((WORD) x);
    q31_word((WORD) y);
    q31_word((WORD) cx);
    q31_word((WORD) cy);
    q31_word(0);
    q31_word(0);
    q31_text(title);
    if ((style & DS_SETFONT) != 0) {
        q31_word(8);
        q31_word(weight);
        q31_word((WORD) (italic | (ANSI_CHARSET << 8)));
        q31_text("MS Sans Serif");
    }
}

/* An item's creation data: the size word as written, then @p bytes bytes. */
static void q31_data(WORD size, WORD bytes)
{
    WORD index;

    q31_word(size);
    for (index = 0; index < bytes; index += 2) {
        q31_word(0x5A5A);
    }
}

static void q31_item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD atom,
                     const char *title)
{
    q31_align();
    q31_dword(style | WS_CHILD);
    q31_dword(0);
    q31_word((WORD) x);
    q31_word((WORD) y);
    q31_word((WORD) cx);
    q31_word((WORD) cy);
    q31_word(id);
    q31_word(0xFFFF);
    q31_word(atom);
    q31_text(title);
}

static void q31_item_ex(DWORD help, DWORD style, DWORD ex_style, short x, short y, short cx,
                        short cy, DWORD id, WORD atom, const char *title)
{
    q31_align();
    q31_dword(help);
    q31_dword(ex_style);
    q31_dword(style | WS_CHILD);
    q31_word((WORD) x);
    q31_word((WORD) y);
    q31_word((WORD) cx);
    q31_word((WORD) cy);
    q31_dword(id);
    q31_word(0xFFFF);
    q31_word(atom);
    q31_text(title);
}

static WORD *q31_dword_start(void)
{
    return (WORD *) &q31_words[0];
}

/* d's template: a label, a text box, OK and Cancel. */
static void q31_template_d(WORD *at, DWORD extra_style)
{
    q31_begin(at, DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU | extra_style,
              4, 10, 10, 150, 50, "Q31D");
    q31_item(WS_VISIBLE | SS_LEFT, 5, 7, 30, 10, Q31_ID_NAME, Q31_ATOM_STATIC, "Name:");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 40, 5, 100, 12, Q31_ID_TEXT,
             Q31_ATOM_EDIT, "");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 40, 25, 45, 14, IDOK, Q31_ATOM_BUTTON,
             "OK");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 95, 25, 45, 14, IDCANCEL, Q31_ATOM_BUTTON,
             "Cancel");
    q31_word(0);
}

/* Each of d's controls: where it is in d's client, its styles and class. */
static void q31_items(const char *name, HWND dialog, const UINT *ids, int count)
{
    char class_name[24];
    RECT rect;
    HWND control;
    int index;

    for (index = 0; index < count; index++) {
        control = GetDlgItem(dialog, (int) ids[index]);
        probe_zero(class_name, sizeof(class_name));
        if (control != NULL) {
            GetWindowRect(control, &rect);
            MapWindowPoints(NULL, dialog, (POINT *) &rect, 2);
            GetClassNameA(control, class_name, sizeof(class_name) - 1);
        } else {
            SetRect(&rect, 0, 0, 0, 0);
        }
        probe_start("item");
        probe_str("f", name);
        probe_u32("id", ids[index]);
        probe_set("w", control);
        probe_rect("rc", &rect);
        probe_hex("st", control != NULL ? (DWORD) GetWindowLongA(control, GWL_STYLE) : 0);
        probe_hex("ex", control != NULL ? (DWORD) GetWindowLongA(control, GWL_EXSTYLE) : 0);
        probe_str("cls", class_name);
        probe_end();
    }
}

static void q31_dialog_line(const char *name, HWND dialog)
{
    RECT rect;
    RECT client;

    SetRect(&rect, 0, 0, 0, 0);
    SetRect(&client, 0, 0, 0, 0);
    if (dialog != NULL) {
        GetWindowRect(dialog, &rect);
        GetClientRect(dialog, &client);
    }
    probe_start("dlg");
    probe_str("f", name);
    probe_set("made", dialog);
    probe_rect("rc", &rect);
    probe_point("client", client.right, client.bottom);
    probe_hex("st", dialog != NULL ? (DWORD) GetWindowLongA(dialog, GWL_STYLE) : 0);
    probe_hex("ex", dialog != NULL ? (DWORD) GetWindowLongA(dialog, GWL_EXSTYLE) : 0);
    probe_end();
}

static BOOL CALLBACK q31_dlg_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
static BOOL CALLBACK q31_modal_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
static BOOL CALLBACK q31_quiet_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static const UINT q31_d_ids[4] = {Q31_ID_NAME, Q31_ID_TEXT, IDOK, IDCANCEL};

static void q31_ind_create(void)
{
    HWND made;

    q31_template_d(q31_dword_start(), WS_VISIBLE);
    q31_next_name = "d";
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                                      (DLGPROC) q31_dlg_proc, 0x1234);
    q31_next_name = NULL;
    q31_dialog_line("d", made);
    q31_items("d", made, q31_d_ids, 4);
}

/* The template once more, two bytes into a DWORD. */
static void q31_ind_word(void)
{
    WORD *at = q31_dword_start() + 1;
    HWND made;

    q31_template_d(at, WS_VISIBLE);
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) at, q31_m,
                                      (DLGPROC) q31_quiet_proc, 0);
    q31_dialog_line("word", made);
    q31_items("word", made, q31_d_ids, 4);
    if (made != NULL) {
        DestroyWindow(made);
    }
}

/*
 * A label with creation data, then a label "next". The size word either
 * counts itself (@p counts_itself) or not; the data is laid out so that a
 * reader of the other kind lands where the next item is not.
 */
static void q31_ind_cdata(const char *name, int extended, int counts_itself)
{
    char text[16];
    HWND made;
    HWND next;
    WORD size = counts_itself ? 6 : 2;
    WORD bytes = counts_itself ? 4 : 2;
    DWORD style = DS_SETFONT | WS_POPUP | WS_CAPTION | WS_VISIBLE;

    if (extended) {
        q31_begin_ex(q31_dword_start(), 0, style, 2, 10, 70, 100, 40, "Q31C", FW_NORMAL, 0);
        q31_item_ex(0, WS_VISIBLE | SS_LEFT, 0, 5, 5, 40, 10, Q31_ID_DATA, Q31_ATOM_STATIC, "xy");
        q31_data(size, bytes);
        q31_item_ex(0, WS_VISIBLE | SS_LEFT, 0, 5, 20, 40, 10, Q31_ID_NEXT, Q31_ATOM_STATIC,
                    "next");
        q31_word(0);
    } else {
        q31_begin(q31_dword_start(), style, 2, 10, 70, 100, 40, "Q31C");
        q31_item(WS_VISIBLE | SS_LEFT, 5, 5, 40, 10, Q31_ID_DATA, Q31_ATOM_STATIC, "x");
        q31_data(size, bytes);
        q31_item(WS_VISIBLE | SS_LEFT, 5, 20, 40, 10, Q31_ID_NEXT, Q31_ATOM_STATIC, "next");
        q31_word(0);
    }
    q31_word(0);
    q31_word(0);
    q31_word(0);
    q31_word(0);
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                                      (DLGPROC) q31_quiet_proc, 0);
    next = made != NULL ? GetDlgItem(made, Q31_ID_NEXT) : NULL;
    probe_zero(text, sizeof(text));
    if (next != NULL) {
        GetWindowTextA(next, text, sizeof(text) - 1);
    }
    probe_start("cdata");
    probe_str("f", name);
    probe_set("made", made);
    probe_set("data", made != NULL ? GetDlgItem(made, Q31_ID_DATA) : NULL);
    probe_set("next", next);
    probe_str("t", text);
    probe_end();
    if (made != NULL) {
        DestroyWindow(made);
    }
}

static void q31_ind_modal(void)
{
    int answer;

    q31_template_d(q31_dword_start(), 0);
    q31_modal_waiting = 1;
    q31_watch(1);
    q31_next_name = "b";
    answer = DialogBoxIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                                     (DLGPROC) q31_modal_proc, 7);
    q31_next_name = NULL;
    q31_watch(0);
    q31_modal_waiting = 0;
    probe_start("modal");
    probe_s32("r", answer);
    probe_u32("m_enabled", (DWORD) IsWindowEnabled(q31_m));
    probe_end();
}

/* Where DS_CENTER puts a dialog against the work area, with an owner and without. */
static void q31_ind_center(const char *name, HWND owner)
{
    RECT rect;
    HWND made;
    long x;
    long y;

    q31_begin(q31_dword_start(), Q31_DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_VISIBLE,
              0, 0, 0, 100, 50, "Q31Z");
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), owner,
                                      (DLGPROC) q31_quiet_proc, 0);
    SetRect(&rect, 0, 0, 0, 0);
    if (made != NULL) {
        GetWindowRect(made, &rect);
    }
    x = (rect.left + rect.right) - (q31_work_area.left + q31_work_area.right);
    y = (rect.top + rect.bottom) - (q31_work_area.top + q31_work_area.bottom);
    probe_start("center");
    probe_str("f", name);
    probe_set("made", made);
    probe_rect("rc", &rect);
    probe_u32("mid_x", (DWORD) (x >= -1 && x <= 1));
    probe_u32("mid_y", (DWORD) (y >= -1 && y <= 1));
    probe_end();
    if (made != NULL) {
        DestroyWindow(made);
    }
}

/* DS_CONTROL: a child dialog's styles once made. */
static void q31_ind_control(void)
{
    HWND made;

    q31_begin(q31_dword_start(),
              Q31_DS_CONTROL | DS_SETFONT | WS_CHILD | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 0, 5,
              5, 60, 30, "Q31K");
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                                      (DLGPROC) q31_quiet_proc, 0);
    q31_dialog_line("control", made);
    if (made != NULL) {
        DestroyWindow(made);
    }
}

/* The extended template: a text box whose id is past 16 bits, a label, OK; bold italic. */
static void q31_ex_create(void)
{
    LOGFONT font;
    HWND made;
    HWND wide;
    HWND low;
    HFONT handle;
    int got = 0;

    q31_begin_ex(q31_dword_start(), 0x55, DS_SETFONT | WS_POPUP | WS_CAPTION | WS_VISIBLE, 3, 10,
                 10, 150, 50, "Q31E", FW_BOLD, 1);
    q31_item_ex(0x66, WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, Q31_WS_EX_CLIENTEDGE,
                40, 5, 100, 12, Q31_ID_WIDE, Q31_ATOM_EDIT, "");
    q31_word(0);
    q31_item_ex(0, WS_VISIBLE | SS_LEFT, 0, 5, 7, 30, 10, Q31_ID_NAME, Q31_ATOM_STATIC, "Ex:");
    q31_word(0);
    q31_item_ex(0, WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 40, 25, 45, 14, IDOK,
                Q31_ATOM_BUTTON, "OK");
    q31_word(0);
    made = CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                                      (DLGPROC) q31_quiet_proc, 0);
    q31_dialog_line("e", made);
    wide = made != NULL ? GetDlgItem(made, (int) Q31_ID_WIDE) : NULL;
    low = made != NULL ? GetDlgItem(made, Q31_ID_WIDE_LOW) : NULL;
    probe_start("exid");
    probe_set("wide", wide);
    probe_set("low", low);
    probe_hex("id", wide != NULL ? (DWORD) GetDlgCtrlID(wide)
                                 : (low != NULL ? (DWORD) GetDlgCtrlID(low) : 0));
    probe_hex("gwl", wide != NULL ? (DWORD) GetWindowLongA(wide, GWL_ID)
                                  : (low != NULL ? (DWORD) GetWindowLongA(low, GWL_ID) : 0));
    probe_hex("ex", wide != NULL ? (DWORD) GetWindowLongA(wide, GWL_EXSTYLE)
                                 : (low != NULL ? (DWORD) GetWindowLongA(low, GWL_EXSTYLE) : 0));
    probe_end();
    probe_zero(&font, sizeof(font));
    handle = made != NULL ? (HFONT) SendMessageA(made, WM_GETFONT, 0, 0) : NULL;
    if (handle != NULL) {
        got = GetObjectA(handle, sizeof(font), &font);
    }
    probe_start("exfont");
    probe_set("font", handle);
    probe_s32("got", got);
    probe_end();
    q31_font("ex", &font);
    if (made != NULL) {
        DestroyWindow(made);
    }
}

/* ---- arrows ------------------------------------------------------------- */

static int q31_control_index(UINT id)
{
    int index;

    for (index = 0; index < Q31_CONTROLS; index++) {
        if (q31_control_ids[index] == id) {
            return index;
        }
    }
    return -1;
}

static int q31_control_traced(UINT message)
{
    return message == WM_GETDLGCODE || message == WM_SETFOCUS || message == WM_KILLFOCUS ||
           message == BM_SETCHECK || message == BM_SETSTATE || message == BM_SETSTYLE ||
           message == Q31_BM_CLICK || message == EM_SETSEL || message == WM_KEYDOWN ||
           message == WM_KEYUP || message == WM_CHAR || message == WM_LBUTTONDOWN ||
           message == WM_LBUTTONUP || message == 0x0215;
}

/* The arrows' controls, subclassed: what they are sent, by id. */
static LRESULT CALLBACK q31_control_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    UINT id = (UINT) GetDlgCtrlID(window);
    int index = q31_control_index(id);
    WNDPROC original = index >= 0 ? q31_control_procs[index] : NULL;
    const char *name = probe_message_name(message);
    LRESULT result;

    if (original == NULL) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    if (q31_control_traced(message)) {
        probe_start("ctl");
        probe_u32("id", id);
        if (name != NULL) {
            probe_str("m", name);
        } else {
            probe_hex("m", message);
        }
        probe_hex("w", (DWORD) wparam);
        if (message == WM_GETDLGCODE) {
            probe_set("l", (const void *) lparam);
        } else {
            probe_hex("l", (DWORD) lparam);
        }
        probe_end();
    }
    result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    if (message == WM_GETDLGCODE) {
        probe_start("ctlr");
        probe_u32("id", id);
        probe_hex("r", (DWORD) result);
        probe_end();
    }
    return result;
}

/* g's template: radio buttons, check boxes, push buttons, a text box and a label, in groups. */
static void q31_template_g(WORD *at)
{
    q31_begin(at, DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_VISIBLE, 11, 10, 10, 160,
              110, "Q31G");
    q31_item(WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_AUTORADIOBUTTON, 5, 5, 40, 10, Q31_ID_R1,
             Q31_ATOM_BUTTON, "R1");
    q31_word(0);
    q31_item(WS_VISIBLE | BS_AUTORADIOBUTTON, 5, 17, 40, 10, Q31_ID_R2, Q31_ATOM_BUTTON, "R2");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_DISABLED | BS_AUTORADIOBUTTON, 5, 29, 40, 10, Q31_ID_R3,
             Q31_ATOM_BUTTON, "R3");
    q31_word(0);
    q31_item(WS_VISIBLE | BS_AUTORADIOBUTTON, 5, 41, 40, 10, Q31_ID_R4, Q31_ATOM_BUTTON, "R4");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_AUTOCHECKBOX, 55, 5, 40, 10, Q31_ID_K1,
             Q31_ATOM_BUTTON, "K1");
    q31_word(0);
    q31_item(BS_AUTOCHECKBOX, 55, 17, 40, 10, Q31_ID_K2, Q31_ATOM_BUTTON, "K2");
    q31_word(0);
    q31_item(WS_VISIBLE | BS_AUTOCHECKBOX, 55, 29, 40, 10, Q31_ID_K3, Q31_ATOM_BUTTON, "K3");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_DEFPUSHBUTTON, 105, 5, 45, 14, Q31_ID_B1,
             Q31_ATOM_BUTTON, "B1");
    q31_word(0);
    q31_item(WS_VISIBLE | BS_PUSHBUTTON, 105, 23, 45, 14, Q31_ID_B2, Q31_ATOM_BUTTON, "B2");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_BORDER | WS_GROUP | WS_TABSTOP | ES_AUTOHSCROLL, 5, 60, 100, 12,
             Q31_ID_E1, Q31_ATOM_EDIT, "abc");
    q31_word(0);
    q31_item(WS_VISIBLE | WS_GROUP | SS_LEFT, 5, 80, 40, 10, Q31_ID_S1, Q31_ATOM_STATIC, "S");
    q31_word(0);
}

static void q31_arr_setup(void)
{
    int index;

    q31_template_g(q31_dword_start());
    q31_next_name = "g";
    CreateDialogIndirectParamA(q31_instance, (LPCDLGTEMPLATE) q31_dword_start(), q31_m,
                               (DLGPROC) q31_dlg_proc, 0);
    q31_next_name = NULL;
    probe_check(q31_g != NULL, "arrows dialog");
    if (q31_g == NULL) {
        return;
    }
    for (index = 0; index < Q31_CONTROLS; index++) {
        HWND control = GetDlgItem(q31_g, (int) q31_control_ids[index]);

        if (control != NULL) {
            q31_control_procs[index] =
                (WNDPROC) SetWindowLongA(control, GWL_WNDPROC, (LONG) q31_control_proc);
        }
    }
    CheckRadioButton(q31_g, Q31_ID_R1, Q31_ID_R4, Q31_ID_R1);
}

static long q31_focus_id(void)
{
    HWND focus = GetFocus();

    if (focus == NULL) {
        return -1;
    }
    if (q31_g != NULL && IsChild(q31_g, focus)) {
        return (long) GetDlgCtrlID(focus);
    }
    return -2;
}

static DWORD q31_style_of(UINT id)
{
    HWND control = GetDlgItem(q31_g, (int) id);

    return control != NULL ? (DWORD) (GetWindowLongA(control, GWL_STYLE) & 0x0F) : 0xFF;
}

/* Where g's focus is, which radio buttons and check boxes are checked, and the buttons' kinds. */
static void q31_arr_state(const char *name)
{
    long focus = q31_focus_id();
    UINT r1 = IsDlgButtonChecked(q31_g, Q31_ID_R1);
    UINT r2 = IsDlgButtonChecked(q31_g, Q31_ID_R2);
    UINT r4 = IsDlgButtonChecked(q31_g, Q31_ID_R4);
    UINT k1 = IsDlgButtonChecked(q31_g, Q31_ID_K1);
    UINT k3 = IsDlgButtonChecked(q31_g, Q31_ID_K3);
    DWORD b1 = q31_style_of(Q31_ID_B1);
    DWORD b2 = q31_style_of(Q31_ID_B2);

    probe_start("arr");
    probe_str("f", name);
    probe_s32("focus", focus);
    probe_u32("r1", r1);
    probe_u32("r2", r2);
    probe_u32("r4", r4);
    probe_u32("k1", k1);
    probe_u32("k3", k3);
    probe_u32("b1", b1);
    probe_u32("b2", b2);
    probe_end();
}

static void q31_arr_focus(UINT id)
{
    SetFocus(GetDlgItem(q31_g, (int) id));
}

static void q31_group(const char *name, HWND from, BOOL previous)
{
    HWND found = GetNextDlgGroupItem(q31_g, from, previous);

    probe_start("group");
    probe_str("f", name);
    probe_u32("prev", (DWORD) previous);
    probe_s32("r", found == NULL ? -1 : (IsChild(q31_g, found) ? GetDlgCtrlID(found) : -2));
    probe_end();
}

static void q31_groups(void)
{
    q31_group("r1", GetDlgItem(q31_g, Q31_ID_R1), FALSE);
    q31_group("r1", GetDlgItem(q31_g, Q31_ID_R1), TRUE);
    q31_group("r2", GetDlgItem(q31_g, Q31_ID_R2), FALSE);
    q31_group("r2", GetDlgItem(q31_g, Q31_ID_R2), TRUE);
    q31_group("r3", GetDlgItem(q31_g, Q31_ID_R3), FALSE);
    q31_group("r4", GetDlgItem(q31_g, Q31_ID_R4), FALSE);
    q31_group("r4", GetDlgItem(q31_g, Q31_ID_R4), TRUE);
    q31_group("k1", GetDlgItem(q31_g, Q31_ID_K1), FALSE);
    q31_group("k2", GetDlgItem(q31_g, Q31_ID_K2), FALSE);
    q31_group("k3", GetDlgItem(q31_g, Q31_ID_K3), FALSE);
    q31_group("k3", GetDlgItem(q31_g, Q31_ID_K3), TRUE);
    q31_group("b1", GetDlgItem(q31_g, Q31_ID_B1), FALSE);
    q31_group("b2", GetDlgItem(q31_g, Q31_ID_B2), FALSE);
    q31_group("e1", GetDlgItem(q31_g, Q31_ID_E1), FALSE);
    q31_group("e1", GetDlgItem(q31_g, Q31_ID_E1), TRUE);
    q31_group("s1", GetDlgItem(q31_g, Q31_ID_S1), FALSE);
    q31_group("null", NULL, FALSE);
    q31_group("null", NULL, TRUE);
    q31_group("m", q31_m, FALSE);
}

static void q31_next_ctl(const char *name, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = SendMessageA(q31_g, WM_NEXTDLGCTL, wparam, lparam);

    probe_start("ndc");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
    q31_arr_state(name);
}

/* ---- small calls -------------------------------------------------------- */

static void q31_state(const char *name)
{
    probe_start("state");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_window("fore", GetForegroundWindow());
    probe_end();
}

static void q31_switch(const char *name, HWND window, BOOL alt_tab)
{
    Q31SwitchProc proc = (Q31SwitchProc) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                        "SwitchToThisWindow");

    probe_start("switch");
    probe_str("f", name);
    probe_set("proc", (const void *) proc);
    probe_end();
    if (proc != NULL) {
        proc(window, alt_tab);
    }
    q31_state(name);
}

static void q31_cursor(void)
{
    POINT point;
    BOOL answer;

    SetLastError(0);
    answer = SetCursorPos(100, 100);
    point.x = 77;
    point.y = 77;
    GetCursorPos(&point);
    probe_start("cursor");
    probe_u32("r", (DWORD) answer);
    probe_u32("err", GetLastError());
    probe_point("pt", point.x, point.y);
    probe_end();
}

static void q31_formats(void)
{
    UINT first;
    UINT again;
    UINT other_case;
    UINT message;
    UINT empty;
    UINT second;
    DWORD error;

    first = RegisterClipboardFormatA("Q31 Format");
    again = RegisterClipboardFormatA("Q31 Format");
    other_case = RegisterClipboardFormatA("q31 FORMAT");
    message = RegisterWindowMessageA("Q31 Format");
    SetLastError(0);
    empty = RegisterClipboardFormatA("");
    error = GetLastError();
    second = RegisterClipboardFormatA("Q31 Other");
    probe_start("format");
    probe_u32("high", (DWORD) (first >= 0xC000 && first <= 0xFFFF));
    probe_u32("again", (DWORD) (again == first));
    probe_u32("case", (DWORD) (other_case == first));
    probe_u32("message", (DWORD) (message == first));
    probe_u32("empty", empty);
    probe_u32("err", error);
    probe_s32("next", (long) second - (long) first);
    probe_end();
    probe_start("format_raw");
    probe_hex("first", first);
    probe_end();
}

/* ---- the steps ---------------------------------------------------------- */

static void q31_tick(void)
{
    q31_disarm();
    q31_step++;
    switch (q31_step) {
        case 1:
            probe_phase("spi");
            q31_spi();
            return;
        case 2:
            probe_phase("defer_begin");
            q31_defer_begin();
            return;
        case 3:
            probe_phase("defer_three");
            q31_defer_three();
            return;
        case 4:
            probe_phase("defer_merge");
            q31_defer_merge();
            return;
        case 5:
            probe_phase("defer_show");
            q31_defer_show();
            return;
        case 6:
            probe_phase("defer_back");
            ShowWindow(q31_c3, SW_SHOWNA);
            q31_places();
            return;
        case 7:
            probe_phase("defer_dead");
            q31_defer_dead();
            return;
        case 8:
            probe_phase("defer_mixed");
            q31_defer_mixed();
            return;
        case 9:
            probe_phase("defer_tops");
            q31_defer_tops();
            return;
        case 10:
            probe_phase("defer_raise");
            q31_defer_raise();
            return;
        case 11:
            probe_phase("defer_cdplayer");
            SetActiveWindow(q31_m);
            q31_state("m_again");
            q31_defer_cdplayer();
            return;
        case 12:
            probe_phase("ind_create");
            q31_ind_create();
            return;
        case 13:
            probe_phase("ind_destroy");
            DestroyWindow(q31_d);
            return;
        case 14:
            probe_phase("ind_word");
            q31_ind_word();
            return;
        case 15:
            probe_phase("ind_cdata");
            q31_ind_cdata("plain_self", 0, 1);
            q31_ind_cdata("plain_data", 0, 0);
            q31_ind_cdata("ex_self", 1, 1);
            q31_ind_cdata("ex_data", 1, 0);
            return;
        case 16:
            probe_phase("ind_modal");
            q31_ind_modal();
            return;
        case 17:
            probe_phase("ind_center");
            q31_ind_center("owned", q31_m);
            q31_ind_center("alone", NULL);
            return;
        case 18:
            probe_phase("ind_control");
            q31_ind_control();
            return;
        case 19:
            probe_phase("ex_create");
            q31_ex_create();
            return;
        case 20:
            probe_phase("arr_setup");
            q31_arr_setup();
            q31_arr_focus(Q31_ID_R1);
            q31_arr_state("setup");
            return;
        case 21:
            probe_phase("arr_down1");
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 22:
            q31_arr_state("down1");
            probe_phase("arr_down2");
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 23:
            q31_arr_state("down2");
            probe_phase("arr_down3");
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 24:
            q31_arr_state("down3");
            probe_phase("arr_up");
            q31_key(VK_UP, Q31_SCAN_UP);
            return;
        case 25:
            q31_arr_state("up");
            probe_phase("arr_right");
            q31_key(VK_RIGHT, Q31_SCAN_RIGHT);
            return;
        case 26:
            q31_arr_state("right");
            probe_phase("arr_left");
            q31_key(VK_LEFT, Q31_SCAN_LEFT);
            return;
        case 27:
            q31_arr_state("left");
            probe_phase("arr_check");
            q31_arr_focus(Q31_ID_K1);
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 28:
            q31_arr_state("check");
            probe_phase("arr_push");
            q31_arr_focus(Q31_ID_B1);
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 29:
            q31_arr_state("push");
            probe_phase("arr_edit");
            q31_arr_focus(Q31_ID_E1);
            q31_key(VK_DOWN, Q31_SCAN_DOWN);
            return;
        case 30:
            q31_arr_state("edit");
            probe_phase("arr_group");
            q31_groups();
            return;
        case 31:
            probe_phase("ndc_next");
            q31_arr_focus(Q31_ID_R1);
            q31_next_ctl("next", 0, 0);
            return;
        case 32:
            probe_phase("ndc_prev");
            q31_next_ctl("prev", 1, 0);
            return;
        case 33:
            probe_phase("ndc_edit");
            q31_next_ctl("edit", (WPARAM) GetDlgItem(q31_g, Q31_ID_E1), 1);
            return;
        case 34:
            probe_phase("ndc_push");
            q31_next_ctl("push", (WPARAM) GetDlgItem(q31_g, Q31_ID_B2), 1);
            return;
        case 35:
            probe_phase("ndc_high");
            q31_arr_focus(Q31_ID_R1);
            q31_next_ctl("high", (WPARAM) GetDlgItem(q31_g, Q31_ID_B1), 0x10000);
            return;
        case 36:
            probe_phase("ndc_hidden");
            q31_next_ctl("hidden", (WPARAM) GetDlgItem(q31_g, Q31_ID_K2), 1);
            return;
        case 37:
            probe_phase("ndc_disabled");
            q31_next_ctl("disabled", (WPARAM) GetDlgItem(q31_g, Q31_ID_R3), 1);
            return;
        case 38:
            probe_phase("arr_destroy");
            DestroyWindow(q31_g);
            return;
        case 39:
            probe_phase("small_switch");
            SetActiveWindow(q31_n);
            q31_state("n");
            q31_switch("m", q31_m, TRUE);
            return;
        case 40:
            probe_phase("small_switch_n");
            q31_switch("n", q31_n, FALSE);
            return;
        case 41:
            probe_phase("small_cursor");
            SetActiveWindow(q31_m);
            q31_cursor();
            return;
        case 42:
            probe_phase("small_formats");
            q31_park_pointer();
            q31_formats();
            return;
        default:
            probe_phase("end");
            q31_park_pointer();
            DestroyWindow(q31_n);
            DestroyWindow(q31_m);
            return;
    }
}

/* d's and g's DLGPROC: traced; the init message says where the focus is. */
static BOOL CALLBACK q31_dlg_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    BOOL result = FALSE;

    if (message == Q31_WM_SYSTIMER) {
        return FALSE;
    }
    q31_name_new(window);
    probe_trace('X', window, message, wparam, lparam);
    switch (message) {
        case WM_INITDIALOG:
            probe_start("init");
            probe_window("focus", GetFocus());
            probe_hex("l", (DWORD) lparam);
            probe_u32("visible", (DWORD) IsWindowVisible(window));
            probe_end();
            result = TRUE;
            break;
        case WM_COMMAND:
            result = TRUE;
            break;
        case WM_DESTROY:
            if (window == q31_g) {
                q31_g = NULL;
            }
            break;
        default:
            break;
    }
    probe_result(message, (LRESULT) result);
    return result;
}

/* b's DLGPROC: OK ends it with 77, Cancel with 2. */
static BOOL CALLBACK q31_modal_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    BOOL result = FALSE;

    if (message == Q31_WM_SYSTIMER) {
        return FALSE;
    }
    q31_name_new(window);
    probe_trace('X', window, message, wparam, lparam);
    switch (message) {
        case WM_INITDIALOG:
            probe_start("init");
            probe_window("focus", GetFocus());
            probe_hex("l", (DWORD) lparam);
            probe_u32("m_enabled", (DWORD) IsWindowEnabled(q31_m));
            probe_window("owner", GetWindow(window, GW_OWNER));
            probe_end();
            result = TRUE;
            break;
        case WM_COMMAND:
            if (LOWORD(wparam) == IDOK) {
                EndDialog(window, 77);
                result = TRUE;
            } else if (LOWORD(wparam) == IDCANCEL) {
                EndDialog(window, 2);
                result = TRUE;
            }
            break;
        default:
            break;
    }
    probe_result(message, (LRESULT) result);
    return result;
}

/* The DLGPROC of dialogs that are only looked at. */
static BOOL CALLBACK q31_quiet_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) window;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

static void q31_watchdog(void)
{
    q31_watch(0);
    probe_start("watchdog");
    probe_u32("modal", (DWORD) (q31_b != NULL && IsWindow(q31_b)));
    probe_end();
    if (q31_b != NULL && IsWindow(q31_b)) {
        EndDialog(q31_b, 0xBAD);
    }
}

/* m's procedure: traced; the first WM_ENTERIDLE of the modal dialog presses Enter. */
static LRESULT CALLBACK q31_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE) {
        q31_name_new(window);
    }
    if (message == Q31_WM_SYSTIMER) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    if (message == WM_ENTERIDLE && !q31_modal_waiting) {
        return 0;
    }
    probe_trace(q31_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    switch (message) {
        case WM_TIMER:
            if (window == q31_m && wparam == Q31_TIMER) {
                q31_in_tick = 1;
                q31_tick();
                q31_in_tick = 0;
                if (IsWindow(window)) {
                    q31_arm();
                }
            } else if (window == q31_m && wparam == Q31_WATCHDOG) {
                q31_watchdog();
            }
            result = 0;
            break;
        case WM_ENTERIDLE:
            q31_modal_waiting = 0;
            probe_start("idle");
            probe_window("l", (HWND) lparam);
            probe_end();
            q31_key(VK_RETURN, Q31_SCAN_RETURN);
            result = 0;
            break;
        case WM_DESTROY:
            if (window == q31_m) {
                PostQuitMessage(0);
            }
            result = 0;
            break;
        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    probe_result(message, result);
    return result;
}

/* Windows that are only made to be gone: nothing of them is traced. */
static LRESULT CALLBACK q31_quiet_window(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static int q31_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q31_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q31_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q31";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "W95T_Q31C";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.lpfnWndProc = q31_quiet_window;
    window_class.lpszClassName = "W95T_Q31N";
    return RegisterClassA(&window_class) != 0;
}

static HWND q31_create(const char *name, const char *window_class, const char *title,
                       DWORD style, long x, long y, long width, long height, HWND parent, UINT id)
{
    HWND made;

    q31_next_name = name;
    made = CreateWindowExA(0, window_class, title, style, x, y, width, height, parent,
                           (HMENU) id, q31_instance, NULL);
    q31_next_name = NULL;
    return made;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int registered;

    q31_instance = GetModuleHandleA(NULL);
    probe_begin("Q31DLGX");
    probe_trace_mouse(1);
    registered = q31_register();
    q31_park_pointer();

    probe_phase("create");
    q31_create("m", "W95T_Q31", "Q31M", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL, 0);
    probe_check(registered && q31_m != NULL, "created");
    if (!registered || q31_m == NULL) {
        probe_finish();
    }
    q31_create("c1", "W95T_Q31C", "", WS_CHILD | WS_VISIBLE, 10, 10, 40, 30, q31_m, Q31_ID_C1);
    q31_create("c2", "W95T_Q31C", "", WS_CHILD | WS_VISIBLE, 60, 10, 40, 30, q31_m, Q31_ID_C2);
    q31_create("c3", "W95T_Q31C", "", WS_CHILD | WS_VISIBLE, 110, 10, 40, 30, q31_m, Q31_ID_C3);
    q31_create("n", "W95T_Q31", "Q31N", WS_OVERLAPPEDWINDOW, 360, 40, 200, 150, NULL, 0);
    probe_check(q31_c1 != NULL && q31_c2 != NULL && q31_c3 != NULL && q31_n != NULL, "windows");
    probe_phase("show");
    ShowWindow(q31_n, SW_SHOW);
    UpdateWindow(q31_n);
    ShowWindow(q31_m, SW_SHOW);
    UpdateWindow(q31_m);
    probe_phase("settle");
    q31_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        if (message.message == Q31_WM_SYSTIMER) {
            if (q31_g == NULL || !IsDialogMessageA(q31_g, &message)) {
                DispatchMessageA(&message);
            }
            continue;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (q31_g != NULL && IsDialogMessageA(q31_g, &message)) {
            continue;
        }
        TranslateMessage(&message);
        q31_dispatching = 1;
        DispatchMessageA(&message);
        q31_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q31_m) && q31_g == NULL, "closed");
    probe_finish();
}
