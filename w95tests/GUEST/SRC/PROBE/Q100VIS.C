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
 * Visibility set by hand, saved bits, the desktop's lock and others' DCs.
 * Four entries share this program, each with its own trace; every case works
 * on the window p (white) or on windows of its own, and its messages are
 * traced with WM_NCPAINT's region ("ncr": its kind, its box from the window's
 * corner and its rectangles), each WM_ERASEBKGND's DC ("eb": the window
 * WindowFromDC names, the clip box) and each paint ("ps": rcPaint, fErase,
 * the clip box); "upd" lines say what a window owes (GetUpdateRect, and
 * GetUpdateRgn's kind) and "px" lines what the screen shows.
 *
 *   Q100VIS (/style):
 *     - the silent show's reach (ADR-243 has it only for a child giving
 *       itself WS_VISIBLE while it is made): SetWindowLongA adding WS_VISIBLE
 *       to a hidden child (slc) and to a hidden popup (slt), and taking it
 *       from a shown child (slr) and a shown popup (str), each then shown or
 *       hidden by ShowWindow; a popup that sets WS_VISIBLE in its own
 *       WM_CREATE, made without it (spc) and with it (spv);
 *     - Q49CCB's tbmake and resize, without COMCTL32: a child that gives
 *       itself WS_VISIBLE in WM_NCCREATE, made at 100x30 as CreateToolbarEx
 *       makes its toolbar, then sized at once as TB_AUTOSIZE sizes it (tbm),
 *       and an ordinary child made and sized so (tbn); p then made smaller,
 *       its WM_SIZE sizing the child to its width (rsz). Does p get a paint?
 *     - a child made 0 by 0 and then sized, in p (emp), in p clipping its
 *       children (emc), and made hidden, shown empty and then sized (emh):
 *       is p repaired under it, and how is its first frame sent?
 *     - WM_SETREDRAW(TRUE): on a shown child with nothing changed (rd1), after
 *       WM_SETREDRAW(FALSE) (rd2), on a child never shown (rd3), on a shown
 *       popup with nothing changed (rd4); each then a part of it invalidated
 *       and painted: WM_NCPAINT 1, a region, or nothing?
 *
 *   Q100VSAV (/savebits): CS_SAVEBITS popups s1 and s2 over p, shown by
 *   SetWindowPos without the activation as COMCTL32 shows its tooltips and
 *   hidden by ShowWindow; p paints ten-pixel bands whose colours change with
 *   every paint it gets, so that the pixels tell bits put back from a paint.
 *   Both up, s1 hidden first (two) or s2 first (rev); p drawing through GetDC
 *   under s1 (gdc); p scrolled by ScrollWindow under s1, its bands following
 *   the scroll (scr); a popup a laid over s1 when s1 goes (abv); p drawing
 *   under a combo box's dropped list (drp). After each hide: what p owes,
 *   p's pixels under the popup ("spx"), then the paints.
 *
 *   Q100VLCK (/lock): LockWindowUpdate(GetDesktopWindow()) with four popups of
 *   this program (l1 holding a child c1, l2, l3 between them, l4 apart): l1 and
 *   l2 drawn on through GetDC (refused), l3 and a spot of bare desktop drawn
 *   on through the desktop's DCX_LOCKWINDOWUPDATE DC, l4 invalidated; at the
 *   unlock, what each window owes, then the paints and the pixels: who is
 *   owed what? Then GetDC, GetWindowDC and GetDCEx (DCX_CACHE, and with
 *   DCX_WINDOW) on another thread's window, the desktop and Program Manager's
 *   window ("odc": a DC or none, its clip box); and GetDCEx's update flags
 *   on p with a part of it owed ("dcx": DCX_INTERSECTUPDATE with and without
 *   DCX_VALIDATE, DCX_EXCLUDEUPDATE, DCX_VALIDATE alone; the clip box,
 *   PtVisible inside and outside the part, and what p owes after).
 *
 *   Q100TBAR (/tbar): COMCTL32's own toolbar made as Q49CCB's tbmake made it,
 *   with what p owes after CreateToolbarEx, after TB_AUTOSIZE and after the
 *   toolbar's UpdateWindow, the paints that follow, and whose DC p's
 *   WM_ERASEBKGND carries; then p made 500x420 (Q49CCB's resize).
 *
 * They answer window.c:5412 (the silent show outside a window's making and
 * for a top-level window), window.c:1228 (an empty child's parent), the
 * WM_SETREDRAW(TRUE) points of comctl32-complex and of run 11's B2,
 * paint.c:728 (saved bits: drawing outside a paint, a dropped list),
 * paint.c:205 (the desktop's lock) and paint.c:2125 (GetDCEx's other flags,
 * others' windows), and Q49CCB's tbmake and resize, left out of its hold.
 * Nothing outside this probe's windows changes: the bare desktop drawn on
 * under the lock is covered by a window of this probe and uncovered again.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q100V_STYLE_ID "Q100VIS"
#define Q100V_SAVE_ID "Q100VSAV"
#define Q100V_LOCK_ID "Q100VLCK"
#define Q100V_TBAR_ID "Q100TBAR"
#define Q100V_SAVE_WORD "/savebits"
#define Q100V_LOCK_WORD "/lock"
#define Q100V_TBAR_WORD "/tbar"

#define Q100V_MAIN_CLASS "W95T_Q100VM"
#define Q100V_CHILD_CLASS "W95T_Q100VC"
#define Q100V_POPUP_CLASS "W95T_Q100VP"
#define Q100V_NCSET_CLASS "W95T_Q100VN"
#define Q100V_CRSET_CLASS "W95T_Q100VR"
#define Q100V_SAVE_CLASS "W95T_Q100VS"
#define Q100V_OVER_CLASS "W95T_Q100VO"
#define Q100V_LOCK_CLASS "W95T_Q100VL"
#define Q100V_PLAIN_CLASS "W95T_Q100VQ"

/* Past this a case is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q100V_LATE_MS 30000UL
#define Q100V_SETTLE_MS 150
#define Q100V_PUMP_MS 250
#define Q100V_PUMP_CAP 400
#define Q100V_WM_SYSTIMER 0x0118
#define Q100V_SENTINEL 0x1005EEEEUL
#define Q100V_BAND 10
#define Q100V_SCROLL 12
#define Q100V_BAR_H 28
#define Q100V_THREAD_MS 8000
#define Q100V_READY_MS 3000

/* Newer than the VC++ 2.0 headers, or COMCTL32's. */
#define Q100V_TB_AUTOSIZE (WM_USER + 33)
#define Q100V_TBSTYLE_TOOLTIPS 0x0100
#define Q100V_CCS_TOP 0x00000001L
#define Q100V_STD_CUT 0
#define Q100V_STD_COPY 1
#define Q100V_STD_PASTE 2
#define Q100V_STD_FILENEW 6
#define Q100V_STD_FILEOPEN 7
#define Q100V_STD_FIND 12
#define Q100V_STD_REPLACE 13
#define Q100V_STD_PRINT 14
#define Q100V_TBSTATE_CHECKED 0x01
#define Q100V_TBSTATE_ENABLED 0x04
#define Q100V_TBSTATE_HIDDEN 0x08
#define Q100V_TBSTATE_INDETERMINATE 0x10
#define Q100V_TBSTYLE_BUTTON 0x00
#define Q100V_TBSTYLE_SEP 0x01
#define Q100V_TBSTYLE_CHECK 0x02
#define Q100V_TBSTYLE_CHECKGROUP 0x06
#define Q100V_TOOLBAR_ID 1001
#define Q100V_TOOLBAR_COUNT 10

#define Q100V_WHITE RGB(255, 255, 255)
#define Q100V_GREY RGB(192, 192, 192)
#define Q100V_CYAN RGB(0, 255, 255)
#define Q100V_MAGENTA RGB(255, 0, 255)
#define Q100V_TEAL RGB(0, 128, 128)
#define Q100V_RED RGB(255, 0, 0)
#define Q100V_YELLOW RGB(255, 255, 0)

/* What a window's procedure does beside tracing. */
#define Q100V_ROLE_PLAIN 0
#define Q100V_ROLE_MAIN 1
#define Q100V_ROLE_NCSET 2
#define Q100V_ROLE_CRSET 3
#define Q100V_ROLE_LOCK 4

/* COMCTL32 4.70's TBBUTTON, 20 bytes. */
typedef struct Q100VButton
{
    int iBitmap;
    int idCommand;
    BYTE fsState;
    BYTE fsStyle;
    BYTE bReserved[2];
    DWORD dwData;
    int iString;
} Q100VButton;

typedef HWND(WINAPI *Q100VWindowFromDC)(HDC dc);
typedef void(WINAPI *Q100VInitCommonControls)(void);
typedef HWND(WINAPI *Q100VCreateToolbarEx)(HWND parent, DWORD style, UINT id, int bitmaps,
                                           HINSTANCE instance, UINT bitmap,
                                           const Q100VButton *buttons, int count, int button_x,
                                           int button_y, int bitmap_x, int bitmap_y, UINT size);

/* Q49CCB's t1, button for button; not const: COMCTL32 never gets read-only memory. */
static Q100VButton q100v_buttons[Q100V_TOOLBAR_COUNT] = {
    {Q100V_STD_FILENEW, 100, Q100V_TBSTATE_ENABLED, Q100V_TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {Q100V_STD_FILEOPEN, 101, Q100V_TBSTATE_ENABLED, Q100V_TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {0, 0, 0, Q100V_TBSTYLE_SEP, {0, 0}, 0, -1},
    {Q100V_STD_CUT, 102, 0, Q100V_TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {Q100V_STD_COPY, 103, Q100V_TBSTATE_ENABLED, Q100V_TBSTYLE_CHECK, {0, 0}, 0, -1},
    {Q100V_STD_PASTE, 104, Q100V_TBSTATE_ENABLED | Q100V_TBSTATE_HIDDEN, Q100V_TBSTYLE_BUTTON,
     {0, 0}, 0, -1},
    {0, 0, 0, Q100V_TBSTYLE_SEP, {0, 0}, 0, -1},
    {Q100V_STD_FIND, 105, Q100V_TBSTATE_ENABLED, Q100V_TBSTYLE_CHECKGROUP, {0, 0}, 0, -1},
    {Q100V_STD_REPLACE, 106, Q100V_TBSTATE_ENABLED | Q100V_TBSTATE_CHECKED,
     Q100V_TBSTYLE_CHECKGROUP, {0, 0}, 0, -1},
    {Q100V_STD_PRINT, 107, Q100V_TBSTATE_ENABLED | Q100V_TBSTATE_INDETERMINATE,
     Q100V_TBSTYLE_BUTTON, {0, 0}, 0, -1},
};

/* Points of the screen where the bare desktop may show, tried in turn. */
static const POINT q100v_desk_points[] = {
    {630, 12}, {630, 120}, {630, 230}, {470, 12}, {630, 440}, {320, 466},
};

static HINSTANCE q100v_instance;
static DWORD q100v_started;
static HWND q100v_p;
static const char *q100v_pending;
static HWND q100v_follow;
static int q100v_follow_toolbar;
static LONG q100v_self_old;
static int q100v_self_seen;
static int q100v_bands_on;
static DWORD q100v_generation;
static long q100v_scroll;
static HBRUSH q100v_band_brush[4];
static HBRUSH q100v_teal;
static HBRUSH q100v_red;
static HBRUSH q100v_yellow;
static WNDPROC q100v_toolbar_proc;
static Q100VWindowFromDC q100v_window_from_dc;
static BYTE q100v_data[1024];

/* The other thread's window (Q100VLCK). */
static HANDLE q100v_ready;
static HANDLE q100v_quit;
static volatile HWND q100v_other;

/* ---- lines ----------------------------------------------------------------------- */

static int q100v_late(const char *tag)
{
    if (GetTickCount() - q100v_started < Q100V_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

static void q100v_region_line(HWND window, HRGN region)
{
    RGNDATA *data = (RGNDATA *) q100v_data;
    RECT frame;
    RECT box;
    DWORD size;
    DWORD count = 0;
    int kind;

    probe_zero(&frame, sizeof(frame));
    probe_zero(&box, sizeof(box));
    GetWindowRect(window, &frame);
    kind = GetRgnBox(region, &box);
    size = GetRegionData(region, 0, NULL);
    if (size != 0 && size <= sizeof(q100v_data) && GetRegionData(region, size, data) != 0) {
        count = data->rdh.nCount;
    }
    box.left -= frame.left;
    box.right -= frame.left;
    box.top -= frame.top;
    box.bottom -= frame.top;
    probe_start("ncr");
    probe_window("w", window);
    probe_s32("t", kind);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_end();
}

static void q100v_erase_line(HWND window, HDC dc)
{
    HWND owner = NULL;
    RECT box;
    int kind;

    probe_zero(&box, sizeof(box));
    kind = GetClipBox(dc, &box);
    if (q100v_window_from_dc != NULL) {
        owner = q100v_window_from_dc(dc);
    }
    probe_start("eb");
    probe_window("w", window);
    if (q100v_window_from_dc != NULL) {
        probe_window("dcw", owner);
    } else {
        probe_str("dcw", "na");
    }
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
}

static void q100v_update_line(const char *tag, HWND window)
{
    RECT rect;
    HRGN region;
    BOOL answer;
    int kind = -1;

    if (window == NULL) {
        return;
    }
    probe_zero(&rect, sizeof(rect));
    answer = GetUpdateRect(window, &rect, FALSE);
    region = CreateRectRgn(0, 0, 0, 0);
    if (region != NULL) {
        kind = GetUpdateRgn(window, region, FALSE);
        DeleteObject(region);
    }
    probe_start("upd");
    probe_str("c", tag);
    probe_window("w", window);
    probe_u32("r", (DWORD) answer);
    probe_rect("rc", &rect);
    probe_s32("k", kind);
    probe_end();
}

/* A window's style, the WS_VISIBLE bit in it and IsWindowVisible. */
static void q100v_style_line(const char *tag, HWND window)
{
    LONG style = GetWindowLongA(window, GWL_STYLE);
    BOOL visible = IsWindowVisible(window);

    probe_start("vs");
    probe_str("c", tag);
    probe_window("w", window);
    probe_hex("st", (DWORD) style);
    probe_u32("ws", (DWORD) ((style & WS_VISIBLE) != 0));
    probe_u32("vis", (DWORD) visible);
    probe_end();
}

static void q100v_answer_line(const char *tag, const char *step, DWORD answer)
{
    probe_start("ans");
    probe_str("c", tag);
    probe_str("s", step);
    probe_hex("r", answer);
    probe_end();
}

static void q100v_state_line(const char *tag)
{
    HWND active = GetActiveWindow();
    HWND front = GetForegroundWindow();

    probe_start("st");
    probe_str("c", tag);
    probe_window("act", active);
    probe_window("fg", front);
    probe_end();
}

static COLORREF q100v_screen_pixel(long x, long y)
{
    HDC screen = GetDC(NULL);
    COLORREF colour = CLR_INVALID;

    if (screen != NULL) {
        colour = GetPixel(screen, x, y);
        ReleaseDC(NULL, screen);
    }
    return colour;
}

/* The screen at a point of @p window's client, hidden or not. */
static COLORREF q100v_client_pixel(HWND window, long x, long y)
{
    POINT point;

    if (window == NULL || !IsWindow(window)) {
        return CLR_INVALID;
    }
    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    return q100v_screen_pixel(point.x, point.y);
}

static void q100v_pixel_line(const char *tag, const char *step, HWND window, long x, long y)
{
    COLORREF colour = q100v_client_pixel(window, x, y);

    probe_start("px");
    probe_str("c", tag);
    probe_str("s", step);
    probe_window("w", window);
    probe_hex("v", colour);
    probe_end();
}

/* ---- the windows ------------------------------------------------------------------ */

/* Ten-pixel bands, their colours by the paint's parity, their rows following the scroll. */
static void q100v_paint_bands(HDC dc, const RECT *area)
{
    RECT band;
    long y = area->top;

    while (y < area->bottom) {
        long index = (y - q100v_scroll + 1000) / Q100V_BAND;
        long next = (index + 1) * Q100V_BAND - 1000 + q100v_scroll;

        band.left = area->left;
        band.right = area->right;
        band.top = y;
        band.bottom = next < area->bottom ? next : area->bottom;
        FillRect(dc, &band, q100v_band_brush[(q100v_generation & 1) * 2 + (index & 1)]);
        y = band.bottom;
    }
}

static LRESULT q100v_paint(HWND window, int role, int traced)
{
    PAINTSTRUCT paint;
    RECT box;
    HDC dc = BeginPaint(window, &paint);
    int kind = -1;

    probe_zero(&box, sizeof(box));
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
    }
    if (traced) {
        probe_start("ps");
        probe_window("w", window);
        probe_rect("rc", &paint.rcPaint);
        probe_u32("er", (DWORD) paint.fErase);
        probe_s32("ct", kind);
        probe_rect("cb", &box);
        probe_end();
        if (role == Q100V_ROLE_MAIN && q100v_bands_on) {
            probe_start("psg");
            probe_u32("gen", q100v_generation);
            probe_end();
        }
    }
    if (dc != NULL && role == Q100V_ROLE_MAIN && q100v_bands_on) {
        q100v_paint_bands(dc, &paint.rcPaint);
        q100v_generation++;
    } else if (dc != NULL && role == Q100V_ROLE_LOCK) {
        FillRect(dc, &paint.rcPaint, q100v_teal);
    }
    EndPaint(window, &paint);
    return 0;
}

/* p's WM_SIZE sizes the child following it, as Q49CCB's p sends TB_AUTOSIZE. */
static void q100v_follow_size(HWND window, LPARAM lparam)
{
    if (window != q100v_p || q100v_follow == NULL) {
        return;
    }
    if (q100v_follow_toolbar) {
        SendMessageA(q100v_follow, Q100V_TB_AUTOSIZE, 0, 0);
    } else {
        SetWindowPos(q100v_follow, NULL, 0, 0, (int) LOWORD(lparam), Q100V_BAR_H, SWP_NOZORDER);
    }
}

/* What every traced window's procedure starts with: its name, the line and its extras. */
static int q100v_enter(HWND window, UINT message, WPARAM wparam, LPARAM lparam, char *kind)
{
    int traced;

    if (q100v_pending != NULL && (message == WM_NCCREATE || message == WM_GETMINMAXINFO)) {
        probe_name_window(window, q100v_pending);
        q100v_pending = NULL;
    }
    *kind = probe_ms_enter();
    traced = probe_quiet == 0 && message != WM_TIMER && message != Q100V_WM_SYSTIMER;
    if (traced) {
        probe_trace_x(*kind, window, message, wparam, lparam);
        if (message == WM_NCPAINT && wparam > 1) {
            q100v_region_line(window, (HRGN) wparam);
        } else if (message == WM_ERASEBKGND && wparam != 0) {
            q100v_erase_line(window, (HDC) wparam);
        }
    }
    return traced;
}

static LRESULT q100v_traced(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int role)
{
    char kind;
    int traced = q100v_enter(window, message, wparam, lparam, &kind);
    LRESULT result;

    /* A control may give itself its style in WM_NCCREATE or in WM_CREATE. */
    if ((role == Q100V_ROLE_NCSET && message == WM_NCCREATE) ||
        (role == Q100V_ROLE_CRSET && message == WM_CREATE)) {
        q100v_self_old =
            SetWindowLongA(window, GWL_STYLE, GetWindowLongA(window, GWL_STYLE) | WS_VISIBLE);
        q100v_self_seen = 1;
    }
    if (message == WM_PAINT) {
        result = q100v_paint(window, role, traced);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
        if (role == Q100V_ROLE_MAIN && message == WM_SIZE) {
            q100v_follow_size(window, lparam);
        }
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q100v_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100v_traced(window, message, wparam, lparam, Q100V_ROLE_MAIN);
}

static LRESULT CALLBACK q100v_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100v_traced(window, message, wparam, lparam, Q100V_ROLE_PLAIN);
}

static LRESULT CALLBACK q100v_ncset_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100v_traced(window, message, wparam, lparam, Q100V_ROLE_NCSET);
}

static LRESULT CALLBACK q100v_crset_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100v_traced(window, message, wparam, lparam, Q100V_ROLE_CRSET);
}

static LRESULT CALLBACK q100v_lock_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return q100v_traced(window, message, wparam, lparam, Q100V_ROLE_LOCK);
}

/* Windows no line names: the other thread's and the cover over the bare desktop. */
static LRESULT CALLBACK q100v_quiet_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* COMCTL32's toolbar, subclassed once made, as Q49CCB's t1 was. */
static LRESULT CALLBACK q100v_toolbar_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind;
    int traced = q100v_enter(window, message, wparam, lparam, &kind);
    LRESULT result;

    if (q100v_toolbar_proc != NULL) {
        result = CallWindowProcA((FARPROC) q100v_toolbar_proc, window, message, wparam, lparam);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q100v_register(const char *name, WNDPROC proc, COLORREF colour, UINT style)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = style;
    wc.lpfnWndProc = proc;
    wc.hInstance = q100v_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(colour);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q100v_make(const char *name, DWORD style, HWND parent, long x, long y, long width,
                       long height, UINT id)
{
    return CreateWindowExA(0, name, "Q100", style, x, y, width, height, parent, (HMENU) id,
                           q100v_instance, NULL);
}

/* A popup of this probe's, owned by p, placed by p's client. */
static HWND q100v_popup(const char *name, DWORD style, long x, long y, long width, long height)
{
    POINT corner;

    corner.x = x;
    corner.y = y;
    ClientToScreen(q100v_p, &corner);
    return q100v_make(name, WS_POPUP | style, q100v_p, corner.x, corner.y, width, height, 0);
}

static void q100v_pump(DWORD ms, int traced)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    if (!traced) {
        probe_quiet++;
    }
    for (;;) {
        while (count < Q100V_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q100V_WM_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
    if (!traced) {
        probe_quiet--;
    }
}

/* A window of a case destroyed, p painted whole again and in front: nothing left over. */
static void q100v_drop(HWND *slot)
{
    probe_quiet++;
    if (*slot != NULL && IsWindow(*slot)) {
        DestroyWindow(*slot);
    }
    *slot = NULL;
    if (q100v_p != NULL) {
        RedrawWindow(q100v_p, NULL, NULL,
                     RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
}

/* Every name but p's forgotten, p validated and in front before a case. */
static void q100v_start_case(void)
{
    probe_forget_windows(1);
    probe_quiet++;
    SetForegroundWindow(q100v_p);
    q100v_pump(Q100V_SETTLE_MS, 0);
    ValidateRect(q100v_p, NULL);
    probe_quiet--;
}

static int q100v_made(HWND window, const char *tag)
{
    probe_start("made");
    probe_str("c", tag);
    probe_u32("ok", (DWORD) (window != NULL));
    probe_end();
    probe_check(window != NULL, tag);
    return window != NULL;
}

static void q100v_self_line(const char *tag)
{
    probe_start("self");
    probe_str("c", tag);
    probe_u32("seen", (DWORD) q100v_self_seen);
    probe_hex("old", (DWORD) q100v_self_old);
    probe_end();
    q100v_self_seen = 0;
    q100v_self_old = 0;
}

/* ---- Q100VIS: the silent show's reach ------------------------------------------------ */

/* slc: a hidden child given WS_VISIBLE by SetWindowLongA, then shown and hidden. */
static void q100v_hidden_child_set(void)
{
    HWND h;
    LONG old;
    BOOL answer;

    if (q100v_late("slc")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    h = q100v_make(Q100V_CHILD_CLASS, WS_CHILD | WS_BORDER, q100v_p, 20, 20, 120, 80, 1);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(h, "h");
    if (!q100v_made(h, "slc")) {
        return;
    }
    q100v_style_line("slc", h);

    probe_phase("slc");
    old = SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) | WS_VISIBLE);
    q100v_answer_line("slc", "set", (DWORD) old);
    q100v_style_line("slc", h);
    q100v_update_line("slc", h);
    q100v_update_line("slc", q100v_p);
    q100v_pixel_line("slc", "set", h, 60, 40);
    probe_phase("slcq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("slc", h);
    q100v_pixel_line("slc", "pump", h, 60, 40);

    probe_phase("slcs");
    answer = ShowWindow(h, SW_SHOW);
    q100v_answer_line("slc", "show", (DWORD) answer);
    q100v_style_line("slc", h);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("slc", "shown", h, 60, 40);

    probe_phase("slch");
    answer = ShowWindow(h, SW_HIDE);
    q100v_answer_line("slc", "hide", (DWORD) answer);
    q100v_update_line("slc", q100v_p);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("slc", "hidden", h, 60, 40);
    q100v_drop(&h);
}

/* slr: a shown child whose WS_VISIBLE SetWindowLongA takes away, then ShowWindow. */
static void q100v_shown_child_clear(void)
{
    HWND h;
    LONG old;
    BOOL answer;

    if (q100v_late("slr")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    h = q100v_make(Q100V_CHILD_CLASS, WS_CHILD | WS_BORDER | WS_VISIBLE, q100v_p, 20, 20, 120, 80,
                   1);
    if (h != NULL) {
        UpdateWindow(h);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(h, "h");
    if (!q100v_made(h, "slr")) {
        return;
    }
    q100v_style_line("slr", h);
    q100v_pixel_line("slr", "base", h, 60, 40);

    probe_phase("slr");
    old = SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) & ~WS_VISIBLE);
    q100v_answer_line("slr", "clear", (DWORD) old);
    q100v_style_line("slr", h);
    q100v_update_line("slr", q100v_p);
    q100v_pixel_line("slr", "clear", h, 60, 40);
    probe_phase("slrq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("slr", q100v_p);
    q100v_pixel_line("slr", "pump", h, 60, 40);

    probe_phase("slrs");
    answer = ShowWindow(h, SW_SHOW);
    q100v_answer_line("slr", "show", (DWORD) answer);
    q100v_style_line("slr", h);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("slr", "shown", h, 60, 40);
    q100v_drop(&h);
}

/* slt: a hidden popup given WS_VISIBLE by SetWindowLongA, then SW_SHOWNA and SW_HIDE. */
static void q100v_hidden_popup_set(void)
{
    HWND t;
    LONG old;
    BOOL answer;

    if (q100v_late("slt")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    t = q100v_popup(Q100V_POPUP_CLASS, WS_BORDER, 200, 130, 120, 80);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(t, "t");
    if (!q100v_made(t, "slt")) {
        return;
    }
    q100v_style_line("slt", t);

    probe_phase("slt");
    old = SetWindowLongA(t, GWL_STYLE, GetWindowLongA(t, GWL_STYLE) | WS_VISIBLE);
    q100v_answer_line("slt", "set", (DWORD) old);
    q100v_style_line("slt", t);
    q100v_state_line("slt");
    q100v_update_line("slt", t);
    q100v_update_line("slt", q100v_p);
    q100v_pixel_line("slt", "set", t, 60, 40);
    probe_phase("sltq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("slt", t);
    q100v_pixel_line("slt", "pump", t, 60, 40);

    probe_phase("slts");
    answer = ShowWindow(t, SW_SHOWNA);
    q100v_answer_line("slt", "showna", (DWORD) answer);
    q100v_style_line("slt", t);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("slt", "shown", t, 60, 40);

    probe_phase("slth");
    answer = ShowWindow(t, SW_HIDE);
    q100v_answer_line("slt", "hide", (DWORD) answer);
    q100v_update_line("slt", q100v_p);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("slt", "hidden", t, 60, 40);
    q100v_drop(&t);
}

/* str: a shown popup whose WS_VISIBLE SetWindowLongA takes away, then SW_SHOWNA. */
static void q100v_shown_popup_clear(void)
{
    HWND t;
    LONG old;
    BOOL answer;

    if (q100v_late("str")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    t = q100v_popup(Q100V_POPUP_CLASS, WS_BORDER, 200, 130, 120, 80);
    if (t != NULL) {
        ShowWindow(t, SW_SHOWNA);
        UpdateWindow(t);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(t, "t");
    if (!q100v_made(t, "str")) {
        return;
    }
    q100v_style_line("str", t);
    q100v_pixel_line("str", "base", t, 60, 40);

    probe_phase("str");
    old = SetWindowLongA(t, GWL_STYLE, GetWindowLongA(t, GWL_STYLE) & ~WS_VISIBLE);
    q100v_answer_line("str", "clear", (DWORD) old);
    q100v_style_line("str", t);
    q100v_state_line("str");
    q100v_update_line("str", q100v_p);
    q100v_pixel_line("str", "clear", t, 60, 40);
    probe_phase("strq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("str", q100v_p);
    q100v_pixel_line("str", "pump", t, 60, 40);

    probe_phase("strs");
    answer = ShowWindow(t, SW_SHOWNA);
    q100v_answer_line("str", "showna", (DWORD) answer);
    q100v_style_line("str", t);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_pixel_line("str", "shown", t, 60, 40);
    q100v_drop(&t);
}

/* spc, spv: a popup that gives itself WS_VISIBLE in WM_CREATE, made without it and with it. */
static void q100v_popup_sets_itself(const char *tag, const char *pumped, int visible)
{
    POINT corner;
    HWND s;

    if (q100v_late(tag)) {
        return;
    }
    q100v_start_case();
    corner.x = 200;
    corner.y = 130;
    ClientToScreen(q100v_p, &corner);
    q100v_self_seen = 0;

    probe_phase(tag);
    q100v_pending = "s";
    s = q100v_make(Q100V_CRSET_CLASS, WS_POPUP | WS_BORDER | (visible ? WS_VISIBLE : 0), NULL,
                   corner.x, corner.y, 120, 80, 0);
    q100v_pending = NULL;
    if (!q100v_made(s, tag)) {
        return;
    }
    q100v_self_line(tag);
    q100v_style_line(tag, s);
    q100v_state_line(tag);
    q100v_update_line(tag, s);
    q100v_update_line(tag, q100v_p);
    q100v_pixel_line(tag, "made", s, 60, 40);
    probe_phase(pumped);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line(tag, s);
    q100v_pixel_line(tag, "pump", s, 60, 40);
    q100v_state_line(tag);

    /* Hidden by ShowWindow, so that what lay under it is drawn again. */
    probe_quiet++;
    if ((GetWindowLongA(s, GWL_STYLE) & WS_VISIBLE) == 0) {
        SetWindowLongA(s, GWL_STYLE, GetWindowLongA(s, GWL_STYLE) | WS_VISIBLE);
    }
    ShowWindow(s, SW_HIDE);
    probe_quiet--;
    q100v_drop(&s);
}

/* ---- Q100VIS: Q49CCB's tbmake and resize without COMCTL32 -------------------------- */

/*
 * A child made at 100x30, as CreateToolbarEx makes its toolbar, giving itself
 * WS_VISIBLE in WM_NCCREATE or made visible as any child; then sized at once
 * to p's width as TB_AUTOSIZE sizes it, then painted by UpdateWindow.
 */
static void q100v_bar_made(const char *tag, int silent, int resize)
{
    static const char *const silent_names[4] = {"tbm", "tbmz", "tbmu", "tbmq"};
    static const char *const plain_names[4] = {"tbn", "tbnz", "tbnu", "tbnq"};
    const char *const *names = silent ? silent_names : plain_names;
    RECT client;
    HWND n;

    if (q100v_late(tag)) {
        return;
    }
    q100v_start_case();
    q100v_self_seen = 0;
    probe_zero(&client, sizeof(client));
    GetClientRect(q100v_p, &client);

    probe_phase(names[0]);
    q100v_pending = "n";
    n = q100v_make(silent ? Q100V_NCSET_CLASS : Q100V_CHILD_CLASS, WS_CHILD | WS_VISIBLE, q100v_p,
                   0, 0, 100, 30, Q100V_TOOLBAR_ID);
    q100v_pending = NULL;
    if (!q100v_made(n, tag)) {
        return;
    }
    q100v_self_line(tag);
    q100v_style_line(tag, n);
    q100v_update_line(tag, q100v_p);
    q100v_update_line(tag, n);

    probe_phase(names[1]);
    SetWindowPos(n, NULL, 0, 0, client.right - client.left, Q100V_BAR_H, SWP_NOZORDER);
    q100v_update_line(tag, q100v_p);
    q100v_update_line(tag, n);

    probe_phase(names[2]);
    UpdateWindow(n);
    q100v_update_line(tag, q100v_p);
    q100v_update_line(tag, n);

    probe_phase(names[3]);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line(tag, q100v_p);

    if (resize && !q100v_late("rsz")) {
        /* p made smaller, its WM_SIZE sizing n to its width: Q49CCB's resize. */
        q100v_follow = n;
        q100v_follow_toolbar = 0;
        probe_phase("rsz");
        SetWindowPos(q100v_p, NULL, 0, 0, 300, 260, SWP_NOMOVE | SWP_NOZORDER);
        q100v_update_line("rsz", q100v_p);
        q100v_update_line("rsz", n);
        probe_phase("rszq");
        q100v_pump(Q100V_PUMP_MS, 1);
        q100v_update_line("rsz", q100v_p);
        q100v_update_line("rsz", n);
        q100v_follow = NULL;
        probe_quiet++;
        SetWindowPos(q100v_p, NULL, 0, 0, 380, 300, SWP_NOMOVE | SWP_NOZORDER);
        probe_quiet--;
    }
    q100v_drop(&n);
}

/* ---- Q100VIS: a child with nothing to it -------------------------------------------- */

static void q100v_empty_child(const char *tag, int clip, int hidden)
{
    static const char *const made_names[4] = {"emp", "empz", "empu", "empq"};
    static const char *const clip_names[4] = {"emc", "emcz", "emcu", "emcq"};
    static const char *const hidden_names[4] = {"emh", "emhz", "emhu", "emhq"};
    const char *const *names = hidden ? hidden_names : clip ? clip_names : made_names;
    LONG style = GetWindowLongA(q100v_p, GWL_STYLE);
    HWND e;

    if (q100v_late(tag)) {
        return;
    }
    if (clip) {
        probe_quiet++;
        SetWindowLongA(q100v_p, GWL_STYLE, style | WS_CLIPCHILDREN);
        probe_quiet--;
    }
    q100v_start_case();

    probe_phase(names[0]);
    q100v_pending = "e";
    e = q100v_make(Q100V_CHILD_CLASS, WS_CHILD | WS_BORDER | (hidden ? 0 : WS_VISIBLE), q100v_p,
                   20, 20, 0, 0, 2);
    q100v_pending = NULL;
    if (e != NULL && hidden) {
        ShowWindow(e, SW_SHOW);
    }
    if (q100v_made(e, tag)) {
        q100v_style_line(tag, e);
        q100v_update_line(tag, q100v_p);
        q100v_update_line(tag, e);

        probe_phase(names[1]);
        SetWindowPos(e, NULL, 20, 20, 120, 60, SWP_NOZORDER | SWP_NOACTIVATE);
        q100v_update_line(tag, q100v_p);
        q100v_update_line(tag, e);

        probe_phase(names[2]);
        UpdateWindow(e);
        q100v_update_line(tag, q100v_p);
        q100v_update_line(tag, e);

        probe_phase(names[3]);
        q100v_pump(Q100V_PUMP_MS, 1);
        q100v_update_line(tag, q100v_p);
        q100v_drop(&e);
    }
    if (clip) {
        probe_quiet++;
        SetWindowLongA(q100v_p, GWL_STYLE, style);
        probe_quiet--;
    }
}

/* ---- Q100VIS: WM_SETREDRAW(TRUE) ---------------------------------------------------- */

#define Q100V_REDRAW_SHOWN 1
#define Q100V_REDRAW_OFF_ON 2
#define Q100V_REDRAW_HIDDEN 3
#define Q100V_REDRAW_POPUP 4

static void q100v_redraw(const char *const *names, int how)
{
    RECT part;
    HWND r;
    LRESULT answer;

    if (q100v_late(names[0])) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    if (how == Q100V_REDRAW_POPUP) {
        r = q100v_popup(Q100V_POPUP_CLASS, WS_BORDER, 200, 130, 120, 80);
        if (r != NULL) {
            ShowWindow(r, SW_SHOWNA);
        }
    } else {
        r = q100v_make(Q100V_CHILD_CLASS,
                       WS_CHILD | WS_BORDER | (how == Q100V_REDRAW_HIDDEN ? 0 : WS_VISIBLE),
                       q100v_p, 20, 120, 120, 80, 3);
    }
    if (r != NULL) {
        UpdateWindow(r);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(r, "r");
    if (!q100v_made(r, names[0])) {
        return;
    }
    q100v_style_line(names[0], r);
    q100v_update_line(names[0], r);

    if (how == Q100V_REDRAW_OFF_ON) {
        probe_phase(names[3]);
        answer = SendMessageA(r, WM_SETREDRAW, FALSE, 0);
        q100v_answer_line(names[0], "off", (DWORD) answer);
        q100v_style_line(names[0], r);
        q100v_update_line(names[0], r);
    }
    probe_phase(names[0]);
    answer = SendMessageA(r, WM_SETREDRAW, TRUE, 0);
    q100v_answer_line(names[0], "on", (DWORD) answer);
    q100v_style_line(names[0], r);
    q100v_update_line(names[0], r);
    q100v_update_line(names[0], q100v_p);
    q100v_pixel_line(names[0], "on", r, 60, 40);

    probe_phase(names[1]);
    part.left = 10;
    part.top = 10;
    part.right = 40;
    part.bottom = 30;
    InvalidateRect(r, &part, TRUE);
    q100v_update_line(names[0], r);
    UpdateWindow(r);
    q100v_update_line(names[0], r);

    probe_phase(names[2]);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line(names[0], r);
    q100v_pixel_line(names[0], "pump", r, 60, 40);
    q100v_pixel_line(names[0], "part", r, 20, 15);

    probe_quiet++;
    if ((GetWindowLongA(r, GWL_STYLE) & WS_VISIBLE) == 0) {
        SetWindowLongA(r, GWL_STYLE, GetWindowLongA(r, GWL_STYLE) | WS_VISIBLE);
    }
    ShowWindow(r, SW_HIDE);
    probe_quiet--;
    q100v_drop(&r);
}

static void q100v_style(void)
{
    static const char *const rd1[4] = {"rd1", "rd1u", "rd1q", "rd1f"};
    static const char *const rd2[4] = {"rd2", "rd2u", "rd2q", "rd2f"};
    static const char *const rd3[4] = {"rd3", "rd3u", "rd3q", "rd3f"};
    static const char *const rd4[4] = {"rd4", "rd4u", "rd4q", "rd4f"};

    q100v_hidden_child_set();
    q100v_shown_child_clear();
    q100v_hidden_popup_set();
    q100v_shown_popup_clear();
    q100v_popup_sets_itself("spc", "spcq", 0);
    q100v_popup_sets_itself("spv", "spvq", 1);
    q100v_bar_made("tbm", 1, 1);
    q100v_bar_made("tbn", 0, 0);
    q100v_empty_child("emp", 0, 0);
    q100v_empty_child("emc", 1, 0);
    q100v_empty_child("emh", 0, 1);
    q100v_redraw(rd1, Q100V_REDRAW_SHOWN);
    q100v_redraw(rd2, Q100V_REDRAW_OFF_ON);
    q100v_redraw(rd3, Q100V_REDRAW_HIDDEN);
    q100v_redraw(rd4, Q100V_REDRAW_POPUP);
}

/* ---- Q100VSAV: saved bits ----------------------------------------------------------- */

/* p's client under s1 (three band rows), under s2, and under where a overlaps s1. */
static void q100v_saved_pixels(const char *tag, const char *step)
{
    COLORREF one = q100v_client_pixel(q100v_p, 50, 61);
    COLORREF two = q100v_client_pixel(q100v_p, 50, 75);
    COLORREF three = q100v_client_pixel(q100v_p, 50, 104);
    COLORREF other = q100v_client_pixel(q100v_p, 230, 75);
    COLORREF over = q100v_client_pixel(q100v_p, 118, 100);

    probe_start("spx");
    probe_str("c", tag);
    probe_str("s", step);
    probe_hex("a", one);
    probe_hex("b", two);
    probe_hex("d", three);
    probe_hex("e", other);
    probe_hex("o", over);
    probe_end();
}

/* Shown on top without the activation, as COMCTL32 shows its tooltips. */
static void q100v_show_quiet(HWND window)
{
    if (window != NULL) {
        SetWindowPos(window, HWND_TOP, 0, 0, 0, 0,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
        UpdateWindow(window);
    }
}

/* A popup hidden: what p owes and shows at once, then the paints and the pixels after. */
static void q100v_saved_hide(const char *tag, const char *step, const char *pumped,
                             HWND window)
{
    BOOL answer;

    probe_phase(step);
    answer = ShowWindow(window, SW_HIDE);
    q100v_answer_line(tag, step, (DWORD) answer);
    q100v_update_line(tag, q100v_p);
    q100v_saved_pixels(tag, step);
    probe_phase(pumped);
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line(tag, q100v_p);
    q100v_saved_pixels(tag, pumped);
}

static HWND q100v_saver(long x)
{
    return q100v_popup(Q100V_SAVE_CLASS, WS_BORDER, x, 50, 100, 70);
}

static void q100v_saved_drop(HWND *one, HWND *two)
{
    q100v_drop(one);
    q100v_drop(two);
}

/* two, rev: both up, then hidden in the order they came, or the other. */
static void q100v_saved_two(const char *tag, int reverse)
{
    HWND s1;
    HWND s2;

    if (q100v_late(tag)) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    s1 = q100v_saver(30);
    s2 = q100v_saver(200);
    q100v_show_quiet(s1);
    q100v_show_quiet(s2);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(s1, "s1");
    probe_name_window(s2, "s2");
    if (!q100v_made(s1 != NULL ? s2 : NULL, tag)) {
        q100v_saved_drop(&s1, &s2);
        return;
    }
    q100v_update_line(tag, q100v_p);
    q100v_saved_pixels(tag, "up");
    if (reverse) {
        q100v_saved_hide(tag, "rev2", "rev2q", s2);
        q100v_saved_hide(tag, "rev1", "rev1q", s1);
    } else {
        q100v_saved_hide(tag, "two1", "two1q", s1);
        q100v_saved_hide(tag, "two2", "two2q", s2);
    }
    q100v_saved_drop(&s1, &s2);
}

/* gdc: p draws red through GetDC across s1, outside any paint, then s1 goes. */
static void q100v_saved_drawn(void)
{
    HWND s1;
    HDC dc;
    RECT area;
    RECT box;
    int kind = -1;

    if (q100v_late("gdc")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    s1 = q100v_saver(30);
    q100v_show_quiet(s1);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(s1, "s1");
    if (!q100v_made(s1, "gdc")) {
        return;
    }
    q100v_saved_pixels("gdc", "up");
    probe_phase("gdc");
    probe_zero(&box, sizeof(box));
    dc = GetDC(q100v_p);
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
        area.left = 20;
        area.top = 40;
        area.right = 300;
        area.bottom = 110;
        FillRect(dc, &area, q100v_red);
        ReleaseDC(q100v_p, dc);
    }
    probe_start("gdc");
    probe_u32("dc", (DWORD) (dc != NULL));
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
    q100v_update_line("gdc", q100v_p);
    q100v_saved_hide("gdc", "gdch", "gdcq", s1);
    q100v_drop(&s1);
}

/* scr: p scrolled twelve pixels down by ScrollWindow under s1, then s1 goes. */
static void q100v_saved_scrolled(void)
{
    HWND s1;
    BOOL answer;

    if (q100v_late("scr")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    s1 = q100v_saver(30);
    q100v_show_quiet(s1);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(s1, "s1");
    if (!q100v_made(s1, "scr")) {
        return;
    }
    q100v_saved_pixels("scr", "up");
    probe_phase("scr");
    answer = ScrollWindow(q100v_p, 0, Q100V_SCROLL, NULL, NULL);
    q100v_scroll += Q100V_SCROLL;
    q100v_answer_line("scr", "scroll", (DWORD) answer);
    q100v_update_line("scr", q100v_p);
    q100v_saved_pixels("scr", "scrolled");
    q100v_saved_hide("scr", "scrh", "scrq", s1);
    q100v_drop(&s1);
}

/* abv: a popup a laid over part of s1, s1 hidden under it, then a hidden. */
static void q100v_saved_under(void)
{
    HWND s1;
    HWND a;

    if (q100v_late("abv")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    s1 = q100v_saver(30);
    q100v_show_quiet(s1);
    a = q100v_popup(Q100V_OVER_CLASS, WS_BORDER, 100, 80, 100, 70);
    q100v_show_quiet(a);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(s1, "s1");
    probe_name_window(a, "a");
    if (!q100v_made(s1 != NULL ? a : NULL, "abv")) {
        q100v_saved_drop(&s1, &a);
        return;
    }
    q100v_saved_pixels("abv", "up");
    q100v_saved_hide("abv", "abv1", "abv1q", s1);
    q100v_saved_hide("abv", "abv2", "abv2q", a);
    q100v_saved_drop(&s1, &a);
}

/* drp: p draws red through GetDC under a combo box's dropped list, then the list goes up. */
static void q100v_saved_dropped(void)
{
    static const char *const items[5] = {"one", "two", "three", "four", "five"};
    HWND combo;
    HDC dc;
    RECT area;
    RECT list;
    LRESULT dropped;
    DWORD index;

    if (q100v_late("drp")) {
        return;
    }
    q100v_start_case();
    probe_quiet++;
    combo = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 200, 20,
                            120, 120, q100v_p, (HMENU) 4, q100v_instance, NULL);
    for (index = 0; combo != NULL && index < 5; index++) {
        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) items[index]);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(combo, "cb");
    if (!q100v_made(combo, "drp")) {
        return;
    }
    probe_quiet++;
    SendMessageA(combo, CB_SHOWDROPDOWN, TRUE, 0);
    q100v_pump(Q100V_SETTLE_MS, 0);
    dropped = SendMessageA(combo, CB_GETDROPPEDSTATE, 0, 0);
    probe_zero(&list, sizeof(list));
    SendMessageA(combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) &list);
    probe_quiet--;
    probe_start("drop");
    probe_u32("st", (DWORD) dropped);
    probe_rect("rc", &list);
    probe_end();

    probe_phase("drp");
    dc = GetDC(q100v_p);
    if (dc != NULL) {
        area.left = 180;
        area.top = 50;
        area.right = 360;
        area.bottom = 90;
        FillRect(dc, &area, q100v_red);
        ReleaseDC(q100v_p, dc);
    }
    q100v_update_line("drp", q100v_p);
    probe_phase("drpu");
    SendMessageA(combo, CB_SHOWDROPDOWN, FALSE, 0);
    q100v_answer_line("drp", "up", (DWORD) SendMessageA(combo, CB_GETDROPPEDSTATE, 0, 0));
    q100v_update_line("drp", q100v_p);
    q100v_pixel_line("drp", "up", q100v_p, 260, 70);
    probe_phase("drpq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("drp", q100v_p);
    q100v_pixel_line("drp", "pump", q100v_p, 260, 70);
    q100v_drop(&combo);
}

static void q100v_savebits(void)
{
    q100v_bands_on = 1;
    probe_quiet++;
    RedrawWindow(q100v_p, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    q100v_saved_two("two", 0);
    q100v_saved_two("rev", 1);
    q100v_saved_drawn();
    q100v_saved_scrolled();
    q100v_saved_under();
    q100v_saved_dropped();
}

/* ---- Q100VLCK: the desktop's lock --------------------------------------------------- */

/* A point where WindowFromPoint finds the desktop itself, or none. */
static int q100v_bare_desktop(POINT *point)
{
    HWND desktop = GetDesktopWindow();
    HWND found;
    DWORD index;

    for (index = 0; index < sizeof(q100v_desk_points) / sizeof(q100v_desk_points[0]); index++) {
        probe_quiet++;
        found = WindowFromPoint(q100v_desk_points[index]);
        probe_quiet--;
        if (found == desktop) {
            *point = q100v_desk_points[index];
            return 1;
        }
    }
    return 0;
}

static void q100v_lock_answer(const char *tag, BOOL answer, DWORD error)
{
    probe_start("lk");
    probe_str("c", tag);
    probe_u32("r", (DWORD) answer);
    if (error == Q100V_SENTINEL) {
        probe_str("e", "k");
    } else {
        probe_u32("e", error);
    }
    probe_end();
}

/* Fills @p rect through @p dc, saying what the DC could draw on first. */
static void q100v_lock_fill(const char *tag, HWND window, HDC dc, const RECT *rect, HBRUSH brush)
{
    RECT box;
    int kind = -1;
    int filled = -1;

    probe_zero(&box, sizeof(box));
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
        filled = FillRect(dc, rect, brush);
        ReleaseDC(window, dc);
    }
    probe_start("ldc");
    probe_str("c", tag);
    probe_u32("dc", (DWORD) (dc != NULL));
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_s32("fr", filled);
    probe_end();
}

/* The spots drawn on: l1's and l2's (refused), l3's and the desktop's (lock-proof), c1's. */
static void q100v_lock_pixels(const char *step, HWND l1, HWND c1, HWND l2, HWND l3, int bare,
                              POINT desk)
{
    COLORREF one = q100v_client_pixel(l1, 44, 20);
    COLORREF child = q100v_client_pixel(c1, 10, 10);
    COLORREF two = q100v_client_pixel(l2, 120, 70);
    COLORREF three = q100v_client_pixel(l3, 40, 35);
    COLORREF bare_px = bare ? q100v_screen_pixel(desk.x, desk.y) : CLR_INVALID;

    probe_start("lpx");
    probe_str("s", step);
    probe_hex("l1", one);
    probe_hex("c1", child);
    probe_hex("l2", two);
    probe_hex("l3", three);
    probe_hex("dk", bare_px);
    probe_end();
}

static HWND q100v_lock_window(long x, long y, long width, long height)
{
    HWND window = q100v_make(Q100V_LOCK_CLASS, WS_POPUP | WS_BORDER, NULL, x, y, width, height, 0);

    if (window != NULL) {
        ShowWindow(window, SW_SHOWNA);
        UpdateWindow(window);
    }
    return window;
}

static void q100v_desktop_lock(void)
{
    HWND desktop = GetDesktopWindow();
    HWND l1;
    HWND c1;
    HWND l2;
    HWND l3;
    HWND l4;
    HWND cover;
    RECT rect;
    POINT corner;
    POINT desk;
    BOOL answer;
    DWORD error;
    COLORREF before = CLR_INVALID;
    COLORREF after = CLR_INVALID;
    int bare;

    q100v_start_case();
    probe_quiet++;
    l1 = q100v_lock_window(40, 250, 160, 100);
    c1 = l1 != NULL ? q100v_make(Q100V_LOCK_CLASS, WS_CHILD | WS_VISIBLE, l1, 50, 10, 60, 40, 5)
                    : NULL;
    l2 = q100v_lock_window(400, 250, 160, 100);
    l3 = q100v_lock_window(220, 250, 160, 100);
    l4 = q100v_lock_window(40, 370, 160, 60);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(l1, "l1");
    probe_name_window(c1, "c1");
    probe_name_window(l2, "l2");
    probe_name_window(l3, "l3");
    probe_name_window(l4, "l4");
    probe_name_window(desktop, "dt");
    if (!q100v_made(l1 != NULL && c1 != NULL && l2 != NULL && l3 != NULL ? l4 : NULL, "dlk")) {
        q100v_drop(&c1);
        q100v_drop(&l1);
        q100v_drop(&l2);
        q100v_drop(&l3);
        q100v_drop(&l4);
        return;
    }
    probe_zero(&desk, sizeof(desk));
    bare = q100v_bare_desktop(&desk);
    probe_start("desk");
    probe_u32("found", (DWORD) bare);
    probe_point("pt", desk.x, desk.y);
    probe_end();
    if (bare) {
        before = q100v_screen_pixel(desk.x, desk.y);
    }
    q100v_lock_pixels("base", l1, c1, l2, l3, bare, desk);

    probe_phase("dlk");
    SetLastError(Q100V_SENTINEL);
    answer = LockWindowUpdate(desktop);
    error = GetLastError();
    q100v_lock_answer("lock", answer, error);

    /* Refused DCs: l1's across its child c1, and l2's. */
    rect.left = 40;
    rect.top = 5;
    rect.right = 100;
    rect.bottom = 40;
    q100v_lock_fill("l1", l1, GetDC(l1), &rect, q100v_red);
    rect.left = 100;
    rect.top = 50;
    rect.right = 150;
    rect.bottom = 90;
    q100v_lock_fill("l2", l2, GetDC(l2), &rect, q100v_red);

    /* The desktop's lock-proof DC, over l3's client and over bare desktop. */
    corner.x = 20;
    corner.y = 20;
    ClientToScreen(l3, &corner);
    rect.left = corner.x;
    rect.top = corner.y;
    rect.right = corner.x + 40;
    rect.bottom = corner.y + 30;
    q100v_lock_fill(
        "l3", desktop,
        GetDCEx(desktop, NULL, DCX_WINDOW | DCX_CACHE | DCX_LOCKWINDOWUPDATE), &rect,
        q100v_yellow);
    if (bare) {
        rect.left = desk.x - 6;
        rect.top = desk.y - 6;
        rect.right = desk.x + 6;
        rect.bottom = desk.y + 6;
        q100v_lock_fill(
            "dk", desktop,
            GetDCEx(desktop, NULL, DCX_WINDOW | DCX_CACHE | DCX_LOCKWINDOWUPDATE), &rect,
            q100v_yellow);
    }

    /* l4 owed a part while the lock holds. */
    rect.left = 10;
    rect.top = 10;
    rect.right = 50;
    rect.bottom = 40;
    InvalidateRect(l4, &rect, TRUE);
    q100v_update_line("dlk", l4);
    probe_phase("dlkl");
    q100v_pump(Q100V_SETTLE_MS, 1);
    q100v_update_line("dlkl", l4);

    probe_phase("dlku");
    SetLastError(Q100V_SENTINEL);
    answer = LockWindowUpdate(NULL);
    error = GetLastError();
    q100v_lock_answer("unlock", answer, error);
    q100v_update_line("dlku", l1);
    q100v_update_line("dlku", c1);
    q100v_update_line("dlku", l2);
    q100v_update_line("dlku", l3);
    q100v_update_line("dlku", l4);
    q100v_update_line("dlku", desktop);
    q100v_update_line("dlku", q100v_p);
    q100v_lock_pixels("unlocked", l1, c1, l2, l3, bare, desk);

    probe_phase("dlkq");
    q100v_pump(Q100V_PUMP_MS * 2, 1);
    q100v_lock_pixels("painted", l1, c1, l2, l3, bare, desk);

    /* Whatever is left on the bare desktop goes with a window laid over it and taken away. */
    probe_phase("clean");
    probe_quiet++;
    cover = bare ? q100v_make(Q100V_PLAIN_CLASS, WS_POPUP, NULL, desk.x - 20, desk.y - 20, 40, 40,
                              0)
                 : NULL;
    if (cover != NULL) {
        ShowWindow(cover, SW_SHOWNA);
        UpdateWindow(cover);
        DestroyWindow(cover);
    }
    probe_quiet--;
    q100v_drop(&c1);
    q100v_drop(&l1);
    q100v_drop(&l2);
    q100v_drop(&l3);
    q100v_drop(&l4);
    if (bare) {
        after = q100v_screen_pixel(desk.x, desk.y);
    }
    probe_start("lpx2");
    probe_hex("dk", after);
    probe_u32("restored", (DWORD) (before == after));
    probe_end();
}

/* ---- Q100VLCK: DCs of others' windows ----------------------------------------------- */

static DWORD WINAPI q100v_other_thread(LPVOID parameter)
{
    HWND window;
    DWORD start = GetTickCount();
    MSG message;

    (void) parameter;
    window = q100v_make(Q100V_PLAIN_CLASS, WS_POPUP | WS_BORDER, NULL, 420, 380, 120, 60, 0);
    if (window != NULL) {
        ShowWindow(window, SW_SHOWNA);
        UpdateWindow(window);
    }
    q100v_other = window;
    SetEvent(q100v_ready);
    while (GetTickCount() - start < Q100V_THREAD_MS) {
        DWORD woke = MsgWaitForMultipleObjects(1, &q100v_quit, FALSE, 200, QS_ALLINPUT);

        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (woke == WAIT_OBJECT_0) {
            break;
        }
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    return 0;
}

static void q100v_dc_line(const char *who, const char *how, HWND window, HDC dc, DWORD error)
{
    RECT box;
    int kind = -1;
    int released = -1;

    probe_zero(&box, sizeof(box));
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
        released = ReleaseDC(window, dc);
    }
    /* No DC leaves ct at -1. */
    probe_start("odc");
    probe_str("w", who);
    probe_str("f", how);
    if (error == Q100V_SENTINEL) {
        probe_str("e", "k");
    } else {
        probe_u32("e", error);
    }
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_s32("rel", released);
    probe_end();
}

static void q100v_dc_family(const char *who, HWND window)
{
    HDC dc;
    DWORD error;

    if (window == NULL) {
        probe_start("odc");
        probe_str("w", who);
        probe_str("f", "absent");
        probe_end();
        return;
    }
    SetLastError(Q100V_SENTINEL);
    dc = GetDC(window);
    error = GetLastError();
    q100v_dc_line(who, "dc", window, dc, error);
    SetLastError(Q100V_SENTINEL);
    dc = GetWindowDC(window);
    error = GetLastError();
    q100v_dc_line(who, "wdc", window, dc, error);
    SetLastError(Q100V_SENTINEL);
    dc = GetDCEx(window, NULL, DCX_CACHE);
    error = GetLastError();
    q100v_dc_line(who, "x", window, dc, error);
    SetLastError(Q100V_SENTINEL);
    dc = GetDCEx(window, NULL, DCX_CACHE | DCX_WINDOW);
    error = GetLastError();
    q100v_dc_line(who, "xw", window, dc, error);
}

static void q100v_others_dcs(void)
{
    HANDLE thread;
    DWORD id;
    DWORD waited = WAIT_TIMEOUT;

    if (q100v_late("odc")) {
        return;
    }
    probe_phase("odc");
    q100v_other = NULL;
    q100v_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q100v_quit = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = q100v_ready != NULL && q100v_quit != NULL
                 ? CreateThread(NULL, 0, q100v_other_thread, NULL, 0, &id)
                 : NULL;
    if (thread != NULL) {
        waited = WaitForSingleObject(q100v_ready, Q100V_READY_MS);
    }
    probe_start("thr");
    probe_u32("made", (DWORD) (thread != NULL));
    probe_u32("ready", (DWORD) (waited == WAIT_OBJECT_0));
    probe_u32("win", (DWORD) (q100v_other != NULL));
    probe_end();
    q100v_dc_family("tw", q100v_other);
    q100v_dc_family("dt", GetDesktopWindow());
    q100v_dc_family("pm", FindWindowA("Progman", NULL));
    if (q100v_quit != NULL) {
        SetEvent(q100v_quit);
    }
    if (thread != NULL) {
        probe_start("thrend");
        probe_u32("ended", (DWORD) (WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0));
        probe_end();
        CloseHandle(thread);
    }
    if (q100v_ready != NULL) {
        CloseHandle(q100v_ready);
    }
    if (q100v_quit != NULL) {
        CloseHandle(q100v_quit);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
}

/* ---- Q100VLCK: GetDCEx's update flags ----------------------------------------------- */

static void q100v_update_flags_one(const char *how, DWORD flags)
{
    RECT pending;
    RECT box;
    RECT after;
    HDC dc;
    int kind = -1;
    BOOL inside = FALSE;
    BOOL outside = FALSE;
    BOOL owed;

    probe_quiet++;
    ValidateRect(q100v_p, NULL);
    probe_quiet--;
    pending.left = 10;
    pending.top = 10;
    pending.right = 60;
    pending.bottom = 40;
    InvalidateRect(q100v_p, &pending, FALSE);
    probe_zero(&box, sizeof(box));
    dc = GetDCEx(q100v_p, NULL, flags);
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
        inside = PtVisible(dc, 20, 20);
        outside = PtVisible(dc, 100, 60);
        ReleaseDC(q100v_p, dc);
    }
    probe_zero(&after, sizeof(after));
    owed = GetUpdateRect(q100v_p, &after, FALSE);
    /* No DC leaves ct at -1. */
    probe_start("dcx");
    probe_str("f", how);
    probe_hex("fl", flags);
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_u32("in", (DWORD) inside);
    probe_u32("out", (DWORD) outside);
    probe_end();
    probe_start("dcx2");
    probe_str("f", how);
    probe_u32("u", (DWORD) owed);
    probe_rect("rc", &after);
    probe_end();
}

static void q100v_update_flags(void)
{
    if (q100v_late("dcx")) {
        return;
    }
    q100v_start_case();
    probe_phase("dcx");
    q100v_update_flags_one("plain", DCX_CACHE);
    q100v_update_flags_one("iv", DCX_CACHE | DCX_INTERSECTUPDATE | DCX_VALIDATE);
    q100v_update_flags_one("i", DCX_CACHE | DCX_INTERSECTUPDATE);
    q100v_update_flags_one("x", DCX_CACHE | DCX_EXCLUDEUPDATE);
    q100v_update_flags_one("v", DCX_CACHE | DCX_VALIDATE);
    probe_quiet++;
    ValidateRect(q100v_p, NULL);
    probe_quiet--;
}

static void q100v_lock(void)
{
    /* p kept clear of the popups the lock is tried on. */
    probe_quiet++;
    SetWindowPos(q100v_p, NULL, 0, 0, 300, 200, SWP_NOMOVE | SWP_NOZORDER);
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    if (!q100v_late("dlk")) {
        q100v_desktop_lock();
    }
    q100v_others_dcs();
    q100v_update_flags();
}

/* ---- Q100TBAR: COMCTL32's toolbar ---------------------------------------------------- */

static void q100v_toolbar(void)
{
    HMODULE comctl = LoadLibraryA("COMCTL32.DLL");
    Q100VInitCommonControls init =
        comctl != NULL ? (Q100VInitCommonControls) GetProcAddress(comctl, "InitCommonControls")
                       : NULL;
    Q100VCreateToolbarEx create =
        comctl != NULL ? (Q100VCreateToolbarEx) GetProcAddress(comctl, "CreateToolbarEx") : NULL;
    HWND bar;

    probe_start("cc");
    probe_u32("dll", (DWORD) (comctl != NULL));
    probe_u32("create", (DWORD) (create != NULL));
    probe_end();
    if (create == NULL) {
        return;
    }
    if (init != NULL) {
        init();
    }
    q100v_start_case();
    probe_quiet++;
    SetWindowPos(q100v_p, NULL, 10, 10, 600, 420, SWP_NOZORDER);
    q100v_pump(Q100V_SETTLE_MS, 0);
    ValidateRect(q100v_p, NULL);
    probe_quiet--;

    probe_phase("tbx");
    bar = create(q100v_p, WS_CHILD | WS_VISIBLE | Q100V_TBSTYLE_TOOLTIPS | Q100V_CCS_TOP,
                 Q100V_TOOLBAR_ID, 15, (HINSTANCE) (-1), 0, q100v_buttons, Q100V_TOOLBAR_COUNT, 0,
                 0, 16, 15, sizeof(Q100VButton));
    probe_name_window(bar, "t1");
    if (!q100v_made(bar, "tbx")) {
        return;
    }
    q100v_style_line("tbx", bar);
    q100v_update_line("tbx", q100v_p);
    q100v_update_line("tbx", bar);
    q100v_toolbar_proc = (WNDPROC) GetWindowLongA(bar, GWL_WNDPROC);
    SetWindowLongA(bar, GWL_WNDPROC, (LONG) q100v_toolbar_sub);

    probe_phase("tbxa");
    SendMessageA(bar, Q100V_TB_AUTOSIZE, 0, 0);
    q100v_update_line("tbxa", q100v_p);
    q100v_update_line("tbxa", bar);

    probe_phase("tbxu");
    UpdateWindow(bar);
    q100v_update_line("tbxu", q100v_p);
    q100v_update_line("tbxu", bar);

    probe_phase("tbxq");
    q100v_pump(Q100V_PUMP_MS, 1);
    q100v_update_line("tbxq", q100v_p);

    if (!q100v_late("tbxr")) {
        q100v_follow = bar;
        q100v_follow_toolbar = 1;
        probe_phase("tbxr");
        SetWindowPos(q100v_p, NULL, 0, 0, 500, 420, SWP_NOMOVE | SWP_NOZORDER);
        q100v_update_line("tbxr", q100v_p);
        q100v_update_line("tbxr", bar);
        probe_phase("tbxs");
        q100v_pump(Q100V_PUMP_MS, 1);
        q100v_update_line("tbxs", q100v_p);
        q100v_follow = NULL;
    }
    probe_quiet++;
    SetWindowLongA(bar, GWL_WNDPROC, (LONG) q100v_toolbar_proc);
    probe_quiet--;
    q100v_drop(&bar);
}

void w95t_entry(void)
{
    HMODULE user;
    const char *id = Q100V_STYLE_ID;
    int mode = 0;

    if (probe_has_argument(Q100V_SAVE_WORD)) {
        id = Q100V_SAVE_ID;
        mode = 1;
    } else if (probe_has_argument(Q100V_LOCK_WORD)) {
        id = Q100V_LOCK_ID;
        mode = 2;
    } else if (probe_has_argument(Q100V_TBAR_WORD)) {
        id = Q100V_TBAR_ID;
        mode = 3;
    }
    probe_no_fault_box();
    q100v_instance = GetModuleHandleA(NULL);
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    probe_in_park();
    q100v_started = GetTickCount();

    user = GetModuleHandleA("USER32.DLL");
    q100v_window_from_dc =
        user != NULL ? (Q100VWindowFromDC) GetProcAddress(user, "WindowFromDC") : NULL;
    probe_start("bind");
    probe_u32("wfdc", (DWORD) (q100v_window_from_dc != NULL));
    probe_end();

    q100v_band_brush[0] = CreateSolidBrush(RGB(128, 128, 0));
    q100v_band_brush[1] = CreateSolidBrush(RGB(0, 128, 128));
    q100v_band_brush[2] = CreateSolidBrush(RGB(0, 0, 128));
    q100v_band_brush[3] = CreateSolidBrush(RGB(128, 0, 0));
    q100v_teal = CreateSolidBrush(Q100V_TEAL);
    q100v_red = CreateSolidBrush(Q100V_RED);
    q100v_yellow = CreateSolidBrush(Q100V_YELLOW);
    q100v_register(Q100V_MAIN_CLASS, q100v_main_proc, Q100V_WHITE, 0);
    q100v_register(Q100V_CHILD_CLASS, q100v_plain_proc, Q100V_GREY, 0);
    q100v_register(Q100V_POPUP_CLASS, q100v_plain_proc, Q100V_CYAN, 0);
    q100v_register(Q100V_NCSET_CLASS, q100v_ncset_proc, Q100V_GREY, 0);
    q100v_register(Q100V_CRSET_CLASS, q100v_crset_proc, Q100V_CYAN, 0);
    q100v_register(Q100V_SAVE_CLASS, q100v_plain_proc, Q100V_CYAN, CS_SAVEBITS);
    q100v_register(Q100V_OVER_CLASS, q100v_plain_proc, Q100V_MAGENTA, 0);
    q100v_register(Q100V_LOCK_CLASS, q100v_lock_proc, Q100V_WHITE, 0);
    q100v_register(Q100V_PLAIN_CLASS, q100v_quiet_proc, Q100V_WHITE, 0);

    probe_quiet++;
    q100v_p = q100v_make(Q100V_MAIN_CLASS, WS_OVERLAPPEDWINDOW, NULL, 10, 10, 380, 300, 0);
    if (q100v_p != NULL) {
        ShowWindow(q100v_p, SW_SHOW);
        UpdateWindow(q100v_p);
        SetForegroundWindow(q100v_p);
    }
    q100v_pump(Q100V_SETTLE_MS, 0);
    probe_quiet--;
    probe_name_window(q100v_p, "p");
    probe_check(q100v_p != NULL, "p made");
    if (q100v_p != NULL) {
        if (mode == 1) {
            q100v_savebits();
        } else if (mode == 2) {
            q100v_lock();
        } else if (mode == 3) {
            q100v_toolbar();
        } else {
            q100v_style();
        }
        probe_phase("close");
        probe_forget_windows(0);
        probe_quiet++;
        DestroyWindow(q100v_p);
        q100v_p = NULL;
        q100v_pump(Q100V_SETTLE_MS, 0);
        probe_quiet--;
    }
    DeleteObject(q100v_band_brush[0]);
    DeleteObject(q100v_band_brush[1]);
    DeleteObject(q100v_band_brush[2]);
    DeleteObject(q100v_band_brush[3]);
    DeleteObject(q100v_teal);
    DeleteObject(q100v_red);
    DeleteObject(q100v_yellow);
    probe_env("end");
    probe_finish();
}
