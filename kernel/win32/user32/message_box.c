/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "font.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "gui_text.h"
#include "icon.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * MessageBoxA (ADR-107): a dialog of the system's dialog class, its text in
 * a STATIC and a BUTTON for each answer, run modally in the kernel. Its
 * loop is a dialog's: each message is taken as GetMessageA takes it, the
 * box's own keys are the box's as IsDialogMessageA makes them, and
 * everything else is dispatched to its window's procedure on this thread,
 * the owner's timers too (Q21MBOX). It sends its owner no WM_ENTERIDLE
 * (Q20MENU's first run waited for one). The owner is disabled while the box
 * is up and given back its activation and focus afterwards.
 *
 * The layout follows what Q21MBOX measured, in pixels, for Windows 95's
 * font; this font's text is narrower or wider, so the box is sized for it
 * (PROVISIONAL). The icons are pictures of my own, or Windows 95's in a
 * build made with them (FOREVER95_WIN95_ASSETS).
 *
 * The text is the box's own, not its STATIC's 128-byte title: a program's
 * messages run longer (Notepad's "Not enough memory" is 140 bytes). A line
 * wider than five eighths of the screen is broken at its last space before
 * that width (PROVISIONAL: Q21MBOX measured only lines broken by the
 * program), and a text longer than the box keeps is cut.
 */

#define MB_TYPEMASK 0x000FU
#define MB_ICONMASK 0x00F0U
#define MB_DEFMASK 0x0F00U

#define MB_ICONHAND 0x0010U
#define MB_ICONQUESTION 0x0020U
#define MB_ICONEXCLAMATION 0x0030U
#define MB_ICONASTERISK 0x0040U

#define MB_OK 0x0000U
#define MB_OKCANCEL 0x0001U
#define MB_ABORTRETRYIGNORE 0x0002U
#define MB_YESNOCANCEL 0x0003U
#define MB_YESNO 0x0004U
#define MB_RETRYCANCEL 0x0005U

#define IDABORT 3U
#define IDRETRY 4U
#define IDIGNORE 5U
#define IDYES 6U
#define IDNO 7U

#define DC_HASDEFID 0x534BU

#define WS_POPUP 0x80000000U
#define WS_CHILD 0x40000000U
#define WS_VISIBLE 0x10000000U
#define WS_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_TABSTOP 0x00010000U
#define DS_MODALFRAME 0x0080U
#define SS_LEFT 0x0000U
#define SS_NOPREFIX 0x0080U

/* The text's control id, and the icon's, as Windows 95 numbers them (Q21MBOX). */
#define MESSAGE_BOX_TEXT_ID 0xFFFFU

/* Q21MBOX's layout, in the client: 11 pixels round everything. */
#define MARGIN 11
#define ICON_SIZE 32
#define ICON_TEXT_LEFT 59
#define ICON_TEXT_TOP 20
#define BUTTON_WIDTH 75
#define BUTTON_HEIGHT 23
#define BUTTON_GAP 6
#define TEXT_TO_BUTTONS 15
#define ICON_TO_BUTTONS 17
#define LINE_HEIGHT 13
#define TEXT_RIGHT 9
#define TEXT_SLACK 8
#define TEXT_BOX_RIGHT 10

#define MESSAGE_BOX_TEXT_SIZE 1024U
/* The widest a line may be before it is broken, in pixels. */
#define MESSAGE_BOX_LINE_LIMIT (GUI_SCREEN_WIDTH * 5 / 8)
#define MESSAGE_BOX_CAPTION_SIZE 64U
#define MESSAGE_BOX_BUTTONS 3U
/* Boxes can open over boxes, one per nesting. */
#define MESSAGE_BOX_DEPTH 4U

typedef struct MessageBoxState
{
    uint32_t box;
    uint32_t owner;
    uint32_t ids[MESSAGE_BOX_BUTTONS];
    uint32_t count;
    uint32_t default_id;
    /* A box with only OK numbers it IDCANCEL, and answers IDOK for it (Q21MBOX, mb_ok). */
    bool lone_ok;
    /* The icon drawn, or NULL for none. */
    const GfxIcon *icon;
    bool done;
    uint32_t answer;
    /* The text as laid out, broken into lines. */
    char text[MESSAGE_BOX_TEXT_SIZE];
} MessageBoxState;

static MessageBoxState boxes[MESSAGE_BOX_DEPTH];

static MessageBoxState *state_of(uint32_t box)
{
    for (uint32_t index = 0; index < MESSAGE_BOX_DEPTH; index++) {
        if (boxes[index].box != 0 && boxes[index].box == box) {
            return &boxes[index];
        }
    }

    return NULL;
}

bool user32_is_message_box(uint32_t hwnd)
{
    return hwnd != 0 && state_of(hwnd) != NULL;
}

static const char *button_text(uint32_t id)
{
    switch (id) {
    case IDOK:
        return "OK";
    case IDCANCEL:
        return "Cancel";
    case IDABORT:
        return "&Abort";
    case IDRETRY:
        return "&Retry";
    case IDIGNORE:
        return "&Ignore";
    case IDYES:
        return "&Yes";
    default:
        return "&No";
    }
}

/* The buttons a type asks for, in order. */
static void buttons_of(MessageBoxState *state, uint32_t type)
{
    static const uint32_t sets[][MESSAGE_BOX_BUTTONS + 1] = {
        [MB_OK] = {1, IDCANCEL},
        [MB_OKCANCEL] = {2, IDOK, IDCANCEL},
        [MB_ABORTRETRYIGNORE] = {3, IDABORT, IDRETRY, IDIGNORE},
        [MB_YESNOCANCEL] = {3, IDYES, IDNO, IDCANCEL},
        [MB_YESNO] = {2, IDYES, IDNO},
        [MB_RETRYCANCEL] = {2, IDRETRY, IDCANCEL},
    };
    uint32_t kind = type & MB_TYPEMASK;

    if (kind > MB_RETRYCANCEL) {
        kind = MB_OK;
    }

    state->count = sets[kind][0];
    for (uint32_t index = 0; index < state->count; index++) {
        state->ids[index] = sets[kind][index + 1];
    }
    state->lone_ok = kind == MB_OK;

    uint32_t default_index = (type & MB_DEFMASK) >> 8;

    state->default_id = state->ids[default_index < state->count ? default_index : 0];
}

/* The picture an MB_ICON* asks for; a kind Windows 95 has none for draws none. */
static const GfxIcon *icon_of(uint32_t type)
{
    switch (type & MB_ICONMASK) {
    case MB_ICONHAND:
        return gfx_icon_system(GfxIconHand);
    case MB_ICONQUESTION:
        return gfx_icon_system(GfxIconQuestion);
    case MB_ICONEXCLAMATION:
        return gfx_icon_system(GfxIconExclamation);
    case MB_ICONASTERISK:
        return gfx_icon_system(GfxIconAsterisk);
    default:
        return NULL;
    }
}

/* The box's client: the dialog's face, and the icon where the text leaves room for it. */
static void paint_box(const GuiCall *call, uint32_t hwnd, const MessageBoxState *state)
{
    PAINTSTRUCT painted;
    uint32_t hdc = user32_begin_paint(call, hwnd, &painted);

    if (hdc == 0) {
        return;
    }

    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window != NULL && dc != NULL && surface != NULL && state->icon != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        gui_paint_icon(surface, &visible, window->client.left + MARGIN, window->client.top + MARGIN,
                       state->icon);
        user32_draw_end();
    }
    user32_end_paint(call, hdc);
}

/* How many lines the text has and how wide its widest is, in characters. */
static void measure(const char *text, uint32_t *lines_out, uint32_t *widest_out)
{
    uint32_t lines = 1;
    uint32_t width = 0;
    uint32_t widest = 0;

    for (const char *at = text; *at != '\0'; at++) {
        if (*at == '\n') {
            lines++;
            width = 0;
        } else if (*at != '\r') {
            width++;
            widest = width > widest ? width : widest;
        }
    }

    *lines_out = lines;
    *widest_out = widest;
}

/* The text a message box's text control draws, or NULL for any other window. */
const char *user32_message_box_text(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->id != MESSAGE_BOX_TEXT_ID) {
        return NULL;
    }

    const MessageBoxState *state = state_of(window->parent);

    return state != NULL ? state->text : NULL;
}

static uint32_t create_child(const GuiCall *call, uint32_t box, const char *class_name,
                             uint32_t style, RECT rect, uint32_t id, const char *text)
{
    User32Create request = {
        .ex_style = WS_EX_NOPARENTNOTIFY,
        .window_class = gui_class_find(&user32_desktop()->classes, call->context.pid, class_name),
        .style = WS_CHILD | WS_VISIBLE | style,
        .x = rect.left,
        .y = rect.top,
        .width = rect.right - rect.left,
        .height = rect.bottom - rect.top,
        .parent = box,
        .menu = id,
        .instance = USER32_IMAGE_BASE,
        .name = text,
        .class_name = class_name,
    };

    uint32_t hwnd = user32_create_window(call, &request);

    /*
     * Its text and buttons are in MS Sans Serif 8, as Windows 95's message
     * font names it (Q35FONT ncf: message), which is DEFAULT_GUI_FONT's.
     */
    if (hwnd != 0) {
        user32_send(call, hwnd, WM_SETFONT, gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT), FALSE, NULL);
    }

    return hwnd;
}

/*
 * The box, laid out as Q21MBOX measured: the text 11 pixels in, or past a
 * 32-pixel icon; the buttons 75 by 23, 6 apart and centred, 15 below the
 * text or 17 below the icon, and 11 above the bottom; the box as wide as the
 * wider of them needs, and in the middle of the screen (PROVISIONAL: Windows
 * 95's was a few pixels right and down of it).
 */
static uint32_t create_box(const GuiCall *call, MessageBoxState *state, const char *text,
                           const char *caption, uint32_t type)
{
    int32_t char_width = (int32_t) gfx_font_system()->maximum_width;
    bool icon = (type & MB_ICONMASK) != 0;

    state->icon = icon_of(type);
    uint32_t lines;
    uint32_t widest;

    gui_text_break_lines(state->text, sizeof(state->text), text,
                         MESSAGE_BOX_LINE_LIMIT / gfx_font_system()->maximum_width);
    text = state->text;
    measure(text, &lines, &widest);

    int32_t text_left = icon ? ICON_TEXT_LEFT : MARGIN;
    int32_t text_top = icon && lines == 1 ? ICON_TEXT_TOP : MARGIN;
    int32_t text_width = (int32_t) widest * char_width + TEXT_SLACK;
    int32_t text_height = (int32_t) lines * LINE_HEIGHT + 2;
    int32_t buttons_width =
        (int32_t) state->count * BUTTON_WIDTH + ((int32_t) state->count - 1) * BUTTON_GAP;
    int32_t client_width = buttons_width + 2 * MARGIN + 1;
    int32_t button_top = text_top + text_height + TEXT_TO_BUTTONS;

    if (text_left + text_width + TEXT_RIGHT > client_width) {
        client_width = text_left + text_width + TEXT_RIGHT;
    }
    if (icon && MARGIN + ICON_SIZE + ICON_TO_BUTTONS > button_top) {
        button_top = MARGIN + ICON_SIZE + ICON_TO_BUTTONS;
    }

    uint32_t style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME;
    RECT client = {0, 0, client_width, button_top + BUTTON_HEIGHT + MARGIN};
    RECT outer = gui_metrics_adjust(style, 0, client);
    int32_t width = outer.right - outer.left;
    int32_t height = outer.bottom - outer.top;

    User32Create request = {
        .ex_style = 0,
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, USER32_DIALOG_CLASS),
        .style = style,
        .x = (GUI_SCREEN_WIDTH - width) / 2,
        .y = (GUI_SCREEN_HEIGHT - height) / 2,
        .width = width,
        .height = height,
        .instance = USER32_IMAGE_BASE,
        .name = caption,
        .class_name = USER32_DIALOG_CLASS,
    };
    uint32_t box = user32_create_window(call, &request);

    if (box == 0) {
        return 0;
    }

    /* The text's control reaches across the box, as Windows 95's (Q21MBOX, mb_ok). */
    if (client_width - text_left - TEXT_BOX_RIGHT > text_width) {
        text_width = client_width - text_left - TEXT_BOX_RIGHT;
    }

    RECT text_rect = {text_left, text_top, text_left + text_width, text_top + text_height};

    (void) create_child(call, box, "STATIC", SS_LEFT | SS_NOPREFIX, text_rect, MESSAGE_BOX_TEXT_ID,
                        text);

    int32_t left = (client_width - buttons_width) / 2;

    for (uint32_t index = 0; index < state->count; index++) {
        uint32_t id = state->ids[index];
        RECT button = {left, button_top, left + BUTTON_WIDTH, button_top + BUTTON_HEIGHT};

        (void) create_child(call, box, "BUTTON",
                            WS_TABSTOP |
                                (id == state->default_id ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
                            button, id, state->lone_ok ? "OK" : button_text(id));
        left += BUTTON_WIDTH + BUTTON_GAP;
    }

    return box;
}

static bool has_button(const MessageBoxState *state, uint32_t id)
{
    for (uint32_t index = 0; index < state->count; index++) {
        if (state->ids[index] == id) {
            return true;
        }
    }

    return false;
}

/*
 * A button pressed, or Enter and Esc as the dialog keys make them, reach
 * the box as WM_COMMAND. Esc is IDCANCEL, which only a box with Cancel or
 * with OK alone answers to (Q21MBOX, mb_yesno and mb_calc).
 */
uint32_t user32_message_box_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                      uint32_t wparam, uint32_t lparam)
{
    MessageBoxState *state = state_of(hwnd);

    switch (message) {
    case WM_COMMAND:
        if (state != NULL && has_button(state, wparam & 0xFFFFU)) {
            state->answer = state->lone_ok ? IDOK : (wparam & 0xFFFFU);
            state->done = true;
        }
        return 0;
    case WM_PAINT:
        if (state != NULL) {
            paint_box(call, hwnd, state);
            return 0;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case DM_GETDEFID:
        return state != NULL ? state->default_id | (DC_HASDEFID << 16) : 0;
    case WM_CLOSE:
        if (state != NULL && has_button(state, IDCANCEL)) {
            state->answer = state->lone_ok ? IDOK : IDCANCEL;
            state->done = true;
        }
        return 0;
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/*
 * The owner is told of a box coming up over it as Windows 95 tells it
 * (Q21MBOX): disabled first, which takes its focus, then deactivated as the
 * box is shown, then placed behind the box. Once the box has an answer the
 * owner is enabled, and the box's going hands it the foreground back.
 */
uint32_t user32_message_box(GuiCall *call, uint32_t owner, const char *text, const char *caption,
                            uint32_t type)
{
    MessageBoxState *state = NULL;

    for (uint32_t index = 0; index < MESSAGE_BOX_DEPTH && state == NULL; index++) {
        if (boxes[index].box == 0) {
            state = &boxes[index];
        }
    }
    if (state == NULL || !gui_op_may_block(call->op)) {
        return 0;
    }

    memset(state, 0, sizeof(*state));
    buttons_of(state, type);

    const GuiWindow *owner_window = user32_window(owner);

    if (owner_window == NULL || owner_window->owner_tid != call->context.tid) {
        owner = 0;
    }

    uint32_t box = create_box(call, state, text, caption, type);

    if (box == 0) {
        return 0;
    }

    state->box = box;
    state->owner = owner;

    bool owner_was_disabled = owner != 0 && user32_enable_window(call, owner, false);
    user32_show(call, box);
    if (owner != 0) {
        WINDOWPOS behind = {owner, box, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE};

        user32_send_with(call, owner, WM_WINDOWPOSCHANGING, 0, &behind, sizeof(behind), NULL, NULL);
    }
    user32_set_focus(call, user32_dialog_item(box, state->default_id));

    while (!state->done && user32_window(box) != NULL) {
        MSG message;

        if (!user32_get_message(call, &message)) {
            /* A WM_QUIT ends the box unanswered and is left for the program's own loop. */
            user32_post_quit(call, message.wParam);
            break;
        }
        /* What the box hands back to dispatch it has already translated. */
        uint32_t taken = user32_dialog_key(call, box, &message, 0);

        if (taken == 1U) {
            continue;
        }
        if (taken == 0U) {
            (void) user32_translate(call, &message);
        }
        (void) user32_dispatch(call, &message);
    }

    uint32_t answer = state->answer;

    if (owner != 0 && !owner_was_disabled) {
        (void) user32_enable_window(call, owner, true);
    }
    if (user32_window(box) != NULL) {
        user32_destroy_window(call, box);
    }
    memset(state, 0, sizeof(*state));

    return answer;
}

/*
 * The box is brought forward over its disabled owner, whose place behind it
 * is told again (Q21MBOX, mb_owner_click); there is no sound.
 */
void user32_message_box_to_front(const GuiCall *call, uint32_t owner)
{
    for (uint32_t index = 0; index < MESSAGE_BOX_DEPTH; index++) {
        const GuiWindow *box = user32_window(boxes[index].box);

        if (box == NULL || boxes[index].owner != owner) {
            continue;
        }

        WINDOWPOS behind = {
            owner, boxes[index].box, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE};

        user32_send_with(call, owner, WM_WINDOWPOSCHANGING, 0, &behind, sizeof(behind), NULL, NULL);
        gui_window_raise(&user32_desktop()->windows, box);
    }
}

/* The strings are the program's and are copied; a NULL caption is "Error", as Windows 95's. */
LONG WINAPI u32_MessageBoxA(DWORD hWnd, const char *lpText, const char *lpCaption, DWORD uType)
{
    GuiCall call;
    char text[MESSAGE_BOX_TEXT_SIZE];
    char caption[MESSAGE_BOX_CAPTION_SIZE];
    uint32_t answer = 0;

    gui_gateway_enter(&call, GuiOpMessageBox);

    text[0] = '\0';
    memcpy(caption, "Error", sizeof("Error"));
    /* A text longer than the box keeps is shown cut. */
    if (lpText != NULL && process_user_string(text, sizeof(text), lpText) == UserAccessFault) {
        text[0] = '\0';
    }
    if (lpCaption != NULL &&
        process_user_string(caption, sizeof(caption), lpCaption) != UserAccessOk) {
        memcpy(caption, "Error", sizeof("Error"));
    }

    answer = user32_message_box(&call, hWnd, text, caption, uType);

    gui_gateway_leave(&call);

    return (LONG) answer;
}
