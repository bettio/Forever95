/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "address_space.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_path.h"
#include "gui_rgn.h"
#include "paging.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/*
 * A DC's path (ADR-814). From BeginPath to EndPath, lines, polygons and
 * curves add their points to it and draw nothing; what Windows 95 leaves out
 * of a path, a Rectangle, an Ellipse or a RoundRect, is not drawn either
 * (Q119PTH figures). Text is drawn as ever here, which is not Windows 95's
 * way, and so are blits: nothing that draws with them looks for a path.
 *
 * The path lies in physical memory of its own, named in the DC, twice as
 * large each time it fills up. It goes when it is used, when another begins
 * and with its DC.
 */

#define PATH_BYTES_FIRST PHYS_FRAME_SIZE

static GuiPath *path_of(const GuiDc *dc)
{
    return dc != NULL && dc->path != 0 ? phys_to_virt(dc->path) : NULL;
}

static GuiPath *take_block(uint32_t bytes, uint32_t *base_out)
{
    PhysRange range;

    if (phys_allocate_aligned_range(paging_kernel_space()->allocator, bytes, PHYS_FRAME_SIZE,
                                    &range) != PhysOk) {
        return NULL;
    }
    *base_out = (uint32_t) range.base;

    return phys_to_virt(*base_out);
}

void gdi32_path_release(uint32_t path)
{
    if (path != 0) {
        const GuiPath *block = phys_to_virt(path);
        PhysRange range = {path, block->bytes};

        (void) phys_release_range(paging_kernel_space()->allocator, range);
    }
}

static void forget(GuiDc *dc)
{
    gdi32_path_release(dc->path);
    dc->path = 0;
}

bool gdi32_path_open(const GuiDc *dc)
{
    const GuiPath *path = path_of(dc);

    return path != NULL && path->open;
}

bool gdi32_path_add(GuiDc *dc, const GfxPoint *points, uint32_t count, gui_path_join_t join)
{
    GuiPath *path = path_of(dc);

    while (!gui_path_add(path, points, count, dc->origin_x, dc->origin_y, join)) {
        uint32_t bytes = path->bytes * 2U;
        uint32_t base;
        GuiPath *larger = take_block(bytes, &base);

        if (larger == NULL) {
            return false;
        }
        gui_path_move(larger, bytes, path);
        gdi32_path_release(dc->path);
        dc->path = base;
        path = larger;
    }

    return true;
}

void gdi32_path_moved(const GuiDc *dc)
{
    GuiPath *path = path_of(dc);

    if (path != NULL) {
        path->goes_on = false;
    }
}

/* BeginPath with a path open is no error (Q119PTH begin again), and starts an empty one. */
BOOL WINAPI g32_BeginPath(DWORD hdc)
{
    GuiCall call;
    BOOL begun = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        uint32_t base;
        GuiPath *path = take_block(PATH_BYTES_FIRST, &base);

        if (path != NULL) {
            gui_path_init(path, PATH_BYTES_FIRST);
            forget(dc);
            dc->path = base;
            begun = TRUE;
        }
    }

    gui_gateway_leave(&call);

    return begun;
}

/* FALSE with no path open, the last error left alone (Q119PTH end first, end again). */
BOOL WINAPI g32_EndPath(DWORD hdc)
{
    GuiCall call;
    BOOL ended = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiPath *path = path_of(gdi32_own_dc(&call, hdc));

    if (path != NULL && path->open) {
        path->open = false;
        ended = TRUE;
    }

    gui_gateway_leave(&call);

    return ended;
}

/*
 * The ended path replaced by the outline of what the DC's pen would draw along
 * it. A pen of width 0 has none: FALSE, and the path stays as it was. An
 * empty path stays empty, whatever the pen, and that is TRUE (Q119PTH wide0).
 * A pen that draws nothing is taken for one of width 0 (PROVISIONAL).
 */
BOOL WINAPI g32_WidenPath(DWORD hdc)
{
    GuiCall call;
    BOOL widened = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GuiPath *path = path_of(dc);

    if (path != NULL && !path->open) {
        uint32_t width = gdi32_pen_width(dc);
        uint32_t bytes = path->bytes;

        widened = path->count == 0 ? TRUE : FALSE;
        while (!widened && width != 0) {
            uint32_t base;
            GuiPath *wide = take_block(bytes, &base);

            if (wide == NULL) {
                break;
            }
            gui_path_init(wide, bytes);
            if (gui_path_widen(path, width, wide)) {
                wide->open = false;
                forget(dc);
                dc->path = base;
                widened = TRUE;
            } else {
                gdi32_path_release(base);
                bytes *= 2U;
            }
        }
    }

    gui_gateway_leave(&call);

    return widened;
}

/*
 * What the DC's ended path fills, by its polygon fill mode, every figure
 * closed, in device coordinates: a figure of one line fills nothing, and that
 * is an empty region. An open one stays, and it, none and an empty one answer
 * NULL, the last error left alone (Q119PTH). The path is gone once it has been
 * used, and one of more points than a polygon may have answers NULL too
 * (PROVISIONAL, both).
 */
DWORD WINAPI g32_PathToRegion(DWORD hdc)
{
    GuiCall call;
    DWORD region = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    const GuiPath *path = path_of(dc);

    if (path != NULL && !path->open) {
        region = gdi32_region_of_path(&call, path, dc->poly_fill_mode == GUI_WINDING);
        forget(dc);
    }

    gui_gateway_leave(&call);

    return region;
}

/*
 * The clip combined with what the ended path fills, as ExtSelectClipRgn
 * combines a region. With nothing in the path the clip stays as it was and
 * the answer is FALSE, the last error left alone (Q100GCLP).
 */
BOOL WINAPI g32_SelectClipPath(DWORD hdc, LONG iMode)
{
    DWORD region = g32_PathToRegion(hdc);
    BOOL clipped = FALSE;

    if (region != 0) {
        clipped = g32_ExtSelectClipRgn(hdc, region, iMode) != (LONG) GUI_RGN_ERROR;
        (void) g32_DeleteObject(region);
    }

    return clipped;
}
