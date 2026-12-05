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
 * Where the focus goes, for the rules comctl32-complex and the regedit and
 * comdlg32 groups wrote where no trace reached. One entry, Q100FOC (/foc):
 *
 *   - hidfocus: SetFocus on a hidden child and the keys it then gets; the
 *     focused child hidden by ShowWindow and by SWP_HIDEWINDOW (where the
 *     focus is after, who gets the keys); SetFocus on a hidden top-level
 *     window;
 *   - nofocus: a shown modeless dialog whose WM_INITDIALOG answered FALSE and
 *     set no focus, with the focus then taken away: the focus after
 *     SetForegroundWindow brings it back, and after a click on its caption;
 *   - dsctl: dialogs made by CreateDialogIndirectParamA with DS_CONTROL and
 *     WS_CHILD, shown and hidden, WS_CHILD alone, DS_CONTROL on a popup, both
 *     inside a hidden parent, and a plain popup dialog: WM_INITDIALOG's
 *     wParam (the control it names) and the focus after;
 *   - enddis: EndDialog with the owner disabled by the program before
 *     DialogBoxIndirectParamA, enabled, and disabled by the dialog's own
 *     procedure: who is active, in front and focused after the call, and
 *     whether the owner is enabled;
 *   - nofocbox: a modal dialog whose WM_INITDIALOG answers FALSE, TRUE, and
 *     FALSE after giving the focus to its second control: every message its
 *     procedure gets, in order, to its owner's first WM_ENTERIDLE, the focus
 *     there and DM_GETDEFID's answer;
 *   - actfocus: SetActiveWindow and SetForegroundWindow on a window whose
 *     procedure keeps WM_ACTIVATE from DefWindowProcA, on one that does not,
 *     and on a hidden one, the focus in a third window's child before: where
 *     the focus is after.
 * Only this program's windows are activated, and a key goes out only while
 * one of them is in front.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q100F_ID "Q100FOC"
#define Q100F_CLASS "W95T_Q100F"
#define Q100F_SENTINEL 0xC100UL
#define Q100F_BUTTON_ID 201
#define Q100F_EDIT_ID 202
#define Q100F_END (WM_USER + 0x41)

#ifndef DS_CONTROL
#define DS_CONTROL 0x0400L
#endif
#ifndef DS_SETFONT
#define DS_SETFONT 0x40L
#endif
#ifndef DS_3DLOOK
#define DS_3DLOOK 0x0004L
#endif
#ifndef DM_GETDEFID
#define DM_GETDEFID (WM_USER + 0)
#endif

static HINSTANCE q100f_instance;
static HWND q100f_main;
static int q100f_tracing;
static DWORD q100f_template[128];
static WORD *q100f_at;

/* Windows whose procedure does something besides tracing. */
static HWND q100f_swallow_activate;

/* What a dialog's WM_INITDIALOG was handed, and how its procedure answers. */
static long q100f_init_id;
static DWORD q100f_init_count;
static int q100f_init_answer;
static int q100f_init_focus;
static int q100f_init_disable;
static HWND q100f_init_owner;
static int q100f_trace_dialog;

/* The owner's first WM_ENTERIDLE in a modal dialog. */
static int q100f_idle_seen;
static long q100f_idle_focus;
static DWORD q100f_idle_defid;

/* ---- helpers ------------------------------------------------------------------------- */

static void q100f_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

/* A control of @p dialog by its id, the dialog itself, or a name the probe gave. */
static long q100f_control_id(HWND dialog, HWND window)
{
    if (window == NULL) {
        return 0;
    }
    if (window == dialog) {
        return -2;
    }
    if (dialog != NULL && GetParent(window) == dialog) {
        return (long) GetDlgCtrlID(window);
    }
    return -1;
}

static void q100f_focus_key(const char *key, HWND dialog, HWND focus)
{
    long id = q100f_control_id(dialog, focus);

    if (id > 0) {
        probe_s32(key, id);
    } else if (id == -2) {
        probe_str(key, "dlg");
    } else {
        probe_window(key, focus);
    }
}

static LRESULT CALLBACK q100f_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;
    HWND dialog;

    if (q100f_tracing && probe_quiet == 0 && message != WM_TIMER) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_ACTIVATE && window == q100f_swallow_activate && window != NULL) {
        probe_ms_leave();
        return 0;
    }
    if (message == WM_ENTERIDLE && wparam == MSGF_DIALOGBOX && !q100f_idle_seen) {
        dialog = (HWND) lparam;
        q100f_idle_seen = 1;
        q100f_idle_focus = q100f_control_id(dialog, GetFocus());
        q100f_idle_defid = (DWORD) SendMessageA(dialog, DM_GETDEFID, 0, 0);
        EndDialog(dialog, 3);
    }
    if (message == WM_CLOSE) {
        probe_ms_leave();
        return 0;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static HWND q100f_window(const char *name, DWORD style, HWND parent, long x, long y, long cx,
                         long cy)
{
    HWND window = CreateWindowExA(0, Q100F_CLASS, name, style, x, y, cx, cy, parent, NULL,
                                  q100f_instance, NULL);

    if (window != NULL) {
        probe_name_window(window, name);
    }
    return window;
}

static void q100f_word(WORD value)
{
    *q100f_at++ = value;
}

static void q100f_dword(DWORD value)
{
    q100f_word(LOWORD(value));
    q100f_word(HIWORD(value));
}

static void q100f_wide(const char *text)
{
    while (*text != '\0') {
        q100f_word((WORD) (BYTE) *text);
        text++;
    }
    q100f_word(0);
}

static void q100f_item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD atom,
                       const char *text)
{
    if (((DWORD) q100f_at & 2) != 0) {
        q100f_word(0);
    }
    q100f_dword(style);
    q100f_dword(0);
    q100f_word((WORD) x);
    q100f_word((WORD) y);
    q100f_word((WORD) cx);
    q100f_word((WORD) cy);
    q100f_word(id);
    q100f_word(0xFFFF);
    q100f_word(atom);
    q100f_wide(text);
    q100f_word(0);
}

/* A dialog of MS Sans Serif 8 with a push button and an edit, each a tab stop. */
static LPCDLGTEMPLATE q100f_template_of(DWORD style, const char *title)
{
    probe_zero(q100f_template, sizeof(q100f_template));
    q100f_at = (WORD *) q100f_template;
    q100f_dword(style | DS_SETFONT);
    q100f_dword(0);
    q100f_word(2);
    q100f_word(10);
    q100f_word(10);
    q100f_word(140);
    q100f_word(60);
    q100f_word(0);
    q100f_word(0);
    q100f_wide(title);
    q100f_word(8);
    q100f_wide("MS Sans Serif");
    q100f_item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 10, 10, 50, 14, Q100F_BUTTON_ID,
               0x0080, "Push");
    q100f_item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 10, 30, 80, 12,
               Q100F_EDIT_ID, 0x0081, "");
    return (LPCDLGTEMPLATE) q100f_template;
}

static BOOL CALLBACK q100f_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    BOOL answer = FALSE;

    if (q100f_trace_dialog && q100f_tracing && probe_quiet == 0 && message != WM_TIMER) {
        probe_name_window(dialog, "d");
        probe_trace_x(kind, dialog, message, wparam, lparam);
    }
    if (message == WM_INITDIALOG) {
        q100f_init_count++;
        q100f_init_id = q100f_control_id(dialog, (HWND) wparam);
        if (q100f_init_focus) {
            SetFocus(GetDlgItem(dialog, Q100F_EDIT_ID));
        }
        if (q100f_init_disable && q100f_init_owner != NULL) {
            EnableWindow(q100f_init_owner, FALSE);
        }
        if (q100f_init_disable || q100f_init_owner != NULL) {
            PostMessageA(dialog, Q100F_END, 0, 0);
        }
        answer = q100f_init_answer ? TRUE : FALSE;
    } else if (message == Q100F_END) {
        EndDialog(dialog, 7);
        answer = TRUE;
    } else if (message == WM_COMMAND && LOWORD(wparam) == IDCANCEL) {
        /* The watchdog's Escape, should a modal one never end. */
        EndDialog(dialog, 2);
        answer = TRUE;
    }
    probe_ms_leave();
    return answer;
}

static void q100f_where(const char *tag, const char *what, HWND dialog)
{
    HWND focus = GetFocus();
    HWND active = GetActiveWindow();
    HWND front = GetForegroundWindow();

    probe_start(tag);
    probe_str("c", what);
    q100f_focus_key("foc", dialog, focus);
    probe_window("act", active);
    probe_window("fg", front);
    probe_end();
}

/* ---- the focus on hidden windows --------------------------------------------------------- */

static void q100f_phase_hidden(void)
{
    HWND frame;
    HWND shown;
    HWND hidden;
    HWND top;
    HWND answer;

    probe_forget_windows(1);
    frame = q100f_window("f", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 40, 40, 260, 180);
    shown = q100f_window("e1", WS_CHILD | WS_VISIBLE, frame, 10, 10, 80, 30);
    hidden = q100f_window("h1", WS_CHILD, frame, 100, 10, 80, 30);
    top = q100f_window("t", WS_OVERLAPPEDWINDOW, NULL, 320, 40, 200, 150);
    SetForegroundWindow(frame);
    SetFocus(shown);
    q100f_pump(150);
    q100f_tracing = 1;

    probe_phase("hf_set");
    answer = SetFocus(hidden);
    probe_start("hf");
    probe_str("c", "set_hidden");
    probe_window("r", answer);
    probe_end();
    q100f_where("hfw", "set_hidden", NULL);
    probe_phase("hf_keys");
    probe_in_key('K');
    q100f_pump(150);

    probe_phase("hf_hide");
    SetFocus(shown);
    ShowWindow(shown, SW_HIDE);
    q100f_pump(80);
    q100f_where("hfw", "hidden_show", NULL);
    probe_in_key('L');
    q100f_pump(150);

    probe_phase("hf_swp");
    ShowWindow(shown, SW_SHOW);
    SetFocus(shown);
    SetWindowPos(shown, NULL, 0, 0, 0, 0,
                 SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q100f_pump(80);
    q100f_where("hfw", "hidden_swp", NULL);
    probe_in_key('M');
    q100f_pump(150);

    probe_phase("hf_top");
    ShowWindow(shown, SW_SHOW);
    SetFocus(shown);
    answer = SetFocus(top);
    q100f_pump(80);
    probe_start("hf");
    probe_str("c", "set_top");
    probe_window("r", answer);
    probe_u32("v", (DWORD) IsWindowVisible(top));
    probe_end();
    q100f_where("hfw", "set_top", NULL);
    probe_in_key('N');
    q100f_pump(150);
    q100f_tracing = 0;
    DestroyWindow(top);
    DestroyWindow(frame);
    q100f_pump(100);
}

/* ---- a shown dialog with no focused control ------------------------------------------------- */

static void q100f_phase_nofocus(void)
{
    HWND frame;
    HWND dialog;
    RECT rect;

    probe_forget_windows(1);
    frame = q100f_window("f", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 40, 40, 260, 180);
    SetForegroundWindow(frame);
    q100f_pump(100);
    q100f_tracing = 1;
    probe_phase("nf_make");
    q100f_init_answer = 0;
    q100f_init_focus = 0;
    q100f_init_owner = NULL;
    q100f_init_disable = 0;
    q100f_trace_dialog = 1;
    dialog = CreateDialogIndirectParamA(
        q100f_instance,
        q100f_template_of(DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, "nf"),
        frame, (DLGPROC) q100f_dialog_proc, 0);
    if (dialog == NULL) {
        q100f_tracing = 0;
        probe_start("nf");
        probe_str("dlg", "null");
        probe_end();
        DestroyWindow(frame);
        return;
    }
    probe_name_window(dialog, "d");
    q100f_pump(100);
    q100f_where("nf", "made", dialog);
    SetFocus(NULL);
    q100f_where("nf", "none", dialog);

    probe_phase("nf_fg");
    SetActiveWindow(frame);
    q100f_pump(100);
    SetForegroundWindow(dialog);
    q100f_pump(150);
    q100f_where("nf", "fg", dialog);

    probe_phase("nf_click");
    SetFocus(NULL);
    SetActiveWindow(frame);
    q100f_pump(100);
    GetWindowRect(dialog, &rect);
    probe_trace_mouse(1);
    probe_in_click(rect.left + 40, rect.top + 10);
    q100f_pump(200);
    probe_trace_mouse(0);
    q100f_where("nf", "click", dialog);
    q100f_tracing = 0;
    q100f_trace_dialog = 0;
    probe_in_park();
    DestroyWindow(dialog);
    DestroyWindow(frame);
    q100f_pump(100);
}

/* ---- DS_CONTROL's WM_INITDIALOG -------------------------------------------------------------- */

typedef struct Q100FChild
{
    const char *name;
    DWORD style;
    int hidden_parent;
} Q100FChild;

static const Q100FChild q100f_children[] = {
    {"c_vis", DS_CONTROL | WS_CHILD | WS_VISIBLE, 0},
    {"c_hid", DS_CONTROL | WS_CHILD, 0},
    {"ch_vis", WS_CHILD | WS_VISIBLE, 0},
    {"ch_hid", WS_CHILD, 0},
    {"c_pop", DS_CONTROL | WS_POPUP | WS_VISIBLE, 0},
    {"c_3d", DS_CONTROL | DS_3DLOOK | WS_CHILD | WS_VISIBLE, 0},
    {"c_hpar", DS_CONTROL | WS_CHILD | WS_VISIBLE, 1},
    {"ch_hpar", WS_CHILD | WS_VISIBLE, 1},
    {"pop", DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_VISIBLE, 0},
};

static void q100f_phase_dscontrol(void)
{
    HWND parent;
    HWND hidden;
    HWND dialog;
    HWND focus;
    DWORD index;
    const Q100FChild *child;

    probe_forget_windows(1);
    parent = q100f_window("p", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 300, 40, 300, 200);
    hidden = q100f_window("hp", WS_OVERLAPPEDWINDOW, NULL, 300, 260, 300, 200);
    probe_phase("dsctl");
    for (index = 0; index < sizeof(q100f_children) / sizeof(q100f_children[0]); index++) {
        child = &q100f_children[index];
        SetForegroundWindow(parent);
        SetFocus(parent);
        q100f_pump(60);
        q100f_init_count = 0;
        q100f_init_id = -9;
        q100f_init_answer = 1;
        q100f_init_focus = 0;
        q100f_init_owner = NULL;
        q100f_init_disable = 0;
        dialog = CreateDialogIndirectParamA(q100f_instance, q100f_template_of(child->style, "c"),
                                            child->hidden_parent ? hidden : parent,
                                            (DLGPROC) q100f_dialog_proc, 0);
        q100f_pump(60);
        focus = GetFocus();
        probe_start("dsc");
        probe_str("c", child->name);
        probe_set("h", dialog);
        probe_u32("n", q100f_init_count);
        probe_s32("w", q100f_init_id);
        q100f_focus_key("foc", dialog, focus);
        probe_u32("v", (DWORD) (dialog != NULL && IsWindowVisible(dialog)));
        probe_end();
        if (dialog != NULL) {
            DestroyWindow(dialog);
        }
        q100f_pump(40);
    }
    DestroyWindow(hidden);
    DestroyWindow(parent);
    q100f_pump(100);
}

/* ---- EndDialog with a disabled owner ------------------------------------------------------- */

static void q100f_end_case(const char *name, HWND owner, HWND other, int disable_before,
                           int disable_inside)
{
    int answer;
    DWORD enabled;
    HWND focus;
    HWND active;
    HWND front;

    SetForegroundWindow(other);
    q100f_pump(80);
    SetForegroundWindow(owner);
    q100f_pump(80);
    if (disable_before) {
        EnableWindow(owner, FALSE);
    }
    /* The posted command ends these; the owner's WM_ENTERIDLE leaves them alone. */
    q100f_idle_seen = 1;
    probe_phase(name);
    q100f_tracing = 1;
    q100f_init_answer = 1;
    q100f_init_focus = 0;
    q100f_init_owner = owner;
    q100f_init_disable = disable_inside;
    q100f_trace_dialog = 0;
    probe_in_watch(4000);
    answer = DialogBoxIndirectParamA(
        q100f_instance,
        q100f_template_of(DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU, "end"), owner,
        (DLGPROC) q100f_dialog_proc, 0);
    probe_in_watch_off();
    q100f_pump(150);
    q100f_tracing = 0;
    enabled = (DWORD) IsWindowEnabled(owner);
    focus = GetFocus();
    active = GetActiveWindow();
    front = GetForegroundWindow();
    probe_start("end");
    probe_str("c", name);
    probe_s32("r", (long) answer);
    probe_u32("en", enabled);
    probe_window("act", active);
    probe_window("fg", front);
    probe_window("foc", focus);
    probe_end();
    q100f_init_owner = NULL;
    q100f_init_disable = 0;
    EnableWindow(owner, TRUE);
    q100f_pump(80);
}

static void q100f_phase_enddialog(void)
{
    HWND owner;
    HWND other;

    probe_forget_windows(1);
    owner = q100f_window("o", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 40, 250, 220, 140);
    other = q100f_window("x", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 300, 250, 220, 140);
    q100f_end_case("end_dis", owner, other, 1, 0);
    q100f_end_case("end_en", owner, other, 0, 0);
    q100f_end_case("end_in", owner, other, 0, 1);
    DestroyWindow(other);
    DestroyWindow(owner);
    q100f_pump(100);
}

/* ---- a modal dialog that gave no focus ------------------------------------------------------- */

static void q100f_nofocus_case(const char *name, HWND owner, int answer_init, int focus_init)
{
    int answer;

    SetForegroundWindow(owner);
    q100f_pump(80);
    probe_phase(name);
    q100f_tracing = 1;
    q100f_trace_dialog = 1;
    q100f_init_answer = answer_init;
    q100f_init_focus = focus_init;
    q100f_init_owner = NULL;
    q100f_init_disable = 0;
    q100f_idle_seen = 0;
    q100f_idle_focus = -9;
    q100f_idle_defid = 0;
    probe_in_watch(4000);
    answer = DialogBoxIndirectParamA(
        q100f_instance,
        q100f_template_of(DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU, "nfb"), owner,
        (DLGPROC) q100f_dialog_proc, 0);
    probe_in_watch_off();
    q100f_tracing = 0;
    q100f_trace_dialog = 0;
    probe_start("idle");
    probe_str("c", name);
    probe_s32("r", (long) answer);
    probe_u32("seen", (DWORD) q100f_idle_seen);
    probe_s32("foc", q100f_idle_focus);
    probe_hex("def", q100f_idle_defid);
    probe_end();
    q100f_pump(100);
}

static void q100f_phase_nofocbox(void)
{
    HWND owner;

    probe_forget_windows(1);
    owner = q100f_window("o", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 40, 250, 220, 140);
    q100f_nofocus_case("nfb_false", owner, 0, 0);
    q100f_nofocus_case("nfb_true", owner, 1, 0);
    q100f_nofocus_case("nfb_edit", owner, 0, 1);
    DestroyWindow(owner);
    q100f_pump(100);
}

/* ---- activation by call and the focus -------------------------------------------------------- */

static void q100f_back_to(HWND third, HWND third_child)
{
    q100f_tracing = 0;
    SetForegroundWindow(third);
    SetFocus(third_child);
    q100f_pump(100);
    q100f_tracing = 1;
}

static void q100f_activate_case(const char *name, HWND window, int foreground)
{
    HWND answer;

    probe_phase(name);
    if (foreground) {
        answer = SetForegroundWindow(window) ? window : NULL;
    } else {
        answer = SetActiveWindow(window);
    }
    q100f_pump(120);
    probe_start("af");
    probe_str("c", name);
    probe_window("r", answer);
    probe_end();
    q100f_where("afw", name, NULL);
}

static void q100f_phase_activate(void)
{
    HWND keeps;
    HWND keeps_child;
    HWND passes;
    HWND passes_child;
    HWND third;
    HWND third_child;
    HWND hidden;

    probe_forget_windows(1);
    keeps = q100f_window("v", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 20, 40, 180, 130);
    keeps_child = q100f_window("vc", WS_CHILD | WS_VISIBLE, keeps, 10, 10, 60, 30);
    passes = q100f_window("w", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 220, 40, 180, 130);
    passes_child = q100f_window("wc", WS_CHILD | WS_VISIBLE, passes, 10, 10, 60, 30);
    third = q100f_window("z", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 420, 40, 180, 130);
    third_child = q100f_window("zc", WS_CHILD | WS_VISIBLE, third, 10, 10, 60, 30);
    hidden = q100f_window("hd", WS_OVERLAPPEDWINDOW, NULL, 220, 250, 180, 130);
    q100f_swallow_activate = keeps;
    q100f_back_to(third, third_child);
    q100f_activate_case("af_set_v", keeps, 0);
    q100f_back_to(third, third_child);
    q100f_activate_case("af_fg_v", keeps, 1);
    q100f_back_to(third, third_child);
    q100f_activate_case("af_set_w", passes, 0);
    q100f_back_to(third, third_child);
    q100f_activate_case("af_fg_w", passes, 1);
    q100f_back_to(third, third_child);
    q100f_activate_case("af_set_h", hidden, 0);
    q100f_tracing = 0;
    q100f_swallow_activate = NULL;
    (void) keeps_child;
    (void) passes_child;
    DestroyWindow(hidden);
    DestroyWindow(third);
    DestroyWindow(passes);
    DestroyWindow(keeps);
    q100f_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    q100f_instance = GetModuleHandleA(NULL);
    probe_begin(Q100F_ID);
    probe_in_init(Q100F_ID);
    probe_env("start");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100f_proc;
    wc.hInstance = q100f_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100F_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");
    /*
     * A window of the program's own stays up throughout, so that the activation
     * a phase lets go of comes back to the program, never to Program Manager.
     */
    q100f_main = CreateWindowExA(0, Q100F_CLASS, "m", WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 530,
                                 400, 100, 70, NULL, NULL, q100f_instance, NULL);
    probe_check(q100f_main != NULL, "main window");
    probe_name_window(q100f_main, "m");
    q100f_pump(100);
    q100f_phase_hidden();
    q100f_phase_nofocus();
    q100f_phase_dscontrol();
    q100f_phase_enddialog();
    q100f_phase_nofocbox();
    q100f_phase_activate();
    probe_in_park();
    DestroyWindow(q100f_main);
    q100f_pump(100);
    probe_env("end");
    probe_finish();
}
