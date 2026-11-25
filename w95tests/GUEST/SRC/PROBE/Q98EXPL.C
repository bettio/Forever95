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
 * What Windows 95's shell does that only a copy of the reference can show: a
 * time zone the reference does not have, and Explorer itself as the shell.
 * Six entries share this program, each with its own trace and every phase
 * announced on a "phase" line. Each changes the machine, so each refuses to
 * run ("skip|nocopyb") where C:\W95T\COPYB.TXT is not, and the Explorer ones
 * pass with "absent" where no taskbar is:
 *
 *   Q98TZ (/tz), under Program Manager: a time zone 150 minutes west of
 *     Greenwich with no daylight time, set with SetTimeZoneInformation; one
 *     file deleted into the Recycle Bin; INFO's deletion time against the
 *     clock in UTC and in local time; the zone, its registry key, the bin and
 *     the BitBucket keys put back. The reference's own zone is Greenwich's, so
 *     there the two readings agree (Q85SHL2.TXT:163).
 *   Q98SHLE (/explorer): SHAddToRecentDocs with Explorer running, twice:
 *     whether the link is in Recent when the call returns, and if not, when it
 *     comes; MessageBoxA with one to four lines, owned and not, against the
 *     work area the taskbar leaves; the Explorer-style Open box's "not found"
 *     prompt and Save As's "replace" prompt, where they come up; then Recent
 *     cleared with SHAddToRecentDocs(NULL) and RecentDocs put back.
 *   Q98NOT1 (/notify1) to Q98NOT4 (/notify4): a folder window of Explorer's
 *     over a folder of the entry's own, its view switched to Details, and
 *     files changed under it; after each change its list view is read again
 *     every 50 ms, through probe_shared()'s page, until it differs (3 s at
 *     most). NOT1: a file made, grown, renamed, hidden, a folder made, the
 *     file deleted, with no SHChangeNotify, then F5. NOT2: the same with
 *     SHChangeNotify after each, then a file made by a child of this program,
 *     without and with SHChangeNotify. NOT3: the window inactive, then
 *     minimized and restored, then 1 MB written and the status bar's free
 *     space read before and after. NOT4: the open folder itself renamed, then
 *     deleted, without and with SHChangeNotify. Each folder is removed at the
 *     end, and the window closed if it is still there.
 *
 * Every SHELL32 and COMDLG32 call, and SetTimeZoneInformation, is taken with
 * GetProcAddress, so the program starts where they are missing and says so.
 * The boxes are driven and read by a watcher thread, which only records; this
 * thread writes every line once the call has returned. The children write
 * nothing and answer through their exit codes.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q98E_TZ_ID "Q98TZ"
#define Q98E_SHLE_ID "Q98SHLE"
#define Q98E_KID_WORD "/q98kid"
#define Q98E_DEPTH "Q98EDEPTH"
#define Q98E_CODE 0x98E00000UL
#define Q98E_SENTINEL 0x9898UL
#define Q98E_KEPT 0xC0DEC0DEUL
#define Q98E_MARKER "C:\\W95T\\COPYB.TXT"
#define Q98E_TMP "C:\\W95T\\TMP"
#define Q98E_TZ_WORK "C:\\W95T\\TMP\\Q98T"
#define Q98E_SHLE_WORK "C:\\W95T\\TMP\\Q98E"
#define Q98E_BIN "C:\\RECYCLED"
#define Q98E_TEXT 64

/* Past this a phase is skipped with a "late" line: TSTRUNW ends an entry at 60 s. */
#define Q98E_LATE_MS 28000

#define Q98E_OWNER_CLASS "W95T_Q98E"
#define Q98E_POLL_MS 20
#define Q98E_WATCH_MS 8000
#define Q98E_CHANGE_MS 3000
#define Q98E_LIST_POLL_MS 50
#define Q98E_OPEN_MS 6000

#define Q98E_EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define Q98E_TZ_KEY "System\\CurrentControlSet\\control\\TimeZoneInformation"

/* ---- Windows 95's names, which the 1994 headers predate ------------------------ */

#ifndef FO_DELETE
#define FO_DELETE 0x0003
#define FOF_SILENT 0x0004
#define FOF_NOCONFIRMATION 0x0010
#define FOF_ALLOWUNDO 0x0040
#endif
#ifndef SHARD_PATH
#define SHARD_PATH 0x00000002
#endif
#define Q98E_CSIDL_RECENT 0x0008

#define Q98E_SHCNE_RENAMEITEM 0x00000001L
#define Q98E_SHCNE_CREATE 0x00000002L
#define Q98E_SHCNE_DELETE 0x00000004L
#define Q98E_SHCNE_MKDIR 0x00000008L
#define Q98E_SHCNE_RMDIR 0x00000010L
#define Q98E_SHCNE_ATTRIBUTES 0x00000800L
#define Q98E_SHCNE_UPDATEITEM 0x00002000L
#define Q98E_SHCNE_RENAMEFOLDER 0x00020000L
#define Q98E_SHCNE_FREESPACE 0x00040000L
#define Q98E_SHCNF_PATH 0x0001

#define Q98E_OFN_HIDEREADONLY 0x00000004UL
#define Q98E_OFN_OVERWRITEPROMPT 0x00000002UL
#define Q98E_OFN_PATHMUSTEXIST 0x00000800UL
#define Q98E_OFN_FILEMUSTEXIST 0x00001000UL
#define Q98E_OFN_EXPLORER 0x00080000UL
#define Q98E_EDT1 0x0480

/* COMCTL32's list view and Explorer's own commands (its menus' and its keys'). */
#define Q98E_LVM_GETITEMCOUNT 0x1004
#define Q98E_LVM_GETITEMTEXTA 0x102D
#define Q98E_HDM_GETITEMCOUNT 0x1200
#define Q98E_SB_GETTEXTA 0x0402
#define Q98E_SB_GETPARTS 0x0406
#define Q98E_VIEW_DETAILS 0x702C
#define Q98E_REFRESH 0xA065
#define Q98E_F5_SCAN 0x3F

/* Where this program's structures live in probe_shared()'s page, past PROBESH's own. */
#define Q98E_AT_ITEM 2048
#define Q98E_AT_TEXT 2112
#define Q98E_AT_PARTS 2400
#define Q98E_TEXT_MAX 256

/* SHFILEOPSTRUCTA, byte-packed in Windows 95's SHELL32 (Q85SHL2.C:189-199). */
#define Q98E_OP_FUNC 4
#define Q98E_OP_FROM 8
#define Q98E_OP_FLAGS 16
#define Q98E_OP_ABORTED 18

#define Q98E_INFO_HEAD 20
#define Q98E_INFO_RECORD 280

/* What the watcher does with the window the call brings up. */
#define Q98E_W_BOX 1
#define Q98E_W_OPEN 2
#define Q98E_W_SAVE 3

typedef UINT(CALLBACK *Q98eHook)(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

typedef struct Q98eOpenFileName
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    LPCSTR lpstrFilter;
    LPSTR lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    LPSTR lpstrFile;
    DWORD nMaxFile;
    LPSTR lpstrFileTitle;
    DWORD nMaxFileTitle;
    LPCSTR lpstrInitialDir;
    LPCSTR lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    LPCSTR lpstrDefExt;
    LPARAM lCustData;
    Q98eHook lpfnHook;
    LPCSTR lpTemplateName;
} Q98eOpenFileName;

typedef LONG(WINAPI *Q98eSpecialFolder)(HWND owner, int folder, void **pidl);
typedef BOOL(WINAPI *Q98ePathFromList)(const void *pidl, LPSTR path);
typedef void(WINAPI *Q98eFree)(void *block);
typedef void(WINAPI *Q98eAddRecent)(UINT flags, LPCVOID item);
typedef int(WINAPI *Q98eFileOperation)(void *operation);
typedef void(WINAPI *Q98eChangeNotify)(LONG event, UINT flags, LPCVOID one, LPCVOID two);
typedef HINSTANCE(WINAPI *Q98eExecute)(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                       LPCSTR directory, INT show);
typedef BOOL(WINAPI *Q98eFileBox)(Q98eOpenFileName *ofn);
typedef DWORD(WINAPI *Q98eBoxError)(void);
typedef BOOL(WINAPI *Q98eSetZone)(const TIME_ZONE_INFORMATION *zone);

typedef struct Q98eBind
{
    FARPROC *slot;
    const char *module;
    const char *name;
    WORD ordinal;
    const char *label;
} Q98eBind;

/* A value's data, with room after it for a terminator the registry may not write. */
#define Q98E_DATA 384

typedef struct Q98eValue
{
    char name[Q98E_TEXT];
    DWORD type;
    DWORD size;
    BYTE data[Q98E_DATA + 4];
} Q98eValue;

typedef struct Q98eKey
{
    const char *tag;
    HKEY root;
    const char *path;
    int saved;
    int existed;
    int complete;
    DWORD count;
    Q98eValue values[32];
} Q98eKey;

/* A window the watcher met: the box or Open box (0), and the prompt over it (1). */
typedef struct Q98eSeen
{
    HWND window;
    HWND owner;
    DWORD first;
    DWORD gone;
    DWORD read;
    RECT rect;
    char class_name[24];
    char title[48];
    char text[128];
} Q98eSeen;

typedef struct Q98eMode
{
    const char *word;
    const char *id;
    int explorer;
    void (*run)(void);
} Q98eMode;

/* The keys put back afterwards, by slot. */
#define Q98E_K_TZ 0
#define Q98E_K_BBLM 1
#define Q98E_K_BBCU 2
#define Q98E_K_RDCU 3
#define Q98E_KEYS 4

/* ---- tables ---------------------------------------------------------------------- */

static Q98eSpecialFolder q98e_special;
static Q98ePathFromList q98e_path_of;
static Q98eFree q98e_shfree;
static Q98eAddRecent q98e_add_recent;
static Q98eFileOperation q98e_file_op;
static Q98eChangeNotify q98e_notify;
static Q98eExecute q98e_execute;
static Q98eFileBox q98e_open_box;
static Q98eFileBox q98e_save_box;
static Q98eBoxError q98e_box_error;
static Q98eSetZone q98e_set_zone;

/* SHELL32 as Windows 95 numbers it; SHFree has no name there. */
static const Q98eBind q98e_binds[11] = {
    {(FARPROC *) &q98e_special, "SHELL32.DLL", "SHGetSpecialFolderLocation", 223,
     "SHGetSpecialFolderLoc"},
    {(FARPROC *) &q98e_path_of, "SHELL32.DLL", "SHGetPathFromIDListA", 222, "SHGetPathFromIDListA"},
    {(FARPROC *) &q98e_shfree, "SHELL32.DLL", NULL, 195, "#195"},
    {(FARPROC *) &q98e_add_recent, "SHELL32.DLL", "SHAddToRecentDocs", 206, "SHAddToRecentDocs"},
    {(FARPROC *) &q98e_file_op, "SHELL32.DLL", "SHFileOperationA", 212, "SHFileOperationA"},
    {(FARPROC *) &q98e_notify, "SHELL32.DLL", "SHChangeNotify", 210, "SHChangeNotify"},
    {(FARPROC *) &q98e_execute, "SHELL32.DLL", "ShellExecuteA", 245, "ShellExecuteA"},
    {(FARPROC *) &q98e_open_box, "COMDLG32.DLL", "GetOpenFileNameA", 0, "GetOpenFileNameA"},
    {(FARPROC *) &q98e_save_box, "COMDLG32.DLL", "GetSaveFileNameA", 0, "GetSaveFileNameA"},
    {(FARPROC *) &q98e_box_error, "COMDLG32.DLL", "CommDlgExtendedError", 0,
     "CommDlgExtendedError"},
    {(FARPROC *) &q98e_set_zone, "KERNEL32.DLL", "SetTimeZoneInformation", 0,
     "SetTimeZoneInformation"},
};

/* The message boxes' texts, one to four lines. */
static const char *const q98e_box_texts[4] = {
    "Q98 line one.",
    "Q98 line one.\nQ98 line two.",
    "Q98 line one.\nQ98 line two.\nQ98 line three.",
    "Q98 line one.\nQ98 line two.\nQ98 line three.\nQ98 line four.",
};

/* ---- state ----------------------------------------------------------------------- */

static const char *q98e_id = Q98E_TZ_ID;
static HINSTANCE q98e_instance;
static DWORD q98e_started;
static const char *q98e_phase_name;
static DWORD q98e_phase_start;
static char q98e_name[Q98E_TEXT];
static char q98e_path[MAX_PATH];
static char q98e_other[MAX_PATH];
static char q98e_file_path[MAX_PATH];
static int q98e_tmp_made;
static WIN32_FIND_DATAA q98e_find;
static char q98e_tree_path[3][MAX_PATH];
static char q98e_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA q98e_tree_find[3];
static BYTE q98e_buffer[8192];
static BYTE q98e_fill[4096];
static char q98e_list[MAX_PATH * 2 + 2];

static Q98eKey q98e_keys[Q98E_KEYS];
static Q98eValue q98e_now;
static BYTE q98e_seen_value[64];
static char q98e_names[64][Q98E_TEXT];

static HWND q98e_owner;
static Q98eSeen q98e_seen[2];
static volatile LONG q98e_watch_stop;
static DWORD q98e_watch_began;
static int q98e_plan;
static int q98e_state;
static DWORD q98e_state_polls;
static volatile DWORD q98e_guard_posts;

static char q98e_recent[MAX_PATH];
static char q98e_recent_before[48][Q98E_TEXT];
static DWORD q98e_recent_count;

static HWND q98e_cabinet;
static HWND q98e_listview;
static HWND q98e_status;
static HWND q98e_before_cabinets[16];
static DWORD q98e_before_count;
static int q98e_report;

/* ---- helpers ---------------------------------------------------------------------- */

static void q98e_arm(void)
{
    SetLastError(Q98E_SENTINEL);
}

static void q98e_err(const char *key, DWORD error)
{
    if (error == Q98E_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q98e_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD q98e_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

/* Tenths of a second, rounded. */
static DWORD q98e_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

static void q98e_phase_end(void)
{
    if (q98e_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q98e_phase_name);
    probe_u32("el", q98e_bucket(GetTickCount() - q98e_phase_start));
    probe_end();
    q98e_phase_name = NULL;
}

static void q98e_phase(const char *name)
{
    q98e_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q98e_phase_name = name;
    q98e_phase_start = GetTickCount();
}

static int q98e_too_late(const char *phase)
{
    if (GetTickCount() - q98e_started < Q98E_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q98e_pump(DWORD ms)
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

static DWORD q98e_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q98e_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q98e_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    q98e_copy(to, directory, MAX_PATH);
    length = q98e_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = q98e_length(to);
    q98e_copy(to + length, name, MAX_PATH - length);
}

static int q98e_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int q98e_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/*
 * A text of any length, 48 characters a line in two fields, each line with its
 * offset and the whole text's length, so that no line passes 120 characters.
 */
static void q98e_long_text(const char *tag, const char *f, DWORD key, const char *text)
{
    static const char *const keys[2] = {"t0", "t1"};
    char piece[25];
    DWORD length = q98e_length(text);
    DWORD offset = 0;
    DWORD field;
    DWORD at;

    do {
        probe_start(tag);
        probe_str("f", f);
        probe_u32("i", key);
        probe_u32("o", offset);
        probe_u32("n", length);
        for (field = 0; field < 2; field++) {
            DWORD from = offset + field * 24;

            if (field != 0 && from >= length) {
                break;
            }
            for (at = 0; at < 24 && from + at < length; at++) {
                piece[at] = text[from + at];
            }
            piece[at] = '\0';
            probe_short_text(keys[field], at != 0 ? piece : "-");
        }
        probe_end();
        offset += 48;
    } while (offset < length && offset < 288);
}

/* A text in up to three 24-character fields, with its whole length. */
static void q98e_fields(const char *text)
{
    char piece[25];
    DWORD length = q98e_length(text);
    DWORD field;
    DWORD at;
    static const char *const keys[3] = {"t0", "t1", "t2"};

    probe_u32("n", length);
    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        probe_short_text(keys[field], at != 0 ? piece : "-");
    }
}

static void q98e_text_line(const char *tag, const char *f, const char *text)
{
    probe_start(tag);
    probe_str("f", f);
    q98e_fields(text);
    probe_end();
}

static DWORD q98e_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static void q98e_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
    to[2] = (BYTE) ((value >> 16) & 0xFF);
    to[3] = (BYTE) ((value >> 24) & 0xFF);
}

static void q98e_copy_bytes(void *to, const void *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        ((BYTE *) to)[index] = ((const BYTE *) from)[index];
    }
}

static int q98e_same_bytes(const BYTE *a, const BYTE *b, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

static DWORD q98e_read_file(const char *path, BYTE *to, DWORD cap)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, to, cap, &got, NULL)) {
        got = 0;
    }
    CloseHandle(file);
    return got;
}

/* Writes @p size bytes of a fixed pattern at the end of @p path, made if it is not there. */
static int q98e_write_size(const char *path, DWORD size, int append)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, append ? OPEN_ALWAYS : CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD done = 0;
    DWORD index;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (index = 0; index < sizeof(q98e_fill); index++) {
        q98e_fill[index] = (BYTE) ('a' + index % 26);
    }
    if (append) {
        SetFilePointer(file, 0, NULL, FILE_END);
    }
    while (done < size) {
        DWORD chunk = size - done < sizeof(q98e_fill) ? size - done : sizeof(q98e_fill);
        DWORD written = 0;

        if (!WriteFile(file, q98e_fill, chunk, &written, NULL) || written != chunk) {
            break;
        }
        done += written;
    }
    CloseHandle(file);
    return done == size;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD q98e_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    q98e_join(q98e_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q98e_tree_path[depth], &q98e_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q98e_dots(q98e_tree_find[depth].cFileName)) {
                continue;
            }
            q98e_join(q98e_tree_item[depth], dir, q98e_tree_find[depth].cFileName);
            if (q98e_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += q98e_remove_tree(q98e_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(q98e_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(q98e_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &q98e_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* Seconds from @p earlier to @p later, roughly, signed; past about four days it says so. */
static long q98e_seconds(const FILETIME *later, const FILETIME *earlier)
{
    DWORD low;
    DWORD high;
    int negative = 0;

    if (later->dwHighDateTime < earlier->dwHighDateTime ||
        (later->dwHighDateTime == earlier->dwHighDateTime &&
         later->dwLowDateTime < earlier->dwLowDateTime)) {
        const FILETIME *swap = later;

        later = earlier;
        earlier = swap;
        negative = 1;
    }
    low = later->dwLowDateTime - earlier->dwLowDateTime;
    high = later->dwHighDateTime - earlier->dwHighDateTime -
           (later->dwLowDateTime < earlier->dwLowDateTime ? 1 : 0);
    if (high > 800) {
        return negative ? -999999L : 999999L;
    }
    low = high * 429 + (high * 4967296UL) / 10000000UL + low / 10000000UL;
    return negative ? -(long) low : (long) low;
}

/* Now, as a FILETIME in UTC (@p local 0) or in local time read as if it were UTC (1). */
static void q98e_now_time(FILETIME *time, int local)
{
    SYSTEMTIME now;

    if (local) {
        GetLocalTime(&now);
    } else {
        GetSystemTime(&now);
    }
    SystemTimeToFileTime(&now, time);
}

static int q98e_marker(void)
{
    if (q98e_exists(Q98E_MARKER)) {
        return 1;
    }
    /* Not the copy made for Explorer: the reference itself stays as it is. */
    probe_start("skip|nocopyb");
    probe_end();
    return 0;
}

static void q98e_bind(void)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    for (index = 0; index < sizeof(q98e_binds) / sizeof(q98e_binds[0]); index++) {
        const Q98eBind *bind = &q98e_binds[index];
        HMODULE module = LoadLibraryA(bind->module);
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (module != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(module, bind->name);
            }
            if (bind->ordinal != 0) {
                by_ordinal = GetProcAddress(module, (LPCSTR) (DWORD) bind->ordinal);
            }
        }
        *bind->slot = by_name != NULL ? by_name : by_ordinal;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->label;
            }
            missing++;
            q98e_missing("ord", bind->label);
        }
    }
    probe_start("bind");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
}

/* ---- keys saved and put back -------------------------------------------------------- */

static DWORD q98e_value_find(const Q98eKey *key, const char *name)
{
    DWORD index;

    for (index = 0; index < key->count; index++) {
        if (lstrcmpiA(key->values[index].name, name) == 0) {
            return index;
        }
    }
    return 0xFFFFFFFFUL;
}

static void q98e_key_save(DWORD slot, const char *tag, HKEY root, const char *path)
{
    Q98eKey *key = &q98e_keys[slot];
    HKEY handle = NULL;
    LONG opened = RegOpenKeyExA(root, path, 0, KEY_READ, &handle);
    DWORD crc = 0;
    DWORD index;

    key->tag = tag;
    key->root = root;
    key->path = path;
    key->saved = 1;
    key->existed = opened == ERROR_SUCCESS;
    key->complete = 1;
    key->count = 0;
    if (key->existed) {
        for (index = 0; index < 64; index++) {
            DWORD name_size = sizeof(q98e_now.name);
            DWORD data_size = Q98E_DATA;
            LONG answer;

            probe_zero(&q98e_now, sizeof(q98e_now));
            answer = RegEnumValueA(handle, index, q98e_now.name, &name_size, NULL, &q98e_now.type,
                                   q98e_now.data, &data_size);
            if (answer == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (answer != ERROR_SUCCESS || key->count >= 32) {
                key->complete = 0;
                break;
            }
            q98e_now.size = data_size;
            crc = probe_crc32(crc, q98e_now.name, q98e_length(q98e_now.name));
            crc = probe_crc32(crc, q98e_now.data, data_size < Q98E_DATA ? data_size : Q98E_DATA);
            q98e_copy_bytes(&key->values[key->count], &q98e_now, sizeof(q98e_now));
            key->count++;
        }
        RegCloseKey(handle);
    }
    probe_start("ks");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_u32("n", key->count);
    probe_u32("ok", (DWORD) key->complete);
    probe_hex("crc", crc);
    probe_end();
}

/* How many values differ from the saved key; each one's name when @p at is given. */
static DWORD q98e_key_diff(DWORD slot, const char *at)
{
    Q98eKey *key = &q98e_keys[slot];
    HKEY handle = NULL;
    DWORD diffs = 0;
    DWORD index;
    DWORD found;

    if (!key->saved) {
        return 0;
    }
    for (index = 0; index < 32; index++) {
        q98e_seen_value[index] = 0;
    }
    if (RegOpenKeyExA(key->root, key->path, 0, KEY_READ, &handle) != ERROR_SUCCESS) {
        diffs = key->existed ? key->count + 1 : 0;
    } else {
        if (!key->existed) {
            diffs++;
        }
        for (index = 0; index < 64; index++) {
            DWORD name_size = sizeof(q98e_now.name);
            DWORD data_size = Q98E_DATA;
            LONG answer;
            const char *state = NULL;

            probe_zero(&q98e_now, sizeof(q98e_now));
            answer = RegEnumValueA(handle, index, q98e_now.name, &name_size, NULL, &q98e_now.type,
                                   q98e_now.data, &data_size);
            if (answer == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (answer != ERROR_SUCCESS) {
                diffs++;
                continue;
            }
            found = q98e_value_find(key, q98e_now.name);
            if (found == 0xFFFFFFFFUL) {
                state = "add";
            } else {
                q98e_seen_value[found] = 1;
                if (key->values[found].type != q98e_now.type ||
                    key->values[found].size != data_size ||
                    !q98e_same_bytes(key->values[found].data, q98e_now.data,
                                     data_size < Q98E_DATA ? data_size : Q98E_DATA)) {
                    state = "chg";
                }
            }
            if (state != NULL) {
                diffs++;
                if (at != NULL) {
                    probe_start("kd");
                    probe_str("k", key->tag);
                    probe_str("at", at);
                    probe_short_text("v", q98e_now.name[0] != '\0' ? q98e_now.name : "(default)");
                    probe_str("st", state);
                    probe_u32("t", q98e_now.type);
                    probe_u32("sz", data_size);
                    probe_end();
                }
            }
        }
        for (index = 0; index < key->count; index++) {
            if (!q98e_seen_value[index]) {
                diffs++;
                if (at != NULL) {
                    probe_start("kd");
                    probe_str("k", key->tag);
                    probe_str("at", at);
                    probe_short_text("v", key->values[index].name[0] != '\0'
                                              ? key->values[index].name
                                              : "(default)");
                    probe_str("st", "del");
                    probe_end();
                }
            }
        }
        RegCloseKey(handle);
    }
    if (at != NULL) {
        probe_start("kn");
        probe_str("k", key->tag);
        probe_str("at", at);
        probe_u32("df", diffs);
        probe_end();
    }
    return diffs;
}

/* Puts a saved key back value for value; answers 1 when nothing differs afterwards. */
static int q98e_key_restore(DWORD slot)
{
    Q98eKey *key = &q98e_keys[slot];
    HKEY handle = NULL;
    DWORD before;
    DWORD left;
    DWORD names = 0;
    DWORD index;

    if (!key->saved) {
        return 1;
    }
    before = q98e_key_diff(slot, NULL);
    if (before != 0 && key->complete) {
        if (!key->existed) {
            RegDeleteKeyA(key->root, key->path);
        } else if (RegCreateKeyA(key->root, key->path, &handle) == ERROR_SUCCESS) {
            for (index = 0; index < 64 && names < 64; index++) {
                DWORD name_size = Q98E_TEXT;

                q98e_names[names][0] = '\0';
                if (RegEnumValueA(handle, index, q98e_names[names], &name_size, NULL, NULL, NULL,
                                  NULL) != ERROR_SUCCESS) {
                    break;
                }
                if (q98e_value_find(key, q98e_names[names]) == 0xFFFFFFFFUL) {
                    names++;
                }
            }
            for (index = 0; index < names; index++) {
                RegDeleteValueA(handle, q98e_names[index]);
            }
            for (index = 0; index < key->count; index++) {
                RegSetValueExA(handle, key->values[index].name, 0, key->values[index].type,
                               key->values[index].data, key->values[index].size);
            }
            RegCloseKey(handle);
        }
    }
    left = q98e_key_diff(slot, NULL);
    probe_start("kr");
    probe_str("k", key->tag);
    probe_u32("ch", before);
    probe_u32("ok", (DWORD) key->complete);
    probe_u32("left", left);
    probe_end();
    probe_check(left == 0, "key_put_back");
    return left == 0;
}

/* ---- the owner window ---------------------------------------------------------------- */

static void q98e_owner_make(long x, long y)
{
    WNDCLASSA wc;
    RECT rect;
    RECT work;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = q98e_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q98E_OWNER_CLASS;
    RegisterClassA(&wc);
    q98e_owner = CreateWindowExA(0, Q98E_OWNER_CLASS, "Q98 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 (int) x, (int) y, 200, 100, NULL, NULL, q98e_instance, NULL);
    probe_name_window(q98e_owner, "ow");
    if (q98e_owner != NULL) {
        SetForegroundWindow(q98e_owner);
    }
    q98e_pump(200);
    SetRect(&rect, 0, 0, 0, 0);
    if (q98e_owner != NULL) {
        GetWindowRect(q98e_owner, &rect);
    }
    SetRect(&work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    probe_start("owner");
    probe_str("w", q98e_owner != NULL ? "s" : "0");
    probe_rect("rc", &rect);
    probe_rect("wa", &work);
    probe_str("fg", GetForegroundWindow() == q98e_owner ? "ow" : "other");
    probe_end();
}

static void q98e_owner_drop(void)
{
    if (q98e_owner != NULL) {
        DestroyWindow(q98e_owner);
        q98e_owner = NULL;
    }
    q98e_pump(50);
}

/* ---- the watcher ---------------------------------------------------------------------- */

/* WM_GETTEXT with a limit, so that a busy owner thread cannot hold the watcher. */
static void q98e_text_of(HWND window, char *text, DWORD size)
{
    DWORD length = 0;

    text[0] = '\0';
    if (!SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) text, SMTO_NORMAL, 300, &length)) {
        text[0] = '\0';
    }
    text[size - 1] = '\0';
}

static BOOL CALLBACK q98e_kid_text(HWND window, LPARAM parameter)
{
    Q98eSeen *seen = (Q98eSeen *) parameter;
    static char text[128];
    char class_name[16];

    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (lstrcmpiA(class_name, "Static") == 0) {
        q98e_text_of(window, text, sizeof(text));
        if (q98e_length(text) > q98e_length(seen->text)) {
            q98e_copy(seen->text, text, sizeof(seen->text));
        }
    }
    return TRUE;
}

static void q98e_seen_read(Q98eSeen *seen)
{
    GetWindowRect(seen->window, &seen->rect);
    q98e_text_of(seen->window, seen->title, sizeof(seen->title));
    EnumChildWindows(seen->window, (WNDENUMPROC) q98e_kid_text, (LPARAM) seen);
    seen->read = 1;
}

static HWND q98e_find_owner;
static HWND q98e_find_skip;
static HWND q98e_find_found;
static int q98e_find_any;

static BOOL CALLBACK q98e_find_one(HWND window, LPARAM parameter)
{
    char class_name[16];
    DWORD pid = 0;

    (void) parameter;
    if (window == q98e_find_skip || !IsWindowVisible(window)) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId()) {
        return TRUE;
    }
    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (lstrcmpA(class_name, "#32770") != 0) {
        return TRUE;
    }
    if (!q98e_find_any && GetWindow(window, GW_OWNER) != q98e_find_owner) {
        return TRUE;
    }
    q98e_find_found = window;
    return FALSE;
}

/* A visible #32770 of this process, owned by @p owner unless @p any. */
static HWND q98e_find_box(HWND owner, HWND skip, int any)
{
    q98e_find_owner = owner;
    q98e_find_skip = skip;
    q98e_find_any = any;
    q98e_find_found = NULL;
    EnumWindows((WNDENUMPROC) q98e_find_one, 0);
    return q98e_find_found;
}

static void q98e_seen_note(Q98eSeen *seen, HWND window, DWORD now)
{
    probe_zero(seen, sizeof(*seen));
    seen->window = window;
    seen->owner = GetWindow(window, GW_OWNER);
    seen->first = now + 1;
    GetWindowRect(window, &seen->rect);
    GetClassNameA(window, seen->class_name, sizeof(seen->class_name));
}

static BOOL CALLBACK q98e_guard_one(HWND window, LPARAM parameter)
{
    char class_name[16];
    DWORD pid = 0;

    (void) parameter;
    GetWindowThreadProcessId(window, &pid);
    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (pid == GetCurrentProcessId() && IsWindowVisible(window) &&
        lstrcmpA(class_name, "#32770") == 0) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        q98e_guard_posts++;
    }
    return TRUE;
}

/* A message box: read on its third round, then IDCANCEL, IDOK and WM_CLOSE in turn. */
static void q98e_watch_box(DWORD now)
{
    Q98eSeen *box = &q98e_seen[0];

    if (box->window == NULL) {
        HWND found = q98e_find_box(NULL, NULL, 1);

        if (found != NULL) {
            q98e_seen_note(box, found, now);
            q98e_state_polls = 0;
        }
        return;
    }
    if (box->gone != 0) {
        return;
    }
    if (!IsWindow(box->window) || !IsWindowVisible(box->window)) {
        box->gone = now + 1;
        return;
    }
    q98e_state_polls++;
    if (q98e_state_polls == 3) {
        q98e_seen_read(box);
        /* A lone OK button is IDCANCEL. */
        PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
    } else if (q98e_state_polls == 30) {
        PostMessageA(box->window, WM_COMMAND, IDOK, 0);
    } else if (q98e_state_polls == 55) {
        PostMessageA(box->window, WM_CLOSE, 0, 0);
    }
}

/*
 * The Open or Save As box: found by its owner, read after 200 ms, the missing
 * name typed (Open) and OK clicked; the prompt over it read and answered Cancel
 * (Open) or No (Save As); then the box itself cancelled.
 */
static void q98e_watch_file_box(DWORD now)
{
    Q98eSeen *box = &q98e_seen[0];
    Q98eSeen *prompt = &q98e_seen[1];
    HWND found;

    q98e_state_polls++;
    switch (q98e_state) {
    case 0:
        found = q98e_find_box(q98e_owner, NULL, 0);
        if (found != NULL) {
            q98e_seen_note(box, found, now);
            q98e_state = 1;
            q98e_state_polls = 0;
        }
        break;
    case 1:
        if (q98e_state_polls == 10) {
            q98e_seen_read(box);
            if (q98e_plan == Q98E_W_OPEN) {
                DWORD answer = 0;

                SendMessageTimeoutA(GetDlgItem(box->window, Q98E_EDT1), WM_SETTEXT, 0,
                                    (LPARAM) "nosuch.txt", SMTO_NORMAL, 500, &answer);
            }
            PostMessageA(box->window, WM_COMMAND, (WPARAM) MAKELONG(IDOK, BN_CLICKED),
                         (LPARAM) GetDlgItem(box->window, IDOK));
            q98e_state = 2;
            q98e_state_polls = 0;
        }
        break;
    case 2:
        found = q98e_find_box(box->window, NULL, 0);
        if (found != NULL) {
            q98e_seen_note(prompt, found, now);
            q98e_state = 3;
            q98e_state_polls = 0;
        } else if (q98e_state_polls >= 150 || !IsWindow(box->window)) {
            q98e_state = 4;
            q98e_state_polls = 0;
        }
        break;
    case 3:
        if (!IsWindow(prompt->window) || !IsWindowVisible(prompt->window)) {
            prompt->gone = now + 1;
            q98e_state = 4;
            q98e_state_polls = 0;
        } else if (q98e_state_polls == 3) {
            q98e_seen_read(prompt);
            if (q98e_plan == Q98E_W_SAVE) {
                PostMessageA(prompt->window, WM_COMMAND, (WPARAM) MAKELONG(IDNO, BN_CLICKED),
                             (LPARAM) GetDlgItem(prompt->window, IDNO));
            } else {
                PostMessageA(prompt->window, WM_COMMAND, IDCANCEL, 0);
            }
        } else if (q98e_state_polls == 50) {
            PostMessageA(prompt->window, WM_CLOSE, 0, 0);
        }
        break;
    case 4:
        if (!IsWindow(box->window) || !IsWindowVisible(box->window)) {
            box->gone = now + 1;
            q98e_state = 5;
        } else if (q98e_state_polls == 5) {
            PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
        } else if (q98e_state_polls == 60) {
            PostMessageA(box->window, WM_CLOSE, 0, 0);
        }
        break;
    default:
        break;
    }
}

static DWORD WINAPI q98e_watcher(LPVOID parameter)
{
    (void) parameter;
    while (!q98e_watch_stop) {
        DWORD now = GetTickCount() - q98e_watch_began;

        if (now >= Q98E_WATCH_MS) {
            /* Past the case's time every box of this process is cancelled, four times a second. */
            EnumWindows((WNDENUMPROC) q98e_guard_one, 0);
            Sleep(250);
            continue;
        }
        if (q98e_plan == Q98E_W_BOX) {
            q98e_watch_box(now);
        } else {
            q98e_watch_file_box(now);
        }
        Sleep(Q98E_POLL_MS);
    }
    return 0;
}

static HANDLE q98e_watch_start(int plan)
{
    DWORD id;

    probe_zero(q98e_seen, sizeof(q98e_seen));
    q98e_watch_stop = 0;
    q98e_plan = plan;
    q98e_state = 0;
    q98e_state_polls = 0;
    q98e_guard_posts = 0;
    q98e_watch_began = GetTickCount();
    return CreateThread(NULL, 0, q98e_watcher, NULL, 0, &id);
}

static void q98e_watch_stop_now(HANDLE thread)
{
    q98e_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
}

/* One window the watcher met, once the call has returned. */
static void q98e_seen_lines(const char *c, const char *which, const Q98eSeen *seen)
{
    probe_start("bx");
    probe_str("c", c);
    probe_str("w", which);
    if (seen->window == NULL) {
        probe_str("seen", "0");
        probe_end();
        return;
    }
    probe_short_text("cl", seen->class_name);
    probe_str("own", seen->owner == NULL                  ? "null"
                     : seen->owner == q98e_owner          ? "ow"
                     : seen->owner == q98e_seen[0].window ? "box"
                                                          : "other");
    probe_u32("t1", q98e_tenths(seen->first - 1));
    if (seen->gone != 0) {
        probe_u32("t2", q98e_tenths(seen->gone - 1));
    } else {
        probe_str("t2", "-");
    }
    probe_rect("rc", &seen->rect);
    probe_end();
    if (seen->read) {
        q98e_text_line("bxt", c, seen->title);
        q98e_text_line("bxx", c, seen->text);
    }
}

/* ---- the Recycle Bin --------------------------------------------------------------------- */

/* One SHFileOperationA(FO_DELETE) into the bin, silent, of the one path in q98e_list. */
static void q98e_bin_delete(const char *c, const char *path)
{
    BYTE operation[32];
    DWORD error;
    DWORD length = q98e_length(path);
    int answer;

    q98e_copy(q98e_list, path, sizeof(q98e_list) - 1);
    q98e_list[length + 1] = '\0';
    probe_zero(operation, sizeof(operation));
    q98e_put32(operation + Q98E_OP_FUNC, FO_DELETE);
    q98e_put32(operation + Q98E_OP_FROM, (DWORD) q98e_list);
    operation[Q98E_OP_FLAGS] = (BYTE) (FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO);
    q98e_put32(operation + Q98E_OP_ABORTED, Q98E_KEPT);
    q98e_arm();
    answer = q98e_file_op(operation);
    error = GetLastError();
    probe_start("bdel");
    probe_str("c", c);
    probe_s32("r", answer);
    q98e_err("e", error);
    probe_u32("g1", (DWORD) !q98e_exists(path));
    probe_end();
}

/* Removes a bin this program made; answers 1 when it is gone. */
static int q98e_bin_remove(void)
{
    DWORD removed = q98e_remove_tree(Q98E_BIN, 0);
    DWORD again = 0;
    int gone;

    if (q98e_exists(Q98E_BIN)) {
        /* Should the shell still hold INFO open, once more after a pause. */
        q98e_pump(500);
        again = q98e_remove_tree(Q98E_BIN, 0);
    }
    gone = !q98e_exists(Q98E_BIN);
    probe_start("bgone");
    probe_u32("removed", removed);
    probe_u32("again", again);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "bin_removed");
    return gone;
}

/* ---- Q98TZ: INFO's deletion time under a zone away from Greenwich ------------------------ */

static void q98e_zone_line(const char *at)
{
    static TIME_ZONE_INFORMATION zone;
    FILETIME utc;
    FILETIME local;
    DWORD answer;

    probe_zero(&zone, sizeof(zone));
    answer = GetTimeZoneInformation(&zone);
    q98e_now_time(&utc, 0);
    q98e_now_time(&local, 1);
    probe_start("tzi");
    probe_str("at", at);
    probe_s32("r", (long) answer);
    probe_s32("b", zone.Bias);
    probe_s32("sb", zone.StandardBias);
    probe_s32("db", zone.DaylightBias);
    probe_u32("sm", zone.StandardDate.wMonth);
    probe_u32("dm", zone.DaylightDate.wMonth);
    /* Local time less UTC, in minutes. */
    probe_s32("lo", q98e_seconds(&local, &utc) / 60);
    probe_end();
}

/* The newest record of C:\RECYCLED\INFO: its deletion time against UTC and local time now. */
static void q98e_info_newest(void)
{
    FILETIME utc;
    FILETIME local;
    FILETIME deleted;
    DWORD size;
    DWORD count;
    const BYTE *entry;

    q98e_now_time(&utc, 0);
    q98e_now_time(&local, 1);
    q98e_join(q98e_file_path, Q98E_BIN, "INFO");
    size = q98e_read_file(q98e_file_path, q98e_buffer, sizeof(q98e_buffer));
    probe_start("ih");
    probe_u32("sz", size);
    if (size >= 20) {
        probe_hex("h1", q98e_get32(q98e_buffer + 4));
        probe_hex("h2", q98e_get32(q98e_buffer + 8));
        probe_hex("h4", q98e_get32(q98e_buffer + 16));
    }
    probe_end();
    if (size < Q98E_INFO_HEAD + Q98E_INFO_RECORD) {
        return;
    }
    count = (size - Q98E_INFO_HEAD) / Q98E_INFO_RECORD;
    entry = q98e_buffer + Q98E_INFO_HEAD + (count - 1) * Q98E_INFO_RECORD;
    deleted.dwLowDateTime = q98e_get32(entry + 268);
    deleted.dwHighDateTime = q98e_get32(entry + 272);
    q98e_copy(q98e_name, (const char *) entry, sizeof(q98e_name));
    probe_start("tzr");
    probe_u32("n", count);
    probe_u32("ix", q98e_get32(entry + 260));
    probe_u32("sz", q98e_get32(entry + 276));
    /* Seconds from the recorded time to now, by each clock. */
    probe_s32("du", q98e_seconds(&utc, &deleted));
    probe_s32("dl", q98e_seconds(&local, &deleted));
    probe_end();
    probe_start("tzt");
    probe_hex("tl", deleted.dwLowDateTime);
    probe_hex("th", deleted.dwHighDateTime);
    probe_short_text("f", q98e_name);
    probe_end();
}

/* A file's own write time, as FindFirstFileA hands it back, against both clocks now. */
static void q98e_file_time_line(const char *c, const char *pattern)
{
    FILETIME utc;
    FILETIME local;
    HANDLE search = FindFirstFileA(pattern, &q98e_find);

    q98e_now_time(&utc, 0);
    q98e_now_time(&local, 1);
    probe_start("tzf");
    probe_str("c", c);
    if (search == INVALID_HANDLE_VALUE) {
        probe_str("f", "none");
        probe_end();
        return;
    }
    FindClose(search);
    probe_short_text("f", q98e_find.cFileName);
    probe_s32("wu", q98e_seconds(&utc, &q98e_find.ftLastWriteTime));
    probe_s32("wl", q98e_seconds(&local, &q98e_find.ftLastWriteTime));
    probe_end();
}

static void q98e_tz(void)
{
    static TIME_ZONE_INFORMATION saved;
    static TIME_ZONE_INFORMATION moved;
    BOOL set;
    BOOL back;
    DWORD error;
    int restored = 1;
    int bin_made = 0;

    q98e_phase("zone");
    if (q98e_set_zone == NULL || q98e_file_op == NULL) {
        q98e_missing("tz", q98e_set_zone == NULL ? "SetTimeZoneInfo" : "SHFileOperationA");
        return;
    }
    probe_zero(&saved, sizeof(saved));
    GetTimeZoneInformation(&saved);
    q98e_zone_line("start");
    q98e_key_save(Q98E_K_TZ, "tz", HKEY_LOCAL_MACHINE, Q98E_TZ_KEY);
    q98e_key_save(Q98E_K_BBLM, "bblm", HKEY_LOCAL_MACHINE, Q98E_EXPLORER "\\BitBucket");
    q98e_key_save(Q98E_K_BBCU, "bbcu", HKEY_CURRENT_USER, Q98E_EXPLORER "\\BitBucket");
    probe_start("bpre");
    probe_hex("at", GetFileAttributesA(Q98E_BIN));
    probe_end();
    if (q98e_exists(Q98E_BIN)) {
        /* Never another's bin: only one this probe makes is taken apart again. */
        probe_start("bin");
        probe_str("skip", "there");
        probe_end();
        return;
    }
    q98e_tmp_made = !q98e_exists(Q98E_TMP);
    CreateDirectoryA(Q98E_TMP, NULL);
    q98e_remove_tree(Q98E_TZ_WORK, 0);
    CreateDirectoryA(Q98E_TZ_WORK, NULL);
    q98e_join(q98e_path, Q98E_TZ_WORK, "Q98TZ.TXT");
    q98e_write_size(q98e_path, 40, 0);

    /* 150 minutes west, never daylight time: no date the run could fall on moves it. */
    q98e_copy_bytes(&moved, &saved, sizeof(moved));
    moved.Bias = saved.Bias == 150 ? 210 : 150;
    moved.StandardBias = 0;
    moved.DaylightBias = 0;
    moved.StandardDate.wMonth = 0;
    moved.DaylightDate.wMonth = 0;
    q98e_arm();
    set = q98e_set_zone(&moved);
    error = GetLastError();
    probe_start("tzs");
    probe_u32("r", (DWORD) set);
    q98e_err("e", error);
    probe_s32("b", moved.Bias);
    probe_end();
    q98e_zone_line("set");
    q98e_key_diff(Q98E_K_TZ, "set");

    q98e_phase("delete");
    q98e_file_time_line("file", q98e_path);
    q98e_bin_delete("tz", q98e_path);
    bin_made = q98e_exists(Q98E_BIN);
    q98e_info_newest();
    q98e_join(q98e_other, Q98E_BIN, "D*.TXT");
    q98e_file_time_line("dc", q98e_other);

    q98e_phase("restore");
    q98e_arm();
    back = q98e_set_zone(&saved);
    error = GetLastError();
    probe_start("tzb");
    probe_u32("r", (DWORD) back);
    q98e_err("e", error);
    probe_end();
    restored &= q98e_key_restore(Q98E_K_TZ);
    q98e_zone_line("back");
    if (bin_made) {
        restored &= q98e_bin_remove();
    }
    restored &= q98e_key_restore(Q98E_K_BBLM);
    restored &= q98e_key_restore(Q98E_K_BBCU);
    q98e_remove_tree(Q98E_TZ_WORK, 0);
    if (q98e_tmp_made) {
        RemoveDirectoryA(Q98E_TMP);
    }
    restored &= (int) back;
    probe_start("end");
    probe_u32("work", (DWORD) !q98e_exists(Q98E_TZ_WORK));
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- Q98SHLE: Recent, message boxes and the Open box's prompts under Explorer ------------- */

static int q98e_recent_where(void)
{
    void *pidl = NULL;
    DWORD length;

    q98e_recent[0] = '\0';
    if (q98e_special == NULL || q98e_path_of == NULL ||
        q98e_special(NULL, Q98E_CSIDL_RECENT, &pidl) != 0 || pidl == NULL) {
        return 0;
    }
    if (!q98e_path_of(pidl, q98e_recent)) {
        q98e_recent[0] = '\0';
    }
    if (q98e_shfree != NULL) {
        q98e_shfree(pidl);
    }
    length = q98e_length(q98e_recent);
    /* The clear deletes "*.*" in this folder: it must be the Recent folder itself. */
    return length > 9 && lstrcmpiA(q98e_recent + length - 7, "\\Recent") == 0 &&
           q98e_exists(q98e_recent);
}

/* The Recent folder's files; with @p keep, kept as the list later ones are new against. */
static DWORD q98e_recent_scan(int keep, char *fresh)
{
    HANDLE search;
    DWORD count = 0;
    DWORD index;

    if (fresh != NULL) {
        fresh[0] = '\0';
    }
    q98e_join(q98e_file_path, q98e_recent, "*.*");
    search = FindFirstFileA(q98e_file_path, &q98e_find);
    if (search == INVALID_HANDLE_VALUE) {
        if (keep) {
            q98e_recent_count = 0;
        }
        return 0;
    }
    do {
        int known = 0;

        if (q98e_dots(q98e_find.cFileName)) {
            continue;
        }
        if (keep) {
            if (count < 48) {
                q98e_copy(q98e_recent_before[count], q98e_find.cFileName, Q98E_TEXT);
            }
        } else if (fresh != NULL && fresh[0] == '\0') {
            for (index = 0; index < q98e_recent_count && index < 48; index++) {
                if (lstrcmpiA(q98e_recent_before[index], q98e_find.cFileName) == 0) {
                    known = 1;
                }
            }
            if (!known) {
                q98e_copy(fresh, q98e_find.cFileName, Q98E_TEXT);
            }
        }
        count++;
    } while (FindNextFileA(search, &q98e_find));
    FindClose(search);
    if (keep) {
        q98e_recent_count = count;
    }
    return count;
}

/* RecentDocs' value count and MRUList now. */
static DWORD q98e_recent_key(char *mru, DWORD size)
{
    HKEY handle = NULL;
    DWORD values = 0;
    DWORD type = 0;
    DWORD length = size - 1;

    mru[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q98E_EXPLORER "\\RecentDocs", 0, KEY_READ, &handle) !=
        ERROR_SUCCESS) {
        return 0;
    }
    for (values = 0; values < 64; values++) {
        DWORD name_size = sizeof(q98e_name);

        if (RegEnumValueA(handle, values, q98e_name, &name_size, NULL, NULL, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
    }
    if (RegQueryValueExA(handle, "MRUList", NULL, &type, (BYTE *) mru, &length) != ERROR_SUCCESS) {
        mru[0] = '\0';
    }
    mru[size - 1] = '\0';
    RegCloseKey(handle);
    return values;
}

/*
 * One add, timed: whether the link is there when the call returns, and if not,
 * how long after the return it comes (3 s at most); the key at return and then.
 */
static void q98e_recent_add(const char *c, const char *path)
{
    char fresh[Q98E_TEXT];
    char mru[Q98E_TEXT];
    DWORD start;
    DWORD call;
    DWORD waited = 0;
    DWORD values;
    DWORD polls = 0;
    int at_return;

    q98e_recent_scan(1, NULL);
    start = GetTickCount();
    q98e_add_recent(SHARD_PATH, path);
    call = GetTickCount() - start;
    q98e_recent_scan(0, fresh);
    at_return = fresh[0] != '\0';
    values = q98e_recent_key(mru, sizeof(mru));
    probe_start("rec");
    probe_str("c", c);
    probe_u32("el", q98e_tenths(call));
    probe_u32("ret", (DWORD) at_return);
    probe_u32("kn", values);
    probe_short_text("mru", mru[0] != '\0' ? mru : "-");
    probe_end();
    start = GetTickCount();
    while (fresh[0] == '\0' && GetTickCount() - start < Q98E_CHANGE_MS) {
        Sleep(25);
        polls++;
        q98e_recent_scan(0, fresh);
    }
    waited = GetTickCount() - start;
    values = q98e_recent_key(mru, sizeof(mru));
    probe_start("recw");
    probe_str("c", c);
    probe_u32("seen", (DWORD) (fresh[0] != '\0'));
    probe_u32("t", at_return ? 0 : q98e_tenths(waited));
    probe_u32("pl", polls);
    probe_short_text("n", fresh[0] != '\0' ? fresh : "-");
    probe_u32("kn", values);
    probe_short_text("mru", mru[0] != '\0' ? mru : "-");
    probe_end();
}

static void q98e_message_box(const char *c, HWND owner, const char *text)
{
    HANDLE watch;
    DWORD start;
    int answer;

    watch = q98e_watch_start(Q98E_W_BOX);
    start = GetTickCount();
    answer = MessageBoxA(owner, text, "Q98 box", MB_OK);
    start = GetTickCount() - start;
    q98e_watch_stop_now(watch);
    probe_start("mb");
    probe_str("c", c);
    probe_window("own", owner);
    probe_s32("r", answer);
    probe_u32("el", q98e_tenths(start));
    probe_end();
    q98e_seen_lines(c, "box", &q98e_seen[0]);
}

/* The Explorer-style Open (@p save 0) or Save As box, driven by the watcher to its prompt. */
static void q98e_file_box(const char *c, int save)
{
    static Q98eOpenFileName ofn;
    static char file[MAX_PATH];
    HANDLE watch;
    DWORD start;
    DWORD extended = 0;
    BOOL answer;

    if ((save ? q98e_save_box : q98e_open_box) == NULL) {
        q98e_missing("ofn", save ? "GetSaveFileNameA" : "GetOpenFileNameA");
        return;
    }
    probe_zero(&ofn, sizeof(ofn));
    probe_zero(file, sizeof(file));
    if (save) {
        q98e_copy(file, "Q98EDOC.TXT", sizeof(file));
    }
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = q98e_owner;
    ofn.lpstrFilter = "Text Documents\0*.TXT\0All Files\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = Q98E_SHLE_WORK;
    ofn.Flags = Q98E_OFN_EXPLORER | Q98E_OFN_HIDEREADONLY | Q98E_OFN_PATHMUSTEXIST |
                (save ? Q98E_OFN_OVERWRITEPROMPT : Q98E_OFN_FILEMUSTEXIST);
    watch = q98e_watch_start(save ? Q98E_W_SAVE : Q98E_W_OPEN);
    start = GetTickCount();
    answer = save ? q98e_save_box(&ofn) : q98e_open_box(&ofn);
    start = GetTickCount() - start;
    q98e_watch_stop_now(watch);
    if (q98e_box_error != NULL) {
        extended = q98e_box_error();
    }
    probe_start("ofr");
    probe_str("c", c);
    probe_u32("r", (DWORD) answer);
    probe_hex("x", extended);
    probe_u32("el", q98e_bucket(start));
    probe_u32("st", (DWORD) q98e_state);
    probe_u32("gd", q98e_guard_posts);
    probe_end();
    q98e_seen_lines(c, "box", &q98e_seen[0]);
    q98e_seen_lines(c, "prompt", &q98e_seen[1]);
}

static void q98e_shle(void)
{
    static const char box_tags[8][4] = {"o1", "o2", "o3", "o4", "n1", "n2", "n3", "n4"};
    char directory[MAX_PATH];
    DWORD index;
    DWORD start;
    DWORD files;
    int restored = 1;

    q98e_phase("setup");
    q98e_tmp_made = !q98e_exists(Q98E_TMP);
    CreateDirectoryA(Q98E_TMP, NULL);
    q98e_remove_tree(Q98E_SHLE_WORK, 0);
    CreateDirectoryA(Q98E_SHLE_WORK, NULL);
    q98e_write_size(Q98E_SHLE_WORK "\\Q98EDOC.TXT", 30, 0);
    q98e_write_size(Q98E_SHLE_WORK "\\Q98EDOC2.TXT", 30, 0);
    q98e_owner_make(30, 40);

    q98e_phase("recent");
    if (q98e_add_recent == NULL || !q98e_recent_where()) {
        q98e_text_line("rcw", "bad", q98e_recent);
    } else {
        q98e_text_line("rcw", "ok", q98e_recent);
        q98e_key_save(Q98E_K_RDCU, "rd", HKEY_CURRENT_USER, Q98E_EXPLORER "\\RecentDocs");
        probe_start("rcb");
        probe_u32("files", q98e_recent_scan(1, NULL));
        probe_end();
        /* Twice, since it is timed. */
        q98e_recent_add("r1", Q98E_SHLE_WORK "\\Q98EDOC.TXT");
        q98e_recent_add("r2", Q98E_SHLE_WORK "\\Q98EDOC2.TXT");
    }

    q98e_phase("boxes");
    for (index = 0; index < 8; index++) {
        if (q98e_too_late("boxes")) {
            break;
        }
        q98e_message_box(box_tags[index], index < 4 ? q98e_owner : NULL, q98e_box_texts[index % 4]);
        if (index == 3) {
            SetForegroundWindow(q98e_owner);
        }
    }

    q98e_phase("prompts");
    if (!q98e_too_late("prompts")) {
        SetForegroundWindow(q98e_owner);
        q98e_file_box("open", 0);
    }
    if (!q98e_too_late("prompts")) {
        SetForegroundWindow(q98e_owner);
        q98e_file_box("save", 1);
    }

    /* No document: the shell empties Recent (85:111-135); then RecentDocs as it was. */
    q98e_phase("clear");
    if (q98e_add_recent != NULL && q98e_recent[0] != '\0') {
        directory[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, directory);
        SetCurrentDirectoryA(q98e_recent);
        start = GetTickCount();
        q98e_add_recent(SHARD_PATH, NULL);
        files = q98e_recent_scan(0, NULL);
        probe_start("rcl");
        probe_u32("el", q98e_tenths(GetTickCount() - start));
        probe_u32("ret", files);
        probe_end();
        while (files != 0 && GetTickCount() - start < Q98E_CHANGE_MS) {
            Sleep(50);
            files = q98e_recent_scan(0, NULL);
        }
        SetCurrentDirectoryA(directory);
        probe_start("rclw");
        probe_u32("t", q98e_tenths(GetTickCount() - start));
        probe_u32("files", files);
        probe_end();
        q98e_key_diff(Q98E_K_RDCU, "clear");
        restored &= q98e_key_restore(Q98E_K_RDCU);
        restored &= files == 0;
    }
    q98e_owner_drop();
    q98e_remove_tree(Q98E_SHLE_WORK, 0);
    if (q98e_tmp_made) {
        RemoveDirectoryA(Q98E_TMP);
    }
    probe_start("end");
    probe_u32("work", (DWORD) !q98e_exists(Q98E_SHLE_WORK));
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- Q98NOT1-4: a folder window and the changes under it ----------------------------------- */

static int q98e_is_cabinet(HWND window)
{
    char class_name[16];

    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    return IsWindowVisible(window) && lstrcmpA(class_name, "CabinetWClass") == 0;
}

static HWND q98e_cabinet_found;

static BOOL CALLBACK q98e_cabinet_one(HWND window, LPARAM parameter)
{
    DWORD index;

    if (!q98e_is_cabinet(window)) {
        return TRUE;
    }
    if (parameter == 0) {
        if (q98e_before_count < 16) {
            q98e_before_cabinets[q98e_before_count] = window;
            q98e_before_count++;
        }
        return TRUE;
    }
    for (index = 0; index < q98e_before_count; index++) {
        if (q98e_before_cabinets[index] == window) {
            return TRUE;
        }
    }
    q98e_cabinet_found = window;
    return FALSE;
}

static HWND q98e_kid_class_found;
static const char *q98e_kid_class_name;

static BOOL CALLBACK q98e_kid_class_one(HWND window, LPARAM parameter)
{
    char class_name[32];

    (void) parameter;
    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (lstrcmpA(class_name, q98e_kid_class_name) == 0) {
        q98e_kid_class_found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND q98e_kid_class(HWND parent, const char *class_name)
{
    q98e_kid_class_found = NULL;
    q98e_kid_class_name = class_name;
    if (parent != NULL) {
        EnumChildWindows(parent, (WNDENUMPROC) q98e_kid_class_one, 0);
    }
    return q98e_kid_class_found;
}

/* A message to another process's window, given up after a second. */
static DWORD q98e_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;

    *answered = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam,
                                                      SMTO_ABORTIFHUNG, 1000, &result) != 0;
    return result;
}

/*
 * The list's state: its item count, and a CRC of each item's name, and in
 * Details its size and date too, read through probe_shared()'s page.
 */
static DWORD q98e_list_sign(DWORD *count)
{
    BYTE *page = probe_shared();
    static const int columns[3] = {0, 1, 3};
    int answered = 0;
    DWORD crc = 0;
    DWORD item;
    DWORD column;
    DWORD items;

    items = q98e_ask(q98e_listview, Q98E_LVM_GETITEMCOUNT, 0, 0, &answered);
    *count = answered ? items : 0xFFFFFFFFUL;
    if (!answered || page == NULL) {
        return 0;
    }
    for (item = 0; item < items && item < 16; item++) {
        for (column = 0; column < (DWORD) (q98e_report ? 3 : 1); column++) {
            DWORD length;

            /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
            probe_zero(page + Q98E_AT_ITEM, 40);
            q98e_put32(page + Q98E_AT_ITEM + 4, item);
            q98e_put32(page + Q98E_AT_ITEM + 8, (DWORD) columns[column]);
            q98e_put32(page + Q98E_AT_ITEM + 20, (DWORD) (page + Q98E_AT_TEXT));
            q98e_put32(page + Q98E_AT_ITEM + 24, Q98E_TEXT_MAX);
            page[Q98E_AT_TEXT] = 0;
            length = q98e_ask(q98e_listview, Q98E_LVM_GETITEMTEXTA, item,
                              (LPARAM) (page + Q98E_AT_ITEM), &answered);
            page[Q98E_AT_TEXT + Q98E_TEXT_MAX - 1] = 0;
            crc = probe_crc32(crc, page + Q98E_AT_TEXT, q98e_length((char *) page + Q98E_AT_TEXT));
            crc = probe_crc32(crc, &length, sizeof(length));
        }
    }
    return crc;
}

/* The status bar's parts' texts as one CRC, read through probe_shared()'s page. */
static DWORD q98e_status_sign(void)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD parts;
    DWORD part;
    DWORD crc = 0;

    if (page == NULL || q98e_status == NULL) {
        return 0;
    }
    parts = q98e_ask(q98e_status, Q98E_SB_GETPARTS, 8, (LPARAM) (page + Q98E_AT_PARTS), &answered);
    for (part = 0; answered && part < parts && part < 8; part++) {
        page[Q98E_AT_TEXT] = 0;
        q98e_ask(q98e_status, Q98E_SB_GETTEXTA, part, (LPARAM) (page + Q98E_AT_TEXT), &answered);
        page[Q98E_AT_TEXT + Q98E_TEXT_MAX - 1] = 0;
        crc = probe_crc32(crc, page + Q98E_AT_TEXT, q98e_length((char *) page + Q98E_AT_TEXT));
    }
    return crc;
}

/* Each part of the status bar in full: the free space comes past PROBESH's 24 characters. */
static void q98e_status_lines(const char *at)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD parts = 0;
    DWORD part;

    if (page != NULL && q98e_status != NULL) {
        parts =
            q98e_ask(q98e_status, Q98E_SB_GETPARTS, 8, (LPARAM) (page + Q98E_AT_PARTS), &answered);
    }
    probe_start("sb");
    probe_str("at", at);
    probe_u32("found", (DWORD) (q98e_status != NULL));
    probe_u32("n", answered ? parts : 0);
    probe_end();
    for (part = 0; answered && part < parts && part < 8; part++) {
        page[Q98E_AT_TEXT] = 0;
        q98e_ask(q98e_status, Q98E_SB_GETTEXTA, part, (LPARAM) (page + Q98E_AT_TEXT), &answered);
        page[Q98E_AT_TEXT + Q98E_TEXT_MAX - 1] = 0;
        probe_start("sbt");
        probe_str("at", at);
        probe_u32("i", part);
        probe_s32("x", (long) q98e_get32(page + Q98E_AT_PARTS + 4 * part));
        probe_end();
        q98e_long_text("sbtt", at, part, (const char *) page + Q98E_AT_TEXT);
    }
}

/* The window's own title, WM_GETTEXT being carried between processes, as a CRC and a text. */
static DWORD q98e_title_sign(char *title, DWORD size)
{
    DWORD length = 0;

    title[0] = '\0';
    if (q98e_cabinet == NULL || !IsWindow(q98e_cabinet)) {
        return 0xFFFFFFFFUL;
    }
    SendMessageTimeoutA(q98e_cabinet, WM_GETTEXT, size, (LPARAM) title, SMTO_ABORTIFHUNG, 1000,
                        &length);
    title[size - 1] = '\0';
    return probe_crc32(IsWindowVisible(q98e_cabinet) ? 1 : 2, title, q98e_length(title));
}

#define Q98E_SIGN_LIST 1
#define Q98E_SIGN_STATUS 2
#define Q98E_SIGN_TITLE 3

static DWORD q98e_sign(int kind, DWORD *count)
{
    char title[64];

    *count = 0;
    if (kind == Q98E_SIGN_STATUS) {
        return q98e_status_sign();
    }
    if (kind == Q98E_SIGN_TITLE) {
        return q98e_title_sign(title, sizeof(title));
    }
    return q98e_list_sign(count);
}

/*
 * After a change: the list (or status bar, or title) read every 50 ms until it
 * differs from @p before, 3 s at most; one line saying whether and when.
 */
static void q98e_wait(const char *c, const char *how, int kind, DWORD before, DWORD before_count)
{
    DWORD start = GetTickCount();
    DWORD sign = before;
    DWORD count = before_count;
    DWORD polls = 0;
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(Q98E_LIST_POLL_MS);
        polls++;
        sign = q98e_sign(kind, &count);
    } while (sign == before && GetTickCount() - start < Q98E_CHANGE_MS);
    probe_start("chg");
    probe_str("c", c);
    probe_str("how", how);
    probe_u32("seen", (DWORD) (sign != before));
    probe_u32("t", q98e_tenths(GetTickCount() - start));
    probe_u32("pl", polls);
    if (kind == Q98E_SIGN_LIST) {
        probe_s32("n0", (long) before_count);
        probe_s32("n1", (long) count);
    }
    probe_end();
}

static void q98e_notify_path(LONG event, const char *one, const char *two)
{
    if (q98e_notify != NULL) {
        q98e_notify(event, Q98E_SHCNF_PATH, one, two);
    }
}

/* Opens @p folder in a window of Explorer's, waits for its list to show @p items, in Details. */
static int q98e_folder_open(const char *folder, DWORD items)
{
    DWORD start;
    DWORD answer = 0;
    DWORD count = 0xFFFFFFFFUL;
    int answered = 0;
    DWORD style;
    long headers = -1;
    HWND header;
    char title[64];

    q98e_before_count = 0;
    EnumWindows((WNDENUMPROC) q98e_cabinet_one, 0);
    q98e_cabinet = NULL;
    q98e_listview = NULL;
    q98e_status = NULL;
    q98e_report = 0;
    start = GetTickCount();
    if (q98e_execute != NULL) {
        answer = (DWORD) q98e_execute(NULL, "open", folder, NULL, NULL, SW_SHOWNORMAL);
    }
    while (q98e_cabinet == NULL && GetTickCount() - start < Q98E_OPEN_MS) {
        q98e_pump(100);
        q98e_cabinet_found = NULL;
        EnumWindows((WNDENUMPROC) q98e_cabinet_one, 1);
        q98e_cabinet = q98e_cabinet_found;
    }
    while (q98e_cabinet != NULL && count != items && GetTickCount() - start < Q98E_OPEN_MS) {
        q98e_pump(100);
        q98e_listview = q98e_kid_class(q98e_cabinet, "SysListView32");
        if (q98e_listview != NULL) {
            q98e_list_sign(&count);
        }
    }
    probe_start("fo");
    probe_u32("ok", (DWORD) (answer > 32));
    probe_u32("w", (DWORD) (q98e_cabinet != NULL));
    probe_u32("lv", (DWORD) (q98e_listview != NULL));
    probe_s32("n", (long) count);
    probe_u32("el", q98e_bucket(GetTickCount() - start));
    probe_end();
    if (q98e_listview == NULL) {
        return 0;
    }
    q98e_status = q98e_kid_class(q98e_cabinet, "msctls_statusbar32");
    /* View, Details, as the menu sends it. */
    PostMessageA(q98e_cabinet, WM_COMMAND, Q98E_VIEW_DETAILS, 0);
    start = GetTickCount();
    do {
        q98e_pump(100);
        style = (DWORD) GetWindowLongA(q98e_listview, GWL_STYLE);
    } while ((style & 3) != 1 && GetTickCount() - start < 2000);
    q98e_report = (style & 3) == 1;
    /* Should the view have made its list again for Details, the new one is read from here. */
    q98e_listview = q98e_kid_class(q98e_cabinet, "SysListView32");
    header = q98e_kid_class(q98e_listview, "SysHeader32");
    if (header != NULL) {
        headers = (long) q98e_ask(header, Q98E_HDM_GETITEMCOUNT, 0, 0, &answered);
        if (!answered) {
            headers = -2;
        }
    }
    q98e_title_sign(title, sizeof(title));
    probe_start("vw");
    probe_u32("v", style & 3);
    probe_s32("hd", headers);
    probe_u32("sb", (DWORD) (q98e_status != NULL));
    probe_short_text("tt", title);
    probe_end();
    return 1;
}

static void q98e_folder_close(void)
{
    if (q98e_cabinet != NULL && IsWindow(q98e_cabinet)) {
        PostMessageA(q98e_cabinet, WM_CLOSE, 0, 0);
        q98e_pump(500);
    }
    probe_start("fc");
    probe_u32("left", (DWORD) (q98e_cabinet != NULL && IsWindow(q98e_cabinet)));
    probe_end();
    q98e_cabinet = NULL;
    q98e_listview = NULL;
    q98e_status = NULL;
}

/* A folder of the entry's own with A.TXT, B.TXT and C.TXT, 100 bytes each. */
static void q98e_fixture(const char *folder)
{
    static const char *const names[3] = {"A.TXT", "B.TXT", "C.TXT"};
    DWORD made = 0;
    DWORD index;

    q98e_tmp_made = !q98e_exists(Q98E_TMP);
    CreateDirectoryA(Q98E_TMP, NULL);
    q98e_remove_tree(folder, 0);
    CreateDirectoryA(folder, NULL);
    for (index = 0; index < 3; index++) {
        q98e_join(q98e_path, folder, names[index]);
        made += (DWORD) q98e_write_size(q98e_path, 100, 0);
    }
    probe_start("fix");
    probe_u32("dir", (DWORD) q98e_exists(folder));
    probe_u32("files", made);
    probe_end();
}

static int q98e_fixture_drop(const char *folder, const char *other)
{
    int gone;

    q98e_remove_tree(folder, 0);
    if (other != NULL) {
        q98e_remove_tree(other, 0);
    }
    gone = !q98e_exists(folder) && (other == NULL || !q98e_exists(other));
    if (q98e_tmp_made) {
        RemoveDirectoryA(Q98E_TMP);
    }
    probe_start("end");
    probe_u32("restored", (DWORD) gone);
    probe_end();
    probe_check(gone, "folder_removed");
    return gone;
}

/*
 * The six changes, each followed by SHChangeNotify when @p notify: a file
 * made, grown past a kilobyte, renamed, hidden, a folder made, the file
 * deleted.
 */
static void q98e_six_changes(const char *folder, int notify)
{
    const char *how = notify ? "notify" : "plain";
    DWORD count;
    DWORD sign;

    q98e_join(q98e_path, folder, "NEW.TXT");
    sign = q98e_list_sign(&count);
    q98e_write_size(q98e_path, 10, 0);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_CREATE, q98e_path, NULL);
    }
    q98e_wait("create", how, Q98E_SIGN_LIST, sign, count);

    q98e_join(q98e_path, folder, "A.TXT");
    sign = q98e_list_sign(&count);
    q98e_write_size(q98e_path, 2900, 1);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_UPDATEITEM, q98e_path, NULL);
    }
    q98e_wait("write", how, Q98E_SIGN_LIST, sign, count);

    q98e_join(q98e_path, folder, "B.TXT");
    q98e_join(q98e_other, folder, "B2.TXT");
    sign = q98e_list_sign(&count);
    MoveFileA(q98e_path, q98e_other);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_RENAMEITEM, q98e_path, q98e_other);
    }
    q98e_wait("rename", how, Q98E_SIGN_LIST, sign, count);

    q98e_join(q98e_path, folder, "C.TXT");
    sign = q98e_list_sign(&count);
    SetFileAttributesA(q98e_path, FILE_ATTRIBUTE_HIDDEN);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_ATTRIBUTES, q98e_path, NULL);
    }
    q98e_wait("hide", how, Q98E_SIGN_LIST, sign, count);

    if (q98e_too_late("mkdir")) {
        return;
    }
    q98e_join(q98e_path, folder, "SUB");
    sign = q98e_list_sign(&count);
    CreateDirectoryA(q98e_path, NULL);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_MKDIR, q98e_path, NULL);
    }
    q98e_wait("mkdir", how, Q98E_SIGN_LIST, sign, count);

    if (q98e_too_late("delete")) {
        return;
    }
    q98e_join(q98e_path, folder, "NEW.TXT");
    sign = q98e_list_sign(&count);
    DeleteFileA(q98e_path);
    if (notify) {
        q98e_notify_path(Q98E_SHCNE_DELETE, q98e_path, NULL);
    }
    q98e_wait("delete", how, Q98E_SIGN_LIST, sign, count);
}

#define Q98E_N1 "C:\\W95T\\TMP\\Q98N1"
#define Q98E_N2 "C:\\W95T\\TMP\\Q98N2"
#define Q98E_N3 "C:\\W95T\\TMP\\Q98N3"
#define Q98E_N4 "C:\\W95T\\TMP\\Q98N4"
#define Q98E_N4R "C:\\W95T\\TMP\\Q98N4R"

/* NOT1: the changes with no notification, then F5 with the window in front. */
static void q98e_not1(void)
{
    DWORD count;
    DWORD sign;
    const char *how = "cmd";

    q98e_phase("open");
    q98e_fixture(Q98E_N1);
    if (q98e_folder_open(Q98E_N1, 3)) {
        q98e_phase("plain");
        q98e_six_changes(Q98E_N1, 0);
        if (!q98e_too_late("f5")) {
            q98e_phase("f5");
            sign = q98e_list_sign(&count);
            SetForegroundWindow(q98e_cabinet);
            q98e_pump(150);
            if (GetForegroundWindow() == q98e_cabinet) {
                keybd_event(VK_F5, Q98E_F5_SCAN, 0, 0);
                keybd_event(VK_F5, Q98E_F5_SCAN, KEYEVENTF_KEYUP, 0);
                how = "key";
            } else {
                /* Not in front: Refresh's own command, which F5 stands for. */
                PostMessageA(q98e_cabinet, WM_COMMAND, Q98E_REFRESH, 0);
            }
            q98e_wait("f5", how, Q98E_SIGN_LIST, sign, count);
        }
    }
    q98e_folder_close();
    q98e_fixture_drop(Q98E_N1, NULL);
}

/* A child of this program: one file made in NOT2's folder, then SHChangeNotify for role 2. */
static void q98e_kid(DWORD role)
{
    HMODULE shell;
    Q98eChangeNotify notify = NULL;

    q98e_join(q98e_path, Q98E_N2, role == 2 ? "KID2.TXT" : "KID1.TXT");
    q98e_write_size(q98e_path, 10, 0);
    if (role == 2) {
        shell = LoadLibraryA("SHELL32.DLL");
        if (shell != NULL) {
            notify = (Q98eChangeNotify) GetProcAddress(shell, "SHChangeNotify");
        }
        if (notify != NULL) {
            notify(Q98E_SHCNE_CREATE, Q98E_SHCNF_PATH, q98e_path, NULL);
        }
    }
    ExitProcess(Q98E_CODE | role | (q98e_exists(q98e_path) ? 0x10 : 0));
}

static void q98e_kid_case(DWORD role, const char *c)
{
    PROCESS_INFORMATION process;
    char arguments[32];
    DWORD count;
    DWORD sign;
    DWORD code = 0;
    DWORD waited;
    BOOL spawned;

    q98e_copy(arguments, "/notify2 " Q98E_KID_WORD " 1", sizeof(arguments));
    arguments[q98e_length(arguments) - 1] = (char) ('0' + role);
    sign = q98e_list_sign(&count);
    spawned = probe_spawn_self(arguments, &process);
    waited = WAIT_TIMEOUT;
    if (spawned) {
        waited = WaitForSingleObject(process.hProcess, 3000);
        if (waited != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", c);
    probe_u32("spawned", (DWORD) spawned);
    probe_u32("w", waited);
    probe_hex("code", code);
    probe_end();
    q98e_wait(c, role == 2 ? "notify" : "plain", Q98E_SIGN_LIST, sign, count);
}

/* NOT2: the changes each with SHChangeNotify, then a child's file, without and with it. */
static void q98e_not2(void)
{
    q98e_phase("open");
    q98e_fixture(Q98E_N2);
    if (q98e_folder_open(Q98E_N2, 3)) {
        q98e_phase("notify");
        q98e_six_changes(Q98E_N2, 1);
        if (!q98e_too_late("kids")) {
            q98e_phase("kids");
            q98e_kid_case(1, "kid");
            q98e_kid_case(2, "kidn");
        }
    }
    q98e_folder_close();
    q98e_fixture_drop(Q98E_N2, NULL);
}

static void q98e_free_line(const char *at)
{
    DWORD sectors = 0;
    DWORD bytes = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;

    GetDiskFreeSpaceA("C:\\", &sectors, &bytes, &free_clusters, &clusters);
    probe_start("df");
    probe_str("at", at);
    probe_u32("spc", sectors);
    probe_u32("bps", bytes);
    probe_u32("fc", free_clusters);
    probe_end();
}

/* NOT3: the window inactive, then minimized and restored, then 1 MB and the free space. */
static void q98e_not3(void)
{
    DWORD count;
    DWORD sign;

    q98e_phase("open");
    q98e_fixture(Q98E_N3);
    if (q98e_folder_open(Q98E_N3, 3)) {
        q98e_phase("inactive");
        q98e_owner_make(380, 300);
        probe_start("act");
        probe_str("fg", GetForegroundWindow() == q98e_owner     ? "ow"
                        : GetForegroundWindow() == q98e_cabinet ? "cab"
                                                                : "other");
        probe_end();
        q98e_join(q98e_path, Q98E_N3, "IN1.TXT");
        sign = q98e_list_sign(&count);
        q98e_write_size(q98e_path, 10, 0);
        q98e_wait("inact", "plain", Q98E_SIGN_LIST, sign, count);
        q98e_join(q98e_path, Q98E_N3, "IN2.TXT");
        sign = q98e_list_sign(&count);
        q98e_write_size(q98e_path, 10, 0);
        q98e_notify_path(Q98E_SHCNE_CREATE, q98e_path, NULL);
        q98e_wait("inact", "notify", Q98E_SIGN_LIST, sign, count);

        q98e_phase("minimized");
        /* As its system menu would, posted, so that a busy Explorer cannot hold this thread. */
        PostMessageA(q98e_cabinet, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        q98e_pump(500);
        probe_start("min");
        probe_u32("ic", (DWORD) (IsIconic(q98e_cabinet) != 0));
        probe_end();
        q98e_join(q98e_path, Q98E_N3, "MIN1.TXT");
        sign = q98e_list_sign(&count);
        q98e_write_size(q98e_path, 10, 0);
        q98e_notify_path(Q98E_SHCNE_CREATE, q98e_path, NULL);
        q98e_wait("min", "notify", Q98E_SIGN_LIST, sign, count);
        PostMessageA(q98e_cabinet, WM_SYSCOMMAND, SC_RESTORE, 0);
        /* Against the list as it was before the file came, what the restore brings. */
        q98e_wait("restore", "show", Q98E_SIGN_LIST, sign, count);
        probe_start("min");
        probe_u32("ic", (DWORD) (IsIconic(q98e_cabinet) != 0));
        probe_end();

        if (!q98e_too_late("free")) {
            q98e_phase("free");
            SetForegroundWindow(q98e_cabinet);
            q98e_pump(300);
            q98e_free_line("before");
            q98e_status_lines("sb0");
            q98e_join(q98e_path, Q98E_N3, "BIG.BIN");
            sign = q98e_status_sign();
            q98e_write_size(q98e_path, 1048576UL, 0);
            q98e_free_line("after");
            q98e_wait("free", "plain", Q98E_SIGN_STATUS, sign, 0);
            q98e_status_lines("sb1");
            sign = q98e_status_sign();
            q98e_notify_path(Q98E_SHCNE_FREESPACE, "C:\\", NULL);
            q98e_wait("free", "notify", Q98E_SIGN_STATUS, sign, 0);
            q98e_status_lines("sb2");
        }
        q98e_owner_drop();
    }
    q98e_folder_close();
    q98e_fixture_drop(Q98E_N3, NULL);
}

static void q98e_title_line(const char *at)
{
    char title[64];
    DWORD sign = q98e_title_sign(title, sizeof(title));

    probe_start("tt");
    probe_str("at", at);
    probe_u32("w", (DWORD) (sign != 0xFFFFFFFFUL));
    probe_u32("v", (DWORD) (q98e_cabinet != NULL && IsWindowVisible(q98e_cabinet)));
    probe_short_text("t", title[0] != '\0' ? title : "-");
    probe_end();
}

/* NOT4: the open folder renamed, then deleted, each without and with SHChangeNotify. */
static void q98e_not4(void)
{
    DWORD sign;
    BOOL done;
    DWORD error;
    char title[64];
    const char *now = Q98E_N4;

    q98e_phase("open");
    q98e_fixture(Q98E_N4);
    q98e_remove_tree(Q98E_N4R, 0);
    if (q98e_folder_open(Q98E_N4, 3)) {
        q98e_title_line("open");
        q98e_phase("rename");
        sign = q98e_title_sign(title, sizeof(title));
        q98e_arm();
        done = MoveFileA(Q98E_N4, Q98E_N4R);
        error = GetLastError();
        probe_start("mv");
        probe_u32("r", (DWORD) done);
        q98e_err("e", error);
        probe_end();
        if (done) {
            now = Q98E_N4R;
        }
        q98e_wait("ren", "plain", Q98E_SIGN_TITLE, sign, 0);
        q98e_title_line("ren");
        sign = q98e_title_sign(title, sizeof(title));
        q98e_notify_path(Q98E_SHCNE_RENAMEFOLDER, Q98E_N4, Q98E_N4R);
        q98e_wait("ren", "notify", Q98E_SIGN_TITLE, sign, 0);
        q98e_title_line("renn");

        if (!q98e_too_late("rmdir")) {
            q98e_phase("rmdir");
            q98e_join(q98e_path, now, "A.TXT");
            DeleteFileA(q98e_path);
            q98e_join(q98e_path, now, "B.TXT");
            DeleteFileA(q98e_path);
            q98e_join(q98e_path, now, "C.TXT");
            DeleteFileA(q98e_path);
            sign = q98e_title_sign(title, sizeof(title));
            q98e_arm();
            done = RemoveDirectoryA(now);
            error = GetLastError();
            probe_start("rd");
            probe_u32("r", (DWORD) done);
            q98e_err("e", error);
            probe_end();
            q98e_wait("rmdir", "plain", Q98E_SIGN_TITLE, sign, 0);
            q98e_title_line("rmdir");
            sign = q98e_title_sign(title, sizeof(title));
            q98e_notify_path(Q98E_SHCNE_RMDIR, now, NULL);
            q98e_wait("rmdir", "notify", Q98E_SIGN_TITLE, sign, 0);
            q98e_title_line("rmdirn");
        }
    }
    q98e_folder_close();
    q98e_fixture_drop(Q98E_N4, Q98E_N4R);
}

/* ---- the entry ------------------------------------------------------------------------------ */

/* One mode a line: the first word the command line holds wins. */
/* clang-format off */
static const Q98eMode q98e_modes[6] = {
    {"/tz", Q98E_TZ_ID, 0, q98e_tz},
    {"/explorer", Q98E_SHLE_ID, 1, q98e_shle},
    {"/notify1", "Q98NOT1", 1, q98e_not1},
    {"/notify2", "Q98NOT2", 1, q98e_not2},
    {"/notify3", "Q98NOT3", 1, q98e_not3},
    {"/notify4", "Q98NOT4", 1, q98e_not4},
};
/* clang-format on */

void w95t_entry(void)
{
    const Q98eMode *mode = &q98e_modes[0];
    char depth[8];
    DWORD index;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q98e_started = GetTickCount();
    q98e_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q98E_KID_WORD)) {
        q98e_kid(probe_argument_hex(Q98E_KID_WORD));
    }
    probe_zero(depth, sizeof(depth));
    /* Never one entry inside another, should a shell call start this program again. */
    if (GetEnvironmentVariableA(Q98E_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q98E_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q98E_DEPTH, "1");
    for (index = 0; index < sizeof(q98e_modes) / sizeof(q98e_modes[0]); index++) {
        if (probe_has_argument(q98e_modes[index].word)) {
            mode = &q98e_modes[index];
            break;
        }
    }
    q98e_id = mode->id;
    probe_begin(q98e_id);
    probe_in_init(q98e_id);
    probe_env("start");
    if (mode->explorer && FindWindowA("Shell_TrayWnd", NULL) == NULL) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
    } else if (q98e_marker()) {
        q98e_bind();
        mode->run();
    }
    q98e_phase_end();
    probe_env("end");
    probe_finish();
}
