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
 * What init asks, as dialog boxes over its console window or the boot's where
 * there is a window system: about a drive it could not mount (ADR-183), and
 * about a shell that ended by itself, which a boot that shows its messages
 * asks in the console (ADR-800). The template is made here, in memory, since
 * the text names the drive or the shell; USER32 is loaded only here and in
 * init's other windows, so a kernel without a window system runs the same
 * INIT.EXE and asks in the console instead.
 */

#include "init.h"

typedef BOOL(WINAPI *DLGPROC)(HWND, UINT, WPARAM, LPARAM);
typedef int(WINAPI *DialogBoxIndirectParamAProcedure)(HINSTANCE hInstance,
                                                      const void *hDialogTemplate,
                                                      HWND hWndParent, DLGPROC lpDialogFunc,
                                                      LPARAM dwInitParam);
typedef BOOL(WINAPI *EndDialogProcedure)(HWND hDlg, int nResult);

#define WM_INITDIALOG 0x0110
#define WM_COMMAND 0x0111

#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_TABSTOP 0x00010000UL
#define DS_SETFONT 0x00000040UL
#define DS_MODALFRAME 0x00000080UL
#define DS_CENTER 0x00000800UL
#define BS_PUSHBUTTON 0x00000000UL
#define BS_DEFPUSHBUTTON 0x00000001UL
#define SS_LEFT 0x00000000UL

/* The atoms of the system classes a template names. */
#define CLASS_BUTTON 0x0080
#define CLASS_STATIC 0x0082

/* Continue is IDCANCEL, so Escape and the close box go on without the drive. */
#define IDCANCEL 2
#define ID_SHUT_DOWN 3
#define IDRETRY 4
#define ID_MESSAGES 5
#define ID_TEXT 0xFFFF

/* Room for the header and four items, each with its text: words, aligned for DWORDs. */
#define TEMPLATE_DWORDS 160

/* The box and its buttons, in dialog units; the buttons are in its middle. */
#define BOX_WIDTH 186
#define BOX_HEIGHT 52
#define BUTTON_WIDTH 50
#define BUTTON_STEP 58
#define BUTTONS_MOST 3

typedef struct
{
    int id;
    /* What the question's caller hears of it. */
    char answer;
    const char *label;
} BoxButton;

static EndDialogProcedure end_dialog;
static const BoxButton *box_buttons;
static int box_button_count;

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

/* A template's text: Unicode, but nothing here is past ASCII. */
static WORD *put_text(WORD *at, const char *text)
{
    while (*text != '\0') {
        at = put_word(at, (WORD) (unsigned char) *text++);
    }

    return put_word(at, 0);
}

/* Each item of a template starts on a DWORD. */
static WORD *put_item(WORD *at, const WORD *base, DWORD style, WORD x, WORD y, WORD cx, WORD cy,
                      WORD id, WORD class_atom, const char *text)
{
    if (((at - base) & 1) != 0) {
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

/* A question without a Cancel needs an answer: its box has no way to be closed. */
static BOOL may_be_closed(void)
{
    for (int index = 0; index < box_button_count; index++) {
        if (box_buttons[index].id == IDCANCEL) {
            return TRUE;
        }
    }

    return FALSE;
}

static void make_template(DWORD *buffer, const char *text)
{
    WORD *base = (WORD *) buffer;
    WORD *at = base;
    int x = (BOX_WIDTH + BUTTON_STEP - BUTTON_WIDTH - box_button_count * BUTTON_STEP) / 2;

    at = put_dword(at, WS_POPUP | WS_CAPTION | (may_be_closed() ? WS_SYSMENU : 0) | DS_MODALFRAME |
                           DS_CENTER | DS_SETFONT);
    at = put_dword(at, 0);
    at = put_word(at, (WORD) (1 + box_button_count));
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_word(at, BOX_WIDTH);
    at = put_word(at, BOX_HEIGHT);
    /* No menu, the dialog's own class, the title, and the font. */
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_text(at, "Forever95");
    at = put_word(at, 8);
    at = put_text(at, "MS Sans Serif");
    at = put_item(at, base, SS_LEFT, 10, 10, 166, 10, ID_TEXT, CLASS_STATIC, text);
    for (int index = 0; index < box_button_count; index++) {
        at = put_item(at, base, WS_TABSTOP | (index == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
                      (WORD) (x + index * BUTTON_STEP), 30, BUTTON_WIDTH, 14,
                      (WORD) box_buttons[index].id, CLASS_BUTTON, box_buttons[index].label);
    }
}

static BOOL WINAPI answer_procedure(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
    (void) lParam;

    if (message == WM_INITDIALOG) {
        return TRUE;
    }
    if (message == WM_COMMAND) {
        int id = (int) (wParam & 0xFFFF);

        for (int index = 0; index < box_button_count; index++) {
            if (box_buttons[index].id == id) {
                end_dialog(dialog, id);
                return TRUE;
            }
        }
    }

    return FALSE;
}

/* The answer of the button that was pressed, or 0 where no box can be shown. */
static char ask_in_box(const char *text, const BoxButton *buttons, int count)
{
    static DWORD buffer[TEMPLATE_DWORDS];
    HINSTANCE user32 = LoadLibraryA("USER32.DLL");

    if (user32 == 0) {
        return 0;
    }

    DialogBoxIndirectParamAProcedure dialog_box =
        (DialogBoxIndirectParamAProcedure) GetProcAddress(user32, "DialogBoxIndirectParamA");

    end_dialog = (EndDialogProcedure) GetProcAddress(user32, "EndDialog");
    if (dialog_box == 0 || end_dialog == 0) {
        return 0;
    }

    box_buttons = buttons;
    box_button_count = count;
    make_template(buffer, text);

    HWND owner = log_view_shown() ? log_view_window() : progress_window();
    int pressed = dialog_box(GetModuleHandleA(0), buffer, owner, answer_procedure, 0);

    for (int index = 0; index < count; index++) {
        if (buttons[index].id == pressed) {
            return buttons[index].answer;
        }
    }

    return 0;
}

char dialog_ask_mount(char letter, DWORD error)
{
    static const BoxButton buttons[] = {{IDRETRY, 'R', "&Retry"},
                                        {IDCANCEL, 'C', "&Continue"},
                                        {ID_SHUT_DOWN, 'S', "&Shut down"}};
    char text[INIT_LINE_SIZE];
    char drive[3];
    DWORD length = 0;

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    length = text_append(text, length, drive);
    length = text_append(text, length, " could not be mounted, error ");
    length = text_append_decimal(text, length, error);
    text_append(text, length, ".");

    return ask_in_box(text, buttons, sizeof(buttons) / sizeof(buttons[0]));
}

char dialog_ask_shell(const char *text, BOOL restart)
{
    static const BoxButton restart_button = {IDRETRY, 'R', "Start &again"};
    static const BoxButton messages_button = {ID_MESSAGES, 'M', "&Messages"};
    static const BoxButton shut_down_button = {ID_SHUT_DOWN, 'S', "&Shut down"};
    static BoxButton buttons[BUTTONS_MOST];
    int count = 0;

    if (restart) {
        buttons[count++] = restart_button;
    }
    if (!log_view_shown()) {
        buttons[count++] = messages_button;
    }
    buttons[count++] = shut_down_button;

    return ask_in_box(text, buttons, count);
}
