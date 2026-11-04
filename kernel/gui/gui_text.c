/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_text.h"

#include <stddef.h>

#include "libk.h"

static bool is_space(char value)
{
    return value == ' ' || value == '\t';
}

void gui_text_init(GuiText *text, char *bytes, uint32_t capacity, char *undo_bytes,
                   uint32_t undo_capacity, uint32_t limit)
{
    memset(text, 0, sizeof(*text));
    text->bytes = bytes;
    text->capacity = capacity;
    text->undo_bytes = undo_bytes;
    text->undo_capacity = undo_capacity;
    text->limit = limit;
    if (capacity != 0) {
        bytes[0] = '\0';
    }
}

void gui_text_forget_undo(GuiText *text)
{
    text->can_undo = false;
    text->undo_typing = false;
}

void gui_text_reset(GuiText *text, uint32_t length)
{
    text->length = length < text->capacity ? length : text->capacity - 1;
    text->bytes[text->length] = '\0';
    gui_text_forget_undo(text);
}

/* Keeps [from, to) as the record, unless typing at the record's end joins it. */
static void record(GuiText *text, uint32_t from, uint32_t to, uint32_t count, gui_text_undo_t undo)
{
    uint32_t removed = to - from;

    if (undo == GuiTextUndoNone) {
        gui_text_forget_undo(text);
        return;
    }
    if (undo == GuiTextUndoTyping && text->can_undo && text->undo_typing && removed == 0 &&
        from == text->undo_at + text->undo_inserted) {
        text->undo_inserted += count;
        return;
    }
    if (text->undo_bytes == NULL || removed > text->undo_capacity) {
        gui_text_forget_undo(text);
        return;
    }

    memcpy(text->undo_bytes, text->bytes + from, removed);
    text->can_undo = true;
    text->undo_typing = undo == GuiTextUndoTyping;
    text->undo_at = from;
    text->undo_inserted = count;
    text->undo_removed = removed;
}

gui_text_change_t gui_text_replace(GuiText *text, uint32_t from, uint32_t to, const char *source,
                                   uint32_t count, gui_text_undo_t undo)
{
    gui_text_change_t result = GuiTextChanged;

    if (from > to) {
        uint32_t swap = from;

        from = to;
        to = swap;
    }
    if (to > text->length) {
        to = text->length;
    }
    if (from > to) {
        from = to;
    }

    uint32_t kept = text->length - (to - from);
    uint32_t room = text->limit > kept ? text->limit - kept : 0;
    uint32_t space = text->capacity - 1 - kept;

    if (room > space) {
        room = space;
    }
    if (count > room) {
        count = room;
        result = GuiTextLimited;
    }
    if (count == 0 && from == to) {
        return result == GuiTextLimited ? GuiTextNoRoom : GuiTextChanged;
    }

    record(text, from, to, count, undo);
    memmove(text->bytes + from + count, text->bytes + to, text->length - to);
    memcpy(text->bytes + from, source, count);
    text->length = kept + count;
    text->bytes[text->length] = '\0';

    return result;
}

bool gui_text_undo(GuiText *text, uint32_t *select_from_out, uint32_t *select_to_out)
{
    uint32_t at = text->undo_at;
    uint32_t inserted = text->undo_inserted;
    uint32_t removed = text->undo_removed;

    if (!text->can_undo || at + inserted > text->length ||
        text->length + removed >= text->capacity || inserted > text->undo_capacity) {
        return false;
    }

    /* What comes back goes after what is undone, which then takes its place as the record. */
    memmove(text->bytes + at + inserted + removed, text->bytes + at + inserted,
            text->length - at - inserted);
    memcpy(text->bytes + at + inserted, text->undo_bytes, removed);
    memcpy(text->undo_bytes, text->bytes + at, inserted);
    memmove(text->bytes + at, text->bytes + at + inserted, text->length + removed - at - inserted);
    text->length = text->length - inserted + removed;
    text->bytes[text->length] = '\0';

    text->undo_inserted = removed;
    text->undo_removed = inserted;
    text->undo_typing = false;
    *select_from_out = at;
    *select_to_out = at + removed;

    return true;
}

/* Where the CR LF ending the line from @p start is, or the text's end. */
static uint32_t hard_end(const GuiText *text, uint32_t start, bool *found_out)
{
    for (uint32_t index = start; index + 1 < text->length; index++) {
        if (text->bytes[index] == '\r' && text->bytes[index + 1] == '\n') {
            *found_out = true;
            return index;
        }
    }
    *found_out = false;

    return text->length;
}

/* Where a character starting at @p x ends: a tab at the next stop. */
static int32_t advance(const GuiTextLayout *layout, char value, int32_t x)
{
    if (value == '\t') {
        int32_t stop = GUI_TEXT_TAB_WIDTHS * gfx_face_average(layout->face);

        return stop > 0 ? (x / stop + 1) * stop : x;
    }

    return x + gfx_face_advance(layout->face, (uint8_t) value);
}

/*
 * Spaces never make a line wrap, so they ride at its end however far they
 * go; the wrap comes before the first character of a word that passes the
 * width, after the spaces before it, or, for a word with none before it on
 * the line, at that character (Q22MEMO wrap_long_word: 33 then 27).
 */
static void line_from(const GuiText *text, const GuiTextLayout *layout, uint32_t start,
                      GuiTextLine *line)
{
    bool found;
    uint32_t end = hard_end(text, start, &found);

    line->start = start;
    line->soft = false;
    if (layout->width > 0) {
        int32_t x = 0;
        uint32_t last_break = 0;

        for (uint32_t index = start; index < end; index++) {
            char value = text->bytes[index];
            int32_t next_x = advance(layout, value, x);

            if (is_space(value)) {
                x = next_x;
                last_break = index + 1;
                continue;
            }
            if (next_x > layout->width && index > start) {
                uint32_t cut = last_break != 0 ? last_break : index;

                line->length = cut - start;
                line->next = cut;
                line->soft = true;
                line->last = false;
                return;
            }
            x = next_x;
        }
    }

    line->length = end - start;
    line->next = found ? end + 2 : end;
    line->last = !found;
}

void gui_text_first_line(const GuiText *text, const GuiTextLayout *layout, GuiTextLine *line)
{
    line_from(text, layout, 0, line);
}

bool gui_text_next_line(const GuiText *text, const GuiTextLayout *layout, GuiTextLine *line)
{
    if (line->last) {
        return false;
    }
    line_from(text, layout, line->next, line);

    return true;
}

uint32_t gui_text_line_count(const GuiText *text, const GuiTextLayout *layout)
{
    GuiTextLine line;
    uint32_t count = 1;

    gui_text_first_line(text, layout, &line);
    while (gui_text_next_line(text, layout, &line)) {
        count++;
    }

    return count;
}

uint32_t gui_text_line_at(const GuiText *text, const GuiTextLayout *layout, uint32_t number,
                          GuiTextLine *line)
{
    uint32_t reached = 0;

    gui_text_first_line(text, layout, line);
    while (reached < number && gui_text_next_line(text, layout, line)) {
        reached++;
    }

    return reached;
}

uint32_t gui_text_line_of(const GuiText *text, const GuiTextLayout *layout, uint32_t index,
                          GuiTextLine *line)
{
    uint32_t number = 0;

    gui_text_first_line(text, layout, line);
    while (!line->last && index >= line->next) {
        gui_text_next_line(text, layout, line);
        number++;
    }

    return number;
}

int32_t gui_text_x_of(const GuiText *text, const GuiTextLayout *layout, const GuiTextLine *line,
                      uint32_t index)
{
    uint32_t end = line->start + line->length;
    int32_t x = 0;

    for (uint32_t at = line->start; at < index && at < end; at++) {
        x = advance(layout, text->bytes[at], x);
    }

    return x;
}

int32_t gui_text_line_width(const GuiText *text, const GuiTextLayout *layout,
                            const GuiTextLine *line)
{
    return gui_text_x_of(text, layout, line, line->start + line->length);
}

int32_t gui_text_widest(const GuiText *text, const GuiTextLayout *layout)
{
    GuiTextLine line;
    int32_t widest = 0;

    gui_text_first_line(text, layout, &line);
    do {
        int32_t width = gui_text_line_width(text, layout, &line);

        widest = width > widest ? width : widest;
    } while (gui_text_next_line(text, layout, &line));

    return widest;
}

/*
 * A character is passed once @p x is more than half its width into it, a
 * tab once more than half an average width, however far it reaches
 * (Q22MEMO drag_lines: 17 pixels into the leading tab is after it, and so
 * is Down from 40; a tab's in a proportional face PROVISIONAL).
 */
uint32_t gui_text_index_at(const GuiText *text, const GuiTextLayout *layout,
                           const GuiTextLine *line, int32_t x)
{
    uint32_t end = line->start + line->length;
    int32_t left = 0;

    for (uint32_t at = line->start; at < end; at++) {
        char value = text->bytes[at];
        int32_t width = value == '\t' ? gfx_face_average(layout->face)
                                      : gfx_face_advance(layout->face, (uint8_t) value);

        if (x - left <= width / 2) {
            return at;
        }
        left = advance(layout, value, left);
    }

    return end;
}

uint32_t gui_text_char_at(const GuiText *text, const GuiTextLayout *layout, const GuiTextLine *line,
                          int32_t x)
{
    uint32_t end = line->start + line->length;
    int32_t left = 0;

    for (uint32_t at = line->start; at < end; at++) {
        left = advance(layout, text->bytes[at], left);
        if (x < left) {
            return at;
        }
    }

    return end;
}

/* From Q22MEMO: 18 → 22 → 28 → 33, and 74 → 77 (the line's end) → 79 (the next line). */
uint32_t gui_text_word_right(const GuiText *text, const GuiTextLayout *layout, uint32_t index)
{
    GuiTextLine line;
    uint32_t end;

    gui_text_line_of(text, layout, index, &line);
    end = line.start + line.length;
    if (index >= end) {
        return line.last ? text->length : line.next;
    }
    while (index < end && !is_space(text->bytes[index])) {
        index++;
    }
    while (index < end && is_space(text->bytes[index])) {
        index++;
    }

    return index;
}

/* From Q22MEMO: 79 (a line's start) → 77 (the end of the line before), and 33 → 28. */
uint32_t gui_text_word_left(const GuiText *text, const GuiTextLayout *layout, uint32_t index)
{
    GuiTextLine line;

    gui_text_line_of(text, layout, index, &line);
    if (index <= line.start) {
        GuiTextLine before;

        if (line.start == 0) {
            return 0;
        }
        gui_text_line_of(text, layout, line.start - 1, &before);
        return before.start + before.length;
    }
    while (index > line.start && is_space(text->bytes[index - 1])) {
        index--;
    }
    while (index > line.start && !is_space(text->bytes[index - 1])) {
        index--;
    }

    return index;
}

void gui_text_word_at(const GuiText *text, const GuiTextLayout *layout, uint32_t index,
                      uint32_t *from_out, uint32_t *to_out)
{
    GuiTextLine line;
    uint32_t end;
    uint32_t from = index;
    uint32_t to = index;

    gui_text_line_of(text, layout, index, &line);
    end = line.start + line.length;
    if (index == line.start && line.start != 0 && (index >= end || is_space(text->bytes[index]))) {
        GuiTextLine before;

        gui_text_line_of(text, layout, line.start - 1, &before);
        *from_out = before.start + before.length;
        *to_out = line.start;
        return;
    }

    while (from > line.start && !is_space(text->bytes[from - 1])) {
        from--;
    }
    while (to < end && !is_space(text->bytes[to])) {
        to++;
    }
    while (to < end && is_space(text->bytes[to])) {
        to++;
    }
    *from_out = from;
    *to_out = to;
}

uint32_t gui_text_formatted_length(const GuiText *text, const GuiTextLayout *layout)
{
    GuiTextLine line;
    uint32_t length = text->length;

    gui_text_first_line(text, layout, &line);
    do {
        if (line.soft) {
            length += 3;
        }
    } while (gui_text_next_line(text, layout, &line));

    return length;
}

void gui_text_break_lines(char *out, uint32_t out_size, const char *text, uint32_t limit)
{
    uint32_t length = 0;
    uint32_t line_start = 0;
    uint32_t last_space = 0;
    bool has_space = false;

    for (const char *at = text; *at != '\0' && length + 2 < out_size; at++) {
        out[length] = *at;
        if (*at == '\n') {
            line_start = length + 1;
            has_space = false;
        } else if (*at == ' ') {
            last_space = length;
            has_space = true;
        }
        length++;

        if (*at == '\r' || *at == '\n' || length - line_start <= limit) {
            continue;
        }
        if (has_space) {
            out[last_space] = '\n';
            line_start = last_space + 1;
            has_space = false;
        } else {
            /* The character past the limit starts the next line. */
            out[length] = out[length - 1];
            out[length - 1] = '\n';
            line_start = length;
            length++;
        }
    }
    out[length] = '\0';
}
