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
 */

#include "shell.h"

#include "folder.h"
#include "folder_text.h"
#include "views.h"

#define CABINET_STYLE 0x06CF0000UL
#define CABINET_EX_STYLE 0x00000100UL
#define VIEW_STYLE 0x56010000UL
#define LIST_STYLE 0x52200240UL
#define LIST_EX_STYLE 0x00000200UL
#define LIST_ID 1
#define STATUS_ID 40961
/* The status bar's first part ends at 144, the second runs to the grip (SW6:shotsbi). */
#define STATUS_FIRST_PART 144
/* The Recycle Bin's window opens 210x201 whatever it holds (SB2:37). */
#define BIN_WIDTH 210
#define BIN_HEIGHT 201

#define WINDOW_FOLDER_STATE 0
#define WM_SETICON 0x0080U
#define ICON_SMALL 0
#define ICON_BIG 1
#define VK_BACK 0x08

typedef enum
{
    FolderFiles,
    FolderDrives,
    FolderBin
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
    HICON icon;
} FolderItem;

typedef struct
{
    HWND window;
    HWND view;
    HWND list;
    HWND status;
    folder_kind_t kind;
    char path[MAX_PATH];
    char shown[MAX_PATH];
    HICON small_icon;
    HICON big_icon;
    /* Whether the icons are SHELL32's, the window's to destroy, or the shell's own. */
    BOOL own_icons;
    FolderItem **items;
    int count;
    int capacity;
    int hidden;
    DWORD total_low;
    DWORD total_high;
} Folder;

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

static BOOL join(char *out, const char *folder, const char *name)
{
    int length = text_length(folder);

    if (length + 1 + text_length(name) + 1 > MAX_PATH) {
        return FALSE;
    }
    lstrcpynA(out, folder, MAX_PATH);
    if (length == 0 || out[length - 1] != '\\') {
        out[length++] = '\\';
    }
    lstrcpynA(out + length, name, MAX_PATH - length);

    return TRUE;
}

static void add_size(Folder *folder, DWORD low, DWORD high)
{
    DWORD sum = folder->total_low + low;

    folder->total_high += high + (sum < low ? 1 : 0);
    folder->total_low = sum;
}

static BOOL keep(Folder *folder, FolderItem *item)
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

/* One entry made an item, named and pictured as SHELL32 gives them. */
static FolderItem *item_of(const char *full, const WIN32_FIND_DATAA *found)
{
    FolderItem *item = HeapAlloc(GetProcessHeap(), 0, sizeof(FolderItem));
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
    SHGetFileInfoA(full, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
    lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : found->cFileName,
              MAX_PATH);
    item->icon = shell_icon_of(full);

    return item;
}

/* The drives, as My Computer lists them: " (C:)" and its kin (SW:43). */
static void fill_drives(Folder *folder)
{
    DWORD drives = GetLogicalDrives();

    for (int letter = 0; letter < 26; letter++) {
        char root[4] = {(char) ('A' + letter), ':', '\\', '\0'};
        FolderItem *item;
        SHFILEINFOA info;

        if ((drives & (1UL << letter)) == 0 ||
            (item = HeapAlloc(GetProcessHeap(), 0, sizeof(FolderItem))) == 0) {
            continue;
        }
        lstrcpynA(item->name, root, MAX_PATH);
        info.szDisplayName[0] = '\0';
        SHGetFileInfoA(root, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
        lstrcpynA(item->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : root,
                  MAX_PATH);
        item->folder = TRUE;
        item->attributes = FILE_ATTRIBUTE_DIRECTORY;
        item->size_low = 0;
        item->size_high = 0;
        item->written.dwLowDateTime = 0;
        item->written.dwHighDateTime = 0;
        item->icon = shell_icon_of(root);
        if (!keep(folder, item)) {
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

    if (!join(pattern, folder->path, "*.*")) {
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
            !join(full, folder->path, found.cFileName)) {
            continue;
        }
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            add_size(folder, found.nFileSizeLow, found.nFileSizeHigh);
        }
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0) {
            folder->hidden++;
            continue;
        }
        item = item_of(full, &found);
        if (item != 0 && !keep(folder, item)) {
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
    }
    if (folder->kind == FolderFiles) {
        sort_items(folder);
    }
}

static void free_items(Folder *folder)
{
    for (int index = 0; index < folder->count; index++) {
        HeapFree(GetProcessHeap(), 0, folder->items[index]);
    }
    if (folder->items != 0) {
        HeapFree(GetProcessHeap(), 0, folder->items);
    }
    folder->items = 0;
    folder->count = 0;
    folder->capacity = 0;
}

/* The status bar: its objects and, for files, their bytes, hidden ones included (SW6). */
static void show_status(Folder *folder)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_objects((DWORD) folder->count, (DWORD) folder->hidden, FALSE, text);
    SendMessageA(folder->status, SB_SETTEXTA, 0, (LPARAM) text);
    text[0] = '\0';
    if (folder->kind == FolderFiles) {
        folder_text_size(folder->total_low, folder->total_high, text);
    }
    SendMessageA(folder->status, SB_SETTEXTA, 1, (LPARAM) text);
}

static void show_items(Folder *folder)
{
    for (int index = 0; index < folder->count; index++) {
        FolderItem *item = folder->items[index];

        listview_add(folder->list, item->shown, item->icon, (LPARAM) item);
    }
}

/* The status bar along the bottom; the view, and the list in it, over the rest. */
static void lay_out(Folder *folder)
{
    RECT client;
    RECT status;

    GetClientRect(folder->window, &client);
    SendMessageA(folder->status, WM_SIZE, 0, 0);
    GetWindowRect(folder->status, &status);

    int bottom = client.bottom - (status.bottom - status.top);

    MoveWindow(folder->view, 0, 0, client.right, bottom > 0 ? bottom : 0, TRUE);
    MoveWindow(folder->list, 0, 0, client.right, bottom > 0 ? bottom : 0, TRUE);
}

/* An item's full path: the folder's and its name, or a drive's root as it is. */
static BOOL item_path(const Folder *folder, const FolderItem *item, char *out)
{
    if (folder->kind == FolderDrives) {
        lstrcpynA(out, item->name, MAX_PATH);
        return TRUE;
    }

    return join(out, folder->path, item->name);
}

static void open_item(Folder *folder, int index)
{
    FolderItem *item = index >= 0 ? (FolderItem *) listview_data(folder->list, index) : 0;
    char full[MAX_PATH];

    if (item == 0 || !item_path(folder, item, full)) {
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
        }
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

static LRESULT WINAPI folder_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Folder *folder = folder_of(window);

    if (message == WM_CREATE) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;
        Folder *made = (Folder *) create->lpCreateParams;
        HINSTANCE instance = create->hInstance;
        int parts[2] = {STATUS_FIRST_PART, -1};

        made->window = window;
        SetWindowLongA(window, WINDOW_FOLDER_STATE, (LONG) made);
        made->view = CreateWindowExA(0, "SHELLDLL_DefView", "", VIEW_STYLE, 0, 0, 0, 0, window, 0,
                                     instance, 0);
        made->list = CreateWindowExA(LIST_EX_STYLE, "SysListView32", "", LIST_STYLE, 0, 0, 0, 0,
                                     made->view, (HMENU) LIST_ID, instance, 0);
        made->status = status_make(window, STATUS_ID, instance);
        if (made->view == 0 || made->list == 0 || made->status == 0) {
            return -1;
        }
        SendMessageA(made->status, SB_SETPARTS, 2, (LPARAM) parts);
        lay_out(made);
        show_items(made);
        show_status(made);
        return 0;
    }
    if (folder == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_SIZE:
        lay_out(folder);
        return 0;
    case WM_SETFOCUS:
        SetFocus(folder->list);
        return 0;
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        SetWindowLongA(window, WINDOW_FOLDER_STATE, 0);
        free_items(folder);
        if (folder->own_icons && folder->small_icon != 0) {
            DestroyIcon(folder->small_icon);
        }
        if (folder->own_icons && folder->big_icon != 0) {
            DestroyIcon(folder->big_icon);
        }
        HeapFree(GetProcessHeap(), 0, folder);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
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

/* The folder's caption and icons, as SHELL32 names and pictures it. */
static void name_folder(HINSTANCE instance, Folder *folder)
{
    SHFILEINFOA info;

    if (folder->kind == FolderDrives) {
        lstrcpynA(folder->shown, "My Computer", MAX_PATH);
        folder->big_icon = LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_COMPUTER));
        folder->small_icon = 0;
        return;
    }
    if (folder->kind == FolderBin) {
        lstrcpynA(folder->shown, "Recycle Bin", MAX_PATH);
        folder->big_icon = LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_BIN));
        folder->small_icon = 0;
        return;
    }
    info.hIcon = 0;
    info.szDisplayName[0] = '\0';
    SHGetFileInfoA(folder->path, 0, &info, sizeof(info),
                   SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
    lstrcpynA(folder->shown, info.szDisplayName[0] != '\0' ? info.szDisplayName : folder->path,
              MAX_PATH);
    folder->small_icon = info.hIcon;
    info.hIcon = 0;
    SHGetFileInfoA(folder->path, 0, &info, sizeof(info), SHGFI_ICON | SHGFI_LARGEICON);
    folder->big_icon = info.hIcon;
    folder->own_icons = TRUE;
}

HWND folder_window_make(HINSTANCE instance, const FolderOpen *open)
{
    Folder *folder = HeapAlloc(GetProcessHeap(), 0, sizeof(Folder));
    char *fill_state = (char *) folder;
    int32_t width = BIN_WIDTH;
    int32_t height = BIN_HEIGHT;
    HWND window;

    if (folder == 0) {
        return 0;
    }
    for (unsigned index = 0; index < sizeof(Folder); index++) {
        fill_state[index] = 0;
    }
    folder->kind = lstrcmpiA(open->key, FOLDER_DRIVES) == 0 ? FolderDrives
                   : lstrcmpiA(open->key, FOLDER_BIN) == 0  ? FolderBin
                                                            : FolderFiles;
    if (folder->kind == FolderFiles) {
        char *part = 0;

        GetFullPathNameA(open->path, MAX_PATH, folder->path, &part);

        int length = text_length(folder->path);

        if (length > 3 && folder->path[length - 1] == '\\') {
            folder->path[length - 1] = '\0';
        }
    }
    name_folder(instance, folder);
    fill(folder);
    if (folder->kind != FolderBin) {
        folder_text_first_size((DWORD) folder->count, &width, &height);
    }
    window = CreateWindowExA(CABINET_EX_STYLE, "CabinetWClass", folder->shown, CABINET_STYLE,
                             CW_USEDEFAULT, 0, width, height, 0, 0, instance, folder);
    if (window == 0) {
        free_items(folder);
        HeapFree(GetProcessHeap(), 0, folder);
        return 0;
    }
    if (folder->big_icon != 0) {
        SendMessageA(window, WM_SETICON, ICON_BIG, (LPARAM) folder->big_icon);
    }
    if (folder->small_icon != 0) {
        SendMessageA(window, WM_SETICON, ICON_SMALL, (LPARAM) folder->small_icon);
    }
    ShowWindow(window, open->show);
    UpdateWindow(window);

    return window;
}

void folder_window_loop(HWND window)
{
    MSG message;

    (void) window;
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}
