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
 * The Setup Wizard's pages over Setup's screen, beside its sidebar of steps
 * (background.c), as Windows 98's Setup showed its own: the page's heading
 * and text, an etched line, then Back, Next and Cancel (ADR-455, ADR-600).
 * One dialog holds every page's controls, and a page shows its own. Its
 * template is made here, in memory, as INIT's are.
 *
 * On a PC started from Setup's own CD two pages come before Windows'
 * programs (ADR-603): the hard disk's, which says what Setup makes of it or
 * why it leaves it alone, and FreeDOS's, with its packages in groups by what
 * they are for, as Windows 98's Select Components had its own. Nothing is
 * written to the disk before the copying page.
 */

#include "f95setup.h"
#include "look.h"
#include "packages.h"

/* The atoms of the system classes the template names. */
#define CLASS_BUTTON 0x0080
#define CLASS_EDIT 0x0081
#define CLASS_STATIC 0x0082

#define TEMPLATE_WORDS 4096
#define WIZARD_WIDTH 230
#define WIZARD_HEIGHT 195
#define PAGE_LEFT 10
#define PAGE_WIDTH 210
/* The buttons, right-aligned: Back against Next, then a gap before Cancel. */
#define BUTTON_WIDTH 50
#define CANCEL_LEFT (WIZARD_WIDTH - 7 - BUTTON_WIDTH)
#define NEXT_LEFT (CANCEL_LEFT - 12 - BUTTON_WIDTH)
#define BACK_LEFT (NEXT_LEFT - BUTTON_WIDTH)
/* The heading in bold, a size above the text's. */
#define HEADING_HEIGHT 16

static const char *const source_texts[SetupSourceCount] = {
    "&None: Forever95's own programs only",
    "The &Windows on drive C: (C:\\WINDOWS)",
    "A Windows 95 CD, or a &folder of its cabinets:",
    "An old installation on the &second disk (D:\\WINDOWS)",
};

/* Each source's place on its page; the cabinets' folder below their button. */
static const WORD source_rows[SetupSourceCount] = {78, 92, 106, 136};
#define CABINET_PATH_ROW 120

/* FreeDOS's groups, a row each under the page's text, their sizes at the page's right. */
#define GROUPS_ROW 60
#define GROUP_HEIGHT 12
#define SIZE_WIDTH 44
#define SOURCES_ROW (GROUPS_ROW + SETUP_GROUPS_MOST * GROUP_HEIGHT + 4)
#define ROOM_ROW 152
/* What Forever95 writes besides Setup, and Windows' programs when they are taken. */
#define ROOM_SPARE_KB 10240UL
#define TEXT_SIZE 640

/* A copy of a Windows 95 CD's cabinets on C:, where an OEM's copy of the CD is. */
#define CABINETS_FOLDER "C:\\WIN95"
#define TITLE "Forever95 Setup"

/* The pages up to the copying, in the order Next takes them. */
static const setup_page_t cd_pages[] = {SetupPageWelcome, SetupPageDisk, SetupPageFreedos,
                                        SetupPageSource, SetupPageCopying};
static const setup_page_t dos_pages[] = {SetupPageWelcome, SetupPageSource, SetupPageCopying};

static WORD template_words[TEMPLATE_WORDS];
static SetupState *wizard_state;

static WORD *put_word(WORD *at, WORD value)
{
    *at = value;

    return at + 1;
}

static WORD *put_dword(WORD *at, DWORD value)
{
    at = put_word(at, (WORD) (value & 0xFFFF));

    return put_word(at, (WORD) (value >> 16));
}

/* A template's text is Unicode; nothing here is past ASCII. */
static WORD *put_text(WORD *at, const char *text)
{
    while (*text != '\0') {
        at = put_word(at, (WORD) (unsigned char) *text++);
    }

    return put_word(at, 0);
}

static WORD *put_item(WORD *at, DWORD style, WORD x, WORD y, WORD cx, WORD cy, WORD id,
                      WORD class_atom, const char *text)
{
    if (((at - template_words) & 1) != 0) {
        at = put_word(at, 0);
    }
    at = put_dword(at, WS_CHILD | WS_VISIBLE | style);
    at = put_dword(at, 0);
    at = put_word(at, x);
    at = put_word(at, y);
    at = put_word(at, cx);
    at = put_word(at, cy);
    at = put_word(at, id);
    at = put_word(at, 0xFFFF);
    at = put_word(at, class_atom);
    at = put_text(at, text);

    return put_word(at, 0);
}

static const void *make_template(void)
{
    WORD *at = template_words;
    WORD *count;
    WORD items = 0;

    /* Not DS_CENTER: the wizard goes beside the sidebar, placed at WM_INITDIALOG. */
    at = put_dword(at, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT);
    at = put_dword(at, 0);
    count = at;
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_word(at, WIZARD_WIDTH);
    at = put_word(at, WIZARD_HEIGHT);
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_text(at, "Forever95 Setup Wizard");
    at = put_word(at, 8);
    at = put_text(at, "MS Sans Serif");

    at = put_item(at, SS_LEFT, PAGE_LEFT, 7, PAGE_WIDTH, 14, SETUP_ID_HEADING, CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_LEFT, PAGE_LEFT, 26, PAGE_WIDTH, 48, SETUP_ID_TEXT, CLASS_STATIC, "");
    items++;
    for (WORD source = 0; source < SetupSourceCount; source++) {
        at = put_item(at, BS_AUTORADIOBUTTON | WS_TABSTOP | (source == 0 ? WS_GROUP : 0),
                      PAGE_LEFT + 4, source_rows[source], PAGE_WIDTH - 4, 12,
                      (WORD) (SETUP_ID_SOURCE_FIRST + source), CLASS_BUTTON, source_texts[source]);
        items++;
    }
    /* The folder Setup found, which leaving the page reads back. */
    at = put_item(at, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, PAGE_LEFT + 16, CABINET_PATH_ROW,
                  PAGE_WIDTH - 16, 12, SETUP_ID_CABINET_PATH, CLASS_EDIT, wizard_state->cabinets);
    items++;
    at = put_item(at, SS_LEFT | SS_NOPREFIX, PAGE_LEFT, 26, PAGE_WIDTH, 136, SETUP_ID_LONG_TEXT,
                  CLASS_STATIC, "");
    items++;
    /* FreeDOS's groups are named once the CD's list is read; the sources' box comes after them. */
    for (WORD group = 0; group <= SETUP_GROUPS_MOST; group++) {
        WORD row = group < SETUP_GROUPS_MOST ? (WORD) (GROUPS_ROW + group * GROUP_HEIGHT)
                                             : (WORD) SOURCES_ROW;

        at = put_item(at, BS_AUTOCHECKBOX | WS_TABSTOP | (group == 0 ? WS_GROUP : 0), PAGE_LEFT + 4,
                      row, PAGE_WIDTH - SIZE_WIDTH - 8, GROUP_HEIGHT,
                      (WORD) (SETUP_ID_GROUP_FIRST + group), CLASS_BUTTON,
                      group < SETUP_GROUPS_MOST ? "" : "FreeDOS's &source code");
        items++;
        at = put_item(at, SS_RIGHT, PAGE_LEFT + PAGE_WIDTH - SIZE_WIDTH, (WORD) (row + 2),
                      SIZE_WIDTH, 9, (WORD) (SETUP_ID_GROUP_SIZE_FIRST + group), CLASS_STATIC, "");
        items++;
    }
    at = put_item(at, SS_LEFT, PAGE_LEFT, ROOM_ROW, PAGE_WIDTH, 9, SETUP_ID_ROOM, CLASS_STATIC, "");
    items++;
    /* The progress bar is made at WM_INITDIALOG over this, a class of this program's own. */
    at = put_item(at, SS_LEFT, PAGE_LEFT, 84, PAGE_WIDTH, 10, SETUP_ID_PROGRESS, CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_LEFT | SS_NOPREFIX, PAGE_LEFT, 100, PAGE_WIDTH, 10, SETUP_ID_FILE,
                  CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_ETCHEDHORZ, 7, 168, WIZARD_WIDTH - 14, 1, SETUP_ID_LINE, CLASS_STATIC, "");
    items++;
    at = put_item(at, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, BACK_LEFT, 175, BUTTON_WIDTH, 14,
                  SETUP_ID_BACK, CLASS_BUTTON, "< &Back");
    items++;
    at = put_item(at, BS_DEFPUSHBUTTON | WS_TABSTOP, NEXT_LEFT, 175, BUTTON_WIDTH, 14,
                  SETUP_ID_NEXT, CLASS_BUTTON, "&Next >");
    items++;
    at = put_item(at, BS_PUSHBUTTON | WS_TABSTOP, CANCEL_LEFT, 175, BUTTON_WIDTH, 14,
                  SETUP_ID_CANCEL, CLASS_BUTTON, "Cancel");
    items++;
    *count = items;

    return template_words;
}

static void show(HWND dialog, int id, BOOL shown)
{
    ShowWindow(GetDlgItem(dialog, id), shown ? SW_SHOW : SW_HIDE);
}

/* What Setup makes of the PC's hard disk, or why it leaves it alone. */
static void disk_text(const SetupDisk *disk, char *text)
{
    DWORD megabytes = disk->sectors / 2048;

    switch (disk->target) {
    case SetupTargetEmpty:
        wsprintfA(text,
                  "This computer has a hard disk of %lu MB with no partitions on it.\n\n"
                  "Setup makes one partition of the whole disk, formats it, and installs FreeDOS "
                  "and Forever95 on it, as drive C:. Anything the disk may still hold is lost.\n\n"
                  "Nothing is written to the disk yet. Setup asks you again before it is.",
                  megabytes);
        break;
    case SetupTargetVolume:
        wsprintfA(text,
                  "This computer has a hard disk of %lu MB with one partition, drive C:, and no "
                  "system on it.\n\nSetup installs FreeDOS and Forever95 on it, and makes the "
                  "computer start from it. The files it holds stay as they are; the boot sectors "
                  "Setup replaces are kept in C:\\F95OLD.",
                  megabytes);
        break;
    case SetupTargetSystem:
        wsprintfA(text,
                  "This computer's hard disk has a system on it already (%s), so Setup leaves the "
                  "disk as it is.\n\nTo install Forever95 beside a DOS or Windows 95, start the "
                  "computer from the hard disk, and at its DOS prompt run SETUP from this CD.",
                  disk->system);
        break;
    case SetupTargetOther:
        lstrcpyA(text, "This computer's hard disk has several partitions, or one that is not a FAT "
                       "partition, so Setup leaves the disk as it is.\n\nSetup uses a disk with no "
                       "partitions on it, or with one FAT partition and nothing else.");
        break;
    case SetupTargetUnread:
        lstrcpyA(text,
                 "This computer's hard disk has a FAT partition that Forever95 cannot read, or "
                 "that is not formatted, so Setup leaves the disk as it is.\n\nFormat the "
                 "partition first, or delete it, then start the computer from this CD again.");
        break;
    case SetupTargetSmall:
        wsprintfA(text,
                  "This computer's hard disk, of %lu MB, is too small. FreeDOS and Forever95 need "
                  "a disk of %lu MB or more.",
                  megabytes, (DWORD) SETUP_TARGET_LEAST / 2048);
        break;
    default:
        lstrcpyA(text,
                 "Setup found no hard disk that Forever95 can use.\n\nForever95 works with IDE "
                 "hard disks. Where the disk is on a SATA controller, the computer's BIOS setup "
                 "may have a setting that shows it as an IDE disk.");
        break;
    }
}

/* A size in KB as "12.3 MB", in tenths rounded up: nothing that takes room shows none. */
static void size_text(DWORD kilobytes, char *text)
{
    DWORD tenths = (kilobytes * 10 + 1023) / 1024;

    wsprintfA(text, "%lu.%lu MB", tenths / 10, tenths % 10);
}

static void read_groups(HWND dialog, SetupState *state)
{
    state->groups = 0;
    for (int group = 0; group < SETUP_GROUPS_MOST; group++) {
        if (IsDlgButtonChecked(dialog, SETUP_ID_GROUP_FIRST + group) == BST_CHECKED) {
            state->groups |= 1UL << group;
        }
    }
    state->sources = IsDlgButtonChecked(dialog, SETUP_ID_SOURCES) == BST_CHECKED;
}

static DWORD room_needed(const SetupState *state)
{
    return setup_media_room(&state->media, state->groups, state->sources,
                            state->disk.cluster_bytes) +
           ROOM_SPARE_KB;
}

/* The page's sizes: the sources' one goes by the groups chosen, and so does the room. */
static void show_room(HWND dialog, SetupState *state)
{
    const SetupMedia *media = &state->media;
    DWORD cluster = state->disk.cluster_bytes;
    char needed[24];
    char there[24];
    char text[96];

    read_groups(dialog, state);
    size_text(setup_media_room(media, state->groups, TRUE, cluster) -
                  setup_media_room(media, state->groups, FALSE, cluster),
              text);
    SetDlgItemTextA(dialog, SETUP_ID_GROUP_SIZE_FIRST + SETUP_GROUPS_MOST, text);
    size_text(room_needed(state), needed);
    size_text(state->disk.free_kb, there);
    wsprintfA(text, "Setup needs %s; drive C: has %s free.", needed, there);
    SetDlgItemTextA(dialog, SETUP_ID_ROOM, text);
}

/* FreeDOS's groups as the CD lists them, all of them chosen at first. */
static void name_groups(HWND dialog, SetupState *state)
{
    const SetupMedia *media = &state->media;
    char name[SETUP_GROUP_NAME];
    char size[24];

    for (int group = 0; group < SETUP_GROUPS_MOST; group++) {
        if (!setup_packages_group(media->packages, media->packages_length, (uint32_t) group,
                                  name)) {
            break;
        }
        SetDlgItemTextA(dialog, SETUP_ID_GROUP_FIRST + group, name);
        CheckDlgButton(dialog, SETUP_ID_GROUP_FIRST + group, BST_CHECKED);
        size_text(setup_packages_room(setup_packages_size(media->packages, media->packages_length,
                                                          (uint32_t) group, false),
                                      state->disk.cluster_bytes),
                  size);
        SetDlgItemTextA(dialog, SETUP_ID_GROUP_SIZE_FIRST + group, size);
        state->groups |= 1UL << group;
    }
}

/* A group's row shows on FreeDOS's page when the CD has the group. */
static void show_groups(HWND dialog, const SetupState *state, BOOL shown)
{
    char name[SETUP_GROUP_NAME];

    for (int group = 0; group < SETUP_GROUPS_MOST; group++) {
        BOOL there =
            shown && setup_packages_group(state->media.packages, state->media.packages_length,
                                          (uint32_t) group, name);

        show(dialog, SETUP_ID_GROUP_FIRST + group, there);
        show(dialog, SETUP_ID_GROUP_SIZE_FIRST + group, there);
    }
    show(dialog, SETUP_ID_SOURCES, shown);
    show(dialog, SETUP_ID_GROUP_SIZE_FIRST + SETUP_GROUPS_MOST, shown);
    show(dialog, SETUP_ID_ROOM, shown);
}

/*
 * The page @p step after the one shown, one before it at -1; the one shown
 * where there is none, as after a disk that Setup leaves alone.
 */
static setup_page_t page_beside(const SetupState *state, int step)
{
    const setup_page_t *pages = state->cd_start ? cd_pages : dos_pages;
    int count = state->cd_start ? (int) (sizeof(cd_pages) / sizeof(cd_pages[0]))
                                : (int) (sizeof(dos_pages) / sizeof(dos_pages[0]));

    if (step > 0 && state->page == SetupPageDisk && !setup_target_usable(state->disk.target)) {
        return state->page;
    }
    for (int page = 0; page < count; page++) {
        if (pages[page] == state->page && page + step >= 0 && page + step < count) {
            return pages[page + step];
        }
    }

    return state->page;
}

/* Whether the user still answers questions: what is asked can be gone back to, or left. */
static BOOL asking(const SetupState *state)
{
    return state->page != SetupPageCopying && state->page != SetupPageFinishing;
}

/* Whether Next has somewhere to go: the button is off where it has not, and Enter finds nothing. */
static BOOL can_go_on(const SetupState *state)
{
    return state->page == SetupPageFinishing || page_beside(state, 1) != state->page;
}

static void show_page(HWND dialog, SetupState *state, setup_page_t page)
{
    static const char *const headings[] = {
        "Welcome to Forever95 Setup", "Your Hard Disk", "FreeDOS Components",
        "Windows' Programs",          "Copying Files",  "Finishing Setup"};
    char composed[TEXT_SIZE];
    const char *text = "";

    state->page = page;
    switch (page) {
    case SetupPageWelcome:
        text = state->cd_start
                   ? "This wizard sets up FreeDOS and Forever95 on your computer. FreeDOS starts "
                     "the computer, and Forever95 runs Windows 95's programs.\n\nClick Next to go "
                     "on."
                   : "This wizard sets up Forever95 on your computer. It can also take Windows "
                     "95's programs from a Windows you have, so that they run on "
                     "Forever95.\n\nClick Next to go on.";
        break;
    case SetupPageDisk:
        disk_text(&state->disk, composed);
        SetDlgItemTextA(dialog, SETUP_ID_LONG_TEXT, composed);
        break;
    case SetupPageFreedos:
        text = "Setup installs FreeDOS, which starts the computer and then Forever95.\n\nChoose "
               "what else of FreeDOS to install:";
        show_room(dialog, state);
        break;
    case SetupPageSource:
        text = state->cd_start
                   ? "Setup can take Windows 95's programs from a Windows 95 CD: Calculator, "
                     "Notepad, Paint, WordPad, the games, the MS-DOS commands and the sounds. It "
                     "asks for the CD when it needs it.\n\nChoose where they come from:"
                   : "Setup can take Windows 95's programs from a Windows you have: Calculator, "
                     "Notepad, Paint, WordPad, the games, the MS-DOS commands and the sounds, all "
                     "those it finds that Forever95 runs.\n\nChoose where they come from:";
        break;
    case SetupPageCopying:
        text = state->cd_start ? "Setup is installing FreeDOS and Forever95 on your computer. This "
                                 "may take several minutes."
                               : "Setup is setting up Forever95 on your computer. This may take a "
                                 "few minutes.";
        break;
    case SetupPageFinishing:
        if (!state->succeeded) {
            text = state->failure != 0 ? state->failure : "Setup could not finish.";
        } else if (state->cd_start) {
            text = "Setup has installed FreeDOS and Forever95 on your computer.\n\nTake the CD out "
                   "of the drive, then click Finish: Setup restarts your computer, and it starts "
                   "from its hard disk.";
        } else if (state->first_start) {
            text = "Setup has set up Forever95 on your computer.\n\nWhen you click Finish, Setup "
                   "restarts your computer, and Forever95 starts.";
        } else {
            text = "Setup has finished.\n\nClick Finish to close Setup.";
        }
        break;
    }
    SetDlgItemTextA(dialog, SETUP_ID_HEADING, headings[page]);
    SetDlgItemTextA(dialog, SETUP_ID_TEXT, text);
    show(dialog, SETUP_ID_TEXT, page != SetupPageDisk);
    show(dialog, SETUP_ID_LONG_TEXT, page == SetupPageDisk);
    show_groups(dialog, state, page == SetupPageFreedos);
    for (int source = 0; source < SetupSourceCount; source++) {
        show(dialog, SETUP_ID_SOURCE_FIRST + source, page == SetupPageSource);
    }
    show(dialog, SETUP_ID_CABINET_PATH, page == SetupPageSource);
    show(dialog, SETUP_ID_PROGRESS, page == SetupPageCopying);
    show(dialog, SETUP_ID_FILE, page == SetupPageCopying);
    SetDlgItemTextA(dialog, SETUP_ID_NEXT, page == SetupPageFinishing ? "Finish" : "&Next >");
    EnableWindow(GetDlgItem(dialog, SETUP_ID_BACK), asking(state) && page != SetupPageWelcome);
    EnableWindow(GetDlgItem(dialog, SETUP_ID_NEXT), can_go_on(state));
    EnableWindow(GetDlgItem(dialog, SETUP_ID_CANCEL), asking(state));
    if (page != SetupPageCopying) {
        SetFocus(GetDlgItem(dialog, can_go_on(state) ? SETUP_ID_NEXT : SETUP_ID_CANCEL));
    }
    setup_background_step(page == SetupPageCopying     ? SetupStepCopying
                          : page == SetupPageFinishing ? SetupStepFinishing
                                                       : SetupStepCollecting);
    setup_say(headings[page]);
}

/*
 * An empty disk has nothing to lose that Setup can see, but it is written
 * over all the same: the answer asked for is not the one Enter gives.
 */
static BOOL confirm_format(HWND dialog, const SetupState *state)
{
    char text[TEXT_SIZE];

    if (!state->cd_start || state->disk.target != SetupTargetEmpty) {
        return TRUE;
    }
    wsprintfA(text,
              "Setup now makes one partition of this computer's hard disk, of %lu MB, and formats "
              "it. Anything the disk may still hold is lost.\n\nFormat the hard disk?",
              state->disk.sectors / 2048);
    setup_say("Format the hard disk?");

    return MessageBoxA(dialog, text, TITLE, MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) == IDYES;
}

static void start_copying(HWND dialog, SetupState *state)
{
    HANDLE thread;
    DWORD id;

    state->source = SetupSourceNone;
    for (int source = 0; source < SetupSourceCount; source++) {
        if (IsDlgButtonChecked(dialog, SETUP_ID_SOURCE_FIRST + source) == BST_CHECKED) {
            state->source = (setup_source_t) source;
        }
    }
    GetDlgItemTextA(dialog, SETUP_ID_CABINET_PATH, state->cabinets, SETUP_PATH_SIZE);
    /* The plan is the work's first step: until it tells its total, the folders are all. */
    state->step = 0;
    state->steps_total =
        setup_install_steps(state) + (state->cd_start ? setup_media_steps(state) : 0);
    state->copy_started = GetTickCount();
    SendDlgItemMessageA(dialog, SETUP_ID_PROGRESS, SETUP_PROGRESS_SET, 0,
                        (LPARAM) state->steps_total);
    show_page(dialog, state, SetupPageCopying);
    thread = CreateThread(0, 0, setup_install_thread, state, 0, &id);
    if (thread == 0) {
        state->succeeded = FALSE;
        state->failure = "Setup could not start copying.";
        show_page(dialog, state, SetupPageFinishing);
        return;
    }
    CloseHandle(thread);
}

static BOOL confirm_quit(HWND dialog, const SetupState *state)
{
    const char *question = "Quit Setup?";

    if (state->cd_start) {
        question = "Setup has changed nothing on this computer. It restarts when you quit Setup: "
                   "take the CD out of the drive for it to start as it did before.\n\nQuit Setup?";
    } else if (state->first_start) {
        question = "Forever95 is set up, but Setup has not taken Windows' programs. You can run "
                   "Setup again later: type f95setup in Run on the Start menu.\n\nQuit Setup?";
    }

    setup_say("Quit Setup?");

    return MessageBoxA(dialog, question, TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES;
}

/* Over the placeholder the template leaves for it, the same size. */
static void make_progress(HWND dialog, SetupState *state)
{
    HWND placeholder = GetDlgItem(dialog, SETUP_ID_PROGRESS);
    RECT place;

    GetWindowRect(placeholder, &place);
    MapWindowPoints(0, dialog, (POINT *) &place, 2);
    DestroyWindow(placeholder);
    CreateWindowExA(0, SETUP_PROGRESS_CLASS, "", WS_CHILD, place.left, place.top,
                    place.right - place.left, place.bottom - place.top, dialog,
                    (HMENU) SETUP_ID_PROGRESS, state->instance, 0);
}

static void init_wizard(HWND dialog, SetupState *state)
{
    RECT frame;
    SetupLookPlace place;

    state->wizard = dialog;
    GetWindowRect(dialog, &frame);
    place = setup_look_place(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
                             frame.right - frame.left, frame.bottom - frame.top);
    SetWindowPos(dialog, 0, place.x, place.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    state->heading_font = CreateFontA(-HEADING_HEIGHT, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      ANSI_CHARSET, 0, 0, 0, 0, "MS Sans Serif");
    SendDlgItemMessageA(dialog, SETUP_ID_HEADING, WM_SETFONT, (WPARAM) state->heading_font, 0);
    make_progress(dialog, state);
    CheckRadioButton(dialog, SETUP_ID_SOURCE_FIRST, SETUP_ID_SOURCE_FIRST + SetupSourceCount - 1,
                     SETUP_ID_SOURCE_FIRST + state->source);
    for (int source = 0; source < SetupSourceCount; source++) {
        EnableWindow(GetDlgItem(dialog, SETUP_ID_SOURCE_FIRST + source), state->found[source]);
    }
    if (state->cd_start) {
        name_groups(dialog, state);
    }
    show_page(dialog, state, SetupPageWelcome);
}

static void next(HWND dialog, SetupState *state)
{
    if (state->page == SetupPageFinishing) {
        EndDialog(dialog, SETUP_ID_NEXT);
        return;
    }
    if (state->page == SetupPageFreedos && room_needed(state) > state->disk.free_kb) {
        setup_say("Drive C: has not enough room");
        MessageBoxA(dialog,
                    "Drive C: has not enough room for all of this. Clear the check boxes of what "
                    "you can do without, then click Next.",
                    TITLE, MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    if (page_beside(state, 1) != SetupPageCopying) {
        show_page(dialog, state, page_beside(state, 1));
    } else if (confirm_format(dialog, state)) {
        start_copying(dialog, state);
    }
}

static void command(HWND dialog, SetupState *state, WORD id)
{
    switch (id) {
    case SETUP_ID_NEXT:
        /* Enter answers Next even where it is off, while the copying goes on. */
        if (can_go_on(state)) {
            next(dialog, state);
        }
        break;
    case SETUP_ID_BACK:
        if (asking(state)) {
            show_page(dialog, state, page_beside(state, -1));
        }
        break;
    case SETUP_ID_CANCEL:
        /* Copying cannot be stopped halfway: its Cancel is off, and Escape does nothing. */
        if (asking(state) && confirm_quit(dialog, state)) {
            EndDialog(dialog, SETUP_ID_CANCEL);
        }
        break;
    default:
        if (state->page == SetupPageFreedos && id >= SETUP_ID_GROUP_FIRST &&
            id <= SETUP_ID_SOURCES) {
            show_room(dialog, state);
        }
        break;
    }
}

/* A folder with at least one cabinet in it. */
static BOOL has_cabinets(const char *folder)
{
    char pattern[SETUP_PATH_SIZE];
    WIN32_FIND_DATAA found;
    HANDLE search;

    if (lstrlenA(folder) + sizeof("\\*.CAB") > SETUP_PATH_SIZE) {
        return FALSE;
    }
    lstrcpyA(pattern, folder);
    lstrcatA(pattern, "\\*.CAB");
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FindClose(search);

    return TRUE;
}

/*
 * The Windows 95 CD asked for while its folder is not there: with one CD-ROM
 * drive, Setup's own CD has been in it until now. FALSE when the user goes on
 * without it.
 */
static BOOL ask_for_cabinets(HWND dialog, const SetupState *state)
{
    char root[4] = {state->cabinets[0], ':', '\\', '\0'};
    char text[TEXT_SIZE];

    while (!has_cabinets(state->cabinets)) {
        if (GetDriveTypeA(root) == DRIVE_CDROM) {
            wsprintfA(text,
                      "FreeDOS and Forever95 are installed. For Windows' programs, take the Setup "
                      "CD out of drive %c:, put the Windows 95 CD in, then click OK.\n\nTo go on "
                      "without them, click Cancel.",
                      state->cabinets[0]);
        } else {
            wsprintfA(text,
                      "FreeDOS and Forever95 are installed. There are no Windows 95 cabinets in "
                      "%s.\n\nTo look there again, click OK. To go on without Windows' programs, "
                      "click Cancel.",
                      state->cabinets);
        }
        setup_say("Where are the Windows 95 cabinets?");
        if (MessageBoxA(dialog, text, TITLE, MB_OKCANCEL | MB_ICONEXCLAMATION) != IDOK) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL WINAPI wizard_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    SetupState *state = wizard_state;

    switch (message) {
    case WM_INITDIALOG:
        init_wizard(dialog, state);
        return FALSE;
    case WM_COMMAND:
        command(dialog, state, (WORD) (wparam & 0xFFFF));
        return TRUE;
    case SETUP_WM_TOTAL:
        state->steps_total = (DWORD) wparam;
        SendDlgItemMessageA(dialog, SETUP_ID_PROGRESS, SETUP_PROGRESS_SET, 0,
                            (LPARAM) state->steps_total);
        return TRUE;
    case SETUP_WM_STEP:
        SendDlgItemMessageA(dialog, SETUP_ID_PROGRESS, SETUP_PROGRESS_SET, wparam,
                            (LPARAM) state->steps_total);
        SetDlgItemTextA(dialog, SETUP_ID_FILE, (const char *) lparam);
        setup_background_time(setup_look_minutes_left((DWORD) wparam, state->steps_total,
                                                      GetTickCount() - state->copy_started));
        return TRUE;
    case SETUP_WM_ASK_CABINETS:
        *(BOOL *) lparam = ask_for_cabinets(dialog, state);
        return TRUE;
    case SETUP_WM_DONE:
        SendDlgItemMessageA(dialog, SETUP_ID_PROGRESS, SETUP_PROGRESS_SET, state->steps_total,
                            (LPARAM) state->steps_total);
        show_page(dialog, state, SetupPageFinishing);
        return TRUE;
    default:
        return FALSE;
    }
}

/*
 * The cabinets Setup offers first: C:\WIN95's, else the WIN95 folder of a
 * Windows 95 CD in a CD-ROM drive, the first drive's that has one (ADR-469);
 * FALSE for none.
 */
static BOOL find_cabinets(char *folder)
{
    DWORD drives = GetLogicalDrives();

    if (has_cabinets(CABINETS_FOLDER)) {
        lstrcpyA(folder, CABINETS_FOLDER);
        return TRUE;
    }
    for (int letter = 0; letter < 26; letter++) {
        char root[4] = {(char) ('A' + letter), ':', '\\', '\0'};
        char cd[] = "?:\\WIN95";

        cd[0] = root[0];
        if ((drives & (1UL << letter)) != 0 && GetDriveTypeA(root) == DRIVE_CDROM &&
            has_cabinets(cd)) {
            lstrcpyA(folder, cd);
            return TRUE;
        }
    }

    return FALSE;
}

int setup_wizard_run(SetupState *state, HWND backdrop)
{
    int result;

    /*
     * Forever95's own programs are always there, and a folder of cabinets
     * may be typed in; the richest source found is the default.
     */
    state->found[SetupSourceNone] = TRUE;
    state->found[SetupSourceCabinets] = TRUE;
    state->source = SetupSourceNone;
    lstrcpyA(state->cabinets, CABINETS_FOLDER);
    if (state->cd_start) {
        /* A Windows 95 CD takes this one's place in the drive, when Setup asks for it. */
        wsprintfA(state->cabinets, "%sWIN95", state->media.root);
    }
    state->found[SetupSourceWindows] = setup_install_windows_found();
    state->found[SetupSourceSecondDisk] = setup_install_second_disk_found();
    if (find_cabinets(state->cabinets)) {
        state->source = SetupSourceCabinets;
    }
    /* An old installation's files are copied whole; cabinets' must be decompressed. */
    if (state->found[SetupSourceSecondDisk]) {
        state->source = SetupSourceSecondDisk;
    }
    /* A Windows installed has every file in place already. */
    if (state->found[SetupSourceWindows]) {
        state->source = SetupSourceWindows;
    }
    wizard_state = state;
    result = DialogBoxIndirectParamA(state->instance, make_template(), backdrop, wizard_proc, 0);
    if (state->heading_font != 0) {
        DeleteObject(state->heading_font);
    }

    return result;
}
