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
#define DETAILS_LEFT 162
#define DETAILS_ROW 150
#define DETAILS_WIDTH 52

/* The box Details opens: the same, its list six rows high, and two lines on a package. */
#define BOX_WIDTH 227
#define BOX_HEIGHT 193
#define BOX_LEFT 7
#define BOX_INNER 212
#define BOX_LIST_ROW 30
#define BOX_LIST_HEIGHT 73
#define BOX_NEEDED_ROW 112
#define BOX_FREE_ROW 121
#define BOX_ABOUT_ROW 131
#define BOX_ABOUT_HEIGHT 35
#define BOX_BUTTON_ROW 174
#define BOX_BUTTON_WIDTH 50
#define BOX_WORDS 512
/* How far left of the wizard's edge the box opens, so that both are seen. */
#define BOX_ASIDE 70

/* What Forever95 writes besides Setup, and Windows' programs when they are taken. */
#define ROOM_SPARE_KB 10240UL
/* The value of the list's row for the sources, which are no group. */
#define ROW_SOURCES 0xFFFFFFFEU
#define SOURCES_NAME "FreeDOS's source code"
#define SOURCES_PICTURE "SOURCES"
#define SOURCES_ABOUT "The source code of the programs chosen."
#define ABOUT_SIZE 128
#define ROOM_TEXT_SIZE 24
#define COUNT_TEXT_SIZE 96

/* The page's controls, all shown and hidden together. */
static const WORD controls[] = {SETUP_ID_PARTS_TEXT,  SETUP_ID_PARTS,      SETUP_ID_NEEDED_LABEL,
                                SETUP_ID_NEEDED,      SETUP_ID_FREE_LABEL, SETUP_ID_FREE,
                                SETUP_ID_ABOUT_FRAME, SETUP_ID_ABOUT,      SETUP_ID_COUNT,
                                SETUP_ID_DETAILS};

static WORD box_words[BOX_WORDS];
static SetupState *box_state;
static DWORD box_group;

/* The two lines on the room, the values' right edge the same distance from the list's. */
static void room_items(SetupTemplate *template, WORD left, WORD needed_row, WORD free_row)
{
    setup_template_item(template, SS_LEFT, left, needed_row, ROOM_LEFT - left, 8,
                        SETUP_ID_NEEDED_LABEL, SETUP_CLASS_STATIC, "Space needed:");
    setup_template_item(template, SS_RIGHT, ROOM_LEFT, needed_row, ROOM_WIDTH, 8, SETUP_ID_NEEDED,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(template, SS_LEFT, left, free_row, ROOM_LEFT - left, 8, SETUP_ID_FREE_LABEL,
                        SETUP_CLASS_STATIC, "Free on drive C:");
    setup_template_item(template, SS_RIGHT, ROOM_LEFT, free_row, ROOM_WIDTH, 8, SETUP_ID_FREE,
                        SETUP_CLASS_STATIC, "");
}

void setup_freedos_page_items(SetupTemplate *template)
{
    setup_template_item(
        template, SS_LEFT, PAGE_LEFT, TEXT_ROW, PAGE_WIDTH, TEXT_HEIGHT, SETUP_ID_PARTS_TEXT,
        SETUP_CLASS_STATIC,
        "Click the check boxes of the parts of FreeDOS you want. A gray check means that "
        "only some of a part's programs are installed. To choose them, click Details.");
    setup_template_item(template, SETUP_CHECKLIST_STYLE, PAGE_LEFT, LIST_ROW, PAGE_WIDTH,
                        LIST_HEIGHT, SETUP_ID_PARTS, SETUP_CLASS_LISTBOX, "");
    room_items(template, PAGE_LEFT, NEEDED_ROW, FREE_ROW);
    setup_template_item(template, BS_GROUPBOX, PAGE_LEFT, ABOUT_ROW, PAGE_WIDTH, ABOUT_HEIGHT,
                        SETUP_ID_ABOUT_FRAME, SETUP_CLASS_BUTTON, "Description");
    setup_template_item(template, SS_LEFT | SS_NOPREFIX, PAGE_LEFT + 6, ABOUT_ROW + 9,
                        PAGE_WIDTH - 12, 8, SETUP_ID_ABOUT, SETUP_CLASS_STATIC, "");
    setup_template_item(template, SS_LEFT | SS_NOPREFIX, PAGE_LEFT + 6, ABOUT_ROW + 18,
                        DETAILS_LEFT - PAGE_LEFT - 12, 8, SETUP_ID_COUNT, SETUP_CLASS_STATIC, "");
    setup_template_item(template, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, DETAILS_LEFT, DETAILS_ROW,
                        DETAILS_WIDTH, 14, SETUP_ID_DETAILS, SETUP_CLASS_BUTTON, "&Details...");
}

static const void *box_template(const char *title)
{
    SetupTemplate template;

    setup_template_start(&template, box_words, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME,
                         BOX_WIDTH, BOX_HEIGHT, title);
    setup_template_item(&template, SS_LEFT, BOX_LEFT, 7, BOX_INNER, 8, SETUP_ID_TEXT,
                        SETUP_CLASS_STATIC, "Click the check box of each program you want.");
    setup_template_item(&template, SS_LEFT, BOX_LEFT, BOX_LIST_ROW - 10, BOX_INNER, 8,
                        SETUP_ID_PARTS_TEXT, SETUP_CLASS_STATIC, "&Components:");
    setup_template_item(&template, SETUP_CHECKLIST_STYLE | LBS_SORT, BOX_LEFT, BOX_LIST_ROW,
                        BOX_INNER, BOX_LIST_HEIGHT, SETUP_ID_PARTS, SETUP_CLASS_LISTBOX, "");
    room_items(&template, BOX_LEFT, BOX_NEEDED_ROW, BOX_FREE_ROW);
    setup_template_item(&template, BS_GROUPBOX, BOX_LEFT, BOX_ABOUT_ROW, BOX_INNER,
                        BOX_ABOUT_HEIGHT, SETUP_ID_ABOUT_FRAME, SETUP_CLASS_BUTTON, "Description");
    setup_template_item(&template, SS_LEFT | SS_NOPREFIX, BOX_LEFT + 6, BOX_ABOUT_ROW + 9,
                        BOX_INNER - 12, 16, SETUP_ID_ABOUT, SETUP_CLASS_STATIC, "");
    setup_template_item(&template, SS_LEFT | SS_NOPREFIX, BOX_LEFT + 6, BOX_ABOUT_ROW + 26,
                        BOX_INNER - 12, 8, SETUP_ID_COUNT, SETUP_CLASS_STATIC, "");
    setup_template_item(&template, BS_DEFPUSHBUTTON | WS_TABSTOP | WS_GROUP,
                        BOX_LEFT + BOX_INNER - 2 * BOX_BUTTON_WIDTH - 6, BOX_BUTTON_ROW,
                        BOX_BUTTON_WIDTH, 14, IDOK, SETUP_CLASS_BUTTON, "OK");
    setup_template_item(&template, BS_PUSHBUTTON | WS_TABSTOP,
                        BOX_LEFT + BOX_INNER - BOX_BUTTON_WIDTH, BOX_BUTTON_ROW, BOX_BUTTON_WIDTH,
                        14, IDCANCEL, SETUP_CLASS_BUTTON, "Cancel");

    return box_words;
}

/* A size in KB as "12.3 MB", in tenths rounded up: nothing that takes room shows none. */
static void size_text(DWORD kilobytes, char *text)
{
    DWORD tenths = (kilobytes * 10 + 1023) / 1024;

    wsprintfA(text, "%lu.%lu MB", tenths / 10, tenths % 10);
}

/* A package's, which may be small: "374 KB", and in MB from one on. */
static void package_size_text(DWORD kilobytes, char *text)
{
    if (kilobytes >= 1024) {
        size_text(kilobytes, text);
    } else {
        wsprintfA(text, "%lu KB", kilobytes);
    }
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

/* What the selected row stands for: a group or the sources, and in the box a package. */
static DWORD selected_part(HWND dialog)
{
    LRESULT row = SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETCURSEL, 0, 0);

    return (DWORD) SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETITEMDATA, (WPARAM) row, 0);
}

/* What the CD's list says of @p name, a group's or a package's. */
static void show_about(HWND dialog, const SetupState *state, const char *name)
{
    char about[ABOUT_SIZE] = "";

    setup_ini_get(state->media.freedos, state->media.freedos_length, "About", name, about,
                  sizeof(about));
    SetDlgItemTextA(dialog, SETUP_ID_ABOUT, about);
}

static void count_text(const SetupState *state, DWORD group, char *text)
{
    uint32_t all;
    uint32_t installed = setup_packages_installed(&state->media.packages, group, &all);

    wsprintfA(text, "%lu of %lu chosen", (DWORD) installed, (DWORD) all);
}

static void show_part(HWND dialog, const SetupState *state)
{
    DWORD part = selected_part(dialog);
    char count[COUNT_TEXT_SIZE] = "";
    SetupGroup group;

    if (part == ROW_SOURCES) {
        SetDlgItemTextA(dialog, SETUP_ID_ABOUT, SOURCES_ABOUT);
    } else if (setup_packages_group(state->media.freedos, state->media.freedos_length, part,
                                    &group)) {
        show_about(dialog, state, group.key);
        count_text(state, part, count);
    }
    SetDlgItemTextA(dialog, SETUP_ID_COUNT, count);
    EnableWindow(GetDlgItem(dialog, SETUP_ID_DETAILS), part != ROW_SOURCES);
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
    show_part(dialog, state);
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

/* The list and what is said below it, after a choice. */
static void show_choice(HWND dialog, const SetupState *state)
{
    InvalidateRect(GetDlgItem(dialog, SETUP_ID_PARTS), 0, FALSE);
    show_room(dialog, state);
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
    show_choice(dialog, state);
    show_part(dialog, state);
}

/* What the box says of its selected package, and of another's need of it. */
static void show_package(HWND dialog)
{
    const SetupPackageList *packages = &box_state->media.packages;
    DWORD index = selected_part(dialog);
    uint32_t needed_by = setup_packages_needed_by(packages, index);
    char count[COUNT_TEXT_SIZE];

    show_about(dialog, box_state, packages->packages[index].name);
    count_text(box_state, box_group, count);
    if (needed_by != SETUP_PACKAGE_NONE) {
        wsprintfA(count + lstrlenA(count), "; %s needs this one",
                  packages->packages[needed_by].title);
    }
    SetDlgItemTextA(dialog, SETUP_ID_COUNT, count);
}

static void init_box(HWND dialog)
{
    const SetupPackageList *packages = &box_state->media.packages;
    HWND list = GetDlgItem(dialog, SETUP_ID_PARTS);
    RECT wizard;

    GetWindowRect(box_state->wizard, &wizard);
    SetWindowPos(dialog, 0, wizard.left > BOX_ASIDE ? wizard.left - BOX_ASIDE : 0, wizard.top, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER);
    setup_checklist_start(list);
    for (DWORD i = 0; i < packages->count; i++) {
        if (packages->packages[i].group == box_group) {
            add_row(list, packages->packages[i].title, i);
        }
    }
    SendMessageA(list, LB_SETCURSEL, 0, 0);
    show_room(dialog, box_state);
    show_package(dialog);
}

static void draw_package(const DRAWITEMSTRUCT *item)
{
    const SetupPackageList *packages = &box_state->media.packages;
    char size[ROOM_TEXT_SIZE];
    SetupGroup group;
    SetupRow row = {setup_packages_installs(packages, item->itemData) ? SetupChoiceAll
                                                                      : SetupChoiceNone,
                    0, size};

    if (setup_packages_group(box_state->media.freedos, box_state->media.freedos_length, box_group,
                             &group)) {
        row.picture = group.key;
    }
    package_size_text(setup_packages_room(packages->packages[item->itemData].files,
                                          box_state->disk.cluster_bytes),
                      size);
    setup_checklist_draw(box_state->instance, item, &row);
}

static void box_command(HWND dialog, WORD id, WORD notice)
{
    SetupPackageList *packages = &box_state->media.packages;

    if (id == IDOK || id == IDCANCEL) {
        EndDialog(dialog, id);
    } else if (id == SETUP_ID_PARTS && notice == SETUP_LBN_CHECK) {
        DWORD index = selected_part(dialog);

        packages->packages[index].chosen = !setup_packages_installs(packages, index);
        show_choice(dialog, box_state);
        show_package(dialog);
    } else if (id == SETUP_ID_PARTS && notice == LBN_SELCHANGE) {
        show_package(dialog);
    }
}

static BOOL WINAPI box_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_INITDIALOG:
        init_box(dialog);
        /* The keyboard's focus goes to the list, the first control that takes it. */
        return TRUE;
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = SETUP_ROW_HEIGHT;
        return TRUE;
    case WM_DRAWITEM:
        draw_package((const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_COMMAND:
        box_command(dialog, LOWORD(wparam), HIWORD(wparam));
        return TRUE;
    default:
        return FALSE;
    }
}

/* The packages of the row's group, one by one; Cancel leaves them as they were. */
static void open_box(HWND dialog, SetupState *state)
{
    DWORD part = selected_part(dialog);
    SetupGroup group;

    if (part == ROW_SOURCES ||
        !setup_packages_group(state->media.freedos, state->media.freedos_length, part, &group)) {
        return;
    }
    box_state = state;
    box_group = part;
    setup_packages_keep(&state->media.packages);
    setup_say(group.name);
    if (DialogBoxIndirectParamA(state->instance, box_template(group.name), dialog, box_proc, 0) !=
        IDOK) {
        setup_packages_put_back(&state->media.packages);
    }
    show_choice(dialog, state);
    show_part(dialog, state);
    /* From the button to the list: Enter is Next again. */
    SendMessageA(dialog, WM_NEXTDLGCTL, (WPARAM) GetDlgItem(dialog, SETUP_ID_PARTS), TRUE);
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
        if (LOWORD(wparam) == SETUP_ID_DETAILS) {
            open_box(dialog, state);
            return TRUE;
        }
        if (LOWORD(wparam) != SETUP_ID_PARTS) {
            return FALSE;
        }
        if (HIWORD(wparam) == SETUP_LBN_CHECK) {
            change_part(dialog, state);
        } else if (HIWORD(wparam) == LBN_SELCHANGE) {
            show_part(dialog, state);
        } else if (HIWORD(wparam) == LBN_DBLCLK) {
            open_box(dialog, state);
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
