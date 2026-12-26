/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1994 David W. Metcalfe (functions marked "From Wine")
 * Copyright 1995, 1996 William Magro (functions marked "From Wine")
 * Copyright 1996, 1997 Frans van Dorsselaer (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gui_paint.h"
#include "gui_text.h"
#include "libk.h"
#include "process.h"
#include "text.h"
#include "user32_internal.h"

/*
 * The EDIT system class, single line (ADR-097). Its text is the window's
 * own, so WM_GETTEXT and WM_SETTEXT reach it as they reach any title, up to
 * 32,766 characters, a longer one cut to them (Q102WTXT, ADR-284); the
 * selection is an anchor and the caret, in characters. What it sends its
 * parent and when it draws are Windows 95's (Q16EDIT): every change is
 * EN_UPDATE, then a redraw with WM_CTLCOLOREDIT, then EN_CHANGE; taking the
 * focus redraws and sends EN_SETFOCUS, losing it sends EN_KILLFOCUS; and a
 * WM_PAINT asks for the colours twice, erasing and then writing, once more
 * for text before a selection shown (Q33COMBO). Inside a combo box, which
 * it knows by ES_COMBO, it tells its box rather than its parent and hands
 * the box the keys that work its list (ADR-137).
 *
 * Cut, copy and paste go through the clipboard, as the keys a multi-line
 * box takes for them do (Q22MEMO). The box keeps one undo, its text before
 * its last change, characters typed in a row being one change; undoing
 * swaps the two and leaves the caret at the start (Q26RBTN, edit_undo). Its
 * context menu is the multi-line box's. Shift with Home, End and the arrows
 * extends the selection, and a double click selects the word under it
 * (ADR-097). Not built: a selection dragged with the mouse (PROVISIONAL).
 *
 * A box with ES_AUTOHSCROLL scrolls its text sideways by whole characters to
 * keep its caret in view (Q97EDIT, gui_line_scrolled). In one without it a
 * character that would not fit is refused (Q97EDIT, narrow), a paste stops at
 * the first one, and a longer text that it is given stays where it is, the
 * caret at its edge (PROVISIONAL). Either way a paste ends with the
 * clipboard's first line (PROVISIONAL).
 */

#define EDIT_DLGCODE (DLGC_WANTCHARS | DLGC_HASSETSEL | DLGC_WANTARROWS)

static GuiWindows *windows_of(void)
{
    return &user32_desktop()->windows;
}

static const char *edit_text(const GuiWindow *window)
{
    return gui_window_text(windows_of(), window);
}

static uint32_t text_length(const GuiWindow *window)
{
    return (uint32_t) strlen(edit_text(window));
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
        const char *text = edit_text(window);

        /* No room in the text store for it is no undo. */
        window->edit_can_undo =
            gui_window_run_set(windows_of(), &window->edit_undo_run, text, (uint32_t) strlen(text));
    }
    window->edit_typing = typing;
}

static bool focused(uint32_t hwnd)
{
    return user32_desktop()->focus == hwnd;
}

/*
 * Where the text goes, in the client's coordinates: one line of the box's
 * font, inside what its border keeps clear (user32_edit_inset; Q16EDIT, a
 * client edge alone: the caret at 1,1; Q35FONT erc, a border drawn inside:
 * 2,2,78,18 in 80x22, and 2,0,78,20 once the line is 20 high); a box with
 * neither starts at its corner, as a combo box's edit does (Q33COMBO,
 * cd_drop).
 */
static RECT format_rect(const GuiWindow *window, const GfxFace *face)
{
    int32_t width = window->client.right - window->client.left;
    int32_t height = window->client.bottom - window->client.top;
    int32_t line = gfx_face_height(face);
    RECT inset = user32_edit_inset(window, line);
    RECT rect = {inset.left, inset.top, width - inset.right, height};

    rect.bottom = rect.top + line < height ? rect.top + line : height;

    return rect;
}

/* The first character shown, which a text made shorter behind the box's back may no longer have. */
static uint32_t first_shown(const GuiWindow *window)
{
    uint32_t length = text_length(window);

    return window->edit_first < length ? window->edit_first : length;
}

/* Where a character boundary is, in the client's coordinates: left of it before the first shown. */
static int32_t character_x(const GuiWindow *window, const GfxFace *face, uint32_t index)
{
    const char *text = edit_text(window);
    uint32_t first = first_shown(window);
    int32_t left = format_rect(window, face).left;

    return index >= first ? left + gfx_text_width(face, text + first, index - first, NULL)
                          : left - gfx_text_width(face, text + index, first - index, NULL);
}

/*
 * The caret to the boundary before @p index, at the top of the line. Where
 * the text ends with the line, it stays in the line's last column (Q97EDIT,
 * t24: the text's end at 115 and the caret at 114).
 */
static void caret_to(uint32_t hwnd, const GuiWindow *window, uint32_t index)
{
    GfxFace face = user32_window_face(window);
    RECT format = format_rect(window, &face);
    int32_t x = character_x(window, &face, index);
    int32_t most = format.right - user32_edit_caret_width(&face);

    user32_caret_move(hwnd, x < most ? x : most, format.top);
}

/* The caret brought into view where the box may scroll: whether that moved the text. */
static bool scroll_to_caret(GuiWindow *window)
{
    uint32_t first = first_shown(window);

    if ((window->style & ES_AUTOHSCROLL) != 0) {
        GfxFace face = user32_window_face(window);
        RECT format = format_rect(window, &face);

        first = gui_line_scrolled(&face, edit_text(window), text_length(window), first,
                                  window->edit_caret, format.right - format.left);
    }

    bool moved = first != window->edit_first;

    window->edit_first = first;

    return moved;
}

static void notify(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_COMMAND, (window->id & 0xFFFFU) | (code << 16), hwnd,
                    NULL);
    }
}

/*
 * The brush the parent answers WM_CTLCOLOREDIT with, as a colour; a
 * read-only or disabled box asks WM_CTLCOLORSTATIC instead, and is the
 * button face a dialog answers that with (SHOTSR3's R08: REGEDIT's Edit
 * String box, its value's name read-only; Q100EDIT s3 and s4).
 */
static User32Fill ask_colours(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    const GuiWindow *window = user32_window(hwnd);
    bool inert = window != NULL && (window->style & (ES_READONLY | WS_DISABLED)) != 0;
    uint32_t brush = 0;

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, inert ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT, hdc, hwnd,
                    &brush);
    }

    return user32_control_fill(hdc, brush, inert ? GUI_COLOR_BTNFACE : GUI_COLOR_WINDOW);
}

GfxColor user32_edit_text_colour(const GuiWindow *window, const GuiDc *dc)
{
    return (window->style & WS_DISABLED) != 0 ? gui_system_color(GUI_COLOR_GRAYTEXT)
                                              : dc->text_color;
}

const GfxColor *user32_edit_text_back(const GuiDc *dc)
{
    return dc->background_mode == GUI_BK_OPAQUE ? &dc->background_color : NULL;
}

/* The selection shows while the box has the focus, or always with ES_NOHIDESEL. */
static bool selection_shows(uint32_t hwnd, const GuiWindow *window)
{
    return selection_start(window) != selection_end(window) &&
           (focused(hwnd) || (window->style & ES_NOHIDESEL) != 0);
}

/*
 * The box drawn with @p client as its client on @p surface: the whole
 * client in `fill`, the frame, the text from the first character shown, as
 * many whole ones as the line takes, and the selection, where it shows, in
 * the highlight colours. With `whole` false only the selection is drawn: what
 * turns selected is written in the highlight colours, which need nothing from
 * the parent.
 */
static void draw_box(GfxSurface *surface, const GuiRegion *visible, RECT client, uint32_t hwnd,
                     const GuiWindow *window, const GuiDc *dc, User32Fill fill, bool whole)
{
    GfxFace face = user32_window_face(window);
    RECT format = format_rect(window, &face);
    int32_t x = client.left + format.left;
    int32_t y = client.top + format.top;
    const char *text = edit_text(window);
    uint32_t first = first_shown(window);
    uint32_t past = first + gui_line_takes(&face, text + first, text_length(window) - first,
                                           format.right - format.left);
    uint32_t start = selection_start(window) > first ? selection_start(window) : first;
    uint32_t end = selection_end(window) < past ? selection_end(window) : past;

    if (whole) {
        if (!fill.hollow) {
            gui_paint_fill(surface, visible, client, fill.color);
        }
        user32_edit_draw_border(surface, visible, window, client);
        gui_paint_text(surface, visible, x, y, &face, text + first, past - first,
                       user32_edit_text_colour(window, dc), user32_edit_text_back(dc));
    }
    if (selection_shows(hwnd, window) && start < end) {
        GfxColor highlight = gui_system_color(GUI_COLOR_HIGHLIGHT);

        gui_paint_text(surface, visible, client.left + character_x(window, &face, start), y, &face,
                       text + start, end - start, gui_system_color(GUI_COLOR_HIGHLIGHTTEXT),
                       &highlight);
    }
}

/* The box drawn on the screen through its DC, and the caret placed. */
static void draw_runs(uint32_t hwnd, uint32_t hdc, User32Fill fill, bool whole)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GuiRegion visible;

    user32_visible(window, dc->clip, &visible);
    user32_draw_begin(&visible);
    draw_box(surface, &visible, window->client, hwnd, window, dc, fill, whole);
    user32_draw_end();

    if (focused(hwnd)) {
        caret_to(hwnd, window, window->edit_caret);
    }
}

/*
 * WM_PAINT with a DC in its wParam: two asks for the colours with that DC,
 * then the box drawn into it as into its client, from the DC's origin: the
 * client filled unless the brush is hollow, the frame and the text. Nothing
 * is validated and the screen is left alone, so the paint owed follows
 * (Q100EDIT memory, s0 and s1).
 */
static void print_into(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    User32Fill fill = ask_colours(call, hwnd, hdc);

    fill = ask_colours(call, hwnd, hdc);

    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = dc != NULL ? user32_dc_surface(dc) : NULL;

    if (window == NULL || surface == NULL) {
        return;
    }

    int32_t left = gui_dc_screen_x(dc, 0);
    int32_t top = gui_dc_screen_y(dc, 0);
    RECT client = {left, top, left + (window->client.right - window->client.left),
                   top + (window->client.bottom - window->client.top)};
    RECT limit = gui_rect_intersect(dc->clip, client);
    GuiRegion visible;

    user32_dc_drawing(dc, limit);
    if (!user32_dc_visible(dc, limit, &visible)) {
        return;
    }
    user32_dc_begin(dc, &visible);
    draw_box(surface, &visible, client, hwnd, window, dc, fill, true);
    user32_dc_end(dc, &visible, limit);
}

/* The whole box, after one ask for its colours, as a change draws it (Q16EDIT). */
static void draw_text(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    draw_runs(hwnd, hdc, ask_colours(call, hwnd, hdc), true);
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
        const GuiWindow *window = user32_window(hwnd);
        uint32_t asks = 2;
        User32Fill fill = {gui_system_color(GUI_COLOR_WINDOW), false};

        /*
         * The colours are asked for once for the background, then once for
         * each run of unselected text written: the run before a selection
         * shown, if there is one, and the run after it, which goes on to
         * the box's edge; a selected run asks for nothing (Q33COMBO: two
         * asks for no selection or all of it, three for 1..3 of 8 in
         * cb_edit).
         */
        if (window != NULL && selection_shows(hwnd, window) && selection_start(window) > 0) {
            asks = 3;
        }
        for (uint32_t ask = 0; ask < asks; ask++) {
            fill = ask_colours(call, hwnd, hdc);
        }
        draw_runs(hwnd, hdc, fill, true);
        user32_end_paint(call, hdc);
    }
}

/* A change to the text, told as Windows 95 tells it, with the caret in view. */
static void changed(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        (void) scroll_to_caret(window);
    }
    notify(call, hwnd, EN_UPDATE);
    redraw_now(call, hwnd);
    notify(call, hwnd, EN_CHANGE);
}

/*
 * The caret moved with nothing selected any more. The box is drawn again if
 * something was, or if the text scrolled, after one ask for its colours
 * (PROVISIONAL: Q97EDIT read the places, not the messages).
 */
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
    if (scroll_to_caret(window) || had_selection) {
        redraw_now(call, hwnd);
    } else if (focused(hwnd)) {
        caret_to(hwnd, window, index);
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

    char *text = gui_window_text_resize(windows_of(), window, length);

    memmove(text + from, text + to, length - to + 1);
    (void) gui_window_text_resize(windows_of(), window, length - (to - from));
    window->edit_anchor = from;
    window->edit_caret = from;

    return true;
}

/*
 * How many of these characters there is room for in place of the selection:
 * within the limit, and in a box without ES_AUTOHSCROLL as many as still fit
 * in the line.
 */
static uint32_t room_for(const GuiWindow *window, const char *bytes, uint32_t count)
{
    const char *text = edit_text(window);
    uint32_t length = text_length(window);
    uint32_t start = selection_start(window);
    uint32_t end = selection_end(window);
    uint32_t kept = length - (end - start);
    uint32_t most = window->edit_limit != 0 && window->edit_limit < GUI_EDIT_TEXT_MOST
                        ? window->edit_limit
                        : GUI_EDIT_TEXT_MOST;

    if (kept >= most) {
        return 0;
    }
    if (count > most - kept) {
        count = most - kept;
    }
    if ((window->style & ES_AUTOHSCROLL) != 0) {
        return count;
    }

    GfxFace face = user32_window_face(window);
    RECT format = format_rect(window, &face);
    int32_t room = format.right - format.left - gfx_text_width(&face, text, start, NULL) -
                   gfx_text_width(&face, text + end, length - end, NULL);
    uint32_t taken = 0;

    while (taken < count) {
        room -= gfx_face_advance(&face, (uint8_t) bytes[taken]);
        if (room < 0) {
            break;
        }
        taken++;
    }

    return taken;
}

static bool key_down(uint32_t vk)
{
    return (user32_desktop()->key_state[vk] & GUI_KEY_DOWN) != 0;
}

static const char *selected_text(uint32_t hwnd, uint32_t *length_out)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return NULL;
    }

    const char *text = edit_text(window) + selection_start(window);

    *length_out = (uint32_t) strlen(text);

    return text;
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

    return user32_clipboard_put_text(call, hwnd, selected_text, length) ? length : 0;
}

/* A cut sends the box WM_COPY, as a multi-line one does (Q26RBTN, memo_cut). */
/*
 * The box is sent WM_COPY, and what it answers says whether the text may go:
 * one that could not be copied, with the clipboard open elsewhere, stays, as
 * on Windows 95 (PROVISIONAL).
 */
static void cut(const GuiCall *call, uint32_t hwnd)
{
    uint32_t copied = 0;

    if (user32_edit_read_only(user32_window(hwnd))) {
        return;
    }
    user32_send(call, hwnd, WM_COPY, 0, 0, &copied);

    GuiWindow *window = user32_window(hwnd);

    if (copied != 0 && window != NULL && has_selection(window) && delete_range(window, 0, 0)) {
        changed(call, hwnd);
    }
}

/* A text's first line in place of the selection, as much of it as fits; false when nothing changed.
 */
static bool put_in(GuiWindow *window, const char *bytes, uint32_t length)
{
    bool any = delete_range(window, 0, 0);
    uint32_t count = 0;

    if (!any) {
        remember(window, false);
    }
    while (count < length && bytes[count] != '\r' && bytes[count] != '\n') {
        count++;
    }
    count = room_for(window, bytes, count);

    uint32_t length_now = text_length(window);
    char *text =
        count != 0 ? gui_window_text_resize(windows_of(), window, length_now + count) : NULL;

    if (text != NULL) {
        memmove(text + window->edit_caret + count, text + window->edit_caret,
                length_now - window->edit_caret + 1);
        memcpy(text + window->edit_caret, bytes, count);
        window->edit_caret += count;
        window->edit_anchor = window->edit_caret;
        any = true;
    }

    return any;
}

static void paste(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t length;
    const char *bytes = user32_clipboard_text(call, &length);

    if (window != NULL && !user32_edit_read_only(window) && bytes != NULL && length != 0 &&
        put_in(window, bytes, length)) {
        changed(call, hwnd);
    }
}

/*
 * EM_REPLACESEL: the program's text goes in as a pasted one does, into a
 * read-only box too, as one change, and can be taken back only when the
 * program says so. The answer is the multi-line box's (PROVISIONAL).
 */
static uint32_t on_replace_selection(const GuiCall *call, uint32_t hwnd, bool can_undo,
                                     uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);
    const char *bytes;
    uint32_t length = user32_edit_program_text(lparam, &bytes);

    if (window != NULL && put_in(window, bytes, length)) {
        window->edit_can_undo = window->edit_can_undo && can_undo;
        changed(call, hwnd);
    }

    return 1;
}

static uint32_t on_char(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (character != USER32_EDIT_COPY_KEY && user32_edit_read_only(window))) {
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
    case USER32_EDIT_COPY_KEY:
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

    char typed = (char) character;

    if (character < 0x20U || character == 0x7FU || room_for(window, &typed, 1) == 0) {
        return 0;
    }

    uint32_t length;

    if (!delete_range(window, 0, 0)) {
        remember(window, true);
    }
    length = text_length(window);

    char *text = gui_window_text_resize(windows_of(), window, length + 1);

    if (text == NULL) {
        return 0;
    }
    memmove(text + window->edit_caret + 1, text + window->edit_caret,
            length - window->edit_caret + 1);
    text[window->edit_caret] = typed;
    window->edit_caret++;
    window->edit_anchor = window->edit_caret;
    window->edit_typing = true;
    changed(call, hwnd);

    return 0;
}

static uint32_t on_set_selection(const GuiCall *call, uint32_t hwnd, uint32_t start, uint32_t end);

/*
 * The caret moved by a key to @p index: with Shift held the selection runs
 * from its anchor to there, as EM_SETSEL would set it, else the caret stands
 * alone (Q100ESEL, sr1 to shome).
 */
static void move_caret(const GuiCall *call, uint32_t hwnd, uint32_t index, bool extend)
{
    const GuiWindow *window = user32_window(hwnd);

    if (extend && window != NULL) {
        (void) on_set_selection(call, hwnd, window->edit_anchor, index);
    } else {
        place_caret(call, hwnd, index);
    }
}

static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t key)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t length = text_length(window);
    uint32_t caret = window->edit_caret;
    bool shift = key_down(VK_SHIFT);

    switch (key) {
    /*
     * An arrow leaves from the caret, whichever end of the selection it is
     * at, not from the end on the arrow's side (Q100ESEL, left, right, left2
     * and right2). Up and Down are Left and Right in a box of one line, but
     * in a combo box's, whose list has taken them (Q115READ, down).
     */
    case VK_LEFT:
    case VK_UP:
        move_caret(call, hwnd, caret > 0 ? caret - 1 : 0, shift);
        break;
    case VK_RIGHT:
    case VK_DOWN:
        move_caret(call, hwnd, caret < length ? caret + 1 : length, shift);
        break;
    case VK_HOME:
        move_caret(call, hwnd, 0, shift);
        break;
    case VK_END:
        move_caret(call, hwnd, length, shift);
        break;
    case VK_DELETE:
        if (shift) {
            cut(call, hwnd);
        } else if (!user32_edit_read_only(window) && delete_range(window, caret, caret + 1)) {
            changed(call, hwnd);
        }
        break;
    case VK_INSERT:
        if (shift) {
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
 * A new font: kept, and a focused box's caret made again as high as it is
 * and put back at its place (PROVISIONAL: Wine's EDIT does so; nothing
 * measured a font changed under the caret).
 */
static uint32_t on_set_font(uint32_t hwnd, uint32_t font, bool redraw)
{
    user32_set_window_font(hwnd, font, redraw);

    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        (void) scroll_to_caret(window);
    }
    if (window != NULL && focused(hwnd)) {
        GfxFace face = user32_window_face(window);

        user32_caret_create(hwnd, user32_edit_caret_width(&face), gfx_face_height(&face),
                            GuiCaretSolid);
        caret_to(hwnd, window, window->edit_caret);
    }

    return 0;
}

/* EM_GETRECT: where the text goes, in the client's coordinates (Q35FONT ctlm, erc). */
static uint32_t on_get_rect(uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || lparam == 0) {
        return 0;
    }

    GfxFace face = user32_window_face(window);
    RECT rect = format_rect(window, &face);

    (void) process_copy_out((void *) (uintptr_t) lparam, &rect, sizeof(rect));

    return 0;
}

/* The character boundary that @p x stands for, a click's and EM_CHARFROMPOS's alike. */
static uint32_t index_at(const GuiWindow *window, int32_t x)
{
    GfxFace face = user32_window_face(window);
    uint32_t first = first_shown(window);

    return first + gui_line_index_at(&face, edit_text(window) + first, text_length(window) - first,
                                     x - format_rect(window, &face).left);
}

/*
 * EM_POSFROMCHAR: a character's left edge, left of the client for one before
 * the first shown (Q97EDIT, p0: down to -105), -1 for one that the text does
 * not have (Q97EDIT, focus). The place down is 0 in a one-line box, as Win32
 * documents it (PROVISIONAL: no trace printed it).
 */
static uint32_t on_position_of(uint32_t hwnd, uint32_t index)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || index >= text_length(window)) {
        return UINT32_MAX;
    }

    GfxFace face = user32_window_face(window);

    return (uint32_t) character_x(window, &face, index) & 0xFFFFU;
}

/* EM_CHARFROMPOS (Q97EDIT, cf); -1 outside the client, as Win32 documents it (PROVISIONAL). */
static uint32_t on_character_at(uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);

    if (window == NULL || x < 0 || y < 0 || x >= window->client.right - window->client.left ||
        y >= window->client.bottom - window->client.top) {
        return UINT32_MAX;
    }

    return index_at(window, x);
}

/*
 * A click takes the focus and puts the caret at the character boundary
 * nearest to it, and the box keeps the pointer until the button is let go
 * (Q16EDIT, click: the release is not hit-tested).
 */
static uint32_t on_button_down(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    int32_t x = (int16_t) (lparam & 0xFFFFU);

    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    place_caret(call, hwnd, index_at(window, x));

    /* The box holds the pointer until it is let go, as a selection by dragging would need. */
    user32_desktop()->capture = hwnd;

    return 0;
}

/* The character under @p x, past the text's end its length. */
static uint32_t character_under(const GuiWindow *window, int32_t x)
{
    GfxFace face = user32_window_face(window);
    int32_t left = format_rect(window, &face).left;
    uint32_t length = text_length(window);

    for (uint32_t index = first_shown(window); index < length; index++) {
        left += gfx_face_advance(&face, (uint8_t) edit_text(window)[index]);
        if (x < left) {
            return index;
        }
    }

    return length;
}

static bool blank(char letter)
{
    return letter == ' ' || letter == '\t';
}

/*
 * A double click selects the word under it with the blanks after it, as the
 * edit's word break goes, the caret at the end (PROVISIONAL: run 12's
 * SHOTSPA2 double-clicked a number in Paint's Attributes box and typed over
 * it whole; how words end in other text was not measured).
 */
static uint32_t on_double_click(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    (void) on_button_down(call, hwnd, lparam);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t length = text_length(window);
    uint32_t start = character_under(window, (int16_t) (lparam & 0xFFFFU));
    uint32_t end = start;
    const char *text = edit_text(window);

    while (start > 0 && !blank(text[start - 1])) {
        start--;
    }
    while (end < length && !blank(text[end])) {
        end++;
    }
    while (end < length && blank(text[end])) {
        end++;
    }
    (void) on_set_selection(call, hwnd, start, end);

    return 0;
}

static uint32_t on_button_up(const GuiCall *call, uint32_t hwnd)
{
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }

    return 0;
}

/*
 * Gaining the focus redraws the box, as its selection comes into view, then
 * tells EN_SETFOCUS (Q16EDIT); with ES_NOHIDESEL nothing changes to see,
 * and it only tells (Q33COMBO, focus).
 */
static uint32_t on_set_focus(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    bool keeps_look = window != NULL && (window->style & ES_NOHIDESEL) != 0;
    GfxFace face = user32_window_face(window);

    user32_caret_create(hwnd, user32_edit_caret_width(&face), gfx_face_height(&face),
                        GuiCaretSolid);
    if (!keeps_look) {
        redraw_now(call, hwnd);
    }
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
    if (window != NULL && has_selection(window) && (window->style & ES_NOHIDESEL) == 0) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }
    /* A combo box's edit tells its box with the box's own message (Q33COMBO, focus: WM_USER+0x24).
     */
    if (window != NULL && (window->style & ES_COMBO) != 0 && window->parent != 0) {
        user32_send(call, window->parent, USER32_COMBO_EDIT_LEFT, 0, 0, NULL);
        return 0;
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

/*
 * How many runs of text a change of selection writes unselected, each
 * asking for the colours once. Only what changed is drawn: the old and the
 * new selection when only one of them is there, the stretch between their
 * other ends when one end is shared, and both whole when neither is (that
 * last case is PROVISIONAL: no trace has it). Text turning selected is
 * written in the highlight colours and asks for nothing.
 */
static uint32_t runs_unselected(uint32_t old_start, uint32_t old_end, uint32_t new_start,
                                uint32_t new_end, bool *drawn)
{
    bool had = old_start != old_end;
    bool has = new_start != new_end;

    *drawn = had || has;
    if (!had) {
        return 0;
    }
    if (!has) {
        return 1;
    }
    if (old_start == new_start) {
        *drawn = old_end != new_end;
        return old_end > new_end ? 1U : 0U;
    }
    if (old_end == new_end) {
        return old_start < new_start ? 1U : 0U;
    }

    return old_start < new_start || old_end > new_end ? 1U : 0U;
}

/*
 * EM_SETSEL: -1 reaches the end. Where a selection shows, with the focus or
 * ES_NOHIDESEL, the change is drawn at once (Q33COMBO, focus: 0..7 to 0..0
 * asks once, and 0..0 to 0..7 inside WM_SETFOCUS asks nothing; btn_click:
 * 0..0 to 0..7 right after WM_SETTEXT, nothing; cb_edit: 0..0 to 1..3 while
 * unfocused, nothing; Q26RBTN, edit_all: 0..10 to 10..10, once).
 */
static uint32_t on_set_selection(const GuiCall *call, uint32_t hwnd, uint32_t start, uint32_t end)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t length = text_length(window);
    uint32_t anchor = start > length ? length : start;
    uint32_t caret = end > length ? length : end;
    uint32_t old_start = selection_start(window);
    uint32_t old_end = selection_end(window);
    /* The same selection again draws nothing (Q31DLGX, ndc_edit). */
    bool changed = anchor != window->edit_anchor || caret != window->edit_caret;

    window->edit_anchor = anchor;
    window->edit_caret = caret;
    window->edit_typing = false;
    /* It scrolls the caret into view (Q97EDIT, setsel), and then all of the box is drawn. */
    if (scroll_to_caret(window)) {
        redraw_now(call, hwnd);
        return TRUE;
    }
    if (!changed || (!focused(hwnd) && (window->style & ES_NOHIDESEL) == 0)) {
        return TRUE;
    }

    bool drawn;
    uint32_t asks =
        runs_unselected(old_start, old_end, selection_start(window), selection_end(window), &drawn);
    uint32_t hdc = 0;

    if (drawn && gui_window_shown(&user32_desktop()->windows, window)) {
        hdc = user32_window_dc(call, hwnd);
    }
    if (hdc == 0) {
        if (focused(hwnd)) {
            caret_to(hwnd, window, caret);
        }
        return TRUE;
    }

    User32Fill fill = {gui_system_color(GUI_COLOR_WINDOW), false};

    for (uint32_t ask = 0; ask < asks; ask++) {
        fill = ask_colours(call, hwnd, hdc);
    }
    draw_runs(hwnd, hdc, fill, asks > 0);
    user32_end_paint(call, hdc);

    return TRUE;
}

/* EM_SCROLLCARET: nothing after an EM_SETSEL, which has done it already (Q97EDIT, scroll). */
static uint32_t on_scroll_caret(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && scroll_to_caret(window)) {
        redraw_now(call, hwnd);
    }

    return TRUE;
}

/*
 * New text starts with the caret at its start, shown from there (Q97EDIT,
 * settext), and is told as a change, but is drawn only from the next
 * WM_PAINT, and the caret moves only then (Q16EDIT, settext).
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
    window->edit_first = 0;
    window->edit_can_undo = false;
    window->edit_typing = false;
    /* A combo box's edit tells its box nothing of text the box set (Q33COMBO, cb_sel). */
    if ((window->style & ES_COMBO) == 0) {
        notify(call, hwnd, EN_UPDATE);
        notify(call, hwnd, EN_CHANGE);
    }

    window = user32_window(hwnd);
    if (window != NULL) {
        /* Painted again later, with no erase (Q33COMBO, cb_sel: PAINT ed without ERASEBKGND). */
        user32_invalidate_client(window, window->client, false, false);
        user32_queue_changed(window->owner_tid);
    }

    return TRUE;
}

/* WM_CLEAR takes the selection out and leaves the clipboard alone (Q22MEMO). */
static uint32_t on_clear(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && !user32_edit_read_only(window) && has_selection(window) &&
        delete_range(window, 0, 0)) {
        changed(call, hwnd);
    }

    return 0;
}

/*
 * The box erases nothing and asks nothing: its paint asks its parent twice,
 * and fills (Q33COMBO, dlg: ed's ERASEBKGND answered at once, then two
 * WM_CTLCOLOREDIT from its WM_PAINT; Q16EDIT counts two in all).
 */
static uint32_t on_erase(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    (void) call;
    (void) hwnd;
    (void) hdc;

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

    /*
     * The two texts change places: the one shown is kept as the next undo,
     * and the undo's run is given back once it is shown. No room for the
     * swap leaves both as they were.
     */
    GuiWindows *windows = windows_of();
    const char *shown = edit_text(window);
    GuiTextRun before = window->edit_undo_run;
    GuiTextRun after = {0, 0};
    const char *was = gui_window_run_text(windows, before);
    uint32_t was_length = (uint32_t) strlen(was);

    if (!gui_window_run_set(windows, &after, shown, (uint32_t) strlen(shown))) {
        return FALSE;
    }

    char *text = gui_window_text_resize(windows, window, was_length);

    if (text == NULL) {
        gui_window_run_release(windows, &after);
        return FALSE;
    }
    memcpy(text, was, was_length + 1U);
    gui_window_run_release(windows, &before);
    window->edit_undo_run = after;
    window->edit_anchor = 0;
    window->edit_caret = 0;
    window->edit_first = 0;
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

/* The box whose next character is eaten, a key pressed meanwhile undoing that. */
static uint32_t eating;

/*
 * A box made with WS_BORDER and no client edge draws its border itself, a
 * line of the window frame's colour round its client, and its window loses
 * the style before its frame is reckoned, so its client is all of it, as
 * Windows 95's EDIT does (Q26RBTN, create: both bordered boxes' first
 * WM_SIZE is their whole 160x22 and 180x110).
 */
static void take_border(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->style & WS_BORDER) == 0 ||
        (window->ex_style & WS_EX_CLIENTEDGE) != 0) {
        return;
    }

    window->style &= ~WS_BORDER;
    window->edit_border = true;
    window->client = user32_client_of(window, window->window);
}

int32_t user32_edit_caret_width(const GfxFace *face)
{
    GfxFace system = user32_font_face(0);

    return gui_font_base_width(&system) > gfx_face_average(face) ? 1 : 2;
}

/*
 * What a read-only box refuses is as on Windows 95 (PROVISIONAL): every
 * character but Ctrl+C, Delete, a cut (which does not even copy), a paste and
 * a clear. The program's EM_REPLACESEL, EM_UNDO and WM_SETTEXT it takes as any
 * box does.
 */
bool user32_edit_read_only(const GuiWindow *window)
{
    return window != NULL && (window->style & ES_READONLY) != 0;
}

uint32_t user32_edit_set_read_only(uint32_t hwnd, bool read_only)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        window->style = read_only ? window->style | ES_READONLY : window->style & ~ES_READONLY;
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return TRUE;
}

void user32_edit_draw_border(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                             RECT client)
{
    if (window->edit_border) {
        GfxColor frame = gui_system_color(GUI_COLOR_WINDOWFRAME);
        RECT sides[4] = {
            {client.left, client.top, client.right, client.top + 1},
            {client.left, client.bottom - 1, client.right, client.bottom},
            {client.left, client.top, client.left + 1, client.bottom},
            {client.right - 1, client.top, client.right, client.bottom},
        };

        for (uint32_t side = 0; side < 4; side++) {
            gui_paint_fill(surface, visible, sides[side], frame);
        }
    }
}

/* From Wine's EDIT_SetRectNP (user32/edit.c), changed November 2026. */
RECT user32_edit_inset(const GuiWindow *window, int32_t line_height)
{
    int32_t height = window->client.bottom - window->client.top;
    RECT inset = {0, 0, 0, 0};

    if (window->edit_border) {
        inset.left = 2;
        inset.right = 2;
        if (height >= line_height + 4) {
            inset.top = 2;
            inset.bottom = 2;
        }
    } else if ((window->style & WS_BORDER) != 0 || (window->ex_style & WS_EX_CLIENTEDGE) != 0) {
        inset.left = 1;
        inset.right = 1;
        if (height >= line_height + 2) {
            inset.top = 1;
            inset.bottom = 1;
        }
    }

    return inset;
}

uint32_t user32_edit_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    if (message == WM_NCCREATE) {
        GuiWindow *creating = user32_window(hwnd);

        if (creating != NULL && (creating->style & ES_MULTILINE) == 0) {
            creating->text_cut = true;
        }
        take_border(hwnd);
    }

    GuiWindow *made = message == WM_CREATE ? user32_window(hwnd) : NULL;

    /*
     * USER keeps the box's text apart from the box's own (Q100DLGX): the text
     * it was made with, then whatever WM_SETTEXT gives it in its own process
     * (Q63WIN edit_set), but not what is typed into it.
     */
    if (made != NULL) {
        const char *text = edit_text(made);

        (void) gui_window_run_set(windows_of(), &made->edit_kept_run, text,
                                  (uint32_t) strlen(text));
        made->edit_keeps = true;
    } else if (message == WM_SETTEXT) {
        (void) user32_keep_program_text(hwnd, (const char *) (uintptr_t) lparam);
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & ES_MULTILINE) != 0) {
        return user32_memo_procedure(call, hwnd, message, wparam, lparam);
    }

    switch (message) {
    case WM_GETDLGCODE:
        return EDIT_DLGCODE | user32_combo_edit_dialog_code(call, hwnd, lparam);
    /*
     * Windows 95's EDIT answers these, and WM_CAPTURECHANGED, with 1
     * (Q26RBTN). One made with text tells its parent of it, as a change
     * (Q31DLGX, arr_setup).
     */
    case WM_CREATE:
        if (window != NULL && edit_text(window)[0] != '\0') {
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
    /*
     * Keys and characters are answered with 1, a combo box's edit handing
     * the ones that work the list on; its WM_SYSKEYDOWN of Alt with an
     * arrow is answered with 0 (Q33COMBO, type_d, keys_d, enter_drop,
     * altdn_d; ADR-137).
     */
    case WM_CHAR:
        if (eating == hwnd) {
            eating = 0;
            return 1;
        }
        if (!user32_combo_edit_char(call, hwnd, wparam)) {
            (void) on_char(call, hwnd, wparam);
        }
        return 1;
    case WM_KEYDOWN:
        eating = 0;
        if (!user32_combo_edit_key(call, hwnd, message, wparam)) {
            (void) on_key_down(call, hwnd, wparam);
        }
        return 1;
    case WM_SYSKEYDOWN:
        eating = 0;
        if (user32_combo_edit_key(call, hwnd, message, wparam)) {
            /*
             * Alt with an arrow eats the character that follows, which Alt
             * makes as it is let go when the arrow is the keypad's: Alt+Up's
             * is 8, a Backspace that would take the text (Q33COMBO, altup_d).
             */
            eating = hwnd;
            return 0;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    /* Typing stops at the limit; 0 lifts it (PROVISIONAL: the most a box this size takes). */
    case EM_LIMITTEXT: {
        /* Answered with 1 (Q33COMBO, cb_edit). */
        GuiWindow *limited = user32_window(hwnd);

        if (limited != NULL) {
            limited->edit_limit = wparam;
        }
        return 1;
    }
    case EM_GETLIMITTEXT: {
        const GuiWindow *limited = user32_window(hwnd);

        /* With none set, what the box can keep (PROVISIONAL: Windows 95's default not measured). */
        return limited != NULL && limited->edit_limit != 0 ? limited->edit_limit
                                                           : GUI_EDIT_TEXT_MOST;
    }
    /* A double click is a second press (PROVISIONAL: Windows 95 selects a word). */
    case WM_LBUTTONDOWN:
        return on_button_down(call, hwnd, lparam);
    case WM_LBUTTONDBLCLK:
        return on_double_click(call, hwnd, lparam);
    case WM_LBUTTONUP:
        return on_button_up(call, hwnd);
    case EM_GETSEL:
        return on_get_selection(hwnd, wparam, lparam);
    case EM_SETSEL:
        return on_set_selection(call, hwnd, wparam, lparam);
    case EM_SCROLLCARET:
        return on_scroll_caret(call, hwnd);
    /* A one-line box answers with a character, not a line (Q97EDIT, fv). */
    case EM_GETFIRSTVISIBLELINE:
        return window != NULL ? first_shown(window) : 0;
    case EM_POSFROMCHAR:
        return on_position_of(hwnd, wparam);
    case EM_CHARFROMPOS:
        return on_character_at(hwnd, lparam);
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
    case EM_REPLACESEL:
        return on_replace_selection(call, hwnd, wparam != 0, lparam);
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
    case EM_SETREADONLY:
        return user32_edit_set_read_only(hwnd, wparam != 0);
    case WM_CONTEXTMENU:
        return on_context_menu(call, hwnd, lparam);
    case WM_CAPTURECHANGED:
        return 1;
    case WM_CLEAR:
        return on_clear(call, hwnd);
    case WM_ERASEBKGND:
        return on_erase(call, hwnd, wparam);
    case WM_PAINT:
        if (wparam != 0) {
            print_into(call, hwnd, wparam);
            return 0;
        }
        paint(call, hwnd);
        return 1;
    /* Enabled or disabled, the box is owed a paint in its new colours (Q100EDIT enable, disable).
     */
    case WM_ENABLE: {
        GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            user32_invalidate(window, window->client, true, false);
            user32_queue_changed(window->owner_tid);
        }
        return 0;
    }
    case WM_SETREDRAW:
        /* A box keeps drawing as it changes (PROVISIONAL); it never hides for it. */
        return 0;
    case WM_SETFONT:
        return on_set_font(hwnd, wparam, lparam != 0);
    case WM_GETFONT:
        return user32_window_font(hwnd);
    case EM_GETRECT:
        return on_get_rect(hwnd, lparam);
    case WM_SETCURSOR:
        return user32_edit_cursor(call, hwnd, wparam, lparam);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
