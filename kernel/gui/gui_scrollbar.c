/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993 Martin Ayotte (functions marked "From Wine")
 * Copyright 1994, 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "gui_scrollbar.h"

#include <stddef.h>

/* A 64-bit dividend by a 32-bit divisor, bit by bit: the kernel links no __udivdi3. */
static uint32_t divide_u64(uint64_t dividend, uint32_t divisor)
{
    uint64_t quotient = 0;
    uint64_t remainder = 0;

    for (int bit = 63; bit >= 0; bit--) {
        remainder = (remainder << 1) | ((dividend >> bit) & 1U);
        if (remainder >= divisor) {
            remainder -= divisor;
            quotient |= (uint64_t) 1U << bit;
        }
    }

    return quotient > UINT32_MAX ? UINT32_MAX : (uint32_t) quotient;
}

/* MulDiv for what a bar measures, none of it negative: rounded half up. */
static int32_t mul_div(uint32_t value, uint32_t numerator, uint32_t denominator)
{
    if (denominator == 0) {
        return 0;
    }

    uint32_t result = divide_u64((uint64_t) value * numerator + denominator / 2U, denominator);

    return result > INT32_MAX ? INT32_MAX : (int32_t) result;
}

/* How far the position can go past min: max − (page − 1), or max with no page. */
static int32_t last_pos(const GuiScrollBar *bar)
{
    int32_t last = bar->max - (bar->page > 0 ? (int32_t) bar->page - 1 : 0);

    return last < bar->min ? bar->min : last;
}

void gui_scrollbar_init(GuiScrollBar *bar)
{
    bar->min = 0;
    bar->max = 100;
    bar->page = 0;
    bar->pos = 0;
    bar->track = 0;
    bar->disabled = 0;
}

/* From Wine's set_scroll_info (win32u/scroll.c), changed November 2026. */
int32_t gui_scrollbar_set(GuiScrollBar *bar, const GuiScrollChange *change,
                          gui_scroll_visibility_t *visibility)
{
    *visibility = GuiScrollKeep;

    if ((change->mask & GUI_SIF_PAGE) != 0) {
        bar->page = change->page;
    }
    if ((change->mask & GUI_SIF_POS) != 0) {
        bar->pos = change->pos;
    }
    if ((change->mask & GUI_SIF_RANGE) != 0) {
        /*
         * A range given backwards ends where it starts (Q32SBAR, range_back
         * and setrange_back); one too wide to count is none (Wine's rule,
         * PROVISIONAL).
         */
        if (change->min > change->max) {
            bar->min = change->min;
            bar->max = change->min;
        } else if ((uint32_t) change->max - (uint32_t) change->min >= 0x80000000U) {
            bar->min = 0;
            bar->max = 0;
        } else {
            bar->min = change->min;
            bar->max = change->max;
        }
    }

    uint32_t span = (uint32_t) bar->max - (uint32_t) bar->min + 1U;

    if (bar->page > span) {
        bar->page = span;
    }
    if (bar->pos < bar->min) {
        bar->pos = bar->min;
    } else if (bar->pos > last_pos(bar)) {
        bar->pos = last_pos(bar);
    }
    if ((change->mask & GUI_SIF_TRACKPOS) != 0) {
        bar->track = bar->pos;
    }

    if ((change->mask & (GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_DISABLENOSCROLL)) != 0) {
        bool nothing_to_scroll =
            bar->min >= bar->max - (bar->page > 0 ? (int32_t) bar->page - 1 : 0);

        if (nothing_to_scroll) {
            if ((change->mask & GUI_SIF_DISABLENOSCROLL) != 0) {
                bar->disabled = GUI_ESB_DISABLE_BOTH;
            } else {
                *visibility = GuiScrollHide;
            }
        } else if (change->mask != GUI_SIF_PAGE) {
            bar->disabled = 0;
            *visibility = GuiScrollShow;
        }
    }

    return bar->pos;
}

bool gui_scrollbar_enable(GuiScrollBar *bar, uint32_t esb_flags)
{
    esb_flags &= GUI_ESB_DISABLE_BOTH;
    if (bar->disabled == esb_flags) {
        return false;
    }
    bar->disabled = esb_flags;

    return true;
}

void gui_scrollbar_end_tracking(GuiScrollBar *bar)
{
    bar->track = bar->pos;
}

/* The thumb's length on a track @p track pixels long. */
/* From Wine's get_scroll_bar_rect (win32u/scroll.c), changed November 2026. */
static int32_t thumb_size(const GuiScrollBar *bar, int32_t track)
{
    if (bar->page == 0) {
        return GUI_SCROLL_SIZE;
    }

    int32_t size =
        mul_div((uint32_t) track, bar->page, (uint32_t) bar->max - (uint32_t) bar->min + 1U);

    return size < GUI_SCROLL_MIN_THUMB ? GUI_SCROLL_MIN_THUMB : size;
}

/* From Wine's get_scroll_bar_rect (win32u/scroll.c), changed November 2026. */
GuiScrollLayout gui_scrollbar_layout(const GuiScrollBar *bar, int32_t length)
{
    GuiScrollLayout layout = {length, GUI_SCROLL_SIZE, false, 0, 0};

    if (length < 0) {
        layout.length = 0;
        layout.arrow = 0;
        return layout;
    }
    if (length <= 2 * GUI_SCROLL_SIZE) {
        layout.arrow = (length + 1) / 2;
        return layout;
    }

    int32_t track = length - 2 * GUI_SCROLL_SIZE;
    int32_t size = thumb_size(bar, track);
    int32_t free_pixels = track - size;

    if (free_pixels < 0 || bar->disabled == GUI_ESB_DISABLE_BOTH) {
        return layout;
    }

    int32_t last = last_pos(bar);

    layout.has_thumb = true;
    layout.thumb_size = size;
    layout.thumb_top = GUI_SCROLL_SIZE;
    if (bar->min < last) {
        layout.thumb_top += mul_div((uint32_t) free_pixels, (uint32_t) (bar->pos - bar->min),
                                    (uint32_t) (last - bar->min));
    }

    return layout;
}

/* From Wine's scroll_hit_test (win32u/scroll.c), changed November 2026. */
gui_scroll_part_t gui_scrollbar_part(const GuiScrollLayout *layout, int32_t offset)
{
    if (offset < 0 || offset >= layout->length) {
        return GuiScrollPartNone;
    }
    if (offset < layout->arrow) {
        return GuiScrollPartLineUp;
    }
    if (offset >= layout->length - layout->arrow) {
        return GuiScrollPartLineDown;
    }
    if (!layout->has_thumb) {
        return GuiScrollPartNone;
    }
    if (offset < layout->thumb_top) {
        return GuiScrollPartPageUp;
    }
    if (offset < layout->thumb_top + layout->thumb_size) {
        return GuiScrollPartThumb;
    }

    return GuiScrollPartPageDown;
}

uint32_t gui_scrollbar_part_code(gui_scroll_part_t part)
{
    switch (part) {
    case GuiScrollPartLineUp:
        return GUI_SB_LINEUP;
    case GuiScrollPartPageUp:
        return GUI_SB_PAGEUP;
    case GuiScrollPartThumb:
        return GUI_SB_THUMBTRACK;
    case GuiScrollPartPageDown:
        return GUI_SB_PAGEDOWN;
    case GuiScrollPartLineDown:
        return GUI_SB_LINEDOWN;
    case GuiScrollPartNone:
    default:
        return GUI_SB_ENDSCROLL;
    }
}

/* From Wine's get_thumb_val (win32u/scroll.c), changed November 2026. */
int32_t gui_scrollbar_thumb_value(const GuiScrollBar *bar, int32_t length, int32_t thumb_top)
{
    int32_t track = length - 2 * GUI_SCROLL_SIZE;

    if (track <= 0) {
        return bar->min;
    }

    int32_t free_pixels = track - thumb_size(bar, track);

    if (free_pixels <= 0) {
        return bar->min;
    }

    int32_t offset = thumb_top - GUI_SCROLL_SIZE;

    if (offset < 0) {
        offset = 0;
    } else if (offset > free_pixels) {
        offset = free_pixels;
    }

    uint32_t range =
        (uint32_t) bar->max - (uint32_t) bar->min - (bar->page > 0 ? bar->page - 1U : 0U);
    uint32_t steps = divide_u64((uint64_t) (uint32_t) offset * range + (uint32_t) free_pixels / 2U,
                                (uint32_t) free_pixels);

    return bar->min + (int32_t) steps;
}

/* From Wine's point_in_scroll_rect (win32u/scroll.c), changed November 2026. */
bool gui_scrollbar_in_reach(RECT bar, bool vertical, int32_t x, int32_t y)
{
    int32_t thickness = vertical ? bar.right - bar.left : bar.bottom - bar.top;
    int32_t across = thickness * 8;
    int32_t along = thickness * 2;

    if (vertical) {
        bar.left -= across;
        bar.right += across;
        bar.top -= along;
        bar.bottom += along;
    } else {
        bar.top -= across;
        bar.bottom += across;
        bar.left -= along;
        bar.right += along;
    }

    return x >= bar.left && x < bar.right && y >= bar.top && y < bar.bottom;
}

/* From Wine's create_scroll_bar (win32u/scroll.c), changed November 2026. */
RECT gui_scrollbar_control_rect(uint32_t style, RECT asked)
{
    RECT placed = asked;
    bool near_end = (style & (SBS_TOPALIGN | SBS_LEFTALIGN)) != 0;
    bool far_end = (style & (SBS_BOTTOMALIGN | SBS_RIGHTALIGN)) != 0;

    if ((style & (SBS_SIZEBOX | SBS_SIZEGRIP)) != 0) {
        if (near_end) {
            placed.right = placed.left + GUI_SCROLL_SIZE;
            placed.bottom = placed.top + GUI_SCROLL_SIZE;
        } else if (far_end) {
            placed.left = placed.right - GUI_SCROLL_SIZE;
            placed.top = placed.bottom - GUI_SCROLL_SIZE;
        }
    } else if ((style & SBS_VERT) != 0) {
        if (near_end) {
            placed.right = placed.left + GUI_SCROLL_SIZE;
        } else if (far_end) {
            placed.left = placed.right - GUI_SCROLL_SIZE;
        }
    } else {
        if (near_end) {
            placed.bottom = placed.top + GUI_SCROLL_SIZE;
        } else if (far_end) {
            placed.top = placed.bottom - GUI_SCROLL_SIZE;
        }
    }

    return placed;
}

bool gui_scrollbar_key_code(uint32_t vk, uint32_t *code_out)
{
    switch (vk) {
    case VK_UP:
    case VK_LEFT:
        *code_out = GUI_SB_LINEUP;
        return true;
    case VK_DOWN:
    case VK_RIGHT:
        *code_out = GUI_SB_LINEDOWN;
        return true;
    case VK_PRIOR:
        *code_out = GUI_SB_PAGEUP;
        return true;
    case VK_NEXT:
        *code_out = GUI_SB_PAGEDOWN;
        return true;
    case VK_HOME:
        *code_out = GUI_SB_TOP;
        return true;
    case VK_END:
        *code_out = GUI_SB_BOTTOM;
        return true;
    default:
        return false;
    }
}
