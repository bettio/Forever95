/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Explorer-style Open and Save As box, as Windows 95 shows it to a program
 * whose call names no old-style hook or template (86:29-95; 86T; 86E; 99K;
 * 99R; 99F). It is laid out as Windows 95's; in lst1's place a
 * SHELLDLL_DefView holds a SysListView32 in List view, our own views'
 * (ADR-238), with the folder's items: its folders first, then the files the
 * type takes, each by the name the shell shows. Look In holds the folder's
 * chain from the Desktop down; the toolbar goes up a level, makes a folder and
 * switches the view.
 *
 * A hook, or a caller's template, is a child dialog of the box's, which is
 * told what happens by WM_NOTIFY (CDN_ codes) and may ask the box with CDM_
 * messages, as Windows 95's is.
 */

#include "comdlg32.h"

#include "folder_text.h"
#include "link_read.h"
#include "views.h"

#define WM_USER 0x0400
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_TABSTOP 0x00010000UL
#define DS_3DLOOK 0x0004UL
#define DS_SETFONT 0x0040UL
#define DS_CONTROL 0x0400UL
#define LVS_SINGLESEL 0x0004UL
#define DT_NOPREFIX 0x0800U
#define MB_DEFBUTTON2 0x0100U

/* SetWindowPos's HWND_BOTTOM: the hook's dialog stays last in the box's order (86:94). */
#define HWND_BOTTOM_PLACE ((HWND) 1)

#define CSIDL_DESKTOP_LIST 0x0000
#define GWL_ID (-12)
#define CSIDL_DRIVES_LIST 0x0011
#define SHARD_PATH 2

#define HKEY_CLASSES_ROOT_KEY ((HKEY) 0x80000000UL)
#define DEFAULT_ICON_KEY "\\DefaultIcon"

#define WH_MSGFILTER_CODE (-1)
#define VK_F4_KEY 0x73
#define MSGF_DIALOGBOX_CODE 0

/* The static a template marks the standard controls' place with. */
#define STC32_ID 1119
#define GW_HWNDNEXT 2
#define GW_CHILD 5

#define BOX_PATH 260
#define PICKED_MAX 64
#define BOX_LIST_GROWTH 32
#define BOX_FILTERS 32
#define BOX_CHAIN 32
#define BOX_TEXT 64
#define DEFAULT_EXTENSION_ADDED 3

/* The template and the controls, as dlgs.h numbers them. */
#define NEWFILEOPENORD 1547
#define STC1 0x0440
#define STC2 0x0441
#define STC3 0x0442
#define STC4 0x0443
#define CHX1_ID 0x0410
#define PSH_HELP 0x040E
#define LST1_ID 0x0460
#define LST2_ID 0x0461
#define CMB1_ID 0x0470
#define CMB2_ID 0x0471
#define EDT1_ID 0x0480
#define STC32 0x045F
#define VIEW_LIST_ID 1
#define TOOLBAR_ID 1

/* The toolbar's commands and the box's keys, Windows 95's. */
#define COMMAND_UP 40961
#define COMMAND_NEW_FOLDER 40962
#define COMMAND_LIST 40963
#define COMMAND_DETAILS 40964
#define COMMAND_DROP_LOOK_IN 40965

/* The view's pictures in this DLL's strip: COMCTL32's view strip's own order. */
#define PICTURE_LIST 2
#define PICTURE_DETAILS 3
#define PICTURE_PARENT 8
#define PICTURE_NEW_FOLDER 11
/* WS_CHILD, WS_VISIBLE, TBSTYLE_TOOLTIPS, CCS_NODIVIDER, CCS_NORESIZE, CCS_TOP (86:85). */
#define TOOLBAR_STYLE 0x50000145UL
/* List view's narrowest column in the box (86:58-63; 99R: C:\'s and My Computer's 112). */
#define LIST_MINIMUM 112

#define OFN_SHAREAWARE 0x00004000UL
#define OFN_NOREADONLYRETURN 0x00008000UL
#define OFN_NOTESTFILECREATE 0x00010000UL
#define OFN_NODEREFERENCELINKS 0x00100000UL
#define OFN_OVERWRITEPROMPT 0x00000002UL

#define CDN_FIRST (0U - 601U)
#define CDN_INITDONE (CDN_FIRST - 0U)
#define CDN_SELCHANGE (CDN_FIRST - 1U)
#define CDN_FOLDERCHANGE (CDN_FIRST - 2U)
#define CDN_SHAREVIOLATION (CDN_FIRST - 3U)
#define OFN_SHAREFALLTHROUGH 2
#define OFN_SHARENOWARN 1
#define ERROR_SHARING_VIOLATION 32UL
#define CDN_HELP (CDN_FIRST - 4U)
#define CDN_FILEOK (CDN_FIRST - 5U)
#define CDN_TYPECHANGE (CDN_FIRST - 6U)

#define CDM_FIRST (WM_USER + 100)
#define CDM_GETSPEC (CDM_FIRST + 0)
#define CDM_GETFILEPATH (CDM_FIRST + 1)
#define CDM_GETFOLDERPATH (CDM_FIRST + 2)
#define CDM_GETFOLDERIDLIST (CDM_FIRST + 3)
#define CDM_SETCONTROLTEXT (CDM_FIRST + 4)
#define CDM_HIDECONTROL (CDM_FIRST + 5)
#define CDM_SETDEFEXT (CDM_FIRST + 6)

/*
 * The view tells the box of a new selection later, from its queue, once for
 * any number of changes, as Windows 95's does (86:104-106: the edit still
 * empty right after LVM_SETITEMSTATE, one CDN_SELCHANGE after).
 */
#define WM_BOX_SELECTED (WM_USER + 0x0200)

#define DWL_MSGRESULT 0
#define CB_GETLBTEXT 0x0148
#define CB_GETCOUNT 0x0146
#define CB_RESETCONTENT 0x014B
#define CB_GETITEMDATA 0x0150
#define CB_SETITEMHEIGHT 0x0153
#define CB_SHOWDROPDOWN 0x014F
#define CB_GETDROPPEDSTATE 0x0157
#define CB_SETEXTENDEDUI 0x0155
#define CBN_DROPDOWN 7
#define CBN_CLOSEUP 8
#define CBN_SELENDOK 9
#define LB_SETITEMHEIGHT 0x01A0
#define EM_SETSEL_ALL (-1)
#define ODT_COMBOBOX 3
#define ODS_COMBOBOXEDIT_FLAG 0x1000U
#define NM_DBLCLK_CODE ((UINT) -3)
#define NM_RETURN_CODE ((UINT) -4)
#define NM_RCLICK_CODE ((UINT) -5)
#define WM_CONTEXTMENU_MESSAGE 0x007B
#define TPM_RIGHTBUTTON 0x0002U
#define VK_SHIFT_KEY 0x10
#define VK_BACK 0x08
#define VK_F5 0x74

/* The kinds of place the box shows, and of item in it. */
#define PLACE_DESKTOP 0
#define PLACE_COMPUTER 1
#define PLACE_FOLDER 2

#define ITEM_FILE 0
#define ITEM_FOLDER 1
#define ITEM_DRIVE 2
#define ITEM_COMPUTER 3

typedef struct
{
    NMHDR hdr;
    OPENFILENAMEA *lpOFN;
    char *pszFile;
} OFNOTIFYA;

typedef struct
{
    int kind;
    DWORD attributes;
    DWORD size;
    FILETIME written;
    HICON icon;
    /* The icon is that of all its type's files; it is an earlier item's, which destroys it. */
    BOOL type_icon;
    BOOL borrowed_icon;
    /* Its full path, empty for My Computer; the name the disk has; the name the shell shows. */
    char path[BOX_PATH];
    char name[BOX_PATH];
    char shown[BOX_PATH];
    /* Its type as Details' Type column says it. */
    char type[80];
} BoxItem;

/*
 * Look In's item data: Windows 95's points at a structure whose fifth word
 * is the item's depth and sixth 1 for the Desktop, 2 below it (86:38-48);
 * the first and third and fourth are pointers there too.
 */
typedef struct
{
    const char *shown;
    DWORD reserved;
    const char *path;
    const void *self;
    DWORD depth;
    DWORD kind;
    HICON icon;
    int place;
    char shown_text[BOX_PATH];
    char path_text[BOX_PATH];
} LookInItem;

typedef struct
{
    OPENFILENAMEA *caller;
    BOOL save;
    HWND box;
    HWND view;
    HWND list;
    HWND toolbar;
    HWND child;
    LPOFNHOOKPROC hook;
    UINT fileok_message;
    UINT share_message;
    UINT help_message;
    UINT lbselch_message;
    /* Where the box is, and the pattern its type takes. */
    int place;
    char folder[BOX_PATH];
    char pattern[BOX_PATH];
    /* What the view shows, in its order. */
    BoxItem *items;
    int count;
    int capacity;
    /* The column Details last sorted by: 0 the names, 1 the sizes, 2 the types, 3 the times. */
    int sort_column;
    BOOL columns_made;
    /* The type list's patterns, each with its offset in lpstrFilter. */
    int filters;
    char filter_pattern[BOX_FILTERS][BOX_TEXT];
    BOOL custom_first;
    /* Look In's chain. */
    int chain;
    LookInItem chain_items[BOX_CHAIN];
    /* The folder the caller had, put back with OFN_NOCHANGEDIR. */
    char start[BOX_PATH];
    char default_extension[BOX_TEXT];
    BOOL ready;
    BOOL selection_owed;
    /* The items selected, the last one first, as a multiple selection names them. */
    int picked[PICKED_MAX];
    int picked_count;
    /* What the edit shows for a name, and the name it stands for ("A" for A.txt). */
    char edit_shown[BOX_PATH];
    char edit_spec[BOX_PATH];
    /* lpstrFile's name, put in the edit at the first move, and its folder. */
    BOOL first_name;
    char first_folder[BOX_PATH];
    /* The type the view shows, as Files of type's list numbers it. */
    int type_shown;
    OPENFILENAMEA told_copy;
} ExplorerBox;

static ExplorerBox *making;
static CRITICAL_SECTION boxes_lock;

#define BOXES 4
static ExplorerBox *boxes[BOXES];

void explorer_box_start(void)
{
    InitializeCriticalSection(&boxes_lock);
}

static void zero_bytes(void *to, DWORD size)
{
    BYTE *at = (BYTE *) to;

    while (size-- != 0) {
        *at++ = 0;
    }
}

static void copy_bytes(void *to, const void *from, DWORD size)
{
    const BYTE *source = (const BYTE *) from;
    BYTE *at = (BYTE *) to;

    while (size-- != 0) {
        *at++ = *source++;
    }
}

static void copy_text(char *to, const char *from, int size)
{
    lstrcpynA(to, from != NULL ? from : "", size);
}

static ExplorerBox *box_of(HWND window)
{
    ExplorerBox *found = NULL;

    EnterCriticalSection(&boxes_lock);
    for (int index = 0; index < BOXES; index++) {
        if (boxes[index] != NULL && boxes[index]->box == window) {
            found = boxes[index];
        }
    }
    if (found == NULL && making != NULL && making->box == 0) {
        making->box = window;
        found = making;
        for (int index = 0; index < BOXES; index++) {
            if (boxes[index] == NULL) {
                boxes[index] = making;
                break;
            }
        }
    }
    LeaveCriticalSection(&boxes_lock);

    return found;
}

static void forget(ExplorerBox *state)
{
    EnterCriticalSection(&boxes_lock);
    for (int index = 0; index < BOXES; index++) {
        if (boxes[index] == state) {
            boxes[index] = NULL;
        }
    }
    LeaveCriticalSection(&boxes_lock);
}

static BOOL has_wildcards(const char *text)
{
    for (; *text != '\0'; text++) {
        if (*text == '*' || *text == '?') {
            return TRUE;
        }
    }

    return FALSE;
}

static char folded(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static int compare_folded(const char *a, const char *b)
{
    while (*a != '\0' && folded(*a) == folded(*b)) {
        a++;
        b++;
    }

    return (int) (BYTE) folded(*a) - (int) (BYTE) folded(*b);
}

/* Whether @p name matches one pattern, '*' any run and '?' any one, case ignored. */
static BOOL matches(const char *pattern, const char *name)
{
    if (*pattern == '\0') {
        return *name == '\0';
    }
    if (*pattern == '*') {
        for (const char *at = name;; at++) {
            if (matches(pattern + 1, at)) {
                return TRUE;
            }
            if (*at == '\0') {
                return FALSE;
            }
        }
    }
    if (*name == '\0') {
        /* "*.*" takes a name with no dot, as FindFirstFile's does. */
        return pattern[0] == '.' && pattern[1] == '*' && pattern[2] == '\0';
    }
    if (*pattern == '?' || folded(*pattern) == folded(*name)) {
        return matches(pattern + 1, name + 1);
    }

    return FALSE;
}

/* Whether @p name matches any of a type's patterns, which ';' parts. */
static BOOL takes(const char *patterns, const char *name)
{
    char one[BOX_TEXT];
    int length = 0;

    for (const char *at = patterns;; at++) {
        if (*at == ';' || *at == '\0') {
            one[length] = '\0';
            if (length > 0 && matches(one, name)) {
                return TRUE;
            }
            length = 0;
            if (*at == '\0') {
                return patterns[0] == '\0';
            }
        } else if (length < BOX_TEXT - 1) {
            one[length++] = *at;
        }
    }
}

/* ---- the items ---------------------------------------------------------------------------- */

static BoxItem *add_item(ExplorerBox *state)
{
    if (state->count == state->capacity) {
        int capacity = state->capacity + BOX_LIST_GROWTH;
        HANDLE heap = GetProcessHeap();
        BoxItem *grown = state->items == NULL
                             ? (BoxItem *) HeapAlloc(heap, 0, capacity * sizeof(BoxItem))
                             : (BoxItem *) HeapReAlloc(heap, 0, state->items,
                                                       capacity * sizeof(BoxItem));

        if (grown == NULL) {
            return NULL;
        }
        state->items = grown;
        state->capacity = capacity;
    }

    BoxItem *item = &state->items[state->count++];

    zero_bytes(item, sizeof(*item));
    return item;
}

static void shown_name(const char *path, char *shown)
{
    SHFILEINFOA info;

    info.szDisplayName[0] = '\0';
    SHGetFileInfoA(path, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
    copy_text(shown, info.szDisplayName, BOX_PATH);
}

/* Two times' order, the earlier first. */
static int compare_times(const FILETIME *a, const FILETIME *b)
{
    if (a->dwHighDateTime != b->dwHighDateTime) {
        return a->dwHighDateTime < b->dwHighDateTime ? -1 : 1;
    }
    if (a->dwLowDateTime != b->dwLowDateTime) {
        return a->dwLowDateTime < b->dwLowDateTime ? -1 : 1;
    }

    return 0;
}

/*
 * Folders first, then files, each by the name the shell shows (86:58-63),
 * or by the column Details' header was clicked on, the smallest first, the
 * name deciding between equals (SE7:59-87: by size, S1023 to S1m).
 */
static int item_before(const BoxItem *a, const BoxItem *b, int column)
{
    BOOL a_folder = a->kind != ITEM_FILE;
    BOOL b_folder = b->kind != ITEM_FILE;
    int order = 0;

    if (a_folder != b_folder) {
        return a_folder ? -1 : 1;
    }
    if (a->kind == ITEM_DRIVE && b->kind == ITEM_DRIVE) {
        return compare_folded(a->path, b->path);
    }
    if (column == 1 && a->size != b->size) {
        order = a->size < b->size ? -1 : 1;
    } else if (column == 2) {
        order = compare_folded(a->type, b->type);
    } else if (column == 3) {
        order = compare_times(&a->written, &b->written);
    }

    return order != 0 ? order : compare_folded(a->shown, b->shown);
}

static void copy_item(BoxItem *to, const BoxItem *from)
{
    const BYTE *source = (const BYTE *) from;
    BYTE *at = (BYTE *) to;

    for (DWORD left = sizeof(BoxItem); left != 0; left--) {
        *at++ = *source++;
    }
}

static void sort_items(ExplorerBox *state)
{
    static BoxItem moving;

    for (int index = 1; index < state->count; index++) {
        int at = index;

        copy_item(&moving, &state->items[index]);
        while (at > 0 && item_before(&moving, &state->items[at - 1], state->sort_column) < 0) {
            copy_item(&state->items[at], &state->items[at - 1]);
            at--;
        }
        copy_item(&state->items[at], &moving);
    }
}

static void join(char *to, const char *folder, const char *name)
{
    int length;

    copy_text(to, folder, BOX_PATH);
    length = lstrlenA(to);
    if (length > 0 && to[length - 1] != '\\' && length < BOX_PATH - 1) {
        to[length++] = '\\';
        to[length] = '\0';
    }
    lstrcpynA(to + length, name, BOX_PATH - length);
}

/* The folder's own items: its folders, and its files the type takes; hidden ones are not shown. */
static void fill_folder(ExplorerBox *state, const char *folder)
{
    char search[BOX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE finding;

    join(search, folder, "*.*");
    finding = FindFirstFileA(search, &found);
    if (finding == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        BOOL directory = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        BoxItem *item;

        if ((found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0 ||
            lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0) {
            continue;
        }
        if (!directory && !takes(state->pattern, found.cFileName)) {
            continue;
        }
        item = add_item(state);
        if (item == NULL) {
            break;
        }
        item->kind = directory ? ITEM_FOLDER : ITEM_FILE;
        item->attributes = found.dwFileAttributes;
        item->size = found.nFileSizeLow;
        item->written = found.ftLastWriteTime;
        copy_text(item->name, found.cFileName, BOX_PATH);
        join(item->path, folder, found.cFileName);
        shown_name(item->path, item->shown);
    } while (FindNextFileA(finding, &found));
    FindClose(finding);
}

/* My Computer's drives (99R:60-80). */
static void fill_computer(ExplorerBox *state)
{
    DWORD drives = GetLogicalDrives();

    for (int letter = 0; letter < 26; letter++) {
        BoxItem *item;

        if ((drives & (1UL << letter)) == 0) {
            continue;
        }
        item = add_item(state);
        if (item == NULL) {
            return;
        }
        item->kind = ITEM_DRIVE;
        item->path[0] = (char) ('A' + letter);
        item->path[1] = ':';
        item->path[2] = '\\';
        item->path[3] = '\0';
        copy_text(item->name, item->path, BOX_PATH);
        shown_name(item->path, item->shown);
    }
}

/*
 * The Desktop's folder, as its own empty list names it: the path the
 * registry spells (86:21: "C:\WINDOWS\DESKTOP" at CDN_INITDONE).
 */
static void desktop_folder(char *path)
{
    void *list = NULL;

    path[0] = '\0';
    if (SHGetSpecialFolderLocation(0, CSIDL_DESKTOP_LIST, &list) == 0 && list != NULL) {
        SHGetPathFromIDListA(list, path);
        SHFree(list);
    }
}

static void fill_desktop(ExplorerBox *state)
{
    char desktop[BOX_PATH];
    BoxItem *item = add_item(state);

    if (item != NULL) {
        item->kind = ITEM_COMPUTER;
        copy_text(item->shown, "My Computer", BOX_PATH);
        copy_text(item->name, "My Computer", BOX_PATH);
    }
    desktop_folder(desktop);
    if (desktop[0] != '\0') {
        fill_folder(state, desktop);
    }
}

/* A name's extension with its dot, or "". */
static const char *dot_extension(const char *name)
{
    const char *dot = name + lstrlenA(name);

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }

    return dot;
}

/*
 * Whether the files of an extension all show one picture, their class's. A
 * class whose DefaultIcon is "%1" shows each file's own, as a program's does,
 * a shortcut what it leads to or names, and a .COM what runs it.
 */
static BOOL one_picture(const char *extension)
{
    char key[BOX_PATH];
    char picture[BOX_PATH];
    LONG size = BOX_PATH - (LONG) sizeof(DEFAULT_ICON_KEY);

    if (lstrcmpiA(extension, ".lnk") == 0 || lstrcmpiA(extension, ".pif") == 0 ||
        lstrcmpiA(extension, ".com") == 0) {
        return FALSE;
    }
    if (extension[0] == '\0' || RegQueryValueA(HKEY_CLASSES_ROOT_KEY, extension, key, &size) != 0 ||
        key[0] == '\0') {
        return TRUE;
    }
    lstrcatA(key, DEFAULT_ICON_KEY);
    size = sizeof(picture);
    if (RegQueryValueA(HKEY_CLASSES_ROOT_KEY, key, picture, &size) != 0) {
        return TRUE;
    }
    for (const char *at = picture; *at != '\0'; at++) {
        if (at[0] == '%' && at[1] == '1') {
            return FALSE;
        }
    }

    return TRUE;
}

/* An item's small icon, and its type with it. */
static HICON small_icon(BoxItem *item)
{
    SHFILEINFOA info;

    info.hIcon = 0;
    info.szTypeName[0] = '\0';
    item->type[0] = '\0';
    if (item->kind == ITEM_COMPUTER) {
        return (HICON) LoadImageA(comdlg32_instance, MAKEINTRESOURCEA(COMDLG32_ICON_COMPUTER),
                                  IMAGE_ICON, 16, 16, 0);
    }
    SHGetFileInfoA(item->path, 0, &info, sizeof(info),
                   SHGFI_ICON | SHGFI_SMALLICON | SHGFI_TYPENAME);
    copy_text(item->type, info.szTypeName, sizeof(item->type));

    return info.hIcon;
}

/*
 * An item's icon and type. A file whose type has one picture takes an earlier
 * file's: a program's documents show an icon of the program's, which is read
 * whole for each one asked for, and the window system has room for few icons.
 * Folders come before every file, so none finds a file before it.
 */
static void take_icon(ExplorerBox *state, int index)
{
    BoxItem *item = &state->items[index];
    const char *extension = dot_extension(item->name);
    const BoxItem *same = NULL;

    for (int before = index - 1; before >= 0; before--) {
        if (state->items[before].kind == ITEM_FILE &&
            lstrcmpiA(dot_extension(state->items[before].name), extension) == 0) {
            same = &state->items[before];
            break;
        }
    }
    if (same != NULL && same->type_icon) {
        item->icon = same->icon;
        item->type_icon = TRUE;
        item->borrowed_icon = TRUE;
        copy_text(item->type, same->type, sizeof(item->type));
        return;
    }
    item->icon = small_icon(item);
    item->type_icon = same == NULL && one_picture(extension);
}

static void set_column_text(HWND list, int index, int column, const char *text)
{
    LV_ITEM item;

    zero_bytes(&item, sizeof(item));
    item.iItem = index;
    item.iSubItem = column;
    item.pszText = (char *) text;
    SendMessageA(list, LVM_SETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
}

/*
 * An item's columns past its name, as Details writes them: the size in
 * whole KB rounded up, none for a folder; the type; the time it was last
 * written, "8/24/96 10:30 AM" (SE7:12-41).
 */
static void column_texts(const ExplorerBox *state, int index, const BoxItem *item)
{
    char text[FOLDER_TEXT_SIZE];
    FILETIME local;
    SYSTEMTIME when;

    text[0] = '\0';
    if (item->kind == ITEM_FILE) {
        folder_text_kilobytes(item->size, 0, text);
    }
    set_column_text(state->list, index, 1, text);
    set_column_text(state->list, index, 2, item->type);
    text[0] = '\0';
    if ((item->kind == ITEM_FILE || item->kind == ITEM_FOLDER) &&
        FileTimeToLocalFileTime(&item->written, &local) && FileTimeToSystemTime(&local, &when)) {
        folder_text_date(when.wYear, when.wMonth, when.wDay, when.wHour, when.wMinute, text);
    }
    set_column_text(state->list, index, 3, text);
}

static void forget_items(ExplorerBox *state)
{
    for (int index = 0; index < state->count; index++) {
        if (state->items[index].icon != 0 && !state->items[index].borrowed_icon) {
            DestroyIcon(state->items[index].icon);
        }
    }
    state->count = 0;
}

/*
 * List or Details, from the toolbar's check group or the menu's View. The
 * columns are made the first time: Name 120, Size 60 at the right, Type 120
 * and Modified 120 (SE7:12-16). Details is not kept: each box opens in List
 * (SE7:403-414).
 */
static void set_box_view(ExplorerBox *state, BOOL details)
{
    static const struct
    {
        const char *title;
        int width;
        int format;
    } columns[] = {{"Name", 120, LVCFMT_LEFT},
                   {"Size", 60, LVCFMT_RIGHT},
                   {"Type", 120, LVCFMT_LEFT},
                   {"Modified", 120, LVCFMT_LEFT}};
    LONG style = GetWindowLongA(state->list, GWL_STYLE);

    if (details && !state->columns_made) {
        for (int index = 0; index < 4; index++) {
            LV_COLUMN column;

            zero_bytes(&column, sizeof(column));
            column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
            column.fmt = columns[index].format;
            column.cx = columns[index].width;
            column.pszText = (char *) columns[index].title;
            column.iSubItem = index;
            SendMessageA(state->list, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
        }
        state->columns_made = TRUE;
    }
    SetWindowLongA(state->list, GWL_STYLE,
                   (LONG) (((DWORD) style & ~LVS_TYPEMASK) | (details ? LVS_REPORT : LVS_LIST)));
    SendMessageA(state->toolbar, TB_CHECKBUTTON, COMMAND_LIST, !details);
    SendMessageA(state->toolbar, TB_CHECKBUTTON, COMMAND_DETAILS, details);
}

/* The view filled again from the place, the first item focused and none selected (86:58-63). */
static void fill_view(ExplorerBox *state)
{
    SendMessageA(state->list, WM_SETREDRAW, FALSE, 0);
    SendMessageA(state->list, LVM_DELETEALLITEMS, 0, 0);
    state->picked_count = 0;
    forget_items(state);
    if (state->place == PLACE_DESKTOP) {
        fill_desktop(state);
    } else if (state->place == PLACE_COMPUTER) {
        fill_computer(state);
    } else {
        fill_folder(state, state->folder);
    }
    sort_items(state);
    for (int index = 0; index < state->count; index++) {
        int at;

        take_icon(state, index);
        at = listview_add(state->list, state->items[index].shown, state->items[index].icon,
                          (LPARAM) index);
        if (at >= 0) {
            column_texts(state, at, &state->items[index]);
        }
    }
    if (state->count > 0) {
        LV_ITEM focus;

        zero_bytes(&focus, sizeof(focus));
        focus.state = LVIS_FOCUSED;
        focus.stateMask = LVIS_FOCUSED | LVIS_SELECTED;
        SendMessageA(state->list, LVM_SETITEMSTATE, 0, (LPARAM) &focus);
    }
    SendMessageA(state->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(state->list, NULL, TRUE);
}

/* ---- Look In ------------------------------------------------------------------------------ */

static void add_chain(ExplorerBox *state, int place, const char *shown, const char *path,
                      DWORD depth)
{
    LookInItem *item;

    if (state->chain >= BOX_CHAIN) {
        return;
    }
    item = &state->chain_items[state->chain++];
    zero_bytes(item, sizeof(*item));
    copy_text(item->shown_text, shown, BOX_PATH);
    copy_text(item->path_text, path, BOX_PATH);
    item->shown = item->shown_text;
    item->path = item->path_text;
    item->self = item;
    item->depth = depth;
    item->kind = depth == 0 ? 1 : 2;
    item->place = place;
}

/* The chain from the Desktop down to where the box is (86:38-48; 86B:99-103). */
static void fill_look_in(ExplorerBox *state)
{
    HWND combo = GetDlgItem(state->box, CMB2_ID);
    char desktop[BOX_PATH];

    state->chain = 0;
    desktop_folder(desktop);
    add_chain(state, PLACE_DESKTOP, "Desktop", desktop, 0);
    if (state->place != PLACE_DESKTOP) {
        add_chain(state, PLACE_COMPUTER, "My Computer", "", 1);
    }
    /* The drive, a root folder too (86B:144-150: " (C:)" for C:\), then each folder down. */
    if (state->place == PLACE_FOLDER) {
        char part[BOX_PATH];
        char shown[BOX_PATH];
        int length = lstrlenA(state->folder);
        DWORD depth = 2;

        lstrcpynA(part, state->folder, 4);
        shown_name(part, shown);
        add_chain(state, PLACE_FOLDER, shown, part, depth++);
        for (int at = 4; at <= length; at++) {
            if (state->folder[at] != '\\' && state->folder[at] != '\0') {
                continue;
            }
            lstrcpynA(part, state->folder, at + 1);
            shown_name(part, shown);
            add_chain(state, PLACE_FOLDER, shown, part, depth++);
        }
    }

    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    for (int index = 0; index < state->chain; index++) {
        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) state->chain_items[index].shown_text);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM) index, (LPARAM) &state->chain_items[index]);
    }
    SendMessageA(combo, CB_SETCURSEL, (WPARAM) (state->chain - 1), 0);
}

/* An item drawn: its icon, indented by its depth in the list, not in the box itself. */
static void draw_look_in(ExplorerBox *state, const DRAWITEMSTRUCT *draw)
{
    const LookInItem *item;
    BOOL chosen = (draw->itemState & ODS_SELECTED) != 0;
    int indent;
    RECT text;
    HICON icon = 0;
    SHFILEINFOA info;

    if ((int) draw->itemID < 0 || (int) draw->itemID >= state->chain) {
        return;
    }
    item = &state->chain_items[draw->itemID];
    indent = (draw->itemState & ODS_COMBOBOXEDIT) != 0 ? 0 : (int) item->depth * 10;
    FillRect(draw->hDC, &draw->rcItem, GetSysColorBrush(COLOR_WINDOW));
    if (item->place == PLACE_COMPUTER) {
        icon = (HICON) LoadImageA(comdlg32_instance, MAKEINTRESOURCEA(COMDLG32_ICON_COMPUTER),
                                  IMAGE_ICON, 16, 16, 0);
    } else if (item->path_text[0] != '\0') {
        info.hIcon = 0;
        SHGetFileInfoA(item->path_text, 0, &info, sizeof(info), SHGFI_ICON | SHGFI_SMALLICON);
        icon = info.hIcon;
    }
    if (icon != 0) {
        DrawIconEx(draw->hDC, draw->rcItem.left + 2 + indent, draw->rcItem.top, icon, 16, 16, 0, 0,
                   DI_NORMAL);
        DestroyIcon(icon);
    }
    text = draw->rcItem;
    text.left += 2 + indent + 18;
    if (chosen) {
        FillRect(draw->hDC, &text, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    text.left += 2;
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextA(draw->hDC, item->shown_text, -1, &text,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

/* ---- the hook ----------------------------------------------------------------------------- */

static LRESULT tell_hook(ExplorerBox *state, UINT code)
{
    OFNOTIFYA told;

    if (state->child == 0) {
        return 0;
    }
    zero_bytes(&told, sizeof(told));
    told.hdr.hwndFrom = state->box;
    told.hdr.idFrom = 0;
    told.hdr.code = code;
    told.lpOFN = state->caller;

    return SendMessageA(state->child, WM_NOTIFY, 0, (LPARAM) &told);
}

/*
 * A notice the hook answers in its DWL_MSGRESULT, naming a file for
 * CDN_SHAREVIOLATION (86E:440); 0 with no hook.
 */
static LRESULT ask_hook(ExplorerBox *state, UINT code, char *file)
{
    OFNOTIFYA told;

    if (state->child == 0) {
        return 0;
    }
    zero_bytes(&told, sizeof(told));
    told.hdr.hwndFrom = state->box;
    told.hdr.idFrom = 0;
    told.hdr.code = code;
    told.lpOFN = state->caller;
    told.pszFile = file;
    SetWindowLongA(state->child, DWL_MSGRESULT, 0);
    SendMessageA(state->child, WM_NOTIFY, 0, (LPARAM) &told);

    return GetWindowLongA(state->child, DWL_MSGRESULT);
}

/* A CDN_SELCHANGE posted, one for any number of changes until it is told. */
static void owe_selection(ExplorerBox *state)
{
    if (!state->selection_owed) {
        state->selection_owed = TRUE;
        PostMessageA(state->box, WM_BOX_SELECTED, 0, 0);
    }
}

/* The box moved to a place: the view filled again, and the hook told (86:127-133). */
static void move_to(ExplorerBox *state, int place, const char *folder)
{
    state->place = place;
    copy_text(state->folder, place == PLACE_FOLDER ? folder : "", BOX_PATH);
    if (place == PLACE_FOLDER) {
        SetCurrentDirectoryA(state->folder);
    }
    if (state->child != 0) {
        SendMessageA(state->child, WM_SETREDRAW, FALSE, 0);
    }
    /* My Computer's drives are not renamed in place (99R:79: 0x52000047). */
    SetWindowLongA(state->list, GWL_STYLE,
                   place == PLACE_COMPUTER
                       ? GetWindowLongA(state->list, GWL_STYLE) & ~LVS_EDITLABELS
                       : GetWindowLongA(state->list, GWL_STYLE) | LVS_EDITLABELS);
    fill_view(state);
    fill_look_in(state);
    SendMessageA(state->toolbar, TB_ENABLEBUTTON, COMMAND_UP, place != PLACE_DESKTOP);
    SendMessageA(state->toolbar, TB_ENABLEBUTTON, COMMAND_NEW_FOLDER, place == PLACE_FOLDER);
    if (state->child != 0) {
        SendMessageA(state->child, WM_SETREDRAW, TRUE, 0);
    }
    if (state->ready) {
        tell_hook(state, CDN_FOLDERCHANGE);
        /* Selected whole, as the dialog's focus selects an edit, so that typing replaces it. */
        if (state->first_name) {
            state->first_name = FALSE;
            SetDlgItemTextA(state->box, EDT1_ID, state->edit_shown);
            SendDlgItemMessageA(state->box, EDT1_ID, EM_SETSEL, 0, -1);
        }
        /*
         * CDN_SELCHANGE comes from the queue, after whatever moved the box has
         * returned (99R:63-67: after the probe's own line), when the view
         * has an item to focus (99K2:162-165).
         */
        if (state->count > 0) {
            owe_selection(state);
        }
    }
}

/* ---- the types ---------------------------------------------------------------------------- */

/* The type list from lpstrFilter, the custom filter first where it is chosen (99F:787-991). */
static void fill_types(ExplorerBox *state)
{
    HWND combo = GetDlgItem(state->box, CMB1_ID);
    OPENFILENAMEA *caller = state->caller;
    const char *at = caller->lpstrFilter;
    DWORD chosen = caller->nFilterIndex;

    state->filters = 0;
    state->custom_first = chosen == 0 && caller->lpstrCustomFilter != NULL &&
                          caller->lpstrCustomFilter[0] != '\0';
    if (state->custom_first) {
        const char *pattern = caller->lpstrCustomFilter + lstrlenA(caller->lpstrCustomFilter) + 1;

        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) caller->lpstrCustomFilter);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM) state->filters,
                     (LPARAM) state->filter_pattern[state->filters]);
        copy_text(state->filter_pattern[state->filters++], pattern, BOX_TEXT);
    }
    while (at != NULL && *at != '\0' && state->filters < BOX_FILTERS) {
        const char *pattern = at + lstrlenA(at) + 1;

        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) at);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM) state->filters,
                     (LPARAM) state->filter_pattern[state->filters]);
        copy_text(state->filter_pattern[state->filters++], pattern, BOX_TEXT);
        at = pattern + lstrlenA(pattern) + 1;
    }

    int index = 0;

    if (!state->custom_first && caller->lpstrFilter != NULL) {
        if (chosen == 0 || chosen > (DWORD) state->filters) {
            caller->nFilterIndex = 1;
            chosen = 1;
        }
        index = (int) chosen - 1;
    }
    state->type_shown = index;
    if (state->filters > 0) {
        SendMessageA(combo, CB_SETCURSEL, (WPARAM) index, 0);
        copy_text(state->pattern, state->filter_pattern[index], BOX_PATH);
    } else {
        caller->nFilterIndex = 0;
        state->pattern[0] = '\0';
    }
}

/* ---- the view ----------------------------------------------------------------------------- */

static int selected_item(const ExplorerBox *state)
{
    return (int) SendMessageA(state->list, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_SELECTED);
}

/* An item picked goes first in the order the edit names them in; one given up leaves it. */
static void note_pick(ExplorerBox *state, int item, BOOL picked)
{
    int kept = 0;

    for (int at = 0; at < state->picked_count; at++) {
        if (state->picked[at] != item) {
            state->picked[kept++] = state->picked[at];
        }
    }
    state->picked_count = kept;
    if (picked && item >= 0) {
        if (state->picked_count == PICKED_MAX) {
            state->picked_count--;
        }
        for (int at = state->picked_count; at > 0; at--) {
            state->picked[at] = state->picked[at - 1];
        }
        state->picked[0] = item;
        state->picked_count++;
    }
}

/* A file's name as a selection gives it: as shown, with its extension in small letters. */
static void spec_of(const BoxItem *item, char *out)
{
    const char *dot = NULL;

    for (const char *at = item->name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }
    copy_text(out, item->shown, BOX_PATH);
    if (dot != NULL && lstrlenA(out) + lstrlenA(dot) < BOX_PATH) {
        char lowered[BOX_TEXT];

        copy_text(lowered, dot, BOX_TEXT);
        CharLowerA(lowered);
        lstrcatA(out, lowered);
    }
}

/*
 * A selection's name goes into the edit, a folder's does not (99K:133-135,
 * 154); a multiple selection's files go in quoted, the last picked first,
 * each followed by a space (86T:263-266).
 */
static void selection_changed(ExplorerBox *state)
{
    char text[BOX_PATH];
    char spec[BOX_PATH];
    int files = 0;
    int index = selected_item(state);

    text[0] = '\0';
    for (int at = 0; at < state->picked_count; at++) {
        const BoxItem *item;

        if (state->picked[at] < 0 || state->picked[at] >= state->count) {
            continue;
        }
        item = &state->items[state->picked[at]];
        if (item->kind != ITEM_FILE) {
            continue;
        }
        spec_of(item, spec);
        if (lstrlenA(text) + lstrlenA(spec) + 4 < BOX_PATH) {
            lstrcatA(text, "\"");
            lstrcatA(text, spec);
            lstrcatA(text, "\" ");
        }
        files++;
    }
    if (files > 1) {
        copy_text(state->edit_shown, text, BOX_PATH);
        copy_text(state->edit_spec, text, BOX_PATH);
        SetDlgItemTextA(state->box, EDT1_ID, text);
    } else if (index >= 0 && index < state->count && state->items[index].kind == ITEM_FILE) {
        copy_text(state->edit_shown, state->items[index].shown, BOX_PATH);
        spec_of(&state->items[index], state->edit_spec);
        SetDlgItemTextA(state->box, EDT1_ID, state->items[index].shown);
    }
    tell_hook(state, CDN_SELCHANGE);
}

static void context_menu(ExplorerBox *state, BOOL keyboard);

static LRESULT WINAPI view_procedure(HWND view, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY) {
        const NMHDR *told = (const NMHDR *) lparam;
        HWND box = GetParent(view);

        if (told->code == LVN_ITEMCHANGED) {
            const NM_LISTVIEW *changed = (const NM_LISTVIEW *) lparam;
            ExplorerBox *state = box_of(box);

            if (((changed->uNewState ^ changed->uOldState) & LVIS_SELECTED) != 0 &&
                state != NULL) {
                note_pick(state, changed->iItem, (changed->uNewState & LVIS_SELECTED) != 0);
                owe_selection(state);
            }
            return 0;
        }

        return SendMessageA(box, WM_NOTIFY, wparam, lparam);
    }
    if (message == WM_CONTEXTMENU_MESSAGE) {
        ExplorerBox *state = box_of(GetParent(view));

        if (state != NULL) {
            context_menu(state, lparam == (LPARAM) -1);
        }
        return 0;
    }
    /* The view hands the focus on to its list (99K:75: Tab lands on SysListView32). */
    if (message == WM_SETFOCUS) {
        HWND list = GetDlgItem(view, VIEW_LIST_ID);

        if (list != 0) {
            SetFocus(list);
        }
        return 0;
    }
    if (message == WM_SIZE) {
        HWND list = GetDlgItem(view, VIEW_LIST_ID);

        if (list != 0) {
            MoveWindow(list, 0, 0, (int) (lparam & 0xFFFF), (int) (lparam >> 16), TRUE);
        }
    }

    return DefWindowProcA(view, message, wparam, lparam);
}

static BOOL view_registered;

static BOOL register_view(void)
{
    WNDCLASSA view_class;

    if (view_registered) {
        return TRUE;
    }
    zero_bytes(&view_class, sizeof(view_class));
    view_class.lpfnWndProc = view_procedure;
    view_class.hInstance = comdlg32_instance;
    view_class.hCursor = LoadCursorA(0, MAKEINTRESOURCEA(32512));
    view_class.lpszClassName = "SHELLDLL_DefView";
    view_registered = RegisterClassA(&view_class) != 0;

    return view_registered;
}

/*
 * The view, which this DLL's template puts after lst1 in lst1's place, as
 * Windows 95's box has it (86:46-52), and the list in it.
 */
static BOOL make_view(ExplorerBox *state)
{
    RECT rect;
    DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | LVS_LIST | LVS_SHAREIMAGELISTS;

    state->view = GetDlgItem(state->box, LST2_ID);
    if (state->view == 0) {
        return FALSE;
    }
    /* Made by the box, not by its template: it tells its parent of its children (86:47). */
    SetWindowLongA(state->view, GWL_EXSTYLE, 0);
    GetClientRect(state->view, &rect);
    if ((state->caller->Flags & OFN_ALLOWMULTISELECT) == 0) {
        style |= LVS_SINGLESEL;
    }
    style |= LVS_EDITLABELS;
    state->list = CreateWindowExA(WS_EX_CLIENTEDGE, "SysListView32", "", style, 0, 0, rect.right,
                                  rect.bottom, state->view, (HMENU) VIEW_LIST_ID,
                                  comdlg32_instance, 0);
    if (state->list != 0) {
        listview_set_list_minimum(state->list, LIST_MINIMUM);
    }

    return state->list != 0;
}

/* The toolbar in stc1's place, last in the order (86:85-92). */
static const TBBUTTON toolbar_buttons[] = {
    {PICTURE_PARENT, 0, 0, TBSTYLE_SEP, {0, 0}, 0, 0},
    {PICTURE_PARENT, COMMAND_UP, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {PICTURE_PARENT, 0, 0, TBSTYLE_SEP, {0, 0}, 0, 0},
    {PICTURE_NEW_FOLDER, COMMAND_NEW_FOLDER, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {PICTURE_PARENT, 0, 0, TBSTYLE_SEP, {0, 0}, 0, 0},
    {PICTURE_LIST, COMMAND_LIST, TBSTATE_ENABLED | TBSTATE_CHECKED, TBSTYLE_CHECK | TBSTYLE_GROUP,
     {0, 0}, 0, 0},
    {PICTURE_DETAILS, COMMAND_DETAILS, TBSTATE_ENABLED, TBSTYLE_CHECK | TBSTYLE_GROUP, {0, 0}, 0,
     0},
};

static BOOL make_toolbar(ExplorerBox *state)
{
    HWND placeholder = GetDlgItem(state->box, STC1);
    RECT rect;

    if (placeholder == 0) {
        return FALSE;
    }
    GetWindowRect(placeholder, &rect);
    MapWindowPoints(0, state->box, (POINT *) &rect, 2);
    state->toolbar = CreateWindowExA(0, "ToolbarWindow32", "", TOOLBAR_STYLE, rect.left, rect.top,
                                     rect.right - rect.left, rect.bottom - rect.top, state->box,
                                     (HMENU) TOOLBAR_ID, comdlg32_instance, 0);
    if (state->toolbar == 0) {
        return FALSE;
    }
    toolbar_take_pictures(state->toolbar, comdlg32_instance, COMDLG32_BITMAP_VIEW);
    SendMessageA(state->toolbar, TB_ADDBUTTONSA,
                 sizeof(toolbar_buttons) / sizeof(toolbar_buttons[0]), (LPARAM) toolbar_buttons);

    return TRUE;
}

/* ---- the box's size ----------------------------------------------------------------------- */

/*
 * The client as tall as its lowest visible control and 8: 267 with Help and
 * the read-only box, 260 with the box alone, 239 with neither (86:30, 194,
 * 261; 86T:457).
 */
static void shrink(ExplorerBox *state)
{
    static const int ids[] = {EDT1_ID, CMB1_ID, CHX1_ID, IDOK, IDCANCEL, PSH_HELP};
    int lowest = 0;
    RECT window;
    RECT client;

    for (unsigned index = 0; index < sizeof(ids) / sizeof(ids[0]); index++) {
        HWND control = GetDlgItem(state->box, ids[index]);
        RECT rect;

        if (control == 0 || (GetWindowLongA(control, GWL_STYLE) & WS_VISIBLE) == 0) {
            continue;
        }
        GetWindowRect(control, &rect);
        MapWindowPoints(0, state->box, (POINT *) &rect, 2);
        if (rect.bottom > lowest) {
            lowest = rect.bottom;
        }
    }
    GetWindowRect(state->box, &window);
    GetClientRect(state->box, &client);
    SetWindowPos(state->box, 0, 0, 0, window.right - window.left,
                 (window.bottom - window.top) - client.bottom + lowest + 8,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void hide(HWND box, int id)
{
    HWND control = GetDlgItem(box, id);

    if (control != 0) {
        EnableWindow(control, FALSE);
        ShowWindow(control, SW_HIDE);
    }
}

/* ---- the child ---------------------------------------------------------------------------- */

/* A hook with no template of its own gets an empty dialog to be the procedure of (86:12-18). */
static const struct
{
    DWORD style;
    DWORD ex_style;
    WORD items;
    short x;
    short y;
    short cx;
    short cy;
    WORD menu;
    WORD window_class;
    WORD title;
    WORD points;
    WORD face[14];
} empty_child = {
    WS_CHILD | DS_3DLOOK | DS_CONTROL | DS_SETFONT,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    8,
    {'M', 'S', ' ', 'S', 'a', 'n', 's', ' ', 'S', 'e', 'r', 'i', 'f', 0},
};

static BOOL WINAPI no_hook_procedure(HWND child, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) child;
    (void) message;
    (void) wparam;
    (void) lparam;

    return FALSE;
}

static HWND make_child(ExplorerBox *state)
{
    OPENFILENAMEA *caller = state->caller;
    DLGPROC procedure =
        state->hook != NULL ? (DLGPROC) (void *) state->hook : no_hook_procedure;
    const void *dialog = &empty_child;
    HINSTANCE instance = comdlg32_instance;

    if ((caller->Flags & OFN_ENABLETEMPLATEHANDLE) != 0) {
        dialog = (const void *) caller->hInstance;
        instance = 0;
    } else if ((caller->Flags & OFN_ENABLETEMPLATE) != 0) {
        HANDLE found = FindResourceA(caller->hInstance, caller->lpTemplateName, RT_DIALOG);
        HANDLE loaded = found != 0 ? LoadResource(caller->hInstance, found) : 0;

        dialog = loaded != 0 ? LockResource(loaded) : NULL;
        instance = caller->hInstance;
    } else if ((caller->Flags & OFN_ENABLEHOOK) == 0) {
        return 0;
    }
    /* OFN_ENABLEHOOK with no hook still makes the empty child (86E:530-546, role 0xE). */
    if (dialog == NULL) {
        return 0;
    }

    return CreateDialogIndirectParamA(instance, dialog, state->box, procedure, (LPARAM) caller);
}

/* ---- OK ----------------------------------------------------------------------------------- */

static void current_spec(const ExplorerBox *state, char *out);
static void first_name(ExplorerBox *state);

static void folder_path(const ExplorerBox *state, char *out)
{
    if (state->place == PLACE_FOLDER) {
        copy_text(out, state->folder, BOX_PATH);
    } else if (state->place == PLACE_DESKTOP) {
        desktop_folder(out);
    } else {
        out[0] = '\0';
    }
}

/* Whether @p path is a folder there is, a drive's root included. */
static BOOL is_folder(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    return attributes != 0xFFFFFFFFUL && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static BOOL file_exists(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    return attributes != 0xFFFFFFFFUL && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/* The full path the edit names, relative to the box's folder. */
static void full_path(const ExplorerBox *state, const char *typed, char *out)
{
    char base[BOX_PATH];
    char *part;
    char joined[BOX_PATH];

    folder_path(state, base);
    if ((typed[0] != '\0' && typed[1] == ':') || typed[0] == '\\') {
        copy_text(joined, typed, BOX_PATH);
    } else {
        join(joined, base, typed);
    }
    if (GetFullPathNameA(joined, BOX_PATH, out, &part) == 0) {
        copy_text(out, joined, BOX_PATH);
    }

    /* A trailing dot typed stays, which the default extension follows (99R:726: NEW..dat). */
    int typed_length = lstrlenA(typed);
    int length = lstrlenA(out);

    if (typed_length > 0 && typed[typed_length - 1] == '.' && length > 0 && out[length - 1] != '.' &&
        length + 1 < BOX_PATH) {
        out[length] = '.';
        out[length + 1] = '\0';
    }
}

/* Where the name starts and its extension's dot, as nFileOffset and nFileExtension say. */
static void offsets(const char *path, WORD *offset, WORD *extension)
{
    int name = 0;
    int dot = -1;

    for (int at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\' || path[at] == ':') {
            name = at + 1;
            dot = -1;
        } else if (path[at] == '.') {
            dot = at;
        }
    }
    *offset = (WORD) name;
    *extension = (WORD) (dot >= 0 ? dot + 1 : lstrlenA(path));
}

/*
 * The default extension at the start and at each type change: what follows the
 * first dot of the type's pattern, up to the next one's, or the caller's where
 * that has wildcards (99R:249-792). "*." has none.
 */
static void choose_default_extension(ExplorerBox *state)
{
    const char *caller_extension = state->caller->lpstrDefExt;
    int index = (int) SendDlgItemMessageA(state->box, CMB1_ID, CB_GETCURSEL, 0, 0);
    const char *at = index >= 0 && index < state->filters ? state->filter_pattern[index] : "";
    int length = 0;

    state->default_extension[0] = '\0';
    if (caller_extension == NULL) {
        return;
    }
    while (*at != '\0' && *at != '.') {
        at++;
    }

    BOOL found = *at == '.';

    while (found && *++at != '\0' && *at != ';' && length < BOX_TEXT - 1) {
        state->default_extension[length++] = *at;
    }
    state->default_extension[length] = '\0';
    if (!found || has_wildcards(state->default_extension)) {
        copy_text(state->default_extension, caller_extension, BOX_TEXT);
    }
}

/*
 * Whether an extension is one the box knows: the default one, case aside, a
 * type HKEY_CLASSES_ROOT registers, or a "*.ext" of lpstrFilter's (99R:249-792).
 */
static BOOL extension_known(const ExplorerBox *state, const char *extension)
{
    char key[BOX_TEXT];
    HKEY found;

    if (lstrcmpiA(extension, state->default_extension) == 0) {
        return TRUE;
    }
    if (lstrlenA(extension) + 2 < BOX_TEXT) {
        key[0] = '.';
        lstrcpyA(key + 1, extension);
        if (RegOpenKeyA(HKEY_CLASSES_ROOT_KEY, key, &found) == 0) {
            RegCloseKey(found);
            return TRUE;
        }
    }
    for (int index = 0; index < state->filters; index++) {
        const char *at = state->filter_pattern[index];

        while (*at != '\0') {
            char one[BOX_TEXT];
            int length = 0;

            while (*at != '\0' && *at != ';' && length < BOX_TEXT - 1) {
                one[length++] = *at++;
            }
            one[length] = '\0';
            if (*at == ';') {
                at++;
            }
            if (one[0] == '*' && one[1] == '.' && lstrcmpiA(one + 2, extension) == 0) {
                return TRUE;
            }
        }
    }

    return FALSE;
}

/*
 * The default extension goes on a name with none, a trailing dot counting as
 * none, and on one whose extension the box does not know, unless the result
 * would not fit lpstrFile (99R:249-792: "NEW." makes NEW..dat, "NEW.XYZ"
 * NEW.XYZ.dat). Its first three characters alone do (PROVISIONAL), so the blank
 * in a type written "Text files | *.txt |" stays out of the name.
 */
static void add_default_extension(const ExplorerBox *state, char *path)
{
    WORD offset;
    WORD extension;
    int length = lstrlenA(path);

    if (state->default_extension[0] == '\0') {
        return;
    }
    offsets(path, &offset, &extension);
    if (extension < length && extension_known(state, path + extension)) {
        return;
    }
    if (length + 1 + lstrlenA(state->default_extension) >= BOX_PATH ||
        (DWORD) (length + 2 + lstrlenA(state->default_extension)) > state->caller->nMaxFile) {
        return;
    }
    path[length] = '.';
    lstrcpynA(path + length + 1, state->default_extension, DEFAULT_EXTENSION_ADDED + 1);
}

/* The answer written into the caller's structure (86:177-180; 86T:294-300). */
static BOOL answer(ExplorerBox *state, const char *path)
{
    OPENFILENAMEA *caller = state->caller;
    WORD offset;
    WORD extension;
    int length = lstrlenA(path);

    offsets(path, &offset, &extension);
    caller->nFileOffset = offset;
    caller->nFileExtension = extension;
    if (caller->lpstrFileTitle != NULL && caller->nMaxFileTitle > 0) {
        lstrcpynA(caller->lpstrFileTitle, path + offset, (int) caller->nMaxFileTitle);
    }
    if (caller->lpstrFile == NULL || (DWORD) length + 1 > caller->nMaxFile) {
        if (caller->lpstrFile != NULL && caller->nMaxFile >= 2) {
            *(WORD *) caller->lpstrFile = (WORD) (length + 1);
            if (caller->nMaxFile >= 3) {
                caller->lpstrFile[2] = '\0';
            }
        }
        comdlg32_error = FNERR_BUFFERTOOSMALL;
        return FALSE;
    }
    lstrcpyA(caller->lpstrFile, path);
    /* An extension other than lpstrDefExt's, case aside, is told (86T:630; 99F:70). */
    caller->Flags &= ~OFN_EXTENSIONDIFFERENT;
    if (caller->lpstrDefExt != NULL) {
        char expected[DEFAULT_EXTENSION_ADDED + 1];

        lstrcpynA(expected, caller->lpstrDefExt, sizeof(expected));
        if (lstrcmpiA(extension != 0 ? path + extension : "", expected) != 0) {
            caller->Flags |= OFN_EXTENSIONDIFFERENT;
        }
    }
    if (IsDlgButtonChecked(state->box, CHX1_ID) == BST_CHECKED) {
        caller->Flags |= OFN_READONLY;
    } else {
        caller->Flags &= ~OFN_READONLY;
    }

    return TRUE;
}

/*
 * A prompt in MessageBoxA's box, captioned as the box is. A warning names
 * the path in small letters, a question as it was typed (86E:69, 152 against
 * 228, 314; PROVISIONAL: run 11 measured no other case).
 */
static int prompt(ExplorerBox *state, UINT string, const char *path, UINT type)
{
    char words[512];
    char named[BOX_PATH];
    char text[BOX_PATH + 512];
    char title[BOX_TEXT];

    copy_text(named, path, BOX_PATH);
    if ((type & (MB_YESNO | MB_OKCANCEL)) == 0) {
        CharLowerA(named);
    }
    words[0] = '\0';
    LoadStringA(comdlg32_instance, string, words, sizeof(words));
    wsprintfA(text, words, named);
    GetWindowTextA(state->box, title, sizeof(title));

    return MessageBoxA(state->box, text, title, type);
}

/* Whether the folder a full path's last name is in is there. */
static BOOL folder_of_exists(const char *path)
{
    char folder[BOX_PATH];
    int cut = -1;

    copy_text(folder, path, BOX_PATH);
    for (int at = 0; folder[at] != '\0'; at++) {
        if (folder[at] == '\\') {
            cut = at;
        }
    }
    if (cut < 0) {
        return FALSE;
    }
    folder[cut == 2 ? 3 : cut] = '\0';

    return is_folder(folder);
}

/* Whether a holder's sharing keeps the file from being opened (86E:437-456: LOCK.TXT). */
static BOOL held_elsewhere(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, 0, NULL);

    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        return FALSE;
    }

    return GetLastError() == ERROR_SHARING_VIOLATION;
}

/*
 * What the checks of a name the box will answer say: the path, the file and
 * its sharing, and the overwrite, each with its prompt, all before
 * CDN_FILEOK (86E). FALSE keeps the box.
 */
static BOOL name_passes(ExplorerBox *state, char *path)
{
    const OPENFILENAMEA *caller = state->caller;

    if ((caller->Flags & OFN_PATHMUSTEXIST) != 0 && !folder_of_exists(path)) {
        prompt(state, COMDLG32_STRING_NO_PATH, path, MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (!file_exists(path)) {
        /* A create prompt comes first, though OFN_CREATEPROMPT implies OFN_FILEMUSTEXIST (86E:228). */
        if ((caller->Flags & OFN_CREATEPROMPT) != 0) {
            return prompt(state, COMDLG32_STRING_CREATE, path, MB_YESNO | MB_ICONQUESTION) == IDYES;
        }
        if ((caller->Flags & OFN_FILEMUSTEXIST) != 0) {
            prompt(state, COMDLG32_STRING_NO_FILE, path, MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        return TRUE;
    }

    /*
     * Without OFN_SHAREAWARE a file another holder keeps is the hook's to
     * decide: OFN_SHAREFALLTHROUGH takes it, OFN_SHARENOWARN keeps the box,
     * anything else keeps it with the warning (86E:439-456).
     */
    if ((caller->Flags & OFN_SHAREAWARE) == 0 && held_elsewhere(path)) {
        LRESULT said = ask_hook(state, CDN_SHAREVIOLATION, path);

        if (said == OFN_SHARENOWARN) {
            return FALSE;
        }
        if (said != OFN_SHAREFALLTHROUGH) {
            prompt(state, COMDLG32_STRING_IN_USE, path, MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
    }
    if (state->save && (caller->Flags & OFN_OVERWRITEPROMPT) != 0 &&
        prompt(state, COMDLG32_STRING_REPLACE, path,
               MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) != IDYES) {
        return FALSE;
    }

    return TRUE;
}

/*
 * Whether the name the path ends in holds a character no file name takes
 * (99F:366: "A<B"; which characters is PROVISIONAL).
 */
static BOOL name_invalid(const char *path)
{
    const char *name = path;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || (*at == ':' && at == path + 1)) {
            name = at + 1;
        }
    }
    for (const char *at = name; *at != '\0'; at++) {
        BYTE letter = (BYTE) *at;

        if (letter < 0x20 || letter == '<' || letter == '>' || letter == '|' || letter == '"' ||
            letter == ':') {
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * OFN_NOVALIDATE takes an invalid name as it is: no offset, the extension's
 * at the end, no title (99F:464-466).
 */
static void answer_unchecked(ExplorerBox *state, const char *path)
{
    OPENFILENAMEA *caller = state->caller;
    int length = lstrlenA(path);

    caller->nFileOffset = 0xFFFB;
    caller->nFileExtension = (WORD) length;
    if (caller->lpstrFileTitle != NULL && caller->nMaxFileTitle > 0) {
        caller->lpstrFileTitle[0] = '\0';
    }
    if (caller->lpstrFile != NULL && (DWORD) length + 1 <= caller->nMaxFile) {
        lstrcpyA(caller->lpstrFile, path);
    }
}

/* A shortcut's file is read whole, as SHELL32 reads one; larger ones are not followed. */
#define LINK_FILE_MAX 4096

/*
 * A shortcut chosen or typed answers its target, and the current folder
 * becomes the target's (99F:129-132, 250). FALSE when @p path is no
 * shortcut this can read, left as it is.
 */
static BOOL follow_link(char *path)
{
    static BYTE bytes[LINK_FILE_MAX];
    ShellLink link;
    char folder[BOX_PATH];
    DWORD read = 0;
    int length = lstrlenA(path);
    HANDLE file;
    BOOL ok;

    if (length < 4 || lstrcmpiA(path + length - 4, ".lnk") != 0) {
        return FALSE;
    }
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    ok = ReadFile(file, bytes, sizeof(bytes), &read, NULL);
    CloseHandle(file);
    if (!ok || !link_read(bytes, read, &link) || link.target[0] == '\0') {
        return FALSE;
    }
    copy_text(path, link.target, BOX_PATH);
    copy_text(folder, link.target, BOX_PATH);
    for (int at = lstrlenA(folder); at > 0; at--) {
        if (folder[at - 1] == '\\') {
            folder[at - 1 == 2 ? at : at - 1] = '\0';
            SetCurrentDirectoryA(folder);
            break;
        }
    }

    return TRUE;
}

/*
 * A path spelled as the disk spells each of its names, as the folder a typed
 * "sub" opens is C:\W95T\Q99\SUB (99K:104-110).
 */
static void spelled(char *path)
{
    char prefix[BOX_PATH];
    char out[BOX_PATH];
    int at = 3;
    int length = lstrlenA(path);

    if (length < 3 || path[1] != ':') {
        return;
    }
    lstrcpynA(out, path, 4);
    if (out[0] >= 'a' && out[0] <= 'z') {
        out[0] = (char) (out[0] - 'a' + 'A');
    }
    while (at < length) {
        int end = at;
        WIN32_FIND_DATAA found;
        HANDLE search;

        while (end < length && path[end] != '\\') {
            end++;
        }
        lstrcpynA(prefix, path, end + 1);
        search = FindFirstFileA(prefix, &found);
        if (search != INVALID_HANDLE_VALUE) {
            FindClose(search);
            if (lstrlenA(out) + lstrlenA(found.cFileName) + 2 >= BOX_PATH) {
                return;
            }
            if (out[lstrlenA(out) - 1] != '\\') {
                lstrcatA(out, "\\");
            }
            lstrcatA(out, found.cFileName);
        } else {
            return;
        }
        at = end + 1;
    }
    copy_text(path, out, BOX_PATH);
}

/* Whether the view lists the file a path names. */
static BOOL listed(const ExplorerBox *state, const char *path)
{
    for (int index = 0; index < state->count; index++) {
        if (state->items[index].kind == ITEM_FILE &&
            lstrcmpiA(state->items[index].path, path) == 0) {
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * A Save As makes the file and removes it again, to be sure the name can be
 * made, unless OFN_NOTESTFILECREATE (99F:520-524: the folder's change
 * notification fires; 583-587: it does not). What a failure would say is
 * not measured: the name is taken all the same (PROVISIONAL).
 */
static void try_name(const char *path)
{
    HANDLE file;

    if (file_exists(path)) {
        return;
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        DeleteFileA(path);
    }
}

/*
 * The name answered: CDN_FILEOK, which may keep the box up, then
 * FILEOKSTRING, and the document in Recent unless OFN_NOVALIDATE let an
 * invalid name through (99F:464-468: no shortcut for "A<B").
 */
static void finish(ExplorerBox *state, const char *path, BOOL recent)
{
    if (state->child != 0) {
        if (ask_hook(state, CDN_FILEOK, NULL) != 0) {
            return;
        }
        /* FILEOKSTRING names a copy of the structure, not the caller's (86:172-176). */
        copy_bytes(&state->told_copy, state->caller, sizeof(state->told_copy));
        SendMessageA(state->child, state->fileok_message, 0, (LPARAM) &state->told_copy);
    }
    /* A registered type's document goes to Recent, the Save As's yet to be made too (86:347-348). */
    if (recent) {
        SHAddToRecentDocs(SHARD_PATH, path);
    }
    EndDialog(state->box, TRUE);
}

/* The names a text holds, each quoted or a word of its own; how many. */
static int quoted_names(const char *text, char (*names)[BOX_PATH], int most)
{
    int count = 0;
    const char *at = text;

    while (count < most) {
        int length = 0;
        char end = ' ';

        while (*at == ' ') {
            at++;
        }
        if (*at == '\0') {
            break;
        }
        if (*at == '"') {
            end = '"';
            at++;
        }
        while (*at != '\0' && *at != end) {
            if (length < BOX_PATH - 1) {
                names[count][length++] = *at;
            }
            at++;
        }
        if (*at == end) {
            at++;
        }
        names[count][length] = '\0';
        if (length > 0) {
            count++;
        }
    }

    return count;
}

/*
 * A multiple selection answered: the folder, then each name as it was
 * quoted, each with its NUL and one more after the last; nFileOffset the
 * first name's, no extension's offset, no title, and nothing added to
 * Recent (86T:294-300).
 */
static void answer_many(ExplorerBox *state, char (*names)[BOX_PATH], int count)
{
    OPENFILENAMEA *caller = state->caller;
    char folder[BOX_PATH];
    char path[BOX_PATH];
    DWORD needed;
    DWORD at;

    folder_path(state, folder);
    for (int index = 0; index < count; index++) {
        join(path, folder, names[index]);
        if ((caller->Flags & OFN_FILEMUSTEXIST) != 0 && !file_exists(path)) {
            prompt(state, COMDLG32_STRING_NO_FILE, path, MB_OK | MB_ICONEXCLAMATION);
            return;
        }
    }
    needed = (DWORD) lstrlenA(folder) + 2;
    for (int index = 0; index < count; index++) {
        needed += (DWORD) lstrlenA(names[index]) + 1;
    }
    caller->nFileOffset = (WORD) (lstrlenA(folder) + 1);
    caller->nFileExtension = 0;
    if (caller->lpstrFileTitle != NULL && caller->nMaxFileTitle > 0) {
        caller->lpstrFileTitle[0] = '\0';
    }
    if (caller->lpstrFile == NULL || needed > caller->nMaxFile) {
        if (caller->lpstrFile != NULL && caller->nMaxFile >= 2) {
            *(WORD *) caller->lpstrFile = (WORD) needed;
        }
        comdlg32_error = FNERR_BUFFERTOOSMALL;
        EndDialog(state->box, FALSE);
        return;
    }
    lstrcpyA(caller->lpstrFile, folder);
    at = (DWORD) lstrlenA(folder) + 1;
    for (int index = 0; index < count; index++) {
        lstrcpyA(caller->lpstrFile + at, names[index]);
        at += (DWORD) lstrlenA(names[index]) + 1;
    }
    caller->lpstrFile[at] = '\0';
    finish(state, folder, FALSE);
}

/* OK pressed: a folder opened, a pattern taken, or a file answered. */
static void ok_pressed(ExplorerBox *state)
{
    char typed[BOX_PATH];
    char path[BOX_PATH];
    OPENFILENAMEA *caller = state->caller;
    BOOL followed = FALSE;
    int index;

    /*
     * With the list focused, a folder selected there is opened whatever the
     * edit says (99K:155-160: Enter on SUB with "Long File Name" typed).
     */
    /* With Look In focused, its place is opened, refilled even if it is the one shown (99K2:78-84). */
    if (GetFocus() == GetDlgItem(state->box, CMB2_ID)) {
        index = (int) SendDlgItemMessageA(state->box, CMB2_ID, CB_GETCURSEL, 0, 0);
        if (index >= 0 && index < state->chain) {
            const LookInItem *item = &state->chain_items[index];

            move_to(state, item->place, item->path_text);
        }
        return;
    }
    if (GetFocus() == state->list) {
        index = selected_item(state);
        if (index >= 0 && index < state->count && state->items[index].kind != ITEM_FILE) {
            if (state->items[index].kind == ITEM_COMPUTER) {
                move_to(state, PLACE_COMPUTER, "");
            } else {
                move_to(state, PLACE_FOLDER, state->items[index].path);
            }
            return;
        }
    }
    current_spec(state, typed);
    if (typed[0] == '"') {
        static char names[PICKED_MAX][BOX_PATH];
        int count = quoted_names(typed, names, PICKED_MAX);

        if (count > 1 && (caller->Flags & OFN_ALLOWMULTISELECT) != 0) {
            answer_many(state, names, count);
            return;
        }
        if (count == 1) {
            copy_text(typed, names[0], BOX_PATH);
        }
    }
    if (typed[0] == '\0') {
        index = selected_item(state);
        if (index < 0 || index >= state->count) {
            return;
        }
        if (state->items[index].kind == ITEM_COMPUTER) {
            move_to(state, PLACE_COMPUTER, "");
            return;
        }
        if (state->items[index].kind != ITEM_FILE) {
            move_to(state, PLACE_FOLDER, state->items[index].path);
            return;
        }
        spec_of(&state->items[index], typed);
    }
    /* A pattern filters the view, the folder told again (99K2:141-145: "*.bmp"). */
    if (has_wildcards(typed)) {
        copy_text(state->pattern, typed, BOX_PATH);
        fill_view(state);
        tell_hook(state, CDN_FOLDERCHANGE);
        if (state->count > 0) {
            owe_selection(state);
        }
        SendDlgItemMessageA(state->box, EDT1_ID, EM_SETSEL, 0, -1);
        return;
    }
    full_path(state, typed, path);
    if (name_invalid(path)) {
        if ((caller->Flags & OFN_NOVALIDATE) == 0) {
            prompt(state, COMDLG32_STRING_BAD_NAME, path, MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        answer_unchecked(state, path);
        finish(state, path, FALSE);
        return;
    }
    /*
     * A folder typed opens, the focus back in the edit: a name stays there,
     * chosen whole (99K:105-113: "sub"); a path is taken away (SE7:47-60:
     * C:\W95T\FIX11\SIZES; PROVISIONAL which of the two decides).
     */
    if (is_folder(path)) {
        BOOL named = TRUE;

        for (const char *at = typed; *at != '\0'; at++) {
            named = named && *at != '\\' && *at != ':';
        }
        spelled(path);
        move_to(state, PLACE_FOLDER, path);
        SetFocus(GetDlgItem(state->box, EDT1_ID));
        if (named) {
            SendDlgItemMessageA(state->box, EDT1_ID, EM_SETSEL, 0, -1);
        } else {
            SetDlgItemTextA(state->box, EDT1_ID, "");
        }
        return;
    }
    /*
     * A file typed that the view does not list, its type filtered out, has the
     * folder told again before anything else; one the default extension
     * completes does not (86T:612-616: "C.DAT" under *.txt; 86:158-170: "C"
     * made C.DAT; PROVISIONAL as to why).
     */
    if (file_exists(path)) {
        if (!listed(state, path)) {
            tell_hook(state, CDN_FOLDERCHANGE);
        }
    } else {
        add_default_extension(state, path);
    }
    /* A shortcut's target gets no shortcut in Recent (99R:617). */
    if ((caller->Flags & OFN_NODEREFERENCELINKS) == 0 && follow_link(path)) {
        followed = TRUE;
    }
    if (!name_passes(state, path)) {
        return;
    }
    if (state->save && (caller->Flags & OFN_NOTESTFILECREATE) == 0) {
        try_name(path);
    }
    if (!answer(state, path)) {
        /* Even a buffer too small adds the document to Recent (86E:386-387). */
        SHAddToRecentDocs(SHARD_PATH, path);
        EndDialog(state->box, FALSE);
        return;
    }
    finish(state, path, !followed);
}

/* ---- the list's keys ----------------------------------------------------------------------- */

/* Up one level: a folder's parent, a root's My Computer, My Computer's Desktop. */
static void go_up(ExplorerBox *state)
{
    if (state->place == PLACE_FOLDER && lstrlenA(state->folder) > 3) {
        char up[BOX_PATH];
        int length;

        copy_text(up, state->folder, BOX_PATH);
        length = lstrlenA(up);
        while (length > 3 && up[length - 1] != '\\') {
            length--;
        }
        up[length > 3 ? length - 1 : 3] = '\0';
        move_to(state, PLACE_FOLDER, up);
    } else if (state->place == PLACE_FOLDER) {
        move_to(state, PLACE_COMPUTER, "");
    } else if (state->place == PLACE_COMPUTER) {
        move_to(state, PLACE_DESKTOP, "");
    }
}

static void delete_selection(ExplorerBox *state);

/*
 * The list's own keys (99K:104-200): Backspace goes up, F2 edits the
 * focused item's name, Delete sends the selection to the Recycle Bin through
 * SHELL32's box, F5 reads the folder again.
 */
static void list_key(ExplorerBox *state, WORD key)
{
    int index = (int) SendMessageA(state->list, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_FOCUSED);

    if (key == VK_BACK) {
        go_up(state);
    } else if (key == VK_F2) {
        if (index >= 0 && state->place != PLACE_COMPUTER) {
            HWND edit = (HWND) SendMessageA(state->list, LVM_EDITLABELA, (WPARAM) index, 0);

            /*
             * Here the edit is numbered 0, where a folder window's is the item's
             * number and one (99K:183 against SHOTSW7's W34; PROVISIONAL why).
             */
            if (edit != 0) {
                SetWindowLongA(edit, GWL_ID, 0);
            }
        }
    } else if (key == VK_DELETE) {
        delete_selection(state);
    } else if (key == VK_F5) {
        fill_view(state);
        owe_selection(state);
    }
}

/* The selected files and folders deleted to the Recycle Bin, as SHELL32 asks first. */
static void delete_selection(ExplorerBox *state)
{
    static char paths[BOX_PATH * 8 + 1];
    SHFILEOPSTRUCTA operation;
    int at = 0;

    if (state->place != PLACE_FOLDER) {
        return;
    }
    for (int index = -1;;) {
        index = (int) SendMessageA(state->list, LVM_GETNEXTITEM, (WPARAM) index, LVNI_SELECTED);
        if (index < 0 || index >= state->count) {
            break;
        }
        if (at + lstrlenA(state->items[index].path) + 2 > (int) sizeof(paths)) {
            break;
        }
        lstrcpyA(paths + at, state->items[index].path);
        at += lstrlenA(state->items[index].path) + 1;
    }
    if (at == 0) {
        return;
    }
    paths[at] = '\0';
    zero_bytes(&operation, sizeof(operation));
    operation.hwnd = state->box;
    operation.wFunc = FO_DELETE;
    operation.pFrom = paths;
    operation.fFlags = FOF_ALLOWUNDO;
    if (SHFileOperationA(&operation) == 0 && !operation.fAnyOperationsAborted) {
        fill_view(state);
    }
}

/* A name edited in place renames the file; FALSE keeps the old name. */
static BOOL renamed(ExplorerBox *state, const LV_DISPINFO *edited)
{
    char path[BOX_PATH];
    int index = edited->item.iItem;

    if (edited->item.pszText == NULL || index < 0 || index >= state->count ||
        state->place != PLACE_FOLDER) {
        return FALSE;
    }
    join(path, state->folder, edited->item.pszText);
    if (!MoveFileA(state->items[index].path, path)) {
        return FALSE;
    }
    fill_view(state);

    return TRUE;
}

/* ---- the context menus ---------------------------------------------------------------------- */

/* The item menu's ids, as Windows 95's DefView numbers them (SHOTSE6 E24). */
#define MENU_SELECT 30719
#define MENU_OPEN 30814
#define MENU_PRINT 30815
#define MENU_QUICK_VIEW 30813
#define MENU_OPEN_WITH 30812
#define MENU_CUT 30744
#define MENU_COPY 30745
#define MENU_SHORTCUT 30736
#define MENU_DELETE 30737
#define MENU_RENAME 30738
#define MENU_PROPERTIES 30739
/* The background menu's (unmeasured ids but New ▸ Folder's). */
#define MENU_REFRESH 30720
#define MENU_PASTE 30721
#define MENU_PASTE_SHORTCUT 30722
#define MENU_NEW_FOLDER 30723
#define MENU_BACK_PROPERTIES 30724
#define MENU_LINE_UP 30725
/* What nothing is behind yet is grayed, as our shell grays it. */
#define MENU_UNBUILT (MF_STRING | MF_GRAYED)

/*
 * A file's or a folder's menu (SHOTSE6 E24; 99K:255-275 with Shift: Open
 * With... too): Select, the default; the verbs; Send To; Cut and Copy;
 * Create Shortcut, Delete and Rename; Properties.
 */
static HMENU item_menu(const BoxItem *item, BOOL shifted)
{
    HMENU menu = CreatePopupMenu();

    AppendMenuA(menu, MF_STRING, MENU_SELECT, "Se&lect");
    SetMenuDefaultItem(menu, MENU_SELECT, FALSE);
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, item->kind == ITEM_FILE ? MF_STRING : MENU_UNBUILT, MENU_OPEN, "&Open");
    if (item->kind == ITEM_FILE) {
        AppendMenuA(menu, MENU_UNBUILT, MENU_PRINT, "&Print");
        if (shifted) {
            AppendMenuA(menu, MENU_UNBUILT, MENU_OPEN_WITH, "Op&en With...");
        }
        AppendMenuA(menu, MENU_UNBUILT, MENU_QUICK_VIEW, "&Quick View");
    }
    AppendMenuA(menu, MF_SEPARATOR, 0xFFFF, 0);
    AppendMenuA(menu, MF_POPUP | MF_GRAYED, (UINT) (DWORD) CreatePopupMenu(), "Se&nd To");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, MENU_UNBUILT, MENU_CUT, "Cu&t");
    AppendMenuA(menu, MENU_UNBUILT, MENU_COPY, "&Copy");
    AppendMenuA(menu, MF_SEPARATOR, 0xFFFF, 0);
    AppendMenuA(menu, MENU_UNBUILT, MENU_SHORTCUT, "Create &Shortcut");
    AppendMenuA(menu, MF_STRING, MENU_DELETE, "&Delete");
    AppendMenuA(menu, MF_STRING, MENU_RENAME, "Rena&me");
    AppendMenuA(menu, MF_SEPARATOR, 0xFFFF, 0);
    AppendMenuA(menu, MENU_UNBUILT, MENU_PROPERTIES, "P&roperties");

    return menu;
}

/*
 * The list's background (SHOTSE6 E25): View, Arrange Icons and Line up
 * Icons; Paste and Paste Shortcut; New, Folder there; Properties.
 */
static HMENU background_menu(const ExplorerBox *state)
{
    HMENU menu = CreatePopupMenu();
    HMENU views = CreatePopupMenu();
    HMENU arrange = CreatePopupMenu();
    HMENU fresh = CreatePopupMenu();
    BOOL details = (GetWindowLongA(state->list, GWL_STYLE) & LVS_TYPEMASK) == LVS_REPORT;

    AppendMenuA(views, MENU_UNBUILT, 0, "Lar&ge Icons");
    AppendMenuA(views, MENU_UNBUILT, 0, "S&mall Icons");
    AppendMenuA(views, MF_STRING | (details ? 0 : MF_CHECKED), COMMAND_LIST, "&List");
    AppendMenuA(views, MF_STRING | (details ? MF_CHECKED : 0), COMMAND_DETAILS, "&Details");
    AppendMenuA(menu, MF_POPUP, (UINT) (DWORD) views, "&View");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(arrange, MENU_UNBUILT, 0, "by &Name");
    AppendMenuA(menu, MF_POPUP | MF_GRAYED, (UINT) (DWORD) arrange, "Arrange &Icons");
    AppendMenuA(menu, MENU_UNBUILT, MENU_LINE_UP, "Lin&e up Icons");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, MENU_UNBUILT, MENU_PASTE, "&Paste");
    AppendMenuA(menu, MENU_UNBUILT, MENU_PASTE_SHORTCUT, "Paste &Shortcut");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(fresh, state->place == PLACE_FOLDER ? MF_STRING : MENU_UNBUILT, MENU_NEW_FOLDER,
                "&Folder");
    AppendMenuA(menu, MF_POPUP, (UINT) (DWORD) fresh, "Ne&w");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, MENU_UNBUILT, MENU_BACK_PROPERTIES, "P&roperties");

    return menu;
}

/*
 * A new folder, "New Folder" or the first of "New Folder (2)" and on that
 * is free, listed and its name opened for editing (the toolbar's button and
 * New > Folder; PROVISIONAL: appended last, as the SHOTSE6 trace saw it).
 */
static void new_folder(ExplorerBox *state)
{
    char path[BOX_PATH];
    char name[BOX_TEXT];

    if (state->place != PLACE_FOLDER) {
        return;
    }
    for (int number = 1; number < 100; number++) {
        if (number == 1) {
            lstrcpyA(name, "New Folder");
        } else {
            wsprintfA(name, "New Folder (%d)", number);
        }
        join(path, state->folder, name);
        if (GetFileAttributesA(path) == 0xFFFFFFFFUL) {
            break;
        }
    }
    if (!CreateDirectoryA(path, NULL)) {
        return;
    }
    fill_view(state);
    for (int index = 0; index < state->count; index++) {
        if (lstrcmpiA(state->items[index].path, path) == 0) {
            SetFocus(state->list);
            SendMessageA(state->list, LVM_EDITLABELA, (WPARAM) index, 0);
            break;
        }
    }
}

/*
 * A context menu: the selected item's, or the background's, at the pointer
 * or, from the keyboard, at the focused item's icon's middle (99K:257:
 * 43,176 for the item at 34,167).
 */
static void context_menu(ExplorerBox *state, BOOL keyboard)
{
    int index = selected_item(state);
    POINT at;
    HMENU menu;
    int command;

    if (keyboard) {
        RECT item = {0, 0, 0, 0};
        int focused = (int) SendMessageA(state->list, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_FOCUSED);

        item.left = LVIR_BOUNDS;
        if (focused >= 0) {
            SendMessageA(state->list, LVM_GETITEMRECT, (WPARAM) focused, (LPARAM) &item);
        }
        at.x = item.left + 8;
        at.y = item.top + 8;
        ClientToScreen(state->list, &at);
    } else {
        GetCursorPos(&at);
    }
    menu = index >= 0 && index < state->count
               ? item_menu(&state->items[index], GetKeyState(VK_SHIFT_KEY) < 0)
               : background_menu(state);
    command = (int) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, at.x,
                                   at.y, 0, state->box, NULL);
    DestroyMenu(menu);
    switch (command) {
    case MENU_SELECT:
        ok_pressed(state);
        break;
    case MENU_OPEN:
        if (index >= 0 && index < state->count) {
            ShellExecuteA(state->box, "open", state->items[index].path, NULL, state->folder,
                          SW_SHOWNORMAL);
        }
        break;
    case MENU_DELETE:
        delete_selection(state);
        break;
    case MENU_RENAME:
        list_key(state, VK_F2);
        break;
    case MENU_NEW_FOLDER:
        new_folder(state);
        break;
    case COMMAND_LIST:
    case COMMAND_DETAILS:
        SendMessageA(state->box, WM_COMMAND, (WPARAM) command, 0);
        break;
    default:
        break;
    }
}

/* ---- CDM_ --------------------------------------------------------------------------------- */

/* A text answered as Windows 95's are: the size needed with the NUL, as much as fits copied. */
static LRESULT give_text(const char *text, char *to, int size)
{
    int length = lstrlenA(text);

    if (to != NULL && size > 0) {
        lstrcpynA(to, text, size);
    }

    return length + 1;
}

/*
 * The name the edit stands for: what it shows, or the name that showing
 * stands for while it is unchanged ("A.txt" for "A", 86:106-107; "a.txt" for
 * lpstrFile's "a", 99F:662).
 */
static void current_spec(const ExplorerBox *state, char *out)
{
    out[0] = '\0';
    GetDlgItemTextA(state->box, EDT1_ID, out, BOX_PATH);
    if (out[0] != '\0' && lstrcmpiA(out, state->edit_shown) == 0) {
        copy_text(out, state->edit_spec, BOX_PATH);
    }
}

/*
 * The folder's item ID list, copied when it fits; its size either way (86:99:
 * 86 for C:\W95T\Q86). The Desktop's is the empty list, My Computer's its
 * item alone; the copy refused for a list too long is PROVISIONAL.
 */
static LRESULT give_folder_list(const ExplorerBox *state, BYTE *to, int size)
{
    char folder[BOX_PATH];
    void *list = NULL;
    int length = 0;

    if (state->place == PLACE_DESKTOP) {
        SHGetSpecialFolderLocation(0, CSIDL_DESKTOP_LIST, &list);
    } else if (state->place == PLACE_COMPUTER) {
        SHGetSpecialFolderLocation(0, CSIDL_DRIVES_LIST, &list);
    } else {
        folder_path(state, folder);
        list = ILCreateFromPath(folder);
    }
    if (list == NULL) {
        return 0;
    }
    for (const BYTE *at = (const BYTE *) list;; ) {
        int item = at[0] | (at[1] << 8);

        length += item != 0 ? item : 2;
        if (item == 0) {
            break;
        }
        at += item;
    }
    if (to != NULL && length <= size) {
        copy_bytes(to, list, (DWORD) length);
    }
    SHFree(list);

    return length;
}

static LRESULT box_message(ExplorerBox *state, UINT message, WPARAM wparam, LPARAM lparam)
{
    char text[BOX_PATH];
    char folder[BOX_PATH];

    switch (message) {
    case CDM_GETSPEC:
        current_spec(state, text);
        return give_text(text, (char *) lparam, (int) wparam);
    case CDM_GETFILEPATH:
        if (state->place == PLACE_COMPUTER) {
            return -1;
        }
        current_spec(state, text);
        folder_path(state, folder);
        if (text[0] != '\0') {
            join(folder, folder, text);
        }
        return give_text(folder, (char *) lparam, (int) wparam);
    case CDM_GETFOLDERPATH:
        if (state->place == PLACE_COMPUTER) {
            return -1;
        }
        folder_path(state, folder);
        return give_text(folder, (char *) lparam, (int) wparam);
    case CDM_GETFOLDERIDLIST:
        return give_folder_list(state, (BYTE *) lparam, (int) wparam);
    case CDM_SETCONTROLTEXT:
        SetDlgItemTextA(state->box, (int) wparam, (const char *) lparam);
        return 0;
    case CDM_HIDECONTROL:
        hide(state->box, (int) wparam);
        return 0;
    case CDM_SETDEFEXT:
        copy_text(state->default_extension, lparam != 0 ? (const char *) lparam : "", BOX_TEXT);
        return 0;
    default:
        return 0;
    }
}

/* ---- F4 ----------------------------------------------------------------------------------- */

/*
 * F4 anywhere in the box drops Look In, or puts it up again, the focus
 * taken there (99K2:61-67, 133-136: F4 in Files of type drops Look In; the
 * box's lists have the extended interface, which leaves F4 alone). A
 * message filter of the box's thread sees the key before any control.
 */
#define F4_FILTERS 8

/* Each thread's filter while a box of it is up, and how many of its boxes are. */
static struct
{
    DWORD thread;
    HHOOK hook;
    int boxes;
} f4_filters[F4_FILTERS];

static int f4_slot(DWORD thread)
{
    for (int index = 0; index < F4_FILTERS; index++) {
        if (f4_filters[index].boxes > 0 && f4_filters[index].thread == thread) {
            return index;
        }
    }

    return -1;
}

static LRESULT WINAPI f4_procedure(int code, WPARAM wparam, LPARAM lparam);

static void f4_watch(BOOL start)
{
    DWORD thread = GetCurrentThreadId();
    int slot;

    EnterCriticalSection(&boxes_lock);
    slot = f4_slot(thread);
    if (start && slot < 0) {
        for (int index = 0; index < F4_FILTERS && slot < 0; index++) {
            if (f4_filters[index].boxes == 0) {
                slot = index;
                f4_filters[index].thread = thread;
                f4_filters[index].hook = 0;
            }
        }
    }
    if (slot >= 0) {
        if (start && f4_filters[slot].boxes++ == 0) {
            f4_filters[slot].hook =
                SetWindowsHookExA(WH_MSGFILTER_CODE, f4_procedure, 0, thread);
        } else if (!start && --f4_filters[slot].boxes == 0 && f4_filters[slot].hook != 0) {
            UnhookWindowsHookEx(f4_filters[slot].hook);
            f4_filters[slot].hook = 0;
        }
    }
    LeaveCriticalSection(&boxes_lock);
}

static LRESULT WINAPI f4_procedure(int code, WPARAM wparam, LPARAM lparam)
{
    const MSG *message = (const MSG *) lparam;

    if (code == MSGF_DIALOGBOX_CODE && message != NULL && message->message == WM_KEYDOWN &&
        message->wParam == VK_F4_KEY) {
        HWND top = message->hwnd;
        ExplorerBox *state;

        while (top != 0 && (GetWindowLongA(top, GWL_STYLE) & WS_CHILD) != 0) {
            top = GetParent(top);
        }
        state = top != 0 ? box_of(top) : NULL;
        if (state != NULL) {
            HWND look_in = GetDlgItem(state->box, CMB2_ID);
            BOOL dropped = SendMessageA(look_in, CB_GETDROPPEDSTATE, 0, 0) != 0;

            if (GetFocus() != look_in) {
                SetFocus(look_in);
            }
            SendMessageA(look_in, CB_SHOWDROPDOWN, dropped ? FALSE : TRUE, 0);
            return TRUE;
        }
    }

    int slot = f4_slot(GetCurrentThreadId());

    return CallNextHookEx(slot >= 0 ? f4_filters[slot].hook : 0, code, wparam, lparam);
}

/* ---- the box's procedure ------------------------------------------------------------------ */

static void set_up(ExplorerBox *state)
{
    OPENFILENAMEA *caller = state->caller;
    HWND box = state->box;

    if (caller->lpstrTitle != NULL) {
        SetWindowTextA(box, caller->lpstrTitle);
    } else if (state->save) {
        SetWindowTextA(box, "Save As");
    }
    if (state->save) {
        SetDlgItemTextA(box, STC4, "Save &in:");
        SetDlgItemTextA(box, STC2, "Save as &type:");
        SetDlgItemTextA(box, IDOK, "&Save");
    }
    if ((caller->Flags & OFN_HIDEREADONLY) != 0) {
        hide(box, CHX1_ID);
    } else if ((caller->Flags & OFN_READONLY) != 0) {
        CheckDlgButton(box, CHX1_ID, BST_CHECKED);
    }
    if ((caller->Flags & OFN_SHOWHELP) == 0) {
        hide(box, PSH_HELP);
    }
    SendDlgItemMessageA(box, CMB2_ID, CB_SETITEMHEIGHT, (WPARAM) -1, 16);
    SendDlgItemMessageA(box, CMB2_ID, CB_SETITEMHEIGHT, 0, 16);
    /*
     * Both lists drop at the Down key instead of moving to the next item, as
     * the 3.x boxes' did (99K2:57-122: Down drops them, Up does nothing).
     */
    SendDlgItemMessageA(box, CMB2_ID, CB_SETEXTENDEDUI, TRUE, 0);
    SendDlgItemMessageA(box, CMB1_ID, CB_SETEXTENDEDUI, TRUE, 0);
    make_toolbar(state);
    make_view(state);
    fill_types(state);
    choose_default_extension(state);
    first_name(state);
}

/*
 * lpstrFile's name, for the edit at the first move. A path names the folder
 * the box opens in when lpstrInitialDir does not, and is lowered in the
 * caller's own buffer, which keeps its folder and the name as the edit shows
 * it, a registered extension cut (99F:601, 656-699: "C:\W95T\Q99\A.TXT"
 * shows "a", stands for "a.txt", and is left "c:\w95t\q99\a").
 */
static void first_name(ExplorerBox *state)
{
    OPENFILENAMEA *caller = state->caller;
    SHFILEINFOA info;
    char *name;
    int length;

    if (caller->lpstrFile == NULL || caller->lpstrFile[0] == '\0') {
        return;
    }
    name = caller->lpstrFile;
    for (char *at = caller->lpstrFile; *at != '\0'; at++) {
        if (*at == '\\' || (*at == ':' && at == caller->lpstrFile + 1)) {
            name = at + 1;
        }
    }
    /*
     * A pattern there, as Notepad's "*.txt", leaves the edit empty (SE7:402,
     * SW21's every box) and is what the list shows until another type is
     * chosen: a type whose own pattern has a blank after it, which no name
     * matches, is not looked at before (PROVISIONAL).
     */
    if (has_wildcards(caller->lpstrFile)) {
        if (has_wildcards(name)) {
            copy_text(state->pattern, name, BOX_PATH);
        }
        return;
    }
    state->first_name = TRUE;
    if (name == caller->lpstrFile) {
        copy_text(state->edit_shown, caller->lpstrFile, BOX_PATH);
        copy_text(state->edit_spec, caller->lpstrFile, BOX_PATH);
        return;
    }
    length = (int) (name - caller->lpstrFile);
    lstrcpynA(state->first_folder, caller->lpstrFile, length > 3 ? length : length + 1);
    if (length == 3) {
        state->first_folder[3] = '\0';
    }
    CharLowerA(caller->lpstrFile);
    copy_text(state->edit_spec, name, BOX_PATH);
    copy_text(state->edit_shown, name, BOX_PATH);
    if (SHGetFileInfoA(caller->lpstrFile, FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                       SHGFI_USEFILEATTRIBUTES | SHGFI_DISPLAYNAME) != 0 &&
        info.szDisplayName[0] != '\0' && lstrlenA(info.szDisplayName) <= lstrlenA(name)) {
        copy_text(state->edit_shown, info.szDisplayName, BOX_PATH);
        lstrcpyA(name, info.szDisplayName);
    }
}

/* Where the box opens: lpstrInitialDir, else lpstrFile's folder, else the current one (99F:601-699). */
static void start_place(ExplorerBox *state, char *folder)
{
    OPENFILENAMEA *caller = state->caller;

    folder[0] = '\0';
    if (caller->lpstrInitialDir != NULL && caller->lpstrInitialDir[0] != '\0') {
        char *part;

        if (GetFullPathNameA(caller->lpstrInitialDir, BOX_PATH, folder, &part) == 0 ||
            !is_folder(folder)) {
            folder[0] = '\0';
        }
        /* A folder written with a backslash at its end is shown by its name too. */
        int length = lstrlenA(folder);

        if (length > 3 && folder[length - 1] == '\\') {
            folder[length - 1] = '\0';
        }
    }
    if (folder[0] == '\0' && state->first_folder[0] != '\0' && is_folder(state->first_folder)) {
        copy_text(folder, state->first_folder, BOX_PATH);
    }
    if (folder[0] == '\0') {
        GetCurrentDirectoryA(BOX_PATH, folder);
    }
}

/* A window's rectangle in its parent's client. */
static void rect_in_parent(HWND window, RECT *out)
{
    GetWindowRect(window, out);
    MapWindowPoints(0, GetParent(window), (POINT *) out, 2);
}

/*
 * The caller's template beside the box's own controls (86T:31-32, 92-103,
 * 121-138). With a stc32 static it takes the size of the standard controls'
 * area, and the template's controls past it move as far right and down as it
 * grew. One larger than the area, in either direction, shrinks alone: what
 * was past it stays, and so does the child's size (Q113OPEN, wider, larger,
 * narrow, flat). Without one the whole template goes below the area, at the
 * template's own width. The box grows to hold the child. A stc32 away from
 * the template's corner moves the standard controls as far (CX:72-118). The
 * hook's empty child is as high as the box and 0 wide.
 */
static void lay_out_child(ExplorerBox *state, SIZE *size)
{
    RECT client;
    RECT child;
    RECT box;
    HWND spot_window;
    HWND control;
    int width;
    int height;

    GetClientRect(state->box, &client);
    if ((state->caller->Flags & (OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE)) == 0) {
        size->cx = 0;
        size->cy = client.bottom;
        return;
    }
    GetWindowRect(state->child, &child);
    width = child.right - child.left;
    height = child.bottom - child.top;
    spot_window = GetDlgItem(state->child, STC32_ID);
    if (spot_window != 0) {
        RECT spot;
        int grow_x;
        int grow_y;

        rect_in_parent(spot_window, &spot);
        grow_x = client.right - (spot.right - spot.left);
        grow_x = grow_x > 0 ? grow_x : 0;
        grow_y = client.bottom - (spot.bottom - spot.top);
        grow_y = grow_y > 0 ? grow_y : 0;
        for (control = GetWindow(state->child, GW_CHILD); control != 0;
             control = GetWindow(control, GW_HWNDNEXT)) {
            RECT at;

            if (control == spot_window) {
                continue;
            }
            rect_in_parent(control, &at);
            if (at.left >= spot.right || at.top >= spot.bottom) {
                SetWindowPos(control, 0, at.left + (at.left >= spot.right ? grow_x : 0),
                             at.top + (at.top >= spot.bottom ? grow_y : 0), 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        SetWindowPos(spot_window, 0, 0, 0, client.right, client.bottom,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        if (spot.left != 0 || spot.top != 0) {
            for (control = GetWindow(state->box, GW_CHILD); control != 0;
                 control = GetWindow(control, GW_HWNDNEXT)) {
                RECT at;

                if (control == state->child) {
                    continue;
                }
                rect_in_parent(control, &at);
                SetWindowPos(control, 0, at.left + spot.left, at.top + spot.top, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        width += grow_x;
        height += grow_y;
    } else {
        for (control = GetWindow(state->child, GW_CHILD); control != 0;
             control = GetWindow(control, GW_HWNDNEXT)) {
            RECT at;

            rect_in_parent(control, &at);
            SetWindowPos(control, 0, at.left, at.top + client.bottom, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        height += client.bottom;
    }
    GetWindowRect(state->box, &box);
    SetWindowPos(state->box, 0, 0, 0,
                 box.right - box.left + (width > client.right ? width - client.right : 0),
                 box.bottom - box.top + (height > client.bottom ? height - client.bottom : 0),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    size->cx = width;
    size->cy = height;
}

static BOOL WINAPI box_procedure(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    ExplorerBox *state = box_of(box);
    char folder[BOX_PATH];

    if (state == NULL) {
        return FALSE;
    }

    switch (message) {
    case WM_INITDIALOG:
        set_up(state);
        state->child = make_child(state);
        shrink(state);
        if (state->child != 0) {
            SIZE size;

            lay_out_child(state, &size);
            ShowWindow(state->child, SW_SHOW);
            SetWindowPos(state->child, HWND_BOTTOM_PLACE, 0, 0, size.cx, size.cy, 0);
        }
        tell_hook(state, CDN_INITDONE);
        state->ready = TRUE;
        start_place(state, folder);
        move_to(state, PLACE_FOLDER, folder);
        SetFocus(GetDlgItem(box, EDT1_ID));
        /*
         * The box shows and draws itself before its WM_INITDIALOG returns, as
         * Windows 95's does: MFC, which centres a box still hidden then, left
         * WordPad's Save As where its template put it (WP29, WP32).
         */
        ShowWindow(box, SW_SHOW);
        UpdateWindow(box);
        return FALSE;
    case WM_COMMAND: {
        int id = (int) (wparam & 0xFFFF);
        int code = (int) (wparam >> 16);

        if (id == IDOK) {
            ok_pressed(state);
        } else if (id == IDCANCEL) {
            EndDialog(box, FALSE);
        } else if (id == PSH_HELP) {
            tell_hook(state, CDN_HELP);
            SendMessageA(state->caller->hwndOwner, state->help_message, (WPARAM) box,
                         (LPARAM) state->caller);
        } else if (id == COMMAND_UP) {
            go_up(state);
        } else if (id == COMMAND_NEW_FOLDER) {
            new_folder(state);
        } else if (id == COMMAND_LIST || id == COMMAND_DETAILS) {
            set_box_view(state, id == COMMAND_DETAILS);
        } else if (id == COMMAND_DROP_LOOK_IN) {
            SendDlgItemMessageA(box, CMB2_ID, CB_SHOWDROPDOWN, TRUE, 0);
        } else if (id == CMB2_ID && code == CBN_CLOSEUP) {
            int chosen = (int) SendDlgItemMessageA(box, CMB2_ID, CB_GETCURSEL, 0, 0);

            if (chosen == state->chain - 1) {
                /* The place shown chosen again is only told again (86B:94-104). */
                tell_hook(state, CDN_FOLDERCHANGE);
            } else if (chosen >= 0 && chosen < state->chain) {
                const LookInItem *item = &state->chain_items[chosen];

                move_to(state, item->place, item->path_text);
            }
        } else if (id == CMB1_ID && (code == CBN_CLOSEUP || code == CBN_SELENDOK)) {
            int chosen = (int) SendDlgItemMessageA(box, CMB1_ID, CB_GETCURSEL, 0, 0);

            /*
             * The type list put up on the type shown changes nothing (99K2:116-128); a
             * key that moves the closed list's choice ends it chosen with CBN_SELENDOK,
             * and no CBN_CLOSEUP comes (PROVISIONAL: run 9 measured only that
             * CBN_SELCHANGE alone changes nothing).
             */
            if (chosen >= 0 && chosen < state->filters && chosen != state->type_shown) {
                state->type_shown = chosen;
                state->caller->nFilterIndex = (DWORD) (state->custom_first ? chosen : chosen + 1);
                copy_text(state->pattern, state->filter_pattern[chosen], BOX_PATH);
                choose_default_extension(state);
                tell_hook(state, CDN_TYPECHANGE);
                SendMessageA(state->child, state->lbselch_message, CMB1_ID, chosen);
                fill_view(state);
                owe_selection(state);
            }
        }
        return TRUE;
    }
    case WM_NOTIFY: {
        const NMHDR *told = (const NMHDR *) lparam;

        /* A name edited in place tells the hook of the selection again (99K:181-183). */
        if (told->code == LVN_BEGINLABELEDITA) {
            owe_selection(state);
            SetWindowLongA(box, DWL_MSGRESULT, FALSE);
            return TRUE;
        }
        if (told->code == NM_RCLICK_CODE) {
            context_menu(state, FALSE);
            return TRUE;
        }
        if (told->code == LVN_KEYDOWN) {
            list_key(state, ((const LV_KEYDOWN *) lparam)->wVKey);
            return TRUE;
        }
        /* A column's header sorts the items by it, the same view filled again (SE7:59-87). */
        if (told->code == LVN_COLUMNCLICK) {
            state->sort_column = ((const NM_LISTVIEW *) lparam)->iSubItem;
            fill_view(state);
            return TRUE;
        }
        if (told->code == LVN_ENDLABELEDITA) {
            SetWindowLongA(box, DWL_MSGRESULT,
                           renamed(state, (const LV_DISPINFO *) lparam) ? TRUE : FALSE);
            return TRUE;
        }
        if (told->code == NM_DBLCLK_CODE || told->code == NM_RETURN_CODE) {
            int index = selected_item(state);

            if (index >= 0 && index < state->count) {
                if (state->items[index].kind == ITEM_FILE) {
                    ok_pressed(state);
                } else if (state->items[index].kind == ITEM_COMPUTER) {
                    move_to(state, PLACE_COMPUTER, "");
                } else {
                    move_to(state, PLACE_FOLDER, state->items[index].path);
                }
            }
        }
        return TRUE;
    }
    case WM_BOX_SELECTED:
        state->selection_owed = FALSE;
        selection_changed(state);
        return TRUE;
    case WM_DRAWITEM:
        if (wparam == CMB2_ID) {
            draw_look_in(state, (const DRAWITEMSTRUCT *) lparam);
            return TRUE;
        }
        return FALSE;
    case WM_MEASUREITEM:
        if (wparam == CMB2_ID) {
            ((MEASUREITEMSTRUCT *) lparam)->itemHeight = 16;
            return TRUE;
        }
        return FALSE;
    default:
        if (message >= CDM_FIRST && message <= CDM_SETDEFEXT) {
            SetWindowLongA(box, DWL_MSGRESULT, (LONG) box_message(state, message, wparam, lparam));
            return TRUE;
        }
        return FALSE;
    }
}

/* ---- the call ----------------------------------------------------------------------------- */

BOOL explorer_box_run(OPENFILENAMEA *ofn, BOOL save)
{
    ExplorerBox *state;
    HANDLE found;
    HANDLE loaded;
    const void *dialog;
    int result;

    if (ofn == NULL || ofn->lStructSize != sizeof(OPENFILENAMEA)) {
        comdlg32_error = CDERR_STRUCTSIZE;
        return FALSE;
    }
    /* The flags a flag implies are the caller's before anything can fail (86E:562: role 0xF). */
    if ((ofn->Flags & OFN_CREATEPROMPT) != 0) {
        ofn->Flags |= OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    }
    if ((ofn->Flags & OFN_FILEMUSTEXIST) != 0) {
        ofn->Flags |= OFN_PATHMUSTEXIST;
    }
    if ((ofn->Flags & OFN_ENABLETEMPLATEHANDLE) != 0 && ofn->hInstance == 0) {
        comdlg32_error = CDERR_LOADRESFAILURE;
        SetLastError(126);
        return FALSE;
    }

    register_view();
    found = FindResourceA(comdlg32_instance, MAKEINTRESOURCEA(NEWFILEOPENORD), RT_DIALOG);
    loaded = found != 0 ? LoadResource(comdlg32_instance, found) : 0;
    dialog = loaded != 0 ? LockResource(loaded) : NULL;
    state = (ExplorerBox *) HeapAlloc(GetProcessHeap(), 0, sizeof(ExplorerBox));
    if (dialog == NULL || state == NULL) {
        if (state != NULL) {
            HeapFree(GetProcessHeap(), 0, state);
        }
        comdlg32_error = CDERR_DIALOGFAILURE;
        return FALSE;
    }
    zero_bytes(state, sizeof(*state));
    state->caller = ofn;
    state->save = save;
    state->hook = (ofn->Flags & OFN_ENABLEHOOK) != 0 ? ofn->lpfnHook : NULL;
    state->fileok_message = RegisterWindowMessageA("commdlg_FileNameOK");
    state->share_message = RegisterWindowMessageA("commdlg_ShareViolation");
    state->help_message = RegisterWindowMessageA("commdlg_help");
    state->lbselch_message = RegisterWindowMessageA("commdlg_LBSelChangedNotify");
    GetCurrentDirectoryA(BOX_PATH, state->start);

    comdlg32_error = 0;
    EnterCriticalSection(&boxes_lock);
    making = state;
    LeaveCriticalSection(&boxes_lock);
    f4_watch(TRUE);
    result = DialogBoxIndirectParamA(comdlg32_instance, dialog, ofn->hwndOwner, box_procedure,
                                     (LPARAM) ofn);
    f4_watch(FALSE);
    EnterCriticalSection(&boxes_lock);
    if (making == state) {
        making = NULL;
    }
    LeaveCriticalSection(&boxes_lock);
    forget(state);

    if ((ofn->Flags & OFN_NOCHANGEDIR) != 0) {
        SetCurrentDirectoryA(state->start);
    }
    forget_items(state);
    if (state->items != NULL) {
        HeapFree(GetProcessHeap(), 0, state->items);
    }
    HeapFree(GetProcessHeap(), 0, state);

    /*
     * The answer is the number the box was ended with, whoever ended it: a
     * viewer's hook ends it with 1 and no file chosen, for a button of its own
     * that plays a slideshow. A number that is no BOOL is a failed box
     * (PROVISIONAL).
     */
    if (result != FALSE && result != TRUE) {
        comdlg32_error = CDERR_DIALOGFAILURE;
        result = FALSE;
    }
    SetLastError(0);

    return result;
}
