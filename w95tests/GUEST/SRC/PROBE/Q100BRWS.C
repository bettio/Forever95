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
 * SHBrowseForFolderA's tree as Windows 95's SHELL32 fills it and as its
 * COMCTL32 tree answers, past what Q85RISK and Q98BFF read: the namespace the
 * folder form shows, which items OK takes under each flag, the tree's class,
 * its pictures and the messages SHELL32's box never sends it. Two entries
 * share this program, both among the programs that may leave a box behind,
 * each with its own trace and every phase announced on a "phase" line:
 *
 *   Q100BRWS (/tree): five boxes, each in a child of its own:
 *     - tree (no flags): every item down to the drives, with its depth,
 *       state, children, pictures and text; a folder of this program's own on
 *       the desktop and a file beside it (does the desktop folder's own
 *       folder show, and where?); D:'s label against the tree's name for D:;
 *       the class (its style, its atom, whether GetClassInfoA finds it before
 *       and after the box), the image list against SHGetFileInfoA's small
 *       system list, the indent, the visible count, the item height, the
 *       tooltip window; the caret's rectangles and a hit test on its label;
 *       then OK's state on each item of the first three levels in turn;
 *     - fsdirs (BIF_RETURNONLYFSDIRS), ances (BIF_RETURNFSANCESTORS) and
 *       comp (BIF_BROWSEFORCOMPUTER): OK's state on each of those items;
 *     - print (BIF_BROWSEFORPRINTER): the Printers item expanded, its
 *       children, OK on each of them.
 *   Q100BRWX (/edits): five boxes over a fixture of folders in
 *     C:\W95T\TMP\Q1BR, each in a child of its own:
 *     - expand: a folder opened by BFFM_SETSELECTIONA, a new folder made in
 *       it, then TVM_EXPAND's collapse and expand (does the tree tell the box
 *       again, so that the new folder shows?), a double-click on its label
 *       (the class's double-clicks), TVE_COLLAPSERESET and an expand again;
 *     - sort: a folder of fourteen folders whose names sort differently by
 *       bytes, by ASCII letters folded and by the system's word sort: their
 *       order in the box, then after TVM_SORTCHILDREN;
 *     - msgs: TVGN_DROPHILITE set and cleared, TVM_EDITLABELA, its edit and
 *       TVM_ENDEDITLABELNOW, TVM_CREATEDRAGIMAGE, TVM_GETISEARCHSTRINGA and
 *       TVM_SORTCHILDREN on My Computer, each answer and what it left;
 *     - pick: OK on the folder "MiXed", a mixed-case 8.3 name: the item list
 *       byte for byte, the display name, iImage and SHGetPathFromIDListA;
 *     - case: the same folder selected by a path typed in lower case.
 *
 * Each box is driven from a timer on its owner, two ticks after
 * BFFM_INITIALIZED, and ended by IDCANCEL (or OK for the picks); a guard
 * thread posts IDCANCEL and IDOK past the role's deadline and ends the child
 * 3 s later, and the parent ends a child still there with TerminateProcess.
 * The children write their own lines while the parent waits, never a verdict.
 * Every SHELL32 and COMCTL32 call is taken with GetProcAddress, SHFree by its
 * ordinal, so the program starts where they are missing and says so. The
 * fixture and the desktop folder are removed at the end; nothing else is
 * changed.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define QBR_TREE_ID "Q100BRWS"
#define QBR_EDIT_ID "Q100BRWX"
#define QBR_TREE_WORD "/tree"
#define QBR_EDIT_WORD "/edits"
#define QBR_KID "/q1bk"
#define QBR_CODE 0x10B00000UL
#define QBR_KEPT_INDEX 0x5A5A5A5AL
#define QBR_TMP "C:\\W95T\\TMP"
#define QBR_WORK "C:\\W95T\\TMP\\Q1BR"
#define QBR_PAR "C:\\W95T\\TMP\\Q1BR\\PAR"
#define QBR_OLD "C:\\W95T\\TMP\\Q1BR\\PAR\\Old"
#define QBR_NEW "C:\\W95T\\TMP\\Q1BR\\PAR\\New1"
#define QBR_SORT "C:\\W95T\\TMP\\Q1BR\\SORT"
#define QBR_MIXED "C:\\W95T\\TMP\\Q1BR\\MiXed"
#define QBR_MIXED_LOWER "c:\\w95t\\tmp\\q1br\\mixed"
#define QBR_DESK_FOLDER "A Q100 Desk"
#define QBR_DESK_FILE "Q100 Desk File.txt"
#define QBR_OWNER_CLASS "W95T_Q1BO"
#define QBR_TEXT 64

/* Past this a child is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define QBR_LATE_MS 30000UL
#define QBR_GUARD_END_MS 3000UL
#define QBR_TICK_MS 300
#define QBR_TICKS_MAX 30
#define QBR_TIMER 0x1B

/* The roles a child plays, by number; /tree takes 1-5, /edits 6-10. */
#define QBR_K_TREE 1
#define QBR_K_FSDIRS 2
#define QBR_K_ANCES 3
#define QBR_K_COMP 4
#define QBR_K_PRINT 5
#define QBR_K_EXPAND 6
#define QBR_K_SORT 7
#define QBR_K_MSGS 8
#define QBR_K_PICK 9
#define QBR_K_CASE 10
#define QBR_ROLES 10

/* ---- Windows 95's names, which the 1994 headers predate ------------------------------- */

#define QBR_BIF_RETURNONLYFSDIRS 0x0001
#define QBR_BIF_RETURNFSANCESTORS 0x0008
#define QBR_BIF_BROWSEFORCOMPUTER 0x1000
#define QBR_BIF_BROWSEFORPRINTER 0x2000
#define QBR_BFFM_INITIALIZED 1
#define QBR_BFFM_SELCHANGED 2
#define QBR_BFFM_SETSELECTIONA (WM_USER + 102)
#define QBR_ID_TREE 14145

#define QBR_TVM_EXPAND 0x1102
#define QBR_TVM_GETITEMRECT 0x1104
#define QBR_TVM_GETCOUNT 0x1105
#define QBR_TVM_GETINDENT 0x1106
#define QBR_TVM_GETIMAGELIST 0x1108
#define QBR_TVM_GETNEXTITEM 0x110A
#define QBR_TVM_SELECTITEM 0x110B
#define QBR_TVM_GETITEMA 0x110C
#define QBR_TVM_EDITLABELA 0x110E
#define QBR_TVM_GETEDITCONTROL 0x110F
#define QBR_TVM_GETVISIBLECOUNT 0x1110
#define QBR_TVM_HITTEST 0x1111
#define QBR_TVM_CREATEDRAGIMAGE 0x1112
#define QBR_TVM_SORTCHILDREN 0x1113
#define QBR_TVM_ENDEDITLABELNOW 0x1116
#define QBR_TVM_GETISEARCHSTRINGA 0x1117
#define QBR_TVM_GETTOOLTIPS 0x1119
#define QBR_TVM_GETITEMHEIGHT 0x111C
#define QBR_TVE_COLLAPSE 0x0001
#define QBR_TVE_EXPAND 0x0002
#define QBR_TVE_COLLAPSERESET 0x8000
#define QBR_TVGN_ROOT 0
#define QBR_TVGN_NEXT 1
#define QBR_TVGN_PARENT 3
#define QBR_TVGN_CHILD 4
#define QBR_TVGN_DROPHILITE 8
#define QBR_TVGN_CARET 9
#define QBR_TVSIL_NORMAL 0
#define QBR_TVSIL_STATE 2
#define QBR_TVIF_TEXT 0x0001
#define QBR_TVIF_IMAGE 0x0002
#define QBR_TVIF_STATE 0x0008
#define QBR_TVIF_SELECTEDIMAGE 0x0020
#define QBR_TVIF_CHILDREN 0x0040
#define QBR_TVIS_DROPHILITED 0x0008
#define QBR_TVIS_EXPANDED 0x0020

#define QBR_SHGFI_SMALLICON 0x0001
#define QBR_SHGFI_SYSICONINDEX 0x4000
#define QBR_CSIDL_DESKTOPDIRECTORY 0x0010

#ifndef GCW_ATOM
#define GCW_ATOM (-32)
#endif

typedef int(CALLBACK *QbrBrowseCallback)(HWND window, UINT message, LPARAM lparam, LPARAM data);

typedef struct QbrBrowseInfo
{
    HWND hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    UINT ulFlags;
    QbrBrowseCallback lpfn;
    LPARAM lParam;
    int iImage;
} QbrBrowseInfo;

typedef struct QbrTvItem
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
} QbrTvItem;

typedef struct QbrHitTest
{
    POINT pt;
    UINT flags;
    LPARAM hItem;
} QbrHitTest;

typedef struct QbrFileInfo
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} QbrFileInfo;

typedef void *(WINAPI *QbrBrowse)(QbrBrowseInfo *info);
typedef BOOL(WINAPI *QbrPathFromList)(const void *pidl, LPSTR path);
typedef void(WINAPI *QbrFree)(void *block);
typedef DWORD(WINAPI *QbrGetFileInfo)(LPCSTR path, DWORD attributes, QbrFileInfo *info,
                                      UINT size, UINT flags);
typedef LONG(WINAPI *QbrSpecialFolder)(HWND owner, int folder, void **pidl);
typedef int(WINAPI *QbrImageCount)(DWORD list);
typedef BOOL(WINAPI *QbrImageSize)(DWORD list, int *cx, int *cy);
typedef BOOL(WINAPI *QbrImageDestroy)(DWORD list);

typedef struct QbrBind
{
    FARPROC *slot;
    const char *name;
    WORD ordinal;
    const char *label;
} QbrBind;

/* A box's role: its label, flags, which entry it belongs to and the folder chosen at the start. */
typedef struct QbrRole
{
    const char *label;
    UINT flags;
    int edits;
    const char *select;
    DWORD guard_ms;
    DWORD kid_ms;
} QbrRole;

/* An item the walk met: its handle, depth and text. */
typedef struct QbrItem
{
    LPARAM item;
    DWORD depth;
    char text[QBR_TEXT];
} QbrItem;

/* ---- tables ------------------------------------------------------------------------------ */

static QbrBrowse qbr_browse;
static QbrPathFromList qbr_path_of;
static QbrFree qbr_shfree;
static QbrGetFileInfo qbr_get_info;
static QbrSpecialFolder qbr_special;
static QbrImageCount qbr_image_count;
static QbrImageSize qbr_image_size;
static QbrImageDestroy qbr_image_destroy;

static const QbrBind qbr_binds[5] = {
    {(FARPROC *) &qbr_browse, "SHBrowseForFolderA", 209, "SHBrowseForFolderA"},
    {(FARPROC *) &qbr_path_of, "SHGetPathFromIDListA", 222, "SHGetPathFromIDListA"},
    {(FARPROC *) &qbr_shfree, NULL, 195, "#195"},
    {(FARPROC *) &qbr_get_info, "SHGetFileInfoA", 218, "SHGetFileInfoA"},
    {(FARPROC *) &qbr_special, "SHGetSpecialFolderLocation", 223, "SHGetSpecialFolderLoc"},
};

static const QbrRole qbr_roles[QBR_ROLES + 1] = {
    {"-", 0, 0, NULL, 0, 0},
    {"tree", 0, 0, NULL, 6000, 10000},
    {"fsdirs", QBR_BIF_RETURNONLYFSDIRS, 0, NULL, 5000, 9000},
    {"ances", QBR_BIF_RETURNFSANCESTORS, 0, NULL, 5000, 9000},
    {"comp", QBR_BIF_BROWSEFORCOMPUTER, 0, NULL, 5000, 9000},
    {"print", QBR_BIF_BROWSEFORPRINTER, 0, NULL, 5000, 9000},
    {"expand", 0, 1, QBR_PAR, 8000, 12000},
    {"sort", 0, 1, QBR_SORT, 5000, 9000},
    {"msgs", 0, 1, NULL, 5000, 9000},
    {"pick", 0, 1, QBR_MIXED, 5000, 9000},
    {"case", 0, 1, QBR_MIXED_LOWER, 5000, 9000},
};

/*
 * Folder names whose order tells the rules apart: bytes, ASCII letters folded,
 * and the system's word sort (which skips the hyphen and puts digits and
 * punctuation before letters, an accented letter with its own).
 */
static const char *const qbr_sort_names[14] = {
    "Zeta", "alpha", "Beta", "_under", "~tilde", "1one", "10ten",
    "2two", "a-b",   "ab",   "a b",    "[brk",   "\351clair", "#hash"};

/* ---- state ------------------------------------------------------------------------------- */

static const char *qbr_id = QBR_TREE_ID;
static HINSTANCE qbr_instance;
static HMODULE qbr_shell;
static HMODULE qbr_comctl;
static DWORD qbr_started;
static const char *qbr_phase_name;
static DWORD qbr_phase_start;
static char qbr_text[QBR_TEXT];
static char qbr_path[MAX_PATH];
static char qbr_desk[MAX_PATH];
static char qbr_desk_folder[MAX_PATH];
static char qbr_desk_file[MAX_PATH];
static int qbr_tmp_made;
static int qbr_desk_made;
static char qbr_tree_path[3][MAX_PATH];
static char qbr_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA qbr_tree_find[3];

static DWORD qbr_role;
static HWND qbr_owner;
static HWND qbr_dialog;
static int qbr_in_tick;
static int qbr_done;
static DWORD qbr_ticks;
static DWORD qbr_init_tick;
static DWORD qbr_step;
static char qbr_order[32];
static DWORD qbr_order_count;
static DWORD qbr_selections;
static char qbr_last_path[MAX_PATH];
static LRESULT qbr_select_answer;
static HWND qbr_boxes[4];
static DWORD qbr_box_rounds[4];
static DWORD qbr_box_count;
static QbrItem qbr_items[48];
static DWORD qbr_item_count;
static LPARAM qbr_parent_item;

static volatile LONG qbr_guard_stop;
static volatile DWORD qbr_guard_until;
static volatile LONG qbr_guard_posts;

/* ---- small helpers --------------------------------------------------------------------- */

static void qbr_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD qbr_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void qbr_phase_end(void)
{
    if (qbr_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", qbr_phase_name);
    probe_u32("el", qbr_bucket(GetTickCount() - qbr_phase_start));
    probe_end();
    qbr_phase_name = NULL;
}

static void qbr_phase(const char *name)
{
    qbr_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    qbr_phase_name = name;
    qbr_phase_start = GetTickCount();
}

static int qbr_too_late(const char *what)
{
    if (GetTickCount() - qbr_started < QBR_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void qbr_pump(DWORD ms)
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

static int qbr_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static DWORD qbr_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void qbr_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void qbr_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    qbr_copy(to, directory, MAX_PATH);
    length = qbr_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = qbr_length(to);
    qbr_copy(to + length, name, MAX_PATH - length);
}

static int qbr_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int qbr_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* Whether @p text ends with @p tail, letter for letter. */
static int qbr_ends_with(const char *text, const char *tail)
{
    DWORD length = qbr_length(text);
    DWORD size = qbr_length(tail);

    return length >= size && lstrcmpA(text + length - size, tail) == 0;
}

static int qbr_write_text(const char *path, const char *text)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    DWORD size = qbr_length(text);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, text, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD qbr_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    qbr_join(qbr_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(qbr_tree_path[depth], &qbr_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qbr_dots(qbr_tree_find[depth].cFileName)) {
                continue;
            }
            qbr_join(qbr_tree_item[depth], dir, qbr_tree_find[depth].cFileName);
            if (qbr_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += qbr_remove_tree(qbr_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(qbr_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(qbr_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &qbr_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* "0", "s" (a handle this probe can tell nothing more of), as Q98BFF prints them. */
static const char *qbr_set(DWORD value)
{
    return value != 0 ? "s" : "0";
}

/* ---- binding ------------------------------------------------------------------------------ */

static void qbr_bind(int quiet)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    qbr_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < sizeof(qbr_binds) / sizeof(qbr_binds[0]); index++) {
        const QbrBind *bind = &qbr_binds[index];
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (qbr_shell != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(qbr_shell, bind->name);
            }
            by_ordinal = GetProcAddress(qbr_shell, (LPCSTR) (DWORD) bind->ordinal);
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
    /* SHELL32 brings COMCTL32 in on Windows 95; this kernel's SHELL32 does not. */
    qbr_comctl = GetModuleHandleA("COMCTL32.DLL");
    if (qbr_comctl != NULL) {
        qbr_image_count = (QbrImageCount) GetProcAddress(qbr_comctl, "ImageList_GetImageCount");
        qbr_image_size = (QbrImageSize) GetProcAddress(qbr_comctl, "ImageList_GetIconSize");
        qbr_image_destroy = (QbrImageDestroy) GetProcAddress(qbr_comctl, "ImageList_Destroy");
    }
    if (!quiet) {
        probe_start("bind");
        probe_str("shell", qbr_set((DWORD) qbr_shell));
        probe_str("comctl", qbr_set((DWORD) qbr_comctl));
        probe_u32("found", found);
        probe_u32("miss", missing);
        probe_str("first", first);
        probe_end();
    }
}

/* ---- the tree, read in this process ---------------------------------------------------- */

static HWND qbr_tree(void)
{
    return qbr_dialog != NULL ? GetDlgItem(qbr_dialog, QBR_ID_TREE) : NULL;
}

/* An item's text, state, children and pictures; answers what TVM_GETITEMA answered. */
static LRESULT qbr_item_read(HWND tree, LPARAM item, QbrTvItem *entry, char *text, DWORD cap)
{
    probe_zero(entry, sizeof(*entry));
    text[0] = '\0';
    entry->mask = QBR_TVIF_TEXT | QBR_TVIF_STATE | QBR_TVIF_CHILDREN | QBR_TVIF_IMAGE |
                  QBR_TVIF_SELECTEDIMAGE;
    entry->hItem = item;
    entry->stateMask = 0xFFFF;
    entry->pszText = text;
    entry->cchTextMax = (int) cap;
    entry->iImage = (int) QBR_KEPT_INDEX;
    entry->iSelectedImage = (int) QBR_KEPT_INDEX;
    entry->cChildren = (int) QBR_KEPT_INDEX;
    return SendMessageA(tree, QBR_TVM_GETITEMA, 0, (LPARAM) entry);
}

static void qbr_item_fields(const QbrTvItem *entry, const char *text)
{
    probe_hex("st", entry->state);
    probe_s32("ch", entry->cChildren);
    probe_s32("ii", entry->iImage);
    probe_s32("si", entry->iSelectedImage);
    probe_short_text("t", text[0] != '\0' ? text : "-");
}

/*
 * Every item, depth first as the tree shows them, three levels at most below
 * the roots, each with an index the later lines name it by.
 */
static void qbr_walk(HWND tree, const char *step)
{
    static char text[MAX_PATH];
    LPARAM stack[8];
    DWORD depth = 0;
    LPARAM item;
    QbrTvItem entry;

    qbr_item_count = 0;
    item = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_ROOT, 0);
    while (item != 0 && qbr_item_count < sizeof(qbr_items) / sizeof(qbr_items[0])) {
        LPARAM child;

        qbr_item_read(tree, item, &entry, text, sizeof(text));
        text[MAX_PATH - 1] = '\0';
        qbr_items[qbr_item_count].item = item;
        qbr_items[qbr_item_count].depth = depth;
        qbr_copy(qbr_items[qbr_item_count].text, text, QBR_TEXT);
        probe_start("tvi");
        probe_u32("k", qbr_role);
        probe_str("s", step);
        probe_u32("i", qbr_item_count);
        probe_u32("d", depth);
        qbr_item_fields(&entry, text);
        probe_end();
        qbr_item_count++;
        child = depth < 3 ? SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_CHILD, item) : 0;
        if (child != 0) {
            stack[depth] = item;
            depth++;
            item = child;
            continue;
        }
        for (;;) {
            LPARAM next = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_NEXT, item);

            if (next != 0) {
                item = next;
                break;
            }
            if (depth == 0) {
                item = 0;
                break;
            }
            depth--;
            item = stack[depth];
        }
    }
    probe_start("tvn");
    probe_u32("k", qbr_role);
    probe_str("s", step);
    probe_u32("n", qbr_item_count);
    probe_s32("cnt", (long) SendMessageA(tree, QBR_TVM_GETCOUNT, 0, 0));
    probe_end();
}

/* The walk's item whose text ends with @p tail, or 0. */
static LPARAM qbr_walked(const char *tail)
{
    DWORD index;

    for (index = 0; index < qbr_item_count; index++) {
        if (qbr_ends_with(qbr_items[index].text, tail)) {
            return qbr_items[index].item;
        }
    }
    return 0;
}

/* @p parent's children in the tree's order, with their states. */
static DWORD qbr_children(HWND tree, LPARAM parent, const char *step)
{
    static char text[MAX_PATH];
    QbrTvItem entry;
    LPARAM item;
    DWORD count = 0;

    item = parent != 0 ? SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_CHILD, parent) : 0;
    while (item != 0 && count < 24) {
        qbr_item_read(tree, item, &entry, text, sizeof(text));
        text[MAX_PATH - 1] = '\0';
        probe_start("tvc");
        probe_u32("k", qbr_role);
        probe_str("s", step);
        probe_u32("i", count);
        qbr_item_fields(&entry, text);
        probe_end();
        count++;
        item = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_NEXT, item);
    }
    probe_start("tvcn");
    probe_u32("k", qbr_role);
    probe_str("s", step);
    probe_u32("n", count);
    probe_end();
    return count;
}

/* One item's state and children count, for the lines that follow a change. */
static void qbr_state_line(const char *tag, const char *step, HWND tree, LPARAM item,
                           LRESULT answer)
{
    static char text[MAX_PATH];
    QbrTvItem entry;

    qbr_item_read(tree, item, &entry, text, sizeof(text));
    probe_start(tag);
    probe_u32("k", qbr_role);
    probe_str("s", step);
    probe_s32("r", (long) answer);
    probe_hex("st", entry.state);
    probe_s32("ch", entry.cChildren);
    probe_end();
}

/* The caret's item and text. */
static LPARAM qbr_caret(HWND tree, char *text, DWORD cap)
{
    QbrTvItem entry;
    LPARAM item = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_CARET, 0);

    text[0] = '\0';
    if (item != 0) {
        qbr_item_read(tree, item, &entry, text, cap);
    }
    return item;
}

/* OK's state with each item of the first three levels selected in turn. */
static void qbr_ok_lines(HWND tree)
{
    HWND ok = GetDlgItem(qbr_dialog, IDOK);
    DWORD index;

    for (index = 0; index < qbr_item_count && index < 24; index++) {
        DWORD before = qbr_selections;
        LRESULT answer;

        if (qbr_items[index].depth > 2) {
            continue;
        }
        qbr_last_path[0] = '\0';
        answer = SendMessageA(tree, QBR_TVM_SELECTITEM, QBR_TVGN_CARET, qbr_items[index].item);
        probe_start("oks");
        probe_u32("k", qbr_role);
        probe_u32("i", index);
        probe_s32("r", (long) answer);
        probe_u32("ok", (DWORD) (ok != NULL && IsWindowEnabled(ok)));
        probe_u32("cb", qbr_selections - before);
        probe_short_text("p", qbr_last_path[0] != '\0' ? qbr_last_path : "-");
        probe_end();
    }
}

/* ---- what a tree role reads ------------------------------------------------------------ */

static void qbr_class_line(const char *at, HWND tree)
{
    WNDCLASSA info;
    char name[32];
    int found_any;
    int found_comctl = -1;
    int found_own;
    UINT style;
    HMODULE comctl = GetModuleHandleA("COMCTL32.DLL");

    probe_zero(&info, sizeof(info));
    found_any = GetClassInfoA(NULL, "SysTreeView32", &info) != 0;
    style = info.style;
    if (comctl != NULL) {
        found_comctl = GetClassInfoA(comctl, "SysTreeView32", &info) != 0;
    }
    found_own = GetClassInfoA(qbr_instance, "SysTreeView32", &info) != 0;
    probe_start("cls");
    probe_u32("k", qbr_role);
    probe_str("at", at);
    probe_u32("g", (DWORD) found_any);
    if (found_any) {
        probe_hex("gst", style);
    }
    probe_s32("gm", found_comctl);
    probe_u32("gs", (DWORD) found_own);
    probe_str("cc", qbr_set((DWORD) comctl));
    probe_end();
    if (tree == NULL) {
        return;
    }
    name[0] = '\0';
    GetClassNameA(tree, name, sizeof(name));
    probe_start("clw");
    probe_u32("k", qbr_role);
    probe_short_text("cn", name);
    probe_hex("cst", GetClassLongA(tree, GCL_STYLE));
    /* A global class's atom is from 0xC000 up; its number is the session's (mask). */
    probe_hex("am", GetClassLongA(tree, GCW_ATOM) & 0xFFFFUL);
    probe_hex("ws", (DWORD) GetWindowLongA(tree, GWL_STYLE));
    probe_end();
}

/* The image list against SHGetFileInfoA's two system lists, and its size. */
static void qbr_image_line(HWND tree)
{
    static QbrFileInfo info;
    DWORD normal = (DWORD) SendMessageA(tree, QBR_TVM_GETIMAGELIST, QBR_TVSIL_NORMAL, 0);
    DWORD state = (DWORD) SendMessageA(tree, QBR_TVM_GETIMAGELIST, QBR_TVSIL_STATE, 0);
    DWORD small_list = 0;
    DWORD large_list = 0;
    int count = -1;
    int cx = -1;
    int cy = -1;

    if (qbr_get_info != NULL) {
        probe_zero(&info, sizeof(info));
        small_list = qbr_get_info("C:\\", 0, &info, sizeof(info),
                                  QBR_SHGFI_SYSICONINDEX | QBR_SHGFI_SMALLICON);
        probe_zero(&info, sizeof(info));
        large_list = qbr_get_info("C:\\", 0, &info, sizeof(info), QBR_SHGFI_SYSICONINDEX);
    }
    if (normal != 0 && qbr_image_count != NULL) {
        count = qbr_image_count(normal);
    }
    if (normal != 0 && qbr_image_size != NULL) {
        qbr_image_size(normal, &cx, &cy);
    }
    probe_start("img");
    probe_u32("k", qbr_role);
    probe_str("nl", qbr_set(normal));
    probe_u32("sm", (DWORD) (normal != 0 && normal == small_list));
    probe_u32("lg", (DWORD) (normal != 0 && normal == large_list));
    probe_str("sl", qbr_set(state));
    probe_s32("n", count);
    probe_s32("cx", cx);
    probe_s32("cy", cy);
    probe_end();
}

static void qbr_metric_line(HWND tree)
{
    HWND tips = (HWND) SendMessageA(tree, QBR_TVM_GETTOOLTIPS, 0, 0);
    char name[32];

    name[0] = '\0';
    if (tips != NULL) {
        GetClassNameA(tips, name, sizeof(name));
    }
    probe_start("tvm");
    probe_u32("k", qbr_role);
    probe_s32("ind", (long) SendMessageA(tree, QBR_TVM_GETINDENT, 0, 0));
    probe_s32("vis", (long) SendMessageA(tree, QBR_TVM_GETVISIBLECOUNT, 0, 0));
    probe_s32("ih", (long) SendMessageA(tree, QBR_TVM_GETITEMHEIGHT, 0, 0));
    probe_str("tt", qbr_set((DWORD) tips));
    if (tips != NULL) {
        probe_short_text("ttc", name);
        probe_u32("ttv", (DWORD) IsWindowVisible(tips));
        probe_u32("tto", (DWORD) qbr_ours(tips));
    }
    probe_end();
}

/* The caret's rectangles, its label's and its row's, and a hit test at the label's middle. */
static void qbr_rect_line(HWND tree)
{
    RECT label;
    RECT row;
    QbrHitTest hit;
    LPARAM item = qbr_caret(tree, qbr_text, sizeof(qbr_text));
    LRESULT label_answer;
    LRESULT row_answer;
    LRESULT hit_answer = 0;

    SetRect(&label, -1, -1, -1, -1);
    SetRect(&row, -1, -1, -1, -1);
    /* TVM_GETITEMRECT takes the item in the rectangle's first field. */
    *(LPARAM *) &label = item;
    *(LPARAM *) &row = item;
    label_answer = SendMessageA(tree, QBR_TVM_GETITEMRECT, TRUE, (LPARAM) &label);
    row_answer = SendMessageA(tree, QBR_TVM_GETITEMRECT, FALSE, (LPARAM) &row);
    probe_zero(&hit, sizeof(hit));
    if (label_answer) {
        hit.pt.x = (label.left + label.right) / 2;
        hit.pt.y = (label.top + label.bottom) / 2;
        hit_answer = SendMessageA(tree, QBR_TVM_HITTEST, 0, (LPARAM) &hit);
    }
    probe_start("rc");
    probe_u32("k", qbr_role);
    probe_s32("rl", (long) label_answer);
    if (label_answer) {
        probe_rect("tx", &label);
    }
    probe_s32("rr", (long) row_answer);
    if (row_answer) {
        probe_rect("rw", &row);
    }
    probe_u32("ht", (DWORD) (hit_answer != 0 && hit_answer == item));
    probe_hex("hf", hit.flags);
    probe_end();
}

static void qbr_volume_line(void)
{
    char label[32];
    DWORD serial = 0;
    DWORD length = 0;
    DWORD flags = 0;
    BOOL answer;

    label[0] = '\0';
    answer = GetVolumeInformationA("D:\\", label, sizeof(label), &serial, &length, &flags, NULL,
                                   0);
    probe_start("vol");
    probe_u32("k", qbr_role);
    probe_str("d", "D");
    probe_u32("r", (DWORD) answer);
    probe_u32("ty", GetDriveTypeA("D:\\"));
    probe_short_text("lab", label[0] != '\0' ? label : "-");
    probe_end();
}

static void qbr_read_tree(HWND tree)
{
    qbr_class_line("box", tree);
    qbr_image_line(tree);
    qbr_metric_line(tree);
    qbr_rect_line(tree);
    qbr_volume_line();
    qbr_walk(tree, "up");
    qbr_ok_lines(tree);
}

/* Printers' children, once the box has been made to open it. */
static void qbr_read_printers(HWND tree)
{
    LPARAM printers;
    LRESULT answer;
    LPARAM child;
    DWORD count = 0;
    HWND ok = GetDlgItem(qbr_dialog, IDOK);

    qbr_walk(tree, "up");
    printers = qbr_walked("Printers");
    if (printers == 0) {
        probe_start("prn");
        probe_u32("k", qbr_role);
        probe_str("item", "none");
        probe_end();
        qbr_ok_lines(tree);
        return;
    }
    answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_EXPAND, printers);
    qbr_state_line("prn", "expand", tree, printers, answer);
    qbr_children(tree, printers, "prn");
    child = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_CHILD, printers);
    while (child != 0 && count < 4) {
        DWORD before = qbr_selections;

        qbr_last_path[0] = '\0';
        answer = SendMessageA(tree, QBR_TVM_SELECTITEM, QBR_TVGN_CARET, child);
        probe_start("okp");
        probe_u32("k", qbr_role);
        probe_u32("i", count);
        probe_s32("r", (long) answer);
        probe_u32("ok", (DWORD) (ok != NULL && IsWindowEnabled(ok)));
        probe_u32("cb", qbr_selections - before);
        probe_end();
        count++;
        child = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_NEXT, child);
    }
    qbr_walk(tree, "after");
    qbr_ok_lines(tree);
}

/* ---- what an edits role does ------------------------------------------------------------- */

/*
 * The expand role, one step a tick, so that the double-click's messages are
 * taken by the box's own loop before the next step reads the tree.
 * Answers 1 when the role is done.
 */
static int qbr_expand_step(HWND tree)
{
    LPARAM folder = qbr_parent_item;
    LRESULT answer;
    RECT label;
    POINT point;
    int clicked;

    switch (qbr_step) {
    case 0:
        folder = qbr_caret(tree, qbr_text, sizeof(qbr_text));
        qbr_parent_item = folder;
        probe_start("exc");
        probe_u32("k", qbr_role);
        probe_short_text("t", qbr_text[0] != '\0' ? qbr_text : "-");
        probe_end();
        if (folder == 0) {
            return 1;
        }
        qbr_state_line("exs", "init", tree, folder, 0);
        qbr_children(tree, folder, "init");
        probe_start("mk");
        probe_u32("k", qbr_role);
        probe_u32("r", (DWORD) CreateDirectoryA(QBR_NEW, NULL));
        probe_end();
        answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_COLLAPSE, folder);
        qbr_state_line("exs", "coll", tree, folder, answer);
        answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_EXPAND, folder);
        qbr_state_line("exs", "reexp", tree, folder, answer);
        qbr_children(tree, folder, "reexp");
        answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_COLLAPSE, folder);
        qbr_state_line("exs", "coll2", tree, folder, answer);
        return 0;
    case 1:
        *(LPARAM *) &label = folder;
        clicked = 0;
        if (SendMessageA(tree, QBR_TVM_GETITEMRECT, TRUE, (LPARAM) &label)) {
            point.x = (label.left + label.right) / 2;
            point.y = (label.top + label.bottom) / 2;
            ClientToScreen(tree, &point);
            clicked = probe_in_dblclick(point.x, point.y);
        }
        probe_start("dbl");
        probe_u32("k", qbr_role);
        probe_u32("clk", (DWORD) clicked);
        probe_u32("fg", (DWORD) (GetForegroundWindow() == qbr_dialog));
        probe_end();
        return 0;
    case 2:
        /* A tick later still, as a double-click's second press comes after the first's paint. */
        return 0;
    case 3:
        qbr_state_line("exs", "dbl", tree, folder, 0);
        qbr_children(tree, folder, "dbl");
        answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_COLLAPSE | QBR_TVE_COLLAPSERESET,
                              folder);
        qbr_state_line("exs", "reset", tree, folder, answer);
        qbr_children(tree, folder, "reset");
        answer = SendMessageA(tree, QBR_TVM_EXPAND, QBR_TVE_EXPAND, folder);
        qbr_state_line("exs", "reexp2", tree, folder, answer);
        qbr_children(tree, folder, "reexp2");
        probe_start("cst");
        probe_u32("k", qbr_role);
        probe_hex("st", GetClassLongA(tree, GCL_STYLE));
        probe_end();
        return 1;
    default:
        return 1;
    }
}

static void qbr_read_sort(HWND tree)
{
    LPARAM folder = qbr_caret(tree, qbr_text, sizeof(qbr_text));
    LPARAM parent;
    LRESULT answer;

    probe_start("srtc");
    probe_u32("k", qbr_role);
    probe_short_text("t", qbr_text[0] != '\0' ? qbr_text : "-");
    probe_end();
    if (folder == 0) {
        return;
    }
    qbr_children(tree, folder, "box");
    answer = SendMessageA(tree, QBR_TVM_SORTCHILDREN, FALSE, folder);
    probe_start("srt");
    probe_u32("k", qbr_role);
    probe_s32("r", (long) answer);
    probe_end();
    qbr_children(tree, folder, "sorted");
    parent = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_PARENT, folder);
    qbr_children(tree, parent, "parent");
}

static void qbr_read_messages(HWND tree)
{
    static char text[MAX_PATH];
    char name[32];
    QbrTvItem entry;
    LPARAM computer;
    LPARAM drive;
    LPARAM found;
    LRESULT answer;
    LRESULT second;
    HWND edit;
    DWORD list;
    int count = -1;
    int cx = -1;
    int cy = -1;

    qbr_walk(tree, "up");
    computer = qbr_walked("My Computer");
    drive = qbr_walked("(C:)");
    if (drive == 0) {
        drive = computer;
    }
    if (drive == 0) {
        probe_start("msg");
        probe_u32("k", qbr_role);
        probe_str("item", "none");
        probe_end();
        return;
    }

    answer = SendMessageA(tree, QBR_TVM_SELECTITEM, QBR_TVGN_DROPHILITE, drive);
    found = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_DROPHILITE, 0);
    qbr_item_read(tree, drive, &entry, text, sizeof(text));
    probe_start("dh");
    probe_u32("k", qbr_role);
    probe_str("s", "set");
    probe_s32("r", (long) answer);
    probe_u32("same", (DWORD) (found != 0 && found == drive));
    probe_str("nx", qbr_set((DWORD) found));
    probe_u32("dst", (DWORD) ((entry.state & QBR_TVIS_DROPHILITED) != 0));
    probe_end();
    answer = SendMessageA(tree, QBR_TVM_SELECTITEM, QBR_TVGN_DROPHILITE, 0);
    found = SendMessageA(tree, QBR_TVM_GETNEXTITEM, QBR_TVGN_DROPHILITE, 0);
    qbr_item_read(tree, drive, &entry, text, sizeof(text));
    probe_start("dh");
    probe_u32("k", qbr_role);
    probe_str("s", "clear");
    probe_s32("r", (long) answer);
    probe_str("nx", qbr_set((DWORD) found));
    probe_u32("dst", (DWORD) ((entry.state & QBR_TVIS_DROPHILITED) != 0));
    probe_end();

    edit = (HWND) SendMessageA(tree, QBR_TVM_EDITLABELA, 0, drive);
    second = SendMessageA(tree, QBR_TVM_GETEDITCONTROL, 0, 0);
    name[0] = '\0';
    text[0] = '\0';
    if (edit != NULL) {
        GetClassNameA(edit, name, sizeof(name));
        GetWindowTextA(edit, text, sizeof(text));
    }
    probe_start("ed");
    probe_u32("k", qbr_role);
    probe_str("r", qbr_set((DWORD) edit));
    probe_u32("same", (DWORD) (edit != NULL && (HWND) second == edit));
    probe_str("gc", qbr_set((DWORD) second));
    if (edit != NULL) {
        probe_short_text("cn", name);
        probe_u32("v", (DWORD) IsWindowVisible(edit));
        probe_s32("id", (long) GetDlgCtrlID(edit));
        probe_short_text("t", text[0] != '\0' ? text : "-");
    }
    probe_end();
    answer = SendMessageA(tree, QBR_TVM_ENDEDITLABELNOW, TRUE, 0);
    qbr_item_read(tree, drive, &entry, text, sizeof(text));
    probe_start("ede");
    probe_u32("k", qbr_role);
    probe_s32("r", (long) answer);
    probe_u32("gone", (DWORD) (edit == NULL || !IsWindow(edit)));
    probe_short_text("t", text[0] != '\0' ? text : "-");
    probe_end();

    list = (DWORD) SendMessageA(tree, QBR_TVM_CREATEDRAGIMAGE, 0, drive);
    if (list != 0 && qbr_image_count != NULL) {
        count = qbr_image_count(list);
    }
    if (list != 0 && qbr_image_size != NULL) {
        qbr_image_size(list, &cx, &cy);
    }
    probe_start("di");
    probe_u32("k", qbr_role);
    probe_str("r", qbr_set(list));
    probe_s32("n", count);
    probe_s32("cx", cx);
    probe_s32("cy", cy);
    probe_end();
    if (list != 0 && qbr_image_destroy != NULL) {
        qbr_image_destroy(list);
    }

    text[0] = '~';
    text[1] = 'K';
    text[2] = '\0';
    answer = SendMessageA(tree, QBR_TVM_GETISEARCHSTRINGA, 0, (LPARAM) text);
    probe_start("is");
    probe_u32("k", qbr_role);
    probe_s32("r", (long) answer);
    probe_short_text("t", text[0] != '\0' ? text : "-");
    probe_end();

    if (computer != 0) {
        qbr_children(tree, computer, "pc");
        answer = SendMessageA(tree, QBR_TVM_SORTCHILDREN, FALSE, computer);
        probe_start("srt");
        probe_u32("k", qbr_role);
        probe_s32("r", (long) answer);
        probe_end();
        qbr_children(tree, computer, "pcsort");
    }
}

/* ---- the box, in a child --------------------------------------------------------------- */

static int qbr_is_dialog(HWND window)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && qbr_ours(window) && IsWindowVisible(window);
}

typedef struct QbrSeek
{
    HWND skip;
    HWND found;
} QbrSeek;

static BOOL CALLBACK qbr_seek_one(HWND window, LPARAM parameter)
{
    QbrSeek *seek = (QbrSeek *) parameter;

    if (window != seek->skip && qbr_is_dialog(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* A box of this process other than @p skip, the browse dialog. */
static HWND qbr_seek(HWND skip)
{
    QbrSeek seek;

    seek.found = NULL;
    seek.skip = skip;
    EnumWindows((WNDENUMPROC) qbr_seek_one, (LPARAM) &seek);
    return seek.found;
}

static BOOL CALLBACK qbr_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (qbr_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, (qbr_guard_posts & 1) ? IDOK : IDCANCEL, 0);
        qbr_guard_posts++;
    }
    return TRUE;
}

/*
 * Past its deadline, IDCANCEL and IDOK in turn to every dialog of this
 * process; 3 s later still, the child ends itself.
 */
static DWORD WINAPI qbr_guard(LPVOID parameter)
{
    (void) parameter;
    while (!qbr_guard_stop) {
        Sleep(250);
        if (qbr_guard_stop) {
            break;
        }
        if ((long) (GetTickCount() - qbr_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) qbr_guard_one, 0);
        }
        if ((long) (GetTickCount() - qbr_guard_until) >= (long) QBR_GUARD_END_MS) {
            ExitProcess(QBR_CODE | 0xEF);
        }
    }
    return 0;
}

static HANDLE qbr_guard_start(DWORD ms)
{
    DWORD id;

    qbr_guard_stop = 0;
    qbr_guard_posts = 0;
    qbr_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, qbr_guard, NULL, 0, &id);
}

static void qbr_guard_end(HANDLE thread)
{
    qbr_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* A box that is not the browse dialog: named once, then IDCANCEL, IDOK, WM_CLOSE. */
static void qbr_box(HWND box)
{
    DWORD index;

    for (index = 0; index < qbr_box_count; index++) {
        if (qbr_boxes[index] == box) {
            qbr_box_rounds[index]++;
            PostMessageA(box, qbr_box_rounds[index] % 2 ? WM_CLOSE : WM_COMMAND, IDOK, 0);
            return;
        }
    }
    if (qbr_box_count < 4) {
        qbr_boxes[qbr_box_count] = box;
        qbr_box_rounds[qbr_box_count] = 0;
        qbr_box_count++;
        qbr_text[0] = '\0';
        GetWindowTextA(box, qbr_text, sizeof(qbr_text));
        probe_start("bfx");
        probe_u32("k", qbr_role);
        probe_short_text("t", qbr_text[0] != '\0' ? qbr_text : "-");
        probe_end();
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
}

static int CALLBACK qbr_callback(HWND dialog, UINT message, LPARAM lparam, LPARAM data)
{
    (void) data;
    if (qbr_order_count + 1 < sizeof(qbr_order)) {
        qbr_order[qbr_order_count] = message == QBR_BFFM_INITIALIZED   ? 'I'
                                     : message == QBR_BFFM_SELCHANGED ? 'S'
                                                                      : '?';
        qbr_order_count++;
        qbr_order[qbr_order_count] = '\0';
    }
    if (message == QBR_BFFM_INITIALIZED) {
        qbr_dialog = dialog;
        qbr_init_tick = qbr_ticks;
        if (qbr_roles[qbr_role].select != NULL) {
            qbr_select_answer = SendMessageA(dialog, QBR_BFFM_SETSELECTIONA, TRUE,
                                             (LPARAM) qbr_roles[qbr_role].select);
        }
    } else if (message == QBR_BFFM_SELCHANGED) {
        qbr_selections++;
        qbr_last_path[0] = '\0';
        if (qbr_path_of != NULL && lparam != 0 &&
            !qbr_path_of((const void *) lparam, qbr_last_path)) {
            qbr_last_path[0] = '\0';
        }
    }
    return 0;
}

/* The role's reading, once the box is up and painted; answers 1 when it is done. */
static int qbr_read(HWND tree)
{
    HWND ok = GetDlgItem(qbr_dialog, IDOK);

    switch (qbr_role) {
    case QBR_K_TREE:
        qbr_read_tree(tree);
        return 1;
    case QBR_K_FSDIRS:
    case QBR_K_ANCES:
    case QBR_K_COMP:
        qbr_walk(tree, "up");
        qbr_ok_lines(tree);
        return 1;
    case QBR_K_PRINT:
        qbr_read_printers(tree);
        return 1;
    case QBR_K_EXPAND:
        return qbr_expand_step(tree);
    case QBR_K_SORT:
        qbr_read_sort(tree);
        return 1;
    case QBR_K_MSGS:
        qbr_read_messages(tree);
        return 1;
    case QBR_K_PICK:
    case QBR_K_CASE:
        qbr_caret(tree, qbr_text, sizeof(qbr_text));
        probe_start("pkc");
        probe_u32("k", qbr_role);
        probe_s32("ss", (long) qbr_select_answer);
        probe_u32("ok", (DWORD) (ok != NULL && IsWindowEnabled(ok)));
        probe_short_text("t", qbr_text[0] != '\0' ? qbr_text : "-");
        probe_end();
        return 1;
    default:
        return 1;
    }
}

/* Two ticks after BFFM_INITIALIZED the box is up and painted; the role reads it. */
static int CALLBACK qbr_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND dialog = qbr_dialog;
    HWND tree;
    HWND box;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (qbr_in_tick) {
        return 0;
    }
    qbr_in_tick = 1;
    qbr_ticks++;
    box = qbr_seek(dialog);
    tree = qbr_tree();
    if (box != NULL) {
        qbr_box(box);
    } else if (!qbr_done && dialog != NULL && IsWindow(dialog) && IsWindowVisible(dialog) &&
               qbr_ticks >= qbr_init_tick + 2 && tree != NULL) {
        if (qbr_read(tree)) {
            qbr_done = 1;
            if (qbr_role == QBR_K_PICK || qbr_role == QBR_K_CASE) {
                PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED),
                             (LPARAM) GetDlgItem(dialog, IDOK));
            } else {
                PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
            }
        } else {
            qbr_step++;
        }
    } else if (qbr_ticks >= QBR_TICKS_MAX) {
        qbr_done = 1;
        if (dialog != NULL && IsWindow(dialog)) {
            PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        }
    }
    qbr_in_tick = 0;
    return 0;
}

/* The pidl item by item: its size and type, its bytes in rows of twelve. */
static void qbr_pidl_lines(const BYTE *pidl)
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
        /* The shell's file-system items carry a DOS date and time at bytes 8 to 11 (mask). */
        file_system = size >= 14 && (pidl[offset + 2] & 0x30) == 0x30;
        probe_start("bfi");
        probe_u32("k", qbr_role);
        probe_u32("i", item);
        probe_u32("cb", size);
        probe_hex("ty", pidl[offset + 2]);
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
            probe_u32("k", qbr_role);
            probe_u32("i", item);
            probe_u32("o", at);
            probe_str("h", row);
            probe_end();
        }
        offset += size;
        item++;
    }
    probe_start("bfp");
    probe_u32("k", qbr_role);
    probe_u32("n", item);
    probe_u32("sz", offset + 2);
    probe_end();
}

static void qbr_register(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = qbr_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = QBR_OWNER_CLASS;
    RegisterClassA(&wc);
}

static void qbr_kid(void)
{
    static char display[MAX_PATH];
    const QbrRole *role = &qbr_roles[qbr_role];
    QbrBrowseInfo info;
    HANDLE guard;
    void *pidl;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    BOOL got;

    qbr_id = role->edits ? QBR_EDIT_ID : QBR_TREE_ID;
    probe_begin(qbr_id);
    if (qbr_role == QBR_K_EXPAND) {
        probe_in_init(qbr_id);
    }
    qbr_bind(1);
    if (qbr_browse == NULL) {
        qbr_missing("bfa", "SHBrowseForFolderA");
        ExitProcess(QBR_CODE | 0xEE);
    }
    if (qbr_role == QBR_K_TREE) {
        qbr_class_line("pre", NULL);
    }
    qbr_register();
    qbr_owner = CreateWindowExA(0, QBR_OWNER_CLASS, "Q100 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                0, 0, 240, 120, NULL, NULL, qbr_instance, NULL);
    SetForegroundWindow(qbr_owner);
    qbr_pump(150);
    probe_zero(&info, sizeof(info));
    display[0] = '~';
    display[1] = 'K';
    display[2] = '\0';
    info.hwndOwner = qbr_owner;
    info.pidlRoot = NULL;
    info.pszDisplayName = display;
    info.lpszTitle = "Q100 browse";
    info.ulFlags = role->flags;
    info.lpfn = qbr_callback;
    info.lParam = 0x100;
    info.iImage = (int) QBR_KEPT_INDEX;
    probe_start("bfa");
    probe_u32("k", qbr_role);
    probe_str("c", role->label);
    probe_hex("fl", info.ulFlags);
    probe_str("sel", role->select != NULL ? "s" : "0");
    probe_end();
    guard = qbr_guard_start(role->guard_ms);
    SetTimer(qbr_owner, QBR_TIMER, QBR_TICK_MS, (TIMERPROC) qbr_tick);
    SetLastError(0x1B1BUL);
    start = GetTickCount();
    pidl = qbr_browse(&info);
    error = GetLastError();
    elapsed = GetTickCount() - start;
    KillTimer(qbr_owner, QBR_TIMER);
    qbr_guard_end(guard);
    probe_start("bfr");
    probe_u32("k", qbr_role);
    probe_str("r", pidl != NULL ? "s" : "0");
    if (error == 0x1B1BUL) {
        probe_str("e", "k");
    } else {
        probe_u32("e", error);
    }
    probe_u32("el", qbr_bucket(elapsed));
    probe_str("ord", qbr_order_count != 0 ? qbr_order : "-");
    probe_u32("sel", qbr_selections);
    probe_u32("gd", (DWORD) qbr_guard_posts);
    probe_u32("bx", qbr_box_count);
    probe_u32("read", (DWORD) (qbr_done && qbr_dialog != NULL));
    probe_end();
    probe_start("bfo");
    probe_u32("k", qbr_role);
    probe_short_text("dn", display[0] != '\0' ? display : "-");
    if (info.iImage == (int) QBR_KEPT_INDEX) {
        probe_str("img", "k");
    } else {
        probe_s32("sii", info.iImage);
    }
    probe_end();
    if (pidl != NULL) {
        qbr_pidl_lines((const BYTE *) pidl);
        qbr_path[0] = '\0';
        got = qbr_path_of != NULL && qbr_path_of(pidl, qbr_path);
        probe_start("bfg");
        probe_u32("k", qbr_role);
        probe_u32("r", (DWORD) got);
        probe_short_text("t", qbr_path[0] != '\0' ? qbr_path : "-");
        probe_end();
        if (qbr_shfree != NULL) {
            qbr_shfree(pidl);
        }
    }
    DestroyWindow(qbr_owner);
    qbr_pump(50);
    ExitProcess(QBR_CODE | qbr_role);
}

/* ---- the parent ------------------------------------------------------------------------ */

/* One child: started, waited for, ended if it has to be. */
static void qbr_kid_case(DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD start;
    DWORD code = 0;
    DWORD length;
    int killed = 0;
    BOOL spawned;

    if (qbr_too_late(qbr_roles[role].label)) {
        return;
    }
    qbr_copy(arguments, QBR_KID " ", sizeof(arguments));
    length = qbr_length(arguments);
    probe_format_hex(arguments, length, role);
    start = GetTickCount();
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, qbr_roles[role].kid_ms) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", qbr_roles[role].label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("el", qbr_bucket(GetTickCount() - start));
    probe_end();
}

/* The desktop folder's own path, through the shell as the box reads it. */
static int qbr_desk_where(void)
{
    void *pidl = NULL;

    qbr_desk[0] = '\0';
    if (qbr_special == NULL || qbr_path_of == NULL ||
        qbr_special(NULL, QBR_CSIDL_DESKTOPDIRECTORY, &pidl) != 0 || pidl == NULL) {
        return 0;
    }
    if (!qbr_path_of(pidl, qbr_desk)) {
        qbr_desk[0] = '\0';
    }
    if (qbr_shfree != NULL) {
        qbr_shfree(pidl);
    }
    return qbr_desk[0] != '\0' && qbr_exists(qbr_desk);
}

/* A folder and a file of this program's own on the desktop, only where neither is yet. */
static void qbr_desk_setup(void)
{
    DWORD folder = 0;
    DWORD file = 0;
    int where = qbr_desk_where();

    qbr_desk_made = 0;
    if (where) {
        qbr_join(qbr_desk_folder, qbr_desk, QBR_DESK_FOLDER);
        qbr_join(qbr_desk_file, qbr_desk, QBR_DESK_FILE);
        if (!qbr_exists(qbr_desk_folder) && !qbr_exists(qbr_desk_file)) {
            folder = (DWORD) CreateDirectoryA(qbr_desk_folder, NULL);
            file = (DWORD) qbr_write_text(qbr_desk_file, "Q100 desk\r\n");
            qbr_desk_made = 1;
        }
    }
    probe_start("desk");
    probe_u32("where", (DWORD) where);
    probe_short_text("p", qbr_desk[0] != '\0' ? qbr_desk : "-");
    probe_u32("made", (DWORD) qbr_desk_made);
    probe_u32("dir", folder);
    probe_u32("file", file);
    probe_end();
}

static int qbr_desk_cleanup(void)
{
    int gone;

    if (!qbr_desk_made) {
        return 1;
    }
    SetFileAttributesA(qbr_desk_file, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(qbr_desk_file);
    RemoveDirectoryA(qbr_desk_folder);
    gone = !qbr_exists(qbr_desk_file) && !qbr_exists(qbr_desk_folder);
    probe_start("deskgone");
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "desk_removed");
    return gone;
}

/* C:\W95T\TMP\Q1BR: PAR with Old in it, SORT with its fourteen folders, and MiXed. */
static void qbr_fixture_setup(void)
{
    DWORD made = 0;
    DWORD index;

    qbr_tmp_made = !qbr_exists(QBR_TMP);
    CreateDirectoryA(QBR_TMP, NULL);
    if (qbr_exists(QBR_WORK)) {
        qbr_remove_tree(QBR_WORK, 0);
    }
    made += (DWORD) CreateDirectoryA(QBR_WORK, NULL);
    made += (DWORD) CreateDirectoryA(QBR_PAR, NULL);
    made += (DWORD) CreateDirectoryA(QBR_OLD, NULL);
    made += (DWORD) CreateDirectoryA(QBR_SORT, NULL);
    made += (DWORD) CreateDirectoryA(QBR_MIXED, NULL);
    for (index = 0; index < sizeof(qbr_sort_names) / sizeof(qbr_sort_names[0]); index++) {
        qbr_join(qbr_path, QBR_SORT, qbr_sort_names[index]);
        made += (DWORD) CreateDirectoryA(qbr_path, NULL);
    }
    probe_start("fix");
    probe_u32("tmp", (DWORD) qbr_tmp_made);
    probe_u32("made", made);
    probe_end();
}

static int qbr_fixture_cleanup(void)
{
    DWORD removed = qbr_remove_tree(QBR_WORK, 0);
    int gone = !qbr_exists(QBR_WORK);

    if (qbr_tmp_made) {
        RemoveDirectoryA(QBR_TMP);
    }
    probe_start("fixgone");
    probe_u32("removed", removed);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "fixture_removed");
    return gone;
}

static void qbr_tree_entry(void)
{
    DWORD role;
    int restored;

    qbr_phase("setup");
    qbr_desk_setup();
    qbr_phase("boxes");
    for (role = QBR_K_TREE; role <= QBR_K_PRINT; role++) {
        qbr_kid_case(role);
    }
    qbr_phase("cleanup");
    restored = qbr_desk_cleanup();
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

static void qbr_edit_entry(void)
{
    DWORD role;
    int restored;

    qbr_phase("setup");
    qbr_fixture_setup();
    qbr_phase("boxes");
    for (role = QBR_K_EXPAND; role <= QBR_K_CASE; role++) {
        qbr_kid_case(role);
    }
    qbr_phase("cleanup");
    restored = qbr_fixture_cleanup();
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- the entry ---------------------------------------------------------------------------- */

void w95t_entry(void)
{
    int edits;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    qbr_started = GetTickCount();
    qbr_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(QBR_KID)) {
        qbr_role = probe_argument_hex(QBR_KID);
        if (qbr_role < 1 || qbr_role > QBR_ROLES) {
            ExitProcess(QBR_CODE | 0xFF);
        }
        qbr_kid();
    }
    edits = probe_has_argument(QBR_EDIT_WORD);
    qbr_id = edits ? QBR_EDIT_ID : QBR_TREE_ID;
    probe_begin(qbr_id);
    probe_in_init(qbr_id);
    probe_env("start");
    qbr_bind(0);
    if (qbr_browse == NULL) {
        qbr_missing("browse", "SHBrowseForFolderA");
    } else if (edits) {
        qbr_edit_entry();
    } else {
        qbr_tree_entry();
    }
    qbr_phase_end();
    probe_env("end");
    probe_finish();
}
