/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "freedos_page.h"

#include "checklist.h"
#include "dos/setup_ini.h"
#include "packages.h"

/* The page in dialog units: the list, five rows high, the room, and the row's description. */
#define PAGE_LEFT 10
#define PAGE_WIDTH 210
#define TEXT_ROW 26
#define TEXT_HEIGHT 24
#define LIST_ROW 52
#define LIST_HEIGHT 61
#define NEEDED_ROW 116
#define FREE_ROW 124
#define ROOM_LEFT 130
#define ROOM_WIDTH 70
#define ABOUT_ROW 133
#define ABOUT_HEIGHT 33

/* What Forever95 writes besides Setup, and Windows' programs when they are taken. */
#define ROOM_SPARE_KB 10240UL
/* The value of the list's row for the sources, which are no group. */
#define ROW_SOURCES 0xFFFFFFFEU
#define SOURCES_NAME "FreeDOS's source code"
#define SOURCES_PICTURE "SOURCES"
#define SOURCES_ABOUT "The source code of the programs chosen."
#define ABOUT_SIZE 128
#define ROOM_TEXT_SIZE 24

/* The page's controls, all shown and hidden together. */
static const WORD controls[] = {SETUP_ID_PARTS_TEXT,  SETUP_ID_PARTS,      SETUP_ID_NEEDED_LABEL,
                                SETUP_ID_NEEDED,      SETUP_ID_FREE_LABEL, SETUP_ID_FREE,
                                SETUP_ID_ABOUT_FRAME, SETUP_ID_ABOUT};

void setup_freedos_page_items(SetupTemplate *template)
{
    setup_template_item(
        template, SS_LEFT, PAGE_LEFT, TEXT_ROW, PAGE_WIDTH, TEXT_HEIGHT, SETUP_ID_PARTS_TEXT,
        SETUP_CLASS_STATIC,
        "FreeDOS starts the computer, and then Forever95. Click the check boxes of the "
        "parts of FreeDOS you want with it.");
    setup_template_item(template, SETUP_CHECKLIST_STYLE, PAGE_LEFT, LIST_ROW, PAGE_WIDTH,
                        LIST_HEIGHT, SETUP_ID_PARTS, SETUP_CLASS_LISTBOX, "");
    setup_template_item(template, SS_LEFT, PAGE_LEFT, NEEDED_ROW, ROOM_LEFT - PAGE_LEFT, 8,
                        SETUP_ID_NEEDED_LABEL, SETUP_CLASS_STATIC, "Space needed:");
    setup_template_item(template, SS_RIGHT, ROOM_LEFT, NEEDED_ROW, ROOM_WIDTH, 8, SETUP_ID_NEEDED,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(template, SS_LEFT, PAGE_LEFT, FREE_ROW, ROOM_LEFT - PAGE_LEFT, 8,
                        SETUP_ID_FREE_LABEL, SETUP_CLASS_STATIC, "Free on drive C:");
    setup_template_item(template, SS_RIGHT, ROOM_LEFT, FREE_ROW, ROOM_WIDTH, 8, SETUP_ID_FREE,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(template, BS_GROUPBOX, PAGE_LEFT, ABOUT_ROW, PAGE_WIDTH, ABOUT_HEIGHT,
                        SETUP_ID_ABOUT_FRAME, SETUP_CLASS_BUTTON, "Description");
    setup_template_item(template, SS_LEFT | SS_NOPREFIX, PAGE_LEFT + 6, ABOUT_ROW + 9,
                        PAGE_WIDTH - 12, 8, SETUP_ID_ABOUT, SETUP_CLASS_STATIC, "");
}

/* A size in KB as "12.3 MB", in tenths rounded up: nothing that takes room shows none. */
static void size_text(DWORD kilobytes, char *text)
{
    DWORD tenths = (kilobytes * 10 + 1023) / 1024;

    wsprintfA(text, "%lu.%lu MB", tenths / 10, tenths % 10);
}

static DWORD room_needed(const SetupState *state)
{
    return setup_media_room(&state->media, state->sources, state->disk.cluster_bytes) +
           ROOM_SPARE_KB;
}

static void show_room(HWND dialog, const SetupState *state)
{
    char text[ROOM_TEXT_SIZE];

    size_text(room_needed(state), text);
    SetDlgItemTextA(dialog, SETUP_ID_NEEDED, text);
    size_text(state->disk.free_kb, text);
    SetDlgItemTextA(dialog, SETUP_ID_FREE, text);
}

static void add_row(HWND list, const char *name, DWORD value)
{
    LRESULT row = SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) name);

    SendMessageA(list, LB_SETITEMDATA, (WPARAM) row, (LPARAM) value);
}

/* What the selected row stands for: a group, or the sources. */
static DWORD selected_part(HWND dialog)
{
    LRESULT row = SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETCURSEL, 0, 0);

    return (DWORD) SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETITEMDATA, (WPARAM) row, 0);
}

static void show_about(HWND dialog, const SetupState *state)
{
    const SetupMedia *media = &state->media;
    DWORD part = selected_part(dialog);
    char about[ABOUT_SIZE] = "";
    SetupGroup group;

    if (part == ROW_SOURCES) {
        lstrcpyA(about, SOURCES_ABOUT);
    } else if (setup_packages_group(media->freedos, media->freedos_length, part, &group)) {
        setup_ini_get(media->freedos, media->freedos_length, "About", group.key, about,
                      sizeof(about));
    }
    SetDlgItemTextA(dialog, SETUP_ID_ABOUT, about);
}

/* The groups in the CD's order, their packages all chosen at first, and the sources last, not. */
void setup_freedos_page_start(HWND dialog, SetupState *state)
{
    const SetupMedia *media = &state->media;
    HWND list = GetDlgItem(dialog, SETUP_ID_PARTS);
    SetupGroup group;

    setup_checklist_start(list);
    for (DWORD at = 0; setup_packages_group(media->freedos, media->freedos_length, at, &group);
         at++) {
        add_row(list, group.name, at);
    }
    add_row(list, SOURCES_NAME, ROW_SOURCES);
    SendMessageA(list, LB_SETCURSEL, 0, 0);
    show_about(dialog, state);
}

void setup_freedos_page_show(HWND dialog, SetupState *state, BOOL shown)
{
    if (shown) {
        show_room(dialog, state);
    }
    for (DWORD i = 0; i < sizeof(controls) / sizeof(controls[0]); i++) {
        ShowWindow(GetDlgItem(dialog, controls[i]), shown ? SW_SHOW : SW_HIDE);
    }
}

static void draw_part(const SetupState *state, const DRAWITEMSTRUCT *item)
{
    const SetupMedia *media = &state->media;
    DWORD cluster = state->disk.cluster_bytes;
    SetupRow row = {SetupChoiceNone, SOURCES_PICTURE, 0};
    char size[ROOM_TEXT_SIZE];
    SetupGroup group;

    if (item->itemData == ROW_SOURCES) {
        row.choice = state->sources ? SetupChoiceAll : SetupChoiceNone;
        size_text(setup_media_room(media, TRUE, cluster) - setup_media_room(media, FALSE, cluster),
                  size);
    } else {
        row.choice = setup_packages_choice(&media->packages, item->itemData);
        row.picture =
            setup_packages_group(media->freedos, media->freedos_length, item->itemData, &group)
                ? group.key
                : 0;
        size_text(setup_packages_room(setup_packages_group_size(&media->packages, item->itemData),
                                      cluster),
                  size);
    }
    row.size = size;
    setup_checklist_draw(state->instance, item, &row);
}

/* The row's part taken whole, or left out if it was. */
static void change_part(HWND dialog, SetupState *state)
{
    SetupPackageList *packages = &state->media.packages;
    DWORD part = selected_part(dialog);

    if (part == ROW_SOURCES) {
        state->sources = !state->sources;
    } else {
        setup_packages_choose(packages, part,
                              setup_packages_choice(packages, part) != SetupChoiceAll);
    }
    InvalidateRect(GetDlgItem(dialog, SETUP_ID_PARTS), 0, FALSE);
    show_room(dialog, state);
    show_about(dialog, state);
}

BOOL setup_freedos_page_message(HWND dialog, SetupState *state, UINT message, WPARAM wparam,
                                LPARAM lparam)
{
    switch (message) {
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = SETUP_ROW_HEIGHT;
        return TRUE;
    case WM_DRAWITEM:
        draw_part(state, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) != SETUP_ID_PARTS) {
            return FALSE;
        }
        if (HIWORD(wparam) == SETUP_LBN_CHECK) {
            change_part(dialog, state);
        } else if (HIWORD(wparam) == LBN_SELCHANGE) {
            show_about(dialog, state);
        }
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL setup_freedos_page_fits(const SetupState *state)
{
    return room_needed(state) <= state->disk.free_kb;
}
