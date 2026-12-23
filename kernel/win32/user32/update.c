/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window's update region (Q36RGN update). GuiWindow.update is its box,
 * which is what says whether a paint is owed and what GetUpdateRect and
 * rcPaint answer. When the region is more than that one rectangle,
 * GuiWindow.update_region names its rectangles exactly, so a band
 * validated through two rectangles leaves six (Q36RGN valid) and a paint
 * is clipped to what was invalidated, not to its box.
 *
 * When a region cannot be had, the box alone stands for the update: a
 * window then paints more than it owed, never less.
 */

#include "user32_internal.h"

#include "gui_region.h"
#include "gui_rgn.h"

/* The update made @p region, which the window keeps when it is more than its box. */
static void settle(GuiWindow *window, uint32_t region)
{
    const GuiRgn *rgn = user32_region(region);

    if (rgn != NULL && rgn->count > 1) {
        window->update = rgn->box;
        window->update_region = region;
        return;
    }

    window->update = rgn != NULL ? rgn->box : (RECT) {0, 0, 0, 0};
    window->update_region = 0;
    user32_region_free(region);
}

/* The update as a region to work on: the window's own, or a new one of its box. */
static uint32_t exact(const GuiWindow *window)
{
    if (window->update_region != 0) {
        return window->update_region;
    }

    uint32_t region = user32_region_new();

    if (region != 0 && !gui_rect_is_empty(window->update) &&
        !user32_region_set_rect(region, window->update)) {
        user32_region_free(region);
        region = 0;
    }

    return region;
}

/* A region that could not be worked on: the box stands for the update from now on. */
static void fall_back(GuiWindow *window, uint32_t region, RECT box)
{
    if (region != window->update_region) {
        user32_region_free(region);
    }
    user32_region_free(window->update_region);
    window->update_region = 0;
    window->update = box;
}

void user32_update_clear(GuiWindow *window)
{
    user32_region_free(window->update_region);
    window->update_region = 0;
    window->update = (RECT) {0, 0, 0, 0};
}

/* A window with a shape owes only what the shape holds (Q113RGNM show: its rcPaint). */
static void add_shaped(GuiWindow *window, RECT rect)
{
    int32_t dx = window->client.left - window->window.left;
    int32_t dy = window->client.top - window->window.top;
    uint32_t region = exact(window);
    uint32_t part = user32_region_new();
    bool added = region != 0 && part != 0 &&
                 user32_region_set_rect(part, gui_rect_offset(rect, dx, dy)) &&
                 user32_region_combine(part, part, window->shape_region, GUI_RGN_AND);

    user32_region_offset(part, -dx, -dy);
    added = added && user32_region_combine(region, region, part, GUI_RGN_OR);
    user32_region_free(part);
    if (!added) {
        fall_back(window, region, gui_rect_union(window->update, rect));
        return;
    }
    settle(window, region);
}

void user32_update_add(GuiWindow *window, RECT rect)
{
    if (gui_rect_is_empty(rect)) {
        return;
    }
    if (window->shape_region != 0) {
        add_shaped(window, rect);
        return;
    }
    if (gui_rect_is_empty(window->update) && window->update_region == 0) {
        window->update = rect;
        return;
    }

    uint32_t region = exact(window);

    if (region == 0 || !user32_region_combine_rect(region, rect, GUI_RGN_OR)) {
        fall_back(window, region, gui_rect_union(window->update, rect));
        return;
    }
    settle(window, region);
}

void user32_update_subtract(GuiWindow *window, RECT rect)
{
    if (gui_rect_is_empty(rect) || gui_rect_is_empty(window->update)) {
        return;
    }

    uint32_t region = exact(window);

    if (region == 0 || !user32_region_combine_rect(region, rect, GUI_RGN_DIFF)) {
        fall_back(window, region, gui_rect_subtract(window->update, rect));
        return;
    }
    settle(window, region);
}

void user32_update_clip(GuiWindow *window, RECT inside)
{
    if (window->update_region == 0) {
        window->update = gui_rect_intersect(window->update, inside);
        return;
    }
    if (!user32_region_combine_rect(window->update_region, inside, GUI_RGN_AND)) {
        fall_back(window, window->update_region, gui_rect_intersect(window->update, inside));
        return;
    }
    settle(window, window->update_region);
}

void user32_update_offset(GuiWindow *window, int32_t dx, int32_t dy)
{
    user32_region_offset(window->update_region, dx, dy);
    if (!gui_rect_is_empty(window->update)) {
        window->update = gui_rect_offset(window->update, dx, dy);
    }
}

uint32_t user32_update_copy(const GuiWindow *window)
{
    uint32_t region = user32_region_new();
    const GuiRgn *own = user32_region(window->update_region);
    bool copied = own != NULL ? user32_region_copy_rgn(region, own)
                              : gui_rect_is_empty(window->update) ||
                                    user32_region_set_rect(region, window->update);

    if (region != 0 && !copied) {
        user32_region_free(region);
        region = 0;
    }

    return region;
}

uint32_t user32_update_take(GuiWindow *window)
{
    uint32_t region = window->update_region;

    window->update_region = 0;

    return region;
}

void user32_update_release_owner(uint32_t pid)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;

    for (GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        if (window->owner_pid == pid) {
            user32_update_clear(window);
        }
    }
}
