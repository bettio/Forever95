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
 * The old-style Open box and DlgDirListA past what run 10 measured (Q93OPEN
 * and Q93WRAR): the rules this project's COMDLG32 and USER32 still guess. A
 * windowed program; three entries share it, each with its own trace:
 *
 *   Q99OPEN2 (/old1): the folder the box shows in stc1 and lst2, for a folder
 *     stored as "MixedCase" and one stored as "UPPER", opened from lst2, named
 *     by lpstrInitialDir as stored, in small letters and by its alias, and
 *     made current by SetCurrentDirectoryA in a spelling of its own; hidden and
 *     system folders in lst2; how lst1 draws names stored in capitals with
 *     letters past ASCII (the ink on the screen against the name drawn as
 *     stored, lowered by CharLowerA and lowered in ASCII only); a file chosen
 *     in lst1 and what edt1 then holds; OK on a missing file with
 *     OFN_FILEMUSTEXIST, on a missing folder with OFN_PATHMUSTEXIST and on a
 *     name no file can have, each refusal box read (caption, text, icon,
 *     buttons, owner, place) and the focus once it is answered; nMaxFile 4;
 *   Q99OPEN3 (/old2): DlgDirListA's DDL_EXCLUSIVE alone, DDL_POSTMSGS with
 *     each posted message taken, dispatched and read, a missing folder with
 *     DDL_DRIVES, and a drive letter nothing uses in four spellings; cmb2's
 *     items and their item data per drive; cmb2 to the second fixed disk,
 *     whose own current folder was set first, and back to C: after the box
 *     opened a folder there, without and with OFN_NOCHANGEDIR; lpstrDefExt
 *     with a name that exists with it, one that exists only without it, one
 *     that does not exist and one ending in a dot; no filter at all; a custom
 *     filter with nFilterIndex 0; OFN_ALLOWMULTISELECT alone;
 *   Q99OPEN4 (/old3), among the programs that may leave a box:
 *     OFN_ENABLETEMPLATEHANDLE with a moveable and a fixed GlobalAlloc handle,
 *     LoadResource's handle and the plain address of a copy, each in a child
 *     (/q99kid N) that ends itself; cmb2 to the empty CD-ROM drive and
 *     DlgDirListA on that drive in three spellings, all with critical errors
 *     failing: with them on, Windows 95 may put up its text-mode disc prompt,
 *     which leaves the screen damaged for the pictures taken after it.
 *
 * No box waits for a person. A timer on this program's window (a TIMERPROC,
 * which every modal loop of this thread dispatches, the refusal boxes'
 * included) runs a case's steps, one a tick. The hook only records what the
 * box tells it, and the records are printed once the call has returned, so no
 * line is written from inside a message. A box that comes up where no step
 * expects one is read and answered as well. A guard thread posts IDCANCEL to
 * this process's boxes past a case's deadline, and reads and answers any new
 * box still up after 2 s, which the TIMERPROC would have answered long before:
 * a box raised inside a call, or one whose modal loop does not run the
 * TIMERPROC. In Q99OPEN4 PROBEIN's Escape watchdog is behind both.
 *
 * Drive letters come from GetLogicalDrives and GetDriveTypeA: the second fixed
 * disk (D: on the reference machine), the CD-ROM drive (E:) and the first
 * letter past the last one in use; a case whose drive is missing says so and is
 * left out. The fixture C:\W95T\TMP\Q99O (and Q99D on the second disk) is
 * emptied and made first and removed last; a shortcut new in Recent is deleted
 * and RecentDocs put back, as Q86CDLG does; the current folders are put back.
 * Every COMDLG32 call, DlgDirListA and SetErrorMode are taken with
 * GetProcAddress, so the program starts where they are missing.
 *
 * Lines: drives fix tree dfix recent docs (the setup); case case2 (a case's
 * setup); box cwd pfx edt l1 l1i l2 l2i cb1 cb2 ty tyi dr dri ctl ink inkc
 * (what a step read); typ pick mpick fold drv act (what a step did); mbox mboxr
 * mboxs mboxt mboxb mboxi mboxa nobox foc gone left (boxes the box raised, and
 * the focus after); ret ret2 file filem fileb fok cust cdx cdx2 hkn hk time rec
 * (what a call answered and what the hook was told); gbox gboxr gboxt gboxb
 * (boxes the guard answered); dir dirs item dirm pm pmt drvu tm (DlgDirListA
 * and LB_DIR); kid kgo kgl kidend (the children); fixgone dfixgone restore (the
 * end); skip late absent.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include <commdlg.h>

/* ---- entries, paths and limits ------------------------------------------------------------ */

#define Q99_OLD1_ID "Q99OPEN2"
#define Q99_OLD2_ID "Q99OPEN3"
#define Q99_OLD3_ID "Q99OPEN4"
#define Q99_OLD1_WORD "/old1"
#define Q99_OLD2_WORD "/old2"
#define Q99_OLD3_WORD "/old3"
#define Q99_KID_WORD "/q99kid"
#define Q99_KID_CODE 0x99000000UL
#define Q99_KID_LATE 0xEEUL
#define Q99_KID_STOPPED 0xDDUL
#define Q99_SENTINEL 0x9999UL

#define Q99_TMP "C:\\W95T\\TMP"
#define Q99_WORK "C:\\W95T\\TMP\\Q99O"
#define Q99_WORK_LENGTH 16
#define Q99_D_NAME "Q99D"
#define Q99_TITLE "Q99 box"
#define Q99_MAIN_CLASS "W95T_Q99"
#define Q99_DIR_DIALOG "Q99DIRS"
#define Q99_PATH_DIALOG "Q99XPATH"

/* Names stored in capitals with a letter past ASCII (code page 1252): ETE and CAFe, accented. */
#define Q99_NAME_ETE "\311T\311.TXT"
#define Q99_NAME_CAFE "CAF\351.TXT"

#define Q99_TIMER 0x99
#define Q99_TICK_MS 150
/* Ticks a box may take to come up, a step waits for a box it expects, and the
 * box may stay up after the last step before it is cancelled. */
#define Q99_WAIT_TICKS 24
#define Q99_BOX_TICKS 6
#define Q99_END_TICKS 4
#define Q99_CASE_MS 9000
#define Q99_LATE_MS 30000
#define Q99_GUARD_POLL_MS 200
/* Polls a new box must stay up before the guard reads it: the TIMERPROC answers one far sooner. */
#define Q99_READER_POLLS 10
#define Q99_WATCH_MS 7000
/* A child's own end comes after its case's guard, and its parent's patience after both. */
#define Q99_KID_LIMIT_MS 10500
#define Q99_KID_WAIT_MS 12000

#define Q99_TEXT 300
#define Q99_ITEMS 24
#define Q99_HOOKS 96
#define Q99_KNOWN 96
#define Q99_SEEN 8
#define Q99_GBOXES 4
#define Q99_RECENT 64
#define Q99_DOCS 40
#define Q99_DOCS_NAME 32
#define Q99_DOCS_DATA 600
#define Q99_INK_W 256
#define Q99_INK_H 32
#define Q99_INK_STRIDE (Q99_INK_W * 3)
#define Q99_COPY_DWORDS 1024

/* The old box's standard ids (DLGS.H). */
#define Q99_STC1 1088
#define Q99_LST1 1120
#define Q99_LST2 1121
#define Q99_CMB1 1136
#define Q99_CMB2 1137
#define Q99_EDT1 1152

/* Q99DIRS's controls. */
#define Q99_DIR_LIST 101
#define Q99_DIR_STATIC 102
#define Q99_DIR_COMBO 103
#define Q99_DIR_PLAIN 104

/* A case's steps, one a tick. */
#define Q99_WAIT 0
#define Q99_READ 1
#define Q99_DRIVES 2
#define Q99_INK 3
#define Q99_SHOT 4
#define Q99_TYPE 5
#define Q99_PICK 6
#define Q99_MPICK 7
#define Q99_FOLDER 8
#define Q99_DRIVE 9
#define Q99_OK 10
#define Q99_OKFOCUS 11
#define Q99_CANCEL 12
#define Q99_BOX 13
#define Q99_FOCUS 14
#define Q99_EDIT 15
#define Q99_CTRLS 16
#define Q99_TYPES 17

/* What a step asks of the tick. */
#define Q99_STAY 0
#define Q99_NEXT 1
#define Q99_END 2

/* A case's options; bits 8-11 name the kind of template handle. */
#define Q99_O_HOOK 0x0001UL
#define Q99_O_CUSTOM 0x0002UL
#define Q99_O_FAILCRIT 0x0004UL
#define Q99_O_WATCH 0x0008UL
#define Q99_O_SMALL 0x0010UL
#define Q99_O_MULTI 0x0020UL
#define Q99_O_HANDLE(kind) ((DWORD) (kind) << 8)
#define Q99_HANDLE_OF(options) (((options) >> 8) & 0x0FUL)

#define Q99_HANDLE_MOVEABLE 1
#define Q99_HANDLE_FIXED 2
#define Q99_HANDLE_RESOURCE 3
#define Q99_HANDLE_COPY 4

#define Q99_FILTER_NONE 0
#define Q99_FILTER_TEXT 1
#define Q99_FILTER_ONE 2
#define Q99_FILTER_ALL 3

/* DlgDirListA, LB_DIR sent, and DlgDirListA with its posted messages taken one by one. */
#define Q99_DIR_CALL 0
#define Q99_DIR_MESSAGE 1
#define Q99_DIR_POSTED 2

#define Q99_DOCS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"

/* The 1994 headers predate these. */
#ifndef SS_TYPEMASK
#define SS_TYPEMASK 0x0000001FL
#endif
#ifndef BS_TYPEMASK
#define BS_TYPEMASK 0x0000000FL
#endif

typedef BOOL(APIENTRY *Q99GetOpenFileName)(LPOPENFILENAMEA open);
typedef DWORD(APIENTRY *Q99CommDlgExtendedError)(void);
typedef int(WINAPI *Q99DlgDirList)(HWND dialog, LPSTR spec, int list, int path, UINT flags);
typedef UINT(WINAPI *Q99SetErrorMode)(UINT mode);

typedef struct Q99Step
{
    int op;
    const char *arg;
    const char *arg2;
} Q99Step;

typedef struct Q99Case
{
    const char *label;
    DWORD flags;
    int filter;
    DWORD filter_index;
    const char *initial;
    const char *cd;
    const char *typed;
    const char *shot;
    const char *def_ext;
    DWORD options;
    const Q99Step *steps;
    DWORD step_count;
} Q99Case;

#define Q99_STEPS(list) list, sizeof(list) / sizeof(list[0])

typedef struct Q99DirCase
{
    const char *label;
    /* '%' stands for a drive letter found at run time. */
    const char *spec;
    UINT flags;
    int kind;
    int fail_critical;
} Q99DirCase;

typedef struct Q99Hook
{
    BYTE kind;
    WORD id;
    WORD code;
    WORD index;
} Q99Hook;

typedef struct Q99Ink
{
    long w;
    long h;
    DWORD n;
    DWORD crc;
} Q99Ink;

typedef struct Q99Seek
{
    HWND skip;
    HWND found;
    int open_like;
} Q99Seek;

/* A box the guard thread read and answered, for the main thread to print. */
typedef struct Q99GuardBox
{
    char caption[40];
    char text[100];
    char button_text[4][16];
    WORD ids[4];
    DWORD buttons;
    WORD answer;
    char owner;
    int ours;
    RECT rect;
} Q99GuardBox;

typedef struct Q99Value
{
    char name[Q99_DOCS_NAME];
    DWORD type;
    DWORD size;
    BYTE data[Q99_DOCS_DATA];
} Q99Value;

/* ---- the program's state ------------------------------------------------------------------- */

static HINSTANCE q99_instance;
static const char *q99_id = Q99_OLD1_ID;
static HWND q99_main;
static DWORD q99_started;
static char q99_start_dir[MAX_PATH];

static char q99_letter_d;
static char q99_letter_e;
static char q99_letter_u;
static char q99_d_root[4];
static char q99_d_work[MAX_PATH];
static char q99_d_sub[MAX_PATH];
static char q99_d_start[MAX_PATH];
static char q99_alias_dir[MAX_PATH];

static Q99GetOpenFileName q99_open_fn;
static Q99CommDlgExtendedError q99_extended_fn;
static Q99DlgDirList q99_dir_fn;
static Q99SetErrorMode q99_error_mode_fn;

static const Q99Case *q99_case;
static OPENFILENAMEA q99_ofn;
static char q99_file[264];
static char q99_custom[64];
static HWND q99_open;
static DWORD q99_step;
static DWORD q99_ticks;
static DWORD q99_after;
static DWORD q99_box_wait;
static DWORD q99_boxes;
static DWORD q99_forced;
static int q99_in_tick;
static HWND q99_dir_dialog;
static HGLOBAL q99_handle;
static DWORD q99_template_copy[Q99_COPY_DWORDS];

static UINT q99_msg_lbsel;
static UINT q99_msg_share;
static UINT q99_msg_fileok;
static UINT q99_msg_help;
static Q99Hook q99_hooks[Q99_HOOKS];
static DWORD q99_hook_count;
static int q99_fileok_seen;
static char q99_fileok_text[80];

static volatile DWORD q99_guard_until;
static volatile LONG q99_guard_posts;
static volatile LONG q99_guard_quit;
static volatile LONG q99_reader_on;
static volatile LONG q99_reader_busy;
static volatile DWORD q99_guard_round;
static HWND q99_known[Q99_KNOWN];
static DWORD q99_known_count;
static HWND q99_seen[Q99_SEEN];
static DWORD q99_seen_polls[Q99_SEEN];
static Q99GuardBox q99_gbox[Q99_GBOXES];
static volatile LONG q99_gbox_count;

static int q99_recent_ready;
static char q99_recent_dir[MAX_PATH];
static char q99_recent_names[Q99_RECENT][64];
static DWORD q99_recent_count;
static int q99_recent_over;
static DWORD q99_recent_deleted;
static DWORD q99_recent_failed;
static int q99_docs_ready;
static Q99Value q99_docs[Q99_DOCS];
static DWORD q99_docs_count;
static int q99_docs_had;
static int q99_docs_over;
static DWORD q99_docs_put;

static char q99_text[Q99_TEXT];
static char q99_text2[Q99_TEXT];
static BYTE q99_pixels[Q99_INK_STRIDE * Q99_INK_H];
static WIN32_FIND_DATAA q99_found;

static const char q99_filter_text[] = "Text (*.txt)\0*.txt\0All (*.*)\0*.*\0";
static const char q99_filter_one[] = "Text (*.txt)\0*.txt\0";
static const char q99_filter_all[] = "All (*.*)\0*.*\0";
static const char q99_custom_start[] = "Mine\0*.DAT\0";

/* ---- small helpers ------------------------------------------------------------------------- */

static FARPROC q99_proc(const char *dll, const char *name)
{
    HMODULE module = GetModuleHandleA(dll);

    if (module == NULL) {
        module = LoadLibraryA(dll);
    }
    if (module == NULL) {
        return NULL;
    }
    return GetProcAddress(module, name);
}

static void q99_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void q99_copy(char *target, const char *source, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

static DWORD q99_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static void q99_join(char *target, const char *folder, const char *name)
{
    DWORD length;

    q99_copy(target, folder, MAX_PATH);
    length = q99_length(target);
    if (length + 1 < MAX_PATH) {
        target[length] = '\\';
        target[length + 1] = '\0';
        length++;
    }
    q99_copy(target + length, name, MAX_PATH - length);
}

static char q99_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

static int q99_same_prefix(const char *text, const char *prefix)
{
    DWORD index;

    for (index = 0; prefix[index] != '\0'; index++) {
        if (q99_upper(text[index]) != q99_upper(prefix[index])) {
            return 0;
        }
    }
    return 1;
}

/* Messages this thread has, dispatched, for at most @p ms. */
static void q99_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int q99_late(const char *label)
{
    if (GetTickCount() - q99_started < Q99_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", label);
    probe_end();
    return 1;
}

static void q99_skip(const char *label, const char *why)
{
    probe_start("skip");
    probe_str("c", label);
    probe_str("why", why);
    probe_end();
}

static void q99_error_field(const char *key, DWORD error)
{
    if (error == Q99_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* How the letters among a text's first @p length characters are spelt: u, l, m, or - for none. */
static const char *q99_case_kind(const char *text, DWORD length)
{
    DWORD index;
    int big = 0;
    int small = 0;

    for (index = 0; index < length && text[index] != '\0'; index++) {
        if (text[index] >= 'A' && text[index] <= 'Z') {
            big = 1;
        } else if (text[index] >= 'a' && text[index] <= 'z') {
            small = 1;
        }
    }
    return big && small ? "m" : big ? "u" : small ? "l" : "-";
}

/*
 * A path as a line prints it: the work folder as "@", so that a long path
 * still fits in a value, and how the work folder's own letters were spelt in
 * a field of its own (@p kind_key), since the case of what the box shows is
 * part of what is measured.
 */
static void q99_path(const char *key, const char *kind_key, const char *path)
{
    char shown[MAX_PATH];
    char next = 'x';

    if (q99_same_prefix(path, Q99_WORK)) {
        next = path[Q99_WORK_LENGTH];
    }
    if (next == '\0' || next == '\\') {
        shown[0] = '@';
        q99_copy(shown + 1, path + Q99_WORK_LENGTH, sizeof(shown) - 1);
        probe_short_text(key, shown);
        probe_str(kind_key, q99_case_kind(path, Q99_WORK_LENGTH));
        return;
    }
    probe_short_text(key, path);
}

/* A text's first bytes in hex, only when one is past ASCII: probe_str prints those as '?'. */
static void q99_hex_text(const char *key, const char *text)
{
    static const char digits[] = "0123456789ABCDEF";
    char hex[25];
    DWORD index;
    int high = 0;

    for (index = 0; index < 12 && text[index] != '\0'; index++) {
        BYTE value = (BYTE) text[index];

        if (value >= 0x80) {
            high = 1;
        }
        hex[2 * index] = digits[value >> 4];
        hex[2 * index + 1] = digits[value & 15];
    }
    hex[2 * index] = '\0';
    if (high) {
        probe_str(key, hex);
    }
}

static void q99_hex_bytes(char *text, const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count; index++) {
        text[2 * index] = digits[bytes[index] >> 4];
        text[2 * index + 1] = digits[bytes[index] & 15];
    }
    text[2 * count] = '\0';
}

/* A text longer than one value: 24 characters a value, three to a line, at most four lines. */
static void q99_chunks(const char *tag, const char *label, DWORD number, const char *text)
{
    static const char *const keys[3] = {"t0", "t1", "t2"};
    char piece[25];
    DWORD length = q99_length(text);
    DWORD at = 0;
    DWORD part = 0;
    DWORD key;

    do {
        probe_start(tag);
        probe_str("c", label);
        probe_u32("n", number);
        probe_u32("p", part);
        for (key = 0; key < 3 && (at < length || key == 0); key++) {
            q99_copy(piece, text + at, sizeof(piece));
            probe_short_text(keys[key], piece);
            at += q99_length(piece);
        }
        probe_end();
        part++;
    } while (at < length && part < 4);
}

/* ---- windows ------------------------------------------------------------------------------- */

static int q99_class_is(HWND window, const char *name)
{
    char seen[32];

    seen[0] = '\0';
    GetClassNameA(window, seen, sizeof(seen));
    return lstrcmpiA(seen, name) == 0;
}

static int q99_ours(HWND window)
{
    DWORD process = 0;

    GetWindowThreadProcessId(window, &process);
    return process == GetCurrentProcessId();
}

static HWND q99_child_of_class(HWND parent, const char *name)
{
    HWND child;

    for (child = GetWindow(parent, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        if (q99_class_is(child, name)) {
            return child;
        }
    }
    return NULL;
}

/* An Open box of either style, as against a box it raises. */
static int q99_open_like(HWND window)
{
    return GetDlgItem(window, Q99_EDT1) != NULL || GetDlgItem(window, Q99_LST1) != NULL ||
           q99_child_of_class(window, "SHELLDLL_DefView") != NULL;
}

static BOOL CALLBACK q99_seek_one(HWND window, LPARAM parameter)
{
    Q99Seek *seek = (Q99Seek *) parameter;

    if (window == seek->skip || window == q99_dir_dialog || !IsWindowVisible(window) ||
        !q99_ours(window) || !q99_class_is(window, "#32770") ||
        q99_open_like(window) != seek->open_like) {
        return TRUE;
    }
    seek->found = window;
    return FALSE;
}

/* The frontmost visible box of this process other than @p skip, of the kind asked for. */
static HWND q99_seek(HWND skip, int open_like)
{
    Q99Seek seek;

    seek.skip = skip;
    seek.found = NULL;
    seek.open_like = open_like;
    EnumWindows((WNDENUMPROC) q99_seek_one, (LPARAM) &seek);
    return seek.found;
}

/*
 * The case's Open box: the window the hook first heard from, or for a case
 * with no hook the first box of this process that looks like one.
 */
static HWND q99_find_open(void)
{
    HWND found;

    if (q99_open != NULL) {
        return IsWindow(q99_open) ? q99_open : NULL;
    }
    if (q99_case == NULL || (q99_case->options & Q99_O_HOOK) != 0) {
        return NULL;
    }
    found = q99_seek(NULL, 1);
    if (found != NULL) {
        q99_open = found;
        probe_name_window(found, "open");
    }
    return found;
}

static LRESULT CALLBACK q99_main_procedure(HWND window, UINT message, WPARAM wparam,
                                           LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q99_make_main(void)
{
    WNDCLASSA class_info;

    probe_zero(&class_info, sizeof(class_info));
    class_info.lpfnWndProc = q99_main_procedure;
    class_info.hInstance = q99_instance;
    class_info.hCursor = LoadCursorA(NULL, IDC_ARROW);
    class_info.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    class_info.lpszClassName = Q99_MAIN_CLASS;
    RegisterClassA(&class_info);
    q99_main = CreateWindowExA(0, Q99_MAIN_CLASS, "Q99", WS_OVERLAPPEDWINDOW, 20, 20, 160, 90,
                               NULL, NULL, q99_instance, NULL);
    probe_name_window(q99_main, "main");
    ShowWindow(q99_main, SW_SHOWNORMAL);
    UpdateWindow(q99_main);
    q99_pump(200);
}

/* ---- drives -------------------------------------------------------------------------------- */

static UINT q99_drive_type(char letter)
{
    char root[4];

    root[0] = letter;
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
    return GetDriveTypeA(root);
}

static void q99_letter_field(const char *key, char letter)
{
    char text[2];

    text[0] = letter != 0 ? letter : '-';
    text[1] = '\0';
    probe_str(key, text);
}

/* A drive's current folder as GetFullPathNameA gives it for "X:". */
static void q99_full_of(char letter, char *out)
{
    char drive[3];
    LPSTR part = NULL;

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    out[0] = '\0';
    if (GetFullPathNameA(drive, MAX_PATH, out, &part) == 0) {
        out[0] = '\0';
    }
}

/*
 * The second fixed disk, the CD-ROM drive and the first letter past the last
 * one in use, never hard-coded: with the second disk attached the CD-ROM drive
 * moves to E:.
 */
static void q99_find_drives(void)
{
    DWORD mask = GetLogicalDrives();
    DWORD bit;
    int highest = -1;

    for (bit = 0; bit < 26; bit++) {
        char letter = (char) ('A' + bit);
        UINT type;

        if ((mask & (1UL << bit)) == 0) {
            continue;
        }
        highest = (int) bit;
        type = q99_drive_type(letter);
        if (type == DRIVE_FIXED && letter != 'C' && q99_letter_d == 0) {
            q99_letter_d = letter;
        }
        if (type == DRIVE_CDROM && q99_letter_e == 0) {
            q99_letter_e = letter;
        }
    }
    if (highest >= 0 && highest < 25) {
        q99_letter_u = (char) ('A' + highest + 1);
    }
    if (q99_letter_d != 0) {
        q99_d_root[0] = q99_letter_d;
        q99_d_root[1] = ':';
        q99_d_root[2] = '\\';
        q99_d_root[3] = '\0';
        q99_copy(q99_d_work, q99_d_root, sizeof(q99_d_work));
        q99_copy(q99_d_work + 3, Q99_D_NAME, sizeof(q99_d_work) - 3);
        q99_join(q99_d_sub, q99_d_work, "SUB");
        q99_full_of(q99_letter_d, q99_d_start);
    }
    probe_start("drives");
    probe_hex("mask", mask);
    q99_letter_field("d", q99_letter_d);
    q99_letter_field("e", q99_letter_e);
    q99_letter_field("u", q99_letter_u);
    probe_end();
}

/* ---- the fixture --------------------------------------------------------------------------- */

static void q99_file_make(const char *folder, const char *name, DWORD attributes, DWORD *made)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written = 0;

    q99_join(path, folder, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        if (WriteFile(file, "q99", 3, &written, NULL) && written == 3) {
            (*made)++;
        }
        CloseHandle(file);
    }
    SetFileAttributesA(path, attributes);
}

static void q99_folder_make(const char *folder, const char *name, DWORD attributes, DWORD *made)
{
    char path[MAX_PATH];

    q99_join(path, folder, name);
    if (CreateDirectoryA(path, NULL)) {
        (*made)++;
    }
    if (attributes != 0) {
        SetFileAttributesA(path, attributes);
    }
}

/* Whether @p text holds @p part, ASCII letters in either case. */
static int q99_contains(const char *text, const char *part)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if (q99_same_prefix(text + index, part)) {
            return 1;
        }
    }
    return 0;
}

/*
 * Everything in a folder, two levels of folders deep; names gathered before
 * anything goes. Only a folder of this probe's own (a "\Q99" in its path) is
 * ever emptied, whatever a caller passes.
 */
static void q99_wipe(const char *folder, DWORD depth)
{
    static char names[3][40][64];
    static BYTE folders[3][40];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD index;

    if (depth > 2 || !q99_contains(folder, "\\Q99")) {
        return;
    }
    q99_join(pattern, folder, "*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    for (more = TRUE; more && count < 40; more = FindNextFileA(search, &q99_found)) {
        if (lstrcmpA(q99_found.cFileName, ".") == 0 || lstrcmpA(q99_found.cFileName, "..") == 0 ||
            q99_length(q99_found.cFileName) >= 64) {
            continue;
        }
        q99_copy(names[depth][count], q99_found.cFileName, 64);
        folders[depth][count] = (q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        count++;
    }
    FindClose(search);
    for (index = 0; index < count; index++) {
        q99_join(path, folder, names[depth][index]);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (folders[depth][index]) {
            q99_wipe(path, depth + 1);
            RemoveDirectoryA(path);
        } else {
            DeleteFileA(path);
        }
    }
}

/*
 * C:\W95T\TMP\Q99O: folders stored as MixedCase and UPPER (a file in each),
 * a hidden and a system folder, files with each attribute (as Q93WRAR's), a
 * mixed-case and a long name, WITH.TXT and NOEXT for the default extension,
 * and two names past ASCII stored in capitals.
 */
static void q99_fixture_make(void)
{
    char path[MAX_PATH];
    DWORD made = 0;

    SetCurrentDirectoryA(Q99_TMP);
    q99_wipe(Q99_WORK, 0);
    RemoveDirectoryA(Q99_WORK);
    CreateDirectoryA(Q99_TMP, NULL);
    if (CreateDirectoryA(Q99_WORK, NULL)) {
        made++;
    }
    q99_folder_make(Q99_WORK, "MixedCase", 0, &made);
    q99_folder_make(Q99_WORK, "UPPER", 0, &made);
    q99_folder_make(Q99_WORK, "HIDDIR", FILE_ATTRIBUTE_HIDDEN, &made);
    q99_folder_make(Q99_WORK, "SYSDIR", FILE_ATTRIBUTE_SYSTEM, &made);
    q99_join(path, Q99_WORK, "MixedCase");
    q99_file_make(path, "IN.TXT", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_join(path, Q99_WORK, "UPPER");
    q99_file_make(path, "UP.TXT", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "A.TXT", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "B.DAT", FILE_ATTRIBUTE_NORMAL, &made);
    q99_file_make(Q99_WORK, "RO.TXT", FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "HID.TXT", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "SYS.TXT", FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "mixed.Txt", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "Long File Name.txt", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "WITH.TXT", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, "NOEXT", FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, Q99_NAME_ETE, FILE_ATTRIBUTE_ARCHIVE, &made);
    q99_file_make(Q99_WORK, Q99_NAME_CAFE, FILE_ATTRIBUTE_ARCHIVE, &made);
    probe_start("fix");
    probe_u32("made", made);
    probe_u32("of", 18);
    probe_end();
}

/* The fixture as FindFirstFileA sees it, and MixedCase's alias for lpstrInitialDir. */
static void q99_tree(int print)
{
    char pattern[MAX_PATH];
    HANDLE search;

    q99_join(pattern, Q99_WORK, "*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search == INVALID_HANDLE_VALUE) {
        if (print) {
            q99_skip("tree", "none");
        }
        return;
    }
    do {
        if (lstrcmpA(q99_found.cFileName, "MixedCase") == 0 && q99_found.cAlternateFileName[0] != '\0') {
            q99_join(q99_alias_dir, Q99_WORK, q99_found.cAlternateFileName);
        }
        if (print) {
            probe_start("tree");
            probe_short_text("n", q99_found.cFileName);
            probe_short_text("s", q99_found.cAlternateFileName);
            probe_hex("a", q99_found.dwFileAttributes);
            q99_hex_text("x", q99_found.cFileName);
            probe_end();
        }
    } while (FindNextFileA(search, &q99_found));
    FindClose(search);
    if (q99_alias_dir[0] == '\0') {
        q99_join(q99_alias_dir, Q99_WORK, "MIXEDC~1");
    }
}

static int q99_fixture_gone(void)
{
    BOOL gone;

    SetCurrentDirectoryA(Q99_TMP);
    q99_wipe(Q99_WORK, 0);
    gone = RemoveDirectoryA(Q99_WORK);
    probe_start("fixgone");
    probe_u32("r", gone != 0);
    probe_u32("left", GetFileAttributesA(Q99_WORK) != 0xFFFFFFFFUL);
    probe_end();
    return GetFileAttributesA(Q99_WORK) == 0xFFFFFFFFUL;
}

/* <second disk>:\Q99D\SUB\D.TXT, and that folder made the disk's own current folder. */
static int q99_d_fixture(int make)
{
    DWORD made = 0;
    int gone;

    if (q99_letter_d == 0) {
        return 1;
    }
    if (make) {
        q99_wipe(q99_d_work, 0);
        RemoveDirectoryA(q99_d_work);
        if (CreateDirectoryA(q99_d_work, NULL)) {
            made++;
        }
        if (CreateDirectoryA(q99_d_sub, NULL)) {
            made++;
        }
        q99_file_make(q99_d_sub, "D.TXT", FILE_ATTRIBUTE_ARCHIVE, &made);
        probe_start("dfix");
        probe_u32("made", made);
        probe_u32("of", 3);
        probe_end();
        return 1;
    }
    /* A folder some drive's current folder names cannot be removed: the root first. */
    SetCurrentDirectoryA(q99_d_root);
    SetCurrentDirectoryA(Q99_TMP);
    q99_wipe(q99_d_work, 0);
    RemoveDirectoryA(q99_d_work);
    gone = GetFileAttributesA(q99_d_work) == 0xFFFFFFFFUL;
    probe_start("dfixgone");
    probe_u32("gone", (DWORD) gone);
    probe_end();
    return gone;
}

/* ---- Recent and RecentDocs, put back as Q86CDLG puts them back ----------------------------- */

static int q99_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q99_recent_count; index++) {
        if (lstrcmpiA(q99_recent_names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void q99_recent_snapshot(void)
{
    char pattern[MAX_PATH];
    HANDLE search;
    BOOL more;

    q99_recent_dir[0] = '\0';
    if (GetWindowsDirectoryA(q99_recent_dir, MAX_PATH - 16) < 3) {
        q99_skip("recent", "nowindir");
        return;
    }
    lstrcatA(q99_recent_dir, "\\Recent");
    q99_recent_ready = 1;
    q99_join(pattern, q99_recent_dir, "*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q99_found)) {
            if ((q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (q99_recent_count < Q99_RECENT && q99_length(q99_found.cFileName) < 64) {
                q99_copy(q99_recent_names[q99_recent_count], q99_found.cFileName, 64);
                q99_recent_count++;
            } else {
                q99_recent_over = 1;
            }
        }
        FindClose(search);
    }
    probe_start("recent");
    probe_u32("n", q99_recent_count);
    probe_u32("over", (DWORD) q99_recent_over);
    probe_end();
}

/* Shortcuts new in Recent since the start: listed, and deleted unless the list overflowed. */
static void q99_recent_check(const char *label)
{
    static char fresh[8][64];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD index;

    /* Without the snapshot (a child takes none) there is nothing to compare: nothing goes. */
    if (!q99_recent_ready) {
        return;
    }
    q99_join(pattern, q99_recent_dir, "*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q99_found)) {
            if ((q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
                q99_recent_known(q99_found.cFileName)) {
                continue;
            }
            if (count < 8 && q99_length(q99_found.cFileName) < 64) {
                q99_copy(fresh[count], q99_found.cFileName, 64);
                count++;
            }
        }
        FindClose(search);
    }
    for (index = 0; index < count; index++) {
        BOOL deleted = FALSE;

        if (!q99_recent_over) {
            q99_join(path, q99_recent_dir, fresh[index]);
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            deleted = DeleteFileA(path);
        }
        if (deleted) {
            q99_recent_deleted++;
        } else {
            q99_recent_failed++;
        }
        probe_start("rec");
        probe_str("c", label);
        probe_u32("del", deleted != 0);
        probe_short_text("t", fresh[index]);
        probe_end();
    }
}

static void q99_docs_snapshot(void)
{
    HKEY key;
    DWORD index;

    q99_docs_ready = 1;
    q99_docs_had = RegOpenKeyExA(HKEY_CURRENT_USER, Q99_DOCS_KEY, 0, KEY_READ, &key) == ERROR_SUCCESS;
    if (q99_docs_had) {
        for (index = 0;; index++) {
            Q99Value *value;
            DWORD name_size;
            LONG status;

            if (q99_docs_count >= Q99_DOCS) {
                q99_docs_over = 1;
                break;
            }
            value = &q99_docs[q99_docs_count];
            name_size = sizeof(value->name);
            value->size = sizeof(value->data);
            status = RegEnumValueA(key, index, value->name, &name_size, NULL, &value->type,
                                   value->data, &value->size);
            if (status == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (status != ERROR_SUCCESS) {
                q99_docs_over = 1;
                break;
            }
            q99_docs_count++;
        }
        RegCloseKey(key);
    }
    probe_start("docs");
    probe_str("f", "start");
    probe_u32("had", (DWORD) q99_docs_had);
    probe_u32("n", q99_docs_count);
    probe_u32("over", (DWORD) q99_docs_over);
    probe_end();
}

static const Q99Value *q99_docs_find(const char *name)
{
    DWORD index;

    for (index = 0; index < q99_docs_count; index++) {
        if (lstrcmpiA(q99_docs[index].name, name) == 0) {
            return &q99_docs[index];
        }
    }
    return NULL;
}

/* RecentDocs as it was at the start: values added go, values changed are written back. */
static void q99_docs_restore(void)
{
    static char names[16][Q99_DOCS_NAME];
    static BYTE data[Q99_DOCS_DATA];
    HKEY key;
    DWORD added = 0;
    DWORD changed = 0;
    DWORD index;

    if (!q99_docs_ready || q99_docs_over ||
        RegOpenKeyExA(HKEY_CURRENT_USER, Q99_DOCS_KEY, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        return;
    }
    if (!q99_docs_had) {
        RegCloseKey(key);
        probe_start("docs");
        probe_str("f", "end");
        probe_u32("made", 1);
        probe_u32("del", RegDeleteKeyA(HKEY_CURRENT_USER, Q99_DOCS_KEY) == ERROR_SUCCESS);
        probe_end();
        q99_docs_put++;
        return;
    }
    for (index = 0; added < 16; index++) {
        DWORD name_size = Q99_DOCS_NAME;
        DWORD type;
        DWORD size = sizeof(data);

        if (RegEnumValueA(key, index, names[added], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        if (q99_docs_find(names[added]) == NULL) {
            added++;
        }
    }
    for (index = 0; index < added; index++) {
        RegDeleteValueA(key, names[index]);
    }
    for (index = 0; index < q99_docs_count; index++) {
        const Q99Value *value = &q99_docs[index];
        DWORD type = 0;
        DWORD size = sizeof(data);
        DWORD at;
        int same;

        same = RegQueryValueExA(key, (LPSTR) value->name, NULL, &type, data, &size) ==
                   ERROR_SUCCESS &&
               type == value->type && size == value->size;
        for (at = 0; same && at < size; at++) {
            same = data[at] == value->data[at];
        }
        if (!same) {
            RegSetValueExA(key, value->name, 0, value->type, value->data, value->size);
            changed++;
        }
    }
    RegCloseKey(key);
    q99_docs_put += added + changed;
    if (added != 0 || changed != 0) {
        probe_start("docs");
        probe_str("f", "end");
        probe_u32("added", added);
        probe_u32("chg", changed);
        probe_end();
    }
}

/* ---- the guard ----------------------------------------------------------------------------- */

static WORD q99_safe_answer(HWND box)
{
    HWND child;

    if (GetDlgItem(box, IDCANCEL) != NULL) {
        return IDCANCEL;
    }
    if (GetDlgItem(box, IDNO) != NULL) {
        return IDNO;
    }
    for (child = GetWindow(box, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        if (q99_class_is(child, "Button")) {
            return (WORD) GetDlgCtrlID(child);
        }
    }
    return IDOK;
}

static char q99_owner_kind(HWND box)
{
    HWND owner = GetWindow(box, GW_OWNER);

    if (owner == NULL) {
        return 'n';
    }
    if (owner == q99_open) {
        return 'o';
    }
    if (owner == q99_main) {
        return 'm';
    }
    return 'x';
}

/* A window's text through a send that gives up: its thread may be inside the box's call. */
static void q99_guard_text(HWND window, char *text, int size)
{
    DWORD result = 0;

    text[0] = '\0';
    SendMessageTimeoutA(window, WM_GETTEXT, (WPARAM) size, (LPARAM) text, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                        300, &result);
    text[size - 1] = '\0';
}

static int q99_known_has(HWND window)
{
    DWORD index;

    for (index = 0; index < q99_known_count; index++) {
        if (q99_known[index] == window) {
            return 1;
        }
    }
    return 0;
}

static void q99_guard_record(HWND box)
{
    Q99GuardBox *record = &q99_gbox[q99_gbox_count];
    HWND child;

    probe_zero(record, sizeof(*record));
    record->ours = q99_ours(box);
    record->owner = q99_owner_kind(box);
    GetWindowRect(box, &record->rect);
    q99_guard_text(box, record->caption, sizeof(record->caption));
    for (child = GetWindow(box, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        if (q99_class_is(child, "Button") && record->buttons < 4) {
            record->ids[record->buttons] = (WORD) GetDlgCtrlID(child);
            q99_guard_text(child, record->button_text[record->buttons], 16);
            record->buttons++;
        } else if (q99_class_is(child, "Static") && record->text[0] == '\0' &&
                   (GetWindowLongA(child, GWL_STYLE) & SS_TYPEMASK) != SS_ICON) {
            q99_guard_text(child, record->text, sizeof(record->text));
        }
    }
    record->answer = q99_safe_answer(box);
    q99_gbox_count++;
    PostMessageA(box, WM_COMMAND, MAKEWPARAM(record->answer, BN_CLICKED),
                 (LPARAM) GetDlgItem(box, record->answer));
}

/* A box that came up after the reader was armed and stays up: read once, then answered. */
static BOOL CALLBACK q99_reader_one(HWND window, LPARAM parameter)
{
    DWORD slot;

    (void) parameter;
    if (!IsWindowVisible(window) || !q99_class_is(window, "#32770") || window == q99_open ||
        window == q99_dir_dialog || q99_known_has(window) || q99_open_like(window)) {
        return TRUE;
    }
    for (slot = 0; slot < Q99_SEEN && q99_seen[slot] != NULL && q99_seen[slot] != window; slot++) {
    }
    if (slot == Q99_SEEN) {
        return TRUE;
    }
    q99_seen[slot] = window;
    q99_seen_polls[slot]++;
    if (q99_seen_polls[slot] == Q99_READER_POLLS && q99_gbox_count < Q99_GBOXES) {
        q99_guard_record(window);
    }
    return TRUE;
}

static BOOL CALLBACK q99_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (IsWindowVisible(window) && q99_ours(window) && q99_class_is(window, "#32770")) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        if ((q99_guard_round & 1) != 0) {
            PostMessageA(window, WM_COMMAND, IDNO, 0);
        }
        q99_guard_posts++;
    }
    return TRUE;
}

/* Past a case's deadline, IDCANCEL (and every other round IDNO) to each box of this process. */
static DWORD WINAPI q99_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q99_guard_quit) {
        DWORD until;

        Sleep(Q99_GUARD_POLL_MS);
        /* Busy is raised before the reader is looked at, so a disarm never misses a poll. */
        q99_reader_busy = 1;
        if (q99_reader_on) {
            EnumWindows((WNDENUMPROC) q99_reader_one, 0);
        }
        q99_reader_busy = 0;
        until = q99_guard_until;
        if (until != 0 && (long) (GetTickCount() - until) >= 0) {
            EnumWindows((WNDENUMPROC) q99_guard_one, 0);
            q99_guard_round++;
        }
    }
    return 0;
}

static void q99_guard_start(void)
{
    HANDLE thread;
    DWORD id;

    thread = CreateThread(NULL, 0, q99_guard, NULL, 0, &id);
    if (thread != NULL) {
        CloseHandle(thread);
    }
}

static BOOL CALLBACK q99_known_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q99_known_count < Q99_KNOWN) {
        q99_known[q99_known_count] = window;
        q99_known_count++;
    }
    return TRUE;
}

/* Every top-level window now is known; the reader looks only at the ones that come after. */
static void q99_reader_arm(void)
{
    DWORD slot;

    q99_known_count = 0;
    EnumWindows((WNDENUMPROC) q99_known_one, 0);
    for (slot = 0; slot < Q99_SEEN; slot++) {
        q99_seen[slot] = NULL;
        q99_seen_polls[slot] = 0;
    }
    q99_gbox_count = 0;
    q99_reader_on = 1;
}

static void q99_reader_disarm(void)
{
    DWORD start = GetTickCount();

    q99_reader_on = 0;
    /* A poll under way finishes its record before the main thread reads it. */
    while (q99_reader_busy && GetTickCount() - start < 3000) {
        Sleep(20);
    }
}

static void q99_gbox_lines(const char *label)
{
    LONG index;
    DWORD button;

    for (index = 0; index < q99_gbox_count; index++) {
        const Q99GuardBox *record = &q99_gbox[index];
        char owner[2];

        owner[0] = record->owner;
        owner[1] = '\0';
        probe_start("gbox");
        probe_str("c", label);
        probe_u32("n", (DWORD) index);
        probe_u32("ours", (DWORD) record->ours);
        probe_str("own", owner);
        probe_u32("ans", record->answer);
        probe_short_text("cap", record->caption);
        probe_end();
        probe_start("gboxr");
        probe_str("c", label);
        probe_u32("n", (DWORD) index);
        probe_rect("r", &record->rect);
        probe_end();
        q99_chunks("gboxt", label, (DWORD) index, record->text);
        for (button = 0; button < record->buttons; button++) {
            probe_start("gboxb");
            probe_str("c", label);
            probe_u32("n", (DWORD) index);
            probe_u32("id", record->ids[button]);
            probe_short_text("t", record->button_text[button]);
            probe_end();
        }
    }
}

/* ---- the hook: it only records ------------------------------------------------------------- */

static void q99_hook_add(BYTE kind, WORD id, WORD code, WORD index)
{
    if (q99_hook_count < Q99_HOOKS) {
        q99_hooks[q99_hook_count].kind = kind;
        q99_hooks[q99_hook_count].id = id;
        q99_hooks[q99_hook_count].code = code;
        q99_hooks[q99_hook_count].index = index;
    }
    q99_hook_count++;
}

/* The name FILEOKSTRING comes with, as the copy of the structure holds it then. */
static void q99_fileok_note(LPARAM lparam)
{
    const OPENFILENAMEA *seen = (const OPENFILENAMEA *) lparam;

    q99_fileok_seen = 1;
    q99_fileok_text[0] = '\0';
    if (seen != NULL && !IsBadReadPtr(seen, sizeof(*seen)) && seen->lpstrFile != NULL &&
        !IsBadStringPtrA(seen->lpstrFile, sizeof(q99_fileok_text))) {
        q99_copy(q99_fileok_text, seen->lpstrFile, sizeof(q99_fileok_text));
    }
}

static UINT APIENTRY q99_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (q99_open == NULL) {
        q99_open = dialog;
        probe_name_window(dialog, "open");
    }
    if (message == WM_INITDIALOG) {
        const OPENFILENAMEA *seen = (const OPENFILENAMEA *) lparam;

        q99_hook_add('I', (WORD) (seen == &q99_ofn ? 1 : seen == NULL ? 0 : 2),
                     (WORD) (seen != NULL ? seen->lCustData : 0), 0);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        q99_hook_add('C', LOWORD(wparam), HIWORD(wparam), 0);
    } else if (message != 0 && message == q99_msg_lbsel) {
        q99_hook_add('L', (WORD) wparam, HIWORD(lparam), LOWORD(lparam));
    } else if (message != 0 && message == q99_msg_fileok) {
        q99_hook_add('F', (WORD) wparam, 0, 0);
        q99_fileok_note(lparam);
    } else if (message != 0 && message == q99_msg_share) {
        q99_hook_add('S', (WORD) wparam, 0, 0);
    } else if (message != 0 && message == q99_msg_help) {
        q99_hook_add('H', (WORD) wparam, 0, 0);
    }
    return 0;
}

static void q99_hook_lines(const char *label)
{
    DWORD index;

    probe_start("hkn");
    probe_str("c", label);
    probe_u32("n", q99_hook_count);
    probe_end();
    for (index = 0; index < q99_hook_count && index < Q99_HOOKS; index++) {
        const Q99Hook *hook = &q99_hooks[index];

        probe_start("hk");
        probe_str("c", label);
        probe_u32("i", index);
        switch (hook->kind) {
        case 'I':
            probe_str("m", "INIT");
            probe_str("l", hook->id == 1 ? "same" : hook->id == 0 ? "null" : "other");
            probe_hex("cu", hook->code);
            break;
        case 'C':
            probe_str("m", "CMD");
            probe_u32("id", hook->id);
            probe_hex("code", hook->code);
            break;
        case 'L':
            probe_str("m", "LBSEL");
            probe_u32("id", hook->id);
            probe_s32("ix", (long) (short) hook->index);
            probe_u32("cd", hook->code);
            break;
        case 'F':
            probe_str("m", "FILEOK");
            probe_u32("w", hook->id);
            break;
        case 'S':
            probe_str("m", "SHARE");
            break;
        default:
            probe_str("m", "HELP");
            break;
        }
        probe_end();
    }
}

/* ---- what a step reads --------------------------------------------------------------------- */

static void q99_head(void)
{
    probe_str("c", q99_case->label);
    probe_u32("s", q99_step);
}

static void q99_where(void)
{
    char current[MAX_PATH];
    char c_full[MAX_PATH];
    char d_full[MAX_PATH];

    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    q99_full_of('C', c_full);
    d_full[0] = '\0';
    if (q99_letter_d != 0) {
        q99_full_of(q99_letter_d, d_full);
    }
    probe_start("cwd");
    q99_head();
    q99_path("cd", "cdk", current);
    probe_end();
    probe_start("pfx");
    q99_head();
    q99_path("pc", "pck", c_full);
    probe_short_text("pd", q99_letter_d != 0 ? d_full : "-");
    probe_end();
}

static void q99_edit_line(HWND open, const char *tag)
{
    HWND edit = GetDlgItem(open, Q99_EDT1);
    DWORD selection = 0;

    q99_text[0] = '\0';
    if (edit != NULL) {
        GetWindowTextA(edit, q99_text, sizeof(q99_text));
        selection = (DWORD) SendMessageA(edit, EM_GETSEL, 0, 0);
    }
    probe_start(tag);
    q99_head();
    probe_u32("h", q99_hook_count);
    probe_short_text("t", q99_text);
    probe_point("sel", (long) LOWORD(selection), (long) HIWORD(selection));
    q99_hex_text("x", q99_text);
    probe_end();
}

static void q99_list_lines(const char *tag, const char *item_tag, HWND list)
{
    LRESULT count;
    LRESULT index;
    LRESULT selected;
    LRESULT top;
    LRESULT chosen;

    if (list == NULL) {
        probe_start(tag);
        q99_head();
        probe_str("none", "1");
        probe_end();
        return;
    }
    count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    selected = SendMessageA(list, LB_GETCURSEL, 0, 0);
    top = SendMessageA(list, LB_GETTOPINDEX, 0, 0);
    chosen = SendMessageA(list, LB_GETSELCOUNT, 0, 0);
    probe_start(tag);
    q99_head();
    probe_s32("n", count);
    probe_s32("sel", selected);
    probe_s32("ns", chosen);
    probe_s32("top", top);
    probe_hex("st", (DWORD) GetWindowLongA(list, GWL_STYLE));
    probe_end();
    for (index = 0; index < count && index < Q99_ITEMS; index++) {
        q99_text[0] = '\0';
        if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0) < (LRESULT) sizeof(q99_text)) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) q99_text);
        }
        probe_start(item_tag);
        q99_head();
        probe_s32("i", index);
        probe_short_text("t", q99_text);
        q99_hex_text("x", q99_text);
        probe_end();
    }
}

static void q99_combo_text(HWND combo, LRESULT index, char *text, DWORD size)
{
    text[0] = '\0';
    if (combo != NULL && index >= 0 &&
        SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM) index, 0) < (LRESULT) size) {
        SendMessageA(combo, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
    }
}

static void q99_combo_line(HWND open)
{
    HWND types = GetDlgItem(open, Q99_CMB1);
    HWND drives = GetDlgItem(open, Q99_CMB2);
    LRESULT type_count = types != NULL ? SendMessageA(types, CB_GETCOUNT, 0, 0) : -2;
    LRESULT type_index = types != NULL ? SendMessageA(types, CB_GETCURSEL, 0, 0) : -2;
    LRESULT drive_count = drives != NULL ? SendMessageA(drives, CB_GETCOUNT, 0, 0) : -2;
    LRESULT drive_index = drives != NULL ? SendMessageA(drives, CB_GETCURSEL, 0, 0) : -2;

    q99_combo_text(types, type_index, q99_text, sizeof(q99_text));
    q99_combo_text(drives, drive_index, q99_text2, sizeof(q99_text2));
    probe_start("cb1");
    q99_head();
    probe_s32("n", type_count);
    probe_s32("sel", type_index);
    probe_short_text("t", q99_text);
    probe_end();
    probe_start("cb2");
    q99_head();
    probe_s32("n", drive_count);
    probe_s32("sel", drive_index);
    probe_short_text("t", q99_text2);
    probe_end();
}

static void q99_read(HWND open)
{
    q99_text[0] = '\0';
    GetDlgItemTextA(open, Q99_STC1, q99_text, sizeof(q99_text));
    probe_start("box");
    q99_head();
    probe_u32("h", q99_hook_count);
    q99_path("stc1", "k", q99_text);
    probe_u32("ac", GetActiveWindow() == open);
    probe_end();
    q99_where();
    q99_edit_line(open, "edt");
    q99_list_lines("l1", "l1i", GetDlgItem(open, Q99_LST1));
    q99_list_lines("l2", "l2i", GetDlgItem(open, Q99_LST2));
    q99_combo_line(open);
}

/* cmb1's items with the item data the box gave each. */
static void q99_types(HWND open)
{
    HWND types = GetDlgItem(open, Q99_CMB1);
    LRESULT count = types != NULL ? SendMessageA(types, CB_GETCOUNT, 0, 0) : -2;
    LRESULT selected = types != NULL ? SendMessageA(types, CB_GETCURSEL, 0, 0) : -2;
    LRESULT index;

    probe_start("ty");
    q99_head();
    probe_s32("n", count);
    probe_s32("sel", selected);
    probe_end();
    for (index = 0; index < count && index < Q99_ITEMS; index++) {
        DWORD data = (DWORD) SendMessageA(types, CB_GETITEMDATA, (WPARAM) index, 0);

        q99_combo_text(types, index, q99_text, sizeof(q99_text));
        probe_start("tyi");
        q99_head();
        probe_s32("i", index);
        probe_hex("d", data);
        probe_short_text("t", q99_text);
        probe_end();
    }
}

/* cmb2's items, the item data the box gave each (its picture) and the drive's own type. */
static void q99_drives_read(HWND open)
{
    HWND drives = GetDlgItem(open, Q99_CMB2);
    LRESULT count = drives != NULL ? SendMessageA(drives, CB_GETCOUNT, 0, 0) : -2;
    LRESULT selected = drives != NULL ? SendMessageA(drives, CB_GETCURSEL, 0, 0) : -2;
    LRESULT index;

    probe_start("dr");
    q99_head();
    probe_s32("n", count);
    probe_s32("sel", selected);
    probe_end();
    for (index = 0; index < count && index < Q99_ITEMS; index++) {
        DWORD data = (DWORD) SendMessageA(drives, CB_GETITEMDATA, (WPARAM) index, 0);
        UINT type;

        q99_combo_text(drives, index, q99_text, sizeof(q99_text));
        type = q99_text[0] != '\0' ? q99_drive_type(q99_upper(q99_text[0])) : 0;
        probe_start("dri");
        q99_head();
        probe_s32("i", index);
        probe_short_text("t", q99_text);
        probe_hex("d", data);
        probe_u32("ty", type);
        probe_end();
    }
}

/* Every control of the box: enough to tell the old box from Explorer's, and a template's own. */
static void q99_controls(HWND open)
{
    HWND child;
    char class_name[24];

    for (child = GetWindow(open, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        class_name[0] = '\0';
        GetClassNameA(child, class_name, sizeof(class_name));
        q99_text[0] = '\0';
        GetWindowTextA(child, q99_text, sizeof(q99_text));
        probe_start("ctl");
        probe_str("c", q99_case->label);
        probe_s32("id", GetDlgCtrlID(child));
        probe_short_text("cl", class_name);
        probe_hex("st", (DWORD) GetWindowLongA(child, GWL_STYLE));
        probe_u32("v", IsWindowVisible(child) != 0);
        probe_short_text("t", q99_text);
        probe_end();
    }
}

/* ---- the drawn names in lst1 ---------------------------------------------------------------- */

/* A block of @p dc read into q99_pixels as a 24-bit DIB, bottom row first. */
static int q99_grab(HDC dc, long x, long y, long w, long h)
{
    HDC memory = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, (int) w, (int) h);
    BITMAPINFO info;
    HGDIOBJ old;
    int lines = 0;

    if (memory != NULL && bitmap != NULL) {
        old = SelectObject(memory, bitmap);
        BitBlt(memory, 0, 0, (int) w, (int) h, dc, (int) x, (int) y, SRCCOPY);
        SelectObject(memory, old);
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        lines = GetDIBits(memory, bitmap, 0, (UINT) h, q99_pixels, &info, DIB_RGB_COLORS);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    return lines == (int) h;
}

static DWORD q99_pixel(long w, long h, long x, long y)
{
    DWORD stride = ((DWORD) w * 3 + 3) & ~3UL;
    const BYTE *at = q99_pixels + (DWORD) (h - 1 - y) * stride + (DWORD) x * 3;

    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16);
}

/*
 * The pixels of a grabbed block that differ from its top right corner: their
 * box's size, their count and a CRC of their places measured from that box,
 * so that the same text drawn anywhere gives the same CRC.
 */
static void q99_ink_measure(long w, long h, Q99Ink *ink)
{
    DWORD background = q99_pixel(w, h, w - 1, 0);
    long left = w;
    long top = h;
    long right = -1;
    long bottom = -1;
    long x;
    long y;

    ink->n = 0;
    ink->crc = 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            if (q99_pixel(w, h, x, y) != background) {
                left = x < left ? x : left;
                top = y < top ? y : top;
                right = x > right ? x : right;
                bottom = y > bottom ? y : bottom;
                ink->n++;
            }
        }
    }
    ink->w = ink->n != 0 ? right - left + 1 : 0;
    ink->h = ink->n != 0 ? bottom - top + 1 : 0;
    for (y = top; ink->n != 0 && y <= bottom; y++) {
        for (x = left; x <= right; x++) {
            if (q99_pixel(w, h, x, y) != background) {
                long at[2];

                at[0] = x - left;
                at[1] = y - top;
                ink->crc = probe_crc32(ink->crc, at, sizeof(at));
            }
        }
    }
}

/* A text drawn black on white in @p font, as a candidate for what the box drew. */
static void q99_render(HFONT font, const char *text, Q99Ink *ink)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, Q99_INK_W, Q99_INK_H);
    BITMAPINFO info;
    RECT rect;
    HGDIOBJ old;
    HGDIOBJ old_font = NULL;
    int lines = 0;

    if (memory != NULL && bitmap != NULL) {
        old = SelectObject(memory, bitmap);
        if (font != NULL) {
            old_font = SelectObject(memory, font);
        }
        rect.left = 0;
        rect.top = 0;
        rect.right = Q99_INK_W;
        rect.bottom = Q99_INK_H;
        FillRect(memory, &rect, (HBRUSH) GetStockObject(WHITE_BRUSH));
        SetBkMode(memory, TRANSPARENT);
        SetTextColor(memory, RGB(0, 0, 0));
        TextOutA(memory, 4, 2, text, lstrlenA(text));
        if (old_font != NULL) {
            SelectObject(memory, old_font);
        }
        SelectObject(memory, old);
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = Q99_INK_W;
        info.bmiHeader.biHeight = Q99_INK_H;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        lines = GetDIBits(memory, bitmap, 0, Q99_INK_H, q99_pixels, &info, DIB_RGB_COLORS);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    if (lines == Q99_INK_H) {
        q99_ink_measure(Q99_INK_W, Q99_INK_H, ink);
    } else {
        probe_zero(ink, sizeof(*ink));
    }
}

static LRESULT q99_find_item(HWND list, const char *name, int combo)
{
    UINT get_count = combo ? CB_GETCOUNT : LB_GETCOUNT;
    UINT get_length = combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN;
    UINT get_text = combo ? CB_GETLBTEXT : LB_GETTEXT;
    LRESULT count;
    LRESULT index;
    int pass;

    if (list == NULL) {
        return -1;
    }
    count = SendMessageA(list, get_count, 0, 0);
    for (pass = 0; pass < 2; pass++) {
        for (index = 0; index < count; index++) {
            q99_text2[0] = '\0';
            if (SendMessageA(list, get_length, (WPARAM) index, 0) < (LRESULT) sizeof(q99_text2)) {
                SendMessageA(list, get_text, (WPARAM) index, (LPARAM) q99_text2);
            }
            if ((pass == 0 ? lstrcmpA(q99_text2, name) : lstrcmpiA(q99_text2, name)) == 0) {
                return index;
            }
        }
    }
    return -1;
}

static void q99_ink_candidate(LRESULT index, const char *kind, const Q99Ink *ink)
{
    probe_start("inkc");
    probe_str("c", q99_case->label);
    probe_s32("i", index);
    probe_str("k", kind);
    probe_s32("w", ink->w);
    probe_s32("h", ink->h);
    probe_u32("n", ink->n);
    probe_hex("crc", ink->crc);
    probe_end();
}

static int q99_ink_same(const Q99Ink *a, const Q99Ink *b)
{
    return a->n != 0 && a->n == b->n && a->w == b->w && a->h == b->h && a->crc == b->crc;
}

/*
 * How lst1 drew a name (open_box.c:115): its ink on the screen, against the
 * name drawn as stored (s), lowered by CharLowerA (l) and lowered in ASCII
 * only (a), in the list's own font; m names the first that matches.
 */
static void q99_ink_item(HWND list, const char *name)
{
    char lowered[64];
    char ascii[64];
    Q99Ink seen;
    Q99Ink stored;
    Q99Ink lower;
    Q99Ink plain;
    RECT rect;
    LRESULT index = q99_find_item(list, name, 0);
    HFONT font;
    HDC dc;
    int grabbed = 0;
    DWORD at;

    probe_zero(&seen, sizeof(seen));
    probe_zero(&rect, sizeof(rect));
    if (index >= 0) {
        SendMessageA(list, LB_SETTOPINDEX, (WPARAM) index, 0);
        UpdateWindow(list);
        if (SendMessageA(list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect) != LB_ERR &&
            rect.right > rect.left && rect.bottom > rect.top) {
            long w = rect.right - rect.left < Q99_INK_W ? rect.right - rect.left : Q99_INK_W;
            long h = rect.bottom - rect.top < Q99_INK_H ? rect.bottom - rect.top : Q99_INK_H;

            dc = GetDC(list);
            grabbed = q99_grab(dc, rect.left, rect.top, w, h);
            ReleaseDC(list, dc);
            if (grabbed) {
                q99_ink_measure(w, h, &seen);
            }
        }
    }
    font = (HFONT) SendMessageA(list, WM_GETFONT, 0, 0);
    q99_copy(lowered, name, sizeof(lowered));
    CharLowerA(lowered);
    q99_copy(ascii, name, sizeof(ascii));
    for (at = 0; ascii[at] != '\0'; at++) {
        if (ascii[at] >= 'A' && ascii[at] <= 'Z') {
            ascii[at] = (char) (ascii[at] - 'A' + 'a');
        }
    }
    q99_render(font, name, &stored);
    q99_render(font, lowered, &lower);
    q99_render(font, ascii, &plain);
    probe_start("ink");
    probe_str("c", q99_case->label);
    probe_s32("i", index);
    probe_short_text("t", name);
    probe_s32("y", rect.top);
    probe_s32("w", seen.w);
    probe_s32("h", seen.h);
    probe_u32("n", seen.n);
    probe_hex("crc", seen.crc);
    probe_str("m", q99_ink_same(&seen, &stored) ? "s"
                   : q99_ink_same(&seen, &lower) ? "l"
                   : q99_ink_same(&seen, &plain) ? "a"
                                                 : "-");
    probe_end();
    q99_ink_candidate(index, "s", &stored);
    q99_ink_candidate(index, "l", &lower);
    q99_ink_candidate(index, "a", &plain);
}

static void q99_ink(HWND open)
{
    static const char *const names[] = {"A.TXT", Q99_NAME_ETE, Q99_NAME_CAFE, "mixed.Txt"};
    HWND list = GetDlgItem(open, Q99_LST1);
    DWORD index;

    if (list == NULL) {
        q99_skip(q99_case->label, "nolst1");
        return;
    }
    UpdateWindow(open);
    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        q99_ink_item(list, names[index]);
    }
    SendMessageA(list, LB_SETTOPINDEX, 0, 0);
    UpdateWindow(list);
}

/* ---- boxes the box raises ------------------------------------------------------------------- */

static const char *q99_icon_kind(HICON icon)
{
    if (icon == NULL) {
        return "none";
    }
    if (icon == LoadIconA(NULL, IDI_EXCLAMATION)) {
        return "excl";
    }
    if (icon == LoadIconA(NULL, IDI_HAND)) {
        return "hand";
    }
    if (icon == LoadIconA(NULL, IDI_QUESTION)) {
        return "ques";
    }
    if (icon == LoadIconA(NULL, IDI_ASTERISK)) {
        return "info";
    }
    return "other";
}

/* A box's caption, place, owner, text, icon and buttons, read on the thread that owns it. */
static void q99_read_box(const char *why, HWND box)
{
    char caption[64];
    char class_name[24];
    RECT rect;
    HWND child;
    HWND focus = GetFocus();
    const char *icon = "none";
    long icon_id = -1;

    caption[0] = '\0';
    GetWindowTextA(box, caption, sizeof(caption));
    GetWindowRect(box, &rect);
    probe_start("mbox");
    q99_head();
    probe_u32("n", q99_boxes);
    probe_str("w", why);
    probe_window("own", GetWindow(box, GW_OWNER));
    probe_short_text("cap", caption);
    probe_end();
    probe_start("mboxr");
    q99_head();
    probe_u32("n", q99_boxes);
    probe_rect("r", &rect);
    probe_end();
    probe_start("mboxs");
    q99_head();
    probe_u32("n", q99_boxes);
    probe_hex("st", (DWORD) GetWindowLongA(box, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(box, GWL_EXSTYLE));
    probe_s32("bf", focus != NULL && GetParent(focus) == box ? (long) GetDlgCtrlID(focus) : -1);
    probe_u32("act", GetActiveWindow() == box);
    probe_end();
    for (child = GetWindow(box, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        DWORD style = (DWORD) GetWindowLongA(child, GWL_STYLE);

        class_name[0] = '\0';
        GetClassNameA(child, class_name, sizeof(class_name));
        q99_text[0] = '\0';
        GetWindowTextA(child, q99_text, sizeof(q99_text));
        if (lstrcmpiA(class_name, "Static") == 0 && (style & SS_TYPEMASK) == SS_ICON) {
            icon = q99_icon_kind((HICON) SendMessageA(child, STM_GETICON, 0, 0));
            icon_id = (long) GetDlgCtrlID(child);
        } else if (lstrcmpiA(class_name, "Static") == 0) {
            q99_chunks("mboxt", q99_case->label, q99_boxes, q99_text);
        } else {
            probe_start("mboxb");
            q99_head();
            probe_u32("n", q99_boxes);
            probe_s32("id", GetDlgCtrlID(child));
            probe_short_text("cl", class_name);
            probe_short_text("t", q99_text);
            probe_u32("df", (style & BS_TYPEMASK) == BS_DEFPUSHBUTTON);
            probe_end();
        }
    }
    probe_start("mboxi");
    q99_head();
    probe_u32("n", q99_boxes);
    probe_str("icon", icon);
    probe_s32("iid", icon_id);
    probe_end();
}

static void q99_answer_box(const char *why, HWND box)
{
    WORD answer;

    q99_read_box(why, box);
    answer = q99_safe_answer(box);
    probe_start("mboxa");
    q99_head();
    probe_u32("n", q99_boxes);
    probe_u32("ans", answer);
    probe_end();
    PostMessageA(box, WM_COMMAND, MAKEWPARAM(answer, BN_CLICKED), (LPARAM) GetDlgItem(box, answer));
    q99_boxes++;
}

/* Where the focus is once a box has gone, and what edt1 holds and has selected. */
static void q99_focus(HWND open)
{
    HWND focus = GetFocus();
    char class_name[24];

    class_name[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, class_name, sizeof(class_name));
    }
    probe_start("foc");
    q99_head();
    probe_u32("h", q99_hook_count);
    probe_s32("f", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_short_text("fc", class_name);
    probe_window("in", focus != NULL ? GetParent(focus) : NULL);
    probe_window("act", GetActiveWindow());
    probe_end();
    q99_edit_line(open, "edt");
}

/* ---- the steps ------------------------------------------------------------------------------- */

static void q99_post_command(HWND open, int id, int code)
{
    PostMessageA(open, WM_COMMAND, MAKEWPARAM(id, code), (LPARAM) GetDlgItem(open, id));
}

static char q99_letter_of(const char *which)
{
    if (which == NULL || which[0] == 'c') {
        return 'C';
    }
    return which[0] == 'd' ? q99_letter_d : q99_letter_e;
}

static void q99_act_line(const char *tag, const char *key, const char *text, long index)
{
    probe_start(tag);
    q99_head();
    probe_u32("h", q99_hook_count);
    probe_short_text(key, text);
    probe_s32("i", index);
    probe_end();
}

/* A drive chosen in cmb2 as a person's choice ends: the selection, then CBN_SELCHANGE. */
static void q99_choose_drive(HWND open, const char *which)
{
    HWND drives = GetDlgItem(open, Q99_CMB2);
    char letter = q99_letter_of(which);
    char wanted[3];
    LRESULT count;
    LRESULT index;
    LRESULT found = -1;

    wanted[0] = letter;
    wanted[1] = ':';
    wanted[2] = '\0';
    if (letter == 0 || drives == NULL) {
        q99_act_line("drv", "l", "-", -1);
        return;
    }
    count = SendMessageA(drives, CB_GETCOUNT, 0, 0);
    for (index = 0; index < count && found < 0; index++) {
        q99_combo_text(drives, index, q99_text2, sizeof(q99_text2));
        if (q99_upper(q99_text2[0]) == letter) {
            found = index;
        }
    }
    q99_act_line("drv", "l", wanted, (long) found);
    if (found >= 0) {
        SendMessageA(drives, CB_SETCURSEL, (WPARAM) found, 0);
        q99_post_command(open, Q99_CMB2, CBN_SELCHANGE);
    }
}

static int q99_box_step(HWND open, HWND box)
{
    if (box != NULL) {
        if (q99_case->shot != NULL) {
            probe_shot(q99_case->shot, 0);
        }
        q99_answer_box("want", box);
        q99_box_wait = 0;
        return Q99_NEXT;
    }
    if (open == NULL) {
        probe_start("nobox");
        q99_head();
        probe_u32("gone", 1);
        probe_end();
        return Q99_END;
    }
    q99_box_wait++;
    if (q99_box_wait < Q99_BOX_TICKS) {
        return Q99_STAY;
    }
    q99_box_wait = 0;
    probe_start("nobox");
    q99_head();
    probe_u32("gone", 0);
    probe_end();
    return Q99_NEXT;
}

static int q99_do_step(const Q99Step *step, HWND open, HWND box)
{
    const char *text = step->arg != NULL ? step->arg : q99_case->typed;
    HWND list;
    LRESULT index;
    LRESULT second;

    switch (step->op) {
    case Q99_READ:
        q99_read(open);
        break;
    case Q99_DRIVES:
        q99_drives_read(open);
        break;
    case Q99_INK:
        q99_ink(open);
        break;
    case Q99_SHOT:
        UpdateWindow(open);
        probe_shot(step->arg, 0);
        break;
    case Q99_TYPE:
        q99_act_line("typ", "t", text != NULL ? text : "", -1);
        SetDlgItemTextA(open, Q99_EDT1, text != NULL ? text : "");
        break;
    case Q99_PICK:
        list = GetDlgItem(open, Q99_LST1);
        index = q99_find_item(list, step->arg, 0);
        q99_act_line("pick", "t", step->arg, (long) index);
        if (index >= 0) {
            SendMessageA(list, LB_SETCURSEL, (WPARAM) index, 0);
            q99_post_command(open, Q99_LST1, LBN_SELCHANGE);
        }
        break;
    case Q99_MPICK:
        list = GetDlgItem(open, Q99_LST1);
        index = q99_find_item(list, step->arg, 0);
        second = q99_find_item(list, step->arg2, 0);
        probe_start("mpick");
        q99_head();
        probe_u32("h", q99_hook_count);
        probe_s32("i1", (long) index);
        probe_s32("i2", (long) second);
        probe_end();
        if (index >= 0) {
            SendMessageA(list, LB_SETSEL, TRUE, (LPARAM) index);
        }
        if (second >= 0) {
            SendMessageA(list, LB_SETSEL, TRUE, (LPARAM) second);
        }
        q99_post_command(open, Q99_LST1, LBN_SELCHANGE);
        break;
    case Q99_FOLDER:
        list = GetDlgItem(open, Q99_LST2);
        index = q99_find_item(list, step->arg, 0);
        q99_act_line("fold", "t", step->arg, (long) index);
        if (index >= 0) {
            SendMessageA(list, LB_SETCURSEL, (WPARAM) index, 0);
            q99_post_command(open, Q99_LST2, LBN_DBLCLK);
        }
        break;
    case Q99_DRIVE:
        q99_choose_drive(open, step->arg);
        break;
    case Q99_OKFOCUS:
        /* As a click on OK leaves it: the focus on the button, so that where it goes after a refusal shows. */
        SetFocus(GetDlgItem(open, IDOK));
        q99_act_line("act", "a", "okf", -1);
        q99_post_command(open, IDOK, BN_CLICKED);
        break;
    case Q99_OK:
        q99_act_line("act", "a", "ok", -1);
        q99_post_command(open, IDOK, BN_CLICKED);
        break;
    case Q99_CANCEL:
        q99_act_line("act", "a", "can", -1);
        q99_post_command(open, IDCANCEL, BN_CLICKED);
        break;
    case Q99_BOX:
        return q99_box_step(open, box);
    case Q99_FOCUS:
        q99_focus(open);
        break;
    case Q99_EDIT:
        q99_edit_line(open, "edt");
        break;
    case Q99_CTRLS:
        q99_controls(open);
        break;
    case Q99_TYPES:
        q99_types(open);
        break;
    default:
        break;
    }
    return Q99_NEXT;
}

static void q99_tick(void)
{
    const Q99Case *c = q99_case;
    HWND open;
    HWND box;
    int answer;

    if (q99_in_tick || c == NULL) {
        return;
    }
    q99_in_tick = 1;
    q99_ticks++;
    open = q99_find_open();
    if (q99_step >= c->step_count) {
        /* The script is done and the box is still up: it is cancelled, and that is counted. */
        if (open != NULL && ++q99_after >= Q99_END_TICKS) {
            q99_post_command(open, IDCANCEL, BN_CLICKED);
            q99_forced++;
            q99_after = 0;
        }
    } else if (c->steps[q99_step].op == Q99_WAIT) {
        if (open != NULL) {
            q99_step++;
        } else if (q99_ticks > Q99_WAIT_TICKS) {
            q99_step = c->step_count;
        }
    } else if (open == NULL && c->steps[q99_step].op != Q99_BOX) {
        probe_start("gone");
        q99_head();
        probe_end();
        q99_step = c->step_count;
    } else {
        box = q99_seek(open, 0);
        if (box != NULL && c->steps[q99_step].op != Q99_BOX) {
            q99_answer_box("stray", box);
        } else {
            answer = q99_do_step(&c->steps[q99_step], open, box);
            if (answer == Q99_NEXT) {
                q99_step++;
            } else if (answer == Q99_END) {
                q99_step = c->step_count;
            }
        }
    }
    q99_in_tick = 0;
}

/* The 1994 headers' TIMERPROC answers an int; nothing reads it. */
static int CALLBACK q99_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q99_tick();
    return 0;
}

/* ---- one call of GetOpenFileNameA -------------------------------------------------------------- */

static const char *q99_filter_of(int filter)
{
    switch (filter) {
    case Q99_FILTER_TEXT:
        return q99_filter_text;
    case Q99_FILTER_ONE:
        return q99_filter_one;
    case Q99_FILTER_ALL:
        return q99_filter_all;
    default:
        return NULL;
    }
}

static DWORD q99_extended(void)
{
    return q99_extended_fn != NULL ? q99_extended_fn() : 0xFFFFFFFFUL;
}

static void q99_set_error_mode(int fail_critical, UINT *before)
{
    if (q99_error_mode_fn == NULL) {
        return;
    }
    if (fail_critical) {
        *before = q99_error_mode_fn(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    } else {
        q99_error_mode_fn(*before);
    }
}

static void q99_case_line(const Q99Case *c)
{
    char current[MAX_PATH];

    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    probe_start("case");
    probe_str("c", c->label);
    probe_hex("fl", q99_ofn.Flags);
    q99_path("cd", "cdk", current);
    probe_end();
    if (c->initial != NULL || c->typed != NULL) {
        probe_start("case2");
        probe_str("c", c->label);
        if (c->initial != NULL) {
            q99_path("ini", "inik", c->initial);
        }
        if (c->typed != NULL) {
            probe_short_text("typ", c->typed);
        }
        probe_end();
    }
}

/* What the call left in its buffers. */
static void q99_after_lines(const Q99Case *c)
{
    char bytes[24];
    DWORD index;
    DWORD length;
    int spilled = 0;

    probe_start("file");
    probe_str("c", c->label);
    q99_path("f", "fk", q99_file);
    q99_hex_text("x", q99_file);
    probe_end();
    if ((c->options & Q99_O_MULTI) != 0) {
        q99_chunks("filem", c->label, 0, q99_file);
        length = q99_length(q99_file);
        if (length + 1 < sizeof(q99_file) && q99_file[length + 1] != '\0') {
            q99_chunks("filem", c->label, 1, q99_file + length + 1);
        }
    }
    if ((c->options & Q99_O_SMALL) != 0) {
        for (index = 16; index < 64; index++) {
            if ((BYTE) q99_file[index] != 0xEE) {
                spilled = 1;
            }
        }
        q99_hex_bytes(bytes, (const BYTE *) q99_file, 8);
        probe_start("fileb");
        probe_str("c", c->label);
        probe_str("a", bytes);
        q99_hex_bytes(bytes, (const BYTE *) q99_file + 8, 8);
        probe_str("b", bytes);
        probe_u32("spill", (DWORD) spilled);
        probe_end();
    }
    if ((c->options & Q99_O_CUSTOM) != 0) {
        length = q99_length(q99_custom);
        probe_start("cust");
        probe_str("c", c->label);
        probe_short_text("d", q99_custom);
        probe_short_text("p", length + 1 < sizeof(q99_custom) ? q99_custom + length + 1 : "");
        probe_u32("fi", q99_ofn.nFilterIndex);
        probe_end();
    }
    if (q99_fileok_seen) {
        probe_start("fok");
        probe_str("c", c->label);
        q99_path("f", "fk", q99_fileok_text);
        q99_hex_text("x", q99_fileok_text);
        probe_end();
    }
}

static void q99_cdx(const char *label)
{
    char current[MAX_PATH];
    char c_full[MAX_PATH];
    char d_full[MAX_PATH];

    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    q99_full_of('C', c_full);
    d_full[0] = '\0';
    if (q99_letter_d != 0) {
        q99_full_of(q99_letter_d, d_full);
    }
    probe_start("cdx");
    probe_str("c", label);
    q99_path("cd", "cdk", current);
    probe_end();
    probe_start("cdx2");
    probe_str("c", label);
    q99_path("pc", "pck", c_full);
    probe_short_text("pd", q99_letter_d != 0 ? d_full : "-");
    probe_end();
}

/* A template-handle case's handle, made from Q99XPATH as the case's kind says. */
static HGLOBAL q99_template_handle(DWORD kind, DWORD *size)
{
    HRSRC found = FindResourceA(q99_instance, Q99_PATH_DIALOG, RT_DIALOG);
    HGLOBAL loaded = found != NULL ? LoadResource(q99_instance, found) : NULL;
    const BYTE *bytes = loaded != NULL ? (const BYTE *) LockResource(loaded) : NULL;
    HGLOBAL handle = NULL;
    BYTE *target;
    DWORD index;

    *size = found != NULL ? SizeofResource(q99_instance, found) : 0;
    if (bytes == NULL || *size == 0 || *size > sizeof(q99_template_copy)) {
        return NULL;
    }
    switch (kind) {
    case Q99_HANDLE_MOVEABLE:
    case Q99_HANDLE_FIXED:
        handle = GlobalAlloc((kind == Q99_HANDLE_MOVEABLE ? GMEM_MOVEABLE : GMEM_FIXED) |
                                 GMEM_ZEROINIT,
                             *size);
        target = handle != NULL ? (BYTE *) GlobalLock(handle) : NULL;
        if (target == NULL) {
            return handle;
        }
        for (index = 0; index < *size; index++) {
            target[index] = bytes[index];
        }
        GlobalUnlock(handle);
        return handle;
    case Q99_HANDLE_RESOURCE:
        return loaded;
    default:
        target = (BYTE *) q99_template_copy;
        for (index = 0; index < *size; index++) {
            target[index] = bytes[index];
        }
        return (HGLOBAL) q99_template_copy;
    }
}

static void q99_reset(const Q99Case *c)
{
    q99_case = c;
    q99_open = NULL;
    q99_step = 0;
    q99_ticks = 0;
    q99_after = 0;
    q99_box_wait = 0;
    q99_boxes = 0;
    q99_forced = 0;
    q99_in_tick = 0;
    q99_hook_count = 0;
    q99_fileok_seen = 0;
    q99_fileok_text[0] = '\0';
    probe_forget_windows(1);
}

static void q99_fill_ofn(const Q99Case *c)
{
    DWORD index;

    probe_zero(&q99_ofn, sizeof(q99_ofn));
    probe_zero(q99_file, sizeof(q99_file));
    q99_ofn.lStructSize = sizeof(q99_ofn);
    q99_ofn.hwndOwner = q99_main;
    q99_ofn.hInstance = q99_instance;
    q99_ofn.lpstrFilter = q99_filter_of(c->filter);
    q99_ofn.nFilterIndex = c->filter_index;
    q99_ofn.lpstrFile = q99_file;
    q99_ofn.nMaxFile = sizeof(q99_file);
    q99_ofn.lpstrInitialDir = c->initial;
    q99_ofn.lpstrTitle = Q99_TITLE;
    q99_ofn.Flags = c->flags;
    q99_ofn.lpstrDefExt = c->def_ext;
    q99_ofn.lCustData = 0x99;
    if ((c->options & Q99_O_HOOK) != 0) {
        q99_ofn.Flags |= OFN_ENABLEHOOK;
        q99_ofn.lpfnHook = q99_hook;
    }
    if ((c->options & Q99_O_SMALL) != 0) {
        /* Past nMaxFile the buffer holds a pattern that shows what was written over. */
        for (index = 1; index < 64; index++) {
            q99_file[index] = (char) 0xEE;
        }
        q99_ofn.nMaxFile = 4;
    }
    if ((c->options & Q99_O_CUSTOM) != 0) {
        probe_zero(q99_custom, sizeof(q99_custom));
        for (index = 0; index < sizeof(q99_custom_start); index++) {
            q99_custom[index] = q99_custom_start[index];
        }
        q99_ofn.lpstrCustomFilter = q99_custom;
        q99_ofn.nMaxCustFilter = sizeof(q99_custom);
    }
    if (Q99_HANDLE_OF(c->options) != 0) {
        q99_ofn.Flags |= OFN_ENABLETEMPLATEHANDLE;
        q99_ofn.hInstance = (HINSTANCE) q99_handle;
    }
}

static void q99_run(const Q99Case *c)
{
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD start;
    DWORD watched;
    LONG posts;
    UINT mode = 0;
    HWND left;

    if (q99_late(c->label)) {
        return;
    }
    if (q99_open_fn == NULL) {
        q99_absent("GetOpenFileNameA");
        return;
    }
    q99_reset(c);
    if (c->cd != NULL) {
        SetCurrentDirectoryA(c->cd);
    }
    q99_fill_ofn(c);
    q99_case_line(c);
    /* Every box starts from this program's window in front, whatever the last case (or child) left. */
    SetForegroundWindow(q99_main);
    q99_pump(50);
    if ((c->options & Q99_O_FAILCRIT) != 0) {
        q99_set_error_mode(1, &mode);
    }
    /* A box the TIMERPROC cannot reach (its loop not dispatching it) is still read and answered. */
    q99_reader_arm();
    watched = probe_in_watch_fired();
    if ((c->options & Q99_O_WATCH) != 0) {
        probe_in_watch(Q99_WATCH_MS);
    }
    posts = q99_guard_posts;
    q99_guard_until = GetTickCount() + Q99_CASE_MS;
    SetTimer(q99_main, Q99_TIMER, Q99_TICK_MS, (TIMERPROC) q99_tick_proc);
    start = GetTickCount();
    SetLastError(Q99_SENTINEL);
    answer = q99_open_fn(&q99_ofn);
    error = GetLastError();
    extended = q99_extended();
    start = GetTickCount() - start;
    KillTimer(q99_main, Q99_TIMER);
    q99_guard_until = 0;
    probe_in_watch_off();
    q99_reader_disarm();
    if ((c->options & Q99_O_FAILCRIT) != 0) {
        q99_set_error_mode(0, &mode);
    }
    probe_start("ret");
    probe_str("c", c->label);
    probe_u32("r", (DWORD) answer);
    q99_error_field("err", error);
    probe_hex("cx", extended);
    probe_hex("fl", q99_ofn.Flags);
    probe_u32("off", q99_ofn.nFileOffset);
    probe_u32("fx", q99_ofn.nFileExtension);
    probe_u32("fi", q99_ofn.nFilterIndex);
    probe_end();
    probe_start("ret2");
    probe_str("c", c->label);
    probe_u32("st", q99_step);
    probe_u32("of", c->step_count);
    probe_u32("bx", q99_boxes);
    probe_u32("fc", q99_forced);
    probe_u32("gd", (DWORD) (q99_guard_posts - posts));
    probe_u32("wf", probe_in_watch_fired() - watched);
    probe_end();
    q99_after_lines(c);
    q99_cdx(c->label);
    q99_gbox_lines(c->label);
    q99_hook_lines(c->label);
    /* Times and tick counts vary from run to run: they are on this line alone. */
    probe_start("time");
    probe_str("c", c->label);
    probe_u32("ms", start);
    probe_u32("tk", q99_ticks);
    probe_end();
    left = q99_seek(NULL, 0);
    if (left == NULL) {
        left = q99_seek(NULL, 1);
    }
    if (left != NULL) {
        probe_start("left");
        probe_str("c", c->label);
        probe_end();
        PostMessageA(left, WM_COMMAND, IDCANCEL, 0);
        q99_pump(300);
    }
    if (answer) {
        q99_recent_check(c->label);
    }
    q99_case = NULL;
    SetCurrentDirectoryA(Q99_WORK);
}

/* ---- the cases ------------------------------------------------------------------------------- */

#define Q99_BASE OFN_HIDEREADONLY

static const Q99Step q99_s_init[] = {
    {Q99_WAIT, NULL, NULL},          {Q99_READ, NULL, NULL},
    {Q99_INK, NULL, NULL},           {Q99_SHOT, "Q99A1", NULL},
    {Q99_PICK, "A.TXT", NULL},       {Q99_EDIT, NULL, NULL},
    {Q99_PICK, "Long File Name.txt", NULL}, {Q99_EDIT, NULL, NULL},
    {Q99_PICK, Q99_NAME_ETE, NULL},  {Q99_EDIT, NULL, NULL},
    {Q99_PICK, Q99_NAME_CAFE, NULL}, {Q99_EDIT, NULL, NULL},
    {Q99_PICK, "mixed.Txt", NULL},   {Q99_EDIT, NULL, NULL},
    {Q99_OK, NULL, NULL},
};

/* Into MixedCase and UPPER the box's own way, by lst2, and back up by the path's own item. */
static const Q99Step q99_s_nav[] = {
    {Q99_WAIT, NULL, NULL},          {Q99_FOLDER, "MixedCase", NULL}, {Q99_READ, NULL, NULL},
    {Q99_FOLDER, "q99o", NULL},      {Q99_FOLDER, "UPPER", NULL},     {Q99_READ, NULL, NULL},
    {Q99_CANCEL, NULL, NULL},
};

static const Q99Step q99_s_look[] = {
    {Q99_WAIT, NULL, NULL},
    {Q99_READ, NULL, NULL},
    {Q99_CANCEL, NULL, NULL},
};

/* A name typed, OK as a click gives it, the box it may raise, and the focus after. */
static const Q99Step q99_s_typed[] = {
    {Q99_WAIT, NULL, NULL},  {Q99_TYPE, NULL, NULL},  {Q99_OKFOCUS, NULL, NULL},
    {Q99_BOX, NULL, NULL},   {Q99_FOCUS, NULL, NULL}, {Q99_CANCEL, NULL, NULL},
};

static const Q99Case q99_old1_cases[] = {
    {"init", Q99_BASE, Q99_FILTER_TEXT, 2, NULL, Q99_WORK, NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_init)},
    {"nav", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_nav)},
    {"sp1", Q99_BASE, Q99_FILTER_TEXT, 1, Q99_WORK "\\MixedCase", Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK, Q99_STEPS(q99_s_look)},
    {"sp2", Q99_BASE, Q99_FILTER_TEXT, 1, "c:\\w95t\\tmp\\q99o\\mixedcase", Q99_WORK, NULL, NULL,
     NULL, Q99_O_HOOK, Q99_STEPS(q99_s_look)},
    {"sp3", Q99_BASE, Q99_FILTER_TEXT, 1, q99_alias_dir, Q99_WORK, NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_look)},
    {"sp4", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK "\\Upper", NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_look)},
    {"sp5", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, "c:\\w95t\\tmp\\q99o\\mixedcase", NULL, NULL,
     NULL, Q99_O_HOOK, Q99_STEPS(q99_s_look)},
    {"fme", Q99_BASE | OFN_FILEMUSTEXIST, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "NOSUCH.TXT",
     "Q99A2", NULL, Q99_O_HOOK, Q99_STEPS(q99_s_typed)},
    {"pme", Q99_BASE | OFN_PATHMUSTEXIST, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "NODIR\\X.TXT",
     "Q99A3", NULL, Q99_O_HOOK, Q99_STEPS(q99_s_typed)},
    {"bad", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "A<B.TXT", "Q99A4", NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_typed)},
    {"small", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "A.TXT", NULL, NULL,
     Q99_O_HOOK | Q99_O_SMALL, Q99_STEPS(q99_s_typed)},
};

static const Q99Step q99_s_drive[] = {
    {Q99_WAIT, NULL, NULL},     {Q99_DRIVES, NULL, NULL},  {Q99_READ, NULL, NULL},
    {Q99_FOLDER, "UPPER", NULL}, {Q99_READ, NULL, NULL},   {Q99_DRIVE, "d", NULL},
    {Q99_READ, NULL, NULL},     {Q99_SHOT, "Q99B1", NULL}, {Q99_DRIVE, "c", NULL},
    {Q99_READ, NULL, NULL},     {Q99_CANCEL, NULL, NULL},
};

static const Q99Step q99_s_drive_ok[] = {
    {Q99_WAIT, NULL, NULL}, {Q99_DRIVE, "d", NULL}, {Q99_READ, NULL, NULL},
    {Q99_TYPE, "D.TXT", NULL}, {Q99_OK, NULL, NULL},
};

static const Q99Step q99_s_nofilter[] = {
    {Q99_WAIT, NULL, NULL},
    {Q99_TYPES, NULL, NULL},
    {Q99_READ, NULL, NULL},
    {Q99_CANCEL, NULL, NULL},
};

static const Q99Step q99_s_custom[] = {
    {Q99_WAIT, NULL, NULL},     {Q99_TYPES, NULL, NULL}, {Q99_READ, NULL, NULL},
    {Q99_TYPE, "*.TXT", NULL},  {Q99_OK, NULL, NULL},    {Q99_TYPES, NULL, NULL},
    {Q99_READ, NULL, NULL},     {Q99_TYPE, "A.TXT", NULL}, {Q99_OK, NULL, NULL},
};

static const Q99Step q99_s_multi[] = {
    {Q99_WAIT, NULL, NULL},  {Q99_CTRLS, NULL, NULL},
    {Q99_READ, NULL, NULL},  {Q99_MPICK, "A.TXT", "Long File Name.txt"},
    {Q99_EDIT, NULL, NULL},  {Q99_SHOT, "Q99B2", NULL},
    {Q99_OK, NULL, NULL},
};

static const Q99Case q99_old2_cases[] = {
    {"drv", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_drive)},
    {"drv2", Q99_BASE | OFN_NOCHANGEDIR, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK, Q99_STEPS(q99_s_drive_ok)},
    {"def1", Q99_BASE | OFN_FILEMUSTEXIST, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "with", NULL, "txt",
     Q99_O_HOOK, Q99_STEPS(q99_s_typed)},
    {"def2", Q99_BASE | OFN_FILEMUSTEXIST, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "noext", NULL,
     "txt", Q99_O_HOOK, Q99_STEPS(q99_s_typed)},
    {"def3", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "fresh", NULL, "txt", Q99_O_HOOK,
     Q99_STEPS(q99_s_typed)},
    {"def4", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, "with.", NULL, "txt", Q99_O_HOOK,
     Q99_STEPS(q99_s_typed)},
    {"nofilt", Q99_BASE, Q99_FILTER_NONE, 0, NULL, Q99_WORK, NULL, NULL, NULL, Q99_O_HOOK,
     Q99_STEPS(q99_s_nofilter)},
    {"cust", Q99_BASE, Q99_FILTER_ONE, 0, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK | Q99_O_CUSTOM, Q99_STEPS(q99_s_custom)},
    {"multi", OFN_ALLOWMULTISELECT, Q99_FILTER_ALL, 1, NULL, Q99_WORK, NULL, NULL, NULL, Q99_O_MULTI,
     Q99_STEPS(q99_s_multi)},
};

static const Q99Step q99_s_cdrom[] = {
    {Q99_WAIT, NULL, NULL}, {Q99_DRIVES, NULL, NULL}, {Q99_DRIVE, "e", NULL},
    {Q99_BOX, NULL, NULL},  {Q99_READ, NULL, NULL},   {Q99_FOCUS, NULL, NULL},
    {Q99_CANCEL, NULL, NULL},
};

static const Q99Case q99_cdrom_cases[] = {
    {"e2", Q99_BASE, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, "Q99C2", NULL,
     Q99_O_HOOK | Q99_O_FAILCRIT | Q99_O_WATCH, Q99_STEPS(q99_s_cdrom)},
};

static const Q99Step q99_s_template[] = {
    {Q99_WAIT, NULL, NULL},
    {Q99_CTRLS, NULL, NULL},
    {Q99_READ, NULL, NULL},
    {Q99_CANCEL, NULL, NULL},
};

static const Q99Case q99_template_cases[] = {
    {"th1", Q99_BASE | OFN_NOCHANGEDIR, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK | Q99_O_HANDLE(Q99_HANDLE_MOVEABLE), Q99_STEPS(q99_s_template)},
    {"th2", Q99_BASE | OFN_NOCHANGEDIR, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK | Q99_O_HANDLE(Q99_HANDLE_FIXED), Q99_STEPS(q99_s_template)},
    {"th3", Q99_BASE | OFN_NOCHANGEDIR, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK | Q99_O_HANDLE(Q99_HANDLE_RESOURCE), Q99_STEPS(q99_s_template)},
    {"th4", Q99_BASE | OFN_NOCHANGEDIR, Q99_FILTER_TEXT, 1, NULL, Q99_WORK, NULL, NULL, NULL,
     Q99_O_HOOK | Q99_O_HANDLE(Q99_HANDLE_COPY), Q99_STEPS(q99_s_template)},
};

/* ---- DlgDirListA and LB_DIR ------------------------------------------------------------------ */

static const Q99DirCase q99_dir_cases[] = {
    {"exonly", "*.*", DDL_EXCLUSIVE, Q99_DIR_CALL, 0},
    {"exarch", "*.*", DDL_EXCLUSIVE | DDL_ARCHIVE, Q99_DIR_CALL, 0},
    {"mexonly", "*.*", DDL_EXCLUSIVE, Q99_DIR_MESSAGE, 0},
    {"post", "*.*", DDL_POSTMSGS | DDL_DIRECTORY, Q99_DIR_POSTED, 0},
    {"nodrv", Q99_WORK "\\NONE\\*.*", DDL_DRIVES, Q99_DIR_CALL, 0},
    {"nodrvx", Q99_WORK "\\NONE\\*.*", DDL_DRIVES | DDL_EXCLUSIVE, Q99_DIR_CALL, 0},
    {"nodird", Q99_WORK "\\NONE\\*.*", DDL_DRIVES | DDL_DIRECTORY, Q99_DIR_CALL, 0},
    {"mnodrv", Q99_WORK "\\NONE\\*.*", DDL_DRIVES, Q99_DIR_MESSAGE, 0},
    {"un1", "%:", DDL_DIRECTORY, Q99_DIR_CALL, 0},
    {"un2", "%:\\", DDL_DIRECTORY, Q99_DIR_CALL, 0},
    {"un3", "%:*.*", DDL_DIRECTORY, Q99_DIR_CALL, 0},
    {"un4", "%:\\*.*", DDL_DIRECTORY, Q99_DIR_CALL, 0},
};

static const Q99DirCase q99_cd_dir_cases[] = {
    {"ed1", "%:", DDL_DIRECTORY, Q99_DIR_CALL, 1},
    {"ed2", "%:\\", DDL_DIRECTORY, Q99_DIR_CALL, 1},
    {"ed3", "%:\\*.*", DDL_DIRECTORY, Q99_DIR_CALL, 1},
};

static BOOL CALLBACK q99_dir_procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

static void q99_dir_reset(void)
{
    SetCurrentDirectoryA(Q99_WORK);
    SendMessageA(GetDlgItem(q99_dir_dialog, Q99_DIR_LIST), LB_RESETCONTENT, 0, 0);
    SendMessageA(GetDlgItem(q99_dir_dialog, Q99_DIR_PLAIN), LB_RESETCONTENT, 0, 0);
    SendMessageA(GetDlgItem(q99_dir_dialog, Q99_DIR_COMBO), CB_RESETCONTENT, 0, 0);
    SetDlgItemTextA(q99_dir_dialog, Q99_DIR_STATIC, "x");
}

static void q99_dir_items(const char *label)
{
    HWND list = GetDlgItem(q99_dir_dialog, Q99_DIR_LIST);
    LRESULT count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    LRESULT index;

    probe_start("item");
    probe_str("c", label);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count && index < Q99_ITEMS; index++) {
        q99_text[0] = '\0';
        if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0) < (LRESULT) sizeof(q99_text)) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) q99_text);
        }
        probe_start("item");
        probe_str("c", label);
        probe_s32("i", index);
        probe_short_text("t", q99_text);
        probe_end();
    }
}

static void q99_dir_after(const char *label)
{
    char current[MAX_PATH];

    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    q99_text[0] = '\0';
    GetDlgItemTextA(q99_dir_dialog, Q99_DIR_STATIC, q99_text, sizeof(q99_text));
    probe_start("dirs");
    probe_str("c", label);
    q99_path("st", "stk", q99_text);
    q99_path("cd", "cdk", current);
    probe_end();
}

/*
 * DDL_POSTMSGS (dir_list.c:272): every message waiting for this thread right
 * after the call, taken one at a time: whose it is, its arguments (a pointer
 * read as text where it can be), what dispatching it answered and how many
 * items the list then held.
 */
static void q99_dir_posted(const char *label)
{
    HWND list = GetDlgItem(q99_dir_dialog, Q99_DIR_LIST);
    MSG message;
    DWORD taken = 0;
    LRESULT result;
    LRESULT count;
    const char *kind;

    count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    probe_start("pm");
    probe_str("c", label);
    probe_s32("n0", count);
    probe_end();
    while (taken < 12 && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        q99_text[0] = '\0';
        kind = "null";
        if (message.lParam != 0) {
            kind = "bad";
            if (!IsBadStringPtrA((LPCSTR) message.lParam, 64)) {
                kind = "text";
                q99_copy(q99_text, (const char *) message.lParam, 25);
            }
        }
        result = DispatchMessageA(&message);
        count = SendMessageA(list, LB_GETCOUNT, 0, 0);
        probe_start("pm");
        probe_str("c", label);
        probe_u32("k", taken);
        probe_window("w", message.hwnd);
        probe_hex("m", message.message);
        probe_hex("wp", (DWORD) message.wParam);
        probe_str("lpk", kind);
        probe_end();
        probe_start("pmt");
        probe_str("c", label);
        probe_u32("k", taken);
        probe_short_text("t", q99_text);
        probe_s32("res", result);
        probe_s32("n", count);
        probe_end();
        taken++;
    }
    q99_pump(200);
}

static void q99_dir_spec(char *spec, const char *pattern, char letter)
{
    DWORD index;

    for (index = 0; pattern[index] != '\0' && index + 1 < MAX_PATH; index++) {
        spec[index] = pattern[index] == '%' ? letter : pattern[index];
    }
    spec[index] = '\0';
}

static void q99_dir_case(const Q99DirCase *item, char letter, int timed)
{
    HWND list = GetDlgItem(q99_dir_dialog, Q99_DIR_LIST);
    char spec[MAX_PATH];
    LRESULT answer;
    DWORD error;
    DWORD start;
    UINT mode = 0;

    if (q99_late(item->label)) {
        return;
    }
    q99_dir_spec(spec, item->spec, letter);
    q99_dir_reset();
    if (item->fail_critical) {
        q99_set_error_mode(1, &mode);
    }
    start = GetTickCount();
    SetLastError(Q99_SENTINEL);
    if (item->kind == Q99_DIR_MESSAGE) {
        answer = SendMessageA(list, LB_DIR, item->flags, (LPARAM) spec);
    } else {
        answer = q99_dir_fn(q99_dir_dialog, spec, Q99_DIR_LIST, Q99_DIR_STATIC, item->flags);
    }
    error = GetLastError();
    start = GetTickCount() - start;
    if (item->fail_critical) {
        q99_set_error_mode(0, &mode);
    }
    probe_start(item->kind == Q99_DIR_MESSAGE ? "dirm" : "dir");
    probe_str("c", item->label);
    probe_s32("r", answer);
    q99_error_field("err", error);
    q99_path("spec", "sk", spec);
    probe_hex("fl", item->flags);
    probe_end();
    if (item->kind == Q99_DIR_POSTED) {
        q99_dir_posted(item->label);
    }
    q99_dir_after(item->label);
    q99_dir_items(item->label);
    /* A box that held the call up shows as its time; elsewhere times are only noise. */
    if (timed) {
        probe_start("tm");
        probe_str("c", item->label);
        probe_u32("ms", start);
        probe_end();
    }
}

/*
 * What KERNEL32 itself says of a drive letter before DlgDirListA is given it
 * (disk.c:814), with critical errors failing: the empty CD-ROM drive is asked
 * here for its answers, not for its box.
 */
static void q99_drive_says(const char *label, char letter)
{
    char root[4];
    char full[MAX_PATH];
    BOOL changed;
    DWORD error;
    UINT mode = 0;

    root[0] = letter;
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
    q99_set_error_mode(1, &mode);
    SetLastError(Q99_SENTINEL);
    changed = SetCurrentDirectoryA(root);
    error = GetLastError();
    q99_full_of(letter, full);
    SetCurrentDirectoryA(Q99_WORK);
    q99_set_error_mode(0, &mode);
    probe_start("drvu");
    probe_str("c", label);
    probe_u32("ty", q99_drive_type(letter));
    probe_u32("cd", changed != 0);
    q99_error_field("err", error);
    probe_short_text("fp", full);
    probe_end();
}

static int q99_dir_open(void)
{
    if (q99_dir_fn == NULL) {
        q99_absent("DlgDirListA");
        return 0;
    }
    q99_dir_dialog = CreateDialogParamA(q99_instance, Q99_DIR_DIALOG, q99_main,
                                        (DLGPROC) q99_dir_procedure, 0);
    probe_check(q99_dir_dialog != NULL, "dir dialog");
    if (q99_dir_dialog == NULL) {
        return 0;
    }
    probe_name_window(q99_dir_dialog, "dirs");
    probe_name_window(GetDlgItem(q99_dir_dialog, Q99_DIR_LIST), "dlist");
    probe_name_window(GetDlgItem(q99_dir_dialog, Q99_DIR_STATIC), "dstat");
    return 1;
}

static void q99_dir_close(void)
{
    if (q99_dir_dialog != NULL) {
        DestroyWindow(q99_dir_dialog);
        q99_dir_dialog = NULL;
    }
    probe_forget_windows(1);
    SetCurrentDirectoryA(Q99_WORK);
}

/* ---- the children: OFN_ENABLETEMPLATEHANDLE ---------------------------------------------------- */

static DWORD WINAPI q99_kid_limit(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q99_KID_LIMIT_MS);
    ExitProcess(Q99_KID_CODE | Q99_KID_LATE);
    return 0;
}

static const char *q99_same_kind(const void *pointer, const void *handle)
{
    return pointer == NULL ? "null" : pointer == handle ? "same" : "other";
}

/*
 * One template-handle case. GlobalLock, GlobalSize and GlobalFlags are asked
 * of the handle only after the call, so that a call that does not survive
 * them still leaves its answer.
 */
static void q99_kid_main(DWORD kind)
{
    const Q99Case *c;
    HANDLE limit;
    DWORD id;
    DWORD size = 0;
    void *locked;

    probe_begin(Q99_OLD3_ID);
    q99_started = GetTickCount();
    limit = CreateThread(NULL, 0, q99_kid_limit, NULL, 0, &id);
    if (limit != NULL) {
        CloseHandle(limit);
    }
    if (kind < 1 || kind > 4) {
        ExitProcess(Q99_KID_CODE | 0xFF);
    }
    c = &q99_template_cases[kind - 1];
    q99_guard_start();
    q99_make_main();
    SetCurrentDirectoryA(Q99_WORK);
    q99_handle = q99_template_handle(kind, &size);
    probe_start("kgo");
    probe_str("c", c->label);
    probe_u32("v", kind);
    probe_u32("sz", size);
    probe_u32("h", q99_handle != NULL);
    probe_end();
    if (q99_handle != NULL) {
        q99_run(c);
        locked = GlobalLock(q99_handle);
        probe_start("kgl");
        probe_str("c", c->label);
        probe_str("lock", q99_same_kind(locked, q99_handle));
        probe_u32("gs", GlobalSize(q99_handle));
        probe_hex("gf", GlobalFlags(q99_handle));
        probe_end();
        if (locked != NULL) {
            GlobalUnlock(q99_handle);
        }
        if (kind == Q99_HANDLE_MOVEABLE || kind == Q99_HANDLE_FIXED) {
            GlobalFree(q99_handle);
        }
    }
    q99_guard_quit = 1;
    ExitProcess(Q99_KID_CODE | kind);
}

/* A child of its own for each kind of handle; it is waited for while this thread pumps. */
static void q99_kid_spawn(DWORD kind)
{
    char arguments[32];
    PROCESS_INFORMATION process;
    DWORD start;
    DWORD length;
    DWORD code = 0;
    int stopped = 0;

    if (q99_late(q99_template_cases[kind - 1].label)) {
        return;
    }
    q99_copy(arguments, Q99_OLD3_WORD " " Q99_KID_WORD " ", sizeof(arguments));
    length = q99_length(arguments);
    arguments[length] = (char) ('0' + kind);
    arguments[length + 1] = '\0';
    probe_start("kid");
    probe_str("c", q99_template_cases[kind - 1].label);
    probe_u32("v", kind);
    probe_end();
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("kidend");
        probe_str("c", q99_template_cases[kind - 1].label);
        probe_u32("spawn", 0);
        probe_u32("err", GetLastError());
        probe_end();
        return;
    }
    start = GetTickCount();
    while (WaitForSingleObject(process.hProcess, 100) == WAIT_TIMEOUT) {
        q99_pump(10);
        if (GetTickCount() - start >= Q99_KID_WAIT_MS) {
            TerminateProcess(process.hProcess, Q99_KID_CODE | Q99_KID_STOPPED);
            WaitForSingleObject(process.hProcess, 3000);
            stopped = 1;
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kidend");
    probe_str("c", q99_template_cases[kind - 1].label);
    probe_u32("stopped", (DWORD) stopped);
    probe_hex("code", code);
    probe_end();
}

/* ---- the entries ----------------------------------------------------------------------------- */

static void q99_run_all(const Q99Case *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q99_run(&cases[index]);
    }
}

/* Q99OPEN2: the folder shown, the lists, a file chosen, the refusals, nMaxFile 4. */
static void q99_old1(void)
{
    q99_run_all(q99_old1_cases, sizeof(q99_old1_cases) / sizeof(q99_old1_cases[0]));
}

/* Q99OPEN3: DlgDirListA first (its names are dropped before the boxes), then the drives and the rest. */
static void q99_old2(void)
{
    DWORD index;

    if (q99_dir_open()) {
        for (index = 0; index < sizeof(q99_dir_cases) / sizeof(q99_dir_cases[0]); index++) {
            const Q99DirCase *item = &q99_dir_cases[index];

            if (item->spec[0] == '%' && q99_letter_u == 0) {
                q99_skip(item->label, "noletter");
                continue;
            }
            if (lstrcmpA(item->label, "un1") == 0) {
                q99_drive_says("un", q99_letter_u);
            }
            q99_dir_case(item, q99_letter_u, 0);
        }
        q99_dir_close();
    }
    if (q99_letter_d != 0) {
        /* The second disk's own current folder, which choosing it in cmb2 may go to. */
        SetCurrentDirectoryA(q99_d_sub);
        SetCurrentDirectoryA(Q99_WORK);
        q99_run(&q99_old2_cases[0]);
        SetCurrentDirectoryA(q99_d_sub);
        SetCurrentDirectoryA(Q99_WORK);
        q99_run(&q99_old2_cases[1]);
    } else {
        q99_skip("drv", "nodisk");
        q99_skip("drv2", "nodisk");
    }
    q99_run_all(q99_old2_cases + 2, sizeof(q99_old2_cases) / sizeof(q99_old2_cases[0]) - 2);
}

/* Q99OPEN4: the template handles in children, then the empty CD-ROM drive. */
static void q99_old3(void)
{
    DWORD index;
    DWORD posts;

    for (index = 1; index <= 4; index++) {
        q99_kid_spawn(index);
    }
    if (q99_letter_e == 0) {
        q99_skip("e2", "nocd");
        return;
    }
    q99_run_all(q99_cdrom_cases, sizeof(q99_cdrom_cases) / sizeof(q99_cdrom_cases[0]));
    if (!q99_dir_open()) {
        return;
    }
    q99_reader_arm();
    probe_in_watch(Q99_WATCH_MS);
    q99_drive_says("ed", q99_letter_e);
    probe_in_watch_off();
    q99_reader_disarm();
    q99_gbox_lines("ed");
    for (index = 0; index < sizeof(q99_cd_dir_cases) / sizeof(q99_cd_dir_cases[0]); index++) {
        const Q99DirCase *item = &q99_cd_dir_cases[index];
        DWORD watched = probe_in_watch_fired();

        q99_reader_arm();
        posts = (DWORD) q99_guard_posts;
        q99_guard_until = GetTickCount() + Q99_CASE_MS;
        probe_in_watch(Q99_WATCH_MS);
        q99_dir_case(item, q99_letter_e, 1);
        probe_in_watch_off();
        q99_guard_until = 0;
        q99_reader_disarm();
        q99_gbox_lines(item->label);
        probe_start("ret2");
        probe_str("c", item->label);
        probe_u32("gd", (DWORD) q99_guard_posts - posts);
        probe_u32("wf", probe_in_watch_fired() - watched);
        probe_end();
    }
    q99_dir_close();
}

static void q99_restore(int fixture_gone, int disk_gone)
{
    char current[MAX_PATH];
    int same;

    if (q99_letter_d != 0 && q99_d_start[0] != '\0') {
        SetCurrentDirectoryA(q99_d_start);
    }
    SetCurrentDirectoryA(q99_start_dir);
    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    same = lstrcmpiA(current, q99_start_dir) == 0;
    q99_recent_check("end");
    q99_docs_restore();
    probe_start("restore");
    probe_u32("fix", (DWORD) fixture_gone);
    probe_u32("dfix", (DWORD) disk_gone);
    probe_u32("rec", q99_recent_deleted);
    probe_u32("recf", q99_recent_failed);
    probe_u32("docs", q99_docs_put);
    probe_u32("cd", (DWORD) same);
    probe_u32("restored", (DWORD) (fixture_gone && disk_gone && same && q99_recent_failed == 0));
    probe_end();
}

void w95t_entry(void)
{
    void (*run)(void) = q99_old1;
    DWORD length;
    int fixture_gone;
    int disk_gone;

    probe_no_fault_box();
    q99_instance = GetModuleHandleA(NULL);
    q99_open_fn = (Q99GetOpenFileName) q99_proc("COMDLG32.DLL", "GetOpenFileNameA");
    q99_extended_fn = (Q99CommDlgExtendedError) q99_proc("COMDLG32.DLL", "CommDlgExtendedError");
    q99_dir_fn = (Q99DlgDirList) q99_proc("USER32.DLL", "DlgDirListA");
    q99_error_mode_fn = (Q99SetErrorMode) q99_proc("KERNEL32.DLL", "SetErrorMode");
    q99_msg_lbsel = RegisterWindowMessageA(LBSELCHSTRINGA);
    q99_msg_share = RegisterWindowMessageA(SHAREVISTRINGA);
    q99_msg_fileok = RegisterWindowMessageA(FILEOKSTRINGA);
    q99_msg_help = RegisterWindowMessageA(HELPMSGSTRINGA);
    if (probe_has_argument(Q99_KID_WORD)) {
        q99_kid_main(probe_argument_hex(Q99_KID_WORD));
    }
    if (probe_has_argument(Q99_OLD3_WORD)) {
        run = q99_old3;
        q99_id = Q99_OLD3_ID;
    } else if (probe_has_argument(Q99_OLD2_WORD)) {
        run = q99_old2;
        q99_id = Q99_OLD2_ID;
    }
    probe_begin(q99_id);
    probe_in_init(q99_id);
    probe_env("start");
    q99_started = GetTickCount();
    length = GetCurrentDirectoryA(sizeof(q99_start_dir), q99_start_dir);
    if (length == 0 || length >= sizeof(q99_start_dir)) {
        q99_copy(q99_start_dir, Q99_TMP, sizeof(q99_start_dir));
    }
    q99_guard_start();
    q99_make_main();
    q99_find_drives();
    q99_recent_snapshot();
    q99_docs_snapshot();
    q99_fixture_make();
    q99_tree(run != q99_old3);
    if (run == q99_old2) {
        q99_d_fixture(1);
    }
    SetCurrentDirectoryA(Q99_WORK);
    run();
    fixture_gone = q99_fixture_gone();
    disk_gone = run == q99_old2 ? q99_d_fixture(0) : 1;
    q99_restore(fixture_gone, disk_gone);
    q99_guard_quit = 1;
    DestroyWindow(q99_main);
    probe_env("end");
    probe_finish();
}
