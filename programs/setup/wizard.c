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
 * The Setup Wizard, as Windows 95's Setup showed its own: a picture on the
 * left, the page's heading and text on the right, an etched line, then
 * Back, Next and Cancel (ADR-455). One dialog holds every page's controls,
 * and a page shows its own. Its template is made here, in memory, as
 * INIT's are; the picture is a stand-in until one is drawn for it.
 */

#include "f95setup.h"

/* The atoms of the system classes the template names. */
#define CLASS_BUTTON 0x0080
#define CLASS_EDIT 0x0081
#define CLASS_STATIC 0x0082

#define TEMPLATE_WORDS 2048
#define WIZARD_WIDTH 317
#define WIZARD_HEIGHT 195
#define PAGE_LEFT 95
#define PAGE_WIDTH 215
#define PICTURE_COLOUR RGB(0, 128, 128)
/* The heading in bold, a size above the text's. */
#define HEADING_HEIGHT 16

static const char *const step_texts[SETUP_STEPS] = {
    "1.  Choosing where Windows' programs come from",
    "2.  Copying files to your computer",
    "3.  Restarting your computer",
};

static const char *const source_texts[SetupSourceCount] = {
    "&None: Forever95's own programs only",
    "The &Windows on drive C: (C:\\WINDOWS)",
    "A &folder of Windows 95 cabinets:",
    "An old installation on the &second disk (D:\\WINDOWS)",
};

/* Each source's place on its page; the cabinets' folder below their button. */
static const WORD source_rows[SetupSourceCount] = {78, 92, 106, 136};
#define CABINET_PATH_ROW 120

/* A copy of a Windows 95 CD's cabinets on C:, where an OEM's copy of the CD is. */
#define CABINETS_FOLDER "C:\\WIN95"

static WORD template_words[TEMPLATE_WORDS];
static SetupState *wizard_state;
static HFONT step_font;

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

    at = put_dword(at, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT);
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

    at = put_item(at, SS_OWNERDRAW, 7, 7, 80, 155, SETUP_ID_PICTURE, CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_LEFT, PAGE_LEFT, 7, PAGE_WIDTH, 14, SETUP_ID_HEADING, CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_LEFT, PAGE_LEFT, 26, PAGE_WIDTH, 48, SETUP_ID_TEXT, CLASS_STATIC, "");
    items++;
    for (WORD step = 0; step < SETUP_STEPS; step++) {
        at = put_item(at, SS_LEFT, PAGE_LEFT + 10, (WORD) (82 + step * 14), PAGE_WIDTH - 10, 10,
                      (WORD) (SETUP_ID_STEP_FIRST + step), CLASS_STATIC, step_texts[step]);
        items++;
    }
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
    /* The progress bar is made at WM_INITDIALOG over this, a class of this program's own. */
    at = put_item(at, SS_LEFT, PAGE_LEFT, 84, PAGE_WIDTH, 10, SETUP_ID_PROGRESS, CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_LEFT | SS_NOPREFIX, PAGE_LEFT, 100, PAGE_WIDTH, 10, SETUP_ID_FILE,
                  CLASS_STATIC, "");
    items++;
    at = put_item(at, SS_ETCHEDHORZ, 7, 168, WIZARD_WIDTH - 14, 1, SETUP_ID_LINE, CLASS_STATIC, "");
    items++;
    at = put_item(at, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, 148, 175, 50, 14, SETUP_ID_BACK,
                  CLASS_BUTTON, "< &Back");
    items++;
    at = put_item(at, BS_DEFPUSHBUTTON | WS_TABSTOP, 198, 175, 50, 14, SETUP_ID_NEXT, CLASS_BUTTON,
                  "&Next >");
    items++;
    at = put_item(at, BS_PUSHBUTTON | WS_TABSTOP, 260, 175, 50, 14, SETUP_ID_CANCEL, CLASS_BUTTON,
                  "Cancel");
    items++;
    *count = items;

    return template_words;
}

static void show(HWND dialog, int id, BOOL shown)
{
    ShowWindow(GetDlgItem(dialog, id), shown ? SW_SHOW : SW_HIDE);
}

static void show_page(HWND dialog, SetupState *state, setup_page_t page)
{
    static const char *const headings[] = {"Welcome to Forever95 Setup", "Windows' Programs",
                                           "Copying Files", "Finishing Setup"};
    const char *text = "";

    state->page = page;
    switch (page) {
    case SetupPageWelcome:
        text = "This wizard sets up Forever95 on your computer. It can also take Windows 95's "
               "programs from a Windows you have, so that they run on Forever95.\n\nSetup takes "
               "three steps:";
        break;
    case SetupPageSource:
        text = "Setup can take Windows 95's programs from a Windows you have: Calculator, "
               "Notepad, Paint, WordPad, the games, the MS-DOS commands and the sounds, all those "
               "it finds that Forever95 runs.\n\nChoose where they come from:";
        break;
    case SetupPageCopying:
        text = "Setup is setting up Forever95 on your computer. This may take a few minutes.";
        break;
    case SetupPageFinishing:
        if (!state->succeeded) {
            text = state->failure != 0 ? state->failure : "Setup could not finish.";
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
    for (int step = 0; step < SETUP_STEPS; step++) {
        show(dialog, SETUP_ID_STEP_FIRST + step, page == SetupPageWelcome);
    }
    for (int source = 0; source < SetupSourceCount; source++) {
        show(dialog, SETUP_ID_SOURCE_FIRST + source, page == SetupPageSource);
    }
    show(dialog, SETUP_ID_CABINET_PATH, page == SetupPageSource);
    show(dialog, SETUP_ID_PROGRESS, page == SetupPageCopying);
    show(dialog, SETUP_ID_FILE, page == SetupPageCopying);
    SetDlgItemTextA(dialog, SETUP_ID_NEXT, page == SetupPageFinishing ? "Finish" : "&Next >");
    EnableWindow(GetDlgItem(dialog, SETUP_ID_BACK), page == SetupPageSource);
    EnableWindow(GetDlgItem(dialog, SETUP_ID_NEXT), page != SetupPageCopying);
    EnableWindow(GetDlgItem(dialog, SETUP_ID_CANCEL),
                 page == SetupPageWelcome || page == SetupPageSource);
    if (page != SetupPageCopying) {
        SetFocus(GetDlgItem(dialog, SETUP_ID_NEXT));
    }
}

static void draw_picture(const DRAWITEMSTRUCT *item)
{
    HBRUSH brush = CreateSolidBrush(PICTURE_COLOUR);
    HICON icon = LoadIconA(0, IDI_APPLICATION);
    RECT area = item->rcItem;

    FillRect(item->hDC, &area, brush);
    DeleteObject(brush);
    DrawEdge(item->hDC, &area, BDR_SUNKENOUTER, BF_RECT);
    if (icon != 0) {
        DrawIcon(item->hDC, (area.left + area.right) / 2 - 16, (area.top + area.bottom) / 2 - 16,
                 icon);
    }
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
    state->steps_total = setup_install_steps(state);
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
    const char *question =
        state->first_start
            ? "Forever95 is set up, but Setup has not taken Windows' programs. You can run Setup "
              "again later: type f95setup in Run on the Start menu.\n\nQuit Setup?"
            : "Quit Setup?";

    return MessageBoxA(dialog, question, "Forever95 Setup", MB_YESNO | MB_ICONQUESTION) == IDYES;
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
    HFONT dialog_font = (HFONT) SendMessageA(dialog, WM_GETFONT, 0, 0);
    LOGFONTA look;

    state->wizard = dialog;
    state->heading_font = CreateFontA(-HEADING_HEIGHT, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      ANSI_CHARSET, 0, 0, 0, 0, "MS Sans Serif");
    SendDlgItemMessageA(dialog, SETUP_ID_HEADING, WM_SETFONT, (WPARAM) state->heading_font, 0);
    /* The step Setup is at, in bold: the first, while the wizard asks. */
    if (dialog_font != 0 && GetObjectA(dialog_font, sizeof(look), &look) != 0) {
        look.lfWeight = FW_BOLD;
        step_font = CreateFontIndirectA(&look);
        SendDlgItemMessageA(dialog, SETUP_ID_STEP_FIRST, WM_SETFONT, (WPARAM) step_font, 0);
    }
    make_progress(dialog, state);
    CheckRadioButton(dialog, SETUP_ID_SOURCE_FIRST, SETUP_ID_SOURCE_FIRST + SetupSourceCount - 1,
                     SETUP_ID_SOURCE_FIRST + state->source);
    for (int source = 0; source < SetupSourceCount; source++) {
        EnableWindow(GetDlgItem(dialog, SETUP_ID_SOURCE_FIRST + source), state->found[source]);
    }
    show_page(dialog, state, SetupPageWelcome);
}

static void command(HWND dialog, SetupState *state, WORD id)
{
    switch (id) {
    case SETUP_ID_NEXT:
        if (state->page == SetupPageWelcome) {
            show_page(dialog, state, SetupPageSource);
        } else if (state->page == SetupPageSource) {
            start_copying(dialog, state);
        } else if (state->page == SetupPageFinishing) {
            EndDialog(dialog, SETUP_ID_NEXT);
        }
        break;
    case SETUP_ID_BACK:
        if (state->page == SetupPageSource) {
            show_page(dialog, state, SetupPageWelcome);
        }
        break;
    case SETUP_ID_CANCEL:
        /* Copying cannot be stopped halfway: its Cancel is off, and Escape does nothing. */
        if ((state->page == SetupPageWelcome || state->page == SetupPageSource) &&
            confirm_quit(dialog, state)) {
            EndDialog(dialog, SETUP_ID_CANCEL);
        }
        break;
    default:
        break;
    }
}

static BOOL WINAPI wizard_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    SetupState *state = wizard_state;

    switch (message) {
    case WM_INITDIALOG:
        init_wizard(dialog, state);
        return FALSE;
    case WM_DRAWITEM:
        if (wparam == SETUP_ID_PICTURE) {
            draw_picture((const DRAWITEMSTRUCT *) lparam);
            return TRUE;
        }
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
    if (step_font != 0) {
        DeleteObject(step_font);
    }

    return result;
}
