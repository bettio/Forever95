/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "font.h"
#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The EDIT system class, single line (ADR-097). Its text is the window's
 * own, so WM_GETTEXT and WM_SETTEXT reach it as they reach any title; the
 * selection is an anchor and the caret, in characters. What it sends its
 * parent and when it draws are Windows 95's (Q16EDIT): every change is
 * EN_UPDATE, then a redraw with WM_CTLCOLOREDIT, then EN_CHANGE; taking the
 * focus redraws and sends EN_SETFOCUS, losing it sends EN_KILLFOCUS; and a
 * WM_PAINT asks for the colours twice, erasing and then writing.
 *
 * Cut, copy and paste go through the clipboard, as the keys a multi-line
 * box takes for them do (Q22MEMO). The box keeps one undo, its text before
 * its last change, characters typed in a row being one change; undoing
 * swaps the two and leaves the caret at the start (Q26RBTN, edit_undo). Its
 * context menu is the multi-line box's. Not built: selection with Shift or the
 * mouse, scrolling the text sideways and more than one line (PROVISIONAL).
 * A character that would not fit in the box is refused, as a box without
 * ES_AUTOHSCROLL refuses it, and a paste stops at the first one that does
 * not, or at the end of the clipboard's first line (PROVISIONAL).
 */

/* Where the text starts in the client, and so where the caret is at its start (Q16EDIT). */
#define EDIT_MARGIN 1

/* The caret is one pixel wide and as high as the font (PROVISIONAL: never read back). */
#define EDIT_CARET_WIDTH 1

#define EDIT_DLGCODE (DLGC_WANTCHARS | DLGC_HASSETSEL | DLGC_WANTARROWS)

static uint32_t text_length(const GuiWindow *window)
{
    return (uint32_t) strlen(window->title);
}

static uint32_t selection_start(const GuiWindow *window)
{
    return window->edit_anchor < window->edit_caret ? window->edit_anchor : window->edit_caret;
}

static uint32_t selection_end(const GuiWindow *window)
{
    return window->edit_anchor < window->edit_caret ? window->edit_caret : window->edit_anchor;
}

static bool has_selection(const GuiWindow *window)
{
    return window->edit_anchor != window->edit_caret;
}

/*
 * The text as it is, kept before a change, unless the change is a character
 * typed right after another, which the undo already covers.
 */
static void remember(GuiWindow *window, bool typing)
{
    if (!(typing && window->edit_typing && window->edit_can_undo)) {
        memcpy(window->edit_undo, window->title, sizeof(window->edit_undo));
        window->edit_can_undo = true;
    }
    window->edit_typing = typing;
}

static bool focused(uint32_t hwnd)
{
    return user32_desktop()->focus == hwnd;
}

static int32_t character_x(uint32_t index)
{
    return EDIT_MARGIN + (int32_t) (index * gfx_font_system()->width);
}

static void notify(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_COMMAND, (window->id & 0xFFFFU) | (code << 16), hwnd,
                    NULL);
    }
}

/* The brush the parent answers WM_CTLCOLOREDIT with, as a colour. */
static GfxColor ask_colours(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t brush = 0;
    GfxColor fill;

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLOREDIT, hdc, hwnd, &brush);
    }
    if (!user32_brush_color(brush, &fill)) {
        fill = gui_system_color(GUI_COLOR_WINDOW);
    }

    return fill;
}

static void fill_client(uint32_t hwnd, uint32_t hdc, GfxColor fill)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (window == NULL || dc == NULL || surface == NULL) {
        return;
    }

    user32_visible(window, dc->clip, &visible);
    user32_draw_begin(&visible);
    gui_paint_fill(surface, &visible, window->client, fill);
    user32_draw_end();
}

/*
 * The whole client in the parent's colours, the text from the margin, and
 * the selection, while the box has the focus, in the highlight colours.
 */
static void draw_text(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    GfxColor fill = ask_colours(call, hwnd, hdc);
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GuiRegion visible;
    int32_t x = window->client.left + EDIT_MARGIN;
    int32_t y = window->client.top + EDIT_MARGIN;
    uint32_t length = text_length(window);
    uint32_t start = selection_start(window);
    uint32_t end = selection_end(window);

    user32_visible(window, dc->clip, &visible);
    user32_draw_begin(&visible);
    gui_paint_fill(surface, &visible, window->client, fill);
    gui_paint_text(surface, &visible, x, y, window->title, length, dc->text_color, NULL);
    if (focused(hwnd) && start != end) {
        GfxColor highlight = gui_system_color(GUI_COLOR_HIGHLIGHT);

        gui_paint_text(surface, &visible, window->client.left + character_x(start), y,
                       window->title + start, end - start,
                       gui_system_color(GUI_COLOR_HIGHLIGHTTEXT), &highlight);
    }
    user32_draw_end();

    if (focused(hwnd)) {
        user32_caret_move(hwnd, character_x(window->edit_caret), EDIT_MARGIN);
    }
}

static void redraw_now(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t hdc;

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    hdc = user32_window_dc(call, hwnd);
    if (hdc != 0) {
        draw_text(call, hwnd, hdc);
        user32_end_paint(call, hdc);
    }
}

static void paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT painted;
    uint32_t hdc = user32_begin_paint(call, hwnd, &painted);

    if (hdc != 0) {
        draw_text(call, hwnd, hdc);
        user32_end_paint(call, hdc);
    }
}

/* A change to the text, told as Windows 95 tells it. */
static void changed(const GuiCall *call, uint32_t hwnd)
{
    notify(call, hwnd, EN_UPDATE);
    redraw_now(call, hwnd);
    notify(call, hwnd, EN_CHANGE);
}

/* The caret moved with nothing selected any more; the highlight goes if there was one. */
static void place_caret(const GuiCall *call, uint32_t hwnd, uint32_t index)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    bool had_selection = has_selection(window);

    window->edit_anchor = index;
    window->edit_caret = index;
    window->edit_typing = false;
    if (had_selection) {
        redraw_now(call, hwnd);
    } else if (focused(hwnd)) {
        user32_caret_move(hwnd, character_x(index), EDIT_MARGIN);
    }
}

/* The selection, or from..to when there is none, taken out; false when that is nothing. */
static bool delete_range(GuiWindow *window, uint32_t from, uint32_t to)
{
    uint32_t length = text_length(window);

    if (has_selection(window)) {
        from = selection_start(window);
        to = selection_end(window);
    }
    if (to > length || from >= to) {
        return false;
    }

    remember(window, false);
    memmove(window->title + from, window->title + to, length - to + 1);
    window->edit_anchor = from;
    window->edit_caret = from;

    return true;
}

/* Whether the text with one more character still fits in the box. */
static bool room_for_one_more(const GuiWindow *window)
{
    uint32_t length = text_length(window) - (selection_end(window) - selection_start(window));
    int32_t client_width = window->client.right - window->client.left;

    return length + 1 < GUI_WINDOW_TITLE_SIZE &&
           character_x(length + 1) + EDIT_MARGIN <= client_width;
}

static bool key_down(uint32_t vk)
{
    return (user32_desktop()->key_state[vk] & GUI_KEY_DOWN) != 0;
}

/* The selection, if any, put on the clipboard as the box's; how much, as WM_COPY answers (Q26RBTN).
 */
static uint32_t copy(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !has_selection(window)) {
        return 0;
    }

    uint32_t length = selection_end(window) - selection_start(window);

    (void) user32_clipboard_put_text(call, hwnd, window->title + selection_start(window), length);

    return length;
}

/* A cut sends the box WM_COPY, as a multi-line one does (Q26RBTN, memo_cut). */
static void cut(const GuiCall *call, uint32_t hwnd)
{
    user32_send(call, hwnd, WM_COPY, 0, 0, NULL);

    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && has_selection(window) && delete_range(window, 0, 0)) {
        changed(call, hwnd);
    }
}

/* The clipboard's first line in place of the selection, as much of it as fits. */
static void paste(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t length;
    const char *bytes = user32_clipboard_text(call, &length);

    if (window == NULL || bytes == NULL || length == 0) {
        return;
    }

    bool any = delete_range(window, 0, 0);

    if (!any) {
        remember(window, false);
    }
    for (uint32_t index = 0; index < length && bytes[index] != '\r' && bytes[index] != '\n' &&
                             room_for_one_more(window);
         index++) {
        uint32_t text = text_length(window);

        memmove(window->title + window->edit_caret + 1, window->title + window->edit_caret,
                text - window->edit_caret + 1);
        window->title[window->edit_caret] = bytes[index];
        window->edit_caret++;
        window->edit_anchor = window->edit_caret;
        any = true;
    }
    if (any) {
        changed(call, hwnd);
    }
}

static uint32_t on_char(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    if (character == VK_BACK) {
        uint32_t caret = window->edit_caret;

        if (delete_range(window, caret > 0 ? caret - 1 : 0, caret)) {
            changed(call, hwnd);
        }
        return 0;
    }
    /* Ctrl+C, X and V arrive as characters, and act there (Q22MEMO). */
    switch (character) {
    case 0x03U:
        (void) copy(call, hwnd);
        return 0;
    case 0x18U:
        cut(call, hwnd);
        return 0;
    case 0x16U:
        paste(call, hwnd);
        return 0;
    default:
        break;
    }
    if (character < 0x20U || character == 0x7FU || !room_for_one_more(window)) {
        return 0;
    }

    uint32_t length;

    if (!delete_range(window, 0, 0)) {
        remember(window, true);
    }
    length = text_length(window);
    memmove(window->title + window->edit_caret + 1, window->title + window->edit_caret,
            length - window->edit_caret + 1);
    window->title[window->edit_caret] = (char) character;
    window->edit_caret++;
    window->edit_anchor = window->edit_caret;
    window->edit_typing = true;
    changed(call, hwnd);

    return 0;
}

static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t key)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t length = text_length(window);
    uint32_t caret = window->edit_caret;

    switch (key) {
    case VK_LEFT:
        place_caret(call, hwnd,
                    has_selection(window) ? selection_start(window)
                    : caret > 0           ? caret - 1
                                          : 0);
        break;
    case VK_RIGHT:
        place_caret(call, hwnd,
                    has_selection(window) ? selection_end(window)
                    : caret < length      ? caret + 1
                                          : length);
        break;
    case VK_HOME:
        place_caret(call, hwnd, 0);
        break;
    case VK_END:
        place_caret(call, hwnd, length);
        break;
    case VK_DELETE:
        if (key_down(VK_SHIFT)) {
            cut(call, hwnd);
        } else if (delete_range(window, caret, caret + 1)) {
            changed(call, hwnd);
        }
        break;
    case VK_INSERT:
        if (key_down(VK_SHIFT)) {
            paste(call, hwnd);
        } else if (key_down(VK_CONTROL)) {
            (void) copy(call, hwnd);
        }
        break;
    default:
        break;
    }

    return 0;
}

/*
 * A click takes the focus and puts the caret at the character boundary
 * nearest to it, and the box keeps the pointer until the button is let go
 * (Q16EDIT, click: the release is not hit-tested).
 */
static uint32_t on_button_down(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t width = (int32_t) gfx_font_system()->width;

    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    int32_t index = (x - EDIT_MARGIN + width / 2) / width;
    uint32_t length = text_length(window);

    if (index < 0) {
        index = 0;
    }
    place_caret(call, hwnd, (uint32_t) index > length ? length : (uint32_t) index);

    /* The box holds the pointer until it is let go, as a selection by dragging would need. */
    user32_desktop()->capture = hwnd;

    return 0;
}

static uint32_t on_button_up(const GuiCall *call, uint32_t hwnd)
{
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }

    return 0;
}

static uint32_t on_set_focus(const GuiCall *call, uint32_t hwnd)
{
    user32_caret_create(hwnd, EDIT_CARET_WIDTH, (int32_t) gfx_font_system()->height, GuiCaretSolid);
    redraw_now(call, hwnd);
    notify(call, hwnd, EN_SETFOCUS);

    return 0;
}

/*
 * A selection shown is taken off from the box's next WM_PAINT, not at once
 * (Q31DLGX, ndc_push).
 */
static uint32_t on_kill_focus(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    user32_caret_destroy(hwnd);
    if (window != NULL && has_selection(window)) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }
    notify(call, hwnd, EN_KILLFOCUS);

    return 0;
}

/* EM_GETSEL answers the selection in one DWORD, and also through wParam and lParam if given. */
static uint32_t on_get_selection(uint32_t hwnd, uint32_t start_address, uint32_t end_address)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t start = selection_start(window);
    uint32_t end = selection_end(window);

    if (start_address != 0) {
        (void) process_copy_out((void *) (uintptr_t) start_address, &start, sizeof(start));
    }
    if (end_address != 0) {
        (void) process_copy_out((void *) (uintptr_t) end_address, &end, sizeof(end));
    }

    return (start & 0xFFFFU) | (end << 16);
}

/* EM_SETSEL: -1 reaches the end; drawn only while the box shows a selection, focused. */
static uint32_t on_set_selection(const GuiCall *call, uint32_t hwnd, uint32_t start, uint32_t end)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t length = text_length(window);
    uint32_t anchor = start > length ? length : start;
    uint32_t caret = end > length ? length : end;
    /* The same selection again draws nothing (Q31DLGX, ndc_edit). */
    bool changed = anchor != window->edit_anchor || caret != window->edit_caret;

    window->edit_anchor = anchor;
    window->edit_caret = caret;
    window->edit_typing = false;
    if (changed && focused(hwnd)) {
        redraw_now(call, hwnd);
    }

    return TRUE;
}

/*
 * New text starts with the caret at its start and is told as a change, but
 * is drawn only from the next WM_PAINT, and the caret moves only then
 * (Q16EDIT, settext).
 */
static uint32_t on_set_text(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    (void) user32_def_window_proc(call, hwnd, WM_SETTEXT, wparam, lparam);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return FALSE;
    }

    window->edit_anchor = 0;
    window->edit_caret = 0;
    window->edit_can_undo = false;
    window->edit_typing = false;
    notify(call, hwnd, EN_UPDATE);
    notify(call, hwnd, EN_CHANGE);

    window = user32_window(hwnd);
    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return TRUE;
}

/* WM_CLEAR takes the selection out and leaves the clipboard alone (Q22MEMO). */
static uint32_t on_clear(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && has_selection(window) && delete_range(window, 0, 0)) {
        changed(call, hwnd);
    }

    return 0;
}

static uint32_t on_erase(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    fill_client(hwnd, hdc, ask_colours(call, hwnd, hdc));

    return TRUE;
}

/*
 * The text before the last change comes back, and what was there becomes
 * the undo, so a second undo redoes; told as a change, and drawn from the
 * next WM_PAINT with the caret at the start (Q26RBTN, edit_undo).
 */
static uint32_t undo(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !window->edit_can_undo) {
        return FALSE;
    }

    char current[GUI_WINDOW_TITLE_SIZE];

    memcpy(current, window->title, sizeof(current));
    memcpy(window->title, window->edit_undo, sizeof(window->title));
    memcpy(window->edit_undo, current, sizeof(window->edit_undo));
    window->edit_anchor = 0;
    window->edit_caret = 0;
    window->edit_typing = false;
    notify(call, hwnd, EN_UPDATE);
    notify(call, hwnd, EN_CHANGE);

    window = user32_window(hwnd);
    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return TRUE;
}

static uint32_t on_context_menu(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    User32EditState state = {window->edit_can_undo, selection_start(window), selection_end(window),
                             text_length(window)};

    return user32_edit_context_menu(call, hwnd, lparam, &state);
}

uint32_t user32_edit_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & ES_MULTILINE) != 0) {
        return user32_memo_procedure(call, hwnd, message, wparam, lparam);
    }

    switch (message) {
    case WM_GETDLGCODE:
        return EDIT_DLGCODE;
    /*
     * Windows 95's EDIT answers these, and WM_CAPTURECHANGED, with 1
     * (Q26RBTN). One made with text tells its parent of it, as a change
     * (Q31DLGX, arr_setup).
     */
    case WM_CREATE:
        if (window != NULL && window->title[0] != '\0') {
            notify(call, hwnd, EN_UPDATE);
            notify(call, hwnd, EN_CHANGE);
        }
        return 1;
    case WM_SETFOCUS:
        (void) on_set_focus(call, hwnd);
        return 1;
    case WM_KILLFOCUS:
        (void) on_kill_focus(call, hwnd);
        return 1;
    case WM_CHAR:
        return on_char(call, hwnd, wparam);
    case WM_KEYDOWN:
        return on_key_down(call, hwnd, wparam);
    /* A double click is a second press (PROVISIONAL: Windows 95 selects a word). */
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        return on_button_down(call, hwnd, lparam);
    case WM_LBUTTONUP:
        return on_button_up(call, hwnd);
    case EM_GETSEL:
        return on_get_selection(hwnd, wparam, lparam);
    case EM_SETSEL:
        return on_set_selection(call, hwnd, wparam, lparam);
    case WM_SETTEXT:
        return on_set_text(call, hwnd, wparam, lparam);
    /* The Calculator copies its display through a hidden box with WM_CUT. */
    case WM_CUT:
        cut(call, hwnd);
        return 0;
    case WM_COPY:
        return copy(call, hwnd);
    case WM_PASTE:
        paste(call, hwnd);
        return 1;
    case EM_UNDO:
    case WM_UNDO:
        return undo(call, hwnd);
    case EM_CANUNDO: {
        const GuiWindow *window = user32_window(hwnd);

        return window != NULL && window->edit_can_undo ? TRUE : FALSE;
    }
    case EM_EMPTYUNDOBUFFER: {
        GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            window->edit_can_undo = false;
        }
        return 0;
    }
    case WM_CONTEXTMENU:
        return on_context_menu(call, hwnd, lparam);
    case WM_CAPTURECHANGED:
        return 1;
    case WM_CLEAR:
        return on_clear(call, hwnd);
    case WM_ERASEBKGND:
        return on_erase(call, hwnd, wparam);
    case WM_PAINT:
        paint(call, hwnd);
        return 1;
    case WM_SETREDRAW:
        /* A box keeps drawing as it changes (PROVISIONAL); it never hides for it. */
        return 0;
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
