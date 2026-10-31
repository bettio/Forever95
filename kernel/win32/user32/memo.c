/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "font.h"
#include "gui_gdi.h"
#include "gui_paint.h"
#include "gui_text.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The EDIT system class with ES_MULTILINE: Notepad's text box (Q22MEMO). The
 * single-line box keeps its few characters in its title (edit.c); this one
 * keeps up to 65535 in the kernel, as Windows 95 keeps an edit's text out of
 * the program's heap (Q22MEMO handle: EM_GETHANDLE's handle means nothing to
 * LocalLock). Its lines, words and undo are gui_text's.
 *
 * Every character is the font's one cell wide (Spleen's, ADR-074). A line is
 * as high as Windows 95's font for it: 15 for SYSTEM_FIXED_FONT, which
 * Notepad sets, 16 for the system font (Q22MEMO, Q06METR), the glyph at its
 * top. The format rect is the client inset by one pixel left, right and top,
 * cut to whole lines (Q22MEMO format: 1,1,271,151). There are no scroll bars
 * yet (NP3): the first line shown and the sideways offset are kept here.
 */

#define MEMO_CAPACITY 8U
#define MEMO_TEXT_BYTES 0x10000U
#define MEMO_MARGIN 1
/* What EM_LIMITTEXT(0) makes it on Windows 95 (Q22MEMO answers). */
#define MEMO_LIMIT_MAX 0xFFFFU
/* Before any EM_LIMITTEXT, as Win32 documents it (PROVISIONAL: not measured). */
#define MEMO_LIMIT_DEFAULT 0x7FFFU
#define MEMO_LINE_HEIGHT 16
#define MEMO_FIXED_LINE_HEIGHT 15
/* Where Windows 95 parks the caret when its place is out of view (Q22MEMO). */
#define MEMO_CARET_PARKED (-20000)
#define MEMO_CARET_WIDTH 1
#define SYSTEM_FIXED_FONT 16U
#define MEMO_DLGCODE (DLGC_WANTCHARS | DLGC_HASSETSEL | DLGC_WANTALLKEYS | DLGC_WANTARROWS)

typedef struct Memo
{
    /* 0 while the slot is free. */
    uint32_t hwnd;
    uint32_t owner_pid;
    PhysAllocator *allocator;
    PhysRange text_range;
    PhysRange undo_range;
    GuiText text;
    uint32_t first_line;
    int32_t x_offset;
    uint32_t font;
    bool format_lines;
    bool no_redraw;
    bool modified;
} Memo;

static Memo memos[MEMO_CAPACITY];

static Memo *memo_of(uint32_t hwnd)
{
    for (uint32_t index = 0; index < MEMO_CAPACITY; index++) {
        if (hwnd != 0 && memos[index].hwnd == hwnd) {
            return &memos[index];
        }
    }

    return NULL;
}

static void release(Memo *memo)
{
    phys_release_range(memo->allocator, memo->text_range);
    phys_release_range(memo->allocator, memo->undo_range);
    memset(memo, 0, sizeof(*memo));
}

/* Its text, from the title it was created with, and its undo: 128 KiB of the kernel's. */
static Memo *memo_create(uint32_t hwnd, uint32_t pid, const char *title)
{
    VmSpace *space = process_space();

    for (uint32_t index = 0; index < MEMO_CAPACITY; index++) {
        Memo *memo = &memos[index];

        if (memo->hwnd != 0) {
            continue;
        }
        if (space == NULL ||
            phys_allocate_aligned_range(space->allocator, MEMO_TEXT_BYTES, PHYS_FRAME_SIZE,
                                        &memo->text_range) != PhysOk) {
            return NULL;
        }
        if (phys_allocate_aligned_range(space->allocator, MEMO_TEXT_BYTES, PHYS_FRAME_SIZE,
                                        &memo->undo_range) != PhysOk) {
            phys_release_range(space->allocator, memo->text_range);
            return NULL;
        }
        memo->hwnd = hwnd;
        memo->owner_pid = pid;
        memo->allocator = space->allocator;
        gui_text_init(&memo->text, phys_to_virt(memo->text_range.base), MEMO_TEXT_BYTES,
                      phys_to_virt(memo->undo_range.base), MEMO_TEXT_BYTES, MEMO_LIMIT_DEFAULT);

        uint32_t length = (uint32_t) strlen(title);

        memcpy(memo->text.bytes, title, length);
        gui_text_reset(&memo->text, length);
        return memo;
    }

    return NULL;
}

void user32_memo_forget(uint32_t hwnd)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        release(memo);
    }
}

void user32_memo_release_owner(uint32_t pid)
{
    for (uint32_t index = 0; index < MEMO_CAPACITY; index++) {
        if (memos[index].hwnd != 0 && memos[index].owner_pid == pid) {
            release(&memos[index]);
        }
    }
}

uint32_t user32_memo_live(void)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < MEMO_CAPACITY; index++) {
        live += memos[index].hwnd != 0 ? 1U : 0U;
    }

    return live;
}

bool user32_memo_text(uint32_t hwnd, char *out, uint32_t size)
{
    const Memo *memo = memo_of(hwnd);

    if (memo == NULL || size == 0) {
        return false;
    }

    uint32_t length = memo->text.length < size - 1 ? memo->text.length : size - 1;

    memcpy(out, memo->text.bytes, length);
    out[length] = '\0';

    return true;
}

bool user32_memo_copy_out(uint32_t hwnd, char *out, uint32_t room, uint32_t *length_out)
{
    const Memo *memo = memo_of(hwnd);
    char nothing = '\0';

    if (memo == NULL || room == 0) {
        return false;
    }

    uint32_t length = memo->text.length < room - 1 ? memo->text.length : room - 1;

    if (!process_copy_out(out, memo->text.bytes, length) ||
        !process_copy_out(out + length, &nothing, 1)) {
        length = 0;
    }
    *length_out = length;

    return true;
}

static int32_t line_height(const Memo *memo)
{
    return memo->font != 0 && memo->font == gui_gdi_stock(SYSTEM_FIXED_FONT)
               ? MEMO_FIXED_LINE_HEIGHT
               : MEMO_LINE_HEIGHT;
}

/* The format rect, in the client's coordinates. */
static RECT format_rect(const GuiWindow *window, const Memo *memo)
{
    int32_t width = window->client.right - window->client.left;
    int32_t height = window->client.bottom - window->client.top;
    int32_t lines = (height - 2 * MEMO_MARGIN) / line_height(memo);
    RECT rect;

    if (lines < 1) {
        lines = 1;
    }
    rect.left = MEMO_MARGIN;
    rect.top = MEMO_MARGIN;
    rect.right = width - MEMO_MARGIN;
    rect.bottom = MEMO_MARGIN + lines * line_height(memo);

    return rect;
}

static uint32_t visible_lines(const GuiWindow *window, const Memo *memo)
{
    RECT rect = format_rect(window, memo);

    return (uint32_t) ((rect.bottom - rect.top) / line_height(memo));
}

/* A box with neither a horizontal bar nor ES_AUTOHSCROLL wraps its lines at its width. */
static GuiTextLayout layout_of(const GuiWindow *window, const Memo *memo)
{
    GuiTextLayout layout;
    RECT rect = format_rect(window, memo);

    layout.cell = (int32_t) gfx_font_system()->width;
    layout.width =
        (window->style & (WS_HSCROLL | ES_AUTOHSCROLL)) == 0 ? rect.right - rect.left : 0;

    return layout;
}

static uint32_t selection_start(const GuiWindow *window)
{
    return window->edit_anchor < window->edit_caret ? window->edit_anchor : window->edit_caret;
}

static uint32_t selection_end(const GuiWindow *window)
{
    return window->edit_anchor < window->edit_caret ? window->edit_caret : window->edit_anchor;
}

static bool focused(uint32_t hwnd)
{
    return user32_desktop()->focus == hwnd;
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

/* The caret where its index is, or parked when that is out of view. */
static void place_caret(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || !focused(hwnd)) {
        return;
    }

    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    GuiTextLine line;
    uint32_t number = gui_text_line_of(&memo->text, &layout, window->edit_caret, &line);
    int32_t x =
        rect.left + gui_text_x_of(&memo->text, &layout, &line, window->edit_caret) - memo->x_offset;
    int32_t y = rect.top + ((int32_t) number - (int32_t) memo->first_line) * line_height(memo);

    if (number < memo->first_line || number >= memo->first_line + visible_lines(window, memo) ||
        x < rect.left || x > rect.right) {
        x = MEMO_CARET_PARKED;
        y = MEMO_CARET_PARKED;
    }
    user32_caret_move(hwnd, x, y);
}

/* One line's text, tab by tab, its selected part in the highlight colours. */
static void draw_line(GfxSurface *surface, const GuiRegion *clip, const Memo *memo,
                      const GuiTextLayout *layout, const GuiTextLine *line, int32_t left,
                      int32_t top, uint32_t from, uint32_t to, GfxColor text_color)
{
    GfxColor highlight = gui_system_color(GUI_COLOR_HIGHLIGHT);
    GfxColor highlight_text = gui_system_color(GUI_COLOR_HIGHLIGHTTEXT);
    const char *bytes = memo->text.bytes;
    uint32_t end = line->start + line->length;
    uint32_t at = line->start;

    while (at < end) {
        bool selected = at >= from && at < to;
        int32_t x = gui_text_x_of(&memo->text, layout, line, at);

        if (bytes[at] == '\t') {
            int32_t next = gui_text_x_of(&memo->text, layout, line, at + 1);

            if (selected) {
                RECT cell = {left + x, top, left + next, top + line_height(memo)};

                gui_paint_fill(surface, clip, cell, highlight);
            }
            at++;
            continue;
        }

        uint32_t run = at;

        while (run < end && bytes[run] != '\t' && (run >= from && run < to) == selected) {
            run++;
        }
        gui_paint_text(surface, clip, left + x, top, bytes + at, run - at,
                       selected ? highlight_text : text_color, selected ? &highlight : NULL);
        at = run;
    }
}

/*
 * The whole client in the parent's colours, then the lines shown. The
 * selection shows with the focus or without it: Notepad's box is
 * ES_NOHIDESEL.
 */
static void draw(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    GfxColor fill = ask_colours(call, hwnd, hdc);
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || memo == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    RECT screen = {window->client.left + rect.left, window->client.top + rect.top,
                   window->client.left + rect.right, window->client.top + rect.bottom};
    bool show_selection = focused(hwnd) || (window->style & ES_NOHIDESEL) != 0;
    uint32_t from = show_selection ? selection_start(window) : 0;
    uint32_t to = show_selection ? selection_end(window) : 0;
    GuiRegion visible;
    GuiRegion lines;
    GuiTextLine line;
    uint32_t shown = visible_lines(window, memo);

    user32_visible(window, dc->clip, &visible);
    lines = visible;
    gui_region_intersect(&lines, screen);

    user32_draw_begin(&visible);
    gui_paint_fill(surface, &visible, window->client, fill);
    if (gui_text_line_at(&memo->text, &layout, memo->first_line, &line) == memo->first_line) {
        for (uint32_t row = 0; row < shown; row++) {
            draw_line(surface, &lines, memo, &layout, &line, screen.left - memo->x_offset,
                      screen.top + (int32_t) row * line_height(memo), from, to, dc->text_color);
            if (!gui_text_next_line(&memo->text, &layout, &line)) {
                break;
            }
        }
    }
    user32_draw_end();

    place_caret(hwnd);
}

static void redraw_now(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);
    uint32_t hdc;

    if (window == NULL || memo == NULL || memo->no_redraw ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    hdc = user32_window_dc(call, hwnd);
    if (hdc != 0) {
        draw(call, hwnd, hdc);
        user32_end_paint(call, hdc);
    }
}

/* Lines and the offset moved so that the caret is in view (Q22MEMO scrollcaret: 203 of 270). */
static void scroll_to_caret(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return;
    }

    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    int32_t width = rect.right - rect.left;
    uint32_t shown = visible_lines(window, memo);
    GuiTextLine line;
    uint32_t number = gui_text_line_of(&memo->text, &layout, window->edit_caret, &line);
    int32_t x = gui_text_x_of(&memo->text, &layout, &line, window->edit_caret);

    if (number < memo->first_line) {
        memo->first_line = number;
    } else if (number >= memo->first_line + shown) {
        memo->first_line = number - shown + 1;
    }

    /* Sideways the text moves three quarters of the width at a time (PROVISIONAL: one case). */
    int32_t step = (width * 3 + 3) / 4;

    while (step > 0 && x - memo->x_offset > width) {
        memo->x_offset += step;
    }
    while (step > 0 && x < memo->x_offset) {
        memo->x_offset = memo->x_offset > step ? memo->x_offset - step : 0;
    }
}

/* A change to the text, told as Windows 95 tells it (Q22MEMO type_x): EN_UPDATE, the drawing,
 * EN_CHANGE. */
static void changed(const GuiCall *call, uint32_t hwnd)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        memo->modified = true;
    }
    scroll_to_caret(hwnd);
    notify(call, hwnd, EN_UPDATE);
    redraw_now(call, hwnd);
    notify(call, hwnd, EN_CHANGE);
}

/* The selection replaced by @p bytes, as typing or EM_REPLACESEL does; false when nothing fitted.
 */
static bool replace_selection(const GuiCall *call, uint32_t hwnd, const char *bytes, uint32_t count,
                              gui_text_undo_t undo)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return false;
    }

    uint32_t from = selection_start(window);
    uint32_t before = memo->text.length;
    uint32_t to = selection_end(window);
    gui_text_change_t result = gui_text_replace(&memo->text, from, to, bytes, count, undo);

    if (result == GuiTextNoRoom) {
        notify(call, hwnd, EN_MAXTEXT);
        return false;
    }

    uint32_t inserted = memo->text.length + (to - from) - before;

    window->edit_anchor = from + inserted;
    window->edit_caret = from + inserted;
    changed(call, hwnd);
    if (result == GuiTextLimited) {
        notify(call, hwnd, EN_MAXTEXT);
    }

    return true;
}

static uint32_t on_char(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    if (character == VK_BACK) {
        uint32_t caret = window->edit_caret;
        uint32_t from = caret;

        if (window->edit_anchor != caret) {
            from = selection_start(window);
            caret = selection_end(window);
        } else if (caret >= 2 && memo->text.bytes[caret - 2] == '\r' &&
                   memo->text.bytes[caret - 1] == '\n') {
            from = caret - 2;
        } else if (caret > 0) {
            from = caret - 1;
        }
        if (from != caret && gui_text_replace(&memo->text, from, caret, NULL, 0,
                                              GuiTextUndoRecord) != GuiTextNoRoom) {
            window->edit_anchor = from;
            window->edit_caret = from;
            changed(call, hwnd);
        }
        return 0;
    }
    if (character == VK_RETURN) {
        replace_selection(call, hwnd, "\r\n", 2, GuiTextUndoTyping);
        return 0;
    }
    if ((character < 0x20U && character != '\t') || character == 0x7FU) {
        return 0;
    }

    char value = (char) character;

    replace_selection(call, hwnd, &value, 1, GuiTextUndoTyping);

    return 0;
}

static uint32_t on_set_focus(const GuiCall *call, uint32_t hwnd)
{
    const Memo *memo = memo_of(hwnd);

    user32_caret_create(hwnd, MEMO_CARET_WIDTH,
                        memo != NULL ? line_height(memo) : (int32_t) gfx_font_system()->height);
    place_caret(hwnd);
    notify(call, hwnd, EN_SETFOCUS);

    return 0;
}

/* Notepad forwards its own WM_KILLFOCUS here, focused or not; the box says so either way (Q22MEMO).
 */
static uint32_t on_kill_focus(const GuiCall *call, uint32_t hwnd)
{
    user32_caret_destroy(hwnd);
    notify(call, hwnd, EN_KILLFOCUS);

    return 0;
}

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
 * The anchor is the first argument and the caret the second, each held to
 * the text; -1 as the first deselects and keeps the caret (Q22MEMO sel3).
 * Nothing scrolls: the caret may be left out of view (at_box).
 */
static uint32_t on_set_selection(const GuiCall *call, uint32_t hwnd, uint32_t start, uint32_t end)
{
    GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    uint32_t length = memo->text.length;

    if ((int32_t) start == -1) {
        window->edit_anchor = window->edit_caret;
    } else {
        window->edit_anchor = start > length ? length : start;
        window->edit_caret = (int32_t) end == -1 || end > length ? length : end;
    }
    redraw_now(call, hwnd);

    return 1;
}

/* Copied from the program up to its NUL, at most 65535 characters; the limit is not applied. */
static uint32_t on_set_text(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return FALSE;
    }

    const char *source = (const char *) (uintptr_t) lparam;
    uint32_t length = 0;

    if (source != NULL) {
        user_access_result_t copied =
            process_user_string(memo->text.bytes, memo->text.capacity, source);

        if (copied == UserAccessOk) {
            length = (uint32_t) strlen(memo->text.bytes);
        } else if (copied == UserAccessTooLong &&
                   process_copy_in(memo->text.bytes, source, memo->text.capacity - 1)) {
            length = memo->text.capacity - 1;
        }
    }
    gui_text_reset(&memo->text, length);
    window->edit_anchor = 0;
    window->edit_caret = 0;
    memo->first_line = 0;
    memo->x_offset = 0;
    memo->modified = false;

    redraw_now(call, hwnd);
    window = user32_window(hwnd);
    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return TRUE;
}

/*
 * At most @p wparam - 1 characters and a NUL. With EM_FMTLINES on, every
 * wrap reads as CR CR LF (Q22MEMO wrap_fmt).
 */
static uint32_t on_get_text(uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);
    char *out = (char *) (uintptr_t) lparam;
    uint32_t room = wparam;
    uint32_t written = 0;
    char nothing = '\0';

    if (window == NULL || memo == NULL || room == 0 || out == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);
    GuiTextLine line;

    gui_text_first_line(&memo->text, &layout, &line);
    do {
        uint32_t count = line.next - line.start;

        if (count > room - 1 - written) {
            count = room - 1 - written;
        }
        if (!process_copy_out(out + written, memo->text.bytes + line.start, count)) {
            return 0;
        }
        written += count;
        if (memo->format_lines && line.soft && written + 3 <= room - 1) {
            if (!process_copy_out(out + written, "\r\r\n", 3)) {
                return 0;
            }
            written += 3;
        }
    } while (written < room - 1 && gui_text_next_line(&memo->text, &layout, &line));

    if (!process_copy_out(out + written, &nothing, 1)) {
        return 0;
    }

    return written;
}

static uint32_t text_length(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);

    return memo->format_lines ? gui_text_formatted_length(&memo->text, &layout) : memo->text.length;
}

/* -1 is the line the caret, or the selection's start, is on (Q22MEMO lfc). */
static uint32_t index_or_caret(const GuiWindow *window, uint32_t index)
{
    return (int32_t) index == -1 ? selection_start(window) : index;
}

/*
 * EM_LINELENGTH of -1 with a selection counts what is not selected on the
 * lines the selection is on (Q22MEMO sel20_30: 49); otherwise the length of
 * the index's line.
 */
static uint32_t line_length(const GuiWindow *window, const Memo *memo, uint32_t index)
{
    GuiTextLayout layout = layout_of(window, memo);
    GuiTextLine first;
    GuiTextLine last;

    if ((int32_t) index != -1 || window->edit_anchor == window->edit_caret) {
        gui_text_line_of(&memo->text, &layout, index_or_caret(window, index), &first);
        return first.length;
    }
    gui_text_line_of(&memo->text, &layout, selection_start(window), &first);
    gui_text_line_of(&memo->text, &layout, selection_end(window), &last);

    return (selection_start(window) - first.start) +
           (last.start + last.length - selection_end(window));
}

static uint32_t on_query(uint32_t hwnd, uint32_t message, uint32_t wparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);
    GuiTextLine line;

    switch (message) {
    case EM_GETLINECOUNT:
        return gui_text_line_count(&memo->text, &layout);
    case EM_LINEINDEX:
        if ((int32_t) wparam == -1) {
            gui_text_line_of(&memo->text, &layout, window->edit_caret, &line);
            return line.start;
        }
        return gui_text_line_at(&memo->text, &layout, wparam, &line) == wparam ? line.start
                                                                               : 0xFFFFFFFFU;
    case EM_LINEFROMCHAR:
        return gui_text_line_of(&memo->text, &layout, index_or_caret(window, wparam), &line);
    case EM_LINELENGTH:
        return line_length(window, memo, wparam);
    case EM_GETFIRSTVISIBLELINE:
        return memo->first_line;
    case EM_GETMODIFY:
        return memo->modified ? TRUE : FALSE;
    case EM_CANUNDO:
        return memo->text.can_undo ? TRUE : FALSE;
    case EM_GETLIMITTEXT:
        return memo->text.limit;
    default:
        return 0;
    }
}

/* EM_GETRECT: the format rect, in the client's coordinates. */
static uint32_t on_get_rect(uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || lparam == 0) {
        return 0;
    }

    RECT rect = format_rect(window, memo);

    (void) process_copy_out((void *) (uintptr_t) lparam, &rect, sizeof(rect));

    return 0;
}

/* Turning drawing back on draws the whole client again (Q22MEMO redraw_on). */
static uint32_t on_set_redraw(uint32_t hwnd, uint32_t wparam)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    memo->no_redraw = wparam == 0;
    if (wparam != 0) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return 0;
}

/* What EM_GETHANDLE gives: a value only this box knows, as Windows 95's (Q22MEMO handle). */
static uint32_t handle_of(uint32_t hwnd)
{
    const Memo *memo = memo_of(hwnd);

    return memo != NULL ? (uint32_t) ((memo - memos) + 1) * 4U + 0x102U : 0;
}

static uint32_t on_limit(uint32_t hwnd, uint32_t wparam)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        memo->text.limit = wparam == 0 || wparam > MEMO_LIMIT_MAX ? MEMO_LIMIT_MAX : wparam;
    }

    return 0;
}

uint32_t user32_memo_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    Memo *memo = memo_of(hwnd);

    /* The text starts as the title WM_NCCREATE gives the window; no room for it fails the creation.
     */
    if (memo == NULL) {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);
        const GuiWindow *window = user32_window(hwnd);

        if (message == WM_NCCREATE && result != FALSE &&
            (window == NULL || memo_create(hwnd, window->owner_pid, window->title) == NULL)) {
            return FALSE;
        }
        return result;
    }

    switch (message) {
    case WM_NCDESTROY:
        user32_memo_forget(hwnd);
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_GETDLGCODE:
        return MEMO_DLGCODE;
    case WM_SETFOCUS:
        return on_set_focus(call, hwnd);
    case WM_KILLFOCUS:
        return on_kill_focus(call, hwnd);
    case WM_CHAR:
        return on_char(call, hwnd, wparam);
    case WM_SETTEXT:
        return on_set_text(call, hwnd, lparam);
    case WM_GETTEXT:
        return on_get_text(hwnd, wparam, lparam);
    case WM_GETTEXTLENGTH:
        return text_length(hwnd);
    case WM_SETFONT:
        memo->font = wparam;
        if (lparam != 0) {
            redraw_now(call, hwnd);
        }
        return 0;
    case WM_GETFONT:
        return memo->font;
    case WM_SETREDRAW:
        return on_set_redraw(hwnd, wparam);
    case EM_GETSEL:
        return on_get_selection(hwnd, wparam, lparam);
    case EM_SETSEL:
        return on_set_selection(call, hwnd, wparam, lparam);
    case EM_GETRECT:
        return on_get_rect(hwnd, lparam);
    case EM_LIMITTEXT:
        return on_limit(hwnd, wparam);
    case EM_SETMODIFY:
        memo->modified = wparam != 0;
        return 0;
    case EM_EMPTYUNDOBUFFER:
        gui_text_forget_undo(&memo->text);
        return 0;
    case EM_FMTLINES:
        memo->format_lines = wparam != 0;
        return wparam != 0 ? TRUE : FALSE;
    case EM_GETHANDLE:
        return handle_of(hwnd);
    case EM_GETLINECOUNT:
    case EM_LINEINDEX:
    case EM_LINEFROMCHAR:
    case EM_LINELENGTH:
    case EM_GETFIRSTVISIBLELINE:
    case EM_GETMODIFY:
    case EM_CANUNDO:
    case EM_GETLIMITTEXT:
        return on_query(hwnd, message, wparam);
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT painted;
        uint32_t hdc = user32_begin_paint(call, hwnd, &painted);

        if (hdc != 0) {
            draw(call, hwnd, hdc);
            user32_end_paint(call, hdc);
        }
        return 0;
    }
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
