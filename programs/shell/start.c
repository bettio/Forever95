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
 * The Start menu, as Explorer's (run 9's SHOTSS, SS2-SS4; pictures S01-S05;
 * ADR-220). Level 0 opens at the Start button's left with its bottom on the
 * button's top: owner-drawn rows of 32 pixels and a 9-pixel separator, a
 * banner down their left 21 pixels, each row's 32x32 icon 6 after it and its
 * text at 65. Programs, Documents and Settings open cascades of 22-pixel
 * rows, filled from the folders on C:: folders first, then shortcuts, PIFs
 * among them, each by name with the picture of what it starts, "(Empty)"
 * grayed in an empty one. Help shows the help box, Run...
 * SHELL32's Run box and Shut Down... its Shut Down box.
 */

#include "folder.h"
#include "shell.h"

#include "link_read.h"
#include "pif.h"

#define START_MENU_FOLDER "C:\\WINDOWS\\Start Menu"
#define PROGRAMS_FOLDER START_MENU_FOLDER "\\Programs"
#define RECENT_FOLDER "C:\\WINDOWS\\Recent"

/* Level 0 (SS:35-43): the client is the widest item and 12 more, 158 here. */
#define TOP_ROW 32
#define TOP_SEPARATOR 9
#define TOP_ITEM_WIDTH 146
#define BANNER_WIDTH 21
#define TOP_ICON_X (BANNER_WIDTH + 6)
#define TOP_TEXT_X 65
#define TOP_TEXT_Y 9
#define TOP_ICON 32

/* The cascades (SS:47-199): rows of 22, the icon at 6,3 and the text at 29. */
#define ROW 22
#define ROW_ICON 16
#define ROW_ICON_X 6
#define ROW_ICON_Y 3
#define ROW_TEXT_X 29
#define ROW_TEXT_Y 4
#define ROW_EXTRA 36
#define ROW_WIDTH_MIN 82

/* How deep the folders are read, and how many entries the menu holds. */
#define FOLDER_DEPTH 4
#define ENTRIES_MAX 160
#define TEXT_SIZE 64

/* The commands the menu answers; a shortcut's is its entry's number past FIRST_LINK. */
#define COMMAND_HELP 900U
#define COMMAND_RUN 901U
#define COMMAND_SHUT_DOWN 902U
#define COMMAND_TASKBAR 903U
#define COMMAND_CONTROL_PANEL 904U
#define FIRST_LINK 1000U

/* The Run box's height (SS4:8: 347x163). */
#define RUN_BOX_HEIGHT 163

#define WM_MENUCHAR 0x0120U
#define MNC_EXECUTE 2U
#define ODS_GRAYED 0x0002U
#define DT_NOPREFIX 0x0800U
#define TPM_RIGHTBUTTON 0x0002U

typedef enum
{
    StartFolder,
    StartLink,
    StartCommand,
    StartEmpty,
    StartSeparator
} start_kind_t;

typedef struct
{
    start_kind_t kind;
    /* A row of level 0, with its place in the banner. */
    BOOL top;
    int banner_top;
    char text[TEXT_SIZE];
    char mnemonic;
    /* Where it is, for WM_MENUCHAR. */
    HMENU menu;
    int position;
    /* A shortcut's file. */
    char path[LINK_PATH_SIZE];
    HICON icon;
} StartEntry;

static StartEntry entries[ENTRIES_MAX];
static int entry_count;
static HGDIOBJ banner;
static int banner_height;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

/* Names compared as Explorer sorts them, case not counting. */
static int compare(const char *a, const char *b)
{
    while (*a != '\0' && upper(*a) == upper(*b)) {
        a++;
        b++;
    }

    return (int) (unsigned char) upper(*a) - (int) (unsigned char) upper(*b);
}

/* An entry at the end of a menu, with one of the shell's own icons: a large one for level 0's. */
static StartEntry *new_entry(HMENU menu, start_kind_t kind, const char *text, HICON icon)
{
    StartEntry *entry;
    int position = 0;

    if (entry_count >= ENTRIES_MAX) {
        return 0;
    }
    for (int index = 0; index < entry_count; index++) {
        if (entries[index].menu == menu) {
            position++;
        }
    }
    entry = &entries[entry_count++];
    entry->menu = menu;
    entry->position = position;
    entry->kind = kind;
    entry->top = FALSE;
    entry->banner_top = 0;
    copy_text(entry->text, text, TEXT_SIZE);
    entry->mnemonic = upper(text[0]);
    entry->path[0] = '\0';
    entry->icon = icon;

    return entry;
}

static BOOL ends_in(const char *name, const char *extension)
{
    int length = text_length(name);

    return length > 4 && compare(name + length - 4, extension) == 0;
}

/* The two kinds of file that are shortcuts, as Windows 95's Start menu lists them. */
static BOOL is_link(const char *name)
{
    return ends_in(name, ".LNK") || ends_in(name, ".PIF");
}

/* The start of a file, as much of it as a shortcut takes: how many bytes. */
static DWORD read_start(const char *path, unsigned char *bytes, DWORD size)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD read = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ReadFile(file, bytes, size, &read, 0);
    CloseHandle(file);

    return read;
}

/* What a shortcut's target shows by itself, or a file of its name where it is gone. */
static HICON target_icon(const char *target)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD attributes = GetFileAttributesA(target);

    if (attributes != 0xFFFFFFFFUL && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return shell_icon_take(target, 0, 0, TRUE);
    }
    search = FindFirstFileA(target, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return shell_icon_take_type(target, TRUE);
    }
    FindClose(search);

    return shell_icon_take(target, &found.ftLastWriteTime, found.nFileSizeLow, TRUE);
}

/*
 * A shortcut's small icon, taken for its row (icons.c): the one it names, else
 * its target's, or for a PIF its type's; no arrow, as Explorer's rows have
 * none (S04).
 */
static HICON link_icon(const char *path)
{
    static unsigned char bytes[2048];
    DWORD read = read_start(path, bytes, sizeof(bytes));
    HICON icon = 0;

    if (ends_in(path, ".PIF")) {
        PifFile pif;

        if (pif_read(bytes, read, &pif) && pif.icon_file[0] != '\0') {
            icon = shell_icon_take_at(pif.icon_file, pif.icon_index, TRUE);
        }
        return icon != 0 ? icon : shell_icon_take_type(path, TRUE);
    }

    ShellLink link;

    if (!link_read(bytes, read, &link)) {
        return shell_icon_take_type(path, TRUE);
    }
    if (link.icon_file[0] != '\0') {
        icon = shell_icon_take_at(link.icon_file, (int) link.icon_index, TRUE);
    }

    return icon != 0 ? icon : target_icon(link.target);
}

typedef struct
{
    char name[TEXT_SIZE];
    BOOL folder;
} FolderEntry;

/* A name's text as the menu shows it: a shortcut without its extension (SS3:93-94). */
static void shown_name(const char *file, char *text)
{
    int length = text_length(file);

    copy_text(text, file, TEXT_SIZE);
    if (is_link(file) && length - 4 < TEXT_SIZE) {
        text[length - 4] = '\0';
    }
}

static void fill_folder(HMENU menu, const char *folder, int depth);

/* A folder's subfolders, then its shortcuts, each by name; "(Empty)" grayed with none. */
static void fill_folder(HMENU menu, const char *folder, int depth)
{
    static FolderEntry found[FOLDER_DEPTH + 1][48];
    FolderEntry *names = found[depth];
    int count = 0;
    char pattern[LINK_PATH_SIZE];
    WIN32_FIND_DATAA data;
    HANDLE search;

    wsprintfA(pattern, "%s\\*.*", folder);
    search = FindFirstFileA(pattern, &data);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            BOOL is_folder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

            if (data.cFileName[0] == '.' || count >= 48 || (!is_folder && !is_link(data.cFileName))) {
                continue;
            }
            copy_text(names[count].name, data.cFileName, TEXT_SIZE);
            names[count].folder = is_folder;
            count++;
        } while (FindNextFileA(search, &data));
        FindClose(search);
    }

    /* Folders first, then the rest, each by name (SS3). */
    for (int i = 1; i < count; i++) {
        for (int j = i; j > 0; j--) {
            FolderEntry *a = &names[j - 1];
            FolderEntry *b = &names[j];
            BOOL swap = a->folder == b->folder ? compare(a->name, b->name) > 0 : b->folder;

            if (!swap) {
                break;
            }

            FolderEntry kept = *a;

            *a = *b;
            *b = kept;
        }
    }

    for (int index = 0; index < count; index++) {
        char path[LINK_PATH_SIZE];
        char text[TEXT_SIZE];
        StartEntry *entry;

        wsprintfA(path, "%s\\%s", folder, names[index].name);
        shown_name(names[index].name, text);
        if (names[index].folder && depth < FOLDER_DEPTH) {
            HMENU sub = CreatePopupMenu();

            entry = new_entry(menu, StartFolder, text, shell_icon_own(SHELL_ICON_FOLDER, TRUE));
            if (entry == 0) {
                break;
            }
            fill_folder(sub, path, depth + 1);
            AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) sub, (const char *) entry);
        } else if (!names[index].folder) {
            entry = new_entry(menu, StartLink, text, 0);
            if (entry == 0) {
                break;
            }
            entry->icon = link_icon(path);
            copy_text(entry->path, path, LINK_PATH_SIZE);
            AppendMenuA(menu, MF_OWNERDRAW, FIRST_LINK + (UINT) (entry - entries),
                        (const char *) entry);
        }
    }
    if (count == 0) {
        StartEntry *empty = new_entry(menu, StartEmpty, "(Empty)", 0);

        if (empty != 0) {
            AppendMenuA(menu, MF_OWNERDRAW | MF_GRAYED, 0, (const char *) empty);
        }
    }
}

/* Level 0: its rows from the top, their icons Explorer's in the assets build (SS:35-43). */
static HMENU build(void)
{
    static const struct
    {
        const char *text;
        char mnemonic;
        int icon;
        UINT command;
    } rows[] = {
        {"&Programs", 'P', SHELL_ICON_PROGRAMS, 0},  {"&Documents", 'D', SHELL_ICON_DOCUMENTS, 0},
        {"&Settings", 'S', SHELL_ICON_SETTINGS, 0},  {"&Help", 'H', SHELL_ICON_HELP, COMMAND_HELP},
        {"&Run...", 'R', SHELL_ICON_RUN, COMMAND_RUN}, {"", 0, 0, 0},
        {"Sh&ut Down...", 'U', SHELL_ICON_SHUT_DOWN, COMMAND_SHUT_DOWN},
    };
    HMENU menu = CreatePopupMenu();
    int top = 0;

    entry_count = 0;
    for (unsigned index = 0; index < sizeof(rows) / sizeof(rows[0]); index++) {
        StartEntry *entry =
            new_entry(menu, rows[index].text[0] == '\0' ? StartSeparator : StartCommand,
                      rows[index].text, 0);

        if (entry == 0) {
            break;
        }
        entry->top = TRUE;
        entry->banner_top = top;
        entry->mnemonic = rows[index].mnemonic;
        if (rows[index].icon != 0) {
            entry->icon = shell_icon_own(rows[index].icon, FALSE);
        }
        top += entry->kind == StartSeparator ? TOP_SEPARATOR : TOP_ROW;

        if (index <= 2) {
            HMENU sub = CreatePopupMenu();

            entry->kind = StartFolder;
            if (index == 0) {
                fill_folder(sub, PROGRAMS_FOLDER, 0);
            } else if (index == 1) {
                fill_folder(sub, RECENT_FOLDER, FOLDER_DEPTH);
            } else {
                /*
                 * Settings held Taskbar... alone where Windows 95 had its
                 * folders taken off (SS3:91-92); Control Panel comes first
                 * once there is an applet to show (ADR-409). Taskbar... is
                 * not built yet: grayed.
                 */
                if (shell_applet_there("DESK.CPL")) {
                    StartEntry *controls =
                        new_entry(sub, StartCommand, "&Control Panel",
                                  shell_icon_own(SHELL_ICON_CONTROL_PANEL, TRUE));

                    if (controls != 0) {
                        controls->mnemonic = 'C';
                        AppendMenuA(sub, MF_OWNERDRAW, COMMAND_CONTROL_PANEL,
                                    (const char *) controls);
                    }
                }

                StartEntry *taskbar = new_entry(sub, StartCommand, "&Taskbar...",
                                                shell_icon_own(SHELL_ICON_TASKBAR, TRUE));

                if (taskbar != 0) {
                    taskbar->mnemonic = 'T';
                    AppendMenuA(sub, MF_OWNERDRAW | MF_GRAYED, COMMAND_TASKBAR,
                                (const char *) taskbar);
                }
            }
            AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) sub, (const char *) entry);
        } else if (entry->kind == StartSeparator) {
            AppendMenuA(menu, MF_OWNERDRAW | MF_SEPARATOR, 0, (const char *) entry);
        } else {
            AppendMenuA(menu, MF_OWNERDRAW, rows[index].command, (const char *) entry);
        }
    }

    return menu;
}

/* A row's text without the '&' that marks its mnemonic. */
static int plain_text(const char *text, char *out)
{
    int length = 0;

    for (int index = 0; text[index] != '\0' && length < TEXT_SIZE - 1; index++) {
        if (text[index] != '&') {
            out[length++] = text[index];
        }
    }
    out[length] = '\0';

    return length;
}

void shell_start_measure(MEASUREITEMSTRUCT *item)
{
    const StartEntry *entry = (const StartEntry *) item->itemData;

    if (entry == 0 || item->CtlType != ODT_MENU) {
        return;
    }
    if (entry->top) {
        item->itemWidth = TOP_ITEM_WIDTH;
        item->itemHeight = entry->kind == StartSeparator ? TOP_SEPARATOR : TOP_ROW;
        return;
    }

    char text[TEXT_SIZE];
    int length = plain_text(entry->text, text);
    HDC dc = GetDC(0);
    SIZE size;

    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    size.cx = 0;
    size.cy = 0;
    GetTextExtentPoint32A(dc, text, length, &size);
    ReleaseDC(0, dc);
    item->itemWidth = (UINT) (size.cx + ROW_EXTRA) < ROW_WIDTH_MIN ? ROW_WIDTH_MIN
                                                                     : (UINT) (size.cx + ROW_EXTRA);
    item->itemHeight = ROW;
}

static void draw_banner(const DRAWITEMSTRUCT *item, const StartEntry *entry)
{
    HDC memory = CreateCompatibleDC(item->hDC);
    HGDIOBJ old = SelectObject(memory, banner);
    int height = item->rcItem.bottom - item->rcItem.top;

    BitBlt(item->hDC, item->rcItem.left, item->rcItem.top, BANNER_WIDTH, height, memory, 0,
           entry->banner_top, 0x00CC0020UL);
    SelectObject(memory, old);
    DeleteDC(memory);
}

void shell_start_draw(const Shell *shell, const DRAWITEMSTRUCT *item)
{
    const StartEntry *entry = (const StartEntry *) item->itemData;
    BOOL lit = (item->itemState & ODS_SELECTED) != 0 && entry->kind != StartEmpty;
    BOOL grayed = (item->itemState & ODS_GRAYED) != 0;
    RECT row = item->rcItem;
    char text[TEXT_SIZE];
    int length = plain_text(entry->text, text);

    if (entry->top) {
        draw_banner(item, entry);
        row.left += BANNER_WIDTH;
    }
    if (entry->kind == StartSeparator) {
        RECT etch = {row.left, row.top + 2, row.right, row.top + 3};
        RECT light = {row.left, row.top + 3, row.right, row.top + 4};

        FillRect(item->hDC, &row, GetSysColorBrush(COLOR_MENU));
        FillRect(item->hDC, &etch, GetSysColorBrush(COLOR_BTNSHADOW));
        FillRect(item->hDC, &light, GetSysColorBrush(COLOR_BTNHIGHLIGHT));
        return;
    }

    RECT fill = row;

    FillRect(item->hDC, &row, GetSysColorBrush(COLOR_MENU));
    if (lit && !entry->top) {
        fill.top += 1;
        fill.bottom -= 1;
    }
    if (lit) {
        FillRect(item->hDC, &fill, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, grayed ? GetSysColor(COLOR_GRAYTEXT)
                                   : GetSysColor(lit ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT));
    SelectObject(item->hDC, shell->normal);
    if (entry->top) {
        RECT words = {item->rcItem.left + TOP_TEXT_X, row.top + TOP_TEXT_Y, row.right, row.bottom};

        if (entry->icon != 0) {
            DrawIconEx(item->hDC, item->rcItem.left + TOP_ICON_X, row.top, entry->icon, TOP_ICON,
                       TOP_ICON, 0, 0, DI_NORMAL);
        }
        DrawTextA(item->hDC, entry->text, -1, &words, DT_LEFT | DT_SINGLELINE);
        return;
    }

    RECT words = {row.left + ROW_TEXT_X, row.top + ROW_TEXT_Y, row.right, row.bottom};

    if (entry->icon != 0) {
        DrawIconEx(item->hDC, row.left + ROW_ICON_X, row.top + ROW_ICON_Y, entry->icon, ROW_ICON,
                   ROW_ICON, 0, 0, DI_NORMAL);
    }
    DrawTextA(item->hDC, text, length, &words, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
}

/* A letter picks the row it begins, or the row whose mnemonic it is (SS2:76-191). */
LRESULT shell_start_char(WPARAM wparam, LPARAM lparam)
{
    HMENU menu = (HMENU) lparam;
    char typed = upper((char) LOWORD(wparam));

    for (int index = 0; index < entry_count; index++) {
        const StartEntry *entry = &entries[index];

        if (entry->menu == menu && entry->mnemonic == typed && entry->kind != StartEmpty &&
            entry->kind != StartSeparator) {
            return ((LRESULT) MNC_EXECUTE << 16) | (LRESULT) entry->position;
        }
    }

    return 0;
}

static void start_link(const Shell *shell, const char *path)
{
    static unsigned char bytes[2048];
    ShellLink link;

    /* A PIF starts by itself, with the settings it holds. */
    if (ends_in(path, ".PIF")) {
        ShellExecuteA(shell->bar, "open", path, 0, 0, SW_SHOWNORMAL);
        return;
    }
    if (link_read(bytes, read_start(path, bytes, sizeof(bytes)), &link)) {
        ShellExecuteA(shell->bar, "open", link.target,
                      link.arguments[0] != '\0' ? link.arguments : 0,
                      link.working_directory[0] != '\0' ? link.working_directory : 0,
                      link.show != 0 ? (int) link.show : SW_SHOWNORMAL);
    }
}

void shell_start_prepare(Shell *shell)
{
    banner_height = 6 * TOP_ROW + TOP_SEPARATOR;
    banner = shell_banner_make(shell->instance, BANNER_WIDTH, banner_height);
}

BOOL shell_start_menu(Shell *shell)
{
    static HICON last[ENTRIES_MAX];
    int count = entry_count;
    HMENU menu;
    RECT start = shell_start_rect();
    UINT chosen;

    /*
     * The last menu's pictures go once this one has its own: what it shows
     * again is not read again.
     */
    for (int index = 0; index < count; index++) {
        last[index] = entries[index].icon;
    }
    menu = build();
    for (int index = 0; index < count; index++) {
        shell_icon_release(last[index]);
    }
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD,
                                   start.left, shell_bar_top() + start.top, 0, shell->bar, 0);
    DestroyMenu(menu);

    if (chosen >= FIRST_LINK && chosen - FIRST_LINK < (UINT) entry_count) {
        start_link(shell, entries[chosen - FIRST_LINK].path);
    } else if (chosen == COMMAND_HELP) {
        WinHelpA(shell->bar, "WINDOWS.HLP", HELP_FINDER, 0);
    } else if (chosen == COMMAND_RUN) {
        shell_run_box(shell);
    } else if (chosen == COMMAND_SHUT_DOWN) {
        ExitWindowsDialog(shell->bar);
    } else if (chosen == COMMAND_CONTROL_PANEL) {
        shell_folders_open(FOLDER_CONTROLS, SW_SHOWNORMAL, FALSE);
    }

    return TRUE;
}

/*
 * The Run box's owner is a window that is never shown, placed so the box's
 * left is the menu row's and its bottom 4 above the work area's (SS4:8-37:
 * 347x163 at 5,285 over a work area ending at 452).
 */
void shell_run_box(Shell *shell)
{
    static HWND owner;
    RECT work;

    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    if (owner == 0) {
        owner = CreateWindowExA(WS_EX_TOOLWINDOW, "Static", "", WS_POPUP, 0, 0, 0, 0, 0, 0,
                                shell->instance, 0);
    }
    SetWindowPos(owner, 0, 5, work.bottom - 4 - RUN_BOX_HEIGHT, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    RunFileDlg(owner, 0, 0, 0, 0, 0);
}
