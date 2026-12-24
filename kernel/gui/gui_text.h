/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_TEXT_H_
#define _GUI_TEXT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "text.h"

/*
 * A multi-line EDIT's text as Windows 95's is: its lines, its words and its
 * one undo (Q22MEMO). Pure, so the host tests it with Windows 95's own
 * faces; the text and the undo live in buffers the caller owns.
 *
 * Lines end only at CR LF; a CR or LF alone is a character of its line. With
 * a width to wrap at, a line also breaks before the word that would pass it,
 * its trailing spaces riding along, and a word wider than a line is cut where
 * it stops fitting. Each character is as wide as the face draws it; tabs stop
 * every eight of the face's average widths (64 pixels in Fixedsys, Q22MEMO;
 * PROVISIONAL in a proportional face).
 */

#define GUI_TEXT_TAB_WIDTHS 8

typedef struct GuiText
{
    char *bytes;
    /* The bytes there are, the NUL included. */
    uint32_t capacity;
    uint32_t length;
    /* The most characters a person may type or paste in (EM_LIMITTEXT). */
    uint32_t limit;
    /*
     * The one change EM_UNDO reverses: @c undo_inserted characters at
     * @c undo_at took the place of the @c undo_removed kept in @c undo_bytes.
     * Undoing swaps the two, so a second EM_UNDO redoes (Q22MEMO undo2/3).
     */
    char *undo_bytes;
    uint32_t undo_capacity;
    bool can_undo;
    /* The change is typing, which further typing at its end joins. */
    bool undo_typing;
    uint32_t undo_at;
    uint32_t undo_inserted;
    uint32_t undo_removed;
} GuiText;

typedef enum
{
    GuiTextAlignLeft,
    GuiTextAlignCenter,
    GuiTextAlignRight
} gui_text_align_t;

typedef struct GuiTextLayout
{
    /* The face the text is drawn in, which says how wide each character is. */
    const GfxFace *face;
    /* The width lines wrap at, in pixels, or 0 for none. */
    int32_t width;
    /* Where in that width each line stands; with none to stand in, at the left. */
    gui_text_align_t align;
} GuiTextLayout;

typedef struct GuiTextLine
{
    uint32_t start;
    /* What the line shows: up to its CR LF, or up to where it wraps. */
    uint32_t length;
    /* Where the next line starts: past the CR LF, or at the wrap. */
    uint32_t next;
    /* It wraps rather than ends. */
    bool soft;
    bool last;
} GuiTextLine;

typedef enum
{
    /* The record is forgotten: SetWindowText, EM_REPLACESEL(FALSE). */
    GuiTextUndoNone,
    /* The change becomes the record. */
    GuiTextUndoRecord,
    /* As a record, but joined to the one before when it is typing that ends here. */
    GuiTextUndoTyping
} gui_text_undo_t;

typedef enum
{
    GuiTextChanged,
    /* Some or all of the new text did not fit under the limit: EN_MAXTEXT. */
    GuiTextLimited,
    /* Nothing fitted: nothing changed. */
    GuiTextNoRoom
} gui_text_change_t;

void gui_text_init(GuiText *text, char *bytes, uint32_t capacity, char *undo_bytes,
                   uint32_t undo_capacity, uint32_t limit);

/**
 * @brief New text the caller has put in @c bytes, as SetWindowText does
 *
 * The undo is forgotten. The limit is not applied (Q22MEMO limit_settext).
 */
void gui_text_reset(GuiText *text, uint32_t length);

/**
 * @brief [from, to) replaced by @p count bytes of @p source, under the limit
 *
 * What does not fit under the limit is left out.
 */
gui_text_change_t gui_text_replace(GuiText *text, uint32_t from, uint32_t to, const char *source,
                                   uint32_t count, gui_text_undo_t undo);

/**
 * @brief EM_UNDO: the record swapped back in
 *
 * @param[out] select_from_out Where the text put back starts
 * @param[out] select_to_out Where it ends, selected as Windows 95 selects it
 * @return false with nothing to undo, or no room to do it
 */
bool gui_text_undo(GuiText *text, uint32_t *select_from_out, uint32_t *select_to_out);

void gui_text_forget_undo(GuiText *text);

void gui_text_first_line(const GuiText *text, const GuiTextLayout *layout, GuiTextLine *line);

/**
 * @brief The line after @p line, in place
 *
 * @return false when @p line was the last
 */
bool gui_text_next_line(const GuiText *text, const GuiTextLayout *layout, GuiTextLine *line);

uint32_t gui_text_line_count(const GuiText *text, const GuiTextLayout *layout);

/**
 * @brief The line with a number, or the last for one past it
 *
 * @return The number of the line given
 */
uint32_t gui_text_line_at(const GuiText *text, const GuiTextLayout *layout, uint32_t number,
                          GuiTextLine *line);

/**
 * @brief The line an index is on, and its number
 *
 * A line's CR and LF are on it; an index where a line wraps is on the line
 * after; the end of the text is on the last line.
 */
uint32_t gui_text_line_of(const GuiText *text, const GuiTextLayout *layout, uint32_t index,
                          GuiTextLine *line);

/**
 * @brief Where an index of a line stands, in pixels from the layout's left
 */
int32_t gui_text_x_of(const GuiText *text, const GuiTextLayout *layout, const GuiTextLine *line,
                      uint32_t index);

/**
 * @brief Where a click at @p x, in pixels from the layout's left, puts the caret
 */
uint32_t gui_text_index_at(const GuiText *text, const GuiTextLayout *layout,
                           const GuiTextLine *line, int32_t x);

/**
 * @brief The character under @p x, in pixels from the layout's left, the
 * line's first before it, or the line's end past its last
 *
 * A double-click takes the word of the character it lands on, where a click
 * would have put the caret after it (Q22MEMO dbl_tab).
 */
uint32_t gui_text_char_at(const GuiText *text, const GuiTextLayout *layout, const GuiTextLine *line,
                          int32_t x);

/**
 * @brief The width of a line's text, in pixels
 */
int32_t gui_text_line_width(const GuiText *text, const GuiTextLayout *layout,
                            const GuiTextLine *line);

/**
 * @brief The width of the widest line, in pixels: how far the text reaches
 */
int32_t gui_text_widest(const GuiText *text, const GuiTextLayout *layout);

/**
 * @brief Where Ctrl+Right goes: the next word's start, the line's end on the
 * way, and from a line's end the next line's start
 */
uint32_t gui_text_word_right(const GuiText *text, const GuiTextLayout *layout, uint32_t index);

/**
 * @brief Where Ctrl+Left goes: the start of the word before, and from a
 * line's start the end of the line before
 */
uint32_t gui_text_word_left(const GuiText *text, const GuiTextLayout *layout, uint32_t index);

/**
 * @brief What a double-click at an index selects
 *
 * A word and the spaces after it, a click on those spaces counting as on the
 * word (Q22MEMO dbl_space). At the start of a line, on a space or nothing,
 * it is the CR LF before (dbl_tab).
 */
void gui_text_word_at(const GuiText *text, const GuiTextLayout *layout, uint32_t index,
                      uint32_t *from_out, uint32_t *to_out);

/**
 * @brief How long the text is with every wrap marked CR CR LF, as
 * EM_FMTLINES(TRUE) shows it
 */
uint32_t gui_text_formatted_length(const GuiText *text, const GuiTextLayout *layout);

/**
 * @brief How many characters a one-line box's line takes whole: it draws no part of the next one
 *        (Q97EDIT: "home" has the ink of "narrow")
 */
uint32_t gui_line_takes(const GfxFace *face, const char *line, uint32_t length, int32_t width);

/**
 * @brief A one-line box's first character shown, once its caret is in view
 *
 * It scrolls by whole characters, and not at all while the caret is in view.
 *
 * @param first The first character shown until now
 * @param width How wide the line is, in pixels
 */
uint32_t gui_line_scrolled(const GfxFace *face, const char *line, uint32_t length, uint32_t first,
                           uint32_t caret, int32_t width);

/**
 * @brief The boundary that a place in a one-line box stands for, in characters from the first
 *        shown
 *
 * @param shown The characters from the first shown to the text's end
 * @param x     Pixels from that first one's left edge
 */
uint32_t gui_line_index_at(const GfxFace *face, const char *shown, uint32_t length, int32_t x);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_TEXT_H_ */
