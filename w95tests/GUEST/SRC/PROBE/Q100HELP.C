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
 * WS_EX_CONTEXTHELP's "?" button, which comctl32-complex draws by a rule no
 * trace held past Notepad's Find box. One entry, Q100HELP (/help):
 *
 *   - buttons: popups with a dialog's frame and the "?" alone, with minimize
 *     and maximize boxes, with a minimize box alone, with no system menu, an
 *     overlapped window with it, a tool window with it, one without it, and
 *     a dialog made with DS_CONTEXTHELP: the styles each keeps, and along
 *     its caption which button WM_NCHITTEST finds where (seg lines, counted
 *     from the window's right edge), and the caption's right end in pixels;
 *   - room: a long title beside the "?", beside the close box alone, beside
 *     the minimize and maximize boxes and in a tool window: the narrowest
 *     window that still shows the whole title (found by halving, the title's
 *     pixels compared each time), and where the cut title ends one pixel
 *     narrower;
 *   - qpress: a press on the dialog's "?" (its pushed look), let go there,
 *     then a click on its push button: SC_CONTEXTHELP, the cursor and the
 *     capture meanwhile, and the WM_HELP the button and the dialog get, with
 *     its HELPINFO;
 *   - qcmd: WM_SYSCOMMAND(SC_CONTEXTHELP) sent by the program, then Escape;
 *   - qedit: the help mode again, then a click on the edit control.
 * The help mode is a loop inside the button's press, so each step after the
 * press is taken by a timer, which the loop dispatches; PROBEIN's watchdog
 * presses Escape should a loop never end.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q100H_ID "Q100HELP"
#define Q100H_CLASS "W95T_Q100H"
#define Q100H_TITLE "Title room for the help button"
#define Q100H_TIMER 0xA1
#define Q100H_TICK_MS 250
#define Q100H_WIDE 400
#define Q100H_BUTTON_ID 301
#define Q100H_EDIT_ID 302

/* The 1994 headers predate these. */
#ifndef WS_EX_CONTEXTHELP
#define WS_EX_CONTEXTHELP 0x00000400L
#endif
#ifndef DS_CONTEXTHELP
#define DS_CONTEXTHELP 0x2000L
#endif
#ifndef DS_SETFONT
#define DS_SETFONT 0x40L
#endif
#ifndef WS_EX_DLGMODALFRAME
#define WS_EX_DLGMODALFRAME 0x00000001L
#endif
#ifndef SC_CONTEXTHELP
#define SC_CONTEXTHELP 0xF180
#endif
#ifndef WM_HELP
#define WM_HELP 0x0053
#endif
#ifndef HTHELP
#define HTHELP 21
#endif
#ifndef RDW_FRAME
#define RDW_FRAME 0x0400
#endif
#define Q100H_IDC_HELP 32651

typedef struct Q100HHelpInfo
{
    UINT cbSize;
    int iContextType;
    int iCtrlId;
    HANDLE hItemHandle;
    DWORD dwContextId;
    POINT MousePos;
} Q100HHelpInfo;

typedef struct Q100HWindow
{
    const char *name;
    DWORD ex_style;
    DWORD style;
    int room;
} Q100HWindow;

static const Q100HWindow q100h_windows[] = {
    {"hq", WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP, WS_POPUP | WS_CAPTION | WS_SYSMENU, 1},
    {"hmm", WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP,
     WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX, 1},
    {"hmn", WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP,
     WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 0},
    {"hns", WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP, WS_POPUP | WS_CAPTION, 0},
    {"hov", WS_EX_CONTEXTHELP, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 0},
    {"htw", WS_EX_TOOLWINDOW | WS_EX_CONTEXTHELP, WS_POPUP | WS_CAPTION | WS_SYSMENU, 1},
    {"hnq", WS_EX_DLGMODALFRAME, WS_POPUP | WS_CAPTION | WS_SYSMENU, 1},
};

#define Q100H_WINDOWS (sizeof(q100h_windows) / sizeof(q100h_windows[0]))

static HINSTANCE q100h_instance;
static HWND q100h_main;
static int q100h_tracing;
static DWORD q100h_template[128];
static WORD *q100h_at;
static HWND q100h_dialog;
static WNDPROC q100h_dialog_original;
static WNDPROC q100h_button_original;
static WNDPROC q100h_edit_original;
static HCURSOR q100h_help_cursor;
static HCURSOR q100h_arrow;

/* The steps the timer takes inside the help mode. */
static int q100h_script;
static DWORD q100h_step;
static int q100h_in_tick;
static int q100h_done;

/* The caption band, captured whole. */
static DWORD *q100h_bits;
static HBITMAP q100h_section;
static HDC q100h_memory;
#define Q100H_BAND_W 420
#define Q100H_BAND_H 24

/* ---- helpers ------------------------------------------------------------------------- */

static void q100h_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q100h_dialog == NULL || !IsDialogMessageA(q100h_dialog, &message)) {
                TranslateMessage(&message);
                probe_ms_dispatch(&message);
            }
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

static LRESULT q100h_hit(HWND window, long x, long y)
{
    return probe_ask(window, WM_NCHITTEST, 0, MAKELPARAM((WORD) x, (WORD) y));
}

static void q100h_help_line(const char *where, LPARAM lparam);

static LRESULT CALLBACK q100h_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    if (q100h_tracing && probe_quiet == 0 && message != WM_TIMER) {
        if (message == WM_HELP) {
            probe_trace(kind, window, message, wparam, lparam != 0 ? 1 : 0);
            q100h_help_line("m", lparam);
        } else {
            probe_trace_x(kind, window, message, wparam, lparam);
        }
    }
    if (message == WM_CLOSE) {
        probe_ms_leave();
        return 0;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static const char *q100h_cursor_name(HCURSOR cursor)
{
    if (cursor == NULL) {
        return "null";
    }
    if (cursor == q100h_help_cursor) {
        return "help";
    }
    if (cursor == q100h_arrow) {
        return "arrow";
    }
    return "other";
}

/* WM_HELP's HELPINFO, on a line of its own after the message. */
static void q100h_help_line(const char *where, LPARAM lparam)
{
    const Q100HHelpInfo *info = (const Q100HHelpInfo *) lparam;

    probe_start("hi");
    probe_str("at", where);
    if (info == NULL) {
        probe_str("info", "null");
        probe_end();
        return;
    }
    probe_u32("cb", info->cbSize);
    probe_s32("type", (long) info->iContextType);
    probe_s32("id", (long) info->iCtrlId);
    probe_window("item", (HWND) info->hItemHandle);
    probe_hex("ctx", info->dwContextId);
    probe_point("pt", info->MousePos.x, info->MousePos.y);
    probe_end();
}

/* The dialog and its two controls, each traced, WM_HELP's structure decoded. */
static LRESULT q100h_traced(WNDPROC original, const char *where, HWND window, UINT message,
                            WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q100h_tracing && probe_quiet == 0 && message != WM_TIMER;
    LRESULT result;

    if (traced) {
        if (message == WM_HELP) {
            probe_trace(kind, window, message, wparam, lparam != 0 ? 1 : 0);
            q100h_help_line(where, lparam);
        } else {
            probe_trace_x(kind, window, message, wparam, lparam);
        }
    }
    result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q100h_dialog_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100h_traced(q100h_dialog_original, "dh", window, message, wparam, lparam);
}

static LRESULT CALLBACK q100h_button_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100h_traced(q100h_button_original, "db", window, message, wparam, lparam);
}

static LRESULT CALLBACK q100h_edit_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100h_traced(q100h_edit_original, "de", window, message, wparam, lparam);
}

static BOOL CALLBACK q100h_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG ? TRUE : FALSE;
}

static void q100h_word(WORD value)
{
    *q100h_at++ = value;
}

static void q100h_dword(DWORD value)
{
    q100h_word(LOWORD(value));
    q100h_word(HIWORD(value));
}

static void q100h_wide(const char *text)
{
    while (*text != '\0') {
        q100h_word((WORD) (BYTE) *text);
        text++;
    }
    q100h_word(0);
}

static void q100h_align(void)
{
    if (((DWORD) q100h_at & 2) != 0) {
        q100h_word(0);
    }
}

static void q100h_item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD atom,
                       const char *text)
{
    q100h_align();
    q100h_dword(style);
    q100h_dword(0);
    q100h_word((WORD) x);
    q100h_word((WORD) y);
    q100h_word((WORD) cx);
    q100h_word((WORD) cy);
    q100h_word(id);
    q100h_word(0xFFFF);
    q100h_word(atom);
    q100h_wide(text);
    q100h_word(0);
}

/* A dialog with DS_CONTEXTHELP, a push button and an edit, in MS Sans Serif 8. */
static LPCDLGTEMPLATE q100h_dialog_template(void)
{
    probe_zero(q100h_template, sizeof(q100h_template));
    q100h_at = (WORD *) q100h_template;
    q100h_dword(DS_CONTEXTHELP | DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    q100h_dword(0);
    q100h_word(2);
    q100h_word(60);
    q100h_word(150);
    q100h_word(150);
    q100h_word(70);
    q100h_word(0);
    q100h_word(0);
    q100h_wide("Q100 help");
    q100h_word(8);
    q100h_wide("MS Sans Serif");
    q100h_item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 10, 10, 60, 14, Q100H_BUTTON_ID,
               0x0080, "Push");
    q100h_item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 10, 32, 80, 12,
               Q100H_EDIT_ID, 0x0081, "");
    return (LPCDLGTEMPLATE) q100h_template;
}

/* ---- the caption's buttons ------------------------------------------------------------- */

/* The caption's rows: the run of HTCAPTION down the window's middle. */
static int q100h_caption_rows(HWND window, long *top, long *bottom)
{
    RECT rect;
    long x;
    long y;

    GetWindowRect(window, &rect);
    x = (rect.left + rect.right) / 2;
    for (y = rect.top; y < rect.top + 40; y++) {
        if (q100h_hit(window, x, y) == HTCAPTION) {
            break;
        }
    }
    if (y >= rect.top + 40) {
        return 0;
    }
    *top = y;
    while (y < rect.top + 40 && q100h_hit(window, x, y) == HTCAPTION) {
        y++;
    }
    *bottom = y;
    return 1;
}

/* WM_NCHITTEST across the caption's middle row, from the right edge in, as runs. */
static long q100h_segments(const char *name, HWND window)
{
    RECT rect;
    long top;
    long bottom;
    long y;
    long x;
    long start;
    LRESULT hit;
    LRESULT run_hit;
    long buttons_left = -1;
    DWORD count = 0;

    if (!q100h_caption_rows(window, &top, &bottom)) {
        probe_start("seg");
        probe_str("w", name);
        probe_str("cap", "none");
        probe_end();
        return -1;
    }
    GetWindowRect(window, &rect);
    y = (top + bottom) / 2;
    probe_start("rows");
    probe_str("w", name);
    probe_u32("top", (DWORD) (top - rect.top));
    probe_u32("bottom", (DWORD) (bottom - rect.top));
    probe_u32("w0", (DWORD) (rect.right - rect.left));
    probe_end();
    x = rect.right - 1;
    run_hit = q100h_hit(window, x, y);
    start = x;
    while (x >= rect.right - 100 && count < 10) {
        x--;
        hit = x >= rect.right - 100 ? q100h_hit(window, x, y) : -99;
        if (hit != run_hit) {
            probe_start("seg");
            probe_str("w", name);
            probe_u32("a", (DWORD) (rect.right - 1 - start));
            probe_u32("b", (DWORD) (rect.right - 1 - (x + 1)));
            probe_s32("hit", (long) run_hit);
            probe_end();
            if (run_hit == HTCAPTION && buttons_left < 0) {
                buttons_left = start + 1;
            }
            run_hit = hit;
            start = x;
            count++;
            if (hit == -99) {
                break;
            }
        }
    }
    return buttons_left;
}

/* ---- the title's room ---------------------------------------------------------------------- */

static int q100h_band_ready(void)
{
    BITMAPINFO info;
    void *bits = NULL;

    if (q100h_memory != NULL) {
        return 1;
    }
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = Q100H_BAND_W;
    info.bmiHeader.biHeight = -Q100H_BAND_H;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    q100h_memory = CreateCompatibleDC(NULL);
    q100h_section = CreateDIBSection(q100h_memory, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (q100h_memory == NULL || q100h_section == NULL || bits == NULL) {
        return 0;
    }
    SelectObject(q100h_memory, q100h_section);
    q100h_bits = (DWORD *) bits;
    return 1;
}

typedef struct Q100HInk
{
    long left;
    long right;
    DWORD count;
    DWORD crc;
} Q100HInk;

/*
 * The title's pixels between the caption's left end and @p limit (a window
 * x), against the caption's own colour taken just left of the buttons.
 */
static int q100h_title_ink(HWND window, long top, long bottom, long limit, Q100HInk *ink)
{
    RECT rect;
    HDC dc;
    long width;
    long height = bottom - top;
    long x;
    long y;
    DWORD background;
    DWORD pixel;
    DWORD at[2];

    probe_zero(ink, sizeof(*ink));
    ink->left = -1;
    ink->right = -1;
    if (!q100h_band_ready() || height <= 0 || height > Q100H_BAND_H) {
        return 0;
    }
    GetWindowRect(window, &rect);
    width = limit;
    if (width > Q100H_BAND_W) {
        width = Q100H_BAND_W;
    }
    dc = GetWindowDC(window);
    BitBlt(q100h_memory, 0, 0, width, height, dc, 0, top - rect.top, SRCCOPY);
    ReleaseDC(window, dc);
    GdiFlush();
    background = q100h_bits[(height / 2) * Q100H_BAND_W + (width - 2)] & 0x00FFFFFFUL;
    for (y = 1; y < height - 1; y++) {
        for (x = 4; x < width - 1; x++) {
            pixel = q100h_bits[y * Q100H_BAND_W + x] & 0x00FFFFFFUL;
            if (pixel == background) {
                continue;
            }
            if (ink->left < 0 || x < ink->left) {
                ink->left = x;
            }
            if (x > ink->right) {
                ink->right = x;
            }
            ink->count++;
            at[0] = (DWORD) x;
            at[1] = (DWORD) y;
            ink->crc = probe_crc32(ink->crc, at, sizeof(at));
        }
    }
    return 1;
}

static void q100h_set_width(HWND window, long width)
{
    SetWindowPos(window, NULL, 0, 0, width, 90, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(window, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
}

/* The buttons' left end at a given width, a window x: where the caption stops being caption. */
static long q100h_limit(HWND window, long top, long bottom)
{
    RECT rect;
    long x;
    long y = (top + bottom) / 2;

    GetWindowRect(window, &rect);
    for (x = rect.right - 2; x > rect.left + 4; x--) {
        if (q100h_hit(window, x, y) == HTCAPTION) {
            return x - rect.left - 2;
        }
    }
    return rect.right - rect.left - 4;
}

static void q100h_room(const char *name, HWND window)
{
    long top;
    long bottom;
    Q100HInk full;
    Q100HInk now;
    long low;
    long high;
    long middle;
    DWORD steps = 0;

    q100h_set_width(window, Q100H_WIDE);
    q100h_pump(50);
    if (!q100h_caption_rows(window, &top, &bottom) ||
        !q100h_title_ink(window, top, bottom, q100h_limit(window, top, bottom), &full) ||
        full.right < 0) {
        probe_start("room");
        probe_str("w", name);
        probe_str("ink", "none");
        probe_end();
        return;
    }
    low = full.right + 2;
    high = Q100H_WIDE;
    while (low < high && steps < 16) {
        middle = (low + high) / 2;
        q100h_set_width(window, middle);
        q100h_title_ink(window, top, bottom, q100h_limit(window, top, bottom), &now);
        if (now.crc == full.crc && now.count == full.count) {
            high = middle;
        } else {
            low = middle + 1;
        }
        steps++;
    }
    probe_start("room");
    probe_str("w", name);
    probe_s32("tl", full.left);
    probe_s32("tr", full.right);
    probe_u32("n", full.count);
    probe_s32("wmin", low);
    probe_u32("steps", steps);
    probe_end();
    q100h_set_width(window, low);
    probe_start("roomb");
    probe_str("w", name);
    probe_s32("lim", q100h_limit(window, top, bottom));
    probe_end();
    q100h_set_width(window, low - 1);
    q100h_title_ink(window, top, bottom, q100h_limit(window, top, bottom), &now);
    probe_start("cut");
    probe_str("w", name);
    probe_s32("width", low - 1);
    probe_s32("l", now.left);
    probe_s32("r", now.right);
    probe_u32("n", now.count);
    probe_s32("lim", q100h_limit(window, top, bottom));
    probe_end();
}

/* ---- the help mode ------------------------------------------------------------------------- */

static int q100h_button_center(HWND window, UINT hit, long *x, long *y)
{
    RECT rect;
    long top;
    long bottom;
    long at;
    long from = -1;
    long to = -1;

    if (!q100h_caption_rows(window, &top, &bottom)) {
        return 0;
    }
    GetWindowRect(window, &rect);
    *y = (top + bottom) / 2;
    for (at = rect.right - 1; at > rect.right - 100; at--) {
        if ((UINT) q100h_hit(window, at, *y) == hit) {
            if (to < 0) {
                to = at;
            }
            from = at;
        } else if (to >= 0) {
            break;
        }
    }
    if (to < 0) {
        return 0;
    }
    *x = (from + to) / 2;
    return 1;
}

static void q100h_state_line(const char *what)
{
    HCURSOR cursor = GetCursor();
    HWND capture = GetCapture();
    HWND focus = GetFocus();
    POINT point;

    GetCursorPos(&point);
    probe_start("hm");
    probe_str("c", what);
    probe_str("cur", q100h_cursor_name(cursor));
    probe_window("cap", capture);
    probe_window("foc", focus);
    probe_point("pt", point.x, point.y);
    probe_end();
}

static void q100h_click_control(int id)
{
    RECT rect;
    HWND control = GetDlgItem(q100h_dialog, id);

    if (control == NULL) {
        return;
    }
    GetWindowRect(control, &rect);
    probe_in_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
}

static void q100h_px_help(const char *name)
{
    long x;
    long y;

    if (q100h_button_center(q100h_dialog, HTHELP, &x, &y)) {
        probe_px_screen(name, x - 9, y - 8, 18, 16);
    }
}

/*
 * One step a tick, inside the help mode when there is one:
 *   1 (qpress): the pushed "?", let go; the state; a click on the button; the state;
 *   2 (qcmd): the state; Escape; the state;
 *   3 (qedit): the state; a click on the edit; the state.
 */
static int CALLBACK q100h_tick(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q100h_in_tick || q100h_done) {
        return 0;
    }
    q100h_in_tick = 1;
    q100h_step++;
    if (q100h_script == 1) {
        if (q100h_step == 1) {
            q100h_px_help("HQP");
            probe_in_release();
        } else if (q100h_step == 2) {
            q100h_state_line("mode");
            q100h_click_control(Q100H_BUTTON_ID);
        } else if (q100h_step >= 3) {
            q100h_state_line("after");
            q100h_done = 1;
        }
    } else if (q100h_script == 2) {
        if (q100h_step == 1) {
            q100h_state_line("mode");
            probe_in_key(VK_ESCAPE);
        } else if (q100h_step >= 2) {
            q100h_state_line("after");
            q100h_done = 1;
        }
    } else {
        if (q100h_step == 1) {
            q100h_state_line("mode");
            q100h_click_control(Q100H_EDIT_ID);
        } else if (q100h_step >= 2) {
            q100h_state_line("after");
            q100h_done = 1;
        }
    }
    q100h_in_tick = 0;
    return 0;
}

static void q100h_script_start(int script)
{
    q100h_script = script;
    q100h_step = 0;
    q100h_done = 0;
    q100h_in_tick = 0;
    SetTimer(q100h_main, Q100H_TIMER, Q100H_TICK_MS, (TIMERPROC) q100h_tick);
    probe_in_watch(4000);
}

static void q100h_script_end(const char *what)
{
    DWORD start = GetTickCount();

    while (!q100h_done && GetTickCount() - start < 3000) {
        q100h_pump(50);
    }
    probe_in_watch_off();
    KillTimer(q100h_main, Q100H_TIMER);
    q100h_pump(150);
    probe_start("hmend");
    probe_str("c", what);
    probe_u32("done", (DWORD) q100h_done);
    probe_u32("steps", q100h_step);
    probe_u32("wd", probe_in_watch_fired());
    probe_end();
}

static void q100h_help_mode(void)
{
    long x;
    long y;
    HWND button;
    HWND edit;

    q100h_dialog = CreateDialogIndirectParamA(q100h_instance, q100h_dialog_template(), q100h_main,
                                              (DLGPROC) q100h_dialog_proc, 0);
    probe_start("dlg");
    probe_set("h", q100h_dialog);
    probe_end();
    if (q100h_dialog == NULL) {
        return;
    }
    probe_name_window(q100h_dialog, "dh");
    button = GetDlgItem(q100h_dialog, Q100H_BUTTON_ID);
    edit = GetDlgItem(q100h_dialog, Q100H_EDIT_ID);
    probe_name_window(button, "db");
    probe_name_window(edit, "de");
    q100h_dialog_original =
        (WNDPROC) SetWindowLongA(q100h_dialog, GWL_WNDPROC, (LONG) q100h_dialog_sub);
    q100h_button_original = (WNDPROC) SetWindowLongA(button, GWL_WNDPROC, (LONG) q100h_button_sub);
    q100h_edit_original = (WNDPROC) SetWindowLongA(edit, GWL_WNDPROC, (LONG) q100h_edit_sub);
    ShowWindow(q100h_dialog, SW_SHOW);
    SetForegroundWindow(q100h_dialog);
    q100h_pump(200);
    probe_start("hs");
    probe_str("w", "dh");
    probe_hex("st", (DWORD) GetWindowLongA(q100h_dialog, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q100h_dialog, GWL_EXSTYLE));
    probe_end();
    q100h_segments("dh", q100h_dialog);
    q100h_px_help("HQR");

    probe_phase("qpress");
    q100h_tracing = 1;
    probe_trace_mouse(1);
    if (q100h_button_center(q100h_dialog, HTHELP, &x, &y)) {
        q100h_script_start(1);
        probe_in_press(x, y, 1500);
        q100h_script_end("qpress");
    } else {
        probe_start("hm");
        probe_str("c", "nohelp");
        probe_end();
    }

    probe_phase("qcmd");
    SetForegroundWindow(q100h_dialog);
    q100h_pump(100);
    q100h_script_start(2);
    SendMessageA(q100h_dialog, WM_SYSCOMMAND, SC_CONTEXTHELP, 0);
    q100h_script_end("qcmd");

    probe_phase("qedit");
    SetForegroundWindow(q100h_dialog);
    q100h_pump(100);
    q100h_script_start(3);
    SendMessageA(q100h_dialog, WM_SYSCOMMAND, SC_CONTEXTHELP, 0);
    q100h_script_end("qedit");
    probe_trace_mouse(0);
    q100h_tracing = 0;
    probe_in_park();
    q100h_pump(100);
    SetWindowLongA(edit, GWL_WNDPROC, (LONG) q100h_edit_original);
    SetWindowLongA(button, GWL_WNDPROC, (LONG) q100h_button_original);
    SetWindowLongA(q100h_dialog, GWL_WNDPROC, (LONG) q100h_dialog_original);
    DestroyWindow(q100h_dialog);
    q100h_dialog = NULL;
    q100h_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------ */

static void q100h_run(void)
{
    DWORD index;
    HWND windows[Q100H_WINDOWS];
    long top;
    long bottom;
    RECT rect;
    char shot[8];

    probe_phase("buttons");
    for (index = 0; index < Q100H_WINDOWS; index++) {
        windows[index] = CreateWindowExA(q100h_windows[index].ex_style, Q100H_CLASS, Q100H_TITLE,
                                         q100h_windows[index].style, 120, 120, 300, 90, NULL, NULL,
                                         q100h_instance, NULL);
        probe_start("hs");
        probe_str("w", q100h_windows[index].name);
        probe_set("h", windows[index]);
        if (windows[index] != NULL) {
            probe_hex("st", (DWORD) GetWindowLongA(windows[index], GWL_STYLE));
            probe_hex("ex", (DWORD) GetWindowLongA(windows[index], GWL_EXSTYLE));
        }
        probe_end();
        if (windows[index] == NULL) {
            continue;
        }
        ShowWindow(windows[index], SW_SHOW);
        SetForegroundWindow(windows[index]);
        q100h_pump(120);
        q100h_segments(q100h_windows[index].name, windows[index]);
        if (q100h_caption_rows(windows[index], &top, &bottom)) {
            GetWindowRect(windows[index], &rect);
            shot[0] = 'H';
            shot[1] = 'B';
            shot[2] = (char) ('0' + index);
            shot[3] = '\0';
            probe_px_screen(shot, rect.right - 70, top, 68, bottom - top);
        }
        ShowWindow(windows[index], SW_HIDE);
        q100h_pump(50);
    }

    probe_phase("room");
    for (index = 0; index < Q100H_WINDOWS; index++) {
        if (windows[index] == NULL || !q100h_windows[index].room) {
            continue;
        }
        ShowWindow(windows[index], SW_SHOW);
        SetForegroundWindow(windows[index]);
        q100h_pump(120);
        q100h_room(q100h_windows[index].name, windows[index]);
        ShowWindow(windows[index], SW_HIDE);
        q100h_pump(50);
    }
    for (index = 0; index < Q100H_WINDOWS; index++) {
        if (windows[index] != NULL) {
            DestroyWindow(windows[index]);
        }
    }
    q100h_pump(100);

    probe_phase("help");
    q100h_help_mode();
}

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    q100h_instance = GetModuleHandleA(NULL);
    probe_begin(Q100H_ID);
    probe_in_init(Q100H_ID);
    probe_env("start");
    q100h_help_cursor = LoadCursorA(NULL, MAKEINTRESOURCE(Q100H_IDC_HELP));
    q100h_arrow = LoadCursorA(NULL, IDC_ARROW);
    probe_start("cursors");
    probe_set("help", q100h_help_cursor);
    probe_end();
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100h_proc;
    wc.hInstance = q100h_instance;
    wc.hCursor = q100h_arrow;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100H_CLASS;
    RegisterClassA(&wc);
    q100h_main = CreateWindowExA(0, Q100H_CLASS, "Q100 help main", WS_OVERLAPPEDWINDOW, 20, 20, 200,
                                 90, NULL, NULL, q100h_instance, NULL);
    probe_check(q100h_main != NULL, "main window");
    if (q100h_main != NULL) {
        probe_name_window(q100h_main, "m");
        ShowWindow(q100h_main, SW_SHOW);
        q100h_pump(100);
        q100h_run();
        DestroyWindow(q100h_main);
        q100h_pump(100);
    }
    if (q100h_section != NULL) {
        DeleteObject(q100h_section);
    }
    if (q100h_memory != NULL) {
        DeleteDC(q100h_memory);
    }
    probe_env("end");
    probe_finish();
}
