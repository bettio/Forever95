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
 * The system calls Windows 95's REGEDIT and the shell's folders lean on that
 * no earlier probe answered. Two entries share this program, each with its
 * own trace and every phase announced on a "phase" line:
 *
 *   Q98REG (/reg), among the probes that change nothing:
 *     - lock: LockWindowUpdate on a window with a child, beside another
 *       window: the answers for a second window, the same one again, NULL,
 *       a bad handle, the desktop, a window destroyed while locked and a call
 *       from another thread; while locked, what GetDC, GetDCEx with and
 *       without DCX_LOCKWINDOWUPDATE, GetWindowDC, the child's GetDC, the
 *       other window's GetDC, the screen's and the desktop's
 *       DCX_LOCKWINDOWUPDATE DC clip to and draw (pixels read back from the
 *       screen into this program's own memory DC); InvalidateRect while
 *       locked; the update regions and paints that the unlock brings;
 *     - ctl: DefWindowProcA's and DefDlgProcA's answers to the seven
 *       WM_CTLCOLOR messages, on a plain window and on dialogs with and
 *       without DS_3DLOOK: the brush named against GetSysColorBrush, the
 *       stock objects and the class-brush values, and the DC's colours and
 *       background mode afterwards;
 *     - drag: DragQueryFileA, DragQueryPoint and DragFinish on DROPFILES
 *       blocks of this program's own: moveable, fixed and shared, a
 *       non-client drop, the 16-bit layout (pFiles 8), wide strings, a list
 *       far from the header and an empty one; counts, lengths, copies cut at
 *       5, 1 and 0 characters, an index past the end, the point, the lock
 *       count, and the handle after DragFinish;
 *     - fexe: FindExecutableA(""), which Windows 95 answered with 42 and
 *       C:\WINDOWS\COMMAND.com (Q93FEXE), with COMSPEC changed and removed,
 *       the current folder changed, lpDirectory empty, set and ending in a
 *       backslash, PATH changed and removed, folders beside files of each
 *       program extension, and a name of one space.
 *   Q98BFF (/bff), last of all: SHBrowseForFolderA, each time in a child of
 *     its own (this program with /q98bk), which a timer, a guard thread that
 *     ends it and at last this process's TerminateProcess end: the folder
 *     form under owners at three places and with none (the dialog's place,
 *     and the callback's order, twice under one owner);
 *     BFFM_SETSTATUSTEXTA without BIF_STATUSTEXT; BIF_STATUSTEXT with
 *     BFFM_ENABLEOK both ways and BFFM_SETSELECTIONA to a missing folder and
 *     to C:\WINDOWS (shot BF04); and the OK path: BFFM_SETSELECTIONA to
 *     C:\W95T from BFFM_INITIALIZED, OK pressed (shot BF03), the pidl's
 *     bytes, the display name, iImage and SHGetPathFromIDListA.
 *
 * What matters most here: whether a pFiles whose low word is 8 is taken for
 * the 16-bit layout, whether fWide counts, what length is answered for a
 * string copied in part, whether FindExecutableA looks in lpDirectory and
 * leaves the current folder as it was, and whether a status text is taken
 * without BIF_STATUSTEXT. No NULL drop handle is asked, since it may end the
 * program.
 *
 * Every call this project's kernel may lack is taken with GetProcAddress,
 * SHFree by its ordinal. Lines of the children are written while this
 * process waits for them, never a verdict; their pictures stay in the guest.
 * LockWindowUpdate(NULL) is called at the end of every path that locked.
 * The work folder C:\W95T\TMP\Q98F is removed and PATH, COMSPEC and the
 * current folder are put back after every case; nothing else is changed.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q98_REG_ID "Q98REG"
#define Q98_BFF_ID "Q98BFF"
#define Q98_REG "/reg"
#define Q98_BFF "/bff"
#define Q98_KID "/q98bk"
#define Q98_CODE 0x98000000UL
#define Q98_SENTINEL 0x9898UL
#define Q98_KEPT_INDEX 0x5A5A5A5AL
#define Q98_TMP "C:\\W95T\\TMP"
#define Q98_FW "C:\\W95T\\TMP\\Q98F"
#define Q98_LOCK_CLASS "W95T_Q98L"
#define Q98_OWNER_CLASS "W95T_Q98O"
#define Q98_TEXT 64
#define Q98_ENV_CAP 1200
#define Q98_PAINTS 12

/* Past this a phase or a child is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q98_LATE_MS 30000UL
#define Q98_KID_MS 9000UL
#define Q98_GUARD_MS 6000UL
#define Q98_GUARD_END_MS 3000UL
#define Q98_TICK_MS 400
#define Q98_TICKS_MAX 15
#define Q98_TIMER 0x98

/* The kids of /bff, by role. */
#define Q98_BK_OWN0 1
#define Q98_BK_OWN0B 2
#define Q98_BK_OWN60 3
#define Q98_BK_OWN400 4
#define Q98_BK_NONE 5
#define Q98_BK_OK 6
#define Q98_BK_FLAGS 7
#define Q98_BK_ROLES 7

/* The browse dialog's names, which the 1994 headers predate. */
#define Q98_BIF_RETURNONLYFSDIRS 0x0001
#define Q98_BIF_STATUSTEXT 0x0004
#define Q98_BFFM_INITIALIZED 1
#define Q98_BFFM_SELCHANGED 2
#define Q98_BFFM_SETSTATUSTEXTA (WM_USER + 100)
#define Q98_BFFM_ENABLEOK (WM_USER + 101)
#define Q98_BFFM_SETSELECTIONA (WM_USER + 102)
#define Q98_ID_STATUS 14147
#define Q98_TVM_GETNEXTITEM 0x110A
#define Q98_TVM_GETITEMA 0x110C
#define Q98_TVM_GETCOUNT 0x1105
#define Q98_TVGN_PARENT 3
#define Q98_TVGN_CARET 9
#define Q98_TVIF_TEXT 0x0001
#define Q98_TVIF_STATE 0x0008
#define Q98_TVIF_CHILDREN 0x0040

#ifndef DS_3DLOOK
#define DS_3DLOOK 0x0004L
#endif
#ifndef DCX_LOCKWINDOWUPDATE
#define DCX_LOCKWINDOWUPDATE 0x00000400L
#endif

/* FindExecutableA's environment changes, one per case. */
#define Q98_ENV_NONE 0
#define Q98_ENV_SPEC 1
#define Q98_ENV_NOSPEC 2
#define Q98_ENV_PATH 3
#define Q98_ENV_NOPATH 4

/* The DROPFILES layouts. */
#define Q98_DROP_STD 0
#define Q98_DROP_NC 1
#define Q98_DROP_WORD 2
#define Q98_DROP_WIDE 3
#define Q98_DROP_FAR 4
#define Q98_DROP_EMPTY 5

typedef BOOL(WINAPI *Q98LockUpdate)(HWND window);
typedef UINT(WINAPI *Q98DragQueryFile)(HANDLE drop, UINT index, LPSTR file, UINT size);
typedef BOOL(WINAPI *Q98DragQueryPoint)(HANDLE drop, POINT *point);
typedef void(WINAPI *Q98DragFinish)(HANDLE drop);
typedef HINSTANCE(WINAPI *Q98FindExecutable)(LPCSTR file, LPCSTR directory, LPSTR result);
typedef int(CALLBACK *Q98BrowseCallback)(HWND window, UINT message, LPARAM lparam, LPARAM data);
typedef void(WINAPI *Q98Free)(void *memory);
typedef BOOL(WINAPI *Q98PathFromList)(const void *list, LPSTR path);

typedef struct Q98BrowseInfo
{
    HWND hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    UINT ulFlags;
    Q98BrowseCallback lpfn;
    LPARAM lParam;
    int iImage;
} Q98BrowseInfo;

typedef void *(WINAPI *Q98Browse)(Q98BrowseInfo *info);

typedef struct Q98TvItem
{
    UINT mask;
    LPARAM hItem;
    UINT state;
    UINT stateMask;
    char *pszText;
    int cchTextMax;
    int iImage;
    int iSelectedImage;
    int cChildren;
    LPARAM lParam;
} Q98TvItem;

typedef struct Q98ShellBind
{
    FARPROC *slot;
    const char *name;
    DWORD ordinal;
} Q98ShellBind;

typedef struct Q98Paint
{
    HWND window;
    int locked;
    RECT painted;
    int clip_kind;
    RECT clip;
    BOOL erase;
} Q98Paint;

typedef struct Q98Drop
{
    const char *label;
    UINT flags;
    DWORD form;
} Q98Drop;

typedef struct Q98Fexe
{
    const char *label;
    const char *file;
    const char *directory;
    const char *current;
    DWORD env;
} Q98Fexe;

typedef struct Q98Seek
{
    HWND found;
    HWND skip;
} Q98Seek;

typedef struct Q98Role
{
    const char *label;
    int owned;
    long x;
    long y;
    UINT flags;
} Q98Role;

/* ---- bindings and tables -------------------------------------------------------------- */

static Q98LockUpdate q98_lock;
static Q98DragQueryFile q98_drag_query;
static Q98DragQueryPoint q98_drag_point;
static Q98DragFinish q98_drag_finish;
static Q98FindExecutable q98_find_executable;
static Q98Browse q98_browse;
static Q98PathFromList q98_path_of;
static Q98Free q98_shfree;

/* SHELL32 as Windows 95 numbers it; SHFree has no name there. */
static const Q98ShellBind q98_shell_binds[7] = {
    {(FARPROC *) &q98_drag_query, "DragQueryFileA", 50},
    {(FARPROC *) &q98_drag_point, "DragQueryPoint", 76},
    {(FARPROC *) &q98_drag_finish, "DragFinish", 42},
    {(FARPROC *) &q98_find_executable, "FindExecutableA", 186},
    {(FARPROC *) &q98_browse, "SHBrowseForFolderA", 209},
    {(FARPROC *) &q98_path_of, "SHGetPathFromIDListA", 222},
    {(FARPROC *) &q98_shfree, NULL, 195},
};

static const UINT q98_ctl_messages[7] = {0x0132, 0x0133, 0x0134, 0x0135, 0x0136, 0x0137, 0x0138};
static const char *const q98_ctl_names[7] = {"mbox", "edit", "lbox", "btn", "dlg", "sbar", "stat"};

/* The system colours a WM_CTLCOLOR answer is read against. */
static const int q98_colour_indexes[6] = {COLOR_SCROLLBAR, COLOR_WINDOW, COLOR_WINDOWTEXT,
                                          COLOR_BTNFACE, COLOR_BTNTEXT, COLOR_BTNHIGHLIGHT};
static const char *const q98_colour_keys[6] = {"c0", "c5", "c8", "c15", "c18", "c20"};

static const Q98Drop q98_drops[8] = {
    {"std", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_STD},
    {"fixed", GMEM_FIXED | GMEM_ZEROINIT, Q98_DROP_STD},
    {"share", GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, Q98_DROP_STD},
    {"nc", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_NC},
    {"word", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_WORD},
    {"wide", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_WIDE},
    {"far", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_FAR},
    {"empty", GMEM_MOVEABLE | GMEM_ZEROINIT, Q98_DROP_EMPTY},
};

/*
 * Each case's folder beside a file of a program extension: if the empty name
 * resolves to a searched folder's own name plus an extension, as COMMAND.com
 * suggests (C:\WINDOWS\COMMAND on the path), each answer names that file.
 */
static const Q98Fexe q98_fexes[15] = {
    {"base", "", NULL, "C:\\W95T", Q98_ENV_NONE},
    {"emptydir", "", "", "C:\\W95T", Q98_ENV_NONE},
    {"dirw", "", Q98_FW, "C:\\W95T", Q98_ENV_NONE},
    {"spec", "", NULL, "C:\\W95T", Q98_ENV_SPEC},
    {"nospec", "", NULL, "C:\\W95T", Q98_ENV_NOSPEC},
    {"cur", "", NULL, Q98_FW "\\CUR", Q98_ENV_NONE},
    {"lpdir", "", Q98_FW "\\DIRX", "C:\\W95T", Q98_ENV_NONE},
    {"lpslash", "", Q98_FW "\\DIRX\\", "C:\\W95T", Q98_ENV_NONE},
    {"both", "", Q98_FW "\\DIRX", Q98_FW "\\CUR", Q98_ENV_NONE},
    {"path", "", NULL, "C:\\W95T", Q98_ENV_PATH},
    {"nopath", "", NULL, "C:\\W95T", Q98_ENV_NOPATH},
    {"o1", "", Q98_FW "\\O1", "C:\\W95T", Q98_ENV_NONE},
    {"o2", "", Q98_FW "\\O2", "C:\\W95T", Q98_ENV_NONE},
    {"o3", "", Q98_FW "\\O3", "C:\\W95T", Q98_ENV_NONE},
    {"space", " ", NULL, "C:\\W95T", Q98_ENV_NONE},
};

static const char *const q98_fexe_folders[6] = {"CUR", "DIRX", "PTH", "O1", "O2", "O3"};
static const char *const q98_fexe_files[14] = {
    "CUR.COM", "DIRX.BAT", "PTH.EXE", "PTH.COM", "SPEC.COM", "O1.PIF", "O1.COM",
    "O1.EXE",  "O1.BAT",   "O2.COM",  "O2.EXE",  "O2.BAT",   "O3.EXE", "O3.BAT",
};

static const Q98Role q98_roles[Q98_BK_ROLES + 1] = {
    {"-", 0, 0, 0, 0},
    {"own0a", 1, 0, 0, Q98_BIF_RETURNONLYFSDIRS},
    {"own0b", 1, 0, 0, Q98_BIF_RETURNONLYFSDIRS},
    {"own60", 1, 60, 40, Q98_BIF_RETURNONLYFSDIRS},
    {"own400", 1, 400, 300, Q98_BIF_RETURNONLYFSDIRS},
    {"none", 0, 60, 40, Q98_BIF_RETURNONLYFSDIRS},
    {"ok", 1, 60, 40, Q98_BIF_RETURNONLYFSDIRS | Q98_BIF_STATUSTEXT},
    {"flags", 1, 60, 40, Q98_BIF_RETURNONLYFSDIRS | Q98_BIF_STATUSTEXT},
};

/* ---- state ------------------------------------------------------------------------------- */

static const char *q98_id = Q98_REG_ID;
static HINSTANCE q98_instance;
static HMODULE q98_shell;
static DWORD q98_started;
static const char *q98_phase_name;
static DWORD q98_phase_start;
static char q98_start_folder[MAX_PATH];
static char q98_text[Q98_TEXT];
static char q98_path[MAX_PATH];
static char q98_result[MAX_PATH];
static char q98_saved_path[Q98_ENV_CAP];
static char q98_saved_spec[MAX_PATH];
static char q98_new_path[Q98_ENV_CAP];
static DWORD q98_had_path;
static DWORD q98_had_spec;
static BYTE q98_drop[256];

static HWND q98_lock_l;
static HWND q98_lock_c;
static HWND q98_lock_n;
static HWND q98_lock_x;
static HDC q98_pixel_dc;
static HBITMAP q98_pixel_bitmap;
static HGDIOBJ q98_pixel_old;
static HBRUSH q98_teal;
static int q98_locked_now;
static Q98Paint q98_paints[Q98_PAINTS];
static DWORD q98_paint_count;
static DWORD q98_erases;
static volatile BOOL q98_thread_other;
static volatile DWORD q98_thread_other_error;
static volatile BOOL q98_thread_unlock;
static volatile DWORD q98_thread_unlock_error;

static DWORD q98_role;
static HWND q98_bf_owner;
static HWND q98_bf_dialog;
static int q98_bf_done;
static int q98_bf_in_tick;
static DWORD q98_bf_ticks;
static DWORD q98_bf_init_tick;
static char q98_bf_order[24];
static DWORD q98_bf_order_count;
static DWORD q98_bf_selections;
static char q98_bf_selected[4][MAX_PATH];
static LRESULT q98_bf_answers[3];
static BOOL q98_bf_ok_states[2];
static HWND q98_bf_boxes[4];
static DWORD q98_bf_box_rounds[4];
static DWORD q98_bf_box_count;
static volatile LONG q98_guard_stop;
static volatile DWORD q98_guard_until;
static volatile LONG q98_guard_posts;

/* ---- helpers -------------------------------------------------------------------------- */

static void q98_arm(void)
{
    SetLastError(Q98_SENTINEL);
}

static void q98_err(const char *key, DWORD error)
{
    if (error == Q98_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q98_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void q98_phase_end(void)
{
    if (q98_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q98_phase_name);
    probe_u32("el", (GetTickCount() - q98_phase_start + 250) / 500);
    probe_end();
    q98_phase_name = NULL;
}

static void q98_phase(const char *name)
{
    q98_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q98_phase_name = name;
    q98_phase_start = GetTickCount();
}

static int q98_too_late(const char *phase)
{
    if (GetTickCount() - q98_started < Q98_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q98_pump(DWORD ms)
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

static DWORD q98_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q98_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q98_join(char *to, const char *folder, const char *name)
{
    DWORD length;

    q98_copy(to, folder, MAX_PATH);
    length = q98_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
        length++;
    }
    q98_copy(to + length, name, MAX_PATH - length);
}

static int q98_same_prefix(const char *text, const char *prefix)
{
    DWORD index;

    for (index = 0; prefix[index] != '\0'; index++) {
        char a = text[index];
        char b = prefix[index];

        if (a >= 'a' && a <= 'z') {
            a = (char) (a - 'a' + 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b = (char) (b - 'a' + 'A');
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

/* A path as Q93FEXE prints one: the work folder as "@" whatever its case. */
static void q98_path_text(const char *key, const char *path)
{
    char shown[MAX_PATH];

    if (q98_same_prefix(path, Q98_FW)) {
        shown[0] = '@';
        q98_copy(shown + 1, path + q98_length(Q98_FW), sizeof(shown) - 1);
    } else {
        q98_copy(shown, path, sizeof(shown));
    }
    probe_short_text(key, shown[0] != '\0' ? shown : "-");
}

static void q98_fill(char *buffer, DWORD size, char value)
{
    DWORD index;

    for (index = 0; index + 1 < size; index++) {
        buffer[index] = value;
    }
    buffer[size - 1] = '\0';
}

static void q98_register(const char *name, WNDPROC procedure, HBRUSH background)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = q98_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = background;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

static int q98_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static void q98_bind(int quiet)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    q98_lock = user != NULL ? (Q98LockUpdate) GetProcAddress(user, "LockWindowUpdate") : NULL;
    q98_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < 7; index++) {
        const Q98ShellBind *bind = &q98_shell_binds[index];

        *bind->slot = NULL;
        if (q98_shell != NULL && bind->name != NULL) {
            *bind->slot = GetProcAddress(q98_shell, bind->name);
        }
        if (q98_shell != NULL && *bind->slot == NULL) {
            *bind->slot = GetProcAddress(q98_shell, (LPCSTR) bind->ordinal);
        }
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->name != NULL ? bind->name : "#195";
            }
            missing++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_str("lock", q98_lock != NULL ? "s" : "0");
    probe_str("shell", q98_shell != NULL ? "s" : "0");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
}

/* What kind of program Windows 95 takes this for: its own PE header's versions. */
static void q98_pe_line(void)
{
    const BYTE *image = (const BYTE *) q98_instance;
    const BYTE *optional = image + *(const DWORD *) (image + 0x3C) + 24;

    probe_start("pe");
    probe_u32("os", *(const WORD *) (optional + 40));
    probe_u32("osm", *(const WORD *) (optional + 42));
    probe_u32("sub", *(const WORD *) (optional + 48));
    probe_u32("subm", *(const WORD *) (optional + 50));
    probe_end();
}

/* ---- Q98REG: LockWindowUpdate --------------------------------------------------------- */

static const char *q98_lock_name(HWND window)
{
    if (window == q98_lock_l) {
        return "L";
    }
    if (window == q98_lock_c) {
        return "C";
    }
    if (window == q98_lock_n) {
        return "N";
    }
    if (window == q98_lock_x) {
        return "X";
    }
    return "o";
}

static LRESULT CALLBACK q98_lock_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;
    RECT clip;
    int kind;

    if (message == WM_ERASEBKGND) {
        q98_erases++;
    }
    if (message == WM_PAINT) {
        BeginPaint(window, &paint);
        kind = GetClipBox(paint.hdc, &clip);
        if (q98_paint_count < Q98_PAINTS) {
            Q98Paint *record = &q98_paints[q98_paint_count];

            record->window = window;
            record->locked = q98_locked_now;
            record->painted = paint.rcPaint;
            record->clip_kind = kind;
            record->clip = clip;
            record->erase = paint.fErase;
        }
        q98_paint_count++;
        FillRect(paint.hdc, &paint.rcPaint, q98_teal);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The paints since the last call, then forgotten. */
static void q98_paint_lines(const char *step)
{
    DWORD index;

    probe_start("pts");
    probe_str("s", step);
    probe_u32("n", q98_paint_count);
    probe_u32("er", q98_erases);
    probe_end();
    for (index = 0; index < q98_paint_count && index < Q98_PAINTS; index++) {
        const Q98Paint *record = &q98_paints[index];

        probe_start("pt");
        probe_str("s", step);
        probe_str("w", q98_lock_name(record->window));
        probe_u32("lk", (DWORD) record->locked);
        probe_rect("rp", &record->painted);
        probe_s32("ct", record->clip_kind);
        probe_rect("cb", &record->clip);
        probe_u32("fe", (DWORD) record->erase);
        probe_end();
    }
    q98_paint_count = 0;
    q98_erases = 0;
}

/* A pixel of the screen, copied into this program's own memory DC and read there. */
static COLORREF q98_screen_pixel(long x, long y)
{
    HDC screen = GetDC(NULL);
    COLORREF colour = CLR_INVALID;

    if (screen != NULL && q98_pixel_dc != NULL &&
        BitBlt(q98_pixel_dc, 0, 0, 1, 1, screen, x, y, SRCCOPY)) {
        colour = GetPixel(q98_pixel_dc, 0, 0);
    }
    if (screen != NULL) {
        ReleaseDC(NULL, screen);
    }
    return colour;
}

static COLORREF q98_client_pixel(HWND window, long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    return q98_screen_pixel(point.x, point.y);
}

/*
 * The spots each DC drew on, in the client of L unless named: l1 GetDC, l2
 * GetDCEx with DCX_LOCKWINDOWUPDATE, l3 GetDCEx without, l4 GetWindowDC, l5
 * the screen's DC, l6 the desktop's DCX_LOCKWINDOWUPDATE DC, c1 the child's
 * GetDC, n1 the other window's.
 */
static void q98_pixel_lines(const char *step)
{
    probe_start("px");
    probe_str("s", step);
    probe_hex("l1", q98_client_pixel(q98_lock_l, 5, 5));
    probe_hex("l2", q98_client_pixel(q98_lock_l, 55, 5));
    probe_hex("l3", q98_client_pixel(q98_lock_l, 5, 45));
    probe_hex("l4", q98_client_pixel(q98_lock_l, 55, 45));
    probe_end();
    probe_start("px2");
    probe_str("s", step);
    probe_hex("l5", q98_client_pixel(q98_lock_l, 105, 5));
    probe_hex("l6", q98_client_pixel(q98_lock_l, 105, 45));
    probe_hex("c1", q98_client_pixel(q98_lock_c, 5, 5));
    probe_hex("n1", q98_client_pixel(q98_lock_n, 5, 5));
    probe_end();
}

static void q98_lock_case(const char *c, HWND window)
{
    BOOL answer;
    DWORD error;

    q98_arm();
    answer = q98_lock(window);
    error = GetLastError();
    probe_start("lk");
    probe_str("c", c);
    probe_u32("r", (DWORD) answer);
    q98_err("e", error);
    probe_end();
}

/*
 * Fills @p rect (in the DC's own coordinates) with @p colour through @p dc,
 * reads the DC's clip box and the pixel at the rect's corner through the DC
 * itself, and releases it.
 */
static void q98_dc_case(const char *c, HWND window, HDC dc, int x, int y, int right, int bottom,
                        COLORREF colour)
{
    RECT box;
    RECT rect;
    HBRUSH brush = CreateSolidBrush(colour);
    int kind = -1;
    int filled = -1;
    COLORREF seen = CLR_INVALID;

    probe_zero(&box, sizeof(box));
    if (dc != NULL) {
        kind = GetClipBox(dc, &box);
        rect.left = x;
        rect.top = y;
        rect.right = right;
        rect.bottom = bottom;
        filled = FillRect(dc, &rect, brush);
        seen = GetPixel(dc, x + 5, y + 5);
        ReleaseDC(window, dc);
    }
    DeleteObject(brush);
    probe_start("dc");
    probe_str("c", c);
    probe_str("h", dc != NULL ? "s" : "0");
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_s32("fr", filled);
    probe_hex("gp", seen);
    probe_end();
}

static void q98_update_line(const char *step, HWND window)
{
    RECT rect;
    BOOL answer;

    probe_zero(&rect, sizeof(rect));
    answer = GetUpdateRect(window, &rect, FALSE);
    probe_start("up");
    probe_str("s", step);
    probe_str("w", q98_lock_name(window));
    probe_u32("r", (DWORD) answer);
    probe_rect("rc", &rect);
    probe_end();
}

static DWORD WINAPI q98_lock_thread(LPVOID parameter)
{
    (void) parameter;
    SetLastError(Q98_SENTINEL);
    q98_thread_other = q98_lock(q98_lock_n);
    q98_thread_other_error = GetLastError();
    SetLastError(Q98_SENTINEL);
    q98_thread_unlock = q98_lock(NULL);
    q98_thread_unlock_error = GetLastError();
    return 0;
}

static HWND q98_lock_window(long x, long y, long width, long height, HWND parent)
{
    HWND window = CreateWindowExA(parent == NULL ? WS_EX_TOPMOST : 0, Q98_LOCK_CLASS, "Q98 lock",
                                  (parent == NULL ? WS_POPUP | WS_BORDER : WS_CHILD) | WS_VISIBLE,
                                  x, y, width, height, parent, NULL, q98_instance, NULL);

    if (window != NULL) {
        UpdateWindow(window);
    }
    return window;
}

/* Everything that happens while L is locked, from the lock to the unlock and its paints. */
static void q98_locked_steps(void)
{
    HDC screen;
    HDC desktop;
    RECT rect;
    RECT box;
    POINT corner;
    HBRUSH brush;
    int kind;

    q98_lock_case("lock", q98_lock_l);
    q98_locked_now = 1;
    q98_lock_case("other", q98_lock_n);
    q98_lock_case("same", q98_lock_l);

    q98_dc_case("getdc", q98_lock_l, GetDC(q98_lock_l), 0, 0, 40, 30, RGB(255, 0, 0));
    q98_dc_case("dcxlock", q98_lock_l,
                GetDCEx(q98_lock_l, NULL, DCX_CACHE | DCX_LOCKWINDOWUPDATE), 50, 0, 90, 30,
                RGB(0, 255, 0));
    q98_dc_case("dcx", q98_lock_l, GetDCEx(q98_lock_l, NULL, DCX_CACHE), 0, 40, 40, 70,
                RGB(0, 0, 255));
    q98_dc_case("windc", q98_lock_l, GetWindowDC(q98_lock_l), 51, 41, 91, 71, RGB(255, 0, 255));
    q98_dc_case("child", q98_lock_c, GetDC(q98_lock_c), 0, 0, 40, 30, RGB(255, 0, 0));
    q98_dc_case("near", q98_lock_n, GetDC(q98_lock_n), 0, 0, 40, 30, RGB(255, 0, 0));

    /* The screen's DC and the desktop's lock-proof DC, over L, in screen coordinates. */
    corner.x = 100;
    corner.y = 0;
    ClientToScreen(q98_lock_l, &corner);
    screen = GetDC(NULL);
    brush = CreateSolidBrush(RGB(0, 255, 255));
    kind = -1;
    probe_zero(&rect, sizeof(rect));
    probe_zero(&box, sizeof(box));
    if (screen != NULL) {
        kind = GetClipBox(screen, &box);
        rect.left = corner.x;
        rect.top = corner.y;
        rect.right = corner.x + 40;
        rect.bottom = corner.y + 30;
        FillRect(screen, &rect, brush);
        ReleaseDC(NULL, screen);
    }
    DeleteObject(brush);
    probe_start("dc");
    probe_str("c", "screen");
    probe_str("h", screen != NULL ? "s" : "0");
    probe_s32("ct", kind);
    probe_rect("cb", &box);
    probe_end();
    corner.x = 100;
    corner.y = 40;
    ClientToScreen(q98_lock_l, &corner);
    desktop = GetDCEx(GetDesktopWindow(), NULL, DCX_WINDOW | DCX_CACHE | DCX_LOCKWINDOWUPDATE);
    q98_dc_case("desklock", GetDesktopWindow(), desktop, corner.x, corner.y, corner.x + 40,
                corner.y + 15, RGB(255, 255, 0));
    q98_pixel_lines("locked");

    /* An invalidation while locked, and what is painted before the unlock. */
    rect.left = 60;
    rect.top = 75;
    rect.right = 80;
    rect.bottom = 95;
    probe_start("inv");
    probe_u32("r", (DWORD) InvalidateRect(q98_lock_l, &rect, TRUE));
    probe_end();
    q98_update_line("inv", q98_lock_l);
    q98_pump(150);
    q98_paint_lines("whilelocked");
    q98_update_line("whilelocked", q98_lock_l);

    q98_lock_case("unlock", NULL);
    q98_locked_now = 0;
    q98_update_line("unlocked", q98_lock_l);
    q98_update_line("unlocked", q98_lock_c);
    q98_update_line("unlocked", q98_lock_n);
    q98_pixel_lines("unlocked");
    q98_pump(200);
    q98_paint_lines("unlocked");
    q98_pixel_lines("painted");
}

static void q98_lock_phase(void)
{
    HDC screen;
    HANDLE thread;
    DWORD id;
    HDC dc;
    RECT box;

    q98_phase("lock");
    q98_teal = CreateSolidBrush(RGB(0, 128, 128));
    q98_register(Q98_LOCK_CLASS, q98_lock_proc, (HBRUSH) GetStockObject(WHITE_BRUSH));
    screen = GetDC(NULL);
    q98_pixel_dc = CreateCompatibleDC(screen);
    q98_pixel_bitmap = CreateCompatibleBitmap(screen, 4, 4);
    q98_pixel_old = SelectObject(q98_pixel_dc, q98_pixel_bitmap);
    ReleaseDC(NULL, screen);
    q98_lock_l = q98_lock_window(100, 120, 160, 100, NULL);
    q98_lock_c = q98_lock_window(100, 60, 40, 30, q98_lock_l);
    q98_lock_n = q98_lock_window(320, 120, 160, 100, NULL);
    q98_pump(150);
    q98_paint_lines("made");
    q98_pixel_lines("base");
    if (q98_lock == NULL) {
        q98_absent("LockWindowUpdate");
    } else {
        q98_locked_steps();
        q98_lock_case("unlock2", NULL);
        q98_lock_case("bad", (HWND) 0x1234);
        q98_lock(NULL);

        /* A dc with the flag while nothing is locked. */
        q98_dc_case("dcxfree", q98_lock_l,
                    GetDCEx(q98_lock_l, NULL, DCX_CACHE | DCX_LOCKWINDOWUPDATE), 0, 0, 10, 10,
                    RGB(0, 128, 128));

        /* The locked window destroyed: is the lock gone with it? */
        q98_lock_x = q98_lock_window(100, 260, 100, 60, NULL);
        q98_pump(50);
        q98_lock_case("lockx", q98_lock_x);
        probe_start("lkd");
        probe_u32("r", (DWORD) DestroyWindow(q98_lock_x));
        probe_end();
        q98_lock_x = NULL;
        q98_lock_case("afterx", q98_lock_n);
        q98_lock(NULL);

        /* Another thread asks for another window, then unlocks. */
        q98_lock_case("lockt", q98_lock_l);
        q98_thread_other = 77;
        q98_thread_unlock = 77;
        thread = CreateThread(NULL, 0, q98_lock_thread, NULL, 0, &id);
        if (thread != NULL) {
            WaitForSingleObject(thread, 2000);
            CloseHandle(thread);
        }
        probe_start("lkt");
        probe_u32("other", (DWORD) q98_thread_other);
        q98_err("eo", q98_thread_other_error);
        probe_u32("unlock", (DWORD) q98_thread_unlock);
        q98_err("eu", q98_thread_unlock_error);
        probe_end();
        q98_lock_case("aftert", q98_lock_n);
        q98_lock(NULL);

        /* The desktop locked, for as long as one question takes. */
        q98_lock_case("desk", GetDesktopWindow());
        dc = GetDC(q98_lock_n);
        probe_zero(&box, sizeof(box));
        probe_start("dc");
        probe_str("c", "deskn");
        probe_s32("ct", dc != NULL ? GetClipBox(dc, &box) : -1);
        probe_rect("cb", &box);
        probe_end();
        if (dc != NULL) {
            ReleaseDC(q98_lock_n, dc);
        }
        q98_lock_case("deskun", NULL);
        q98_lock(NULL);
    }
    q98_pump(100);
    q98_paint_count = 0;
    q98_erases = 0;
    DestroyWindow(q98_lock_n);
    DestroyWindow(q98_lock_l);
    q98_lock_n = NULL;
    q98_lock_l = NULL;
    q98_lock_c = NULL;
    q98_pump(50);
    SelectObject(q98_pixel_dc, q98_pixel_old);
    DeleteObject(q98_pixel_bitmap);
    DeleteDC(q98_pixel_dc);
    q98_pixel_dc = NULL;
    DeleteObject(q98_teal);
}

/* ---- Q98REG: WM_CTLCOLOR --------------------------------------------------------------- */

/* A brush named by what it is: a system colour's, a stock object, a class-brush value. */
static void q98_brush_text(char *text, HBRUSH brush)
{
    DWORD index;
    DWORD length;

    if (brush == NULL) {
        q98_copy(text, "0", 8);
        return;
    }
    for (index = 0; index <= 24; index++) {
        if (brush == GetSysColorBrush((int) index)) {
            q98_copy(text, "sys", 8);
            length = 3;
            if (index >= 10) {
                text[length++] = (char) ('0' + index / 10);
            }
            text[length++] = (char) ('0' + index % 10);
            text[length] = '\0';
            return;
        }
    }
    for (index = 0; index <= 17; index++) {
        if ((HGDIOBJ) brush == GetStockObject((int) index)) {
            q98_copy(text, "stk", 8);
            length = 3;
            if (index >= 10) {
                text[length++] = (char) ('0' + index / 10);
            }
            text[length++] = (char) ('0' + index % 10);
            text[length] = '\0';
            return;
        }
    }
    if ((DWORD) brush <= 26) {
        q98_copy(text, "cls", 8);
        length = 3;
        if ((DWORD) brush >= 10) {
            text[length++] = (char) ('0' + (DWORD) brush / 10);
        }
        text[length++] = (char) ('0' + (DWORD) brush % 10);
        text[length] = '\0';
        return;
    }
    q98_copy(text, "oth", 8);
}

static BOOL CALLBACK q98_quiet_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

/* A dialog of no controls from a template in memory, hidden. */
static HWND q98_ctl_dialog(DWORD style)
{
    static DWORD words[16];
    WORD *at = (WORD *) words;

    probe_zero(words, sizeof(words));
    *(DWORD *) at = style;
    at += 4;
    *at++ = 0;
    *at++ = 10;
    *at++ = 10;
    *at++ = 100;
    *at++ = 60;
    *at++ = 0;
    *at++ = 0;
    *at = 0;
    return CreateDialogIndirectParamA(q98_instance, (LPCDLGTEMPLATE) words, NULL,
                                      (DLGPROC) q98_quiet_dialog, 0);
}

static void q98_ctl_line(const char *proc, HWND window, int dialog, DWORD index, HDC dc)
{
    char brush_text[8];
    LOGBRUSH logical;
    LRESULT answer;

    SetTextColor(dc, RGB(0x56, 0x34, 0x12));
    SetBkColor(dc, RGB(0x21, 0x43, 0x65));
    SetBkMode(dc, OPAQUE);
    if (dialog) {
        answer = DefDlgProcA(window, q98_ctl_messages[index], (WPARAM) dc, (LPARAM) window);
    } else {
        answer = DefWindowProcA(window, q98_ctl_messages[index], (WPARAM) dc, (LPARAM) window);
    }
    q98_brush_text(brush_text, (HBRUSH) answer);
    probe_start("cc");
    probe_str("p", proc);
    probe_str("m", q98_ctl_names[index]);
    probe_str("br", brush_text);
    probe_hex("tc", GetTextColor(dc));
    probe_hex("bk", GetBkColor(dc));
    probe_s32("bm", GetBkMode(dc));
    probe_end();
    if (brush_text[0] == 'o') {
        probe_zero(&logical, sizeof(logical));
        probe_start("ccx");
        probe_str("p", proc);
        probe_str("m", q98_ctl_names[index]);
        probe_s32("go", GetObjectA((HGDIOBJ) answer, sizeof(logical), &logical));
        probe_u32("st", logical.lbStyle);
        probe_hex("co", logical.lbColor);
        probe_end();
    }
}

static void q98_ctl_phase(void)
{
    HWND window;
    HWND dialog_3d;
    HWND dialog_plain;
    HDC dc;
    DWORD index;

    q98_phase("ctl");
    probe_start("ccs");
    for (index = 0; index < 6; index++) {
        probe_hex(q98_colour_keys[index], GetSysColor(q98_colour_indexes[index]));
    }
    probe_end();
    window = CreateWindowExA(0, Q98_OWNER_CLASS, "Q98 ctl", WS_OVERLAPPEDWINDOW, 0, 0, 100, 60,
                             NULL, NULL, q98_instance, NULL);
    dialog_3d = q98_ctl_dialog(WS_POPUP | WS_CAPTION | DS_MODALFRAME | DS_3DLOOK);
    dialog_plain = q98_ctl_dialog(WS_POPUP | WS_CAPTION | DS_MODALFRAME);
    dc = CreateCompatibleDC(NULL);
    probe_start("cch");
    probe_str("w", window != NULL ? "s" : "0");
    probe_str("d3", dialog_3d != NULL ? "s" : "0");
    probe_str("dp", dialog_plain != NULL ? "s" : "0");
    probe_str("dc", dc != NULL ? "s" : "0");
    probe_end();
    for (index = 0; index < 7 && dc != NULL; index++) {
        if (window != NULL) {
            q98_ctl_line("dw", window, 0, index, dc);
        }
        if (dialog_3d != NULL) {
            q98_ctl_line("d3", dialog_3d, 1, index, dc);
        }
        if (dialog_plain != NULL) {
            q98_ctl_line("dp", dialog_plain, 1, index, dc);
        }
    }
    if (dc != NULL) {
        DeleteDC(dc);
    }
    if (dialog_3d != NULL) {
        DestroyWindow(dialog_3d);
    }
    if (dialog_plain != NULL) {
        DestroyWindow(dialog_plain);
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    q98_pump(50);
}

/* ---- Q98REG: DragQueryFileA ------------------------------------------------------------ */

static void q98_put16(DWORD at, DWORD value)
{
    q98_drop[at] = (BYTE) value;
    q98_drop[at + 1] = (BYTE) (value >> 8);
}

static void q98_put32(DWORD at, DWORD value)
{
    q98_put16(at, value & 0xFFFF);
    q98_put16(at + 2, value >> 16);
}

/* Strings one after another, each with its terminator, as bytes or as 16-bit units. */
static DWORD q98_put_text(DWORD at, const char *text, int wide)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q98_drop[at++] = (BYTE) text[index];
        if (wide) {
            q98_drop[at++] = 0;
        }
    }
    q98_drop[at++] = 0;
    if (wide) {
        q98_drop[at++] = 0;
    }
    return at;
}

/* A drop of the given layout in q98_drop; answers its size. */
static DWORD q98_drop_build(DWORD form)
{
    DWORD at = 20;
    DWORD index;

    probe_zero(q98_drop, sizeof(q98_drop));
    switch (form) {
    case Q98_DROP_NC:
        q98_put32(0, 20);
        q98_put32(4, (DWORD) -5L);
        q98_put32(8, 70000);
        q98_put32(12, 1);
        at = q98_put_text(at, "C:\\B.TXT", 0);
        break;
    case Q98_DROP_WORD:
        q98_put16(0, 8);
        q98_put16(2, 7);
        q98_put16(4, 0xFFF7);
        q98_put16(6, 0);
        at = q98_put_text(8, "C:\\W.TXT", 0);
        at = q98_put_text(at, "B.TXT", 0);
        break;
    case Q98_DROP_WIDE:
        q98_put32(0, 20);
        q98_put32(4, 1);
        q98_put32(8, 2);
        q98_put32(16, 1);
        at = q98_put_text(at, "C:\\A", 1);
        at = q98_put_text(at, "B", 1);
        break;
    case Q98_DROP_FAR:
        q98_put32(0, 64);
        q98_put32(4, 3);
        q98_put32(8, 4);
        for (index = 20; index < 64; index++) {
            q98_drop[index] = 'X';
        }
        at = q98_put_text(64, "C:\\FAR.TXT", 0);
        break;
    case Q98_DROP_EMPTY:
        q98_put32(0, 20);
        break;
    default:
        q98_put32(0, 20);
        q98_put32(4, 12);
        q98_put32(8, 34);
        at = q98_put_text(at, "C:\\W95T\\A.TXT", 0);
        at = q98_put_text(at, "C:\\Long Name.txt", 0);
        at = q98_put_text(at, "D:\\X", 0);
        break;
    }
    q98_drop[at] = 0;
    q98_drop[at + 1] = 0;
    return at + 4;
}

static void q98_drop_case(const Q98Drop *drop)
{
    static char buffer[MAX_PATH];
    HGLOBAL handle;
    BYTE *bytes;
    POINT point;
    DWORD size = q98_drop_build(drop->form);
    DWORD index;
    UINT count;
    UINT counted;
    UINT lengths[4];
    UINT answers[4];
    UINT flags;
    DWORD error;
    DWORD pick;

    handle = GlobalAlloc(drop->flags, size);
    bytes = handle != NULL ? (BYTE *) GlobalLock(handle) : NULL;
    if (bytes == NULL) {
        probe_start("dq");
        probe_str("f", drop->label);
        probe_str("alloc", "0");
        probe_end();
        return;
    }
    for (index = 0; index < size; index++) {
        bytes[index] = q98_drop[index];
    }
    GlobalUnlock(handle);

    count = q98_drag_query(handle, 0xFFFFFFFFUL, NULL, 0);
    q98_fill(buffer, sizeof(buffer), 'Z');
    counted = q98_drag_query(handle, 0xFFFFFFFFUL, buffer, sizeof(buffer));
    for (index = 0; index < 4; index++) {
        lengths[index] = q98_drag_query(handle, index, NULL, 0);
    }
    probe_start("dq");
    probe_str("f", drop->label);
    probe_u32("n", count);
    probe_u32("nb", counted);
    probe_u32("bz", (DWORD) (buffer[0] == 'Z'));
    probe_u32("l0", lengths[0]);
    probe_u32("l1", lengths[1]);
    probe_u32("l2", lengths[2]);
    probe_u32("l3", lengths[3]);
    probe_end();
    for (index = 0; index < count && index < 3; index++) {
        q98_fill(buffer, sizeof(buffer), 'Z');
        answers[0] = q98_drag_query(handle, index, buffer, sizeof(buffer));
        probe_start("dqt");
        probe_str("f", drop->label);
        probe_u32("i", index);
        probe_u32("r", answers[0]);
        probe_short_text("t", buffer[0] != '\0' ? buffer : "-");
        probe_end();
    }

    /* Copies cut short: 5, 1 and 0 characters, and an index far past the end. */
    pick = count > 1 ? 1 : 0;
    q98_fill(buffer, sizeof(buffer), 'Z');
    answers[0] = q98_drag_query(handle, pick, buffer, 5);
    q98_copy(q98_text, buffer, 8);
    probe_start("dqs");
    probe_str("f", drop->label);
    probe_u32("i", pick);
    probe_u32("r5", answers[0]);
    probe_short_text("t5", q98_text[0] != '\0' ? q98_text : "-");
    probe_u32("z5", (BYTE) buffer[5]);
    q98_fill(buffer, sizeof(buffer), 'Z');
    answers[1] = q98_drag_query(handle, pick, buffer, 1);
    probe_u32("r1", answers[1]);
    probe_u32("b0", (BYTE) buffer[0]);
    q98_fill(buffer, sizeof(buffer), 'Z');
    answers[2] = q98_drag_query(handle, pick, buffer, 0);
    probe_u32("r0", answers[2]);
    probe_u32("z0", (BYTE) buffer[0]);
    answers[3] = q98_drag_query(handle, 0x7FFFFFFFUL, NULL, 0);
    probe_u32("rb", answers[3]);
    probe_end();

    if (q98_drag_point != NULL) {
        point.x = 0x7777;
        point.y = 0x7777;
        answers[0] = (UINT) q98_drag_point(handle, &point);
        probe_start("dqp");
        probe_str("f", drop->label);
        probe_u32("r", answers[0]);
        probe_point("pt", point.x, point.y);
        probe_end();
    }

    /* The lock count the queries left, then DragFinish and the handle after it. */
    flags = GlobalFlags(handle);
    probe_start("dqf");
    probe_str("f", drop->label);
    probe_u32("lk", flags & GMEM_LOCKCOUNT);
    if (q98_drag_finish != NULL) {
        q98_arm();
        q98_drag_finish(handle);
        error = GetLastError();
        q98_err("e", error);
        if ((drop->flags & GMEM_MOVEABLE) != 0) {
            q98_arm();
            probe_hex("fl", GlobalFlags(handle));
            probe_u32("sz", GlobalSize(handle));
            q98_err("e2", GetLastError());
        }
    } else {
        GlobalFree(handle);
    }
    probe_end();
}

static void q98_drag_phase(void)
{
    POINT point;
    DWORD index;
    BOOL answer;

    q98_phase("drag");
    if (q98_drag_query == NULL) {
        q98_absent("DragQueryFileA");
        return;
    }
    if (q98_drag_point == NULL) {
        q98_absent("DragQueryPoint");
    }
    if (q98_drag_finish == NULL) {
        q98_absent("DragFinish");
    }
    for (index = 0; index < sizeof(q98_drops) / sizeof(q98_drops[0]); index++) {
        q98_drop_case(&q98_drops[index]);
    }
    if (q98_drag_point != NULL) {
        point.x = 0x7777;
        point.y = 0x7777;
        answer = q98_drag_point(NULL, &point);
        probe_start("dqp");
        probe_str("f", "null");
        probe_u32("r", (DWORD) answer);
        probe_point("pt", point.x, point.y);
        probe_end();
    }
    if (q98_drag_finish != NULL) {
        q98_arm();
        q98_drag_finish(NULL);
        probe_start("dqf");
        probe_str("f", "null");
        q98_err("e", GetLastError());
        probe_end();
    }
}

/* ---- Q98REG: FindExecutableA("") ------------------------------------------------------- */

static void q98_env_save(void)
{
    q98_saved_path[0] = '\0';
    q98_saved_spec[0] = '\0';
    q98_had_path = GetEnvironmentVariableA("PATH", q98_saved_path, sizeof(q98_saved_path));
    q98_had_spec = GetEnvironmentVariableA("COMSPEC", q98_saved_spec, sizeof(q98_saved_spec));
    probe_start("fenv");
    probe_u32("pn", q98_had_path);
    probe_short_text("path", q98_had_path != 0 ? q98_saved_path : "-");
    probe_end();
    probe_start("fenv2");
    probe_u32("sn", q98_had_spec);
    probe_short_text("spec", q98_had_spec != 0 ? q98_saved_spec : "-");
    probe_end();
}

static void q98_env_restore(void)
{
    SetEnvironmentVariableA("PATH", q98_had_path != 0 && q98_had_path < sizeof(q98_saved_path)
                                        ? q98_saved_path
                                        : NULL);
    SetEnvironmentVariableA("COMSPEC", q98_had_spec != 0 && q98_had_spec < sizeof(q98_saved_spec)
                                           ? q98_saved_spec
                                           : NULL);
}

/* 1 when PATH and COMSPEC read back as they were found. */
static DWORD q98_env_same(void)
{
    DWORD path = GetEnvironmentVariableA("PATH", q98_new_path, sizeof(q98_new_path));
    DWORD same = path == q98_had_path && (path == 0 || lstrcmpA(q98_new_path, q98_saved_path) == 0);
    DWORD spec = GetEnvironmentVariableA("COMSPEC", q98_new_path, sizeof(q98_new_path));

    return same && spec == q98_had_spec &&
           (spec == 0 || lstrcmpA(q98_new_path, q98_saved_spec) == 0);
}

static void q98_env_change(DWORD change)
{
    DWORD length;

    switch (change) {
    case Q98_ENV_SPEC:
        SetEnvironmentVariableA("COMSPEC", Q98_FW "\\SPEC.COM");
        break;
    case Q98_ENV_NOSPEC:
        SetEnvironmentVariableA("COMSPEC", NULL);
        break;
    case Q98_ENV_PATH:
        q98_copy(q98_new_path, Q98_FW "\\PTH;", sizeof(q98_new_path));
        length = q98_length(q98_new_path);
        q98_copy(q98_new_path + length, q98_saved_path, sizeof(q98_new_path) - length);
        SetEnvironmentVariableA("PATH", q98_new_path);
        break;
    case Q98_ENV_NOPATH:
        SetEnvironmentVariableA("PATH", NULL);
        break;
    default:
        break;
    }
}

static void q98_fexe_case(const Q98Fexe *item)
{
    char current[MAX_PATH];
    DWORD answer;
    DWORD error;

    q98_fill(q98_result, sizeof(q98_result), 'Z');
    SetCurrentDirectoryA(item->current);
    q98_env_change(item->env);
    q98_arm();
    answer = (DWORD) q98_find_executable(item->file, item->directory, q98_result);
    error = GetLastError();
    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    q98_env_restore();
    SetCurrentDirectoryA(q98_start_folder);
    probe_start("fx");
    probe_str("c", item->label);
    probe_u32("r", answer);
    q98_err("e", error);
    probe_hex("r0", (BYTE) q98_result[0]);
    probe_end();
    probe_start("fxr");
    probe_str("c", item->label);
    if (q98_result[0] == 'Z' && q98_result[1] == 'Z') {
        probe_str("res", "untouched");
    } else {
        q98_path_text("res", q98_result);
    }
    q98_path_text("cd", current);
    probe_end();
}

static DWORD q98_fexe_tree(int make)
{
    DWORD index;
    DWORD left = 0;
    HANDLE file;
    DWORD written;

    for (index = 0; index < 14; index++) {
        q98_join(q98_path, Q98_FW, q98_fexe_files[index]);
        if (make) {
            file = CreateFileA(q98_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
            if (file != INVALID_HANDLE_VALUE) {
                WriteFile(file, "q98", 3, &written, NULL);
                CloseHandle(file);
            }
        } else {
            SetFileAttributesA(q98_path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(q98_path);
            left += GetFileAttributesA(q98_path) != 0xFFFFFFFFUL;
        }
    }
    for (index = 0; index < 6; index++) {
        q98_join(q98_path, Q98_FW, q98_fexe_folders[index]);
        if (make) {
            CreateDirectoryA(q98_path, NULL);
        } else if (!RemoveDirectoryA(q98_path) && GetFileAttributesA(q98_path) != 0xFFFFFFFFUL) {
            left++;
        }
    }
    if (!make && !RemoveDirectoryA(Q98_FW) && GetFileAttributesA(Q98_FW) != 0xFFFFFFFFUL) {
        left++;
    }
    return left;
}

static void q98_fexe_phase(void)
{
    DWORD index;
    DWORD left;
    DWORD same;

    q98_phase("fexe");
    if (q98_find_executable == NULL) {
        q98_absent("FindExecutableA");
        return;
    }
    CreateDirectoryA(Q98_TMP, NULL);
    CreateDirectoryA(Q98_FW, NULL);
    q98_fexe_tree(1);
    q98_env_save();
    for (index = 0; index < sizeof(q98_fexes) / sizeof(q98_fexes[0]); index++) {
        q98_fexe_case(&q98_fexes[index]);
    }
    q98_env_restore();
    SetCurrentDirectoryA(q98_start_folder);
    left = q98_fexe_tree(0);
    same = q98_env_same();
    probe_start("fxc");
    probe_u32("left", left);
    probe_u32("env", same);
    probe_u32("restored", (DWORD) (left == 0 && same));
    probe_end();
}

static void q98_reg(void)
{
    q98_pe_line();
    q98_lock_phase();
    if (!q98_too_late("ctl")) {
        q98_ctl_phase();
    }
    if (!q98_too_late("drag")) {
        q98_drag_phase();
    }
    if (!q98_too_late("fexe")) {
        q98_fexe_phase();
    }
}

/* ---- Q98BFF: the browse dialog, in children --------------------------------------------- */

static int q98_is_dialog(HWND window)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && q98_ours(window) && IsWindowVisible(window);
}

static BOOL CALLBACK q98_seek_one(HWND window, LPARAM parameter)
{
    Q98Seek *seek = (Q98Seek *) parameter;

    if (window != seek->skip && q98_is_dialog(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* A box of this process other than @p skip, the browse dialog. */
static HWND q98_seek(HWND skip)
{
    Q98Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    EnumWindows((WNDENUMPROC) q98_seek_one, (LPARAM) &seek);
    return seek.found;
}

static BOOL CALLBACK q98_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q98_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, (q98_guard_posts & 1) ? IDOK : IDCANCEL, 0);
        q98_guard_posts++;
    }
    return TRUE;
}

/*
 * Past its deadline, IDCANCEL and IDOK in turn to every dialog of this
 * process; 3 s later still, the child ends itself.
 */
static DWORD WINAPI q98_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q98_guard_stop) {
        Sleep(250);
        if (q98_guard_stop) {
            break;
        }
        if ((long) (GetTickCount() - q98_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q98_guard_one, 0);
        }
        if ((long) (GetTickCount() - q98_guard_until) >= (long) Q98_GUARD_END_MS) {
            ExitProcess(Q98_CODE | 0xEF);
        }
    }
    return 0;
}

static HANDLE q98_guard_start(DWORD ms)
{
    DWORD id;

    q98_guard_stop = 0;
    q98_guard_posts = 0;
    q98_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q98_guard, NULL, 0, &id);
}

static void q98_guard_end(HANDLE thread)
{
    q98_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* A box that is not the browse dialog: named once, then IDCANCEL, IDOK, WM_CLOSE. */
static void q98_bf_box(HWND box)
{
    DWORD index;

    for (index = 0; index < q98_bf_box_count; index++) {
        if (q98_bf_boxes[index] == box) {
            q98_bf_box_rounds[index]++;
            PostMessageA(box, q98_bf_box_rounds[index] % 2 ? WM_CLOSE : WM_COMMAND, IDOK, 0);
            return;
        }
    }
    if (q98_bf_box_count < 4) {
        q98_bf_boxes[q98_bf_box_count] = box;
        q98_bf_box_rounds[q98_bf_box_count] = 0;
        q98_bf_box_count++;
        q98_text[0] = '\0';
        GetWindowTextA(box, q98_text, sizeof(q98_text));
        probe_start("bfx");
        probe_u32("k", q98_role);
        probe_short_text("t", q98_text[0] != '\0' ? q98_text : "-");
        probe_end();
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
}

static void q98_bf_status_line(const char *step, HWND dialog)
{
    HWND status = GetDlgItem(dialog, Q98_ID_STATUS);
    HWND ok = GetDlgItem(dialog, IDOK);

    q98_text[0] = '\0';
    if (status != NULL) {
        GetWindowTextA(status, q98_text, sizeof(q98_text));
    }
    probe_start("bfst");
    probe_u32("k", q98_role);
    probe_str("s", step);
    probe_u32("v", (DWORD) (status != NULL && IsWindowVisible(status)));
    probe_short_text("t", q98_text[0] != '\0' ? q98_text : "-");
    probe_u32("ok", (DWORD) (ok != NULL && IsWindowEnabled(ok)));
    probe_end();
}

/* The tree's caret and its parents, caret first, as the browse dialog shows them. */
static void q98_bf_caret_lines(const char *step, HWND dialog)
{
    static char text[MAX_PATH];
    HWND tree = GetDlgItem(dialog, 14145);
    Q98TvItem entry;
    LPARAM item;
    DWORD level = 0;

    probe_start("bft");
    probe_u32("k", q98_role);
    probe_str("s", step);
    if (tree == NULL) {
        probe_str("tree", "none");
        probe_end();
        return;
    }
    probe_s32("n", (long) SendMessageA(tree, Q98_TVM_GETCOUNT, 0, 0));
    probe_end();
    item = SendMessageA(tree, Q98_TVM_GETNEXTITEM, Q98_TVGN_CARET, 0);
    while (item != 0 && level < 6) {
        probe_zero(&entry, sizeof(entry));
        text[0] = '\0';
        entry.mask = Q98_TVIF_TEXT | Q98_TVIF_STATE | Q98_TVIF_CHILDREN;
        entry.hItem = item;
        entry.stateMask = 0xFFFF;
        entry.pszText = text;
        entry.cchTextMax = sizeof(text);
        SendMessageA(tree, Q98_TVM_GETITEMA, 0, (LPARAM) &entry);
        text[MAX_PATH - 1] = '\0';
        probe_start("bfti");
        probe_u32("k", q98_role);
        probe_str("s", step);
        probe_u32("up", level);
        probe_hex("st", entry.state);
        probe_s32("ch", entry.cChildren);
        probe_short_text("t", text[0] != '\0' ? text : "-");
        probe_end();
        item = SendMessageA(tree, Q98_TVM_GETNEXTITEM, Q98_TVGN_PARENT, item);
        level++;
    }
}

static void q98_bf_place_line(HWND dialog)
{
    RECT rect;
    POINT origin;
    HWND front = GetForegroundWindow();

    GetWindowRect(dialog, &rect);
    origin.x = 0;
    origin.y = 0;
    if (q98_roles[q98_role].owned) {
        ClientToScreen(q98_bf_owner, &origin);
    }
    probe_start("bfd");
    probe_u32("k", q98_role);
    probe_rect("rc", &rect);
    if (q98_roles[q98_role].owned) {
        probe_point("oc", origin.x, origin.y);
    }
    probe_str("fg", front == dialog ? "dlg" : front == NULL ? "null" : q98_ours(front) ? "ours"
                                                                                       : "other");
    probe_end();
}

/* What one child does with the dialog once it is up and painted, by role. */
static void q98_bf_read(HWND dialog)
{
    LRESULT answer;
    LRESULT second;
    HWND ok = GetDlgItem(dialog, IDOK);
    BOOL before;
    BOOL after;

    q98_bf_place_line(dialog);
    if (q98_role == Q98_BK_OWN0 || q98_role == Q98_BK_OWN0B) {
        answer = SendMessageA(dialog, Q98_BFFM_SETSTATUSTEXTA, 0, (LPARAM) "Q98 hidden");
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "status");
        probe_s32("r", (long) answer);
        probe_end();
        q98_bf_status_line("hidden", dialog);
    } else if (q98_role == Q98_BK_OK) {
        q98_bf_status_line("up", dialog);
        q98_bf_caret_lines("up", dialog);
        probe_shot("BF03", 0);
        answer = SendMessageA(dialog, Q98_BFFM_ENABLEOK, 0, 1);
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "enable");
        probe_s32("r", (long) answer);
        probe_u32("ok", (DWORD) (ok != NULL && IsWindowEnabled(ok)));
        probe_end();
        PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM) ok);
        return;
    } else if (q98_role == Q98_BK_FLAGS) {
        q98_bf_status_line("up", dialog);
        answer = SendMessageA(dialog, Q98_BFFM_ENABLEOK, 1, 0);
        before = ok != NULL && IsWindowEnabled(ok);
        second = SendMessageA(dialog, Q98_BFFM_ENABLEOK, 0, 1);
        after = ok != NULL && IsWindowEnabled(ok);
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "enable");
        probe_s32("r10", (long) answer);
        probe_u32("ok10", (DWORD) before);
        probe_s32("r01", (long) second);
        probe_u32("ok01", (DWORD) after);
        probe_end();
        answer = SendMessageA(dialog, Q98_BFFM_SETSELECTIONA, TRUE, (LPARAM) "C:\\NOSUCH");
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "selmiss");
        probe_s32("r", (long) answer);
        probe_end();
        q98_bf_caret_lines("selmiss", dialog);
        answer = SendMessageA(dialog, Q98_BFFM_SETSELECTIONA, TRUE, (LPARAM) "C:\\WINDOWS");
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "selwin");
        probe_s32("r", (long) answer);
        probe_end();
        q98_bf_caret_lines("selwin", dialog);
        q98_bf_status_line("selwin", dialog);
        probe_shot("BF04", 0);
    }
    PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
}

static int CALLBACK q98_bf_callback(HWND dialog, UINT message, LPARAM lparam, LPARAM data)
{
    (void) data;
    if (q98_bf_order_count + 1 < sizeof(q98_bf_order)) {
        q98_bf_order[q98_bf_order_count] = message == Q98_BFFM_INITIALIZED   ? 'I'
                                           : message == Q98_BFFM_SELCHANGED ? 'S'
                                                                            : '?';
        q98_bf_order_count++;
        q98_bf_order[q98_bf_order_count] = '\0';
    }
    if (message == Q98_BFFM_INITIALIZED) {
        q98_bf_dialog = dialog;
        q98_bf_init_tick = q98_bf_ticks;
        if (q98_role == Q98_BK_OK) {
            q98_bf_answers[0] =
                SendMessageA(dialog, Q98_BFFM_SETSTATUSTEXTA, 0, (LPARAM) "Q98 status");
            q98_bf_answers[1] = SendMessageA(dialog, Q98_BFFM_ENABLEOK, 0, 0);
            q98_bf_ok_states[0] = IsWindowEnabled(GetDlgItem(dialog, IDOK));
            q98_bf_answers[2] =
                SendMessageA(dialog, Q98_BFFM_SETSELECTIONA, TRUE, (LPARAM) "C:\\W95T");
            q98_bf_ok_states[1] = IsWindowEnabled(GetDlgItem(dialog, IDOK));
        }
    } else if (message == Q98_BFFM_SELCHANGED && q98_bf_selections < 4) {
        q98_bf_selected[q98_bf_selections][0] = '\0';
        if (q98_path_of != NULL && lparam != 0 &&
            !q98_path_of((const void *) lparam, q98_bf_selected[q98_bf_selections])) {
            q98_bf_selected[q98_bf_selections][0] = '\0';
        }
        q98_bf_selections++;
    }
    return 0;
}

/* The dialog is read two ticks after BFFM_INITIALIZED, once it is up and painted. */
static int CALLBACK q98_bf_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND dialog = q98_bf_dialog;
    HWND box;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q98_bf_in_tick) {
        return 0;
    }
    q98_bf_in_tick = 1;
    q98_bf_ticks++;
    box = q98_seek(dialog);
    if (box != NULL) {
        q98_bf_box(box);
    } else if (!q98_bf_done && dialog != NULL && IsWindow(dialog) && IsWindowVisible(dialog) &&
               q98_bf_ticks >= q98_bf_init_tick + 2) {
        q98_bf_done = 1;
        q98_bf_read(dialog);
    } else if (q98_bf_ticks >= Q98_TICKS_MAX) {
        q98_bf_done = 1;
        if (dialog != NULL && IsWindow(dialog)) {
            PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        }
    }
    q98_bf_in_tick = 0;
    return 0;
}

/* The pidl item by item: its size and type, its bytes in rows of twelve. */
static void q98_pidl_lines(const BYTE *pidl)
{
    static const char digits[] = "0123456789ABCDEF";
    char row[25];
    DWORD offset = 0;
    DWORD item = 0;
    DWORD size;
    DWORD at;
    DWORD used;
    int file_system;

    while (item < 8 && offset < 1024) {
        size = (DWORD) pidl[offset] | ((DWORD) pidl[offset + 1] << 8);
        if (size == 0) {
            break;
        }
        /* The shell's file-system items carry a DOS date and time at bytes 8 to 11. */
        file_system = size >= 14 && (pidl[offset + 2] & 0x30) == 0x30;
        probe_start("bfi");
        probe_u32("i", item);
        probe_u32("cb", size);
        probe_hex("ty", pidl[offset + 2]);
        if (file_system) {
            probe_hex("dt", (DWORD) pidl[offset + 8] | ((DWORD) pidl[offset + 9] << 8) |
                                ((DWORD) pidl[offset + 10] << 16) |
                                ((DWORD) pidl[offset + 11] << 24));
        }
        probe_end();
        for (at = 0; at < size; at += 12) {
            for (used = 0; used < 12 && at + used < size; used++) {
                BYTE value = pidl[offset + at + used];
                int hidden = file_system && at + used >= 8 && at + used < 12;

                row[2 * used] = hidden ? '-' : digits[value >> 4];
                row[2 * used + 1] = hidden ? '-' : digits[value & 15];
            }
            row[2 * used] = '\0';
            probe_start("bfh");
            probe_u32("i", item);
            probe_u32("o", at);
            probe_str("h", row);
            probe_end();
        }
        offset += size;
        item++;
    }
    probe_start("bfp");
    probe_u32("n", item);
    probe_u32("sz", offset + 2);
    probe_end();
}

/* Which of C:\W95T's times, as a DOS date and time, the folder's pidl item holds. */
static void q98_pidl_time_line(const BYTE *pidl)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    FILETIME local;
    WORD date;
    WORD clock;
    DWORD offset = 0;
    DWORD item = 0;
    DWORD held = 0;
    DWORD size;
    DWORD matches[3];
    const FILETIME *times[3];
    DWORD index;

    while (item < 8) {
        size = (DWORD) pidl[offset] | ((DWORD) pidl[offset + 1] << 8);
        if (size == 0) {
            break;
        }
        if (size >= 14 && (pidl[offset + 2] & 0x30) == 0x30) {
            held = (DWORD) pidl[offset + 8] | ((DWORD) pidl[offset + 9] << 8) |
                   ((DWORD) pidl[offset + 10] << 16) | ((DWORD) pidl[offset + 11] << 24);
        }
        offset += size;
        item++;
    }
    probe_zero(&found, sizeof(found));
    search = FindFirstFileA("C:\\W95T", &found);
    if (search == INVALID_HANDLE_VALUE) {
        probe_start("bfdt");
        probe_str("find", "0");
        probe_end();
        return;
    }
    FindClose(search);
    times[0] = &found.ftLastWriteTime;
    times[1] = &found.ftCreationTime;
    times[2] = &found.ftLastAccessTime;
    for (index = 0; index < 3; index++) {
        date = 0;
        clock = 0;
        FileTimeToLocalFileTime(times[index], &local);
        FileTimeToDosDateTime(&local, &date, &clock);
        matches[index] = held == ((DWORD) date | ((DWORD) clock << 16));
    }
    probe_start("bfdt");
    probe_u32("wr", matches[0]);
    probe_u32("cr", matches[1]);
    probe_u32("ac", matches[2]);
    probe_end();
}

static void q98_bff_kid(void)
{
    static char display[MAX_PATH];
    const Q98Role *role = &q98_roles[q98_role];
    Q98BrowseInfo info;
    HANDLE guard;
    void *pidl;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    DWORD index;
    BOOL got;

    probe_begin(Q98_BFF_ID);
    q98_bind(1);
    if (q98_browse == NULL) {
        q98_absent("SHBrowseForFolderA");
        ExitProcess(Q98_CODE | 0xEE);
    }
    q98_register(Q98_OWNER_CLASS, DefWindowProcA, (HBRUSH) (COLOR_WINDOW + 1));
    q98_bf_owner = CreateWindowExA(0, Q98_OWNER_CLASS, "Q98 owner",
                                   WS_OVERLAPPEDWINDOW | (role->owned ? WS_VISIBLE : 0), role->x,
                                   role->y, 240, 120, NULL, NULL, q98_instance, NULL);
    if (role->owned) {
        SetForegroundWindow(q98_bf_owner);
    }
    q98_pump(150);
    probe_zero(&info, sizeof(info));
    display[0] = '~';
    display[1] = 'K';
    display[2] = '\0';
    info.hwndOwner = role->owned ? q98_bf_owner : NULL;
    info.pidlRoot = NULL;
    info.pszDisplayName = display;
    info.lpszTitle = "Q98 folder";
    info.ulFlags = role->flags;
    info.lpfn = q98_bf_callback;
    info.lParam = 0x98;
    info.iImage = (int) Q98_KEPT_INDEX;
    probe_start("bfa");
    probe_u32("k", q98_role);
    probe_str("c", role->label);
    probe_hex("fl", info.ulFlags);
    probe_str("own", role->owned ? "s" : "0");
    if (role->owned) {
        RECT rect;

        GetWindowRect(q98_bf_owner, &rect);
        probe_rect("or", &rect);
    }
    probe_end();
    guard = q98_guard_start(Q98_GUARD_MS);
    SetTimer(q98_bf_owner, Q98_TIMER, Q98_TICK_MS, (TIMERPROC) q98_bf_tick);
    q98_arm();
    start = GetTickCount();
    pidl = q98_browse(&info);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    KillTimer(q98_bf_owner, Q98_TIMER);
    q98_guard_end(guard);
    probe_start("bfr");
    probe_u32("k", q98_role);
    probe_str("r", pidl != NULL ? "s" : "0");
    q98_err("e", error);
    probe_u32("el", (elapsed + 250) / 500);
    probe_str("ord", q98_bf_order_count != 0 ? q98_bf_order : "-");
    probe_u32("sel", q98_bf_selections);
    probe_u32("tk", q98_bf_ticks);
    probe_u32("gd", (DWORD) q98_guard_posts);
    probe_u32("bx", q98_bf_box_count);
    probe_u32("read", (DWORD) (q98_bf_done && q98_bf_dialog != NULL));
    probe_end();
    for (index = 0; index < q98_bf_selections && index < 4; index++) {
        probe_start("bfs");
        probe_u32("k", q98_role);
        probe_u32("i", index);
        probe_short_text("t", q98_bf_selected[index][0] != '\0' ? q98_bf_selected[index] : "-");
        probe_end();
    }
    if (q98_role == Q98_BK_OK) {
        probe_start("bfm");
        probe_u32("k", q98_role);
        probe_str("m", "init");
        probe_s32("st", (long) q98_bf_answers[0]);
        probe_s32("eo", (long) q98_bf_answers[1]);
        probe_u32("ok1", (DWORD) q98_bf_ok_states[0]);
        probe_s32("ss", (long) q98_bf_answers[2]);
        probe_u32("ok2", (DWORD) q98_bf_ok_states[1]);
        probe_end();
    }
    probe_start("bfo");
    probe_u32("k", q98_role);
    probe_short_text("dn", display[0] != '\0' ? display : "-");
    if (info.iImage == (int) Q98_KEPT_INDEX) {
        probe_str("img", "k");
    } else {
        probe_s32("sii", info.iImage);
    }
    probe_end();
    if (pidl != NULL) {
        q98_pidl_lines((const BYTE *) pidl);
        q98_pidl_time_line((const BYTE *) pidl);
        q98_path[0] = '\0';
        got = q98_path_of != NULL && q98_path_of(pidl, q98_path);
        probe_start("bfg");
        probe_u32("r", (DWORD) got);
        probe_short_text("t", q98_path[0] != '\0' ? q98_path : "-");
        probe_end();
        if (q98_shfree != NULL) {
            q98_shfree(pidl);
        }
    }
    DestroyWindow(q98_bf_owner);
    q98_pump(50);
    ExitProcess(Q98_CODE | q98_role);
}

/* One child: started, waited for, ended if it has to be. */
static void q98_kid_case(DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    DWORD start;
    DWORD code = 0;
    DWORD length;
    int killed = 0;
    BOOL spawned;

    if (q98_too_late(q98_roles[role].label)) {
        return;
    }
    q98_copy(arguments, Q98_KID " 0", sizeof(arguments));
    length = q98_length(arguments);
    arguments[length - 1] = (char) ('0' + role);
    start = GetTickCount();
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, Q98_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", q98_roles[role].label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("el", (GetTickCount() - start + 250) / 500);
    probe_end();
}

static void q98_bff(void)
{
    DWORD role;

    q98_phase("browse");
    if (q98_browse == NULL) {
        q98_absent("SHBrowseForFolderA");
        return;
    }
    for (role = 1; role <= Q98_BK_ROLES; role++) {
        q98_kid_case(role);
    }
}

/* ---- the entry ---------------------------------------------------------------------------- */

void w95t_entry(void)
{
    int browse;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q98_started = GetTickCount();
    q98_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q98_KID)) {
        q98_role = probe_argument_hex(Q98_KID);
        if (q98_role < 1 || q98_role > Q98_BK_ROLES) {
            ExitProcess(Q98_CODE | 0xFF);
        }
        q98_bff_kid();
    }
    q98_start_folder[0] = '\0';
    if (GetCurrentDirectoryA(MAX_PATH, q98_start_folder) == 0) {
        q98_copy(q98_start_folder, "C:\\W95T", MAX_PATH);
    }
    browse = probe_has_argument(Q98_BFF);
    q98_id = browse ? Q98_BFF_ID : Q98_REG_ID;
    probe_begin(q98_id);
    probe_in_init(q98_id);
    probe_env("start");
    q98_bind(0);
    q98_register(Q98_OWNER_CLASS, DefWindowProcA, (HBRUSH) (COLOR_WINDOW + 1));
    if (browse) {
        q98_bff();
    } else {
        q98_reg();
    }
    if (q98_lock != NULL) {
        q98_lock(NULL);
    }
    q98_phase_end();
    SetCurrentDirectoryA(q98_start_folder);
    probe_env("end");
    probe_finish();
}
