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
 * Which window becomes active when the active one goes. Two entries share
 * this program, each with its own trace:
 *
 *   Q83ACT  (no mode word): the active window a is destroyed, hidden,
 *     disabled, sent to the bottom (SetWindowPos HWND_BOTTOM), minimized
 *     (ShowWindow SW_MINIMIZE) or closed (CloseWindow), each in a case of
 *     its own, with these candidates stacked in the case's order below it:
 *       s  a window of this thread;
 *       t  a window of another thread of this process;
 *       p  a window of another process (this program again, /q83p);
 *       d  a disabled window;
 *       m  a minimized window;
 *       o  a popup owned by a, made for the cases that name it;
 *       k  a WS_EX_TOPMOST | WS_EX_TOOLWINDOW popup shaped like a taskbar,
 *          640x28 at 0,452, above them all (one case puts it below a).
 *     The last case destroys a when nothing of this program is left but k.
 *   Q83TRAY (/tray), for a machine whose shell is Explorer: the same cases
 *     but the one that moves k, with Explorer's own Shell_TrayWnd as k;
 *     ArrangeIconicWindows on the desktop with nothing iconic, with one
 *     window of its own minimized and with a second; and a window registered
 *     with SHELL32's RegisterShellHook (#181) type 1, and what it is told
 *     while windows come and go. With no Shell_TrayWnd (Program Manager),
 *     each part says "absent" and the entry passes.
 *
 * Each case is set up quietly (a made, the stack ordered with SWP_NOACTIVATE
 * and read back), then only the action is traced: every message a, s, d, m,
 * o and k (this thread's) get, S/D/R as in every probe, in a phase named
 * after the case. t and p cannot write lines, so they post the five
 * activation messages they get (ACTIVATE, NCACTIVATE, ACTIVATEAPP, SETFOCUS,
 * KILLFOCUS) to a hidden mailbox window of this thread, printed as "xm"
 * lines after the case. "st" lines give GetForegroundWindow (a name, or the
 * class of anyone else's window), GetActiveWindow and GetFocus of this
 * thread; "z" lines the stack from the top, this probe's windows by name
 * (a suffix "-" when hidden, "_" when minimized), T Shell_TrayWnd, P Progman,
 * C tty (a console), W #32771, M #32768, and "+n" for n other visible
 * windows; "aw" lines how the window that went was left.
 *
 * While the peer starts, the cursor is sampled every 50 ms with the pointer
 * nudged in the screen's top right corner, where it then stays ("cur": a for
 * the arrow, s for the app-starting cursor, w for the hourglass, o other, n
 * none, run-length coded), for the app-starting cursor's span.
 *
 * Children (/q83p, /q83w) never write a line. A process that finds the
 * variable Q83DEPTH but no role word ends at once, so a command line that
 * loses its words cannot start the probe again. No process of this probe
 * ever ends while it owns the active window: Windows 95 then tells the shell
 * to activate its own window, and Program Manager would leave its icon.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q83_ID "Q83ACT"
#define Q83_TRAY_ID "Q83TRAY"
#define Q83_TRAY "/tray"
#define Q83_PEER "/q83p"
#define Q83_FLASH "/q83w"
#define Q83_DEPTH "Q83DEPTH"
#define Q83_CODE 0x83000000UL

#define Q83_CLASS "W95T_Q83"
#define Q83_THREAD_CLASS "W95T_Q83T"
#define Q83_PEER_CLASS "W95T_Q83P"
#define Q83_BOX_CLASS "W95T_Q83M"
#define Q83_HOOK_CLASS "W95T_Q83H"
#define Q83_TRAY_CLASS "Shell_TrayWnd"

/* The mailbox's messages: Q83_MAIL + kind, + Q83_FROM_PEER from the peer. */
#define Q83_MAIL (WM_USER + 0x183)
#define Q83_FROM_PEER 8
#define Q83_READY (WM_USER + 0x193)
#define Q83_BYE (WM_USER + 0x194)

#define Q83_KINDS 5
#define Q83_MAILS 64
#define Q83_NAMES 8
#define Q83_TEXT 32
#define Q83_ARRIVALS 32
#define Q83_HOOK_NAMES 12
#define Q83_CURSOR_SAMPLES 80
#define Q83_CURSOR_MS 50
/* The pointer's corner, top right: no window of this probe's is ever there, nor the tray. */
#define Q83_POINTER_X 639

#define Q83_SETTLE_MS 150
#define Q83_AFTER_MS 300
#define Q83_DROP_MS 100
#define Q83_PEER_WAIT_MS 6000
#define Q83_PEER_LIFE_MS 45000
#define Q83_FLASH_SHOW_MS 600
#define Q83_HOOK_PUMP_MS 150
#define Q83_LATE_MS 34000
#define Q83_TRAY_LATE_MS 28000
#define Q83_HOOK_LATE_MS 38000

/* What a case does to the window that goes. */
#define Q83_DESTROY 0
#define Q83_HIDE 1
#define Q83_DISABLE 2
#define Q83_BOTTOM 3
#define Q83_MINIMIZE 4
#define Q83_CLOSE 5

/* The 1994 headers predate these. */
#ifndef SPI_GETMINIMIZEDMETRICS
#define SPI_GETMINIMIZEDMETRICS 0x002B
#endif
#define Q83_HSHELL_GETMINRECT 5

typedef BOOL(WINAPI *Q83Close)(HWND window);
typedef UINT(WINAPI *Q83Iconic)(HWND parent);
typedef BOOL(WINAPI *Q83ShellHook)(HWND window, DWORD type);
typedef int(WINAPI *Q83FormatName)(UINT format, LPSTR name, int size);

typedef struct Q83Case
{
    const char *name;
    int action;
    const char *order;
    char leaver;
    int tray;
} Q83Case;

typedef struct Q83Mail
{
    char from;
    UINT message;
    WPARAM wparam;
    LPARAM lparam;
} Q83Mail;

typedef struct Q83Name
{
    HWND window;
    char name;
} Q83Name;

typedef struct Q83Arrival
{
    char kind;
    UINT message;
    WPARAM code;
    LPARAM lparam;
    WORD rect_window;
    short rect[4];
    int has_rect;
} Q83Arrival;

/*
 * The cases, the stack under the topmost k from the top. The leaver is the
 * window that goes: a, or for d_own the popup o owned by a.
 */
static const Q83Case q83_cases[] = {
    {"d_s", Q83_DESTROY, "a.s.t.p.d.m", 'a', 1},
    {"d_t", Q83_DESTROY, "a.t.s.p.d.m", 'a', 1},
    {"d_p", Q83_DESTROY, "a.p.s.t.d.m", 'a', 1},
    {"d_dis", Q83_DESTROY, "a.d.s.t.p.m", 'a', 1},
    {"d_min", Q83_DESTROY, "a.m.s.t.p.d", 'a', 1},
    {"d_up", Q83_DESTROY, "s.a.t.p.d.m", 'a', 1},
    {"d_tool", Q83_DESTROY, "a.k.s.t.p.d.m", 'a', 0},
    {"d_own", Q83_DESTROY, "o.s.a.t.p.d.m", 'o', 1},
    {"h_s", Q83_HIDE, "a.s.t.p.d.m", 'a', 1},
    {"h_up", Q83_HIDE, "s.a.t.p.d.m", 'a', 0},
    {"h_dis", Q83_HIDE, "a.d.m.t.s.p", 'a', 0},
    {"h_own", Q83_HIDE, "o.a.s.t.p.d.m", 'a', 0},
    {"x_s", Q83_DISABLE, "a.s.t.p.d.m", 'a', 0},
    {"b_s", Q83_BOTTOM, "a.s.t.p.d.m", 'a', 0},
    {"n_s", Q83_MINIMIZE, "a.s.t.p.d.m", 'a', 1},
    {"n_up", Q83_MINIMIZE, "s.a.t.p.d.m", 'a', 1},
    {"n_dis", Q83_MINIMIZE, "a.d.m.t.s.p", 'a', 1},
    {"n_own", Q83_MINIMIZE, "o.a.s.t.p.d.m", 'a', 0},
    {"c_s", Q83_CLOSE, "a.s.t.p.d.m", 'a', 1},
};

static const UINT q83_kinds[Q83_KINDS] = {WM_ACTIVATE, WM_NCACTIVATE, WM_ACTIVATEAPP, WM_SETFOCUS,
                                          WM_KILLFOCUS};

static const char *q83_id = Q83_ID;
static int q83_tray_mode;
static HINSTANCE q83_instance;
static DWORD q83_started;

static Q83Close q83_close;
static Q83Iconic q83_iconic;
static Q83ShellHook q83_shell_hook;
static Q83FormatName q83_format_name;

/* The windows, by their one-letter names. */
static HWND q83_a;
static HWND q83_o;
static HWND q83_s;
static HWND q83_t;
static HWND q83_p;
static HWND q83_d;
static HWND q83_m;
static HWND q83_k;
static HWND q83_box;
static int q83_own_k;

static Q83Name q83_names[Q83_NAMES];
static DWORD q83_name_count;

static DWORD q83_main_tid;
static DWORD q83_t_tid;
static DWORD q83_p_tid;
static HANDLE q83_t_thread;
static HANDLE q83_t_ready;
static HANDLE q83_p_process;

static int q83_tracing;
static Q83Mail q83_mails[Q83_MAILS];
static DWORD q83_mail_count;
static DWORD q83_mail_lost;

static char q83_text[Q83_TEXT];
static char q83_line[100];

/* The hook part's records. */
static UINT q83_msg_shellhook;
static UINT q83_msg_created;
static UINT q83_msg_destroyed;
static UINT q83_msg_activate;
static Q83Arrival q83_arrivals[Q83_ARRIVALS];
static DWORD q83_arrival_count;
static DWORD q83_arrival_lost;
static HWND q83_hook_handles[Q83_HOOK_NAMES];
static const char *q83_hook_labels[Q83_HOOK_NAMES];
static DWORD q83_hook_count;

/* ---- helpers --------------------------------------------------------------- */

static void q83_pump(DWORD ms)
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

static int q83_too_late(const char *what, DWORD limit)
{
    if (GetTickCount() - q83_started < limit) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static int q83_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static char q83_labels[Q83_NAMES][2];

static void q83_name(HWND window, char name)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < q83_name_count; index++) {
        if (q83_names[index].name == name) {
            q83_names[index].window = window;
            probe_name_window(window, q83_labels[index]);
            return;
        }
    }
    if (q83_name_count < Q83_NAMES) {
        q83_labels[q83_name_count][0] = name;
        q83_labels[q83_name_count][1] = '\0';
        q83_names[q83_name_count].window = window;
        q83_names[q83_name_count].name = name;
        probe_name_window(window, q83_labels[q83_name_count]);
        q83_name_count++;
    }
}

/* A name whose window is gone names nothing, here and in the trace writer. */
static void q83_unname(char name)
{
    DWORD index;

    for (index = 0; index < q83_name_count; index++) {
        if (q83_names[index].name == name) {
            q83_names[index].window = NULL;
        }
    }
    probe_forget_windows(0);
    for (index = 0; index < q83_name_count; index++) {
        if (q83_names[index].window != NULL) {
            probe_name_window(q83_names[index].window, q83_labels[index]);
        }
    }
}

static char q83_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return '\0';
    }
    for (index = 0; index < q83_name_count; index++) {
        if (q83_names[index].window == window) {
            return q83_names[index].name;
        }
    }
    return '\0';
}

static HWND q83_by_name(char name)
{
    switch (name) {
        case 'a':
            return q83_a;
        case 'o':
            return q83_o;
        case 's':
            return q83_s;
        case 't':
            return q83_t;
        case 'p':
            return q83_p;
        case 'd':
            return q83_d;
        case 'm':
            return q83_m;
        case 'k':
            return q83_k;
        default:
            return NULL;
    }
}

static void q83_class(HWND window, char *text, DWORD size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, (int) size);
    }
}

/* The short token a well-known window of anyone else's gets in a stack line. */
static const char *q83_token(const char *class_name)
{
    if (lstrcmpA(class_name, "Shell_TrayWnd") == 0) {
        return "T";
    }
    if (lstrcmpA(class_name, "Progman") == 0) {
        return "P";
    }
    if (lstrcmpA(class_name, "tty") == 0) {
        return "C";
    }
    if (lstrcmpA(class_name, "#32771") == 0) {
        return "W";
    }
    if (lstrcmpA(class_name, "#32768") == 0) {
        return "M";
    }
    return NULL;
}

/* A window as a field: its name, else its class (or "null"). */
static void q83_who(const char *key, HWND window)
{
    char name = q83_name_of(window);
    char text[2];

    if (window == NULL) {
        probe_str(key, "null");
        return;
    }
    if (name != '\0') {
        text[0] = name;
        text[1] = '\0';
        probe_str(key, text);
        return;
    }
    q83_class(window, q83_text, sizeof(q83_text));
    probe_str(key, q83_text[0] != '\0' ? q83_text : "noclass");
}

static void q83_put(char *line, DWORD *length, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < cap; index++) {
        line[*length] = text[index];
        (*length)++;
    }
    line[*length] = '\0';
}

static void q83_put_count(char *line, DWORD *length, DWORD cap, DWORD count)
{
    char digits[12];
    DWORD used = 0;
    DWORD value = count;
    char text[14];
    DWORD index;

    do {
        digits[used++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && used < sizeof(digits));
    text[0] = '+';
    for (index = 0; index < used; index++) {
        text[1 + index] = digits[used - 1 - index];
    }
    text[1 + used] = '\0';
    q83_put(line, length, cap, text);
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void q83_fields(const char *key, const char *text)
{
    static const char *const suffix[] = {"0", "1", "2"};
    char piece[25];
    char name[8];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;

    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        lstrcpyA(name, key);
        lstrcatA(name, suffix[field]);
        probe_str(name, at != 0 ? piece : "-");
    }
    if (length > 72) {
        probe_u32("more", 1);
    }
}

/* The stack of top-level windows from the top, as in the header. */
static void q83_stack_line(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;
    char token[4];

    q83_line[0] = '\0';
    while (window != NULL && guard < 400) {
        char name = q83_name_of(window);
        const char *known = NULL;

        guard++;
        if (name == '\0' && IsWindowVisible(window)) {
            q83_class(window, q83_text, sizeof(q83_text));
            known = q83_token(q83_text);
            if (known == NULL) {
                others++;
            }
        }
        if (name != '\0' || known != NULL) {
            if (others != 0) {
                q83_put_count(q83_line, &length, sizeof(q83_line), others);
                q83_put(q83_line, &length, sizeof(q83_line), ".");
                others = 0;
            }
            token[0] = name != '\0' ? name : known[0];
            token[1] = '\0';
            token[2] = '\0';
            if (!IsWindowVisible(window)) {
                token[1] = '-';
            } else if (IsIconic(window)) {
                token[1] = '_';
            }
            q83_put(q83_line, &length, sizeof(q83_line), token);
            q83_put(q83_line, &length, sizeof(q83_line), ".");
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    if (others != 0) {
        q83_put_count(q83_line, &length, sizeof(q83_line), others);
    } else if (length != 0) {
        length--;
        q83_line[length] = '\0';
    }
    probe_start("z");
    probe_str("c", tag);
    probe_str("w", when);
    q83_fields("z", q83_line[0] != '\0' ? q83_line : "-");
    probe_end();
}

static void q83_state_line(const char *tag, const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    q83_who("fg", front);
    q83_who("act", active);
    q83_who("foc", focus);
    probe_end();
    q83_stack_line(tag, when);
}

/* How the window that went was left. */
static void q83_left_line(const char *tag, char name, HWND window)
{
    RECT rect;
    char text[2];

    text[0] = name;
    text[1] = '\0';
    probe_start("aw");
    probe_str("c", tag);
    probe_str("w", text);
    probe_u32("live", (DWORD) (IsWindow(window) != 0));
    if (IsWindow(window)) {
        GetWindowRect(window, &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("icon", (DWORD) (IsIconic(window) != 0));
        probe_u32("en", (DWORD) (IsWindowEnabled(window) != 0));
        probe_rect("rc", &rect);
    }
    probe_end();
}

static const char *q83_thread_name(DWORD thread)
{
    if (thread == 0) {
        return "0";
    }
    if (thread == q83_main_tid) {
        return "main";
    }
    if (thread == q83_t_tid) {
        return "t";
    }
    if (thread == q83_p_tid) {
        return "p";
    }
    return "other";
}

static int q83_kind(UINT message)
{
    int index;

    for (index = 0; index < Q83_KINDS; index++) {
        if (q83_kinds[index] == message) {
            return index;
        }
    }
    return -1;
}

static void q83_mail_lines(const char *tag)
{
    DWORD index;
    char from[2];

    q83_pump(0);
    for (index = 0; index < q83_mail_count; index++) {
        const Q83Mail *mail = &q83_mails[index];

        from[0] = mail->from;
        from[1] = '\0';
        probe_start("xm");
        probe_str("c", tag);
        probe_str("f", from);
        probe_u32("i", index);
        probe_str("m", probe_message_name(mail->message));
        switch (mail->message) {
            case WM_ACTIVATE:
                probe_hex("w", (DWORD) mail->wparam);
                probe_window("l", (HWND) mail->lparam);
                break;
            case WM_ACTIVATEAPP:
                probe_u32("w", (DWORD) mail->wparam);
                probe_str("l", q83_thread_name((DWORD) mail->lparam));
                break;
            case WM_SETFOCUS:
            case WM_KILLFOCUS:
                probe_window("w", (HWND) mail->wparam);
                break;
            default:
                probe_hex("w", (DWORD) mail->wparam);
                probe_hex("l", (DWORD) mail->lparam);
                break;
        }
        probe_end();
    }
    if (q83_mail_lost != 0) {
        probe_start("xmlost");
        probe_str("c", tag);
        probe_u32("n", q83_mail_lost);
        probe_end();
    }
    q83_mail_count = 0;
    q83_mail_lost = 0;
}

/* ---- procedures --------------------------------------------------------------- */

static LRESULT CALLBACK q83_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q83_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_ACTIVATEAPP) {
            probe_start("aa");
            probe_str("l", q83_thread_name((DWORD) lparam));
            probe_end();
        }
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* This thread's mailbox: what t and p were told, and the peer's arrival. */
static LRESULT CALLBACK q83_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= Q83_MAIL && message < Q83_MAIL + 2 * Q83_FROM_PEER) {
        DWORD kind = (message - Q83_MAIL) % Q83_FROM_PEER;

        if (kind < Q83_KINDS && q83_mail_count < Q83_MAILS) {
            Q83Mail *mail = &q83_mails[q83_mail_count];

            mail->from = message - Q83_MAIL >= Q83_FROM_PEER ? 'p' : 't';
            mail->message = q83_kinds[kind];
            mail->wparam = wparam;
            mail->lparam = lparam;
            q83_mail_count++;
        } else {
            q83_mail_lost++;
        }
        return 0;
    }
    if (message == Q83_READY) {
        q83_p = (HWND) lparam;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The other thread's window and the peer's post their activation messages. */
static void q83_report(HWND box, UINT base, UINT message, WPARAM wparam, LPARAM lparam)
{
    int kind = q83_kind(message);

    if (kind >= 0 && box != NULL) {
        PostMessageA(box, base + (UINT) kind, wparam, lparam);
    }
}

static LRESULT CALLBACK q83_thread_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q83_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    q83_report(q83_box, Q83_MAIL, message, wparam, lparam);
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q83_peer_box;

static LRESULT CALLBACK q83_peer_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER) {
        KillTimer(window, 1);
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    q83_report(q83_peer_box, Q83_MAIL + Q83_FROM_PEER, message, wparam, lparam);
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Records every registered message the hooked window gets. */
static LRESULT CALLBACK q83_hook_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    if (message >= 0xC000 && message <= 0xFFFF) {
        if (q83_arrival_count < Q83_ARRIVALS) {
            Q83Arrival *arrival = &q83_arrivals[q83_arrival_count];

            arrival->kind = kind;
            arrival->message = message;
            arrival->code = wparam;
            arrival->lparam = lparam;
            arrival->has_rect = 0;
            /* HSHELL_GETMINRECT: a flat pointer to a window's handle and a 16-bit RECT. */
            if (message == q83_msg_shellhook && (wparam & 0x7FFF) == Q83_HSHELL_GETMINRECT &&
                lparam != 0 && !IsBadReadPtr((const void *) lparam, 12)) {
                const WORD *words = (const WORD *) lparam;

                arrival->has_rect = 1;
                arrival->rect_window = words[0];
                arrival->rect[0] = (short) words[2];
                arrival->rect[1] = (short) words[3];
                arrival->rect[2] = (short) words[4];
                arrival->rect[3] = (short) words[5];
            }
            q83_arrival_count++;
        } else {
            q83_arrival_lost++;
        }
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q83_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q83_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/* ---- the children -------------------------------------------------------------- */

static void q83_child_loop(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                return;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (ms != 0 && GetTickCount() - start >= ms) {
            return;
        }
        Sleep(10);
    }
}

/*
 * The peer: one window that reports its activation messages to the parent's
 * mailbox and goes when it is closed (or after 45 s, should the parent have
 * died), always destroyed before the process ends.
 */
static void q83_peer(void)
{
    HWND window;
    MSG message;

    q83_register(Q83_PEER_CLASS, q83_peer_proc);
    q83_peer_box = FindWindowA(Q83_BOX_CLASS, NULL);
    window = CreateWindowA(Q83_PEER_CLASS, "Q83 p", WS_OVERLAPPEDWINDOW, 440, 20, 180, 120, NULL,
                           NULL, q83_instance, NULL);
    if (window == NULL || q83_peer_box == NULL) {
        ExitProcess(Q83_CODE | 0xE1);
    }
    ShowWindow(window, SW_SHOWNOACTIVATE);
    SetTimer(window, 1, Q83_PEER_LIFE_MS, NULL);
    PostMessageA(q83_peer_box, Q83_READY, 0, (LPARAM) window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q83_CODE | 0x01);
}

/* A window of another process that comes and goes, for the hook part. */
static void q83_flash(void)
{
    HWND window;

    q83_register(Q83_PEER_CLASS, DefWindowProcA);
    window = CreateWindowA(Q83_PEER_CLASS, "Q83 w", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 420, 300, 160,
                           100, NULL, NULL, q83_instance, NULL);
    q83_child_loop(Q83_FLASH_SHOW_MS);
    if (window != NULL) {
        DestroyWindow(window);
    }
    q83_child_loop(200);
    ExitProcess(Q83_CODE | (window != NULL ? 0x02 : 0xE2));
}

/* ---- the other thread ------------------------------------------------------------ */

static DWORD WINAPI q83_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q83_t = CreateWindowA(Q83_THREAD_CLASS, "Q83 t", WS_OVERLAPPEDWINDOW, 240, 20, 200, 120, NULL,
                          NULL, q83_instance, NULL);
    if (q83_t != NULL) {
        ShowWindow(q83_t, SW_SHOWNOACTIVATE);
    }
    SetEvent(q83_t_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static void q83_thread_start(void)
{
    q83_t_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q83_t_thread = CreateThread(NULL, 0, q83_thread, NULL, 0, &q83_t_tid);
    if (q83_t_thread != NULL && q83_t_ready != NULL) {
        WaitForSingleObject(q83_t_ready, 5000);
    }
}

static void q83_thread_end(void)
{
    DWORD start = GetTickCount();

    if (q83_t != NULL && IsWindow(q83_t)) {
        PostMessageA(q83_t, Q83_BYE, 0, 0);
    }
    if (q83_t_thread != NULL) {
        while (WaitForSingleObject(q83_t_thread, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 5000) {
            q83_pump(0);
        }
        CloseHandle(q83_t_thread);
        q83_t_thread = NULL;
    }
    if (q83_t_ready != NULL) {
        CloseHandle(q83_t_ready);
        q83_t_ready = NULL;
    }
}

/* ---- the peer, with the cursor sampled while it starts ------------------------------ */

static char q83_cursor_code(HCURSOR cursor, HCURSOR arrow, HCURSOR starting, HCURSOR wait)
{
    if (cursor == NULL) {
        return 'n';
    }
    if (cursor == arrow) {
        return 'a';
    }
    if (cursor == starting) {
        return 's';
    }
    if (cursor == wait) {
        return 'w';
    }
    return 'o';
}

/* The samples as runs: "s5a20" is five app-starting samples, then twenty arrows. */
static void q83_runs(const char *samples, DWORD count, char *out, DWORD cap)
{
    DWORD length = 0;
    DWORD index = 0;

    out[0] = '\0';
    while (index < count) {
        DWORD run = 1;
        DWORD value;
        char digits[12];
        DWORD used = 0;
        char head[2];

        while (index + run < count && samples[index + run] == samples[index]) {
            run++;
        }
        head[0] = samples[index];
        head[1] = '\0';
        q83_put(out, &length, cap, head);
        value = run;
        do {
            digits[used++] = (char) ('0' + value % 10);
            value /= 10;
        } while (value != 0 && used < sizeof(digits));
        while (used > 0) {
            head[0] = digits[--used];
            q83_put(out, &length, cap, head);
        }
        index += run;
    }
}

static void q83_peer_start(void)
{
    static char samples[Q83_CURSOR_SAMPLES + 1];
    static char runs[64];
    PROCESS_INFORMATION process;
    HCURSOR arrow = LoadCursorA(NULL, IDC_ARROW);
    HCURSOR starting = LoadCursorA(NULL, IDC_APPSTARTING);
    HCURSOR wait = LoadCursorA(NULL, IDC_WAIT);
    char base;
    DWORD count = 0;
    DWORD ready_at = 0;
    DWORD start;
    BOOL spawned;

    probe_in_move(Q83_POINTER_X, 0);
    q83_pump(100);
    base = q83_cursor_code(GetCursor(), arrow, starting, wait);
    q83_p = NULL;
    spawned = probe_spawn_self(Q83_PEER, &process);
    start = GetTickCount();
    while (spawned && count < Q83_CURSOR_SAMPLES) {
        /* A nudge, so the cursor is asked for again. */
        probe_in_move((count & 1) != 0 ? Q83_POINTER_X - 1 : Q83_POINTER_X, 0);
        q83_pump(Q83_CURSOR_MS);
        samples[count] = q83_cursor_code(GetCursor(), arrow, starting, wait);
        count++;
        if (q83_p != NULL && ready_at == 0) {
            ready_at = count;
        }
        if (ready_at != 0 && count >= ready_at + 20) {
            break;
        }
        if (GetTickCount() - start >= Q83_PEER_WAIT_MS) {
            break;
        }
    }
    samples[count] = '\0';
    probe_in_move(Q83_POINTER_X, 0);
    q83_runs(samples, count, runs, sizeof(runs));
    probe_start("peer");
    probe_u32("spawned", (DWORD) (spawned != 0));
    probe_u32("ready", (DWORD) (q83_p != NULL));
    probe_end();
    probe_start("cur");
    {
        char text[2];

        text[0] = base;
        text[1] = '\0';
        probe_str("base", text);
    }
    q83_fields("seq", runs[0] != '\0' ? runs : "-");
    probe_u32("rdy", ready_at);
    probe_u32("n", count);
    probe_end();
    if (spawned) {
        q83_p_process = process.hProcess;
        CloseHandle(process.hThread);
    }
    if (q83_p != NULL) {
        q83_p_tid = GetWindowThreadProcessId(q83_p, NULL);
        q83_name(q83_p, 'p');
    }
}

/* The peer goes only once it is not active: see the header. */
static void q83_peer_end(void)
{
    DWORD start = GetTickCount();
    DWORD code = 0;

    if (q83_p == NULL) {
        /* A peer that reported in too late still has its window. */
        q83_p = FindWindowA(Q83_PEER_CLASS, "Q83 p");
    }
    if (q83_p != NULL && IsWindow(q83_p)) {
        if (GetForegroundWindow() == q83_p && q83_s != NULL) {
            SetForegroundWindow(q83_s);
            q83_pump(50);
        }
        PostMessageA(q83_p, WM_CLOSE, 0, 0);
    }
    if (q83_p_process != NULL) {
        while (WaitForSingleObject(q83_p_process, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 5000) {
            q83_pump(0);
        }
        if (WaitForSingleObject(q83_p_process, 0) != WAIT_OBJECT_0) {
            if (q83_s != NULL) {
                SetForegroundWindow(q83_s);
                q83_pump(50);
            }
            TerminateProcess(q83_p_process, 0xDEAD);
            WaitForSingleObject(q83_p_process, 2000);
        }
        GetExitCodeProcess(q83_p_process, &code);
        CloseHandle(q83_p_process);
        q83_p_process = NULL;
    }
    probe_start("peerend");
    probe_hex("code", code);
    probe_end();
}

/* ---- the cases ------------------------------------------------------------------- */

static HWND q83_window(const char *title, DWORD ex_style, DWORD style, long x, long y, long width,
                       long height, HWND owner)
{
    return CreateWindowExA(ex_style, Q83_CLASS, title, style, x, y, width, height, owner, NULL,
                           q83_instance, NULL);
}

static void q83_setup(void)
{
    q83_s = q83_window("Q83 s", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 120, NULL);
    q83_d = q83_window("Q83 d", 0, WS_OVERLAPPEDWINDOW | WS_DISABLED, 20, 170, 200, 120, NULL);
    q83_m = q83_window("Q83 m", 0, WS_OVERLAPPEDWINDOW, 460, 170, 160, 100, NULL);
    q83_name(q83_s, 's');
    q83_name(q83_t, 't');
    q83_name(q83_p, 'p');
    q83_name(q83_d, 'd');
    q83_name(q83_m, 'm');
    ShowWindow(q83_s, SW_SHOWNOACTIVATE);
    ShowWindow(q83_d, SW_SHOWNOACTIVATE);
    ShowWindow(q83_m, SW_SHOWMINNOACTIVE);
    if (q83_tray_mode) {
        q83_k = FindWindowA(Q83_TRAY_CLASS, NULL);
        q83_own_k = 0;
    } else {
        q83_k = q83_window("Q83 k", WS_EX_TOPMOST | WS_EX_TOOLWINDOW, WS_POPUP | WS_BORDER, 0, 452,
                           640, 28, NULL);
        q83_own_k = 1;
        ShowWindow(q83_k, SW_SHOWNOACTIVATE);
    }
    q83_name(q83_k, 'k');
    q83_pump(Q83_SETTLE_MS);
    probe_start("setup");
    probe_set("s", q83_s);
    probe_set("t", q83_t);
    probe_set("p", q83_p);
    probe_set("d", q83_d);
    probe_set("m", q83_m);
    probe_set("k", q83_k);
    probe_u32("ownk", (DWORD) q83_own_k);
    probe_end();
    if (q83_k != NULL) {
        RECT rect;

        GetWindowRect(q83_k, &rect);
        probe_start("kw");
        probe_rect("rc", &rect);
        probe_hex("st", (DWORD) GetWindowLongA(q83_k, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(q83_k, GWL_EXSTYLE));
        probe_u32("ours", (DWORD) q83_ours(q83_k));
        probe_end();
    }
    q83_state_line("setup", "pre");
}

/* Stacks the case's windows from the top, never activating one. */
static void q83_stack(const char *order)
{
    HWND previous = NULL;
    DWORD index;

    for (index = 0; order[index] != '\0'; index++) {
        HWND window = q83_by_name(order[index]);

        if (order[index] == '.' || window == NULL) {
            continue;
        }
        /* Owned windows stay where the order puts them, not dragged above their owner. */
        SetWindowPos(window, previous != NULL ? previous : HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        previous = window;
    }
}

static int q83_names_window(const char *order, char name)
{
    DWORD index;

    for (index = 0; order[index] != '\0'; index++) {
        if (order[index] == name) {
            return 1;
        }
    }
    return 0;
}

static const char *q83_action_name(int action)
{
    static const char *const names[] = {"destroy", "hide",     "disable",
                                        "bottom",  "minimize", "close"};

    return names[action];
}

static void q83_act(int action, HWND window)
{
    switch (action) {
        case Q83_DESTROY:
            DestroyWindow(window);
            break;
        case Q83_HIDE:
            ShowWindow(window, SW_HIDE);
            break;
        case Q83_DISABLE:
            EnableWindow(window, FALSE);
            break;
        case Q83_BOTTOM:
            SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            break;
        case Q83_MINIMIZE:
            ShowWindow(window, SW_MINIMIZE);
            break;
        default:
            if (q83_close != NULL) {
                q83_close(window);
            }
            break;
    }
}

static void q83_case(const Q83Case *one)
{
    HWND leaver;
    int moved_k = 0;
    char name[2];

    if (one->action == Q83_CLOSE && q83_close == NULL) {
        probe_start("case");
        probe_str("c", one->name);
        probe_str("missing", "CloseWindow");
        probe_end();
        return;
    }
    q83_tracing = 0;
    q83_a = q83_window("Q83 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q83_name(q83_a, 'a');
    ShowWindow(q83_a, SW_SHOWNORMAL);
    q83_o = NULL;
    if (q83_names_window(one->order, 'o')) {
        q83_o = q83_window("Q83 o", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 300, 210, 150, 90,
                           q83_a);
        q83_name(q83_o, 'o');
        ShowWindow(q83_o, one->leaver == 'o' ? SW_SHOWNORMAL : SW_SHOWNA);
    }
    leaver = one->leaver == 'o' ? q83_o : q83_a;
    SetForegroundWindow(leaver);
    if (q83_own_k && q83_names_window(one->order, 'k')) {
        SetWindowPos(q83_k, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        moved_k = 1;
    }
    q83_stack(one->order);
    q83_pump(Q83_SETTLE_MS);
    q83_mail_count = 0;
    q83_mail_lost = 0;

    probe_start("case");
    probe_str("c", one->name);
    probe_str("act", q83_action_name(one->action));
    name[0] = one->leaver;
    name[1] = '\0';
    probe_str("who", name);
    probe_str("lay", one->order);
    probe_end();
    q83_state_line(one->name, "pre");

    probe_phase(one->name);
    q83_tracing = 1;
    q83_act(one->action, leaver);
    q83_pump(Q83_AFTER_MS);
    q83_tracing = 0;
    probe_phase("idle");

    q83_state_line(one->name, "post");
    q83_left_line(one->name, one->leaver, leaver);
    q83_mail_lines(one->name);

    if (q83_o != NULL && IsWindow(q83_o)) {
        DestroyWindow(q83_o);
    }
    if (IsWindow(q83_a)) {
        DestroyWindow(q83_a);
    }
    if (moved_k) {
        SetWindowPos(q83_k, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    q83_a = NULL;
    q83_o = NULL;
    q83_unname('a');
    q83_unname('o');
    q83_pump(Q83_DROP_MS);
    q83_mail_count = 0;
    q83_mail_lost = 0;
}

/* The last case: nothing of this program left but a and k. */
static void q83_last(void)
{
    q83_tracing = 0;
    q83_peer_end();
    q83_thread_end();
    q83_t = NULL;
    DestroyWindow(q83_m);
    DestroyWindow(q83_d);
    DestroyWindow(q83_s);
    q83_m = NULL;
    q83_d = NULL;
    q83_s = NULL;
    q83_unname('m');
    q83_unname('d');
    q83_unname('s');
    q83_unname('t');
    q83_unname('p');
    q83_pump(Q83_DROP_MS);

    q83_a = q83_window("Q83 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q83_name(q83_a, 'a');
    ShowWindow(q83_a, SW_SHOWNORMAL);
    SetForegroundWindow(q83_a);
    q83_pump(Q83_SETTLE_MS);
    probe_start("case");
    probe_str("c", "d_last");
    probe_str("act", "destroy");
    probe_str("who", "a");
    probe_str("lay", "a");
    probe_end();
    q83_state_line("d_last", "pre");
    probe_phase("d_last");
    q83_tracing = 1;
    DestroyWindow(q83_a);
    q83_pump(Q83_AFTER_MS);
    q83_tracing = 0;
    probe_phase("idle");
    q83_state_line("d_last", "post");
    q83_left_line("d_last", 'a', q83_a);
    q83_a = NULL;
    /* Later, as anything else, once it had settled. */
    q83_pump(400);
    q83_state_line("d_last", "late");
}

/* ---- Q83TRAY: ArrangeIconicWindows on the desktop --------------------------------- */

static char q83_icon_classes[3][25];

static BOOL CALLBACK q83_other_icon(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsIconic(window) && IsWindowVisible(window) && !q83_ours(window)) {
        if (*count < 3) {
            q83_icon_classes[*count][0] = '\0';
            GetClassNameA(window, q83_icon_classes[*count], sizeof(q83_icon_classes[0]));
        }
        (*count)++;
    }
    return TRUE;
}

static void q83_icon_line(const char *tag, const char *name, HWND window)
{
    RECT rect;
    WINDOWPLACEMENT place;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(window, &place);
    probe_start("aicw");
    probe_str("f", tag);
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_u32("i", (DWORD) (IsIconic(window) != 0));
    probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_end();
}

static void q83_arrange(const char *tag)
{
    UINT answer;
    DWORD error;

    SetLastError(0x8383);
    answer = q83_iconic(GetDesktopWindow());
    error = GetLastError();
    q83_pump(Q83_SETTLE_MS);
    probe_start("aic");
    probe_str("f", tag);
    probe_u32("r", answer);
    if (error == 0x8383) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
    probe_end();
}

static void q83_iconic_part(void)
{
    MINIMIZEDMETRICS metrics;
    DWORD count = 0;
    HWND window;
    HWND second;

    probe_phase("aic");
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    probe_start("mm");
    probe_u32("r", (DWORD) (SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(metrics),
                                                   &metrics, 0) != 0));
    probe_s32("w", (long) metrics.iWidth);
    probe_s32("h", (long) metrics.iHorzGap);
    probe_s32("v", (long) metrics.iVertGap);
    probe_hex("arr", (DWORD) metrics.iArrange);
    probe_end();
    if (q83_iconic == NULL) {
        probe_start("aic");
        probe_str("missing", "ArrangeIconicWindows");
        probe_end();
        return;
    }
    EnumWindows((WNDENUMPROC) q83_other_icon, (LPARAM) &count);
    if (count != 0) {
        probe_start("aicskip");
        probe_u32("n", count);
        probe_str("c0", q83_icon_classes[0]);
        probe_str("c1", count > 1 ? q83_icon_classes[1] : "-");
        probe_str("c2", count > 2 ? q83_icon_classes[2] : "-");
        probe_end();
        return;
    }
    q83_arrange("none");
    window = q83_window("Q83 i", 0, WS_OVERLAPPEDWINDOW, 60, 60, 160, 100, NULL);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    ShowWindow(window, SW_SHOWMINNOACTIVE);
    q83_pump(Q83_SETTLE_MS);
    q83_icon_line("pre1", "i1", window);
    q83_arrange("one");
    q83_icon_line("post1", "i1", window);
    /* Another iconic window beside it. */
    second = q83_window("Q83 j", 0, WS_OVERLAPPEDWINDOW, 100, 100, 160, 100, NULL);
    ShowWindow(second, SW_SHOWNOACTIVATE);
    ShowWindow(second, SW_SHOWMINNOACTIVE);
    q83_pump(Q83_SETTLE_MS);
    q83_icon_line("pre2", "i1", window);
    q83_icon_line("pre2", "i2", second);
    q83_arrange("two");
    q83_icon_line("post2", "i1", window);
    q83_icon_line("post2", "i2", second);
    DestroyWindow(second);
    DestroyWindow(window);
    q83_pump(Q83_DROP_MS);
}

/* ---- Q83TRAY: what a type-1 window is told ---------------------------------------- */

static void q83_hook_name(HWND window, const char *label)
{
    if (window != NULL && q83_hook_count < Q83_HOOK_NAMES) {
        q83_hook_handles[q83_hook_count] = window;
        q83_hook_labels[q83_hook_count] = label;
        q83_hook_count++;
    }
    if (window != NULL) {
        probe_name_window(window, label);
    }
}

/* A handle Windows 95 gave as 16 bits: one of the part's windows, the newest first. */
static const char *q83_hook_label(DWORD value)
{
    DWORD index;

    if (value == 0) {
        return "0";
    }
    if (HIWORD(value) != 0) {
        return "hi";
    }
    for (index = q83_hook_count; index > 0; index--) {
        if ((DWORD) q83_hook_handles[index - 1] == value) {
            return q83_hook_labels[index - 1];
        }
    }
    if (q83_k != NULL && (DWORD) q83_k == value) {
        return "k";
    }
    return IsWindow((HWND) value) ? "other" : "gone";
}

static void q83_message_label(const char *key, UINT message)
{
    if (message == q83_msg_shellhook) {
        probe_str(key, "sh");
    } else if (message == q83_msg_created) {
        probe_str(key, "owc");
    } else if (message == q83_msg_destroyed) {
        probe_str(key, "owd");
    } else if (message == q83_msg_activate) {
        probe_str(key, "asw");
    } else if (q83_format_name != NULL && q83_format_name(message, q83_text, 25) > 0) {
        probe_str(key, q83_text);
    } else {
        probe_hex(key, message);
    }
}

static void q83_arrivals_print(const char *step)
{
    DWORD index;
    RECT rect;

    q83_pump(Q83_HOOK_PUMP_MS);
    for (index = 0; index < q83_arrival_count; index++) {
        const Q83Arrival *arrival = &q83_arrivals[index];
        char kind[2];

        kind[0] = arrival->kind;
        kind[1] = '\0';
        probe_start("hka");
        probe_str("s", step);
        probe_window("to", (HWND) q83_hook_handles[0]);
        probe_str("k", kind);
        q83_message_label("m", arrival->message);
        probe_hex("c", (DWORD) arrival->code);
        if (arrival->has_rect) {
            probe_str("l", "rect");
        } else {
            probe_str("l", q83_hook_label((DWORD) arrival->lparam));
        }
        probe_end();
        if (arrival->has_rect) {
            rect.left = arrival->rect[0];
            rect.top = arrival->rect[1];
            rect.right = arrival->rect[2];
            rect.bottom = arrival->rect[3];
            probe_start("hkr");
            probe_str("s", step);
            probe_str("w", q83_hook_label(arrival->rect_window));
            probe_rect("rc", &rect);
            probe_end();
        }
    }
    probe_start("hkn");
    probe_str("s", step);
    probe_u32("n", q83_arrival_count);
    probe_u32("lost", q83_arrival_lost);
    probe_end();
    q83_arrival_count = 0;
    q83_arrival_lost = 0;
}

static void q83_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    SetLastError(0x8383);
    answer = q83_shell_hook(window, type);
    error = GetLastError();
    probe_start("hkreg");
    probe_str("f", tag);
    probe_u32("t", type);
    /* Type 2 can answer the window's own 16-bit handle. */
    if (window != NULL && ((DWORD) answer & 0xFFFF) == ((DWORD) window & 0xFFFF)) {
        probe_str("r", "hwnd");
    } else {
        probe_s32("r", (long) answer);
    }
    if (error == 0x8383) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
    probe_end();
}

static HWND q83_hook_window(const char *title, DWORD ex_style, DWORD style, HWND parent)
{
    return CreateWindowExA(ex_style, Q83_CLASS, title, style, 120, 100, 200, 120, parent, NULL,
                           q83_instance, NULL);
}

static void q83_hook_part(void)
{
    HWND receiver;
    HWND anchor;
    HWND target;
    HWND owned;
    HWND tool;
    PROCESS_INFORMATION process;
    DWORD code = 0;
    DWORD start;

    probe_phase("hook");
    q83_msg_shellhook = RegisterWindowMessageA("SHELLHOOK");
    q83_msg_created = RegisterWindowMessageA("OTHERWINDOWCREATED");
    q83_msg_destroyed = RegisterWindowMessageA("OTHERWINDOWDESTROYED");
    q83_msg_activate = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    probe_start("hkmsg");
    probe_u32("reg", (DWORD) (q83_msg_shellhook >= 0xC000));
    probe_end();
    if (q83_shell_hook == NULL) {
        probe_start("hook");
        probe_str("missing", "RegisterShellHook");
        probe_end();
        return;
    }
    probe_forget_windows(0);
    q83_name_count = 0;
    q83_hook_count = 0;
    receiver = CreateWindowA(Q83_HOOK_CLASS, "Q83 hooked", WS_OVERLAPPEDWINDOW, 20, 20, 160, 100,
                             NULL, NULL, q83_instance, NULL);
    anchor = q83_window("Q83 base", 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400, 280, 200, 150, NULL);
    q83_hook_name(receiver, "hr");
    q83_hook_name(anchor, "hb");
    SetForegroundWindow(anchor);
    q83_pump(Q83_SETTLE_MS);
    q83_arrival_count = 0;
    q83_arrival_lost = 0;

    q83_register_line("hr", receiver, 1);
    q83_arrivals_print("reg");
    target = q83_hook_window("Q83 target", 0, WS_OVERLAPPEDWINDOW, NULL);
    q83_hook_name(target, "ht");
    q83_arrivals_print("make");
    ShowWindow(target, SW_SHOW);
    q83_arrivals_print("show");
    SetWindowTextA(target, "Q83 retitled");
    q83_arrivals_print("title");
    SetForegroundWindow(anchor);
    q83_arrivals_print("actbase");
    SetForegroundWindow(target);
    q83_arrivals_print("act");
    ShowWindow(target, SW_MINIMIZE);
    q83_arrivals_print("min");
    ShowWindow(target, SW_RESTORE);
    q83_arrivals_print("restore");
    ShowWindow(target, SW_HIDE);
    q83_arrivals_print("hide");
    DestroyWindow(target);
    q83_arrivals_print("kill");

    owned = q83_hook_window("Q83 owned", 0, WS_OVERLAPPEDWINDOW, anchor);
    q83_hook_name(owned, "hw");
    ShowWindow(owned, SW_SHOWNOACTIVATE);
    q83_arrivals_print("ownshow");
    DestroyWindow(owned);
    q83_arrivals_print("ownkill");
    tool = q83_hook_window("Q83 tool", WS_EX_TOOLWINDOW, WS_OVERLAPPEDWINDOW, NULL);
    q83_hook_name(tool, "hl");
    ShowWindow(tool, SW_SHOWNOACTIVATE);
    q83_arrivals_print("toolshow");
    DestroyWindow(tool);
    q83_arrivals_print("toolkill");

    /* Another process's window, shown and destroyed there; this one is active again after. */
    if (probe_spawn_self(Q83_FLASH, &process)) {
        start = GetTickCount();
        while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 6000) {
            q83_pump(0);
        }
        if (WaitForSingleObject(process.hProcess, 0) != WAIT_OBJECT_0) {
            SetForegroundWindow(anchor);
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    q83_arrivals_print("proc");
    probe_start("hkproc");
    probe_hex("code", code);
    probe_end();
    SetForegroundWindow(anchor);
    q83_arrivals_print("actback");

    q83_register_line("hr", receiver, 0);
    q83_arrivals_print("unreg");
    target = q83_hook_window("Q83 after", 0, WS_OVERLAPPEDWINDOW, NULL);
    q83_hook_name(target, "ha");
    ShowWindow(target, SW_SHOW);
    DestroyWindow(target);
    q83_arrivals_print("after");

    DestroyWindow(anchor);
    DestroyWindow(receiver);
    q83_pump(Q83_DROP_MS);
}

/* ---- the entry -------------------------------------------------------------------- */

static void q83_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    q83_close = (Q83Close) GetProcAddress(user, "CloseWindow");
    q83_iconic = (Q83Iconic) GetProcAddress(user, "ArrangeIconicWindows");
    q83_format_name = (Q83FormatName) GetProcAddress(user, "GetClipboardFormatNameA");
    q83_shell_hook = shell != NULL ? (Q83ShellHook) GetProcAddress(shell, (LPCSTR) 181) : NULL;
    probe_start("bind");
    probe_u32("close", (DWORD) (q83_close != NULL));
    probe_u32("aic", (DWORD) (q83_iconic != NULL));
    probe_u32("fmt", (DWORD) (q83_format_name != NULL));
    probe_u32("hook", (DWORD) (q83_shell_hook != NULL));
    probe_end();
}

static void q83_absent(void)
{
    static const char *const parts[] = {"acts", "aic", "hook"};
    DWORD index;

    probe_start("tray");
    probe_str("found", "absent");
    probe_end();
    for (index = 0; index < 3; index++) {
        probe_start("part");
        probe_str("p", parts[index]);
        probe_str("r", "absent");
        probe_end();
    }
}

void w95t_entry(void)
{
    char depth[8];
    DWORD index;
    DWORD limit;

    probe_no_fault_box();
    q83_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q83_PEER)) {
        q83_peer();
    }
    if (probe_has_argument(Q83_FLASH)) {
        q83_flash();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q83_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q83_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q83_DEPTH, "1");
    if (probe_has_argument(Q83_TRAY)) {
        q83_id = Q83_TRAY_ID;
        q83_tray_mode = 1;
    }
    q83_started = GetTickCount();
    q83_main_tid = GetCurrentThreadId();
    probe_begin(q83_id);
    probe_in_init(q83_id);
    probe_env("start");
    q83_bind();
    q83_register(Q83_CLASS, q83_proc);
    q83_register(Q83_THREAD_CLASS, q83_thread_proc);
    q83_register(Q83_BOX_CLASS, q83_box_proc);
    q83_register(Q83_HOOK_CLASS, q83_hook_proc);

    if (q83_tray_mode && FindWindowA(Q83_TRAY_CLASS, NULL) == NULL) {
        q83_absent();
        probe_env("end");
        probe_finish();
    }

    q83_box = CreateWindowA(Q83_BOX_CLASS, "Q83 box", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                            q83_instance, NULL);
    probe_phase("setup");
    q83_peer_start();
    q83_thread_start();
    q83_setup();

    limit = q83_tray_mode ? Q83_TRAY_LATE_MS : Q83_LATE_MS;
    for (index = 0; index < sizeof(q83_cases) / sizeof(q83_cases[0]); index++) {
        const Q83Case *one = &q83_cases[index];

        if (q83_tray_mode && !one->tray) {
            continue;
        }
        if (q83_too_late(one->name, limit)) {
            continue;
        }
        q83_case(one);
    }
    q83_last();
    if (q83_own_k && q83_k != NULL) {
        DestroyWindow(q83_k);
    }
    q83_k = q83_tray_mode ? q83_k : NULL;
    q83_pump(Q83_DROP_MS);

    if (q83_tray_mode) {
        if (!q83_too_late("aic", Q83_HOOK_LATE_MS)) {
            q83_iconic_part();
        }
        if (!q83_too_late("hook", Q83_HOOK_LATE_MS)) {
            q83_hook_part();
        }
    }
    DestroyWindow(q83_box);
    q83_pump(Q83_DROP_MS);
    probe_env("end");
    probe_finish();
}
