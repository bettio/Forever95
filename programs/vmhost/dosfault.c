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
 * The box that says an exception has ended a DOS program (ADR-357), as
 * Windows 95 shows it over the program's window (run D3): the window's title
 * as its caption, two sentences, OK, and Details>>, which makes the box
 * taller for what the exception was and where, and is then greyed. The words
 * are our own.
 *
 * Windows 95's box is owned by that window, both WINOLDAP's. Here the window
 * is CONSOLE.EXE's, and the window system takes no owner from another
 * process. So the owner is a window of this process that nobody sees, which
 * keeps the box off the taskbar, where the console has its button. Both are
 * topmost: a click on the console would leave the box behind it otherwise,
 * and the program would look hung.
 *
 * USER32 is loaded for the box alone. The DOS host is every build's, and a
 * kernel without a window system has none.
 */

#include "dosfault.h"

#include "template.h"
#include "win32.h"

#define DS_MODALFRAME 0x00000080UL
#define WS_CAPTION 0x00C00000UL
#define WS_TABSTOP 0x00010000UL
#define BS_PUSHBUTTON 0x00000000UL
#define BS_DEFPUSHBUTTON 0x00000001UL
#define SS_LEFT 0x00000000UL

/* The box in dialog units, as it opens and what Details>> adds; its controls' numbers are 95's. */
#define BOX_WIDTH 240
#define BOX_HEIGHT 90
#define BOX_MORE_HEIGHT 52
#define BOX_TEXT 3
#define BOX_MORE 5
#define BOX_WORDS 6
#define BOX_PLACE 7
#define BOX_SERVED 10
#define BOX_LABEL 0xFFFF

/* Where the box is in the client area of the console's window, 32 dialog units in and down. */
#define BOX_LEFT 48
#define BOX_TOP 52

/* The class of the console's window (CONSOLE.EXE), Windows 95's own. */
#define CONSOLE_CLASS "tty"
#define TITLE_SIZE 256
/* Room for the header, nine items with their texts, and a title. */
#define TEMPLATE_DWORDS 512

#define USER32_CALLS(X)                                                                            \
    X(ClientToScreen)                                                                              \
    X(CreateWindowExA)                                                                             \
    X(DialogBoxIndirectParamA)                                                                     \
    X(EnableWindow)                                                                                \
    X(EndDialog)                                                                                   \
    X(FindWindowA)                                                                                 \
    X(GetDlgItem)                                                                                  \
    X(GetWindowRect)                                                                               \
    X(MapDialogRect)                                                                               \
    X(SetFocus)                                                                                    \
    X(SetWindowPos)                                                                                \
    X(SystemParametersInfoA)

#define USER32_MEMBER(name) __typeof__(name) *name;
#define USER32_NAMED(name) {#name, (void **) &user32.name},

static struct
{
    USER32_CALLS(USER32_MEMBER)
} user32;

static BOOL load_user32(void)
{
    static const struct
    {
        const char *name;
        void **call;
    } calls[] = {USER32_CALLS(USER32_NAMED)};
    HINSTANCE library = LoadLibraryA("USER32.DLL");

    if (library == 0) {
        return FALSE;
    }
    for (DWORD i = 0; i < sizeof(calls) / sizeof(calls[0]); i++) {
        *calls[i].call = GetProcAddress(library, calls[i].name);
        if (*calls[i].call == 0) {
            return FALSE;
        }
    }

    return TRUE;
}

/* A side of @p size from @p at on, moved to lie between @p first and @p last. */
static int inside(int at, int size, int first, int last)
{
    if (at + size > last) {
        at = last - size;
    }

    return at < first ? first : at;
}

/*
 * The box made @p units dialog units taller, whole on the work area, where
 * Windows 95 moved its own too: one over a minimized window, and one that
 * grew past the screen's end (D3's Q161).
 */
static void place(HWND box, int units)
{
    RECT more = {0, 0, 0, units};
    RECT area;
    RECT at;

    user32.MapDialogRect(box, &more);
    user32.GetWindowRect(box, &at);

    int width = at.right - at.left;
    int height = at.bottom - at.top + more.bottom;

    if (user32.SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0)) {
        at.left = inside(at.left, width, area.left, area.right);
        at.top = inside(at.top, height, area.top, area.bottom);
    }
    user32.SetWindowPos(box, 0, at.left, at.top, width, height, SWP_NOZORDER);
}

static BOOL WINAPI box_procedure(HWND box, UINT message, WPARAM wParam, LPARAM lParam)
{
    (void) lParam;

    if (message == WM_INITDIALOG) {
        place(box, 0);
        return TRUE;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    switch (wParam & 0xFFFFU) {
    case IDOK:
    case IDCANCEL:
        user32.EndDialog(box, IDOK);
        return TRUE;
    case BOX_MORE:
        place(box, BOX_MORE_HEIGHT);
        user32.SetFocus(user32.GetDlgItem(box, IDOK));
        user32.EnableWindow(user32.GetDlgItem(box, BOX_MORE), FALSE);
        return TRUE;
    default:
        return FALSE;
    }
}

static void make_template(WORD *words, const char *title, const DosFaultTexts *texts)
{
    SetupTemplate template;

    setup_template_start(&template, words, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME,
                         BOX_WIDTH, BOX_HEIGHT, title);
    setup_template_item(&template, SS_LEFT, 8, 4, 224, 16, BOX_TEXT, SETUP_CLASS_STATIC,
                        "This program has done something it may not do and has to be closed.");
    setup_template_item(&template, SS_LEFT, 8, 32, 224, 32, BOX_LABEL, SETUP_CLASS_STATIC,
                        "If this keeps happening, tell the people who made the program.");
    setup_template_item(&template, WS_TABSTOP | BS_DEFPUSHBUTTON, 72, 64, 40, 14, IDOK,
                        SETUP_CLASS_BUTTON, "OK");
    setup_template_item(&template, WS_TABSTOP | BS_PUSHBUTTON, 128, 64, 44, 14, BOX_MORE,
                        SETUP_CLASS_BUTTON, "&Details>>");
    setup_template_item(&template, SS_LEFT, 10, 96, 224, 16, BOX_WORDS, SETUP_CLASS_STATIC,
                        texts->words);
    setup_template_item(&template, SS_LEFT, 10, 112, 72, 8, BOX_LABEL, SETUP_CLASS_STATIC,
                        "It stopped at:");
    setup_template_item(&template, SS_LEFT, 82, 112, 144, 8, BOX_PLACE, SETUP_CLASS_STATIC,
                        texts->place);
    setup_template_item(&template, SS_LEFT, 10, 128, 72, 8, BOX_LABEL, SETUP_CLASS_STATIC,
                        "Interrupts under way:");
    setup_template_item(&template, SS_LEFT, 82, 128, 144, 8, BOX_SERVED, SETUP_CLASS_STATIC,
                        texts->served);
}

bool dosfault_show(const DosFaultTexts *texts)
{
    static DWORD words[TEMPLATE_DWORDS];
    char title[TITLE_SIZE];
    POINT at = {BOX_LEFT, BOX_TOP};
    HINSTANCE instance = GetModuleHandleA(0);

    if (!load_user32()) {
        return false;
    }

    /* GetConsoleTitleA leaves no room for a terminator, so one is kept back. */
    DWORD length = GetConsoleTitleA(title, sizeof(title) - 1U);

    title[length < sizeof(title) ? length : 0] = '\0';

    /* The window is only asked where it is: another console's of the same title does no harm. */
    HWND console = user32.FindWindowA(CONSOLE_CLASS, title);

    if (console != 0) {
        user32.ClientToScreen(console, &at);
    }
    make_template((WORD *) words, title, texts);

    HWND owner = user32.CreateWindowExA(WS_EX_TOPMOST, "STATIC", "", WS_POPUP, at.x, at.y, 0, 0, 0,
                                        0, instance, 0);

    return user32.DialogBoxIndirectParamA(instance, words, owner, box_procedure, 0) == IDOK;
}
