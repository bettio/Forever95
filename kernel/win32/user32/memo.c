/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "font.h"
#include "gui_gdi.h"
#include "gui_paint.h"
#include "gui_scrollbar.h"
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
 * The text is laid out and drawn in the box's font: each character as wide
 * as it draws, a line as high as the font, 15 for SYSTEM_FIXED_FONT, which
 * Notepad sets, 16 for the System font (Q22MEMO, Q06METR), the glyph at its
 * top. The format rect is the client inset by one pixel left, right and top,
 * cut to whole lines (Q22MEMO format: 1,1,271,151). The first line shown and
 * the sideways offset are kept here; sideways steps are of the font's
 * average width.
 */

/* The most room a box's text has, its NUL included, and so the most characters. */
#define MEMO_TEXT_BYTES 0x10000U
#define MEMO_TEXT_MOST (MEMO_TEXT_BYTES - 1U)
#define MEMO_MARGIN 1
/* What EM_LIMITTEXT(0) makes it on Windows 95 (Q22MEMO answers). */
#define MEMO_LIMIT_MAX 0xFFFFU
/* Before any EM_LIMITTEXT, as Win32 documents it (PROVISIONAL: not measured). */
#define MEMO_LIMIT_DEFAULT 0x7FFFU
/* Where Windows 95 parks the caret when its place is out of view (Q22MEMO). */
#define MEMO_CARET_PARKED (-20000)
#define MEMO_DLGCODE (DLGC_WANTCHARS | DLGC_HASSETSEL | DLGC_WANTALLKEYS | DLGC_WANTARROWS)

typedef struct Memo
{
    struct Memo *next;
    uint32_t hwnd;
    uint32_t owner_pid;
    PhysAllocator *allocator;
    /* Its text's own frames and its undo's, none while both fit in the box's frame. */
    PhysRange text_range;
    PhysRange undo_range;
    GuiText text;
    /* What the box's font draws in, made again when WM_SETFONT changes it. */
    GfxFace face;
    uint32_t first_line;
    int32_t x_offset;
    /* Where its lines stand, as the style it was made with asked. */
    gui_text_align_t align;
    bool format_lines;
    bool no_redraw;
    bool modified;
    /* A press or double click holds the pointer, and a drag selects from it. */
    bool tracking;
} Memo;

/*
 * Every box there is, each in a frame of its own: a form may have dozens, of
 * a few characters each. What the frame has left is shared by the box's text
 * and its undo until the text outgrows it.
 */
static Memo *memos;

#define MEMO_FRAME_ROOM ((PHYS_FRAME_SIZE - (uint32_t) sizeof(Memo)) / 2U)

static Memo *memo_of(uint32_t hwnd)
{
    Memo *memo = memos;

    while (memo != NULL && memo->hwnd != hwnd) {
        memo = memo->next;
    }

    return memo;
}

static void release_ranges(const Memo *memo)
{
    if (memo->text_range.size != 0) {
        phys_release_range(memo->allocator, memo->text_range);
        phys_release_range(memo->allocator, memo->undo_range);
    }
}

static void release(Memo *memo)
{
    PhysRange frame = {virt_to_phys_kernel_direct(memo), PHYS_FRAME_SIZE};
    Memo **link = &memos;

    while (*link != memo) {
        link = &(*link)->next;
    }
    *link = memo->next;
    release_ranges(memo);
    phys_release_range(memo->allocator, frame);
}

/*
 * ES_CENTER or ES_RIGHT, or WS_EX_RIGHT with neither, asked as the box is
 * made: such a box always wraps, whatever its style says of scrolling, and its
 * horizontal bar is taken from it. PROVISIONAL: no run has shown such a box
 * yet.
 */
static void align_lines(GuiWindow *window, Memo *memo)
{
    if ((window->style & ES_RIGHT) != 0) {
        memo->align = GuiTextAlignRight;
    } else if ((window->style & ES_CENTER) != 0) {
        memo->align = GuiTextAlignCenter;
    } else if ((window->ex_style & WS_EX_RIGHT) != 0) {
        memo->align = GuiTextAlignRight;
    }
    if (memo->align != GuiTextAlignLeft) {
        window->style &= ~WS_HSCROLL;
    }
}

static Memo *memo_create(uint32_t hwnd, uint32_t pid)
{
    VmSpace *space = process_space();
    PhysRange frame;

    if (space == NULL || phys_allocate_aligned_range(space->allocator, PHYS_FRAME_SIZE,
                                                     PHYS_FRAME_SIZE, &frame) != PhysOk) {
        return NULL;
    }

    Memo *memo = phys_to_virt(frame.base);
    char *room = (char *) (memo + 1);

    memset(memo, 0, sizeof(*memo));
    memo->hwnd = hwnd;
    memo->owner_pid = pid;
    memo->allocator = space->allocator;
    memo->face = user32_window_face(user32_window(hwnd));
    gui_text_init(&memo->text, room, MEMO_FRAME_ROOM, room + MEMO_FRAME_ROOM, MEMO_FRAME_ROOM,
                  MEMO_LIMIT_DEFAULT);
    align_lines(user32_window(hwnd), memo);
    memo->next = memos;
    memos = memo;

    return memo;
}

/*
 * Room for a text of @p length characters, or of the most there may be, and
 * as much for its undo, which may have to keep all of it. It doubles, so that
 * typing asks for memory seldom.
 *
 * Returns false with everything as it was when there is no memory for it: the
 * text set is refused, and what is typed or pasted is as at the limit
 * (PROVISIONAL: what Windows 95 answers then was not measured).
 */
static bool make_room(Memo *memo, uint32_t length)
{
    uint32_t capacity = PHYS_FRAME_SIZE;
    PhysRange text_range;
    PhysRange undo_range;

    if (length > MEMO_TEXT_MOST) {
        length = MEMO_TEXT_MOST;
    }
    if (length < memo->text.capacity) {
        return true;
    }
    while (capacity <= length) {
        capacity *= 2U;
    }
    if (phys_allocate_aligned_range(memo->allocator, capacity, PHYS_FRAME_SIZE, &text_range) !=
        PhysOk) {
        return false;
    }
    if (phys_allocate_aligned_range(memo->allocator, capacity, PHYS_FRAME_SIZE, &undo_range) !=
        PhysOk) {
        phys_release_range(memo->allocator, text_range);
        return false;
    }

    char *bytes = phys_to_virt(text_range.base);
    char *undo_bytes = phys_to_virt(undo_range.base);

    memcpy(bytes, memo->text.bytes, memo->text.length + 1U);
    memcpy(undo_bytes, memo->text.undo_bytes, memo->text.undo_removed);
    release_ranges(memo);
    memo->text_range = text_range;
    memo->undo_range = undo_range;
    memo->text.bytes = bytes;
    memo->text.capacity = capacity;
    memo->text.undo_bytes = undo_bytes;
    memo->text.undo_capacity = capacity;

    return true;
}

/*
 * A box made with the CREATESTRUCTA's name, read from the program as long as
 * it is: one longer than a box holds fails the creation (Q102WTXT kept 40,000
 * and made no window at 70,000; between them PROVISIONAL).
 */
static Memo *memo_create_from(uint32_t hwnd, uint32_t pid, uint32_t lparam)
{
    CREATESTRUCTA create;
    uint32_t length = 0;
    Memo *memo;

    if (!process_copy_in(&create, (const void *) (uintptr_t) lparam, sizeof(create))) {
        return NULL;
    }
    if (create.lpszName != 0 &&
        (!process_user_string_length((const char *) (uintptr_t) create.lpszName, MEMO_TEXT_MOST,
                                     &length) ||
         length > MEMO_TEXT_MOST)) {
        return NULL;
    }
    memo = memo_create(hwnd, pid);
    if (memo != NULL && !make_room(memo, length)) {
        release(memo);
        return NULL;
    }
    if (memo != NULL && length != 0) {
        if (!process_copy_in(memo->text.bytes, (const void *) (uintptr_t) create.lpszName,
                             length)) {
            length = 0;
        }
        gui_text_reset(&memo->text, length);
    }

    return memo;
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
    Memo *memo = memos;

    while (memo != NULL) {
        Memo *next = memo->next;

        if (memo->owner_pid == pid) {
            release(memo);
        }
        memo = next;
    }
}

uint32_t user32_memo_live(void)
{
    uint32_t live = 0;

    for (const Memo *memo = memos; memo != NULL; memo = memo->next) {
        live++;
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
    return gfx_face_height(&memo->face);
}

/* How far one step sideways goes: a character of the font's average width (Q22MEMO: 8). */
static int32_t step_width(const Memo *memo)
{
    int32_t average = gfx_face_average(&memo->face);

    return average > 0 ? average : 1;
}

/* The format rect, in the client's coordinates: whole lines inside what the border keeps clear. */
static RECT format_rect(const GuiWindow *window, const Memo *memo)
{
    int32_t width = window->client.right - window->client.left;
    int32_t height = window->client.bottom - window->client.top;
    RECT inset = user32_edit_inset(window, line_height(memo));

    /* With no border of either kind, a pixel is kept clear all round (PROVISIONAL: never measured).
     */
    if (!window->edit_border && (window->style & WS_BORDER) == 0 &&
        (window->ex_style & WS_EX_CLIENTEDGE) == 0) {
        inset = (RECT) {MEMO_MARGIN, MEMO_MARGIN, MEMO_MARGIN, MEMO_MARGIN};
    }

    int32_t lines = (height - inset.top - inset.bottom) / line_height(memo);
    RECT rect;

    if (lines < 1) {
        lines = 1;
    }
    rect.left = inset.left;
    rect.top = inset.top;
    rect.right = width - inset.right;
    rect.bottom = inset.top + lines * line_height(memo);

    return rect;
}

static uint32_t visible_lines(const GuiWindow *window, const Memo *memo)
{
    RECT rect = format_rect(window, memo);

    return (uint32_t) ((rect.bottom - rect.top) / line_height(memo));
}

/*
 * A box with neither a horizontal bar nor ES_AUTOHSCROLL wraps its lines at
 * its width, and so does one whose lines are not at the left.
 */
static GuiTextLayout layout_of(const GuiWindow *window, const Memo *memo)
{
    GuiTextLayout layout;
    RECT rect = format_rect(window, memo);

    layout.face = &memo->face;
    layout.align = memo->align;
    layout.width =
        memo->align != GuiTextAlignLeft || (window->style & (WS_HSCROLL | ES_AUTOHSCROLL)) == 0
            ? rect.right - rect.left
            : 0;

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

/*
 * The brush the parent answers WM_CTLCOLOREDIT with, as what the box fills
 * itself with; a read-only or disabled box asks WM_CTLCOLORSTATIC instead,
 * the button face by default, as the single-line box does (Q100EDIT m3, m4,
 * d2).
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

/*
 * The caret where its index is, or parked when that is out of view, which it
 * never is sideways in a box that wraps.
 */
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
    int32_t width = user32_edit_caret_width(&memo->face);

    if (number < memo->first_line || number >= memo->first_line + visible_lines(window, memo) ||
        (layout.width == 0 && (x < rect.left || x > rect.right))) {
        x = MEMO_CARET_PARKED;
        y = MEMO_CARET_PARKED;
    } else if (x > rect.right - width) {
        /*
         * It is kept inside the format rect (Q22MEMO cright_eol: at 269 for a
         * line ending at 270).
         */
        x = rect.right - width;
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
        gui_paint_text(surface, clip, left + x, top, &memo->face, bytes + at, run - at,
                       selected ? highlight_text : text_color, selected ? &highlight : NULL);
        at = run;
    }
}

/*
 * The lines shown, from the format rect's top left at @p screen, each over
 * a band across the format rect in the DC's back colour when its mode is
 * OPAQUE, a hollow brush or not (Q100EDIT m2: each line's band, 226 wide;
 * m0 into a memory DC: its bands, nothing else).
 */
static void draw_lines(GfxSurface *surface, const GuiRegion *lines, const GuiWindow *window,
                       const Memo *memo, const GuiDc *dc, RECT screen, uint32_t from, uint32_t to)
{
    GuiTextLayout layout = layout_of(window, memo);
    const GfxColor *back = user32_edit_text_back(dc);
    GfxColor text_color = user32_edit_text_colour(window, dc);
    uint32_t shown = visible_lines(window, memo);
    GuiTextLine line;

    if (gui_text_line_at(&memo->text, &layout, memo->first_line, &line) != memo->first_line) {
        return;
    }
    for (uint32_t row = 0; row < shown; row++) {
        int32_t top = screen.top + (int32_t) row * line_height(memo);

        if (back != NULL) {
            gui_paint_fill(surface, lines,
                           (RECT) {screen.left, top, screen.right, top + line_height(memo)}, *back);
        }
        draw_line(surface, lines, memo, &layout, &line, screen.left - memo->x_offset, top, from, to,
                  text_color);
        if (!gui_text_next_line(&memo->text, &layout, &line)) {
            return;
        }
    }
}

/*
 * Whether a line slot shows with no text below the last line, counting the
 * part of one that the client's height leaves at the bottom (Q22MEMO
 * ctrl_end2: 30 lines from 20 in 10 and a part).
 */
static bool blank_below(const GuiWindow *window, const Memo *memo)
{
    GuiTextLayout layout = layout_of(window, memo);
    int32_t height = window->client.bottom - window->client.top - MEMO_MARGIN;
    int32_t slots = (height + line_height(memo) - 1) / line_height(memo);

    return memo->first_line + (uint32_t) (slots > 0 ? slots : 0) >
           gui_text_line_count(&memo->text, &layout);
}

/*
 * The whole client in the parent's colours, then the lines shown. The
 * selection shows with the focus or without it: Notepad's box is
 * ES_NOHIDESEL.
 *
 * Windows 95 draws only what changed, asking the parent for its colours each
 * time; drawing the whole view, it asks once more for the blank below the
 * text when blank lines show (Q22MEMO: twice with T1's 5 lines in 10, once
 * with T2's 30). Here every draw is of the whole view, and @p whole says how
 * many times to ask.
 */
static void draw(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool whole)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);
    bool blank = whole && window != NULL && memo != NULL && blank_below(window, memo);
    User32Fill fill = ask_colours(call, hwnd, hdc);

    if (blank) {
        (void) ask_colours(call, hwnd, hdc);
    }

    window = user32_window(hwnd);
    memo = memo_of(hwnd);

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || memo == NULL || dc == NULL || surface == NULL) {
        return;
    }

    RECT rect = format_rect(window, memo);
    RECT screen = {window->client.left + rect.left, window->client.top + rect.top,
                   window->client.left + rect.right, window->client.top + rect.bottom};
    bool show_selection = focused(hwnd) || (window->style & ES_NOHIDESEL) != 0;
    uint32_t from = show_selection ? selection_start(window) : 0;
    uint32_t to = show_selection ? selection_end(window) : 0;
    GuiRegion visible;
    GuiRegion lines;

    user32_visible(window, dc->clip, &visible);
    gui_region_inside(&lines, &visible, screen);

    user32_draw_begin(&visible);
    if (!fill.hollow) {
        gui_paint_fill(surface, &visible, window->client, fill.color);
    }
    user32_edit_draw_border(surface, &visible, window, window->client);
    draw_lines(surface, &lines, window, memo, dc, screen, from, to);
    user32_draw_end();

    place_caret(hwnd);
}

/*
 * WM_PAINT with a DC in its wParam: one ask for the colours with that DC,
 * then the box drawn into it as into its client, from the DC's origin: its
 * frame and its lines, but not the client's background; nothing validated,
 * the screen left alone and no caret (Q100EDIT memory, m0 and m1). Paint
 * sets its text down so: its text box draws into a memory DC that Paint then
 * copies into the picture.
 */
static void print_into(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    (void) ask_colours(call, hwnd, hdc);

    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = dc != NULL ? user32_dc_surface(dc) : NULL;

    if (window == NULL || memo == NULL || surface == NULL) {
        return;
    }

    int32_t left = gui_dc_screen_x(dc, 0);
    int32_t top = gui_dc_screen_y(dc, 0);
    RECT client = {left, top, left + (window->client.right - window->client.left),
                   top + (window->client.bottom - window->client.top)};
    RECT rect = format_rect(window, memo);
    RECT screen = {left + rect.left, top + rect.top, left + rect.right, top + rect.bottom};
    bool show_selection = focused(hwnd) || (window->style & ES_NOHIDESEL) != 0;
    uint32_t from = show_selection ? selection_start(window) : 0;
    uint32_t to = show_selection ? selection_end(window) : 0;
    RECT limit = gui_rect_intersect(dc->clip, client);
    GuiRegion visible;
    GuiRegion lines;

    user32_dc_drawing(dc, limit);
    if (!user32_dc_visible(dc, limit, &visible)) {
        return;
    }
    gui_region_inside(&lines, &visible, screen);

    user32_dc_begin(dc, &visible);
    user32_edit_draw_border(surface, &visible, window, client);
    draw_lines(surface, &lines, window, memo, dc, screen, from, to);
    user32_dc_end(dc, &visible, limit);
}

/* The box drawn at once through a DC of its own, unless WM_SETREDRAW turned drawing off. */
static void draw_now(const GuiCall *call, uint32_t hwnd, bool whole)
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
        draw(call, hwnd, hdc, whole);
        user32_end_paint(call, hdc);
    }
}

/*
 * How far the text may move sideways: until its widest line's end shows, a
 * pixel short of the right edge, Windows 95's furthest (Q22MEMO scroll: 203
 * for a 472-pixel line in 270). A box that wraps never moves, the spaces
 * that ride past its edge included.
 */
static int32_t clamp_offset(const GuiWindow *window, const Memo *memo, int32_t offset)
{
    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    int32_t furthest = gui_text_widest(&memo->text, &layout) - (rect.right - rect.left) + 1;

    if (layout.width > 0) {
        return 0;
    }

    if (offset > furthest) {
        offset = furthest;
    }

    return offset > 0 ? offset : 0;
}

/* How far down the view may go: until the last line is the bottom one shown. */
static uint32_t last_first_line(const GuiWindow *window, const Memo *memo)
{
    GuiTextLayout layout = layout_of(window, memo);
    uint32_t lines = gui_text_line_count(&memo->text, &layout);
    uint32_t shown = visible_lines(window, memo);

    return lines > shown ? lines - shown : 0;
}

/* What scrolling to the caret moved, for EN_VSCROLL and EN_HSCROLL. */
#define MEMO_SCROLLED_LINES 0x1U
#define MEMO_SCROLLED_SIDEWAYS 0x2U

/* Lines and the offset moved so that the caret is in view (Q22MEMO scrollcaret: 203 of 270). */
static uint32_t scroll_to_caret(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    uint32_t first_before = memo->first_line;
    int32_t offset_before = memo->x_offset;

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

    /*
     * Off an edge, the caret is brought a third of the width in from it, by
     * whole average widths, as Windows' edit boxes do, and never further than
     * the widest line allows (Q22MEMO scrollcaret: 203, as far as a 472-pixel
     * line goes in 270).
     */
    int32_t at = x - memo->x_offset;
    int32_t third = width / 3;
    int32_t cell = step_width(memo);

    if (at > width) {
        int32_t cells = (at - width + third) / cell;

        memo->x_offset += (cells > 0 ? cells : 1) * cell;
    } else if (at < 0) {
        int32_t cells = (third - at) / cell;

        memo->x_offset -= (cells > 0 ? cells : 1) * cell;
    }
    memo->x_offset = clamp_offset(window, memo, memo->x_offset);

    return (memo->first_line != first_before ? MEMO_SCROLLED_LINES : 0U) |
           (memo->x_offset != offset_before ? MEMO_SCROLLED_SIDEWAYS : 0U);
}

/*
 * A box that scrolled tells its parent so, then draws the whole view, as
 * Windows 95 scrolls and repaints it (Q22MEMO cright_eol, pgdn1). Both ways
 * at once is each in turn (PROVISIONAL: not measured).
 */
static void show_scrolled(const GuiCall *call, uint32_t hwnd, uint32_t scrolled)
{
    const GuiWindow *window = user32_window(hwnd);

    /*
     * What was waiting to be painted is painted first, as UpdateWindow would,
     * asking for the colours twice (Q22MEMO bar_pixels: a WM_SETTEXT, then
     * EM_LINESCROLL).
     */
    if (scrolled != 0 && window != NULL && gui_window_shown(&user32_desktop()->windows, window) &&
        gui_update_pending(window)) {
        user32_send(call, hwnd, WM_PAINT, 0, 0, NULL);
    }

    if ((scrolled & MEMO_SCROLLED_LINES) != 0) {
        notify(call, hwnd, EN_VSCROLL);
        draw_now(call, hwnd, true);
    }
    if ((scrolled & MEMO_SCROLLED_SIDEWAYS) != 0) {
        notify(call, hwnd, EN_HSCROLL);
        draw_now(call, hwnd, true);
    }
}

/*
 * A new selection, [from, to), redraws what it changes the look of, range by
 * range: none when it is the same, one when an end stays or either is empty,
 * two otherwise (Q22MEMO sel: 2,5 to 0,84 is two, 0,84 to 84,84 one, 2,5 to
 * 2,5 none). A box that hides its selection without the focus has none to
 * show.
 */
static void show_selection_change(const GuiCall *call, uint32_t hwnd, uint32_t old_from,
                                  uint32_t old_to, uint32_t from, uint32_t to)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (!focused(hwnd) && (window->style & ES_NOHIDESEL) == 0)) {
        return;
    }

    uint32_t ranges = 2;

    if ((old_from == old_to && from == to) || (old_from == from && old_to == to)) {
        ranges = 0;
    } else if (old_from == old_to || from == to || old_from == from || old_to == to) {
        ranges = 1;
    }
    for (uint32_t range = 0; range < ranges; range++) {
        draw_now(call, hwnd, false);
    }
}

/*
 * One change to the text, told as Windows 95 tells it: EN_UPDATE, the
 * drawing, EN_CHANGE (Q22MEMO type_x). A change that scrolls says so between
 * the first two (PROVISIONAL: not measured).
 */
static void edited(const GuiCall *call, uint32_t hwnd, uint32_t scrolled)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        memo->modified = true;
    }
    notify(call, hwnd, EN_UPDATE);
    show_scrolled(call, hwnd, scrolled);
    draw_now(call, hwnd, false);
    notify(call, hwnd, EN_CHANGE);
}

/*
 * Whatever takes text out leaves the box a WM_PAINT to come, as for the room
 * a shorter text no longer covers, an erase owed with it: that paint asks
 * for the blank below the text too (Q22MEMO del_first, back_bol, ctrl_x).
 */
static void leave_paint(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window != NULL && memo != NULL && !memo->no_redraw) {
        user32_invalidate(window, window->client, true, false);
        user32_queue_changed(window->owner_tid);
    }
}

/*
 * The selection replaced by @p bytes, as typing, a paste and EM_REPLACESEL do;
 * false when nothing fitted, which says EN_MAXTEXT alone (Q22MEMO limit).
 *
 * Windows 95 takes the selection out and then puts the new text in, each a
 * change of its own (Q22MEMO replace_noundo: two rounds). Here the text is
 * whole by the first.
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
    uint32_t to = selection_end(window);
    uint32_t before = memo->text.length;

    /* With no memory for more room, what does not fit is left out, as past the limit. */
    (void) make_room(memo, before + count);

    gui_text_change_t result = gui_text_replace(&memo->text, from, to, bytes, count, undo);

    if (result == GuiTextNoRoom) {
        notify(call, hwnd, EN_MAXTEXT);
        return false;
    }

    uint32_t inserted = memo->text.length + (to - from) - before;

    window->edit_anchor = from + inserted;
    window->edit_caret = from + inserted;

    uint32_t scrolled = scroll_to_caret(hwnd);

    if (to != from) {
        edited(call, hwnd, inserted == 0 ? scrolled : 0);
    }
    if (inserted != 0) {
        edited(call, hwnd, scrolled);
    }
    if (to != from) {
        leave_paint(hwnd);
    }
    if (result == GuiTextLimited) {
        notify(call, hwnd, EN_MAXTEXT);
    }

    return true;
}

/* [from, to) taken out, as Backspace, Delete, a cut and WM_CLEAR do: one change. */
static void delete_range(const GuiCall *call, uint32_t hwnd, uint32_t from, uint32_t to)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || from >= to) {
        return;
    }
    gui_text_replace(&memo->text, from, to, NULL, 0, GuiTextUndoRecord);
    window->edit_anchor = from;
    window->edit_caret = from;
    edited(call, hwnd, scroll_to_caret(hwnd));
    leave_paint(hwnd);
}

static bool key_down(uint32_t vk)
{
    return (user32_desktop()->key_state[vk] & GUI_KEY_DOWN) != 0;
}

/* One character on from @p index, a CR LF counting as one. */
static uint32_t step_right(const Memo *memo, uint32_t index)
{
    const char *bytes = memo->text.bytes;

    if (index + 1 < memo->text.length && bytes[index] == '\r' && bytes[index + 1] == '\n') {
        return index + 2;
    }

    return index < memo->text.length ? index + 1 : index;
}

static uint32_t step_left(const Memo *memo, uint32_t index)
{
    const char *bytes = memo->text.bytes;

    if (index >= 2 && bytes[index - 2] == '\r' && bytes[index - 1] == '\n') {
        return index - 2;
    }

    return index > 0 ? index - 1 : 0;
}

/*
 * The caret moved to @p index; with Shift the anchor stays, so the selection
 * follows. What the selection changed is drawn first, then whatever the move
 * scrolled (Q22MEMO shift_down: a draw, EN_HSCROLL, the view).
 */
static void move_caret(const GuiCall *call, uint32_t hwnd, uint32_t index, bool extend)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    uint32_t old_from = selection_start(window);
    uint32_t old_to = selection_end(window);

    window->edit_caret = index;
    if (!extend) {
        window->edit_anchor = index;
    }
    show_selection_change(call, hwnd, old_from, old_to, selection_start(window),
                          selection_end(window));
    show_scrolled(call, hwnd, scroll_to_caret(hwnd));
    place_caret(hwnd);
}

/* The index @p lines from the caret's, nearest its x; false when that is its own line. */
static bool vertical_target(const GuiWindow *window, const Memo *memo, int32_t lines,
                            uint32_t *index_out)
{
    GuiTextLayout layout = layout_of(window, memo);
    GuiTextLine line;
    GuiTextLine target;
    uint32_t number = gui_text_line_of(&memo->text, &layout, window->edit_caret, &line);
    int32_t x = gui_text_x_of(&memo->text, &layout, &line, window->edit_caret);
    int32_t last = (int32_t) gui_text_line_count(&memo->text, &layout) - 1;
    int32_t wanted = (int32_t) number + lines;

    if (wanted < 0) {
        wanted = 0;
    }
    if (wanted > last) {
        wanted = last;
    }
    if (wanted == (int32_t) number) {
        return false;
    }
    gui_text_line_at(&memo->text, &layout, (uint32_t) wanted, &target);
    *index_out = gui_text_index_at(&memo->text, &layout, &target, x);

    return true;
}

/*
 * A page is one line fewer than the box shows. The view scrolls by as much
 * first, said and drawn, then the caret moves by as many lines (Q22MEMO
 * pgdn1: 9 of 10 lines, the caret from 0 to 81; shift_pgdn: EN_VSCROLL, the
 * view, then the selection).
 */
static void page(const GuiCall *call, uint32_t hwnd, bool down, bool extend)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return;
    }

    uint32_t shown = visible_lines(window, memo);
    uint32_t step = shown > 1 ? shown - 1 : 1;
    uint32_t last_first = last_first_line(window, memo);
    uint32_t first_before = memo->first_line;
    uint32_t index;

    if (down) {
        memo->first_line =
            memo->first_line + step > last_first ? last_first : memo->first_line + step;
    } else {
        memo->first_line = memo->first_line > step ? memo->first_line - step : 0;
    }
    if (memo->first_line != first_before) {
        show_scrolled(call, hwnd, MEMO_SCROLLED_LINES);
    }

    window = user32_window(hwnd);
    memo = memo_of(hwnd);
    if (window != NULL && memo != NULL &&
        vertical_target(window, memo, down ? (int32_t) step : -(int32_t) step, &index)) {
        move_caret(call, hwnd, index, extend);
    }
}

static const char *selected_text(uint32_t hwnd, uint32_t *length_out)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return NULL;
    }
    *length_out = memo->text.length - selection_start(window);

    return memo->text.bytes + selection_start(window);
}

/* The selection, if any, put on the clipboard; how much, as WM_COPY answers (Q26RBTN). */
static uint32_t copy(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || window->edit_anchor == window->edit_caret) {
        return 0;
    }

    uint32_t length = selection_end(window) - selection_start(window);

    return user32_clipboard_put_text(call, hwnd, selected_text, length) ? length : 0;
}

/* The selection taken out, which EM_UNDO puts back. */
static void clear(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && !user32_edit_read_only(window)) {
        delete_range(call, hwnd, selection_start(window), selection_end(window));
    }
}

/* A cut sends the box WM_COPY, then takes the selection out (Q26RBTN, memo_cut). */
/* The text goes only once WM_COPY answers that it was copied, as in a single-line box. */
static void cut(const GuiCall *call, uint32_t hwnd)
{
    uint32_t copied = 0;

    if (user32_edit_read_only(user32_window(hwnd))) {
        return;
    }
    user32_send(call, hwnd, WM_COPY, 0, 0, &copied);
    if (copied != 0) {
        clear(call, hwnd);
    }
}

/* The clipboard's text in place of the selection, as much as the limit lets in. */
static void paste(const GuiCall *call, uint32_t hwnd)
{
    uint32_t length;
    const char *bytes = user32_clipboard_text(call, &length);

    if (bytes != NULL && length != 0 && !user32_edit_read_only(user32_window(hwnd))) {
        replace_selection(call, hwnd, bytes, length, GuiTextUndoRecord);
    }
}

/* Backspace and Delete: the selection, or the character before or after the caret. */
static void erase(const GuiCall *call, uint32_t hwnd, bool forward)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || user32_edit_read_only(window)) {
        return;
    }

    uint32_t caret = window->edit_caret;

    if (window->edit_anchor != caret) {
        clear(call, hwnd);
    } else if (forward) {
        delete_range(call, hwnd, caret, step_right(memo, caret));
    } else {
        delete_range(call, hwnd, step_left(memo, caret), caret);
    }
}

/* Neither end lies past the text's: a parent told of a change may have made it shorter. */
static void set_selection(uint32_t hwnd, uint32_t anchor, uint32_t caret)
{
    GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window != NULL && memo != NULL) {
        window->edit_anchor = anchor > memo->text.length ? memo->text.length : anchor;
        window->edit_caret = caret > memo->text.length ? memo->text.length : caret;
    }
}

/* The selection set without scrolling, and drawn where it changed the look. */
static void select_range(const GuiCall *call, uint32_t hwnd, uint32_t anchor, uint32_t caret)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    uint32_t old_from = selection_start(window);
    uint32_t old_to = selection_end(window);

    set_selection(hwnd, anchor, caret);
    show_selection_change(call, hwnd, old_from, old_to, selection_start(window),
                          selection_end(window));
}

/*
 * EM_UNDO, WM_UNDO and Ctrl+Z: the change swapped back, which a second undo
 * swaps again (Q22MEMO undo2/undo3). Windows 95 selects what it undoes, takes
 * it out, puts back what it replaced and selects that, each step drawn or
 * told as on its own (undo2, ctrl_z, ctrl_z2). Here the text is the undone
 * one from the start.
 */
static uint32_t undo(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return FALSE;
    }

    uint32_t at = memo->text.undo_at;
    uint32_t inserted = memo->text.undo_inserted;
    uint32_t removed = memo->text.undo_removed;
    uint32_t old_from = selection_start(window);
    uint32_t old_to = selection_end(window);
    uint32_t from;
    uint32_t to;

    /* What comes back is put in before what it replaces is taken out. */
    (void) make_room(memo, memo->text.length + removed);
    if (!gui_text_undo(&memo->text, &from, &to)) {
        return FALSE;
    }

    /*
     * Taking out and putting in move the caret with no drawing of their own.
     * What goes is drawn as selected first, though the text is without it.
     */
    set_selection(hwnd, at, at + inserted);
    show_selection_change(call, hwnd, old_from, old_to, at, at + inserted);
    if (inserted != 0) {
        set_selection(hwnd, at, at);
        edited(call, hwnd, 0);
        leave_paint(hwnd);
    }
    set_selection(hwnd, at + removed, at + removed);
    if (removed != 0) {
        edited(call, hwnd, 0);
    }
    select_range(call, hwnd, from, to);
    show_scrolled(call, hwnd, scroll_to_caret(hwnd));
    place_caret(hwnd);

    return TRUE;
}

/* The program's text, read into the kernel before it replaces the selection. */
static char replacement[MEMO_TEXT_BYTES];

uint32_t user32_edit_program_text(uint32_t lparam, const char **text_out)
{
    const char *source = (const char *) (uintptr_t) lparam;
    uint32_t length = 0;

    *text_out = replacement;

    if (source != NULL) {
        user_access_result_t copied = process_user_string(replacement, sizeof(replacement), source);

        if (copied == UserAccessOk) {
            length = (uint32_t) strlen(replacement);
        } else if (copied == UserAccessTooLong &&
                   process_copy_in(replacement, source, sizeof(replacement) - 1)) {
            length = sizeof(replacement) - 1;
        }
    }

    return length;
}

static uint32_t on_replace_selection(const GuiCall *call, uint32_t hwnd, uint32_t can_undo,
                                     uint32_t lparam)
{
    const char *text;
    uint32_t length = user32_edit_program_text(lparam, &text);

    replace_selection(call, hwnd, text, length,
                      can_undo != 0 ? GuiTextUndoRecord : GuiTextUndoNone);

    /* The SDK calls it void; Windows 95's box answered 1 (Q22MEMO replacesel). */
    return 1;
}

static uint32_t on_char(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL ||
        (character != USER32_EDIT_COPY_KEY && user32_edit_read_only(window))) {
        return 0;
    }

    if (character == VK_BACK) {
        erase(call, hwnd, false);
        return 0;
    }
    if (character == VK_RETURN) {
        replace_selection(call, hwnd, "\r\n", 2, GuiTextUndoTyping);
        return 0;
    }
    /* Ctrl+C, X, V and Z arrive as characters, and act there; Ctrl+A is nothing (Q22MEMO). */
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
    case 0x1AU:
        undo(call, hwnd);
        return 0;
    default:
        break;
    }
    if ((character < 0x20U && character != '\t') || character == 0x7FU) {
        return 0;
    }

    char value = (char) character;

    replace_selection(call, hwnd, &value, 1, GuiTextUndoTyping);

    return 0;
}

static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t key)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);
    bool shift = key_down(VK_SHIFT);
    bool control = key_down(VK_CONTROL);
    uint32_t caret = window->edit_caret;
    uint32_t index;
    GuiTextLine line;

    switch (key) {
    case VK_LEFT:
        move_caret(call, hwnd,
                   control ? gui_text_word_left(&memo->text, &layout, caret)
                           : step_left(memo, caret),
                   shift);
        break;
    case VK_RIGHT:
        move_caret(call, hwnd,
                   control ? gui_text_word_right(&memo->text, &layout, caret)
                           : step_right(memo, caret),
                   shift);
        break;
    case VK_UP:
    case VK_DOWN:
        /* Ctrl with them does nothing (Q22MEMO ctrl_down). */
        if (!control && vertical_target(window, memo, key == VK_UP ? -1 : 1, &index)) {
            move_caret(call, hwnd, index, shift);
        }
        break;
    case VK_HOME:
        gui_text_line_of(&memo->text, &layout, caret, &line);
        move_caret(call, hwnd, control ? 0 : line.start, shift);
        break;
    case VK_END:
        gui_text_line_of(&memo->text, &layout, caret, &line);
        move_caret(call, hwnd, control ? memo->text.length : line.start + line.length, shift);
        break;
    case VK_PRIOR:
    case VK_NEXT:
        page(call, hwnd, key == VK_NEXT, shift);
        break;
    case VK_DELETE:
        if (shift) {
            cut(call, hwnd);
        } else {
            erase(call, hwnd, true);
        }
        break;
    case VK_INSERT:
        if (shift) {
            paste(call, hwnd);
        } else if (control) {
            (void) copy(call, hwnd);
        }
        break;
    default:
        break;
    }

    return 0;
}

/*
 * EM_LINESCROLL: lines down and cells across, each held to how far the text
 * goes, told and drawn as a scroll; it answers TRUE whatever moved (Q22MEMO
 * linescroll: 2 lines of T1 in a 10-line box move nothing, 5 cells are 40
 * pixels). The caret stays, parked if it is out of view.
 */
static uint32_t on_line_scroll(const GuiCall *call, uint32_t hwnd, int32_t cells, int32_t lines)
{
    const GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return TRUE;
    }

    int32_t first = (int32_t) memo->first_line + lines;
    int32_t last_first = (int32_t) last_first_line(window, memo);
    uint32_t first_before = memo->first_line;
    int32_t offset_before = memo->x_offset;

    memo->first_line = (uint32_t) (first < 0 ? 0 : first > last_first ? last_first : first);
    memo->x_offset = clamp_offset(window, memo, memo->x_offset + cells * step_width(memo));
    show_scrolled(call, hwnd,
                  (memo->first_line != first_before ? MEMO_SCROLLED_LINES : 0U) |
                      (memo->x_offset != offset_before ? MEMO_SCROLLED_SIDEWAYS : 0U));
    place_caret(hwnd);

    return TRUE;
}

/* EM_SCROLLCARET brings the caret into view and answers TRUE (Q22MEMO scrollcaret). */
static uint32_t on_scroll_caret(const GuiCall *call, uint32_t hwnd)
{
    show_scrolled(call, hwnd, scroll_to_caret(hwnd));
    place_caret(hwnd);

    return TRUE;
}

/*
 * A box made smaller or larger keeps its first line and offset as far as
 * they still fit; the drawing comes from the paint the change leaves
 * (PROVISIONAL: what Windows 95 scrolls then was not measured).
 */
static void on_size(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return;
    }

    uint32_t last_first = last_first_line(window, memo);

    memo->first_line = memo->first_line > last_first ? last_first : memo->first_line;
    memo->x_offset = clamp_offset(window, memo, memo->x_offset);
    place_caret(hwnd);
}

/*
 * Where a point in the client lands: on the line it is on, the last for one
 * below the text, at the place a click puts the caret or on the character
 * under it (Q22MEMO click_l2c3, click_past_eol, click_below, dbl_tab).
 */
static uint32_t index_at_point(const GuiWindow *window, const Memo *memo, uint32_t lparam,
                               bool on_character)
{
    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    int32_t height = line_height(memo);
    int32_t x = (int16_t) (lparam & 0xFFFFU) - rect.left + memo->x_offset;
    int32_t row = (int16_t) (lparam >> 16) - rect.top;
    int32_t number = (int32_t) memo->first_line + (row >= 0 ? row : row - height + 1) / height;
    GuiTextLine line;

    gui_text_line_at(&memo->text, &layout, number > 0 ? (uint32_t) number : 0, &line);

    return on_character ? gui_text_char_at(&memo->text, &layout, &line, x)
                        : gui_text_index_at(&memo->text, &layout, &line, x);
}

/* The box holds the pointer until it is let go, so that a drag selects from here. */
static void track(uint32_t hwnd)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        memo->tracking = true;
        user32_desktop()->capture = hwnd;
    }
}

/*
 * A press puts the caret where it lands, Shift keeping the anchor, and the
 * box takes the focus if it has not (Q22MEMO click_l2c3, shift_click: the
 * anchor is the last press's).
 */
static uint32_t on_button_down(const GuiCall *call, uint32_t hwnd, uint32_t keys, uint32_t lparam)
{
    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
    }

    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    uint32_t index = index_at_point(window, memo, lparam, false);

    track(hwnd);
    move_caret(call, hwnd, index, (keys & MK_SHIFT) != 0);

    return 0;
}

/*
 * A drag moves the caret and leaves the anchor at the press (Q22MEMO
 * drag_l2, drag_lines). Past the box's edges it scrolls only as the pointer
 * moves (PROVISIONAL: Windows 95 keeps scrolling on a timer).
 */
static uint32_t on_mouse_move(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL || !memo->tracking || user32_desktop()->capture != hwnd) {
        return 0;
    }

    uint32_t index = index_at_point(window, memo, lparam, false);

    if (index != window->edit_caret) {
        move_caret(call, hwnd, index, true);
    }

    return 0;
}

static uint32_t on_button_up(const GuiCall *call, uint32_t hwnd)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL && memo->tracking) {
        memo->tracking = false;
        if (user32_desktop()->capture == hwnd) {
            user32_release_capture(call);
        }
    }

    return 0;
}

/*
 * A double click selects the word of the character it lands on and the
 * spaces after it, the caret at their end (Q22MEMO dbl_third, dbl_space,
 * dbl_tab). A drag from there goes by characters (PROVISIONAL: Windows 95
 * may go by words).
 */
static uint32_t on_double_click(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);
    uint32_t from;
    uint32_t to;

    gui_text_word_at(&memo->text, &layout, index_at_point(window, memo, lparam, true), &from, &to);
    track(hwnd);
    select_range(call, hwnd, from, to);
    show_scrolled(call, hwnd, scroll_to_caret(hwnd));
    place_caret(hwnd);

    return 0;
}

static uint32_t on_set_focus(const GuiCall *call, uint32_t hwnd)
{
    const Memo *memo = memo_of(hwnd);

    GfxFace face = user32_window_face(user32_window(hwnd));

    user32_caret_create(hwnd, user32_edit_caret_width(memo != NULL ? &memo->face : &face),
                        memo != NULL ? line_height(memo) : gfx_face_height(&face), GuiCaretSolid);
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
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || memo_of(hwnd) == NULL) {
        return 0;
    }
    if ((int32_t) start == -1) {
        start = window->edit_caret;
        end = window->edit_caret;
    }
    select_range(call, hwnd, start, end);
    place_caret(hwnd);

    return 1;
}

/*
 * Copied from the program up to its NUL, at most 65535 characters; the limit
 * is not applied. With no memory for it the box keeps the text it has.
 */
static uint32_t on_set_text(uint32_t hwnd, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);
    Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return FALSE;
    }

    const char *source = (const char *) (uintptr_t) lparam;
    uint32_t length = 0;

    if (source != NULL) {
        uint32_t needed;

        if (process_user_string_length(source, MEMO_TEXT_MOST, &needed) &&
            !make_room(memo, needed)) {
            return FALSE;
        }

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

    /*
     * Nothing is drawn now: the box is left a WM_PAINT, unless WM_SETREDRAW
     * turned drawing off (Q22MEMO settext, redraw_off); the caret stays where
     * it was until that paint puts it at the start (Q22MEMO undo_reset and
     * limit_settext, as Q16EDIT's settext for a single line).
     */
    if (!memo->no_redraw) {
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

/*
 * A new font: every layout from now on is in its face, the view is kept
 * within what the text then allows, a focused box's caret is made again as
 * high as a line, and with @p redraw the box is drawn at once (PROVISIONAL:
 * nothing measured a font changed under text that is already there).
 */
static void on_set_font(const GuiCall *call, uint32_t hwnd, uint32_t font, bool redraw)
{
    Memo *memo = memo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    user32_set_window_font(hwnd, font, false);
    if (memo == NULL || window == NULL) {
        return;
    }

    uint32_t last = last_first_line(window, memo);

    memo->face = user32_window_face(window);
    if (memo->first_line > last) {
        memo->first_line = last;
    }
    memo->x_offset = clamp_offset(window, memo, memo->x_offset);
    if (focused(hwnd)) {
        user32_caret_create(hwnd, user32_edit_caret_width(&memo->face), line_height(memo),
                            GuiCaretSolid);
        place_caret(hwnd);
    }
    if (redraw) {
        draw_now(call, hwnd, true);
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

/*
 * What EM_GETHANDLE gives: a value of this box's alone, which names nothing
 * to LocalLock, as Windows 95's (Q22MEMO handle): its window's place.
 */
static uint32_t handle_of(uint32_t hwnd)
{
    return memo_of(hwnd) != NULL ? hwnd & 0xFFFFU : 0;
}

static uint32_t on_limit(uint32_t hwnd, uint32_t wparam)
{
    Memo *memo = memo_of(hwnd);

    if (memo != NULL) {
        memo->text.limit = wparam == 0 || wparam > MEMO_LIMIT_MAX ? MEMO_LIMIT_MAX : wparam;
    }

    return 0;
}

/*
 * The box's own bars, as Windows 95's keeps them (Q22MEMO): the vertical
 * one counts lines, a page being the lines shown and the position the
 * first of them; the horizontal one counts pixels up to the widest line, a
 * page being the format rectangle's width and the position the offset.
 * Neither is ever hidden for having nothing to scroll; it is disabled
 * instead. A bar the style does not ask for is left as it is: a box that
 * wraps keeps a new bar's 0..100 (Q22MEMO wrap). A bar is drawn again only
 * when it changed.
 */
static void set_bar(uint32_t hwnd, uint32_t bar, int32_t max, uint32_t page, int32_t pos)
{
    GuiWindow *window = user32_window(hwnd);
    GuiScrollChange change = {GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS | GUI_SIF_DISABLENOSCROLL,
                              0, max, page, pos};
    gui_scroll_visibility_t visibility;

    if (window == NULL) {
        return;
    }

    GuiScrollBar before = window->scroll[bar];

    (void) gui_scrollbar_set(&window->scroll[bar], &change, &visibility);
    if (memcmp(&before, &window->scroll[bar], sizeof(before)) != 0) {
        user32_paint_scroll_bar(hwnd, bar);
    }
}

static void update_bars(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return;
    }

    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    uint32_t lines = gui_text_line_count(&memo->text, &layout);

    if ((window->style & WS_VSCROLL) != 0) {
        set_bar(hwnd, SB_VERT, lines > 0 ? (int32_t) lines - 1 : 0, visible_lines(window, memo),
                (int32_t) memo->first_line);
    }
    window = user32_window(hwnd);
    if (window != NULL && (window->style & WS_HSCROLL) != 0) {
        set_bar(hwnd, SB_HORZ, gui_text_widest(&memo->text, &layout),
                (uint32_t) (rect.right - rect.left), memo->x_offset);
    }
}

/*
 * A press on one of the box's bars scrolls it as EM_LINESCROLL would, by a
 * line or a character, and tells its parent (Q22MEMO bar_down: EN_VSCROLL,
 * first line 1; the left and right arrows move 8 pixels, a character of
 * Windows 95's font). A page is one line fewer than are shown, as PgDn's
 * (Q22MEMO bar_track: a click on the track took the first line from 2 to
 * 11), or the format width (PROVISIONAL), and a thumb puts the first line
 * or the offset where it says, as it moves.
 */
static uint32_t on_scroll(const GuiCall *call, uint32_t hwnd, bool vertical, uint32_t code,
                          int32_t pos)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    GuiTextLayout layout = layout_of(window, memo);
    RECT rect = format_rect(window, memo);
    int32_t shown = (int32_t) visible_lines(window, memo);
    int32_t page =
        vertical ? (shown > 1 ? shown - 1 : 1) : (rect.right - rect.left) / step_width(memo);
    int32_t now = vertical ? (int32_t) memo->first_line : memo->x_offset / step_width(memo);
    int32_t steps = 0;

    switch (code) {
    case GUI_SB_LINEUP:
        steps = -1;
        break;
    case GUI_SB_LINEDOWN:
        steps = 1;
        break;
    case GUI_SB_PAGEUP:
        steps = -page;
        break;
    case GUI_SB_PAGEDOWN:
        steps = page;
        break;
    case GUI_SB_THUMBTRACK:
    case GUI_SB_THUMBPOSITION:
        steps = (vertical ? pos : pos / step_width(memo)) - now;
        break;
    case GUI_SB_TOP:
        steps = -now;
        break;
    case GUI_SB_BOTTOM:
        steps = vertical ? (int32_t) last_first_line(window, memo) - now
                         : gui_text_widest(&memo->text, &layout);
        break;
    default:
        return 0;
    }

    if (steps != 0) {
        (void) on_line_scroll(call, hwnd, vertical ? 0 : steps, vertical ? steps : 0);
    }

    return 0;
}

/*
 * The wheel scrolls the box by lines, or across by characters where a
 * horizontal bar is all it has; with no bar it stays. The caret and the
 * selection stay too, and the answer is 1 whatever moved, so no parent hears
 * of it (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static uint32_t on_wheel(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    RECT rect = format_rect(window, memo);
    bool down = (window->style & WS_VSCROLL) != 0;
    bool across = !down && (window->style & WS_HSCROLL) != 0;
    int32_t page =
        down ? (int32_t) visible_lines(window, memo) : (rect.right - rect.left) / step_width(memo);
    int32_t steps;

    if (!user32_wheel_steps(wparam, page, &steps)) {
        return user32_def_window_proc(call, hwnd, WM_MOUSEWHEEL, wparam, lparam);
    }
    if (steps != 0 && (down || across)) {
        (void) on_line_scroll(call, hwnd, down ? 0 : steps, down ? steps : 0);
    }

    return 1;
}

static uint32_t handle_message(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam);

uint32_t user32_memo_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    uint32_t result = handle_message(call, hwnd, message, wparam, lparam);

    update_bars(hwnd);

    return result;
}

static uint32_t on_context_menu(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const Memo *memo = memo_of(hwnd);

    if (window == NULL || memo == NULL) {
        return 0;
    }

    User32EditState state = {memo->text.can_undo, selection_start(window), selection_end(window),
                             text_length(hwnd)};

    return user32_edit_context_menu(call, hwnd, lparam, &state);
}

static uint32_t handle_message(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    Memo *memo = memo_of(hwnd);

    /*
     * The text starts as the name WM_NCCREATE gives the window, whole; one
     * too long, or no room for the box, fails the creation.
     */
    if (memo == NULL) {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);
        const GuiWindow *window = user32_window(hwnd);

        if (message == WM_NCCREATE && result != FALSE &&
            (window == NULL || memo_create_from(hwnd, window->owner_pid, lparam) == NULL)) {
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
    /* Windows 95's EDIT answers these, and WM_CAPTURECHANGED, with 1 (Q26RBTN). */
    case WM_CREATE:
        return 1;
    case WM_SETFOCUS:
        (void) on_set_focus(call, hwnd);
        return 1;
    case WM_KILLFOCUS:
        (void) on_kill_focus(call, hwnd);
        return 1;
    case EM_SETREADONLY:
        return user32_edit_set_read_only(hwnd, wparam != 0);
    case WM_CONTEXTMENU:
        return on_context_menu(call, hwnd, lparam);
    case WM_CHAR:
        return on_char(call, hwnd, wparam);
    /* A key a multi-line box is given is answered 1 (Q26RBTN, memo_keys). */
    case WM_KEYDOWN:
        (void) on_key_down(call, hwnd, wparam);
        return 1;
    case WM_LBUTTONDOWN:
        return on_button_down(call, hwnd, wparam, lparam);
    case WM_LBUTTONDBLCLK:
        return on_double_click(call, hwnd, lparam);
    case WM_MOUSEMOVE:
        return on_mouse_move(call, hwnd, lparam);
    case WM_LBUTTONUP:
        return on_button_up(call, hwnd);
    case WM_CAPTURECHANGED:
        memo->tracking = false;
        return 1;
    case WM_VSCROLL:
    case WM_HSCROLL:
        return on_scroll(call, hwnd, message == WM_VSCROLL, wparam & 0xFFFFU,
                         (int16_t) (wparam >> 16));
    case WM_MOUSEWHEEL:
        return on_wheel(call, hwnd, wparam, lparam);
    case EM_SCROLLCARET:
        return on_scroll_caret(call, hwnd);
    case EM_LINESCROLL:
        return on_line_scroll(call, hwnd, (int32_t) wparam, (int32_t) lparam);
    /* Answered with 1, as Windows 95's multi-line EDIT does (Q26RBTN, create). */
    case WM_SIZE:
        on_size(hwnd);
        (void) user32_def_window_proc(call, hwnd, message, wparam, lparam);
        return 1;
    case EM_REPLACESEL:
        return on_replace_selection(call, hwnd, wparam, lparam);
    case EM_UNDO:
    case WM_UNDO:
        return undo(call, hwnd);
    case WM_COPY:
        return copy(call, hwnd);
    case WM_CUT:
        cut(call, hwnd);
        return 0;
    case WM_PASTE:
        paste(call, hwnd);
        return 1;
    case WM_CLEAR:
        clear(call, hwnd);
        return 0;
    case WM_SETTEXT:
        return on_set_text(hwnd, lparam);
    case WM_GETTEXT:
        return on_get_text(hwnd, wparam, lparam);
    case WM_GETTEXTLENGTH:
        return text_length(hwnd);
    case WM_SETFONT:
        on_set_font(call, hwnd, wparam, lparam != 0);
        return 0;
    case WM_GETFONT:
        return user32_window_font(hwnd);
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
    /* Enabled or disabled, the box is owed a paint in its new colours, as a single-line one. */
    case WM_ENABLE: {
        GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            user32_invalidate(window, window->client, true, false);
            user32_queue_changed(window->owner_tid);
        }
        return 0;
    }
    case WM_PAINT: {
        const GuiWindow *window = user32_window(hwnd);
        /*
         * The blank below the text is asked for once more only when the
         * paint owes an erase: a paint owed by an InvalidateRect without
         * one asks once (Q100EDIT memory, m0 and m1).
         */
        bool erase = window != NULL && window->update_erase;
        PAINTSTRUCT painted;
        uint32_t hdc;

        if (wparam != 0) {
            print_into(call, hwnd, wparam);
            return 0;
        }
        hdc = user32_begin_paint(call, hwnd, &painted);
        if (hdc != 0) {
            draw(call, hwnd, hdc, erase);
            user32_end_paint(call, hdc);
        }
        return 1;
    }
    case WM_SETCURSOR:
        return user32_edit_cursor(call, hwnd, wparam, lparam);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
