/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_SCROLLBAR_H_
#define _GUI_SCROLLBAR_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A window's scroll bar as Windows 95 keeps one: its range, page and
 * position, which arrows are disabled, and where its parts are drawn
 * (Q23SCROL). Pure, so the host holds it to the trace.
 */

/* SM_CXVSCROLL, SM_CYHSCROLL and the arrows' length along the bar (Q06METR, Q23SCROL). */
#define GUI_SCROLL_SIZE 16

/*
 * The smallest thumb a page can give. Q23SCROL measured no page small enough
 * to reach it, so half the arrow is a guess (PROVISIONAL).
 */
#define GUI_SCROLL_MIN_THUMB 8

/* SetScrollInfo's mask, SCROLLINFO.fMask. */
#define GUI_SIF_RANGE 0x0001U
#define GUI_SIF_PAGE 0x0002U
#define GUI_SIF_POS 0x0004U
#define GUI_SIF_DISABLENOSCROLL 0x0008U
#define GUI_SIF_TRACKPOS 0x0010U

/* EnableScrollBar's flags: which arrows are disabled. */
#define GUI_ESB_DISABLE_LTUP 0x0001U
#define GUI_ESB_DISABLE_RTDN 0x0002U
#define GUI_ESB_DISABLE_BOTH 0x0003U

/* WM_VSCROLL and WM_HSCROLL's codes. */
#define GUI_SB_LINEUP 0U
#define GUI_SB_LINEDOWN 1U
#define GUI_SB_PAGEUP 2U
#define GUI_SB_PAGEDOWN 3U
#define GUI_SB_THUMBPOSITION 4U
#define GUI_SB_THUMBTRACK 5U
#define GUI_SB_TOP 6U
#define GUI_SB_BOTTOM 7U
#define GUI_SB_ENDSCROLL 8U

typedef struct GuiScrollBar
{
    int32_t min;
    int32_t max;
    uint32_t page;
    int32_t pos;
    /*
     * What GetScrollInfo answers as nTrackPos outside a tracking loop: the
     * position as a SetScrollInfo with SIF_TRACKPOS or the end of a loop
     * left it (Q23SCROL; one line, disable_both, is not explained).
     */
    int32_t track;
    /* GUI_ESB_DISABLE_* */
    uint32_t disabled;
} GuiScrollBar;

/* What SetScrollInfo is asked to change: SCROLLINFO without its size. */
typedef struct GuiScrollChange
{
    uint32_t mask;
    int32_t min;
    int32_t max;
    uint32_t page;
    int32_t pos;
} GuiScrollChange;

/* What a change does to the bar's place in the frame. */
typedef enum
{
    GuiScrollKeep,
    GuiScrollShow,
    GuiScrollHide
} gui_scroll_visibility_t;

/* The parts of a bar, from its top or left end. */
typedef enum
{
    GuiScrollPartNone,
    GuiScrollPartLineUp,
    GuiScrollPartPageUp,
    GuiScrollPartThumb,
    GuiScrollPartPageDown,
    GuiScrollPartLineDown
} gui_scroll_part_t;

/* Where a bar's parts are along it, from its top or left end, in pixels. */
typedef struct GuiScrollLayout
{
    int32_t length;
    /* Each arrow's length: the bar's thickness, or half a bar too short for two. */
    int32_t arrow;
    /* No thumb when the track has no room for one or both arrows are disabled. */
    bool has_thumb;
    int32_t thumb_top;
    int32_t thumb_size;
} GuiScrollLayout;

/** @brief A new window's bar: 0..100, no page, at 0 (Q23SCROL, created) */
void gui_scrollbar_init(GuiScrollBar *bar);

/**
 * @brief SetScrollInfo's rules: the page is clamped to the range, the
 * position to max − (page − 1), and a range given backwards ends where it
 * starts
 *
 * A range or page that leaves nothing to scroll hides the bar, or with
 * SIF_DISABLENOSCROLL disables both arrows instead; any other change of the
 * range shows the bar and enables it. A page alone never shows it.
 *
 * @param[out] visibility What the frame should do with the bar
 * @return The new position, which is what SetScrollInfo answers
 */
int32_t gui_scrollbar_set(GuiScrollBar *bar, const GuiScrollChange *change,
                          gui_scroll_visibility_t *visibility);

/**
 * @brief EnableScrollBar
 *
 * @return Whether the flags changed: Windows 95 answers FALSE to a call that
 *         asks for what is already so (Q23SCROL, disable_both again)
 */
bool gui_scrollbar_enable(GuiScrollBar *bar, uint32_t esb_flags);

/** @brief The end of a tracking loop: the bar's nTrackPos becomes its position */
void gui_scrollbar_end_tracking(GuiScrollBar *bar);

/**
 * @brief Where the arrows and the thumb are on a bar @p length pixels long
 *
 * The thumb is as long as the page is of the range, or as the bar is thick
 * with no page, and its top is the position's share of the track it can move
 * along, rounded to the nearest pixel (Q23SCROL's columns).
 */
GuiScrollLayout gui_scrollbar_layout(const GuiScrollBar *bar, int32_t length);

/** @brief The part @p offset pixels from the bar's top or left is in */
gui_scroll_part_t gui_scrollbar_part(const GuiScrollLayout *layout, int32_t offset);

/** @brief The code a press on @p part sends, or GUI_SB_ENDSCROLL for none */
uint32_t gui_scrollbar_part_code(gui_scroll_part_t part);

/**
 * @brief The position a thumb dragged to @p thumb_top stands for
 *
 * Q23SCROL's drag: 20 pixels down a 165-pixel track whose thumb is 83 is
 * position 12, 30 pixels 18.
 */
int32_t gui_scrollbar_thumb_value(const GuiScrollBar *bar, int32_t length, int32_t thumb_top);

/**
 * @brief Whether a point is near enough the bar for a drag to keep its thumb
 *
 * The bar's rectangle grown by eight thicknesses across and two along it:
 * Q23SCROL's thumb snapped back 150 pixels to the side. The reach is the
 * one Wine measured (PROVISIONAL).
 */
bool gui_scrollbar_in_reach(RECT bar, bool vertical, int32_t x, int32_t y);

/**
 * @brief Where a scroll bar control made at @p asked puts itself
 *
 * A bar with an alignment style is as thick as the system's, against the
 * side the style names; a size box with one is the system's size in the
 * corner it names; anything else keeps the rectangle it was given (Q32SBAR,
 * align: Wine's rule, without its extra pixel).
 *
 * @param style The control's SBS_ bits
 */
RECT gui_scrollbar_control_rect(uint32_t style, RECT asked);

/**
 * @brief The code a key sends from a scroll bar control that has the focus
 *
 * Up and Left are SB_LINEUP, Down and Right SB_LINEDOWN, whichever way the
 * bar lies; Page Up and Down page; Home and End go to SB_TOP and SB_BOTTOM.
 *
 * @return False for a key the bar does not take
 */
bool gui_scrollbar_key_code(uint32_t vk, uint32_t *code_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_SCROLLBAR_H_ */
