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
 * The end of a session and the Run box. A windowed program; two entries share
 * it, each with its own trace, run after every other entry but Q84SWCH:
 *
 *   Q92RUN (/run): SHELL32's Run box (#61, RunFileDlg), its command typed and
 *     OK pressed by a timer of its owner that the box's own loop dispatches:
 *     a command that starts (this program with /q92ran, which sets the event
 *     Q92RAN, writes its command line into the shared block Q92SHARE and
 *     ends), a file that is not there and a directory that is not there. Each
 *     box Windows 95 shows is read, shot and closed, then the Run box is
 *     cancelled. HKCU\...\Explorer\RunMRU is read before and after each, and
 *     put back as it was, in every outcome, before the verdict;
 *   Q92END (no word): ExitWindowsEx(EWX_LOGOFF), called by a child (/q92ewx)
 *     while windows of this program (one hidden, one on another thread), of
 *     the child (one owned, one a child window) and the child's refuser are
 *     the top of the z-order, in that order: the order WM_QUERYENDSESSION
 *     goes in, its wParam and lParam, who is then told WM_ENDSESSION and how,
 *     and what the call answers.
 *
 * How the log-off cannot end the session. The refuser (class W95T_Q92N)
 * answers FALSE to every WM_QUERYENDSESSION. Before the call this program
 * makes each of its windows and the child's topmost in a fixed order and reads
 * the z-order back: the child calls only when no window of anyone else stands
 * above the refuser, so that if the windows are asked from the top down, as
 * Windows 3.1 asked them, nobody else is asked before the log-off is refused.
 * Below the refuser stands a second one of this program's (pl), so that
 * windows asked past the first refusal meet another. The child keeps its
 * refuser up until it has been asked and the call has answered, 25 s at most.
 * A guard thread answers any box that comes up meanwhile, of any program,
 * with IDCANCEL, WM_CLOSE, IDNO or its No or Cancel button, never OK or Yes.
 *
 * Every name this project's kernel may lack is taken with GetProcAddress, the
 * Run box by its ordinal. A child never writes a line; only the first thread
 * writes lines.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"

#define Q92_ID "Q92END"
#define Q92_RUN_ID "Q92RUN"
#define Q92_RUN "/run"
#define Q92_EWX "/q92ewx"
#define Q92_RAN "/q92ran"
#define Q92_SHARE_NAME "Q92SHARE"
#define Q92_READY "Q92READY"
#define Q92_GO "Q92GO"
#define Q92_RAN_EVENT "Q92RAN"
#define Q92_DEPTH "Q92DEPTH"
#define Q92_SENTINEL 0x9292UL
#define Q92_CODE 0x92000000UL
#define Q92_TIMER 0x92
#define Q92_TICK_MS 300
#define Q92_TICKS_MAX 20
#define Q92_GUARD_MS 10000
#define Q92_MRU "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"
#define Q92_VALUES 32
#define Q92_DATA 512
#define Q92_ARRIVALS 48
#define Q92_BOXES 8
#define Q92_SEEN 32
#define Q92_STATICS 4
#define Q92_STATIC_TEXT 200
#define Q92_TMP "C:\\W95T\\TMP"
#define Q92_WORK "C:\\W95T\\TMP\\Q92"
#define Q92_RAN_WAIT_MS 5000
#define Q92_CHILD_MS 35000
#define Q92_KEEP_MS 25000

/* The Run box's command combo box (Q80RISK). */
#define Q92_COMBO 12298

#ifndef ENDSESSION_LOGOFF
#define ENDSESSION_LOGOFF 0x80000000UL
#endif

/* The session's windows: this program's, then the child's. */
#define Q92_PA 0
#define Q92_PH 1
#define Q92_PT 2
#define Q92_PB 3
#define Q92_PL 4
#define Q92_CA 5
#define Q92_CO 6
#define Q92_CK 7
#define Q92_R 8
#define Q92_WINDOWS 9

#define Q92_AGREE "W95T_Q92E"
#define Q92_REFUSE "W95T_Q92N"
#define Q92_OWNER "W95T_Q92W"
#define Q92_BYE (WM_USER + 0x92)

/* The 1994 headers predate the message; Windows 95's buttons take it. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

typedef DWORD(WINAPI *Q92RunDialog)(HWND owner, HICON icon, LPCSTR directory, LPCSTR title,
                                    LPCSTR description, UINT flags);

/* One WM_QUERYENDSESSION or WM_ENDSESSION, as the window that got it saw it. */
typedef struct Q92Arrival
{
    DWORD seq;
    DWORD who;
    DWORD message;
    DWORD wparam;
    DWORD lparam;
    DWORD answer;
} Q92Arrival;

/* What the child and the program the Run box starts leave for this program. */
typedef struct Q92Share
{
    LONG seq;
    Q92Arrival arrivals[Q92_ARRIVALS];
    DWORD windows[Q92_WINDOWS];
    DWORD skip;
    DWORD called;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD seq_at_return;
    DWORD refused;
    DWORD told;
    DWORD waited;
    DWORD alive;
    DWORD ran_length;
    char ran_command[300];
} Q92Share;

/* A saved RunMRU value. */
typedef struct Q92Value
{
    char name[64];
    DWORD type;
    DWORD size;
    BYTE data[Q92_DATA];
} Q92Value;

/* One box the guard or the Run box's reader saw. */
typedef struct Q92Box
{
    char title[32];
    char texts[Q92_STATICS][Q92_STATIC_TEXT];
    char buttons[48];
    DWORD statics;
    DWORD whose;
    DWORD round;
} Q92Box;

static const char *const q92_labels[Q92_WINDOWS] = {"pa", "ph", "pt", "pb", "pl",
                                                    "ca", "co", "ck", "r"};

static const char *q92_id = Q92_ID;
static HINSTANCE q92_instance;
static Q92Share *q92_share;
static HANDLE q92_share_mapping;
static Q92RunDialog q92_run_dialog;
static char q92_self[MAX_PATH];
static char q92_bin[MAX_PATH];
static char q92_text[640];
static char q92_name[64];
static BYTE q92_data[Q92_DATA];
static char q92_show[Q92_DATA];
static HWND q92_windows[Q92_WINDOWS];
static HANDLE q92_pt_ready;

/* RunMRU as it was. */
static Q92Value q92_saved[Q92_VALUES];
static DWORD q92_saved_count;
static LONG q92_saved_opened;

/* The Run box's reader. */
static HWND q92_owner;
static const char *q92_command;
static const char *q92_case;
static HWND q92_run_box;
static HWND q92_error_box;
static DWORD q92_ticks;
static DWORD q92_stage;
static DWORD q92_ok_enabled;
static DWORD q92_errors;
static int q92_in_tick;
static Q92Box q92_read_box;

/* The guard. */
static HWND q92_seen[Q92_SEEN];
static DWORD q92_seen_count;
static Q92Box q92_boxes[Q92_BOXES];
static HWND q92_box_windows[Q92_BOXES];
static volatile DWORD q92_box_count;
static volatile LONG q92_guard_stop;
static volatile DWORD q92_guard_until;
static volatile DWORD q92_guard_posts;
static volatile LONG q92_guard_any;
static DWORD q92_child_pid;

/* ---- helpers --------------------------------------------------------------- */

static void q92_arm(void)
{
    SetLastError(Q92_SENTINEL);
}

static void q92_error_value(DWORD error)
{
    if (error == Q92_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q92_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q92_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(20);
    }
}

static int q92_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static char q92_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* @p from into q92_text with this program's directory written "$". */
static DWORD q92_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD matched;

    while (from[index] != '\0' && used + 1 < sizeof(q92_text)) {
        for (matched = 0; q92_bin[matched] != '\0' &&
                          q92_upper(from[index + matched]) == q92_upper(q92_bin[matched]);
             matched++) {
        }
        if (matched != 0 && q92_bin[matched] == '\0') {
            q92_text[used++] = '$';
            index += matched;
            continue;
        }
        q92_text[used++] = from[index++];
    }
    q92_text[used] = '\0';
    return used;
}

/* A text in up to two 24-character fields from field @p first on. */
static void q92_fields(const char *text, DWORD length, DWORD first)
{
    static const char *const keys[10] = {"t0", "t1", "t2", "t3", "t4",
                                         "t5", "t6", "t7", "t8", "t9"};
    char piece[25];
    DWORD field;
    DWORD at;

    for (field = first; field < first + 2 && field < 10; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        probe_str(keys[field], at != 0 ? piece : "-");
    }
}

/* A text on lines of its own, substituted: its length and CRC, then up to 240 characters. */
static void q92_text_lines(const char *tag, const char *label, const char *text)
{
    DWORD length = q92_subst(text);
    DWORD first;

    probe_start(tag);
    probe_str("c", label);
    probe_u32("len", length);
    probe_hex("crc", probe_crc32(0, q92_text, length));
    probe_end();
    for (first = 0; first < 10 && first * 24 < length; first += 2) {
        probe_start(tag);
        probe_str("c", label);
        probe_u32("at", first * 24);
        q92_fields(q92_text, length, first);
        probe_end();
    }
}

static void q92_share_open(void)
{
    q92_share_mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 8192, Q92_SHARE_NAME);
    if (q92_share_mapping != NULL) {
        q92_share = (Q92Share *) MapViewOfFile(q92_share_mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static const char *q92_label_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return "null";
    }
    for (index = 0; index < Q92_WINDOWS; index++) {
        if (q92_windows[index] == window) {
            return q92_labels[index];
        }
    }
    return q92_ours(window) ? "ours" : "x";
}

/* ---- the session's windows ---------------------------------------------------- */

static LRESULT q92_session(HWND window, UINT message, WPARAM wparam, LPARAM lparam, BOOL agree)
{
    DWORD who = (DWORD) GetWindowLongA(window, GWL_USERDATA);
    LRESULT answer = message == WM_QUERYENDSESSION ? (LRESULT) agree : 0;
    LONG seq;

    if (q92_share != NULL) {
        /*
         * The sends come one at a time, so a plain count will do; and Windows
         * 95's InterlockedIncrement answers only the sign of the result.
         */
        seq = q92_share->seq + 1;
        q92_share->seq = seq;
        if (seq >= 1 && seq <= Q92_ARRIVALS) {
            Q92Arrival *arrival = &q92_share->arrivals[seq - 1];

            arrival->seq = (DWORD) seq;
            arrival->who = who;
            arrival->message = message;
            arrival->wparam = (DWORD) wparam;
            arrival->lparam = (DWORD) lparam;
            arrival->answer = (DWORD) answer;
        }
        if (who == Q92_R && message == WM_QUERYENDSESSION) {
            q92_share->refused++;
        }
        if (who == Q92_R && message == WM_ENDSESSION) {
            q92_share->told++;
        }
    }
    return answer;
}

static LRESULT CALLBACK q92_agree_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYENDSESSION || message == WM_ENDSESSION) {
        return q92_session(window, message, wparam, lparam, TRUE);
    }
    if (message == Q92_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The refusers: FALSE to every WM_QUERYENDSESSION, whatever the window's label. */
static LRESULT CALLBACK q92_refuse_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYENDSESSION) {
        q92_session(window, message, wparam, lparam, FALSE);
        return FALSE;
    }
    if (message == WM_ENDSESSION) {
        return q92_session(window, message, wparam, lparam, FALSE);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q92_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q92_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q92_register_all(void)
{
    q92_register(Q92_AGREE, q92_agree_proc);
    q92_register(Q92_REFUSE, q92_refuse_proc);
    q92_register(Q92_OWNER, DefWindowProcA);
}

/* One of the session's windows, labelled; topmost unless it is a child or owned. */
static HWND q92_make(DWORD label, const char *kind, DWORD style, long x, long y, HWND parent)
{
    DWORD extended = (style & WS_CHILD) != 0 || parent != NULL ? 0 : WS_EX_TOPMOST;
    HWND window = CreateWindowExA(extended, kind, q92_labels[label], style, x, y,
                                  (style & WS_CHILD) != 0 ? 40 : 140,
                                  (style & WS_CHILD) != 0 ? 20 : 70, parent, NULL, q92_instance,
                                  NULL);

    if (window != NULL) {
        SetWindowLongA(window, GWL_USERDATA, (LONG) label);
    }
    q92_windows[label] = window;
    if (q92_share != NULL) {
        q92_share->windows[label] = (DWORD) window;
    }
    return window;
}

/* ---- the children ----------------------------------------------------------- */

/* What the Run box started: says so and ends. */
static void q92_ran(void)
{
    HANDLE ran = CreateEventA(NULL, TRUE, FALSE, Q92_RAN_EVENT);
    const char *command = GetCommandLineA();
    DWORD index;

    q92_share_open();
    if (q92_share != NULL && command != NULL) {
        for (index = 0; index + 1 < sizeof(q92_share->ran_command) && command[index] != '\0';
             index++) {
            q92_share->ran_command[index] = command[index];
        }
        q92_share->ran_command[index] = '\0';
        q92_share->ran_length = (DWORD) lstrlenA(command);
    }
    if (ran != NULL) {
        SetEvent(ran);
    }
    ExitProcess(Q92_CODE | 0x0A);
}

static void q92_child_pump(HANDLE until, DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (until != NULL && WaitForSingleObject(until, 20) == WAIT_OBJECT_0) {
            return;
        }
        if (until == NULL) {
            Sleep(20);
        }
    }
}

/* The child: its windows, then the call once it is told it may make it. */
static void q92_ewx_child(void)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q92_READY);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q92_GO);
    MSG message;
    DWORD start;
    DWORD waited;
    DWORD answer;
    DWORD error;

    q92_share_open();
    if (q92_share == NULL || ready == NULL || go == NULL) {
        ExitProcess(Q92_CODE | 0xEF);
    }
    q92_register_all();
    q92_make(Q92_R, Q92_REFUSE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 470, 250, NULL);
    q92_make(Q92_CA, Q92_AGREE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 470, 20, NULL);
    q92_make(Q92_CO, Q92_AGREE, WS_POPUP | WS_CAPTION | WS_VISIBLE, 490, 100,
             q92_windows[Q92_CA]);
    q92_make(Q92_CK, Q92_AGREE, WS_CHILD | WS_VISIBLE, 4, 4, q92_windows[Q92_CA]);
    SetEvent(ready);
    start = GetTickCount();
    while (WaitForSingleObject(go, 20) != WAIT_OBJECT_0 && GetTickCount() - start < 15000) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
    }
    if (WaitForSingleObject(go, 0) == WAIT_OBJECT_0 && q92_share->skip == 0 &&
        q92_windows[Q92_R] != NULL && IsWindow(q92_windows[Q92_R])) {
        q92_share->called = 1;
        q92_arm();
        start = GetTickCount();
        answer = (DWORD) ExitWindowsEx(EWX_LOGOFF, 0);
        error = GetLastError();
        q92_share->elapsed = GetTickCount() - start;
        q92_share->seq_at_return = (DWORD) q92_share->seq;
        q92_share->answer = answer;
        q92_share->error = error;
        /*
         * The refuser stays up until it has been asked and the call has
         * answered: a log-off still under way must still meet it.
         */
        start = GetTickCount();
        for (;;) {
            q92_child_pump(NULL, 20);
            waited = GetTickCount() - start;
            if (answer == 0 && waited >= 1500) {
                break;
            }
            if (answer != 0 && q92_share->refused != 0 && waited >= 2000) {
                break;
            }
            if (waited >= Q92_KEEP_MS) {
                break;
            }
        }
        q92_share->waited = GetTickCount() - start;
    }
    q92_share->alive = (DWORD) (IsWindow(q92_windows[Q92_CA]) && IsWindow(q92_windows[Q92_CO]) &&
                                IsWindow(q92_windows[Q92_CK]) && IsWindow(q92_windows[Q92_R]));
    DestroyWindow(q92_windows[Q92_CO]);
    DestroyWindow(q92_windows[Q92_CA]);
    DestroyWindow(q92_windows[Q92_R]);
    ExitProcess(Q92_CODE | 0x0E);
}

/* ---- the guard ------------------------------------------------------------------ */

static int q92_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q92_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q92_is_box(window) && q92_seen_count < Q92_SEEN) {
        q92_seen[q92_seen_count++] = window;
    }
    return TRUE;
}

/* A box's texts and buttons. */
static BOOL CALLBACK q92_box_child(HWND window, LPARAM parameter)
{
    Q92Box *box = (Q92Box *) parameter;
    char name[16];
    char text[24];
    DWORD used;

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "Static") == 0 && box->statics < Q92_STATICS) {
        box->texts[box->statics][0] = '\0';
        if (GetWindowTextA(window, box->texts[box->statics], Q92_STATIC_TEXT) > 0) {
            box->statics++;
        }
    } else if (lstrcmpiA(name, "Button") == 0) {
        probe_zero(text, sizeof(text));
        GetWindowTextA(window, text, sizeof(text));
        used = (DWORD) lstrlenA(box->buttons);
        if (used + (DWORD) lstrlenA(text) + 2 < sizeof(box->buttons)) {
            if (used != 0) {
                lstrcatA(box->buttons, ",");
            }
            lstrcatA(box->buttons, text);
        }
    }
    return TRUE;
}

static void q92_box_read(Q92Box *box, HWND window)
{
    DWORD pid = 0;

    probe_zero(box, sizeof(*box));
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : (pid == q92_child_pid ? 2 : 3);
    EnumChildWindows(window, q92_box_child, (LPARAM) box);
}

/* A No or Cancel button, never OK or Yes. */
static BOOL CALLBACK q92_find_no(HWND window, LPARAM parameter)
{
    HWND *found = (HWND *) parameter;
    char name[16];
    char text[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "Button") != 0) {
        return TRUE;
    }
    probe_zero(text, sizeof(text));
    GetWindowTextA(window, text, sizeof(text));
    if (lstrcmpiA(text, "No") == 0 || lstrcmpiA(text, "&No") == 0 ||
        lstrcmpiA(text, "Cancel") == 0 || lstrcmpiA(text, "&Cancel") == 0) {
        *found = window;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK q92_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;

    (void) parameter;
    if (!q92_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q92_seen_count; index++) {
        if (q92_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q92_box_count; index++) {
        if (q92_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q92_box_count >= Q92_BOXES) {
        return TRUE;
    }
    q92_box_read(&q92_boxes[q92_box_count], window);
    q92_box_windows[q92_box_count] = window;
    q92_box_count++;
    return TRUE;
}

/*
 * Any new box, of any program: IDCANCEL, WM_CLOSE, IDNO, then a click on its
 * No or Cancel button, a round of 250 ms each. With q92_guard_any clear, only
 * this process's boxes, and only past q92_guard_until.
 */
static DWORD WINAPI q92_guard(LPVOID parameter)
{
    DWORD index;
    HWND window;
    HWND button;

    (void) parameter;
    while (!q92_guard_stop) {
        Sleep(250);
        if (q92_guard_stop) {
            break;
        }
        if (!q92_guard_any && (long) (GetTickCount() - q92_guard_until) < 0) {
            continue;
        }
        EnumWindows(q92_watch_one, 0);
        for (index = 0; index < q92_box_count; index++) {
            window = q92_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q92_box_windows[index] = NULL;
                continue;
            }
            if (!q92_guard_any && !q92_ours(window)) {
                continue;
            }
            q92_boxes[index].round++;
            q92_guard_posts++;
            switch (q92_boxes[index].round) {
            case 1:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 2:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            case 3:
                PostMessageA(window, WM_COMMAND, IDNO, 0);
                break;
            default:
                button = NULL;
                EnumChildWindows(window, q92_find_no, (LPARAM) &button);
                if (button != NULL) {
                    PostMessageA(button, BM_CLICK, 0, 0);
                }
                break;
            }
        }
    }
    return 0;
}

static HANDLE q92_guard_start(int any, DWORD ms)
{
    DWORD id;

    q92_seen_count = 0;
    q92_box_count = 0;
    q92_guard_posts = 0;
    EnumWindows(q92_snapshot_one, 0);
    q92_guard_any = any;
    q92_guard_until = GetTickCount() + ms;
    q92_guard_stop = 0;
    return CreateThread(NULL, 0, q92_guard, NULL, 0, &id);
}

static void q92_box_lines(const char *tag, const Q92Box *box, DWORD index, int gone)
{
    DWORD text;

    probe_start(tag);
    probe_u32("n", index);
    probe_u32("whose", box->whose);
    probe_u32("closes", box->round);
    probe_u32("gone", (DWORD) gone);
    probe_str("t", box->title);
    probe_end();
    probe_start("boxb");
    probe_u32("n", index);
    probe_u32("statics", box->statics);
    probe_str("b", box->buttons[0] != '\0' ? box->buttons : "-");
    probe_end();
    for (text = 0; text < box->statics; text++) {
        q92_text_lines("boxs", "text", box->texts[text]);
    }
}

static void q92_guard_end(HANDLE thread)
{
    DWORD index;

    q92_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q92_box_count; index++) {
        q92_box_lines("guardbox", &q92_boxes[index], index, q92_box_windows[index] == NULL);
    }
    probe_start("guard");
    probe_u32("boxes", q92_box_count);
    probe_u32("posts", q92_guard_posts);
    probe_end();
}

/* ---- RunMRU ------------------------------------------------------------------ */

static void q92_value_lines(const char *tag, DWORD index, const char *name, DWORD type,
                            const BYTE *data, DWORD size)
{
    DWORD end = size;

    probe_start("rv");
    probe_str("k", tag);
    probe_u32("i", index);
    probe_str("n", name[0] != '\0' ? name : "(default)");
    probe_u32("t", type);
    probe_u32("sz", size);
    probe_hex("crc", probe_crc32(0, data, size));
    /* The last byte before the terminators: RunMRU ends each command with \1. */
    while (end > 0 && data[end - 1] == 0) {
        end--;
    }
    if (end != 0) {
        probe_hex("last", data[end - 1]);
    }
    probe_end();
    if ((type == REG_SZ || type == REG_EXPAND_SZ) && size != 0) {
        DWORD length = 0;

        while (length < size && length < sizeof(q92_show) - 1 && data[length] != 0) {
            q92_show[length] = (char) data[length];
            length++;
        }
        q92_show[length] = '\0';
        q92_text_lines("rvs", name, q92_show);
    }
}

/* Every value of RunMRU on lines; with @p save, kept in q92_saved too. */
static void q92_mru(const char *tag, int save)
{
    HKEY key = NULL;
    LONG opened = RegOpenKeyExA(HKEY_CURRENT_USER, Q92_MRU, 0, KEY_READ, &key);
    DWORD index;
    DWORD count = 0;

    if (save) {
        q92_saved_opened = opened;
        q92_saved_count = 0;
    }
    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < Q92_VALUES; index++) {
            DWORD name_size = sizeof(q92_name);
            DWORD data_size = Q92_DATA;
            DWORD type = 0;
            LONG answer;

            probe_zero(q92_data, Q92_DATA);
            q92_name[0] = '\0';
            answer = RegEnumValueA(key, index, q92_name, &name_size, NULL, &type, q92_data,
                                   &data_size);
            if (answer != ERROR_SUCCESS) {
                break;
            }
            count++;
            if (save && q92_saved_count < Q92_VALUES) {
                Q92Value *value = &q92_saved[q92_saved_count++];
                DWORD at;

                lstrcpyA(value->name, q92_name);
                value->type = type;
                value->size = data_size;
                for (at = 0; at < data_size && at < Q92_DATA; at++) {
                    value->data[at] = q92_data[at];
                }
            }
            q92_value_lines(tag, index, q92_name, type, q92_data, data_size);
        }
        RegCloseKey(key);
    }
    probe_start("mru");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_u32("n", count);
    probe_end();
}

/* RunMRU as it was: its values now gone, the saved ones written back, or the key gone. */
static void q92_mru_restore(void)
{
    HKEY key = NULL;
    DWORD index;
    DWORD removed = 0;
    DWORD written = 0;
    LONG opened;

    opened = RegOpenKeyExA(HKEY_CURRENT_USER, Q92_MRU, 0, KEY_ALL_ACCESS, &key);
    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < 64; index++) {
            DWORD name_size = sizeof(q92_name);

            q92_name[0] = '\0';
            if (RegEnumValueA(key, 0, q92_name, &name_size, NULL, NULL, NULL, NULL) !=
                ERROR_SUCCESS) {
                break;
            }
            if (RegDeleteValueA(key, q92_name) != ERROR_SUCCESS) {
                break;
            }
            removed++;
        }
        for (index = 0; index < q92_saved_count; index++) {
            if (RegSetValueExA(key, q92_saved[index].name, 0, q92_saved[index].type,
                               q92_saved[index].data, q92_saved[index].size) == ERROR_SUCCESS) {
                written++;
            }
        }
        RegCloseKey(key);
    }
    if (q92_saved_opened != ERROR_SUCCESS) {
        RegDeleteKeyA(HKEY_CURRENT_USER, Q92_MRU);
    }
    probe_start("mrurestore");
    probe_s32("r", opened);
    probe_u32("removed", removed);
    probe_u32("written", written);
    probe_u32("of", q92_saved_count);
    probe_end();
}

/* ---- Q92RUN: the Run box ----------------------------------------------------- */

typedef struct Q92Seek
{
    HWND skip;
    HWND found;
} Q92Seek;

static BOOL CALLBACK q92_seek_one(HWND window, LPARAM parameter)
{
    Q92Seek *seek = (Q92Seek *) parameter;

    if (window != seek->skip && q92_is_box(window) && q92_ours(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The first visible dialog of this process other than @p skip. */
static HWND q92_seek(HWND skip)
{
    Q92Seek seek;

    seek.skip = skip;
    seek.found = NULL;
    EnumWindows(q92_seek_one, (LPARAM) &seek);
    return seek.found;
}

static void q92_dialog_line(const char *tag, HWND dialog)
{
    RECT rect;
    HWND owner = GetWindow(dialog, GW_OWNER);

    q92_name[0] = '\0';
    GetWindowTextA(dialog, q92_name, sizeof(q92_name));
    GetWindowRect(dialog, &rect);
    probe_start(tag);
    probe_str("c", q92_case);
    probe_str("t", q92_name);
    probe_rect("rc", &rect);
    probe_str("own", owner == q92_run_box && owner != NULL ? "run"
                     : owner == q92_owner                  ? "ow"
                     : owner == NULL                       ? "null"
                                                           : "other");
    probe_end();
}

/* The Run box's command: its text set, CBN_EDITCHANGE told, OK pressed. */
static void q92_type_and_ok(HWND dialog)
{
    HWND combo = GetDlgItem(dialog, Q92_COMBO);
    HWND ok = GetDlgItem(dialog, IDOK);

    if (combo == NULL || ok == NULL) {
        probe_start("runtype");
        probe_str("c", q92_case);
        probe_set("combo", combo);
        probe_set("ok", ok);
        probe_end();
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        q92_stage = 3;
        return;
    }
    SendMessageA(combo, WM_SETTEXT, 0, (LPARAM) q92_command);
    SendMessageA(dialog, WM_COMMAND, MAKEWPARAM(Q92_COMBO, CBN_EDITCHANGE), (LPARAM) combo);
    q92_ok_enabled = (DWORD) (IsWindowEnabled(ok) != 0);
    q92_text[0] = '\0';
    GetWindowTextA(combo, q92_text, sizeof(q92_text));
    probe_start("runtype");
    probe_str("c", q92_case);
    probe_u32("ok_en", q92_ok_enabled);
    probe_u32("len", (DWORD) lstrlenA(q92_text));
    probe_end();
    PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM) ok);
    q92_stage = 1;
}

/*
 * Stage 0 types the command and presses OK; then any second box (the error)
 * is read, shot and closed; once it has gone, or after three ticks, the Run
 * box's command is read and the box cancelled. It answers an int, as the 1994
 * headers' TIMERPROC has it.
 */
static int CALLBACK q92_run_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND box;
    HWND other;
    char shot[12];

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q92_in_tick) {
        return 0;
    }
    q92_in_tick = 1;
    q92_ticks++;
    box = q92_run_box != NULL && IsWindow(q92_run_box) ? q92_run_box : q92_seek(NULL);
    other = box != NULL ? q92_seek(box) : NULL;
    if (q92_ticks >= Q92_TICKS_MAX) {
        if (other != NULL) {
            PostMessageA(other, WM_COMMAND, IDCANCEL, 0);
        }
        if (box != NULL) {
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        }
    } else if (box != NULL && q92_stage == 0) {
        q92_run_box = box;
        q92_dialog_line("runbox", box);
        q92_type_and_ok(box);
    } else if (other != NULL && other != q92_error_box) {
        q92_error_box = other;
        q92_errors++;
        q92_dialog_line("errbox", other);
        q92_box_read(&q92_read_box, other);
        q92_box_lines("errboxt", &q92_read_box, q92_errors, 0);
        lstrcpyA(shot, "Q92R");
        lstrcatA(shot, q92_case);
        shot[8] = '\0';
        probe_shot(shot, 0);
        PostMessageA(other, WM_COMMAND, IDOK, 0);
    } else if (other != NULL) {
        PostMessageA(other, WM_COMMAND, IDCANCEL, 0);
    } else if (box != NULL && q92_stage == 1 && (q92_error_box != NULL || q92_ticks >= 4)) {
        q92_text[0] = '\0';
        GetWindowTextA(GetDlgItem(box, Q92_COMBO), q92_text, sizeof(q92_text));
        q92_text_lines("runleft", q92_case, q92_text);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q92_stage = 2;
    } else if (box != NULL && q92_stage == 2) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
    q92_in_tick = 0;
    return 0;
}

static void q92_run_case(const char *label, const char *command)
{
    HANDLE ran = CreateEventA(NULL, TRUE, FALSE, Q92_RAN_EVENT);
    HANDLE guard;
    DWORD answer;
    DWORD error;
    DWORD started = 0;

    q92_case = label;
    q92_command = command;
    q92_run_box = NULL;
    q92_error_box = NULL;
    q92_ticks = 0;
    q92_stage = 0;
    q92_ok_enabled = 0;
    q92_errors = 0;
    q92_in_tick = 0;
    if (ran != NULL) {
        ResetEvent(ran);
    }
    if (q92_share != NULL) {
        q92_share->ran_length = 0;
        q92_share->ran_command[0] = '\0';
    }
    SetForegroundWindow(q92_owner);
    q92_pump(100);
    guard = q92_guard_start(0, Q92_GUARD_MS);
    SetTimer(q92_owner, Q92_TIMER, Q92_TICK_MS, q92_run_tick);
    probe_in_watch(12000);
    q92_arm();
    answer = q92_run_dialog(q92_owner, NULL, NULL, NULL, NULL, 0);
    error = GetLastError();
    probe_in_watch_off();
    KillTimer(q92_owner, Q92_TIMER);
    if (ran != NULL) {
        started = WaitForSingleObject(ran, label[0] == 'o' ? Q92_RAN_WAIT_MS : 300) ==
                  WAIT_OBJECT_0;
    }
    q92_guard_end(guard);
    probe_start("run");
    probe_str("c", label);
    probe_hex("r", answer);
    q92_error_value(error);
    probe_u32("stage", q92_stage);
    probe_u32("errors", q92_errors);
    probe_u32("ticks", q92_ticks);
    probe_u32("ran", started);
    probe_u32("left", (DWORD) (q92_seek(NULL) != NULL));
    probe_end();
    if (started && q92_share != NULL) {
        q92_text_lines("rancmd", label, q92_share->ran_command);
    }
    q92_mru(label, 0);
    if (ran != NULL) {
        CloseHandle(ran);
    }
}

static void q92_run(void)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    char command[MAX_PATH + 16];

    q92_phase("run");
    q92_run_dialog = shell != NULL ? (Q92RunDialog) GetProcAddress(shell, (LPCSTR) 61) : NULL;
    probe_start("bind");
    probe_set("shell", shell);
    probe_set("run", (const void *) q92_run_dialog);
    probe_end();
    q92_mru("before", 1);
    if (q92_run_dialog != NULL) {
        q92_owner = CreateWindowA(Q92_OWNER, "Q92 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200,
                                  150, 240, 120, NULL, NULL, q92_instance, NULL);
        CreateDirectoryA(Q92_TMP, NULL);
        CreateDirectoryA(Q92_WORK, NULL);
        lstrcpyA(command, q92_self);
        lstrcatA(command, " " Q92_RAN);
        q92_run_case("ok", command);
        q92_run_case("nofile", Q92_WORK "\\NOSUCH.EXE");
        q92_run_case("nodir", "C:\\Q92NODIR\\NOSUCH.EXE");
        RemoveDirectoryA(Q92_WORK);
        RemoveDirectoryA(Q92_TMP);
        DestroyWindow(q92_owner);
        q92_pump(100);
    }
    q92_mru_restore();
    q92_mru("restored", 0);
    if (shell != NULL) {
        FreeLibrary(shell);
    }
}

/* ---- Q92END: ExitWindowsEx ---------------------------------------------------- */

static DWORD WINAPI q92_pt_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q92_make(Q92_PT, Q92_AGREE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 40, 110, NULL);
    SetEvent(q92_pt_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* The top-level windows from the top, labelled; the refuser's place, or 0 if none. */
static DWORD q92_zorder(const char *tag, DWORD *foreign_above)
{
    HWND window = GetTopWindow(NULL);
    DWORD place = 0;
    DWORD refuser = 0;
    DWORD foreign = 0;
    const char *label;

    while (window != NULL && place < 14) {
        place++;
        label = q92_label_of(window);
        q92_name[0] = '\0';
        if (label[0] == 'x' || label[0] == 'o') {
            GetClassNameA(window, q92_name, sizeof(q92_name));
        }
        probe_start("z");
        probe_str("k", tag);
        probe_u32("i", place);
        probe_str("w", label);
        if (q92_name[0] != '\0') {
            probe_str("cls", q92_name);
        }
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("top",
                  (DWORD) ((GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0));
        probe_end();
        if (window == q92_windows[Q92_R] && refuser == 0) {
            refuser = place;
        }
        if (refuser == 0 && label[0] == 'x') {
            foreign++;
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    *foreign_above = foreign;
    return refuser;
}

static void q92_stack(void)
{
    static const DWORD order[7] = {Q92_PL, Q92_R, Q92_PB, Q92_PH, Q92_PT, Q92_CA, Q92_PA};
    DWORD index;

    for (index = 0; index < 7; index++) {
        if (q92_windows[order[index]] != NULL) {
            SetWindowPos(q92_windows[order[index]], HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
}

static void q92_end(void)
{
    PROCESS_INFORMATION process;
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q92_READY);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q92_GO);
    HANDLE thread = NULL;
    HANDLE guard;
    HWND tty;
    HWND progman;
    DWORD id;
    DWORD index;
    DWORD refuser;
    DWORD foreign = 0;
    DWORD code = 0;
    DWORD start;
    DWORD up = 0;
    int started;
    int safe;

    q92_phase("end");
    if (ready == NULL || go == NULL || q92_share == NULL) {
        probe_start("endset");
        probe_str("missing", "events");
        probe_end();
        return;
    }
    ResetEvent(ready);
    ResetEvent(go);
    probe_zero(q92_share, sizeof(*q92_share));
    q92_make(Q92_PA, Q92_AGREE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 20, 20, NULL);
    q92_make(Q92_PH, Q92_AGREE, WS_OVERLAPPED | WS_CAPTION, 20, 300, NULL);
    q92_make(Q92_PB, Q92_AGREE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 60, 200, NULL);
    q92_make(Q92_PL, Q92_REFUSE, WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 80, 290, NULL);
    q92_pt_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (q92_pt_ready != NULL) {
        thread = CreateThread(NULL, 0, q92_pt_thread, NULL, 0, &id);
        if (thread != NULL) {
            WaitForSingleObject(q92_pt_ready, 5000);
        }
    }
    tty = FindWindowA("tty", NULL);
    progman = FindWindowA("Progman", NULL);
    started = probe_spawn_self(Q92_EWX, &process);
    if (started) {
        q92_child_pid = process.dwProcessId;
        CloseHandle(process.hThread);
        for (start = GetTickCount(); GetTickCount() - start < 8000;) {
            if (WaitForSingleObject(ready, 20) == WAIT_OBJECT_0) {
                up = 1;
                break;
            }
            q92_pump(0);
        }
    }
    for (index = Q92_CA; index < Q92_WINDOWS; index++) {
        q92_windows[index] = (HWND) q92_share->windows[index];
    }
    probe_start("endset");
    probe_u32("child", (DWORD) started);
    probe_u32("ready", up);
    probe_set("pt", q92_windows[Q92_PT]);
    probe_set("r", q92_windows[Q92_R]);
    probe_set("tty", tty);
    probe_set("pm", progman);
    probe_end();
    q92_stack();
    q92_pump(300);
    refuser = q92_zorder("before", &foreign);
    safe = up && refuser != 0 && foreign == 0 && q92_windows[Q92_PL] != NULL &&
           IsWindow(q92_windows[Q92_R]);
    probe_start("safe");
    probe_u32("r", (DWORD) safe);
    probe_u32("rplace", refuser);
    probe_u32("foreign", foreign);
    probe_str("fg", q92_label_of(GetForegroundWindow()));
    probe_end();
    q92_share->skip = safe ? 0 : 1;
    guard = q92_guard_start(1, 0);
    SetEvent(go);
    if (started) {
        start = GetTickCount();
        while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0) {
            q92_pump(0);
            if (GetTickCount() - start >= Q92_CHILD_MS) {
                TerminateProcess(process.hProcess, 0xDEAD);
                WaitForSingleObject(process.hProcess, 3000);
                break;
            }
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hProcess);
    }
    q92_pump(1000);
    q92_guard_end(guard);
    for (index = 0; index < Q92_ARRIVALS && index < (DWORD) q92_share->seq; index++) {
        const Q92Arrival *arrival = &q92_share->arrivals[index];

        probe_start("qe");
        probe_u32("n", arrival->seq);
        probe_str("w", arrival->who < Q92_WINDOWS ? q92_labels[arrival->who] : "?");
        probe_str("m", arrival->message == WM_QUERYENDSESSION ? "query"
                       : arrival->message == WM_ENDSESSION    ? "end"
                                                              : "?");
        probe_hex("wp", arrival->wparam);
        probe_hex("lp", arrival->lparam);
        probe_u32("r", arrival->answer);
        probe_end();
    }
    probe_start("ewx");
    probe_u32("called", q92_share->called);
    probe_hex("r", q92_share->answer);
    q92_error_value(q92_share->called ? q92_share->error : Q92_SENTINEL);
    probe_u32("el", (q92_share->elapsed + 250) / 500);
    probe_u32("before", q92_share->seq_at_return);
    probe_u32("n", (DWORD) q92_share->seq);
    probe_end();
    probe_start("ewx2");
    probe_u32("refused", q92_share->refused);
    probe_u32("told", q92_share->told);
    probe_u32("waited", (q92_share->waited + 250) / 500);
    probe_u32("alive", q92_share->alive);
    probe_hex("code", code);
    probe_end();
    probe_start("after");
    probe_u32("tty", (DWORD) (tty != NULL && IsWindow(tty)));
    probe_u32("pm", (DWORD) (progman != NULL && IsWindow(progman)));
    probe_u32("pa", (DWORD) IsWindow(q92_windows[Q92_PA]));
    probe_str("fg", q92_label_of(GetForegroundWindow()));
    probe_end();
    if (q92_windows[Q92_PT] != NULL) {
        PostMessageA(q92_windows[Q92_PT], Q92_BYE, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    DestroyWindow(q92_windows[Q92_PA]);
    DestroyWindow(q92_windows[Q92_PH]);
    DestroyWindow(q92_windows[Q92_PB]);
    DestroyWindow(q92_windows[Q92_PL]);
    q92_pump(200);
    CloseHandle(ready);
    CloseHandle(go);
    if (q92_pt_ready != NULL) {
        CloseHandle(q92_pt_ready);
    }
}

/* ---- the entry -------------------------------------------------------------- */

void w95t_entry(void)
{
    char depth[8];
    DWORD length;
    DWORD last = 0;
    DWORD index;

    probe_no_fault_box();
    q92_instance = GetModuleHandleA(NULL);
    length = GetModuleFileNameA(NULL, q92_self, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        q92_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q92_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q92_bin[index] = q92_self[index];
    }
    q92_bin[last] = '\0';
    if (probe_has_argument(Q92_RAN)) {
        q92_ran();
    }
    if (probe_has_argument(Q92_EWX)) {
        q92_ewx_child();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q92_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q92_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q92_DEPTH, "1");
    if (probe_has_argument(Q92_RUN)) {
        q92_id = Q92_RUN_ID;
    }
    probe_begin(q92_id);
    probe_in_init(q92_id);
    probe_env("start");
    q92_share_open();
    probe_check(q92_share != NULL, "shared block");
    q92_register_all();
    if (probe_has_argument(Q92_RUN)) {
        q92_run();
    } else {
        q92_end();
    }
    probe_env("end");
    probe_finish();
}
