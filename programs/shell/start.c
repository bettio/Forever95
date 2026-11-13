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
 * The Start menu. Its programs are the lines of C:\SHELL\START.TXT, each
 * `Title=COMMAND LINE`, which the build writes for the programs a boot
 * carries: a shortcut standing in for Windows 95's Start Menu folders and
 * the registry (ADR-186). The menu is flat, since submenus do not cascade
 * yet, and ends with Shut Down, which ends the shell and leaves the rest to
 * init. Each program's item is drawn by the bar, with the program's own
 * small icon from its file (ExtractIconExA, ADR-189), or the application
 * icon for one that has none.
 */

#include "shell.h"

#define START_LIST "C:\\SHELL\\START.TXT"
#define LIST_SIZE 2048
#define ITEMS_MAX 24
#define COMMAND_SIZE 128
#define PROGRAM_SIZE 64

/* An item: a 16-pixel icon in a 22-pixel row, its title after it. */
#define ITEM_HEIGHT 22
#define ITEM_WIDTH 160
#define ITEM_ICON 16
#define ITEM_ICON_LEFT 4
#define ITEM_TEXT_LEFT (ITEM_ICON_LEFT + ITEM_ICON + 6)

/* Menu item ids: the programs from 1, Shut Down apart from them. */
#define FIRST_ITEM 1U
#define SHUT_DOWN_ITEM 999U

typedef struct
{
    const char *title;
    const char *command;
    HICON icon;
} StartItem;

static char list[LIST_SIZE + 1];
static StartItem items[ITEMS_MAX];

/*
 * The list read again at every opening, so a change to the file shows the
 * next time. Lines without '=', and those starting with ';', are left out.
 */
static int read_items(void)
{
    HANDLE file = CreateFileA(START_LIST, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD size = 0;
    int count = 0;
    char *line;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, list, LIST_SIZE, &size, 0)) {
        size = 0;
    }
    CloseHandle(file);
    list[size] = '\0';

    line = list;
    while (*line != '\0' && count < ITEMS_MAX) {
        char *end = line;
        char *equals = 0;

        while (*end != '\0' && *end != '\r' && *end != '\n') {
            if (*end == '=' && equals == 0) {
                equals = end;
            }
            end++;
        }
        char *next = end;

        while (*next == '\r' || *next == '\n') {
            *next++ = '\0';
        }
        if (equals != 0 && equals != line && line[0] != ';' && equals[1] != '\0') {
            *equals = '\0';
            items[count].title = line;
            items[count].command = equals + 1;
            count++;
        }
        line = next;
    }

    return count;
}

static void start_program(const Shell *shell, const char *command)
{
    static char line[COMMAND_SIZE];
    static char why[COMMAND_SIZE + 32];
    static STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    int length = 0;

    while (command[length] != '\0' && length < COMMAND_SIZE - 1) {
        line[length] = command[length];
        length++;
    }
    line[length] = '\0';

    startup.cb = sizeof(startup);
    if (CreateProcessA(0, line, 0, 0, FALSE, 0, 0, 0, &startup, &started)) {
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
        return;
    }

    wsprintfA(why, "Cannot start %s (error %u).", line, (unsigned int) GetLastError());
    MessageBoxA(shell->bar, why, "Start", MB_OK | MB_ICONSTOP);
}

/* The program a command line starts: its first word, which ExtractIconExA takes. */
static HICON program_icon(const char *command)
{
    char program[PROGRAM_SIZE];
    int length = 0;
    HICON small = 0;

    while (command[length] != '\0' && command[length] != ' ' && length < PROGRAM_SIZE - 1) {
        program[length] = command[length];
        length++;
    }
    program[length] = '\0';

    if (ExtractIconExA(program, 0, 0, &small, 1) != 1) {
        return 0;
    }

    return small;
}

void shell_start_measure(MEASUREITEMSTRUCT *item)
{
    if (item->CtlType == ODT_MENU) {
        item->itemWidth = ITEM_WIDTH;
        item->itemHeight = ITEM_HEIGHT;
    }
}

void shell_start_draw(const Shell *shell, const DRAWITEMSTRUCT *item)
{
    const StartItem *drawn = (const StartItem *) item->itemData;
    BOOL selected = (item->itemState & ODS_SELECTED) != 0;
    RECT words = item->rcItem;

    if (item->CtlType != ODT_MENU || drawn == 0) {
        return;
    }

    FillRect(item->hDC, &item->rcItem, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_MENU));
    DrawIconEx(item->hDC, item->rcItem.left + ITEM_ICON_LEFT,
               item->rcItem.top + (ITEM_HEIGHT - ITEM_ICON) / 2,
               drawn->icon != 0 ? drawn->icon : shell->application, ITEM_ICON, ITEM_ICON, 0, 0,
               DI_NORMAL);
    words.left += ITEM_TEXT_LEFT;
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT));
    SelectObject(item->hDC, shell->normal);
    DrawTextA(item->hDC, drawn->title, -1, &words, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
}

BOOL shell_start_menu(Shell *shell)
{
    HMENU menu = CreatePopupMenu();
    RECT start = shell_start_rect();
    int count = read_items();
    UINT chosen;

    for (int index = 0; index < count; index++) {
        items[index].icon = program_icon(items[index].command);
        AppendMenuA(menu, MF_OWNERDRAW, FIRST_ITEM + (UINT) index,
                    (const char *) &items[index]);
    }
    if (count > 0) {
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    }
    AppendMenuA(menu, MF_STRING, SHUT_DOWN_ITEM, "Sh&ut Down");

    SetForegroundWindow(shell->bar);
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD,
                                   start.left, SHELL_BAR_TOP + start.top, 0, shell->bar, 0);
    DestroyMenu(menu);
    for (int index = 0; index < count; index++) {
        if (items[index].icon != 0) {
            DestroyIcon(items[index].icon);
        }
    }

    if (chosen == SHUT_DOWN_ITEM) {
        return FALSE;
    }
    if (chosen >= FIRST_ITEM && chosen < FIRST_ITEM + (UINT) count) {
        start_program(shell, items[chosen - FIRST_ITEM].command);
    }

    return TRUE;
}
