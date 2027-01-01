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
 * The page after the first shows the license whole, out of the program's
 * resources (tools/license_text.py), and asks for no answer to it.
 *
 * On a PC started from Setup's own CD two pages come before Windows'
 * programs (ADR-603): the hard disk's, which says what Setup makes of it or
 * why it leaves it alone, and FreeDOS's (freedos_parts.c). Where Windows'
 * programs are taken from somewhere, the page after says which
 * (windows_parts.c, ADR-606). Nothing is written to the disk before the
 * copying page.
 */

#include "f95setup.h"

#include "checklist.h"
#include "freedos_parts.h"
#include "look.h"
#include "parts_page.h"
#include "setup_about.h"
#include "template.h"
#include "windows_parts.h"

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
/* The license's box, under four lines of text, as low as the page goes. */
#define LICENSE_ROW 62
#define LICENSE_HEIGHT 100
#define LICENSE_RESOURCE "LICENSE"

static const char *const source_texts[SetupSourceCount] = {
    "&None: Forever95's own programs only",
    "The &Windows on drive C: (C:\\WINDOWS)",
    "A Windows 95 CD, or a &folder of its cabinets:",
    "An old installation on the &second disk (D:\\WINDOWS)",
};

/* Each source's place on its page; the cabinets' folder below their button. */
static const WORD source_rows[SetupSourceCount] = {78, 92, 106, 136};
#define CABINET_PATH_ROW 120

#define TEXT_SIZE 640

/* A copy of a Windows 95 CD's cabinets on C:, where an OEM's copy of the CD is. */
#define CABINETS_FOLDER "C:\\WIN95"
#define TITLE "Forever95 Setup"

/* The pages up to the copying, in the order Next takes them. */
static const setup_page_t cd_pages[] = {SetupPageWelcome, SetupPageLicense, SetupPageDisk,
                                        SetupPageFreedos, SetupPageSource,  SetupPageWindows,
                                        SetupPageCopying};
static const setup_page_t dos_pages[] = {SetupPageWelcome, SetupPageLicense, SetupPageSource,
                                         SetupPageWindows, SetupPageCopying};

static WORD template_words[TEMPLATE_WORDS];
static SetupState *wizard_state;

static const void *make_template(void)
{
    SetupTemplate template;

    /* Not DS_CENTER: the wizard goes beside the sidebar, placed at WM_INITDIALOG. */
    setup_template_start(&template, template_words,
                         WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME, WIZARD_WIDTH,
                         WIZARD_HEIGHT, "Forever95 Setup Wizard");
    setup_template_item(&template, SS_LEFT, PAGE_LEFT, 7, PAGE_WIDTH, 14, SETUP_ID_HEADING,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(&template, SS_LEFT, PAGE_LEFT, 26, PAGE_WIDTH, 48, SETUP_ID_TEXT,
                        SETUP_CLASS_STATIC, "");
    for (WORD source = 0; source < SetupSourceCount; source++) {
        setup_template_item(
            &template, BS_AUTORADIOBUTTON | WS_TABSTOP | (source == 0 ? WS_GROUP : 0),
            PAGE_LEFT + 4, source_rows[source], PAGE_WIDTH - 4, 12,
            (WORD) (SETUP_ID_SOURCE_FIRST + source), SETUP_CLASS_BUTTON, source_texts[source]);
    }
    /* The folder Setup found, which leaving the page reads back. */
    setup_template_item(&template, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, PAGE_LEFT + 16,
                        CABINET_PATH_ROW, PAGE_WIDTH - 16, 12, SETUP_ID_CABINET_PATH,
                        SETUP_CLASS_EDIT, wizard_state->cabinets);
    setup_template_item(&template, SS_LEFT | SS_NOPREFIX, PAGE_LEFT, 26, PAGE_WIDTH, 136,
                        SETUP_ID_LONG_TEXT, SETUP_CLASS_STATIC, "");
    setup_template_item(&template, SS_LEFT, PAGE_LEFT, 26, PAGE_WIDTH, 32, SETUP_ID_LICENSE_TEXT,
                        SETUP_CLASS_STATIC,
                        "Forever95 is free software. You may use, copy, share and change it under "
                        "the terms below, and it comes without any warranty. The parts that others "
                        "made have licenses of their own: NOTICES.TXT on the CD has them.");
    setup_template_item(&template, ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                        PAGE_LEFT, LICENSE_ROW, PAGE_WIDTH, LICENSE_HEIGHT, SETUP_ID_LICENSE,
                        SETUP_CLASS_EDIT, "");
    setup_parts_page_items(&template);
    /* The progress bar is made at WM_INITDIALOG over this, a class of this program's own. */
    setup_template_item(&template, SS_LEFT, PAGE_LEFT, 84, PAGE_WIDTH, 10, SETUP_ID_PROGRESS,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(&template, SS_LEFT | SS_NOPREFIX, PAGE_LEFT, 100, PAGE_WIDTH, 10,
                        SETUP_ID_FILE, SETUP_CLASS_STATIC, "");
    setup_template_item(&template, SS_ETCHEDHORZ, 7, 168, WIZARD_WIDTH - 14, 1, SETUP_ID_LINE,
                        SETUP_CLASS_STATIC, "");
    setup_template_item(&template, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, BACK_LEFT, 175,
                        BUTTON_WIDTH, 14, SETUP_ID_BACK, SETUP_CLASS_BUTTON, "< &Back");
    setup_template_item(&template, BS_DEFPUSHBUTTON | WS_TABSTOP, NEXT_LEFT, 175, BUTTON_WIDTH, 14,
                        SETUP_ID_NEXT, SETUP_CLASS_BUTTON, "&Next >");
    setup_template_item(&template, BS_PUSHBUTTON | WS_TABSTOP, CANCEL_LEFT, 175, BUTTON_WIDTH, 14,
                        SETUP_ID_CANCEL, SETUP_CLASS_BUTTON, "Cancel");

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

/*
 * The page @p step after the one shown, one before it at -1; the one shown
 * where there is none, as after a disk that Setup leaves alone. What to take
 * of Windows is passed over where nothing is.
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
        int beside = page + step;

        if (pages[page] != state->page || beside < 0 || beside >= count) {
            continue;
        }

        return pages[beside] == SetupPageWindows && state->source == SetupSourceNone
                   ? pages[beside + step]
                   : pages[beside];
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
    static const char *const headings[] = {"Welcome to Forever95 Setup",
                                           "License",
                                           "Your Hard Disk",
                                           "FreeDOS Components",
                                           "Windows' Programs",
                                           "Windows' Components",
                                           "Copying Files",
                                           "Finishing Setup"};
    char composed[TEXT_SIZE];
    const char *text = "";
    BOOL long_text = page == SetupPageWelcome || page == SetupPageDisk;

    state->page = page;
    switch (page) {
    case SetupPageWelcome:
        text = state->cd_start
                   ? SETUP_ABOUT "\n\nThis wizard sets up FreeDOS and Forever95 on your computer. "
                                 "FreeDOS starts the computer, and then Forever95.\n\nClick Next "
                                 "to go on."
                   : SETUP_ABOUT "\n\nThis wizard sets up Forever95 on your computer. It can also "
                                 "take Windows 95's programs from a Windows you have, so that they "
                                 "run on Forever95.\n\nClick Next to go on.";
        break;
    case SetupPageDisk:
        disk_text(&state->disk, composed);
        text = composed;
        break;
    case SetupPageLicense:
    case SetupPageFreedos:
    case SetupPageWindows:
        /* These have their own text: what is below it starts higher than this one ends. */
        break;
    case SetupPageSource:
        text = state->cd_start
                   ? "Setup can take programs, sounds and wallpapers from a Windows 95 CD: all "
                     "that Forever95 can use, or what you choose on the next page. It asks for the "
                     "CD when it needs it.\n\nChoose where they come from:"
                   : "Setup can take programs, sounds and wallpapers from a Windows 95 you have: "
                     "all that Forever95 can use, or what you choose on the next page.\n\nChoose "
                     "where they come from:";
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
    SetDlgItemTextA(dialog, long_text ? SETUP_ID_LONG_TEXT : SETUP_ID_TEXT, text);
    show(dialog, SETUP_ID_TEXT,
         !long_text && page != SetupPageLicense && page != SetupPageFreedos &&
             page != SetupPageWindows);
    show(dialog, SETUP_ID_LONG_TEXT, long_text);
    show(dialog, SETUP_ID_LICENSE_TEXT, page == SetupPageLicense);
    show(dialog, SETUP_ID_LICENSE, page == SetupPageLicense);
    setup_parts_page_show(dialog, state,
                          page == SetupPageFreedos   ? &setup_freedos_parts
                          : page == SetupPageWindows ? &setup_windows_parts
                                                     : 0);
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
        HWND answer = GetDlgItem(dialog, can_go_on(state) ? SETUP_ID_NEXT : SETUP_ID_CANCEL);

        /* The focus as Tab moves it: SetFocus would leave Enter to a Next that is off. */
        SendMessageA(dialog, WM_NEXTDLGCTL, (WPARAM) answer, TRUE);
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

/* Where the user takes Windows' programs from, and what is there: a CD takes a while to say. */
static void read_source(HWND dialog, SetupState *state)
{
    HCURSOR before = SetCursor(LoadCursorA(0, IDC_WAIT));

    state->source = SetupSourceNone;
    for (int source = 0; source < SetupSourceCount; source++) {
        if (IsDlgButtonChecked(dialog, SETUP_ID_SOURCE_FIRST + source) == BST_CHECKED) {
            state->source = (setup_source_t) source;
        }
    }
    GetDlgItemTextA(dialog, SETUP_ID_CABINET_PATH, state->cabinets, SETUP_PATH_SIZE);
    setup_windows_look(state);
    SetCursor(before);
}

static void start_copying(HWND dialog, SetupState *state)
{
    HANDLE thread;
    DWORD id;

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

/* What the license's box answers messages with, but for the one below. */
static WNDPROC license_box_proc;

/*
 * A box of several lines asks for every key. This one is there to be read, so
 * it keeps those that scroll it, and Tab, Enter and Escape are the wizard's.
 */
static LRESULT WINAPI license_proc(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_GETDLGCODE) {
        return DLGC_WANTARROWS;
    }

    return CallWindowProcA(license_box_proc, box, message, wparam, lparam);
}

/* The license, in the box of its page: its text ends with a byte of 0 in the resource. */
static void show_license(HWND dialog, HINSTANCE instance)
{
    HANDLE found = FindResourceA(instance, LICENSE_RESOURCE, RT_RCDATA);
    const char *text = found != 0 ? LockResource(LoadResource(instance, found)) : 0;

    if (text != 0) {
        SetDlgItemTextA(dialog, SETUP_ID_LICENSE, text);
    }
    license_box_proc = (WNDPROC) SetWindowLongA(GetDlgItem(dialog, SETUP_ID_LICENSE), GWL_WNDPROC,
                                                (LONG) license_proc);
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
    show_license(dialog, state->instance);
    setup_parts_page_start(dialog);
    show_page(dialog, state, SetupPageWelcome);
}

static void next(HWND dialog, SetupState *state)
{
    if (state->page == SetupPageFinishing) {
        EndDialog(dialog, SETUP_ID_NEXT);
        return;
    }
    if (state->page == SetupPageSource) {
        read_source(dialog, state);
    }
    if ((state->page == SetupPageFreedos || state->page == SetupPageWindows) &&
        !setup_parts_page_fits()) {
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
        break;
    }
}

/* A folder with at least one cabinet in it. */
static BOOL has_cabinets(const char *folder)
{
    char pattern[SETUP_PATH_SIZE];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int length = lstrlenA(folder);

    if (length + sizeof("\\*.CAB") > SETUP_PATH_SIZE) {
        return FALSE;
    }
    lstrcpyA(pattern, folder);
    /* A drive's root ends in a backslash; with two it would be another computer's. */
    lstrcatA(pattern, length > 0 && folder[length - 1] == '\\' ? "*.CAB" : "\\*.CAB");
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

    if (setup_parts_page_message(dialog, message, wparam, lparam)) {
        return TRUE;
    }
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
    if (!setup_windows_start(state)) {
        return SETUP_ID_CANCEL;
    }
    result = DialogBoxIndirectParamA(state->instance, make_template(), backdrop, wizard_proc, 0);
    if (state->heading_font != 0) {
        DeleteObject(state->heading_font);
    }
    setup_checklist_end();

    return result;
}
