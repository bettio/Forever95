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
 * The Recycle Bin and the Recent folder as Windows 95's SHELL32 keeps them,
 * past what Q85SHL2 saw, for the folders group's bin, its Documents and the
 * classes its registry starts from. Two entries share this program, both among
 * the programs that change system state, each with its own trace and every
 * phase announced on a "phase" line:
 *
 *   Q98SHL3 (/bin), all in one process, since what the shell knows of the bin
 *     may last the whole boot:
 *     - classes: HKEY_CLASSES_ROOT's Folder, Directory and Drive, and the
 *       bin's own CLSID, key by key with every value, read only;
 *     - sizes: files of 0, 40,000 and 100,000 bytes deleted into the bin one
 *       call each, on C: and on the second fixed disk (D:, a FAT12 volume of
 *       512-byte clusters), INFO's header and newest record after each, with
 *       GetDiskFreeSpaceA's own cluster beside them;
 *     - boxes: SHFileOperationA without FOF_SILENT and FOF_NOCONFIRMATION, for
 *       one file and for two with an owner, one file with none, and twelve
 *       files with the confirmation off: every window the call brings up
 *       (the confirmation, the progress), whose it is, where, when it came
 *       and went, its texts and buttons; each confirmation is answered Yes;
 *     - empty: Empty Recycle Bin through the bin's own context menu
 *       (SHGetDesktopFolder, the bin's pidl, IContextMenu), Windows 95 having
 *       no SHEmptyRecycleBin: the menu's items and verbs, the box, and what is
 *       left of C:\RECYCLED and D:\RECYCLED;
 *     - again: one delete after the Empty, for the index INFO goes on from;
 *     the bin's DefaultIcon values are read after the first delete, the Empty
 *     and the last delete. At the end C:\RECYCLED and D:\RECYCLED are removed
 *     and the DefaultIcon and BitBucket keys put back value for value. Only
 *     when neither bin is there to begin with: this program never takes apart
 *     a bin it did not make.
 *   Q98SHL4 (/recent): SHAddToRecentDocs with SHARD_PATH for two Readme.txt
 *     from two folders, for documents of five temporary classes (an open
 *     verb, only a print verb, no verb, an extension without a class, a class
 *     never made), then for 25 documents, which is past the list's cap: after
 *     each add, the links that came and went, the RecentDocs values and
 *     MRUList; then SHAddToRecentDocs with no document, which empties the
 *     folder, and the folder's files (bytes, attributes, times), RecentDocs
 *     (HKEY_CURRENT_USER and HKEY_LOCAL_MACHINE) and the classes put back as
 *     they were (Q85SHL2.C:20-26).
 *
 * Every SHELL32 call is taken with GetProcAddress, SHFree by its ordinal, so
 * the program starts where SHELL32 lacks them and says what it missed. The
 * bin's boxes are read by a watcher thread, which only records; this thread
 * writes every line once the call has returned.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"

#define Q98S_BIN_ID "Q98SHL3"
#define Q98S_RECENT_ID "Q98SHL4"
#define Q98S_RECENT_WORD "/recent"
#define Q98S_DEPTH "Q98SDEPTH"
#define Q98S_CODE 0x98000000UL
#define Q98S_SENTINEL 0x9898UL
#define Q98S_KEPT 0xC0DEC0DEUL
#define Q98S_TMP "C:\\W95T\\TMP"
#define Q98S_WORK "C:\\W95T\\TMP\\Q98B"
#define Q98S_DWORK "\\Q98B"
#define Q98S_RWORK "C:\\W95T\\TMP\\Q98R"
#define Q98S_TEXT 64

/* Past this a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q98S_LATE_MS 28000

/* The watcher's round, when it reads a new window, and when it gives up on one. */
#define Q98S_POLL_MS 20
#define Q98S_READ_POLLS 3
#define Q98S_QUIET_POLLS 50
#define Q98S_BOX_POLLS 200
#define Q98S_BOXES 12
#define Q98S_OWNER_CLASS "W95T_Q98S"

#define Q98S_EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define Q98S_BIN_CLSID "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}"

/* ---- Windows 95's shell names, which the 1994 headers predate --------------- */

#ifndef FO_DELETE
#define FO_DELETE 0x0003
#define FOF_SILENT 0x0004
#define FOF_NOCONFIRMATION 0x0010
#define FOF_ALLOWUNDO 0x0040
#endif
#ifndef SHARD_PATH
#define SHARD_PATH 0x00000002
#endif
#define Q98S_CSIDL_BITBUCKET 0x000A
#define Q98S_CSIDL_RECENT 0x0008
#define Q98S_CMF_NORMAL 0x00000000
#define Q98S_GCS_VERBA 0x00000000

/* SHFILEOPSTRUCTA, byte-packed in Windows 95's SHELL32 (Q85SHL2.C:189-199). */
#define Q98S_OP_SIZE 30
#define Q98S_OP_OWNER 0
#define Q98S_OP_FUNC 4
#define Q98S_OP_FROM 8
#define Q98S_OP_FLAGS 16
#define Q98S_OP_ABORTED 18
#define Q98S_OP_MAPPINGS 22

/* INFO: a 20-byte header, then 280-byte records (85:161-174). */
#define Q98S_INFO_HEAD 20
#define Q98S_INFO_RECORD 280

typedef struct Q98sGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} Q98sGuid;

/* CMINVOKECOMMANDINFO as Windows 95 has it. */
typedef struct Q98sInvoke
{
    DWORD cbSize;
    DWORD fMask;
    HWND hwnd;
    LPCSTR lpVerb;
    LPCSTR lpParameters;
    LPCSTR lpDirectory;
    int nShow;
    DWORD dwHotKey;
    HANDLE hIcon;
} Q98sInvoke;

typedef LONG(WINAPI *Q98sSpecialFolder)(HWND owner, int folder, void **pidl);
typedef BOOL(WINAPI *Q98sPathFromList)(const void *pidl, LPSTR path);
typedef void(WINAPI *Q98sFree)(void *block);
typedef void(WINAPI *Q98sAddRecent)(UINT flags, LPCVOID item);
typedef int(WINAPI *Q98sFileOperation)(void *operation);
typedef LONG(WINAPI *Q98sDesktopFolder)(void **folder);
typedef ULONG(WINAPI *Q98sRelease)(void *self);
typedef LONG(WINAPI *Q98sUiObject)(void *self, HWND owner, UINT count, const void **items,
                                   const Q98sGuid *iid, UINT *reserved, void **out);
typedef LONG(WINAPI *Q98sQueryMenu)(void *self, HMENU menu, UINT index, UINT first, UINT last,
                                    UINT flags);
typedef LONG(WINAPI *Q98sInvokeCommand)(void *self, Q98sInvoke *info);
typedef LONG(WINAPI *Q98sCommandString)(void *self, UINT command, UINT type, UINT *reserved,
                                        LPSTR name, UINT size);

typedef struct Q98sBind
{
    FARPROC *slot;
    const char *name;
    WORD ordinal;
    const char *label;
} Q98sBind;

/* A value's data, with room after it for a terminator the registry may not write. */
#define Q98S_DATA 384

typedef struct Q98sValue
{
    char name[Q98S_TEXT];
    DWORD type;
    DWORD size;
    BYTE data[Q98S_DATA + 4];
} Q98sValue;

typedef struct Q98sKey
{
    const char *tag;
    HKEY root;
    const char *path;
    int saved;
    int existed;
    int complete;
    DWORD count;
    Q98sValue values[32];
} Q98sKey;

typedef struct Q98sSaved
{
    char name[MAX_PATH];
    DWORD attributes;
    FILETIME made;
    FILETIME used;
    FILETIME written;
    DWORD size;
    BYTE data[4096];
} Q98sSaved;

/* A window the watcher saw come up while a case's call ran. */
typedef struct Q98sBox
{
    HWND window;
    HWND owner;
    HWND yes;
    DWORD first;
    DWORD gone;
    DWORD polls;
    DWORD answer;
    DWORD read;
    DWORD kids;
    DWORD buttons;
    long ids[4];
    RECT rect;
    RECT rect_read;
    char class_name[24];
    char title[64];
    char text[128];
    char kinds[16];
} Q98sBox;

/* A temporary class: its extension, class name, description, verb and command. */
typedef struct Q98sClass
{
    const char *tag;
    const char *extension;
    const char *class_name;
    const char *description;
    const char *verb_key;
    const char *command;
    const char *document;
} Q98sClass;

/* The keys put back afterwards, by slot. */
#define Q98S_K_BBLM 0
#define Q98S_K_BBCU 1
#define Q98S_K_ICON 2
#define Q98S_K_RDCU 3
#define Q98S_K_RDLM 4
#define Q98S_KEYS 5

/* ---- tables ------------------------------------------------------------------- */

static Q98sSpecialFolder q98s_special;
static Q98sPathFromList q98s_path_of;
static Q98sFree q98s_shfree;
static Q98sAddRecent q98s_add_recent;
static Q98sFileOperation q98s_file_op;
static Q98sDesktopFolder q98s_desktop_folder;

/* SHELL32 as Windows 95 numbers it; SHFree has no name there. */
static const Q98sBind q98s_binds[6] = {
    {(FARPROC *) &q98s_special, "SHGetSpecialFolderLocation", 223, "SHGetSpecialFolderLoc"},
    {(FARPROC *) &q98s_path_of, "SHGetPathFromIDListA", 222, "SHGetPathFromIDListA"},
    {(FARPROC *) &q98s_shfree, NULL, 195, "#195"},
    {(FARPROC *) &q98s_add_recent, "SHAddToRecentDocs", 206, "SHAddToRecentDocs"},
    {(FARPROC *) &q98s_file_op, "SHFileOperationA", 212, "SHFileOperationA"},
    {(FARPROC *) &q98s_desktop_folder, "SHGetDesktopFolder", 216, "SHGetDesktopFolder"},
};

/* IID_IContextMenu. */
static const Q98sGuid q98s_iid_menu = {0x000214E4UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/*
 * The temporary classes: an open verb; only a print verb; a described class
 * with no verb at all; an extension with no class; an extension naming a class
 * that is never made.
 */
static const Q98sClass q98s_classes[5] = {
    {"open", ".q9a", "Q98A.Doc", "Q98 A Document", "Q98A.Doc\\shell\\open\\command",
     "C:\\WINDOWS\\NOTEPAD.EXE %1", "Q98A.Q9A"},
    {"print", ".q9b", "Q98B.Doc", "Q98 B Document", "Q98B.Doc\\shell\\print\\command",
     "C:\\WINDOWS\\NOTEPAD.EXE /p %1", "Q98B.Q9B"},
    {"noverb", ".q9c", "Q98C.Doc", "Q98 C Document", NULL, NULL, "Q98C.Q9C"},
    {"noclass", ".q9d", NULL, NULL, NULL, NULL, "Q98D.Q9D"},
    {"nokey", ".q9e", "Q98E.Doc", NULL, NULL, NULL, "Q98E.Q9E"},
};

/* The sizes deleted on each disk, one call each. */
static const DWORD q98s_sizes[3] = {0, 40000, 100000};
static const char *const q98s_size_names[3] = {"Z0.TXT", "Z40.TXT", "Z100.TXT"};
static const char *const q98s_size_tags[3] = {"z0", "z40", "z100"};

/* ---- state -------------------------------------------------------------------- */

static const char *q98s_id = Q98S_BIN_ID;
static HINSTANCE q98s_instance;
static HMODULE q98s_shell;
static DWORD q98s_started;
static const char *q98s_phase_name;
static DWORD q98s_phase_start;
static char q98s_text[Q98S_TEXT];
static char q98s_name[Q98S_TEXT];
static char q98s_path[MAX_PATH];
static char q98s_other[MAX_PATH];
static char q98s_second;
static int q98s_tmp_made;

static Q98sKey q98s_keys[Q98S_KEYS];
static Q98sValue q98s_now;
static BYTE q98s_seen[64];
static char q98s_names[64][Q98S_TEXT];

static BYTE q98s_buffer[8192];
static BYTE q98s_fill[4096];
static char q98s_list[MAX_PATH * 12 + 2];
static char q98s_tree_path[3][MAX_PATH];
static char q98s_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA q98s_tree_find[3];
static WIN32_FIND_DATAA q98s_find;

#define Q98S_TREE_KEYS 48
static char q98s_tree_keys[Q98S_TREE_KEYS][MAX_PATH];
static long q98s_tree_up[Q98S_TREE_KEYS];
static DWORD q98s_tree_depth[Q98S_TREE_KEYS];
static BYTE q98s_value_data[1024];
static char q98s_value_name[Q98S_TEXT];

static HWND q98s_owner;
static Q98sBox q98s_boxes[Q98S_BOXES];
static volatile DWORD q98s_box_count;
static volatile LONG q98s_watch_stop;
static DWORD q98s_watch_began;
static int q98s_watch_yes;
static DWORD q98s_watch_give_up;

static char q98s_recent[MAX_PATH];
static Q98sSaved q98s_saved[16];
static DWORD q98s_saved_count;
static int q98s_saved_complete;
static char q98s_file_path[MAX_PATH];
static char q98s_before[48][Q98S_TEXT];
static DWORD q98s_before_count;
static char q98s_after[48][Q98S_TEXT];
static DWORD q98s_after_count;
static char q98s_mru[Q98S_TEXT];
static int q98s_classes_made;

/* ---- helpers --------------------------------------------------------------------- */

static void q98s_arm(void)
{
    SetLastError(Q98S_SENTINEL);
}

static void q98s_err(const char *key, DWORD error)
{
    if (error == Q98S_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q98s_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD q98s_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

/* Tenths of a second, rounded. */
static DWORD q98s_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

static void q98s_phase_end(void)
{
    if (q98s_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q98s_phase_name);
    probe_u32("el", q98s_bucket(GetTickCount() - q98s_phase_start));
    probe_end();
    q98s_phase_name = NULL;
}

static void q98s_phase(const char *name)
{
    q98s_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q98s_phase_name = name;
    q98s_phase_start = GetTickCount();
}

static int q98s_too_late(const char *phase)
{
    if (GetTickCount() - q98s_started < Q98S_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q98s_pump(DWORD ms)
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

static DWORD q98s_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q98s_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q98s_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    q98s_copy(to, directory, MAX_PATH);
    length = q98s_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = q98s_length(to);
    q98s_copy(to + length, name, MAX_PATH - length);
}

static int q98s_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int q98s_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* The part of a path after its last backslash. */
static const char *q98s_file_part(const char *path)
{
    const char *part = path;
    DWORD index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            part = path + index + 1;
        }
    }
    return part;
}

/* Whether @p text holds @p word, letter for letter. */
static int q98s_holds(const char *text, const char *word)
{
    DWORD index;
    DWORD at;

    for (index = 0; text[index] != '\0'; index++) {
        for (at = 0; word[at] != '\0' && text[index + at] == word[at]; at++) {
        }
        if (word[at] == '\0') {
            return 1;
        }
    }
    return 0;
}

/* A text in up to three 24-character fields, with its whole length. */
static void q98s_fields(const char *text)
{
    char piece[25];
    DWORD length = q98s_length(text);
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

static void q98s_text_line(const char *tag, const char *f, const char *c, const char *text)
{
    probe_start(tag);
    probe_str("f", f);
    if (c != NULL) {
        probe_str("c", c);
    }
    q98s_fields(text);
    probe_end();
}

/*
 * A text of any length, 48 characters a line in two fields, each line with its
 * offset and the whole text's length, so that no line passes 120 characters.
 */
static void q98s_long_text(const char *tag, const char *f, DWORD key, DWORD value, const char *text)
{
    static const char *const keys[2] = {"t0", "t1"};
    char piece[25];
    DWORD length = q98s_length(text);
    DWORD offset = 0;
    DWORD field;
    DWORD at;

    do {
        probe_start(tag);
        probe_str("f", f);
        probe_u32("i", key);
        probe_u32("j", value);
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

static void q98s_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
    to[2] = (BYTE) ((value >> 16) & 0xFF);
    to[3] = (BYTE) ((value >> 24) & 0xFF);
}

static DWORD q98s_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static DWORD q98s_get16(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8);
}

static void q98s_copy_bytes(void *to, const void *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        ((BYTE *) to)[index] = ((const BYTE *) from)[index];
    }
}

static int q98s_same_bytes(const BYTE *a, const BYTE *b, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

static int q98s_same_time(const FILETIME *a, const FILETIME *b)
{
    return a->dwLowDateTime == b->dwLowDateTime && a->dwHighDateTime == b->dwHighDateTime;
}

/* Rows of four DWORDs, @p limit bytes at most; a partial last word as "b". */
static void q98s_hex_rows(const char *tag, const char *f, DWORD key, const BYTE *data, DWORD size,
                          DWORD limit)
{
    static const char *const keys[4] = {"d0", "d1", "d2", "d3"};
    DWORD offset;
    DWORD at;

    for (offset = 0; offset < size && offset < limit; offset += 16) {
        probe_start(tag);
        probe_str("f", f);
        probe_u32("i", key);
        probe_u32("o", offset);
        for (at = 0; at < 16 && offset + at + 4 <= size; at += 4) {
            probe_hex(keys[at / 4], q98s_get32(data + offset + at));
        }
        if (at < 16 && offset + at < size) {
            DWORD rest = size - offset - at;
            DWORD tail = 0;
            DWORD index;

            for (index = 0; index < rest; index++) {
                tail |= (DWORD) data[offset + at + index] << (8 * index);
            }
            probe_hex("b", tail);
        }
        probe_end();
    }
}

static DWORD q98s_read_file(const char *path, BYTE *to, DWORD cap)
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

/* A file of @p size bytes of a fixed pattern; answers 1 when it was all written. */
static int q98s_write_size(const char *path, DWORD size)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD done = 0;
    DWORD index;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (index = 0; index < sizeof(q98s_fill); index++) {
        q98s_fill[index] = (BYTE) ('A' + index % 26);
    }
    while (done < size) {
        DWORD chunk = size - done < sizeof(q98s_fill) ? size - done : sizeof(q98s_fill);
        DWORD written = 0;

        if (!WriteFile(file, q98s_fill, chunk, &written, NULL) || written != chunk) {
            break;
        }
        done += written;
    }
    CloseHandle(file);
    return done == size;
}

static int q98s_write_text(const char *path, const char *text)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    DWORD size = q98s_length(text);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, text, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD q98s_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    q98s_join(q98s_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q98s_tree_path[depth], &q98s_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q98s_dots(q98s_tree_find[depth].cFileName)) {
                continue;
            }
            q98s_join(q98s_tree_item[depth], dir, q98s_tree_find[depth].cFileName);
            if (q98s_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += q98s_remove_tree(q98s_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(q98s_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(q98s_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &q98s_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* A list of paths as SHFileOperationA takes it, each ended by a NUL, the list by another. */
static DWORD q98s_list_add(DWORD used, const char *path)
{
    DWORD length = q98s_length(path);

    if (used + length + 2 > sizeof(q98s_list)) {
        return used;
    }
    q98s_copy(q98s_list + used, path, length + 1);
    used += length + 1;
    q98s_list[used] = '\0';
    return used;
}

/* ---- binding ------------------------------------------------------------------ */

static void q98s_bind(void)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    q98s_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < sizeof(q98s_binds) / sizeof(q98s_binds[0]); index++) {
        const Q98sBind *bind = &q98s_binds[index];
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (q98s_shell != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(q98s_shell, bind->name);
            }
            by_ordinal = GetProcAddress(q98s_shell, (LPCSTR) (DWORD) bind->ordinal);
        }
        *bind->slot = by_name != NULL ? by_name : by_ordinal;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->label;
            }
            missing++;
        }
        probe_start("ord");
        probe_str("n", bind->label);
        probe_u32("o", bind->ordinal);
        probe_str("byn", bind->name == NULL ? "-" : by_name != NULL ? "s" : "0");
        probe_str("byo", by_ordinal != NULL ? "s" : "0");
        probe_u32("same", (DWORD) (by_name != NULL && by_name == by_ordinal));
        probe_end();
    }
    probe_start("bind");
    probe_str("shell", q98s_shell != NULL ? "s" : "0");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
}

/* ---- keys saved and put back --------------------------------------------------- */

static DWORD q98s_value_find(const Q98sKey *key, const char *name)
{
    DWORD index;

    for (index = 0; index < key->count; index++) {
        if (lstrcmpiA(key->values[index].name, name) == 0) {
            return index;
        }
    }
    return 0xFFFFFFFFUL;
}

static DWORD q98s_value_crc(const Q98sValue *value, DWORD crc)
{
    crc = probe_crc32(crc, value->name, q98s_length(value->name));
    crc = probe_crc32(crc, &value->type, sizeof(value->type));
    return probe_crc32(crc, value->data, value->size < Q98S_DATA ? value->size : Q98S_DATA);
}

static void q98s_key_save(DWORD slot, const char *tag, HKEY root, const char *path)
{
    Q98sKey *key = &q98s_keys[slot];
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
            DWORD name_size = sizeof(q98s_now.name);
            DWORD data_size = Q98S_DATA;
            LONG answer;

            probe_zero(&q98s_now, sizeof(q98s_now));
            answer = RegEnumValueA(handle, index, q98s_now.name, &name_size, NULL, &q98s_now.type,
                                   q98s_now.data, &data_size);
            if (answer == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (answer != ERROR_SUCCESS || key->count >= 32) {
                key->complete = 0;
                break;
            }
            q98s_now.size = data_size;
            crc = q98s_value_crc(&q98s_now, crc);
            q98s_copy_bytes(&key->values[key->count], &q98s_now, sizeof(q98s_now));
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

static void q98s_value_lines(const Q98sKey *key, const char *at, const char *state,
                             const Q98sValue *value)
{
    probe_start("kd");
    probe_str("k", key->tag);
    probe_str("at", at);
    probe_str("v", value->name[0] != '\0' ? value->name : "(default)");
    probe_str("st", state);
    probe_u32("t", value->type);
    probe_u32("sz", value->size);
    probe_end();
    if (state[0] == 'd') {
        return;
    }
    if (value->type == REG_SZ || value->type == REG_EXPAND_SZ) {
        q98s_text_line("kdt", key->tag, NULL, (const char *) value->data);
        return;
    }
    q98s_hex_rows("kdb", key->tag, 0, value->data,
                  value->size < Q98S_DATA ? value->size : Q98S_DATA, 128);
}

/* How many values differ from the saved key; each one's lines when @p at is given. */
static DWORD q98s_key_diff(DWORD slot, const char *at)
{
    Q98sKey *key = &q98s_keys[slot];
    HKEY handle = NULL;
    DWORD diffs = 0;
    DWORD index;
    DWORD found;

    if (!key->saved) {
        return 0;
    }
    for (index = 0; index < 32; index++) {
        q98s_seen[index] = 0;
    }
    if (RegOpenKeyExA(key->root, key->path, 0, KEY_READ, &handle) != ERROR_SUCCESS) {
        if (key->existed && at != NULL) {
            probe_start("kd");
            probe_str("k", key->tag);
            probe_str("at", at);
            probe_str("key", "gone");
            probe_end();
        }
        return key->existed ? key->count + 1 : 0;
    }
    if (!key->existed) {
        diffs++;
        if (at != NULL) {
            probe_start("kd");
            probe_str("k", key->tag);
            probe_str("at", at);
            probe_str("key", "new");
            probe_end();
        }
    }
    for (index = 0; index < 64; index++) {
        DWORD name_size = sizeof(q98s_now.name);
        DWORD data_size = Q98S_DATA;
        LONG answer;

        probe_zero(&q98s_now, sizeof(q98s_now));
        answer = RegEnumValueA(handle, index, q98s_now.name, &name_size, NULL, &q98s_now.type,
                               q98s_now.data, &data_size);
        if (answer == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (answer != ERROR_SUCCESS) {
            diffs++;
            continue;
        }
        q98s_now.size = data_size;
        found = q98s_value_find(key, q98s_now.name);
        if (found == 0xFFFFFFFFUL) {
            diffs++;
            if (at != NULL) {
                q98s_value_lines(key, at, "add", &q98s_now);
            }
            continue;
        }
        q98s_seen[found] = 1;
        if (key->values[found].type != q98s_now.type || key->values[found].size != q98s_now.size ||
            !q98s_same_bytes(key->values[found].data, q98s_now.data,
                             q98s_now.size < Q98S_DATA ? q98s_now.size : Q98S_DATA)) {
            diffs++;
            if (at != NULL) {
                q98s_value_lines(key, at, "chg", &q98s_now);
            }
        }
    }
    for (index = 0; index < key->count; index++) {
        if (!q98s_seen[index]) {
            diffs++;
            if (at != NULL) {
                q98s_value_lines(key, at, "del", &key->values[index]);
            }
        }
    }
    RegCloseKey(handle);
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
static int q98s_key_restore(DWORD slot)
{
    Q98sKey *key = &q98s_keys[slot];
    HKEY handle = NULL;
    DWORD before;
    DWORD left;
    DWORD names = 0;
    DWORD index;

    if (!key->saved) {
        return 1;
    }
    before = q98s_key_diff(slot, NULL);
    if (before != 0 && key->complete) {
        if (!key->existed) {
            RegDeleteKeyA(key->root, key->path);
        } else if (RegCreateKeyA(key->root, key->path, &handle) == ERROR_SUCCESS) {
            for (index = 0; index < 64 && names < 64; index++) {
                DWORD name_size = Q98S_TEXT;

                q98s_names[names][0] = '\0';
                if (RegEnumValueA(handle, index, q98s_names[names], &name_size, NULL, NULL, NULL,
                                  NULL) != ERROR_SUCCESS) {
                    break;
                }
                if (q98s_value_find(key, q98s_names[names]) == 0xFFFFFFFFUL) {
                    names++;
                }
            }
            for (index = 0; index < names; index++) {
                RegDeleteValueA(handle, q98s_names[index]);
            }
            for (index = 0; index < key->count; index++) {
                RegSetValueExA(handle, key->values[index].name, 0, key->values[index].type,
                               key->values[index].data, key->values[index].size);
            }
            RegCloseKey(handle);
        }
    }
    left = q98s_key_diff(slot, NULL);
    probe_start("kr");
    probe_str("k", key->tag);
    probe_u32("ch", before);
    probe_u32("ok", (DWORD) key->complete);
    probe_u32("left", left);
    probe_end();
    probe_check(left == 0, "key_put_back");
    return left == 0;
}

/* ---- a registry tree, key by key ------------------------------------------------- */

/*
 * The key and every key under it, breadth first, 48 keys at most: each key's
 * place (index, its parent's index, depth), its name, then each value with its
 * data, strings as text and the rest as DWORD rows.
 */
static void q98s_tree(const char *tag, HKEY root, const char *path)
{
    DWORD count = 1;
    DWORD key;

    q98s_copy(q98s_tree_keys[0], path, MAX_PATH);
    q98s_tree_up[0] = -1;
    q98s_tree_depth[0] = 0;
    for (key = 0; key < count; key++) {
        HKEY handle = NULL;
        LONG opened = RegOpenKeyExA(root, q98s_tree_keys[key], 0, KEY_READ, &handle);
        DWORD values = 0;
        DWORD subkeys = 0;
        DWORD index;

        if (opened == ERROR_SUCCESS) {
            for (index = 0; index < 64; index++) {
                DWORD name_size = sizeof(q98s_value_name);
                DWORD data_size = sizeof(q98s_value_data) - 2;
                DWORD type = 0;
                LONG answer;

                q98s_value_name[0] = '\0';
                answer = RegEnumValueA(handle, index, q98s_value_name, &name_size, NULL, &type,
                                       q98s_value_data, &data_size);
                if (answer == ERROR_NO_MORE_ITEMS) {
                    break;
                }
                values++;
            }
            for (index = 0; index < 64; index++) {
                if (RegEnumKeyA(handle, index, q98s_name, sizeof(q98s_name)) != ERROR_SUCCESS) {
                    break;
                }
                subkeys++;
                if (count < Q98S_TREE_KEYS && q98s_tree_depth[key] < 6) {
                    q98s_join(q98s_tree_keys[count], q98s_tree_keys[key], q98s_name);
                    q98s_tree_up[count] = (long) key;
                    q98s_tree_depth[count] = q98s_tree_depth[key] + 1;
                    count++;
                }
            }
        }
        probe_start("rk");
        probe_str("f", tag);
        probe_u32("i", key);
        probe_s32("up", q98s_tree_up[key]);
        probe_u32("d", q98s_tree_depth[key]);
        probe_s32("r", opened);
        probe_u32("nv", values);
        probe_u32("nk", subkeys);
        probe_end();
        q98s_long_text("rkn", tag, key, 0,
                       key == 0 ? q98s_tree_keys[0] : q98s_file_part(q98s_tree_keys[key]));
        if (opened != ERROR_SUCCESS) {
            continue;
        }
        for (index = 0; index < values; index++) {
            DWORD name_size = sizeof(q98s_value_name);
            DWORD data_size = sizeof(q98s_value_data) - 2;
            DWORD type = 0;
            LONG answer;

            q98s_value_name[0] = '\0';
            probe_zero(q98s_value_data, sizeof(q98s_value_data));
            answer = RegEnumValueA(handle, index, q98s_value_name, &name_size, NULL, &type,
                                   q98s_value_data, &data_size);
            probe_start("rv");
            probe_str("f", tag);
            probe_u32("i", key);
            probe_u32("j", index);
            probe_short_text("v", q98s_value_name[0] != '\0' ? q98s_value_name : "(default)");
            probe_s32("r", answer);
            probe_u32("t", type);
            probe_u32("sz", data_size);
            probe_end();
            if (answer != ERROR_SUCCESS) {
                continue;
            }
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                q98s_long_text("rvt", tag, key, index, (const char *) q98s_value_data);
            } else {
                q98s_hex_rows("rvb", tag, key, q98s_value_data, data_size, 64);
            }
        }
        RegCloseKey(handle);
    }
    probe_start("rks");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_end();
}

/* ---- the owner and the watcher ------------------------------------------------- */

static void q98s_owner_make(void)
{
    WNDCLASSA wc;
    RECT rect;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = q98s_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q98S_OWNER_CLASS;
    RegisterClassA(&wc);
    /* Away from the screen's middle, so that a box centred on it is told from one centred
     * on the screen. */
    q98s_owner = CreateWindowExA(0, Q98S_OWNER_CLASS, "Q98 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 40, 300, 200, 100, NULL, NULL, q98s_instance, NULL);
    probe_name_window(q98s_owner, "ow");
    if (q98s_owner != NULL) {
        SetForegroundWindow(q98s_owner);
    }
    q98s_pump(200);
    SetRect(&rect, 0, 0, 0, 0);
    if (q98s_owner != NULL) {
        GetWindowRect(q98s_owner, &rect);
    }
    probe_start("owner");
    probe_str("w", q98s_owner != NULL ? "s" : "0");
    probe_rect("rc", &rect);
    probe_str("fg", GetForegroundWindow() == q98s_owner ? "ow" : "other");
    probe_end();
}

static char q98s_kind(const char *class_name)
{
    if (lstrcmpiA(class_name, "Button") == 0) {
        return 'B';
    }
    if (lstrcmpiA(class_name, "Static") == 0) {
        return 'S';
    }
    if (lstrcmpiA(class_name, "SysAnimate32") == 0) {
        return 'A';
    }
    if (lstrcmpiA(class_name, "msctls_progress32") == 0) {
        return 'P';
    }
    if (lstrcmpiA(class_name, "Edit") == 0) {
        return 'E';
    }
    return '?';
}

/* WM_GETTEXT with a limit, so that a busy owner thread cannot hold the watcher. */
static void q98s_text_of(HWND window, char *text, DWORD size)
{
    DWORD length = 0;

    text[0] = '\0';
    if (!SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) text, SMTO_NORMAL, 300, &length)) {
        text[0] = '\0';
    }
    text[size - 1] = '\0';
}

static BOOL CALLBACK q98s_kid_one(HWND window, LPARAM parameter)
{
    Q98sBox *box = (Q98sBox *) parameter;
    char class_name[24];
    static char text[128];
    char kind;
    long id;

    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    kind = q98s_kind(class_name);
    id = (long) GetDlgCtrlID(window);
    if (box->kids < sizeof(box->kinds) - 1) {
        box->kinds[box->kids] = kind;
        box->kinds[box->kids + 1] = '\0';
    }
    box->kids++;
    if (kind == 'B') {
        if (box->buttons < 4) {
            box->ids[box->buttons] = id;
        }
        box->buttons++;
        if (id == IDYES) {
            box->yes = window;
        }
    } else if (kind == 'S') {
        q98s_text_of(window, text, sizeof(text));
        if (q98s_length(text) > q98s_length(box->text)) {
            q98s_copy(box->text, text, sizeof(box->text));
        }
    }
    return TRUE;
}

static void q98s_box_read(Q98sBox *box)
{
    GetWindowRect(box->window, &box->rect_read);
    q98s_text_of(box->window, box->title, sizeof(box->title));
    EnumChildWindows(box->window, (WNDENUMPROC) q98s_kid_one, (LPARAM) box);
    box->read = 1;
}

static BOOL CALLBACK q98s_watch_one(HWND window, LPARAM parameter)
{
    DWORD pid = 0;
    DWORD index;
    Q98sBox *box;

    if (!IsWindowVisible(window) || window == q98s_owner) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId()) {
        return TRUE;
    }
    for (index = 0; index < q98s_box_count; index++) {
        if (q98s_boxes[index].window == window) {
            return TRUE;
        }
    }
    if (q98s_box_count >= Q98S_BOXES) {
        return TRUE;
    }
    box = &q98s_boxes[q98s_box_count];
    probe_zero(box, sizeof(*box));
    box->window = window;
    box->owner = GetWindow(window, GW_OWNER);
    box->first = (DWORD) parameter + 1;
    GetWindowRect(window, &box->rect);
    GetClassNameA(window, box->class_name, sizeof(box->class_name));
    q98s_box_count++;
    return TRUE;
}

/*
 * Every 20 ms: each new visible window of this process is noted, read on its
 * third round and, when the case asks for it and it has a Yes button, answered
 * Yes; one still up past the case's limit gets IDCANCEL, then WM_CLOSE.
 */
static DWORD WINAPI q98s_watcher(LPVOID parameter)
{
    (void) parameter;
    while (!q98s_watch_stop) {
        DWORD now = GetTickCount() - q98s_watch_began;
        DWORD index;

        EnumWindows((WNDENUMPROC) q98s_watch_one, (LPARAM) now);
        for (index = 0; index < q98s_box_count; index++) {
            Q98sBox *box = &q98s_boxes[index];

            if (box->gone != 0) {
                continue;
            }
            if (!IsWindow(box->window) || !IsWindowVisible(box->window)) {
                box->gone = now + 1;
                continue;
            }
            box->polls++;
            if (box->polls == Q98S_READ_POLLS) {
                q98s_box_read(box);
                if (q98s_watch_yes && box->yes != NULL) {
                    PostMessageA(box->window, WM_COMMAND, (WPARAM) MAKELONG(IDYES, BN_CLICKED),
                                 (LPARAM) box->yes);
                    box->answer = IDYES;
                }
            } else if (box->polls == q98s_watch_give_up) {
                PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
                box->answer = IDCANCEL;
            } else if (box->polls == q98s_watch_give_up + 25) {
                PostMessageA(box->window, WM_CLOSE, 0, 0);
                box->answer = WM_CLOSE;
            }
        }
        Sleep(Q98S_POLL_MS);
    }
    return 0;
}

static HANDLE q98s_watch_start(int yes, DWORD give_up)
{
    DWORD id;

    q98s_watch_stop = 0;
    q98s_box_count = 0;
    q98s_watch_yes = yes;
    q98s_watch_give_up = give_up;
    q98s_watch_began = GetTickCount();
    return CreateThread(NULL, 0, q98s_watcher, NULL, 0, &id);
}

static const char *q98s_owner_name(HWND owner, char *text)
{
    DWORD index;

    if (owner == NULL) {
        return "null";
    }
    if (owner == q98s_owner) {
        return "ow";
    }
    for (index = 0; index < q98s_box_count; index++) {
        if (q98s_boxes[index].window == owner) {
            text[0] = 'b';
            text[1] = (char) ('0' + index % 10);
            text[2] = '\0';
            return text;
        }
    }
    return "other";
}

static void q98s_watch_stop_now(HANDLE thread)
{
    q98s_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
}

/* Appends @p value in decimal to @p text at @p at; answers the new length. */
static DWORD q98s_append_number(char *text, DWORD at, DWORD cap, long value)
{
    char digits[12];
    DWORD count = 0;
    DWORD magnitude = value < 0 ? (DWORD) 0 - (DWORD) value : (DWORD) value;

    do {
        digits[count++] = (char) ('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0 && count < sizeof(digits));
    if (at + count + 2 >= cap) {
        return at;
    }
    if (value < 0) {
        text[at++] = '-';
    }
    while (count > 0) {
        text[at++] = digits[--count];
    }
    text[at] = '\0';
    return at;
}

/* Writes what the watcher saw during case @p c; the watcher has stopped. */
static void q98s_watch_lines(const char *c)
{
    char owner[4];
    char ids[32];
    DWORD index;

    for (index = 0; index < q98s_box_count; index++) {
        const Q98sBox *box = &q98s_boxes[index];
        DWORD at = 0;
        DWORD button;

        probe_start("box");
        probe_str("c", c);
        probe_u32("i", index);
        probe_short_text("cl", box->class_name);
        probe_str("own", q98s_owner_name(box->owner, owner));
        probe_u32("t1", q98s_tenths(box->first - 1));
        if (box->gone != 0) {
            probe_u32("t2", q98s_tenths(box->gone - 1));
        } else {
            probe_str("t2", "up");
        }
        probe_u32("pl", box->polls);
        probe_u32("ans", box->answer);
        probe_end();
        probe_start("boxr");
        probe_str("c", c);
        probe_u32("i", index);
        probe_rect("rc", &box->rect);
        if (box->read) {
            probe_rect("rd", &box->rect_read);
        }
        probe_end();
        if (!box->read) {
            continue;
        }
        q98s_text_line("boxt", c, NULL, box->title);
        q98s_text_line("boxx", c, NULL, box->text);
        ids[0] = '\0';
        for (button = 0; button < box->buttons && button < 4; button++) {
            if (at != 0 && at + 1 < sizeof(ids)) {
                ids[at++] = '.';
                ids[at] = '\0';
            }
            at = q98s_append_number(ids, at, sizeof(ids), box->ids[button]);
        }
        probe_start("boxk");
        probe_str("c", c);
        probe_u32("i", index);
        probe_str("k", box->kinds[0] != '\0' ? box->kinds : "-");
        probe_u32("nb", box->buttons);
        probe_str("ids", at != 0 ? ids : "-");
        probe_end();
    }
    probe_start("boxes");
    probe_str("c", c);
    probe_u32("n", q98s_box_count);
    probe_end();
}

/* ---- the bin ------------------------------------------------------------------- */

/* One SHFileOperationA(FO_DELETE) of the list in q98s_list, its sources checked after. */
static void q98s_delete(const char *c, WORD flags, HWND owner, const char *first,
                        const char *second, int yes)
{
    BYTE operation[32];
    HANDLE watch;
    DWORD start;
    DWORD error;
    DWORD aborted;
    DWORD mappings;
    int answer;

    probe_zero(operation, sizeof(operation));
    q98s_put32(operation + Q98S_OP_OWNER, (DWORD) owner);
    q98s_put32(operation + Q98S_OP_FUNC, FO_DELETE);
    q98s_put32(operation + Q98S_OP_FROM, (DWORD) q98s_list);
    operation[Q98S_OP_FLAGS] = (BYTE) (flags & 0xFF);
    operation[Q98S_OP_FLAGS + 1] = (BYTE) (flags >> 8);
    q98s_put32(operation + Q98S_OP_ABORTED, Q98S_KEPT);
    q98s_put32(operation + Q98S_OP_MAPPINGS, Q98S_KEPT);
    watch = q98s_watch_start(yes, yes ? Q98S_BOX_POLLS : Q98S_QUIET_POLLS);
    q98s_arm();
    start = GetTickCount();
    answer = q98s_file_op(operation);
    error = GetLastError();
    start = GetTickCount() - start;
    q98s_watch_stop_now(watch);
    aborted = q98s_get32(operation + Q98S_OP_ABORTED);
    mappings = q98s_get32(operation + Q98S_OP_MAPPINGS);
    probe_start("bdel");
    probe_str("c", c);
    probe_hex("fl", flags);
    probe_window("own", owner);
    probe_s32("r", answer);
    q98s_err("e", error);
    probe_str("ab", aborted == Q98S_KEPT ? "k" : aborted == 0 ? "0" : "s");
    probe_str("nm", mappings == Q98S_KEPT ? "k" : mappings == 0 ? "0" : "s");
    probe_u32("g1", (DWORD) !q98s_exists(first));
    if (second != NULL) {
        probe_u32("g2", (DWORD) !q98s_exists(second));
    }
    probe_u32("el", q98s_tenths(start));
    probe_end();
    /* What came up while the call ran is written once it has returned. */
    q98s_watch_lines(c);
}

/* The bin's folder on drive @p drive. */
static void q98s_bin_dir(char drive, char *path)
{
    q98s_copy(path, "?:\\RECYCLED", MAX_PATH);
    path[0] = drive;
}

static void q98s_bin_list(char drive, const char *at)
{
    char drive_text[2];
    HANDLE search;
    DWORD count = 0;

    drive_text[0] = drive;
    drive_text[1] = '\0';
    q98s_bin_dir(drive, q98s_path);
    q98s_join(q98s_other, q98s_path, "*.*");
    search = FindFirstFileA(q98s_other, &q98s_find);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q98s_dots(q98s_find.cFileName)) {
                continue;
            }
            probe_start("bls");
            probe_str("d", drive_text);
            probe_str("at", at);
            probe_short_text("n", q98s_find.cFileName);
            probe_hex("a", q98s_find.dwFileAttributes);
            probe_u32("sz", q98s_find.nFileSizeLow);
            probe_end();
            count++;
        } while (FindNextFileA(search, &q98s_find) && count < 32);
        FindClose(search);
    }
    probe_start("blsn");
    probe_str("d", drive_text);
    probe_str("at", at);
    probe_hex("dir", GetFileAttributesA(q98s_path));
    probe_u32("n", count);
    probe_end();
}

/*
 * INFO's header after step @p at, and its records: none (@p records 0), the
 * newest (1) or all of them (2). A record's path is written from its file
 * name on; "z" says whether its first byte is 0, as a record the shell no
 * longer counts may be.
 */
static void q98s_info(char drive, const char *at, int records)
{
    static const char *const keys[5] = {"h0", "h1", "h2", "h3", "h4"};
    char drive_text[2];
    DWORD size;
    DWORD index;
    DWORD count;

    drive_text[0] = drive;
    drive_text[1] = '\0';
    q98s_bin_dir(drive, q98s_path);
    q98s_join(q98s_other, q98s_path, "INFO");
    size = q98s_read_file(q98s_other, q98s_buffer, sizeof(q98s_buffer));
    probe_start("ih");
    probe_str("d", drive_text);
    probe_str("at", at);
    probe_u32("sz", size);
    for (index = 0; index < 5 && index * 4 + 4 <= size; index++) {
        probe_hex(keys[index], q98s_get32(q98s_buffer + index * 4));
    }
    probe_end();
    if (size < Q98S_INFO_HEAD || records == 0) {
        return;
    }
    count = (size - Q98S_INFO_HEAD) / Q98S_INFO_RECORD;
    for (index = records == 1 && count > 0 ? count - 1 : 0; index < count && index < 24; index++) {
        const BYTE *entry = q98s_buffer + Q98S_INFO_HEAD + index * Q98S_INFO_RECORD;
        int zero = entry[0] == 0;

        q98s_copy(q98s_name, (const char *) entry + (zero ? 1 : 0), sizeof(q98s_name));
        probe_start("ir");
        probe_str("d", drive_text);
        probe_str("at", at);
        probe_u32("r", index);
        probe_u32("ix", q98s_get32(entry + 260));
        probe_u32("dr", q98s_get32(entry + 264));
        probe_u32("sz", q98s_get32(entry + 276));
        probe_u32("z", (DWORD) zero);
        probe_short_text("f", q98s_file_part(q98s_name));
        probe_end();
    }
    probe_start("irn");
    probe_str("d", drive_text);
    probe_str("at", at);
    probe_u32("n", count);
    probe_u32("tail", (size - Q98S_INFO_HEAD) % Q98S_INFO_RECORD);
    probe_end();
}

/* The second fixed disk, which DISK2.SH gives Windows 95 as D:, or '\0'. */
static char q98s_find_second(void)
{
    char root[4];
    char letter;

    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
    for (letter = 'D'; letter <= 'Z'; letter++) {
        root[0] = letter;
        if (GetDriveTypeA(root) == DRIVE_FIXED) {
            return letter;
        }
    }
    return '\0';
}

static void q98s_free_line(char drive)
{
    char root[4];
    DWORD sectors = 0;
    DWORD bytes = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;
    BOOL answer;

    root[0] = drive;
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
    answer = GetDiskFreeSpaceA(root, &sectors, &bytes, &free_clusters, &clusters);
    probe_start("df");
    probe_str("d", root);
    probe_u32("r", (DWORD) answer);
    probe_u32("spc", sectors);
    probe_u32("bps", bytes);
    probe_u32("fc", free_clusters);
    probe_u32("tc", clusters);
    probe_u32("ty", GetDriveTypeA(root));
    probe_end();
}

/* A file of the sizes case on drive @p drive: X:\Q98B\name, or C:'s work folder. */
static void q98s_size_path(char drive, DWORD index, char *path)
{
    if (drive == 'C') {
        q98s_join(path, Q98S_WORK, q98s_size_names[index]);
    } else {
        path[0] = drive;
        path[1] = ':';
        q98s_copy(path + 2, Q98S_DWORK, MAX_PATH - 2);
        q98s_join(path, path, q98s_size_names[index]);
    }
}

static void q98s_bin_setup(void)
{
    static const char *const names[] = {"B1.TXT", "B2A.TXT", "B2B.TXT", "B3.TXT", "A1.TXT"};
    DWORD made = 0;
    DWORD index;

    q98s_tmp_made = !q98s_exists(Q98S_TMP);
    CreateDirectoryA(Q98S_TMP, NULL);
    if (q98s_exists(Q98S_WORK)) {
        q98s_remove_tree(Q98S_WORK, 0);
    }
    CreateDirectoryA(Q98S_WORK, NULL);
    for (index = 0; index < 3; index++) {
        q98s_size_path('C', index, q98s_path);
        made += (DWORD) q98s_write_size(q98s_path, q98s_sizes[index]);
    }
    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        q98s_join(q98s_path, Q98S_WORK, names[index]);
        made += (DWORD) q98s_write_text(q98s_path, "Q98 bin\r\n");
    }
    for (index = 0; index < 12; index++) {
        char name[8];

        name[0] = 'P';
        name[1] = (char) ('0' + (index + 1) / 10);
        name[2] = (char) ('0' + (index + 1) % 10);
        q98s_copy(name + 3, ".TXT", 5);
        q98s_join(q98s_path, Q98S_WORK, name);
        made += (DWORD) q98s_write_text(q98s_path, "Q98 progress\r\n");
    }
    if (q98s_second != '\0') {
        q98s_path[0] = q98s_second;
        q98s_path[1] = ':';
        q98s_copy(q98s_path + 2, Q98S_DWORK, MAX_PATH - 2);
        if (q98s_exists(q98s_path)) {
            q98s_remove_tree(q98s_path, 0);
        }
        CreateDirectoryA(q98s_path, NULL);
        for (index = 0; index < 3; index++) {
            q98s_size_path(q98s_second, index, q98s_path);
            made += (DWORD) q98s_write_size(q98s_path, q98s_sizes[index]);
        }
    }
    probe_start("setup");
    probe_u32("tmp", (DWORD) q98s_tmp_made);
    probe_u32("work", (DWORD) q98s_exists(Q98S_WORK));
    probe_u32("files", made);
    probe_end();
}

static void q98s_bin_cleanup(void)
{
    DWORD work;
    DWORD second = 2;

    q98s_remove_tree(Q98S_WORK, 0);
    work = (DWORD) !q98s_exists(Q98S_WORK);
    if (q98s_second != '\0') {
        q98s_path[0] = q98s_second;
        q98s_path[1] = ':';
        q98s_copy(q98s_path + 2, Q98S_DWORK, MAX_PATH - 2);
        q98s_remove_tree(q98s_path, 0);
        second = (DWORD) !q98s_exists(q98s_path);
    }
    if (q98s_tmp_made) {
        RemoveDirectoryA(Q98S_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", work);
    probe_u32("dwork", second);
    probe_end();
    probe_check(work == 1 && second != 0, "cleanup");
}

/* Removes a bin this program made; answers 1 when it is gone. */
static int q98s_bin_remove(char drive)
{
    char drive_text[2];
    DWORD removed;
    DWORD again = 0;
    int gone;

    drive_text[0] = drive;
    drive_text[1] = '\0';
    q98s_bin_dir(drive, q98s_other);
    removed = q98s_remove_tree(q98s_other, 0);
    if (q98s_exists(q98s_other)) {
        /* Should the shell still hold INFO open, once more after a pause. */
        q98s_pump(500);
        q98s_bin_dir(drive, q98s_other);
        again = q98s_remove_tree(q98s_other, 0);
    }
    q98s_bin_dir(drive, q98s_other);
    gone = !q98s_exists(q98s_other);
    probe_start("bgone");
    probe_str("d", drive_text);
    probe_u32("removed", removed);
    probe_u32("again", again);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "bin_removed");
    return gone;
}

static void q98s_sizes_on(char drive)
{
    char tag[8];
    DWORD index;

    for (index = 0; index < 3; index++) {
        q98s_size_path(drive, index, q98s_path);
        q98s_list_add(0, q98s_path);
        tag[0] = drive == 'C' ? 'c' : 'd';
        q98s_copy(tag + 1, q98s_size_tags[index], sizeof(tag) - 1);
        q98s_delete(tag, FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO, NULL, q98s_path, NULL, 0);
        q98s_info(drive, tag, 1);
        if (drive == 'C' && index == 0) {
            /* The bin was empty until now: its icon is the full one from here. */
            q98s_key_diff(Q98S_K_ICON, "del1");
        }
    }
    q98s_bin_list(drive, "sizes");
    q98s_info(drive, "sizes", 2);
}

/* Deleting without FOF_SILENT and FOF_NOCONFIRMATION: the confirmation and the progress. */
static void q98s_boxes_phase(void)
{
    DWORD used;
    DWORD index;

    q98s_join(q98s_path, Q98S_WORK, "B1.TXT");
    q98s_list_add(0, q98s_path);
    q98s_delete("b1", FOF_ALLOWUNDO, q98s_owner, q98s_path, NULL, 1);
    q98s_info('C', "b1", 1);

    q98s_join(q98s_path, Q98S_WORK, "B2A.TXT");
    q98s_join(q98s_other, Q98S_WORK, "B2B.TXT");
    used = q98s_list_add(0, q98s_path);
    q98s_list_add(used, q98s_other);
    q98s_delete("b2", FOF_ALLOWUNDO, q98s_owner, q98s_path, q98s_other, 1);
    q98s_info('C', "b2", 1);

    q98s_join(q98s_path, Q98S_WORK, "B3.TXT");
    q98s_list_add(0, q98s_path);
    q98s_delete("b3", FOF_ALLOWUNDO, NULL, q98s_path, NULL, 1);
    q98s_info('C', "b3", 1);

    used = 0;
    for (index = 0; index < 12; index++) {
        char name[8];

        name[0] = 'P';
        name[1] = (char) ('0' + (index + 1) / 10);
        name[2] = (char) ('0' + (index + 1) % 10);
        q98s_copy(name + 3, ".TXT", 5);
        q98s_join(q98s_path, Q98S_WORK, name);
        if (index == 0) {
            q98s_copy(q98s_other, q98s_path, MAX_PATH);
        }
        used = q98s_list_add(used, q98s_path);
    }
    q98s_delete("b4", FOF_NOCONFIRMATION | FOF_ALLOWUNDO, q98s_owner, q98s_other, q98s_path, 1);
    q98s_info('C', "b4", 1);
    q98s_bin_list('C', "boxes");
}

/* The bin's context menu, as the desktop's folder hands it out: each item and its verb. */
static void q98s_menu_items(void *menu, HMENU popup, UINT used, UINT *empty)
{
    void **methods = *(void ***) menu;
    int count = GetMenuItemCount(popup);
    int index;

    for (index = 0; index < count && index < 24; index++) {
        UINT id = GetMenuItemID(popup, index);
        UINT state = GetMenuState(popup, (UINT) index, MF_BYPOSITION);
        char verb[32];
        LONG asked = -1;

        q98s_text[0] = '\0';
        GetMenuStringA(popup, (UINT) index, q98s_text, sizeof(q98s_text), MF_BYPOSITION);
        verb[0] = '\0';
        if (id != 0xFFFFFFFFUL && id >= 1 && id - 1 < used) {
            asked = ((Q98sCommandString) methods[5])(menu, id - 1, Q98S_GCS_VERBA, NULL, verb,
                                                     sizeof(verb));
            verb[sizeof(verb) - 1] = '\0';
            if (*empty == 0 && q98s_holds(q98s_text, "Empty")) {
                *empty = id;
            }
        }
        probe_start("cm");
        probe_u32("i", (DWORD) index);
        probe_s32("id", (long) id);
        probe_hex("st", state);
        probe_hex("hr", (DWORD) asked);
        probe_short_text("vb", asked == 0 && verb[0] != '\0' ? verb : "-");
        probe_short_text("t", q98s_text[0] != '\0' ? q98s_text : "-");
        probe_end();
    }
    probe_start("cmn");
    probe_s32("n", (long) count);
    probe_end();
}

/*
 * Empty Recycle Bin as a person picks it on the bin's icon: the desktop's
 * folder, the bin's pidl under it, that item's IContextMenu, its "Empty" item
 * invoked with the owner window. Each step that fails says so, and the Empty is
 * left to SHOTSB5.
 */
static void q98s_empty(void)
{
    Q98sInvoke info;
    void *desktop = NULL;
    void *pidl = NULL;
    void *menu = NULL;
    HMENU popup = NULL;
    HANDLE watch;
    LONG answer;
    DWORD start;
    DWORD error;
    UINT empty = 0;
    UINT used = 0;
    const char *step = "done";

    if (q98s_desktop_folder == NULL || q98s_special == NULL) {
        q98s_missing("cmx", "SHGetDesktopFolder");
        return;
    }
    answer = q98s_desktop_folder(&desktop);
    probe_start("cmd");
    probe_hex("hr", (DWORD) answer);
    probe_str("f", desktop != NULL ? "s" : "0");
    probe_end();
    if (answer != 0 || desktop == NULL) {
        step = "desktop";
        desktop = NULL;
    } else {
        answer = q98s_special(q98s_owner, Q98S_CSIDL_BITBUCKET, &pidl);
        probe_start("cmp");
        probe_hex("hr", (DWORD) answer);
        probe_str("p", pidl != NULL ? "s" : "0");
        if (pidl != NULL) {
            probe_u32("cb", q98s_get16((const BYTE *) pidl));
        }
        probe_end();
        if (answer != 0 || pidl == NULL) {
            step = "pidl";
        }
    }
    if (desktop != NULL && pidl != NULL && answer == 0) {
        void **methods = *(void ***) desktop;
        const void *items[1];

        items[0] = pidl;
        answer = ((Q98sUiObject) methods[10])(desktop, q98s_owner, 1, items, &q98s_iid_menu, NULL,
                                              &menu);
        probe_start("cmu");
        probe_hex("hr", (DWORD) answer);
        probe_str("m", menu != NULL ? "s" : "0");
        probe_end();
        if (answer != 0 || menu == NULL) {
            step = "menu";
            menu = NULL;
        }
    }
    if (menu != NULL) {
        void **methods = *(void ***) menu;

        popup = CreatePopupMenu();
        answer = ((Q98sQueryMenu) methods[3])(menu, popup, 0, 1, 0x7FFF, Q98S_CMF_NORMAL);
        /* A success's low word counts the command identifiers the menu took. */
        used = answer < 0 ? 0 : (UINT) (answer & 0xFFFF);
        probe_start("cmq");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        q98s_menu_items(menu, popup, used, &empty);
        if (empty == 0) {
            step = "noempty";
        } else {
            probe_zero(&info, sizeof(info));
            info.cbSize = sizeof(info);
            info.hwnd = q98s_owner;
            info.lpVerb = (LPCSTR) (DWORD) (empty - 1);
            info.nShow = SW_SHOWNORMAL;
            watch = q98s_watch_start(1, Q98S_BOX_POLLS);
            q98s_arm();
            start = GetTickCount();
            answer = ((Q98sInvokeCommand) methods[4])(menu, &info);
            error = GetLastError();
            start = GetTickCount() - start;
            q98s_watch_stop_now(watch);
            probe_start("cmi");
            probe_u32("id", empty);
            probe_hex("hr", (DWORD) answer);
            q98s_err("e", error);
            probe_u32("el", q98s_tenths(start));
            probe_end();
            q98s_watch_lines("empty");
        }
        ((Q98sRelease) methods[2])(menu);
        DestroyMenu(popup);
    }
    if (pidl != NULL && q98s_shfree != NULL) {
        q98s_shfree(pidl);
    }
    if (desktop != NULL) {
        ((Q98sRelease) (*(void ***) desktop)[2])(desktop);
    }
    probe_start("cmx");
    probe_str("step", step);
    probe_end();
}

static void q98s_bin(void)
{
    DWORD c_bin;
    DWORD d_bin;
    int restored = 1;

    q98s_phase("setup");
    q98s_second = q98s_find_second();
    probe_start("drv");
    probe_str("second", q98s_second != '\0' ? "s" : "none");
    if (q98s_second != '\0') {
        q98s_text[0] = q98s_second;
        q98s_text[1] = '\0';
        probe_str("d", q98s_text);
    }
    probe_end();
    q98s_free_line('C');
    if (q98s_second != '\0') {
        q98s_free_line(q98s_second);
    }
    q98s_bin_setup();

    q98s_phase("classes");
    q98s_tree("folder", HKEY_CLASSES_ROOT, "Folder");
    q98s_tree("dir", HKEY_CLASSES_ROOT, "Directory");
    q98s_tree("drive", HKEY_CLASSES_ROOT, "Drive");
    q98s_tree("bin", HKEY_CLASSES_ROOT, Q98S_BIN_CLSID);

    q98s_phase("keys");
    q98s_key_save(Q98S_K_BBLM, "bblm", HKEY_LOCAL_MACHINE, Q98S_EXPLORER "\\BitBucket");
    q98s_key_save(Q98S_K_BBCU, "bbcu", HKEY_CURRENT_USER, Q98S_EXPLORER "\\BitBucket");
    q98s_key_save(Q98S_K_ICON, "icon", HKEY_CLASSES_ROOT, Q98S_BIN_CLSID "\\DefaultIcon");
    c_bin = GetFileAttributesA("C:\\RECYCLED");
    d_bin = 0xFFFFFFFFUL;
    if (q98s_second != '\0') {
        q98s_bin_dir(q98s_second, q98s_path);
        d_bin = GetFileAttributesA(q98s_path);
    }
    probe_start("bpre");
    probe_hex("c", c_bin);
    probe_hex("d", d_bin);
    probe_end();
    if (q98s_file_op == NULL) {
        q98s_missing("bin", "SHFileOperationA");
    } else if (c_bin != 0xFFFFFFFFUL || d_bin != 0xFFFFFFFFUL) {
        /* Never another's bin: only one this probe makes is taken apart again. */
        probe_start("bin");
        probe_str("skip", "there");
        probe_end();
    } else {
        q98s_owner_make();
        q98s_phase("sizes");
        q98s_sizes_on('C');
        if (q98s_second != '\0') {
            q98s_sizes_on(q98s_second);
        }
        if (!q98s_too_late("boxes")) {
            q98s_phase("boxes");
            SetForegroundWindow(q98s_owner);
            q98s_boxes_phase();
        }
        if (!q98s_too_late("empty")) {
            q98s_phase("empty");
            q98s_empty();
            q98s_pump(300);
            q98s_bin_list('C', "empty");
            q98s_info('C', "empty", 2);
            if (q98s_second != '\0') {
                q98s_bin_list(q98s_second, "empty");
                q98s_info(q98s_second, "empty", 2);
            }
            q98s_key_diff(Q98S_K_ICON, "empty");
        }
        if (!q98s_too_late("again")) {
            q98s_phase("again");
            q98s_join(q98s_path, Q98S_WORK, "A1.TXT");
            q98s_list_add(0, q98s_path);
            q98s_delete("again", FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO, NULL, q98s_path,
                        NULL, 0);
            q98s_info('C', "again", 2);
            q98s_bin_list('C', "again");
            q98s_key_diff(Q98S_K_ICON, "again");
        }
        q98s_phase("restore");
        q98s_key_diff(Q98S_K_BBLM, "end");
        q98s_key_diff(Q98S_K_BBCU, "end");
        restored &= q98s_bin_remove('C');
        if (q98s_second != '\0') {
            restored &= q98s_bin_remove(q98s_second);
        }
        DestroyWindow(q98s_owner);
        q98s_pump(50);
    }
    restored &= q98s_key_restore(Q98S_K_BBLM);
    restored &= q98s_key_restore(Q98S_K_BBCU);
    restored &= q98s_key_restore(Q98S_K_ICON);
    q98s_bin_cleanup();
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- recent ------------------------------------------------------------------------- */

static int q98s_recent_where(void)
{
    void *pidl = NULL;
    DWORD length;

    q98s_recent[0] = '\0';
    if (q98s_special(NULL, Q98S_CSIDL_RECENT, &pidl) != 0 || pidl == NULL) {
        return 0;
    }
    if (!q98s_path_of(pidl, q98s_recent)) {
        q98s_recent[0] = '\0';
    }
    if (q98s_shfree != NULL) {
        q98s_shfree(pidl);
    }
    length = q98s_length(q98s_recent);
    /* The clear deletes "*.*" in this folder: it must be the Recent folder itself. */
    return length > 9 && lstrcmpiA(q98s_recent + length - 7, "\\Recent") == 0 &&
           q98s_exists(q98s_recent);
}

/* Whether @p name is one of the Recent folder's saved files. */
static int q98s_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q98s_saved_count; index++) {
        if (lstrcmpiA(q98s_saved[index].name, name) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * Keeps each file of the Recent folder: its bytes, attributes and times. The
 * read goes through a writer that sets the access date it found, so that
 * reading moves nothing.
 */
static void q98s_recent_save(void)
{
    HANDLE search;
    HANDLE file;
    DWORD got;

    q98s_saved_count = 0;
    q98s_saved_complete = 1;
    q98s_join(q98s_file_path, q98s_recent, "*.*");
    search = FindFirstFileA(q98s_file_path, &q98s_find);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        Q98sSaved *saved;

        if (q98s_dots(q98s_find.cFileName)) {
            continue;
        }
        if ((q98s_find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || q98s_saved_count >= 16 ||
            q98s_find.nFileSizeHigh != 0 || q98s_find.nFileSizeLow > 4096) {
            q98s_saved_complete = 0;
            continue;
        }
        saved = &q98s_saved[q98s_saved_count];
        q98s_copy(saved->name, q98s_find.cFileName, MAX_PATH);
        saved->attributes = q98s_find.dwFileAttributes;
        saved->made = q98s_find.ftCreationTime;
        saved->used = q98s_find.ftLastAccessTime;
        saved->written = q98s_find.ftLastWriteTime;
        saved->size = q98s_find.nFileSizeLow;
        q98s_join(q98s_file_path, q98s_recent, saved->name);
        got = 0;
        file = CreateFileA(q98s_file_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ReadFile(file, saved->data, saved->size, &got, NULL);
            SetFileTime(file, NULL, &saved->used, NULL);
            CloseHandle(file);
        } else {
            /* A read-only file: its access date moves, and the put-back sets it again. */
            got = q98s_read_file(q98s_file_path, saved->data, saved->size);
        }
        if (got != saved->size) {
            q98s_saved_complete = 0;
        }
        q98s_saved_count++;
    } while (FindNextFileA(search, &q98s_find));
    FindClose(search);
}

/* The Recent folder's file names into @p names; answers how many there are. */
static DWORD q98s_recent_names(char names[][Q98S_TEXT], DWORD cap)
{
    HANDLE search;
    DWORD count = 0;

    q98s_join(q98s_file_path, q98s_recent, "*.*");
    search = FindFirstFileA(q98s_file_path, &q98s_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (q98s_dots(q98s_find.cFileName)) {
            continue;
        }
        if (count < cap) {
            q98s_copy(names[count], q98s_find.cFileName, Q98S_TEXT);
        }
        count++;
    } while (FindNextFileA(search, &q98s_find));
    FindClose(search);
    return count;
}

static int q98s_name_in(char names[][Q98S_TEXT], DWORD count, const char *name)
{
    DWORD index;

    for (index = 0; index < count && index < 48; index++) {
        if (lstrcmpiA(names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* The RecentDocs key now: how many values, and MRUList into q98s_mru. */
static DWORD q98s_recent_key(void)
{
    HKEY handle = NULL;
    DWORD values = 0;
    DWORD size = sizeof(q98s_mru) - 1;
    DWORD type = 0;

    q98s_mru[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q98S_EXPLORER "\\RecentDocs", 0, KEY_READ, &handle) !=
        ERROR_SUCCESS) {
        return 0xFFFFFFFFUL;
    }
    for (values = 0; values < 64; values++) {
        DWORD name_size = sizeof(q98s_name);

        if (RegEnumValueA(handle, values, q98s_name, &name_size, NULL, NULL, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
    }
    if (RegQueryValueExA(handle, "MRUList", NULL, &type, (BYTE *) q98s_mru, &size) !=
        ERROR_SUCCESS) {
        q98s_mru[0] = '\0';
    }
    q98s_mru[sizeof(q98s_mru) - 1] = '\0';
    RegCloseKey(handle);
    return values;
}

/* A link's LinkInfo local path: the folder SHELL32 pointed it at. */
static void q98s_link_target(const char *step, const char *name)
{
    DWORD size;
    DWORD flags;
    DWORD at = 0x4C;

    q98s_join(q98s_file_path, q98s_recent, name);
    size = q98s_read_file(q98s_file_path, q98s_buffer, sizeof(q98s_buffer) - 1);
    q98s_buffer[size] = 0;
    q98s_other[0] = '\0';
    if (size >= 0x4C) {
        flags = q98s_get32(q98s_buffer + 0x14);
        if ((flags & 1) && at + 2 <= size) {
            at += 2 + q98s_get16(q98s_buffer + at);
        }
        if ((flags & 2) && at + 28 <= size) {
            DWORD local = q98s_get32(q98s_buffer + at + 16);

            if (local != 0 && at + local < size) {
                q98s_copy(q98s_other, (const char *) q98s_buffer + at + local, MAX_PATH);
            }
        }
    }
    probe_start("lkt");
    probe_str("k", step);
    probe_short_text("n", name);
    probe_u32("sz", size);
    probe_end();
    q98s_text_line("lktp", step, NULL, q98s_other);
}

/*
 * After one add: the links that came and went, how many values RecentDocs
 * holds and its MRUList, written in full when it changed.
 */
static void q98s_after_add(const char *step, int targets)
{
    static char old_mru[Q98S_TEXT];
    DWORD index;
    DWORD fresh = 0;
    DWORD gone = 0;
    DWORD values;

    q98s_after_count = q98s_recent_names(q98s_after, 48);
    for (index = 0; index < q98s_after_count && index < 48; index++) {
        if (!q98s_name_in(q98s_before, q98s_before_count, q98s_after[index])) {
            fresh++;
            probe_start("rcn");
            probe_str("k", step);
            probe_short_text("n", q98s_after[index]);
            probe_end();
        }
    }
    for (index = 0; index < q98s_before_count && index < 48; index++) {
        if (!q98s_name_in(q98s_after, q98s_after_count, q98s_before[index])) {
            gone++;
            probe_start("rcg");
            probe_str("k", step);
            probe_short_text("n", q98s_before[index]);
            probe_end();
        }
    }
    values = q98s_recent_key();
    probe_start("rca");
    probe_str("k", step);
    probe_u32("files", q98s_after_count);
    probe_u32("nw", fresh);
    probe_u32("gn", gone);
    probe_s32("kn", (long) values);
    probe_u32("ml", q98s_length(q98s_mru));
    probe_end();
    if (lstrcmpA(old_mru, q98s_mru) != 0) {
        q98s_text_line("rcm", step, NULL, q98s_mru);
        q98s_copy(old_mru, q98s_mru, sizeof(old_mru));
    }
    if (targets) {
        for (index = 0; index < q98s_after_count && index < 48; index++) {
            if ((q98s_after[index][0] == 'R' || q98s_after[index][0] == 'r') &&
                (q98s_after[index][1] == 'E' || q98s_after[index][1] == 'e') &&
                (q98s_after[index][2] == 'A' || q98s_after[index][2] == 'a')) {
                q98s_link_target(step, q98s_after[index]);
            }
        }
    }
    for (index = 0; index < q98s_after_count && index < 48; index++) {
        q98s_copy(q98s_before[index], q98s_after[index], Q98S_TEXT);
    }
    q98s_before_count = q98s_after_count;
}

static void q98s_add(const char *step, const char *path, int targets)
{
    DWORD start;
    DWORD error;

    q98s_arm();
    start = GetTickCount();
    q98s_add_recent(SHARD_PATH, path);
    error = GetLastError();
    start = GetTickCount() - start;
    probe_start("add");
    probe_str("k", step);
    q98s_err("e", error);
    probe_u32("el", q98s_tenths(start));
    probe_end();
    q98s_after_add(step, targets);
}

/* RecentDocs' values: each one's name, size and the document's name it begins with. */
static void q98s_recent_values(const char *step)
{
    HKEY handle = NULL;
    DWORD index;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q98S_EXPLORER "\\RecentDocs", 0, KEY_READ, &handle) !=
        ERROR_SUCCESS) {
        probe_start("rdv");
        probe_str("k", step);
        probe_str("key", "none");
        probe_end();
        return;
    }
    for (index = 0; index < 48; index++) {
        DWORD name_size = sizeof(q98s_name);
        DWORD data_size = sizeof(q98s_buffer) - 1;
        DWORD type = 0;

        if (RegEnumValueA(handle, index, q98s_name, &name_size, NULL, &type, q98s_buffer,
                          &data_size) != ERROR_SUCCESS) {
            break;
        }
        q98s_buffer[data_size] = 0;
        probe_start("rdv");
        probe_str("k", step);
        probe_short_text("v", q98s_name);
        probe_u32("t", type);
        probe_u32("sz", data_size);
        probe_short_text("d", (const char *) q98s_buffer);
        probe_end();
    }
    RegCloseKey(handle);
}

static DWORD q98s_recent_drop_new(void)
{
    HANDLE search;
    DWORD dropped = 0;
    DWORD count = 0;
    DWORD index;

    q98s_join(q98s_file_path, q98s_recent, "*.*");
    search = FindFirstFileA(q98s_file_path, &q98s_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (q98s_dots(q98s_find.cFileName) || q98s_recent_known(q98s_find.cFileName) ||
            count >= 48) {
            continue;
        }
        q98s_copy(q98s_after[count], q98s_find.cFileName, Q98S_TEXT);
        count++;
    } while (FindNextFileA(search, &q98s_find));
    FindClose(search);
    /* Deleted once the search is closed, so that nothing goes from under it. */
    for (index = 0; index < count; index++) {
        q98s_join(q98s_tree_item[0], q98s_recent, q98s_after[index]);
        SetFileAttributesA(q98s_tree_item[0], FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(q98s_tree_item[0])) {
            dropped++;
        }
    }
    return dropped;
}

/* Writes the saved files back where they are missing, with their times and attributes. */
static int q98s_recent_put_back(void)
{
    DWORD index;
    DWORD written = 0;
    DWORD same = 0;
    DWORD files;
    HANDLE file;

    for (index = 0; index < q98s_saved_count; index++) {
        Q98sSaved *saved = &q98s_saved[index];

        q98s_join(q98s_file_path, q98s_recent, saved->name);
        if (!q98s_exists(q98s_file_path)) {
            file = CreateFileA(q98s_file_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
            if (file != INVALID_HANDLE_VALUE) {
                DWORD done = 0;

                WriteFile(file, saved->data, saved->size, &done, NULL);
                SetFileTime(file, &saved->made, &saved->used, &saved->written);
                CloseHandle(file);
                SetFileAttributesA(q98s_file_path, saved->attributes);
                written++;
            }
        }
    }
    for (index = 0; index < q98s_saved_count; index++) {
        Q98sSaved *saved = &q98s_saved[index];
        HANDLE search;
        DWORD size;

        q98s_join(q98s_file_path, q98s_recent, saved->name);
        search = FindFirstFileA(q98s_file_path, &q98s_find);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        FindClose(search);
        size = q98s_find.nFileSizeLow;
        probe_start("rsr");
        probe_u32("i", index);
        probe_u32("sz", (DWORD) (size == saved->size));
        probe_u32("at", (DWORD) (q98s_find.dwFileAttributes == saved->attributes));
        probe_u32("ct", (DWORD) q98s_same_time(&q98s_find.ftCreationTime, &saved->made));
        probe_u32("lt", (DWORD) q98s_same_time(&q98s_find.ftLastAccessTime, &saved->used));
        probe_u32("wt", (DWORD) q98s_same_time(&q98s_find.ftLastWriteTime, &saved->written));
        probe_end();
        if (size == saved->size && q98s_find.dwFileAttributes == saved->attributes &&
            q98s_same_time(&q98s_find.ftCreationTime, &saved->made) &&
            q98s_same_time(&q98s_find.ftLastWriteTime, &saved->written)) {
            same++;
        }
    }
    files = q98s_recent_names(q98s_after, 48);
    probe_start("rsv");
    probe_u32("n", q98s_saved_count);
    probe_u32("wrote", written);
    probe_u32("same", same);
    probe_u32("files", files);
    probe_end();
    probe_check(files == q98s_saved_count && same == q98s_saved_count, "recent_put_back");
    return files == q98s_saved_count && same == q98s_saved_count;
}

/* The temporary classes; answers 1 when they were made, none having been there. */
static int q98s_classes_make(void)
{
    HKEY key;
    DWORD index;
    DWORD there = 0;
    DWORD made = 0;

    for (index = 0; index < 5; index++) {
        const Q98sClass *one = &q98s_classes[index];

        if (RegOpenKeyA(HKEY_CLASSES_ROOT, one->extension, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
            there++;
        }
        if (one->class_name != NULL &&
            RegOpenKeyA(HKEY_CLASSES_ROOT, one->class_name, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
            there++;
        }
    }
    if (there == 0) {
        for (index = 0; index < 5; index++) {
            const Q98sClass *one = &q98s_classes[index];

            if (RegCreateKeyA(HKEY_CLASSES_ROOT, one->extension, &key) == ERROR_SUCCESS) {
                if (one->class_name != NULL) {
                    RegSetValueA(key, NULL, REG_SZ, one->class_name, q98s_length(one->class_name));
                }
                RegCloseKey(key);
                made++;
            }
            if (one->description != NULL &&
                RegSetValueA(HKEY_CLASSES_ROOT, one->class_name, REG_SZ, one->description,
                             q98s_length(one->description)) == ERROR_SUCCESS) {
                made++;
            }
            if (one->verb_key != NULL &&
                RegSetValueA(HKEY_CLASSES_ROOT, one->verb_key, REG_SZ, one->command,
                             q98s_length(one->command)) == ERROR_SUCCESS) {
                made++;
            }
        }
    }
    probe_start("cls");
    probe_u32("there", there);
    probe_u32("made", made);
    probe_end();
    return there == 0;
}

static int q98s_classes_drop(void)
{
    HKEY key;
    DWORD index;
    DWORD left = 0;

    for (index = 0; index < 5; index++) {
        const Q98sClass *one = &q98s_classes[index];

        RegDeleteKeyA(HKEY_CLASSES_ROOT, one->extension);
        if (one->description != NULL) {
            RegDeleteKeyA(HKEY_CLASSES_ROOT, one->class_name);
        }
    }
    for (index = 0; index < 5; index++) {
        const Q98sClass *one = &q98s_classes[index];

        if (RegOpenKeyA(HKEY_CLASSES_ROOT, one->extension, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
            left++;
        }
        if (one->class_name != NULL &&
            RegOpenKeyA(HKEY_CLASSES_ROOT, one->class_name, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
            left++;
        }
    }
    probe_start("clsx");
    probe_u32("left", left);
    probe_end();
    probe_check(left == 0, "classes_dropped");
    return left == 0;
}

static void q98s_recent_files(void)
{
    char name[16];
    DWORD made = 0;
    DWORD index;

    q98s_tmp_made = !q98s_exists(Q98S_TMP);
    CreateDirectoryA(Q98S_TMP, NULL);
    if (q98s_exists(Q98S_RWORK)) {
        q98s_remove_tree(Q98S_RWORK, 0);
    }
    CreateDirectoryA(Q98S_RWORK, NULL);
    CreateDirectoryA(Q98S_RWORK "\\ONE", NULL);
    CreateDirectoryA(Q98S_RWORK "\\TWO", NULL);
    made += (DWORD) q98s_write_text(Q98S_RWORK "\\ONE\\Readme.txt", "Q98 one\r\n");
    made += (DWORD) q98s_write_text(Q98S_RWORK "\\TWO\\Readme.txt", "Q98 two\r\n");
    for (index = 0; index < 5; index++) {
        q98s_join(q98s_path, Q98S_RWORK, q98s_classes[index].document);
        made += (DWORD) q98s_write_text(q98s_path, "Q98 class\r\n");
    }
    for (index = 0; index < 25; index++) {
        q98s_copy(name, "Q98D00.TXT", sizeof(name));
        name[4] = (char) ('0' + (index + 1) / 10);
        name[5] = (char) ('0' + (index + 1) % 10);
        q98s_join(q98s_path, Q98S_RWORK, name);
        made += (DWORD) q98s_write_text(q98s_path, "Q98 document\r\n");
    }
    probe_start("setup");
    probe_u32("tmp", (DWORD) q98s_tmp_made);
    probe_u32("files", made);
    probe_end();
}

static void q98s_recent_entry(void)
{
    char directory[MAX_PATH];
    char name[16];
    char step[8];
    DWORD index;
    DWORD start;
    DWORD error;
    DWORD files;
    DWORD dropped;
    int restored = 1;

    q98s_phase("setup");
    if (q98s_add_recent == NULL || q98s_special == NULL || q98s_path_of == NULL) {
        q98s_missing("recent", "SHAddToRecentDocs");
        return;
    }
    if (!q98s_recent_where()) {
        q98s_text_line("rcw", "bad", NULL, q98s_recent);
        return;
    }
    q98s_text_line("rcw", "ok", NULL, q98s_recent);
    q98s_key_save(Q98S_K_RDCU, "rd", HKEY_CURRENT_USER, Q98S_EXPLORER "\\RecentDocs");
    q98s_key_save(Q98S_K_RDLM, "rdlm", HKEY_LOCAL_MACHINE, Q98S_EXPLORER "\\RecentDocs");
    q98s_recent_save();
    q98s_before_count = q98s_recent_names(q98s_before, 48);
    probe_start("rcb");
    probe_u32("n", q98s_saved_count);
    probe_u32("ok", (DWORD) q98s_saved_complete);
    probe_u32("files", q98s_before_count);
    probe_end();
    for (index = 0; index < q98s_before_count && index < 48; index++) {
        probe_start("rcf");
        probe_u32("i", index);
        probe_short_text("n", q98s_before[index]);
        probe_end();
    }
    q98s_recent_files();
    q98s_after_add("before", 1);
    q98s_recent_values("before");

    q98s_phase("readme");
    q98s_add("rd1", Q98S_RWORK "\\ONE\\Readme.txt", 1);
    q98s_add("rd2", Q98S_RWORK "\\TWO\\Readme.txt", 1);
    q98s_add("rd1b", Q98S_RWORK "\\ONE\\Readme.txt", 1);

    q98s_phase("classes");
    q98s_classes_made = q98s_classes_make();
    if (q98s_classes_made) {
        for (index = 0; index < 5; index++) {
            q98s_join(q98s_path, Q98S_RWORK, q98s_classes[index].document);
            q98s_add(q98s_classes[index].tag, q98s_path, 0);
        }
    }

    q98s_phase("cap");
    for (index = 0; index < 25; index++) {
        if (q98s_too_late("cap")) {
            break;
        }
        q98s_copy(name, "Q98D00.TXT", sizeof(name));
        name[4] = (char) ('0' + (index + 1) / 10);
        name[5] = (char) ('0' + (index + 1) % 10);
        q98s_join(q98s_path, Q98S_RWORK, name);
        step[0] = 'd';
        step[1] = name[4];
        step[2] = name[5];
        step[3] = '\0';
        q98s_add(step, q98s_path, 0);
    }
    q98s_recent_values("cap");

    /* No document: the shell empties the folder and frees its list (85:111-135). */
    q98s_phase("clear");
    if (q98s_saved_complete) {
        directory[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, directory);
        SetCurrentDirectoryA(q98s_recent);
        q98s_arm();
        start = GetTickCount();
        q98s_add_recent(SHARD_PATH, NULL);
        error = GetLastError();
        start = GetTickCount() - start;
        SetCurrentDirectoryA(directory);
        files = q98s_recent_names(q98s_after, 48);
        probe_start("rcl");
        q98s_err("e", error);
        probe_u32("el", q98s_bucket(start));
        probe_u32("files", files);
        probe_end();
        q98s_key_diff(Q98S_K_RDCU, "clear");
        q98s_key_diff(Q98S_K_RDLM, "clear");
    } else {
        probe_start("rcl");
        probe_str("skip", "unsaved");
        probe_end();
    }
    q98s_phase("restore");
    dropped = q98s_recent_drop_new();
    probe_start("rcd");
    probe_u32("dropped", dropped);
    probe_end();
    restored &= q98s_recent_put_back();
    restored &= q98s_key_restore(Q98S_K_RDCU);
    restored &= q98s_key_restore(Q98S_K_RDLM);
    if (q98s_classes_made) {
        restored &= q98s_classes_drop();
    }
    q98s_remove_tree(Q98S_RWORK, 0);
    if (q98s_tmp_made) {
        RemoveDirectoryA(Q98S_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", (DWORD) !q98s_exists(Q98S_RWORK));
    probe_end();
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- the entry ------------------------------------------------------------------ */

void w95t_entry(void)
{
    char depth[8];
    int recent;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q98s_started = GetTickCount();
    q98s_instance = GetModuleHandleA(NULL);
    probe_zero(depth, sizeof(depth));
    /* Never one entry inside another, should a shell call start this program again. */
    if (GetEnvironmentVariableA(Q98S_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q98S_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q98S_DEPTH, "1");
    recent = probe_has_argument(Q98S_RECENT_WORD);
    q98s_id = recent ? Q98S_RECENT_ID : Q98S_BIN_ID;
    probe_begin(q98s_id);
    probe_in_init(q98s_id);
    probe_env("start");
    q98s_bind();
    if (recent) {
        q98s_recent_entry();
    } else {
        q98s_bin();
    }
    q98s_phase_end();
    probe_env("end");
    probe_finish();
}
