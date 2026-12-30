/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host_test.h"

#include "bitmap.h"
#include "gui_dc.h"
#include "gui_gdi.h"

#define PID 7U
#define OTHER_PID 8U
#define RED GFX_RGB(0xFF, 0x00, 0x00)
#define GREEN GFX_RGB(0x0A, 0xC8, 0x1E)

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define FONT_TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q35FONT.TXT"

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
    host_expect("the palette is a palette of the twenty static colours",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE), &object) &&
                    object.kind == GuiGdiPalette && object.colors == 20);
    host_expect("a system colour's brush paints it",
                gui_gdi_find(&objects, gui_gdi_system_brush(13), &object) &&
                    object.kind == GuiGdiBrush && object.visible &&
                    object.color == GFX_RGB(0x00, 0x00, 0x80));
    host_expect_u32("there is none past the last colour", gui_gdi_system_brush(25), 0);
    host_expect("nor between two", !gui_gdi_find(&objects, gui_gdi_system_brush(3) + 1, &object));
    host_expect("deleting one does nothing",
                gui_gdi_delete(&objects, gui_gdi_system_brush(5), false, NULL, NULL) &&
                    gui_gdi_find(&objects, gui_gdi_system_brush(5), &object));

    host_expect("GRAY_BRUSH is found",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH), &object));
    host_expect("  as a brush", object.kind == GuiGdiBrush && object.visible);
    host_expect_u32("  of 808080", object.color, GFX_RGB(0x80, 0x80, 0x80));
    host_expect("NULL_BRUSH draws nothing",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_NULL_BRUSH), &object) &&
                    !object.visible);
    host_expect("BLACK_PEN is a pen of width 0 (Q100META selstock)",
                gui_gdi_find(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN), &object) &&
                    object.kind == GuiGdiPen && object.width == 0);

    host_expect("deleting a stock object succeeds",
                gui_gdi_delete(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN), false, NULL, NULL));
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
    host_expect("width 0 is kept", gui_gdi_find(&objects, thin, &object) && object.width == 0);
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

    host_expect("an unselected pen is deleted", gui_gdi_delete(&objects, loose, false, NULL, NULL));
    host_expect("  and is gone", !gui_gdi_find(&objects, loose, &object));
    host_expect("  so deleting it again fails",
                !gui_gdi_delete(&objects, loose, false, NULL, NULL));
    host_expect("NULL is refused", !gui_gdi_delete(&objects, 0, false, NULL, NULL));

    host_expect("deleting a selected pen succeeds",
                gui_gdi_delete(&objects, selected, true, NULL, NULL));
    host_expect("  and keeps it", gui_gdi_find(&objects, selected, &object));
    host_expect("once deselected it is deleted",
                gui_gdi_delete(&objects, selected, false, NULL, NULL));
    host_expect("  and is gone", !gui_gdi_find(&objects, selected, &object));
    host_expect_u32("nothing is left", gui_gdi_live(&objects), 0);
}

static void test_owner_and_reuse(void)
{
    GuiGdiObject object;

    gui_gdi_init(&objects);
    uint32_t mine = gui_gdi_create_brush(&objects, PID, RED);
    uint32_t theirs = gui_gdi_create_brush(&objects, OTHER_PID, RED);

    host_expect_u32("one process's objects go with it",
                    gui_gdi_release_owner(&objects, PID, NULL, NULL), 1);
    host_expect("  mine is gone", !gui_gdi_find(&objects, mine, &object));
    host_expect("  theirs is not", gui_gdi_find(&objects, theirs, &object));

    /* FIFO reuse: only a full cycle of the pool brings the first slot back. */
    for (uint32_t round = 0; round < GUI_GDI_CAPACITY; round++) {
        uint32_t handle = gui_gdi_create_brush(&objects, PID, RED);

        gui_gdi_delete(&objects, handle, false, NULL, NULL);
    }
    host_expect("a freed handle never names the slot's next object",
                !gui_gdi_find(&objects, mine, &object));
}

/* Every slot made and freed once, so the next object in each is at generation 1. */
static void cycle(void)
{
    for (uint32_t round = 0; round < GUI_GDI_CAPACITY; round++) {
        uint32_t handle = gui_gdi_create_brush(&objects, PID, RED);

        gui_gdi_delete(&objects, handle, false, NULL, NULL);
    }
}

/*
 * A handle cut to its low word, as TASKMAN hands its brush back, names its
 * slot's live object; a stale full handle names nothing, though its cut
 * names whatever lives in the slot now (ADR-091).
 */
static void test_cut_handles(void)
{
    GuiGdiObject object;
    uint32_t slot;

    gui_gdi_init(&objects);
    cycle();

    uint32_t brush = gui_gdi_create_brush(&objects, PID, GREEN);
    uint32_t cut = brush & 0xFFFFU;

    host_expect("a handle past generation 0 has a high word", (brush >> 16) != 0);
    host_expect("its cut names it", gui_gdi_find(&objects, cut, &object) &&
                                        object.handle == brush && object.color == GREEN);
    host_expect("  as the same slot", gui_gdi_slot(&objects, cut, &slot));
    host_expect("  and deletes it", gui_gdi_delete(&objects, cut, false, NULL, NULL) &&
                                        !gui_gdi_find(&objects, brush, &object) &&
                                        !gui_gdi_find(&objects, cut, &object));

    uint32_t stale = gui_gdi_create_brush(&objects, PID, RED);

    gui_gdi_delete(&objects, stale, false, NULL, NULL);
    cycle();

    uint32_t now = 0;

    for (uint32_t round = 0; round < GUI_GDI_CAPACITY && now == 0; round++) {
        uint32_t made = gui_gdi_create_brush(&objects, PID, GREEN);

        if ((made & 0xFFFFU) == (stale & 0xFFFFU)) {
            now = made;
        }
    }
    host_expect("the slot holds another object", now != 0 && now != stale);
    host_expect("  which the stale handle does not name", !gui_gdi_find(&objects, stale, &object));
    host_expect("  but its cut does",
                gui_gdi_find(&objects, stale & 0xFFFFU, &object) && object.handle == now);
}

/* A DC starts with Q14GDI's defaults, and knows what it has selected. */
static void test_dc_defaults(void)
{
    GuiDcs dcs;
    RECT clip = {0, 0, 10, 10};

    gui_dcs_init(&dcs);
    GuiDc *dc = gui_dc_create(&dcs, PID, 0x282, 0, 0, clip);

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

/*
 * A region is an object of its own kind, OBJ_REGION, naming the rectangles
 * the window system keeps for it; GetObjectA describes nothing of it.
 */
static void test_region_objects(void)
{
    uint8_t out[GUI_GDI_DESCRIPTION_SIZE];
    GuiGdiObject object;

    gui_gdi_init(&objects);

    uint32_t region = gui_gdi_create_region(&objects, PID, 7);

    host_expect("a region is made", region != 0);
    host_expect_u32("  OBJ_REGION", gui_gdi_object_type(&objects, region), GUI_OBJ_REGION);
    host_expect("  naming its rectangles", gui_gdi_find(&objects, region, &object) &&
                                               object.kind == GuiGdiRegion && object.region == 7);
    host_expect_u32("  GetObjectA says nothing of it", gui_gdi_describe(&objects, region, out), 0);
    host_expect("  and it is deleted as any object",
                gui_gdi_delete(&objects, region, false, NULL, NULL) &&
                    !gui_gdi_find(&objects, region, &object));
}

/*
 * Q36RGN savedc: two levels, the second popped by -1, a level not held
 * refused, 0 popping the first, nothing left after; and a state SaveDC
 * kept counts as selecting its objects until it is dropped.
 */
static void test_dc_saved(void)
{
    static GuiDcs dcs;
    RECT clip = {0, 0, 32, 32};
    uint32_t white = gui_gdi_stock(GUI_STOCK_WHITE_BRUSH);
    uint32_t gray = gui_gdi_stock(GUI_STOCK_GRAY_BRUSH);
    uint32_t black = gui_gdi_stock(GUI_STOCK_BLACK_BRUSH);

    gui_dcs_init(&dcs);
    GuiDc *dc = gui_dc_create(&dcs, PID, 0, 0, 0, clip);

    host_expect("a DC starts with R2_COPYPEN and no levels",
                dc != NULL && dc->rop2 == GUI_R2_COPYPEN && dc->saved_levels == 0);
    host_expect_u32("SaveDC answers level 1", gui_dc_save(&dcs, dc), 1);
    dc->text_color = GFX_RGB(1, 2, 3);
    dc->rop2 = 7;
    dc->mapping.x.window_origin = 3;
    dc->mapping.y.window_origin = 4;
    dc->brush = gray;
    host_expect_u32("  then 2", gui_dc_save(&dcs, dc), 2);
    dc->text_color = GFX_RGB(4, 5, 6);
    dc->rop2 = 6;
    dc->brush = black;
    dc->clip = (RECT) {1, 1, 2, 2};
    host_expect("a state kept counts as selecting its brush", gui_dc_selects(&dcs, gray));
    host_expect("-1 brings back the first set",
                gui_dc_restore(&dcs, dc, -1) && dc->text_color == GFX_RGB(1, 2, 3) &&
                    dc->rop2 == 7 && dc->mapping.x.window_origin == 3 && dc->brush == gray &&
                    dc->saved_levels == 1);
    host_expect("  and leaves a window DC's own clip", dc->clip.right == 2);
    host_expect("the state it replaced selects nothing", !gui_dc_selects(&dcs, black));
    host_expect("5 is refused", !gui_dc_restore(&dcs, dc, 5) && dc->saved_levels == 1);
    host_expect("0 pops the first", gui_dc_restore(&dcs, dc, 0) && dc->rop2 == GUI_R2_COPYPEN &&
                                        dc->mapping.x.window_origin == 0 && dc->brush == white &&
                                        dc->saved_levels == 0);
    host_expect("a dropped level selects nothing", !gui_dc_selects(&dcs, gray));
    host_expect("nothing is left", !gui_dc_restore(&dcs, dc, 1) && !gui_dc_restore(&dcs, dc, -1));

    gui_dc_save(&dcs, dc);
    gui_dc_free(&dcs, dc->hdc);
    host_expect("a freed DC's states go with it", !gui_dc_selects(&dcs, white));
}

static uint32_t dropped_clips;
static uint32_t dropped_metas;

static void count_dropped(void *context, const GuiDc *state)
{
    (void) context;
    dropped_clips += state->clip_region;
    dropped_metas += state->meta_region;
}

/*
 * Every DC state that goes is told of, so the regions it names can go with
 * it: the state RestoreDC replaces and the levels it drops, a freed DC and
 * its levels, a process's DCs. A level keeps the clip's name but never the
 * window system's region, which stays the DC's own.
 */
static void test_dc_dropped(void)
{
    static GuiDcs dcs;
    RECT clip = {0, 0, 32, 32};

    gui_dcs_init(&dcs);
    gui_dcs_set_dropped(&dcs, count_dropped, NULL);
    dropped_clips = 0;
    dropped_metas = 0;

    GuiDc *dc = gui_dc_create(&dcs, PID, 0x282, 0, 0, clip);

    host_expect("a DC starts with no regions", dc->clip_region == 0 && dc->meta_region == 0);
    dc->meta_region = 100;
    dc->clip_region = 1;
    gui_dc_save(&dcs, dc);
    gui_dc_saved_state(&dcs, dc->hdc, 1)->clip_region = 2;
    dc->clip_region = 3;
    gui_dc_save(&dcs, dc);
    gui_dc_saved_state(&dcs, dc->hdc, 2)->clip_region = 4;
    dc->clip_region = 5;
    host_expect("a level never keeps the window system's region",
                gui_dc_saved_state(&dcs, dc->hdc, 1)->meta_region == 0);
    host_expect("restoring the first level drops the live clip and the second level's",
                gui_dc_restore(&dcs, dc, 1) && dropped_clips == 5 + 4 && dropped_metas == 0 &&
                    dc->clip_region == 2 && dc->meta_region == 100);
    gui_dc_save(&dcs, dc);
    gui_dc_saved_state(&dcs, dc->hdc, 1)->clip_region = 6;
    gui_dc_free(&dcs, dc->hdc);
    host_expect("a freed DC drops itself and its level",
                dropped_clips == 9 + 2 + 6 && dropped_metas == 100);

    GuiDc *mine = gui_dc_create(&dcs, PID, 0x282, 0, 0, clip);

    mine->clip_region = 7;
    gui_dc_save(&dcs, mine);
    gui_dc_saved_state(&dcs, mine->hdc, 1)->clip_region = 8;
    gui_dc_release_owner(&dcs, PID);
    host_expect("a process's DCs and their levels are dropped at its end",
                dropped_clips == 17 + 7 + 8 && gui_dc_live(&dcs) == 0);
}

/* A window that is ten pixels further right each time it is asked where it is. */
static void place_dc(void *context, GuiDc *dc)
{
    uint32_t *times = context;

    (*times)++;
    dc->origin_x += 10;
}

/*
 * A window's DC is put where its window is each time it is looked up, one
 * that goes with no window never is, and RestoreDC brings no older place back.
 */
static void test_dc_placed(void)
{
    static GuiDcs dcs;
    RECT clip = {0, 0, 32, 32};
    uint32_t times = 0;

    gui_dcs_init(&dcs);

    GuiDc *window = gui_dc_create(&dcs, PID, 0x282, 0, 0, clip);
    GuiDc *screen = gui_dc_create(&dcs, PID, 0, 0, 0, clip);

    host_expect("a DC goes with no window until it is told", window->covers == GuiDcStays);
    window->covers = GuiDcClient;
    host_expect("with no one to place it, a window's DC stays",
                gui_dc_find(&dcs, window->hdc) == window && window->origin_x == 0);
    gui_dcs_set_place(&dcs, place_dc, &times);
    host_expect("the screen's DC stays",
                gui_dc_find(&dcs, screen->hdc) == screen && times == 0 && screen->origin_x == 0);
    host_expect("a window's is placed when it is looked up",
                gui_dc_find(&dcs, window->hdc) == window && times == 1 && window->origin_x == 10);
    (void) gui_dc_save(&dcs, window);
    (void) gui_dc_find(&dcs, window->hdc);
    host_expect("a restored DC is where it was before, not where it was saved",
                gui_dc_restore(&dcs, window, 1) && times == 2 && window->origin_x == 20 &&
                    window->covers == GuiDcClient);
    (void) gui_dc_save(&dcs, window);
    window->covers = GuiDcPart;
    host_expect("and it covers what it covered before, while it paints a part",
                gui_dc_restore(&dcs, window, 1) && window->covers == GuiDcPart);
}

/* Memory for the parts a table of DCs grows by, counted. */
static uint32_t rooms_held;

static void *dc_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    (void) old_bytes;
    (void) context;
    if (bytes == 0) {
        free(old);
        rooms_held--;
        return NULL;
    }
    host_expect("a part is a few frames", bytes <= GUI_DC_PART_BYTES);
    *size_out = GUI_DC_PART_BYTES;
    rooms_held++;

    return calloc(1, GUI_DC_PART_BYTES);
}

/*
 * As many DCs as a program asks for, where there is memory: each with a
 * handle of its own that finds it; and levels kept past any fixed number, in
 * the same memory, which all goes back.
 */
static void test_dc_many(void)
{
    enum
    {
        Many = 700,
        Levels = 150
    };
    static GuiDcs dcs;
    static uint32_t handles[Many];
    RECT clip = {0, 0, 32, 32};

    gui_dcs_init(&dcs);
    for (uint32_t i = 0; i < GUI_DC_FIRST; i++) {
        host_expect("room for the first", gui_dc_create(&dcs, PID, 0, 0, 0, clip) != NULL);
    }
    host_expect("with no memory to grow by, no more",
                gui_dc_create(&dcs, PID, 0, 0, 0, clip) == NULL);
    gui_dc_release_owner(&dcs, PID);

    gui_dcs_init(&dcs);
    gui_dcs_grow_by(&dcs, dc_room, NULL);
    rooms_held = 0;
    for (uint32_t i = 0; i < Many; i++) {
        GuiDc *dc = gui_dc_create(&dcs, i % 2U == 0 ? PID : OTHER_PID, i, 0, 0, clip);

        host_expect("one more DC", dc != NULL);
        handles[i] = dc->hdc;
        dc->position_x = (int32_t) i;
        host_expect("  its handle tagged as an HDC", (dc->hdc & 3U) == 1U);
    }
    host_expect_u32("all held", gui_dc_live(&dcs), Many);
    host_expect_u32("  in as few parts as hold them", rooms_held,
                    (Many - GUI_DC_FIRST + GUI_DC_PART - 1U) / GUI_DC_PART);
    for (uint32_t i = 0; i < Many; i++) {
        GuiDc *dc = gui_dc_find(&dcs, handles[i]);

        host_expect("found by its handle",
                    dc != NULL && dc->hwnd == i && dc->position_x == (int32_t) i);
    }

    GuiDc *last = gui_dc_find(&dcs, handles[Many - 1]);

    last->brush = gui_gdi_stock(GUI_STOCK_GRAY_BRUSH);
    host_expect("the last DC's brush is selected",
                gui_dc_selects(&dcs, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH)));
    for (int32_t level = 1; level <= Levels; level++) {
        last->position_y = level;
        host_expect_u32("a level more", gui_dc_save(&dcs, last), (uint32_t) level);
    }
    last->brush = gui_gdi_stock(GUI_STOCK_WHITE_BRUSH);
    host_expect("a level selects what it had",
                gui_dc_selects(&dcs, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH)));
    host_expect("a level is read by its number",
                gui_dc_saved_state(&dcs, last->hdc, 77)->position_y == 77 &&
                    gui_dc_saved_state(&dcs, last->hdc, Levels)->position_y == Levels &&
                    gui_dc_saved_state(&dcs, last->hdc, Levels + 1) == NULL &&
                    gui_dc_saved_state(&dcs, last->hdc, 0) == NULL);
    host_expect("no handle finds a level", gui_dc_find(&dcs, last->saved) == NULL);
    host_expect("a level in the middle comes back", gui_dc_restore(&dcs, last, 77) &&
                                                        last->position_y == 77 &&
                                                        last->saved_levels == 76);
    host_expect("  and the one before it",
                gui_dc_restore(&dcs, last, -1) && last->position_y == 76);
    host_expect_u32("  those past them gone", gui_dc_live(&dcs), Many + 75);

    host_expect_u32("a process's end takes its DCs and their levels",
                    gui_dc_release_owner(&dcs, OTHER_PID), Many / 2 + 75);
    for (uint32_t i = 0; i < Many; i++) {
        host_expect("  and no other's", (gui_dc_find(&dcs, handles[i]) != NULL) == (i % 2U == 0));
    }
    for (uint32_t i = 0; i < Many; i += 2U) {
        host_expect("freed", gui_dc_free(&dcs, handles[i]));
    }
    host_expect_u32("nothing is held", gui_dc_live(&dcs), 0);
    host_expect_u32("  nor any memory", rooms_held, 0);
}

/* Q36RGN origin: device = logical - window origin + viewport origin, and back. */
static void test_dc_mapping(void)
{
    static GuiDcs dcs;
    RECT clip = {0, 0, 32, 32};

    gui_dcs_init(&dcs);
    GuiDc *dc = gui_dc_create(&dcs, PID, 0x282, 100, 50, clip);

    dc->mapping.x.window_origin = 4;
    dc->mapping.y.window_origin = 4;
    dc->mapping.x.viewport_origin = 10;
    dc->mapping.y.viewport_origin = 6;
    host_expect("a DC that only moves does not scale", !gui_dc_scales(dc));
    host_expect("logical 0,0 is device 6,2",
                gui_dc_device_x(dc, 0) == 6 && gui_dc_device_y(dc, 0) == 2);
    host_expect("device 10,6 is logical 4,4",
                gui_dc_logical_x(dc, 10) == 4 && gui_dc_logical_y(dc, 6) == 4);
    host_expect("on the screen, past the DC's origin",
                gui_dc_screen_x(dc, 0) == 106 && gui_dc_screen_y(dc, 0) == 52);

    RECT logical = {0, 0, 4, 4};
    RECT screen = gui_dc_screen_rect(dc, logical);
    RECT back = gui_dc_logical_rect(dc, screen);

    host_expect("a rectangle there and back",
                screen.left == 106 && screen.bottom == 56 && back.left == 0 && back.bottom == 4);

    /* A pixel and a half to a unit of y, which rises: y 2 is row 27 of the DC and y 8 row 18. */
    dc->mapping.y = (GuiAxis) {0, 10, 30, -15};

    RECT area = gui_dc_screen_area(dc, (RECT) {4, 2, 10, 8});

    host_expect("a DC with an axis of other units scales", gui_dc_scales(dc));
    host_expect("  its other axis does not",
                gui_dc_device_width(dc, 4, 6) == 6 && gui_dc_device_width(dc, 5, 6) == 6);
    host_expect("  a height goes up the screen", gui_dc_device_height(dc, 2, 6) == -9);
    host_expect("  and an area has its sides in order",
                area.left == 110 && area.top == 68 && area.right == 116 && area.bottom == 77);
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
    host_expect("  of width 0 and white (Q100META selstock)",
                read_u32(out, 4) == 0 && read_u32(out, 12) == 0xFFFFFF);
    host_expect_u32("a brush is a LOGBRUSH",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_GRAY_BRUSH), out), 12);
    host_expect_u32("  of 808080", read_u32(out, 4), 0x808080);
    host_expect_u32(
        "NULL_BRUSH is BS_NULL",
        (gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_NULL_BRUSH), out), read_u32(out, 0)),
        1);
    host_expect_u32("the palette is its entry count in four bytes (Q52BMP2 objsize pal)",
                    gui_gdi_describe(&objects, gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE), out), 4);
    host_expect_u32("  of 20, the rest zero (Q34BMP palette obj=20)", read_u32(out, 0), 20);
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

static char font_trace[65536];

/* The number after "|name=" on the line that starts at @p line. */
static long trace_number(const char *line, const char *name)
{
    char key[16];
    const char *end = strchr(line, '\n');

    snprintf(key, sizeof(key), "|%s=", name);

    const char *at = strstr(line, key);

    return at != NULL && (end == NULL || at < end) ? strtol(at + strlen(key), NULL, 0) : -1;
}

/*
 * Every stock font's LOGFONTA as Q35FONT's stocklf lines read it on Windows
 * 95, from the trace itself: face, height, width, weight, italic, character
 * set, pitch and family.
 */
static void test_stock_fonts(void)
{
    static const struct
    {
        const char *name;
        uint32_t index;
    } stock[] = {
        {"oemfix", GUI_STOCK_OEM_FIXED_FONT},      {"ansifix", GUI_STOCK_ANSI_FIXED_FONT},
        {"ansivar", GUI_STOCK_ANSI_VAR_FONT},      {"system", GUI_STOCK_SYSTEM_FONT},
        {"devdef", GUI_STOCK_DEVICE_DEFAULT_FONT}, {"sysfix", GUI_STOCK_SYSTEM_FIXED_FONT},
        {"gui", GUI_STOCK_DEFAULT_GUI_FONT},
    };
    FILE *file = fopen(FONT_TRACE_PATH, "rb");
    size_t size = file != NULL ? fread(font_trace, 1, sizeof(font_trace) - 1, file) : 0;

    if (file != NULL) {
        fclose(file);
    }
    font_trace[size] = '\0';
    host_expect("Q35FONT's trace is read", size > 0 && size < sizeof(font_trace) - 1);

    gui_gdi_init(&objects);
    for (uint32_t index = 0; index < sizeof(stock) / sizeof(stock[0]); index++) {
        char key[32];
        uint8_t out[GUI_GDI_DESCRIPTION_SIZE];

        snprintf(key, sizeof(key), "|stocklf|f=%s|face=", stock[index].name);

        const char *line = strstr(font_trace, key);

        host_expect(stock[index].name, line != NULL);
        if (line == NULL) {
            continue;
        }

        const char *face = line + strlen(key);
        size_t face_length = strcspn(face, "|");

        memset(out, 0xEE, sizeof(out));
        host_expect_u32("  a LOGFONTA",
                        gui_gdi_describe(&objects, gui_gdi_stock(stock[index].index), out), 60);
        host_expect("  face",
                    memcmp(out + 28, face, face_length) == 0 && out[28 + face_length] == 0);
        host_expect_u32("  height", read_u32(out, 0), (uint32_t) trace_number(line, "h"));
        host_expect_u32("  width", read_u32(out, 4), (uint32_t) trace_number(line, "w"));
        host_expect_u32("  weight", read_u32(out, 16), (uint32_t) trace_number(line, "wt"));
        host_expect_u32("  italic", out[20], (uint32_t) trace_number(line, "it"));
        host_expect_u32("  character set", out[23], (uint32_t) trace_number(line, "cs"));
        host_expect_u32("  pitch and family", out[27], (uint32_t) trace_number(line, "pf"));
    }
}

static uint32_t read_u16(const uint8_t *in, uint32_t offset)
{
    return in[offset] | (in[offset + 1] << 8);
}

/* Q34BMP create, dibsec and caps: what GetObjectA and GetObjectType answer for bitmaps. */
static void test_bitmaps(void)
{
    uint8_t out[GUI_GDI_DESCRIPTION_SIZE];
    GuiGdiBitmapInfo device = {13, 7, 1, 24, GUI_BITMAP_TYPE_DEVICE, false, 0, 0, 0, 0, 0};
    GuiGdiBitmapInfo mono = {13, 7, 1, 1, 0, false, 0, 0, 0, 0, 0};
    GuiGdiBitmapInfo section = {8, 8, 1, 4, 0, true, 0x00560000U, -8, 4, 16, 0};

    gui_gdi_init(&objects);

    uint32_t handle = gui_gdi_create_bitmap(&objects, PID, &device);

    host_expect_u32("a bitmap is described in a DIBSECTION's room (Q52BMP2 objsize bmp)",
                    gui_gdi_describe(&objects, handle, out), 84);
    host_expect_u32("  of which only the BITMAP is filled in", read_u32(out, 24), 0);
    host_expect_u32("  bmType says it is the screen's", read_u32(out, 0), 21072);
    host_expect_u32("  13 pixels at 24 bits take 40 bytes", read_u32(out, 12), 40);
    host_expect_u32("  24 bits", read_u16(out, 18), 24);
    host_expect_u32("  and no bits pointer", read_u32(out, 20), 0);
    host_expect_u32("it is OBJ_BITMAP", gui_gdi_object_type(&objects, handle), GUI_OBJ_BITMAP);

    handle = gui_gdi_create_bitmap(&objects, PID, &mono);
    gui_gdi_describe(&objects, handle, out);
    host_expect("a mono one: type 0, 2 bytes a row",
                read_u32(out, 0) == 0 && read_u32(out, 12) == 2 && read_u16(out, 18) == 1);

    handle = gui_gdi_create_bitmap(&objects, PID, &section);
    host_expect_u32("a DIB section is a DIBSECTION", gui_gdi_describe(&objects, handle, out), 84);
    host_expect_u32("  its rows are DWORDs", read_u32(out, 12), 4);
    host_expect_u32("  its height is positive in the BITMAP", read_u32(out, 8), 8);
    host_expect_u32("  bmBits is its memory", read_u32(out, 20), 0x00560000U);
    host_expect_u32("  biHeight is the DIB's own", read_u32(out, 32), (uint32_t) -8);
    host_expect_u32("  biSizeImage is filled in", read_u32(out, 44), 32);
    host_expect_u32("  biClrUsed is the table's size", read_u32(out, 56), 16);
    host_expect_u32("  no bit fields", read_u32(out, 64), 0);

    GuiGdiBitmapInfo fields = {4, 1, 1, 16, 0, true, 0x00570000U, -1, 16, 0, GfxFields565};
    uint32_t sixteen = gui_gdi_create_bitmap(&objects, PID, &fields);

    host_expect_u32("a 5-6-5 section is a DIBSECTION", gui_gdi_describe(&objects, sixteen, out),
                    84);
    host_expect_u32("  its header says BI_BITFIELDS", read_u32(out, 40), 3);
    host_expect("  with its masks (Q52BMP2 fields 565)", read_u32(out, 64) == 0xF800U &&
                                                             read_u32(out, 68) == 0x07E0U &&
                                                             read_u32(out, 72) == 0x001FU);

    host_expect_u32("the default bitmap is described",
                    gui_gdi_describe(&objects, GUI_DEFAULT_BITMAP, out), 84);
    host_expect("  as 1x1 mono", read_u32(out, 4) == 1 && read_u32(out, 8) == 1 &&
                                     read_u32(out, 12) == 2 && read_u16(out, 18) == 1);
    host_expect("  and deleting it changes nothing",
                gui_gdi_delete(&objects, GUI_DEFAULT_BITMAP, false, NULL, NULL) &&
                    gui_gdi_object_type(&objects, GUI_DEFAULT_BITMAP) == GUI_OBJ_BITMAP);

    uint32_t palette = gui_gdi_create_palette(&objects, PID, 20);

    host_expect_u32("a palette is described by its count", gui_gdi_describe(&objects, palette, out),
                    4);
    host_expect_u32("  of 20", read_u16(out, 0), 20);
    host_expect_u32("  and is OBJ_PAL", gui_gdi_object_type(&objects, palette), GUI_OBJ_PAL);
    host_expect_u32("the default palette's ninth colour is 0xC0DCC0", gui_gdi_default_palette()[8],
                    GFX_RGB(0xC0, 0xDC, 0xC0));
    host_expect_u32("a pen is OBJ_PEN",
                    gui_gdi_object_type(&objects, gui_gdi_stock(GUI_STOCK_BLACK_PEN)), GUI_OBJ_PEN);
    host_expect_u32("a brush is OBJ_BRUSH",
                    gui_gdi_object_type(&objects, gui_gdi_stock(GUI_STOCK_BLACK_BRUSH)),
                    GUI_OBJ_BRUSH);
    host_expect_u32("nothing is 0", gui_gdi_object_type(&objects, 0x12345), 0);
}

static uint32_t freed_count;
static uint32_t freed_slots;

static void count_freed(void *context, const GuiGdiObject *object, uint32_t slot)
{
    (void) context;
    (void) object;
    freed_count++;
    freed_slots |= 1U << (slot & 31U);
}

static void test_brushes(void)
{
    uint8_t out[GUI_GDI_DESCRIPTION_SIZE];
    GuiGdiBitmapInfo copy = {8, 8, 1, 24, GUI_BITMAP_TYPE_DEVICE, false, 0, 0, 0, 0, 0};

    gui_gdi_init(&objects);

    uint32_t hatch = gui_gdi_create_hatch_brush(&objects, PID, 5, RED);

    host_expect("a hatch brush is made", hatch != 0);
    gui_gdi_describe(&objects, hatch, out);
    host_expect("  as BS_HATCHED, HS_DIAGCROSS, red", read_u32(out, 0) == GUI_BS_HATCHED &&
                                                          read_u32(out, 4) == 0x0000FFU &&
                                                          read_u32(out, 8) == 5);
    host_expect_u32("no hatch style 6", gui_gdi_create_hatch_brush(&objects, PID, 6, RED), 0);

    uint32_t bitmap = gui_gdi_create_bitmap(&objects, PID, &copy);
    uint32_t pattern = gui_gdi_create_pattern_brush(&objects, PID, bitmap, GUI_BS_PATTERN);

    gui_gdi_describe(&objects, pattern, out);
    host_expect("a pattern brush is BS_PATTERN naming its bitmap",
                read_u32(out, 0) == GUI_BS_PATTERN && read_u32(out, 8) == bitmap);

    freed_count = 0;
    freed_slots = 0;
    host_expect("deleting the brush succeeds",
                gui_gdi_delete(&objects, pattern, false, count_freed, NULL));
    host_expect_u32("  and frees its bitmap copy with it", freed_count, 2);
    host_expect_u32("  which is gone", gui_gdi_object_type(&objects, bitmap), 0);

    bitmap = gui_gdi_create_bitmap(&objects, PID, &copy);
    pattern = gui_gdi_create_pattern_brush(&objects, PID, bitmap, GUI_BS_DIBPATTERN);
    gui_gdi_describe(&objects, pattern, out);
    host_expect("a DIB's brush is BS_DIBPATTERN and names no bitmap (Q113GDI packed)",
                read_u32(out, 0) == GUI_BS_DIBPATTERN && read_u32(out, 4) == 0 &&
                    read_u32(out, 8) == 0);
    freed_count = 0;
    gui_gdi_delete(&objects, pattern, false, count_freed, NULL);
    host_expect_u32("  and takes its copy with it too", freed_count, 2);

    uint32_t hollow = gui_gdi_create_styled_brush(&objects, PID, GUI_BS_NULL, RED, 5);
    GuiGdiObject found;

    gui_gdi_describe(&objects, hollow, out);
    host_expect("a hollow brush reads back its colour and hatch (Q113GDI hollow)",
                read_u32(out, 0) == GUI_BS_NULL && read_u32(out, 4) == 0x0000FFU &&
                    read_u32(out, 8) == 5);
    host_expect("  and draws nothing", gui_gdi_find(&objects, hollow, &found) && !found.visible);
    gui_gdi_delete(&objects, hollow, false, count_freed, NULL);

    freed_count = 0;
    gui_gdi_create_bitmap(&objects, PID, &copy);
    gui_gdi_create_bitmap(&objects, OTHER_PID, &copy);
    host_expect_u32("a process's end frees its bitmaps",
                    gui_gdi_release_owner(&objects, PID, count_freed, NULL), 2);
    host_expect_u32("  telling of each", freed_count, 2);
}

/* Q34BMP caps and limits: a memory DC's own bitmap, and one bitmap in one DC. */
static void test_memory_dc(void)
{
    GuiDcs dcs;

    gui_dcs_init(&dcs);
    gui_gdi_init(&objects);

    GuiDc *one = gui_dc_create_memory(&dcs, PID);
    GuiDc *two = gui_dc_create_memory(&dcs, PID);

    host_expect("memory DCs are made", one != NULL && two != NULL && one->memory);
    host_expect("  both with the one default bitmap",
                one->bitmap == GUI_DEFAULT_BITMAP && two->bitmap == GUI_DEFAULT_BITMAP);
    host_expect("  which draws 1x1", one->clip.right == 1 && one->clip.bottom == 1);
    host_expect_u32("  stretching BLACKONWHITE", one->stretch_mode, 1);

    GuiGdiBitmapInfo mono = {4, 4, 1, 1, 0, false, 0, 0, 0, 0, 0};
    uint32_t bitmap = gui_gdi_create_bitmap(&objects, PID, &mono);

    one->bitmap = bitmap;
    host_expect("a selected bitmap is selected", gui_dc_selects(&dcs, bitmap));
    host_expect("  by that DC", gui_dc_selecting_bitmap(&dcs, bitmap) == one);
    host_expect("  and the other is not", gui_dc_selecting_bitmap(&dcs, GUI_DEFAULT_BITMAP) == two);
    one->bitmap = GUI_DEFAULT_BITMAP;
    host_expect("once deselected, nothing selects it", !gui_dc_selects(&dcs, bitmap));

    GuiDc *window = gui_dc_create(&dcs, PID, 0x282, 0, 0, one->clip);

    host_expect("a window DC is no memory DC", window != NULL && !window->memory);
}

/* A metafile DC and a metafile: their types, their records kept, nothing to describe. */
static void test_metafiles(void)
{
    GuiGdiObject object;
    GuiGdiMetafileInfo records = {.block = 0x1234, .size = 18, .largest = 3};
    uint8_t described[GUI_GDI_DESCRIPTION_SIZE];

    gui_gdi_init(&objects);
    uint32_t recording = gui_gdi_create_metafile(&objects, PID, false, records);
    uint32_t closed = gui_gdi_create_metafile(&objects, PID, true, records);

    host_expect("a metafile DC has a handle", recording != 0 && closed != 0 && recording != closed);
    host_expect_u32("  OBJ_METADC", gui_gdi_object_type(&objects, recording), GUI_OBJ_METADC);
    host_expect_u32("a metafile is OBJ_METAFILE", gui_gdi_object_type(&objects, closed),
                    GUI_OBJ_METAFILE);
    host_expect("its records are kept",
                gui_gdi_find(&objects, closed, &object) && object.metafile.block == 0x1234 &&
                    object.metafile.size == 18 && object.metafile.largest == 3);
    host_expect_u32("  nothing describes it", gui_gdi_describe(&objects, closed, described), 0);
    host_expect("its owner gets it by its kind",
                gui_gdi_get_owned(&objects, closed, GuiGdiMetafile, PID) != NULL);
    host_expect("  another process does not",
                gui_gdi_get_owned(&objects, closed, GuiGdiMetafile, OTHER_PID) == NULL);
    host_expect("  nor is a metafile DC a metafile",
                gui_gdi_get_owned(&objects, recording, GuiGdiMetafile, PID) == NULL);
    host_expect_u32("both go with their process", gui_gdi_release_owner(&objects, PID, NULL, NULL),
                    2);
}

/* A walk of one kind of a process's objects: the metafile DCs a deleted font is looked for in. */
static void test_next_owned(void)
{
    GuiGdiMetafileInfo records = {.block = 0x1234, .size = 18, .largest = 3, .state = 0x5678};
    uint32_t cursor = 0;

    gui_gdi_init(&objects);
    uint32_t first = gui_gdi_create_metafile(&objects, PID, false, records);
    (void) gui_gdi_create_metafile(&objects, OTHER_PID, false, records);
    (void) gui_gdi_create_brush(&objects, PID, RED);
    (void) gui_gdi_create_metafile(&objects, PID, true, records);
    uint32_t second = gui_gdi_create_metafile(&objects, PID, false, records);

    const GuiGdiObject *found = gui_gdi_next_owned(&objects, &cursor, GuiGdiMetafileDc, PID);

    host_expect("the process's first metafile DC",
                found != NULL && found->handle == first && found->metafile.state == 0x5678);
    found = gui_gdi_next_owned(&objects, &cursor, GuiGdiMetafileDc, PID);
    host_expect("then its second, past another process's, a brush and a metafile",
                found != NULL && found->handle == second);
    host_expect("then none", gui_gdi_next_owned(&objects, &cursor, GuiGdiMetafileDc, PID) == NULL);
    (void) gui_gdi_release_owner(&objects, PID, NULL, NULL);
    (void) gui_gdi_release_owner(&objects, OTHER_PID, NULL, NULL);
}

void test_gui_gdi(void)
{
    test_stock();
    test_create();
    test_delete();
    test_owner_and_reuse();
    test_cut_handles();
    test_dc_defaults();
    test_region_objects();
    test_dc_saved();
    test_dc_dropped();
    test_dc_placed();
    test_dc_many();
    test_dc_mapping();
    test_describe();
    test_stock_fonts();
    test_bitmaps();
    test_brushes();
    test_memory_dc();
    test_metafiles();
    test_next_owned();
}
