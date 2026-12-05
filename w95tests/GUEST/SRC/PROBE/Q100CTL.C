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
 * Statics, list boxes and combo boxes in the cases our controls settle by
 * rules no probe has measured yet. A windowed program; three entries share
 * it, each with its own trace:
 *
 *   Q100CTL (/ctl):
 *     - SS_NOTIFY on an SS_LEFT and an SS_ICON static, and both kinds
 *       without it: WM_NCHITTEST's answer, a click, a double-click and
 *       EnableWindow, with m's every message traced (STN_CLICKED and its
 *       kin, or the click passing to m). Ours answers HTCLIENT for SS_NOTIFY
 *       and tells nothing (controls.c:1085);
 *     - WM_CHARTOITEM from an owner-drawn list box without LBS_HASSTRINGS
 *       and with LBS_WANTKEYBOARDINPUT: what DefWindowProcA answers, what
 *       the list does with -1, -2 and an index, and what DefDlgProcA
 *       answers in a dialog whose procedure returns FALSE (B2; listbox.c:2130);
 *     - LBN_SELCHANGE for a key that moves nothing: Home, Up and Page Up on
 *       the first row, End, Down and Page Down on the last, a letter no row
 *       starts with, in a list that asks its parent (WM_VKEYTOITEM answered
 *       by DefWindowProcA and by -1), a plain one and an owner-drawn one
 *       (B2; ours notifies an owner-drawn list's every key, listbox.c:2460,
 *       and a plain list's only on a change);
 *   Q100LIST (/list):
 *     - a list box's vertical bar coming and going, and its horizontal bar,
 *       in a plain window, in one with WS_CLIPCHILDREN and in a dialog: who
 *       is erased and painted, and each window's update right after the
 *       call (listbox.c:859, PROVISIONAL: a plain window's WM_PAINT);
 *     - CBS_SIMPLE combo boxes as they are made, in the Font box's family
 *       list's style bits: owner-drawn with rows of one height at 100, 124
 *       and 130 pixels, rows of 20, with WS_VSCROLL, not owner-drawn (its
 *       style list's bits), variable, CBS_NOINTEGRALHEIGHT, one placed 150
 *       high later, and the family list's whole style in a dialog
 *       (combo.c:466, PROVISIONAL past Q86RISK's 124 cut to 116);
 *     - sorted lists of names with bytes past 0x7F: an LBS_SORT list, an
 *       owner-drawn one with strings and a CBS_SORT combo box, against the
 *       orders lstrcmpiA, lstrcmpA and CompareStringA give, and
 *       LB_FINDSTRING with accented capitals (the old Open box puts such a
 *       name first, open_box.c:132; is it every sorted list?);
 *   Q100DCLK (/dclk): SetDoubleClickTime given 0 and values round 5000 and
 *     past 65535, GetDoubleClickTime after each, the time put back
 *     (restored=1), WIN.INI's DoubleClickSpeed read before and after
 *     (scroll.c:478, PROVISIONAL: 0 sets back 500).
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 600x420) is the parent of every
 * control. Its own lines: hit, sx, chi, cdi, upd, cs, csk, srt, ord, fnd and
 * dc; m's messages are traced only in /ctl's statics and /list's bars.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define CTL_ID "Q100CTL"
#define CTL_LIST_ID "Q100LIST"
#define CTL_DCLK_ID "Q100DCLK"
#define CTL_CLASS "W95T_CTL"
#define CTL_CLASS2 "W95T_CTL2"
#define CTL_LATE_MS 30000
#define CTL_KEY_MS 150
#define CTL_STEP_MS 300
#define CTL_ITEMS 20
#define CTL_SORTED 16
#define CTL_SYSTIMER 0x0118

/* Newer than the VC++ 2.0 headers. */
#ifndef SS_NOTIFY
#define SS_NOTIFY 0x00000100L
#endif
#ifndef STN_CLICKED
#define STN_CLICKED 0
#define STN_DBLCLK 1
#define STN_ENABLE 2
#define STN_DISABLE 3
#endif

#define CTL_ID_LC 301
#define CTL_ID_LV 302
#define CTL_ID_LP 303
#define CTL_ID_LO 304
#define CTL_ID_DL 305
#define CTL_ID_SORT_LO 502
#define CTL_ID_FONTBOX 420
#define CTL_ID_ROWS20 407

/* What m answers WM_VKEYTOITEM and WM_CHARTOITEM with. */
#define CTL_DEF 0
#define CTL_M1 1
#define CTL_M2 2
#define CTL_IDX 3

static const char *const ctl_answer_names[4] = {"def", "m1", "m2", "idx"};

static HINSTANCE ctl_instance;
static DWORD ctl_started;
static HWND ctl_m;
static int ctl_tracing;
static DWORD ctl_template[128];
static WORD *ctl_at;

/* What m's lists asked and were told, since the counters were last cleared. */
static int ctl_vk_mode;
static int ctl_ch_mode;
static DWORD ctl_vk_count;
static LONG ctl_vk_answer;
static DWORD ctl_ch_count;
static DWORD ctl_ch_char;
static DWORD ctl_ch_caret;
static LONG ctl_ch_answer;
static DWORD ctl_selchanges;
static DWORD ctl_compares;
static DWORD ctl_dlgproc_seen;
static LONG ctl_dlg_answer;
static DWORD ctl_dlg_count;
static WNDPROC ctl_dlg_original;

/* ---- common ------------------------------------------------------------------- */

static int ctl_late(const char *what)
{
    if (GetTickCount() - ctl_started < CTL_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void ctl_pump_with(HWND dialog, DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (ctl_tracing && probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != CTL_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            if (dialog != NULL && IsDialogMessageA(dialog, &message)) {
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

static void ctl_pump(DWORD ms)
{
    ctl_pump_with(NULL, ms);
}

static void ctl_clear(void)
{
    ctl_vk_count = 0;
    ctl_vk_answer = 0;
    ctl_ch_count = 0;
    ctl_ch_char = 0;
    ctl_ch_caret = 0;
    ctl_ch_answer = 0;
    ctl_selchanges = 0;
    ctl_dlgproc_seen = 0;
    ctl_dlg_answer = 0;
    ctl_dlg_count = 0;
}

static void ctl_word(WORD value)
{
    *ctl_at++ = value;
}

static void ctl_dword(DWORD value)
{
    ctl_word(LOWORD(value));
    ctl_word(HIWORD(value));
}

static void ctl_wide(const char *text)
{
    while (*text != '\0') {
        ctl_word((WORD) (BYTE) *text);
        text++;
    }
    ctl_word(0);
}

/* A dialog template's header in MS Sans Serif 8; its items follow. */
static void ctl_template_begin(DWORD style, WORD count, WORD cx, WORD cy, const char *title)
{
    probe_zero(ctl_template, sizeof(ctl_template));
    ctl_at = (WORD *) ctl_template;
    ctl_dword(DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION | style);
    ctl_dword(0);
    ctl_word(count);
    ctl_word(150);
    ctl_word(110);
    ctl_word(cx);
    ctl_word(cy);
    ctl_word(0);
    ctl_word(0);
    ctl_wide(title);
    ctl_word(8);
    ctl_wide("MS Sans Serif");
}

static void ctl_template_item(DWORD style, WORD x, WORD y, WORD cx, WORD cy, WORD id,
                              WORD class_atom)
{
    if (((DWORD) ctl_at & 2) != 0) {
        ctl_word(0);
    }
    ctl_dword(WS_CHILD | WS_VISIBLE | style);
    ctl_dword(0);
    ctl_word(x);
    ctl_word(y);
    ctl_word(cx);
    ctl_word(cy);
    ctl_word(id);
    ctl_word(0xFFFF);
    ctl_word(class_atom);
    ctl_wide("");
    ctl_word(0);
}

static HWND ctl_child(const char *class_name, const char *text, DWORD style, int x, int y,
                      int width, int height, int id, HWND parent)
{
    return CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, width,
                           height, parent, (HMENU) id, ctl_instance, NULL);
}

static void ctl_fill_items(HWND list, int combo)
{
    char item[8];
    DWORD index;

    for (index = 0; index < CTL_ITEMS; index++) {
        lstrcpyA(item, "item 00");
        item[5] = (char) ('0' + index / 10);
        item[6] = (char) ('0' + index % 10);
        SendMessageA(list, combo ? CB_ADDSTRING : LB_ADDSTRING, 0, (LPARAM) item);
    }
}

/* ---- owner draw, keys and notices ------------------------------------------------ */

static void ctl_measure(MEASUREITEMSTRUCT *item)
{
    if (item->CtlID >= 400 && item->CtlID < 500) {
        /* The combo boxes keep the field's height as asked; their rows are 13, or 20. */
        if (item->itemID != (UINT) -1) {
            item->itemHeight = item->CtlID == CTL_ID_ROWS20 ? 20 : 13;
        }
    } else {
        item->itemHeight = 16;
    }
}

static void ctl_draw(const DRAWITEMSTRUCT *item)
{
    HBRUSH brush = CreateSolidBrush((item->itemState & ODS_SELECTED) ? RGB(0, 0, 128)
                                                                       : RGB(255, 255, 0));
    RECT rect = item->rcItem;

    FillRect(item->hDC, &rect, brush);
    DeleteObject(brush);
    if (item->itemState & ODS_FOCUS) {
        DrawFocusRect(item->hDC, &rect);
    }
}

/* A combo box's measure, on a line of its own: its id says which box. */
static void ctl_measure_line(const char *tag, const MEASUREITEMSTRUCT *item)
{
    probe_start(tag);
    probe_u32("id", item->CtlID);
    probe_s32("item", item->itemID == (UINT) -1 ? -1L : (item->itemID < 64 ? (long) item->itemID
                                                                            : 9999L));
    probe_u32("h", item->itemHeight);
    probe_end();
}

static LRESULT ctl_vkey(HWND window, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = ctl_vk_mode == CTL_M1 ? -1
                                           : DefWindowProcA(window, WM_VKEYTOITEM, wparam, lparam);

    ctl_vk_count++;
    ctl_vk_answer = (LONG) answer;
    return answer;
}

static LRESULT ctl_char(HWND window, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer;

    switch (ctl_ch_mode) {
        case CTL_M1:
            answer = -1;
            break;
        case CTL_M2:
            answer = -2;
            break;
        case CTL_IDX:
            answer = 5;
            break;
        default:
            answer = DefWindowProcA(window, WM_CHARTOITEM, wparam, lparam);
            break;
    }
    ctl_ch_count++;
    ctl_ch_char = LOWORD(wparam);
    ctl_ch_caret = HIWORD(wparam);
    ctl_ch_answer = (LONG) answer;
    return answer;
}

static LRESULT CALLBACK ctl_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = ctl_tracing && probe_quiet == 0 && message != WM_TIMER &&
                 message != CTL_SYSTIMER && message != WM_MEASUREITEM &&
                 message != WM_DRAWITEM && message != WM_COMPAREITEM;
    LRESULT result = 0;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    switch (message) {
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;
            int combo = item->CtlID >= 400 && item->CtlID < 500;

            if (combo) {
                ctl_measure_line("mi", item);
            }
            ctl_measure(item);
            if (combo) {
                ctl_measure_line("mi2", item);
            }
            result = TRUE;
            break;
        }

        case WM_DRAWITEM:
            ctl_draw((const DRAWITEMSTRUCT *) lparam);
            result = TRUE;
            break;

        case WM_COMPAREITEM: {
            const COMPAREITEMSTRUCT *item = (const COMPAREITEMSTRUCT *) lparam;

            ctl_compares++;
            result = item->itemData1 < item->itemData2 ? -1
                                                       : (item->itemData1 > item->itemData2);
            break;
        }

        case WM_VKEYTOITEM:
            result = ctl_vkey(window, wparam, lparam);
            break;

        case WM_CHARTOITEM:
            result = ctl_char(window, wparam, lparam);
            break;

        case WM_COMMAND:
            if (HIWORD(wparam) == LBN_SELCHANGE && GetDlgCtrlID((HWND) lparam) >= CTL_ID_LC &&
                GetDlgCtrlID((HWND) lparam) <= CTL_ID_LO) {
                ctl_selchanges++;
            }
            result = DefWindowProcA(window, message, wparam, lparam);
            break;

        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    if (traced) {
        probe_result(message, result);
    }
    probe_ms_leave();
    return result;
}

/*
 * The dialogs' procedure: owner draw answered, a list's WM_VKEYTOITEM -1 (the
 * dialog's answer to it is Q97USER3's), and WM_CHARTOITEM left to DefDlgProcA.
 */
static BOOL CALLBACK ctl_dlg_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    switch (message) {
        case WM_INITDIALOG:
            return TRUE;
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;
            int combo = item->CtlID >= 400 && item->CtlID < 500;

            if (combo) {
                ctl_measure_line("mi", item);
            }
            ctl_measure(item);
            if (combo) {
                ctl_measure_line("mi2", item);
            }
            return TRUE;
        }
        case WM_DRAWITEM:
            ctl_draw((const DRAWITEMSTRUCT *) lparam);
            return TRUE;
        case WM_VKEYTOITEM:
            ctl_vk_count++;
            return (BOOL) -1;
        case WM_CHARTOITEM:
            ctl_dlgproc_seen++;
            return FALSE;
        case WM_COMMAND:
            if (HIWORD(wparam) == LBN_SELCHANGE) {
                ctl_selchanges++;
            }
            return FALSE;
        default:
            return FALSE;
    }
}

/* A dialog's own procedure wrapped, to see what DefDlgProcA answered for a list's key. */
static LRESULT CALLBACK ctl_dlg_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer =
        CallWindowProcA((FARPROC) ctl_dlg_original, window, message, wparam, lparam);

    if (message == WM_CHARTOITEM) {
        ctl_dlg_count++;
        ctl_dlg_answer = (LONG) answer;
        ctl_ch_char = LOWORD(wparam);
        ctl_ch_caret = HIWORD(wparam);
    }
    return answer;
}

static HWND ctl_dialog(HWND owner)
{
    HWND dialog = CreateDialogIndirectParamA(ctl_instance, (LPCDLGTEMPLATE) ctl_template, owner,
                                             (DLGPROC) ctl_dlg_proc, 0);

    if (dialog != NULL) {
        ctl_dlg_original = (WNDPROC) SetWindowLongA(dialog, GWL_WNDPROC, (LONG) ctl_dlg_sub);
    }
    return dialog;
}

static void ctl_dialog_end(HWND dialog)
{
    if (dialog == NULL) {
        return;
    }
    SetWindowLongA(dialog, GWL_WNDPROC, (LONG) ctl_dlg_original);
    DestroyWindow(dialog);
    ctl_pump(100);
}

/* ---- /ctl: statics ------------------------------------------------------------------- */

static void ctl_center(HWND window, POINT *point)
{
    RECT rect;

    GetWindowRect(window, &rect);
    point->x = (rect.left + rect.right) / 2;
    point->y = (rect.top + rect.bottom) / 2;
}

/* The questions send WM_NCHITTEST, so they are asked quietly and before the line starts. */
static void ctl_hit_line(const char *name, HWND window)
{
    POINT point;
    POINT client;
    LRESULT answer;
    HWND from_point;
    HWND child;

    ctl_center(window, &point);
    answer = probe_ask(window, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y));
    client = point;
    ScreenToClient(ctl_m, &client);
    probe_quiet++;
    from_point = WindowFromPoint(point);
    child = ChildWindowFromPoint(ctl_m, client);
    probe_quiet--;
    probe_start("hit");
    probe_str("f", name);
    probe_s32("ht", (long) answer);
    probe_window("wfp", from_point);
    probe_window("cwfp", child);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_end();
}

static void ctl_statics(void)
{
    static const char *const names[4] = {"st1", "st2", "st3", "st4"};
    static const DWORD styles[4] = {SS_LEFT | SS_NOTIFY, SS_ICON | SS_NOTIFY, SS_LEFT, SS_ICON};
    static const char *const phases[4] = {"click1", "click2", "click3", "click4"};
    HWND statics[4];
    HICON icon = LoadIconA(NULL, IDI_ASTERISK);
    POINT point;
    DWORD index;

    probe_phase("st_make");
    for (index = 0; index < 4; index++) {
        int icon_kind = (styles[index] & SS_ICON) != 0;

        statics[index] = ctl_child("STATIC", icon_kind ? "" : "Notify text", styles[index],
                                   20 + (int) (index % 2) * 160, 20 + (int) (index / 2) * 50,
                                   icon_kind ? 32 : 120, icon_kind ? 32 : 20, 201 + (int) index,
                                   ctl_m);
        if (statics[index] != NULL) {
            probe_name_window(statics[index], names[index]);
            if (icon_kind && icon != NULL) {
                SendMessageA(statics[index], STM_SETICON, (WPARAM) icon, 0);
            }
        }
    }
    ctl_pump(CTL_STEP_MS);
    for (index = 0; index < 4; index++) {
        if (statics[index] != NULL) {
            ctl_hit_line(names[index], statics[index]);
        }
    }
    probe_trace_mouse(1);
    for (index = 0; index < 4; index++) {
        if (statics[index] == NULL || ctl_late(names[index])) {
            continue;
        }
        probe_phase(phases[index]);
        ctl_center(statics[index], &point);
        probe_in_click(point.x, point.y);
        ctl_pump(CTL_STEP_MS);
    }
    /* Past the double-click time since each static's own click. */
    ctl_pump(400);
    for (index = 0; index < 2; index++) {
        if (statics[index] == NULL || ctl_late("dbl")) {
            continue;
        }
        probe_phase(index == 0 ? "dbl1" : "dbl2");
        ctl_center(statics[index], &point);
        probe_in_dblclick(point.x, point.y);
        ctl_pump(CTL_STEP_MS);
    }
    probe_in_park();
    ctl_pump(100);
    probe_trace_mouse(0);
    if (statics[0] != NULL) {
        probe_phase("st_off");
        EnableWindow(statics[0], FALSE);
        ctl_pump(CTL_STEP_MS);
        probe_phase("st_on");
        EnableWindow(statics[0], TRUE);
        ctl_pump(CTL_STEP_MS);
    }
    probe_phase("st_gone");
    for (index = 0; index < 4; index++) {
        if (statics[index] != NULL) {
            DestroyWindow(statics[index]);
        }
    }
    ctl_pump(100);
    probe_forget_windows(1);
}

/* ---- /ctl: WM_CHARTOITEM ---------------------------------------------------------- */

static void ctl_list_state(HWND list, long *caret, long *selection, long *top)
{
    *caret = (long) probe_ask(list, LB_GETCARETINDEX, 0, 0);
    *selection = (long) probe_ask(list, LB_GETCURSEL, 0, 0);
    *top = (long) probe_ask(list, LB_GETTOPINDEX, 0, 0);
}

static void ctl_char_key(HWND list, const char *mode, BYTE vk, const char *key, int dialog)
{
    long caret;
    long selection;
    long top;

    ctl_clear();
    probe_in_key(vk);
    ctl_pump_with(dialog ? GetParent(list) : NULL, CTL_KEY_MS);
    ctl_list_state(list, &caret, &selection, &top);
    probe_start(dialog ? "cdi" : "chi");
    probe_str("m", mode);
    probe_str("k", key);
    probe_u32("n", dialog ? ctl_dlg_count : ctl_ch_count);
    probe_u32("ch", ctl_ch_char);
    probe_u32("car", ctl_ch_caret);
    probe_s32("ans", dialog ? ctl_dlg_answer : ctl_ch_answer);
    probe_u32("vk", ctl_vk_count);
    probe_s32("lc", caret);
    probe_s32("ls", selection);
    probe_u32("sc", ctl_selchanges);
    if (dialog) {
        probe_u32("dp", ctl_dlgproc_seen);
    }
    probe_end();
}

static void ctl_char_round(HWND list, int mode, int dialog)
{
    const char *name = dialog ? "dlg" : ctl_answer_names[mode];

    ctl_ch_mode = mode;
    ctl_vk_mode = CTL_M1;
    SendMessageA(list, LB_SETCURSEL, 2, 0);
    SetFocus(list);
    ctl_pump_with(dialog ? GetParent(list) : NULL, 80);
    probe_start("ch0");
    probe_str("m", name);
    probe_window("foc", GetFocus());
    probe_u32("own", (DWORD) probe_in_front());
    probe_s32("ls", (long) probe_ask(list, LB_GETCURSEL, 0, 0));
    probe_end();
    ctl_char_key(list, name, 'C', "c", dialog);
    ctl_char_key(list, name, '7', "7", dialog);
}

static void ctl_chartoitem(void)
{
    HWND list;
    HWND dialog;
    DWORD index;
    int mode;

    probe_phase("chars");
    list = ctl_child("LISTBOX", "",
                     WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
                         LBS_WANTKEYBOARDINPUT,
                     20, 120, 150, 100, CTL_ID_LC, ctl_m);
    probe_start("lc");
    probe_set("made", list);
    probe_end();
    if (list != NULL) {
        probe_name_window(list, "lc");
        for (index = 0; index < 10; index++) {
            SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) (100 + index));
        }
        for (mode = CTL_DEF; mode <= CTL_IDX; mode++) {
            if (ctl_late(ctl_answer_names[mode])) {
                break;
            }
            ctl_char_round(list, mode, 0);
        }
        DestroyWindow(list);
        ctl_pump(50);
    }
    if (ctl_late("chdlg")) {
        return;
    }
    ctl_template_begin(WS_VISIBLE, 1, 120, 90, "Q100 chars");
    ctl_template_item(WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
                          LBS_WANTKEYBOARDINPUT,
                      5, 5, 100, 70, CTL_ID_DL, 0x0083);
    dialog = ctl_dialog(ctl_m);
    list = dialog != NULL ? GetDlgItem(dialog, CTL_ID_DL) : NULL;
    probe_start("dlg");
    probe_set("made", dialog);
    probe_set("list", list);
    probe_end();
    if (list != NULL) {
        probe_name_window(dialog, "d");
        probe_name_window(list, "dl");
        for (index = 0; index < 10; index++) {
            SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) (100 + index));
        }
        SetForegroundWindow(dialog);
        ctl_char_round(list, CTL_DEF, 1);
    }
    ctl_dialog_end(dialog);
}

/* ---- /ctl: LBN_SELCHANGE for a key that moves nothing --------------------------------- */

typedef struct CtlKey
{
    BYTE vk;
    const char *name;
    int at_end;
} CtlKey;

/* Down from the first row moves, as a yardstick; every other key moves nothing. */
static const CtlKey ctl_still_keys[8] = {
    {VK_DOWN, "down0", 0}, {VK_HOME, "home", 0}, {VK_UP, "up", 0},      {VK_PRIOR, "pgup", 0},
    {'Z', "z", 0},         {VK_END, "end", 1},   {VK_DOWN, "down", 1}, {VK_NEXT, "pgdn", 1},
};

static void ctl_still_round(HWND list, const char *list_name, const char *mode)
{
    DWORD index;

    for (index = 0; index < 8; index++) {
        const CtlKey *key = &ctl_still_keys[index];
        long caret;
        long selection;
        long top;

        if (ctl_late(key->name)) {
            break;
        }
        SendMessageA(list, LB_SETCURSEL, key->at_end ? CTL_ITEMS - 1 : 0, 0);
        SetFocus(list);
        ctl_pump(60);
        ctl_list_state(list, &caret, &selection, &top);
        probe_start("sx0");
        probe_str("l", list_name);
        probe_str("k", key->name);
        probe_window("foc", GetFocus());
        probe_s32("lc", caret);
        probe_s32("ls", selection);
        probe_s32("lt", top);
        probe_end();
        ctl_clear();
        probe_in_key(key->vk);
        ctl_pump(CTL_KEY_MS);
        ctl_list_state(list, &caret, &selection, &top);
        probe_start("sx");
        probe_str("l", list_name);
        probe_str("m", mode);
        probe_str("k", key->name);
        probe_u32("vn", ctl_vk_count);
        probe_s32("va", ctl_vk_answer);
        probe_u32("cn", ctl_ch_count);
        probe_s32("lc", caret);
        probe_s32("ls", selection);
        probe_s32("lt", top);
        probe_u32("sc", ctl_selchanges);
        probe_end();
    }
}

static void ctl_still(void)
{
    HWND asking;
    HWND plain;
    HWND drawn;

    probe_phase("still");
    asking = ctl_child("LISTBOX", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_WANTKEYBOARDINPUT,
                       200, 120, 150, 100, CTL_ID_LV, ctl_m);
    plain = ctl_child("LISTBOX", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY, 380, 120, 150, 100,
                      CTL_ID_LP, ctl_m);
    drawn = ctl_child("LISTBOX", "",
                      WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                      380, 240, 150, 100, CTL_ID_LO, ctl_m);
    probe_start("still");
    probe_set("lv", asking);
    probe_set("lp", plain);
    probe_set("lo", drawn);
    probe_end();
    if (asking != NULL) {
        probe_name_window(asking, "lv");
        ctl_fill_items(asking, 0);
        ctl_vk_mode = CTL_DEF;
        ctl_still_round(asking, "lv", "def");
        ctl_vk_mode = CTL_M1;
        ctl_still_round(asking, "lv", "m1");
    }
    if (plain != NULL) {
        probe_name_window(plain, "lp");
        ctl_fill_items(plain, 0);
        ctl_still_round(plain, "lp", "-");
    }
    if (drawn != NULL) {
        probe_name_window(drawn, "lo");
        ctl_fill_items(drawn, 0);
        ctl_still_round(drawn, "lo", "-");
    }
    SetFocus(ctl_m);
    if (asking != NULL) {
        DestroyWindow(asking);
    }
    if (plain != NULL) {
        DestroyWindow(plain);
    }
    if (drawn != NULL) {
        DestroyWindow(drawn);
    }
    ctl_pump(100);
}

static void ctl_ctl(void)
{
    ctl_tracing = 1;
    ctl_statics();
    ctl_tracing = 0;
    if (!ctl_late("chartoitem")) {
        ctl_chartoitem();
    }
    probe_forget_windows(1);
    if (!ctl_late("still")) {
        ctl_still();
    }
}

/* ---- /list: bars -------------------------------------------------------------------- */

static void ctl_region_type(const char *key, HWND window)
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

/* What a window owes right after the call, before anything is dispatched. */
static void ctl_update_line(const char *name, HWND window)
{
    RECT rect;
    BOOL owed;

    if (window == NULL) {
        return;
    }
    probe_zero(&rect, sizeof(rect));
    owed = GetUpdateRect(window, &rect, FALSE);
    probe_start("upd");
    probe_str("f", name);
    probe_u32("owed", (DWORD) (owed != 0));
    probe_rect("ur", &rect);
    ctl_region_type("rt", window);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_end();
}

static HWND ctl_bar_list(HWND parent, int x, int y, int id, const char *name)
{
    HWND list = ctl_child("LISTBOX", "", WS_BORDER | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY, x, y,
                          150, 82, id, parent);

    if (list != NULL) {
        DWORD index;
        char item[8];

        for (index = 0; index < 5; index++) {
            lstrcpyA(item, "row 0");
            item[4] = (char) ('0' + index);
            SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) item);
        }
        probe_subclass(list, name);
    }
    return list;
}

/* One change of a bar: the call, both windows' updates at once, then the paints. */
static void ctl_bar_case(const char *phase, HWND parent, const char *parent_name, HWND list,
                         const char *list_name, UINT message, WPARAM wparam, LPARAM lparam,
                         HWND dialog)
{
    LRESULT answer;

    if (list == NULL || ctl_late(phase)) {
        return;
    }
    probe_phase(phase);
    answer = SendMessageA(list, message, wparam, lparam);
    probe_start("bar");
    probe_str("c", phase);
    probe_s32("r", (long) answer);
    probe_s32("n", (long) probe_ask(list, LB_GETCOUNT, 0, 0));
    probe_end();
    ctl_update_line(parent_name, parent);
    ctl_update_line(list_name, list);
    ctl_pump_with(dialog, CTL_STEP_MS);
}

static void ctl_bars(void)
{
    WNDCLASSA wc;
    HWND list;
    HWND clipping;
    HWND clipped_list;
    HWND dialog;
    HWND dialog_list;

    probe_phase("bars");
    ctl_tracing = 1;
    list = ctl_bar_list(ctl_m, 20, 20, 601, "lb1");
    ctl_pump(CTL_STEP_MS);
    ctl_bar_case("v_on", ctl_m, "m", list, "lb1", LB_ADDSTRING, 0, (LPARAM) "row 5", NULL);
    ctl_bar_case("v_off", ctl_m, "m", list, "lb1", LB_DELETESTRING, 5, 0, NULL);
    ctl_bar_case("h_on", ctl_m, "m", list, "lb1", LB_SETHORIZONTALEXTENT, 400, 0, NULL);
    ctl_bar_case("h_off", ctl_m, "m", list, "lb1", LB_SETHORIZONTALEXTENT, 0, 0, NULL);
    if (list != NULL) {
        probe_unsubclass(list);
        DestroyWindow(list);
        ctl_pump(100);
    }

    probe_phase("clip");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = (WNDPROC) ctl_proc;
    wc.hInstance = ctl_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = CTL_CLASS2;
    RegisterClassA(&wc);
    clipping = CreateWindowExA(0, CTL_CLASS2, "Q100 clip",
                               WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 300, 60, 250,
                               200, NULL, NULL, ctl_instance, NULL);
    clipped_list = NULL;
    if (clipping != NULL) {
        probe_name_window(clipping, "m2");
        clipped_list = ctl_bar_list(clipping, 20, 20, 602, "lb2");
        ctl_pump(CTL_STEP_MS);
        ctl_bar_case("c_on", clipping, "m2", clipped_list, "lb2", LB_ADDSTRING, 0,
                     (LPARAM) "row 5", NULL);
        if (clipped_list != NULL) {
            probe_unsubclass(clipped_list);
        }
        DestroyWindow(clipping);
        ctl_pump(100);
    }

    probe_phase("dlgbar");
    ctl_template_begin(0, 0, 160, 100, "Q100 bars");
    dialog = ctl_dialog(ctl_m);
    dialog_list = NULL;
    if (dialog != NULL) {
        probe_subclass(dialog, "d");
        ShowWindow(dialog, SW_SHOW);
        dialog_list = ctl_bar_list(dialog, 20, 20, 603, "lb3");
        ctl_pump_with(dialog, CTL_STEP_MS);
        ctl_bar_case("d_on", dialog, "d", dialog_list, "lb3", LB_ADDSTRING, 0, (LPARAM) "row 5",
                     dialog);
        ctl_bar_case("d_off", dialog, "d", dialog_list, "lb3", LB_DELETESTRING, 5, 0, dialog);
        if (dialog_list != NULL) {
            probe_unsubclass(dialog_list);
        }
        probe_unsubclass(dialog);
    }
    ctl_dialog_end(dialog);
    ctl_tracing = 0;
    probe_forget_windows(1);
}

/* ---- /list: CBS_SIMPLE as made ---------------------------------------------------------- */

typedef struct CtlSimple
{
    const char *name;
    int id;
    DWORD style;
    int height;
} CtlSimple;

/*
 * The Font box's family list is CBS_SIMPLE with these bits (0x0B51, no
 * WS_VSCROLL); its style list, which the box draws, is 0x0A01 (Q86RISK).
 */
#define CTL_FONT_BITS (CBS_DISABLENOSCROLL | CBS_HASSTRINGS | CBS_SORT | CBS_AUTOHSCROLL)

static const CtlSimple ctl_simples[] = {
    {"s100", 401, CTL_FONT_BITS | CBS_OWNERDRAWFIXED, 100},
    {"s124", 402, CTL_FONT_BITS | CBS_OWNERDRAWFIXED, 124},
    {"s130", 403, CTL_FONT_BITS | CBS_OWNERDRAWFIXED, 130},
    {"p124", 404, CBS_DISABLENOSCROLL | CBS_HASSTRINGS, 124},
    {"v124", 405, CTL_FONT_BITS | CBS_OWNERDRAWVARIABLE, 124},
    {"n124", 406, CTL_FONT_BITS | CBS_OWNERDRAWFIXED | CBS_NOINTEGRALHEIGHT, 124},
    {"r124", CTL_ID_ROWS20, CTL_FONT_BITS | CBS_OWNERDRAWFIXED, 124},
    {"w124", 408, CTL_FONT_BITS | CBS_OWNERDRAWFIXED | WS_VSCROLL, 124},
};

#define CTL_SIMPLES (sizeof(ctl_simples) / sizeof(ctl_simples[0]))

/* A CBS_SIMPLE box's size, its parts' rectangles in it and its heights as it answers them. */
static void ctl_simple_line(const char *tag, const char *name, HWND combo)
{
    RECT rect;
    RECT part;
    HWND child;
    long edit_height = -1;
    long list_top = -1;
    long list_height = -1;
    long field;
    long row;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(combo, &rect);
    for (child = GetWindow(combo, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        char class_name[16];

        probe_zero(class_name, sizeof(class_name));
        GetClassNameA(child, class_name, sizeof(class_name) - 1);
        GetWindowRect(child, &part);
        if (lstrcmpiA(class_name, "Edit") == 0) {
            edit_height = part.bottom - part.top;
        } else if (lstrcmpiA(class_name, "ComboLBox") == 0) {
            list_top = part.top - rect.top;
            list_height = part.bottom - part.top;
        }
    }
    field = (long) SendMessageA(combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0);
    row = (long) SendMessageA(combo, CB_GETITEMHEIGHT, 0, 0);
    probe_start(tag);
    probe_str("f", name);
    probe_s32("h", rect.bottom - rect.top);
    probe_s32("fh", field);
    probe_s32("ih", row);
    probe_s32("eh", edit_height);
    probe_s32("lt", list_top);
    probe_s32("lh", list_height);
    probe_end();
}

static void ctl_simple(void)
{
    HWND made[CTL_SIMPLES];
    HWND dialog;
    HWND fontbox;
    DWORD index;

    probe_phase("simple");
    for (index = 0; index < CTL_SIMPLES; index++) {
        const CtlSimple *simple = &ctl_simples[index];

        made[index] = ctl_child("COMBOBOX", "", CBS_SIMPLE | WS_TABSTOP | simple->style,
                                10 + (int) (index % 4) * 145, 10 + (int) (index / 4) * 170, 135,
                                simple->height, simple->id, ctl_m);
        if (made[index] == NULL) {
            probe_start("cs");
            probe_str("f", simple->name);
            probe_str("made", "null");
            probe_end();
            continue;
        }
        ctl_simple_line("cs", simple->name, made[index]);
    }
    if (made[1] != NULL) {
        SetWindowPos(made[1], NULL, 0, 0, 135, 150, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        ctl_simple_line("cs2", "s124", made[1]);
        ctl_fill_items(made[1], 1);
        ctl_simple_line("cs3", "s124", made[1]);
    }
    ctl_pump(CTL_STEP_MS);
    for (index = 0; index < CTL_SIMPLES; index++) {
        if (made[index] != NULL) {
            DestroyWindow(made[index]);
        }
    }
    ctl_pump(100);

    /* COMDLG32's Font box's family list, its own style, made in a dialog. */
    ctl_template_begin(WS_VISIBLE, 0, 180, 120, "Q100 font");
    dialog = ctl_dialog(ctl_m);
    fontbox = dialog != NULL
                  ? CreateWindowExA(WS_EX_NOPARENTNOTIFY, "COMBOBOX", "", 0x50010B51UL, 11, 26, 147,
                                    124, dialog, (HMENU) CTL_ID_FONTBOX, ctl_instance, NULL)
                  : NULL;
    if (fontbox != NULL) {
        ctl_simple_line("csd", "font", fontbox);
    } else {
        probe_start("csd");
        probe_set("made", dialog);
        probe_str("box", "null");
        probe_end();
    }
    ctl_dialog_end(dialog);
}

/* ---- /list: sorted lists past ASCII ------------------------------------------------------- */

/* Each name once; a hex escape never runs into a following hex digit. */
static const char *const ctl_names[CTL_SORTED] = {
    "b",  "B",    "a",     "_u",          "~t", "1",  "\xE9t\xE9", "\xC9T\xC9",
    "\x80x", "\xFFy", "z", "Zeta", "\xE0", "ab", "aB", "Ab",
};

static int ctl_same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

static long ctl_source_index(const char *text)
{
    long index;

    for (index = 0; index < CTL_SORTED; index++) {
        if (ctl_same(text, ctl_names[index])) {
            return index;
        }
    }
    return -1;
}

/* Up to eight numbers, comma-separated: at most 23 characters. */
static void ctl_index_field(const char *key, const long *values, DWORD count)
{
    char text[32];
    DWORD used = 0;
    DWORD index;

    for (index = 0; index < count && index < 8; index++) {
        long value = values[index];

        if (index != 0) {
            text[used++] = ',';
        }
        if (value < 0) {
            text[used++] = '-';
            value = -value;
        }
        if (value >= 10) {
            text[used++] = (char) ('0' + (value / 10) % 10);
        }
        text[used++] = (char) ('0' + value % 10);
    }
    text[used] = '\0';
    probe_str(key, text);
}

static void ctl_order_line(const char *tag, const char *by, const long *order)
{
    probe_start(tag);
    probe_str("by", by);
    ctl_index_field("o1", order, 8);
    ctl_index_field("o2", order + 8, 8);
    probe_end();
}

/* What a sorted list or combo box holds, as indices of the names given. */
static void ctl_read_sorted(const char *by, HWND window, int combo)
{
    long order[CTL_SORTED];
    char text[16];
    long count = (long) SendMessageA(window, combo ? CB_GETCOUNT : LB_GETCOUNT, 0, 0);
    long index;

    for (index = 0; index < CTL_SORTED; index++) {
        order[index] = -1;
        if (index < count) {
            probe_zero(text, sizeof(text));
            if (SendMessageA(window, combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN, (WPARAM) index, 0) <
                (LRESULT) sizeof(text)) {
                SendMessageA(window, combo ? CB_GETLBTEXT : LB_GETTEXT, (WPARAM) index,
                             (LPARAM) text);
                order[index] = ctl_source_index(text);
            }
        }
    }
    ctl_order_line("srt", by, order);
}

typedef int (*CtlCompare)(const char *left, const char *right);

static int ctl_cmpi(const char *left, const char *right)
{
    return lstrcmpiA(left, right);
}

static int ctl_cmp(const char *left, const char *right)
{
    return lstrcmpA(left, right);
}

static int ctl_cs(const char *left, const char *right)
{
    return CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE, left, -1, right, -1) - 2;
}

/* The names in the order a compare puts them, inserted one at a time as a list would. */
static void ctl_function_order(const char *by, CtlCompare compare)
{
    long order[CTL_SORTED];
    long count = 0;
    long index;
    long at;
    long move;

    for (index = 0; index < CTL_SORTED; index++) {
        for (at = 0; at < count; at++) {
            if (compare(ctl_names[index], ctl_names[order[at]]) < 0) {
                break;
            }
        }
        for (move = count; move > at; move--) {
            order[move] = order[move - 1];
        }
        order[at] = index;
        count++;
    }
    ctl_order_line("ord", by, order);
}

static void ctl_find(HWND list, const char *key, UINT message, const char *text)
{
    LRESULT found = SendMessageA(list, message, (WPARAM) -1, (LPARAM) text);
    char item[16];

    probe_zero(item, sizeof(item));
    if (found >= 0 &&
        SendMessageA(list, LB_GETTEXTLEN, (WPARAM) found, 0) < (LRESULT) sizeof(item)) {
        SendMessageA(list, LB_GETTEXT, (WPARAM) found, (LPARAM) item);
    }
    probe_start("fnd");
    probe_str("q", key);
    probe_s32("at", (long) found);
    probe_s32("src", found >= 0 ? ctl_source_index(item) : -1);
    probe_end();
}

static void ctl_sorted(void)
{
    HWND plain;
    HWND drawn;
    HWND combo;
    DWORD index;

    probe_phase("sorted");
    plain = ctl_child("LISTBOX", "", WS_BORDER | WS_VSCROLL | LBS_SORT, 10, 10, 140, 200, 501,
                      ctl_m);
    drawn = ctl_child("LISTBOX", "",
                      WS_BORDER | WS_VSCROLL | LBS_SORT | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 160,
                      10, 140, 200, CTL_ID_SORT_LO, ctl_m);
    combo = ctl_child("COMBOBOX", "", WS_VSCROLL | CBS_DROPDOWNLIST | CBS_SORT, 310, 10, 140, 200,
                      503, ctl_m);
    ctl_compares = 0;
    for (index = 0; index < CTL_SORTED; index++) {
        if (plain != NULL) {
            SendMessageA(plain, LB_ADDSTRING, 0, (LPARAM) ctl_names[index]);
        }
        if (drawn != NULL) {
            SendMessageA(drawn, LB_ADDSTRING, 0, (LPARAM) ctl_names[index]);
        }
        if (combo != NULL) {
            SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) ctl_names[index]);
        }
    }
    probe_start("srt0");
    probe_set("lb", plain);
    probe_set("lo", drawn);
    probe_set("cb", combo);
    probe_u32("cmp", ctl_compares);
    probe_hex("lcid", (DWORD) GetUserDefaultLCID());
    probe_end();
    if (plain != NULL) {
        ctl_read_sorted("lb", plain, 0);
    }
    if (drawn != NULL) {
        ctl_read_sorted("lo", drawn, 0);
    }
    if (combo != NULL) {
        ctl_read_sorted("cb", combo, 1);
    }
    ctl_function_order("cmpi", ctl_cmpi);
    ctl_function_order("cmp", ctl_cmp);
    ctl_function_order("cs", ctl_cs);
    if (plain != NULL) {
        ctl_find(plain, "E9", LB_FINDSTRING, "\xE9");
        ctl_find(plain, "C9", LB_FINDSTRING, "\xC9");
        ctl_find(plain, "e", LB_FINDSTRING, "e");
        ctl_find(plain, "C9TC9", LB_FINDSTRINGEXACT, "\xC9T\xC9");
        ctl_find(plain, "E9tE9", LB_FINDSTRINGEXACT, "\xE9t\xE9");
        ctl_find(plain, "E0", LB_FINDSTRINGEXACT, "\xE0");
        ctl_find(plain, "C0", LB_FINDSTRINGEXACT, "\xC0");
        ctl_find(plain, "zeta", LB_FINDSTRINGEXACT, "zeta");
    }
    if (plain != NULL) {
        DestroyWindow(plain);
    }
    if (drawn != NULL) {
        DestroyWindow(drawn);
    }
    if (combo != NULL) {
        DestroyWindow(combo);
    }
    ctl_pump(100);
}

static void ctl_lists(void)
{
    ctl_bars();
    if (!ctl_late("simple")) {
        ctl_simple();
    }
    if (!ctl_late("sorted")) {
        ctl_sorted();
    }
}

/* ---- /dclk ------------------------------------------------------------------------ */

static void ctl_profile(char *text, DWORD size)
{
    probe_zero(text, size);
    GetProfileStringA("windows", "DoubleClickSpeed", "-", text, size - 1);
}

static void ctl_dclk(void)
{
    static const DWORD values[10] = {0, 1, 250, 4999, 5000, 5001, 32767, 65535, 65536, 70000};
    char before[24];
    char after[24];
    UINT original = GetDoubleClickTime();
    UINT now;
    DWORD index;

    probe_phase("dclk");
    ctl_profile(before, sizeof(before));
    probe_start("dc0");
    probe_u32("t", original);
    probe_str("ini", before);
    probe_end();
    for (index = 0; index < 10; index++) {
        BOOL answer;

        SetLastError(0x5A5A);
        answer = SetDoubleClickTime((UINT) values[index]);
        probe_start("dc");
        probe_u32("v", values[index]);
        probe_u32("r", (DWORD) answer);
        probe_hex("err", GetLastError());
        probe_u32("g", GetDoubleClickTime());
        probe_end();
    }
    SetDoubleClickTime(original);
    now = GetDoubleClickTime();
    ctl_profile(after, sizeof(after));
    probe_start("dc1");
    probe_u32("t", now);
    probe_u32("restored", (DWORD) (now == original));
    probe_str("ini", after);
    probe_u32("same", (DWORD) ctl_same(before, after));
    probe_end();
    probe_check(now == original, "restored");
}

/* ---- the entry ---------------------------------------------------------------------- */

typedef struct CtlMode
{
    const char *word;
    const char *id;
    void (*run)(void);
} CtlMode;

/* No word holds another. */
static const CtlMode ctl_modes[] = {
    {"/list", CTL_LIST_ID, ctl_lists},
    {"/dclk", CTL_DCLK_ID, ctl_dclk},
    {"/ctl", CTL_ID, ctl_ctl},
};

void w95t_entry(void)
{
    WNDCLASSA wc;
    void (*run)(void) = ctl_ctl;
    const char *id = CTL_ID;
    DWORD index;

    probe_no_fault_box();
    for (index = 0; index < sizeof(ctl_modes) / sizeof(ctl_modes[0]); index++) {
        if (probe_has_argument(ctl_modes[index].word)) {
            run = ctl_modes[index].run;
            id = ctl_modes[index].id;
            break;
        }
    }
    probe_begin(id);
    probe_in_init(id);
    ctl_instance = GetModuleHandleA(NULL);
    ctl_started = GetTickCount();
    probe_env("start");
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = ctl_proc;
    wc.hInstance = ctl_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = CTL_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");
    ctl_m = CreateWindowExA(0, CTL_CLASS, id, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 600, 420,
                            NULL, NULL, ctl_instance, NULL);
    probe_check(ctl_m != NULL, "window");
    if (ctl_m != NULL) {
        probe_name_window(ctl_m, "m");
        SetForegroundWindow(ctl_m);
        ctl_pump(200);
        run();
        probe_phase("end_m");
        probe_env("end");
        DestroyWindow(ctl_m);
        ctl_pump(100);
    }
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
