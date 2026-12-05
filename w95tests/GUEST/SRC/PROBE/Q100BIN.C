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
 * SHFileOperationA as Windows 95's SHELL32 runs it, past Q85SHL2 and
 * Q98SHL3: the Recycle Bin's desktop.ini and INFO while its writer thread
 * races the caller, the bin's icon, the boxes' owners and timing, a slow
 * delete, and the copy engine's boxes. Three entries share this program, each
 * with its own trace and every phase announced on a "phase" line:
 *
 *   Q100BIN (/bin), on copy B under Explorer, after the folder modes:
 *     - start: C:\RECYCLED, desktop.ini byte for byte with its attributes,
 *       INFO's size and header, the bin's DefaultIcon; a bin that holds
 *       anything is emptied first through its own context menu;
 *     - del1, del2, del3: one file silently, two files with the confirmation
 *       (owned) and one with no owner; after each call desktop.ini at once,
 *       then INFO's size, the DefaultIcon and desktop.ini's size and
 *       attributes polled every 25 ms for up to 3 s, each change with its time;
 *     - flush: WritePrivateProfileStringA(NULL, NULL, NULL, desktop.ini), then
 *       its bytes again;
 *     - empty: Empty Recycle Bin through the bin's IContextMenu with four
 *       items in it: the box's every control, visible or not, its owner; then
 *       desktop.ini at once, polled for 3 s, and after a flush;
 *     - fail: a file held open by this program deleted into the empty bin:
 *       the answer, the box, and whether INFO or the icon moves in 3 s.
 *   Q100BINS (/slow), on copy B after Q100BIN: a folder of up to 520 files
 *     deleted into the bin in one call: every window the call brings up (the
 *     progress window, cancelled if the call passes 10 s), with a second
 *     SHFileOperationA from another thread 300 ms into the first (does it
 *     wait, run beside it or fail?); INFO's record count after it (past the
 *     500 files that flush it at once); then the bin emptied, its progress
 *     window read and capped the same way.
 *   Q100BINC (/copy), on copy A among the programs that may leave a box: the
 *     replace box for a text file, a bitmap and a program, each control's text
 *     and each icon's CRC against the files' own icons and SHELL32's generic
 *     document and program icons, answered No; FOF_RENAMEONCOLLISION with
 *     FOF_WANTMAPPINGHANDLE, the name mappings read and freed; a file copied
 *     onto itself; a folder copied and moved; a missing source with and
 *     without FOF_SILENT; a delete with no FOF_ALLOWUNDO, with no owner and
 *     with one: the box's owner.
 *
 * Every box is read by a watcher thread, which only records and answers; this
 * thread writes every line once the call has returned. Times are milliseconds
 * from timeGetTime (GetTickCount where WINMM is missing, "tick=1"): they are
 * the run's, for a test to mask. /bin and /slow change the bin for good, so
 * they refuse to run ("skip|nocopyb") without C:\W95T\COPYB.TXT and pass with
 * "absent" where no taskbar is; they leave the bin empty. /copy works in
 * C:\W95T\TMP\Q1BC, which it removes, and touches neither the bin nor the
 * registry. Every SHELL32 call is taken with GetProcAddress, SHFree by its
 * ordinal, so the program starts where SHELL32 lacks them and says so.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define QBN_BIN_ID "Q100BIN"
#define QBN_SLOW_ID "Q100BINS"
#define QBN_COPY_ID "Q100BINC"
#define QBN_SLOW_WORD "/slow"
#define QBN_COPY_WORD "/copy"
#define QBN_DEPTH "Q1BNDEPTH"
#define QBN_CODE 0x10B10000UL
#define QBN_SENTINEL 0x1B1BUL
#define QBN_KEPT 0xC0DEC0DEUL
#define QBN_MARKER "C:\\W95T\\COPYB.TXT"
#define QBN_TMP "C:\\W95T\\TMP"
#define QBN_BWORK "C:\\W95T\\TMP\\Q1BN"
#define QBN_SWORK "C:\\W95T\\TMP\\Q1BS"
#define QBN_MANY "C:\\W95T\\TMP\\Q1BS\\MANY"
#define QBN_ONE "C:\\W95T\\TMP\\Q1BS\\ONE.TXT"
#define QBN_CWORK "C:\\W95T\\TMP\\Q1BC"
#define QBN_BIN "C:\\RECYCLED"
#define QBN_INI "C:\\RECYCLED\\desktop.ini"
#define QBN_INFO "C:\\RECYCLED\\INFO"
#define QBN_ICON_KEY "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"
#define QBN_OWNER_CLASS "W95T_Q1BN"
#define QBN_TEXT 64

/* Past this a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define QBN_LATE_MS 28000UL
#define QBN_POLL_MS 25
#define QBN_SETTLE_MS 600
#define QBN_WATCH_MS 20
#define QBN_READ_POLLS 3
#define QBN_GIVE_UP_POLLS 200
#define QBN_BOXES 12
#define QBN_KIDS 16
#define QBN_KID_TEXT 96
#define QBN_CHANGES 24
#define QBN_MANY_FILES 520
#define QBN_MAKE_MS 7000UL
#define QBN_CAP_MS 10000UL
#define QBN_HELPER_DELAY_MS 300

/* The icon cell icons are drawn into for their CRCs. */
#define QBN_CELL 48
#define QBN_TEAL RGB(0, 128, 128)

/* ---- Windows 95's shell names, which the 1994 headers predate ------------------------ */

#define QBN_FO_MOVE 0x0001
#define QBN_FO_COPY 0x0002
#define QBN_FO_DELETE 0x0003
#define QBN_FOF_SILENT 0x0004
#define QBN_FOF_RENAMEONCOLLISION 0x0008
#define QBN_FOF_NOCONFIRMATION 0x0010
#define QBN_FOF_WANTMAPPINGHANDLE 0x0020
#define QBN_FOF_ALLOWUNDO 0x0040
#define QBN_FOF_NOCONFIRMMKDIR 0x0200
#define QBN_CSIDL_BITBUCKET 0x000A
#define QBN_SHGFI_ICON 0x0100
#define QBN_STM_GETICON 0x0171
#define QBN_SS_TYPEMASK 0x001FL

/* SHFILEOPSTRUCTA, byte-packed in Windows 95's SHELL32 (Q85SHL2.C:189-199). */
#define QBN_OP_SIZE 30
#define QBN_OP_OWNER 0
#define QBN_OP_FUNC 4
#define QBN_OP_FROM 8
#define QBN_OP_TO 12
#define QBN_OP_FLAGS 16
#define QBN_OP_ABORTED 18
#define QBN_OP_MAPPINGS 22

/* INFO: a 20-byte header, then 280-byte records (85:161-174). */
#define QBN_INFO_HEAD 20
#define QBN_INFO_RECORD 280

/* What the watcher does with a box that asks something. */
#define QBN_ANSWER_YES 1
#define QBN_ANSWER_NO 2

typedef struct QbnGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} QbnGuid;

/* CMINVOKECOMMANDINFO as Windows 95 has it. */
typedef struct QbnInvoke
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
} QbnInvoke;

typedef struct QbnFileInfo
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} QbnFileInfo;

typedef int(WINAPI *QbnFileOperation)(void *operation);
typedef LONG(WINAPI *QbnSpecialFolder)(HWND owner, int folder, void **pidl);
typedef void(WINAPI *QbnFree)(void *block);
typedef LONG(WINAPI *QbnDesktopFolder)(void **folder);
typedef DWORD(WINAPI *QbnGetFileInfo)(LPCSTR path, DWORD attributes, QbnFileInfo *info,
                                      UINT size, UINT flags);
typedef HICON(WINAPI *QbnExtractIcon)(HINSTANCE instance, LPCSTR file, UINT index);
typedef void(WINAPI *QbnFreeMappings)(HANDLE mappings);
typedef DWORD(WINAPI *QbnClock)(void);
typedef ULONG(WINAPI *QbnRelease)(void *self);
typedef LONG(WINAPI *QbnUiObject)(void *self, HWND owner, UINT count, const void **items,
                                  const QbnGuid *iid, UINT *reserved, void **out);
typedef LONG(WINAPI *QbnQueryMenu)(void *self, HMENU menu, UINT index, UINT first, UINT last,
                                   UINT flags);
typedef LONG(WINAPI *QbnInvokeCommand)(void *self, QbnInvoke *info);

typedef struct QbnBind
{
    FARPROC *slot;
    const char *name;
    WORD ordinal;
    const char *label;
} QbnBind;

/* One control of a box the watcher read. */
typedef struct QbnKid
{
    char kind;
    long id;
    DWORD visible;
    DWORD style;
    DWORD icon;
    long icon_width;
    long icon_height;
    DWORD icon_crc;
    char text[QBN_KID_TEXT];
} QbnKid;

/* A window the watcher saw come up while a case's call ran. */
typedef struct QbnBox
{
    HWND window;
    HWND owner;
    HWND yes;
    HWND no;
    HWND first_button;
    DWORD first;
    DWORD gone;
    DWORD polls;
    DWORD answer;
    DWORD answered;
    DWORD read;
    DWORD progress;
    DWORD owner_ours;
    DWORD owner_visible;
    RECT rect;
    RECT rect_read;
    RECT owner_rect;
    char class_name[24];
    char owner_class[24];
    char title[QBN_TEXT];
    DWORD kid_count;
    QbnKid kids[QBN_KIDS];
} QbnBox;

/* One change the poll saw: when, and what INFO, the icon and desktop.ini were then. */
typedef struct QbnChange
{
    DWORD at;
    DWORD info_size;
    long icon;
    DWORD ini_size;
    DWORD ini_attributes;
} QbnChange;

/* ---- tables ------------------------------------------------------------------------------ */

static QbnFileOperation qbn_file_op;
static QbnSpecialFolder qbn_special;
static QbnFree qbn_shfree;
static QbnDesktopFolder qbn_desktop_folder;
static QbnGetFileInfo qbn_get_info;
static QbnExtractIcon qbn_extract;
static QbnFreeMappings qbn_free_mappings;
static QbnClock qbn_clock;

static const QbnBind qbn_binds[7] = {
    {(FARPROC *) &qbn_file_op, "SHFileOperationA", 212, "SHFileOperationA"},
    {(FARPROC *) &qbn_special, "SHGetSpecialFolderLocation", 223, "SHGetSpecialFolderLoc"},
    {(FARPROC *) &qbn_shfree, NULL, 195, "#195"},
    {(FARPROC *) &qbn_desktop_folder, "SHGetDesktopFolder", 216, "SHGetDesktopFolder"},
    {(FARPROC *) &qbn_get_info, "SHGetFileInfoA", 218, "SHGetFileInfoA"},
    {(FARPROC *) &qbn_extract, "ExtractIconA", 133, "ExtractIconA"},
    {(FARPROC *) &qbn_free_mappings, "SHFreeNameMappings", 214, "SHFreeNameMappings"},
};

static const QbnGuid qbn_iid_menu = {0x000214E4UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* ---- state ------------------------------------------------------------------------------- */

static const char *qbn_id = QBN_BIN_ID;
static HINSTANCE qbn_instance;
static HMODULE qbn_shell;
static DWORD qbn_started;
static const char *qbn_phase_name;
static DWORD qbn_phase_start;
static int qbn_tmp_made;
static char qbn_text[QBN_TEXT];
static char qbn_path[MAX_PATH];
static char qbn_other[MAX_PATH];
static char qbn_list[MAX_PATH * 4 + 2];
static char qbn_to[MAX_PATH + 2];
static BYTE qbn_buffer[4096];
static BYTE qbn_fill[4096];
static WIN32_FIND_DATAA qbn_find;
static char qbn_tree_path[3][MAX_PATH];
static char qbn_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA qbn_tree_find[3];
static HWND qbn_owner;
static DWORD qbn_last_ini_crc;
static DWORD qbn_last_ini_size;

static HDC qbn_cell_dc;
static HBITMAP qbn_cell_dib;
static HGDIOBJ qbn_cell_old;
static BYTE *qbn_cell_bits;

static QbnBox qbn_boxes[QBN_BOXES];
static volatile DWORD qbn_box_count;
static volatile LONG qbn_watch_stop;
static DWORD qbn_watch_began;
static int qbn_watch_policy;
static DWORD qbn_watch_cap;

static QbnChange qbn_changes[QBN_CHANGES];
static DWORD qbn_change_count;

/* The slow delete's second call, made by another thread and printed afterwards. */
static volatile LONG qbn_helper_go;
static DWORD qbn_helper_start;
static DWORD qbn_helper_end;
static int qbn_helper_answer;
static DWORD qbn_helper_error;
static DWORD qbn_helper_aborted;
static DWORD qbn_helper_called;

/* ---- small helpers --------------------------------------------------------------------- */

static DWORD qbn_now(void)
{
    return qbn_clock != NULL ? qbn_clock() : GetTickCount();
}

static void qbn_arm(void)
{
    SetLastError(QBN_SENTINEL);
}

static void qbn_err(const char *key, DWORD error)
{
    if (error == QBN_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void qbn_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD qbn_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void qbn_phase_end(void)
{
    if (qbn_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", qbn_phase_name);
    probe_u32("el", qbn_bucket(GetTickCount() - qbn_phase_start));
    probe_end();
    qbn_phase_name = NULL;
}

static void qbn_phase(const char *name)
{
    qbn_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    qbn_phase_name = name;
    qbn_phase_start = GetTickCount();
}

static int qbn_too_late(const char *phase)
{
    if (GetTickCount() - qbn_started < QBN_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void qbn_pump(DWORD ms)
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

static DWORD qbn_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void qbn_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void qbn_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    qbn_copy(to, directory, MAX_PATH);
    length = qbn_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = qbn_length(to);
    qbn_copy(to + length, name, MAX_PATH - length);
}

static int qbn_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int qbn_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* Whether @p text holds @p word, letter for letter. */
static int qbn_holds(const char *text, const char *word)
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
static void qbn_fields(const char *text)
{
    char piece[25];
    DWORD length = qbn_length(text);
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

static void qbn_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
    to[2] = (BYTE) ((value >> 16) & 0xFF);
    to[3] = (BYTE) ((value >> 24) & 0xFF);
}

static DWORD qbn_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

/* Rows of four DWORDs; a partial last word as "b". */
static void qbn_hex_rows(const char *tag, const char *c, const char *at_step, const BYTE *data,
                         DWORD size)
{
    static const char *const keys[4] = {"d0", "d1", "d2", "d3"};
    DWORD offset;
    DWORD at;

    for (offset = 0; offset < size; offset += 16) {
        probe_start(tag);
        probe_str("c", c);
        probe_str("at", at_step);
        probe_u32("o", offset);
        for (at = 0; at < 16 && offset + at + 4 <= size; at += 4) {
            probe_hex(keys[at / 4], qbn_get32(data + offset + at));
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

static DWORD qbn_read_file(const char *path, BYTE *to, DWORD cap)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0xFFFFFFFFUL;
    }
    if (!ReadFile(file, to, cap, &got, NULL)) {
        got = 0;
    }
    CloseHandle(file);
    return got;
}

/* A file of @p size bytes of a fixed pattern; answers 1 when it was all written. */
static int qbn_write_size(const char *path, DWORD size)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD done = 0;
    DWORD index;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (index = 0; index < sizeof(qbn_fill); index++) {
        qbn_fill[index] = (BYTE) ('A' + index % 26);
    }
    while (done < size) {
        DWORD chunk = size - done < sizeof(qbn_fill) ? size - done : sizeof(qbn_fill);
        DWORD written = 0;

        if (!WriteFile(file, qbn_fill, chunk, &written, NULL) || written != chunk) {
            break;
        }
        done += written;
    }
    CloseHandle(file);
    return done == size;
}

/* A file's size by its directory entry, without opening it; 0xFFFFFFFF when it is not there. */
static DWORD qbn_size_of(const char *path, DWORD *attributes)
{
    HANDLE search = FindFirstFileA(path, &qbn_find);

    if (search == INVALID_HANDLE_VALUE) {
        if (attributes != NULL) {
            *attributes = 0xFFFFFFFFUL;
        }
        return 0xFFFFFFFFUL;
    }
    FindClose(search);
    if (attributes != NULL) {
        *attributes = qbn_find.dwFileAttributes;
    }
    return qbn_find.nFileSizeLow;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD qbn_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    qbn_join(qbn_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(qbn_tree_path[depth], &qbn_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qbn_dots(qbn_tree_find[depth].cFileName)) {
                continue;
            }
            qbn_join(qbn_tree_item[depth], dir, qbn_tree_find[depth].cFileName);
            if (qbn_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += qbn_remove_tree(qbn_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(qbn_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(qbn_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &qbn_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* A list of paths as SHFileOperationA takes it, each ended by a NUL, the list by another. */
static DWORD qbn_list_add(DWORD used, const char *path)
{
    DWORD length = qbn_length(path);

    if (used + length + 2 > sizeof(qbn_list)) {
        return used;
    }
    qbn_copy(qbn_list + used, path, length + 1);
    used += length + 1;
    qbn_list[used] = '\0';
    return used;
}

/* The destination, a single path ended by two NULs. */
static void qbn_to_set(const char *path)
{
    DWORD length = qbn_length(path);

    qbn_copy(qbn_to, path, sizeof(qbn_to) - 1);
    qbn_to[length < sizeof(qbn_to) - 1 ? length + 1 : sizeof(qbn_to) - 1] = '\0';
}

/* ---- binding ------------------------------------------------------------------------------ */

static void qbn_bind(void)
{
    HMODULE winmm = LoadLibraryA("WINMM.DLL");
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    qbn_clock = winmm != NULL ? (QbnClock) GetProcAddress(winmm, "timeGetTime") : NULL;
    qbn_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < sizeof(qbn_binds) / sizeof(qbn_binds[0]); index++) {
        const QbnBind *bind = &qbn_binds[index];
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (qbn_shell != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(qbn_shell, bind->name);
            }
            by_ordinal = GetProcAddress(qbn_shell, (LPCSTR) (DWORD) bind->ordinal);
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
    }
    probe_start("bind");
    probe_str("shell", qbn_shell != NULL ? "s" : "0");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_u32("tick", (DWORD) (qbn_clock == NULL));
    probe_end();
}

/* ---- icons as CRCs ------------------------------------------------------------------------ */

static void qbn_cell_make(void)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = QBN_CELL;
    info.bmiHeader.biHeight = -QBN_CELL;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    qbn_cell_dc = CreateCompatibleDC(screen);
    qbn_cell_dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, screen);
    if (qbn_cell_dc != NULL && qbn_cell_dib != NULL && bits != NULL) {
        qbn_cell_old = SelectObject(qbn_cell_dc, qbn_cell_dib);
        qbn_cell_bits = (BYTE *) bits;
    }
}

static void qbn_cell_free(void)
{
    if (qbn_cell_old != NULL) {
        SelectObject(qbn_cell_dc, qbn_cell_old);
    }
    if (qbn_cell_dib != NULL) {
        DeleteObject(qbn_cell_dib);
    }
    if (qbn_cell_dc != NULL) {
        DeleteDC(qbn_cell_dc);
    }
    qbn_cell_old = NULL;
    qbn_cell_dib = NULL;
    qbn_cell_dc = NULL;
    qbn_cell_bits = NULL;
}

/*
 * The CRC of @p icon drawn at its own size over teal, rows top down, with its
 * size; 0 when it cannot be drawn. The cell is the watcher's while a call runs
 * and this thread's otherwise, never both at once.
 */
static DWORD qbn_icon_crc(HICON icon, long *width_out, long *height_out)
{
    DWORD stride = ((DWORD) QBN_CELL * 3 + 3) & ~3UL;
    ICONINFO parts;
    BITMAP bitmap;
    long width = 0;
    long height = 0;
    DWORD crc = 0;
    HBRUSH brush;
    RECT rect;
    long row;

    probe_zero(&parts, sizeof(parts));
    probe_zero(&bitmap, sizeof(bitmap));
    if (icon != NULL && GetIconInfo(icon, &parts)) {
        if (parts.hbmColor != NULL) {
            GetObjectA(parts.hbmColor, sizeof(bitmap), &bitmap);
            width = bitmap.bmWidth;
            height = bitmap.bmHeight;
        } else if (parts.hbmMask != NULL) {
            GetObjectA(parts.hbmMask, sizeof(bitmap), &bitmap);
            width = bitmap.bmWidth;
            height = bitmap.bmHeight / 2;
        }
        if (parts.hbmColor != NULL) {
            DeleteObject(parts.hbmColor);
        }
        if (parts.hbmMask != NULL) {
            DeleteObject(parts.hbmMask);
        }
    }
    *width_out = width;
    *height_out = height;
    if (qbn_cell_bits == NULL || width <= 0 || height <= 0 || width > QBN_CELL ||
        height > QBN_CELL) {
        return 0;
    }
    SetRect(&rect, 0, 0, QBN_CELL, QBN_CELL);
    brush = CreateSolidBrush(QBN_TEAL);
    if (brush != NULL) {
        FillRect(qbn_cell_dc, &rect, brush);
        DeleteObject(brush);
    }
    DrawIconEx(qbn_cell_dc, 0, 0, icon, (int) width, (int) height, 0, NULL, DI_NORMAL);
    GdiFlush();
    for (row = 0; row < height; row++) {
        crc = probe_crc32(crc, qbn_cell_bits + (DWORD) row * stride, (DWORD) width * 3);
    }
    return crc;
}

static void qbn_icon_line(const char *tag, HICON icon)
{
    long width = 0;
    long height = 0;
    DWORD crc = qbn_icon_crc(icon, &width, &height);

    probe_start("icn");
    probe_str("f", tag);
    probe_str("ic", icon != NULL ? "s" : "0");
    probe_s32("w", width);
    probe_s32("h", height);
    probe_hex("cn", crc);
    probe_end();
}

/* ---- the owner and the watcher ------------------------------------------------------- */

static void qbn_owner_make(void)
{
    WNDCLASSA wc;
    RECT rect;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = qbn_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = QBN_OWNER_CLASS;
    RegisterClassA(&wc);
    /* Away from the screen's middle, so that a box centred on it is told from one on the owner. */
    qbn_owner = CreateWindowExA(0, QBN_OWNER_CLASS, "Q100 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                40, 300, 200, 100, NULL, NULL, qbn_instance, NULL);
    probe_name_window(qbn_owner, "ow");
    if (qbn_owner != NULL) {
        SetForegroundWindow(qbn_owner);
    }
    qbn_pump(200);
    SetRect(&rect, 0, 0, 0, 0);
    if (qbn_owner != NULL) {
        GetWindowRect(qbn_owner, &rect);
    }
    probe_start("owner");
    probe_str("w", qbn_owner != NULL ? "s" : "0");
    probe_rect("rc", &rect);
    probe_str("fg", GetForegroundWindow() == qbn_owner ? "ow" : "other");
    probe_end();
}

static char qbn_kind(const char *class_name)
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
static void qbn_text_of(HWND window, char *text, DWORD size)
{
    DWORD length = 0;

    text[0] = '\0';
    if (!SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) text, SMTO_NORMAL, 300, &length)) {
        text[0] = '\0';
    }
    text[size - 1] = '\0';
}

static BOOL CALLBACK qbn_kid_one(HWND window, LPARAM parameter)
{
    QbnBox *box = (QbnBox *) parameter;
    char class_name[24];
    QbnKid *kid;
    DWORD length = 0;

    if (GetParent(window) != box->window) {
        return TRUE;
    }
    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (box->kid_count >= QBN_KIDS) {
        box->kid_count++;
        return TRUE;
    }
    kid = &box->kids[box->kid_count];
    probe_zero(kid, sizeof(*kid));
    kid->kind = qbn_kind(class_name);
    kid->id = (long) GetDlgCtrlID(window);
    kid->visible = (DWORD) IsWindowVisible(window);
    kid->style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    if (kid->kind == 'B') {
        if (box->first_button == NULL && kid->visible) {
            box->first_button = window;
        }
        if (kid->id == IDYES) {
            box->yes = window;
        } else if (kid->id == IDNO) {
            box->no = window;
        }
    }
    if (kid->kind == 'A' || kid->kind == 'P') {
        box->progress = 1;
    }
    if (kid->kind == 'S' && (kid->style & QBN_SS_TYPEMASK) == SS_ICON) {
        HICON icon = NULL;

        if (SendMessageTimeoutA(window, QBN_STM_GETICON, 0, 0, SMTO_NORMAL, 300, &length)) {
            icon = (HICON) length;
        }
        kid->icon = (DWORD) (icon != NULL);
        kid->icon_crc = qbn_icon_crc(icon, &kid->icon_width, &kid->icon_height);
    } else {
        qbn_text_of(window, kid->text, sizeof(kid->text));
    }
    box->kid_count++;
    return TRUE;
}

static void qbn_box_read(QbnBox *box)
{
    DWORD pid = 0;

    GetWindowRect(box->window, &box->rect_read);
    qbn_text_of(box->window, box->title, sizeof(box->title));
    EnumChildWindows(box->window, (WNDENUMPROC) qbn_kid_one, (LPARAM) box);
    if (box->owner != NULL) {
        GetClassNameA(box->owner, box->owner_class, sizeof(box->owner_class));
        GetWindowThreadProcessId(box->owner, &pid);
        box->owner_ours = pid == GetCurrentProcessId();
        box->owner_visible = (DWORD) IsWindowVisible(box->owner);
        GetWindowRect(box->owner, &box->owner_rect);
    }
    box->read = 1;
}

static BOOL CALLBACK qbn_watch_one(HWND window, LPARAM parameter)
{
    DWORD pid = 0;
    DWORD index;
    QbnBox *box;

    if (!IsWindowVisible(window) || window == qbn_owner) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId()) {
        return TRUE;
    }
    for (index = 0; index < qbn_box_count; index++) {
        if (qbn_boxes[index].window == window) {
            return TRUE;
        }
    }
    if (qbn_box_count >= QBN_BOXES) {
        return TRUE;
    }
    box = &qbn_boxes[qbn_box_count];
    probe_zero(box, sizeof(*box));
    box->window = window;
    box->owner = GetWindow(window, GW_OWNER);
    box->first = (DWORD) parameter + 1;
    GetWindowRect(window, &box->rect);
    GetClassNameA(window, box->class_name, sizeof(box->class_name));
    qbn_box_count++;
    return TRUE;
}

static void qbn_box_post(QbnBox *box, HWND button, DWORD answer, DWORD now)
{
    long id = button != NULL ? (long) GetDlgCtrlID(button) : (long) answer;

    PostMessageA(box->window, WM_COMMAND, (WPARAM) MAKELONG(id, BN_CLICKED), (LPARAM) button);
    box->answer = (DWORD) id;
    box->answered = now + 1;
}

/*
 * Every 20 ms: each new visible window of this process is noted and read on
 * its third round; a box that asks is answered then as the case wants (Yes or
 * No, else its first button); a progress window is left alone until the case's
 * cap, then cancelled; anything still up past the give-up round gets IDCANCEL,
 * then WM_CLOSE.
 */
static DWORD WINAPI qbn_watcher(LPVOID parameter)
{
    (void) parameter;
    while (!qbn_watch_stop) {
        DWORD now = qbn_now() - qbn_watch_began;
        DWORD index;

        EnumWindows((WNDENUMPROC) qbn_watch_one, (LPARAM) now);
        for (index = 0; index < qbn_box_count; index++) {
            QbnBox *box = &qbn_boxes[index];

            if (box->gone != 0) {
                continue;
            }
            if (!IsWindow(box->window) || !IsWindowVisible(box->window)) {
                box->gone = now + 1;
                continue;
            }
            box->polls++;
            if (box->polls == QBN_READ_POLLS) {
                qbn_box_read(box);
                if (box->progress) {
                    continue;
                }
                if (qbn_watch_policy == QBN_ANSWER_YES && box->yes != NULL) {
                    qbn_box_post(box, box->yes, IDYES, now);
                } else if (qbn_watch_policy == QBN_ANSWER_NO && box->no != NULL) {
                    qbn_box_post(box, box->no, IDNO, now);
                } else if (box->first_button != NULL) {
                    qbn_box_post(box, box->first_button, 0, now);
                }
            } else if (box->progress && qbn_watch_cap != 0 && now >= qbn_watch_cap &&
                       box->answer == 0) {
                PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
                box->answer = IDCANCEL;
                box->answered = now + 1;
            } else if (!box->progress && box->polls == QBN_GIVE_UP_POLLS) {
                PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
                box->answer = IDCANCEL;
                box->answered = now + 1;
            } else if (!box->progress && box->polls == QBN_GIVE_UP_POLLS + 25) {
                PostMessageA(box->window, WM_CLOSE, 0, 0);
                box->answer = WM_CLOSE;
            }
        }
        Sleep(QBN_WATCH_MS);
    }
    return 0;
}

static HANDLE qbn_watch_start(int policy, DWORD cap)
{
    DWORD id;

    qbn_watch_stop = 0;
    qbn_box_count = 0;
    qbn_watch_policy = policy;
    qbn_watch_cap = cap;
    qbn_watch_began = qbn_now();
    return CreateThread(NULL, 0, qbn_watcher, NULL, 0, &id);
}

static void qbn_watch_stop_now(HANDLE thread)
{
    qbn_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
}

static const char *qbn_owner_name(HWND owner, char *text)
{
    DWORD index;

    if (owner == NULL) {
        return "null";
    }
    if (owner == qbn_owner) {
        return "ow";
    }
    for (index = 0; index < qbn_box_count; index++) {
        if (qbn_boxes[index].window == owner) {
            text[0] = 'b';
            text[1] = (char) ('0' + index % 10);
            text[2] = '\0';
            return text;
        }
    }
    return "other";
}

/*
 * A box's or a control's text, 48 characters a line in two fields, each line
 * with the text's length and its offset; @p kid is -1 for the box's title.
 */
static void qbn_text_lines(const char *tag, const char *c, DWORD box, long kid, const char *text)
{
    static const char *const keys[2] = {"t0", "t1"};
    char piece[25];
    DWORD length = qbn_length(text);
    DWORD offset = 0;
    DWORD field;
    DWORD at;

    do {
        probe_start(tag);
        probe_str("c", c);
        probe_u32("i", box);
        if (kid >= 0) {
            probe_s32("j", kid);
        }
        probe_u32("n", length);
        probe_u32("o", offset);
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
    } while (offset < length);
}

/* Writes what the watcher saw during case @p c; the watcher has stopped. */
static void qbn_watch_lines(const char *c)
{
    char owner[4];
    DWORD index;
    DWORD kid;

    for (index = 0; index < qbn_box_count; index++) {
        const QbnBox *box = &qbn_boxes[index];

        probe_start("box");
        probe_str("c", c);
        probe_u32("i", index);
        probe_short_text("cl", box->class_name);
        probe_u32("t1", box->first - 1);
        if (box->gone != 0) {
            probe_u32("t2", box->gone - 1);
        } else {
            probe_str("t2", "up");
        }
        probe_u32("pl", box->polls);
        probe_u32("pg", box->progress);
        probe_u32("ans", box->answer);
        if (box->answered != 0) {
            probe_u32("ta", box->answered - 1);
        }
        probe_end();
        probe_start("boxo");
        probe_str("c", c);
        probe_u32("i", index);
        probe_str("own", qbn_owner_name(box->owner, owner));
        if (box->read && box->owner != NULL) {
            probe_short_text("ocl", box->owner_class);
            probe_u32("op", box->owner_ours);
            probe_u32("ov", box->owner_visible);
        }
        probe_end();
        if (box->read && box->owner != NULL) {
            probe_start("boxq");
            probe_str("c", c);
            probe_u32("i", index);
            probe_rect("orc", &box->owner_rect);
            probe_end();
        }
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
        qbn_text_lines("boxt", c, index, -1, box->title);
        for (kid = 0; kid < box->kid_count && kid < QBN_KIDS; kid++) {
            const QbnKid *control = &box->kids[kid];
            char kind[2];

            kind[0] = control->kind;
            kind[1] = '\0';
            probe_start("boxc");
            probe_str("c", c);
            probe_u32("i", index);
            probe_u32("j", kid);
            probe_str("k", kind);
            probe_s32("id", control->id);
            probe_u32("v", control->visible);
            probe_hex("st", control->style);
            if (control->icon || (control->style & QBN_SS_TYPEMASK) == SS_ICON) {
                probe_u32("ic", control->icon);
                probe_s32("w", control->icon_width);
                probe_hex("cn", control->icon_crc);
            }
            probe_end();
            if (control->text[0] != '\0') {
                qbn_text_lines("boxx", c, index, (long) kid, control->text);
            }
        }
        probe_start("boxk");
        probe_str("c", c);
        probe_u32("i", index);
        probe_u32("nk", box->kid_count);
        probe_end();
    }
    probe_start("boxes");
    probe_str("c", c);
    probe_u32("n", qbn_box_count);
    probe_end();
}

/* ---- SHFileOperationA ---------------------------------------------------------------- */

/*
 * One call over qbn_list (and qbn_to unless @p to_none), with the watcher
 * answering by @p policy and cancelling a progress window past @p cap; the
 * call's line, then what the watcher saw. Answers the call's answer.
 */
static int qbn_operation(const char *c, DWORD function, WORD flags, HWND owner, int to_none,
                         int policy, DWORD cap, DWORD *mappings_out)
{
    BYTE operation[32];
    HANDLE watch;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    DWORD aborted;
    DWORD mappings;
    int answer;

    probe_zero(operation, sizeof(operation));
    qbn_put32(operation + QBN_OP_OWNER, (DWORD) owner);
    qbn_put32(operation + QBN_OP_FUNC, function);
    qbn_put32(operation + QBN_OP_FROM, (DWORD) qbn_list);
    qbn_put32(operation + QBN_OP_TO, to_none ? 0 : (DWORD) qbn_to);
    operation[QBN_OP_FLAGS] = (BYTE) (flags & 0xFF);
    operation[QBN_OP_FLAGS + 1] = (BYTE) (flags >> 8);
    qbn_put32(operation + QBN_OP_ABORTED, QBN_KEPT);
    qbn_put32(operation + QBN_OP_MAPPINGS, QBN_KEPT);
    watch = qbn_watch_start(policy, cap);
    qbn_arm();
    start = qbn_now();
    answer = qbn_file_op(operation);
    error = GetLastError();
    elapsed = qbn_now() - start;
    qbn_watch_stop_now(watch);
    aborted = qbn_get32(operation + QBN_OP_ABORTED);
    mappings = qbn_get32(operation + QBN_OP_MAPPINGS);
    if (mappings_out != NULL) {
        *mappings_out = mappings == QBN_KEPT ? 0 : mappings;
    }
    probe_start("op");
    probe_str("c", c);
    probe_u32("fn", function);
    probe_hex("fl", flags);
    probe_window("own", owner);
    probe_s32("r", answer);
    qbn_err("e", error);
    probe_str("ab", aborted == QBN_KEPT ? "k" : aborted == 0 ? "0" : "s");
    probe_str("nm", mappings == QBN_KEPT ? "k" : mappings == 0 ? "0" : "s");
    probe_u32("el", elapsed);
    probe_end();
    qbn_watch_lines(c);
    return answer;
}

/* ---- the bin: desktop.ini, INFO and the icon ------------------------------------------- */

/* The DefaultIcon's index, the number after its last comma; -1 when it cannot be read. */
static long qbn_icon_index(void)
{
    char text[MAX_PATH];
    LONG size = sizeof(text);
    long value = 0;
    DWORD index;
    DWORD comma = 0xFFFFFFFFUL;

    text[0] = '\0';
    if (RegQueryValueA(HKEY_CLASSES_ROOT, QBN_ICON_KEY, text, &size) != ERROR_SUCCESS) {
        return -1;
    }
    text[sizeof(text) - 1] = '\0';
    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] == ',') {
            comma = index;
        }
    }
    if (comma == 0xFFFFFFFFUL) {
        return -2;
    }
    for (index = comma + 1; text[index] >= '0' && text[index] <= '9'; index++) {
        value = value * 10 + (text[index] - '0');
    }
    return value;
}

/* desktop.ini byte for byte with its attributes; the rows only when its bytes changed. */
static void qbn_ini_dump(const char *c, const char *at)
{
    DWORD attributes = GetFileAttributesA(QBN_INI);
    DWORD size = qbn_read_file(QBN_INI, qbn_buffer, 256);
    DWORD crc = size != 0xFFFFFFFFUL ? probe_crc32(0, qbn_buffer, size) : 0;
    int same = size == qbn_last_ini_size && crc == qbn_last_ini_crc;

    probe_start("dini");
    probe_str("c", c);
    probe_str("at", at);
    probe_hex("a", attributes);
    if (size == 0xFFFFFFFFUL) {
        probe_str("sz", "none");
    } else {
        probe_u32("sz", size);
        probe_hex("crc", crc);
        probe_u32("same", (DWORD) same);
    }
    probe_end();
    if (size != 0xFFFFFFFFUL && !same) {
        qbn_hex_rows("dinh", c, at, qbn_buffer, size);
    }
    qbn_last_ini_size = size;
    qbn_last_ini_crc = crc;
}

/* INFO's size and header: the record count, the next index and the sizes added up. */
static void qbn_info_line(const char *c, const char *at)
{
    DWORD size = qbn_read_file(QBN_INFO, qbn_buffer, QBN_INFO_HEAD);

    probe_start("ih");
    probe_str("c", c);
    probe_str("at", at);
    if (size == 0xFFFFFFFFUL) {
        probe_str("sz", "none");
    } else {
        probe_u32("sz", qbn_size_of(QBN_INFO, NULL));
        if (size == QBN_INFO_HEAD) {
            probe_u32("n", qbn_get32(qbn_buffer + 4));
            probe_u32("nx", qbn_get32(qbn_buffer + 8));
            probe_hex("rs", qbn_get32(qbn_buffer + 12));
            probe_hex("tot", qbn_get32(qbn_buffer + 16));
        }
    }
    probe_end();
}

/* What C:\RECYCLED holds: each name with its attributes and size, at most 12, and the count. */
static DWORD qbn_bin_list(const char *c, int lines)
{
    HANDLE search;
    DWORD count = 0;
    DWORD files = 0;

    search = FindFirstFileA(QBN_BIN "\\*.*", &qbn_find);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qbn_dots(qbn_find.cFileName)) {
                continue;
            }
            if (lines && count < 12) {
                probe_start("bls");
                probe_str("c", c);
                probe_short_text("n", qbn_find.cFileName);
                probe_hex("a", qbn_find.dwFileAttributes);
                probe_u32("sz", qbn_find.nFileSizeLow);
                probe_end();
            }
            if (qbn_find.cFileName[0] == 'D' || qbn_find.cFileName[0] == 'd') {
                if (lstrcmpiA(qbn_find.cFileName, "desktop.ini") != 0) {
                    files++;
                }
            }
            count++;
        } while (FindNextFileA(search, &qbn_find));
        FindClose(search);
    }
    probe_start("blsn");
    probe_str("c", c);
    probe_hex("dir", GetFileAttributesA(QBN_BIN));
    probe_u32("n", count);
    probe_u32("dn", files);
    probe_end();
    return files;
}

/* The records INFO's header counts, 0 when there is none. */
static DWORD qbn_info_records(void)
{
    DWORD size = qbn_read_file(QBN_INFO, qbn_buffer, QBN_INFO_HEAD);

    return size == QBN_INFO_HEAD ? qbn_get32(qbn_buffer + 4) : 0;
}

static void qbn_change_take(DWORD at, DWORD info_size, long icon, DWORD ini_size,
                            DWORD ini_attributes)
{
    QbnChange *change;

    if (qbn_change_count >= QBN_CHANGES) {
        return;
    }
    change = &qbn_changes[qbn_change_count];
    change->at = at;
    change->info_size = info_size;
    change->icon = icon;
    change->ini_size = ini_size;
    change->ini_attributes = ini_attributes;
    qbn_change_count++;
}

/*
 * INFO's size, the icon and desktop.ini's size and attributes, read at once
 * after a call and then every 25 ms, each change kept with its time; up to
 * @p limit ms, or with @p settle until 600 ms pass with no change after one.
 * Only directory entries and the registry are read here, so that the shell's
 * own writer never meets a file this program holds open.
 */
static void qbn_poll(const char *c, DWORD limit, int settle)
{
    DWORD start = qbn_now();
    DWORD last_change = 0;
    DWORD info_size = qbn_size_of(QBN_INFO, NULL);
    long icon = qbn_icon_index();
    DWORD ini_attributes = 0;
    DWORD ini_size = qbn_size_of(QBN_INI, &ini_attributes);
    DWORD elapsed = 0;
    DWORD index;

    qbn_change_count = 0;
    qbn_change_take(0, info_size, icon, ini_size, ini_attributes);
    for (;;) {
        DWORD now_info;
        long now_icon;
        DWORD now_attributes = 0;
        DWORD now_ini;

        Sleep(QBN_POLL_MS);
        elapsed = qbn_now() - start;
        now_info = qbn_size_of(QBN_INFO, NULL);
        now_icon = qbn_icon_index();
        now_ini = qbn_size_of(QBN_INI, &now_attributes);
        if (now_info != info_size || now_icon != icon || now_ini != ini_size ||
            now_attributes != ini_attributes) {
            info_size = now_info;
            icon = now_icon;
            ini_size = now_ini;
            ini_attributes = now_attributes;
            last_change = elapsed;
            qbn_change_take(elapsed, info_size, icon, ini_size, ini_attributes);
        }
        if (elapsed >= limit) {
            break;
        }
        if (settle && qbn_change_count > 1 && elapsed - last_change >= QBN_SETTLE_MS) {
            break;
        }
    }
    probe_start("pol");
    probe_str("c", c);
    probe_u32("n", qbn_change_count);
    probe_u32("el", elapsed);
    probe_u32("tick", (DWORD) (qbn_clock == NULL));
    probe_end();
    for (index = 0; index < qbn_change_count; index++) {
        const QbnChange *change = &qbn_changes[index];

        probe_start("pch");
        probe_str("c", c);
        probe_u32("j", index);
        probe_u32("t", change->at);
        if (change->info_size == 0xFFFFFFFFUL) {
            probe_str("is", "none");
        } else {
            probe_u32("is", change->info_size);
        }
        probe_s32("ic", change->icon);
        if (change->ini_size == 0xFFFFFFFFUL) {
            probe_str("ds", "none");
        } else {
            probe_u32("ds", change->ini_size);
            probe_hex("da", change->ini_attributes);
        }
        probe_end();
    }
}

/* The bin's state where a case starts: its folder, desktop.ini, INFO and the icon. */
static DWORD qbn_bin_state(const char *c)
{
    DWORD files = qbn_bin_list(c, 1);

    qbn_ini_dump(c, "now");
    qbn_info_line(c, "now");
    probe_start("bic");
    probe_str("c", c);
    probe_s32("ic", qbn_icon_index());
    probe_end();
    return files;
}

/*
 * Empty Recycle Bin as a person picks it on the bin's icon: the desktop's
 * folder, the bin's pidl under it, that item's IContextMenu and its item whose
 * text holds "Empty", invoked with the owner window. Each step that fails says
 * so on the "cmx" line.
 */
static void qbn_empty(const char *c, DWORD cap)
{
    QbnInvoke info;
    void *desktop = NULL;
    void *pidl = NULL;
    void *menu = NULL;
    HMENU popup;
    HANDLE watch;
    LONG answer;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    UINT empty = 0;
    int count;
    int index;
    const char *step = "done";

    if (qbn_desktop_folder == NULL || qbn_special == NULL) {
        probe_start("cmx");
        probe_str("c", c);
        probe_str("step", "missing");
        probe_end();
        return;
    }
    if (qbn_desktop_folder(&desktop) != 0 || desktop == NULL) {
        step = "desktop";
        desktop = NULL;
    } else if (qbn_special(qbn_owner, QBN_CSIDL_BITBUCKET, &pidl) != 0 || pidl == NULL) {
        step = "pidl";
        pidl = NULL;
    } else {
        void **methods = *(void ***) desktop;
        const void *items[1];

        items[0] = pidl;
        answer = ((QbnUiObject) methods[10])(desktop, qbn_owner, 1, items, &qbn_iid_menu, NULL,
                                             &menu);
        if (answer != 0 || menu == NULL) {
            step = "menu";
            menu = NULL;
        }
    }
    if (menu != NULL) {
        void **methods = *(void ***) menu;

        popup = CreatePopupMenu();
        ((QbnQueryMenu) methods[3])(menu, popup, 0, 1, 0x7FFF, 0);
        count = GetMenuItemCount(popup);
        for (index = 0; index < count && empty == 0; index++) {
            qbn_text[0] = '\0';
            GetMenuStringA(popup, (UINT) index, qbn_text, sizeof(qbn_text), MF_BYPOSITION);
            if (qbn_holds(qbn_text, "Empty")) {
                empty = GetMenuItemID(popup, index);
            }
        }
        if (empty == 0 || empty == 0xFFFFFFFFUL) {
            step = "noempty";
        } else {
            probe_zero(&info, sizeof(info));
            info.cbSize = sizeof(info);
            info.hwnd = qbn_owner;
            info.lpVerb = (LPCSTR) (DWORD) (empty - 1);
            info.nShow = SW_SHOWNORMAL;
            watch = qbn_watch_start(QBN_ANSWER_YES, cap);
            qbn_arm();
            start = qbn_now();
            answer = ((QbnInvokeCommand) methods[4])(menu, &info);
            error = GetLastError();
            elapsed = qbn_now() - start;
            qbn_watch_stop_now(watch);
            probe_start("cmi");
            probe_str("c", c);
            probe_u32("id", empty);
            probe_hex("hr", (DWORD) answer);
            qbn_err("e", error);
            probe_u32("el", elapsed);
            probe_end();
            qbn_watch_lines(c);
        }
        ((QbnRelease) methods[2])(menu);
        DestroyMenu(popup);
    }
    if (pidl != NULL && qbn_shfree != NULL) {
        qbn_shfree(pidl);
    }
    if (desktop != NULL) {
        ((QbnRelease) (*(void ***) desktop)[2])(desktop);
    }
    probe_start("cmx");
    probe_str("c", c);
    probe_str("step", step);
    probe_end();
}

/* The profile code's cache for desktop.ini written out, as any program may ask. */
static void qbn_flush(const char *c)
{
    BOOL answer;
    DWORD error;

    qbn_arm();
    answer = WritePrivateProfileStringA(NULL, NULL, NULL, QBN_INI);
    error = GetLastError();
    probe_start("fl");
    probe_str("c", c);
    probe_u32("r", (DWORD) answer);
    qbn_err("e", error);
    probe_end();
}

/* ---- /bin --------------------------------------------------------------------------- */

static int qbn_marker(void)
{
    if (qbn_exists(QBN_MARKER)) {
        return 1;
    }
    /* Not the copy made for Explorer: the reference itself stays as it is. */
    probe_start("skip|nocopyb");
    probe_end();
    return 0;
}

static int qbn_tray(void)
{
    if (FindWindowA("Shell_TrayWnd", NULL) != NULL) {
        return 1;
    }
    probe_start("tray");
    probe_str("found", "absent");
    probe_end();
    return 0;
}

static void qbn_file_in(const char *dir, const char *name, DWORD size)
{
    qbn_join(qbn_path, dir, name);
    qbn_write_size(qbn_path, size);
}

/* One silent delete or one that asks, its sources' state after, then the poll. */
static void qbn_bin_delete(const char *c, const char *first, const char *second, WORD flags,
                           HWND owner, int dump)
{
    DWORD used;

    qbn_join(qbn_path, QBN_BWORK, first);
    used = qbn_list_add(0, qbn_path);
    if (second != NULL) {
        qbn_join(qbn_other, QBN_BWORK, second);
        qbn_list_add(used, qbn_other);
    }
    qbn_operation(c, QBN_FO_DELETE, flags, owner, 1, QBN_ANSWER_YES, 0, NULL);
    probe_start("gone");
    probe_str("c", c);
    probe_u32("g1", (DWORD) !qbn_exists(qbn_path));
    if (second != NULL) {
        probe_u32("g2", (DWORD) !qbn_exists(qbn_other));
    }
    probe_end();
    if (dump) {
        qbn_ini_dump(c, "t0");
    }
    qbn_poll(c, 3000, 1);
    qbn_info_line(c, "poll");
    if (dump) {
        qbn_ini_dump(c, "poll");
    }
}

static void qbn_bin_entry(void)
{
    WORD quiet = QBN_FOF_ALLOWUNDO | QBN_FOF_NOCONFIRMATION | QBN_FOF_SILENT;
    HANDLE held;
    DWORD files;
    DWORD records;
    DWORD made = 0;

    qbn_phase("setup");
    qbn_tmp_made = !qbn_exists(QBN_TMP);
    CreateDirectoryA(QBN_TMP, NULL);
    if (qbn_exists(QBN_BWORK)) {
        qbn_remove_tree(QBN_BWORK, 0);
    }
    CreateDirectoryA(QBN_BWORK, NULL);
    qbn_file_in(QBN_BWORK, "F1.TXT", 11);
    qbn_file_in(QBN_BWORK, "F2A.TXT", 12);
    qbn_file_in(QBN_BWORK, "F2B.TXT", 13);
    qbn_file_in(QBN_BWORK, "F3.TXT", 14);
    qbn_file_in(QBN_BWORK, "LOCK.TXT", 15);
    made = (DWORD) qbn_exists(QBN_BWORK "\\F1.TXT") + (DWORD) qbn_exists(QBN_BWORK "\\LOCK.TXT");
    probe_start("setup");
    probe_u32("tmp", (DWORD) qbn_tmp_made);
    probe_u32("files", made);
    probe_end();
    qbn_owner_make();

    qbn_phase("start");
    qbn_last_ini_size = 0xFFFFFFFEUL;
    files = qbn_bin_state("start");
    records = qbn_info_records();
    probe_start("pre");
    probe_u32("dn", files);
    probe_u32("rec", records);
    probe_u32("empty", (DWORD) (files != 0 || records != 0));
    probe_end();
    if (files != 0 || records != 0) {
        /* Anything an earlier mode left: the bin starts this entry empty, as an Empty leaves it. */
        qbn_empty("pre", QBN_CAP_MS);
        qbn_ini_dump("pre", "t0");
        qbn_poll("pre", 3000, 1);
        qbn_ini_dump("pre", "poll");
        qbn_info_line("pre", "poll");
    }

    if (!qbn_too_late("del1")) {
        qbn_phase("del1");
        qbn_bin_delete("del1", "F1.TXT", NULL, quiet, qbn_owner, 1);
    }
    if (!qbn_too_late("del2")) {
        qbn_phase("del2");
        SetForegroundWindow(qbn_owner);
        qbn_bin_delete("del2", "F2A.TXT", "F2B.TXT", QBN_FOF_ALLOWUNDO, qbn_owner, 0);
    }
    if (!qbn_too_late("del3")) {
        qbn_phase("del3");
        qbn_bin_delete("del3", "F3.TXT", NULL, QBN_FOF_ALLOWUNDO, NULL, 0);
    }
    if (!qbn_too_late("flush")) {
        qbn_phase("flush");
        qbn_ini_dump("flush", "before");
        qbn_flush("flush");
        qbn_ini_dump("flush", "t0");
        Sleep(500);
        qbn_ini_dump("flush", "t500");
    }
    if (!qbn_too_late("empty")) {
        qbn_phase("empty");
        qbn_bin_list("empty", 1);
        qbn_empty("empty", QBN_CAP_MS);
        qbn_ini_dump("empty", "t0");
        qbn_poll("empty", 3000, 0);
        qbn_ini_dump("empty", "poll");
        qbn_info_line("empty", "poll");
        qbn_flush("empty");
        qbn_ini_dump("empty", "flush");
    }
    if (!qbn_too_late("fail")) {
        qbn_phase("fail");
        qbn_join(qbn_path, QBN_BWORK, "LOCK.TXT");
        held = CreateFileA(qbn_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        probe_start("held");
        probe_str("h", held != INVALID_HANDLE_VALUE ? "s" : "0");
        probe_s32("ic", qbn_icon_index());
        probe_end();
        qbn_list_add(0, qbn_path);
        qbn_operation("fail", QBN_FO_DELETE, QBN_FOF_ALLOWUNDO | QBN_FOF_NOCONFIRMATION, qbn_owner,
                      1, QBN_ANSWER_YES, 0, NULL);
        probe_start("gone");
        probe_str("c", "fail");
        probe_u32("g1", (DWORD) !qbn_exists(qbn_path));
        probe_end();
        qbn_poll("fail", 3000, 0);
        qbn_info_line("fail", "poll");
        if (held != INVALID_HANDLE_VALUE) {
            CloseHandle(held);
        }
        qbn_bin_list("fail", 1);
    }

    qbn_phase("end");
    files = qbn_bin_state("end");
    records = qbn_info_records();
    if (files != 0 || records != 0) {
        qbn_empty("post", QBN_CAP_MS);
        qbn_bin_list("post", 0);
    }
    DestroyWindow(qbn_owner);
    qbn_pump(50);
    qbn_remove_tree(QBN_BWORK, 0);
    if (qbn_tmp_made) {
        RemoveDirectoryA(QBN_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", (DWORD) !qbn_exists(QBN_BWORK));
    probe_end();
}

/* ---- /slow -------------------------------------------------------------------------- */

/* The second call, 300 ms into the first, from a thread of its own; it records, never writes. */
static DWORD WINAPI qbn_helper(LPVOID parameter)
{
    static char list[MAX_PATH + 2];
    BYTE operation[32];
    DWORD length;

    (void) parameter;
    while (!qbn_helper_go) {
        Sleep(5);
    }
    Sleep(QBN_HELPER_DELAY_MS);
    qbn_copy(list, QBN_ONE, sizeof(list) - 1);
    length = qbn_length(list);
    list[length + 1] = '\0';
    probe_zero(operation, sizeof(operation));
    qbn_put32(operation + QBN_OP_FUNC, QBN_FO_DELETE);
    qbn_put32(operation + QBN_OP_FROM, (DWORD) list);
    operation[QBN_OP_FLAGS] =
        (BYTE) (QBN_FOF_ALLOWUNDO | QBN_FOF_NOCONFIRMATION | QBN_FOF_SILENT);
    qbn_put32(operation + QBN_OP_ABORTED, QBN_KEPT);
    SetLastError(QBN_SENTINEL);
    qbn_helper_start = qbn_now() - qbn_watch_began;
    qbn_helper_called = 1;
    qbn_helper_answer = qbn_file_op(operation);
    qbn_helper_error = GetLastError();
    qbn_helper_end = qbn_now() - qbn_watch_began;
    qbn_helper_aborted = qbn_get32(operation + QBN_OP_ABORTED);
    return 0;
}

static void qbn_slow_entry(void)
{
    HANDLE helper;
    DWORD made = 0;
    DWORD start;
    DWORD index;
    DWORD id;
    DWORD waited;
    DWORD files;
    DWORD records;
    char name[16];

    qbn_phase("setup");
    qbn_tmp_made = !qbn_exists(QBN_TMP);
    CreateDirectoryA(QBN_TMP, NULL);
    if (qbn_exists(QBN_SWORK)) {
        qbn_remove_tree(QBN_SWORK, 0);
    }
    CreateDirectoryA(QBN_SWORK, NULL);
    CreateDirectoryA(QBN_MANY, NULL);
    qbn_write_size(QBN_ONE, 16);
    start = GetTickCount();
    for (index = 0; index < QBN_MANY_FILES && GetTickCount() - start < QBN_MAKE_MS; index++) {
        name[0] = 'F';
        name[1] = (char) ('0' + index / 100);
        name[2] = (char) ('0' + index / 10 % 10);
        name[3] = (char) ('0' + index % 10);
        qbn_copy(name + 4, ".TXT", 5);
        qbn_join(qbn_path, QBN_MANY, name);
        made += (DWORD) qbn_write_size(qbn_path, 20);
    }
    probe_start("mk");
    probe_u32("n", made);
    probe_u32("el", qbn_bucket(GetTickCount() - start));
    probe_end();
    qbn_owner_make();
    qbn_last_ini_size = 0xFFFFFFFEUL;
    files = qbn_bin_state("start");
    records = qbn_info_records();
    probe_start("pre");
    probe_u32("dn", files);
    probe_u32("rec", records);
    probe_end();

    if (!qbn_too_late("slow")) {
        qbn_phase("slow");
        qbn_helper_go = 0;
        qbn_helper_called = 0;
        helper = CreateThread(NULL, 0, qbn_helper, NULL, 0, &id);
        qbn_list_add(0, QBN_MANY);
        /* The watcher's clock starts with the call, and the helper's times are read against it. */
        qbn_helper_go = 1;
        qbn_operation("slow", QBN_FO_DELETE, QBN_FOF_ALLOWUNDO | QBN_FOF_NOCONFIRMATION,
                      qbn_owner, 1, QBN_ANSWER_YES, QBN_CAP_MS, NULL);
        waited = helper != NULL ? WaitForSingleObject(helper, 10000) : WAIT_FAILED;
        probe_start("helper");
        probe_u32("made", (DWORD) (helper != NULL));
        probe_u32("w", waited);
        probe_u32("called", qbn_helper_called);
        probe_u32("t1", qbn_helper_start);
        probe_u32("t2", qbn_helper_end);
        probe_s32("r", qbn_helper_answer);
        qbn_err("e", qbn_helper_error);
        probe_str("ab", qbn_helper_aborted == QBN_KEPT ? "k"
                        : qbn_helper_aborted == 0      ? "0"
                                                       : "s");
        probe_u32("g1", (DWORD) !qbn_exists(QBN_ONE));
        probe_end();
        if (helper != NULL) {
            CloseHandle(helper);
        }
        probe_start("gone");
        probe_str("c", "slow");
        probe_u32("g1", (DWORD) !qbn_exists(QBN_MANY));
        probe_end();
        qbn_poll("slow", 3000, 1);
        qbn_info_line("slow", "poll");
        qbn_bin_list("slow", 0);
    }
    if (!qbn_too_late("empty")) {
        qbn_phase("empty");
        qbn_empty("empty", QBN_CAP_MS);
        qbn_poll("empty", 3000, 1);
        qbn_info_line("empty", "poll");
        qbn_bin_list("empty", 0);
    }
    qbn_phase("end");
    DestroyWindow(qbn_owner);
    qbn_pump(50);
    qbn_remove_tree(QBN_SWORK, 0);
    if (qbn_tmp_made) {
        RemoveDirectoryA(QBN_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", (DWORD) !qbn_exists(QBN_SWORK));
    probe_end();
}

/* ---- /copy -------------------------------------------------------------------------- */

/* A folder's files and folders, two levels deep: names, attributes and sizes. */
static void qbn_dir_lines(const char *c, const char *dir, DWORD depth)
{
    static WIN32_FIND_DATAA found[2];
    static char pattern[2][MAX_PATH];
    static char inner[2][MAX_PATH];
    HANDLE search;
    DWORD count = 0;

    if (depth >= 2) {
        return;
    }
    qbn_join(pattern[depth], dir, "*.*");
    search = FindFirstFileA(pattern[depth], &found[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qbn_dots(found[depth].cFileName)) {
                continue;
            }
            probe_start("dir");
            probe_str("c", c);
            probe_u32("d", depth);
            probe_short_text("n", found[depth].cFileName);
            probe_hex("a", found[depth].dwFileAttributes);
            probe_u32("sz", found[depth].nFileSizeLow);
            probe_end();
            count++;
            if (found[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                qbn_join(inner[depth], dir, found[depth].cFileName);
                qbn_dir_lines(c, inner[depth], depth + 1);
            }
        } while (FindNextFileA(search, &found[depth]) && count < 12);
        FindClose(search);
    }
    probe_start("dirn");
    probe_str("c", c);
    probe_u32("d", depth);
    probe_u32("n", count);
    probe_u32("there", (DWORD) qbn_exists(dir));
    probe_end();
}

/* The large icon SHGetFileInfoA gives a file, as a CRC, for the replace box's to be told by. */
static void qbn_file_icon(const char *tag, const char *path)
{
    static QbnFileInfo info;

    probe_zero(&info, sizeof(info));
    if (qbn_get_info == NULL ||
        qbn_get_info(path, 0, &info, sizeof(info), QBN_SHGFI_ICON) == 0) {
        info.hIcon = NULL;
    }
    qbn_icon_line(tag, info.hIcon);
    if (info.hIcon != NULL) {
        DestroyIcon(info.hIcon);
    }
}

static void qbn_shell_icon(const char *tag, UINT index)
{
    HICON icon = qbn_extract != NULL ? qbn_extract(qbn_instance, "SHELL32.DLL", index) : NULL;

    if (icon == (HICON) 1) {
        icon = NULL;
    }
    qbn_icon_line(tag, icon);
    if (icon != NULL) {
        DestroyIcon(icon);
    }
}

/* FO_COPY of one source into DST, which holds a file of the name: the replace box, answered No. */
static void qbn_replace(const char *c, const char *name)
{
    DWORD before;
    DWORD after;

    qbn_join(qbn_path, QBN_CWORK "\\SRC", name);
    qbn_list_add(0, qbn_path);
    qbn_to_set(QBN_CWORK "\\DST");
    qbn_join(qbn_other, QBN_CWORK "\\DST", name);
    before = qbn_size_of(qbn_other, NULL);
    qbn_operation(c, QBN_FO_COPY, 0, qbn_owner, 0, QBN_ANSWER_NO, 0, NULL);
    after = qbn_size_of(qbn_other, NULL);
    probe_start("kept");
    probe_str("c", c);
    probe_u32("before", before);
    probe_u32("after", after);
    probe_end();
}

/* What a name-mapping handle holds, read with care: its count and its first old and new names. */
static void qbn_mapping_lines(DWORD mappings)
{
    const DWORD *head = (const DWORD *) mappings;
    const DWORD *entry;
    DWORD count;

    probe_start("map");
    probe_str("h", mappings != 0 ? "s" : "0");
    if (mappings == 0 || IsBadReadPtr(head, 8)) {
        probe_str("read", "0");
        probe_end();
        return;
    }
    count = head[0];
    probe_u32("n", count);
    entry = (const DWORD *) head[1];
    if (count == 0 || entry == NULL || IsBadReadPtr(entry, 16)) {
        probe_str("first", "0");
        probe_end();
        return;
    }
    probe_s32("co", (long) entry[2]);
    probe_s32("cn", (long) entry[3]);
    probe_end();
    if (entry[0] != 0 && !IsBadReadPtr((const void *) entry[0], 1)) {
        qbn_copy(qbn_text, (const char *) entry[0], sizeof(qbn_text));
        probe_start("mapo");
        qbn_fields(qbn_text);
        probe_end();
    }
    if (entry[1] != 0 && !IsBadReadPtr((const void *) entry[1], 1)) {
        qbn_copy(qbn_text, (const char *) entry[1], sizeof(qbn_text));
        probe_start("mapn");
        qbn_fields(qbn_text);
        probe_end();
    }
}

static void qbn_copy_setup(void)
{
    char self[MAX_PATH];
    DWORD made = 0;

    qbn_tmp_made = !qbn_exists(QBN_TMP);
    CreateDirectoryA(QBN_TMP, NULL);
    if (qbn_exists(QBN_CWORK)) {
        qbn_remove_tree(QBN_CWORK, 0);
    }
    self[0] = '\0';
    GetModuleFileNameA(NULL, self, MAX_PATH);
    made += (DWORD) CreateDirectoryA(QBN_CWORK, NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\SRC", NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\DST", NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\TREE", NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\TREE\\SUB", NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\SELF", NULL);
    made += (DWORD) CreateDirectoryA(QBN_CWORK "\\DEL", NULL);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\SRC\\A.TXT", 1234);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\DST\\A.TXT", 1234567);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\SRC\\B.BMP", 999);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\DST\\B.BMP", 12345);
    made += (DWORD) CopyFileA(self, QBN_CWORK "\\SRC\\P.EXE", FALSE);
    made += (DWORD) CopyFileA(self, QBN_CWORK "\\DST\\P.EXE", FALSE);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\TREE\\X.TXT", 10);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\TREE\\Y.TXT", 20);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\TREE\\SUB\\Z.TXT", 30);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\SELF\\S.TXT", 40);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\DEL\\D1.TXT", 50);
    made += (DWORD) qbn_write_size(QBN_CWORK "\\DEL\\D2.TXT", 60);
    probe_start("setup");
    probe_u32("tmp", (DWORD) qbn_tmp_made);
    probe_u32("made", made);
    probe_end();
}

static void qbn_copy_entry(void)
{
    WORD quiet = QBN_FOF_NOCONFIRMATION | QBN_FOF_NOCONFIRMMKDIR | QBN_FOF_SILENT;
    DWORD mappings = 0;

    qbn_phase("setup");
    qbn_copy_setup();
    qbn_owner_make();

    qbn_phase("icons");
    qbn_file_icon("stxt", QBN_CWORK "\\SRC\\A.TXT");
    qbn_file_icon("dtxt", QBN_CWORK "\\DST\\A.TXT");
    qbn_file_icon("sbmp", QBN_CWORK "\\SRC\\B.BMP");
    qbn_file_icon("dbmp", QBN_CWORK "\\DST\\B.BMP");
    qbn_file_icon("sexe", QBN_CWORK "\\SRC\\P.EXE");
    qbn_file_icon("dexe", QBN_CWORK "\\DST\\P.EXE");
    qbn_shell_icon("doc", 0);
    qbn_shell_icon("app", 2);

    if (!qbn_too_late("replace")) {
        qbn_phase("replace");
        SetForegroundWindow(qbn_owner);
        qbn_replace("rptxt", "A.TXT");
        qbn_replace("rpbmp", "B.BMP");
        qbn_replace("rpexe", "P.EXE");
    }
    if (!qbn_too_late("collide")) {
        qbn_phase("collide");
        qbn_list_add(0, QBN_CWORK "\\SELF\\S.TXT");
        qbn_to_set(QBN_CWORK "\\SELF");
        qbn_operation("coll", QBN_FO_COPY,
                      QBN_FOF_RENAMEONCOLLISION | QBN_FOF_WANTMAPPINGHANDLE |
                          QBN_FOF_NOCONFIRMATION,
                      qbn_owner, 0, QBN_ANSWER_YES, 0, &mappings);
        qbn_mapping_lines(mappings);
        if (mappings != 0 && qbn_free_mappings != NULL) {
            qbn_free_mappings((HANDLE) mappings);
        }
        qbn_dir_lines("coll", QBN_CWORK "\\SELF", 0);
        qbn_list_add(0, QBN_CWORK "\\SELF\\S.TXT");
        qbn_to_set(QBN_CWORK "\\SELF");
        qbn_operation("self", QBN_FO_COPY, 0, qbn_owner, 0, QBN_ANSWER_YES, 0, NULL);
        qbn_dir_lines("self", QBN_CWORK "\\SELF", 0);
    }
    if (!qbn_too_late("tree")) {
        qbn_phase("tree");
        qbn_list_add(0, QBN_CWORK "\\TREE");
        qbn_to_set(QBN_CWORK "\\TREE2");
        qbn_operation("tree", QBN_FO_COPY, quiet, qbn_owner, 0, QBN_ANSWER_YES, 0, NULL);
        qbn_dir_lines("tree", QBN_CWORK "\\TREE2", 0);
        qbn_list_add(0, QBN_CWORK "\\TREE2");
        qbn_to_set(QBN_CWORK "\\TREE3");
        qbn_operation("move", QBN_FO_MOVE, quiet, qbn_owner, 0, QBN_ANSWER_YES, 0, NULL);
        probe_start("gone");
        probe_str("c", "move");
        probe_u32("g1", (DWORD) !qbn_exists(QBN_CWORK "\\TREE2"));
        probe_end();
        qbn_dir_lines("move", QBN_CWORK "\\TREE3", 0);
    }
    if (!qbn_too_late("missing")) {
        qbn_phase("missing");
        qbn_list_add(0, QBN_CWORK "\\SRC\\NOSUCH.TXT");
        qbn_to_set(QBN_CWORK "\\DST");
        qbn_operation("miss", QBN_FO_COPY, 0, qbn_owner, 0, QBN_ANSWER_YES, 0, NULL);
        qbn_list_add(0, QBN_CWORK "\\SRC\\NOSUCH.TXT");
        qbn_to_set(QBN_CWORK "\\DST");
        qbn_operation("missq", QBN_FO_COPY, QBN_FOF_SILENT | QBN_FOF_NOCONFIRMATION, qbn_owner,
                      0, QBN_ANSWER_YES, 0, NULL);
    }
    if (!qbn_too_late("delete")) {
        qbn_phase("delete");
        qbn_list_add(0, QBN_CWORK "\\DEL\\D1.TXT");
        qbn_operation("shdel", QBN_FO_DELETE, 0, NULL, 1, QBN_ANSWER_YES, 0, NULL);
        qbn_list_add(0, QBN_CWORK "\\DEL\\D2.TXT");
        qbn_operation("shdel2", QBN_FO_DELETE, 0, qbn_owner, 1, QBN_ANSWER_YES, 0, NULL);
        qbn_dir_lines("del", QBN_CWORK "\\DEL", 0);
    }

    qbn_phase("cleanup");
    DestroyWindow(qbn_owner);
    qbn_pump(50);
    qbn_remove_tree(QBN_CWORK, 0);
    if (qbn_tmp_made) {
        RemoveDirectoryA(QBN_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", (DWORD) !qbn_exists(QBN_CWORK));
    probe_u32("bin", (DWORD) qbn_exists(QBN_BIN));
    probe_end();
    probe_check(!qbn_exists(QBN_CWORK), "cleanup");
    probe_start("end");
    probe_u32("restored", (DWORD) !qbn_exists(QBN_CWORK));
    probe_end();
}

/* ---- the entry ---------------------------------------------------------------------------- */

void w95t_entry(void)
{
    char depth[8];
    int slow;
    int copy;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    qbn_started = GetTickCount();
    qbn_instance = GetModuleHandleA(NULL);
    probe_zero(depth, sizeof(depth));
    /* Never one entry inside another, should a shell call start this program again. */
    if (GetEnvironmentVariableA(QBN_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(QBN_CODE | 0xEE);
    }
    SetEnvironmentVariableA(QBN_DEPTH, "1");
    slow = probe_has_argument(QBN_SLOW_WORD);
    copy = !slow && probe_has_argument(QBN_COPY_WORD);
    qbn_id = slow ? QBN_SLOW_ID : copy ? QBN_COPY_ID : QBN_BIN_ID;
    probe_begin(qbn_id);
    probe_in_init(qbn_id);
    probe_env("start");
    qbn_bind();
    qbn_cell_make();
    if (qbn_file_op == NULL) {
        qbn_missing("op", "SHFileOperationA");
    } else if (copy) {
        qbn_copy_entry();
    } else if (qbn_tray() && qbn_marker()) {
        if (slow) {
            qbn_slow_entry();
        } else {
            qbn_bin_entry();
        }
    }
    qbn_cell_free();
    qbn_phase_end();
    probe_env("end");
    probe_finish();
}
