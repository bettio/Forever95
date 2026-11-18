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
 * The shell calls Windows 95's own TASKMAN and REGEDIT make, in the forms they
 * make them. Two entries share this program, each with its own trace and every
 * phase announced on a "phase" line:
 *
 *   Q80SHL  (no mode word): nothing here opens a box or a modal loop.
 *     - ord: GetProcAddress by ordinal on SHELL32, COMDLG32 and COMCTL32, as
 *       offsets from each DLL's base (Q62SVC's form), and SHELL32 by the
 *       names of its six NONAME functions TASKMAN and REGEDIT import;
 *     - state: SYSTEM.INI's [Boot] Shell, TASKMAN's and REGEDIT's keys,
 *       RunMRU, the shell's windows by class, the visible top-level windows;
 *     - smto: SendMessageTimeoutA as TASKMAN asks a task for its icon, on
 *       windows of this thread with and without icons, another thread's, a
 *       thread asleep under the hung limit and past it with each flag, a
 *       dead window, and (in a child) no result pointer;
 *     - close: CloseWindow on a normal, minimized, hidden, disabled, child,
 *       other thread's, no-minimize-box and dead window;
 *     - arrange: CascadeWindows, TileWindows both ways and SHELL32's
 *       ArrangeWindows in TASKMAN's form, on a list of this probe's own
 *       windows, then on a parent of its own with no list. Never on the
 *       desktop's windows: Program Manager would move and save its place. Any
 *       other program's icon that moved anyway is put back where it was;
 *     - hook: RegisterShellHook's types 1 and 0, TASKMAN's, then what a
 *       window registered with type 1 is told while windows of each kind
 *       come and go. Types 2 and 3 would make the window the session's own
 *       Program Manager or Task Manager, so they are not asked;
 *     - path: PathSetDlgItemPath on a static of each width, in a dialog in
 *       "MS Shell Dlg" 8 and in a plain window;
 *     - shfree: SHFree on a block of the shell's allocator and on NULL;
 *     - rgcalls: FormatMessageA in REGEDIT's form and from the system,
 *       GetComputerNameA, DrawAnimatedRects and PrintDlgA's default printer.
 *   Q80RISK (/risky), after every other entry: RunFileDlg in TASKMAN's form,
 *     with no title and with no owner; ArrangeIconicWindows on the desktop,
 *     only when nothing but this probe's windows is iconic; PrintDlgA's
 *     default with its warning allowed; and last of all ExitWindowsDialog.
 *     Each dialog is read, shot and cancelled by a timer that its own modal
 *     loop dispatches and that posts it WM_COMMAND IDCANCEL, never a key; a
 *     guard thread posts the same to any dialog of this process still up past
 *     its deadline. Shut Down's default button is Yes, and any answer but
 *     IDCANCEL ends the Windows session.
 *
 * Every name this project's kernel may lack is taken with GetProcAddress, the
 * NONAME ones by ordinal, so the program starts there too and says what it
 * missed. A child (this program with /q80kid N) answers through its exit code
 * and never writes a line. Only the first thread writes lines; the others
 * leave what they saw in variables it reads.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

#include <commdlg.h>

#define Q80_ID "Q80SHL"
#define Q80_RISK_ID "Q80RISK"
#define Q80_RISKY "/risky"
#define Q80_KID "/q80kid"
#define Q80_KID_WINDOW 1
#define Q80_KID_NULLRES 2
#define Q80_CODE 0x80000000UL
#define Q80_SENTINEL 0x8080
#define Q80_KEPT 0xC0DEC0DEUL
#define Q80_TEXT 64
#define Q80_DATA 512
#define Q80_ARRIVALS 32
#define Q80_ARRANGED 6
#define Q80_HOOK_NAMES 12
#define Q80_KIDS 4
#define Q80_BOXES 8

/* SendMessageTimeoutA as TASKMAN calls it, and the napping thread's clock. */
#define Q80_SMTO_MS 1000
#define Q80_NAP_MS 9500
#define Q80_HUNG_AT 6000
#define Q80_HUNG_LATEST 7500

#define Q80_HOOK_PUMP_MS 150
#define Q80_KID_WAIT_MS 6000
#define Q80_TICK_MS 400
#define Q80_TICKS_MAX 15
#define Q80_GUARD_MS 8000
#define Q80_TIMER 0x80

#define Q80_PLAIN "W95T_Q80W"
#define Q80_ICONIC "W95T_Q80I"
#define Q80_DRAGGED "W95T_Q80Q"
#define Q80_TRACED "W95T_Q80T"
#define Q80_THREADED "W95T_Q80O"
#define Q80_HOOKED "W95T_Q80H"

#define Q80_NAP (WM_USER + 0x80)
#define Q80_BYE (WM_USER + 0x81)

/* Past this, a phase is skipped with a "late" line: TSTRUN kills an entry at 60 s. */
#define Q80_LATE_MS 34000
#define Q80_LAST_LATE_MS 40000

#define Q80_PATH_ID 100
#define Q80_FAKE "FakeDesktopWClass"

/* Arrangement calls, by what Q80Arrange holds. */
#define Q80_CASCADE 0
#define Q80_TILE 1
#define Q80_WINDOWS 2

typedef LRESULT(WINAPI *Q80Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT flags, UINT timeout, LPDWORD result);
typedef BOOL(WINAPI *Q80Close)(HWND window);
typedef WORD(WINAPI *Q80Arrange)(HWND parent, UINT how, const RECT *rect, UINT count,
                                 const HWND *list);
typedef WORD(WINAPI *Q80ArrangeShell)(HWND parent, DWORD flags, const RECT *rect, UINT count,
                                      const HWND *list);
typedef UINT(WINAPI *Q80Iconic)(HWND parent);
typedef BOOL(WINAPI *Q80Animate)(HWND window, int how, const RECT *from, const RECT *to);
typedef BOOL(WINAPI *Q80ShellHook)(HWND window, DWORD type);
typedef void(WINAPI *Q80SetPath)(HWND dialog, int id, LPCSTR path);
typedef DWORD(WINAPI *Q80ExitDialog)(HWND owner);
typedef DWORD(WINAPI *Q80RunDialog)(HWND owner, HICON icon, LPCSTR directory, LPCSTR title,
                                    LPCSTR description, UINT flags);
typedef void(WINAPI *Q80Free)(void *block);
typedef LONG(WINAPI *Q80GetMalloc)(void **allocator);
typedef DWORD(WINAPI *Q80Format)(DWORD flags, LPCVOID source, DWORD id, DWORD language,
                                 LPSTR buffer, DWORD size, char **arguments);
typedef BOOL(WINAPI *Q80Computer)(LPSTR buffer, LPDWORD size);
typedef BOOL(WINAPI *Q80Print)(PRINTDLGA *print);
typedef DWORD(WINAPI *Q80DialogError)(void);

/* The shell's IMalloc, as its vtable is laid out. */
typedef struct Q80MallocVtbl
{
    LONG(WINAPI *QueryInterface)(void *self, const void *iid, void **out);
    ULONG(WINAPI *AddRef)(void *self);
    ULONG(WINAPI *Release)(void *self);
    void *(WINAPI *Alloc)(void *self, ULONG size);
    void *(WINAPI *Realloc)(void *self, void *block, ULONG size);
    void(WINAPI *Free)(void *self, void *block);
    ULONG(WINAPI *GetSize)(void *self, void *block);
    int(WINAPI *DidAlloc)(void *self, void *block);
    void(WINAPI *HeapMinimize)(void *self);
} Q80MallocVtbl;

typedef struct Q80Malloc
{
    const Q80MallocVtbl *vtbl;
} Q80Malloc;

typedef struct Q80Ordinals
{
    const char *file;
    const char *tag;
    WORD ordinals[17];
    const char *names[8];
} Q80Ordinals;

typedef struct Q80Thread
{
    HANDLE ready;
    HANDLE thread;
    HWND window;
    const char *title;
    long x;
} Q80Thread;

typedef struct Q80Arrival
{
    char kind;
    UINT message;
    WPARAM code;
    LPARAM lparam;
    HWND to;
} Q80Arrival;

typedef struct Q80Place
{
    const char *name;
    DWORD style;
    long x;
    long y;
    UINT show;
} Q80Place;

typedef struct Q80Path
{
    const char *tag;
    const char *path;
} Q80Path;

typedef struct Q80Formatted
{
    const char *tag;
    const char *text;
    DWORD arguments[2];
} Q80Formatted;

/*
 * Ordinal 1, the six NONAME functions, two named ones (209 SHBrowseForFolderA
 * and 243 ShellAboutA), 252, the empty slots 253 and 1216, the last (1217),
 * one past it and 0xFFFF, as Windows 95's DLLs number them (SHELL32's table
 * starts at 2, COMCTL32's too; COMCTL32's 66 is an empty slot). 0 ends a list.
 */
static const Q80Ordinals q80_ordinals[3] = {
    {"SHELL32.DLL",
     "sh",
     {1, 2, 48, 60, 61, 181, 184, 195, 209, 243, 252, 253, 1216, 1217, 1218, 0xFFFF, 0},
     {"PathSetDlgItemPath", "ExitWindowsDialog", "RunFileDlg", "RegisterShellHook",
      "ArrangeWindows", "SHFree", "ShellAboutA", "SHBrowseForFolderA"}},
    {"COMDLG32.DLL",
     "cd",
     {1, 16, 20, 21, 0xFFFF, 0},
     {"ChooseColorA", "PrintDlgA", NULL, NULL, NULL, NULL, NULL, NULL}},
    {"COMCTL32.DLL",
     "cc",
     {2, 17, 66, 403, 404, 0},
     {"MenuHelp", "InitCommonControls", NULL, NULL, NULL, NULL, NULL, NULL}},
};

static const Q80Place q80_places[Q80_ARRANGED] = {
    {"a1", WS_OVERLAPPEDWINDOW, 20, 40, SW_SHOWNOACTIVATE},
    {"a2", WS_OVERLAPPEDWINDOW, 60, 80, SW_SHOWNOACTIVATE},
    {"am", WS_OVERLAPPEDWINDOW, 100, 120, SW_SHOWMAXIMIZED},
    {"an", WS_OVERLAPPEDWINDOW, 140, 160, SW_SHOWMINNOACTIVE},
    {"af", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 180, 200, SW_SHOWNOACTIVATE},
    {"ah", WS_OVERLAPPEDWINDOW, 220, 240, SW_HIDE},
};

/* A parent's own children: two plain, one minimized, one hidden. */
static const Q80Place q80_kid_places[Q80_KIDS] = {
    {"k1", 0, 10, 10, SW_SHOWNOACTIVATE},
    {"k2", 0, 40, 40, SW_SHOWNOACTIVATE},
    {"k3", 0, 70, 70, SW_SHOWMINNOACTIVE},
    {"k4", 0, 100, 100, SW_HIDE},
};

/* At most 96 characters each, so every one fits four 24-character fields. */
static const Q80Path q80_paths[] = {
    {"rg", "C:\\My Documents\\Saved Registry Settings.reg"},
    {"deep", "C:\\W95T\\TMP\\ONE\\TWO\\THREE\\FOUR\\FIVE\\SIX\\FILE.TXT"},
    {"long", "C:\\Program Files\\A Rather Long Folder Name\\Another Long Folder\\A Long Name.txt"},
    {"unc", "\\\\SERVER\\SHARE\\FOLDER\\FILE.TXT"},
    {"root", "C:\\"},
    {"bare", "FILE.TXT"},
    {"empty", ""},
};

static const long q80_widths[] = {0, 24, 48, 80, 120, 160, 240, 400};

/* REGEDIT's FormatMessageA: an argument list behind a pointer to it. */
static const Q80Formatted q80_formats[] = {
    {"hex", "A%1!08x!B", {0x1234, 0}},
    {"pct", "100%% sure", {0, 0}},
    {"nl", "x%ny", {0, 0}},
    {"zero", "abc%0def", {0, 0}},
    {"str", "<%1>", {0, 0}},
    {"two", "%2-%1", {0, 0}},
};

static const DWORD q80_system_codes[] = {2, 5, 87, 1400};
static const char *const q80_system_tags[] = {"e2", "e5", "e87", "e1400"};

static const char *q80_id = Q80_ID;
static int q80_risky_mode;
static HINSTANCE q80_instance;
static HMODULE q80_user;
static HMODULE q80_kernel;
static HMODULE q80_shell;
static HMODULE q80_comdlg;

static Q80Smto q80_smto;
static Q80Close q80_close;
static Q80Arrange q80_tile;
static Q80Arrange q80_cascade;
static Q80ArrangeShell q80_arrange_shell;
static Q80Iconic q80_iconic;
static Q80Animate q80_animate;
static Q80ShellHook q80_shell_hook;
static Q80SetPath q80_set_path;
static Q80ExitDialog q80_exit_dialog;
static Q80RunDialog q80_run_dialog;
static Q80Free q80_shell_free;
static Q80GetMalloc q80_get_malloc;
static Q80Format q80_format;
static Q80Computer q80_computer;
static Q80Print q80_print;
static Q80DialogError q80_dialog_error;

static DWORD q80_started;
static const char *q80_phase_name;
static DWORD q80_phase_start;
static char q80_text[Q80_TEXT];
static char q80_name[Q80_TEXT];
static BYTE q80_data[Q80_DATA];
static char q80_big[320];

static HICON q80_icon_class;
static HICON q80_icon_big;
static HICON q80_icon_small;
static HICON q80_icon_drag;

static Q80Thread q80_other;
static Q80Thread q80_napper;
static HANDLE q80_napping;
static HANDLE q80_awake;
static volatile LONG q80_woke;
static volatile LONG q80_late;

static int q80_tracing;
static UINT q80_shellhook_message;
static Q80Arrival q80_arrivals[Q80_ARRIVALS];
static DWORD q80_arrival_count;
static DWORD q80_arrival_lost;
static HWND q80_hook_handles[Q80_HOOK_NAMES];
static const char *q80_hook_labels[Q80_HOOK_NAMES];
static DWORD q80_hook_count;

/* The risky entry's dialog reader and its guard. */
static HWND q80_owner;
static const char *q80_dialog_tag;
static const char *q80_shot_name;
static HWND q80_dialog_seen;
static DWORD q80_dialog_ticks;
static int q80_dialog_done;
static int q80_in_tick;
static int q80_nesting;
static int q80_nested_dialog;
static HWND q80_first_dialog;
static volatile LONG q80_guard_stop;
static volatile DWORD q80_guard_until;
static volatile LONG q80_guard_posts;

/* ---- helpers --------------------------------------------------------------- */

static void q80_arm(void)
{
    SetLastError(Q80_SENTINEL);
}

static void q80_error_value(DWORD error)
{
    if (error == Q80_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q80_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static void q80_phase_end(void)
{
    if (q80_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q80_phase_name);
    probe_u32("ms", GetTickCount() - q80_phase_start);
    probe_end();
    q80_phase_name = NULL;
}

static void q80_phase(const char *name)
{
    q80_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q80_phase_name = name;
    q80_phase_start = GetTickCount();
}

static int q80_too_late(const char *phase, DWORD limit)
{
    if (GetTickCount() - q80_started < limit) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static FARPROC q80_proc(HMODULE module, LPCSTR name)
{
    return module != NULL ? GetProcAddress(module, name) : NULL;
}

/* Half-seconds, rounded: a 1000 ms timeout reads 2 on any clock grid. */
static DWORD q80_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void q80_pump(DWORD ms)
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
        Sleep(20);
    }
}

/* Whether a window belongs to this process. */
static int q80_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

/* A text in up to three 24-character fields, with its length. */
static void q80_text_fields(const char *text, DWORD fields)
{
    char piece[25];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;
    static const char *const keys[] = {"t0", "t1", "t2", "t3"};

    probe_u32("n", length);
    for (field = 0; field < fields && field < 4; field++) {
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

/*
 * A message's lParam that may be a window: the name of one of the hook
 * phase's windows even once destroyed (the newest first, as Windows 95 hands
 * a destroyed window's handle on), "other" for anyone else's, never a
 * pointer's value.
 */
static void q80_lparam(const char *key, LPARAM lparam)
{
    DWORD index;

    if (lparam == 0) {
        probe_str(key, "0");
        return;
    }
    if (HIWORD((DWORD) lparam) != 0) {
        probe_str(key, "hi");
        return;
    }
    for (index = q80_hook_count; index > 0; index--) {
        if ((LPARAM) q80_hook_handles[index - 1] == lparam) {
            probe_str(key, q80_hook_labels[index - 1]);
            return;
        }
    }
    probe_str(key, IsWindow((HWND) lparam) ? "other" : "gone");
}

static void q80_hook_name(HWND window, const char *label)
{
    if (window != NULL && q80_hook_count < Q80_HOOK_NAMES) {
        q80_hook_handles[q80_hook_count] = window;
        q80_hook_labels[q80_hook_count] = label;
        q80_hook_count++;
    }
    if (window != NULL) {
        probe_name_window(window, label);
    }
}

static void q80_bind(void)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;
    struct
    {
        FARPROC *slot;
        HMODULE *module;
        LPCSTR name;
        const char *label;
    } names[17];

    q80_user = GetModuleHandleA("USER32.DLL");
    q80_kernel = GetModuleHandleA("KERNEL32.DLL");
    q80_shell = LoadLibraryA("SHELL32.DLL");
    q80_comdlg = LoadLibraryA("COMDLG32.DLL");
    names[0].slot = (FARPROC *) &q80_smto;
    names[0].module = &q80_user;
    names[0].name = "SendMessageTimeoutA";
    names[1].slot = (FARPROC *) &q80_close;
    names[1].module = &q80_user;
    names[1].name = "CloseWindow";
    names[2].slot = (FARPROC *) &q80_tile;
    names[2].module = &q80_user;
    names[2].name = "TileWindows";
    names[3].slot = (FARPROC *) &q80_cascade;
    names[3].module = &q80_user;
    names[3].name = "CascadeWindows";
    names[4].slot = (FARPROC *) &q80_iconic;
    names[4].module = &q80_user;
    names[4].name = "ArrangeIconicWindows";
    names[5].slot = (FARPROC *) &q80_animate;
    names[5].module = &q80_user;
    names[5].name = "DrawAnimatedRects";
    names[6].slot = (FARPROC *) &q80_format;
    names[6].module = &q80_kernel;
    names[6].name = "FormatMessageA";
    names[7].slot = (FARPROC *) &q80_computer;
    names[7].module = &q80_kernel;
    names[7].name = "GetComputerNameA";
    names[8].slot = (FARPROC *) &q80_print;
    names[8].module = &q80_comdlg;
    names[8].name = "PrintDlgA";
    names[9].slot = (FARPROC *) &q80_dialog_error;
    names[9].module = &q80_comdlg;
    names[9].name = "CommDlgExtendedError";
    names[10].slot = (FARPROC *) &q80_get_malloc;
    names[10].module = &q80_shell;
    names[10].name = "SHGetMalloc";
    names[11].slot = (FARPROC *) &q80_set_path;
    names[11].module = &q80_shell;
    names[11].name = (LPCSTR) 48;
    names[12].slot = (FARPROC *) &q80_exit_dialog;
    names[12].module = &q80_shell;
    names[12].name = (LPCSTR) 60;
    names[13].slot = (FARPROC *) &q80_run_dialog;
    names[13].module = &q80_shell;
    names[13].name = (LPCSTR) 61;
    names[14].slot = (FARPROC *) &q80_shell_hook;
    names[14].module = &q80_shell;
    names[14].name = (LPCSTR) 181;
    names[15].slot = (FARPROC *) &q80_arrange_shell;
    names[15].module = &q80_shell;
    names[15].name = (LPCSTR) 184;
    names[16].slot = (FARPROC *) &q80_shell_free;
    names[16].module = &q80_shell;
    names[16].name = (LPCSTR) 195;
    names[0].label = "SendMessageTimeoutA";
    names[1].label = "CloseWindow";
    names[2].label = "TileWindows";
    names[3].label = "CascadeWindows";
    names[4].label = "ArrangeIconicWindows";
    names[5].label = "DrawAnimatedRects";
    names[6].label = "FormatMessageA";
    names[7].label = "GetComputerNameA";
    names[8].label = "PrintDlgA";
    names[9].label = "CommDlgExtendedError";
    names[10].label = "SHGetMalloc";
    names[11].label = "#48";
    names[12].label = "#60";
    names[13].label = "#61";
    names[14].label = "#181";
    names[15].label = "#184";
    names[16].label = "#195";
    for (index = 0; index < 17; index++) {
        *names[index].slot = q80_proc(*names[index].module, names[index].name);
        if (*names[index].slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = names[index].label;
            }
            missing++;
        }
    }
    probe_start("bind");
    probe_set("shell", q80_shell);
    probe_set("comdlg", q80_comdlg);
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
}

/* ---- window classes and procedures --------------------------------------------- */

static LRESULT CALLBACK q80_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q80_drag_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYDRAGICON) {
        return (LRESULT) q80_icon_drag;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q80_trace_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q80_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* The other threads' windows: told to go, or to sleep inside a message. */
static LRESULT CALLBACK q80_thread_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q80_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    if (message == Q80_NAP) {
        SetEvent(q80_napping);
        Sleep(Q80_NAP_MS);
        q80_woke = 1;
        SetEvent(q80_awake);
        return 0;
    }
    if (message == WM_GETICON && window == q80_napper.window && q80_woke) {
        q80_late++;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Records every registered message: the shell hook's, and anything else that comes. */
static LRESULT CALLBACK q80_hook_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    if (message >= 0xC000 && message <= 0xFFFF) {
        if (q80_arrival_count < Q80_ARRIVALS) {
            Q80Arrival *arrival = &q80_arrivals[q80_arrival_count];

            arrival->kind = kind;
            arrival->message = message;
            arrival->code = wparam;
            arrival->lparam = lparam;
            arrival->to = window;
            q80_arrival_count++;
        } else {
            q80_arrival_lost++;
        }
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q80_register(const char *name, WNDPROC proc, HICON icon)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q80_instance;
    wc.hIcon = icon;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q80_register_all(void)
{
    q80_icon_class = LoadIconA(NULL, IDI_APPLICATION);
    q80_icon_big = LoadIconA(NULL, IDI_HAND);
    q80_icon_small = LoadIconA(NULL, IDI_QUESTION);
    q80_icon_drag = LoadIconA(NULL, IDI_ASTERISK);
    q80_register(Q80_PLAIN, q80_plain_proc, NULL);
    q80_register(Q80_ICONIC, q80_plain_proc, q80_icon_class);
    q80_register(Q80_DRAGGED, q80_drag_proc, NULL);
    q80_register(Q80_TRACED, q80_trace_proc, NULL);
    q80_register(Q80_THREADED, q80_thread_proc, NULL);
    q80_register(Q80_HOOKED, q80_hook_proc, NULL);
}

static HWND q80_window(const char *kind, const char *title, DWORD style, long x, long y,
                       long width, long height, HWND parent)
{
    return CreateWindowA(kind, title, style, x, y, width, height, parent, NULL, q80_instance,
                         NULL);
}

static DWORD WINAPI q80_thread(LPVOID parameter)
{
    Q80Thread *state = (Q80Thread *) parameter;
    MSG message;

    state->window = q80_window(Q80_THREADED, state->title, WS_OVERLAPPEDWINDOW, state->x, 60, 160,
                               100, NULL);
    SetEvent(state->ready);
    while (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static int q80_thread_start(Q80Thread *state, const char *title, long x)
{
    DWORD id;

    state->window = NULL;
    state->title = title;
    state->x = x;
    state->ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    state->thread = CreateThread(NULL, 0, q80_thread, state, 0, &id);
    if (state->thread == NULL || state->ready == NULL) {
        return 0;
    }
    WaitForSingleObject(state->ready, 5000);
    return state->window != NULL;
}

static void q80_thread_end(Q80Thread *state)
{
    if (state->window != NULL) {
        PostMessageA(state->window, Q80_BYE, 0, 0);
    }
    if (state->thread != NULL) {
        WaitForSingleObject(state->thread, 12000);
        CloseHandle(state->thread);
        state->thread = NULL;
    }
    if (state->ready != NULL) {
        CloseHandle(state->ready);
        state->ready = NULL;
    }
    state->window = NULL;
}

/* This program again with "/q80kid N"; answers its exit code, or 0 if it never ran. */
static DWORD q80_kid_run(DWORD role, int pump)
{
    char arguments[24];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD code = 0;
    DWORD start;

    lstrcpyA(arguments, Q80_KID " ");
    length = (DWORD) lstrlenA(arguments);
    arguments[length] = (char) ('0' + role);
    arguments[length + 1] = '\0';
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    start = GetTickCount();
    while (WaitForSingleObject(process.hProcess, pump ? 50 : Q80_KID_WAIT_MS) != WAIT_OBJECT_0) {
        if (pump) {
            q80_pump(0);
        }
        if (GetTickCount() - start >= Q80_KID_WAIT_MS) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

/* ---- the children ------------------------------------------------------------------ */

static void q80_kid(DWORD role)
{
    HWND window;
    MSG message;
    DWORD start;
    LRESULT answer;
    DWORD error;

    q80_register_all();
    if (role == Q80_KID_WINDOW) {
        window = q80_window(Q80_PLAIN, "Q80 kid", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 420, 300, 160,
                            100, NULL);
        for (start = GetTickCount(); GetTickCount() - start < 600;) {
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
            Sleep(20);
        }
        DestroyWindow(window);
        for (start = GetTickCount(); GetTickCount() - start < 200;) {
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
            Sleep(20);
        }
        ExitProcess(Q80_CODE | (window != NULL ? 1 : 0xEF));
    }
    if (role == Q80_KID_NULLRES) {
        q80_smto = (Q80Smto) q80_proc(GetModuleHandleA("USER32.DLL"), "SendMessageTimeoutA");
        window = q80_window(Q80_PLAIN, "Q80 kid", WS_OVERLAPPEDWINDOW, 420, 300, 160, 100, NULL);
        if (q80_smto == NULL || window == NULL) {
            ExitProcess(Q80_CODE | 0xEE);
        }
        SendMessageA(window, WM_SETICON, ICON_BIG, (LPARAM) q80_icon_big);
        q80_arm();
        answer = q80_smto(window, WM_GETICON, ICON_BIG, 0, SMTO_NORMAL, Q80_SMTO_MS, NULL);
        error = GetLastError();
        DestroyWindow(window);
        ExitProcess(Q80_CODE | ((DWORD) (answer != 0) << 16) |
                    (error == Q80_SENTINEL ? 0xFFFF : error & 0xFFFF));
    }
    ExitProcess(Q80_CODE | 0xFF);
}

/* ---- ord ------------------------------------------------------------------------- */

static void q80_address(const char *key, FARPROC address, HMODULE module)
{
    if (address == NULL) {
        probe_str(key, "null");
    } else {
        probe_hex(key, (DWORD) address - (DWORD) module);
    }
}

static void q80_ord(void)
{
    DWORD which;

    q80_phase("ord");
    for (which = 0; which < 3; which++) {
        const Q80Ordinals *dll = &q80_ordinals[which];
        HMODULE module;
        DWORD error;
        DWORD index;

        q80_arm();
        module = LoadLibraryA(dll->file);
        error = GetLastError();
        probe_start("lib");
        probe_str("d", dll->tag);
        probe_set("r", module);
        q80_error_value(module != NULL ? Q80_SENTINEL : error);
        probe_end();
        if (module == NULL) {
            continue;
        }
        for (index = 0; index < 17 && dll->ordinals[index] != 0; index++) {
            FARPROC address;

            q80_arm();
            address = GetProcAddress(module, (LPCSTR) (DWORD) dll->ordinals[index]);
            error = GetLastError();
            probe_start("ord");
            probe_str("d", dll->tag);
            probe_u32("o", dll->ordinals[index]);
            q80_address("r", address, module);
            q80_error_value(error);
            probe_end();
        }
        for (index = 0; index < 8 && dll->names[index] != NULL; index++) {
            FARPROC address;

            q80_arm();
            address = GetProcAddress(module, dll->names[index]);
            error = GetLastError();
            probe_start("ordn");
            probe_str("d", dll->tag);
            probe_str("n", dll->names[index]);
            q80_address("r", address, module);
            q80_error_value(error);
            probe_end();
        }
        FreeLibrary(module);
    }
}

/* ---- state ---------------------------------------------------------------------- */

static void q80_value_data(const char *tag, DWORD index, DWORD type, DWORD size)
{
    DWORD offset;

    if (type == REG_SZ || type == REG_EXPAND_SZ) {
        q80_data[Q80_DATA - 1] = '\0';
        if (size < Q80_DATA) {
            q80_data[size] = '\0';
        }
        probe_start("rvs");
        probe_str("k", tag);
        probe_u32("i", index);
        q80_text_fields((const char *) q80_data, 3);
        probe_end();
        return;
    }
    probe_start("rvc");
    probe_str("k", tag);
    probe_u32("i", index);
    probe_hex("crc", probe_crc32(0, q80_data, size < Q80_DATA ? size : Q80_DATA));
    probe_end();
    for (offset = 0; offset < size && offset < 64; offset += 16) {
        DWORD at;

        probe_start("rvb");
        probe_str("k", tag);
        probe_u32("i", index);
        probe_u32("o", offset);
        for (at = 0; at < 16 && offset + at + 4 <= size; at += 4) {
            static const char *const keys[] = {"d0", "d1", "d2", "d3"};

            probe_hex(keys[at / 4], *(const DWORD *) (q80_data + offset + at));
        }
        if (at < 16 && offset + at < size) {
            DWORD rest = size - offset - at;
            DWORD tail = *(const DWORD *) (q80_data + offset + at);

            probe_hex("b", tail & ((1UL << (8 * rest)) - 1));
        }
        probe_end();
    }
}

static void q80_values(const char *tag, HKEY root, const char *path)
{
    HKEY key = NULL;
    LONG opened = RegOpenKeyExA(root, path, 0, KEY_READ, &key);
    DWORD index;

    probe_start("rkey");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_end();
    if (opened != ERROR_SUCCESS) {
        return;
    }
    for (index = 0; index < 32; index++) {
        DWORD name_size = sizeof(q80_name);
        DWORD data_size = Q80_DATA;
        DWORD type = 0;
        LONG answer;

        probe_zero(q80_data, Q80_DATA);
        answer = RegEnumValueA(key, index, q80_name, &name_size, NULL, &type, q80_data, &data_size);
        if (answer != ERROR_SUCCESS) {
            probe_start("rend");
            probe_str("k", tag);
            probe_u32("i", index);
            probe_s32("r", answer);
            probe_end();
            break;
        }
        probe_start("rv");
        probe_str("k", tag);
        probe_u32("i", index);
        probe_str("n", q80_name[0] != '\0' ? q80_name : "(default)");
        probe_u32("t", type);
        probe_u32("sz", data_size);
        probe_end();
        q80_value_data(tag, index, type, data_size);
    }
    RegCloseKey(key);
}

static void q80_find_line(const char *class_name)
{
    HWND found = FindWindowA(class_name, NULL);
    RECT rect;

    probe_start("fw");
    probe_str("c", class_name);
    probe_set("r", found);
    if (found != NULL) {
        GetWindowRect(found, &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(found) != 0));
        probe_u32("ic", (DWORD) (IsIconic(found) != 0));
        probe_u32("own", (DWORD) q80_ours(found));
        probe_rect("rc", &rect);
    }
    probe_end();
}

static DWORD q80_top_count;

static BOOL CALLBACK q80_top_one(HWND window, LPARAM parameter)
{
    RECT rect;

    (void) parameter;
    if (!IsWindowVisible(window) || q80_top_count >= 24) {
        return TRUE;
    }
    q80_text[0] = '\0';
    GetClassNameA(window, q80_text, sizeof(q80_text));
    GetWindowRect(window, &rect);
    probe_start("top");
    probe_u32("i", q80_top_count);
    probe_str("c", q80_text);
    probe_u32("own", (DWORD) q80_ours(window));
    probe_u32("ic", (DWORD) (IsIconic(window) != 0));
    probe_rect("rc", &rect);
    probe_end();
    q80_top_count++;
    return TRUE;
}

static void q80_mru(const char *tag)
{
    q80_values(tag, HKEY_CURRENT_USER,
               "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU");
}

static void q80_state(void)
{
    DWORD length;

    q80_phase("state");
    length = GetPrivateProfileStringA("Boot", "Shell", "-", q80_text, sizeof(q80_text),
                                      "system.ini");
    probe_start("boot");
    probe_u32("r", length);
    probe_str("v", q80_text);
    probe_end();
    q80_values("tm", HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman");
    q80_values("rg", HKEY_CURRENT_USER,
               "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit");
    q80_mru("mru");
    q80_find_line("Shell_TrayWnd");
    q80_find_line("MSTaskSwWClass");
    q80_find_line(Q80_FAKE);
    q80_find_line("Progman");
    q80_top_count = 0;
    EnumWindows((WNDENUMPROC) q80_top_one, 0);
    probe_start("tops");
    probe_u32("n", q80_top_count);
    probe_end();
}

/* ---- smto ----------------------------------------------------------------------- */

static void q80_icon_value(const char *key, DWORD icon)
{
    if (icon == Q80_KEPT) {
        probe_str(key, "kept");
    } else if (icon == 0) {
        probe_str(key, "0");
    } else if (icon == (DWORD) q80_icon_class) {
        probe_str(key, "cls");
    } else if (icon == (DWORD) q80_icon_big) {
        probe_str(key, "big");
    } else if (icon == (DWORD) q80_icon_small) {
        probe_str(key, "sml");
    } else if (icon == (DWORD) q80_icon_drag) {
        probe_str(key, "qd");
    } else {
        probe_str(key, "other");
    }
}

/* One send in TASKMAN's form; answers what came back in the result. */
static DWORD q80_send(const char *tag, HWND window, UINT message, WPARAM wparam, UINT flags)
{
    DWORD result = Q80_KEPT;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    LRESULT answer;

    q80_arm();
    start = GetTickCount();
    answer = q80_smto(window, message, wparam, 0, flags, Q80_SMTO_MS, &result);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    probe_start("smto");
    probe_str("f", tag);
    probe_str("m", message == WM_GETICON ? "geticon" : "qdicon");
    probe_u32("w", (DWORD) wparam);
    probe_u32("fl", flags);
    probe_hex("r", (DWORD) answer);
    q80_icon_value("res", result);
    q80_error_value(error);
    probe_u32("el", q80_bucket(elapsed));
    probe_end();
    return result;
}

/* TASKMAN's way to a task's icon: WM_GETICON, then WM_QUERYDRAGICON, then the class's. */
static void q80_task_icon(const char *tag, HWND window)
{
    DWORD result = q80_send(tag, window, WM_GETICON, ICON_BIG, SMTO_NORMAL);

    if (result == 0) {
        result = q80_send(tag, window, WM_QUERYDRAGICON, 0, SMTO_NORMAL);
    }
    if (result == 0) {
        probe_start("gcl");
        probe_str("f", tag);
        q80_icon_value("res", (DWORD) GetClassLongA(window, GCL_HICON));
        probe_end();
    }
    q80_send(tag, window, WM_GETICON, ICON_SMALL, SMTO_NORMAL);
}

static void q80_wait_until(DWORD start, DWORD ms)
{
    while (GetTickCount() - start < ms) {
        q80_pump(0);
        Sleep(50);
    }
}

static void q80_smto_phase(void)
{
    static const char *const names[5] = {"ni", "ci", "bi", "sm", "qd"};
    static const char *const kinds[5] = {Q80_PLAIN, Q80_ICONIC, Q80_PLAIN, Q80_PLAIN,
                                         Q80_DRAGGED};
    HWND windows[5];
    HWND dead;
    DWORD nap_start = 0;
    DWORD index;
    DWORD code;
    int napping;
    LRESULT previous;

    q80_phase("smto");
    if (q80_smto == NULL) {
        q80_missing("smto", "SendMessageTimeoutA");
        return;
    }
    probe_forget_windows(0);
    for (index = 0; index < 5; index++) {
        windows[index] = q80_window(kinds[index], names[index], WS_OVERLAPPEDWINDOW,
                                    40 + 20 * (long) index, 40, 160, 100, NULL);
        probe_name_window(windows[index], names[index]);
    }
    previous = SendMessageA(windows[2], WM_SETICON, ICON_BIG, (LPARAM) q80_icon_big);
    probe_start("seticon");
    probe_str("f", "bi");
    q80_icon_value("prev", (DWORD) previous);
    probe_end();
    previous = SendMessageA(windows[3], WM_SETICON, ICON_SMALL, (LPARAM) q80_icon_small);
    probe_start("seticon");
    probe_str("f", "sm");
    q80_icon_value("prev", (DWORD) previous);
    probe_end();
    q80_napping = CreateEventA(NULL, TRUE, FALSE, NULL);
    q80_awake = CreateEventA(NULL, TRUE, FALSE, NULL);
    q80_woke = 0;
    q80_late = 0;
    q80_thread_start(&q80_other, "Q80 other", 300);
    q80_thread_start(&q80_napper, "Q80 napper", 340);
    if (q80_other.window != NULL) {
        probe_name_window(q80_other.window, "ot");
    }
    if (q80_napper.window != NULL) {
        probe_name_window(q80_napper.window, "nw");
    }
    probe_start("threads");
    probe_set("ot", q80_other.window);
    probe_set("nw", q80_napper.window);
    probe_end();

    /* The napper's clock runs while the quick cases go. */
    napping = q80_napper.window != NULL &&
              PostMessageA(q80_napper.window, Q80_NAP, 0, 0) &&
              WaitForSingleObject(q80_napping, 3000) == WAIT_OBJECT_0;
    if (napping) {
        nap_start = GetTickCount();
        q80_send("nap", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_NORMAL);
        q80_send("nap", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_BLOCK);
        q80_send("nap", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_ABORTIFHUNG);
    } else {
        q80_missing("nap", "napper");
    }

    for (index = 0; index < 5; index++) {
        q80_task_icon(names[index], windows[index]);
    }
    if (q80_other.window != NULL) {
        q80_send("ot", q80_other.window, WM_GETICON, ICON_BIG, SMTO_NORMAL);
        q80_send("ot", q80_other.window, WM_GETICON, ICON_BIG, SMTO_BLOCK);
        q80_send("ot", q80_other.window, WM_GETICON, ICON_BIG, SMTO_ABORTIFHUNG);
        q80_send("ot", q80_other.window, WM_QUERYDRAGICON, 0, SMTO_NORMAL);
    }
    dead = q80_window(Q80_PLAIN, "dead", WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, NULL);
    DestroyWindow(dead);
    q80_send("dead", dead, WM_GETICON, ICON_BIG, SMTO_NORMAL);
    code = q80_kid_run(Q80_KID_NULLRES, 0);
    probe_start("smtonull");
    probe_hex("code", code);
    probe_end();

    if (napping) {
        DWORD now = GetTickCount() - nap_start;

        q80_wait_until(nap_start, Q80_HUNG_AT);
        probe_start("hung");
        probe_u32("ontime", (DWORD) (now <= Q80_HUNG_AT));
        probe_u32("inside", (DWORD) (GetTickCount() - nap_start <= Q80_HUNG_LATEST));
        probe_end();
        q80_send("hung", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_ABORTIFHUNG);
        q80_send("hung", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_NORMAL);
        q80_send("hung", q80_napper.window, WM_GETICON, ICON_BIG, SMTO_BLOCK);
        WaitForSingleObject(q80_awake, Q80_NAP_MS);
        q80_pump(300);
        probe_start("woke");
        probe_u32("r", (DWORD) q80_woke);
        probe_u32("late", (DWORD) q80_late);
        probe_end();
    }
    q80_thread_end(&q80_napper);
    for (index = 0; index < 5; index++) {
        DestroyWindow(windows[index]);
    }
    CloseHandle(q80_napping);
    CloseHandle(q80_awake);
}

/* ---- close ----------------------------------------------------------------------- */

static void q80_close_case(const char *tag, HWND window)
{
    WINDOWPLACEMENT place;
    RECT rect;
    BOOL answer;
    DWORD error;

    q80_arm();
    answer = q80_close(window);
    error = GetLastError();
    q80_pump(200);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(window, &place);
    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_start("close");
    probe_str("f", tag);
    probe_u32("r", (DWORD) answer);
    q80_error_value(error);
    probe_u32("ic", (DWORD) (IsIconic(window) != 0));
    probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
    probe_window("fg", GetForegroundWindow());
    probe_window("act", GetActiveWindow());
    probe_end();
    probe_start("closew");
    probe_str("f", tag);
    probe_u32("show", place.showCmd);
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_rect("rc", &rect);
    probe_end();
}

static void q80_close_phase(void)
{
    HWND anchor;
    HWND normal;
    HWND minimized;
    HWND hidden;
    HWND disabled;
    HWND child;
    HWND boxless;
    HWND dead;

    q80_phase("close");
    if (q80_close == NULL) {
        q80_missing("close", "CloseWindow");
        return;
    }
    probe_forget_windows(0);
    anchor = q80_window(Q80_PLAIN, "Q80 anchor", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400, 280, 200,
                        150, NULL);
    normal = q80_window(Q80_TRACED, "Q80 normal", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200,
                        120, NULL);
    minimized = q80_window(Q80_PLAIN, "Q80 min", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 80, 80, 200, 120,
                           NULL);
    ShowWindow(minimized, SW_SHOWMINNOACTIVE);
    hidden = q80_window(Q80_PLAIN, "Q80 hidden", WS_OVERLAPPEDWINDOW, 120, 120, 200, 120, NULL);
    disabled = q80_window(Q80_PLAIN, "Q80 disabled", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_DISABLED,
                          160, 160, 200, 120, NULL);
    child = q80_window(Q80_PLAIN, "Q80 child",
                       WS_CHILD | WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                           WS_MINIMIZEBOX,
                       10, 10, 120, 80, anchor);
    boxless = q80_window(Q80_PLAIN, "Q80 nobox",
                         WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE, 200,
                         200, 200, 120, NULL);
    probe_name_window(anchor, "ca");
    probe_name_window(normal, "cn");
    probe_name_window(minimized, "cm");
    probe_name_window(hidden, "ch");
    probe_name_window(disabled, "cd");
    probe_name_window(child, "cc");
    probe_name_window(boxless, "cx");
    if (q80_other.window != NULL) {
        probe_name_window(q80_other.window, "co");
        ShowWindow(q80_other.window, SW_SHOWNOACTIVATE);
    }
    SetForegroundWindow(normal);
    q80_pump(200);

    probe_phase("close_n");
    q80_tracing = 1;
    q80_close_case("cn", normal);
    q80_tracing = 0;
    probe_phase("close");
    SetForegroundWindow(anchor);
    q80_pump(100);
    q80_close_case("cm", minimized);
    q80_close_case("ch", hidden);
    q80_close_case("cd", disabled);
    q80_close_case("cc", child);
    if (q80_other.window != NULL) {
        q80_close_case("co", q80_other.window);
    }
    q80_close_case("cx", boxless);
    /* At once: Windows 95 hands a destroyed window's handle to the next one made. */
    dead = q80_window(Q80_PLAIN, "Q80 dead", WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, NULL);
    DestroyWindow(dead);
    q80_close_case("dead", dead);

    DestroyWindow(boxless);
    DestroyWindow(disabled);
    DestroyWindow(hidden);
    DestroyWindow(minimized);
    DestroyWindow(normal);
    DestroyWindow(anchor);
    q80_pump(100);
}

/* ---- arrange ---------------------------------------------------------------------- */

/*
 * Plain ShowWindow and SetWindowPos: the arrangement is measured, not the
 * placing. A window still minimized or maximized as it starts is left so:
 * each restore and its return are animated, and fourteen cases would pay.
 */
static void q80_place(HWND window, const Q80Place *place, long width, long height)
{
    int iconic = IsIconic(window) != 0;
    int zoomed = IsZoomed(window) != 0;

    EnableWindow(window, TRUE);
    if ((place->show == SW_SHOWMINNOACTIVE && iconic) ||
        (place->show == SW_SHOWMAXIMIZED && zoomed)) {
        return;
    }
    if (iconic || zoomed) {
        ShowWindow(window, SW_RESTORE);
    }
    SetWindowPos(window, NULL, place->x, place->y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(window, (int) place->show);
}

/* Every window back where it started, the first on top. */
static void q80_reset(HWND *windows, const Q80Place *places, DWORD count, long width, long height)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q80_place(windows[index], &places[index], width, height);
    }
    for (index = count; index > 0; index--) {
        SetWindowPos(windows[index - 1], HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    q80_pump(60);
}

static void q80_read(const char *tag, HWND *windows, const Q80Place *places, DWORD count,
                     HWND parent)
{
    char order[25];
    DWORD used = 0;
    DWORD index;
    HWND walk;
    int guard;

    for (index = 0; index < count; index++) {
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        GetWindowRect(windows[index], &rect);
        if (parent != NULL) {
            MapWindowPoints(NULL, parent, (POINT *) &rect, 2);
        }
        probe_start("arw");
        probe_str("f", tag);
        probe_str("w", places[index].name);
        probe_rect("rc", &rect);
        probe_u32("z", (DWORD) (IsZoomed(windows[index]) != 0));
        probe_u32("i", (DWORD) (IsIconic(windows[index]) != 0));
        probe_u32("v", (DWORD) (IsWindowVisible(windows[index]) != 0));
        probe_end();
    }
    walk = GetTopWindow(parent);
    for (guard = 0; walk != NULL && guard < 400; guard++) {
        for (index = 0; index < count; index++) {
            if (windows[index] == walk && used + 3 < sizeof(order)) {
                if (used != 0) {
                    order[used++] = ',';
                }
                order[used++] = places[index].name[0];
                order[used++] = places[index].name[1];
            }
        }
        walk = GetWindow(walk, GW_HWNDNEXT);
    }
    order[used] = '\0';
    probe_start("arz");
    probe_str("f", tag);
    probe_str("z", used != 0 ? order : "-");
    probe_end();
}

static void q80_call(const char *tag, int kind, UINT how, const RECT *rect, HWND parent,
                     DWORD count, const HWND *list)
{
    WORD answer = 0;
    DWORD error;

    q80_arm();
    if (kind == Q80_CASCADE) {
        answer = q80_cascade(parent, how, rect, count, list);
    } else if (kind == Q80_TILE) {
        answer = q80_tile(parent, how, rect, count, list);
    } else {
        answer = q80_arrange_shell(parent, how, rect, count, list);
    }
    error = GetLastError();
    q80_pump(150);
    probe_start("arr");
    probe_str("f", tag);
    probe_u32("r", answer);
    q80_error_value(error);
    probe_end();
}

/* Program Manager's icon, and any other program's, before and after. */
static RECT q80_icons[8];
static HWND q80_icon_windows[8];
static WINDOWPLACEMENT q80_icon_places[8];
static DWORD q80_icon_count;

static BOOL CALLBACK q80_icon_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q80_icon_count < 8 && IsIconic(window) && IsWindowVisible(window) && !q80_ours(window)) {
        q80_icon_windows[q80_icon_count] = window;
        GetWindowRect(window, &q80_icons[q80_icon_count]);
        probe_zero(&q80_icon_places[q80_icon_count], sizeof(WINDOWPLACEMENT));
        q80_icon_places[q80_icon_count].length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(window, &q80_icon_places[q80_icon_count]);
        q80_icon_count++;
    }
    return TRUE;
}

/* Whether another program's icon moved, and that icon put back where it was: the
 * reference machine is left as it was found. */
static void q80_others_moved(const char *tag)
{
    WINDOWPLACEMENT back;
    DWORD index;
    DWORD copied;
    DWORD moved = 0;
    DWORD restored = 0;

    for (index = 0; index < q80_icon_count; index++) {
        RECT now;

        probe_zero(&now, sizeof(now));
        GetWindowRect(q80_icon_windows[index], &now);
        if (!EqualRect(&now, &q80_icons[index]) || !IsIconic(q80_icon_windows[index])) {
            moved++;
            /* Byte by byte: a structure assigned whole may call memcpy, and there is no runtime. */
            for (copied = 0; copied < sizeof(back); copied++) {
                ((BYTE *) &back)[copied] = ((const BYTE *) &q80_icon_places[index])[copied];
            }
            back.flags |= WPF_SETMINPOSITION;
            back.showCmd = SW_SHOWMINNOACTIVE;
            if (SetWindowPlacement(q80_icon_windows[index], &back)) {
                restored++;
            }
        }
    }
    probe_start("aroi");
    probe_str("f", tag);
    probe_u32("n", q80_icon_count);
    probe_u32("moved", moved);
    probe_u32("back", restored);
    probe_end();
}

static void q80_case(const char *tag, int kind, UINT how, const RECT *rect, HWND *windows,
                     int disable)
{
    if ((kind == Q80_CASCADE && q80_cascade == NULL) || (kind == Q80_TILE && q80_tile == NULL) ||
        (kind == Q80_WINDOWS && q80_arrange_shell == NULL)) {
        q80_missing("arr", tag);
        return;
    }
    q80_reset(windows, q80_places, Q80_ARRANGED, 160, 100);
    if (disable) {
        EnableWindow(windows[1], FALSE);
    }
    q80_call(tag, kind, how, rect, NULL, Q80_ARRANGED, windows);
    q80_read(tag, windows, q80_places, Q80_ARRANGED, NULL);
}

static void q80_kid_case(const char *tag, int kind, HWND parent, HWND *kids)
{
    if ((kind == Q80_CASCADE && q80_cascade == NULL) || (kind == Q80_TILE && q80_tile == NULL) ||
        (kind == Q80_WINDOWS && q80_arrange_shell == NULL)) {
        q80_missing("arr", tag);
        return;
    }
    q80_reset(kids, q80_kid_places, Q80_KIDS, 120, 80);
    q80_call(tag, kind, 0, NULL, parent, 0, NULL);
    q80_read(tag, kids, q80_kid_places, Q80_KIDS, parent);
}

static void q80_arrange_phase(void)
{
    HWND windows[Q80_ARRANGED];
    HWND kids[Q80_KIDS];
    HWND parent;
    RECT area;
    DWORD index;

    q80_phase("arrange");
    probe_forget_windows(0);
    q80_icon_count = 0;
    EnumWindows((WNDENUMPROC) q80_icon_one, 0);
    for (index = 0; index < Q80_ARRANGED; index++) {
        windows[index] = q80_window(Q80_PLAIN, q80_places[index].name, q80_places[index].style,
                                    q80_places[index].x, q80_places[index].y, 160, 100, NULL);
        probe_name_window(windows[index], q80_places[index].name);
    }
    area.left = 80;
    area.top = 60;
    area.right = 560;
    area.bottom = 400;
    q80_reset(windows, q80_places, Q80_ARRANGED, 160, 100);
    q80_read("start", windows, q80_places, Q80_ARRANGED, NULL);
    q80_case("cas", Q80_CASCADE, 0, NULL, windows, 0);
    q80_case("casr", Q80_CASCADE, 0, &area, windows, 0);
    q80_case("cassk", Q80_CASCADE, MDITILE_SKIPDISABLED, &area, windows, 1);
    q80_case("tih", Q80_TILE, MDITILE_HORIZONTAL, NULL, windows, 0);
    q80_case("tihr", Q80_TILE, MDITILE_HORIZONTAL, &area, windows, 0);
    q80_case("tiv", Q80_TILE, MDITILE_VERTICAL, NULL, windows, 0);
    q80_case("tivr", Q80_TILE, MDITILE_VERTICAL, &area, windows, 0);
    q80_case("tivsk", Q80_TILE, MDITILE_VERTICAL | MDITILE_SKIPDISABLED, &area, windows, 1);
    q80_case("aw0", Q80_WINDOWS, 0, NULL, windows, 0);
    q80_case("aw0r", Q80_WINDOWS, 0, &area, windows, 0);
    q80_case("aw1r", Q80_WINDOWS, 1, &area, windows, 0);
    for (index = 0; index < Q80_ARRANGED; index++) {
        DestroyWindow(windows[index]);
    }
    q80_others_moved("list");

    probe_forget_windows(0);
    parent = q80_window(Q80_PLAIN, "Q80 parent", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE,
                        100, 80, 420, 320, NULL);
    probe_name_window(parent, "pp");
    for (index = 0; index < Q80_KIDS; index++) {
        kids[index] = q80_window(Q80_PLAIN, q80_kid_places[index].name,
                                 WS_CHILD | WS_CLIPSIBLINGS | WS_OVERLAPPEDWINDOW,
                                 q80_kid_places[index].x, q80_kid_places[index].y, 120, 80, parent);
        probe_name_window(kids[index], q80_kid_places[index].name);
    }
    q80_reset(kids, q80_kid_places, Q80_KIDS, 120, 80);
    q80_read("kstart", kids, q80_kid_places, Q80_KIDS, parent);
    q80_kid_case("ptiv", Q80_TILE, parent, kids);
    q80_kid_case("pcas", Q80_CASCADE, parent, kids);
    q80_kid_case("paw", Q80_WINDOWS, parent, kids);
    DestroyWindow(parent);
    q80_others_moved("kids");
    q80_pump(100);
}

/* ---- hook ------------------------------------------------------------------------ */

static void q80_arrivals_print(const char *step)
{
    DWORD index;

    q80_pump(Q80_HOOK_PUMP_MS);
    for (index = 0; index < q80_arrival_count; index++) {
        const Q80Arrival *arrival = &q80_arrivals[index];
        char kind[2];

        kind[0] = arrival->kind;
        kind[1] = '\0';
        probe_start("hka");
        probe_str("s", step);
        probe_window("to", arrival->to);
        probe_str("k", kind);
        if (arrival->message == q80_shellhook_message) {
            probe_str("m", "sh");
        } else {
            probe_hex("m", arrival->message);
        }
        probe_u32("c", (DWORD) arrival->code);
        q80_lparam("l", arrival->lparam);
        probe_end();
    }
    probe_start("hkn");
    probe_str("s", step);
    probe_u32("n", q80_arrival_count);
    probe_u32("lost", q80_arrival_lost);
    probe_end();
    q80_arrival_count = 0;
    q80_arrival_lost = 0;
}

static void q80_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    q80_arm();
    answer = q80_shell_hook(window, type);
    error = GetLastError();
    probe_start("hkreg");
    probe_str("f", tag);
    probe_u32("t", type);
    probe_s32("r", (long) answer);
    q80_error_value(error);
    probe_end();
}

static HWND q80_hook_window(const char *title, DWORD ex_style, DWORD style, HWND parent)
{
    return CreateWindowExA(ex_style, Q80_PLAIN, title, style, 120, 100, 200, 120, parent, NULL,
                           q80_instance, NULL);
}

static void q80_hook_phase(void)
{
    HWND receiver;
    HWND tester;
    HWND anchor;
    HWND target;
    HWND owned;
    HWND tool;
    HWND child;
    HWND dead;
    DWORD type;
    DWORD code;

    q80_phase("hook");
    q80_shellhook_message = RegisterWindowMessageA("SHELLHOOK");
    probe_start("hkmsg");
    probe_u32("reg", (DWORD) (q80_shellhook_message >= 0xC000));
    probe_end();
    if (q80_shell_hook == NULL) {
        q80_missing("hook", "RegisterShellHook");
        return;
    }
    probe_forget_windows(0);
    receiver = q80_window(Q80_HOOKED, "Q80 hooked", WS_OVERLAPPEDWINDOW, 20, 20, 160, 100, NULL);
    tester = q80_window(Q80_HOOKED, "Q80 types", WS_OVERLAPPEDWINDOW, 40, 40, 160, 100, NULL);
    anchor = q80_window(Q80_PLAIN, "Q80 base", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400, 300, 200,
                        150, NULL);
    q80_hook_count = 0;
    q80_hook_name(receiver, "hr");
    q80_hook_name(tester, "hx");
    q80_hook_name(anchor, "hb");
    SetForegroundWindow(anchor);
    q80_pump(100);
    q80_arrival_count = 0;
    q80_arrival_lost = 0;

    /* TASKMAN's two: 2 and 3 would take Program Manager's and the Task Manager's place. */
    for (type = 0; type <= 1; type++) {
        q80_register_line("hx", tester, type);
        q80_arrivals_print("type");
        if (type != 0) {
            q80_register_line("hx", tester, 0);
            q80_arrivals_print("type0");
        }
    }
    q80_register_line("null", NULL, 1);
    q80_register_line("null", NULL, 0);
    dead = q80_window(Q80_PLAIN, "Q80 dead", WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, NULL);
    DestroyWindow(dead);
    q80_register_line("dead", dead, 1);
    q80_register_line("dead", dead, 0);
    q80_arrivals_print("bad");

    q80_register_line("hr", receiver, 1);
    q80_arrivals_print("reg");
    target = q80_hook_window("Q80 target", 0, WS_OVERLAPPEDWINDOW, NULL);
    q80_hook_name(target, "ht");
    q80_arrivals_print("make");
    ShowWindow(target, SW_SHOW);
    q80_arrivals_print("show");
    SetWindowTextA(target, "Q80 retitled");
    q80_arrivals_print("title");
    SetForegroundWindow(anchor);
    q80_arrivals_print("actbase");
    SetForegroundWindow(target);
    q80_arrivals_print("act");
    ShowWindow(target, SW_MINIMIZE);
    q80_arrivals_print("min");
    ShowWindow(target, SW_RESTORE);
    q80_arrivals_print("restore");
    ShowWindow(target, SW_HIDE);
    q80_arrivals_print("hide");
    DestroyWindow(target);
    q80_arrivals_print("kill");

    owned = q80_hook_window("Q80 owned", 0, WS_OVERLAPPEDWINDOW, anchor);
    q80_hook_name(owned, "hw");
    ShowWindow(owned, SW_SHOWNOACTIVATE);
    q80_arrivals_print("ownshow");
    DestroyWindow(owned);
    q80_arrivals_print("ownkill");
    tool = q80_hook_window("Q80 tool", WS_EX_TOOLWINDOW, WS_OVERLAPPEDWINDOW, NULL);
    q80_hook_name(tool, "hl");
    ShowWindow(tool, SW_SHOWNOACTIVATE);
    q80_arrivals_print("toolshow");
    DestroyWindow(tool);
    q80_arrivals_print("toolkill");
    child = q80_hook_window("Q80 kid", 0, WS_CHILD | WS_CAPTION, anchor);
    q80_hook_name(child, "hk");
    ShowWindow(child, SW_SHOW);
    q80_arrivals_print("kidshow");
    DestroyWindow(child);
    q80_arrivals_print("kidkill");
    code = q80_kid_run(Q80_KID_WINDOW, 1);
    q80_arrivals_print("proc");
    probe_start("hkproc");
    probe_hex("code", code);
    probe_end();

    q80_register_line("hr", receiver, 0);
    q80_arrivals_print("unreg");
    target = q80_hook_window("Q80 after", 0, WS_OVERLAPPEDWINDOW, NULL);
    q80_hook_name(target, "ha");
    ShowWindow(target, SW_SHOW);
    DestroyWindow(target);
    q80_arrivals_print("after");

    DestroyWindow(anchor);
    DestroyWindow(tester);
    DestroyWindow(receiver);
    q80_pump(100);
}

/* ---- path ------------------------------------------------------------------------ */

/* DWORDs underneath: Windows aligns a template's items on the address, not the offset. */
static DWORD q80_template_store[48];
static DWORD q80_template_used;

static void q80_word(WORD value)
{
    WORD *words = (WORD *) q80_template_store;

    if (q80_template_used < 2 * (sizeof(q80_template_store) / sizeof(q80_template_store[0]))) {
        words[q80_template_used++] = value;
    }
}

static void q80_dword(DWORD value)
{
    q80_word(LOWORD(value));
    q80_word(HIWORD(value));
}

static void q80_wide(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q80_word((WORD) (BYTE) text[index]);
    }
    q80_word(0);
}

/* A dialog in "MS Shell Dlg" 8 with one static, id 100. */
static void q80_build_template(void)
{
    q80_template_used = 0;
    q80_dword(WS_POPUP | WS_CAPTION | DS_SETFONT);
    q80_dword(0);
    q80_word(1);
    q80_word(10);
    q80_word(10);
    q80_word(300);
    q80_word(40);
    q80_word(0);
    q80_word(0);
    q80_wide("Q80 path");
    q80_word(8);
    q80_wide("MS Shell Dlg");
    if ((q80_template_used & 1) != 0) {
        q80_word(0);
    }
    q80_dword(WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX);
    q80_dword(0);
    q80_word(4);
    q80_word(4);
    q80_word(100);
    q80_word(10);
    q80_word(Q80_PATH_ID);
    q80_word(0xFFFF);
    q80_word(0x0082);
    q80_word(0);
    q80_word(0);
}

static BOOL CALLBACK q80_path_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    if (message == WM_INITDIALOG) {
        if (q80_set_path != NULL) {
            q80_set_path(dialog, Q80_PATH_ID, (LPCSTR) lparam);
        }
        return TRUE;
    }
    return FALSE;
}

static void q80_path_text(const char *tag, const char *host, long width, const char *path_tag,
                          HWND control)
{
    static char text[260];

    text[0] = '\0';
    GetWindowTextA(control, text, sizeof(text));
    probe_start(tag);
    probe_str("h", host);
    probe_s32("w", width);
    probe_str("p", path_tag);
    q80_text_fields(text, 2);
    probe_end();
    if (lstrlenA(text) > 48) {
        probe_start("psd2");
        probe_str("h", host);
        probe_s32("w", width);
        probe_str("p", path_tag);
        probe_str("t2", text + 48);
        if (lstrlenA(text) > 72) {
            probe_str("t3", text + 72);
        }
        probe_end();
    }
}

static void q80_path_widths(const char *host, HWND parent, HWND control)
{
    DWORD path;
    DWORD width;

    for (path = 0; path < sizeof(q80_paths) / sizeof(q80_paths[0]); path++) {
        for (width = 0; width < sizeof(q80_widths) / sizeof(q80_widths[0]); width++) {
            SetWindowPos(control, NULL, 0, 0, q80_widths[width], 16,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowTextA(control, "unset");
            q80_set_path(parent, Q80_PATH_ID, q80_paths[path].path);
            q80_path_text("psd", host, q80_widths[width], q80_paths[path].tag, control);
        }
    }
}

static void q80_path_phase(void)
{
    HWND dialog;
    HWND plain;
    HWND control;
    RECT rect;

    q80_phase("path");
    if (q80_set_path == NULL) {
        q80_missing("path", "PathSetDlgItemPath");
        return;
    }
    probe_forget_windows(0);
    q80_build_template();
    dialog = CreateDialogIndirectParamA(q80_instance, (LPCDLGTEMPLATE) q80_template_store, NULL,
                                        (DLGPROC) q80_path_dialog, (LPARAM) q80_paths[0].path);
    control = dialog != NULL ? GetDlgItem(dialog, Q80_PATH_ID) : NULL;
    probe_start("pdlg");
    probe_set("dlg", dialog);
    probe_set("st", control);
    probe_end();
    if (control != NULL) {
        probe_zero(&rect, sizeof(rect));
        GetClientRect(control, &rect);
        probe_start("pinit");
        probe_rect("rc", &rect);
        probe_set("font", (const void *) SendMessageA(control, WM_GETFONT, 0, 0));
        probe_end();
        q80_path_text("psi", "dlg", rect.right, q80_paths[0].tag, control);
        q80_path_widths("dlg", dialog, control);
    }
    if (dialog != NULL) {
        DestroyWindow(dialog);
    }
    plain = q80_window(Q80_PLAIN, "Q80 plain", WS_OVERLAPPEDWINDOW, 40, 40, 460, 100, NULL);
    control = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 4, 4, 100,
                            16, plain, (HMENU) Q80_PATH_ID, q80_instance, NULL);
    probe_start("pwin");
    probe_set("w", plain);
    probe_set("st", control);
    probe_set("font", control != NULL ? (const void *) SendMessageA(control, WM_GETFONT, 0, 0)
                                      : NULL);
    probe_end();
    if (control != NULL) {
        q80_path_widths("win", plain, control);
    }
    DestroyWindow(plain);
}

/* ---- shfree ---------------------------------------------------------------------- */

static void q80_free_line(const char *tag, void *block)
{
    DWORD error;

    q80_arm();
    q80_shell_free(block);
    error = GetLastError();
    probe_start("shf");
    probe_str("f", tag);
    q80_error_value(error);
    probe_end();
}

static void q80_shfree_phase(void)
{
    Q80Malloc *allocator = NULL;
    LONG got;
    void *first;
    void *second;

    q80_phase("shfree");
    if (q80_shell_free == NULL) {
        q80_missing("shfree", "SHFree");
        return;
    }
    if (q80_get_malloc == NULL) {
        q80_missing("shm", "SHGetMalloc");
    } else {
        got = q80_get_malloc((void **) &allocator);
        probe_start("shm");
        probe_hex("r", (DWORD) got);
        probe_set("m", allocator);
        probe_end();
        if (got == 0 && allocator != NULL) {
            first = allocator->vtbl->Alloc(allocator, 64);
            probe_start("sha");
            probe_set("p", first);
            if (first != NULL) {
                probe_u32("sz", allocator->vtbl->GetSize(allocator, first));
                probe_s32("da", allocator->vtbl->DidAlloc(allocator, first));
            }
            probe_end();
            if (first != NULL) {
                q80_free_line("block", first);
                second = allocator->vtbl->Alloc(allocator, 64);
                probe_start("shr");
                probe_set("p", second);
                probe_u32("same", (DWORD) (second == first));
                probe_end();
                if (second != NULL) {
                    allocator->vtbl->Free(allocator, second);
                }
            }
            allocator->vtbl->Release(allocator);
        }
    }
    q80_free_line("null", NULL);
}

/* ---- rgcalls --------------------------------------------------------------------- */

static void q80_format_line(const char *tag, DWORD flags, const char *text, DWORD id,
                            DWORD *arguments)
{
    char *buffer = NULL;
    char *list = (char *) arguments;
    DWORD answer;
    DWORD error;

    q80_arm();
    answer = q80_format(flags, text, id, 0, (LPSTR) &buffer, 0, arguments != NULL ? &list : NULL);
    error = GetLastError();
    probe_start("fm");
    probe_str("f", tag);
    probe_u32("r", answer);
    q80_error_value(error);
    probe_set("b", buffer);
    if (buffer != NULL) {
        q80_text_fields(buffer, 2);
    }
    probe_end();
    if (buffer != NULL && lstrlenA(buffer) > 48) {
        probe_start("fm2");
        probe_str("f", tag);
        probe_str("tail", buffer + lstrlenA(buffer) - 24);
        probe_end();
    }
    if (buffer != NULL) {
        LocalFree((HLOCAL) buffer);
    }
}

static void q80_formats_all(void)
{
    static DWORD arguments[2];
    DWORD index;

    for (index = 0; index < sizeof(q80_formats) / sizeof(q80_formats[0]); index++) {
        arguments[0] = q80_formats[index].arguments[0];
        arguments[1] = q80_formats[index].arguments[1];
        if (lstrcmpA(q80_formats[index].tag, "str") == 0) {
            arguments[0] = (DWORD) "abc";
        } else if (lstrcmpA(q80_formats[index].tag, "two") == 0) {
            arguments[0] = (DWORD) "one";
            arguments[1] = (DWORD) "two";
        }
        q80_format_line(q80_formats[index].tag, FORMAT_MESSAGE_ALLOCATE_BUFFER |
                                                    FORMAT_MESSAGE_FROM_STRING,
                        q80_formats[index].text, 0, arguments);
    }
    for (index = 0; index < 300; index++) {
        q80_big[index] = (char) ('a' + index % 26);
    }
    q80_big[300] = '\0';
    arguments[0] = (DWORD) q80_big;
    q80_format_line("big", FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_STRING, "[%1]", 0,
                    arguments);
    for (index = 0; index < sizeof(q80_system_codes) / sizeof(q80_system_codes[0]); index++) {
        q80_format_line(q80_system_tags[index], FORMAT_MESSAGE_ALLOCATE_BUFFER |
                                                    FORMAT_MESSAGE_IGNORE_INSERTS |
                                                    FORMAT_MESSAGE_FROM_SYSTEM,
                        NULL, q80_system_codes[index], NULL);
    }
}

static void q80_computer_line(DWORD size)
{
    char buffer[40];
    DWORD in = size;
    DWORD changed = 0;
    DWORD index;
    BOOL answer;
    DWORD error;

    for (index = 0; index < sizeof(buffer); index++) {
        buffer[index] = 'Z';
    }
    q80_arm();
    answer = q80_computer(buffer, &size);
    error = GetLastError();
    for (index = 0; index < 20; index++) {
        if (buffer[index] != 'Z') {
            changed++;
        }
    }
    buffer[sizeof(buffer) - 1] = '\0';
    probe_start("gcn");
    probe_u32("in", in);
    probe_u32("r", (DWORD) answer);
    q80_error_value(error);
    probe_u32("out", size);
    probe_u32("chg", changed);
    probe_u32("nul", (DWORD) (answer && size < sizeof(buffer) && buffer[size] == '\0'));
    probe_end();
}

static void q80_animate_lines(void)
{
    HWND window;
    RECT from;
    RECT to;
    int how;

    window = q80_window(Q80_PLAIN, "Q80 animated", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 200, 240,
                        160, NULL);
    q80_pump(100);
    from.left = 20;
    from.top = 20;
    from.right = 60;
    from.bottom = 40;
    GetWindowRect(window, &to);
    for (how = 0; how <= 4; how++) {
        BOOL answer;
        DWORD error;
        DWORD start;

        q80_arm();
        start = GetTickCount();
        answer = q80_animate(window, how, &from, &to);
        error = GetLastError();
        probe_start("dar");
        probe_s32("ani", how);
        probe_u32("r", (DWORD) answer);
        q80_error_value(error);
        probe_u32("el", q80_bucket(GetTickCount() - start));
        probe_end();
    }
    DestroyWindow(window);
}

static void q80_print_line(const char *tag, DWORD flags, HWND owner)
{
    PRINTDLGA print;
    BOOL answer;
    DWORD extended;

    probe_zero(&print, sizeof(print));
    print.lStructSize = sizeof(print);
    print.hwndOwner = owner;
    print.Flags = flags;
    answer = q80_print(&print);
    extended = q80_dialog_error != NULL ? q80_dialog_error() : 0xFFFFFFFFUL;
    probe_start("pdl");
    probe_str("f", tag);
    probe_u32("sz", sizeof(print));
    probe_hex("fl", flags);
    probe_u32("r", (DWORD) answer);
    probe_hex("ext", extended);
    probe_set("dm", print.hDevMode);
    probe_set("dn", print.hDevNames);
    probe_set("dc", print.hDC);
    probe_end();
    if (print.hDevNames != NULL) {
        const DEVNAMES *names = (const DEVNAMES *) GlobalLock(print.hDevNames);

        if (names != NULL) {
            const char *base = (const char *) names;

            probe_start("pdn");
            probe_str("f", tag);
            probe_u32("def", names->wDefault);
            probe_u32("drv", (DWORD) lstrlenA(base + names->wDriverOffset));
            probe_u32("dev", (DWORD) lstrlenA(base + names->wDeviceOffset));
            probe_u32("port", (DWORD) lstrlenA(base + names->wOutputOffset));
            probe_end();
            GlobalUnlock(print.hDevNames);
        }
        GlobalFree(print.hDevNames);
    }
    if (print.hDevMode != NULL) {
        GlobalFree(print.hDevMode);
    }
    if (print.hDC != NULL) {
        DeleteDC(print.hDC);
    }
}

static void q80_rgcalls_phase(void)
{
    q80_phase("rgcalls");
    if (q80_format == NULL) {
        q80_missing("fm", "FormatMessageA");
    } else {
        q80_formats_all();
    }
    if (q80_computer == NULL) {
        q80_missing("gcn", "GetComputerNameA");
    } else {
        q80_computer_line(16);
        q80_computer_line(2);
        q80_computer_line(0);
    }
    if (q80_animate == NULL) {
        q80_missing("dar", "DrawAnimatedRects");
    } else {
        q80_animate_lines();
    }
    if (q80_print == NULL) {
        q80_missing("pdl", "PrintDlgA");
    } else {
        q80_print_line("quiet", PD_RETURNDEFAULT | PD_NOWARNING, NULL);
    }
}

/* ---- Q80RISK: the dialog reader and its guard ---------------------------------------- */

typedef struct Q80Seek
{
    HWND found;
    HWND skip;
} Q80Seek;

static int q80_is_dialog(HWND window)
{
    char name[16];

    if (!IsWindowVisible(window) || !q80_ours(window)) {
        return 0;
    }
    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0;
}

/* The topmost visible dialog box of this process other than @p skip. */
static BOOL CALLBACK q80_seek_one(HWND window, LPARAM parameter)
{
    Q80Seek *seek = (Q80Seek *) parameter;

    if (window != seek->skip && q80_is_dialog(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND q80_seek(HWND skip)
{
    Q80Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    EnumWindows((WNDENUMPROC) q80_seek_one, (LPARAM) &seek);
    return seek.found;
}

static BOOL CALLBACK q80_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q80_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        q80_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL to every dialog of this process, twice a second. */
static DWORD WINAPI q80_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q80_guard_stop) {
        Sleep(250);
        if (!q80_guard_stop && (long) (GetTickCount() - q80_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q80_guard_one, 0);
            Sleep(250);
        }
    }
    return 0;
}

static HANDLE q80_guard_start(DWORD ms)
{
    DWORD id;

    q80_guard_stop = 0;
    q80_guard_posts = 0;
    q80_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q80_guard, NULL, 0, &id);
}

static void q80_guard_end(HANDLE thread)
{
    q80_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

static void q80_control_lines(const char *tag, HWND dialog)
{
    static char text[128];
    HWND child;
    DWORD index = 0;

    for (child = GetWindow(dialog, GW_CHILD); child != NULL && index < 24;
         child = GetWindow(child, GW_HWNDNEXT)) {
        RECT rect;
        int button;

        q80_text[0] = '\0';
        GetClassNameA(child, q80_text, sizeof(q80_text));
        text[0] = '\0';
        GetWindowTextA(child, text, sizeof(text));
        button = lstrcmpiA(q80_text, "Button") == 0;
        GetWindowRect(child, &rect);
        MapWindowPoints(NULL, dialog, (POINT *) &rect, 2);
        probe_start("ctl");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_str("c", q80_text);
        probe_s32("id", (long) GetDlgCtrlID(child));
        probe_hex("st", (DWORD) GetWindowLongA(child, GWL_STYLE));
        probe_u32("v", (DWORD) (IsWindowVisible(child) != 0));
        probe_u32("en", (DWORD) (IsWindowEnabled(child) != 0));
        if (button) {
            probe_u32("chk", (DWORD) SendMessageA(child, BM_GETCHECK, 0, 0));
        }
        probe_rect("rc", &rect);
        probe_end();
        probe_start("ctlt");
        probe_str("f", tag);
        probe_u32("i", index);
        q80_text_fields(text, 3);
        probe_end();
        index++;
    }
}

static void q80_combo_lines(const char *tag, HWND dialog)
{
    static char text[260];
    HWND child;
    LRESULT count;
    LRESULT index;

    for (child = GetWindow(dialog, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q80_text[0] = '\0';
        GetClassNameA(child, q80_text, sizeof(q80_text));
        if (lstrcmpiA(q80_text, "ComboBox") == 0) {
            break;
        }
    }
    if (child == NULL) {
        probe_start("cbn");
        probe_str("f", tag);
        probe_str("combo", "none");
        probe_end();
        return;
    }
    count = SendMessageA(child, CB_GETCOUNT, 0, 0);
    probe_start("cbn");
    probe_str("f", tag);
    probe_s32("n", (long) count);
    probe_s32("sel", (long) SendMessageA(child, CB_GETCURSEL, 0, 0));
    probe_end();
    for (index = 0; index < count && index < 26; index++) {
        LRESULT length = SendMessageA(child, CB_GETLBTEXTLEN, (WPARAM) index, 0);

        text[0] = '\0';
        if (length >= 0 && length < (LRESULT) sizeof(text)) {
            SendMessageA(child, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
        }
        probe_start("cbi");
        probe_str("f", tag);
        probe_s32("i", (long) index);
        q80_text_fields(text, 2);
        probe_end();
    }
    text[0] = '\0';
    GetWindowTextA(child, text, sizeof(text));
    probe_start("cbe");
    probe_str("f", tag);
    q80_text_fields(text, 2);
    probe_end();
}

static void q80_dialog_lines(const char *tag, HWND dialog)
{
    RECT rect;
    HWND owner = GetWindow(dialog, GW_OWNER);
    HWND focus = GetFocus();
    HWND front = GetForegroundWindow();
    LRESULT defid = SendMessageA(dialog, DM_GETDEFID, 0, 0);

    q80_text[0] = '\0';
    GetWindowTextA(dialog, q80_text, sizeof(q80_text));
    GetWindowRect(dialog, &rect);
    probe_start("dlg");
    probe_str("f", tag);
    probe_str("t", q80_text);
    probe_rect("rc", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(dialog, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(dialog, GWL_EXSTYLE));
    probe_end();
    q80_name[0] = '\0';
    if (owner != NULL) {
        GetClassNameA(owner, q80_name, sizeof(q80_name));
    }
    probe_start("dlgo");
    probe_str("f", tag);
    probe_window("own", owner);
    probe_str("oc", owner != NULL ? q80_name : "-");
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_hex("def", (DWORD) defid);
    probe_str("fg", front == dialog   ? "dlg"
                    : front == NULL ? "null"
                    : q80_ours(front) ? "ours"
                                      : "other");
    probe_end();
    q80_control_lines(tag, dialog);
}

/*
 * Reads the first dialog that comes up, shoots it, and posts it IDCANCEL. It
 * answers an int, as the 1994 headers' TIMERPROC has it; nothing reads it.
 */
static int CALLBACK q80_box_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND dialog;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q80_dialog_done || q80_in_tick) {
        return 0;
    }
    q80_in_tick = 1;
    q80_dialog_ticks++;
    dialog = q80_seek(NULL);
    if (dialog != NULL) {
        q80_dialog_seen = dialog;
        q80_dialog_lines(q80_dialog_tag, dialog);
        q80_combo_lines(q80_dialog_tag, dialog);
        probe_shot(q80_shot_name, 0);
        q80_dialog_done = 1;
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
    } else if (q80_dialog_ticks >= Q80_TICKS_MAX) {
        q80_dialog_done = 1;
    }
    q80_in_tick = 0;
    return 0;
}

static void q80_reader_start(const char *tag, const char *shot, TIMERPROC tick)
{
    q80_dialog_tag = tag;
    q80_shot_name = shot;
    q80_dialog_seen = NULL;
    q80_dialog_ticks = 0;
    q80_dialog_done = 0;
    q80_in_tick = 0;
    SetTimer(q80_owner, Q80_TIMER, Q80_TICK_MS, tick);
}

static void q80_reader_end(const char *tag, DWORD answer, DWORD error, HANDLE guard)
{
    KillTimer(q80_owner, Q80_TIMER);
    q80_guard_end(guard);
    probe_start("ret");
    probe_str("f", tag);
    probe_hex("r", answer);
    q80_error_value(error);
    probe_u32("seen", (DWORD) (q80_dialog_seen != NULL));
    probe_u32("ticks", q80_dialog_ticks);
    probe_u32("guard", (DWORD) q80_guard_posts);
    probe_u32("left", (DWORD) (q80_seek(NULL) != NULL));
    probe_end();
}

static void q80_run_case(const char *tag, const char *shot, HWND owner, const char *title)
{
    HANDLE guard;
    DWORD answer;
    DWORD error;

    if (q80_run_dialog == NULL) {
        q80_missing("run", "RunFileDlg");
        return;
    }
    SetForegroundWindow(q80_owner);
    q80_pump(100);
    guard = q80_guard_start(Q80_GUARD_MS);
    q80_reader_start(tag, shot, q80_box_tick);
    q80_arm();
    answer = q80_run_dialog(owner, NULL, NULL, title, NULL, 0);
    error = GetLastError();
    q80_reader_end(tag, answer, error, guard);
}

static void q80_run_phase(void)
{
    char directory[MAX_PATH];
    char windows[MAX_PATH];

    q80_phase("run");
    q80_mru("before");
    directory[0] = '\0';
    GetCurrentDirectoryA(sizeof(directory), directory);
    windows[0] = '\0';
    GetWindowsDirectoryA(windows, sizeof(windows));
    /* TASKMAN starts its Run dialog from the Windows directory. */
    SetCurrentDirectoryA(windows);
    q80_run_case("tm", "Q80RTM", q80_owner, "Run Application");
    q80_run_case("nt", "Q80RNT", q80_owner, NULL);
    q80_run_case("no", "Q80RNO", NULL, "Run Application");
    SetCurrentDirectoryA(directory);
    q80_mru("after");
}

/* ---- Q80RISK: icons on the desktop ---------------------------------------------- */

static char q80_icon_classes[3][25];

static BOOL CALLBACK q80_other_icon(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsIconic(window) && IsWindowVisible(window) && !q80_ours(window)) {
        if (*count < 3) {
            q80_icon_classes[*count][0] = '\0';
            GetClassNameA(window, q80_icon_classes[*count], sizeof(q80_icon_classes[0]));
        }
        (*count)++;
    }
    return TRUE;
}

static void q80_icon_rect(const char *tag, const char *name, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    probe_start("aicw");
    probe_str("f", tag);
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_u32("i", (DWORD) (IsIconic(window) != 0));
    probe_end();
}

static void q80_iconic_phase(void)
{
    DWORD count = 0;
    HWND first;
    HWND second;
    UINT answer;
    DWORD error;

    q80_phase("aic");
    EnumWindows((WNDENUMPROC) q80_other_icon, (LPARAM) &count);
    if (count != 0) {
        probe_start("aicskip");
        probe_u32("n", count);
        probe_str("c0", q80_icon_classes[0]);
        probe_str("c1", count > 1 ? q80_icon_classes[1] : "-");
        probe_str("c2", count > 2 ? q80_icon_classes[2] : "-");
        probe_end();
        return;
    }
    if (q80_iconic == NULL) {
        q80_missing("aic", "ArrangeIconicWindows");
        return;
    }
    first = q80_window(Q80_PLAIN, "Q80 i1", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 160, 100,
                       NULL);
    second = q80_window(Q80_PLAIN, "Q80 i2", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 160, 100,
                        NULL);
    ShowWindow(first, SW_SHOWMINNOACTIVE);
    ShowWindow(second, SW_SHOWMINNOACTIVE);
    SetWindowPos(first, NULL, 300, 200, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(second, NULL, 60, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q80_pump(100);
    q80_icon_rect("pre", "i1", first);
    q80_icon_rect("pre", "i2", second);
    q80_arm();
    answer = q80_iconic(GetDesktopWindow());
    error = GetLastError();
    q80_pump(150);
    probe_start("aic");
    probe_u32("r", answer);
    q80_error_value(error);
    probe_end();
    q80_icon_rect("post", "i1", first);
    q80_icon_rect("post", "i2", second);
    DestroyWindow(second);
    DestroyWindow(first);
}

/* ---- Q80RISK: the default printer's warning --------------------------------------------- */

static void q80_print_phase(void)
{
    PRINTDLGA print;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    q80_phase("pdef");
    if (q80_print == NULL) {
        q80_missing("pdef", "PrintDlgA");
        return;
    }
    probe_zero(&print, sizeof(print));
    print.lStructSize = sizeof(print);
    print.hwndOwner = q80_owner;
    print.Flags = PD_RETURNDEFAULT;
    SetForegroundWindow(q80_owner);
    q80_pump(100);
    guard = q80_guard_start(Q80_GUARD_MS);
    q80_reader_start("pd", "Q80PD", q80_box_tick);
    q80_arm();
    answer = q80_print(&print);
    error = GetLastError();
    extended = q80_dialog_error != NULL ? q80_dialog_error() : 0xFFFFFFFFUL;
    q80_reader_end("pd", (DWORD) answer, error, guard);
    probe_start("pdr");
    probe_hex("ext", extended);
    probe_set("dm", print.hDevMode);
    probe_set("dn", print.hDevNames);
    probe_end();
    if (print.hDevNames != NULL) {
        GlobalFree(print.hDevNames);
    }
    if (print.hDevMode != NULL) {
        GlobalFree(print.hDevMode);
    }
}

/* ---- Q80RISK: Shut Down, the very last case ----------------------------------------- */

static void q80_fake_line(const char *tag)
{
    HWND fake = FindWindowA(Q80_FAKE, NULL);
    RECT rect;

    probe_start("xfd");
    probe_str("f", tag);
    probe_set("r", fake);
    if (fake != NULL) {
        GetWindowRect(fake, &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(fake) != 0));
        probe_u32("own", (DWORD) q80_ours(fake));
        probe_rect("rc", &rect);
        probe_hex("st", (DWORD) GetWindowLongA(fake, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(fake, GWL_EXSTYLE));
    }
    probe_end();
}

/*
 * Reads Shut Down Windows, shoots the dimmed screen, calls ExitWindowsDialog
 * again from inside (it should find its own fake desktop and return), then
 * posts IDCANCEL. Should the nested call open a box of its own after all,
 * this timer runs again inside its loop and cancels that box first.
 */
static int CALLBACK q80_exit_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND dialog;
    DWORD start;
    DWORD answer;
    DWORD elapsed;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q80_nesting) {
        dialog = q80_seek(q80_first_dialog);
        if (dialog != NULL && !q80_nested_dialog) {
            q80_nested_dialog = 1;
            PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        }
        return 0;
    }
    if (q80_dialog_done || q80_in_tick) {
        return 0;
    }
    q80_in_tick = 1;
    q80_dialog_ticks++;
    dialog = q80_seek(NULL);
    if (dialog != NULL) {
        q80_dialog_seen = dialog;
        q80_first_dialog = dialog;
        q80_fake_line("up");
        q80_dialog_lines("x", dialog);
        probe_shot("Q80X1", 0);
        q80_nesting = 1;
        start = GetTickCount();
        answer = q80_exit_dialog(q80_owner);
        elapsed = GetTickCount() - start;
        q80_nesting = 0;
        probe_start("xnest");
        probe_hex("r", answer);
        probe_u32("el", q80_bucket(elapsed));
        probe_u32("box", (DWORD) q80_nested_dialog);
        probe_u32("still", (DWORD) (IsWindow(dialog) != 0));
        probe_end();
        q80_dialog_done = 1;
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
    } else if (q80_dialog_ticks >= Q80_TICKS_MAX) {
        q80_dialog_done = 1;
    }
    q80_in_tick = 0;
    return 0;
}

static void q80_exit_phase(void)
{
    HANDLE guard;
    DWORD answer;
    DWORD error;
    DWORD start;
    DWORD elapsed;

    q80_phase("exit");
    if (q80_exit_dialog == NULL) {
        q80_missing("exit", "ExitWindowsDialog");
        return;
    }
    q80_fake_line("before");
    SetForegroundWindow(q80_owner);
    q80_pump(100);
    q80_nested_dialog = 0;
    q80_first_dialog = NULL;
    guard = q80_guard_start(Q80_GUARD_MS);
    q80_reader_start("x", "Q80X1", q80_exit_tick);
    q80_arm();
    start = GetTickCount();
    answer = q80_exit_dialog(q80_owner);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    q80_reader_end("x", answer, error, guard);
    probe_start("xret");
    probe_u32("el", q80_bucket(elapsed));
    probe_end();
    q80_pump(300);
    q80_fake_line("after");
    probe_shot("Q80X2", 0);
}

static void q80_risky(void)
{
    q80_phase("risky");
    q80_owner = q80_window(Q80_PLAIN, "Q80 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 150, 240,
                           120, NULL);
    probe_name_window(q80_owner, "ow");
    probe_start("owner");
    probe_set("w", q80_owner);
    probe_end();
    if (q80_owner == NULL) {
        return;
    }
    q80_pump(100);
    if (!q80_too_late("run", Q80_LATE_MS)) {
        q80_run_phase();
    }
    if (!q80_too_late("aic", Q80_LATE_MS)) {
        q80_iconic_phase();
    }
    if (!q80_too_late("pdef", Q80_LATE_MS)) {
        q80_print_phase();
    }
    /* Last: a wrong answer here ends the session, and nothing may come after it. */
    if (!q80_too_late("exit", Q80_LAST_LATE_MS)) {
        q80_exit_phase();
    }
    DestroyWindow(q80_owner);
}

/* ---- the entry -------------------------------------------------------------------- */

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q80_started = GetTickCount();
    q80_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q80_KID)) {
        q80_kid(probe_argument_hex(Q80_KID));
    }
    if (probe_has_argument(Q80_RISKY)) {
        q80_id = Q80_RISK_ID;
        q80_risky_mode = 1;
    }
    probe_begin(q80_id);
    probe_in_init(q80_id);
    probe_env("start");
    q80_bind();
    q80_register_all();
    if (q80_risky_mode) {
        q80_risky();
    } else {
        q80_ord();
        q80_state();
        if (!q80_too_late("smto", Q80_LATE_MS)) {
            q80_smto_phase();
        }
        if (!q80_too_late("close", Q80_LATE_MS)) {
            q80_close_phase();
        }
        /* The other thread outlives smto for close's sake, and goes whatever ran. */
        q80_thread_end(&q80_other);
        if (!q80_too_late("arrange", Q80_LATE_MS)) {
            q80_arrange_phase();
        }
        if (!q80_too_late("hook", Q80_LATE_MS)) {
            q80_hook_phase();
        }
        if (!q80_too_late("path", Q80_LATE_MS)) {
            q80_path_phase();
        }
        if (!q80_too_late("shfree", Q80_LATE_MS)) {
            q80_shfree_phase();
        }
        if (!q80_too_late("rgcalls", Q80_LATE_MS)) {
            q80_rgcalls_phase();
        }
    }
    q80_phase_end();
    probe_env("end");
    probe_finish();
}
