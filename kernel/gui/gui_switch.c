/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_switch.h"

#include "gui_edge.h"
#include "gui_font.h"
#include "gui_paint.h"
#include "libk.h"
#include "text.h"

/* SW01 and SW02, from the box's top left: the cells' row, its highlight's thickness. */
#define SWITCH_ROW_TOP 19
#define SWITCH_ROW_SHIFT 2
#define SWITCH_HIGHLIGHT 2
#define SWITCH_ICON_INSET 5
/* The field: 14,72 to 336,97; the title's cell 4 pixels into it. */
#define SWITCH_FIELD_LEFT 14
#define SWITCH_FIELD_TOP 72
#define SWITCH_FIELD_RIGHT 336
#define SWITCH_FIELD_BOTTOM 97
#define SWITCH_TITLE_INSET 4

RECT gui_switch_box(int32_t width, RECT work)
{
    int32_t left = (width - GUI_SWITCH_WIDTH) / 2;
    int32_t top = (work.top + work.bottom - GUI_SWITCH_HEIGHT) / 2;

    return (RECT) {left, top, left + GUI_SWITCH_WIDTH, top + GUI_SWITCH_HEIGHT};
}

/*
 * The row is centred in the box, two pixels right of the middle: five cells
 * started at 214 in a box at 145 (PROVISIONAL for other counts).
 */
RECT gui_switch_cell(RECT box, uint32_t count, uint32_t index)
{
    uint32_t shown = count < GUI_SWITCH_CELLS ? count : GUI_SWITCH_CELLS;
    int32_t row = (GUI_SWITCH_WIDTH - (int32_t) shown * GUI_SWITCH_CELL) / 2 + SWITCH_ROW_SHIFT;
    int32_t left = box.left + row + (int32_t) index * GUI_SWITCH_CELL;
    int32_t top = box.top + SWITCH_ROW_TOP;

    return (RECT) {left, top, left + GUI_SWITCH_CELL, top + GUI_SWITCH_CELL};
}

RECT gui_switch_field(RECT box)
{
    return (RECT) {box.left + SWITCH_FIELD_LEFT, box.top + SWITCH_FIELD_TOP,
                   box.left + SWITCH_FIELD_RIGHT, box.top + SWITCH_FIELD_BOTTOM};
}

/* The chosen cell's square, two pixels of the highlight colour inside its edge. */
static void frame_cell(GfxSurface *surface, const GuiRegion *clip, RECT cell)
{
    GfxColor color = gui_system_color(GUI_COLOR_HIGHLIGHT);
    RECT sides[4] = {
        {cell.left, cell.top, cell.right, cell.top + SWITCH_HIGHLIGHT},
        {cell.left, cell.bottom - SWITCH_HIGHLIGHT, cell.right, cell.bottom},
        {cell.left, cell.top, cell.left + SWITCH_HIGHLIGHT, cell.bottom},
        {cell.right - SWITCH_HIGHLIGHT, cell.top, cell.right, cell.bottom},
    };

    for (uint32_t side = 0; side < 4U; side++) {
        gui_paint_fill(surface, clip, sides[side], color);
    }
}

void gui_switch_paint(GfxSurface *surface, const GuiRegion *clip, RECT box,
                      const GfxIconImage *const *icons, uint32_t count, uint32_t selected,
                      const char *title)
{
    uint32_t shown = count < GUI_SWITCH_CELLS ? count : GUI_SWITCH_CELLS;
    RECT field = gui_switch_field(box);
    GfxFace face = gui_font_interface_face(GuiFontCaption);

    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = gfx_rect(clip->rects[index].left, clip->rects[index].top,
                                 clip->rects[index].right, clip->rects[index].bottom);
        RECT frame = box;
        RECT sunken = field;

        (void) gui_edge_draw(surface, &limit, &frame, GUI_EDGE_RAISED, GUI_BF_RECT | GUI_BF_MIDDLE);
        (void) gui_edge_draw(surface, &limit, &sunken, GUI_EDGE_SUNKEN,
                             GUI_BF_RECT | GUI_BF_MIDDLE);
    }

    for (uint32_t index = 0; index < shown; index++) {
        RECT cell = gui_switch_cell(box, count, index);

        if (index == selected) {
            frame_cell(surface, clip, cell);
        }
        gui_paint_icon(surface, clip, cell.left + SWITCH_ICON_INSET, cell.top + SWITCH_ICON_INSET,
                       icons[index]);
    }

    uint32_t length = (uint32_t) strlen(title);
    int32_t height = (int32_t) face.font->height;
    GfxColor ink = gui_system_color(GUI_COLOR_BTNTEXT);

    for (uint32_t index = 0; index < clip->count; index++) {
        GuiRegion inside;

        gui_region_init(&inside, gui_rect_intersect(field, clip->rects[index]));
        gui_paint_text(surface, &inside, field.left + SWITCH_TITLE_INSET,
                       field.top + (field.bottom - field.top - height) / 2, &face, title, length,
                       ink, NULL);
    }
}
