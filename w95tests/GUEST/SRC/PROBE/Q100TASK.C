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
 * Explorer's taskbar seen from a program, for run 12's copy B capture boot
 * (list RUN12E, TSTRUNW, Explorer as the shell): what run 11's Q95TRAY2 left
 * open. Each entry is a mode of this program with a trace of its own; every
 * case opens with a "case" line. Each says "absent" and passes where there is
 * no Shell_TrayWnd, and those that change anything say "skip" without
 * C:\W95T\COPYB.TXT.
 *
 *   Q100RUNB (/runbox) the foreground from the Run box's Enter to the started
 *     program's window, sampled every 5 ms: Notepad twice, and twice a program
 *     that makes no window at all (window.c:536-541's fallback). RunMRU is put
 *     back.
 *   Q100PRFG (/pressfg) who empties the foreground when a task button is
 *     pressed (Q95PRES saw it NULL during the hold): a press on a task button,
 *     then the same press on a topmost tool window of another process that
 *     answers MA_NOACTIVATE, and one that answers MA_ACTIVATE; WM_ACTIVATEAPP's
 *     thread and WM_ACTIVATE's window on a timeline with the foreground.
 *   Q100UNDO (/undoorder) Minimize All and its Undo with four windows and the
 *     active one the second, third, fourth and first button: "the formerly
 *     active last" against "the first button last" (run 11's two probes had
 *     the active window first).
 *   Q100TIPP (/tippath), Q100TIP2 (/tipclock), Q100TIP3 (/tipslow) Start's
 *     tooltip after the pointer's path: from a tool-less part of the band, from
 *     a task button whose title fits (an empty tip), straight from it, through
 *     the band, from the clock's tip, from the button with a rest outside the
 *     tray; at the double-click time found, at 250 and at 900 (put back).
 *   Q100ATAB (/alttabn) Alt+Tab under Explorer with 3, 4, 6 and 8 windows: the
 *     box and where its chosen cell's highlight is, read from the screen, and
 *     a picture each (DK11-DK14); Esc before Alt's release, so nothing switches.
 *
 * Children (/k-nowin, /k-noact, /k-act) never write a line: they post to a
 * mailbox window or set an event. A process that finds the variable Q100TDEPTH
 * but no role ends at once. Only the main thread writes lines; the driver
 * thread, which sends the keys meant for Explorer's windows while the main
 * thread pumps, keeps what it sees for it. Keys go out only while the
 * foreground window is of the class a step names, or this program's or the
 * shell's ("fgmiss" otherwise). Times are elapsed milliseconds, from
 * timeGetTime where WINMM has it ("clk" says which).
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

#define QT_PROGRAM "Q100TASK"
#define QT_CODE 0x10E00000UL
#define QT_DEPTH "Q100TDEPTH"
#define QT_MARKER "C:\\W95T\\COPYB.TXT"
#define QT_KID_NOWIN "/k-nowin"
#define QT_KID_NOACT "/k-noact"
#define QT_KID_ACT "/k-act"
#define QT_NOWIN_EVENT "Q100NWUP"

#define QT_CLASS "W95T_QTK"
#define QT_BOX_CLASS "W95T_QTKB"
#define QT_KID_CLASS "W95T_QTKN"
#define QT_TRAY_CLASS "Shell_TrayWnd"
#define QT_SWITCH_CLASS "#32771"
#define QT_MENU_CLASS "#32768"
#define QT_DIALOG_CLASS "#32770"
#define QT_TIP_CLASS "tooltips_class32"

/* The children's reports to the mailbox. */
#define QT_KID_UP (WM_USER + 0x1C0)
#define QT_KID_MA (WM_USER + 0x1C1)
#define QT_KID_DOWN (WM_USER + 0x1C2)
#define QT_KID_ACTIVE (WM_USER + 0x1C3)
#define QT_KID_APP (WM_USER + 0x1C4)

/* Timeline entries that are not messages of this program's windows. */
#define QT_EV_FG 0xF001
#define QT_EV_MARK 0xF002
#define QT_EV_SHOWN 0xF003
#define QT_EV_GONE 0xF004
#define QT_EV_KID 0xF005

/* Past this a part is skipped with a "late" line: TSTRUN ends an entry at 60 s, PROBEIN at 50. */
#define QT_LATE_MS 30000
#define QT_SETTLE_MS 200
#define QT_SEND_MS 1000
#define QT_MENU_MS 1500
#define QT_KID_WAIT_MS 3000
#define QT_KID_LIFE_MS 25000
#define QT_NOWIN_LIFE_MS 3000
#define QT_PRESS_HOLD_MS 300
#define QT_PRESS_AFTER_MS 700
#define QT_DRIVE_CAP_MS 15000

#define QT_NAMES 16
#define QT_TEXT 64
#define QT_EVENTS 220
#define QT_STEPS_HELD 6
#define QT_OBS 24
#define QT_GRABS 4
#define QT_GRAB_WINDOWS 12
#define QT_VALUES 32
#define QT_VALUE_DATA 300
#define QT_TIPS 8
#define QT_SCANS 4
#define QT_RUNS 6
#define QT_WINDOWS 8

/* Where this program's structures live in probe_shared()'s page, clear of PROBESH's. */
#define QT_AT_ITEM 1024
#define QT_AT_TEXT 1536
#define QT_AT_TEXT_MAX 200

/* COMCTL32's messages, as Explorer's controls answer them. */
#define QT_TCM_GETITEMCOUNT 0x1304
#define QT_TCM_GETITEMA 0x1305
#define QT_TCM_GETCURSEL 0x130B
#define QT_TCIF_TEXT 0x0001
#define QT_TCIF_PARAM 0x0008

/* ---- types ---------------------------------------------------------------------------- */

typedef DWORD(WINAPI *QtTimeGetTime)(void);
typedef BOOL(WINAPI *QtSetDoubleClick)(UINT ms);

typedef struct QtName
{
    HWND window;
    const char *name;
} QtName;

/* One timeline entry: a message one of this program's windows got, or a sample. */
typedef struct QtEvent
{
    DWORD t;
    const char *who;
    UINT message;
    DWORD value;
    char extra[8];
} QtEvent;

/* The driver's steps. */
#define QT_OP_END 0
#define QT_OP_DOWN 1
#define QT_OP_UP 2
#define QT_OP_TAP 3
#define QT_OP_CHORD 4
#define QT_OP_TYPE 5
#define QT_OP_WAIT 6
#define QT_OP_FG 7
#define QT_OP_MENUS 8
#define QT_OP_OBS 9
#define QT_OP_GRAB 10
#define QT_OP_SCAN 11

/*
 * One step: a key (vk, with mod held round it for a chord), a wait, a wait for
 * the foreground window's class (text) or for n open menus (vk), an
 * observation, a grab or a scan named text. A key step with text goes out only
 * while the foreground window is of that class.
 */
typedef struct QtStep
{
    BYTE op;
    BYTE vk;
    BYTE mod;
    DWORD ms;
    const char *text;
} QtStep;

typedef struct QtObs
{
    const char *tag;
    DWORD t;
    char fg[25];
    char fgp;
    int miss;
    BYTE vk;
    int menus;
    int grab;
    int scan;
} QtObs;

typedef struct QtShotWindow
{
    char name[25];
    RECT rect;
    DWORD crc;
    int off;
} QtShotWindow;

typedef struct QtGrab
{
    const char *name;
    int taken;
    int file;
    DWORD crc;
    DWORD count;
    QtShotWindow windows[QT_GRAB_WINDOWS];
} QtGrab;

/* Alt+Tab's box as the driver read it: its place, and the highlight's runs on the cells' rows. */
typedef struct QtScan
{
    const char *tag;
    int found;
    int visible;
    RECT box;
    DWORD highlight;
    DWORD runs;
    long row[QT_RUNS];
    long dy[QT_RUNS];
    long x[QT_RUNS];
    long length[QT_RUNS];
} QtScan;

typedef struct QtValue
{
    char name[40];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[QT_VALUE_DATA];
} QtValue;

typedef struct QtTipWindow
{
    HWND window;
    int visible;
    RECT rect;
} QtTipWindow;

typedef struct QtMode
{
    const char *word;
    const char *id;
    void (*run)(void);
} QtMode;

/* ---- the program's state ---------------------------------------------------------------- */

static const char *qt_id = QT_PROGRAM;
static HINSTANCE qt_instance;
static DWORD qt_started;
static DWORD qt_main_tid;
static QtTimeGetTime qt_mm;
static QtSetDoubleClick qt_set_dblclk;
static HMODULE qt_shell;
static char qt_self[MAX_PATH];
static char qt_command[MAX_PATH + 32];

static HWND qt_tray;
static DWORD qt_tray_pid;
static DWORD qt_tray_tid;
static HWND qt_tabs;
static BYTE *qt_page;
static HWND qt_box;

static QtName qt_names[QT_NAMES];
static DWORD qt_name_count;
static int qt_noting;
static char qt_text[QT_TEXT];
static char qt_line[128];

static QtEvent qt_events[QT_EVENTS];
static DWORD qt_event_count;
static DWORD qt_event_lost;
static DWORD qt_event_base;

static const QtStep *qt_steps;
static HANDLE qt_drive_thread;
static volatile LONG qt_drive_stop;
static volatile LONG qt_drive_done;
static DWORD qt_drive_t0;
static volatile DWORD qt_drive_enter;
static BYTE qt_held[QT_STEPS_HELD];
static DWORD qt_held_count;
static QtObs qt_obs[QT_OBS];
static DWORD qt_obs_count;
static QtGrab qt_grabs[QT_GRABS];
static DWORD qt_grab_count;
static QtScan qt_scans[QT_SCANS];
static DWORD qt_scan_count;
static BYTE qt_bmp_head[54];
static int qt_left_held;

static QtValue qt_values[QT_VALUES];
static DWORD qt_value_count;
static int qt_key_existed;
static const char *qt_key_path;
static char qt_value_names[QT_VALUES][40];

static DWORD qt_double_found;
static int qt_double_changed;

/* The children: the press target's window and thread, and the windowless one's event. */
static HWND qt_kid_window;
static DWORD qt_kid_tid;
static volatile LONG qt_kid_up;
static HANDLE qt_nowin_event;

/* ---- time, the pump and the budget ------------------------------------------------------ */

/* Milliseconds, from WINMM's timeGetTime where it is, else GetTickCount (13-16 ms steps). */
static DWORD qt_now(void)
{
    return qt_mm != NULL ? qt_mm() : GetTickCount();
}

static void qt_pump_pending(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
}

static void qt_pump(DWORD ms)
{
    DWORD start = GetTickCount();

    for (;;) {
        qt_pump_pending();
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int qt_late(const char *what)
{
    if (GetTickCount() - qt_started < QT_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void qt_case(const char *tag)
{
    probe_start("case");
    probe_str("c", tag);
    probe_u32("ds", (GetTickCount() - qt_started + 50) / 100);
    probe_end();
}

static void qt_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static int qt_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

/* ---- windows: names, classes, who is who ------------------------------------------------ */

static void qt_name(HWND window, const char *name)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < qt_name_count; index++) {
        if (qt_names[index].window == window) {
            qt_names[index].name = name;
            probe_name_window(window, name);
            return;
        }
    }
    if (qt_name_count < QT_NAMES) {
        qt_names[qt_name_count].window = window;
        qt_names[qt_name_count].name = name;
        qt_name_count++;
    }
    probe_name_window(window, name);
}

static const char *qt_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return NULL;
    }
    for (index = 0; index < qt_name_count; index++) {
        if (qt_names[index].window == window) {
            return qt_names[index].name;
        }
    }
    return NULL;
}

static void qt_class_of(HWND window, char *text, int size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, size);
    }
}

static int qt_is_class(HWND window, const char *name)
{
    char text[32];

    qt_class_of(window, text, sizeof(text));
    return window != NULL && lstrcmpA(text, name) == 0;
}

static DWORD qt_pid_of(HWND window)
{
    DWORD pid = 0;

    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    return pid;
}

static int qt_ours(HWND window)
{
    return window != NULL && qt_pid_of(window) == GetCurrentProcessId();
}

/* Whose a window is: s this program, e the shell, o another process, n none. */
static char qt_whose(HWND window)
{
    DWORD pid;

    if (window == NULL) {
        return 'n';
    }
    pid = qt_pid_of(window);
    if (pid == GetCurrentProcessId()) {
        return 's';
    }
    if (pid != 0 && pid == qt_tray_pid) {
        return 'e';
    }
    return 'o';
}

/* A thread as a letter: e the shell's tray thread, k the child's, s this one, 0 none, o other. */
static char qt_thread_code(DWORD thread)
{
    if (thread == 0) {
        return '0';
    }
    if (thread == qt_tray_tid) {
        return 'e';
    }
    if (thread == qt_kid_tid && qt_kid_tid != 0) {
        return 'k';
    }
    if (thread == qt_main_tid) {
        return 's';
    }
    return 'o';
}

/* A window as a field: its name here, else its class, else "null". */
static void qt_who(const char *key, HWND window)
{
    const char *name = qt_name_of(window);

    if (window == NULL) {
        probe_str(key, "null");
        return;
    }
    if (name != NULL) {
        probe_str(key, name);
        return;
    }
    qt_class_of(window, qt_text, sizeof(qt_text));
    probe_short_text(key, qt_text[0] != '\0' ? qt_text : "noclass");
}

static void qt_who_text(HWND window, char *text, DWORD size)
{
    const char *name = qt_name_of(window);

    if (window == NULL) {
        qt_copy(text, "null", size);
    } else if (name != NULL) {
        qt_copy(text, name, size);
    } else {
        qt_class_of(window, text, (int) size);
        if (text[0] == '\0') {
            qt_copy(text, "noclass", size);
        }
    }
}

static void qt_put(char *line, DWORD *length, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < cap; index++) {
        line[*length] = text[index];
        (*length)++;
    }
    line[*length] = '\0';
}

static void qt_put_number(char *line, DWORD *length, DWORD cap, DWORD value)
{
    char digits[12];
    char text[12];
    DWORD used = 0;
    DWORD index;

    do {
        digits[used++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && used < sizeof(digits));
    for (index = 0; index < used; index++) {
        text[index] = digits[used - 1 - index];
    }
    text[used] = '\0';
    qt_put(line, length, cap, text);
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void qt_fields(const char *key, const char *text)
{
    static const char *const suffix[] = {"0", "1", "2"};
    char piece[25];
    char name[12];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;

    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
            if (piece[at] == '|' || piece[at] == ';' || piece[at] < ' ') {
                piece[at] = '_';
            }
        }
        piece[at] = '\0';
        qt_copy(name, key, 8);
        lstrcatA(name, suffix[field]);
        probe_str(name, at != 0 ? piece : "-");
    }
    if (length > 72) {
        probe_u32("more", 1);
    }
}

/* The short token a well-known window of anyone else's gets in a stack line. */
static const char *qt_token(const char *class_name)
{
    if (lstrcmpA(class_name, QT_TRAY_CLASS) == 0) {
        return "T";
    }
    if (lstrcmpA(class_name, "Progman") == 0) {
        return "P";
    }
    if (lstrcmpA(class_name, "Notepad") == 0) {
        return "N";
    }
    if (lstrcmpA(class_name, QT_SWITCH_CLASS) == 0) {
        return "W";
    }
    if (lstrcmpA(class_name, QT_MENU_CLASS) == 0) {
        return "M";
    }
    if (lstrcmpA(class_name, QT_DIALOG_CLASS) == 0) {
        return "D";
    }
    if (lstrcmpA(class_name, QT_TIP_CLASS) == 0) {
        return "X";
    }
    return NULL;
}

/* A window as a timeline token: its name, a well-known class's letter, o another, - none. */
static const char *qt_token_of(HWND window)
{
    const char *name = qt_name_of(window);
    const char *known;
    char text[32];

    if (window == NULL) {
        return "-";
    }
    if (name != NULL) {
        return name;
    }
    qt_class_of(window, text, sizeof(text));
    known = qt_token(text);
    return known != NULL ? known : "o";
}

/*
 * The shown top-level windows from the top: this program's by name (a suffix
 * "_" when minimized), T, P, N, W, M, D and X for the well-known classes, and
 * "+n" for n others.
 */
static void qt_stack_line(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;

    qt_line[0] = '\0';
    while (window != NULL && guard < 400) {
        guard++;
        if (IsWindowVisible(window)) {
            const char *name = qt_name_of(window);
            const char *known = NULL;

            if (name == NULL) {
                qt_class_of(window, qt_text, sizeof(qt_text));
                known = qt_token(qt_text);
            }
            if (name == NULL && known == NULL) {
                others++;
            } else {
                if (others != 0) {
                    qt_put(qt_line, &length, sizeof(qt_line), "+");
                    qt_put_number(qt_line, &length, sizeof(qt_line), others);
                    qt_put(qt_line, &length, sizeof(qt_line), ".");
                    others = 0;
                }
                qt_put(qt_line, &length, sizeof(qt_line), name != NULL ? name : known);
                if (IsIconic(window)) {
                    qt_put(qt_line, &length, sizeof(qt_line), "_");
                }
                qt_put(qt_line, &length, sizeof(qt_line), ".");
            }
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    if (others != 0) {
        qt_put(qt_line, &length, sizeof(qt_line), "+");
        qt_put_number(qt_line, &length, sizeof(qt_line), others);
    } else if (length != 0) {
        length--;
        qt_line[length] = '\0';
    }
    probe_start("z");
    probe_str("c", tag);
    probe_str("w", when);
    qt_fields("z", qt_line[0] != '\0' ? qt_line : "-");
    probe_end();
}

/* GetForegroundWindow, and this thread's active and focus windows; then the stack. */
static void qt_state_line(const char *tag, const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();
    char whose[2];

    whose[0] = qt_whose(front);
    whose[1] = '\0';
    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    qt_who("fg", front);
    probe_str("p", whose);
    qt_who("act", active);
    qt_who("foc", focus);
    probe_end();
    qt_stack_line(tag, when);
}

/* How one of this program's windows is: shown, minimized, maximized, enabled, where. */
static void qt_window_line(const char *tag, const char *when, const char *name, HWND window)
{
    RECT rect;

    probe_start("w");
    probe_str("c", tag);
    probe_str("at", when);
    probe_str("w", name);
    probe_u32("live", (DWORD) (IsWindow(window) != 0));
    if (IsWindow(window)) {
        GetWindowRect(window, &rect);
        probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("i", (DWORD) (IsIconic(window) != 0));
        probe_u32("x", (DWORD) (IsZoomed(window) != 0));
        probe_u32("en", (DWORD) (IsWindowEnabled(window) != 0));
        probe_rect("rc", &rect);
    }
    probe_end();
}

/* ---- the timeline ------------------------------------------------------------------------ */

static void qt_events_start(void)
{
    qt_event_count = 0;
    qt_event_lost = 0;
    qt_event_base = qt_now();
}

static void qt_event_x(const char *who, UINT message, DWORD value, const char *extra)
{
    QtEvent *event;

    if (qt_event_count >= QT_EVENTS) {
        qt_event_lost++;
        return;
    }
    event = &qt_events[qt_event_count++];
    event->t = qt_now() - qt_event_base;
    event->who = who;
    event->message = message;
    event->value = value;
    qt_copy(event->extra, extra != NULL ? extra : "", sizeof(event->extra));
}

static void qt_event(const char *who, UINT message, DWORD value)
{
    qt_event_x(who, message, value, NULL);
}

/*
 * The messages a timeline keeps, with the part of wParam that says something;
 * WM_ACTIVATEAPP's thread and WM_ACTIVATE's other window as the extra field.
 */
static void qt_note(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *who;
    DWORD value = (DWORD) wparam;
    char extra[8];

    if (!qt_noting) {
        return;
    }
    extra[0] = '\0';
    switch (message) {
        case WM_ACTIVATE:
            value = LOWORD(wparam);
            qt_copy(extra, qt_token_of((HWND) lparam), sizeof(extra));
            break;
        case WM_ACTIVATEAPP:
            value = wparam != 0 ? 1 : 0;
            extra[0] = qt_thread_code((DWORD) lparam);
            extra[1] = '\0';
            break;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            value = wparam != 0 ? 1 : 0;
            break;
        case WM_SYSCOMMAND:
            value = (DWORD) wparam & 0xFFF0UL;
            break;
        case WM_NCACTIVATE:
        case WM_SIZE:
        case WM_SHOWWINDOW:
        case WM_CANCELMODE:
            break;
        default:
            return;
    }
    who = qt_name_of(window);
    qt_event_x(who != NULL ? who : "?", message, value, extra);
}

static void qt_events_print(const char *tag)
{
    DWORD index;

    for (index = 0; index < qt_event_count; index++) {
        const QtEvent *event = &qt_events[index];
        const char *name = probe_message_name(event->message);

        probe_start("ev");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_u32("t", event->t);
        probe_str("w", event->who);
        if (event->message == QT_EV_FG) {
            probe_str("m", "fg");
        } else if (event->message == QT_EV_MARK) {
            probe_str("m", "mark");
        } else if (event->message == QT_EV_SHOWN) {
            probe_str("m", "shown");
        } else if (event->message == QT_EV_GONE) {
            probe_str("m", "gone");
        } else if (event->message == QT_EV_KID) {
            probe_str("m", "kid");
        } else if (name != NULL) {
            probe_str("m", name);
        } else {
            probe_hex("m", event->message);
        }
        probe_hex("v", event->value);
        if (event->extra[0] != '\0') {
            probe_str("x", event->extra);
        }
        probe_end();
    }
    probe_start("evn");
    probe_str("c", tag);
    probe_u32("n", qt_event_count);
    probe_u32("lost", qt_event_lost);
    probe_end();
}

/* ---- the tray, its children and the band's buttons ---------------------------------------- */

typedef struct QtSeek
{
    const char *class_name;
    HWND found;
} QtSeek;

static BOOL CALLBACK qt_kid_one(HWND window, LPARAM parameter)
{
    QtSeek *seek = (QtSeek *) parameter;

    if (qt_is_class(window, seek->class_name)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The first descendant of a class, or NULL; any thread may ask. */
static HWND qt_kid(HWND parent, const char *class_name)
{
    QtSeek seek;

    seek.class_name = class_name;
    seek.found = NULL;
    if (parent != NULL) {
        EnumChildWindows(parent, (WNDENUMPROC) qt_kid_one, (LPARAM) &seek);
    }
    return seek.found;
}

static int qt_tray_bind(void)
{
    qt_tray = FindWindowA(QT_TRAY_CLASS, NULL);
    qt_tray_tid = qt_tray != NULL ? GetWindowThreadProcessId(qt_tray, &qt_tray_pid) : 0;
    if (qt_tray == NULL) {
        qt_tray_pid = 0;
    }
    qt_tabs = qt_kid(qt_tray, "SysTabControl32");
    qt_page = probe_shared();
    return qt_tray != NULL;
}

/* A message to a window that may be another process's, given up after a second. */
static DWORD qt_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;
    int ok;

    ok = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                               QT_SEND_MS, &result) != 0;
    if (answered != NULL) {
        *answered = ok;
    }
    return ok ? result : 0;
}

static void qt_rect_of(HWND window, RECT *rect)
{
    SetRect(rect, 0, 0, 0, 0);
    if (window != NULL) {
        GetWindowRect(window, rect);
    }
}

static void qt_center_of(HWND window, long *x, long *y)
{
    RECT rect;

    qt_rect_of(window, &rect);
    *x = (rect.left + rect.right) / 2;
    *y = (rect.top + rect.bottom) / 2;
}

/* The tray's and its children's rectangles. */
static void qt_tray_lines(const char *tag)
{
    RECT tray;
    RECT band;
    RECT tabs;

    qt_rect_of(qt_tray, &tray);
    qt_rect_of(qt_kid(qt_tray, "MSTaskSwWClass"), &band);
    qt_rect_of(qt_tabs, &tabs);
    probe_start("trr");
    probe_str("c", tag);
    probe_rect("tr", &tray);
    probe_rect("band", &band);
    probe_rect("tabs", &tabs);
    probe_end();
}

static long qt_task_count(void)
{
    int answered;
    DWORD count = qt_send(qt_tabs, QT_TCM_GETITEMCOUNT, 0, 0, &answered);

    return answered ? (long) count : -1;
}

static long qt_task_current(void)
{
    int answered;
    DWORD current = qt_send(qt_tabs, QT_TCM_GETCURSEL, 0, 0, &answered);

    return answered ? (long) current : -2;
}

/* A button's text and item data, through the shared page; 0 when it does not answer. */
static int qt_task_item(long index, char *text, DWORD size, DWORD *param)
{
    BYTE *item;
    int answered;
    DWORD ok;
    DWORD at;

    text[0] = '\0';
    *param = 0;
    if (qt_page == NULL || qt_tabs == NULL) {
        return 0;
    }
    item = qt_page + QT_AT_ITEM;
    for (at = 0; at < QT_AT_TEXT - QT_AT_ITEM; at++) {
        item[at] = 0;
    }
    /* TC_ITEMA: mask, two reserved words, pszText, cchTextMax, iImage, then the item's data. */
    *(DWORD *) (item + 0) = QT_TCIF_TEXT | QT_TCIF_PARAM;
    *(DWORD *) (item + 12) = (DWORD) (qt_page + QT_AT_TEXT);
    *(DWORD *) (item + 16) = QT_AT_TEXT_MAX;
    qt_page[QT_AT_TEXT] = '\0';
    ok = qt_send(qt_tabs, QT_TCM_GETITEMA, (WPARAM) index, (LPARAM) item, &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    qt_page[QT_AT_TEXT + QT_AT_TEXT_MAX - 1] = '\0';
    qt_copy(text, (const char *) (qt_page + QT_AT_TEXT), size);
    *param = *(DWORD *) (item + 24);
    return 1;
}

/* The button of one of this program's windows: by its item data, else by its title. */
static long qt_task_of(HWND window)
{
    char title[QT_TEXT];
    char text[QT_TEXT];
    long count = qt_task_count();
    long index;
    DWORD param;

    title[0] = '\0';
    GetWindowTextA(window, title, sizeof(title));
    for (index = 0; index < count; index++) {
        if (qt_task_item(index, text, sizeof(text), &param) && param == (DWORD) window) {
            return index;
        }
    }
    for (index = 0; index < count && title[0] != '\0'; index++) {
        if (qt_task_item(index, text, sizeof(text), &param) && lstrcmpA(text, title) == 0) {
            return index;
        }
    }
    return -1;
}

static void qt_param_field(const char *key, DWORD param)
{
    if (param == 0) {
        probe_str(key, "0");
    } else if (qt_name_of((HWND) param) != NULL) {
        probe_str(key, qt_name_of((HWND) param));
    } else if (IsWindow((HWND) param)) {
        qt_class_of((HWND) param, qt_text, sizeof(qt_text));
        probe_short_text(key, qt_text);
    } else {
        probe_str(key, "x");
    }
}

/* The band's buttons: count, the pressed one, and each one's place, window and text. */
static void qt_task_lines(const char *tag)
{
    long count = qt_task_count();
    long current = qt_task_current();
    long index;
    char text[QT_TEXT];
    DWORD param;
    RECT rect;

    probe_start("tb");
    probe_str("c", tag);
    probe_s32("n", count);
    probe_s32("cur", current);
    probe_end();
    for (index = 0; index < count && index < 12; index++) {
        SetRect(&rect, 0, 0, 0, 0);
        probe_task_rect((DWORD) index, &rect);
        qt_task_item(index, text, sizeof(text), &param);
        probe_start("tbi");
        probe_str("c", tag);
        probe_s32("i", index);
        probe_rect("r", &rect);
        qt_param_field("w", param);
        probe_short_text("tx", text);
        probe_end();
    }
}

/* ---- input aimed at the shell's windows --------------------------------------------------- */

static void qt_vk(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME ||
        vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_INSERT || vk == VK_DELETE) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

/* The pointer to a screen point as a mouse moves it, so that hover and tooltips see it. */
static void qt_move(long x, long y)
{
    DWORD width = (DWORD) GetSystemMetrics(SM_CXSCREEN);
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);
    DWORD dx = ((DWORD) x * 65536UL + width - 1) / width;
    DWORD dy = ((DWORD) y * 65536UL + height - 1) / height;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    Sleep(20);
}

static void qt_left(int up)
{
    mouse_event(up ? MOUSEEVENTF_LEFTUP : MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    qt_left_held = !up;
}

static void qt_click_at(long x, long y)
{
    qt_move(x, y);
    qt_left(0);
    qt_left(1);
}

static void qt_right_at(long x, long y)
{
    qt_move(x, y);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

static void qt_point_line(const char *tag, long x, long y)
{
    POINT got;

    GetCursorPos(&got);
    probe_start("at");
    probe_str("c", tag);
    probe_point("want", x, y);
    probe_point("got", got.x, got.y);
    probe_end();
}

/* Whether keys may go out now: the foreground window is this program's or the shell's. */
static int qt_keys_allowed(void)
{
    char whose = qt_whose(GetForegroundWindow());

    return whose == 's' || whose == 'e';
}

/* ---- menus the shell opens ----------------------------------------------------------------- */

static BOOL CALLBACK qt_menu_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsWindowVisible(window) && qt_is_class(window, QT_MENU_CLASS)) {
        (*count)++;
    }
    return TRUE;
}

static DWORD qt_menus_open(void)
{
    DWORD count = 0;

    EnumWindows((WNDENUMPROC) qt_menu_one, (LPARAM) &count);
    return count;
}

static int qt_menus_wait(DWORD count, DWORD ms)
{
    DWORD start = GetTickCount();

    while (qt_menus_open() < count) {
        if (GetTickCount() - start >= ms) {
            return 0;
        }
        qt_pump(20);
    }
    return 1;
}

/* An item's text without its '&' marks, compared with a name's length of it, ignoring case. */
static int qt_menu_text_is(const char *text, const char *name)
{
    char plain[64];
    DWORD in;
    DWORD out = 0;
    DWORD length = (DWORD) lstrlenA(name);

    for (in = 0; text[in] != '\0' && out + 1 < sizeof(plain); in++) {
        if (text[in] != '&') {
            plain[out] = text[in];
            out++;
        }
    }
    plain[out] = '\0';
    if (out < length) {
        return 0;
    }
    plain[length] = '\0';
    return lstrcmpiA(plain, name) == 0;
}

/* The first open menu's items: id, state and text. */
static void qt_menu_lines(const char *tag)
{
    HMENU menu = probe_menu_handle(0);
    int count = menu != NULL ? GetMenuItemCount(menu) : -1;
    int item;
    char text[64];

    probe_start("mn");
    probe_str("c", tag);
    probe_u32("open", qt_menus_open());
    probe_s32("n", (long) count);
    probe_end();
    for (item = 0; item < count && item < 16; item++) {
        text[0] = '\0';
        GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
        probe_start("mni");
        probe_str("c", tag);
        probe_u32("i", (DWORD) item);
        probe_s32("id", (long) (int) GetMenuItemID(menu, item));
        probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
        probe_short_text("tx", text);
        probe_end();
    }
}

/* The first open menu's item that reads @p name, clicked; 0 when there is none. */
static int qt_menu_pick(const char *tag, const char *name)
{
    HMENU menu = probe_menu_handle(0);
    int count = menu != NULL ? GetMenuItemCount(menu) : 0;
    int item;
    char text[64];
    RECT rect;

    for (item = 0; item < count; item++) {
        text[0] = '\0';
        GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
        if (qt_menu_text_is(text, name) && probe_menu_item_rect(0, (DWORD) item, &rect)) {
            qt_click_at((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
            probe_start("pick");
            probe_str("c", tag);
            probe_short_text("it", name);
            probe_u32("i", (DWORD) item);
            probe_end();
            return 1;
        }
    }
    probe_start("pickmiss");
    probe_str("c", tag);
    probe_short_text("it", name);
    probe_end();
    return 0;
}

/* Every open menu let go with Esc, only while the shell or this program is in front. */
static void qt_menus_close(void)
{
    DWORD guard = 0;

    while (qt_menus_open() > 0 && guard < 6) {
        guard++;
        if (!qt_keys_allowed()) {
            probe_start("fgmiss");
            probe_str("c", "menus");
            probe_end();
            return;
        }
        qt_vk(VK_ESCAPE, 0);
        qt_vk(VK_ESCAPE, 1);
        qt_pump(150);
    }
}

/* The band's empty part right of its last button: where its own menu and no tool are. */
static void qt_band_spot(long *x, long *y)
{
    RECT last;
    RECT band;
    RECT notify;
    long index = 0;
    long right = -1;

    qt_rect_of(qt_kid(qt_tray, "MSTaskSwWClass"), &band);
    qt_rect_of(qt_kid(qt_tray, "TrayNotifyWnd"), &notify);
    *y = (band.top + band.bottom) / 2;
    while (index < 32 && probe_task_rect((DWORD) index, &last)) {
        right = last.right;
        index++;
    }
    if (right < 0) {
        *x = band.left + 300;
    } else if (band.right - right > 24) {
        *x = right + 12;
    } else if (notify.left > band.right + 1) {
        *x = (band.right + notify.left) / 2;
    } else {
        *x = band.right + 1;
    }
}

/* The band's own menu, by a right click on its empty part; answers whether a menu came up. */
static int qt_band_menu(const char *tag)
{
    long x;
    long y;

    qt_band_spot(&x, &y);
    qt_right_at(x, y);
    qt_point_line(tag, x, y);
    return qt_menus_wait(1, QT_MENU_MS);
}

/* The band's menu opened and one of its items chosen; the messages after kept on a timeline. */
static int qt_band_choose(const char *tag, const char *item, DWORD after_ms)
{
    int chosen;

    if (!qt_band_menu(tag)) {
        probe_start("nomenu");
        probe_str("c", tag);
        probe_end();
        return 0;
    }
    qt_menu_lines(tag);
    qt_noting = 1;
    chosen = qt_menu_pick(tag, item);
    if (!chosen) {
        qt_menus_close();
    }
    qt_pump(after_ms);
    qt_noting = 0;
    return chosen;
}

static BOOL CALLBACK qt_shell_box_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsWindowVisible(window) && qt_is_class(window, QT_DIALOG_CLASS) &&
        qt_whose(window) == 'e') {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        (*count)++;
    }
    return TRUE;
}

/* What the shell may have left: its menus and boxes. */
static void qt_shell_tidy(const char *tag)
{
    DWORD menus = qt_menus_open();
    DWORD boxes = 0;

    if (menus != 0) {
        qt_menus_close();
    }
    EnumWindows((WNDENUMPROC) qt_shell_box_one, (LPARAM) &boxes);
    if (boxes != 0) {
        qt_pump(300);
    }
    probe_start("tidy");
    probe_str("c", tag);
    probe_u32("mn", menus);
    probe_u32("box", boxes);
    probe_end();
}

/* ---- a key's values saved and put back ------------------------------------------------------- */

static DWORD qt_value_names_of(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < QT_VALUES; index++) {
        DWORD name_size = sizeof(qt_value_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, qt_value_names[count], &name_size, NULL, &type, NULL,
                          NULL) != ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void qt_key_save(const char *path)
{
    HKEY key;
    DWORD count;
    DWORD index;

    qt_key_path = path;
    qt_value_count = 0;
    qt_key_existed = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_ALL_ACCESS, &key) ==
                     ERROR_SUCCESS;
    if (qt_key_existed) {
        count = qt_value_names_of(key);
        for (index = 0; index < count; index++) {
            QtValue *one = &qt_values[qt_value_count++];

            qt_copy(one->name, qt_value_names[index], sizeof(one->name));
            one->size = sizeof(one->data);
            one->kept = RegQueryValueExA(key, one->name, NULL, &one->type, one->data,
                                         &one->size) == ERROR_SUCCESS;
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) qt_key_existed);
    probe_u32("n", qt_value_count);
    probe_end();
}

/* The key as qt_key_save found it: values it lacked go, the kept ones are written back. */
static int qt_key_restore(void)
{
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;
    DWORD kept = 0;

    if (qt_key_path == NULL) {
        return 1;
    }
    if (!qt_key_existed) {
        LONG gone = RegDeleteKeyA(HKEY_CURRENT_USER, qt_key_path);

        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted", (DWORD) (gone == ERROR_SUCCESS));
        probe_u32("restored", 1);
        probe_end();
        qt_key_path = NULL;
        return 1;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, qt_key_path, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_u32("restored", 0);
        probe_end();
        qt_key_path = NULL;
        return 0;
    }
    count = qt_value_names_of(key);
    for (index = 0; index < count; index++) {
        int found = 0;

        for (saved = 0; saved < qt_value_count; saved++) {
            if (lstrcmpiA(qt_values[saved].name, qt_value_names[index]) == 0) {
                found = 1;
            }
        }
        if (!found && RegDeleteValueA(key, qt_value_names[index]) == ERROR_SUCCESS) {
            dropped++;
        }
    }
    for (saved = 0; saved < qt_value_count; saved++) {
        QtValue *one = &qt_values[saved];

        if (one->kept) {
            kept++;
            if (RegSetValueExA(key, one->name, 0, one->type, one->data, one->size) ==
                ERROR_SUCCESS) {
                written++;
            }
        }
    }
    RegCloseKey(key);
    probe_start("keyrestore");
    probe_u32("existed", 1);
    probe_u32("dropped", dropped);
    probe_u32("written", written);
    probe_u32("restored", (DWORD) (written == kept));
    probe_end();
    qt_key_path = NULL;
    return written == kept;
}

/* ---- the screen, taken by the driver ---------------------------------------------------- */

static void qt_put_le(BYTE *at, DWORD value, DWORD bytes)
{
    DWORD index;

    for (index = 0; index < bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

static DWORD qt_rect_crc(const BYTE *bits, DWORD stride, long height, const RECT *rect)
{
    DWORD crc = 0;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        const BYTE *row = bits + (DWORD) (height - 1 - y) * stride + (DWORD) rect->left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect->right - rect->left) * 3);
    }
    return crc;
}

static int qt_write_bmp(const char *name, const BYTE *bits, DWORD size)
{
    char path[40];
    DWORD written = 0;
    HANDLE file;
    int whole;

    lstrcpyA(path, "C:\\W95T\\SHOTS\\");
    lstrcatA(path, name);
    lstrcatA(path, ".BMP");
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    whole = WriteFile(file, qt_bmp_head, sizeof(qt_bmp_head), &written, NULL) &&
            written == sizeof(qt_bmp_head);
    if (whole) {
        whole = WriteFile(file, bits, size, &written, NULL) && written == size;
    }
    CloseHandle(file);
    return whole;
}

static QtGrab *qt_grab_target;
static long qt_grab_width;
static long qt_grab_height;
static DWORD qt_grab_stride;
static const BYTE *qt_grab_bits;

/* This program's shown top-level windows and any shown #32771, front to back. */
static BOOL CALLBACK qt_grab_one(HWND window, LPARAM parameter)
{
    QtGrab *grab = qt_grab_target;
    QtShotWindow *one;
    RECT rect;

    (void) parameter;
    if (!IsWindowVisible(window) || grab->count >= QT_GRAB_WINDOWS) {
        return TRUE;
    }
    if (!qt_ours(window) && !qt_is_class(window, QT_SWITCH_CLASS)) {
        return TRUE;
    }
    one = &grab->windows[grab->count++];
    qt_who_text(window, one->name, sizeof(one->name));
    GetWindowRect(window, &one->rect);
    rect = one->rect;
    if (rect.left < 0) {
        rect.left = 0;
    }
    if (rect.top < 0) {
        rect.top = 0;
    }
    if (rect.right > qt_grab_width) {
        rect.right = qt_grab_width;
    }
    if (rect.bottom > qt_grab_height) {
        rect.bottom = qt_grab_height;
    }
    one->off = !(rect.right > rect.left && rect.bottom > rect.top);
    one->crc = one->off ? 0 : qt_rect_crc(qt_grab_bits, qt_grab_stride, qt_grab_height, &rect);
    return TRUE;
}

/* PROBESH's shot, kept for the main thread to print: a driver writes no line. */
static void qt_grab(QtGrab *grab, const char *name)
{
    long width = GetSystemMetrics(SM_CXSCREEN);
    long height = GetSystemMetrics(SM_CYSCREEN);
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    DWORD size = stride * (DWORD) height;
    BITMAPINFO info;
    void *bits = NULL;
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP section;
    HGDIOBJ old = NULL;
    RECT whole;

    grab->name = name;
    grab->taken = 0;
    grab->file = 0;
    grab->count = 0;
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = size;
    section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (section != NULL && memory != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, screen, 0, 0, SRCCOPY);
        GdiFlush();
        qt_put_le(qt_bmp_head, 0x4D42, 2);
        qt_put_le(qt_bmp_head + 2, sizeof(qt_bmp_head) + size, 4);
        qt_put_le(qt_bmp_head + 6, 0, 4);
        qt_put_le(qt_bmp_head + 10, sizeof(qt_bmp_head), 4);
        qt_put_le(qt_bmp_head + 14, sizeof(BITMAPINFOHEADER), 4);
        qt_put_le(qt_bmp_head + 18, (DWORD) width, 4);
        qt_put_le(qt_bmp_head + 22, (DWORD) height, 4);
        qt_put_le(qt_bmp_head + 26, 1, 2);
        qt_put_le(qt_bmp_head + 28, 24, 2);
        qt_put_le(qt_bmp_head + 30, BI_RGB, 4);
        qt_put_le(qt_bmp_head + 34, size, 4);
        grab->file = qt_write_bmp(name, (const BYTE *) bits, size);
        SetRect(&whole, 0, 0, (int) width, (int) height);
        grab->crc = qt_rect_crc((const BYTE *) bits, stride, height, &whole);
        grab->taken = 1;
        qt_grab_target = grab;
        qt_grab_width = width;
        qt_grab_height = height;
        qt_grab_stride = stride;
        qt_grab_bits = (const BYTE *) bits;
        EnumWindows((WNDENUMPROC) qt_grab_one, 0);
    }
    if (old != NULL) {
        SelectObject(memory, old);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

/*
 * Alt+Tab's box read from the screen while it shows: its place, and on each row
 * of cells (box top + 19 + 43·r, and the row under it) the runs of the
 * highlight colour, which the chosen cell's square makes 43 pixels long.
 */
static void qt_scan(QtScan *scan, const char *tag)
{
    HWND box = FindWindowA(QT_SWITCH_CLASS, NULL);
    COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    HDC screen;
    long rows;
    long row;
    long dy;

    probe_zero(scan, sizeof(*scan));
    scan->tag = tag;
    scan->highlight = (DWORD) highlight;
    scan->found = box != NULL;
    if (box == NULL) {
        return;
    }
    scan->visible = IsWindowVisible(box) != 0;
    GetWindowRect(box, &scan->box);
    if (!scan->visible) {
        return;
    }
    rows = (scan->box.bottom - scan->box.top - 107) / 43 + 1;
    if (rows < 1) {
        rows = 1;
    }
    if (rows > 3) {
        rows = 3;
    }
    screen = GetDC(NULL);
    for (row = 0; row < rows; row++) {
        for (dy = 0; dy < 2; dy++) {
            long y = scan->box.top + 19 + 43 * row + dy;
            long x;
            long start = -1;

            for (x = scan->box.left; x <= scan->box.right; x++) {
                int lit = x < scan->box.right && GetPixel(screen, (int) x, (int) y) == highlight;

                if (lit && start < 0) {
                    start = x;
                } else if (!lit && start >= 0) {
                    if (x - start >= 20 && scan->runs < QT_RUNS) {
                        scan->row[scan->runs] = row;
                        scan->dy[scan->runs] = dy;
                        scan->x[scan->runs] = start - scan->box.left;
                        scan->length[scan->runs] = x - start;
                        scan->runs++;
                    }
                    start = -1;
                }
            }
        }
    }
    ReleaseDC(NULL, screen);
}

/* ---- the driver thread: keys for the shell's windows while the main thread pumps ------- */

static void qt_drive_hold(BYTE vk)
{
    if (qt_held_count < QT_STEPS_HELD) {
        qt_held[qt_held_count++] = vk;
    }
    qt_vk(vk, 0);
}

static void qt_drive_free(BYTE vk)
{
    DWORD index;
    DWORD kept = 0;

    for (index = 0; index < qt_held_count; index++) {
        if (qt_held[index] != vk) {
            qt_held[kept++] = qt_held[index];
        }
    }
    qt_held_count = kept;
    qt_vk(vk, 1);
}

static void qt_drive_free_all(void)
{
    while (qt_held_count > 0) {
        qt_held_count--;
        qt_vk(qt_held[qt_held_count], 1);
    }
}

static int qt_switch_shown(void)
{
    HWND window = FindWindowA(QT_SWITCH_CLASS, NULL);

    return window != NULL && IsWindowVisible(window);
}

/* A key may go out: the foreground window is of the class asked, or ours, the shell's or the
 * switch window. */
static int qt_drive_may(const char *class_name)
{
    HWND front = GetForegroundWindow();

    if (class_name != NULL) {
        return qt_is_class(front, class_name);
    }
    return qt_keys_allowed() || qt_switch_shown();
}

static void qt_observe(const char *tag, int miss, BYTE vk, int grab, int scan)
{
    QtObs *obs;
    HWND front = GetForegroundWindow();

    if (qt_obs_count >= QT_OBS) {
        return;
    }
    obs = &qt_obs[qt_obs_count];
    probe_zero(obs, sizeof(*obs));
    obs->tag = tag;
    obs->t = qt_now() - qt_drive_t0;
    obs->miss = miss;
    obs->vk = vk;
    obs->grab = grab;
    obs->scan = scan;
    qt_who_text(front, obs->fg, sizeof(obs->fg));
    obs->fgp = qt_whose(front);
    obs->menus = (int) qt_menus_open();
    qt_obs_count++;
}

/* Waits for the foreground window's class; 0 when it did not come or the drive was stopped. */
static int qt_drive_wait_front(const char *class_name, DWORD ms)
{
    DWORD start = GetTickCount();

    while (!qt_is_class(GetForegroundWindow(), class_name)) {
        if (qt_drive_stop || GetTickCount() - start >= ms) {
            return 0;
        }
        Sleep(20);
    }
    return 1;
}

static int qt_drive_wait_menus(DWORD count, DWORD ms)
{
    DWORD start = GetTickCount();

    while (qt_menus_open() < count) {
        if (qt_drive_stop || GetTickCount() - start >= ms) {
            return 0;
        }
        Sleep(20);
    }
    return 1;
}

static void qt_drive_sleep(DWORD ms)
{
    DWORD start = GetTickCount();

    while (!qt_drive_stop && GetTickCount() - start < ms) {
        Sleep(10);
    }
}

/* Typing, each character as its key with Shift where the layout wants it, into the shell's box. */
static int qt_drive_type(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        SHORT key = VkKeyScanA(text[index]);
        BYTE vk = (BYTE) (key & 0xFF);
        int shift = (key & 0x100) != 0;

        if (qt_drive_stop || qt_whose(GetForegroundWindow()) != 'e') {
            qt_observe("type", 1, vk, -1, -1);
            return 0;
        }
        if (shift) {
            qt_drive_hold(VK_SHIFT);
        }
        qt_vk(vk, 0);
        qt_vk(vk, 1);
        if (shift) {
            qt_drive_free(VK_SHIFT);
        }
        Sleep(15);
    }
    return 1;
}

/* One step; 0 stops the sequence. */
static int qt_drive_step(const QtStep *step)
{
    switch (step->op) {
        case QT_OP_DOWN:
            if (!qt_drive_may(step->text)) {
                qt_observe("down", 1, step->vk, -1, -1);
                return 0;
            }
            qt_drive_hold(step->vk);
            return 1;
        case QT_OP_UP:
            qt_drive_free(step->vk);
            return 1;
        case QT_OP_TAP:
            if (!qt_drive_may(step->text)) {
                qt_observe("tap", 1, step->vk, -1, -1);
                return 0;
            }
            if (step->vk == VK_RETURN) {
                qt_drive_enter = qt_now();
            }
            qt_vk(step->vk, 0);
            qt_vk(step->vk, 1);
            return 1;
        case QT_OP_CHORD:
            if (!qt_drive_may(step->text)) {
                qt_observe("chord", 1, step->vk, -1, -1);
                return 0;
            }
            qt_drive_hold(step->mod);
            Sleep(30);
            qt_vk(step->vk, 0);
            qt_vk(step->vk, 1);
            Sleep(30);
            qt_drive_free(step->mod);
            return 1;
        case QT_OP_TYPE:
            return qt_drive_type(step->text);
        case QT_OP_WAIT:
            qt_drive_sleep(step->ms);
            return !qt_drive_stop;
        case QT_OP_FG:
            if (!qt_drive_wait_front(step->text, step->ms)) {
                qt_observe("fgwait", 1, 0, -1, -1);
                return 0;
            }
            return 1;
        case QT_OP_MENUS:
            if (!qt_drive_wait_menus(step->vk, step->ms)) {
                qt_observe("menuwait", 1, 0, -1, -1);
                return 0;
            }
            return 1;
        case QT_OP_OBS:
            qt_observe(step->text, 0, 0, -1, -1);
            return 1;
        case QT_OP_GRAB:
            if (qt_grab_count < QT_GRABS) {
                qt_grab(&qt_grabs[qt_grab_count], step->text);
                qt_observe(step->text, 0, 0, (int) qt_grab_count, -1);
                qt_grab_count++;
            }
            return 1;
        case QT_OP_SCAN:
            if (qt_scan_count < QT_SCANS) {
                qt_scan(&qt_scans[qt_scan_count], step->text);
                qt_observe(step->text, 0, 0, -1, (int) qt_scan_count);
                qt_scan_count++;
            }
            return 1;
        default:
            return 0;
    }
}

static DWORD WINAPI qt_driver(LPVOID parameter)
{
    const QtStep *step;

    (void) parameter;
    for (step = qt_steps; step->op != QT_OP_END && !qt_drive_stop; step++) {
        if (!qt_drive_step(step)) {
            break;
        }
    }
    qt_drive_free_all();
    qt_drive_done = 1;
    return 0;
}

static void (*qt_sampler)(void);

/*
 * The driver run to its end while this thread pumps, and samples every 5 ms
 * when a sampler is set; whatever it holds let go at the cap.
 */
static void qt_drive_run(const char *tag, const QtStep *steps, DWORD cap)
{
    DWORD start = GetTickCount();
    DWORD id;

    qt_steps = steps;
    qt_drive_stop = 0;
    qt_drive_done = 0;
    qt_obs_count = 0;
    qt_grab_count = 0;
    qt_scan_count = 0;
    qt_held_count = 0;
    qt_drive_enter = 0;
    qt_drive_t0 = qt_now();
    qt_drive_thread = CreateThread(NULL, 0, qt_driver, NULL, 0, &id);
    if (qt_drive_thread == NULL) {
        probe_start("drive");
        probe_str("c", tag);
        probe_str("thread", "0");
        probe_end();
        return;
    }
    while (!qt_drive_done) {
        qt_pump_pending();
        if (qt_sampler != NULL) {
            qt_sampler();
        }
        if (GetTickCount() - start >= cap) {
            qt_drive_stop = 1;
        }
        if (GetTickCount() - start >= cap + 3000) {
            break;
        }
        Sleep(qt_sampler != NULL ? 5 : 10);
    }
    qt_pump_pending();
    WaitForSingleObject(qt_drive_thread, 2000);
    CloseHandle(qt_drive_thread);
    qt_drive_thread = NULL;
}

/* What the driver saw, its misses, its pictures and its scans. */
static void qt_drive_print(const char *tag)
{
    DWORD index;
    DWORD shot;
    char whose[2];

    for (index = 0; index < qt_obs_count; index++) {
        const QtObs *obs = &qt_obs[index];

        whose[0] = obs->fgp;
        whose[1] = '\0';
        probe_start(obs->miss ? "fgmiss" : "ob");
        probe_str("c", tag);
        probe_str("f", obs->tag);
        probe_u32("t", obs->t);
        probe_short_text("fg", obs->fg);
        probe_str("p", whose);
        probe_u32("mn", (DWORD) obs->menus);
        if (obs->miss) {
            probe_hex("vk", obs->vk);
        }
        probe_end();
        if (obs->grab >= 0 && (DWORD) obs->grab < qt_grab_count) {
            const QtGrab *grab = &qt_grabs[obs->grab];

            probe_start("grab");
            probe_str("c", tag);
            probe_str("f", grab->name);
            probe_u32("taken", (DWORD) grab->taken);
            probe_u32("file", (DWORD) grab->file);
            probe_hex("crc", grab->crc);
            probe_end();
            for (shot = 0; shot < grab->count; shot++) {
                probe_start("grabw");
                probe_str("f", grab->name);
                probe_short_text("w", grab->windows[shot].name);
                probe_rect("r", &grab->windows[shot].rect);
                probe_hex("crc", grab->windows[shot].crc);
                probe_end();
            }
        }
        if (obs->scan >= 0 && (DWORD) obs->scan < qt_scan_count) {
            const QtScan *scan = &qt_scans[obs->scan];
            DWORD run;

            probe_start("sw");
            probe_str("c", tag);
            probe_str("f", scan->tag);
            probe_u32("found", (DWORD) scan->found);
            probe_u32("vis", (DWORD) scan->visible);
            probe_rect("rc", &scan->box);
            probe_hex("hl", scan->highlight);
            probe_u32("runs", scan->runs);
            probe_end();
            for (run = 0; run < scan->runs; run++) {
                probe_start("swr");
                probe_str("c", tag);
                probe_str("f", scan->tag);
                probe_s32("row", scan->row[run]);
                probe_s32("dy", scan->dy[run]);
                probe_s32("x", scan->x[run]);
                probe_s32("len", scan->length[run]);
                probe_end();
            }
        }
    }
    probe_start("drv");
    probe_str("c", tag);
    probe_u32("n", qt_obs_count);
    probe_u32("stop", (DWORD) qt_drive_stop);
    probe_u32("done", (DWORD) qt_drive_done);
    probe_end();
}

/* ---- window procedures ------------------------------------------------------------------ */

static LRESULT CALLBACK qt_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    (void) kind;
    qt_note(window, message, wparam, lparam);
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

/* The mailbox: the children's arrival and what the press target heard. */
static LRESULT CALLBACK qt_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case QT_KID_UP:
            qt_kid_tid = (DWORD) wparam;
            qt_kid_window = (HWND) lparam;
            qt_kid_up = 1;
            return 0;
        case QT_KID_MA:
            qt_event_x("k", WM_MOUSEACTIVATE, (DWORD) wparam, NULL);
            return 0;
        case QT_KID_DOWN:
            qt_event_x("k", WM_LBUTTONDOWN, 0, NULL);
            return 0;
        case QT_KID_ACTIVE:
            qt_event_x("k", WM_ACTIVATE, (DWORD) wparam, NULL);
            return 0;
        case QT_KID_APP:
            qt_event_x("k", WM_ACTIVATEAPP, (DWORD) wparam, NULL);
            return 0;
        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qt_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = qt_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND qt_window(const char *class_name, const char *title, DWORD ex_style, DWORD style,
                      long x, long y, long width, long height, HWND owner)
{
    return CreateWindowExA(ex_style, class_name, title, style, (int) x, (int) y, (int) width,
                           (int) height, owner, NULL, qt_instance, NULL);
}

/* ---- the children ---------------------------------------------------------------------- */

static int qt_kid_activates;

/*
 * The press target: a topmost tool window that tells the parent's mailbox what
 * it hears, and answers WM_MOUSEACTIVATE with MA_NOACTIVATE as Explorer's band
 * does (or MA_ACTIVATE for the other case).
 */
static LRESULT CALLBACK qt_kid_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_MOUSEACTIVATE:
            if (qt_box != NULL) {
                PostMessageA(qt_box, QT_KID_MA, qt_kid_activates ? MA_ACTIVATE : MA_NOACTIVATE, 0);
            }
            return qt_kid_activates ? MA_ACTIVATE : MA_NOACTIVATE;
        case WM_LBUTTONDOWN:
            if (qt_box != NULL) {
                PostMessageA(qt_box, QT_KID_DOWN, 0, 0);
            }
            return 0;
        case WM_ACTIVATE:
            if (qt_box != NULL) {
                PostMessageA(qt_box, QT_KID_ACTIVE, LOWORD(wparam), 0);
            }
            break;
        case WM_ACTIVATEAPP:
            if (qt_box != NULL) {
                PostMessageA(qt_box, QT_KID_APP, wparam != 0 ? 1 : 0, 0);
            }
            break;
        case WM_TIMER:
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qt_kid_press(int activates)
{
    HWND window;
    MSG message;

    qt_kid_activates = activates;
    qt_register(QT_KID_CLASS, qt_kid_proc);
    qt_box = FindWindowA(QT_BOX_CLASS, NULL);
    window = qt_window(QT_KID_CLASS, "Q100 k", WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                       WS_POPUP | WS_BORDER, 440, 300, 150, 60, NULL);
    if (window == NULL || qt_box == NULL) {
        ExitProcess(QT_CODE | 0xE1);
    }
    ShowWindow(window, SW_SHOWNA);
    UpdateWindow(window);
    SetTimer(window, 1, QT_KID_LIFE_MS, NULL);
    PostMessageA(qt_box, QT_KID_UP, (WPARAM) GetCurrentThreadId(), (LPARAM) window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(QT_CODE | (activates ? 0x03UL : 0x02UL));
}

/* The windowless one, started from the Run box: an event set as it starts, no USER call. */
static void qt_kid_nowin(void)
{
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, QT_NOWIN_EVENT);

    if (event != NULL) {
        SetEvent(event);
    }
    Sleep(QT_NOWIN_LIFE_MS);
    if (event != NULL) {
        CloseHandle(event);
    }
    ExitProcess(QT_CODE | 0x04);
}

static void qt_child(void)
{
    if (probe_has_argument(QT_KID_NOWIN)) {
        qt_kid_nowin();
    }
    if (probe_has_argument(QT_KID_NOACT)) {
        qt_kid_press(0);
    }
    if (probe_has_argument(QT_KID_ACT)) {
        qt_kid_press(1);
    }
    ExitProcess(QT_CODE | 0xE0);
}

/* ---- the entries' common start ---------------------------------------------------------- */

static void qt_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE mm = LoadLibraryA("WINMM.DLL");

    qt_mm = mm != NULL ? (QtTimeGetTime) GetProcAddress(mm, "timeGetTime") : NULL;
    qt_set_dblclk = (QtSetDoubleClick) GetProcAddress(user, "SetDoubleClickTime");
    qt_shell = LoadLibraryA("SHELL32.DLL");
    qt_self[0] = '\0';
    GetModuleFileNameA(NULL, qt_self, sizeof(qt_self));
    probe_start("bind");
    probe_str("clk", qt_mm != NULL ? "mm" : "tick");
    probe_u32("sdc", (DWORD) (qt_set_dblclk != NULL));
    probe_u32("shell", (DWORD) (qt_shell != NULL));
    probe_end();
}

/*
 * An entry for copy B's capture boot: "absent" and nothing else without
 * Explorer's tray, "skip" without the copy's marker when it changes state.
 * Answers whether the entry goes on.
 */
static int qt_explorer_begin(int changes_state)
{
    probe_in_init(qt_id);
    probe_env("start");
    qt_bind();
    if (!qt_tray_bind()) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
        return 0;
    }
    if (changes_state && !qt_exists(QT_MARKER)) {
        probe_start("skip|nocopyb");
        probe_end();
        return 0;
    }
    probe_start("tray");
    probe_str("found", "s");
    probe_u32("tabs", (DWORD) (qt_tabs != NULL));
    probe_u32("page", (DWORD) (qt_page != NULL));
    probe_end();
    qt_tray_lines("start");
    qt_register(QT_CLASS, qt_proc);
    return 1;
}

/* ---- Q100RUNB: the foreground between the Run box and the program's window ------------- */

#define QT_RUNMRU_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"

static HWND qt_a;
static HWND qt_b;
static HWND qt_last_front;
static HWND qt_run_box;
static int qt_np_seen;
static int qt_box_gone;
static int qt_nowin_seen;

/* Start, Run..., "notepad", Enter; then Notepad closed by Alt+F4. */
static const QtStep qt_steps_np[] = {
    {QT_OP_CHORD, VK_ESCAPE, VK_CONTROL, 0, NULL},
    {QT_OP_MENUS, 1, 0, 2500, NULL},
    {QT_OP_WAIT, 0, 0, 300, NULL},
    {QT_OP_TAP, 'R', 0, 0, NULL},
    {QT_OP_FG, 0, 0, 4000, QT_DIALOG_CLASS},
    {QT_OP_WAIT, 0, 0, 400, NULL},
    {QT_OP_OBS, 0, 0, 0, "box"},
    {QT_OP_TYPE, 0, 0, 0, "notepad"},
    {QT_OP_WAIT, 0, 0, 300, NULL},
    {QT_OP_TAP, VK_RETURN, 0, 0, QT_DIALOG_CLASS},
    {QT_OP_FG, 0, 0, 8000, "Notepad"},
    {QT_OP_WAIT, 0, 0, 700, NULL},
    {QT_OP_OBS, 0, 0, 0, "up"},
    {QT_OP_CHORD, VK_F4, VK_MENU, 0, "Notepad"},
    {QT_OP_WAIT, 0, 0, 1000, NULL},
    {QT_OP_OBS, 0, 0, 0, "a1000"},
    {QT_OP_END, 0, 0, 0, NULL},
};

/* Start, Run..., this program's path and /k-nowin, Enter: a program that never makes a window. */
static const QtStep qt_steps_nw[] = {
    {QT_OP_CHORD, VK_ESCAPE, VK_CONTROL, 0, NULL},
    {QT_OP_MENUS, 1, 0, 2500, NULL},
    {QT_OP_WAIT, 0, 0, 300, NULL},
    {QT_OP_TAP, 'R', 0, 0, NULL},
    {QT_OP_FG, 0, 0, 4000, QT_DIALOG_CLASS},
    {QT_OP_WAIT, 0, 0, 400, NULL},
    {QT_OP_OBS, 0, 0, 0, "box"},
    {QT_OP_TYPE, 0, 0, 0, qt_command},
    {QT_OP_WAIT, 0, 0, 300, NULL},
    {QT_OP_TAP, VK_RETURN, 0, 0, QT_DIALOG_CLASS},
    {QT_OP_WAIT, 0, 0, 3000, NULL},
    {QT_OP_OBS, 0, 0, 0, "late"},
    {QT_OP_END, 0, 0, 0, NULL},
};

/* Every 5 ms while the keys go out: the foreground's changes, the box gone, the program up. */
static void qt_run_sample(void)
{
    HWND front = GetForegroundWindow();
    HWND notepad;

    if (front != qt_last_front) {
        char whose[2];

        qt_last_front = front;
        whose[0] = qt_whose(front);
        whose[1] = '\0';
        qt_event_x(qt_token_of(front), QT_EV_FG, 0, whose);
    }
    if (qt_run_box == NULL && front != NULL && qt_is_class(front, QT_DIALOG_CLASS) &&
        qt_whose(front) == 'e') {
        qt_run_box = front;
        qt_event("box", QT_EV_SHOWN, 0);
    } else if (qt_run_box != NULL && !qt_box_gone &&
               (!IsWindow(qt_run_box) || !IsWindowVisible(qt_run_box))) {
        qt_box_gone = 1;
        qt_event("box", QT_EV_GONE, 0);
    }
    if (!qt_np_seen) {
        notepad = FindWindowA("Notepad", NULL);
        if (notepad != NULL && IsWindowVisible(notepad)) {
            qt_np_seen = 1;
            qt_event("N", QT_EV_SHOWN, 0);
        }
    }
    if (!qt_nowin_seen && qt_nowin_event != NULL &&
        WaitForSingleObject(qt_nowin_event, 0) == WAIT_OBJECT_0) {
        qt_nowin_seen = 1;
        qt_event("nw", QT_EV_KID, 0);
    }
}

/* Notepad gone: closed if it is still there, ended if it will not close. */
static void qt_notepad_gone(const char *tag)
{
    HWND notepad = FindWindowA("Notepad", NULL);
    DWORD start = GetTickCount();
    DWORD closed = 0;
    DWORD killed = 0;

    if (notepad != NULL) {
        PostMessageA(notepad, WM_CLOSE, 0, 0);
        closed = 1;
    }
    while (FindWindowA("Notepad", NULL) != NULL && GetTickCount() - start < 3000) {
        qt_pump(50);
    }
    notepad = FindWindowA("Notepad", NULL);
    if (notepad != NULL) {
        HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, qt_pid_of(notepad));

        if (process != NULL) {
            TerminateProcess(process, 0x95);
            CloseHandle(process);
            killed = 1;
        }
    }
    probe_start("np");
    probe_str("c", tag);
    probe_u32("closed", closed);
    probe_u32("killed", killed);
    probe_end();
}

/*
 * One launch from the Run box, a active before Ctrl+Esc: the timeline holds the
 * foreground's every change from the keys to the end, the box's going and the
 * program's window or event; "enter" is the Enter's time on it.
 */
static void qt_run_case(const char *tag, const QtStep *steps, int windowless)
{
    qt_case(tag);
    SetForegroundWindow(qt_a);
    qt_pump(400);
    qt_state_line(tag, "pre");
    if (qt_nowin_event != NULL) {
        ResetEvent(qt_nowin_event);
    }
    qt_last_front = (HWND) 1;
    qt_run_box = NULL;
    qt_box_gone = 0;
    qt_np_seen = 0;
    qt_nowin_seen = 0;
    qt_events_start();
    qt_noting = 1;
    qt_sampler = qt_run_sample;
    qt_drive_run(tag, steps, QT_DRIVE_CAP_MS);
    qt_sampler = NULL;
    qt_noting = 0;
    probe_start("enter");
    probe_str("c", tag);
    probe_s32("t", qt_drive_enter != 0 ? (long) (qt_drive_enter - qt_event_base) : -1L);
    probe_end();
    qt_events_print(tag);
    qt_drive_print(tag);
    qt_state_line(tag, "post");
    if (windowless) {
        DWORD start = GetTickCount();

        /* The program goes by itself after 3 s; its event goes with its last handle. */
        while (GetTickCount() - start < 1500) {
            qt_pump(50);
        }
    } else {
        qt_notepad_gone(tag);
    }
    qt_shell_tidy(tag);
}

static void qt_run_box_entry(void)
{
    int saved = 0;

    if (!qt_explorer_begin(1)) {
        return;
    }
    qt_a = qt_window(QT_CLASS, "Q100 run a", 0, WS_OVERLAPPEDWINDOW, 120, 60, 260, 160, NULL);
    qt_name(qt_a, "a");
    ShowWindow(qt_a, SW_SHOWNORMAL);
    SetForegroundWindow(qt_a);
    qt_pump(QT_SETTLE_MS);
    qt_nowin_event = CreateEventA(NULL, TRUE, FALSE, QT_NOWIN_EVENT);
    qt_copy(qt_command, qt_self, MAX_PATH);
    lstrcatA(qt_command, " " QT_KID_NOWIN);
    qt_key_save(QT_RUNMRU_KEY);
    saved = 1;
    qt_run_case("np1", qt_steps_np, 0);
    if (!qt_late("nw1")) {
        qt_run_case("nw1", qt_steps_nw, 1);
    }
    if (!qt_late("np2")) {
        qt_run_case("np2", qt_steps_np, 0);
    }
    if (!qt_late("nw2")) {
        qt_run_case("nw2", qt_steps_nw, 1);
    }
    if (saved) {
        qt_key_restore();
    }
    if (qt_nowin_event != NULL) {
        CloseHandle(qt_nowin_event);
        qt_nowin_event = NULL;
    }
    DestroyWindow(qt_a);
    qt_pump(100);
}

/* ---- Q100PRFG: who empties the foreground at a press ------------------------------------ */

static PROCESS_INFORMATION qt_kid_process;
static int qt_kid_running;

/* The foreground sampled into the timeline while this thread pumps. */
static void qt_press_sample(DWORD ms)
{
    DWORD start = qt_now();

    while (qt_now() - start < ms) {
        HWND front;

        qt_pump_pending();
        front = GetForegroundWindow();
        if (front != qt_last_front) {
            char whose[2];

            qt_last_front = front;
            whose[0] = qt_whose(front);
            whose[1] = '\0';
            qt_event_x(qt_token_of(front), QT_EV_FG, 0, whose);
        }
        Sleep(5);
    }
}

/* The press target's process: up, its window named k, or 0. */
static int qt_kid_start(const char *role)
{
    DWORD start = GetTickCount();

    qt_kid_up = 0;
    qt_kid_tid = 0;
    qt_kid_window = NULL;
    probe_zero(&qt_kid_process, sizeof(qt_kid_process));
    qt_kid_running = probe_spawn_self(role, &qt_kid_process);
    while (qt_kid_running && !qt_kid_up && GetTickCount() - start < QT_KID_WAIT_MS) {
        qt_pump(20);
    }
    if (qt_kid_up) {
        qt_name(qt_kid_window, "k");
    }
    probe_start("kid");
    probe_str("r", role);
    probe_u32("made", (DWORD) qt_kid_running);
    probe_u32("up", (DWORD) qt_kid_up);
    probe_hex("ex", qt_kid_window != NULL ? (DWORD) GetWindowLongA(qt_kid_window, GWL_EXSTYLE)
                                          : 0);
    probe_end();
    return qt_kid_up;
}

static void qt_kid_stop(void)
{
    DWORD ended = 0;

    if (qt_kid_window != NULL && IsWindow(qt_kid_window)) {
        PostMessageA(qt_kid_window, WM_CLOSE, 0, 0);
    }
    if (qt_kid_running) {
        ended = WaitForSingleObject(qt_kid_process.hProcess, QT_KID_WAIT_MS) == WAIT_OBJECT_0;
        if (!ended) {
            TerminateProcess(qt_kid_process.hProcess, 0x95);
        }
        CloseHandle(qt_kid_process.hThread);
        CloseHandle(qt_kid_process.hProcess);
        qt_kid_running = 0;
    }
    probe_start("kidend");
    probe_u32("ended", ended);
    probe_end();
    qt_kid_window = NULL;
    qt_kid_tid = 0;
}

/*
 * A press held 0.3 s at (x, y), b active before it: a's, b's and the target's
 * messages and the foreground on one timeline (tray.c:596-644, input.c:407).
 */
static void qt_press_at(const char *tag, long x, long y)
{
    qt_case(tag);
    SetForegroundWindow(qt_b);
    qt_pump(400);
    qt_state_line(tag, "pre");
    qt_move(x, y);
    qt_pump(80);
    qt_point_line(tag, x, y);
    qt_events_start();
    qt_last_front = (HWND) 1;
    qt_noting = 1;
    qt_event("down", QT_EV_MARK, 0);
    qt_left(0);
    qt_press_sample(QT_PRESS_HOLD_MS);
    qt_event("up", QT_EV_MARK, 0);
    qt_left(1);
    qt_press_sample(QT_PRESS_AFTER_MS);
    qt_noting = 0;
    qt_events_print(tag);
    qt_state_line(tag, "post");
}

static void qt_press_button(const char *tag)
{
    long index = qt_task_of(qt_a);
    RECT rect;

    if (index < 0 || !probe_task_rect((DWORD) index, &rect)) {
        probe_start("pressmiss");
        probe_str("c", tag);
        probe_s32("i", index);
        probe_end();
        return;
    }
    qt_press_at(tag, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
}

static void qt_press_kid(const char *tag)
{
    long x;
    long y;

    if (qt_kid_window == NULL || !IsWindowVisible(qt_kid_window)) {
        probe_start("pressmiss");
        probe_str("c", tag);
        probe_s32("i", -1);
        probe_end();
        return;
    }
    qt_center_of(qt_kid_window, &x, &y);
    probe_start("thr");
    probe_str("c", tag);
    probe_str("tray", "e");
    probe_u32("kid", (DWORD) (qt_kid_tid != 0 && qt_kid_tid != qt_tray_tid));
    probe_end();
    qt_press_at(tag, x, y);
}

static void qt_press_entry(void)
{
    HWND box;

    if (!qt_explorer_begin(0)) {
        return;
    }
    qt_main_tid = GetCurrentThreadId();
    qt_register(QT_BOX_CLASS, qt_box_proc);
    box = qt_window(QT_BOX_CLASS, "Q100 box", 0, WS_POPUP, 0, 0, 10, 10, NULL);
    qt_a = qt_window(QT_CLASS, "Q100 press a", 0, WS_OVERLAPPEDWINDOW, 40, 40, 220, 140, NULL);
    qt_b = qt_window(QT_CLASS, "Q100 press b", 0, WS_OVERLAPPEDWINDOW, 300, 40, 220, 140, NULL);
    qt_name(qt_a, "a");
    qt_name(qt_b, "b");
    ShowWindow(qt_a, SW_SHOWNORMAL);
    ShowWindow(qt_b, SW_SHOWNORMAL);
    SetForegroundWindow(qt_b);
    qt_pump(QT_SETTLE_MS * 2);
    qt_task_lines("setup");
    qt_press_button("band1");
    if (!qt_late("na")) {
        if (qt_kid_start(QT_KID_NOACT)) {
            qt_window_line("na", "pre", "k", qt_kid_window);
            qt_press_kid("na1");
            qt_press_kid("na2");
        }
        qt_kid_stop();
    }
    if (!qt_late("band2")) {
        qt_press_button("band2");
    }
    if (!qt_late("ma")) {
        if (qt_kid_start(QT_KID_ACT)) {
            qt_press_kid("ma1");
        }
        qt_kid_stop();
    }
    qt_shell_tidy("end");
    DestroyWindow(qt_b);
    DestroyWindow(qt_a);
    if (box != NULL) {
        DestroyWindow(box);
    }
    qt_pump(100);
}

/* ---- Q100UNDO: Undo's order with the active window not the first button --------------- */

static HWND qt_u[QT_WINDOWS];
static const char *const qt_u_names[QT_WINDOWS] = {"u1", "u2", "u3", "u4",
                                                    "u5", "u6", "u7", "u8"};

static void qt_undo_lines(const char *tag, const char *when)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        qt_window_line(tag, when, qt_u_names[index], qt_u[index]);
    }
}

/* All four back, shown and normal, and the one asked for active. */
static void qt_undo_reset(DWORD active)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        if (IsIconic(qt_u[index]) || !IsWindowVisible(qt_u[index])) {
            ShowWindow(qt_u[index], IsIconic(qt_u[index]) ? SW_RESTORE : SW_SHOWNA);
        }
    }
    SetForegroundWindow(qt_u[active]);
    qt_pump(500);
}

/* Minimize All with u(active + 1) active, then Undo: both orders on one timeline. */
static void qt_undo_case(const char *tag, DWORD active)
{
    qt_case(tag);
    qt_undo_reset(active);
    qt_state_line(tag, "pre");
    qt_events_start();
    qt_event("min", QT_EV_MARK, 0);
    if (qt_band_choose(tag, "Minimize All Windows", 2000)) {
        qt_undo_lines(tag, "min");
        qt_state_line(tag, "min");
        qt_event("undo", QT_EV_MARK, 0);
        qt_band_choose(tag, "Undo", 2000);
    }
    qt_events_print(tag);
    qt_undo_lines(tag, "undo");
    qt_state_line(tag, "undo");
    qt_shell_tidy(tag);
}

static void qt_undo_entry(void)
{
    static const char *const titles[4] = {"Q100 u1", "Q100 u2", "Q100 u3", "Q100 u4"};
    DWORD index;

    if (!qt_explorer_begin(1)) {
        return;
    }
    for (index = 0; index < 4; index++) {
        qt_u[index] = qt_window(QT_CLASS, titles[index], 0, WS_OVERLAPPEDWINDOW,
                                20 + (long) index * 150, 30 + (long) index * 40, 180, 110, NULL);
        qt_name(qt_u[index], qt_u_names[index]);
        ShowWindow(qt_u[index], SW_SHOWNOACTIVATE);
        qt_pump(150);
    }
    qt_pump(QT_SETTLE_MS * 2);
    qt_task_lines("setup");
    qt_undo_case("a2", 1);
    if (!qt_late("a3")) {
        qt_undo_case("a3", 2);
    }
    if (!qt_late("a4")) {
        qt_undo_case("a4", 3);
    }
    if (!qt_late("a1")) {
        qt_undo_case("a1", 0);
    }
    qt_undo_reset(0);
    qt_undo_lines("end", "pre");
    for (index = 4; index > 0; index--) {
        DestroyWindow(qt_u[index - 1]);
        qt_u[index - 1] = NULL;
    }
    qt_pump(100);
}

/* ---- Q100TIPP, Q100TIP2, Q100TIP3: Start's tooltip after the pointer's path ------------ */

#define QT_PATH_CLEAR 0
#define QT_PATH_BUTTON 1
#define QT_PATH_DIRECT 2
#define QT_PATH_THROUGH 3
#define QT_PATH_CLOCK 4
#define QT_PATH_OUTSIDE 5

static QtTipWindow qt_tips[QT_TIPS];
static DWORD qt_tip_count;
static POINT qt_home;
static POINT qt_gap;
static POINT qt_start;
static POINT qt_button;
static POINT qt_clock;
static HWND qt_base;
static HWND qt_t;

static BOOL CALLBACK qt_tip_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (qt_tip_count < QT_TIPS && qt_is_class(window, QT_TIP_CLASS) && qt_whose(window) == 'e') {
        qt_tips[qt_tip_count].window = window;
        qt_tip_count++;
    }
    return TRUE;
}

static void qt_tips_find(void)
{
    qt_tip_count = 0;
    EnumWindows((WNDENUMPROC) qt_tip_one, 0);
}

static void qt_tips_snap(void)
{
    DWORD index;

    for (index = 0; index < qt_tip_count; index++) {
        qt_tips[index].visible = IsWindowVisible(qt_tips[index].window) != 0;
        GetWindowRect(qt_tips[index].window, &qt_tips[index].rect);
    }
}

/* A tooltip shown since the snapshot, or moved while shown: its index, else -1. */
static long qt_tip_changed(void)
{
    DWORD index;
    RECT rect;

    for (index = 0; index < qt_tip_count; index++) {
        if (IsWindowVisible(qt_tips[index].window)) {
            GetWindowRect(qt_tips[index].window, &rect);
            if (!qt_tips[index].visible || !EqualRect(&rect, &qt_tips[index].rect)) {
                return (long) index;
            }
        }
    }
    return -1;
}

static long qt_tip_any(void)
{
    DWORD index;

    for (index = 0; index < qt_tip_count; index++) {
        if (IsWindowVisible(qt_tips[index].window)) {
            return (long) index;
        }
    }
    return -1;
}

/* Milliseconds from t0 until a tooltip shows (pumping), or -1 by the cap. */
static long qt_tip_wait_show(DWORD t0, DWORD cap, long *which)
{
    for (;;) {
        long found;

        qt_pump_pending();
        found = qt_tip_changed();
        if (found >= 0) {
            *which = found;
            return (long) (qt_now() - t0);
        }
        if (qt_now() - t0 >= cap) {
            *which = -1;
            return -1;
        }
        Sleep(5);
    }
}

/* Milliseconds from t0 until no tooltip shows, or -1 by the cap. */
static long qt_tip_wait_none(DWORD t0, DWORD cap)
{
    for (;;) {
        qt_pump_pending();
        if (qt_tip_any() < 0) {
            return (long) (qt_now() - t0);
        }
        if (qt_now() - t0 >= cap) {
            return -1;
        }
        Sleep(5);
    }
}

/* The pointer to a point and rested there, pumping; whether a tip showed meanwhile. */
static long qt_rest_at(const POINT *point, DWORD ms)
{
    DWORD t0;
    long which = -1;
    long shown;

    qt_tips_snap();
    t0 = qt_now();
    qt_move(point->x, point->y);
    shown = qt_tip_wait_show(t0, ms, &which);
    if (shown >= 0 && (DWORD) shown < ms) {
        qt_pump(ms - (DWORD) shown);
    }
    return shown;
}

static void qt_tip_text(const char *tag, long which)
{
    char text[64];
    DWORD length = 0;

    text[0] = '\0';
    if (which >= 0) {
        SendMessageTimeoutA(qt_tips[which].window, WM_GETTEXT, sizeof(text), (LPARAM) text,
                            SMTO_ABORTIFHUNG, 500, &length);
    }
    text[sizeof(text) - 1] = '\0';
    probe_start("tipt");
    probe_str("c", tag);
    probe_s32("w", which);
    probe_u32("len", length);
    probe_short_text("tx", text);
    probe_end();
}

/*
 * One path to Start: first a rest on the band's empty part, where a relayed
 * move finds no tool and the shared tooltip forgets it showed, and at home;
 * then the path; then the time Start's tip takes to show.
 */
static void qt_tip_path(const char *tag, int path)
{
    DWORD dbl = GetDoubleClickTime();
    DWORD t0;
    long via = -2;
    long show;
    long which = -1;
    long hidden;
    RECT rect;

    qt_case(tag);
    qt_rest_at(&qt_gap, 400);
    qt_rest_at(&qt_home, 300);
    qt_tip_wait_none(qt_now(), 1500);
    switch (path) {
        case QT_PATH_BUTTON:
            via = qt_rest_at(&qt_button, dbl + 400);
            qt_rest_at(&qt_home, 300);
            break;
        case QT_PATH_DIRECT:
            via = qt_rest_at(&qt_button, dbl + 400);
            break;
        case QT_PATH_THROUGH:
            via = qt_rest_at(&qt_button, dbl + 400);
            qt_rest_at(&qt_gap, 300);
            break;
        case QT_PATH_CLOCK:
            via = qt_rest_at(&qt_clock, dbl + 600);
            qt_rest_at(&qt_home, 300);
            break;
        case QT_PATH_OUTSIDE:
            via = qt_rest_at(&qt_button, dbl + 400);
            qt_rest_at(&qt_home, 1200);
            break;
        default:
            break;
    }
    qt_tips_snap();
    t0 = qt_now();
    qt_move(qt_start.x, qt_start.y);
    show = qt_tip_wait_show(t0, 3 * dbl + 1500, &which);
    SetRect(&rect, 0, 0, 0, 0);
    if (which >= 0) {
        GetWindowRect(qt_tips[which].window, &rect);
    }
    probe_start("tip");
    probe_str("c", tag);
    probe_u32("d", dbl);
    probe_s32("via", via);
    probe_s32("sh", show);
    probe_s32("w", which);
    probe_rect("rc", &rect);
    probe_end();
    qt_tip_text(tag, which);
    t0 = qt_now();
    qt_move(qt_home.x, qt_home.y);
    hidden = qt_tip_wait_none(t0, 1500);
    probe_start("tipl");
    probe_str("c", tag);
    probe_s32("hd", hidden);
    probe_end();
}

/* The places the paths use, read from the shell's windows; answers whether all were found. */
static int qt_tip_places(void)
{
    long index = qt_task_of(qt_t);
    RECT rect;
    long x;
    long y;
    int have_button = index >= 0 && probe_task_rect((DWORD) index, &rect);

    qt_center_of(qt_kid(qt_tray, "Button"), &x, &y);
    qt_start.x = x;
    qt_start.y = y;
    qt_center_of(qt_kid(qt_tray, "TrayClockWClass"), &x, &y);
    qt_clock.x = x;
    qt_clock.y = y;
    qt_band_spot(&x, &y);
    qt_gap.x = x;
    qt_gap.y = y;
    if (have_button) {
        qt_button.x = (rect.left + rect.right) / 2;
        qt_button.y = (rect.top + rect.bottom) / 2;
    }
    qt_home.x = 160;
    qt_home.y = 120;
    ClientToScreen(qt_base, &qt_home);
    probe_start("places");
    probe_point("st", qt_start.x, qt_start.y);
    probe_point("bt", qt_button.x, qt_button.y);
    probe_point("gap", qt_gap.x, qt_gap.y);
    probe_point("clk", qt_clock.x, qt_clock.y);
    probe_point("home", qt_home.x, qt_home.y);
    probe_u32("btn", (DWORD) have_button);
    probe_end();
    return have_button;
}

/* The windows a tooltip entry uses: a base under home, and t, whose short title fits its button. */
static int qt_tips_begin(int changes_state)
{
    qt_double_found = GetDoubleClickTime();
    if (!qt_explorer_begin(changes_state)) {
        return 0;
    }
    qt_base = qt_window(QT_CLASS, "Q100 tips", 0, WS_OVERLAPPEDWINDOW, 150, 90, 340, 240, NULL);
    qt_t = qt_window(QT_CLASS, "Q100 t", 0, WS_OVERLAPPEDWINDOW, 150, 340, 200, 90, NULL);
    qt_name(qt_base, "base");
    qt_name(qt_t, "t");
    ShowWindow(qt_t, SW_SHOWNOACTIVATE);
    ShowWindow(qt_base, SW_SHOWNORMAL);
    SetForegroundWindow(qt_base);
    qt_pump(QT_SETTLE_MS * 2);
    qt_tips_find();
    probe_start("tips");
    probe_u32("n", qt_tip_count);
    probe_u32("dbl", qt_double_found);
    probe_end();
    qt_task_lines("setup");
    return qt_tip_places();
}

static void qt_tips_end(void)
{
    int restored;

    qt_move(qt_home.x, qt_home.y);
    if (qt_double_changed && qt_set_dblclk != NULL) {
        qt_set_dblclk(qt_double_found);
    }
    restored = GetDoubleClickTime() == qt_double_found;
    probe_start("restore");
    probe_u32("dbl", GetDoubleClickTime());
    probe_u32("restored", (DWORD) restored);
    probe_end();
    qt_shell_tidy("end");
    DestroyWindow(qt_t);
    DestroyWindow(qt_base);
    qt_pump(100);
}

/* The double-click time set for the paths that follow; 0 when it cannot be. */
static int qt_tips_time(DWORD wanted)
{
    if (qt_set_dblclk == NULL) {
        probe_start("sdc");
        probe_str("r", "missing");
        probe_end();
        return 0;
    }
    qt_set_dblclk(wanted);
    qt_double_changed = 1;
    probe_start("dbl");
    probe_u32("found", qt_double_found);
    probe_u32("now", GetDoubleClickTime());
    probe_end();
    return 1;
}

/* Q100TIPP: at the time found, cleared, through the button, straight from it, through the band. */
static void qt_tips_paths(void)
{
    static const char *const tags[2][4] = {{"clr1", "btn1", "dir1", "thr1"},
                                           {"clr2", "btn2", "dir2", "thr2"}};
    DWORD round;

    if (qt_tips_begin(0)) {
        for (round = 0; round < 2; round++) {
            if (qt_late(tags[round][0])) {
                break;
            }
            qt_tip_path(tags[round][0], QT_PATH_CLEAR);
            qt_tip_path(tags[round][1], QT_PATH_BUTTON);
            qt_tip_path(tags[round][2], QT_PATH_DIRECT);
            qt_tip_path(tags[round][3], QT_PATH_THROUGH);
        }
    }
    qt_tips_end();
}

/* Q100TIP2: from the clock's tip and from the button with a rest outside; then at 250. */
static void qt_tips_clock(void)
{
    if (qt_tips_begin(1)) {
        qt_tip_path("clk1", QT_PATH_CLOCK);
        qt_tip_path("out1", QT_PATH_OUTSIDE);
        qt_tip_path("clk2", QT_PATH_CLOCK);
        qt_tip_path("out2", QT_PATH_OUTSIDE);
        if (!qt_late("t250") && qt_tips_time(250)) {
            qt_tip_path("f_clr1", QT_PATH_CLEAR);
            qt_tip_path("f_btn1", QT_PATH_BUTTON);
            qt_tip_path("f_clr2", QT_PATH_CLEAR);
            qt_tip_path("f_btn2", QT_PATH_BUTTON);
        }
    }
    qt_tips_end();
}

/* Q100TIP3: at 900, cleared, through the button and straight from it, twice. */
static void qt_tips_slow(void)
{
    static const char *const tags[2][3] = {{"s_clr1", "s_btn1", "s_dir1"},
                                           {"s_clr2", "s_btn2", "s_dir2"}};
    DWORD round;

    if (qt_tips_begin(1) && qt_tips_time(900)) {
        for (round = 0; round < 2; round++) {
            if (qt_late(tags[round][0])) {
                break;
            }
            qt_tip_path(tags[round][0], QT_PATH_CLEAR);
            qt_tip_path(tags[round][1], QT_PATH_BUTTON);
            qt_tip_path(tags[round][2], QT_PATH_DIRECT);
        }
    }
    qt_tips_end();
}

/* ---- Q100ATAB: Alt+Tab's cells with 3, 4, 6 and 8 windows ------------------------------- */

static HWND qt_w[QT_WINDOWS];
static const char *const qt_w_names[QT_WINDOWS] = {"w1", "w2", "w3", "w4",
                                                    "w5", "w6", "w7", "w8"};

/* One Tab: the second window's cell chosen, the box read and photographed, then Esc. */
static const QtStep qt_steps_tab[] = {
    {QT_OP_DOWN, VK_MENU, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 700, NULL},
    {QT_OP_SCAN, 0, 0, 0, "t1"},
    {QT_OP_GRAB, 0, 0, 0, NULL},
    {QT_OP_TAP, VK_ESCAPE, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 200, NULL},
    {QT_OP_UP, VK_MENU, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 500, NULL},
    {QT_OP_OBS, 0, 0, 0, "up"},
    {QT_OP_END, 0, 0, 0, NULL},
};

/* With eight, six more Tabs to the eighth, on the second row, read again. */
static const QtStep qt_steps_tab8[] = {
    {QT_OP_DOWN, VK_MENU, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 700, NULL},
    {QT_OP_SCAN, 0, 0, 0, "t1"},
    {QT_OP_GRAB, 0, 0, 0, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 150, NULL},
    {QT_OP_TAP, VK_TAB, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 500, NULL},
    {QT_OP_SCAN, 0, 0, 0, "t7"},
    {QT_OP_TAP, VK_ESCAPE, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 200, NULL},
    {QT_OP_UP, VK_MENU, 0, 0, NULL},
    {QT_OP_WAIT, 0, 0, 500, NULL},
    {QT_OP_OBS, 0, 0, 0, "up"},
    {QT_OP_END, 0, 0, 0, NULL},
};

/* The steps with the grab's name filled in; the tables are copied, the names kept here. */
static QtStep qt_steps_live[sizeof(qt_steps_tab8) / sizeof(qt_steps_tab8[0])];

static void qt_alt_tab_case(const char *tag, DWORD count, const char *picture)
{
    const QtStep *from = count > 7 ? qt_steps_tab8 : qt_steps_tab;
    DWORD steps = count > 7 ? sizeof(qt_steps_tab8) / sizeof(qt_steps_tab8[0])
                            : sizeof(qt_steps_tab) / sizeof(qt_steps_tab[0]);
    DWORD index;

    for (index = 0; index < steps; index++) {
        qt_steps_live[index] = from[index];
        if (qt_steps_live[index].op == QT_OP_GRAB) {
            qt_steps_live[index].text = picture;
        }
    }
    qt_case(tag);
    for (index = 0; index < count; index++) {
        if (!IsWindowVisible(qt_w[index])) {
            ShowWindow(qt_w[index], SW_SHOWNOACTIVATE);
        }
    }
    SetForegroundWindow(qt_w[0]);
    qt_pump(500);
    qt_state_line(tag, "pre");
    qt_drive_run(tag, qt_steps_live, 10000);
    qt_pump(200);
    qt_drive_print(tag);
    qt_state_line(tag, "post");
}

static void qt_alt_tab_entry(void)
{
    static const char *const titles[QT_WINDOWS] = {"Q100 w1", "Q100 w2", "Q100 w3", "Q100 w4",
                                                   "Q100 w5", "Q100 w6", "Q100 w7", "Q100 w8"};
    DWORD index;

    if (!qt_explorer_begin(0)) {
        return;
    }
    for (index = 0; index < QT_WINDOWS; index++) {
        qt_w[index] = qt_window(QT_CLASS, titles[index], 0, WS_OVERLAPPEDWINDOW,
                                20 + (long) index * 30, 20 + (long) index * 30, 240, 140, NULL);
        qt_name(qt_w[index], qt_w_names[index]);
    }
    qt_alt_tab_case("n3", 3, "DK11");
    if (!qt_late("n4")) {
        qt_alt_tab_case("n4", 4, "DK12");
    }
    if (!qt_late("n6")) {
        qt_alt_tab_case("n6", 6, "DK13");
    }
    if (!qt_late("n8")) {
        qt_alt_tab_case("n8", 8, "DK14");
    }
    for (index = QT_WINDOWS; index > 0; index--) {
        DestroyWindow(qt_w[index - 1]);
    }
    qt_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------------- */

/* No mode word is a substring of another, so the order they are asked in does not matter. */
static const QtMode qt_modes[] = {
    {"/runbox", "Q100RUNB", qt_run_box_entry},
    {"/pressfg", "Q100PRFG", qt_press_entry},
    {"/undoorder", "Q100UNDO", qt_undo_entry},
    {"/tippath", "Q100TIPP", qt_tips_paths},
    {"/tipclock", "Q100TIP2", qt_tips_clock},
    {"/tipslow", "Q100TIP3", qt_tips_slow},
    {"/alttabn", "Q100ATAB", qt_alt_tab_entry},
};

/* Whatever an entry still holds let go, the double-click time put back, and the verdict. */
static void qt_finish(void)
{
    if (qt_left_held) {
        qt_left(1);
    }
    if (qt_double_changed && qt_set_dblclk != NULL && GetDoubleClickTime() != qt_double_found) {
        qt_set_dblclk(qt_double_found);
    }
    probe_env("end");
    probe_finish();
}

void w95t_entry(void)
{
    char depth[8];
    DWORD index;

    probe_no_fault_box();
    qt_instance = GetModuleHandleA(NULL);
    if (probe_has_argument("/k-")) {
        qt_child();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(QT_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(QT_CODE | 0xEE);
    }
    SetEnvironmentVariableA(QT_DEPTH, "1");
    for (index = 0; index < sizeof(qt_modes) / sizeof(qt_modes[0]); index++) {
        if (probe_has_argument(qt_modes[index].word)) {
            qt_id = qt_modes[index].id;
            qt_started = GetTickCount();
            qt_main_tid = GetCurrentThreadId();
            probe_begin(qt_id);
            qt_modes[index].run();
            qt_finish();
        }
    }
    ExitProcess(QT_CODE | 0xEF);
}
