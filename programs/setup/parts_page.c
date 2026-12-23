/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "parts_page.h"

#include "checklist.h"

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

/* The value of the list's row for the sources, which are no group, and of no row at all. */
#define ROW_SOURCES 0xFFFFFFFEU
#define ROW_NONE 0xFFFFFFFFU
#define SOURCES_PICTURE "SOURCES"
#define SOURCES_ABOUT "The source code of the programs chosen."
#define NOTHING_ABOUT "Setup finds nothing there that Forever95 can use."
#define ROOM_TEXT_SIZE 24
#define COUNT_TEXT_SIZE 96

/* The pages' controls, all shown and hidden together. */
static const WORD controls[] = {SETUP_ID_PARTS_TEXT,  SETUP_ID_PARTS,      SETUP_ID_NEEDED_LABEL,
                                SETUP_ID_NEEDED,      SETUP_ID_FREE_LABEL, SETUP_ID_FREE,
                                SETUP_ID_ABOUT_FRAME, SETUP_ID_ABOUT,      SETUP_ID_COUNT,
                                SETUP_ID_DETAILS};

/* What the page shown lists, and which of its groups the box is on. */
static SetupState *page_state;
static const SetupPartsKind *page_kind;
static SetupPackageList *page_parts;
static WORD box_words[BOX_WORDS];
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

void setup_parts_page_items(SetupTemplate *template)
{
    setup_template_item(template, SS_LEFT, PAGE_LEFT, TEXT_ROW, PAGE_WIDTH, TEXT_HEIGHT,
                        SETUP_ID_PARTS_TEXT, SETUP_CLASS_STATIC, "");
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
                        SETUP_CLASS_STATIC, page_kind->box_text(box_group));
    setup_template_item(&template, SS_LEFT, BOX_LEFT, BOX_LIST_ROW - 10, BOX_INNER, 8,
                        SETUP_ID_PARTS_TEXT, SETUP_CLASS_STATIC, "&Components:");
    setup_template_item(&template, SETUP_CHECKLIST_STYLE | (page_kind->sorted ? LBS_SORT : 0),
                        BOX_LEFT, BOX_LIST_ROW, BOX_INNER, BOX_LIST_HEIGHT, SETUP_ID_PARTS,
                        SETUP_CLASS_LISTBOX, "");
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

/* What files take: a group's in MB; a part's, which may be small, as "374 KB" below one. */
static void files_text(SetupPackageSize files, BOOL group, char *text)
{
    DWORD kilobytes = setup_packages_room(files, page_state->disk.cluster_bytes);

    if (files.count == 0) {
        text[0] = '\0';
    } else if (group || kilobytes >= 1024) {
        size_text(kilobytes, text);
    } else {
        wsprintfA(text, "%lu KB", kilobytes);
    }
}

static void show_room(HWND dialog)
{
    char text[ROOM_TEXT_SIZE];

    size_text(page_kind->room(page_state), text);
    SetDlgItemTextA(dialog, SETUP_ID_NEEDED, text);
    size_text(page_state->disk.free_kb, text);
    SetDlgItemTextA(dialog, SETUP_ID_FREE, text);
}

static void add_row(HWND list, const char *name, DWORD value)
{
    LRESULT row = SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) name);

    SendMessageA(list, LB_SETITEMDATA, (WPARAM) row, (LPARAM) value);
}

/* What the selected row stands for: a group or the sources, and in the box a part. */
static DWORD selected_part(HWND dialog)
{
    LRESULT row = SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETCURSEL, 0, 0);

    if (row == LB_ERR) {
        return ROW_NONE;
    }

    return (DWORD) SendDlgItemMessageA(dialog, SETUP_ID_PARTS, LB_GETITEMDATA, (WPARAM) row, 0);
}

static void show_about(HWND dialog, DWORD group, DWORD part)
{
    char about[SETUP_ABOUT_SIZE];

    page_kind->about(page_state, group, part, about);
    SetDlgItemTextA(dialog, SETUP_ID_ABOUT, about);
}

static void count_text(DWORD group, char *text)
{
    uint32_t all;
    uint32_t installed = setup_packages_installed(page_parts, group, &all);

    wsprintfA(text, "%lu of %lu chosen", (DWORD) installed, (DWORD) all);
}

static void show_part(HWND dialog)
{
    DWORD part = selected_part(dialog);
    char count[COUNT_TEXT_SIZE] = "";

    if (part == ROW_NONE) {
        SetDlgItemTextA(dialog, SETUP_ID_ABOUT, NOTHING_ABOUT);
    } else if (part == ROW_SOURCES) {
        SetDlgItemTextA(dialog, SETUP_ID_ABOUT, SOURCES_ABOUT);
    } else {
        show_about(dialog, part, SETUP_PACKAGE_NONE);
        count_text(part, count);
    }
    SetDlgItemTextA(dialog, SETUP_ID_COUNT, count);
    EnableWindow(GetDlgItem(dialog, SETUP_ID_DETAILS), part != ROW_NONE && part != ROW_SOURCES);
}

void setup_parts_page_start(HWND dialog)
{
    setup_checklist_start(GetDlgItem(dialog, SETUP_ID_PARTS));
}

/* The groups that have parts, in their order, and the sources last where the page has them. */
static void fill_page(HWND dialog)
{
    HWND list = GetDlgItem(dialog, SETUP_ID_PARTS);
    SetupGroup group;

    SetDlgItemTextA(dialog, SETUP_ID_PARTS_TEXT, page_kind->text(page_state));
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    for (DWORD at = 0; page_kind->group(page_state, at, &group); at++) {
        uint32_t all;

        setup_packages_installed(page_parts, at, &all);
        if (all > 0) {
            add_row(list, group.name, at);
        }
    }
    if (page_kind->sources != 0) {
        add_row(list, page_kind->sources, ROW_SOURCES);
    }
    SendMessageA(list, LB_SETCURSEL, 0, 0);
    show_part(dialog);
    show_room(dialog);
}

void setup_parts_page_show(HWND dialog, SetupState *state, const SetupPartsKind *kind)
{
    page_state = state;
    page_kind = kind;
    if (kind != 0) {
        page_parts = kind->parts(state);
        fill_page(dialog);
    }
    for (DWORD i = 0; i < sizeof(controls) / sizeof(controls[0]); i++) {
        ShowWindow(GetDlgItem(dialog, controls[i]), kind != 0 ? SW_SHOW : SW_HIDE);
    }
}

static void draw_part(const DRAWITEMSTRUCT *item)
{
    const SetupMedia *media = &page_state->media;
    DWORD cluster = page_state->disk.cluster_bytes;
    SetupRow row = {SetupChoiceNone, SOURCES_PICTURE, 0};
    char size[ROOM_TEXT_SIZE];
    SetupGroup group;

    if (item->itemData == ROW_SOURCES) {
        row.choice = page_state->sources ? SetupChoiceAll : SetupChoiceNone;
        size_text(setup_media_room(media, TRUE, cluster) - setup_media_room(media, FALSE, cluster),
                  size);
    } else {
        row.choice = setup_packages_choice(page_parts, item->itemData);
        row.picture = page_kind->group(page_state, item->itemData, &group) ? group.key : 0;
        files_text(page_kind->group_size(page_state, item->itemData), TRUE, size);
    }
    row.size = size;
    setup_checklist_draw(page_state->instance, item, &row);
}

/* The list and what is said below it, after a choice. */
static void show_choice(HWND dialog)
{
    InvalidateRect(GetDlgItem(dialog, SETUP_ID_PARTS), 0, FALSE);
    show_room(dialog);
}

/* The row's part taken whole, or left out if it was. */
static void change_part(HWND dialog)
{
    DWORD part = selected_part(dialog);

    if (part == ROW_NONE) {
        return;
    }
    if (part == ROW_SOURCES) {
        page_state->sources = !page_state->sources;
    } else {
        setup_packages_choose(page_parts, part,
                              setup_packages_choice(page_parts, part) != SetupChoiceAll);
    }
    show_choice(dialog);
    show_part(dialog);
}

/* What the box says of its selected part, and of another's need of it. */
static void show_single(HWND dialog)
{
    DWORD index = selected_part(dialog);
    uint32_t needed_by = setup_packages_needed_by(page_parts, index);
    char count[COUNT_TEXT_SIZE];

    show_about(dialog, box_group, index);
    count_text(box_group, count);
    if (needed_by != SETUP_PACKAGE_NONE) {
        wsprintfA(count + lstrlenA(count), "; %s needs this one",
                  page_parts->packages[needed_by].title);
    }
    SetDlgItemTextA(dialog, SETUP_ID_COUNT, count);
}

static void init_box(HWND dialog)
{
    HWND list = GetDlgItem(dialog, SETUP_ID_PARTS);
    RECT wizard;

    GetWindowRect(page_state->wizard, &wizard);
    SetWindowPos(dialog, 0, wizard.left > BOX_ASIDE ? wizard.left - BOX_ASIDE : 0, wizard.top, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER);
    setup_checklist_start(list);
    for (DWORD i = 0; i < page_parts->count; i++) {
        if (page_parts->packages[i].group == box_group) {
            add_row(list, page_parts->packages[i].title, i);
        }
    }
    SendMessageA(list, LB_SETCURSEL, 0, 0);
    show_room(dialog);
    show_single(dialog);
}

static void draw_single(const DRAWITEMSTRUCT *item)
{
    const SetupPackage *part = &page_parts->packages[item->itemData];
    char size[ROOM_TEXT_SIZE];
    SetupGroup group;
    SetupRow row = {setup_packages_installs(page_parts, item->itemData) ? SetupChoiceAll
                                                                        : SetupChoiceNone,
                    0, size};

    if (page_kind->own_pictures) {
        row.picture = part->name;
    } else if (page_kind->group(page_state, box_group, &group)) {
        row.picture = group.key;
    }
    files_text(part->files, FALSE, size);
    setup_checklist_draw(page_state->instance, item, &row);
}

static void box_command(HWND dialog, WORD id, WORD notice)
{
    if (id == IDOK || id == IDCANCEL) {
        EndDialog(dialog, id);
    } else if (id == SETUP_ID_PARTS && notice == SETUP_LBN_CHECK) {
        DWORD index = selected_part(dialog);

        page_parts->packages[index].chosen = !setup_packages_installs(page_parts, index);
        show_choice(dialog);
        show_single(dialog);
    } else if (id == SETUP_ID_PARTS && notice == LBN_SELCHANGE) {
        show_single(dialog);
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
        draw_single((const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_COMMAND:
        box_command(dialog, LOWORD(wparam), HIWORD(wparam));
        return TRUE;
    default:
        return FALSE;
    }
}

/* The parts of the row's group, one by one; Cancel leaves them as they were. */
static void open_box(HWND dialog)
{
    DWORD part = selected_part(dialog);
    SetupGroup group;

    if (part == ROW_SOURCES || !page_kind->group(page_state, part, &group)) {
        return;
    }
    box_group = part;
    setup_packages_keep(page_parts);
    setup_say(group.name);
    if (DialogBoxIndirectParamA(page_state->instance, box_template(group.name), dialog, box_proc,
                                0) != IDOK) {
        setup_packages_put_back(page_parts);
    }
    show_choice(dialog);
    show_part(dialog);
    /* From the button to the list: Enter is Next again. */
    SendMessageA(dialog, WM_NEXTDLGCTL, (WPARAM) GetDlgItem(dialog, SETUP_ID_PARTS), TRUE);
}

BOOL setup_parts_page_message(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    /* The list asks for its rows' height as it is made, before any page is shown. */
    if (message == WM_MEASUREITEM) {
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = SETUP_ROW_HEIGHT;
        return TRUE;
    }
    if (page_kind == 0) {
        return FALSE;
    }
    switch (message) {
    case WM_DRAWITEM:
        draw_part((const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) == SETUP_ID_DETAILS) {
            open_box(dialog);
            return TRUE;
        }
        if (LOWORD(wparam) != SETUP_ID_PARTS) {
            return FALSE;
        }
        if (HIWORD(wparam) == SETUP_LBN_CHECK) {
            change_part(dialog);
        } else if (HIWORD(wparam) == LBN_SELCHANGE) {
            show_part(dialog);
        } else if (HIWORD(wparam) == LBN_DBLCLK) {
            open_box(dialog);
        }
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL setup_parts_page_fits(void)
{
    return page_kind->room(page_state) <= page_state->disk.free_kb;
}
