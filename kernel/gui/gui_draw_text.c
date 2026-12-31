/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_draw_text.h"

#include "libk.h"

#define TAB_DEFAULT 8U
#define ELLIPSIS "..."
#define ELLIPSIS_LENGTH 3U
#define NO_UNDERLINE 0xFFFFFFFFU

/* The flags DT_TABSTOP's count shares its bits with. */
#define TABSTOP_SHARED                                                                             \
    (GUI_DT_NOCLIP | GUI_DT_EXTERNALLEADING | GUI_DT_CALCRECT | GUI_DT_NOPREFIX | GUI_DT_INTERNAL)

typedef struct
{
    const GuiTextMetrics *metrics;
    uint32_t flags;
    int32_t tab_width;
    int32_t limit;
    int32_t left_margin;
    int32_t right_margin;
    int32_t bottom;
    /* The last line there is room for is laid. */
    bool full;
    /* Where the text left out begins, when that is inside one of its lines. */
    const char *cut_at;
    GuiDrawText *out;
} Layout;

/* One line of the caller's text, before its prefixes are taken out. */
typedef struct
{
    const char *text;
    uint32_t length;
} Source;

uint32_t gui_draw_text_flags(uint32_t format)
{
    return (format & GUI_DT_TABSTOP) != 0 ? format & ~(uint32_t) TABSTOP_SHARED : format;
}

static int32_t width_of(const Layout *layout, const char *text, uint32_t length)
{
    return length == 0 ? 0 : layout->metrics->width(text, length, layout->metrics->context);
}

/* A width of @p length characters as the text's extent: with the overhang, which no text has. */
static int32_t extent_of(const Layout *layout, int32_t width, uint32_t length)
{
    return length == 0 ? width : width + layout->metrics->overhang;
}

/* The width of shown text, tabs stopping every tab_width from the line's start. */
static int32_t line_width(const Layout *layout, const char *text, uint32_t length)
{
    int32_t x = 0;
    uint32_t start = 0;

    if (layout->tab_width == 0) {
        return width_of(layout, text, length);
    }

    for (uint32_t index = 0; index <= length; index++) {
        if (index == length || text[index] == '\t') {
            x += width_of(layout, text + start, index - start);
            if (index < length) {
                x = (x / layout->tab_width + 1) * layout->tab_width;
            }
            start = index + 1;
        }
    }

    return x;
}

/*
 * The text a line shows: each '&' takes itself out and underlines the
 * character after it, "&&" shows one '&', and a last '&' shows nothing.
 * The first character so marked is the one underlined.
 */
static uint32_t strip_prefixes(const Layout *layout, Source line, char *shown, uint32_t room,
                               uint32_t *underline)
{
    uint32_t length = 0;

    *underline = NO_UNDERLINE;
    for (uint32_t index = 0; index < line.length && length < room; index++) {
        char character = line.text[index];

        if (character == '&' && (layout->flags & GUI_DT_NOPREFIX) == 0) {
            if (index + 1 == line.length) {
                break;
            }
            index++;
            character = line.text[index];
            if (character != '&' && *underline == NO_UNDERLINE) {
                *underline = length;
            }
        }
        shown[length++] = character;
    }

    return length;
}

/* Whether a line has room for a width: where the x axis is turned round both are below 0. */
static bool has_room(const Layout *layout, int32_t width)
{
    return width < 0 ? width >= layout->limit : width <= layout->limit;
}

static bool fits(const Layout *layout, const char *text, uint32_t length, int32_t extra)
{
    return has_room(layout, extent_of(layout, line_width(layout, text, length), length) + extra);
}

/* Answers how many characters from the start of text fit on the line with extra more pixels. */
static uint32_t count_fitting(const Layout *layout, const char *text, uint32_t length,
                              int32_t extra)
{
    uint32_t most_possible = length;
    uint32_t known_fitting = 0U;

    while (known_fitting < most_possible) {
        /* Rounding up keeps the probe above known_fitting, so every pass narrows the bounds. */
        uint32_t probe = most_possible - (most_possible - known_fitting) / 2U;

        if (fits(layout, text, probe, extra)) {
            known_fitting = probe;
        } else {
            most_possible = probe - 1U;
        }
    }

    return known_fitting;
}

static uint32_t last_part_start(const char *text, uint32_t length)
{
    uint32_t start = 0U;

    /* The final character is left out because a separator there begins no part. */
    for (uint32_t i = 0U; i + 1U < length; i++) {
        if (text[i] == '\\' || text[i] == ':') {
            start = i;
        }
    }

    return start;
}

static uint32_t shorten_path(const Layout *layout, char *shown, uint32_t length, uint32_t room)
{
    uint32_t part = last_part_start(shown, length);
    uint32_t part_length = length - part;
    int32_t dots_width = width_of(layout, ELLIPSIS, ELLIPSIS_LENGTH);
    int32_t part_width = width_of(layout, shown + part, part_length);

    /* Even the whole start can fit, since a tab in the part may be narrower taken by itself. */
    uint32_t kept = count_fitting(layout, shown, part, dots_width + part_width);
    uint32_t new_length = kept + ELLIPSIS_LENGTH + part_length;

    if (new_length > room) {
        return length;
    }

    /* The part moves first, since the dots may cover the place it stood in. */
    memmove(shown + kept + ELLIPSIS_LENGTH, shown + part, part_length);
    memcpy(shown + kept, ELLIPSIS, ELLIPSIS_LENGTH);

    return new_length;
}

static uint32_t shorten_end(const Layout *layout, char *shown, uint32_t length, uint32_t room)
{
    /* A negative limit makes even an empty text too wide, yet it has nothing to cut. */
    if (length == 0U || room <= ELLIPSIS_LENGTH) {
        return length;
    }

    int32_t dots_width = width_of(layout, ELLIPSIS, ELLIPSIS_LENGTH);
    uint32_t most = room - ELLIPSIS_LENGTH;

    /* If one character more would fit, the right result needs more memory than there is. */
    if (length > most && fits(layout, shown, most + 1U, dots_width)) {
        return length;
    }

    uint32_t kept = length < most ? length : most;

    /* Each try measures from the start of the line, because only there are tab stops known. */
    while (kept > 1U && !fits(layout, shown, kept, dots_width)) {
        kept--;
    }

    memcpy(shown + kept, ELLIPSIS, ELLIPSIS_LENGTH);

    return kept + ELLIPSIS_LENGTH;
}

/*
 * DT_PATH_ELLIPSIS, DT_END_ELLIPSIS and DT_WORD_ELLIPSIS, for a line that does not
 * fit. A path keeps its last part whole (Q30DRAW), even where that alone is too
 * wide, and a tab in that part counts by itself (PROVISIONAL). At the end the dots
 * come after any letter, inside a word as well, and one letter is left at least
 * (Q113RGNF: a caption with little room reads "s...").
 */
static uint32_t shorten(const Layout *layout, char *shown, uint32_t length, uint32_t room)
{
    uint32_t new_length = length;

    if ((layout->flags & GUI_DT_PATH_ELLIPSIS) != 0U) {
        new_length = shorten_path(layout, shown, new_length, room);
    }

    /* The path's last part stays whole even if it alone is too wide, so the end may need a cut. */
    if ((layout->flags & (GUI_DT_END_ELLIPSIS | GUI_DT_WORD_ELLIPSIS)) != 0U &&
        !fits(layout, shown, new_length, 0)) {
        new_length = shorten_end(layout, shown, new_length, room);
    }

    return new_length;
}

/* A line placed: its runs between tabs, its width, the underline's place. */
static void add_line(Layout *layout, const char *shown, uint32_t length, uint32_t underline,
                     int32_t y)
{
    GuiDrawText *out = layout->out;

    if (out->line_count == GUI_DRAW_TEXT_LINES || out->shown_length + length > GUI_DRAW_TEXT_SIZE) {
        return;
    }

    GuiDrawTextLine *line = &out->lines[out->line_count++];
    uint32_t base = out->shown_length;
    int32_t x = 0;
    uint32_t start = 0;

    memcpy(out->shown + base, shown, length);
    out->shown_length += length;
    line->y = y;
    line->first_run = out->run_count;
    line->broken = false;
    for (uint32_t index = 0; index <= length; index++) {
        bool tab = index < length && shown[index] == '\t' && layout->tab_width != 0;

        if (index != length && !tab) {
            continue;
        }
        if (index > start && out->run_count < GUI_DRAW_TEXT_RUNS) {
            out->runs[out->run_count++] = (GuiDrawTextRun) {base + start, index - start, x};
        }
        x += width_of(layout, shown + start, index - start);
        if (tab) {
            x = (x / layout->tab_width + 1) * layout->tab_width;
        }
        start = index + 1;
    }
    line->run_count = out->run_count - line->first_run;
    line->width = extent_of(layout, x, length);
    line->calc_width = line->width;
    if (underline != NO_UNDERLINE && underline < length) {
        int32_t overhang = layout->metrics->overhang;

        line->underline_x = line_width(layout, shown, underline);
        line->underline_width = width_of(layout, shown + underline, 1) + overhang - overhang / 2;
    }
}

/*
 * Where a hard line breaks for DT_WORDBREAK: after the last word that fits, or
 * after one word. The break takes one space with it and no more: the spaces
 * after it start the next line (Q30DRAW, wrap_spaces). With DT_EDITCONTROL a
 * word wider than the line is broken itself, after the characters that fit,
 * one at least (a message box's text, run 11; PROVISIONAL).
 */
static uint32_t word_break(const Layout *layout, const char *shown, uint32_t length, uint32_t *next)
{
    uint32_t end = 0;
    uint32_t index = 0;

    while (index < length) {
        uint32_t word_end = index;

        while (word_end < length && shown[word_end] != ' ') {
            word_end++;
        }
        if (end != 0 && !fits(layout, shown, word_end, 0)) {
            *next = shown[end] == ' ' ? end + 1 : end;
            return end;
        }
        if ((layout->flags & GUI_DT_EDITCONTROL) != 0 && !fits(layout, shown, word_end, 0)) {
            uint32_t fitting = count_fitting(layout, shown, word_end, 0);

            *next = fitting != 0 ? fitting : 1;
            return *next;
        }
        end = word_end;
        index = word_end;
        while (index < length && shown[index] == ' ') {
            index++;
        }
        if (end == 0 && word_end == 0) {
            end = index;
        }
    }

    *next = length;

    return end;
}

/*
 * Whether the line at @p y is the last one drawn: it reaches below the
 * rectangle, or with DT_EDITCONTROL the one after it would, unless the text is
 * not cut or only measured (PROVISIONAL). Where the y axis is turned round,
 * below is less.
 */
static bool fills(const Layout *layout, int32_t y, int32_t line_height)
{
    int32_t lines = (layout->flags & GUI_DT_EDITCONTROL) != 0 ? 2 : 1;
    int32_t end = y + lines * line_height;

    return (layout->flags & (GUI_DT_NOCLIP | GUI_DT_CALCRECT)) == 0 &&
           (line_height < 0 ? end < layout->bottom : end > layout->bottom);
}

/* How many of the line's characters its first @p shown ones on the screen come from. */
static uint32_t source_length(const Layout *layout, Source line, uint32_t shown)
{
    uint32_t index = 0;

    for (; shown > 0 && index < line.length; shown--) {
        bool prefix = line.text[index] == '&' && (layout->flags & GUI_DT_NOPREFIX) == 0;

        index += prefix ? 2 : 1;
    }

    return index;
}

/* Breaks one hard line as DT_WORDBREAK asks, or not at all, and places what it gives. */
static int32_t place_hard_line(Layout *layout, Source line, int32_t y, int32_t line_height)
{
    char *shown = layout->out->line;
    uint32_t underline;
    uint32_t length = strip_prefixes(layout, line, shown, GUI_DRAW_TEXT_SIZE, &underline);

    if ((layout->flags & GUI_DT_WORDBREAK) == 0 || (layout->flags & GUI_DT_SINGLELINE) != 0) {
        if ((layout->flags & (GUI_DT_END_ELLIPSIS | GUI_DT_PATH_ELLIPSIS | GUI_DT_WORD_ELLIPSIS)) !=
                0 &&
            !fits(layout, shown, length, 0)) {
            length = shorten(layout, shown, length, GUI_DRAW_TEXT_SIZE);
            if (!layout->out->ellipsis) {
                layout->out->ellipsis = true;
                memcpy(layout->out->modified, shown, length);
                layout->out->modified_length = length;
            }
        }
        add_line(layout, shown, length, underline, y);
        layout->full = fills(layout, y, line_height);
        return y + line_height;
    }

    uint32_t start = 0;

    do {
        uint32_t next;
        uint32_t end = start + word_break(layout, shown + start, length - start, &next);
        uint32_t marked = underline >= start && underline < end ? underline - start : NO_UNDERLINE;
        uint32_t before = layout->out->line_count;

        add_line(layout, shown + start, end - start, marked, y);
        if (layout->out->line_count > before) {
            GuiDrawTextLine *placed = &layout->out->lines[before];
            bool broken = start + next < length && shown[end] == ' ';
            int32_t blank = broken ? width_of(layout, shown + end, 1) : 0;

            placed->broken = broken;
            if (broken && has_room(layout, placed->width + blank)) {
                placed->calc_width += blank;
            }
        }
        layout->full = fills(layout, y, line_height);
        y += line_height;
        start += next;
    } while (start < length && !layout->full);
    if (start < length) {
        layout->cut_at = line.text + source_length(layout, line, start);
    }

    return y;
}

/*
 * The next hard line, unless the text is one line: up to a CR or an LF, which
 * together, in either order, end one line and not two.
 */
static bool next_source(const char *text, uint32_t length, uint32_t *at, bool single, Source *line)
{
    uint32_t start = *at;
    uint32_t end = start;

    if (start >= length) {
        return false;
    }
    if (single) {
        *line = (Source) {text + start, length - start};
        *at = length;
        return true;
    }

    while (end < length && text[end] != '\r' && text[end] != '\n') {
        end++;
    }
    *line = (Source) {text + start, end - start};
    if (end + 1 < length && ((text[end] == '\r' && text[end + 1] == '\n') ||
                             (text[end] == '\n' && text[end + 1] == '\r'))) {
        end += 2;
    } else if (end < length) {
        end++;
    }
    *at = end;

    return true;
}

static void align(Layout *layout, RECT rect, int32_t lines_height)
{
    GuiDrawText *out = layout->out;
    int32_t width = rect.right - rect.left;
    int32_t height = rect.bottom - rect.top;
    int32_t shift_y = 0;

    if ((layout->flags & GUI_DT_SINGLELINE) != 0) {
        if ((layout->flags & GUI_DT_VCENTER) != 0) {
            /*
             * Halfway, a pixel left over below the text (Q119MTX dt: 13 in 28
             * start 7 down). Text higher than its rectangle is rounded the
             * same way (PROVISIONAL).
             */
            shift_y = (height - lines_height) >> 1;
        } else if ((layout->flags & GUI_DT_BOTTOM) != 0) {
            shift_y = height - lines_height;
        }
    }

    for (uint32_t index = 0; index < out->line_count; index++) {
        GuiDrawTextLine *line = &out->lines[index];

        if ((layout->flags & GUI_DT_CENTER) != 0) {
            line->x = (rect.left + layout->left_margin + rect.right - layout->right_margin -
                       line->width) /
                          2 -
                      rect.left;
        } else if ((layout->flags & GUI_DT_RIGHT) != 0) {
            line->x = width - layout->right_margin - line->width;
        } else {
            line->x = layout->left_margin;
        }
        line->y += shift_y;
    }

    out->answer = shift_y + lines_height;
}

void gui_draw_text_layout(const char *text, uint32_t length, uint32_t format, RECT rect,
                          const GuiTextMetrics *metrics, GuiDrawText *out)
{
    GuiDrawTextParams params = {(format & GUI_DT_TABSTOP) != 0 ? (format >> 8) & 0xFFU : 0, 0, 0};

    gui_draw_text_layout_ex(text, length, gui_draw_text_flags(format), rect, metrics, &params, out);
}

void gui_draw_text_layout_ex(const char *text, uint32_t length, uint32_t format, RECT rect,
                             const GuiTextMetrics *metrics, const GuiDrawTextParams *params,
                             GuiDrawText *out)
{
    uint32_t tabs = (format & GUI_DT_TABSTOP) != 0 ? params->tab_length : TAB_DEFAULT;
    int32_t room = rect.right - rect.left - params->left_margin - params->right_margin;
    Layout layout = {
        metrics,
        format,
        0,
        room,
        params->left_margin,
        params->right_margin,
        rect.bottom - rect.top,
        false,
        NULL,
        out,
    };
    int32_t line_height = metrics->height;
    int32_t y = 0;
    int32_t widest = 0;
    uint32_t at = 0;
    bool single = (format & GUI_DT_SINGLELINE) != 0;
    Source line;

    memset(out, 0, sizeof(*out));
    if ((layout.flags & GUI_DT_EXPANDTABS) != 0) {
        layout.tab_width = (int32_t) (tabs == 0 ? TAB_DEFAULT : tabs) * metrics->average_width;
    }
    if ((layout.flags & GUI_DT_EXTERNALLEADING) != 0) {
        line_height += metrics->external_leading;
    }
    if (length > GUI_DRAW_TEXT_SIZE) {
        length = GUI_DRAW_TEXT_SIZE;
    }

    while (!layout.full && next_source(text, length, &at, single, &line)) {
        y = place_hard_line(&layout, line, y, line_height);
    }
    out->length_drawn = layout.cut_at != NULL ? (uint32_t) (layout.cut_at - text) : at;

    /*
     * A break at the very end starts a line, an empty one (Q30DRAW, trail_lf),
     * but none with DT_EDITCONTROL (PROVISIONAL).
     */
    if (!single && (format & GUI_DT_EDITCONTROL) == 0 && length > 0 &&
        (text[length - 1] == '\r' || text[length - 1] == '\n')) {
        y = place_hard_line(&layout, (Source) {text + length, 0}, y, line_height);
    }

    for (uint32_t index = 0; index < out->line_count; index++) {
        int32_t wide = out->lines[index].calc_width;

        /* Every width is below 0 in a DC whose x axis runs the other way. */
        if ((wide > 0 && wide > widest) || (wide < 0 && wide < widest)) {
            widest = wide;
        }
    }

    /*
     * DT_CALCRECT's bottom is where the answer says the text ends, below a
     * DT_VCENTER or DT_BOTTOM shift too (Q30DRAW, vcenter, bottom). Nothing
     * to lay out leaves an empty rectangle and answers 1 (empty).
     */
    align(&layout, rect, y);
    if (length == 0) {
        out->calc = (RECT) {rect.left, rect.top, rect.left, rect.top};
        out->answer = 1;
        return;
    }
    out->calc = (RECT) {rect.left, rect.top,
                        rect.left + params->left_margin + widest + params->right_margin,
                        rect.top + out->answer};
}
