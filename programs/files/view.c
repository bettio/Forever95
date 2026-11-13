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
 * What FILES.EXE lists and how a row looks. A folder lists ".." first,
 * then its folders, then its files, each by name without regard to case;
 * the drives are listed by letter. The look follows Windows 95's Details
 * view from memory, not a measurement: nothing here is held to its pixels.
 */

#include "files.h"

/* The columns of a row, from its left. */
#define ICON_LEFT 2
#define ICON_SIZE 16
#define NAME_LEFT 22
#define SIZE_RIGHT 250
#define TYPE_LEFT 262
#define DATE_LEFT 372
#define TEXT_GAP 6

static BOOL is_program(const char *name)
{
    int length = lstrlenA(name);

    return length > 4 && lstrcmpiA(name + length - 4, ".EXE") == 0;
}

/* Folders before files, then by name, ".." first of all. */
static int order_of(const FilesEntry *a, const FilesEntry *b)
{
    BOOL a_folder = a->kind == FilesFolder || a->kind == FilesUp;
    BOOL b_folder = b->kind == FilesFolder || b->kind == FilesUp;

    if (a->kind == FilesUp || b->kind == FilesUp) {
        return a->kind == FilesUp ? -1 : 1;
    }
    if (a_folder != b_folder) {
        return a_folder ? -1 : 1;
    }

    return lstrcmpiA(a->name, b->name);
}

/* The entries stay where they were read; only their order is sorted. */
static void sort_entries(Files *files)
{
    for (int index = 0; index < files->count; index++) {
        int at = index;
        int moving = index;

        while (at > 0 &&
               order_of(&files->entries[moving], &files->entries[files->order[at - 1]]) < 0) {
            files->order[at] = files->order[at - 1];
            at--;
        }
        files->order[at] = moving;
    }
}

static void forget_icons(Files *files)
{
    for (int index = 0; index < files->count; index++) {
        if (files->entries[index].icon != 0) {
            DestroyIcon(files->entries[index].icon);
            files->entries[index].icon = 0;
        }
    }
}

static FilesEntry *add_entry(Files *files, files_kind_t kind, const char *name)
{
    FilesEntry *entry;

    if (files->count == FILES_ENTRIES_MAX) {
        files->more = TRUE;
        return 0;
    }
    entry = &files->entries[files->count++];
    lstrcpyA(entry->name, name);
    entry->kind = kind;
    entry->size = 0;
    entry->written.dwLowDateTime = 0;
    entry->written.dwHighDateTime = 0;
    entry->icon = 0;

    return entry;
}

static void list_drives(Files *files)
{
    DWORD drives = GetLogicalDrives();
    char root[4] = "A:\\";

    for (int letter = 0; letter < 26; letter++) {
        if ((drives & (1UL << letter)) != 0) {
            root[0] = (char) ('A' + letter);
            add_entry(files, FilesDrive, root);
        }
    }
    sort_entries(files);
    wsprintfA(files->status, "%d object(s)", files->count);
}

static void list_folder(Files *files)
{
    static WIN32_FIND_DATAA found;
    static char pattern[MAX_PATH];
    HANDLE search;

    add_entry(files, FilesUp, "..");
    lstrcpyA(pattern, files->path);
    if (pattern[lstrlenA(pattern) - 1] != '\\') {
        lstrcatA(pattern, "\\");
    }
    lstrcatA(pattern, "*.*");

    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            BOOL folder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            FilesEntry *entry;

            if (lstrcmpiA(found.cFileName, ".") == 0 || lstrcmpiA(found.cFileName, "..") == 0) {
                continue;
            }
            entry = add_entry(files,
                              folder                         ? FilesFolder
                              : is_program(found.cFileName) ? FilesProgram
                                                             : FilesDocument,
                              found.cFileName);
            if (entry != 0) {
                entry->size = found.nFileSizeLow;
                entry->written = found.ftLastWriteTime;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    sort_entries(files);

    for (int index = 0; index < files->count; index++) {
        FilesEntry *entry = &files->entries[index];
        static char full[MAX_PATH];

        if (entry->kind == FilesProgram) {
            files_path_of(files, entry, full);
            ExtractIconExA(full, 0, 0, &entry->icon, 1);
        }
    }

    {
        DWORD sectors = 0;
        DWORD bytes = 0;
        DWORD free_clusters = 0;
        DWORD clusters = 0;
        char root[4] = "C:\\";
        int shown = files->count - 1;

        root[0] = files->path[0];
        if (GetDiskFreeSpaceA(root, &sectors, &bytes, &free_clusters, &clusters)) {
            /* In KB without passing 32 bits: a cluster's bytes, in halves of a KB, first. */
            DWORD halves = sectors * bytes / 512;

            wsprintfA(files->status, "%d object(s)%s    %lu KB free", shown,
                      files->more ? ", more not shown" : "",
                      (unsigned long) (free_clusters / 2 * halves + free_clusters % 2 * halves / 2));
        } else {
            wsprintfA(files->status, "%d object(s)", shown);
        }
    }
}

void files_refresh(Files *files)
{
    forget_icons(files);
    files->count = 0;
    files->more = FALSE;
    if (files->path[0] == '\0') {
        list_drives(files);
    } else {
        list_folder(files);
    }

    SendMessageA(files->list, WM_SETREDRAW, FALSE, 0);
    SendMessageA(files->list, LB_RESETCONTENT, 0, 0);
    for (int index = 0; index < files->count; index++) {
        SendMessageA(files->list, LB_ADDSTRING, 0, (LPARAM) files->order[index]);
    }
    if (files->more) {
        SendMessageA(files->list, LB_ADDSTRING, 0, (LPARAM) FILES_ENTRIES_MAX);
    }

    int selected = 0;

    for (int row = 0; row < files->count && files->select[0] != '\0'; row++) {
        if (lstrcmpiA(files->entries[files->order[row]].name, files->select) == 0) {
            selected = row;
        }
    }
    files->select[0] = '\0';
    SendMessageA(files->list, LB_SETCURSEL, (WPARAM) selected, 0);
    SendMessageA(files->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(files->list, 0, TRUE);
    SetWindowTextA(files->window, files->path[0] != '\0' ? files->path : FILES_COMPUTER_TITLE);

    RECT client;

    GetClientRect(files->window, &client);
    client.top = client.bottom - FILES_STATUS_HEIGHT;
    InvalidateRect(files->window, &client, TRUE);
}

void files_path_of(const Files *files, const FilesEntry *entry, char *out)
{
    lstrcpyA(out, files->path);
    if (out[lstrlenA(out) - 1] != '\\') {
        lstrcatA(out, "\\");
    }
    lstrcatA(out, entry->name);
}

/* The type column: what Windows 95 shows for the kinds it knows, else the extension's. */
static void type_of(const FilesEntry *entry, char *out)
{
    const char *dot = 0;

    switch (entry->kind) {
    case FilesDrive:
        lstrcpyA(out, "Local Disk");
        return;
    case FilesUp:
    case FilesFolder:
        lstrcpyA(out, "File Folder");
        return;
    case FilesProgram:
        lstrcpyA(out, "Application");
        return;
    default:
        break;
    }

    for (const char *at = entry->name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }
    if (dot != 0 && lstrcmpiA(dot, ".TXT") == 0) {
        lstrcpyA(out, "Text Document");
    } else if (dot != 0 && dot[1] != '\0') {
        wsprintfA(out, "%s File", dot + 1);
    } else {
        lstrcpyA(out, "File");
    }
}

static void write_in(HDC dc, int left, int right, const RECT *row, const char *text, UINT format)
{
    RECT box = {left, row->top, right, row->bottom};

    DrawTextA(dc, text, -1, &box, format | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

static void draw_details(const FilesEntry *entry, HDC dc, const RECT *row)
{
    char text[64];
    SYSTEMTIME when;
    FILETIME local;

    if (entry->kind == FilesProgram || entry->kind == FilesDocument) {
        wsprintfA(text, "%luKB", (unsigned long) ((entry->size + 1023) / 1024));
        write_in(dc, NAME_LEFT, SIZE_RIGHT, row, text, DT_RIGHT);
    }
    type_of(entry, text);
    write_in(dc, TYPE_LEFT, DATE_LEFT - TEXT_GAP, row, text, DT_LEFT);
    if (entry->kind != FilesDrive && entry->kind != FilesUp &&
        FileTimeToLocalFileTime(&entry->written, &local) && FileTimeToSystemTime(&local, &when)) {
        wsprintfA(text, "%u/%u/%02u %u:%02u", when.wMonth, when.wDay, when.wYear % 100,
                  when.wHour, when.wMinute);
        write_in(dc, DATE_LEFT, row->right, row, text, DT_LEFT);
    }
}

void files_draw_row(const Files *files, const DRAWITEMSTRUCT *item)
{
    BOOL selected = (item->itemState & ODS_SELECTED) != 0;
    int index = (int) item->itemData;
    const FilesEntry *entry = index < files->count ? &files->entries[index] : 0;
    HICON icon = 0;
    RECT row = item->rcItem;

    if (item->itemID == (UINT) -1) {
        return;
    }

    FillRect(item->hDC, &row, GetSysColorBrush(COLOR_WINDOW));
    SetBkMode(item->hDC, TRANSPARENT);
    SelectObject(item->hDC, files->font);
    SetTextColor(item->hDC, GetSysColor(COLOR_WINDOWTEXT));

    if (entry == 0) {
        write_in(item->hDC, NAME_LEFT, row.right, &row, "(more not shown)", DT_LEFT);
        return;
    }

    switch (entry->kind) {
    case FilesDrive:
        icon = files->drive;
        break;
    case FilesUp:
    case FilesFolder:
        icon = files->folder;
        break;
    case FilesProgram:
        icon = entry->icon != 0 ? entry->icon : files->program;
        break;
    default:
        icon = files->document;
        break;
    }
    DrawIconEx(item->hDC, row.left + ICON_LEFT, row.top + (FILES_ROW_HEIGHT - ICON_SIZE) / 2, icon,
               ICON_SIZE, ICON_SIZE, 0, 0, DI_NORMAL);

    /* Only the name is highlighted when the row is selected, as Windows 95 shows it. */
    {
        RECT name = {row.left + NAME_LEFT - 2, row.top, row.left + NAME_LEFT + 2, row.bottom};
        RECT measured = name;

        DrawTextA(item->hDC, entry->name, -1, &measured, DT_SINGLELINE | DT_CALCRECT);
        name.right = measured.right + 2;
        if (name.right > row.left + SIZE_RIGHT - 60) {
            name.right = row.left + SIZE_RIGHT - 60;
        }
        if (selected) {
            FillRect(item->hDC, &name, GetSysColorBrush(COLOR_HIGHLIGHT));
            SetTextColor(item->hDC, GetSysColor(COLOR_HIGHLIGHTTEXT));
        }
        write_in(item->hDC, row.left + NAME_LEFT, name.right, &row, entry->name, DT_LEFT);
        SetTextColor(item->hDC, GetSysColor(COLOR_WINDOWTEXT));
    }
    draw_details(entry, item->hDC, &row);
}

void files_paint_status(const Files *files, HDC dc)
{
    RECT client;
    RECT status;

    GetClientRect(files->window, &client);
    status = client;
    status.top = client.bottom - FILES_STATUS_HEIGHT;
    FillRect(dc, &status, GetSysColorBrush(COLOR_3DFACE));
    InflateRect(&status, -2, -2);
    DrawEdge(dc, &status, BDR_SUNKENOUTER, BF_RECT);
    status.left += 4;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    SelectObject(dc, files->font);
    DrawTextA(dc, files->status, -1, &status, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
}
