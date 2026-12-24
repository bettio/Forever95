/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The multi-line EDIT's text, run in Notepad's box's face (SYSTEM_FIXED_FONT,
 * 8 pixels a character, a 270-pixel format rect) so that its answers are the
 * ones Q22MEMO read: T1's lines, the caret's columns, clicks, word moves,
 * double-clicks, the wraps at 270 and 128 pixels with EM_FMTLINES's lengths,
 * and EM_UNDO undoing and redoing; then in the System font, whose characters
 * are as wide as each draws; then lines in the middle and on the right.
 */

#include "host_test.h"

#include <string.h>

#include "font.h"
#include "gui_text.h"

#define T1                                                                                         \
    "First line\r\n\tTab\r\nThe third line is long enough to scroll sideways in the "              \
    "box\r\n\r\nend"

static char bytes[1024];
static char undo_bytes[1024];
static GuiText text;
static GfxFace fixed;
static GuiTextLayout unwrapped = {&fixed, 0, GuiTextAlignLeft};
static GuiTextLayout wrapped = {&fixed, 270, GuiTextAlignLeft};
static GuiTextLayout narrow = {&fixed, 128, GuiTextAlignLeft};

/* A strike of the table by face and height; the test fails without it. */
static GfxFace face_named(const char *name, uint8_t height)
{
    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);

        if (strcmp(font->face, name) == 0 && font->height == height) {
            return gfx_face_plain(font);
        }
    }
    host_expect("the face is in the table", false);

    return gfx_face_plain(gfx_font_system());
}

static void set(const char *value)
{
    gui_text_init(&text, bytes, sizeof(bytes), undo_bytes, sizeof(undo_bytes), 0xFFFF);
    memcpy(bytes, value, strlen(value));
    gui_text_reset(&text, (uint32_t) strlen(value));
}

static void expect_lines(const char *what, const GuiTextLayout *layout, const uint32_t *starts,
                         const uint32_t *lengths, uint32_t count)
{
    GuiTextLine line;
    uint32_t number = 0;

    host_expect_u32(what, gui_text_line_count(&text, layout), count);
    gui_text_first_line(&text, layout, &line);
    do {
        if (number < count) {
            host_expect_u32(what, line.start, starts[number]);
            host_expect_u32(what, line.length, lengths[number]);
        }
        number++;
    } while (gui_text_next_line(&text, layout, &line));
}

/* EM_FMTLINES's text: every wrap marked CR CR LF, as the EDIT copies it out. */
static void formatted(const GuiTextLayout *layout, char *out)
{
    GuiTextLine line;
    uint32_t used = 0;

    gui_text_first_line(&text, layout, &line);
    do {
        memcpy(out + used, bytes + line.start, line.next - line.start);
        used += line.next - line.start;
        if (line.soft) {
            memcpy(out + used, "\r\r\n", 3);
            used += 3;
        }
    } while (gui_text_next_line(&text, layout, &line));
    out[used] = '\0';
}

static void test_t1_lines(void)
{
    static const uint32_t starts[] = {0, 12, 18, 79, 81};
    static const uint32_t lengths[] = {10, 4, 59, 0, 3};
    static const uint32_t chars[] = {0, 9, 10, 11, 12, 16, 17, 18, 76, 77, 78, 79, 80, 81, 84, 85};
    static const uint32_t lines[] = {0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 4, 4};
    GuiTextLine line;

    set(T1);
    host_expect_u32("T1 is 84 characters", text.length, 84);
    expect_lines("T1's lines", &unwrapped, starts, lengths, 5);
    for (uint32_t index = 0; index < sizeof(chars) / sizeof(chars[0]); index++) {
        host_expect_u32("EM_LINEFROMCHAR", gui_text_line_of(&text, &unwrapped, chars[index], &line),
                        lines[index]);
    }

    set("");
    host_expect_u32("an empty box has a line", gui_text_line_count(&text, &unwrapped), 1);
    set("abc\r\n");
    host_expect_u32("a last CR LF starts an empty line", gui_text_line_count(&text, &unwrapped), 2);
}

/* Q22MEMO's caret: x is 1 + these, and a click at x lands on the nearer boundary. */
static void test_columns(void)
{
    GuiTextLine line;

    set(T1);
    gui_text_line_at(&text, &unwrapped, 1, &line);
    host_expect_u32("after the tab", (uint32_t) gui_text_x_of(&text, &unwrapped, &line, 13), 64);
    host_expect_u32("the end of \\tTab", (uint32_t) gui_text_x_of(&text, &unwrapped, &line, 16),
                    88);
    host_expect_u32("down from x 40 into the tab", gui_text_index_at(&text, &unwrapped, &line, 40),
                    13);
    host_expect_u32("drag_lines: 17 into the tab is after it",
                    gui_text_index_at(&text, &unwrapped, &line, 17), 13);
    host_expect_u32("half a cell into the tab is still before it",
                    gui_text_index_at(&text, &unwrapped, &line, 4), 12);
    host_expect_u32("dbl_tab lands on the tab", gui_text_char_at(&text, &unwrapped, &line, 17), 12);
    gui_text_line_at(&text, &unwrapped, 2, &line);
    host_expect_u32("down again, at x 64", gui_text_index_at(&text, &unwrapped, &line, 64), 26);
    host_expect_u32("click_l2c3", gui_text_index_at(&text, &unwrapped, &line, 25), 21);
    host_expect_u32("dbl_third lands on i", gui_text_char_at(&text, &unwrapped, &line, 49), 24);
    host_expect_u32("dbl_space lands on the space", gui_text_char_at(&text, &unwrapped, &line, 73),
                    27);
    host_expect_u32("a cell's last pixel is still on it",
                    gui_text_char_at(&text, &unwrapped, &line, 55), 24);
    host_expect_u32("line 2's width", (uint32_t) gui_text_line_width(&text, &unwrapped, &line),
                    472);
    gui_text_line_at(&text, &unwrapped, 0, &line);
    host_expect_u32("click_past_eol", gui_text_index_at(&text, &unwrapped, &line, 161), 10);
    host_expect_u32("past the end there is no character",
                    gui_text_char_at(&text, &unwrapped, &line, 161), 10);
    gui_text_line_at(&text, &unwrapped, 9, &line);
    host_expect_u32("click_below is on the last line",
                    gui_text_index_at(&text, &unwrapped, &line, 9), 82);
    host_expect_u32("h's range reaches the widest line",
                    (uint32_t) gui_text_widest(&text, &unwrapped), 472);
    host_expect_u32("wrapped, it is under the width", (uint32_t) gui_text_widest(&text, &wrapped),
                    264);
}

static void test_words(void)
{
    uint32_t from = 0;
    uint32_t to = 0;

    set(T1);
    host_expect_u32("Ctrl+Right 18", gui_text_word_right(&text, &unwrapped, 18), 22);
    host_expect_u32("Ctrl+Right 22", gui_text_word_right(&text, &unwrapped, 22), 28);
    host_expect_u32("Ctrl+Right 28", gui_text_word_right(&text, &unwrapped, 28), 33);
    host_expect_u32("Ctrl+Right stops at the line's end",
                    gui_text_word_right(&text, &unwrapped, 74), 77);
    host_expect_u32("then the next line", gui_text_word_right(&text, &unwrapped, 77), 79);
    host_expect_u32("Ctrl+Left from a line's start", gui_text_word_left(&text, &unwrapped, 79), 77);
    host_expect_u32("Ctrl+Left 33", gui_text_word_left(&text, &unwrapped, 33), 28);

    gui_text_word_at(&text, &unwrapped, 24, &from, &to);
    host_expect("dbl_third", from == 22 && to == 28);
    gui_text_word_at(&text, &unwrapped, 27, &from, &to);
    host_expect("dbl_space", from == 22 && to == 28);
    gui_text_word_at(&text, &unwrapped, 12, &from, &to);
    host_expect("dbl_tab is the CR LF before", from == 10 && to == 12);
}

static void test_wraps(void)
{
    static const uint32_t t1_starts[] = {0, 12, 18, 51, 79, 81};
    static const uint32_t t1_lengths[] = {10, 4, 33, 26, 0, 3};
    static const uint32_t long_starts[] = {0, 33};
    static const uint32_t long_lengths[] = {33, 27};
    static const uint32_t short_starts[] = {0, 32, 64, 96};
    static const uint32_t short_lengths[] = {32, 32, 32, 24};
    static const uint32_t narrow_starts[] = {0, 16, 32, 48, 64, 80, 96, 112};
    static const uint32_t narrow_lengths[] = {16, 16, 16, 16, 16, 16, 16, 8};
    char value[160];
    char out[200];

    set(T1);
    expect_lines("wrap", &wrapped, t1_starts, t1_lengths, 6);
    host_expect_u32("fmtlen wrap_fmt", gui_text_formatted_length(&text, &wrapped), 87);
    formatted(&wrapped, out);
    host_expect("the soft break at 51",
                strncmp(out + 18, "The third line is long enough to \r\r\nscroll sideways", 51) ==
                    0);

    for (uint32_t index = 0; index < 60; index++) {
        value[index] = (char) ('a' + index % 26);
    }
    value[60] = '\0';
    set(value);
    expect_lines("wrap_long_word", &wrapped, long_starts, long_lengths, 2);

    for (uint32_t word = 0; word < 30; word++) {
        memset(value + word * 4, 'a' + (int) (word % 26), 3);
        value[word * 4 + 3] = ' ';
    }
    value[120] = '\0';
    set(value);
    expect_lines("wrap_short_words", &wrapped, short_starts, short_lengths, 4);
    host_expect_u32("fmtlen wrap_short_fmt", gui_text_formatted_length(&text, &wrapped), 129);
    formatted(&wrapped, out);
    host_expect("soft breaks at 32, 67 and 102", strncmp(out + 32, "\r\r\n", 3) == 0 &&
                                                     strncmp(out + 67, "\r\r\n", 3) == 0 &&
                                                     strncmp(out + 102, "\r\r\n", 3) == 0);
    expect_lines("wrap_narrow", &narrow, narrow_starts, narrow_lengths, 8);
}

static void test_undo(void)
{
    uint32_t from = 0;
    uint32_t to = 0;

    set(T1);
    host_expect("REPLACESEL(TRUE)",
                gui_text_replace(&text, 6, 10, "row", 3, GuiTextUndoRecord) == GuiTextChanged);
    host_expect("First row", text.length == 83 && strncmp(bytes, "First row\r\n", 11) == 0);
    host_expect("undo2 puts the line back", gui_text_undo(&text, &from, &to));
    host_expect("undo2's selection", from == 6 && to == 10 && text.length == 84 &&
                                         strncmp(bytes, "First line\r\n", 12) == 0);
    host_expect("undo3 redoes", gui_text_undo(&text, &from, &to));
    host_expect("undo3's selection", from == 6 && to == 9 && strncmp(bytes, "First row", 9) == 0);
    host_expect("still one to undo", text.can_undo);

    set(T1);
    gui_text_replace(&text, 6, 10, "row", 3, GuiTextUndoNone);
    host_expect("REPLACESEL(FALSE) leaves nothing to undo", !text.can_undo);
    host_expect("so EM_UNDO answers 0", !gui_text_undo(&text, &from, &to));

    set(T1);
    gui_text_replace(&text, 84, 84, "x", 1, GuiTextUndoTyping);
    gui_text_replace(&text, 85, 85, "y", 1, GuiTextUndoTyping);
    host_expect("typing joins",
                gui_text_undo(&text, &from, &to) && text.length == 84 && from == 84 && to == 84);
    host_expect("and comes back selected", gui_text_undo(&text, &from, &to) && from == 84 &&
                                               to == 86 && strncmp(bytes + 84, "xy", 2) == 0);
}

static void test_limit(void)
{
    set(T1);
    text.limit = 86;
    host_expect("a and b fit",
                gui_text_replace(&text, 84, 84, "a", 1, GuiTextUndoTyping) == GuiTextChanged &&
                    gui_text_replace(&text, 85, 85, "b", 1, GuiTextUndoTyping) == GuiTextChanged);
    host_expect("c is EN_MAXTEXT alone",
                gui_text_replace(&text, 86, 86, "c", 1, GuiTextUndoTyping) == GuiTextNoRoom &&
                    text.length == 86);

    set(T1);
    text.limit = 86;
    host_expect("what fits goes in",
                gui_text_replace(&text, 84, 84, "abc", 3, GuiTextUndoRecord) == GuiTextLimited &&
                    text.length == 86 && bytes[85] == 'b');

    set(T1);
    text.limit = 5;
    host_expect("limit_replace: nothing fits",
                gui_text_replace(&text, 0, 0, "row", 3, GuiTextUndoRecord) == GuiTextNoRoom &&
                    text.length == 84);
}

/*
 * In the System font each character is as wide as it draws, tabs stop every
 * eight average widths, and a click passes a character once it is more than
 * half the character's width in, or half an average width into a tab.
 */
static void test_proportional(void)
{
    GfxFace system = face_named("System", 16);
    GuiTextLayout layout = {&system, 0, GuiTextAlignLeft};
    GuiTextLine line;
    int32_t w = gfx_face_advance(&system, 'W');
    int32_t i = gfx_face_advance(&system, 'i');
    int32_t l = gfx_face_advance(&system, 'l');
    int32_t stop = 8 * gfx_face_average(&system);

    host_expect("proportional: W is wider than i", w > i);
    set("Wil\tx");
    gui_text_first_line(&text, &layout, &line);
    host_expect_u32("proportional: after W", (uint32_t) gui_text_x_of(&text, &layout, &line, 1),
                    (uint32_t) w);
    host_expect_u32("proportional: after Wil", (uint32_t) gui_text_x_of(&text, &layout, &line, 3),
                    (uint32_t) (w + i + l));
    host_expect_u32("proportional: the tab stops at eight averages",
                    (uint32_t) gui_text_x_of(&text, &layout, &line, 4), (uint32_t) stop);
    host_expect_u32("proportional: the line's width",
                    (uint32_t) gui_text_line_width(&text, &layout, &line),
                    (uint32_t) (stop + gfx_face_advance(&system, 'x')));
    host_expect_u32("proportional: half W in is before it",
                    gui_text_index_at(&text, &layout, &line, w / 2), 0);
    host_expect_u32("proportional: past half W is after it",
                    gui_text_index_at(&text, &layout, &line, w / 2 + 1), 1);
    host_expect_u32(
        "proportional: half an average into the tab is before it",
        gui_text_index_at(&text, &layout, &line, w + i + l + gfx_face_average(&system) / 2), 3);
    host_expect_u32(
        "proportional: past it is after the tab",
        gui_text_index_at(&text, &layout, &line, w + i + l + gfx_face_average(&system) / 2 + 1), 4);
}

/* Where a layout puts line @p number's first character. */
static uint32_t left_of(const GuiTextLayout *layout, uint32_t number)
{
    GuiTextLine line;

    gui_text_line_at(&text, layout, number, &line);

    return (uint32_t) gui_text_x_of(&text, layout, &line, line.start);
}

/*
 * What a line leaves free of the width is halved, or all of it but a pixel
 * comes before it; a line that leaves none, or a pixel, is at the left. A
 * click counts from there, and so does a character's place.
 */
static void test_aligned(void)
{
    GuiTextLayout center = {&fixed, 101, GuiTextAlignCenter};
    GuiTextLayout right = {&fixed, 101, GuiTextAlignRight};
    GuiTextLine line;

    set("12\r\n\r\nabcdefghijkl");
    host_expect_u32("aligned: two characters in the middle", left_of(&center, 0), 42);
    host_expect_u32("aligned: an empty line in the middle", left_of(&center, 1), 50);
    host_expect_u32("aligned: a long line in the middle", left_of(&center, 2), 2);
    host_expect_u32("aligned: two characters on the right", left_of(&right, 0), 84);
    host_expect_u32("aligned: an empty line on the right", left_of(&right, 1), 100);
    host_expect_u32("aligned: a long line on the right", left_of(&right, 2), 4);
    host_expect_u32("aligned: the widest is no wider for it",
                    (uint32_t) gui_text_widest(&text, &right), 96);

    gui_text_first_line(&text, &right, &line);
    host_expect_u32("aligned: the line's end", (uint32_t) gui_text_x_of(&text, &right, &line, 2),
                    100);
    host_expect_u32("aligned: a click before the line", gui_text_index_at(&text, &right, &line, 3),
                    0);
    host_expect_u32("aligned: a click half into it", gui_text_index_at(&text, &right, &line, 88),
                    0);
    host_expect_u32("aligned: a click past half", gui_text_index_at(&text, &right, &line, 89), 1);
    host_expect_u32("aligned: a click past the line", gui_text_index_at(&text, &right, &line, 100),
                    2);
    host_expect_u32("aligned: the character before the line",
                    gui_text_char_at(&text, &right, &line, 3), 0);
    host_expect_u32("aligned: the first character's last pixel",
                    gui_text_char_at(&text, &right, &line, 91), 0);
    host_expect_u32("aligned: the second's first", gui_text_char_at(&text, &right, &line, 92), 1);

    center.width = right.width = 97;
    host_expect_u32("aligned: a pixel left free in the middle", left_of(&center, 2), 0);
    host_expect_u32("aligned: a pixel left free on the right", left_of(&right, 2), 0);
    center.width = right.width = 96;
    host_expect_u32("aligned: none in the middle", left_of(&center, 2), 0);
    host_expect_u32("aligned: none on the right", left_of(&right, 2), 0);

    /* "aaaa " is five characters wide, then "bbbb" four. */
    set("aaaa bbbb");
    center.width = right.width = 64;
    host_expect_u32("aligned: a wrap's space counts in the middle", left_of(&center, 0), 12);
    host_expect_u32("aligned: a wrap's space counts on the right", left_of(&right, 0), 23);
    host_expect_u32("aligned: the line after it", left_of(&right, 1), 31);
    /* Eight characters and the space that rides past the edge. */
    set("aaaabbbb c");
    host_expect_u32("aligned: wider than the width", left_of(&right, 0), 0);
}

/* A one-line box's walk: the caret put at one place after another, the text whole all along. */
typedef struct
{
    uint32_t caret;
    uint32_t first;
} Step;

static void walk(const char *what, const GfxFace *face, const char *line, const Step *steps,
                 uint32_t count, int32_t width)
{
    uint32_t first = 0;

    for (uint32_t step = 0; step < count; step++) {
        first =
            gui_line_scrolled(face, line, (uint32_t) strlen(line), first, steps[step].caret, width);
        host_expect_u32(what, first, steps[step].first);
    }
}

/* Q97EDIT's box, 114 pixels in the dialog font, and its forty letters: what Windows 95 answered. */
static void test_one_line(void)
{
    static const char typed[] = "abcdefghijklmnopqrstuvwxyz0123456789abcd";
    static const uint32_t firsts[] = {0,  1,  2,  3,  4,  5,  6,  7,  8, 11,
                                      12, 13, 14, 15, 16, 17, 19, 20, 21};
    static const Step moves[] = {{0, 0},   {22, 0},  {23, 7},  {25, 7},  {40, 21},
                                 {22, 21}, {21, 16}, {17, 16}, {16, 11}, {12, 11},
                                 {40, 21}, {5, 1},   {40, 21}, {12, 5},  {0, 0}};
    /* Wide letters far from narrow ones: three quarters of fifty do not fit there. */
    static const char mixed[] = "llllllllllllllllllllllllllllllllllllllllllllllllllllllllllll"
                                "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";
    GfxFace dialog = face_named("MS Sans Serif", 13);
    int32_t wide = gfx_face_advance(&dialog, 'W');
    uint32_t first = 0;

    for (uint32_t length = 22; length <= 40; length++) {
        first = gui_line_scrolled(&dialog, typed, length, first, length, 114);
        host_expect_u32("one line: typed at the end", first, firsts[length - 22]);
    }
    /* Backspace leaves the text where it is. */
    host_expect_u32("one line: shorter again", gui_line_scrolled(&dialog, typed, 30, 21, 30, 114),
                    21);
    walk("one line: the caret moved", &dialog, typed, moves, sizeof(moves) / sizeof(moves[0]), 114);

    first = gui_line_scrolled(&dialog, mixed, 120, 0, 100, 114);
    host_expect_u32("one line: far off, the caret is in view", 100 - first,
                    (uint32_t) (114 / wide));
    host_expect_u32("one line: a line narrower than a letter shows the caret",
                    gui_line_scrolled(&dialog, typed, 40, 0, 40, 3), 40);

    /* One pixel into the first letter shown, as EM_CHARFROMPOS was asked. */
    host_expect_u32("one line: a wide letter's left edge", gui_line_index_at(&dialog, "ef", 2, 1),
                    0);
    host_expect_u32("one line: a narrow letter's", gui_line_index_at(&dialog, "fg", 2, 1), 1);
    host_expect_u32("one line: two narrower ones'", gui_line_index_at(&dialog, "ijk", 3, 1), 2);
    host_expect_u32("one line: near a letter's end", gui_line_index_at(&dialog, "ab", 2, 3), 1);
    host_expect_u32("one line: just before that", gui_line_index_at(&dialog, "ab", 2, 2), 0);
    host_expect_u32("one line: past the end", gui_line_index_at(&dialog, "ab", 2, 80), 2);
    host_expect_u32("one line: of nothing", gui_line_index_at(&dialog, "", 0, 5), 0);
}

void test_gui_text(void)
{
    fixed = face_named("Fixedsys", 15);
    host_expect_u32("Fixedsys is 8 wide", (uint32_t) gfx_face_advance(&fixed, 'm'), 8);
    test_t1_lines();
    test_columns();
    test_words();
    test_wraps();
    test_undo();
    test_limit();
    test_proportional();
    test_aligned();
    test_one_line();
}
