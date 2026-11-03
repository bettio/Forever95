/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <string.h>

#include "host_test.h"

#include "gui_dc.h"
#include "gui_gdi.h"

#define PID 7U
#define OTHER_PID 8U
#define RED GFX_RGB(0xFF, 0x00, 0x00)

static GuiGdiObjects objects;

/* Q07HANDL's handles, and what Q14GDI saw each one draw with. */
static void test_stock(void)
{
    GuiGdiObject object;

    gui_gdi_init(&objects);
    host_expect_u32("WHITE_BRUSH", gui_gdi_stock(GUI_STOCK_WHITE_BRUSH), 0x5AE);
    host_expect_u32("BLACK_BRUSH", gui_gdi_stock(GUI_STOCK_BLACK_BRUSH), 0x5BE);
    host_expect_u32("BLACK_PEN", gui_gdi_stock(GUI_STOCK_BLACK_PEN), 0x5CA);
    host_expect_u32("NULL_PEN", gui_gdi_stock(GUI_STOCK_NULL_PEN), 0x5CE);
    host_expect_u32("SYSTEM_FONT is Windows 95's (Q07HANDL)", gui_gdi_stock(GUI_STOCK_SYSTEM_FONT),
                    0x94);
    host_expect_u32("DEFAULT_PALETTE", gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE), 0x5D6);
    host_expect_u32("DEFAULT_GUI_FONT", gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT), 0x110);
    host_expect_u32("18 is not known", gui_gdi_stock(18), 0);
    host_expect_u32("nor is 99", gui_gdi_stock(99), 0);
    host_expect("a stock font is a font",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_ANSI_VAR_FONT), &object) &&
                    object.kind == GuiGdiFont);
    host_expect("the palette is something else",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE), &object) &&
                    object.kind == GuiGdiOther);
    host_expect("a system colour's brush paints it",
                gui_gdi_find(&objects, gui_gdi_system_brush(13), &object) &&
                    object.kind == GuiGdiBrush && object.visible &&
                    object.color == GFX_RGB(0x00, 0x00, 0x80));
    host_expect_u32("there is none past the last colour", gui_gdi_system_brush(25), 0);
    host_expect("nor between two", !gui_gdi_find(&objects, gui_gdi_system_brush(3) + 1, &object));
    host_expect("deleting one does nothing",
                gui_gdi_delete(&objects, gui_gdi_system_brush(5), false) &&
                    gui_gdi_find(&objects, gui_gdi_system_brush(5), &object));

    host_expect("GRAY_BRUSH is found",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH), &object));
    host_expect("  as a brush", object.kind == GuiGdiBrush && object.visible);
    host_expect_u32("  of 808080", object.color, GFX_RGB(0x80, 0x80, 0x80));
    host_expect("NULL_BRUSH draws nothing",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_NULL_BRUSH), &object) &&
                    !object.visible);
    host_expect("BLACK_PEN is a one-pixel pen",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN), &object) &&
                    object.kind == GuiGdiPen && object.width == 1);

    host_expect("deleting a stock object succeeds",
                gui_gdi_delete(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN), false));
    host_expect("  and changes nothing",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN), &object));
    host_expect_u32("no slot is used for them", gui_gdi_live(&objects), 0);
}

static void test_create(void)
{
    GuiGdiObject object;

    gui_gdi_init(&objects);
    uint32_t pen = gui_gdi_create_pen(&objects, PID, true, 3, RED);
    uint32_t thin = gui_gdi_create_pen(&objects, PID, true, 0, RED);
    uint32_t hidden = gui_gdi_create_pen(&objects, PID, false, 1, RED);
    uint32_t brush = gui_gdi_create_brush(&objects, PID, RED);

    host_expect("a pen has a handle", pen != 0);
    host_expect("handles are distinct", pen != thin && thin != hidden && hidden != brush);
    host_expect_u32("the first is tagged 3 at 0x600", pen & 0xFFFF, 0x603);
    host_expect("the wide pen is found", gui_gdi_find(&objects, pen, &object));
    host_expect_u32("  3 wide", object.width, 3);
    host_expect_u32("  red", object.color, RED);
    host_expect("width 0 is one pixel", gui_gdi_find(&objects, thin, &object) && object.width == 1);
    host_expect("PS_NULL draws nothing",
                gui_gdi_find(&objects, hidden, &object) && !object.visible);
    host_expect("the brush is a brush",
                gui_gdi_find(&objects, brush, &object) && object.kind == GuiGdiBrush);

    host_expect_u32("black is the stock brush (Q14GDI brush_back)",
                    gui_gdi_create_brush(&objects, PID, GFX_RGB(0, 0, 0)),
                    gui_gdi_stock(GUI_STOCK_BLACK_BRUSH));
    host_expect_u32("  which takes no slot", gui_gdi_live(&objects), 4);
    host_expect("a DC's handle is not an object", !gui_gdi_find(&objects, 0x401, &object));
}

/* Q14GDI: delete_selected, delete_again, delete_unselected, delete_deleted. */
static void test_delete(void)
{
    GuiGdiObject object;

    gui_gdi_init(&objects);
    uint32_t selected = gui_gdi_create_pen(&objects, PID, true, 3, RED);
    uint32_t loose = gui_gdi_create_pen(&objects, PID, true, 1, RED);

    host_expect("an unselected pen is deleted", gui_gdi_delete(&objects, loose, false));
    host_expect("  and is gone", !gui_gdi_find(&objects, loose, &object));
    host_expect("  so deleting it again fails", !gui_gdi_delete(&objects, loose, false));
    host_expect("NULL is refused", !gui_gdi_delete(&objects, 0, false));

    host_expect("deleting a selected pen succeeds", gui_gdi_delete(&objects, selected, true));
    host_expect("  and keeps it", gui_gdi_find(&objects, selected, &object));
    host_expect("once deselected it is deleted", gui_gdi_delete(&objects, selected, false));
    host_expect("  and is gone", !gui_gdi_find(&objects, selected, &object));
    host_expect_u32("nothing is left", gui_gdi_live(&objects), 0);
}

static void test_owner_and_reuse(void)
{
    GuiGdiObject object;

    gui_gdi_init(&objects);
    uint32_t mine = gui_gdi_create_brush(&objects, PID, RED);
    uint32_t theirs = gui_gdi_create_brush(&objects, OTHER_PID, RED);

    host_expect_u32("one process's objects go with it", gui_gdi_release_owner(&objects, PID), 1);
    host_expect("  mine is gone", !gui_gdi_find(&objects, mine, &object));
    host_expect("  theirs is not", gui_gdi_find(&objects, theirs, &object));

    /* FIFO reuse: only a full cycle of the pool brings the first slot back. */
    for (uint32_t round = 0; round < GUI_GDI_CAPACITY; round++) {
        uint32_t handle = gui_gdi_create_brush(&objects, PID, RED);

        gui_gdi_delete(&objects, handle, false);
    }
    host_expect("a freed handle never names the slot's next object",
                !gui_gdi_find(&objects, mine, &object));
}

/* A DC starts with Q14GDI's defaults, and knows what it has selected. */
static void test_dc_defaults(void)
{
    GuiDcs dcs;
    RECT clip = {0, 0, 10, 10};

    gui_dcs_init(&dcs);
    GuiDc *dc = gui_dc_create(&dcs, PID, 1, 0x282, 0, 0, clip);

    host_expect("a DC is made", dc != NULL);
    host_expect_u32("  with BLACK_PEN", dc->pen, gui_gdi_stock(GUI_STOCK_BLACK_PEN));
    host_expect_u32("  and WHITE_BRUSH", dc->brush, gui_gdi_stock(GUI_STOCK_WHITE_BRUSH));
    host_expect("  at 0,0", dc->position_x == 0 && dc->position_y == 0);
    host_expect("it selects BLACK_PEN", gui_dc_selects(&dcs, gui_gdi_stock(GUI_STOCK_BLACK_PEN)));
    host_expect("  but not GRAY_BRUSH", !gui_dc_selects(&dcs, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH)));

    gui_dc_free(&dcs, dc->hdc);
    host_expect("a freed DC selects nothing",
                !gui_dc_selects(&dcs, gui_gdi_stock(GUI_STOCK_BLACK_PEN)));
}

static uint32_t read_u32(const uint8_t *bytes, uint32_t offset)
{
    return (uint32_t) bytes[offset] | ((uint32_t) bytes[offset + 1] << 8) |
           ((uint32_t) bytes[offset + 2] << 16) | ((uint32_t) bytes[offset + 3] << 24);
}

/* GetObjectA's LOGFONTA, LOGPEN and LOGBRUSH, byte for byte as a program reads them. */
static void test_describe(void)
{
    uint8_t out[GUI_GDI_DESCRIPTION_SIZE];

    gui_gdi_init(&objects);

    host_expect_u32("DEFAULT_GUI_FONT is a LOGFONTA",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT), out), 60);
    host_expect_u32("  -11 high (Q24FIND)", read_u32(out, 0), (uint32_t) -11);
    host_expect_u32("  weight 400", read_u32(out, 16), 400);
    host_expect("  MS Sans Serif", memcmp(out + 28, "MS Sans Serif", 14) == 0);
    host_expect_u32("SYSTEM_FONT too",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_SYSTEM_FONT), out), 60);
    host_expect("  System, bold", memcmp(out + 28, "System", 7) == 0 && read_u32(out, 16) == 700);

    uint32_t pen = gui_gdi_create_pen(&objects, PID, true, 2, GFX_RGB(0x12, 0x34, 0x56));

    host_expect_u32("a pen is a LOGPEN", gui_gdi_describe(&objects, pen, out), 16);
    host_expect_u32("  solid", read_u32(out, 0), 0);
    host_expect_u32("  2 wide", read_u32(out, 4), 2);
    host_expect_u32("  its COLORREF is blue-green-red", read_u32(out, 12), 0x563412);
    host_expect_u32(
        "NULL_PEN is PS_NULL",
        (gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_NULL_PEN), out), read_u32(out, 0)), 5);
    host_expect_u32("a brush is a LOGBRUSH",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH), out), 12);
    host_expect_u32("  of 808080", read_u32(out, 4), 0x808080);
    host_expect_u32(
        "NULL_BRUSH is BS_NULL",
        (gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_NULL_BRUSH), out), read_u32(out, 0)),
        1);
    host_expect_u32("the palette is not described",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE), out), 0);
    host_expect_u32("nor is nothing", gui_gdi_describe(&objects, 0x1234, out), 0);
    host_expect_u32("the scroll bars' halftone is a LOGBRUSH",
                    gui_gdi_describe(&objects, GUI_HALFTONE_BRUSH, out), 12);
    host_expect_u32("of BS_PATTERN", read_u32(out, 0), 3);
    host_expect_u32("naming its bitmap", read_u32(out, 8), GUI_HALFTONE_BITMAP);
    host_expect_u32(
        "where a solid brush names none",
        (gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH), out), read_u32(out, 8)),
        0);
    host_expect("  which leaves zeros", read_u32(out, 0) == 0 && read_u32(out, 12) == 0);
}

void test_gui_gdi(void)
{
    test_stock();
    test_create();
    test_delete();
    test_owner_and_reuse();
    test_dc_defaults();
    test_describe();
}
