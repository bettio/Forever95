/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The white box (ADR-294): USER's SysErrorBox, Windows 95's hard-error box,
 * which the fault table asks with (W3's x10) and OpenFile's System Error uses
 * (x04). A panel in a dialog's raised frame, white, centred on the screen,
 * the title in the System font and the text's lines centred under it, up to
 * three buttons spread across it; system-modal while it is up (0xF040). Its
 * layout is fitted to x10 and x04: as wide as its longest line and 28 pixels
 * a side, never under 519; 118 pixels and 16 a line tall; the buttons 106 by
 * 31, centred at a quarter and three quarters of its width (two), or at a
 * sixth, a half and five sixths (three, PROVISIONAL), or at the middle (one).
 */

#include "w16_handlers.h"

#include "w16_win32.h"

#define SYSCALL_SYSTEM_MODAL 0xF040UL

#define BOX_TITLE 100
#define BOX_TEXT 101
#define BOX_BUTTON 110

#define CLASS_BUTTON 0x0080U
#define CLASS_STATIC 0x0082U

#define DS_MODALFRAME 0x80UL
#define WS_TABSTOP 0x00010000UL
#define BS_PUSHBUTTON 0x00000000UL
#define BS_DEFPUSHBUTTON 0x00000001UL
#define SS_CENTER 0x00000001UL
#define SYSTEM_FONT 13
#define WM_CTLCOLORDLG 0x0136U
#define WM_CTLCOLORSTATIC 0x0138U
#define WHITE_BRUSH 0
#define DT_CENTER 0x0001U
#define DT_CALCRECT 0x0400U
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define DWL_USER 8

/* The fit to x10 and x04, in pixels. */
#define BOX_MARGIN 28
#define BOX_MIN_WIDTH 519
#define BOX_BASE_HEIGHT 118
#define BOX_LINE 16
#define TITLE_TOP 19
#define TEXT_TOP 51
#define BUTTON_GAP 14
#define BUTTON_WIDTH 106
#define BUTTON_HEIGHT 31
#define BOX_BUTTONS 3U
/* The longest stretch of a title or a text a box carries: past it, SysErrorBox's text is cut. */
#define TEXT_MAX 512U
/* The template's room: its header, the title twice and the text at their longest, three buttons. */
#define TEMPLATE_WORDS (64U + 3U * (TEXT_MAX + 16U) + BOX_BUTTONS * 24U)

/* The codes past which no button has a label. */
#define SEB_CODES 9U

/* Each code's label, as Windows 3.1's USER names them; 0 and past SEB_CLOSE none. */
static const char *const labels[SEB_CODES] = {
    0, "OK", "Cancel", "&Yes", "&No", "&Retry", "&Abort", "&Ignore", "&Close",
};

typedef struct
{
    const char *title;
    const char *text;
    uint16_t codes[BOX_BUTTONS];
    /* Each button's slot in the call, from 1: an empty slot is left out of the row. */
    uint8_t slots[BOX_BUTTONS];
    uint32_t count;
    uint32_t modal_before;
} WhiteBox;

static uint32_t system_modal(uint32_t hwnd)
{
    unsigned long id = SYSCALL_SYSTEM_MODAL;
    unsigned long argument = hwnd;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory");

    return id;
}

static WORD *put_word(WORD *at, WORD value)
{
    *at = value;

    return at + 1;
}

static WORD *put_dword(WORD *at, DWORD value)
{
    return put_word(put_word(at, (WORD) value), (WORD) (value >> 16));
}

static WORD *put_text(WORD *at, const char *text)
{
    for (uint32_t i = 0; text[i] != '\0' && i < TEXT_MAX; i++) {
        at = put_word(at, (WORD) (unsigned char) text[i]);
    }

    return put_word(at, 0);
}

/* An item at the origin: WM_INITDIALOG places each in pixels. */
static WORD *put_item(WORD *at, const WORD *base, DWORD style, WORD id, WORD class_atom,
                      const char *text)
{
    if (((at - base) & 1) != 0) {
        at = put_word(at, 0);
    }
    at = put_dword(at, WS_CHILD | WS_VISIBLE | style);
    at = put_dword(at, 0);
    for (uint32_t i = 0; i < 4; i++) {
        at = put_word(at, 0);
    }
    at = put_word(at, id);
    at = put_word(at, 0xFFFF);
    at = put_word(at, class_atom);
    at = put_text(at, text);

    return put_word(at, 0);
}

static void make_template(WORD *base, const WhiteBox *box)
{
    WORD *at = base;
    uint32_t chosen = 0;

    for (uint32_t i = 0; i < box->count; i++) {
        if ((box->codes[i] & SEB_DEFBUTTON) != 0) {
            chosen = i;
        }
    }
    at = put_dword(at, WS_POPUP | DS_MODALFRAME);
    /* No taskbar button, as Windows 95's has none (W3's x10, x04); no caption shows the style. */
    at = put_dword(at, WS_EX_TOOLWINDOW);
    at = put_word(at, (WORD) (2U + box->count));
    for (uint32_t i = 0; i < 4; i++) {
        at = put_word(at, 0);
    }
    /* No menu, the dialog's own class; the title as its text, which no caption shows. */
    at = put_word(at, 0);
    at = put_word(at, 0);
    at = put_text(at, box->title);
    at = put_item(at, base, SS_CENTER, BOX_TITLE, CLASS_STATIC, box->title);
    at = put_item(at, base, SS_CENTER, BOX_TEXT, CLASS_STATIC, box->text);
    for (uint32_t i = 0; i < box->count; i++) {
        uint16_t code = box->codes[i] & (uint16_t) ~SEB_DEFBUTTON;

        at = put_item(at, base, WS_TABSTOP | (i == chosen ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
                      (WORD) (BOX_BUTTON + i), CLASS_BUTTON, code < SEB_CODES ? labels[code] : "");
    }
}

/* The places of the buttons' middles, by how many there are: halves, quarters, sixths. */
static int button_middle(int width, uint32_t count, uint32_t index)
{
    if (count == 1) {
        return width / 2;
    }
    if (count == 2) {
        return index == 0 ? width / 4 : width * 3 / 4;
    }

    return width * (int) (2U * index + 1U) / 6;
}

/* The box laid out as x10 and x04 are, its outer frame in screen pixels. */
static void lay_out(HWND dialog, const WhiteBox *box)
{
    RECT text = {0, 0, 0, 0};
    RECT window;
    RECT client;
    HDC dc = GetDC(dialog);
    HGDIOBJ font = GetStockObject(SYSTEM_FONT);
    HGDIOBJ old = SelectObject(dc, font);
    int lines = DrawTextA(dc, box->text, -1, &text, DT_CENTER | DT_CALCRECT) / BOX_LINE;
    int width;
    int height;
    int left;
    int top;
    int frame;

    SelectObject(dc, old);
    ReleaseDC(dialog, dc);
    if (lines < 1) {
        lines = 1;
    }
    width = text.right - text.left + 2 * BOX_MARGIN;
    if (width < BOX_MIN_WIDTH) {
        width = BOX_MIN_WIDTH;
    }
    height = BOX_BASE_HEIGHT + BOX_LINE * lines;
    SetWindowPos(dialog, 0, (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
                 (GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height, SWP_NOZORDER);
    GetWindowRect(dialog, &window);
    GetClientRect(dialog, &client);
    frame = (window.right - window.left - client.right) / 2;
    left = -frame;
    top = -frame;
    SetWindowPos(GetDlgItem(dialog, BOX_TITLE), 0, left, top + TITLE_TOP, width, BOX_LINE,
                 SWP_NOZORDER);
    SetWindowPos(GetDlgItem(dialog, BOX_TEXT), 0, left, top + TEXT_TOP, width, BOX_LINE * lines,
                 SWP_NOZORDER);
    for (uint32_t i = 0; i < box->count; i++) {
        SetWindowPos(GetDlgItem(dialog, (int) (BOX_BUTTON + i)), 0,
                     left + button_middle(width, box->count, i) - BUTTON_WIDTH / 2,
                     top + TEXT_TOP + BOX_LINE * lines + BUTTON_GAP, BUTTON_WIDTH, BUTTON_HEIGHT,
                     SWP_NOZORDER);
    }
}

static BOOL WINAPI box_procedure(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
    WhiteBox *box = (WhiteBox *) GetWindowLongA(dialog, DWL_USER);

    switch (message) {
    case WM_INITDIALOG:
        box = (WhiteBox *) lParam;
        SetWindowLongA(dialog, DWL_USER, (LONG) lParam);
        lay_out(dialog, box);
        box->modal_before = system_modal((uint32_t) (uintptr_t) dialog);
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC) wParam, TRANSPARENT);
        return (BOOL) (uintptr_t) GetStockObject(WHITE_BRUSH);
    case WM_COMMAND:
        if ((wParam & 0xFFFFU) >= BOX_BUTTON && (wParam & 0xFFFFU) < BOX_BUTTON + box->count) {
            EndDialog(dialog, box->slots[(wParam & 0xFFFFU) - BOX_BUTTON]);
            return TRUE;
        }
        for (uint32_t i = 0; (wParam & 0xFFFFU) == IDCANCEL && i < box->count; i++) {
            if ((box->codes[i] & (uint16_t) ~SEB_DEFBUTTON) == SEB_CANCEL) {
                EndDialog(dialog, box->slots[i]);
                return TRUE;
            }
        }
        return TRUE;
    default:
        return FALSE;
    }
}

int w16_white_box(W16Host *host, const char *title, const char *text, const uint16_t *codes)
{
    static WORD template[TEMPLATE_WORDS];
    WhiteBox box = {title, text, {0, 0, 0}, {0, 0, 0}, 0, 0};
    int chosen;

    for (uint32_t i = 0; i < BOX_BUTTONS; i++) {
        if (codes[i] != 0) {
            box.slots[box.count] = (uint8_t) (i + 1U);
            box.codes[box.count++] = codes[i];
        }
    }
    make_template(template, &box);
    host->boxing = true;
    chosen =
        DialogBoxIndirectParamA(GetModuleHandleA(0), template, 0, box_procedure, (LPARAM) &box);
    host->boxing = false;
    (void) system_modal(box.modal_before);

    return chosen > 0 ? chosen : 0;
}

/*
 * SysErrorBox(lpszText, lpszTitle, fuButton1, fuButton2, fuButton3): the white
 * box, the chosen button by its slot, 1 to 3, as Windows 3.1 documents it
 * (USER 320; PROVISIONAL with an empty slot before it: B8).
 */
cpu_next_t u16_SysErrorBox(W16Host *host, GuestRegs *regs)
{
    uint32_t text_far = w16_arg32(host, regs, 10);
    uint32_t title_far = w16_arg32(host, regs, 6);
    const uint16_t codes[BOX_BUTTONS] = {w16_arg16(host, regs, 4), w16_arg16(host, regs, 2),
                                         w16_arg16(host, regs, 0)};
    uint32_t length = 0;
    const char *text =
        cpu_string_at(host->vm, (uint16_t) (text_far >> 16), text_far & 0xFFFFU, &length);
    const char *title =
        cpu_string_at(host->vm, (uint16_t) (title_far >> 16), title_far & 0xFFFFU, &length);

    w16_set_ax(regs, (uint16_t) w16_white_box(host, title != 0 ? title : "", text != 0 ? text : "",
                                              codes));

    return CpuGoOn;
}
