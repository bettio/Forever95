/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The box a fault ends a 16-bit program with (ADR-295), as Windows 95 shows it
 * (W3's x11, x12, x16): the program's name as its caption, the stop icon, two
 * sentences, Close (the default) and Details>>, which shows where the fault
 * was, the registers and the bytes at CS:EIP in a fixed font, grows the box
 * down to hold them, and is then greyed. Centred in the work area as it first
 * stands, it grows from there. A template of ours made in memory, in dialog
 * units fitted to x11's pixels; our sentences in the committed build, in
 * Windows 95's shape. PROVISIONAL: Windows 95's details font is a Courier 7
 * pixels wide (TrueType's Courier New), ours the raster stand-in's 8, so a
 * register line that fits there wraps here, until TrueType; and its caption
 * carries no icon, where Windows 95's has the program's.
 */

#include "faultbox.h"

#include "win32.h"

#define BOX_ICON 100
#define BOX_TEXT 101
#define BOX_HINT 102
#define BOX_DETAILS 103
#define BOX_MORE 104

#define WS_CAPTION 0x00C00000UL
#define WS_TABSTOP 0x00010000UL
#define WS_BORDER 0x00800000UL
#define BS_PUSHBUTTON 0x00000000UL
#define BS_DEFPUSHBUTTON 0x00000001UL
#define SS_LEFT 0x00000000UL

#define CLASS_BUTTON 0x0080U
#define CLASS_EDIT 0x0081U
#define CLASS_STATIC 0x0082U

#define BOX_STYLE (WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT)
#define DS_MODALFRAME 0x80UL
#define DS_CENTER 0x0800UL
#define DS_SETFONT 0x40UL
#define SS_ICON 0x03UL
#define ES_MULTILINE 0x0004UL
#define ES_READONLY 0x0800UL
#define ANSI_FIXED_FONT 11
#define IDI_HAND MAKEINTRESOURCEA(32513)

/* The box in dialog units: collapsed, and grown to show the details (x11, x16). */
#define BOX_WIDTH 265U
#define BOX_HEIGHT_SHORT 60U
#define BOX_HEIGHT_TALL 150U
#define TEMPLATE_WORDS 512U

/* Our sentences, in Windows 95's shape: what happened, then what to do if it does again. */
#define BOX_TEXT_WORDS "This program has done something it may not do\nand has to be closed."
#define BOX_HINT_WORDS "If this keeps happening, tell the people who\nmade the program."

static WORD *put_word(WORD *at, WORD value)
{
    *at = value;

    return at + 1;
}

static WORD *put_dword(WORD *at, DWORD value)
{
    return put_word(put_word(at, (WORD) value), (WORD) (value >> 16));
}

/* A template's text: Unicode, but nothing here is past ASCII. */
static WORD *put_text(WORD *at, const char *text)
{
    while (*text != '\0') {
        at = put_word(at, (WORD) (unsigned char) *text++);
    }

    return put_word(at, 0);
}

/* An item, starting on a DWORD as each must. */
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

/* The box at its tall size; WM_INITDIALOG makes it short until Details>> is pressed. */
static void make_template(WORD *base, const char *caption)
{
    WORD *at = base;

    at = put_dword(at, BOX_STYLE);
    at = put_dword(at, 0);
    at = put_word(at, 6);
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_word(at, BOX_WIDTH);
    at = put_word(at, BOX_HEIGHT_TALL);
    /* No menu, the dialog's own class, the caption, and the font. */
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_text(at, caption);
    at = put_word(at, 8);
    at = put_text(at, "MS Sans Serif");
    at = put_item(at, base, SS_ICON, 8, 6, 21, 20, BOX_ICON, CLASS_STATIC, "");
    at = put_item(at, base, SS_LEFT, 35, 7, 166, 16, BOX_TEXT, CLASS_STATIC, BOX_TEXT_WORDS);
    at = put_item(at, base, SS_LEFT, 35, 31, 166, 16, BOX_HINT, CLASS_STATIC, BOX_HINT_WORDS);
    at = put_item(at, base, WS_TABSTOP | BS_DEFPUSHBUTTON, 208, 6, 49, 14, IDCANCEL, CLASS_BUTTON,
                  "&Close");
    at = put_item(at, base, WS_TABSTOP | BS_PUSHBUTTON, 208, 41, 49, 14, BOX_MORE, CLASS_BUTTON,
                  "&Details>>");
    put_item(at, base, WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 7, 63, 251, 80,
             BOX_DETAILS, CLASS_EDIT, "");
}

/* The box's window height for a client of @p units dialog units tall. */
static int window_height(HWND box, int units)
{
    RECT client = {0, 0, 0, units};
    RECT window;
    RECT inside;

    MapDialogRect(box, &client);
    GetWindowRect(box, &window);
    GetClientRect(box, &inside);

    return client.bottom + (window.bottom - window.top) - inside.bottom;
}

static BOOL WINAPI box_procedure(HWND box, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_INITDIALOG) {
        HWND details = GetDlgItem(box, BOX_DETAILS);
        RECT window;
        RECT area;
        int width;
        int height;

        SendDlgItemMessageA(box, BOX_ICON, STM_SETICON, (WPARAM) LoadIconA(0, IDI_HAND), 0);
        SendMessageA(details, WM_SETFONT, (WPARAM) GetStockObject(ANSI_FIXED_FONT), 0);
        SetWindowTextA(details, (const char *) lParam);
        ShowWindow(details, SW_HIDE);
        GetWindowRect(box, &window);
        width = window.right - window.left;
        height = window_height(box, BOX_HEIGHT_SHORT);
        if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0)) {
            area = window;
        }
        SetWindowPos(box, 0, area.left + (area.right - area.left - width) / 2,
                     area.top + (area.bottom - area.top - height) / 2, width, height, SWP_NOZORDER);
        return TRUE;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    if ((wParam & 0xFFFFU) == IDCANCEL || (wParam & 0xFFFFU) == IDOK) {
        EndDialog(box, IDCANCEL);
        return TRUE;
    }
    if ((wParam & 0xFFFFU) == BOX_MORE) {
        RECT window;

        GetWindowRect(box, &window);
        SetWindowPos(box, 0, 0, 0, window.right - window.left, window_height(box, BOX_HEIGHT_TALL),
                     SWP_NOMOVE | SWP_NOZORDER);
        ShowWindow(GetDlgItem(box, BOX_DETAILS), SW_SHOW);
        SetFocus(GetDlgItem(box, IDCANCEL));
        EnableWindow(GetDlgItem(box, BOX_MORE), FALSE);
        return TRUE;
    }

    return FALSE;
}

void faultbox_show(void *owner, const char *module, const char *details)
{
    static WORD template[TEMPLATE_WORDS];
    char caption[FAULTBOX_CAPTION_SIZE];

    faultbox_caption(module, caption, sizeof(caption));
    make_template(template, caption);
    (void) DialogBoxIndirectParamA(GetModuleHandleA(0), template, (HWND) owner, box_procedure,
                                   (LPARAM) details);
}
