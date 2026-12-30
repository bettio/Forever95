/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_DRAW_TEXT_H_
#define _GUI_DRAW_TEXT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * What DrawTextA makes of its text: lines and runs placed in the rectangle,
 * the rectangle DT_CALCRECT gives back, the answer, and the text an ellipsis
 * leaves. Worked out once, so that drawing and measuring agree. Pure: the
 * font is a width callback and three numbers, so the host tests it with any
 * font, and the window system draws what it says.
 */

#define GUI_DT_CENTER 0x00000001U
#define GUI_DT_RIGHT 0x00000002U
#define GUI_DT_VCENTER 0x00000004U
#define GUI_DT_BOTTOM 0x00000008U
#define GUI_DT_WORDBREAK 0x00000010U
#define GUI_DT_SINGLELINE 0x00000020U
#define GUI_DT_EXPANDTABS 0x00000040U
#define GUI_DT_TABSTOP 0x00000080U
#define GUI_DT_NOCLIP 0x00000100U
#define GUI_DT_EXTERNALLEADING 0x00000200U
#define GUI_DT_CALCRECT 0x00000400U
#define GUI_DT_NOPREFIX 0x00000800U
#define GUI_DT_INTERNAL 0x00001000U
#define GUI_DT_EDITCONTROL 0x00002000U
#define GUI_DT_PATH_ELLIPSIS 0x00004000U
#define GUI_DT_END_ELLIPSIS 0x00008000U
#define GUI_DT_MODIFYSTRING 0x00010000U
#define GUI_DT_WORD_ELLIPSIS 0x00040000U

/*
 * As much text as DrawTextA takes in one call, and the lines and runs it is
 * drawn as (PROVISIONAL).
 */
#define GUI_DRAW_TEXT_SIZE 1024U
#define GUI_DRAW_TEXT_LINES 64U
#define GUI_DRAW_TEXT_RUNS 128U

/*
 * In a DC whose x axis is turned round the widths are below 0, and in one
 * whose y axis is the height and the leading are. Several lines or tabs there
 * were never measured (PROVISIONAL).
 */
typedef struct GuiTextMetrics
{
    /* The width of @p length bytes as the font draws them in a row, without the overhang. */
    int32_t (*width)(const char *text, uint32_t length, void *context);
    void *context;
    int32_t height;
    int32_t external_leading;
    /* Tabs stop every eight of these, or as many as DT_TABSTOP says. */
    int32_t average_width;
    /*
     * What a face made bold or slanted adds once to a text's width. A line is
     * as wide as its extent, this counted, in all that is done with it: what
     * fits, where it is placed, what DT_CALCRECT gives. Only tabs stop by the
     * widths without it (asked of Windows 95, 2026-12-30).
     */
    int32_t overhang;
} GuiTextMetrics;

/* Characters drawn in one go, from @p x across the rectangle's left. */
typedef struct GuiDrawTextRun
{
    uint32_t start;
    uint32_t length;
    int32_t x;
} GuiDrawTextRun;

typedef struct GuiDrawTextLine
{
    /* Down from the rectangle's top. */
    int32_t y;
    int32_t x;
    int32_t width;
    /*
     * Its width for DT_CALCRECT: a line DT_WORDBREAK broke at a space counts
     * that space too when it still fits, as Windows 95 counts it (Q102WTXT:
     * "aaa bbb ccc ddd" is 42 wide at 42 to 45, 39 at 39 and 40). Where the
     * line is placed still goes by its width (PROVISIONAL).
     */
    int32_t calc_width;
    uint32_t first_run;
    uint32_t run_count;
    /* The prefixed character's place and width, or a width of 0 for none. */
    int32_t underline_x;
    int32_t underline_width;
    /* DT_WORDBREAK ended it at a space, which the next line does not start with. */
    bool broken;
} GuiDrawTextLine;

typedef struct GuiDrawText
{
    /* What is drawn: the text with its prefix marks taken out and any ellipsis put in. */
    char shown[GUI_DRAW_TEXT_SIZE + 8];
    uint32_t shown_length;
    GuiDrawTextLine lines[GUI_DRAW_TEXT_LINES];
    uint32_t line_count;
    GuiDrawTextRun runs[GUI_DRAW_TEXT_RUNS];
    uint32_t run_count;
    /* What DT_CALCRECT writes back. */
    RECT calc;
    int32_t answer;
    /* The text an ellipsis left, as DT_MODIFYSTRING writes it back, when one was put in. */
    bool ellipsis;
    char modified[GUI_DRAW_TEXT_SIZE + 8];
    uint32_t modified_length;
    /* How many of the caller's characters were laid out, as DRAWTEXTPARAMS's uiLengthDrawn. */
    uint32_t length_drawn;
    /* Room to work a line out in, kept here and not on the kernel's stack. */
    char line[GUI_DRAW_TEXT_SIZE + 8];
} GuiDrawText;

/*
 * What DrawTextExA's DRAWTEXTPARAMS adds: where DT_TABSTOP's tabs stop, in
 * average widths (0 for eight), and margins inside the rectangle.
 */
typedef struct GuiDrawTextParams
{
    uint32_t tab_length;
    int32_t left_margin;
    int32_t right_margin;
} GuiDrawTextParams;

/**
 * @brief Lay @p length bytes of @p text out in @p rect as DrawTextA's
 *        @p format asks, DT_TABSTOP's count in its second byte
 */
void gui_draw_text_layout(const char *text, uint32_t length, uint32_t format, RECT rect,
                          const GuiTextMetrics *metrics, GuiDrawText *out);

/**
 * @brief Lay text out as DrawTextExA does
 *
 * The format is taken whole: DT_TABSTOP's tabs come from @p params, so the
 * flags in the format's second byte stay flags. The margins narrow the room
 * the lines have and move them in from the sides, and DT_CALCRECT's
 * rectangle grows by both (Q43USER, dtx_calc: 10 + 3 + 89 + 5 = 107).
 */
void gui_draw_text_layout_ex(const char *text, uint32_t length, uint32_t format, RECT rect,
                             const GuiTextMetrics *metrics, const GuiDrawTextParams *params,
                             GuiDrawText *out);

/**
 * @brief The format with DT_TABSTOP's count taken out of the flags it shares bits with
 */
uint32_t gui_draw_text_flags(uint32_t format);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DRAW_TEXT_H_ */
