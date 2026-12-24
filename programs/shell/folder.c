/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * A folder window as Explorer's (ADR-227; specs/win95-explorer-measured.md,
 * "Folder windows"): CabinetWClass 0x16CF0000 / 0x100, its caption the
 * folder's display name with its small icon; SHELLDLL_DefView over the
 * client above the status bar, and in it the SysListView32 0x52200240 with a
 * client edge, the folder's items filling rows of large icons (SV4:29-58);
 * the status bar 40961 along the bottom. It first opens at CW_USEDEFAULT's
 * place, 75c + 40 by 75r + 69 for the n items it shows, within 210..424 by
 * 201..340 (R11:2109-2121). Folders come first, then files, each by name;
 * hidden files are left out and counted (SV:41-57). A folder's item, or a
 * drive's, opens its own window; anything else opens as ShellExecuteA opens
 * it. Backspace opens the parent's window, or brings it up (SW20:8-13). My
 * Computer shows the drives.
 *
 * Its four views are the list's (Large Icons, Small Icons, List, Details:
 * 28713-28716). Details shows a file folder's Name 120, Size 60 at the right,
 * Type 120 and Modified 120; My Computer's Name 120, Type 150, Total Size and
 * Free Space 90 at the right (SW4:134-138; SW6:64-67). A header's click sorts
 * by its column, ascending, folders first; the same column again turns the
 * whole order round; Arrange Icons sorts by name, type and size ascending and
 * by date newest first, then lays the items out in grid order; Line up snaps
 * them to the grid; Auto Arrange keeps them so (R11 C1 §3, §9).
 *
 * A file folder's items are renamed in place, refused with Windows 95's
 * boxes; New makes a folder or a text document and opens its rename; Delete
 * moves the selection into the Recycle Bin, Shift+Del deletes it for good,
 * SHFileOperationA asking first with the window owning its boxes; Select
 * All asks first when the folder has hidden files (SB3:9-32).
 *
 * It follows its folder's names by itself, merging them about 2 seconds
 * after a change; sizes, times and attributes only when SHChangeNotify
 * tells of them, at the same pace; F5 reads the folder again at once; and a
 * window whose folder goes closes itself (98N1-98N4).
 *
 * The Recycle Bin's window lists what the kernel's SHELL32 keeps there
 * (ADR-229), in Details by name: Name, Original Location, Date Deleted, Type
 * and Size in whole KB of the file itself (R11 C2 §8, §12). Restore puts an
 * item back, Delete removes it for good and Empty Recycle Bin all of them,
 * each asking as Windows 95 asks; it follows C:\RECYCLED as a folder window
 * its folder.
 *
 * Closed, it keeps its place, view, sort and status bar in its stream, and
 * a file folder's column widths in DirectoryCols (streams.c); it opens
 * again so. A folder with nothing kept opens in large icons with its status
 * bar (R11 C1 §15).
 */

#include "shell.h"

#include "fileops.h"
#include "folder.h"
#include "folder_text.h"
#include "views.h"

#define CABINET_STYLE 0x06CF0000UL
#define CABINET_EX_STYLE 0x00000100UL
#define VIEW_STYLE 0x56010000UL
/* A file folder's list; My Computer's and the bin's take no names typed in place (SW6, SB5). */
#define LIST_STYLE 0x52200240UL
#define LIST_EX_STYLE 0x00000200UL
#define LIST_ID 1
#define STATUS_ID 40961
#define TOOLBAR_ID 40960
/* The address box in the toolbar's first separator, 192 wide, 4 down (SW:23-34; SW5:9). */
#define ADDRESS_ID 40962
#define ADDRESS_WIDTH 192
/* 4 below the toolbar's top: 2 in its client, below its divider. */
#define ADDRESS_TOP 2
#define ADDRESS_DROPPED 240
#define ADDRESS_INDENT 10
/* The address box's tip (SHOTSW14 b00). */
#define ADDRESS_TIP "Go to a different folder"
#define SEPARATOR_WIDTH 8
/*
 * Explorer makes a folder window at CW_USEDEFAULT's 480 wide, the toolbar as
 * wide as that client, and only then sizes the window for its folder; a
 * hidden toolbar keeps that width (SV4:35), a shown one spans the client.
 */
#define TOOLBAR_FIRST_WIDTH 472
#define PLACES_MAX 24
#define CB_SHOWDROPDOWN 0x014FU
#define CB_GETDROPPEDSTATE 0x0157U
#define CBN_SELENDOK 9
#define CBS_OWNERDRAWFIXED 0x0010UL
#define VK_F4 0x73
#define COLOR_WINDOW 5
#define COLOR_WINDOWTEXT 8
#define COLOR_HIGHLIGHT 13
#define COLOR_HIGHLIGHTTEXT 14
#define TRANSPARENT 1
#define DT_LEFT 0x0000U
#define DT_VCENTER 0x0004U
#define DT_SINGLELINE 0x0020U
#define DT_NOPREFIX 0x0800U
#define TPM_RIGHTBUTTON 0x0002U
/* The status bar's first part ends at 144, the second runs to the grip (SW6:shotsbi). */
#define STATUS_FIRST_PART 144

/* The Recycle Bin's private calls (ADR-229), and what they take and give. */
#define SHELL_BIN_LIST 0xF019UL
#define SHELL_BIN_RESTORE 0xF01AUL
#define SHELL_BIN_DELETE 0xF01BUL
#define SHELL_BIN_EMPTY 0xF01CUL
#define BIN_ITEMS_MAX 64
#define BIN_FOLDER "C:\\RECYCLED"
#define COMMAND_EMPTY_BIN 29298
/* Restore's id was not measured (PROVISIONAL). */
#define COMMAND_RESTORE 29299
#define COMMAND_BY_ORIGIN 29239
#define COMMAND_BY_DELETED 29240

typedef struct
{
    char path[MAX_PATH];
    DWORD drive;
    DWORD index;
    DWORD time_low;
    DWORD time_high;
    DWORD size;
} BinItem;

typedef struct
{
    DWORD drive;
    DWORD index;
} BinPick;

typedef struct
{
    HWND owner;
    DWORD count;
    BinPick picks[BIN_ITEMS_MAX];
} BinRequest;

/* The commands Explorer's menus and toolbar give (SW11, SW12; R11 C1 §11-12). */
#define COMMAND_LARGE_ICONS 28713
#define COMMAND_SMALL_ICONS 28714
#define COMMAND_LIST 28715
#define COMMAND_DETAILS 28716
#define COMMAND_AUTO_ARRANGE 28721
#define COMMAND_LINE_UP 28722
#define COMMAND_CREATE_SHORTCUT 28688
#define COMMAND_DELETE 28689
#define COMMAND_RENAME 28690
#define COMMAND_PROPERTIES 28691
#define COMMAND_CUT 28696
#define COMMAND_COPY 28697
#define COMMAND_PASTE 28698
#define COMMAND_UNDO 28699
#define COMMAND_PASTE_SHORTCUT 28700
#define COMMAND_SELECT_ALL 28705
#define COMMAND_INVERT 28706
#define COMMAND_HELP_TOPICS 28737
#define COMMAND_CLOSE 40993
#define COMMAND_TOOLBAR 41058
#define COMMAND_STATUS_BAR 41059
#define COMMAND_OPTIONS 41060
#define COMMAND_REFRESH 41061
#define COMMAND_ABOUT 41218
/* New's rows in a folder window (unmeasured: the desktop's). */
#define COMMAND_NEW_FOLDER 30793
#define COMMAND_NEW_TEXT 30794
/* New > Shortcut, grayed as the desktop's: no trace gives Explorer's id (PROVISIONAL). */
#define COMMAND_NEW_SHORTCUT 30795
/* The rows an item's context menu adds to its verbs (SW11:9-23; SW18:9-22, 243-251). */
#define CONTEXT_CREATE_SHORTCUT 30736
#define CONTEXT_DELETE 30737
#define CONTEXT_RENAME 30738
#define CONTEXT_PROPERTIES 30739
#define CONTEXT_CUT 30744
#define CONTEXT_COPY 30745
#define CONTEXT_FORMAT 30755
/* The toolbar's own commands (SW5:9-29). */
#define COMMAND_UP 40994
#define COMMAND_MAP_DRIVE 28726
#define COMMAND_DISCONNECT 28727
/* Separators' ids, as Explorer's menus give them (SW11, SW12). */
#define SEPARATOR_ZERO 0U
#define SEPARATOR_FFFF 0xFFFFU
#define SEPARATOR_VIEW 32897U
/* Grayed as Explorer grays a row with nothing behind it: MF_GRAYED alone (st=0x1, SW12). */
#define ROW_UNBUILT (MF_STRING | MF_GRAYED)
/* Edit's Paste rows, grayed and disabled too, as Explorer's bar has them (SW11, SW12 menui). */
#define ROW_UNBUILT_DISABLED (MF_STRING | MF_GRAYED | MF_DISABLED)
/* Arrange Icons by a column: by Name 29232, Size 29233, Type 29234 (SW12 binarr), Date 29235. */
/* The strings helps.txt gives the menus and verbs that have no command of their own. */
#define HELP_FILE 1
#define HELP_NEW 5
#define HELP_ARRANGE 6
#define HELP_QUICK_VIEW 7
#define HELP_OPEN_WITH 8

#define COMMAND_ARRANGE_FIRST 29232
#define COMMAND_ARRANGE_LAST 29240

/* The columns, in Details' order. */
enum
{
    COLUMN_NAME,
    COLUMN_SIZE,
    COLUMN_TYPE,
    COLUMN_MODIFIED
};

#define WINDOW_FOLDER_STATE 0
/* The refused name's edit opened again once its box has gone. */
#define WM_EDIT_AGAIN (WM_USER + 1)
/* The folder's names changed on the disk. */
#define WM_FOLDER_DISK (WM_USER + 2)
/* SHChangeNotify's change, a FolderChange in the heap the window frees. */
#define WM_FOLDER_TOLD (WM_USER + 3)
/* Brought up by its own thread, once whoever asked has gone on. */
#define WM_FOLDER_RAISE (WM_USER + 4)
/* A merge 2 s after the first change (98N1:10-15), and a look each second at the folder itself. */
#define MERGE_TIMER 1
#define MERGE_MS 2000
#define GONE_TIMER 2
#define GONE_MS 1000
/* Windows 95's Explorer brought a window up 12-65 ms after ShellExecuteA had returned (SV4). */
#define RAISE_TIMER 3
#define RAISE_MS 20
#define REREAD_MAX 16
#define SHCNE_UPDATEDIR 0x00001000UL
#define SHCNE_UPDATEITEM 0x00002000UL
#define SHCNE_ATTRIBUTES 0x00000800UL
#define SHCNE_FREESPACE 0x00040000UL
#define WM_USER 0x0400U
#define WM_SETICON 0x0080U
#define ICON_SMALL 0
#define ICON_BIG 1
#define VK_BACK 0x08

typedef enum
{
    FolderFiles,
    FolderDrives,
    FolderBin,
    FolderControls
} folder_kind_t;

/* One item of a folder: its entry, as SHELL32 names and pictures it. */
typedef struct
{
    char name[MAX_PATH];
    char shown[MAX_PATH];
    BOOL folder;
    DWORD attributes;
    DWORD size_low;
    DWORD size_high;
    FILETIME written;
    /* Its picture at the size the view shows, once it is in the list (icons.c). */
    HICON icon;
    char type[80];
    /* Found again by the last merge. */
    BOOL seen;
    /* A bin item's: the folder it came from, and its drive and number in the bin. */
    char origin[MAX_PATH];
    DWORD bin_drive;
    DWORD bin_index;
    /* Whether its type is registered: an unregistered one opens with Open With... (SW11). */
    BOOL registered;
    /* A drive's room, in all and free (GetDiskFreeSpaceExA, SW6:69-72). */
    DWORD total_low;
    DWORD total_high;
    DWORD free_low;
    DWORD free_high;
    /* An applet's own icons, a large and a small, the window's to destroy. */
    HICON applet_icons[2];
} FolderItem;

/* One of the address box's places: the folder's chain from the desktop, then the bin. */
typedef struct
{
    char shown[MAX_PATH];
    char path[MAX_PATH];
    int depth;
    HICON icon;
} FolderPlace;

typedef struct
{
    HWND window;
    HWND view;
    HWND list;
    HWND status;
    HWND toolbar;
    HWND address;
    FolderPlace places[PLACES_MAX];
    int place_count;
    int place_current;
    folder_kind_t kind;
    char key[MAX_PATH];
    char path[MAX_PATH];
    char shown[MAX_PATH];
    HICON small_icon;
    HICON big_icon;
    FolderItem **items;
    int count;
    int capacity;
    int hidden;
    DWORD total_low;
    DWORD total_high;
    /* The bar's File and View menus, filled as they open. */
    HMENU file_menu;
    HMENU view_menu;
    /* The column the last header click or Arrange sorted by, and whether turned round. */
    int sort_column;
    BOOL sort_reversed;
    /* Opened from its stream: its bars are made before its view (SHOTSV6 V22). */
    BOOL streamed;
    BOOL sort_newest;
    /* The folder's names watched (FindFirstChangeNotificationA), and a merge to come. */
    HANDLE change;
    BOOL merge_due;
    /* The items SHChangeNotify said changed, read again at the merge. */
    char reread[REREAD_MAX][MAX_PATH];
    int reread_count;
    /* A refused name, for the edit opened again after its box (SW7:73, 137). */
    char typed_again[MAX_PATH];
    int typed_item;
    /* As it opens: its list's view (LVS_'s) and its bars, kept or new. */
    DWORD list_view;
    DWORD bars;
    /* The menu row's help the status bar shows. */
    char help[128];
} Folder;

static void lay_out(Folder *folder);
static void open_item(Folder *folder, int index);
static BOOL item_path(const Folder *folder, const FolderItem *item, char *out);
static const char *extension_of(const char *name);

static Folder *folder_of(HWND window)
{
    Folder *folder = (Folder *) GetWindowLongA(window, WINDOW_FOLDER_STATE);

    return folder != 0 && folder->window == window ? folder : 0;
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void add_size(Folder *folder, DWORD low, DWORD high)
{
    DWORD sum = folder->total_low + low;

    folder->total_high += high + (sum < low ? 1 : 0);
    folder->total_low = sum;
}

static BOOL hold(Folder *folder, FolderItem *item)
{
    if (folder->count == folder->capacity) {
        int capacity = folder->capacity == 0 ? 32 : folder->capacity * 2;
        FolderItem **grown =
            folder->items == 0
                ? HeapAlloc(GetProcessHeap(), 0, (DWORD) capacity * sizeof(FolderItem *))
                : HeapReAlloc(GetProcessHeap(), 0, folder->items,
                              (DWORD) capacity * sizeof(FolderItem *));

        if (grown == 0) {
            return FALSE;
        }
        folder->items = grown;
        folder->capacity = capacity;
    }
    folder->items[folder->count++] = item;

    return TRUE;
}

static void free_item(FolderItem *item)
{
    shell_icon_release(item->icon);
    for (int index = 0; index < 2; index++) {
        if (item->applet_icons[index] != 0) {
            DestroyIcon(item->applet_icons[index]);
        }
    }
    HeapFree(GetProcessHeap(), 0, item);
}

/*
 * SHELL32 names an unregistered extension's type "Q85 ", the extension and a
 * space, and Details shows it "Q85 File"; a file with no extension is "File"
 * (85:579; SW4:142-170; SW9:19-23).
 */
static void type_shown(char type[80])
{
    int length = text_length(type);

    if ((length == 0 || type[length - 1] == ' ') && length + 5 <= 80) {
        lstrcpynA(type + length, "File", 80 - length);
    }
}

/* The type SHELL32 names a file's, which ends in a blank for one that is not registered. */
static void take_type(FolderItem *item, const char *type)
{
    lstrcpynA(item->type, type, sizeof(item->type));
    item->registered =
        item->folder || (type[0] != '\0' && type[text_length(type) - 1] != ' ');
    type_shown(item->type);
}

/* One entry made an item, named as SHELL32 names it. */
static FolderItem *item_of(const char *full, const WIN32_FIND_DATAA *found)
{
    FolderItem *item = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FolderItem));
    SHFILEINFOA info;

    if (item == 0) {
        return 0;
    }
    lstrcpynA(item->name, found->cFileName, MAX_PATH);
    item->folder = (found->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    item->attributes = found->dwFileAttributes;
    item->size_low = found->nFileSizeLow;
    item->size_high = found->nFileSizeHigh;
    item->written = found->ftLastWriteTime;
    info.hIcon = 0;
    info.szDisplayName[0] = '\0';
    info.szTypeName[0] = '\0';
    SHGetFileInfoA(full, 0, &info, sizeof(info), SHGFI_DISPLAYNAME | SHGFI_TYPENAME);
    lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : found->cFileName,
              MAX_PATH);
    take_type(item, info.szTypeName);

    return item;
}

/*
 * The drives, as My Computer lists them: " (C:)" and its kin (SW:43), a
 * CD-ROM drive a "CD-ROM Disc" (PROVISIONAL: run 11's machine showed none).
 */
static void fill_drives(Folder *folder)
{
    DWORD drives = GetLogicalDrives();

    for (int letter = 0; letter < 26; letter++) {
        char root[4] = {(char) ('A' + letter), ':', '\\', '\0'};
        FolderItem *item;
        SHFILEINFOA info;

        if ((drives & (1UL << letter)) == 0 ||
            (item = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FolderItem))) == 0) {
            continue;
        }
        lstrcpynA(item->name, root, MAX_PATH);
        info.szDisplayName[0] = '\0';
        SHGetFileInfoA(root, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
        lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : root,
                  MAX_PATH);
        item->folder = TRUE;
        item->attributes = FILE_ATTRIBUTE_DIRECTORY;
        lstrcpynA(item->type, GetDriveTypeA(root) == DRIVE_CDROM ? "CD-ROM Disc" : "Local Disk",
                  sizeof(item->type));
        item->registered = TRUE;
        {
            ULARGE_INTEGER available;
            ULARGE_INTEGER total;
            ULARGE_INTEGER left;

            if (GetDiskFreeSpaceExA(root, &available, &total, &left)) {
                item->total_low = total.LowPart;
                item->total_high = total.HighPart;
                item->free_low = left.LowPart;
                item->free_high = left.HighPart;
            }
        }
        if (!hold(folder, item)) {
            HeapFree(GetProcessHeap(), 0, item);
        }
    }
}

/* A file folder's entries; hidden ones counted, and their bytes in the total (SW6:75-77). */
static void fill_files(Folder *folder)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;

    if (!fileops_join(pattern, folder->path, "*.*")) {
        return;
    }
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        char full[MAX_PATH];
        FolderItem *item;

        if ((found.cFileName[0] == '.' &&
             (found.cFileName[1] == '\0' ||
              (found.cFileName[1] == '.' && found.cFileName[2] == '\0'))) ||
            !fileops_join(full, folder->path, found.cFileName)) {
            continue;
        }
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            add_size(folder, found.nFileSizeLow, found.nFileSizeHigh);
        }
        if (folder_text_hidden(found.cFileName, found.dwFileAttributes)) {
            folder->hidden++;
            continue;
        }
        item = item_of(full, &found);
        if (item != 0 && !hold(folder, item)) {
            HeapFree(GetProcessHeap(), 0, item);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

/* Folders first, then files, each by the name shown (SV:41-57). */
static BOOL before(const FolderItem *a, const FolderItem *b)
{
    if (a->folder != b->folder) {
        return a->folder;
    }

    return lstrcmpiA(a->shown, b->shown) < 0;
}

static void sort_items(Folder *folder)
{
    for (int at = 1; at < folder->count; at++) {
        FolderItem *moving = folder->items[at];
        int to = at;

        while (to > 0 && before(moving, folder->items[to - 1])) {
            folder->items[to] = folder->items[to - 1];
            to--;
        }
        folder->items[to] = moving;
    }
}

static DWORD private_call(DWORD id, DWORD first, DWORD second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

/*
 * The bin's items (SHOTSB5:item|f=bin): named as SHELL32 names a file of that
 * name, typed as its type, pictured as its copy in the bin, sized as it is.
 */
static void fill_bin(Folder *folder)
{
    BinItem *listed = HeapAlloc(GetProcessHeap(), 0, BIN_ITEMS_MAX * sizeof(BinItem));
    DWORD count = listed != 0 ? private_call(SHELL_BIN_LIST, (DWORD) listed,
                                             BIN_ITEMS_MAX * sizeof(BinItem))
                              : 0;

    for (DWORD index = 0; index < count && index < BIN_ITEMS_MAX; index++) {
        const BinItem *kept = &listed[index];
        FolderItem *item = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FolderItem));
        const char *name = kept->path;
        SHFILEINFOA info;
        int length;

        if (item == 0) {
            continue;
        }
        for (const char *at = kept->path; *at != '\0'; at++) {
            if (*at == '\\') {
                name = at + 1;
            }
        }
        lstrcpynA(item->name, name, MAX_PATH);
        lstrcpynA(item->origin, kept->path, MAX_PATH);
        length = (int) (name - kept->path);
        item->origin[length > 3 ? length - 1 : length] = '\0';
        info.szDisplayName[0] = '\0';
        info.szTypeName[0] = '\0';
        SHGetFileInfoA(kept->path, FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                       SHGFI_USEFILEATTRIBUTES | SHGFI_DISPLAYNAME | SHGFI_TYPENAME);
        lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : name,
                  MAX_PATH);
        take_type(item, info.szTypeName);
        item->folder = FALSE;
        item->attributes = FILE_ATTRIBUTE_NORMAL;
        item->size_low = kept->size;
        item->size_high = 0;
        item->written.dwLowDateTime = kept->time_low;
        item->written.dwHighDateTime = kept->time_high;
        item->bin_drive = kept->drive;
        item->bin_index = kept->index;
        add_size(folder, kept->size, 0);
        if (!hold(folder, item)) {
            HeapFree(GetProcessHeap(), 0, item);
        }
    }
    if (listed != 0) {
        HeapFree(GetProcessHeap(), 0, listed);
    }
}

/* What a Control Panel applet answers (CPL_INQUIRE). */
typedef struct
{
    int idIcon;
    int idName;
    int idInfo;
    LONG lData;
} CPLINFO;

typedef LONG(WINAPI *CplProcedure)(HWND hwndCPl, UINT uMsg, LPARAM lParam1, LPARAM lParam2);

#define CPL_INIT 1U
#define CPL_GETCOUNT 2U
#define CPL_INQUIRE 3U
#define CPL_EXIT 7U
/* As many applets as "@n" can name. */
#define APPLETS_MAX 10

/*
 * One applet file's applets (ADR-409): loaded and asked as CONTROL.EXE asks
 * it, each applet's name, comment and icons kept, the file let go of again;
 * "DESK.CPL,@0" is the line CONTROL.EXE opens it with.
 */
static void add_applets(Folder *folder, const char *directory, const char *file)
{
    char path[MAX_PATH];
    HINSTANCE module;
    CplProcedure procedure;

    if (!fileops_join(path, directory, file) || (module = LoadLibraryA(path)) == 0) {
        return;
    }
    procedure = (CplProcedure) GetProcAddress(module, "CPlApplet");
    if (procedure != 0 && procedure(0, CPL_INIT, 0, 0) != 0) {
        LONG count = procedure(0, CPL_GETCOUNT, 0, 0);

        for (LONG index = 0; index < count && index < APPLETS_MAX; index++) {
            FolderItem *item = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FolderItem));
            CPLINFO info = {0, 0, 0, 0};

            if (item == 0) {
                break;
            }
            procedure(0, CPL_INQUIRE, index, (LPARAM) &info);
            wsprintfA(item->name, "%s,@%ld", file, index);
            if (LoadStringA(module, (UINT) info.idName, item->shown, MAX_PATH) == 0) {
                lstrcpynA(item->shown, file, MAX_PATH);
            }
            LoadStringA(module, (UINT) info.idInfo, item->type, sizeof(item->type));
            item->applet_icons[0] = (HICON) LoadImageA(module, MAKEINTRESOURCEA(info.idIcon),
                                                       IMAGE_ICON, 32, 32, 0);
            item->applet_icons[1] = (HICON) LoadImageA(module, MAKEINTRESOURCEA(info.idIcon),
                                                       IMAGE_ICON, 16, 16, 0);
            item->registered = TRUE;
            if (!hold(folder, item)) {
                free_item(item);
            }
        }
        procedure(0, CPL_EXIT, 0, 0);
    }
    FreeLibrary(module);
}

/* The Control Panel: the applets of each .CPL file in the system folder (DP20). */
static void fill_controls(Folder *folder)
{
    char directory[MAX_PATH];
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    UINT length = GetSystemDirectoryA(directory, MAX_PATH);

    if (length == 0 || length >= MAX_PATH || !fileops_join(pattern, directory, "*.CPL") ||
        (search = FindFirstFileA(pattern, &found)) == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            add_applets(folder, directory, found.cFileName);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

static void fill(Folder *folder)
{
    folder->count = 0;
    folder->hidden = 0;
    folder->total_low = 0;
    folder->total_high = 0;
    if (folder->kind == FolderDrives) {
        fill_drives(folder);
    } else if (folder->kind == FolderFiles) {
        fill_files(folder);
    } else if (folder->kind == FolderControls) {
        fill_controls(folder);
    } else {
        fill_bin(folder);
    }
    if (folder->kind != FolderDrives) {
        sort_items(folder);
    }
}

static void free_items(FolderItem **items, int count)
{
    for (int index = 0; index < count; index++) {
        free_item(items[index]);
    }
    if (items != 0) {
        HeapFree(GetProcessHeap(), 0, items);
    }
}

/*
 * The status bar: its objects and, for files and the bin's, their bytes,
 * hidden ones included (SW6; the bin's "14.0KB", B18).
 */
static void show_status(Folder *folder)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_objects((DWORD) folder->count, (DWORD) folder->hidden, FALSE, text);
    SendMessageA(folder->status, SB_SETTEXTA, 0, (LPARAM) text);
    text[0] = '\0';
    if (folder->kind != FolderDrives && folder->kind != FolderControls) {
        folder_text_size(folder->total_low, folder->total_high, text);
    }
    SendMessageA(folder->status, SB_SETTEXTA, 1, (LPARAM) text);
}

/* Details' columns: the title, the width and whether at the right (SW4, SW6, SB5). */
typedef struct
{
    const char *title;
    int width;
    BOOL right;
} FolderColumn;

static const FolderColumn file_columns[] = {
    {"Name", 120, FALSE}, {"Size", 60, TRUE}, {"Type", 120, FALSE}, {"Modified", 120, FALSE}};
static const FolderColumn drive_columns[] = {
    {"Name", 120, FALSE}, {"Type", 150, FALSE}, {"Total Size", 90, TRUE}, {"Free Space", 90, TRUE}};
/* The Control Panel's, Name and Comment (PROVISIONAL: unmeasured). */
static const FolderColumn control_columns[] = {{"Name", 120, FALSE}, {"Comment", 240, FALSE}};
/* The bin's (SHOTSB5:shothi|f=bin). */
static const FolderColumn bin_columns[] = {{"Name", 120, FALSE},
                                           {"Original Location", 120, FALSE},
                                           {"Date Deleted", 108, FALSE},
                                           {"Type", 120, FALSE},
                                           {"Size", 48, TRUE}};

static void add_columns(Folder *folder)
{
    const FolderColumn *columns = folder->kind == FolderDrives     ? drive_columns
                                  : folder->kind == FolderBin      ? bin_columns
                                  : folder->kind == FolderControls ? control_columns
                                                                   : file_columns;
    int count = folder->kind == FolderBin ? 5 : folder->kind == FolderControls ? 2 : FOLDER_COLUMNS;
    int widths[FOLDER_COLUMNS];
    BOOL shared = folder->kind == FolderFiles && folder_columns_read(widths);

    for (int index = 0; index < count; index++) {
        LV_COLUMN column;

        column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
        column.fmt = columns[index].right ? LVCFMT_RIGHT : LVCFMT_LEFT;
        column.cx = shared ? widths[index] : columns[index].width;
        column.pszText = (char *) columns[index].title;
        column.cchTextMax = 0;
        column.iSubItem = index;
        SendMessageA(folder->list, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
    }
}

static void set_text(HWND list, int index, int column, const char *text)
{
    /* LV_ITEM: mask, iItem, iSubItem, then pszText at 20. */
    DWORD item[8] = {0, (DWORD) index, (DWORD) column, 0, 0, (DWORD) text, 0, 0};

    SendMessageA(list, LVM_SETITEMTEXTA, (WPARAM) index, (LPARAM) item);
}

/* An item's columns past its name, as Details writes them (SW4:141-170; SW6:69-72). */
static void sub_texts(Folder *folder, int index, const FolderItem *item)
{
    char text[FOLDER_TEXT_SIZE];
    FILETIME local;
    SYSTEMTIME when;

    if (folder->kind == FolderControls) {
        set_text(folder->list, index, 1, item->type);
        return;
    }
    if (folder->kind == FolderDrives) {
        set_text(folder->list, index, 1, item->type);
        folder_text_size(item->total_low, item->total_high, text);
        set_text(folder->list, index, 2, text);
        folder_text_size(item->free_low, item->free_high, text);
        set_text(folder->list, index, 3, text);
        return;
    }
    if (folder->kind == FolderBin) {
        set_text(folder->list, index, 1, item->origin);
        text[0] = '\0';
        if (FileTimeToLocalFileTime(&item->written, &local) &&
            FileTimeToSystemTime(&local, &when)) {
            folder_text_date(when.wYear, when.wMonth, when.wDay, when.wHour, when.wMinute, text);
        }
        set_text(folder->list, index, 2, text);
        set_text(folder->list, index, 3, item->type);
        folder_text_kilobytes(item->size_low, item->size_high, text);
        set_text(folder->list, index, 4, text);
        return;
    }
    text[0] = '\0';
    if (!item->folder) {
        folder_text_kilobytes(item->size_low, item->size_high, text);
    }
    set_text(folder->list, index, COLUMN_SIZE, text);
    set_text(folder->list, index, COLUMN_TYPE, item->type);
    text[0] = '\0';
    if (FileTimeToLocalFileTime(&item->written, &local) && FileTimeToSystemTime(&local, &when)) {
        folder_text_date(when.wYear, when.wMonth, when.wDay, when.wHour, when.wMinute, text);
    }
    set_text(folder->list, index, COLUMN_MODIFIED, text);
}

/*
 * The file an item's picture is of: its own, a drive's root, or the bin's
 * copy of what was deleted.
 */
static BOOL picture_path(const Folder *folder, const FolderItem *item, char *out)
{
    if (folder->kind == FolderBin) {
        const char *extension = extension_of(item->name);

        wsprintfA(out, "%c:\\RECYCLED\\D%c%u%s", (char) ('A' + item->bin_drive),
                  (char) ('A' + item->bin_drive), item->bin_index,
                  extension != 0 ? extension : "");
        return TRUE;
    }

    return item_path(folder, item, out);
}

/* An item's picture at the size the view shows: large icons' or the other views' small one. */
static HICON item_icon(const Folder *folder, FolderItem *item)
{
    DWORD view = (DWORD) GetWindowLongA(folder->list, GWL_STYLE) & LVS_TYPEMASK;
    BOOL small = view != LVS_ICON;
    HICON had = item->icon;
    char path[MAX_PATH];

    if (item->applet_icons[small] != 0) {
        return item->applet_icons[small];
    }
    if (!picture_path(folder, item, path)) {
        return 0;
    }
    item->icon = shell_icon_take(path, item->folder ? 0 : &item->written, item->size_low, small);
    shell_icon_release(had);

    return item->icon;
}

static void show_items(Folder *folder)
{
    for (int index = 0; index < folder->count; index++) {
        FolderItem *item = folder->items[index];
        int at = listview_add(folder->list, item->shown, item_icon(folder, item), (LPARAM) item);

        if (at >= 0) {
            sub_texts(folder, at, item);
        }
    }
}

static int compare_sizes(DWORD a_low, DWORD a_high, DWORD b_low, DWORD b_high)
{
    if (a_high != b_high) {
        return a_high < b_high ? -1 : 1;
    }

    return a_low == b_low ? 0 : (a_low < b_low ? -1 : 1);
}

/*
 * Ascending by the folder's sort column, folders first, ties by name; turned
 * round whole when the same column is clicked again (SW4:233-241, 303-321).
 * Arrange by date puts the newest first (SW9:137-148).
 */
static int WINAPI compare_items(LPARAM first, LPARAM second, LPARAM context)
{
    const Folder *folder = (const Folder *) context;
    const FolderItem *a = (const FolderItem *) first;
    const FolderItem *b = (const FolderItem *) second;
    int order = 0;

    if (a->folder != b->folder) {
        order = a->folder ? -1 : 1;
    } else if (folder->kind == FolderBin) {
        /* Name, Original Location, Date Deleted (newest first by Arrange), Type, Size. */
        if (folder->sort_column == 1) {
            order = lstrcmpiA(a->origin, b->origin);
        } else if (folder->sort_column == 2) {
            order = compare_sizes(a->written.dwLowDateTime, a->written.dwHighDateTime,
                                  b->written.dwLowDateTime, b->written.dwHighDateTime);
            order = folder->sort_newest ? -order : order;
        } else if (folder->sort_column == 3) {
            order = lstrcmpiA(a->type, b->type);
        } else if (folder->sort_column == 4) {
            order = compare_sizes(a->size_low, a->size_high, b->size_low, b->size_high);
        }
    } else if (folder->kind == FolderControls) {
        if (folder->sort_column == 1) {
            order = lstrcmpiA(a->type, b->type);
        }
    } else if (folder->kind == FolderDrives) {
        if (folder->sort_column == 2) {
            order = compare_sizes(a->total_low, a->total_high, b->total_low, b->total_high);
        } else if (folder->sort_column == 3) {
            order = compare_sizes(a->free_low, a->free_high, b->free_low, b->free_high);
        } else if (folder->sort_column == 1) {
            order = lstrcmpiA(a->type, b->type);
        }
    } else if (folder->sort_column == COLUMN_SIZE) {
        order = compare_sizes(a->size_low, a->size_high, b->size_low, b->size_high);
    } else if (folder->sort_column == COLUMN_TYPE) {
        order = lstrcmpiA(a->type, b->type);
    } else if (folder->sort_column == COLUMN_MODIFIED) {
        order = -compare_sizes(a->written.dwLowDateTime, a->written.dwHighDateTime,
                               b->written.dwLowDateTime, b->written.dwHighDateTime);
        if (!folder->sort_newest) {
            order = -order;
        }
    }
    if (order == 0) {
        order = lstrcmpiA(a->shown, b->shown);
    }

    return folder->sort_reversed ? -order : order;
}

static void sort_by(Folder *folder, int column, BOOL click)
{
    if (click) {
        folder->sort_reversed = column == folder->sort_column ? !folder->sort_reversed : FALSE;
        folder->sort_newest = FALSE;
    } else {
        folder->sort_reversed = FALSE;
        folder->sort_newest = column == (folder->kind == FolderBin ? 2 : COLUMN_MODIFIED);
    }
    folder->sort_column = column;
    SendMessageA(folder->list, LVM_SORTITEMS, (WPARAM) folder, (LPARAM) compare_items);
}

/* The first item focused, unselected, as a new window's view has it (SW19, SW4). */
static void focus_first(const Folder *folder)
{
    if (SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0) > 0) {
        DWORD first[5] = {0, 0, 0, LVIS_FOCUSED, LVIS_FOCUSED};

        SendMessageA(folder->list, LVM_SETITEMSTATE, 0, (LPARAM) first);
    }
}

/*
 * The folder read again and shown anew, in the order it was in (View >
 * Refresh), its first item focused again (SHOTSB4 B14, the bin after a
 * Restore; PROVISIONAL, one item left there).
 */
static void reload(Folder *folder)
{
    /* The bin's folder comes with its first delete: watched from the first re-read after. */
    if (folder->kind == FolderBin && folder->change == INVALID_HANDLE_VALUE) {
        shell_folders_watch(BIN_FOLDER, folder->window, WM_FOLDER_DISK, &folder->change);
    }
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);
    FolderItem **had = folder->items;
    int count = folder->count;

    while (items-- > 0) {
        SendMessageA(folder->list, LVM_DELETEITEM, (WPARAM) items, 0);
    }
    folder->items = 0;
    folder->capacity = 0;
    fill(folder);
    show_items(folder);
    /* Let go of last, so that what has not changed keeps the picture it has. */
    free_items(had, count);
    if (folder->sort_column != COLUMN_NAME || folder->sort_reversed) {
        SendMessageA(folder->list, LVM_SORTITEMS, (WPARAM) folder, (LPARAM) compare_items);
    }
    focus_first(folder);
    show_status(folder);
}

/* How many items are selected, and their bytes. */
static int selected(const Folder *folder, DWORD *low, DWORD *high)
{
    int count = 0;

    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);

    *low = 0;
    *high = 0;
    for (int index = 0; index < items; index++) {
        DWORD state = (DWORD) SendMessageA(folder->list, LVM_GETITEMSTATE, (WPARAM) index,
                                           LVIS_SELECTED);
        const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);

        if ((state & LVIS_SELECTED) == 0 || item == 0) {
            continue;
        }
        count++;
        if (!item->folder) {
            DWORD sum = *low + item->size_low;

            *high += item->size_high + (sum < item->size_low ? 1 : 0);
            *low = sum;
        }
    }

    return count;
}

/*
 * With a selection, "N object(s) selected" and its bytes; My Computer's
 * drive, its free space and capacity, two spaces between (SW6:5-15).
 */
static void show_selection(Folder *folder)
{
    char text[FOLDER_TEXT_SIZE];
    char space[FOLDER_TEXT_SIZE];
    char capacity[FOLDER_TEXT_SIZE];
    char drive[2 * FOLDER_TEXT_SIZE + 32];
    DWORD low;
    DWORD high;
    int count = selected(folder, &low, &high);

    if (count == 0) {
        show_status(folder);
        return;
    }
    folder_text_objects((DWORD) count, 0, TRUE, text);
    SendMessageA(folder->status, SB_SETTEXTA, 0, (LPARAM) text);
    text[0] = '\0';
    if (folder->kind == FolderFiles) {
        folder_text_size(low, high, text);
        SendMessageA(folder->status, SB_SETTEXTA, 1, (LPARAM) text);
        return;
    }

    int focused = listview_focused(folder->list);
    const FolderItem *item = focused >= 0 ? (const FolderItem *) listview_data(folder->list, focused)
                                          : 0;

    drive[0] = '\0';
    if (folder->kind == FolderDrives && count == 1 && item != 0) {
        folder_text_size(item->free_low, item->free_high, space);
        folder_text_size(item->total_low, item->total_high, capacity);
        wsprintfA(drive, "Free Space: %s,  Capacity: %s", space, capacity);
    } else if (folder->kind == FolderControls && count == 1 && item != 0) {
        /* An applet's comment (PROVISIONAL: unmeasured). */
        lstrcpynA(drive, item->type, sizeof(drive));
    }
    SendMessageA(folder->status, SB_SETTEXTA, 1, (LPARAM) drive);
}

/* The list's view as a stream keeps it, FVM_'s 1 to 4, and back (SHOTSV6:100, 104). */
static DWORD kept_view(DWORD list_view)
{
    return list_view == LVS_REPORT      ? 4UL
           : list_view == LVS_SMALLICON ? 2UL
           : list_view == LVS_LIST      ? 3UL
                                        : 1UL;
}

static DWORD list_view_of(DWORD kept)
{
    return kept == 4UL ? LVS_REPORT : kept == 2UL ? LVS_SMALLICON : kept == 3UL ? LVS_LIST : LVS_ICON;
}

/* What the window keeps of itself as it closes (SHOTSV6:96-110). */
static void keep(Folder *folder)
{
    WINDOWPLACEMENT placement;
    FolderStream stream;

    placement.length = sizeof(placement);
    if (!GetWindowPlacement(folder->window, &placement)) {
        return;
    }
    /* A minimized window opens again as it was before (PROVISIONAL). */
    stream.show = placement.showCmd == SW_SHOWMINIMIZED ? SW_SHOWNORMAL : (int) placement.showCmd;
    stream.normal = placement.rcNormalPosition;
    stream.view = kept_view((DWORD) GetWindowLongA(folder->list, GWL_STYLE) & LVS_TYPEMASK);
    stream.bars = (IsWindowVisible(folder->status) ? FOLDER_BAR_STATUS : 0) |
                  (IsWindowVisible(folder->toolbar) ? FOLDER_BAR_TOOLBAR : 0);
    stream.sort_column = folder->sort_column;
    stream.sort_direction = folder->sort_reversed ? -1 : 1;
    folder_stream_write(folder->key, &stream);
    if (folder->kind == FolderFiles) {
        int widths[FOLDER_COLUMNS];

        for (int column = 0; column < FOLDER_COLUMNS; column++) {
            widths[column] = (int) SendMessageA(folder->list, LVM_GETCOLUMNWIDTH, (WPARAM) column, 0);
        }
        folder_columns_write(widths);
    }
}

/* The command of the view the list is in. */
static UINT current_view_command(const Folder *folder)
{
    DWORD view = (DWORD) GetWindowLongA(folder->list, GWL_STYLE) & LVS_TYPEMASK;

    return view == LVS_REPORT      ? COMMAND_DETAILS
           : view == LVS_SMALLICON ? COMMAND_SMALL_ICONS
           : view == LVS_LIST      ? COMMAND_LIST
                                   : COMMAND_LARGE_ICONS;
}

/* The view, each picture at its size, and its toolbar button the one checked (SW5:154-174). */
static void set_view(Folder *folder, DWORD view)
{
    LONG style = GetWindowLongA(folder->list, GWL_STYLE);
    BOOL resized = (((DWORD) style & LVS_TYPEMASK) == LVS_ICON) != (view == LVS_ICON);
    int items = resized ? (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0) : 0;

    SetWindowLongA(folder->list, GWL_STYLE, (LONG) (((DWORD) style & ~LVS_TYPEMASK) | view));
    /* The other size's go first: there may be room for one of each picture, not for two. */
    for (int index = 0; resized && index < folder->count; index++) {
        shell_icon_release(folder->items[index]->icon);
        folder->items[index]->icon = 0;
    }
    for (int index = 0; index < items; index++) {
        FolderItem *item = (FolderItem *) listview_data(folder->list, index);

        if (item != 0) {
            listview_set_icon(folder->list, index, item_icon(folder, item));
        }
    }
    for (UINT command = COMMAND_LARGE_ICONS; command <= COMMAND_DETAILS; command++) {
        SendMessageA(folder->toolbar, TB_CHECKBUTTON, command,
                     command == current_view_command(folder));
    }
}

/*
 * Explorer's twenty entries (SW5:9-29): the address box's place, Up One
 * Level, the network drives, Cut, Copy, Paste, Undo, Delete, Properties and
 * the four views, with COMCTL32's pictures. What has nothing behind it here
 * is grayed, as the menus' rows are; Windows 95 keeps every one enabled.
 */
/* Separators and the address box's place as Explorer adds them: enabled, a separator 8 wide (SW14). */
static const TBBUTTON toolbar_entries[] = {
    {ADDRESS_WIDTH, ADDRESS_ID, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {23, COMMAND_UP, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {24, COMMAND_MAP_DRIVE, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {25, COMMAND_DISCONNECT, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {0, COMMAND_CUT, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {1, COMMAND_COPY, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {2, COMMAND_PASTE, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {3, COMMAND_UNDO, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {5, COMMAND_DELETE, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {10, COMMAND_PROPERTIES, 0, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {SEPARATOR_WIDTH, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {15, COMMAND_LARGE_ICONS, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {16, COMMAND_SMALL_ICONS, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {17, COMMAND_LIST, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {18, COMMAND_DETAILS, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
};

/* A button's tip (SW14:32-154). */
static const char *tip_of(UINT command)
{
    switch (command) {
    case COMMAND_UP:
        return "Up One Level";
    case COMMAND_MAP_DRIVE:
        return "Map Network Drive";
    case COMMAND_DISCONNECT:
        return "Disconnect Net Drive";
    case COMMAND_CUT:
        return "Cut";
    case COMMAND_COPY:
        return "Copy";
    case COMMAND_PASTE:
        return "Paste";
    case COMMAND_UNDO:
        return "Undo";
    case COMMAND_DELETE:
        return "Delete";
    case COMMAND_PROPERTIES:
        return "Properties";
    case COMMAND_LARGE_ICONS:
        return "Large Icons";
    case COMMAND_SMALL_ICONS:
        return "Small Icons";
    case COMMAND_LIST:
        return "List";
    case COMMAND_DETAILS:
        return "Details";
    default:
        return "";
    }
}

static void add_place(Folder *folder, const char *shown, const char *path, int depth, HICON icon)
{
    FolderPlace *place;

    if (folder->place_count == PLACES_MAX) {
        shell_icon_release(icon);
        return;
    }
    place = &folder->places[folder->place_count++];
    lstrcpynA(place->shown, shown, MAX_PATH);
    lstrcpynA(place->path, path, MAX_PATH);
    place->depth = depth;
    place->icon = icon;
}

/*
 * The address box's places (SW5:321-328; pix W26): Desktop, My Computer,
 * its drives, the folder's chain under its own drive indented by depth, and
 * the desktop's Recycle Bin; the window's own place chosen.
 */
static void fill_places(Folder *folder)
{
    char desktop[MAX_PATH];
    void *list = 0;
    DWORD drives = GetLogicalDrives();
    int length = text_length(folder->path);

    desktop[0] = '\0';
    folder->place_count = 0;
    folder->place_current = 0;
    if (SHGetSpecialFolderLocation(0, CSIDL_DESKTOPDIRECTORY, &list) == 0 && list != 0) {
        SHGetPathFromIDListA(list, desktop);
        SHFree(list);
    }
    add_place(folder, "Desktop", desktop, 0, shell_icon_take(desktop, 0, 0, TRUE));
    add_place(folder, "My Computer", FOLDER_DRIVES, 1, shell_icon_own(SHELL_ICON_COMPUTER, TRUE));
    if (folder->kind == FolderDrives) {
        folder->place_current = 1;
    }
    for (int letter = 0; letter < 26; letter++) {
        char root[4] = {(char) ('A' + letter), ':', '\\', '\0'};
        SHFILEINFOA info;

        if ((drives & (1UL << letter)) == 0) {
            continue;
        }
        info.szDisplayName[0] = '\0';
        SHGetFileInfoA(root, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
        if (folder->kind == FolderFiles && length >= 3 && CharUpperA((char *) (DWORD) (BYTE) folder->path[0]) ==
                                                              (char *) (DWORD) (BYTE) root[0]) {
            folder->place_current = folder->place_count;
        }
        add_place(folder, info.szDisplayName, root, 2, shell_icon_take(root, 0, 0, TRUE));
        if (folder->kind != FolderFiles || folder->place_current != folder->place_count - 1) {
            continue;
        }

        /* The folder's chain below its drive, each part a place one deeper. */
        char part[MAX_PATH];
        int depth = 3;

        for (int at = 3; at <= length && length > 3; at++) {
            if (folder->path[at] != '\\' && folder->path[at] != '\0') {
                continue;
            }
            lstrcpynA(part, folder->path, at + 1);
            info.szDisplayName[0] = '\0';
            SHGetFileInfoA(part, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
            folder->place_current = folder->place_count;
            add_place(folder, info.szDisplayName, part, depth++,
                      shell_icon_take(part, 0, 0, TRUE));
        }
    }
    /* The Control Panel after the drives, where it is the window's own (PROVISIONAL). */
    if (folder->kind == FolderControls) {
        folder->place_current = folder->place_count;
        add_place(folder, "Control Panel", FOLDER_CONTROLS, 2,
                  shell_icon_own(SHELL_ICON_CONTROL_PANEL, TRUE));
    }
    add_place(folder, "Recycle Bin", FOLDER_BIN, 1, shell_icon_own(SHELL_ICON_BIN, TRUE));
    if (folder->kind == FolderBin) {
        folder->place_current = folder->place_count - 1;
    }
}

/*
 * A place drawn: its icon and name, indented by its depth in the list, not
 * in the box itself; the chosen one's name highlighted.
 */
static void draw_place(const Folder *folder, const DRAWITEMSTRUCT *draw)
{
    int index = (int) draw->itemID;
    const FolderPlace *place;
    BOOL chosen = (draw->itemState & ODS_SELECTED) != 0;
    int indent;
    RECT text;

    if (index < 0 || index >= folder->place_count) {
        return;
    }
    place = &folder->places[index];
    indent = (draw->itemState & ODS_COMBOBOXEDIT) != 0 ? 0 : place->depth * ADDRESS_INDENT;
    FillRect(draw->hDC, &draw->rcItem, GetSysColorBrush(COLOR_WINDOW));
    DrawIconEx(draw->hDC, draw->rcItem.left + 2 + indent, draw->rcItem.top, place->icon, 16, 16, 0,
               0, DI_NORMAL);
    text = draw->rcItem;
    text.left += 2 + indent + 18;
    if (chosen) {
        FillRect(draw->hDC, &text, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    text.left += 2;
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextA(draw->hDC, place->shown, -1, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

/* A place picked: its window opened or brought up, and the box back on this one (PROVISIONAL). */
static void address_picked(Folder *folder)
{
    int index = (int) SendMessageA(folder->address, CB_GETCURSEL, 0, 0);

    SendMessageA(folder->address, CB_SETCURSEL, (WPARAM) folder->place_current, 0);
    if (index >= 0 && index < folder->place_count && index != folder->place_current &&
        folder->places[index].path[0] != '\0') {
        shell_folders_open(folder->places[index].path, SW_SHOWNORMAL, FALSE);
    }
}

/* The toolbar, its entries and the address box in its first separator's place. */
static BOOL make_toolbar(Folder *folder, HINSTANCE instance)
{
    folder->toolbar = toolbar_make(folder->window, TOOLBAR_ID, instance, SHELL_BITMAP_TOOLBAR);
    if (folder->toolbar == 0) {
        return FALSE;
    }
    MoveWindow(folder->toolbar, 0, 0, TOOLBAR_FIRST_WIDTH, toolbar_height(), FALSE);
    SendMessageA(folder->toolbar, TB_ADDBUTTONSA,
                 sizeof(toolbar_entries) / sizeof(toolbar_entries[0]), (LPARAM) toolbar_entries);
    if (folder->kind != FolderFiles) {
        /* The Control Panel's parent is My Computer. */
        SendMessageA(folder->toolbar, TB_ENABLEBUTTON, COMMAND_UP, folder->kind == FolderControls);
        SendMessageA(folder->toolbar, TB_ENABLEBUTTON, COMMAND_DELETE, FALSE);
    }
    fill_places(folder);
    folder->address = CreateWindowExA(0, "ComboBox", "",
                                      WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST |
                                          CBS_OWNERDRAWFIXED,
                                      0, ADDRESS_TOP, ADDRESS_WIDTH, ADDRESS_DROPPED,
                                      folder->toolbar, (HMENU) ADDRESS_ID, instance, 0);
    for (int index = 0; folder->address != 0 && index < folder->place_count; index++) {
        /* Each item's data its place, none null, as none of Explorer's is (SW5 f4). */
        SendMessageA(folder->address, CB_ADDSTRING, 0, (LPARAM) &folder->places[index]);
    }
    SendMessageA(folder->address, CB_SETCURSEL, (WPARAM) folder->place_current, 0);
    toolbar_tip_child(folder->toolbar, folder->address);
    if ((folder->bars & FOLDER_BAR_TOOLBAR) != 0) {
        ShowWindow(folder->toolbar, SW_SHOW);
    }

    return folder->address != 0;
}

/*
 * The menu bar as Explorer's (SW:53-349; SW11, SW12): File, Edit, View and
 * Help, with Windows 95's rows, ids and keys; what has nothing behind it here
 * is grayed, as the desktop grays it. File's own rows follow the selection
 * when it opens (WM_INITMENUPOPUP).
 */
static HMENU arrange_menu(const Folder *folder)
{
    HMENU arrange = CreatePopupMenu();

    if (folder->kind == FolderBin) {
        /* SHOTSW12 binarr. */
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST, "by &Name");
        AppendMenuA(arrange, MF_STRING, COMMAND_BY_ORIGIN, "by &Origin");
        AppendMenuA(arrange, MF_STRING, COMMAND_BY_DELETED, "by &Delete Date");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_TYPE, "by &Type");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_SIZE, "by &Size");
    } else if (folder->kind == FolderControls) {
        /* PROVISIONAL: unmeasured. */
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST, "by &Name");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + 1, "by &Comment");
    } else if (folder->kind == FolderDrives) {
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST, "by &Drive Letter");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + 1, "by &Type");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + 2, "by &Size");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + 3, "by &Free Space");
    } else {
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_NAME, "by &Name");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_TYPE, "by &Type");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_SIZE, "by &Size");
        AppendMenuA(arrange, MF_STRING, COMMAND_ARRANGE_FIRST + COLUMN_MODIFIED, "by &Date");
    }
    AppendMenuA(arrange, MF_SEPARATOR, 0, 0);
    AppendMenuA(arrange, MF_STRING, COMMAND_AUTO_ARRANGE, "&Auto Arrange");

    return arrange;
}

/* One of the About strings into @p words, empty in a build that has none. */
static void about_words(UINT id, char words[SHELL_STRING_ABOUT_SIZE])
{
    words[0] = '\0';
    LoadStringA(GetModuleHandleA(0), id, words, SHELL_STRING_ABOUT_SIZE);
}

static HMENU make_menu(Folder *folder)
{
    HMENU bar = CreateMenu();
    HMENU file = CreatePopupMenu();
    HMENU edit = CreatePopupMenu();
    HMENU view = CreatePopupMenu();
    HMENU help = CreatePopupMenu();
    char about[SHELL_STRING_ABOUT_SIZE];

    /* File is filled as it opens. */
    AppendMenuA(file, MF_STRING, COMMAND_CLOSE, "&Close");
    AppendMenuA(edit, ROW_UNBUILT, COMMAND_UNDO, "&Undo");
    AppendMenuA(edit, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    AppendMenuA(edit, ROW_UNBUILT, COMMAND_CUT, "Cu&t\tCtrl+X");
    AppendMenuA(edit, ROW_UNBUILT, COMMAND_COPY, "&Copy\tCtrl+C");
    AppendMenuA(edit, ROW_UNBUILT_DISABLED, COMMAND_PASTE, "&Paste\tCtrl+V");
    AppendMenuA(edit, ROW_UNBUILT_DISABLED, COMMAND_PASTE_SHORTCUT, "Paste &Shortcut");
    AppendMenuA(edit, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    AppendMenuA(edit, MF_STRING, COMMAND_SELECT_ALL, "Select &All\tCtrl+A");
    AppendMenuA(edit, MF_STRING, COMMAND_INVERT, "&Invert Selection");
    AppendMenuA(view, MF_STRING, COMMAND_TOOLBAR, "&Toolbar");
    AppendMenuA(view, MF_STRING | MF_CHECKED, COMMAND_STATUS_BAR, "Status &Bar");
    AppendMenuA(view, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(view, MF_STRING, COMMAND_LARGE_ICONS, "Lar&ge Icons");
    AppendMenuA(view, MF_STRING, COMMAND_SMALL_ICONS, "S&mall Icons");
    AppendMenuA(view, MF_STRING, COMMAND_LIST, "&List");
    AppendMenuA(view, MF_STRING, COMMAND_DETAILS, "&Details");
    AppendMenuA(view, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    AppendMenuA(view, MF_POPUP, (UINT) (DWORD) arrange_menu(folder), "Arrange &Icons");
    AppendMenuA(view, MF_STRING, COMMAND_LINE_UP, "Lin&e up Icons");
    AppendMenuA(view, MF_SEPARATOR, SEPARATOR_VIEW, 0);
    AppendMenuA(view, MF_STRING, COMMAND_REFRESH, "&Refresh");
    AppendMenuA(view, ROW_UNBUILT, COMMAND_OPTIONS, "&Options...");
    AppendMenuA(help, MF_STRING, COMMAND_HELP_TOPICS, "&Help Topics");
    AppendMenuA(help, MF_SEPARATOR, 0, 0);
    about_words(SHELL_STRING_ABOUT_ITEM, about);
    AppendMenuA(help, MF_STRING, COMMAND_ABOUT, about);
    folder->file_menu = file;
    folder->view_menu = view;
    AppendMenuA(bar, MF_POPUP, (UINT) (DWORD) file, "&File");
    AppendMenuA(bar, MF_POPUP, (UINT) (DWORD) edit, "&Edit");
    AppendMenuA(bar, MF_POPUP, (UINT) (DWORD) view, "&View");
    AppendMenuA(bar, MF_POPUP, (UINT) (DWORD) help, "&Help");

    return bar;
}

static void empty_menu(HMENU menu)
{
    while (GetMenuItemCount(menu) > 0) {
        DeleteMenu(menu, 0, MF_BYPOSITION);
    }
}

/*
 * File for what is selected (SW11:26-40, 218-231; SW18:25-38, 311-322): the
 * item's verbs, Open the default; then Send To, New in a file folder, and the
 * rows every folder has; Close.
 */
/* What an item is, for its verbs: Windows 95 gives each kind its own (SW11, SW18). */
typedef enum
{
    ItemDocument,
    ItemProgram,
    ItemUnknown,
    ItemFolder,
    ItemDrive
} item_kind_t;

typedef enum
{
    VerbOpen,
    VerbExplore,
    VerbPrint,
    VerbQuickView,
    VerbOpenWith,
    VerbNone
} verb_t;

/* An item's verbs and their ids, in the File menu and in its context menu. */
typedef struct
{
    verb_t verb;
    const char *text;
    UINT file_id;
    UINT context_id;
} ItemVerb;

static const ItemVerb document_verbs[] = {{VerbOpen, "&Open", 30787, 30814},
                                          {VerbPrint, "&Print", 30788, 30815},
                                          {VerbQuickView, "&Quick View", 30786, 30813},
                                          {VerbNone, 0, 0, 0}};
static const ItemVerb program_verbs[] = {{VerbOpen, "&Open", 30787, 30814},
                                         {VerbQuickView, "&Quick View", 30786, 30813},
                                         {VerbNone, 0, 0, 0}};
/* Unmeasured ids: Open With...'s are the document's Open's (PROVISIONAL). */
static const ItemVerb unknown_verbs[] = {{VerbOpenWith, "Open Wit&h...", 30787, 30814},
                                         {VerbNone, 0, 0, 0}};
static const ItemVerb folder_verbs[] = {{VerbOpen, "&Open", 30788, 30815},
                                        {VerbExplore, "&Explore", 30789, 30816},
                                        {VerbNone, 0, 0, 0}};
/* An applet's: Open alone (PROVISIONAL: the document's ids). */
static const ItemVerb applet_verbs[] = {{VerbOpen, "&Open", 30787, 30814}, {VerbNone, 0, 0, 0}};
static const ItemVerb drive_verbs[] = {{VerbOpen, "&Open", 30735, 30762},
                                       {VerbExplore, "&Explore", 30736, 30763},
                                       {VerbNone, 0, 0, 0}};

static const char *extension_of(const char *name)
{
    const char *dot = 0;

    for (; *name != '\0'; name++) {
        if (*name == '.') {
            dot = name;
        } else if (*name == '\\') {
            dot = 0;
        }
    }

    return dot;
}

static const ItemVerb *verbs_of(const Folder *folder, const FolderItem *item)
{
    const char *extension = extension_of(item->name);

    if (folder->kind == FolderDrives) {
        return drive_verbs;
    }
    if (folder->kind == FolderControls) {
        return applet_verbs;
    }
    if (item->folder) {
        return folder_verbs;
    }
    if (extension != 0 && (lstrcmpiA(extension, ".EXE") == 0 || lstrcmpiA(extension, ".COM") == 0)) {
        return program_verbs;
    }

    return item->registered ? document_verbs : unknown_verbs;
}

static const FolderItem *focused_item(const Folder *folder)
{
    int focused = listview_focused(folder->list);

    return focused >= 0 ? (const FolderItem *) listview_data(folder->list, focused) : 0;
}

/* Which verb a command is for the focused item, by the File menu's ids, the context menu's or both. */
static verb_t verb_in(const Folder *folder, UINT id, BOOL file, BOOL context)
{
    const FolderItem *item = focused_item(folder);

    for (const ItemVerb *verb = item != 0 ? verbs_of(folder, item) : 0; verb != 0 && verb->text != 0;
         verb++) {
        if ((file && verb->file_id == id) || (context && verb->context_id == id)) {
            return verb->verb;
        }
    }

    return VerbNone;
}

/* The item's verbs, Open alone built and the first the default (SW11:26-40; SW18:25-38). */
static void add_verbs(HMENU menu, const Folder *folder, const FolderItem *item, BOOL context)
{
    for (const ItemVerb *verb = verbs_of(folder, item); verb->text != 0; verb++) {
        AppendMenuA(menu, verb->verb == VerbOpen ? MF_STRING : ROW_UNBUILT,
                    context ? verb->context_id : verb->file_id, verb->text);
    }
    SetMenuDefaultItem(menu, 0, TRUE);
}

static HMENU new_menu(void)
{
    HMENU added = CreatePopupMenu();

    /* Folder and Shortcut, then the registered types (SV2 V09, V10). */
    AppendMenuA(added, MF_STRING, COMMAND_NEW_FOLDER, "&Folder");
    AppendMenuA(added, ROW_UNBUILT, COMMAND_NEW_SHORTCUT, "&Shortcut");
    AppendMenuA(added, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(added, MF_STRING, COMMAND_NEW_TEXT, "Text Document");

    return added;
}

/*
 * File for what is selected (SW11:26-40, 218-231; SW18:25-38, 311-322): the
 * item's verbs; Send To, or a drive's Format...; New in a file folder; the
 * rows every folder has; Close.
 */
/* The column an Arrange Icons row sorts by: the bin's own five, else the id's place. */
static int arranged_column(const Folder *folder, UINT id)
{
    if (folder->kind == FolderBin) {
        return id == COMMAND_BY_ORIGIN    ? 1
               : id == COMMAND_BY_DELETED ? 2
               : id == COMMAND_ARRANGE_FIRST + COLUMN_TYPE ? 3
               : id == COMMAND_ARRANGE_FIRST + COLUMN_SIZE ? 4
                                                            : 0;
    }

    return (int) (id - COMMAND_ARRANGE_FIRST);
}

/*
 * The bin's File (SHOTSW12 binfile): a selection's Restore, Empty Recycle
 * Bin, grayed while the bin is empty, Delete for a selection, Close.
 */
static void fill_bin_menu(const Folder *folder, HMENU file)
{
    DWORD low;
    DWORD high;
    int count = selected(folder, &low, &high);

    empty_menu(file);
    if (count != 0) {
        AppendMenuA(file, MF_STRING, COMMAND_RESTORE, "R&estore");
        AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    }
    AppendMenuA(file, folder->count != 0 ? MF_STRING : ROW_UNBUILT, COMMAND_EMPTY_BIN,
                "Empty Recycle &Bin");
    AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(file, ROW_UNBUILT, COMMAND_CREATE_SHORTCUT, "Create &Shortcut");
    AppendMenuA(file, count != 0 ? MF_STRING : ROW_UNBUILT, COMMAND_DELETE, "&Delete");
    AppendMenuA(file, ROW_UNBUILT, COMMAND_RENAME, "Rena&me");
    AppendMenuA(file, ROW_UNBUILT, COMMAND_PROPERTIES, "P&roperties");
    AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(file, MF_STRING, COMMAND_CLOSE, "&Close");
}

/*
 * A bin item's menu: Restore, Cut, Delete, Properties, Properties the default
 * and so drawn bold, which makes the menu 106 wide (SHOTSB2's B09; run 11's
 * SHOTSB4 and SHOTSB5 click Restore at its middle). Unmeasured ids: the bar's.
 */
static HMENU bin_item_menu(void)
{
    HMENU menu = CreatePopupMenu();

    AppendMenuA(menu, MF_STRING, COMMAND_RESTORE, "R&estore");
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, ROW_UNBUILT, COMMAND_CUT, "Cu&t");
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, MF_STRING, COMMAND_DELETE, "&Delete");
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, ROW_UNBUILT, COMMAND_PROPERTIES, "P&roperties");
    SetMenuDefaultItem(menu, 6, TRUE);

    return menu;
}

static BOOL is_selected(const Folder *folder, int index)
{
    return (SendMessageA(folder->list, LVM_GETITEMSTATE, (WPARAM) index, LVIS_SELECTED) &
            LVIS_SELECTED) != 0;
}

/*
 * The selection handed to a bin call, which asks its box owned by this window
 * (SB4:112): Restore, Delete for good; then the bin read again.
 */
static void bin_call(Folder *folder, DWORD call)
{
    BinRequest *request = HeapAlloc(GetProcessHeap(), 0, sizeof(BinRequest));
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);

    if (request == 0) {
        return;
    }
    request->owner = folder->window;
    request->count = 0;
    /* The focused item first, then the others in the list's order (SHOTSB5 back). */
    int focused = listview_focused(folder->list);

    for (int pass = 0; pass < 2; pass++) {
        for (int index = 0; index < items && request->count < BIN_ITEMS_MAX; index++) {
            const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);

            if (item == 0 || (pass == 0) != (index == focused) || !is_selected(folder, index)) {
                continue;
            }
            request->picks[request->count].drive = item->bin_drive;
            request->picks[request->count].index = item->bin_index;
            request->count++;
        }
    }
    if (call == SHELL_BIN_EMPTY || request->count != 0) {
        private_call(call, call == SHELL_BIN_EMPTY ? (DWORD) folder->window : (DWORD) request, 0);
        reload(folder);
    }
    HeapFree(GetProcessHeap(), 0, request);
}

static void fill_file_menu(const Folder *folder, HMENU file)
{
    const FolderItem *item = focused_item(folder);
    DWORD low;
    DWORD high;
    int count = selected(folder, &low, &high);

    empty_menu(file);
    if (count != 0 && item != 0) {
        add_verbs(file, folder, item, FALSE);
        AppendMenuA(file, MF_SEPARATOR, SEPARATOR_FFFF, 0);
        if (folder->kind == FolderDrives) {
            AppendMenuA(file, ROW_UNBUILT, 30728, "For&mat...");
        } else if (folder->kind != FolderControls) {
            AppendMenuA(file, MF_POPUP | MF_GRAYED, (UINT) (DWORD) CreatePopupMenu(), "Se&nd To");
        }
        AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    }
    UINT changes = count != 0 && folder->kind == FolderFiles ? MF_STRING : ROW_UNBUILT;

    if (folder->kind == FolderFiles) {
        AppendMenuA(file, MF_POPUP, (UINT) (DWORD) new_menu(), "Ne&w");
        AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    }
    AppendMenuA(file, ROW_UNBUILT, COMMAND_CREATE_SHORTCUT, "Create &Shortcut");
    AppendMenuA(file, changes, COMMAND_DELETE, "&Delete");
    AppendMenuA(file, changes, COMMAND_RENAME, "Rena&me");
    AppendMenuA(file, ROW_UNBUILT, COMMAND_PROPERTIES, "P&roperties");
    AppendMenuA(file, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(file, MF_STRING, COMMAND_CLOSE, "&Close");
}

/*
 * An item's menu at the pointer (SW11:9-23, 124-139; SW18:9-22, 243-251):
 * its verbs; Send To, or a drive's Format...; Cut and Copy; Create Shortcut,
 * Delete and Rename; Properties. A drive has no Cut, Copy, Delete or Rename.
 */
static HMENU item_menu(const Folder *folder, const FolderItem *item)
{
    HMENU menu = CreatePopupMenu();
    BOOL drive = folder->kind == FolderDrives;

    add_verbs(menu, folder, item, TRUE);
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    /* An applet's: Open, then Create Shortcut (PROVISIONAL: unmeasured). */
    if (folder->kind == FolderControls) {
        AppendMenuA(menu, ROW_UNBUILT, CONTEXT_CREATE_SHORTCUT, "Create &Shortcut");
        return menu;
    }
    if (drive) {
        AppendMenuA(menu, ROW_UNBUILT, CONTEXT_FORMAT, "For&mat...");
    } else {
        AppendMenuA(menu, MF_POPUP | MF_GRAYED, (UINT) (DWORD) CreatePopupMenu(), "Se&nd To");
        AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
        AppendMenuA(menu, ROW_UNBUILT, CONTEXT_CUT, "Cu&t");
        AppendMenuA(menu, ROW_UNBUILT, CONTEXT_COPY, "&Copy");
    }
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    AppendMenuA(menu, ROW_UNBUILT, CONTEXT_CREATE_SHORTCUT, "Create &Shortcut");
    if (!drive) {
        AppendMenuA(menu, MF_STRING, CONTEXT_DELETE, "&Delete");
        AppendMenuA(menu, MF_STRING, CONTEXT_RENAME, "Rena&me");
    }
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_FFFF, 0);
    AppendMenuA(menu, ROW_UNBUILT, CONTEXT_PROPERTIES, "P&roperties");

    return menu;
}

/*
 * The background's (SV:375-464; SV2:68-79): View > / --- / Arrange Icons > /
 * Line up Icons / --- / Paste / Paste Shortcut / --- / New > / --- /
 * Properties, with the bar's ids (unmeasured).
 */
static HMENU background_menu(const Folder *folder)
{
    HMENU menu = CreatePopupMenu();
    HMENU views = CreatePopupMenu();

    AppendMenuA(views, MF_STRING, COMMAND_LARGE_ICONS, "Lar&ge Icons");
    AppendMenuA(views, MF_STRING, COMMAND_SMALL_ICONS, "S&mall Icons");
    AppendMenuA(views, MF_STRING, COMMAND_LIST, "&List");
    AppendMenuA(views, MF_STRING, COMMAND_DETAILS, "&Details");
    CheckMenuRadioItem(views, COMMAND_LARGE_ICONS, COMMAND_DETAILS, current_view_command(folder),
                       MF_BYCOMMAND);
    AppendMenuA(menu, MF_POPUP, (UINT) (DWORD) views, "&View");
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, MF_POPUP, (UINT) (DWORD) arrange_menu(folder), "Arrange &Icons");
    AppendMenuA(menu, current_view_command(folder) == COMMAND_DETAILS ? ROW_UNBUILT : MF_STRING,
                COMMAND_LINE_UP, "Lin&e up Icons");
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, ROW_UNBUILT, COMMAND_PASTE, "&Paste");
    AppendMenuA(menu, ROW_UNBUILT, COMMAND_PASTE_SHORTCUT, "Paste &Shortcut");
    if (folder->kind == FolderFiles) {
        AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
        AppendMenuA(menu, MF_POPUP, (UINT) (DWORD) new_menu(), "Ne&w");
    }
    AppendMenuA(menu, MF_SEPARATOR, SEPARATOR_ZERO, 0);
    AppendMenuA(menu, ROW_UNBUILT, COMMAND_PROPERTIES, "P&roperties");

    return menu;
}

/*
 * A right click: the list has chosen the item under the press, or cleared
 * the choice on the background (SW11:124-126); the menu at the pointer.
 */
static void context_menu(Folder *folder)
{
    POINT pointer;
    POINT inside;
    int item;
    HMENU menu;
    UINT chosen;

    GetCursorPos(&pointer);
    inside = pointer;
    ScreenToClient(folder->list, &inside);
    item = listview_hit(folder->list, inside.x, inside.y);
    menu = item >= 0 && folder->kind == FolderBin ? bin_item_menu()
           : item >= 0 ? item_menu(folder, (const FolderItem *) listview_data(folder->list, item))
                       : background_menu(folder);
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, pointer.x,
                                   pointer.y, 0, folder->window, 0);
    DestroyMenu(menu);
    if (chosen != 0) {
        SendMessageA(folder->window, WM_COMMAND, chosen, 0);
    }
}

/*
 * A row's help line, from the strings helps.txt makes: a command's own; a
 * menu's when the row opens one; a verb the registry names shows its own
 * word, as Open does (pix W55, W56; Explore's and Print's PROVISIONAL).
 */
static const char *menu_help(Folder *folder, WPARAM wparam, HMENU menu)
{
    static const char *const plain[] = {"Open", "Explore", "Print"};
    verb_t verb = verb_in(folder, LOWORD(wparam), menu == folder->file_menu,
                          menu != folder->file_menu);
    UINT id = 0;

    if ((HIWORD(wparam) & MF_POPUP) == 0 && verb != VerbNone) {
        if (verb <= VerbPrint) {
            return plain[verb];
        }
        id = verb == VerbQuickView ? HELP_QUICK_VIEW : HELP_OPEN_WITH;
    } else if ((HIWORD(wparam) & MF_POPUP) == 0 || HIWORD(wparam) == 0xFFFF) {
        id = LOWORD(wparam);
    } else if (menu == folder->file_menu) {
        id = HELP_NEW;
    } else if (menu == folder->view_menu) {
        id = HELP_ARRANGE;
    } else if (LOWORD(wparam) < 4) {
        id = HELP_FILE + LOWORD(wparam);
    }
    folder->help[0] = '\0';
    if (id != 0) {
        LoadStringA(GetModuleHandleA(0), id, folder->help, sizeof(folder->help));
    }

    return folder->help;
}

/* View's radio item and check marks, as the window is now (SW12:85-98, 175-182). */
static void fill_view_menu(const Folder *folder, HMENU view)
{
    UINT current = current_view_command(folder);
    UINT in_details = MF_BYCOMMAND | (current == COMMAND_DETAILS ? MF_GRAYED : MF_ENABLED);

    CheckMenuRadioItem(view, COMMAND_LARGE_ICONS, COMMAND_DETAILS, current, MF_BYCOMMAND);
    CheckMenuItem(view, COMMAND_TOOLBAR,
                  MF_BYCOMMAND | (IsWindowVisible(folder->toolbar) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(view, COMMAND_STATUS_BAR,
                  MF_BYCOMMAND | (IsWindowVisible(folder->status) ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(view, COMMAND_LINE_UP, in_details);
    EnableMenuItem(view, COMMAND_AUTO_ARRANGE, in_details);
}

/* What the menus and the toolbar give: the views, Arrange, Line up and Auto Arrange. */
static void open_parent(Folder *folder);

/* An entry of the folder made an item and shown, at the end; its index in the list, or -1. */
static int show_new(Folder *folder, const char *name)
{
    char full[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    FolderItem *item;
    int at;

    if (!fileops_join(full, folder->path, name) ||
        (search = FindFirstFileA(full, &found)) == INVALID_HANDLE_VALUE) {
        return -1;
    }
    FindClose(search);
    item = item_of(full, &found);
    if (item == 0 || !hold(folder, item)) {
        if (item != 0) {
            HeapFree(GetProcessHeap(), 0, item);
        }
        return -1;
    }
    at = listview_add(folder->list, item->shown, item_icon(folder, item), (LPARAM) item);
    if (at >= 0) {
        sub_texts(folder, at, item);
    }

    return at;
}

/* New > Folder or Text Document: made, chosen and in its rename (SW16:11, 66, 106-124). */
static void make_new(Folder *folder, BOOL make_folder)
{
    char name[MAX_PATH];
    int at;

    if (folder->kind != FolderFiles || !fileops_make_new(folder->path, make_folder, name) ||
        (at = show_new(folder, name)) < 0) {
        return;
    }
    show_status(folder);
    listview_choose(folder->list, at);
    SendMessageA(folder->list, LVM_EDITLABELA, (WPARAM) at, 0);
}

static void rename_focused(Folder *folder)
{
    int focused = listview_focused(folder->list);

    if (folder->kind == FolderFiles && focused >= 0) {
        SendMessageA(folder->list, LVM_EDITLABELA, (WPARAM) focused, 0);
    }
}

/*
 * A label's new name, as fileops.c takes it: renamed, the item takes its new
 * name, the label SHELL32's for it, and the type and picture of a file so
 * named; refused, the edit comes back.
 */
static BOOL renamed(Folder *folder, int index, const char *typed)
{
    FolderItem *item = index >= 0 ? (FolderItem *) listview_data(folder->list, index) : 0;
    char name[MAX_PATH];
    char full[MAX_PATH];
    SHFILEINFOA info;

    if (item == 0 || typed == 0) {
        return FALSE;
    }
    switch (fileops_rename(folder->window, folder->path, item->name, item->shown, typed, name)) {
    case FileopsRenamed:
        lstrcpynA(item->name, name, MAX_PATH);
        info.szDisplayName[0] = '\0';
        info.szTypeName[0] = '\0';
        if (fileops_join(full, folder->path, name)) {
            SHGetFileInfoA(full, 0, &info, sizeof(info), SHGFI_DISPLAYNAME | SHGFI_TYPENAME);
        }
        lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : name,
                  MAX_PATH);
        take_type(item, info.szTypeName);
        set_text(folder->list, index, 0, item->shown);
        sub_texts(folder, index, item);
        listview_set_icon(folder->list, index, item_icon(folder, item));
        return FALSE;
    case FileopsRefused:
        lstrcpynA(folder->typed_again, typed, MAX_PATH);
        folder->typed_item = index;
        PostMessageA(folder->window, WM_EDIT_AGAIN, 0, 0);
        return FALSE;
    default:
        return FALSE;
    }
}

/* Gone from the list and the folder's items, once its file has gone from the disk. */
static void forget(Folder *folder, int index)
{
    FolderItem *item = (FolderItem *) listview_data(folder->list, index);

    SendMessageA(folder->list, LVM_DELETEITEM, (WPARAM) index, 0);
    for (int at = 0; item != 0 && at < folder->count; at++) {
        if (folder->items[at] == item) {
            folder->items[at] = folder->items[--folder->count];
            free_item(item);
            break;
        }
    }
}

/*
 * Delete and Shift+Del: the selection into the Recycle Bin or gone, as
 * SHFileOperationA does it and asks first (SW22:14-24), the focused item
 * first and then the others in the list's order, as Explorer's view hands a
 * selection over (SHOTSB5: Tool.exe, clicked last, went to the bin before
 * ReadOnly.txt); what went leaves the list.
 */
static void delete_selected(Folder *folder, BOOL for_good)
{
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);
    int focused = listview_focused(folder->list);
    const char **names;
    int count = 0;

    if (folder->kind != FolderFiles || items <= 0 ||
        (names = HeapAlloc(GetProcessHeap(), 0, (DWORD) items * sizeof(char *))) == 0) {
        return;
    }
    if (focused >= 0 && focused < items && is_selected(folder, focused) &&
        listview_data(folder->list, focused) != 0) {
        names[count++] = ((const FolderItem *) listview_data(folder->list, focused))->name;
    }
    for (int index = 0; index < items; index++) {
        const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);

        if (item != 0 && index != focused && is_selected(folder, index)) {
            names[count++] = item->name;
        }
    }
    if (count != 0) {
        fileops_delete(folder->window, folder->path, names, count, for_good);
    }
    HeapFree(GetProcessHeap(), 0, (void *) names);
    for (int index = items - 1; count != 0 && index >= 0; index--) {
        const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);
        char full[MAX_PATH];

        if (item != 0 && fileops_join(full, folder->path, item->name) &&
            GetFileAttributesA(full) == 0xFFFFFFFFUL) {
            forget(folder, index);
        }
    }
    show_status(folder);
}

/* Select All, asked first when the folder has hidden files (SB3:9-32; ours past its 24 letters). */
static BOOL select_all_asked(Folder *folder)
{
    char text[160];

    if (folder->hidden == 0) {
        return TRUE;
    }
    wsprintfA(text,
              "This folder contains %d hidden file(s). Select All selects only the items "
              "shown.",
              folder->hidden);

    return MessageBoxA(folder->window, text, "Select All",
                       MB_OKCANCEL | MB_ICONEXCLAMATION | MB_SETFOREGROUND) == IDOK;
}

/* The list's index of the item named so, or -1. */
static int index_named(const Folder *folder, const char *name)
{
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);

    for (int index = 0; index < items; index++) {
        const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);

        if (item != 0 && lstrcmpiA(item->name, name) == 0) {
            return index;
        }
    }

    return -1;
}

static BOOL to_reread(const Folder *folder, const char *name)
{
    for (int at = 0; at < folder->reread_count; at++) {
        if (lstrcmpiA(folder->reread[at], name) == 0) {
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * The folder's names merged in (98N1:14-18): new ones shown, ones gone or
 * now hidden dropped, the others kept as shown but for the items
 * SHChangeNotify named, read again; the counts in the status bar afresh.
 */
static void merge(Folder *folder)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);

    for (int index = 0; index < items; index++) {
        FolderItem *item = (FolderItem *) listview_data(folder->list, index);

        if (item != 0) {
            item->seen = FALSE;
        }
    }
    folder->hidden = 0;
    folder->total_low = 0;
    folder->total_high = 0;
    search = fileops_join(pattern, folder->path, "*.*") ? FindFirstFileA(pattern, &found)
                                                        : INVALID_HANDLE_VALUE;
    while (search != INVALID_HANDLE_VALUE) {
        BOOL dots = found.cFileName[0] == '.' &&
                    (found.cFileName[1] == '\0' ||
                     (found.cFileName[1] == '.' && found.cFileName[2] == '\0'));
        BOOL hidden = folder_text_hidden(found.cFileName, found.dwFileAttributes);
        int at = dots ? -1 : index_named(folder, found.cFileName);

        if (!dots && (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            add_size(folder, found.nFileSizeLow, found.nFileSizeHigh);
        }
        if (!dots && hidden) {
            folder->hidden++;
        }
        if (!dots && !hidden && at < 0) {
            at = show_new(folder, found.cFileName);
        }
        if (at >= 0) {
            FolderItem *item = (FolderItem *) listview_data(folder->list, at);

            /* A hidden one is left unseen, and goes; one named by SHChangeNotify is read again. */
            if (item != 0 && !hidden) {
                item->seen = TRUE;
                if (to_reread(folder, item->name)) {
                    item->size_low = found.nFileSizeLow;
                    item->size_high = found.nFileSizeHigh;
                    item->written = found.ftLastWriteTime;
                    item->attributes = found.dwFileAttributes;
                    listview_set_icon(folder->list, at, item_icon(folder, item));
                    sub_texts(folder, at, item);
                }
            }
        }
        if (!FindNextFileA(search, &found)) {
            FindClose(search);
            search = INVALID_HANDLE_VALUE;
        }
    }
    folder->reread_count = 0;
    for (int index = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0) - 1; index >= 0;
         index--) {
        const FolderItem *item = (const FolderItem *) listview_data(folder->list, index);

        if (item != 0 && !item->seen) {
            forget(folder, index);
        }
    }
    show_status(folder);
}

static void merge_soon(Folder *folder)
{
    if (!folder->merge_due) {
        folder->merge_due = TRUE;
        SetTimer(folder->window, MERGE_TIMER, MERGE_MS, 0);
    }
}

/* The name in @p path after its folder's, when that folder is this window's; else NULL. */
static const char *name_here(const Folder *folder, const char *path)
{
    int length = text_length(folder->path);
    char here[MAX_PATH];

    if (length >= MAX_PATH - 1) {
        return 0;
    }
    lstrcpynA(here, path, length + 1);
    if (lstrcmpiA(here, folder->path) != 0) {
        return 0;
    }
    if (path[length] == '\\') {
        return path + length + 1;
    }

    return length == 3 && path[length] != '\0' ? path + length : 0;
}

/* SHChangeNotify's change taken (98N2:10-15): what it names read again at the next merge. */
static void told(Folder *folder, const FolderChange *change)
{
    const char *name = name_here(folder, change->path);

    if (folder->kind != FolderFiles || change->event == SHCNE_FREESPACE ||
        (name == 0 && name_here(folder, change->other) == 0 &&
         lstrcmpiA(change->path, folder->path) != 0)) {
        return;
    }
    if (change->event == SHCNE_UPDATEDIR && lstrcmpiA(change->path, folder->path) != 0) {
        return;
    }
    if ((change->event == SHCNE_UPDATEITEM || change->event == SHCNE_ATTRIBUTES) && name != 0 &&
        folder->reread_count < REREAD_MAX) {
        lstrcpynA(folder->reread[folder->reread_count++], name, MAX_PATH);
    }
    merge_soon(folder);
}

void folder_window_reread(HWND window)
{
    PostMessageA(window, WM_FOLDER_DISK, 0, 0);
}

void folder_window_told(HWND window, const FolderChange *change)
{
    FolderChange *copy = HeapAlloc(GetProcessHeap(), 0, sizeof(FolderChange));

    /* The window looks at the change itself, on its own thread, its state being its own. */
    if (copy != 0) {
        const char *from = (const char *) change;
        char *to = (char *) copy;

        /* Byte by byte: a structure's copy would be memcpy, which a program has none of. */
        for (unsigned at = 0; at < sizeof(FolderChange); at++) {
            to[at] = from[at];
        }
        if (!PostMessageA(window, WM_FOLDER_TOLD, 0, (LPARAM) copy)) {
            HeapFree(GetProcessHeap(), 0, copy);
        }
    }
}

/* Every item chosen, or each turned the other way (Edit's Select All and Invert Selection). */
static void choose_all(Folder *folder, BOOL invert)
{
    int items = (int) SendMessageA(folder->list, LVM_GETITEMCOUNT, 0, 0);

    for (int index = 0; index < items; index++) {
        /* LV_ITEM: mask, iItem, iSubItem, state at 12, stateMask at 16. */
        DWORD state =
            (DWORD) SendMessageA(folder->list, LVM_GETITEMSTATE, (WPARAM) index, LVIS_SELECTED);
        DWORD item[5] = {0, (DWORD) index, 0, invert ? (state ^ LVIS_SELECTED) : LVIS_SELECTED,
                         LVIS_SELECTED};

        SendMessageA(folder->list, LVM_SETITEMSTATE, (WPARAM) index, (LPARAM) item);
    }
}

static BOOL command(Folder *folder, UINT id)
{
    switch (id) {
    case COMMAND_LARGE_ICONS:
        set_view(folder, LVS_ICON);
        return TRUE;
    case COMMAND_SMALL_ICONS:
        set_view(folder, LVS_SMALLICON);
        return TRUE;
    case COMMAND_LIST:
        set_view(folder, LVS_LIST);
        return TRUE;
    case COMMAND_DETAILS:
        set_view(folder, LVS_REPORT);
        return TRUE;
    case COMMAND_LINE_UP:
        SendMessageA(folder->list, LVM_ARRANGE, LVA_SNAPTOGRID, 0);
        return TRUE;
    case COMMAND_UP:
        open_parent(folder);
        return TRUE;
    case COMMAND_TOOLBAR:
        ShowWindow(folder->toolbar, IsWindowVisible(folder->toolbar) ? SW_HIDE : SW_SHOW);
        lay_out(folder);
        return TRUE;
    case COMMAND_CLOSE:
        PostMessageA(folder->window, WM_CLOSE, 0, 0);
        return TRUE;
    case COMMAND_NEW_FOLDER:
    case COMMAND_NEW_TEXT:
        make_new(folder, id == COMMAND_NEW_FOLDER);
        return TRUE;
    case COMMAND_RENAME:
    case CONTEXT_RENAME:
        rename_focused(folder);
        return TRUE;
    case COMMAND_DELETE:
    case CONTEXT_DELETE:
        if (folder->kind == FolderBin) {
            bin_call(folder, SHELL_BIN_DELETE);
        } else {
            delete_selected(folder, FALSE);
        }
        return TRUE;
    case COMMAND_RESTORE:
        bin_call(folder, SHELL_BIN_RESTORE);
        return TRUE;
    case COMMAND_EMPTY_BIN:
        bin_call(folder, SHELL_BIN_EMPTY);
        return TRUE;
    case COMMAND_SELECT_ALL:
        if (select_all_asked(folder)) {
            choose_all(folder, FALSE);
        }
        return TRUE;
    case COMMAND_INVERT:
        choose_all(folder, TRUE);
        return TRUE;
    case COMMAND_STATUS_BAR:
        ShowWindow(folder->status, IsWindowVisible(folder->status) ? SW_HIDE : SW_SHOW);
        lay_out(folder);
        return TRUE;
    case COMMAND_HELP_TOPICS:
        WinHelpA(folder->window, "WINDOWS.HLP", HELP_FINDER, 0);
        return TRUE;
    case COMMAND_ABOUT: {
        char name[SHELL_STRING_ABOUT_SIZE];
        char more[SHELL_STRING_ABOUT_SIZE];

        about_words(SHELL_STRING_ABOUT_NAME, name);
        about_words(SHELL_STRING_ABOUT_MORE, more);
        ShellAboutA(folder->window, name, more, 0);
        return TRUE;
    }
    case COMMAND_REFRESH:
        reload(folder);
        return TRUE;
    case COMMAND_AUTO_ARRANGE: {
        LONG style = GetWindowLongA(folder->list, GWL_STYLE);

        SetWindowLongA(folder->list, GWL_STYLE, (LONG) ((DWORD) style ^ LVS_AUTOARRANGE));
        if (((DWORD) style & LVS_AUTOARRANGE) == 0) {
            SendMessageA(folder->list, LVM_ARRANGE, LVA_DEFAULT, 0);
        }
        return TRUE;
    }
    default:
        break;
    }
    if (verb_in(folder, id, TRUE, TRUE) == VerbOpen) {
        open_item(folder, listview_focused(folder->list));
        return TRUE;
    }
    if (id >= COMMAND_ARRANGE_FIRST && id <= COMMAND_ARRANGE_LAST) {
        sort_by(folder, arranged_column(folder, id), FALSE);
        SendMessageA(folder->list, LVM_ARRANGE, LVA_DEFAULT, 0);
        return TRUE;
    }

    return FALSE;
}

/* The status bar along the bottom; the view, and the list in it, over the rest. */
static void lay_out(Folder *folder)
{
    RECT client;
    RECT status;

    GetClientRect(folder->window, &client);
    SendMessageA(folder->status, WM_SIZE, 0, 0);
    if (IsWindowVisible(folder->toolbar)) {
        SendMessageA(folder->toolbar, TB_AUTOSIZE, 0, 0);
    }
    GetWindowRect(folder->status, &status);

    /* The toolbar takes 28 off the view's top, the status bar its height off the bottom. */
    int top = IsWindowVisible(folder->toolbar) ? toolbar_height() : 0;
    int bottom = client.bottom - (IsWindowVisible(folder->status) ? status.bottom - status.top : 0);
    int height = bottom - top > 0 ? bottom - top : 0;

    MoveWindow(folder->view, 0, top, client.right, height, TRUE);
    MoveWindow(folder->list, 0, 0, client.right, height, TRUE);
}

/* An item's full path: the folder's and its name, or a drive's root as it is. */
static BOOL item_path(const Folder *folder, const FolderItem *item, char *out)
{
    if (folder->kind == FolderDrives || folder->kind == FolderControls) {
        lstrcpynA(out, item->name, MAX_PATH);
        return TRUE;
    }

    return fileops_join(out, folder->path, item->name);
}

static void open_item(Folder *folder, int index)
{
    FolderItem *item = index >= 0 ? (FolderItem *) listview_data(folder->list, index) : 0;
    char full[MAX_PATH];

    if (item == 0 || !item_path(folder, item, full)) {
        return;
    }
    if (folder->kind == FolderControls) {
        char line[MAX_PATH + 16];

        wsprintfA(line, "CONTROL.EXE %s", item->name);
        WinExec(line, SW_SHOWNORMAL);
        return;
    }
    if (item->folder) {
        shell_folders_open(full, SW_SHOWNORMAL, FALSE);
    } else {
        ShellExecuteA(folder->window, "open", full, 0, folder->path, SW_SHOWNORMAL);
    }
}

/* The parent's window, opened or brought up: a root's is My Computer (SW20:8-13, 106-118). */
static void open_parent(Folder *folder)
{
    char parent[MAX_PATH];
    int length = text_length(folder->path);

    if (folder->kind == FolderControls) {
        shell_folders_open(FOLDER_DRIVES, SW_SHOWNORMAL, FALSE);
        return;
    }
    if (folder->kind != FolderFiles) {
        return;
    }
    if (length <= 3) {
        shell_folders_open(FOLDER_DRIVES, SW_SHOWNORMAL, FALSE);
        return;
    }
    lstrcpynA(parent, folder->path, MAX_PATH);
    while (length > 0 && parent[length - 1] != '\\') {
        length--;
    }
    if (length > 0) {
        parent[length > 3 ? length - 1 : length] = '\0';
        shell_folders_open(parent, SW_SHOWNORMAL, FALSE);
    }
}

static LRESULT list_told(Folder *folder, const NMHDR *header)
{
    if (header->code == NM_DBLCLK || header->code == NM_RETURN) {
        open_item(folder, listview_focused(folder->list));
    } else if (header->code == LVN_KEYDOWN) {
        WORD key = ((const LV_KEYDOWN *) header)->wVKey;

        if (key == VK_BACK) {
            open_parent(folder);
        } else if (key == VK_F2) {
            rename_focused(folder);
        } else if (key == VK_F5) {
            /* F5 reads the folder again at once (98N1:18). */
            reload(folder);
        } else if (key == VK_DELETE && folder->kind == FolderBin) {
            bin_call(folder, SHELL_BIN_DELETE);
        } else if (key == VK_DELETE) {
            delete_selected(folder, GetKeyState(VK_SHIFT) < 0);
        } else if (key == VK_F4 && IsWindowVisible(folder->toolbar)) {
            /* F4 drops the address box (SW5:321). */
            SetFocus(folder->address);
            SendMessageA(folder->address, CB_SHOWDROPDOWN, TRUE, 0);
        } else if (key == 'A' && GetKeyState(VK_CONTROL) < 0) {
            /* Edit's Select All, Ctrl+A as its row says (SW6:184-187). */
            command(folder, COMMAND_SELECT_ALL);
        }
    } else if (header->code == LVN_COLUMNCLICK) {
        sort_by(folder, ((const NM_LISTVIEW *) header)->iSubItem, TRUE);
    } else if (header->code == LVN_ITEMCHANGED) {
        show_selection(folder);
    } else if (header->code == NM_RCLICK) {
        context_menu(folder);
    } else if (header->code == LVN_BEGINLABELEDITA) {
        /* Only a file folder's items take a new name. */
        return folder->kind != FolderFiles;
    } else if (header->code == LVN_ENDLABELEDITA) {
        const LV_DISPINFO *told = (const LV_DISPINFO *) header;

        return renamed(folder, told->item.iItem, told->item.pszText);
    }

    return 0;
}

LRESULT folder_view_message(HWND view, UINT message, WPARAM wparam, LPARAM lparam)
{
    Folder *folder = folder_of(GetParent(view));

    if (folder != 0 && message == WM_NOTIFY && ((const NMHDR *) lparam)->hwndFrom == folder->list) {
        return list_told(folder, (const NMHDR *) lparam);
    }
    if (folder != 0 && message == WM_SETFOCUS) {
        SetFocus(folder->list);
        return 0;
    }

    return DefWindowProcA(view, message, wparam, lparam);
}

/* A window's folder at its end: its items, and the pictures it shows by itself. */
static void free_folder(Folder *folder)
{
    free_items(folder->items, folder->count);
    for (int index = 0; index < folder->place_count; index++) {
        shell_icon_release(folder->places[index].icon);
    }
    shell_icon_release(folder->small_icon);
    shell_icon_release(folder->big_icon);
    HeapFree(GetProcessHeap(), 0, folder);
}

static LRESULT WINAPI folder_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Folder *folder = folder_of(window);

    if (message == WM_CREATE) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;
        Folder *made = (Folder *) create->lpCreateParams;
        HINSTANCE instance = create->hInstance;
        int parts[2] = {STATUS_FIRST_PART, -1};
        DWORD list_style = made->kind == FolderFiles ? LIST_STYLE : LIST_STYLE & ~LVS_EDITLABELS;

        made->window = window;
        SetWindowLongA(window, WINDOW_FOLDER_STATE, (LONG) made);
        BOOL barred = TRUE;

        /*
         * A window opened from its stream makes its bars before its view, as
         * Explorer's do, the status bar its first child (SHOTSV6's V22;
         * SHOTSV2, SHOTSV3, SHOTSB), and any other its view first
         * (PROVISIONAL: which of a stream's settings decides it).
         */
        if (made->streamed) {
            made->status = status_make(window, STATUS_ID, instance);
            barred = made->status != 0 && make_toolbar(made, instance);
        }
        made->view = CreateWindowExA(0, "SHELLDLL_DefView", "", VIEW_STYLE, 0, 0, 0, 0, window, 0,
                                     instance, 0);
        made->list = CreateWindowExA(LIST_EX_STYLE, "SysListView32", "", list_style, 0, 0, 0, 0,
                                     made->view, (HMENU) LIST_ID, instance, 0);
        if (!made->streamed) {
            made->status = status_make(window, STATUS_ID, instance);
            barred = made->view != 0 && made->list != 0 && made->status != 0 &&
                     make_toolbar(made, instance);
        }
        if (made->view == 0 || made->list == 0 || made->status == 0 || !barred) {
            return -1;
        }
        SendMessageA(made->status, SB_SETPARTS, 2, (LPARAM) parts);
        if ((made->bars & FOLDER_BAR_STATUS) == 0) {
            ShowWindow(made->status, SW_HIDE);
        }
        set_view(made, made->list_view);
        lay_out(made);
        add_columns(made);
        show_items(made);
        if (made->sort_column != COLUMN_NAME || made->sort_reversed) {
            SendMessageA(made->list, LVM_SORTITEMS, (WPARAM) made, (LPARAM) compare_items);
        }
        /* The first item has the focus, unselected, and keeps it through a sort (SW19, SW4). */
        focus_first(made);
        show_status(made);
        made->change = INVALID_HANDLE_VALUE;
        if (made->kind == FolderFiles || made->kind == FolderBin) {
            shell_folders_watch(made->kind == FolderBin ? BIN_FOLDER : made->path, window,
                                WM_FOLDER_DISK, &made->change);
        }
        if (made->kind == FolderFiles) {
            SetTimer(window, GONE_TIMER, GONE_MS, 0);
        }
        return 0;
    }
    if (folder == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wparam) == ADDRESS_ID) {
            if (HIWORD(wparam) == CBN_SELENDOK) {
                address_picked(folder);
            }
            return 0;
        }
        if (command(folder, LOWORD(wparam))) {
            return 0;
        }
        break;
    case WM_NOTIFY: {
        NMTTDISPINFOA *asked = (NMTTDISPINFOA *) lparam;

        if (asked->hdr.code == TTN_NEEDTEXTA && (asked->uFlags & TTF_IDISHWND) != 0) {
            asked->lpszText =
                (HWND) asked->hdr.idFrom == folder->address ? (char *) ADDRESS_TIP : (char *) "";
        } else if (asked->hdr.code == TTN_NEEDTEXTA) {
            asked->lpszText = (char *) tip_of((UINT) asked->hdr.idFrom);
        }
        return 0;
    }
    case WM_MEASUREITEM:
        if (wparam == ADDRESS_ID) {
            ((MEASUREITEMSTRUCT *) lparam)->itemHeight = 16;
            return TRUE;
        }
        break;
    case WM_DRAWITEM:
        if (wparam == ADDRESS_ID) {
            draw_place(folder, (const DRAWITEMSTRUCT *) lparam);
            return TRUE;
        }
        break;
    case WM_INITMENUPOPUP:
        if ((HMENU) wparam == folder->file_menu && folder->kind == FolderBin) {
            fill_bin_menu(folder, folder->file_menu);
        } else if ((HMENU) wparam == folder->file_menu) {
            fill_file_menu(folder, folder->file_menu);
        } else if ((HMENU) wparam == folder->view_menu) {
            fill_view_menu(folder, folder->view_menu);
        }
        return 0;
    case WM_MENUSELECT:
        /* While a menu is open the status bar is one flat part, the row's help (pix W01-W06). */
        SendMessageA(folder->status, SB_SIMPLE, TRUE, 0);
        SendMessageA(folder->status, SB_SETTEXTA, 255 | SBT_NOBORDERS,
                     (LPARAM) menu_help(folder, wparam, (HMENU) lparam));
        return 0;
    case WM_EXITMENULOOP:
        SendMessageA(folder->status, SB_SIMPLE, FALSE, 0);
        return 0;
    case WM_FOLDER_DISK:
        merge_soon(folder);
        return 0;
    case WM_FOLDER_TOLD:
        told(folder, (const FolderChange *) lparam);
        HeapFree(GetProcessHeap(), 0, (void *) lparam);
        return 0;
    case WM_FOLDER_RAISE:
        SetTimer(window, RAISE_TIMER, RAISE_MS, 0);
        return 0;
    case WM_TIMER:
        if (wparam == RAISE_TIMER) {
            KillTimer(window, RAISE_TIMER);
            if (IsIconic(window)) {
                ShowWindow(window, SW_RESTORE);
            }
            SetForegroundWindow(window);
            return 0;
        }
        if (wparam == MERGE_TIMER) {
            KillTimer(window, MERGE_TIMER);
            folder->merge_due = FALSE;
            if (folder->kind == FolderBin) {
                reload(folder);
            } else {
                merge(folder);
            }
        } else if (wparam == GONE_TIMER && GetFileAttributesA(folder->path) == 0xFFFFFFFFUL) {
            /* Its folder renamed or removed under it, the window closes (98N4:11-13). */
            DestroyWindow(window);
        }
        return 0;
    case WM_EDIT_AGAIN:
        if (folder->typed_item >= 0) {
            listview_edit_with(folder->list, folder->typed_item, folder->typed_again);
            folder->typed_item = -1;
        }
        return 0;
    case WM_SIZE:
        lay_out(folder);
        return 0;
    case WM_SETFOCUS:
        SetFocus(folder->list);
        return 0;
    case WM_CLOSE:
        keep(folder);
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (folder->change != INVALID_HANDLE_VALUE) {
            shell_folders_unwatch(folder->change);
        }
        SetWindowLongA(window, WINDOW_FOLDER_STATE, 0);
        free_folder(folder);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL folder_window_register(HINSTANCE instance)
{
    WNDCLASSA cabinet;
    char *fill_class = (char *) &cabinet;

    for (unsigned index = 0; index < sizeof(cabinet); index++) {
        fill_class[index] = 0;
    }
    cabinet.style = 0x0008U; /* CS_DBLCLKS */
    cabinet.lpfnWndProc = folder_procedure;
    cabinet.cbWndExtra = 4;
    cabinet.hInstance = instance;
    cabinet.hCursor = LoadCursorA(0, IDC_ARROW);
    cabinet.lpszClassName = "CabinetWClass";

    return RegisterClassA(&cabinet) != 0;
}

/* The folder's caption and icons: one of the shell's own places, or as SHELL32 has it. */
static void name_folder(Folder *folder)
{
    /* The Control Panel's picture is Start > Settings' row's, as Windows 95's is. */
    static const struct
    {
        folder_kind_t kind;
        const char *shown;
        int icon;
    } own[] = {{FolderDrives, "My Computer", SHELL_ICON_COMPUTER},
               {FolderBin, "Recycle Bin", SHELL_ICON_BIN},
               {FolderControls, "Control Panel", SHELL_ICON_CONTROL_PANEL}};
    SHFILEINFOA info;

    for (unsigned index = 0; index < sizeof(own) / sizeof(own[0]); index++) {
        if (folder->kind == own[index].kind) {
            lstrcpynA(folder->shown, own[index].shown, MAX_PATH);
            folder->big_icon = shell_icon_own(own[index].icon, FALSE);
            folder->small_icon = shell_icon_own(own[index].icon, TRUE);
            return;
        }
    }
    info.szDisplayName[0] = '\0';
    SHGetFileInfoA(folder->path, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
    lstrcpynA(folder->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : folder->path,
              MAX_PATH);
    /* The open folder's, as a window of Windows 95's shows itself (Q100FLIN). */
    folder->big_icon = shell_icon_take_open(folder->path, FALSE);
    folder->small_icon = shell_icon_take_open(folder->path, TRUE);
}

HWND folder_window_make(HINSTANCE instance, const FolderOpen *open)
{
    Folder *folder = HeapAlloc(GetProcessHeap(), 0, sizeof(Folder));
    char *fill_state = (char *) folder;
    int32_t width = 0;
    int32_t height = 0;
    int x = CW_USEDEFAULT;
    int y = 0;
    int show = open->show;
    FolderStream stream;
    HWND window;

    if (folder == 0) {
        return 0;
    }
    for (unsigned index = 0; index < sizeof(Folder); index++) {
        fill_state[index] = 0;
    }
    lstrcpynA(folder->key, open->key, MAX_PATH);
    folder->typed_item = -1;
    folder->list_view = lstrcmpiA(open->key, FOLDER_BIN) == 0 ? LVS_REPORT : LVS_ICON;
    folder->bars = FOLDER_BAR_STATUS;
    folder->kind = lstrcmpiA(open->key, FOLDER_DRIVES) == 0     ? FolderDrives
                   : lstrcmpiA(open->key, FOLDER_BIN) == 0      ? FolderBin
                   : lstrcmpiA(open->key, FOLDER_CONTROLS) == 0 ? FolderControls
                                                                : FolderFiles;
    if (folder->kind == FolderFiles) {
        char *part = 0;

        GetFullPathNameA(open->path, MAX_PATH, folder->path, &part);

        int length = text_length(folder->path);

        if (length > 3 && folder->path[length - 1] == '\\') {
            folder->path[length - 1] = '\0';
        }
    }
    name_folder(folder);
    fill(folder);
    /* The bin too: three items opened it 210x219, two 210x201 (SHOTSB4 B14; SB2:37). */
    folder_text_first_size((DWORD) folder->count, &width, &height);
    if (folder_stream_read(folder->key, &stream) && stream.normal.right > stream.normal.left &&
        stream.normal.bottom > stream.normal.top) {
        x = stream.normal.left;
        y = stream.normal.top;
        width = stream.normal.right - stream.normal.left;
        height = stream.normal.bottom - stream.normal.top;
        /* Kept maximized, it comes back so when opened plainly, not when told otherwise. */
        if (stream.show == SW_SHOWMAXIMIZED && (show == SW_SHOWNORMAL || show == SW_SHOW)) {
            show = SW_SHOWMAXIMIZED;
        }
        folder->list_view = list_view_of(stream.view);
        folder->bars = stream.bars;
        folder->streamed = TRUE;
        folder->sort_column = stream.sort_column;
        folder->sort_reversed = stream.sort_direction < 0;
    }
    window = CreateWindowExA(CABINET_EX_STYLE, "CabinetWClass", folder->shown, CABINET_STYLE, x, y,
                             width, height, 0, make_menu(folder), instance, folder);
    if (window == 0) {
        free_folder(folder);
        return 0;
    }
    if (folder->big_icon != 0) {
        SendMessageA(window, WM_SETICON, ICON_BIG, (LPARAM) folder->big_icon);
    }
    if (folder->small_icon != 0) {
        SendMessageA(window, WM_SETICON, ICON_SMALL, (LPARAM) folder->small_icon);
    }
    ShowWindow(window, show);
    UpdateWindow(window);

    return window;
}

void folder_window_raise(HWND window)
{
    PostMessageA(window, WM_FOLDER_RAISE, 0, 0);
}

/* The thread's messages until WM_QUIT; its folder's changes come as messages too. */
void folder_window_loop(HWND window)
{
    MSG message;

    (void) window;
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}
