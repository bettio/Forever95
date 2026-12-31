/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "gui_draw_text.h"

/* The system font as this kernel draws it: every character 6 wide, lines 16 apart. */
static int32_t fixed_width(const char *text, uint32_t length, void *context)
{
    (void) text;
    (void) context;
    return (int32_t) length * 6;
}

/* A font whose characters differ, so that a rule written for one width shows. */
static int32_t varied_width(const char *text, uint32_t length, void *context)
{
    int32_t width = 0;

    (void) context;
    for (uint32_t index = 0; index < length; index++) {
        width += text[index] == ' ' ? 3 : (text[index] == '.' ? 2 : 5 + (text[index] & 3));
    }

    return width;
}

/* MS Sans Serif 8 as Q102WTXT measured it: "aaa bbb" 39 wide, a space 3, lines 13 apart. */
static int32_t sans_width(const char *text, uint32_t length, void *context)
{
    int32_t width = 0;

    (void) context;
    for (uint32_t index = 0; index < length; index++) {
        width += text[index] == ' ' ? 3 : 6;
    }

    return width;
}

static const GuiTextMetrics fixed = {fixed_width, NULL, 16, 0, 6, 0};
static const GuiTextMetrics sans = {sans_width, NULL, 13, 0, 6, 0};
static const GuiTextMetrics varied = {varied_width, NULL, 16, 2, 7, 0};
static GuiDrawText laid;

static void lay(const GuiTextMetrics *metrics, const char *text, uint32_t format, int32_t width,
                int32_t height)
{
    RECT rect = {20, 30, 20 + width, 30 + height};

    gui_draw_text_layout(text, (uint32_t) strlen(text), format, rect, metrics, &laid);
}

static int32_t width_of(const GuiTextMetrics *metrics, const char *text)
{
    return metrics->width(text, (uint32_t) strlen(text), NULL);
}

static void test_lines(void)
{
    lay(&fixed, "Hello", 0, 200, 100);
    host_expect("one line", laid.line_count == 1 && laid.answer == 16);
    host_expect("calc rect", laid.calc.left == 20 && laid.calc.top == 30 && laid.calc.right == 50 &&
                                 laid.calc.bottom == 46);
    lay(&fixed, "", 0, 200, 100);
    host_expect("nothing to lay out answers 1 and empties the rectangle",
                laid.line_count == 0 && laid.answer == 1 && laid.calc.left == 20 &&
                    laid.calc.top == 30 && laid.calc.right == 20 && laid.calc.bottom == 30);
    lay(&fixed, "ab\nab", 0, 200, 100);
    host_expect("LF breaks", laid.line_count == 2 && laid.answer == 32);
    lay(&fixed, "ab\rab", 0, 200, 100);
    host_expect("CR breaks", laid.line_count == 2);
    lay(&fixed, "ab\r\nab", 0, 200, 100);
    host_expect("CR LF is one break", laid.line_count == 2 && laid.lines[1].y == 16);
    lay(&fixed, "ab\n\rab", 0, 200, 100);
    host_expect("so is LF CR", laid.line_count == 2 && laid.lines[1].y == 16);
    lay(&fixed, "ab\n\r\n\rab", 0, 200, 100);
    host_expect("two of them are two", laid.line_count == 3 && laid.answer == 48);
    lay(&fixed, "ab\r\r\nab", 0, 200, 100);
    host_expect("CR and CR LF are two", laid.line_count == 3 && laid.answer == 48);
    lay(&fixed, "ab\n\nab", 0, 200, 100);
    host_expect("an empty line between", laid.line_count == 3 && laid.answer == 48);
    lay(&fixed, "ab\n", 0, 200, 100);
    host_expect("a break at the end starts an empty line",
                laid.line_count == 2 && laid.answer == 32 && laid.calc.bottom == 62);
    lay(&fixed, "ab\r\n", 0, 200, 100);
    host_expect("so does CR LF", laid.line_count == 2 && laid.answer == 32);
    lay(&fixed, "ab\n\r", 0, 200, 100);
    host_expect("and LF CR", laid.line_count == 2 && laid.answer == 32);
    lay(&fixed, "ab\n", GUI_DT_SINGLELINE, 200, 100);
    host_expect("but not on one line", laid.line_count == 1 && laid.answer == 16);
    lay(&fixed, "ab\r\nab", GUI_DT_SINGLELINE, 200, 100);
    host_expect("one line keeps its line ends as characters",
                laid.line_count == 1 && laid.lines[0].width == 36);
    lay(&varied, "ab\nab", GUI_DT_EXTERNALLEADING, 200, 100);
    host_expect("external leading", laid.answer == 36 && laid.lines[1].y == 18);
}

static void test_wrap(void)
{
    int32_t two = width_of(&varied, "aaa bbb");

    lay(&varied, "aaa bbb ccc", GUI_DT_WORDBREAK, two + 1, 100);
    host_expect("broken after the words that fit", laid.line_count == 2 &&
                                                       laid.lines[0].width == two &&
                                                       laid.calc.right - laid.calc.left == two);
    lay(&varied, "aaa bbb ccc", GUI_DT_WORDBREAK, two, 100);
    host_expect("an exact fit stays", laid.line_count == 2 && laid.lines[0].width == two);
    lay(&varied, "aaaaaaaa bb", GUI_DT_WORDBREAK, width_of(&varied, "aaaa"), 100);
    host_expect("a word longer than the line goes whole",
                laid.line_count == 2 && laid.lines[0].width == width_of(&varied, "aaaaaaaa"));
    lay(&varied, "aaa   bbb", GUI_DT_WORDBREAK, width_of(&varied, "aaa") + 1, 100);
    host_expect("a break takes one space, the others start the next line",
                laid.line_count == 3 && laid.lines[0].width == width_of(&varied, "aaa") &&
                    laid.lines[1].width == width_of(&varied, "  ") &&
                    laid.lines[2].width == width_of(&varied, "bbb") && laid.answer == 48);
    lay(&varied, "aaa bbb ccc\nddd", GUI_DT_WORDBREAK, two + 1, 100);
    host_expect("a line broken at a space is marked, one a line end ends is not",
                laid.line_count == 3 && laid.lines[0].broken && !laid.lines[1].broken &&
                    !laid.lines[2].broken);
    lay(&varied, "aaaaaaaa bb", GUI_DT_WORDBREAK, width_of(&varied, "aaaa"), 100);
    host_expect("so is a long word's line, broken at the space after it",
                laid.line_count == 2 && laid.lines[0].broken && !laid.lines[1].broken);
    lay(&varied, "aaa bbb ", GUI_DT_WORDBREAK, 200, 100);
    host_expect("spaces after the last word stay on its line", laid.line_count == 1);
    lay(&varied, "aaa bbb ccc", GUI_DT_WORDBREAK | GUI_DT_SINGLELINE, 10, 100);
    host_expect("one line is never broken", laid.line_count == 1);
}

/*
 * DT_EDITCONTROL's lines, 6 wide a character and 16 high (PROVISIONAL, but for
 * a message box's, run 11).
 */
static void test_edit_control(void)
{
    const uint32_t lines = GUI_DT_WORDBREAK | GUI_DT_EDITCONTROL;

    lay(&fixed, "abcdefgh ij", lines, 30, 100);
    host_expect("a word wider than the line is broken after the characters that fit",
                laid.line_count == 3 && laid.lines[0].width == 30 && laid.lines[1].width == 18 &&
                    laid.lines[2].width == 12 && !laid.lines[0].broken && laid.lines[1].broken);
    lay(&fixed, "ab cdefgh", lines, 30, 100);
    host_expect("but starts its own line", laid.line_count == 3 && laid.lines[0].width == 12 &&
                                               laid.lines[1].width == 30 &&
                                               laid.lines[2].width == 6);
    lay(&fixed, "abc", lines, 4, 100);
    host_expect("one character goes on a line at least",
                laid.line_count == 3 && laid.lines[0].width == 6 && laid.lines[2].width == 6);
    lay(&fixed, "ab\n", lines, 200, 100);
    host_expect("a break at the end starts no line", laid.line_count == 1 && laid.answer == 16);

    lay(&fixed, "a\nb\nc", lines, 200, 47);
    host_expect("a line that would show in part is left out",
                laid.line_count == 2 && laid.answer == 32 && laid.length_drawn == 4);
    lay(&fixed, "a\nb\nc", lines, 200, 48);
    host_expect("one that just fits is not", laid.line_count == 3 && laid.length_drawn == 5);
    lay(&fixed, "a\nb\nc", lines, 200, 10);
    host_expect("the first line always shows", laid.line_count == 1 && laid.length_drawn == 2);
}

/*
 * No line begins below the rectangle, unless the text is measured or not cut
 * (PROVISIONAL).
 */
static void test_bottom(void)
{
    lay(&fixed, "a\nb\nc", 0, 200, 17);
    host_expect("the last line drawn is the first that reaches below",
                laid.line_count == 2 && laid.answer == 32 && laid.length_drawn == 4);
    lay(&fixed, "a\nb\nc", 0, 200, 16);
    host_expect("one that ends at the bottom is not that",
                laid.line_count == 2 && laid.answer == 32);
    lay(&fixed, "a\nb\nc", GUI_DT_NOCLIP, 200, 17);
    host_expect("a text that is not cut goes on", laid.line_count == 3 && laid.answer == 48);
    lay(&fixed, "a\nb\nc", GUI_DT_CALCRECT, 200, 0);
    host_expect("and so does one measured", laid.line_count == 3 && laid.answer == 48);
    lay(&fixed, "a\nb\n", 0, 200, 10);
    host_expect("a break at the very end counts all the same",
                laid.answer == 32 && laid.length_drawn == 2);
    lay(&fixed, "&ab c&&d ef", GUI_DT_WORDBREAK, 18, 20);
    host_expect("what was drawn is counted with its prefixes",
                laid.line_count == 2 && laid.length_drawn == 9);
}

/*
 * DT_CALCRECT counts the space a break takes when the line still fits with
 * it, Q102WTXT's lines on Windows 95: "aaa bbb ccc ddd" at widths 38 to 45,
 * "aaa    bbb" on one line, and a break with more spaces after it.
 */
static void test_break_blank(void)
{
    static const struct
    {
        int32_t width;
        int32_t right;
        uint32_t answer;
    } cases[] = {{38, 21, 52}, {39, 39, 26}, {40, 39, 26},
                 {42, 42, 26}, {43, 42, 26}, {45, 42, 26}};

    for (uint32_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        lay(&sans, "aaa bbb ccc ddd", GUI_DT_WORDBREAK | GUI_DT_CALCRECT, cases[index].width, 0);
        host_expect_u32("Q102WTXT break: the widest line, its space counted where it fits",
                        (uint32_t) (laid.calc.right - laid.calc.left),
                        (uint32_t) cases[index].right);
        host_expect_u32("Q102WTXT break: the lines' height", laid.answer, cases[index].answer);
    }
    lay(&sans, "aaa    bbb", GUI_DT_WORDBREAK | GUI_DT_CALCRECT, 1000, 0);
    host_expect("spaces inside one line are its own",
                laid.calc.right - laid.calc.left == 48 && laid.answer == 13);
    lay(&sans, "aaa bbb    ccc", GUI_DT_WORDBREAK | GUI_DT_CALCRECT, 41, 0);
    host_expect("a break's space past the width is not counted",
                laid.calc.right - laid.calc.left == 39 && laid.answer == 26);
    lay(&sans, "aaa bbb ccc ddd", GUI_DT_WORDBREAK | GUI_DT_RIGHT, 42, 100);
    host_expect("a counted space does not move where the line goes",
                laid.line_count == 2 && laid.lines[0].calc_width == 42 &&
                    laid.lines[0].width == 39 && laid.lines[0].x == 3);
}

static void test_tabs_and_prefixes(void)
{
    lay(&varied, "a\tb", GUI_DT_EXPANDTABS, 200, 100);
    host_expect("a tab stops at eight average widths",
                laid.line_count == 1 && laid.run_count == 2 && laid.runs[1].x == 56 &&
                    laid.lines[0].width == 56 + width_of(&varied, "b"));
    lay(&varied, "a\tb", GUI_DT_EXPANDTABS | GUI_DT_TABSTOP | 0x0400U, 200, 100);
    host_expect("DT_TABSTOP's count", laid.runs[1].x == 28);
    host_expect("its count is no DT_CALCRECT",
                (gui_draw_text_flags(GUI_DT_TABSTOP | 0x0400U) & GUI_DT_CALCRECT) == 0);
    lay(&fixed, "&File", 0, 200, 100);
    host_expect("a prefix is not shown", laid.lines[0].width == 24 &&
                                             laid.lines[0].underline_width == 6 &&
                                             laid.lines[0].underline_x == 0);
    lay(&fixed, "a&&b", 0, 200, 100);
    host_expect("&& shows one", laid.lines[0].width == 18 && laid.lines[0].underline_width == 0);
    lay(&fixed, "x&", 0, 200, 100);
    host_expect("a last & shows nothing", laid.lines[0].width == 6);
    lay(&fixed, "&File", GUI_DT_NOPREFIX, 200, 100);
    host_expect("DT_NOPREFIX shows it",
                laid.lines[0].width == 30 && laid.lines[0].underline_width == 0);
}

static void test_alignment(void)
{
    lay(&fixed, "ab", GUI_DT_RIGHT, 200, 100);
    host_expect("right", laid.lines[0].x == 188);
    lay(&fixed, "ab", GUI_DT_CENTER, 201, 100);
    host_expect("centred", laid.lines[0].x == 94);
    lay(&fixed, "ab", GUI_DT_SINGLELINE | GUI_DT_VCENTER, 200, 40);
    host_expect("centred down, answered to the text's bottom",
                laid.lines[0].y == 12 && laid.answer == 28);
    host_expect("the calculated rectangle reaches the answer",
                laid.calc.top == 30 && laid.calc.bottom == 58);
    lay(&sans, "ab", GUI_DT_SINGLELINE | GUI_DT_VCENTER, 200, 28);
    host_expect("the odd pixel is below it", laid.lines[0].y == 7 && laid.answer == 20);
    gui_draw_text_layout("ab", 2, GUI_DT_SINGLELINE | GUI_DT_VCENTER, (RECT) {10, -50, 210, -22},
                         &sans, &laid);
    host_expect("in a rectangle above row 0 too", laid.lines[0].y == 7 && laid.answer == 20);
    lay(&sans, "ab", GUI_DT_SINGLELINE | GUI_DT_VCENTER, 200, 10);
    host_expect("and a line higher than its rectangle starts above it, the odd pixel with it",
                laid.lines[0].y == -2 && laid.answer == 11);
    lay(&fixed, "ab", GUI_DT_SINGLELINE | GUI_DT_BOTTOM, 200, 40);
    host_expect("at the bottom",
                laid.lines[0].y == 24 && laid.answer == 40 && laid.calc.bottom == 70);
    lay(&fixed, "ab", GUI_DT_VCENTER, 200, 40);
    host_expect("DT_VCENTER needs one line", laid.lines[0].y == 0 && laid.answer == 16);
}

/* What DT_MODIFYSTRING would write back is @p expected. */
static bool cut_to(const char *expected)
{
    uint32_t length = (uint32_t) strlen(expected);

    return laid.ellipsis && laid.modified_length == length &&
           memcmp(laid.modified, expected, length) == 0;
}

/*
 * PROVISIONAL: no trace has a rectangle this narrow but a caption's
 * (Q113RGNF).
 */
static void test_narrow_ellipses(void)
{
    const uint32_t line = GUI_DT_SINGLELINE;

    lay(&varied, "abcdefgh", GUI_DT_END_ELLIPSIS | line, width_of(&varied, "..."), 100);
    host_expect("end keeps the first letter", cut_to("a..."));
    lay(&varied, "abcdefgh", GUI_DT_END_ELLIPSIS | line, 1, 100);
    host_expect("end keeps it however narrow", cut_to("a..."));
    lay(&varied, "", GUI_DT_END_ELLIPSIS | line, -4, 100);
    host_expect("end has nothing to keep", !laid.ellipsis || laid.modified_length == 0);
    lay(&varied, "aaa bbbbbb", GUI_DT_WORD_ELLIPSIS | line, width_of(&varied, "aaa bb...") + 1,
        100);
    host_expect("word cuts as end does", cut_to("aaa bb..."));
    lay(&varied, "c:\\dir\\file.txt", GUI_DT_PATH_ELLIPSIS | line, width_of(&varied, "file"), 100);
    host_expect("path keeps the last part however narrow", cut_to("...\\file.txt"));
    lay(&varied, "c:\\dir\\sub\\", GUI_DT_PATH_ELLIPSIS | line, width_of(&varied, "c...\\sub\\"),
        100);
    host_expect("path's last separator ends no part", cut_to("c...\\sub\\"));
    lay(&varied, "disk:file.txt", GUI_DT_PATH_ELLIPSIS | line, width_of(&varied, "d...:file.txt"),
        100);
    host_expect("path parts at a colon", cut_to("d...:file.txt"));
    lay(&varied, "long/name.txt", GUI_DT_PATH_ELLIPSIS | line, width_of(&varied, "long"), 100);
    host_expect("path with one part keeps it all", cut_to("...long/name.txt"));
    lay(&varied, "c:\\dir\\file.txt", GUI_DT_PATH_ELLIPSIS | GUI_DT_END_ELLIPSIS | line,
        width_of(&varied, "...\\fi..."), 100);
    host_expect("path and end cut twice", cut_to("...\\fi..."));
    lay(&varied, "&", GUI_DT_PATH_ELLIPSIS | line, -1, 100);
    host_expect("path has its dots even for nothing", cut_to("..."));
}

static void test_ellipses(void)
{
    lay(&varied, "abcdefgh", GUI_DT_END_ELLIPSIS | GUI_DT_SINGLELINE,
        width_of(&varied, "abc...") + 1, 100);
    host_expect("end", laid.ellipsis && laid.modified_length == 6 &&
                           memcmp(laid.modified, "abc...", 6) == 0);
    lay(&varied, "abc", GUI_DT_END_ELLIPSIS | GUI_DT_SINGLELINE, 200, 100);
    host_expect("nothing to cut", !laid.ellipsis);
    lay(&varied, "c:\\dir\\sub\\file.txt", GUI_DT_PATH_ELLIPSIS | GUI_DT_SINGLELINE,
        width_of(&varied, "c:\\...\\file.txt") + 1, 100);
    host_expect("path", laid.ellipsis && laid.modified_length == 15 &&
                            memcmp(laid.modified, "c:\\...\\file.txt", 15) == 0);
    lay(&varied, "aaa bbb ccc", GUI_DT_WORD_ELLIPSIS | GUI_DT_SINGLELINE,
        width_of(&varied, "aaa bbb...") + 1, 100);
    host_expect("word", laid.ellipsis && laid.modified_length == 10 &&
                            memcmp(laid.modified, "aaa bbb...", 10) == 0);
    lay(&varied, "aaa bbbbbb", GUI_DT_END_ELLIPSIS | GUI_DT_SINGLELINE,
        width_of(&varied, "aaa bb...") + 1, 100);
    host_expect("end cuts a word", laid.ellipsis && laid.modified_length == 9 &&
                                       memcmp(laid.modified, "aaa bb...", 9) == 0);
}

static void lay_ex(const GuiTextMetrics *metrics, const char *text, uint32_t format, int32_t width,
                   uint32_t tab_length, int32_t left, int32_t right)
{
    RECT rect = {20, 30, 20 + width, 30 + 100};
    GuiDrawTextParams params = {tab_length, left, right};

    gui_draw_text_layout_ex(text, (uint32_t) strlen(text), format, rect, metrics, &params, &laid);
}

/*
 * DrawTextExA's DRAWTEXTPARAMS. Q43USER's own call cannot tell its
 * iTabLength of 4 from the 4 in its format's second byte (0x4D0), so the
 * tab length is held here with the two apart.
 */
static void test_params(void)
{
    uint32_t format = GUI_DT_EXPANDTABS | GUI_DT_TABSTOP | GUI_DT_CALCRECT | 0x0200U;

    lay_ex(&varied, "a\tb", format, 200, 3, 0, 0);
    host_expect("the tabs come from the parameters, not the format's second byte",
                laid.runs[1].x == 21);
    host_expect("which stays the format's flags: DT_CALCRECT is honoured",
                laid.calc.right == 20 + 21 + width_of(&varied, "b"));
    host_expect("and so is DT_EXTERNALLEADING", laid.answer == 18);
    lay_ex(&varied, "a\tb", GUI_DT_EXPANDTABS | GUI_DT_TABSTOP, 200, 0, 0, 0);
    host_expect("a tab length of 0 stops every eight", laid.runs[1].x == 56);
    lay_ex(&varied, "a\tb", GUI_DT_EXPANDTABS, 200, 3, 0, 0);
    host_expect("without DT_TABSTOP the length is not used", laid.runs[1].x == 56);

    lay_ex(&fixed, "ab", 0, 200, 0, 3, 5);
    host_expect("the left margin moves a line in", laid.lines[0].x == 3);
    host_expect("the calculated rectangle takes both margins",
                laid.calc.left == 20 && laid.calc.right == 20 + 3 + 12 + 5);
    lay_ex(&fixed, "ab", GUI_DT_RIGHT, 200, 0, 3, 5);
    host_expect("the right margin moves a right-aligned line in", laid.lines[0].x == 200 - 5 - 12);
    lay_ex(&fixed, "ab", GUI_DT_CENTER, 200, 0, 4, 8);
    host_expect("a centred line is centred between the margins", laid.lines[0].x == 92);
    lay_ex(&fixed, "aaa bbb ccc", GUI_DT_WORDBREAK, 6 * 7 + 8, 0, 4, 4);
    host_expect("words break to the room the margins leave",
                laid.line_count == 2 && laid.lines[0].width == 42 && laid.lines[1].width == 18);
    host_expect("and every character is counted laid out", laid.length_drawn == 11);
    lay(&fixed, "ab", 0, 200, 100);
    host_expect("DrawTextA has no margins", laid.lines[0].x == 0 && laid.calc.right == 32);
}

/* "Hi" is as wide as @p context says. */
static int32_t told_width(const char *text, uint32_t length, void *context)
{
    (void) text;

    return length == 0 ? 0 : *(const int32_t *) context;
}

/*
 * A line and what it measures in a DC that maps its units (Q119MTX dt): lines
 * go up in numbers where the y axis is turned round, and widths where the x
 * axis is.
 */
static void test_mapped(void)
{
    static const struct
    {
        const char *what;
        RECT rect;
        int32_t width;
        int32_t height;
        int32_t centred;
        int32_t answer;
        RECT calc;
    } mapped[] = {
        {"as MM_TEXT", {3, 2, 45, 30}, 10, 13, 20, 13, {3, 2, 13, 15}},
        {"a pixel and a half a unit", {2, 1, 30, 20}, 7, 9, 14, 9, {2, 1, 9, 10}},
        {"upside down", {2, 1, 30, 20}, 7, -9, 5, -9, {2, 1, 9, -8}},
        {"a tenth of a pixel", {33, 28, 500, 428}, 111, -185, 107, -185, {33, 28, 144, -157}},
        {"from right to left", {2, 1, 30, 20}, -7, 9, 14, 9, {2, 1, -5, 10}},
    };

    for (uint32_t index = 0; index < sizeof(mapped) / sizeof(mapped[0]); index++) {
        int32_t width = mapped[index].width;
        const GuiTextMetrics metrics = {told_width, &width, mapped[index].height, 0, 6, 0};

        gui_draw_text_layout("Hi", 2, GUI_DT_CENTER | GUI_DT_VCENTER | GUI_DT_SINGLELINE,
                             mapped[index].rect, &metrics, &laid);
        host_expect(mapped[index].what, laid.answer == mapped[index].centred);
        gui_draw_text_layout("Hi", 2, GUI_DT_CALCRECT, mapped[index].rect, &metrics, &laid);
        host_expect(mapped[index].what,
                    laid.answer == mapped[index].answer &&
                        memcmp(&laid.calc, &mapped[index].calc, sizeof(laid.calc)) == 0);
    }
}

static int32_t leftward_width(const char *text, uint32_t length, void *context)
{
    return -sans_width(text, length, context);
}

/* Whether what is laid is @p straight's, on the axes that are turned with its signs changed. */
static bool turned_round(const GuiDrawText *straight, int32_t across, int32_t down)
{
    bool same = laid.line_count == straight->line_count && laid.run_count == straight->run_count &&
                laid.shown_length == straight->shown_length &&
                memcmp(laid.shown, straight->shown, laid.shown_length) == 0 &&
                laid.length_drawn == straight->length_drawn &&
                laid.answer == down * straight->answer &&
                laid.calc.right == across * straight->calc.right &&
                laid.calc.bottom == down * straight->calc.bottom;

    for (uint32_t index = 0; same && index < laid.line_count; index++) {
        same = laid.lines[index].x == across * straight->lines[index].x &&
               laid.lines[index].y == down * straight->lines[index].y;
    }
    for (uint32_t index = 0; same && index < laid.run_count; index++) {
        same = laid.runs[index].start == straight->runs[index].start &&
               laid.runs[index].length == straight->runs[index].length &&
               laid.runs[index].x == across * straight->runs[index].x;
    }

    return same;
}

/*
 * Lines, words and tabs in a DC with an axis turned round, given a rectangle
 * that is so too: as many and as long as in one that is not.
 */
static void test_turned(void)
{
    static const struct
    {
        const char *what;
        uint32_t format;
        uint32_t lines;
    } formats[] = {
        {"four lines, the last cut", 0, 4},
        {"three that are whole", GUI_DT_EDITCONTROL, 3},
        {"words", GUI_DT_WORDBREAK, 4},
        {"words, none cut", GUI_DT_WORDBREAK | GUI_DT_NOCLIP, 7},
        {"tabs", GUI_DT_EXPANDTABS | GUI_DT_NOCLIP, 5},
        {"from the right", GUI_DT_RIGHT, 4},
        {"an ellipsis", GUI_DT_SINGLELINE | GUI_DT_END_ELLIPSIS, 1},
        {"measured", GUI_DT_CALCRECT | GUI_DT_WORDBREAK, 7},
    };
    static const char text[] = "one two three four\n\tfive\nsix seven eight\nnine\nten";
    static GuiDrawText straight;

    /* A face made slanted, too: its overhang goes the way the axis does. */
    for (size_t index = 0; index < 2U * sizeof(formats) / sizeof(formats[0]); index++) {
        size_t format = index / 2U;
        int32_t overhang = (index & 1U) != 0 ? 6 : 0;

        for (int32_t turned = 0; turned < 4; turned++) {
            int32_t across = (turned & 1) != 0 ? -1 : 1;
            int32_t down = (turned & 2) != 0 ? -1 : 1;
            GuiTextMetrics metrics = {across < 0 ? leftward_width : sans_width,
                                      NULL,
                                      13 * down,
                                      0,
                                      6 * across,
                                      overhang * across};
            char what[96];

            gui_draw_text_layout(text, sizeof(text) - 1U, formats[format].format,
                                 (RECT) {0, 0, 60 * across, 41 * down}, &metrics, &laid);
            if (turned == 0) {
                straight = laid;
            }
            if (turned == 0 && overhang == 0) {
                host_expect_u32(formats[format].what, laid.line_count, formats[format].lines);
            }
            snprintf(what, sizeof(what), "  %s, turned %d", formats[format].what, (int) turned);
            host_expect(what, turned_round(&straight, across, down));
        }
    }
    for (int32_t across = -1; across < 2; across += 2) {
        GuiTextMetrics metrics = {across < 0 ? leftward_width : sans_width, NULL, 13, 0, 6, 0};

        gui_draw_text_layout("abc\nab\n", 7, GUI_DT_CALCRECT, (RECT) {0, 0, 0, 0}, &metrics, &laid);
        host_expect("the widest line counts, not the last or an empty one",
                    laid.calc.right == 18 * across);
    }
}

/* MS Sans Serif 8's own widths, a pixel more each where @p context says that it is made bold. */
static int32_t made_width(const char *text, uint32_t length, void *context)
{
    const int32_t *more = context;
    int32_t width = 0;

    for (uint32_t index = 0; index < length; index++) {
        switch (text[index]) {
        case ' ':
        case '.':
        case 't':
            width += 3;
            break;
        case 'Q':
            width += 8;
            break;
        case 'W':
            width += 11;
            break;
        case 'i':
            width += 2;
            break;
        default:
            width += 6;
            break;
        }
        width += *more;
    }

    return width;
}

/* What Windows 95 answered for MS Sans Serif 8 made bold, slanted, and both (2026-12-30). */
static void test_made_faces(void)
{
    static const struct
    {
        const char *name;
        int32_t more;
        int32_t average;
        int32_t overhang;
        /* "Quit" measured, and placed in the middle and at the right of 65 and of 66. */
        int32_t quit;
        int32_t centred[2];
        int32_t right[2];
        /* "Q&uit"'s underline, and those of "&Quit", "&WWW" and "&iii". */
        int32_t under_x;
        int32_t under[4];
        /* "a\tb", and "aaaaaiiii\tb", whose extent passes the stop its widths do not. */
        int32_t tab;
        /* "aaa bbb": its extent, and the width of its lines a pixel short of it. */
        int32_t two;
        int32_t broken;
        /* What is left of "Quit" a pixel short of it. */
        int32_t dots;
        /* DT_EDITCONTROL: four letters, and the width of lines of three. */
        int32_t four;
        int32_t three;
    } faces[] = {
        {"bold", 1, 6, 1, 24, {20, 21}, {41, 42}, 9, {8, 10, 13, 4}, 56, 47, 26, 22, 29, 22},
        {"slanted", 0, 5, 6, 25, {20, 20}, {40, 41}, 8, {9, 11, 14, 5}, 52, 45, 27, 23, 30, 24},
        {"both", 1, 6, 7, 30, {17, 18}, {35, 36}, 9, {11, 13, 16, 7}, 62, 53, 32, 28, 35, 28},
    };
    static const char *const marked[4] = {"Q&uit", "&Quit", "&WWW", "&iii"};

    for (size_t index = 0; index < sizeof(faces) / sizeof(faces[0]); index++) {
        int32_t more = faces[index].more;
        const GuiTextMetrics made = {made_width,           &more, 13, 0, faces[index].average,
                                     faces[index].overhang};
        const char *name = faces[index].name;

        lay(&made, "&Quit", GUI_DT_CALCRECT | GUI_DT_WORDBREAK | GUI_DT_EDITCONTROL, 200, 50);
        host_expect_u32(name, (uint32_t) (laid.calc.right - laid.calc.left),
                        (uint32_t) faces[index].quit);
        for (int32_t wider = 0; wider < 2; wider++) {
            lay(&made, "&Quit", GUI_DT_CENTER, 65 + wider, 50);
            host_expect_u32("  in the middle", (uint32_t) laid.lines[0].x,
                            (uint32_t) faces[index].centred[wider]);
            lay(&made, "&Quit", GUI_DT_RIGHT, 65 + wider, 50);
            host_expect_u32("  at the right", (uint32_t) laid.lines[0].x,
                            (uint32_t) faces[index].right[wider]);
        }
        for (uint32_t which = 0; which < 4; which++) {
            lay(&made, marked[which], GUI_DT_SINGLELINE, 200, 50);
            host_expect_u32("  as wide an underline", (uint32_t) laid.lines[0].underline_width,
                            (uint32_t) faces[index].under[which]);
            host_expect_u32("  from there", (uint32_t) laid.lines[0].underline_x,
                            which == 0 ? (uint32_t) faces[index].under_x : 0);
        }
        lay(&made, "a\tb", GUI_DT_CALCRECT | GUI_DT_EXPANDTABS, 200, 50);
        host_expect_u32("  after a tab", (uint32_t) (laid.calc.right - laid.calc.left),
                        (uint32_t) faces[index].tab);
        lay(&made, "aaaaaiiii\tb", GUI_DT_CALCRECT | GUI_DT_EXPANDTABS, 200, 50);
        host_expect_u32("  after one the overhang alone passes",
                        (uint32_t) (laid.calc.right - laid.calc.left), (uint32_t) faces[index].tab);
        lay(&made, "aaa bbb", GUI_DT_CALCRECT | GUI_DT_WORDBREAK, faces[index].two, 50);
        host_expect("  a line that just fits",
                    laid.answer == 13 && laid.calc.right - laid.calc.left == faces[index].two);
        lay(&made, "aaa bbb", GUI_DT_CALCRECT | GUI_DT_WORDBREAK, faces[index].two - 1, 50);
        host_expect("  and one that does not",
                    laid.answer == 26 && laid.calc.right - laid.calc.left == faces[index].broken);
        lay(&made, "Quit", GUI_DT_CALCRECT | GUI_DT_SINGLELINE | GUI_DT_END_ELLIPSIS,
            faces[index].quit, 50);
        host_expect("  whole where it fits", !laid.ellipsis);
        lay(&made, "Quit", GUI_DT_CALCRECT | GUI_DT_SINGLELINE | GUI_DT_END_ELLIPSIS,
            faces[index].quit - 1, 50);
        host_expect("  and cut where it does not",
                    laid.modified_length == 4 && memcmp(laid.modified, "Q...", 4) == 0 &&
                        laid.calc.right - laid.calc.left == faces[index].dots);
        for (int32_t less = 0; less < 2; less++) {
            lay(&made, "aaaaaaaa", GUI_DT_CALCRECT | GUI_DT_WORDBREAK | GUI_DT_EDITCONTROL,
                faces[index].four - less, 80);
            host_expect("  letters broken where they no longer fit",
                        laid.answer == (less == 0 ? 26 : 39) &&
                            laid.calc.right - laid.calc.left ==
                                (less == 0 ? faces[index].four : faces[index].three));
        }
    }
}

void test_gui_draw_text(void)
{
    test_made_faces();
    test_lines();
    test_wrap();
    test_edit_control();
    test_bottom();
    test_break_blank();
    test_tabs_and_prefixes();
    test_alignment();
    test_mapped();
    test_turned();
    test_ellipses();
    test_narrow_ellipses();
    test_params();
}
