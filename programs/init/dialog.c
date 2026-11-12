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
 * The question init asks about a drive it could not mount, as a dialog box
 * over its console window where there is a window system (ADR-183): Retry,
 * Continue or Shut down. The template is made here, in memory, since the
 * text names the drive and the error; USER32 is loaded only here and in the
 * log's view, so a kernel without a window system runs the same INIT.EXE
 * and asks in the console instead.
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
#define ID_TEXT 0xFFFF

/* Room for the header and four items, each with its text: words, aligned for DWORDs. */
#define TEMPLATE_DWORDS 160

static EndDialogProcedure end_dialog;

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

static void make_template(DWORD *buffer, const char *text)
{
    WORD *base = (WORD *) buffer;
    WORD *at = base;

    at = put_dword(at, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT);
    at = put_dword(at, 0);
    at = put_word(at, 4);
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_word(at, 186);
    at = put_word(at, 52);
    /* No menu, the dialog's own class, the title, and the font. */
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_text(at, "Forever95");
    at = put_word(at, 8);
    at = put_text(at, "MS Sans Serif");
    at = put_item(at, base, SS_LEFT, 10, 10, 166, 10, ID_TEXT, CLASS_STATIC, text);
    at = put_item(at, base, WS_TABSTOP | BS_DEFPUSHBUTTON, 10, 30, 50, 14, IDRETRY, CLASS_BUTTON,
                  "&Retry");
    at = put_item(at, base, WS_TABSTOP | BS_PUSHBUTTON, 68, 30, 50, 14, IDCANCEL, CLASS_BUTTON,
                  "&Continue");
    put_item(at, base, WS_TABSTOP | BS_PUSHBUTTON, 126, 30, 50, 14, ID_SHUT_DOWN, CLASS_BUTTON,
             "&Shut down");
}

static BOOL WINAPI answer_procedure(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
    (void) lParam;

    if (message == WM_INITDIALOG) {
        return TRUE;
    }
    if (message == WM_COMMAND) {
        int id = (int) (wParam & 0xFFFF);

        if (id == IDRETRY || id == IDCANCEL || id == ID_SHUT_DOWN) {
            end_dialog(dialog, id);
            return TRUE;
        }
    }

    return FALSE;
}

char dialog_ask_mount(char letter, DWORD error)
{
    static DWORD buffer[TEMPLATE_DWORDS];
    char text[INIT_LINE_SIZE];
    char drive[3];
    DWORD length = 0;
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

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    length = text_append(text, length, drive);
    length = text_append(text, length, " could not be mounted, error ");
    length = text_append_decimal(text, length, error);
    text_append(text, length, ".");
    make_template(buffer, text);

    switch (dialog_box(GetModuleHandleA(0), buffer, log_view_window(), answer_procedure, 0)) {
    case IDRETRY:
        return 'R';
    case IDCANCEL:
        return 'C';
    case ID_SHUT_DOWN:
        return 'S';
    default:
        return 0;
    }
}
