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
 * The switching keys, and the shell's two roles RegisterShellHook hands out.
 * Two entries share this program, each with its own trace, the last two of a
 * batch: they start the Task Manager, and the second takes Program Manager's
 * place as the shell for a while.
 *
 *   Q84SWCH (no mode word): this program's windows a, b (a class with an
 *     icon) and c (a class with none), overlapped; w, a WS_EX_TOOLWINDOW
 *     popup stacked between a and b. The keys come from a second thread (the
 *     driver), because Windows 95 may run its Alt+Tab loop inside this
 *     thread's own message retrieval: the first thread only pumps and traces
 *     every message its windows get (S, D, R as in every probe), and only it
 *     writes lines. The driver keeps what it saw and posts a mailbox window at
 *     each checkpoint, where the first thread prints it with "st"
 *     (GetForegroundWindow by name or class, GetActiveWindow, GetFocus) and
 *     "z" (the stack, as Q83ACT writes it) lines, sets up the next step and
 *     lets the driver go on.
 *       alttab   Alt held, Tab: the #32771 window ("sw": class, rect,
 *                styles, owner, thread, process, text), shot SW01; Tab
 *                again, SW02; Alt let go: who is active (w tells whether
 *                tool windows are in the list);
 *       altshtab c put at the very bottom, then Alt, Shift+Tab: SW04, Alt
 *                let go. Esc cancels the switch before Alt goes up when c is
 *                not the last window, and here or after alttab's second Tab
 *                when the switch window's text names a window not of this
 *                probe: Program Manager's icon, chosen, would be restored;
 *       tabesc   Alt, Tab, Esc, Alt let go;
 *       altesc1-3  Alt+Esc three times from a, b, c, w stacked so;
 *       ctrlesc  Ctrl+Esc from a: the Task Manager's window (MSTaskSwWClass)
 *                waited for, the cursor sampled meanwhile as Q83ACT does
 *                ("cur"), read, shot SW03, closed with WM_CLOSE.
 *   Q84HOOK (/hook): a child (this program with /q84kid 1, under a cancel
 *     timer) asks SHELL32's RegisterShellHook (#181) types 4, 2, 0, 3, 4 and 5
 *     for a hidden window r ("hkreg": answer, last error) and records every
 *     registered message r gets ("hka", "hkn"; sh SHELLHOOK, owc
 *     OTHERWINDOWCREATED, owd OTHERWINDOWDESTROYED, asw ACTIVATESHELLWINDOW)
 *     while a window x is made, shown, activated and destroyed; with type 2, a
 *     grandchild (/q84kid 2) ends with its window still active; with type 3,
 *     Ctrl+Esc from its window f; then the same with the minimized metrics'
 *     ARW_HIDE set as Explorer sets it (the shell hooks are asked only then),
 *     x also retitled, minimized (HSHELL_GETMINRECT's rectangle) and restored;
 *     r unregistered, Ctrl+Esc again, ARW_HIDE taken back, Ctrl+Esc a last
 *     time. The child writes its own lines; the first one writes nothing
 *     meanwhile. Afterwards the first one puts back whatever a killed child
 *     might have left: r's registrations, and Program Manager as the shell
 *     window (type 0, then 2).
 * Both close a Task Manager still up, put the minimized metrics back if they
 * differ, and put back HKCU\...\CurrentVersion\Taskman, which the Task
 * Manager writes when it ends, as it was found.
 *
 * A process that finds Q84DEPTH but no role word ends at once. No process of
 * this probe ends while it owns the active window unless the shell window is
 * its own: Windows 95 then tells that window to activate itself, and Program
 * Manager would leave its icon.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q84_ID "Q84SWCH"
#define Q84_HOOK_ID "Q84HOOK"
#define Q84_HOOK "/hook"
#define Q84_KID "/q84kid"
#define Q84_DEPTH "Q84DEPTH"
#define Q84_CODE 0x84000000UL
#define Q84_KID_HOOK 1
#define Q84_KID_EXIT 2

#define Q84_CLASS "W95T_Q84"
#define Q84_BARE_CLASS "W95T_Q84N"
#define Q84_BOX_CLASS "W95T_Q84M"
#define Q84_RECV_CLASS "W95T_Q84R"
#define Q84_EXIT_CLASS "W95T_Q84E"
#define Q84_TASKMAN_CLASS "MSTaskSwWClass"
#define Q84_SWITCH_CLASS "#32771"
#define Q84_TASKMAN_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman"

#define Q84_SYNC (WM_USER + 0x184)
#define Q84_KID_R (WM_USER + 0x185)
#define Q84_EXITER (WM_USER + 0x186)

/* Checkpoints the driver posts. */
#define Q84_S_START 0
#define Q84_S_ALTTAB 1
#define Q84_S_ALTSHTAB 2
#define Q84_S_TABESC 3
#define Q84_S_ALTESC1 4
#define Q84_S_ALTESC2 5
#define Q84_S_ALTESC3 6
#define Q84_S_CTRLESC 7

#define Q84_OBS 24
#define Q84_GRABS 3
#define Q84_GRAB_WINDOWS 8
#define Q84_NAMES 8
#define Q84_TEXT 32
#define Q84_VALUES 16
#define Q84_ARRIVALS 32
#define Q84_HOOK_NAMES 12
#define Q84_SAMPLES 160

#define Q84_SETTLE_MS 150
#define Q84_KEY_MS 120
#define Q84_SWITCH_MS 700
#define Q84_AFTER_MS 700
#define Q84_WATCH_MS 6000
#define Q84_ACK_MS 15000
#define Q84_SAMPLE_MS 50
#define Q84_TASKMAN_MS 6000
#define Q84_NO_TASKMAN_MS 1500
#define Q84_TASKMAN_GONE_MS 6000
#define Q84_HOOK_PUMP_MS 150
#define Q84_DRIVER_LIMIT_MS 30000
#define Q84_KID_LATE_MS 24000
#define Q84_KID_LIMIT_MS 42000
#define Q84_EXITER_MS 500

/* The 1994 headers predate these. */
#ifndef SPI_GETMINIMIZEDMETRICS
#define SPI_GETMINIMIZEDMETRICS 0x002B
#endif
#ifndef SPI_SETMINIMIZEDMETRICS
#define SPI_SETMINIMIZEDMETRICS 0x002C
#endif
#define Q84_ARW_HIDE 0x0008
#define Q84_HSHELL_GETMINRECT 5

/* What the driver saw. */
#define Q84_OBS_SWITCH 1
#define Q84_OBS_FG 2
#define Q84_OBS_MISS 3
#define Q84_OBS_GRAB 4
#define Q84_OBS_TASKMAN 5

typedef BOOL(WINAPI *Q84ShellHook)(HWND window, DWORD type);
typedef LRESULT(WINAPI *Q84Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT flags, UINT timeout, LPDWORD result);
typedef int(WINAPI *Q84FormatName)(UINT format, LPSTR name, int size);

typedef struct Q84Obs
{
    int kind;
    const char *tag;
    HWND window;
    RECT rect;
    DWORD style;
    DWORD ex;
    HWND owner;
    DWORD thread;
    DWORD flags;
    DWORD value;
    long length;
    char fg[25];
    char text[25];
} Q84Obs;

typedef struct Q84ShotWindow
{
    char name[25];
    RECT rect;
    DWORD crc;
    int off;
} Q84ShotWindow;

typedef struct Q84Grab
{
    const char *name;
    int taken;
    int file;
    DWORD crc;
    DWORD count;
    Q84ShotWindow windows[Q84_GRAB_WINDOWS];
} Q84Grab;

typedef struct Q84Name
{
    HWND window;
    char name;
} Q84Name;

typedef struct Q84Value
{
    char name[32];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[64];
} Q84Value;

typedef struct Q84Arrival
{
    char kind;
    UINT message;
    WPARAM code;
    LPARAM lparam;
    WORD rect_window;
    short rect[4];
    int has_rect;
} Q84Arrival;

static const char *q84_id = Q84_ID;
static int q84_hook_mode;
static HINSTANCE q84_instance;
static DWORD q84_started;
static DWORD q84_main_tid;
static DWORD q84_driver_tid;

static Q84ShellHook q84_shell_hook;
static Q84Smto q84_smto;
static Q84FormatName q84_format_name;

static HWND q84_a;
static HWND q84_b;
static HWND q84_c;
static HWND q84_w;
static HWND q84_box;
static HWND q84_switch_before;
static HWND q84_taskman;
static HWND q84_kid_receiver;
static int q84_c_last;
static int q84_tracing;
static HANDLE q84_ack;
static volatile LONG q84_driver_stuck;
static volatile LONG q84_driver_stop;

static Q84Name q84_names[Q84_NAMES];
static DWORD q84_name_count;
static char q84_labels[Q84_NAMES][2];

static Q84Obs q84_obs[Q84_OBS];
static volatile LONG q84_obs_count;
static DWORD q84_obs_printed;
static Q84Grab q84_grabs[Q84_GRABS];
static char q84_samples[Q84_SAMPLES + 1];
static char q84_runs[72];

static char q84_text[Q84_TEXT];
static char q84_line[100];
static BYTE q84_head[54];

static Q84Value q84_values[Q84_VALUES];
static DWORD q84_value_count;
static int q84_key_existed;
static char q84_value_names[Q84_VALUES][32];

static MINIMIZEDMETRICS q84_metrics_saved;
static int q84_metrics_known;

/* The child's records. */
static UINT q84_msg_shellhook;
static UINT q84_msg_created;
static UINT q84_msg_destroyed;
static UINT q84_msg_activate;
static Q84Arrival q84_arrivals[Q84_ARRIVALS];
static DWORD q84_arrival_count;
static DWORD q84_arrival_lost;
static HWND q84_hook_handles[Q84_HOOK_NAMES];
static const char *q84_hook_labels[Q84_HOOK_NAMES];
static DWORD q84_hook_count;
static HWND q84_receiver;
static HWND q84_front;
static HWND q84_exiter_window;
static int q84_registered;
static int q84_hidden_set;

/* ---- helpers ------------------------------------------------------------------ */

static void q84_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            /* The mailbox's own sends are S: it is never traced, so not counted as D. */
            if (message.hwnd != NULL && message.hwnd == q84_box) {
                DispatchMessageA(&message);
            } else {
                probe_ms_dispatch(&message);
            }
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int q84_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static void q84_name(HWND window, char name)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < q84_name_count; index++) {
        if (q84_names[index].name == name) {
            q84_names[index].window = window;
            probe_name_window(window, q84_labels[index]);
            return;
        }
    }
    if (q84_name_count < Q84_NAMES) {
        q84_labels[q84_name_count][0] = name;
        q84_labels[q84_name_count][1] = '\0';
        q84_names[q84_name_count].window = window;
        q84_names[q84_name_count].name = name;
        probe_name_window(window, q84_labels[q84_name_count]);
        q84_name_count++;
    }
}

static char q84_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return '\0';
    }
    for (index = 0; index < q84_name_count; index++) {
        if (q84_names[index].window == window) {
            return q84_names[index].name;
        }
    }
    return '\0';
}

static void q84_class(HWND window, char *text, DWORD size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, (int) size);
    }
}

/* A window as text: its name, else its class, else "null". */
static void q84_who_text(HWND window, char *text, DWORD size)
{
    char name = q84_name_of(window);

    if (window == NULL) {
        lstrcpyA(text, "null");
        return;
    }
    if (name != '\0') {
        text[0] = name;
        text[1] = '\0';
        return;
    }
    q84_class(window, text, size);
    if (text[0] == '\0') {
        lstrcpyA(text, "noclass");
    }
}

static void q84_who(const char *key, HWND window)
{
    q84_who_text(window, q84_text, sizeof(q84_text));
    probe_str(key, q84_text);
}

static void q84_put(char *line, DWORD *length, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < cap; index++) {
        line[*length] = text[index];
        (*length)++;
    }
    line[*length] = '\0';
}

static void q84_put_number(char *line, DWORD *length, DWORD cap, DWORD value)
{
    char digits[12];
    char one[2];
    DWORD used = 0;

    do {
        digits[used++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && used < sizeof(digits));
    one[1] = '\0';
    while (used > 0) {
        one[0] = digits[--used];
        q84_put(line, length, cap, one);
    }
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void q84_fields(const char *key, const char *text)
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

static const char *q84_token(const char *class_name)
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
    if (lstrcmpA(class_name, Q84_SWITCH_CLASS) == 0) {
        return "W";
    }
    if (lstrcmpA(class_name, "#32768") == 0) {
        return "M";
    }
    if (lstrcmpA(class_name, Q84_TASKMAN_CLASS) == 0) {
        return "K";
    }
    return NULL;
}

/* The stack from the top: this probe's windows by name, others as in Q83ACT. */
static HWND q84_stack_line(const char *tag)
{
    HWND window = GetTopWindow(NULL);
    HWND last = NULL;
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;
    char token[3];

    q84_line[0] = '\0';
    while (window != NULL && guard < 400) {
        char name = q84_name_of(window);
        const char *known = NULL;

        guard++;
        if (IsWindowVisible(window)) {
            last = window;
        }
        if (name == '\0' && IsWindowVisible(window)) {
            q84_class(window, q84_text, sizeof(q84_text));
            known = q84_token(q84_text);
            if (known == NULL) {
                others++;
            }
        }
        if (name != '\0' || known != NULL) {
            if (others != 0) {
                q84_put(q84_line, &length, sizeof(q84_line), "+");
                q84_put_number(q84_line, &length, sizeof(q84_line), others);
                q84_put(q84_line, &length, sizeof(q84_line), ".");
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
            q84_put(q84_line, &length, sizeof(q84_line), token);
            q84_put(q84_line, &length, sizeof(q84_line), ".");
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    if (others != 0) {
        q84_put(q84_line, &length, sizeof(q84_line), "+");
        q84_put_number(q84_line, &length, sizeof(q84_line), others);
    } else if (length != 0) {
        length--;
        q84_line[length] = '\0';
    }
    if (tag != NULL) {
        probe_start("z");
        probe_str("s", tag);
        q84_fields("z", q84_line[0] != '\0' ? q84_line : "-");
        probe_end();
    }
    return last;
}

static void q84_state_line(const char *tag)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("st");
    probe_str("s", tag);
    q84_who("fg", front);
    q84_who("act", active);
    q84_who("foc", focus);
    probe_end();
    q84_stack_line(tag);
}

static void q84_error_field(DWORD error)
{
    if (error == 0x8484) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q84_late_line(const char *what)
{
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
}

/* ---- the Task Manager's key ----------------------------------------------------- */

static void q84_key_value_line(const char *when, const Q84Value *value)
{
    probe_start("keyval");
    probe_str("when", when);
    probe_str("n", value->name);
    probe_u32("t", value->type);
    probe_u32("len", value->size);
    if (value->type == REG_DWORD && value->size == 4) {
        probe_hex("v", *(const DWORD *) value->data);
    } else {
        probe_hex("crc", probe_crc32(0, value->data, value->size));
    }
    probe_end();
}

static DWORD q84_key_names(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < Q84_VALUES; index++) {
        DWORD size = sizeof(q84_value_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, q84_value_names[count], &size, NULL, &type, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void q84_key_save(void)
{
    HKEY key;
    DWORD count;
    DWORD index;

    q84_value_count = 0;
    q84_key_existed = RegOpenKeyExA(HKEY_CURRENT_USER, Q84_TASKMAN_KEY, 0, KEY_ALL_ACCESS, &key) ==
                      ERROR_SUCCESS;
    if (q84_key_existed) {
        count = q84_key_names(key);
        for (index = 0; index < count; index++) {
            Q84Value *value = &q84_values[q84_value_count++];

            lstrcpyA(value->name, q84_value_names[index]);
            value->size = sizeof(value->data);
            value->kept = RegQueryValueExA(key, value->name, NULL, &value->type, value->data,
                                           &value->size) == ERROR_SUCCESS;
            if (value->kept) {
                q84_key_value_line("before", value);
            }
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) q84_key_existed);
    probe_u32("n", q84_value_count);
    probe_end();
}

/* The key back as it was found: values it lacked go, the kept ones come back. */
static void q84_key_restore(void)
{
    static Q84Value now;
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;

    if (!q84_key_existed) {
        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted",
                  (DWORD) (RegDeleteKeyA(HKEY_CURRENT_USER, Q84_TASKMAN_KEY) == ERROR_SUCCESS));
        probe_end();
        return;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q84_TASKMAN_KEY, 0, KEY_ALL_ACCESS, &key) !=
        ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_end();
        return;
    }
    count = q84_key_names(key);
    for (index = 0; index < count; index++) {
        int found = 0;

        lstrcpyA(now.name, q84_value_names[index]);
        now.size = sizeof(now.data);
        now.type = 0;
        if (RegQueryValueExA(key, now.name, NULL, &now.type, now.data, &now.size) ==
            ERROR_SUCCESS) {
            q84_key_value_line("after", &now);
        }
        for (saved = 0; saved < q84_value_count; saved++) {
            if (lstrcmpiA(q84_values[saved].name, q84_value_names[index]) == 0) {
                found = 1;
            }
        }
        if (!found && RegDeleteValueA(key, q84_value_names[index]) == ERROR_SUCCESS) {
            dropped++;
        }
    }
    for (saved = 0; saved < q84_value_count; saved++) {
        Q84Value *value = &q84_values[saved];

        if (value->kept && RegSetValueExA(key, value->name, 0, value->type, value->data,
                                          value->size) == ERROR_SUCCESS) {
            written++;
        }
    }
    RegCloseKey(key);
    probe_start("keyrestore");
    probe_u32("existed", 1);
    probe_u32("dropped", dropped);
    probe_u32("written", written);
    probe_end();
}

/* ---- the minimized metrics -------------------------------------------------------- */

static int q84_metrics_get(MINIMIZEDMETRICS *metrics)
{
    probe_zero(metrics, sizeof(*metrics));
    metrics->cbSize = sizeof(*metrics);
    return SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(*metrics), metrics, 0) != 0;
}

static void q84_metrics_line(const char *when)
{
    MINIMIZEDMETRICS metrics;
    int answer = q84_metrics_get(&metrics);

    probe_start("mm");
    probe_str("w", when);
    probe_u32("r", (DWORD) answer);
    probe_s32("wd", (long) metrics.iWidth);
    probe_s32("h", (long) metrics.iHorzGap);
    probe_s32("v", (long) metrics.iVertGap);
    probe_hex("arr", (DWORD) metrics.iArrange);
    probe_u32("sm", (DWORD) GetSystemMetrics(SM_ARRANGE));
    probe_end();
}

/* Only iArrange changes; nothing is written to the registry or broadcast. */
static void q84_metrics_set(const char *when, int arrange)
{
    MINIMIZEDMETRICS metrics;
    BOOL answer;
    DWORD error;

    /* Field by field: a structure's copy would call memcpy, which a raw probe lacks. */
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = q84_metrics_saved.iWidth;
    metrics.iHorzGap = q84_metrics_saved.iHorzGap;
    metrics.iVertGap = q84_metrics_saved.iVertGap;
    metrics.iArrange = arrange;
    SetLastError(0x8484);
    answer = SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    error = GetLastError();
    probe_start("mmset");
    probe_str("w", when);
    probe_hex("arr", (DWORD) arrange);
    probe_u32("r", (DWORD) (answer != 0));
    q84_error_field(error);
    probe_end();
}

/* ---- the screen, taken by the driver ------------------------------------------------ */

static void q84_put_le(BYTE *at, DWORD value, DWORD bytes)
{
    DWORD index;

    for (index = 0; index < bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

static DWORD q84_rect_crc(const BYTE *bits, DWORD stride, long height, const RECT *rect)
{
    DWORD crc = 0;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        const BYTE *row = bits + (DWORD) (height - 1 - y) * stride + (DWORD) rect->left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect->right - rect->left) * 3);
    }
    return crc;
}

static int q84_write_bmp(const char *name, const BYTE *bits, DWORD size)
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
    whole = WriteFile(file, q84_head, sizeof(q84_head), &written, NULL) &&
            written == sizeof(q84_head);
    if (whole) {
        whole = WriteFile(file, bits, size, &written, NULL) && written == size;
    }
    CloseHandle(file);
    return whole;
}

static Q84Grab *q84_grab_target;
static long q84_grab_width;
static long q84_grab_height;
static DWORD q84_grab_stride;
static const BYTE *q84_grab_bits;

/* This process's visible top-level windows and any #32771, front to back. */
static BOOL CALLBACK q84_grab_one(HWND window, LPARAM parameter)
{
    Q84Grab *grab = q84_grab_target;
    char class_name[25];
    Q84ShotWindow *one;
    RECT rect;

    (void) parameter;
    if (!IsWindowVisible(window) || grab->count >= Q84_GRAB_WINDOWS) {
        return TRUE;
    }
    q84_class(window, class_name, sizeof(class_name));
    if (!q84_ours(window) && lstrcmpA(class_name, Q84_SWITCH_CLASS) != 0) {
        return TRUE;
    }
    one = &grab->windows[grab->count++];
    lstrcpyA(one->name, class_name);
    GetWindowRect(window, &one->rect);
    GetWindowRect(window, &rect);
    if (rect.left < 0) {
        rect.left = 0;
    }
    if (rect.top < 0) {
        rect.top = 0;
    }
    if (rect.right > q84_grab_width) {
        rect.right = q84_grab_width;
    }
    if (rect.bottom > q84_grab_height) {
        rect.bottom = q84_grab_height;
    }
    one->off = !(rect.right > rect.left && rect.bottom > rect.top);
    one->crc = one->off ? 0 : q84_rect_crc(q84_grab_bits, q84_grab_stride, q84_grab_height, &rect);
    return TRUE;
}

/* PROBESH's shot, kept for the first thread to print: the driver writes no line. */
static void q84_grab(Q84Grab *grab, const char *name)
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
        q84_put_le(q84_head, 0x4D42, 2);
        q84_put_le(q84_head + 2, sizeof(q84_head) + size, 4);
        q84_put_le(q84_head + 6, 0, 4);
        q84_put_le(q84_head + 10, sizeof(q84_head), 4);
        q84_put_le(q84_head + 14, sizeof(BITMAPINFOHEADER), 4);
        q84_put_le(q84_head + 18, (DWORD) width, 4);
        q84_put_le(q84_head + 22, (DWORD) height, 4);
        q84_put_le(q84_head + 26, 1, 2);
        q84_put_le(q84_head + 28, 24, 2);
        q84_put_le(q84_head + 30, BI_RGB, 4);
        q84_put_le(q84_head + 34, size, 4);
        grab->file = q84_write_bmp(name, (const BYTE *) bits, size);
        whole.left = 0;
        whole.top = 0;
        whole.right = width;
        whole.bottom = height;
        grab->crc = q84_rect_crc((const BYTE *) bits, stride, height, &whole);
        grab->taken = 1;
        q84_grab_target = grab;
        q84_grab_width = width;
        q84_grab_height = height;
        q84_grab_stride = stride;
        q84_grab_bits = (const BYTE *) bits;
        EnumWindows((WNDENUMPROC) q84_grab_one, 0);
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

/* ---- the driver: keys, observations, checkpoints -------------------------------- */

static Q84Obs *q84_obs_new(int kind, const char *tag)
{
    LONG index = q84_obs_count;
    Q84Obs *obs;

    if (index >= Q84_OBS) {
        return NULL;
    }
    obs = &q84_obs[index];
    probe_zero(obs, sizeof(*obs));
    obs->kind = kind;
    obs->tag = tag;
    InterlockedIncrement((LPLONG) &q84_obs_count);
    return obs;
}

static HWND q84_switch_window(void)
{
    HWND window = FindWindowA(Q84_SWITCH_CLASS, NULL);

    return window != NULL && IsWindowVisible(window) ? window : NULL;
}

static int q84_front_or_switch(void)
{
    return probe_in_front() || q84_switch_window() != NULL;
}

static void q84_send(BYTE vk, BYTE scan, int up)
{
    keybd_event(vk, scan, up ? KEYEVENTF_KEYUP : 0, 0);
}

static BYTE q84_scan(BYTE vk)
{
    switch (vk) {
        case VK_TAB:
            return 0x0F;
        case VK_ESCAPE:
            return 0x01;
        case VK_SHIFT:
            return 0x2A;
        case VK_MENU:
            return 0x38;
        default:
            return 0x1D;
    }
}

static void q84_miss(const char *tag, BYTE vk)
{
    Q84Obs *obs = q84_obs_new(Q84_OBS_MISS, tag);

    if (obs != NULL) {
        obs->value = vk;
        obs->window = GetForegroundWindow();
    }
}

/* A key held for the watchdog to let go of, only with this process in front. */
static int q84_hold(const char *tag, BYTE vk)
{
    if (!probe_in_front()) {
        q84_miss(tag, vk);
        return 0;
    }
    return probe_in_key_down(vk);
}

/* A key pressed and let go, with this process in front or the switch window up. */
static int q84_tap(const char *tag, BYTE vk)
{
    if (!q84_front_or_switch()) {
        q84_miss(tag, vk);
        return 0;
    }
    q84_send(vk, q84_scan(vk), 0);
    q84_send(vk, q84_scan(vk), 1);
    return 1;
}

static void q84_observe_fg(const char *tag)
{
    Q84Obs *obs = q84_obs_new(Q84_OBS_FG, tag);

    if (obs != NULL) {
        obs->window = GetForegroundWindow();
        q84_who_text(obs->window, obs->fg, sizeof(obs->fg));
    }
}

static Q84Obs *q84_observe_switch(const char *tag)
{
    Q84Obs *obs = q84_obs_new(Q84_OBS_SWITCH, tag);
    HWND window = FindWindowA(Q84_SWITCH_CLASS, NULL);
    DWORD pid = 0;
    DWORD answer = 0;

    if (obs == NULL) {
        return NULL;
    }
    q84_who_text(GetForegroundWindow(), obs->fg, sizeof(obs->fg));
    obs->window = window;
    obs->length = -1;
    if (window == NULL) {
        return obs;
    }
    GetWindowRect(window, &obs->rect);
    obs->style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    obs->ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    obs->owner = GetWindow(window, GW_OWNER);
    obs->thread = GetWindowThreadProcessId(window, &pid);
    obs->flags = (IsWindowVisible(window) ? 1UL : 0UL) |
                 (pid == GetCurrentProcessId() ? 2UL : 0UL);
    /* A short wait: the window's thread may be this program's first, inside its loop. */
    if (q84_smto != NULL &&
        q84_smto(window, WM_GETTEXT, sizeof(obs->text), (LPARAM) obs->text, SMTO_ABORTIFHUNG, 300,
                 &answer) != 0) {
        obs->length = (long) answer;
    }
    obs->text[sizeof(obs->text) - 1] = '\0';
    return obs;
}

/* Whether the switch window's text, when it has one, names a window not of this probe. */
static int q84_foreign_choice(const Q84Obs *obs)
{
    static const char mine[] = "Q84 ";
    DWORD index;

    if (obs == NULL || obs->window == NULL || obs->length <= 0) {
        return 0;
    }
    for (index = 0; mine[index] != '\0'; index++) {
        if (obs->text[index] != mine[index]) {
            return 1;
        }
    }
    return 0;
}

static void q84_observe_grab(const char *tag, DWORD which, const char *name)
{
    Q84Obs *obs;

    q84_grab(&q84_grabs[which], name);
    obs = q84_obs_new(Q84_OBS_GRAB, tag);
    if (obs != NULL) {
        obs->value = which;
    }
}

/* Posts the checkpoint and waits for the first thread to have printed it. */
static int q84_sync(DWORD step)
{
    if (q84_driver_stop) {
        return 0;
    }
    PostMessageA(q84_box, Q84_SYNC, step, 0);
    if (WaitForSingleObject(q84_ack, Q84_ACK_MS) != WAIT_OBJECT_0) {
        q84_driver_stuck = 1;
        return 0;
    }
    return 1;
}

static char q84_cursor_code(HCURSOR cursor)
{
    if (cursor == NULL) {
        return 'n';
    }
    if (cursor == LoadCursorA(NULL, IDC_ARROW)) {
        return 'a';
    }
    if (cursor == LoadCursorA(NULL, IDC_APPSTARTING)) {
        return 's';
    }
    if (cursor == LoadCursorA(NULL, IDC_WAIT)) {
        return 'w';
    }
    return 'o';
}

/* The samples as runs: "s5a20" is five app-starting samples, then twenty arrows. */
static void q84_runs_of(const char *samples, DWORD count, char *out, DWORD cap)
{
    DWORD length = 0;
    DWORD index = 0;

    out[0] = '\0';
    while (index < count) {
        DWORD run = 1;
        char head[2];

        while (index + run < count && samples[index + run] == samples[index]) {
            run++;
        }
        head[0] = samples[index];
        head[1] = '\0';
        q84_put(out, &length, cap, head);
        q84_put_number(out, &length, cap, run);
        index += run;
    }
}

static void q84_driver_alttab(void)
{
    Q84Obs *seen;

    probe_in_watch(Q84_WATCH_MS);
    if (q84_hold("alt", VK_MENU)) {
        Sleep(Q84_KEY_MS);
        q84_tap("tab1", VK_TAB);
        Sleep(Q84_SWITCH_MS);
        q84_observe_switch("tab1");
        q84_observe_grab("tab1", 0, "SW01");
        q84_tap("tab2", VK_TAB);
        Sleep(Q84_SWITCH_MS);
        seen = q84_observe_switch("tab2");
        q84_observe_grab("tab2", 1, "SW02");
        if (q84_foreign_choice(seen)) {
            q84_tap("cancel", VK_ESCAPE);
            Sleep(Q84_KEY_MS);
        }
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q84_AFTER_MS);
    q84_observe_switch("up");
    q84_observe_fg("up");
}

static void q84_driver_altshtab(void)
{
    Q84Obs *seen;

    probe_in_watch(Q84_WATCH_MS);
    if (q84_hold("alt", VK_MENU)) {
        Sleep(Q84_KEY_MS);
        if (q84_front_or_switch()) {
            q84_send(VK_SHIFT, q84_scan(VK_SHIFT), 0);
            q84_send(VK_TAB, q84_scan(VK_TAB), 0);
            q84_send(VK_TAB, q84_scan(VK_TAB), 1);
            q84_send(VK_SHIFT, q84_scan(VK_SHIFT), 1);
        } else {
            q84_miss("shtab", VK_TAB);
        }
        Sleep(Q84_SWITCH_MS);
        seen = q84_observe_switch("shtab");
        q84_observe_grab("shtab", 2, "SW04");
        /* Only this probe's c may be chosen: with any other window last, Esc. */
        if (!q84_c_last || q84_foreign_choice(seen)) {
            q84_tap("cancel", VK_ESCAPE);
            Sleep(Q84_KEY_MS);
        }
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q84_AFTER_MS);
    q84_observe_switch("up");
    q84_observe_fg("up");
}

static void q84_driver_tabesc(void)
{
    probe_in_watch(Q84_WATCH_MS);
    if (q84_hold("alt", VK_MENU)) {
        Sleep(Q84_KEY_MS);
        q84_tap("tab", VK_TAB);
        Sleep(Q84_SWITCH_MS);
        q84_observe_switch("tab");
        q84_tap("esc", VK_ESCAPE);
        Sleep(Q84_SWITCH_MS);
        q84_observe_switch("esc");
        q84_observe_fg("esc");
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q84_AFTER_MS);
    q84_observe_switch("up");
    q84_observe_fg("up");
}

static void q84_driver_altesc(const char *tag)
{
    probe_in_watch(Q84_WATCH_MS);
    if (q84_hold(tag, VK_MENU)) {
        Sleep(Q84_KEY_MS);
        q84_tap(tag, VK_ESCAPE);
        Sleep(Q84_KEY_MS);
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q84_AFTER_MS);
    q84_observe_fg(tag);
}

/* Ctrl+Esc, then the Task Manager's window waited for, the cursor sampled meanwhile. */
static void q84_driver_ctrlesc(void)
{
    DWORD count = 0;
    DWORD found_at = 0;
    DWORD start;
    HWND taskman = NULL;
    Q84Obs *obs;

    probe_in_park();
    probe_in_watch(Q84_WATCH_MS);
    if (q84_hold("ctrl", VK_CONTROL)) {
        Sleep(Q84_KEY_MS);
        q84_tap("ctrlesc", VK_ESCAPE);
        Sleep(Q84_KEY_MS);
        probe_in_key_up(VK_CONTROL);
    }
    probe_in_watch_off();
    start = GetTickCount();
    while (count < Q84_SAMPLES) {
        probe_in_move((count & 1) != 0 ? 638 : 639, 479);
        Sleep(Q84_SAMPLE_MS);
        q84_samples[count] = q84_cursor_code(GetCursor());
        count++;
        if (taskman == NULL) {
            taskman = FindWindowA(Q84_TASKMAN_CLASS, NULL);
            if (taskman != NULL) {
                found_at = GetTickCount() - start;
            }
        }
        if (taskman != NULL && GetTickCount() - start >= found_at + 1000) {
            break;
        }
        if (taskman == NULL && GetTickCount() - start >= Q84_TASKMAN_MS) {
            break;
        }
    }
    q84_samples[count] = '\0';
    probe_in_park();
    q84_runs_of(q84_samples, count, q84_runs, sizeof(q84_runs));
    obs = q84_obs_new(Q84_OBS_TASKMAN, "ctrlesc");
    if (obs != NULL) {
        obs->window = taskman;
        obs->value = found_at;
        obs->length = (long) count;
        q84_who_text(GetForegroundWindow(), obs->fg, sizeof(obs->fg));
    }
}

static DWORD WINAPI q84_driver(LPVOID parameter)
{
    (void) parameter;
    if (!q84_sync(Q84_S_START)) {
        return 0;
    }
    q84_driver_alttab();
    if (!q84_sync(Q84_S_ALTTAB)) {
        return 0;
    }
    q84_driver_altshtab();
    if (!q84_sync(Q84_S_ALTSHTAB)) {
        return 0;
    }
    q84_driver_tabesc();
    if (!q84_sync(Q84_S_TABESC)) {
        return 0;
    }
    q84_driver_altesc("esc1");
    if (!q84_sync(Q84_S_ALTESC1)) {
        return 0;
    }
    q84_driver_altesc("esc2");
    if (!q84_sync(Q84_S_ALTESC2)) {
        return 0;
    }
    q84_driver_altesc("esc3");
    if (!q84_sync(Q84_S_ALTESC3)) {
        return 0;
    }
    q84_driver_ctrlesc();
    q84_sync(Q84_S_CTRLESC);
    return 0;
}

/* ---- the first thread: printing what the driver saw ------------------------------ */

static const char *q84_thread_name(DWORD thread)
{
    if (thread == 0) {
        return "0";
    }
    if (thread == q84_main_tid) {
        return "main";
    }
    if (thread == q84_driver_tid) {
        return "driver";
    }
    return "other";
}

static void q84_grab_lines(const Q84Grab *grab)
{
    DWORD index;

    probe_start("shot");
    probe_str("f", grab->name);
    probe_u32("file", (DWORD) grab->file);
    if (grab->taken) {
        probe_hex("crc", grab->crc);
    } else {
        probe_str("crc", "none");
    }
    probe_end();
    for (index = 0; index < grab->count; index++) {
        const Q84ShotWindow *one = &grab->windows[index];

        probe_start("shotw");
        probe_str("f", grab->name);
        probe_str("c", one->name);
        probe_rect("r", &one->rect);
        if (one->off) {
            probe_str("crc", "off");
        } else {
            probe_hex("crc", one->crc);
        }
        probe_end();
    }
}

static void q84_obs_lines(void)
{
    LONG count = q84_obs_count;

    while ((LONG) q84_obs_printed < count) {
        const Q84Obs *obs = &q84_obs[q84_obs_printed];

        q84_obs_printed++;
        switch (obs->kind) {
            case Q84_OBS_SWITCH:
                probe_start("sw");
                probe_str("s", obs->tag);
                probe_u32("found", (DWORD) (obs->window != NULL));
                if (obs->window != NULL) {
                    probe_u32("vis", obs->flags & 1);
                    probe_rect("rc", &obs->rect);
                    probe_hex("st", obs->style);
                    probe_hex("ex", obs->ex);
                }
                probe_end();
                probe_start("swx");
                probe_str("s", obs->tag);
                probe_str("fg", obs->fg);
                if (obs->window != NULL) {
                    q84_who("own", obs->owner);
                    probe_str("thr", q84_thread_name(obs->thread));
                    probe_str("proc", (obs->flags & 2) != 0 ? "ours" : "other");
                }
                probe_end();
                if (obs->window != NULL) {
                    probe_start("swt");
                    probe_str("s", obs->tag);
                    probe_s32("n", obs->length);
                    if (obs->length > 0) {
                        probe_str("txt", obs->text);
                    }
                    probe_end();
                }
                break;
            case Q84_OBS_FG:
                probe_start("fgk");
                probe_str("s", obs->tag);
                probe_str("fg", obs->fg);
                probe_end();
                break;
            case Q84_OBS_MISS:
                probe_start("fgmiss");
                probe_str("s", obs->tag);
                probe_hex("vk", obs->value);
                q84_who("fg", obs->window);
                probe_end();
                break;
            case Q84_OBS_GRAB:
                q84_grab_lines(&q84_grabs[obs->value]);
                break;
            default:
                probe_start("tm");
                probe_u32("found", (DWORD) (obs->window != NULL));
                probe_u32("half", (obs->value + 250) / 500);
                probe_str("fg", obs->fg);
                probe_end();
                probe_start("cur");
                q84_fields("seq", q84_runs[0] != '\0' ? q84_runs : "-");
                probe_s32("n", obs->length);
                probe_end();
                break;
        }
    }
}

/* The windows of the switching steps, stacked from the top as asked, a active. */
static void q84_restack(HWND first, HWND second, HWND third, HWND fourth)
{
    HWND list[4];
    DWORD index;

    list[0] = first;
    list[1] = second;
    list[2] = third;
    list[3] = fourth;
    SetForegroundWindow(q84_a);
    for (index = 0; index < 4; index++) {
        if (list[index] == NULL) {
            continue;
        }
        SetWindowPos(list[index], index == 0 ? HWND_TOP : list[index - 1], 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    q84_pump(Q84_SETTLE_MS);
}

static void q84_taskman_lines(void)
{
    RECT rect;
    DWORD pid = 0;
    int length;

    if (q84_taskman == NULL) {
        return;
    }
    GetWindowRect(q84_taskman, &rect);
    GetWindowThreadProcessId(q84_taskman, &pid);
    probe_start("tmw");
    probe_rect("rc", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(q84_taskman, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q84_taskman, GWL_EXSTYLE));
    probe_u32("vis", (DWORD) (IsWindowVisible(q84_taskman) != 0));
    probe_u32("icon", (DWORD) (IsIconic(q84_taskman) != 0));
    probe_end();
    probe_zero(q84_text, sizeof(q84_text));
    length = GetWindowTextA(q84_taskman, q84_text, sizeof(q84_text));
    probe_start("tmt");
    probe_s32("n", (long) length);
    probe_str("t", q84_text);
    q84_who("own", GetWindow(q84_taskman, GW_OWNER));
    probe_u32("fg", (DWORD) (GetForegroundWindow() == q84_taskman));
    probe_end();
    probe_shot("SW03", pid);
}

/* WM_CLOSE, then the process waited for, pumping: its window may send to these. */
static void q84_taskman_close(HWND taskman, const char *tag)
{
    DWORD pid = 0;
    HANDLE process;
    DWORD start = GetTickCount();
    DWORD gone = 0;

    GetWindowThreadProcessId(taskman, &pid);
    process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    PostMessageA(taskman, WM_CLOSE, 0, 0);
    while (GetTickCount() - start < Q84_TASKMAN_GONE_MS) {
        q84_pump(20);
        if (process != NULL) {
            if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
                gone = 1;
                break;
            }
        } else if (!IsWindow(taskman)) {
            q84_pump(300);
            gone = 1;
            break;
        }
    }
    if (process != NULL) {
        CloseHandle(process);
    }
    probe_start("tmclose");
    probe_str("s", tag);
    probe_u32("proc", (DWORD) (process != NULL));
    probe_u32("gone", gone);
    probe_u32("win", (DWORD) (IsWindow(taskman) != 0));
    probe_end();
}

/* The mailbox's checkpoint: what the driver saw, the state, the next step set up. */
static void q84_on_sync(DWORD step)
{
    static const char *const phases[] = {"alttab", "altshtab", "tabesc", "altesc1",
                                         "altesc2", "altesc3", "ctrlesc", "tmclose"};
    HWND last;

    q84_tracing = 0;
    probe_phase("idle");
    q84_obs_lines();
    if (step != Q84_S_START) {
        q84_state_line(phases[step - 1]);
    }
    /* Should a lone Alt have opened a's system menu, the next step starts without it. */
    if (GetActiveWindow() != NULL) {
        SendMessageA(GetActiveWindow(), WM_CANCELMODE, 0, 0);
    }
    switch (step) {
        case Q84_S_START:
            q84_restack(q84_a, q84_w, q84_b, q84_c);
            q84_state_line("pre");
            break;
        case Q84_S_ALTTAB:
            q84_restack(q84_a, q84_w, q84_b, NULL);
            SetWindowPos(q84_c, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            q84_pump(Q84_SETTLE_MS);
            last = q84_stack_line(NULL);
            q84_c_last = last == q84_c;
            probe_start("clast");
            probe_u32("r", (DWORD) q84_c_last);
            probe_end();
            q84_state_line("pre");
            break;
        case Q84_S_ALTSHTAB:
        case Q84_S_TABESC:
            q84_restack(q84_a, q84_b, q84_c, q84_w);
            q84_state_line("pre");
            break;
        case Q84_S_ALTESC3:
            q84_restack(q84_a, q84_b, q84_c, q84_w);
            q84_state_line("pre");
            break;
        case Q84_S_CTRLESC:
            q84_taskman = FindWindowA(Q84_TASKMAN_CLASS, NULL);
            if (q84_taskman != NULL) {
                q84_name(q84_taskman, 'K');
                q84_taskman_lines();
            }
            break;
        default:
            break;
    }
    if (step == Q84_S_CTRLESC) {
        probe_phase("tmclose");
        q84_tracing = 1;
        if (q84_taskman != NULL) {
            q84_taskman_close(q84_taskman, "ctrlesc");
        }
        q84_pump(Q84_SETTLE_MS);
        q84_tracing = 0;
        probe_phase("idle");
        q84_state_line("tmclose");
    } else {
        probe_phase(phases[step]);
        q84_tracing = 1;
    }
    SetEvent(q84_ack);
}

/* ---- procedures ----------------------------------------------------------------- */

static LRESULT CALLBACK q84_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q84_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_ACTIVATEAPP) {
            probe_start("aa");
            probe_str("l", q84_thread_name((DWORD) lparam));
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

static LRESULT CALLBACK q84_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q84_SYNC) {
        q84_on_sync((DWORD) wparam);
        return 0;
    }
    if (message == Q84_KID_R) {
        q84_kid_receiver = (HWND) lparam;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The child's receiver: every registered message, and the grandchild's window. */
static LRESULT CALLBACK q84_receiver_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    if (message == Q84_EXITER) {
        q84_exiter_window = (HWND) lparam;
    } else if (message >= 0xC000 && message <= 0xFFFF) {
        if (q84_arrival_count < Q84_ARRIVALS) {
            Q84Arrival *arrival = &q84_arrivals[q84_arrival_count];

            arrival->kind = kind;
            arrival->message = message;
            arrival->code = wparam;
            arrival->lparam = lparam;
            arrival->has_rect = 0;
            /* HSHELL_GETMINRECT: a flat pointer to a window's handle and a 16-bit RECT. */
            if (message == q84_msg_shellhook && (wparam & 0x7FFF) == Q84_HSHELL_GETMINRECT &&
                lparam != 0 && !IsBadReadPtr((const void *) lparam, 12)) {
                const WORD *words = (const WORD *) lparam;

                arrival->has_rect = 1;
                arrival->rect_window = words[0];
                arrival->rect[0] = (short) words[2];
                arrival->rect[1] = (short) words[3];
                arrival->rect[2] = (short) words[4];
                arrival->rect[3] = (short) words[5];
            }
            q84_arrival_count++;
        } else {
            q84_arrival_lost++;
        }
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q84_register(const char *name, WNDPROC proc, int with_icon)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q84_instance;
    wc.hIcon = with_icon ? LoadIconA(NULL, IDI_APPLICATION) : NULL;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q84_window(const char *kind, const char *title, DWORD ex_style, DWORD style, long x,
                       long y, long width, long height)
{
    return CreateWindowExA(ex_style, kind, title, style, x, y, width, height, NULL, NULL,
                           q84_instance, NULL);
}

static void q84_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    q84_smto = (Q84Smto) GetProcAddress(user, "SendMessageTimeoutA");
    q84_format_name = (Q84FormatName) GetProcAddress(user, "GetClipboardFormatNameA");
    q84_shell_hook = shell != NULL ? (Q84ShellHook) GetProcAddress(shell, (LPCSTR) 181) : NULL;
}

/* ---- the child: the shell's roles ---------------------------------------------------- */

static void q84_hook_name(HWND window, const char *label)
{
    if (window != NULL && q84_hook_count < Q84_HOOK_NAMES) {
        q84_hook_handles[q84_hook_count] = window;
        q84_hook_labels[q84_hook_count] = label;
        q84_hook_count++;
    }
    /* By letter too, for the "st", "z", "tmk" and "exiter" lines. */
    q84_name(window, label[0]);
}

/* A handle Windows 95 gave as 16 bits: one of the child's windows, the newest first. */
static const char *q84_hook_label(DWORD value)
{
    DWORD index;

    if (value == 0) {
        return "0";
    }
    if (HIWORD(value) != 0) {
        return "hi";
    }
    for (index = q84_hook_count; index > 0; index--) {
        if ((DWORD) q84_hook_handles[index - 1] == value) {
            return q84_hook_labels[index - 1];
        }
    }
    if (q84_exiter_window != NULL && (DWORD) q84_exiter_window == value) {
        return "e";
    }
    q84_class((HWND) value, q84_text, sizeof(q84_text));
    if (lstrcmpA(q84_text, "Progman") == 0) {
        return "pm";
    }
    if (lstrcmpA(q84_text, Q84_TASKMAN_CLASS) == 0) {
        return "tm";
    }
    return IsWindow((HWND) value) ? "other" : "gone";
}

static void q84_message_label(const char *key, UINT message)
{
    if (message == q84_msg_shellhook) {
        probe_str(key, "sh");
    } else if (message == q84_msg_created) {
        probe_str(key, "owc");
    } else if (message == q84_msg_destroyed) {
        probe_str(key, "owd");
    } else if (message == q84_msg_activate) {
        probe_str(key, "asw");
    } else if (q84_format_name != NULL && q84_format_name(message, q84_text, 25) > 0) {
        probe_str(key, q84_text);
    } else {
        probe_hex(key, message);
    }
}

static void q84_arrivals_print(const char *step)
{
    DWORD index;
    RECT rect;

    q84_pump(Q84_HOOK_PUMP_MS);
    for (index = 0; index < q84_arrival_count; index++) {
        const Q84Arrival *arrival = &q84_arrivals[index];
        char kind[2];

        kind[0] = arrival->kind;
        kind[1] = '\0';
        probe_start("hka");
        probe_str("s", step);
        probe_str("k", kind);
        q84_message_label("m", arrival->message);
        probe_hex("c", (DWORD) arrival->code);
        if (arrival->has_rect) {
            probe_str("l", "rect");
        } else {
            probe_str("l", q84_hook_label((DWORD) arrival->lparam));
        }
        probe_end();
        if (arrival->has_rect) {
            rect.left = arrival->rect[0];
            rect.top = arrival->rect[1];
            rect.right = arrival->rect[2];
            rect.bottom = arrival->rect[3];
            probe_start("hkr");
            probe_str("s", step);
            probe_str("w", q84_hook_label(arrival->rect_window));
            probe_rect("rc", &rect);
            probe_end();
        }
    }
    probe_start("hkn");
    probe_str("s", step);
    probe_u32("n", q84_arrival_count);
    probe_u32("lost", q84_arrival_lost);
    probe_end();
    q84_arrival_count = 0;
    q84_arrival_lost = 0;
}

static void q84_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    SetLastError(0x8484);
    answer = q84_shell_hook(window, type);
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
    q84_error_field(error);
    probe_end();
}

static void q84_kid_front(void)
{
    SetForegroundWindow(q84_front);
    q84_pump(Q84_SETTLE_MS);
}

/* Windows made, shown, activated and destroyed while r is registered. */
static void q84_events(const char *tag, int full)
{
    static char steps[10][16];
    HWND x;
    DWORD used = 0;

    lstrcpyA(steps[0], tag);
    lstrcatA(steps[0], "make");
    x = q84_window(Q84_CLASS, "Q84 x", 0, WS_OVERLAPPEDWINDOW, 60, 260, 200, 120);
    q84_hook_name(x, "x");
    q84_arrivals_print(steps[used++]);
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "show");
    ShowWindow(x, SW_SHOW);
    q84_arrivals_print(steps[used++]);
    if (full) {
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "title");
        SetWindowTextA(x, "Q84 x2");
        q84_arrivals_print(steps[used++]);
    }
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "actf");
    SetForegroundWindow(q84_front);
    q84_arrivals_print(steps[used++]);
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "actx");
    SetForegroundWindow(x);
    q84_arrivals_print(steps[used++]);
    if (full) {
        RECT rect;

        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "min");
        ShowWindow(x, SW_MINIMIZE);
        q84_arrivals_print(steps[used++]);
        GetWindowRect(x, &rect);
        probe_start("xmin");
        probe_rect("rc", &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(x) != 0));
        probe_u32("icon", (DWORD) (IsIconic(x) != 0));
        probe_end();
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "rest");
        ShowWindow(x, SW_RESTORE);
        q84_arrivals_print(steps[used++]);
    }
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "kill");
    DestroyWindow(x);
    q84_arrivals_print(steps[used++]);
    q84_kid_front();
}

/* The Task Manager waited for after Ctrl+Esc from f, and closed if it came. */
static void q84_kid_ctrlesc(const char *tag, DWORD wait_ms)
{
    HWND taskman = NULL;
    DWORD start;
    DWORD found_at = 0;

    q84_kid_front();
    probe_phase(tag);
    q84_tracing = 1;
    probe_in_chord(VK_CONTROL, VK_ESCAPE);
    start = GetTickCount();
    while (GetTickCount() - start < wait_ms) {
        q84_pump(Q84_SAMPLE_MS);
        taskman = FindWindowA(Q84_TASKMAN_CLASS, NULL);
        if (taskman != NULL) {
            found_at = GetTickCount() - start;
            q84_pump(600);
            break;
        }
    }
    q84_tracing = 0;
    probe_phase("idle");
    probe_start("tmk");
    probe_str("s", tag);
    probe_u32("found", (DWORD) (taskman != NULL));
    probe_u32("half", (found_at + 250) / 500);
    q84_who("fg", GetForegroundWindow());
    probe_end();
    q84_arrivals_print(tag);
    if (taskman != NULL) {
        q84_taskman_close(taskman, tag);
        q84_arrivals_print("tmgone");
    }
    q84_kid_front();
}

/* A grandchild that ends with its window up and active. */
static void q84_kid_exiter(void)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    DWORD start;
    DWORD code = 0;

    lstrcpyA(arguments, Q84_KID " 2");
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("exiter");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    start = GetTickCount();
    while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0 &&
           GetTickCount() - start < 5000) {
        q84_pump(0);
    }
    if (WaitForSingleObject(process.hProcess, 0) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 2000);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q84_pump(300);
    probe_start("exiter");
    probe_hex("code", code);
    probe_u32("win", (DWORD) (q84_exiter_window != NULL));
    q84_who("fg", GetForegroundWindow());
    q84_who("act", GetActiveWindow());
    probe_end();
    q84_arrivals_print("exit");
}

static int q84_kid_late(const char *what)
{
    if (GetTickCount() - q84_started < Q84_KID_LATE_MS) {
        return 0;
    }
    q84_late_line(what);
    return 1;
}

static void q84_kid_hook(void)
{
    HWND box;

    probe_begin(Q84_HOOK_ID);
    probe_in_init(Q84_HOOK_ID);
    q84_bind();
    q84_register(Q84_CLASS, q84_proc, 1);
    q84_register(Q84_RECV_CLASS, q84_receiver_proc, 0);
    q84_msg_shellhook = RegisterWindowMessageA("SHELLHOOK");
    q84_msg_created = RegisterWindowMessageA("OTHERWINDOWCREATED");
    q84_msg_destroyed = RegisterWindowMessageA("OTHERWINDOWDESTROYED");
    q84_msg_activate = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    q84_front = q84_window(Q84_CLASS, "Q84 f", 0, WS_OVERLAPPEDWINDOW, 380, 240, 220, 140);
    q84_receiver = q84_window(Q84_RECV_CLASS, "Q84 r", 0, WS_OVERLAPPEDWINDOW, 20, 20, 120, 80);
    q84_hook_name(q84_receiver, "r");
    q84_hook_name(q84_front, "f");
    box = FindWindowA(Q84_BOX_CLASS, NULL);
    if (box != NULL) {
        PostMessageA(box, Q84_KID_R, 0, (LPARAM) q84_receiver);
    }
    ShowWindow(q84_front, SW_SHOWNORMAL);
    q84_kid_front();
    probe_phase("hook");
    probe_start("hkmsg");
    probe_u32("reg", (DWORD) (q84_msg_shellhook >= 0xC000));
    probe_u32("four", (DWORD) (q84_msg_created >= 0xC000 && q84_msg_destroyed >= 0xC000 &&
                               q84_msg_activate >= 0xC000));
    probe_u32("box", (DWORD) (box != NULL));
    probe_u32("fn", (DWORD) (q84_shell_hook != NULL));
    probe_end();
    if (q84_shell_hook == NULL || q84_front == NULL || q84_receiver == NULL) {
        /* Never ending with the active window: see the header. */
        if (q84_front != NULL) {
            DestroyWindow(q84_front);
        }
        if (q84_receiver != NULL) {
            DestroyWindow(q84_receiver);
        }
        q84_pump(Q84_SETTLE_MS);
        probe_exit(0);
    }
    q84_metrics_known = q84_metrics_get(&q84_metrics_saved);
    q84_metrics_line("kid");

    /* Type 2: the shell window, which Program Manager is. */
    q84_register_line("r", q84_receiver, 4);
    q84_register_line("r", q84_receiver, 2);
    q84_registered = 2;
    q84_arrivals_print("t2");
    q84_events("t2", 0);
    if (!q84_kid_late("exit")) {
        q84_kid_exiter();
        q84_kid_front();
        q84_arrivals_print("refront");
    }
    q84_register_line("r", q84_receiver, 0);
    q84_registered = 0;
    q84_arrivals_print("t2off");

    /* Type 3: the task list, which Explorer's tray is. */
    q84_register_line("r", q84_receiver, 3);
    q84_registered = 3;
    q84_register_line("r", q84_receiver, 4);
    q84_register_line("r", q84_receiver, 5);
    q84_arrivals_print("t3");
    if (!q84_kid_late("ce3")) {
        q84_kid_ctrlesc("ce3", Q84_TASKMAN_MS);
    }
    if (!q84_kid_late("t3ev")) {
        q84_events("t3", 0);
    }

    /* Explorer's metrics: USER tells the shell hooks only with ARW_HIDE. */
    if (q84_metrics_known && !q84_kid_late("hide")) {
        q84_metrics_set("hide", q84_metrics_saved.iArrange | Q84_ARW_HIDE);
        q84_hidden_set = 1;
        q84_metrics_line("hide");
        q84_kid_ctrlesc("ce3h", Q84_NO_TASKMAN_MS);
        if (!q84_kid_late("t3hev")) {
            q84_events("t3h", 1);
        }
    }
    q84_register_line("r", q84_receiver, 0);
    q84_registered = 0;
    q84_arrivals_print("t3off");
    if (q84_hidden_set && !q84_kid_late("ce0h")) {
        q84_kid_ctrlesc("ce0h", Q84_NO_TASKMAN_MS);
    }
    if (q84_hidden_set) {
        q84_metrics_set("back", q84_metrics_saved.iArrange);
        q84_hidden_set = 0;
        q84_metrics_line("back");
    }
    if (!q84_kid_late("ce0")) {
        q84_kid_ctrlesc("ce0", Q84_TASKMAN_MS);
    }
    DestroyWindow(q84_front);
    DestroyWindow(q84_receiver);
    q84_pump(Q84_SETTLE_MS);
    probe_exit(0);
}

/* The grandchild: its window active when the process ends, as the header says why. */
static void q84_kid_exit(void)
{
    HWND window;
    HWND receiver;
    DWORD start;
    MSG message;

    q84_register(Q84_EXIT_CLASS, DefWindowProcA, 0);
    window = q84_window(Q84_EXIT_CLASS, "Q84 e", 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 200, 180,
                        110);
    if (window == NULL) {
        ExitProcess(Q84_CODE | 0xE2);
    }
    SetForegroundWindow(window);
    receiver = FindWindowA(Q84_RECV_CLASS, NULL);
    if (receiver != NULL) {
        PostMessageA(receiver, Q84_EXITER, 0, (LPARAM) window);
    }
    for (start = GetTickCount(); GetTickCount() - start < Q84_EXITER_MS;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    ExitProcess(Q84_CODE | (GetForegroundWindow() == window ? 0x02 : 0x03));
}

/* ---- the first thread ---------------------------------------------------------------- */

/* Runs the hook child, a active and untraced meanwhile; it is killed past its time. */
static void q84_hook_child(void)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    DWORD code = 0;
    int killed = 0;

    q84_kid_receiver = NULL;
    lstrcpyA(arguments, Q84_KID " 1");
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("kid");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0) {
        q84_pump(0);
        if (GetTickCount() - q84_started >= Q84_KID_LIMIT_MS) {
            /* Never killed while it owns the active window. */
            SetForegroundWindow(q84_a);
            q84_pump(100);
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q84_pump(Q84_SETTLE_MS);
    probe_start("kid");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

/* A Task Manager still up is closed, and the minimized metrics are as found. */
static void q84_tidy(void)
{
    MINIMIZEDMETRICS metrics;
    HWND taskman = FindWindowA(Q84_TASKMAN_CLASS, NULL);

    if (taskman != NULL) {
        q84_taskman_close(taskman, "tidy");
    }
    if (q84_metrics_known && q84_metrics_get(&metrics) &&
        metrics.iArrange != q84_metrics_saved.iArrange) {
        q84_metrics_set("tidy", q84_metrics_saved.iArrange);
    }
    q84_metrics_line("end");
}

/* What a killed child may have left registered, and Program Manager's role given back. */
static void q84_tidy_shell(void)
{
    HWND manager = FindWindowA("Progman", NULL);

    if (q84_shell_hook == NULL) {
        return;
    }
    /* r's type 2 or 3 (a killed child's) dropped, one role a call. */
    if (q84_kid_receiver != NULL && !IsWindow(q84_kid_receiver)) {
        q84_register_line("deadr", q84_kid_receiver, 0);
        q84_register_line("deadr", q84_kid_receiver, 0);
    }
    if (manager != NULL) {
        q84_register_line("pm", manager, 0);
        q84_register_line("pm", manager, 2);
    } else {
        probe_start("hkreg");
        probe_str("f", "pm");
        probe_str("r", "absent");
        probe_end();
    }
}

/* The common start of both entries. */
static void q84_begin(void)
{
    SetEnvironmentVariableA(Q84_DEPTH, "1");
    q84_started = GetTickCount();
    q84_main_tid = GetCurrentThreadId();
    probe_begin(q84_id);
    probe_in_init(q84_id);
    probe_env("start");
    q84_bind();
    probe_start("bind");
    probe_u32("smto", (DWORD) (q84_smto != NULL));
    probe_u32("fmt", (DWORD) (q84_format_name != NULL));
    probe_u32("hook", (DWORD) (q84_shell_hook != NULL));
    probe_end();
    q84_key_save();
    q84_metrics_known = q84_metrics_get(&q84_metrics_saved);
    q84_metrics_line("start");
    q84_register(Q84_CLASS, q84_proc, 1);
    q84_register(Q84_BARE_CLASS, q84_proc, 0);
    q84_register(Q84_BOX_CLASS, q84_box_proc, 0);
    q84_box = q84_window(Q84_BOX_CLASS, "Q84 box", 0, WS_POPUP, 0, 0, 10, 10);
}

static void q84_end(void)
{
    q84_tidy();
    if (q84_hook_mode) {
        q84_tidy_shell();
    }
    q84_key_restore();
    probe_env("end");
    if (q84_a != NULL) {
        DestroyWindow(q84_a);
    }
    DestroyWindow(q84_box);
    q84_pump(Q84_SETTLE_MS);
    probe_finish();
}

/* Q84HOOK: the child under its timer, a active and untraced meanwhile. */
static void q84_hook_entry(void)
{
    q84_a = q84_window(Q84_CLASS, "Q84 a", 0, WS_OVERLAPPEDWINDOW, 40, 60, 220, 140);
    q84_name(q84_a, 'a');
    ShowWindow(q84_a, SW_SHOWNORMAL);
    SetForegroundWindow(q84_a);
    probe_in_park();
    q84_pump(Q84_SETTLE_MS);
    q84_hook_child();
    q84_end();
}

/* Q84SWCH: the keys, from the driver thread. */
static void q84_keys_entry(void)
{
    HANDLE driver;
    DWORD start;

    q84_ack = CreateEventA(NULL, FALSE, FALSE, NULL);
    q84_switch_before = FindWindowA(Q84_SWITCH_CLASS, NULL);
    probe_start("swpre");
    probe_u32("found", (DWORD) (q84_switch_before != NULL));
    probe_u32("vis", (DWORD) (q84_switch_before != NULL && IsWindowVisible(q84_switch_before)));
    probe_end();

    q84_c = q84_window(Q84_BARE_CLASS, "Q84 c", 0, WS_OVERLAPPEDWINDOW, 160, 180, 220, 140);
    q84_b = q84_window(Q84_CLASS, "Q84 b", 0, WS_OVERLAPPEDWINDOW, 100, 120, 220, 140);
    q84_w = q84_window(Q84_CLASS, "Q84 w", WS_EX_TOOLWINDOW, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                       360, 60, 180, 90);
    q84_a = q84_window(Q84_CLASS, "Q84 a", 0, WS_OVERLAPPEDWINDOW, 40, 60, 220, 140);
    q84_name(q84_a, 'a');
    q84_name(q84_b, 'b');
    q84_name(q84_c, 'c');
    q84_name(q84_w, 'w');
    if (q84_switch_before != NULL) {
        q84_name(q84_switch_before, 'W');
    }
    ShowWindow(q84_c, SW_SHOWNOACTIVATE);
    ShowWindow(q84_b, SW_SHOWNOACTIVATE);
    ShowWindow(q84_w, SW_SHOWNOACTIVATE);
    ShowWindow(q84_a, SW_SHOWNORMAL);
    SetForegroundWindow(q84_a);
    probe_in_park();
    q84_pump(Q84_SETTLE_MS);

    driver = q84_ack != NULL ? CreateThread(NULL, 0, q84_driver, NULL, 0, &q84_driver_tid) : NULL;
    probe_start("driver");
    probe_u32("r", (DWORD) (driver != NULL));
    probe_end();
    start = GetTickCount();
    while (driver != NULL && WaitForSingleObject(driver, 0) != WAIT_OBJECT_0) {
        q84_pump(20);
        if (GetTickCount() - start >= Q84_DRIVER_LIMIT_MS) {
            /* The driver posts nothing more; any key it still held goes up. */
            q84_driver_stop = 1;
            probe_in_key_up(VK_MENU);
            probe_in_key_up(VK_CONTROL);
            q84_tracing = 0;
            probe_phase("idle");
            q84_late_line("driver");
            break;
        }
    }
    q84_tracing = 0;
    probe_phase("idle");
    q84_obs_lines();
    if (driver != NULL) {
        CloseHandle(driver);
    }
    probe_start("drv");
    probe_u32("stuck", (DWORD) q84_driver_stuck);
    probe_end();
    DestroyWindow(q84_w);
    DestroyWindow(q84_c);
    DestroyWindow(q84_b);
    SetForegroundWindow(q84_a);
    q84_pump(Q84_SETTLE_MS);
    q84_end();
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    q84_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q84_KID)) {
        q84_started = GetTickCount();
        q84_main_tid = GetCurrentThreadId();
        if (probe_argument_hex(Q84_KID) == Q84_KID_EXIT) {
            q84_kid_exit();
        }
        q84_kid_hook();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q84_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q84_CODE | 0xEE);
    }
    if (probe_has_argument(Q84_HOOK)) {
        q84_id = Q84_HOOK_ID;
        q84_hook_mode = 1;
        q84_begin();
        q84_hook_entry();
    }
    q84_begin();
    q84_keys_entry();
}
