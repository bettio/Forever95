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
 * Three things Windows 95's own COMCTL32.DLL 4.70 does over our window
 * manager that REF's traces show and nothing here explains yet, and the
 * window manager's rule under the third. COMCTL32 is loaded by LoadLibraryA
 * and every call taken by name (CC470), as Q49CCB, Q50CCC and Q81CCE take
 * them. A windowed program; two entries share it:
 *
 *   Q100CCX (/ccx):
 *     - LVM_DELETEALLITEMS on a report view shaped as REGEDIT's (Q81CCE's
 *       lv_delall: the view's NCPAINT says 1 there and a region here, and
 *       its parent is painted): the view, its header and its parent's
 *       update and update region right after the call, before anything is
 *       dispatched, and every message the view and its header are sent; with
 *       three rows and with thirty (a bar that goes), then the same view
 *       given InvalidateRect and RedrawWindow with RDW_FRAME, and with
 *       RDW_ALLCHILDREN too, to tell which call the deletion's footprint is;
 *     - a modeless property sheet's page changed by PSM_SETCURSEL, to 1 and
 *       back to 0: what the sheet, its tab control (traced), its pages and
 *       its buttons owe right after, and which of them is painted (Q50CCC's
 *       ps_setc and ps_ctab: the last PAINT goes to stc there, to another
 *       window here);
 *     - the sheet's parent as the sheet goes (Q50CCC's ps_ok: nothing is
 *       painted there, the parent here): PSBTN_OK then DestroyWindow; again
 *       with the parent painted while the sheet was up; again with the
 *       sheet moved first; and a plain modeless dialog: the parent's update
 *       right after each, its paints, and the class styles (CS_SAVEBITS);
 *   Q100CCXT (/tips): the pointer held still over window p while windows
 *     away from it come, go and move: a plain popup shown, moved, hidden and
 *     destroyed, by ShowWindow and by SetWindowPos, a SetWindowPos that
 *     changes nothing, a child of p, a CS_SAVEBITS popup, p painted again,
 *     and a tracking tooltip shown and hidden far from the pointer: how many
 *     WM_MOUSEMOVE, WM_SETCURSOR and WM_NCHITTEST p gets after each (Q49CCB's
 *     tt_st: a move came after a tip hid that was not under the pointer;
 *     ours sends none).
 *
 * Window p (a WS_OVERLAPPEDWINDOW at 10,10 600x420, no WS_CLIPCHILDREN) is
 * the parent of everything. In /ccx its every message is traced, a
 * WM_NOTIFY with its NMHDR only (CC470's field lines would print the fields
 * COMCTL32 4.70 leaves unset). Own lines: bind, icc, lvm, da, upd (owed,
 * the update rectangle, the update region's kind and box, the style), sh,
 * pcur, cls, gone; mv in /tips.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define CCX_ID "Q100CCX"
#define CCX_TIPS_ID "Q100CCXT"
#define CCX_CLASS "W95T_CCX"
#define CCX_POPUP_CLASS "W95T_CCXP"
#define CCX_SAVED_CLASS "W95T_CCXS"
#define CCX_LATE_MS 30000
#define CCX_STEP_MS 400
#define CCX_MOVE_MS 300
#define CCX_LV_ID 2
#define CCX_LV_STYLE 0x52018A41UL
#define CCX_PSP_SIZE 40
#define CCX_PSH_SIZE 40
#define CCX_IDHELP 9
#define CCX_SYSTIMER 0x0118

static HINSTANCE ccx_instance;
static DWORD ccx_started;
static HWND ccx_p;
static int ccx_tracing;

/* /ccx */
static HWND ccx_lv;
static HWND ccx_lh;
static WNDPROC ccx_lv_base;
static HWND ccx_sheet;
static DWORD ccx_page1[64];
static DWORD ccx_page2[64];
static DWORD ccx_box[48];
static WORD *ccx_at;
static PROPSHEETPAGEA ccx_pages[2];
static PROPSHEETHEADERA ccx_header;

/* /tips: what p was sent since the counters were cleared. */
static DWORD ccx_moves;
static DWORD ccx_cursors;
static DWORD ccx_hits;
static LPARAM ccx_last_move;

/* ---- common --------------------------------------------------------------------- */

static int ccx_late(const char *what)
{
    if (GetTickCount() - ccx_started < CCX_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void ccx_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (ccx_tracing && probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != CCX_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            if (ccx_sheet != NULL && probe_ask(ccx_sheet, PSM_ISDIALOGMESSAGE, 0,
                                               (LPARAM) &message)) {
                continue;
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static void ccx_region(const char *key, HWND window)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    int kind = region != NULL ? GetUpdateRgn(window, region, FALSE) : -1;
    RECT box;

    probe_zero(&box, sizeof(box));
    if (region != NULL && kind != NULLREGION && kind != ERROR) {
        GetRgnBox(region, &box);
    }
    probe_s32(key, kind);
    probe_rect("rb", &box);
    if (region != NULL) {
        DeleteObject(region);
    }
}

/* What a window owes right after a call, before anything is dispatched. */
static void ccx_update_line(const char *name, HWND window)
{
    RECT rect;
    BOOL owed;

    probe_zero(&rect, sizeof(rect));
    if (window == NULL || !IsWindow(window)) {
        probe_start("upd");
        probe_str("f", name);
        probe_str("w", "none");
        probe_end();
        return;
    }
    owed = GetUpdateRect(window, &rect, FALSE);
    probe_start("upd");
    probe_str("f", name);
    probe_u32("owed", (DWORD) (owed != 0));
    probe_rect("ur", &rect);
    ccx_region("rt", window);
    probe_u32("vis", (DWORD) IsWindowVisible(window));
    probe_end();
}

static void ccx_word(WORD value)
{
    *ccx_at++ = value;
}

static void ccx_dword(DWORD value)
{
    ccx_word(LOWORD(value));
    ccx_word(HIWORD(value));
}

static void ccx_wide(const char *text)
{
    while (*text != '\0') {
        ccx_word((WORD) (BYTE) *text);
        text++;
    }
    ccx_word(0);
}

static void ccx_template_begin(DWORD *buffer, DWORD size, DWORD style, WORD count, WORD x,
                               WORD y, WORD cx, WORD cy, const char *title)
{
    probe_zero(buffer, size);
    ccx_at = (WORD *) buffer;
    ccx_dword(style | DS_SETFONT);
    ccx_dword(0);
    ccx_word(count);
    ccx_word(x);
    ccx_word(y);
    ccx_word(cx);
    ccx_word(cy);
    ccx_word(0);
    ccx_word(0);
    ccx_wide(title);
    ccx_word(8);
    ccx_wide("MS Sans Serif");
}

static void ccx_template_item(DWORD style, WORD x, WORD y, WORD cx, WORD cy, WORD id,
                              WORD class_atom, const char *text)
{
    if (((DWORD) ccx_at & 2) != 0) {
        ccx_word(0);
    }
    ccx_dword(style);
    ccx_dword(0);
    ccx_word(x);
    ccx_word(y);
    ccx_word(cx);
    ccx_word(cy);
    ccx_word(id);
    ccx_word(0xFFFF);
    ccx_word(class_atom);
    ccx_wide(text);
    ccx_word(0);
}

/* ---- p ---------------------------------------------------------------------------- */

static LRESULT CALLBACK ccx_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = ccx_tracing && probe_quiet == 0 && message != WM_TIMER &&
                 message != CCX_SYSTIMER;
    LRESULT result;

    if (window == ccx_p) {
        if (message == WM_MOUSEMOVE) {
            ccx_moves++;
            ccx_last_move = lparam;
        } else if (message == WM_SETCURSOR) {
            ccx_cursors++;
        } else if (message == WM_NCHITTEST) {
            ccx_hits++;
        }
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result(message, result);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK ccx_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* ---- /ccx: LVM_DELETEALLITEMS ---------------------------------------------------------- */

static void ccx_column(int index, const char *text, int width)
{
    LVCOLUMNA column;

    probe_zero(&column, sizeof(column));
    column.mask = LVCF_WIDTH | LVCF_TEXT;
    column.cx = width;
    column.pszText = (LPSTR) text;
    probe_ask(ccx_lv, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
}

static void ccx_rows(int count)
{
    LVITEMA item;
    char text[12];
    int index;

    for (index = 0; index < count; index++) {
        lstrcpyA(text, "Value 00");
        text[6] = (char) ('0' + index / 10);
        text[7] = (char) ('0' + index % 10);
        probe_zero(&item, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = index;
        item.pszText = text;
        item.lParam = 500 + index;
        probe_ask(ccx_lv, LVM_INSERTITEMA, 0, (LPARAM) &item);
    }
}

static void ccx_lv_line(const char *when)
{
    RECT client;

    probe_zero(&client, sizeof(client));
    if (ccx_lv != NULL) {
        GetClientRect(ccx_lv, &client);
    }
    probe_start("lvm");
    probe_str("at", when);
    probe_s32("n", ccx_lv != NULL ? (long) probe_ask(ccx_lv, LVM_GETITEMCOUNT, 0, 0) : -1);
    probe_hex("st", ccx_lv != NULL ? (DWORD) GetWindowLongA(ccx_lv, GWL_STYLE) : 0);
    probe_rect("cl", &client);
    probe_end();
}

static void ccx_lv_make(void)
{
    probe_phase("lv_make");
    ccx_lv = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", CCX_LV_STYLE, 220, 10, 360, 300,
                             ccx_p, (HMENU) CCX_LV_ID, ccx_instance, NULL);
    ccx_lh = ccx_lv != NULL ? (HWND) SendMessageA(ccx_lv, LVM_GETHEADER, 0, 0) : NULL;
    probe_start("lv");
    probe_set("made", ccx_lv);
    probe_set("hdr", ccx_lh);
    probe_end();
    if (ccx_lv == NULL) {
        return;
    }
    ccx_column(0, "Name", 120);
    ccx_column(1, "Data", 200);
    probe_subclass(ccx_lv, "lv");
    ccx_lv_base = probe_subclass_original(ccx_lv);
    if (ccx_lh != NULL) {
        probe_subclass(ccx_lh, "lh");
    }
}

/* The view filled, painted and settled, so that the call alone makes what it owes. */
static void ccx_settle(int rows, const char *when)
{
    ccx_rows(rows);
    UpdateWindow(ccx_p);
    ccx_pump(CCX_STEP_MS);
    ccx_lv_line(when);
}

static void ccx_owed_all(void)
{
    ccx_update_line("p", ccx_p);
    ccx_update_line("lv", ccx_lv);
    ccx_update_line("lh", ccx_lh);
}

/* LVM_DELETEALLITEMS through the view's own procedure, so its sends to itself are traced. */
static void ccx_delete_all(const char *phase)
{
    LRESULT answer;

    if (ccx_lv == NULL || ccx_late(phase)) {
        return;
    }
    probe_phase(phase);
    answer = CallWindowProcA((FARPROC) ccx_lv_base, ccx_lv, LVM_DELETEALLITEMS, 0, 0);
    probe_start("da");
    probe_str("c", phase);
    probe_s32("r", (long) answer);
    probe_end();
    ccx_owed_all();
    ccx_pump(CCX_STEP_MS);
    ccx_lv_line(phase);
}

static void ccx_redraw_case(const char *phase, UINT flags)
{
    if (ccx_lv == NULL || ccx_late(phase)) {
        return;
    }
    probe_phase(phase);
    if (flags == 0) {
        InvalidateRect(ccx_lv, NULL, TRUE);
    } else {
        RedrawWindow(ccx_lv, NULL, NULL, flags);
    }
    ccx_owed_all();
    ccx_pump(CCX_STEP_MS);
}

static void ccx_delete_cases(void)
{
    ccx_lv_make();
    if (ccx_lv == NULL) {
        return;
    }
    ccx_settle(3, "three");
    ccx_delete_all("da3");
    probe_phase("fill30");
    ccx_settle(30, "thirty");
    ccx_delete_all("da30");
    probe_phase("fill3");
    ccx_settle(3, "again");
    ccx_redraw_case("inval", 0);
    ccx_redraw_case("rdwf", RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
    ccx_redraw_case("rdwfa", RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    probe_phase("lv_gone");
    if (ccx_lh != NULL) {
        probe_unsubclass(ccx_lh);
    }
    probe_unsubclass(ccx_lv);
    DestroyWindow(ccx_lv);
    ccx_lv = NULL;
    ccx_lh = NULL;
    ccx_pump(200);
    probe_forget_windows(1);
}

/* ---- /ccx: the property sheet ------------------------------------------------------------ */

static BOOL CALLBACK ccx_page_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    if (message == WM_INITDIALOG) {
        const PROPSHEETPAGEA *page = (const PROPSHEETPAGEA *) lparam;

        if (page != NULL && page->lParam == 1) {
            probe_name_window(window, "pg1");
        } else if (page != NULL && page->lParam == 2) {
            probe_name_window(window, "pg2");
        }
        return TRUE;
    }
    return FALSE;
}

/* Two pages written as Q50CCC.RC's are, in memory (PSP_DLGINDIRECT). */
static void ccx_pages_make(void)
{
    ccx_template_begin(ccx_page1, sizeof(ccx_page1), 0x48C00000UL, 2, 0, 0, 180, 100, "Alpha");
    ccx_template_item(0x50810080UL, 10, 10, 100, 14, 501, 0x0081, "");
    ccx_template_item(0x50010002UL, 10, 32, 80, 10, 502, 0x0080, "&Check");
    ccx_template_begin(ccx_page2, sizeof(ccx_page2), 0x48C00000UL, 3, 0, 0, 180, 100, "Beta");
    ccx_template_item(0x50020000UL, 10, 10, 80, 8, 503, 0x0082, "Text");
    ccx_template_item(0x50030009UL, 10, 24, 60, 10, 504, 0x0080, "&First");
    ccx_template_item(0x50000009UL, 10, 38, 60, 10, 505, 0x0080, "&Second");
    probe_zero(ccx_pages, sizeof(ccx_pages));
    ccx_pages[0].dwSize = CCX_PSP_SIZE;
    ccx_pages[0].dwFlags = PSP_DLGINDIRECT;
    ccx_pages[0].hInstance = ccx_instance;
    ccx_pages[0].pszTemplate = (LPCSTR) ccx_page1;
    ccx_pages[0].pfnDlgProc = (DLGPROC) ccx_page_proc;
    ccx_pages[0].lParam = 1;
    ccx_pages[1].dwSize = CCX_PSP_SIZE;
    ccx_pages[1].dwFlags = PSP_DLGINDIRECT;
    ccx_pages[1].hInstance = ccx_instance;
    ccx_pages[1].pszTemplate = (LPCSTR) ccx_page2;
    ccx_pages[1].pfnDlgProc = (DLGPROC) ccx_page_proc;
    ccx_pages[1].lParam = 2;
    probe_zero(&ccx_header, sizeof(ccx_header));
    ccx_header.dwSize = CCX_PSH_SIZE;
    ccx_header.dwFlags = PSH_PROPSHEETPAGE | PSH_MODELESS;
    ccx_header.hwndParent = ccx_p;
    ccx_header.hInstance = ccx_instance;
    ccx_header.pszCaption = "Q100 sheet";
    ccx_header.nPages = 2;
    ccx_header.nStartPage = 0;
    ccx_header.ppsp = ccx_pages;
}

static HWND ccx_sheet_make(const char *when)
{
    HWND sheet;
    int answer;
    RECT rect;

    if (probe_cc.PropertySheetA == NULL) {
        probe_start("sh");
        probe_str("at", when);
        probe_str("fn", "null");
        probe_end();
        return NULL;
    }
    ccx_pages_make();
    /* Should the sheet run a loop of its own after all, Escape ends it. */
    probe_in_watch(4000);
    answer = probe_cc.PropertySheetA(&ccx_header);
    probe_in_watch_off();
    sheet = answer != 0 && answer != -1 ? (HWND) answer : NULL;
    probe_zero(&rect, sizeof(rect));
    if (sheet != NULL) {
        GetWindowRect(sheet, &rect);
    }
    probe_start("sh");
    probe_str("at", when);
    probe_set("r", sheet);
    probe_rect("rc", &rect);
    probe_hex("cs", sheet != NULL ? (DWORD) GetClassLongA(sheet, GCL_STYLE) : 0);
    probe_end();
    return sheet;
}

static void ccx_current(const char *when)
{
    HWND page = (HWND) probe_ask(ccx_sheet, PSM_GETCURRENTPAGEHWND, 0, 0);
    HWND tabs = (HWND) probe_ask(ccx_sheet, PSM_GETTABCONTROL, 0, 0);

    probe_start("pcur");
    probe_str("at", when);
    probe_window("page", page);
    probe_s32("tab", tabs != NULL ? (long) probe_ask(tabs, TCM_GETCURSEL, 0, 0) : -7);
    probe_end();
}

static void ccx_sheet_owed(void)
{
    HWND page1 = NULL;
    HWND page2 = NULL;
    HWND child;

    for (child = GetWindow(ccx_sheet, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        if (GetDlgItem(child, 501) != NULL) {
            page1 = child;
        } else if (GetDlgItem(child, 504) != NULL) {
            page2 = child;
        }
    }
    ccx_update_line("s", ccx_sheet);
    ccx_update_line("stc", (HWND) probe_ask(ccx_sheet, PSM_GETTABCONTROL, 0, 0));
    ccx_update_line("pg1", page1);
    ccx_update_line("pg2", page2);
    ccx_update_line("ok", GetDlgItem(ccx_sheet, IDOK));
    ccx_update_line("can", GetDlgItem(ccx_sheet, IDCANCEL));
    ccx_update_line("app", GetDlgItem(ccx_sheet, PROBE_CC_ID_APPLY));
}

static void ccx_select(const char *phase, int index)
{
    LRESULT answer;

    if (ccx_sheet == NULL || ccx_late(phase)) {
        return;
    }
    probe_phase(phase);
    answer = SendMessageA(ccx_sheet, PSM_SETCURSEL, (WPARAM) index, 0);
    probe_start("sel");
    probe_s32("i", index);
    probe_s32("r", (long) answer);
    probe_end();
    ccx_sheet_owed();
    ccx_pump(CCX_STEP_MS);
    ccx_current(phase);
}

/* PSBTN_OK, then the sheet destroyed as a modeless sheet's owner must: what p owes then. */
static void ccx_sheet_gone(const char *phase)
{
    HWND sheet = ccx_sheet;
    LRESULT answer;
    HWND page;

    if (sheet == NULL) {
        return;
    }
    probe_phase(phase);
    answer = SendMessageA(sheet, PSM_PRESSBUTTON, PSBTN_OK, 0);
    ccx_pump(100);
    page = (HWND) probe_ask(sheet, PSM_GETCURRENTPAGEHWND, 0, 0);
    ccx_sheet = NULL;
    ccx_update_line("p0", ccx_p);
    DestroyWindow(sheet);
    probe_start("gone");
    probe_str("c", phase);
    probe_s32("r", (long) answer);
    probe_set("page", page);
    probe_u32("alive", (DWORD) IsWindow(sheet));
    probe_end();
    ccx_update_line("p", ccx_p);
    ccx_pump(CCX_STEP_MS);
    probe_forget_windows(1);
}

static void ccx_sheet_named(void)
{
    HWND tabs;

    probe_name_window(ccx_sheet, "s");
    tabs = (HWND) probe_ask(ccx_sheet, PSM_GETTABCONTROL, 0, 0);
    if (tabs != NULL) {
        probe_subclass(tabs, "stc");
    }
    probe_name_window(GetDlgItem(ccx_sheet, IDOK), "ok");
    probe_name_window(GetDlgItem(ccx_sheet, IDCANCEL), "can");
    probe_name_window(GetDlgItem(ccx_sheet, PROBE_CC_ID_APPLY), "app");
}

static void ccx_sheet_unsubclass(void)
{
    HWND tabs = ccx_sheet != NULL ? (HWND) probe_ask(ccx_sheet, PSM_GETTABCONTROL, 0, 0) : NULL;

    if (tabs != NULL) {
        probe_unsubclass(tabs);
    }
}

static void ccx_box_make(void)
{
    ccx_template_begin(ccx_box, sizeof(ccx_box),
                       DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 1, 30, 30,
                       150, 80, "Q100 box");
    ccx_template_item(WS_CHILD | WS_VISIBLE, 10, 10, 120, 8, 601, 0x0082, "Plain dialog");
}

static BOOL CALLBACK ccx_box_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

static void ccx_sheets(void)
{
    HWND box;
    RECT rect;

    probe_phase("ps_make");
    ccx_sheet = ccx_sheet_make("one");
    if (ccx_sheet != NULL) {
        ccx_sheet_named();
        ccx_pump(CCX_STEP_MS);
        ccx_current("made");
        ccx_select("setc1", 1);
        ccx_select("setc0", 0);
        ccx_sheet_unsubclass();
        ccx_sheet_gone("gone1");
    }

    if (!ccx_late("gone2")) {
        probe_phase("ps_make2");
        ccx_sheet = ccx_sheet_make("two");
        if (ccx_sheet != NULL) {
            probe_name_window(ccx_sheet, "s");
            ccx_pump(CCX_STEP_MS);
            probe_phase("ppaint");
            InvalidateRect(ccx_p, NULL, TRUE);
            UpdateWindow(ccx_p);
            ccx_pump(CCX_STEP_MS);
            ccx_sheet_gone("gone2");
        }
    }

    if (!ccx_late("gone3")) {
        probe_phase("ps_make3");
        ccx_sheet = ccx_sheet_make("three");
        if (ccx_sheet != NULL) {
            probe_name_window(ccx_sheet, "s");
            ccx_pump(CCX_STEP_MS);
            probe_phase("smove");
            GetWindowRect(ccx_sheet, &rect);
            SetWindowPos(ccx_sheet, NULL, rect.left + 20, rect.top + 20, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            ccx_pump(CCX_STEP_MS);
            ccx_sheet_gone("gone3");
        }
    }

    if (ccx_late("gone4")) {
        return;
    }
    probe_phase("box_make");
    ccx_box_make();
    box = CreateDialogIndirectParamA(ccx_instance, (LPCDLGTEMPLATE) ccx_box, ccx_p,
                                     (DLGPROC) ccx_box_proc, 0);
    probe_zero(&rect, sizeof(rect));
    if (box != NULL) {
        probe_name_window(box, "d");
        GetWindowRect(box, &rect);
    }
    probe_start("cls");
    probe_set("box", box);
    probe_rect("rc", &rect);
    probe_hex("cs", box != NULL ? (DWORD) GetClassLongA(box, GCL_STYLE) : 0);
    probe_end();
    ccx_pump(CCX_STEP_MS);
    if (box != NULL) {
        probe_phase("gone4");
        ccx_update_line("p0", ccx_p);
        DestroyWindow(box);
        ccx_update_line("p", ccx_p);
        ccx_pump(CCX_STEP_MS);
    }
    probe_forget_windows(1);
}

static void ccx_ccx(void)
{
    ccx_tracing = 1;
    ccx_delete_cases();
    if (!ccx_late("sheets")) {
        ccx_sheets();
    }
    ccx_tracing = 0;
}

/* ---- /tips: the moves that follow a window away from the pointer -------------------------- */

static void ccx_clear(void)
{
    ccx_moves = 0;
    ccx_cursors = 0;
    ccx_hits = 0;
    ccx_last_move = 0;
}

static void ccx_move_line(const char *name, HWND acted)
{
    probe_start("mv");
    probe_str("c", name);
    probe_u32("n", ccx_moves);
    probe_point("pt", (long) (short) LOWORD(ccx_last_move),
                (long) (short) HIWORD(ccx_last_move));
    probe_u32("sc", ccx_cursors);
    probe_u32("ht", ccx_hits);
    probe_s32("vis", acted != NULL && IsWindow(acted) ? (long) IsWindowVisible(acted) : -1);
    probe_end();
}

static void ccx_moved(const char *name, HWND acted)
{
    ccx_pump(CCX_MOVE_MS);
    ccx_move_line(name, acted);
    ccx_clear();
}

static HWND ccx_popup(const char *class_name, int x, int y)
{
    return CreateWindowExA(0, class_name, NULL, WS_POPUP | WS_BORDER, x, y, 150, 60, NULL, NULL,
                           ccx_instance, NULL);
}

static void ccx_tips(void)
{
    WNDCLASSA wc;
    TOOLINFOA tool;
    HWND popup;
    HWND kid;
    HWND saved;
    HWND tip;
    POINT rest;
    POINT check;
    HWND under;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = ccx_plain_proc;
    wc.hInstance = ccx_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = CCX_POPUP_CLASS;
    RegisterClassA(&wc);
    wc.style = CS_SAVEBITS;
    wc.lpszClassName = CCX_SAVED_CLASS;
    RegisterClassA(&wc);

    probe_phase("rest");
    rest.x = 300;
    rest.y = 150;
    ClientToScreen(ccx_p, &rest);
    probe_in_move(rest.x, rest.y);
    ccx_pump(CCX_MOVE_MS);
    check = rest;
    probe_quiet++;
    under = WindowFromPoint(check);
    probe_quiet--;
    probe_start("rest");
    probe_point("at", rest.x, rest.y);
    probe_window("wfp", under);
    probe_u32("own", (DWORD) probe_in_front());
    probe_end();
    ccx_move_line("rest", NULL);
    ccx_clear();
    ccx_pump(CCX_MOVE_MS);
    ccx_moved("still", NULL);

    popup = ccx_popup(CCX_POPUP_CLASS, 440, 360);
    kid = CreateWindowExA(0, CCX_POPUP_CLASS, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER, 20, 300, 100,
                          40, ccx_p, (HMENU) 7, ccx_instance, NULL);
    saved = ccx_popup(CCX_SAVED_CLASS, 440, 280);
    probe_start("made");
    probe_set("popup", popup);
    probe_set("kid", kid);
    probe_set("saved", saved);
    probe_end();
    ccx_moved("made", NULL);
    if (popup != NULL) {
        ShowWindow(popup, SW_SHOWNOACTIVATE);
        ccx_moved("pshow", popup);
        SetWindowPos(popup, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ccx_moved("pnoop", popup);
        SetWindowPos(popup, NULL, 460, 380, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ccx_moved("pmove", popup);
        ShowWindow(popup, SW_HIDE);
        ccx_moved("phide", popup);
        SetWindowPos(popup, HWND_TOP, 0, 0, 0, 0,
                     SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        ccx_moved("pswps", popup);
        SetWindowPos(popup, NULL, 0, 0, 0, 0,
                     SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ccx_moved("pswph", popup);
    }
    if (kid != NULL && !ccx_late("kid")) {
        ShowWindow(kid, SW_HIDE);
        ccx_moved("khide", kid);
        ShowWindow(kid, SW_SHOWNA);
        ccx_moved("kshow", kid);
    }
    if (saved != NULL && !ccx_late("saved")) {
        ShowWindow(saved, SW_SHOWNOACTIVATE);
        ccx_moved("sshow", saved);
        ShowWindow(saved, SW_HIDE);
        ccx_moved("shide", saved);
    }
    if (!ccx_late("paint")) {
        InvalidateRect(ccx_p, NULL, TRUE);
        UpdateWindow(ccx_p);
        ccx_moved("ppaint", ccx_p);
    }
    if (popup != NULL && !ccx_late("destroy")) {
        ShowWindow(popup, SW_SHOWNOACTIVATE);
        ccx_moved("pshow2", popup);
        DestroyWindow(popup);
        ccx_moved("pgone", popup);
        popup = NULL;
    }

    tip = probe_cc.module != NULL && !ccx_late("tip")
              ? CreateWindowExA(0, TOOLTIPS_CLASSA, NULL, WS_POPUP | TTS_ALWAYSTIP, CW_USEDEFAULT,
                                CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, ccx_p, NULL,
                                ccx_instance, NULL)
              : NULL;
    if (tip != NULL) {
        LRESULT added;

        probe_zero(&tool, sizeof(tool));
        tool.cbSize = TOOLINFOA_V1_SIZE;
        tool.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        tool.hwnd = ccx_p;
        tool.uId = 1;
        tool.lpszText = "Far tip";
        added = probe_ask(tip, TTM_ADDTOOLA, 0, (LPARAM) &tool);
        ccx_moved("tmade", tip);
        probe_ask(tip, TTM_TRACKPOSITION, 0, MAKELPARAM(450, 400));
        probe_ask(tip, TTM_TRACKACTIVATE, TRUE, (LPARAM) &tool);
        ccx_moved("tshow", tip);
        probe_ask(tip, TTM_TRACKACTIVATE, FALSE, (LPARAM) &tool);
        ccx_moved("thide", tip);
        probe_start("tip");
        probe_s32("add", (long) added);
        probe_end();
        DestroyWindow(tip);
        ccx_pump(100);
        ccx_clear();
    }
    if (saved != NULL) {
        DestroyWindow(saved);
    }
    if (kid != NULL) {
        DestroyWindow(kid);
    }
    probe_in_park();
    ccx_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    WNDCLASSA wc;
    int tips = probe_has_argument("/tips");
    const char *id = tips ? CCX_TIPS_ID : CCX_ID;
    int missing;

    probe_no_fault_box();
    probe_begin(id);
    probe_in_init(id);
    ccx_instance = GetModuleHandleA(NULL);
    ccx_started = GetTickCount();
    probe_env("start");
    probe_in_park();
    missing = probe_cc_bind(NULL);
    if (probe_cc.InitCommonControls != NULL) {
        probe_cc.InitCommonControls();
    }
    probe_start("icc");
    probe_s32("miss", missing);
    probe_u32("init", (DWORD) (probe_cc.InitCommonControls != NULL));
    probe_end();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = ccx_proc;
    wc.hInstance = ccx_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = CCX_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");
    ccx_p = CreateWindowExA(0, CCX_CLASS, id, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 600, 420,
                            NULL, NULL, ccx_instance, NULL);
    probe_check(ccx_p != NULL, "window");
    if (ccx_p != NULL) {
        probe_name_window(ccx_p, "p");
        SetForegroundWindow(ccx_p);
        ccx_pump(300);
        if (tips) {
            ccx_tips();
        } else {
            ccx_ccx();
        }
        probe_phase("end_p");
        probe_env("end");
        DestroyWindow(ccx_p);
        ccx_pump(100);
    }
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
