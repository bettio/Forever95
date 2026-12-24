/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_obm.h"

#include <stddef.h>

#include "draw.h"
#include "gui_edge.h"
#include "gui_paint.h"
#include "gui_region.h"

typedef enum
{
    ObmFace,
    ObmScroll,
    ObmCaption,
    ObmChecks,
    ObmMenuCheck,
    ObmMenuArrow,
    ObmComboArrow
} obm_kind_t;

#define CAPTION_PUSHED 0x100U

typedef struct Obm
{
    uint16_t id;
    uint8_t width;
    uint8_t height;
    bool mono;
    obm_kind_t kind;
    /* A frame control's state, or a caption glyph with CAPTION_PUSHED. */
    uint32_t state;
} Obm;

/*
 * Q34BMP obm: each id's size and depth on Windows 95. Every picture but
 * OBM_CLOSE and OBM_BTNCORNERS gives Windows 95's CRC; those two are only
 * their face (PROVISIONAL).
 */
static const Obm obms[] = {
    {32754, 40, 22, false, ObmFace, 0},
    {32753, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLUP},
    {32752, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLDOWN},
    {32751, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLRIGHT},
    {32750, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLLEFT},
    {32749, 16, 18, false, ObmCaption, GuiCaptionMinimize},
    {32748, 16, 14, false, ObmCaption, GuiCaptionMaximize},
    {32747, 16, 18, false, ObmCaption, GuiCaptionRestore},
    {32746, 16, 14, false, ObmCaption, GuiCaptionMinimize | CAPTION_PUSHED},
    {32745, 16, 14, false, ObmCaption, GuiCaptionMaximize | CAPTION_PUSHED},
    {32744, 16, 14, false, ObmCaption, GuiCaptionRestore | CAPTION_PUSHED},
    {32743, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLUP | GUI_DFCS_PUSHED | GUI_DFCS_FLAT},
    {32742, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLDOWN | GUI_DFCS_PUSHED | GUI_DFCS_FLAT},
    {32741, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLRIGHT | GUI_DFCS_PUSHED | GUI_DFCS_FLAT},
    {32740, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLLEFT | GUI_DFCS_PUSHED | GUI_DFCS_FLAT},
    {32739, 13, 13, true, ObmMenuArrow, 0},
    {32738, 12, 12, false, ObmComboArrow, 0},
    {32737, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLUP | GUI_DFCS_INACTIVE},
    {32736, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLDOWN | GUI_DFCS_INACTIVE},
    {32735, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLRIGHT | GUI_DFCS_INACTIVE},
    {32734, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLLEFT | GUI_DFCS_INACTIVE},
    {32766, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLSIZEGRIP},
    {32761, 16, 16, false, ObmScroll, GUI_DFCS_SCROLLSIZEGRIP},
    {32760, 13, 13, true, ObmMenuCheck, 0},
    {32759, 52, 39, false, ObmChecks, 0},
    {32758, 13, 13, false, ObmFace, 0},
};

#define CHECK_CELL 13
#define CAPTION_BUTTON_HEIGHT 14
#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)

static const Obm *obm_of(uint32_t id)
{
    for (size_t index = 0; index < sizeof(obms) / sizeof(obms[0]); index++) {
        if (obms[index].id == id) {
            return &obms[index];
        }
    }

    return NULL;
}

bool gui_obm_shape(uint32_t id, uint32_t *width_out, uint32_t *height_out, bool *mono_out)
{
    const Obm *obm = obm_of(id);

    if (obm == NULL) {
        return false;
    }
    *width_out = obm->width;
    *height_out = obm->height;
    *mono_out = obm->mono;

    return true;
}

/*
 * The check boxes in one picture, as Windows 95 has it (Q34BMP's CRC,
 * Q61OBM's picture): a row each for check boxes and radio buttons, clear and
 * checked and both again held, then a disabled radio button on black, a held
 * box and the third state, held in the last cell.
 */
static void draw_checks(GfxSurface *surface)
{
    static const struct
    {
        GfxColor ground;
        uint8_t check;
        bool radio;
        bool held;
        bool disabled;
    } cells[3][4] = {
        {{WHITE, 0, false, false, false},
         {WHITE, 1, false, false, false},
         {WHITE, 0, false, true, false},
         {WHITE, 1, false, true, false}},
        {{WHITE, 0, true, false, false},
         {WHITE, 1, true, false, false},
         {WHITE, 0, true, true, false},
         {WHITE, 1, true, true, false}},
        {{BLACK, 1, true, false, true},
         {WHITE, 0, false, true, false},
         {WHITE, 2, false, false, false},
         {WHITE, 2, false, true, false}},
    };
    GfxRect bounds = gfx_surface_bounds(surface);
    GuiRegion region;
    RECT whole = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    gui_region_init(&region, whole);
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 4; column++) {
            int32_t x = column * CHECK_CELL;
            int32_t y = row * CHECK_CELL;

            gfx_fill_rect(surface, &bounds, gfx_rect(x, y, x + CHECK_CELL, y + CHECK_CELL),
                          cells[row][column].ground);
            gui_paint_check_mark(surface, &region, x, y, cells[row][column].radio,
                                 cells[row][column].check, cells[row][column].held,
                                 cells[row][column].disabled);
        }
    }
}

/* A submenu's arrow: four columns pointing right, from column 3 (Q34BMP's CRC). */
static void draw_menu_arrow(GfxSurface *surface)
{
    GfxRect whole = gfx_surface_bounds(surface);

    for (int32_t column = 0; column < 4; column++) {
        gfx_fill_rect(surface, &whole, gfx_rect(3 + column, 3 + column, 4 + column, 10 - column),
                      BLACK);
    }
}

/*
 * A combo box's arrow is no frame control: no edge, only a triangle of rows
 * 7, 5, 3 and 1 wide from row 4 around column 5 (Q34BMP's CRC).
 */
static void draw_combo_arrow(GfxSurface *surface)
{
    GfxRect whole = gfx_surface_bounds(surface);
    GfxColor ink = gui_system_color(GUI_COLOR_BTNTEXT);

    for (int32_t row = 0; row < 4; row++) {
        gfx_fill_rect(surface, &whole, gfx_rect(2 + row, 4 + row, 9 - row, 5 + row), ink);
    }
}

void gui_obm_draw(GfxSurface *surface, uint32_t id)
{
    const Obm *obm = obm_of(id);
    GfxRect whole = gfx_surface_bounds(surface);
    RECT rect = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    if (obm == NULL) {
        return;
    }

    gfx_fill_rect(surface, &whole, whole, obm->mono ? WHITE : gui_system_color(GUI_COLOR_BTNFACE));
    switch (obm->kind) {
    case ObmScroll:
        (void) gui_edge_frame_control(surface, &whole, &rect, GUI_DFC_SCROLL, obm->state);
        break;
    case ObmCaption: {
        /* The taller pictures hold the same button between rows of face (Q34BMP's CRCs). */
        RECT button = {0, (rect.bottom - CAPTION_BUTTON_HEIGHT) / 2, rect.right, 0};

        button.bottom = button.top + CAPTION_BUTTON_HEIGHT;
        gui_paint_caption_glyph(surface, button, (gui_caption_glyph_t) (obm->state & 0xFFU),
                                (obm->state & CAPTION_PUSHED) != 0);
        break;
    }
    case ObmChecks:
        draw_checks(surface);
        break;
    case ObmMenuCheck: {
        GuiRegion region;

        gui_region_init(&region, rect);
        gui_paint_menu_check(surface, &region, 2, 3, BLACK);
        break;
    }
    case ObmMenuArrow:
        draw_menu_arrow(surface);
        break;
    case ObmComboArrow:
        draw_combo_arrow(surface);
        break;
    case ObmFace:
    default:
        break;
    }
}
