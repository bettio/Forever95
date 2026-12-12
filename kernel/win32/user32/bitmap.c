/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "address_space.h"
#include "bitmap.h"
#include "gui_gdi.h"
#include "gui_obm.h"
#include "irq.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "user32_internal.h"

/*
 * Every bitmap's pixels are XRGB words in physical memory, one range per
 * GDI object slot, whatever depth the bitmap declares (ADR-139): drawing
 * code sees a surface, and the declared depth is applied when something is
 * drawn into it. A DIB section keeps its colour table after its pixels, and
 * the bits its program reads and writes in its owner's memory (ADR-141).
 */

#define TABLE_BYTES (GFX_DIB_TABLE_MAX * sizeof(GfxColor))

/* A bitmap bigger than this is refused (PROVISIONAL: 1024x1024 at 32 bits and more). */
#define BITMAP_BYTES_MAX (8U * 1024U * 1024U)

/* A DIB section's rows go through this buffer; wider ones are not mirrored (PROVISIONAL). */
#define ROW_BYTES 8192U

#define PAGE_SIZE 4096U

typedef struct BitmapPixels
{
    bool held;
    uint32_t owner_pid;
    PhysAllocator *allocator;
    PhysRange range;
    /*
     * A DIB section's: whether its bytes are to be read in whole at the next
     * read-in, and its owner's space's changes when they last were (ADR-253).
     */
    bool stale;
    uint32_t changes;
} BitmapPixels;

/* One per GDI slot, taken at boot with the desktop's tables. */
static BitmapPixels *stores;

bool user32_bitmap_stores_boot(PhysAllocator *allocator)
{
    stores = user32_take_zeroed(allocator, GUI_GDI_CAPACITY * sizeof(*stores));

    return stores != NULL;
}

/* The default bitmap's one pixel, black. */
static uint32_t default_pixel;

static uint8_t row_buffer[ROW_BYTES];

/* One bit a page of a section's bytes, as vm_dirty_pages fills it; a page past it counts as dirty.
 */
#define DIRTY_MAP_PAGES (BITMAP_BYTES_MAX / PAGE_SIZE + 2U)

static uint8_t dirty_map[(DIRTY_MAP_PAGES + 7U) / 8U];

/* The bitmap a call holds, and whether its bytes were read in since it took hold. */
static uint32_t held_bitmap;
static bool held_read;

/* What user32_dc_surface answers for a memory DC, valid until the next call. */
static GfxSurface dc_surface;

static User32SectionStats section_stats;

const User32SectionStats *user32_section_stats(void)
{
    return &section_stats;
}

void user32_section_stats_reset(void)
{
    memset(&section_stats, 0, sizeof(section_stats));
}

static bool bitmap_of(uint32_t bitmap, GuiGdiObject *object_out)
{
    return gui_gdi_find(&user32_desktop()->gdi, bitmap, object_out) &&
           object_out->kind == GuiGdiBitmap;
}

static BitmapPixels *store_of(uint32_t bitmap)
{
    uint32_t slot;

    if (!gui_gdi_slot(&user32_desktop()->gdi, bitmap, &slot) || !stores[slot].held) {
        return NULL;
    }

    return &stores[slot];
}

uint32_t user32_bitmap_create(uint32_t pid, const GuiGdiBitmapInfo *info)
{
    User32Desktop *state = user32_desktop();
    VmSpace *space = process_space();
    uint64_t pixels = (uint64_t) info->width * info->height * GFX_BYTES_PER_PIXEL;
    uint64_t bytes = pixels + (info->section ? TABLE_BYTES : 0U);
    uint32_t slot;

    if (space == NULL || info->width == 0 || info->height == 0 || bytes > BITMAP_BYTES_MAX) {
        return 0;
    }

    uint32_t handle = gui_gdi_create_bitmap(&state->gdi, pid, info);

    if (handle == 0 || !gui_gdi_slot(&state->gdi, handle, &slot)) {
        return 0;
    }

    BitmapPixels *store = &stores[slot];

    if (phys_allocate_aligned_range(space->allocator, (uint32_t) bytes, PHYS_FRAME_SIZE,
                                    &store->range) != PhysOk) {
        gui_gdi_delete(&state->gdi, handle, false, NULL, NULL);
        return 0;
    }
    store->held = true;
    store->owner_pid = pid;
    store->allocator = space->allocator;
    /*
     * A section's bytes start zeroed, as its pixels do: black at 16 bits and
     * more, but its table's first colour at 8 or fewer, so those are read in.
     */
    store->stale = info->section && info->section_bpp <= 8U;
    store->changes = info->section ? process_address_space()->changes : 0U;

    irq_window_enter();
    memset(phys_to_virt(store->range.base), 0, (size_t) bytes);
    irq_window_leave();

    return handle;
}

bool user32_bitmap_surface(uint32_t bitmap, GfxSurface *surface_out)
{
    GuiGdiObject object;
    void *pixels;

    if (bitmap == GUI_DEFAULT_BITMAP) {
        pixels = &default_pixel;
        object.bitmap.width = 1;
        object.bitmap.height = 1;
    } else {
        BitmapPixels *store = store_of(bitmap);

        if (store == NULL || !bitmap_of(bitmap, &object)) {
            return false;
        }
        pixels = phys_to_virt(store->range.base);
    }

    return gfx_surface_init(surface_out, pixels, object.bitmap.width, object.bitmap.height,
                            object.bitmap.width * GFX_BYTES_PER_PIXEL,
                            gfx_format_xrgb8888()) == GfxSurfaceOk;
}

GfxColor *user32_bitmap_table(uint32_t bitmap)
{
    GuiGdiObject object;
    BitmapPixels *store = store_of(bitmap);

    if (store == NULL || !bitmap_of(bitmap, &object) || !object.bitmap.section) {
        return NULL;
    }

    uint8_t *base = phys_to_virt(store->range.base);

    return (GfxColor *) (base +
                         (size_t) object.bitmap.width * object.bitmap.height * GFX_BYTES_PER_PIXEL);
}

/* How a bitmap's declared depth stores a colour: its colours are the only ones it keeps. */
static GfxColor settled(const GuiGdiBitmapInfo *info, const GfxColor *table, GfxColor color)
{
    uint32_t bits = info->section ? info->section_bpp : info->planes * info->bits;
    GfxColor own[GFX_DIB_TABLE_MAX];
    GfxRowFormat format = {bits, table, info->section_colors, info->section_fields};
    uint8_t row[4] = {0, 0, 0, 0};

    if (bits >= 24) {
        return color;
    }
    if (!info->section || table == NULL) {
        format.table = own;
        format.table_count = gfx_dib_default_table(bits, own);
    }
    gfx_row_write(row, 0, &format, color);

    return gfx_row_read(row, 0, &format);
}

/* Whether a row's bytes lie on a page dirty_map marks, counted from the page at first. */
static bool row_dirty(uint32_t first, uint32_t row, uint32_t stride)
{
    uint32_t last_page = (row + stride - 1U - first) / PAGE_SIZE;

    for (uint32_t page = (row - first) / PAGE_SIZE; page <= last_page; page++) {
        if (page >= DIRTY_MAP_PAGES || (dirty_map[page / 8U] & (1U << (page % 8U))) != 0) {
            return true;
        }
    }

    return false;
}

void user32_bitmap_stale(uint32_t bitmap)
{
    BitmapPixels *store = store_of(bitmap);

    if (store != NULL) {
        store->stale = true;
    }
}

/*
 * The program's bytes of a DIB section copied into its pixels: what it wrote
 * there itself shows from the next GDI call on (Q34BMP dibpx). Only its own
 * process can be read, through its own page tables (ADR-065). Only the rows
 * on pages it wrote since they were last read in or written back are read,
 * as its pages' dirty marks tell (ADR-253): a whole 640x480 picture took 37
 * ms under QEMU, at every call on it. Every row is read when the space's
 * pages may have lost their marks since, or the section is stale.
 */
void user32_bitmap_pull(uint32_t bitmap)
{
    GuiGdiObject object;
    GfxSurface surface;
    Win32Process *process = process_current();

    if (bitmap != 0 && bitmap == held_bitmap) {
        if (held_read) {
            return;
        }
        held_read = true;
    }

    if (!bitmap_of(bitmap, &object) || !object.bitmap.section || process == NULL ||
        store_of(bitmap)->owner_pid != process_id(process) ||
        !user32_bitmap_surface(bitmap, &surface)) {
        return;
    }

    const GuiGdiBitmapInfo *info = &object.bitmap;
    uint32_t stride = gfx_dib_stride(info->width, info->section_bpp);
    uint32_t size = stride * info->height;
    uint32_t first = info->section_bits & ~(PAGE_SIZE - 1U);
    GfxRowFormat format = {info->section_bpp, user32_bitmap_table(bitmap), info->section_colors,
                           info->section_fields};
    BitmapPixels *store = store_of(bitmap);
    AddressSpace *space = process_address_space();
    bool whole = store->stale || store->changes != space->changes;
    bool failed = false;

    /*
     * The marks read, the rows they name read, and the marks cleared, as one
     * step against the program's other threads: a page one of them wrote in
     * between would otherwise lose its mark unread (ADR-353).
     */
    scheduler_no_switch_enter();
    if (stride > ROW_BYTES || (!whole && vm_dirty_pages(&space->vm, info->section_bits, size,
                                                        dirty_map, DIRTY_MAP_PAGES) == 0)) {
        scheduler_no_switch_leave();
        return;
    }
    section_stats.reads++;
    irq_window_enter();
    for (uint32_t y = 0; y < info->height; y++) {
        uint32_t scan = info->section_height < 0 ? y : info->height - 1U - y;
        uint32_t row = info->section_bits + scan * stride;

        if (!whole && !row_dirty(first, row, stride)) {
            continue;
        }
        if (!process_copy_in(row_buffer, (const void *) (uintptr_t) row, stride)) {
            failed = true;
            break;
        }
        gfx_row_read_run(row_buffer, 0, info->width, &format, gfx_surface_row(&surface, y));
        section_stats.rows_read++;
    }
    vm_clear_dirty_range(&space->vm, info->section_bits, size);
    irq_window_leave();
    scheduler_no_switch_leave();
    store->stale = failed;
    store->changes = space->changes;
}

/*
 * Each read is the whole picture: a fill of all of a 640x480 DIB section
 * read it once a row, 480 times, and took about 20 s under QEMU, with
 * nothing else running.
 */
void user32_bitmap_hold(uint32_t bitmap)
{
    held_bitmap = bitmap;
    held_read = false;
}

void user32_bitmap_release(void)
{
    held_bitmap = 0;
    held_read = false;
}

/*
 * What was drawn into a bitmap made to keep its depth: a monochrome one
 * black and white, a DIB section's back in its owner's bytes. Only the rows
 * and columns drawn are written back, so an index the program chose for a
 * colour two entries share stays its own.
 */
void user32_bitmap_settle(uint32_t bitmap, GfxRect rect)
{
    GuiGdiObject object;
    GfxSurface surface;

    if (!bitmap_of(bitmap, &object) || !user32_bitmap_surface(bitmap, &surface)) {
        return;
    }
    rect = gfx_rect_intersect(rect, gfx_surface_bounds(&surface));
    if (gfx_rect_is_empty(rect)) {
        return;
    }

    const GuiGdiBitmapInfo *info = &object.bitmap;
    const GfxColor *table = user32_bitmap_table(bitmap);
    uint32_t depth = info->section ? info->section_bpp : info->planes * info->bits;

    /* At 24 bits and more every colour is kept as it is. */
    if (depth < 24) {
        irq_window_enter();
        for (int32_t y = rect.top; y < rect.bottom; y++) {
            uint32_t *row = gfx_surface_row(&surface, (uint32_t) y);

            for (int32_t x = rect.left; x < rect.right; x++) {
                row[x] = settled(info, table, row[x]);
            }
        }
        irq_window_leave();
    }

    Win32Process *process = process_current();

    if (!info->section || process == NULL || store_of(bitmap)->owner_pid != process_id(process)) {
        return;
    }

    uint32_t stride = gfx_dib_stride(info->width, info->section_bpp);
    GfxRowFormat format = {info->section_bpp, table, info->section_colors, info->section_fields};

    if (stride > ROW_BYTES) {
        return;
    }

    /*
     * The rows written, as their bytes lie: from the lowest scan to the
     * highest. A page of them the program wrote since the last read-in
     * (only a call that runs its code can let it) keeps the section stale:
     * what it wrote beside the drawing is not in the pixels yet.
     */
    uint32_t top_scan =
        info->section_height < 0 ? (uint32_t) rect.top : info->height - (uint32_t) rect.bottom;
    uint32_t written = info->section_bits + top_scan * stride;
    uint32_t written_size = (uint32_t) (rect.bottom - rect.top) * stride;
    AddressSpace *space = process_address_space();
    BitmapPixels *store = store_of(bitmap);

    /* One step as the read is, and for the same reason: each row is copied in and out whole. */
    scheduler_no_switch_enter();
    if (vm_dirty_pages(&space->vm, written, written_size, dirty_map, DIRTY_MAP_PAGES) != 0) {
        store->stale = true;
    }
    irq_window_enter();
    for (int32_t y = rect.top; y < rect.bottom; y++) {
        uint32_t scan = info->section_height < 0 ? (uint32_t) y : info->height - 1U - (uint32_t) y;
        void *bytes = (void *) (uintptr_t) (info->section_bits + scan * stride);

        if (!process_copy_in(row_buffer, bytes, stride)) {
            store->stale = true;
            break;
        }
        gfx_row_write_run(row_buffer, (uint32_t) rect.left, (uint32_t) (rect.right - rect.left),
                          &format, gfx_surface_row(&surface, (uint32_t) y) + rect.left);
        if (!process_copy_out(bytes, row_buffer, stride)) {
            store->stale = true;
            break;
        }
        section_stats.rows_written++;
    }
    /* The program's bytes now hold the pixels: what it writes next marks them again. */
    vm_clear_dirty_range(&space->vm, written, written_size);
    irq_window_leave();
    scheduler_no_switch_leave();
}

/*
 * A DIB section's bits: committed in its owner's memory, read and write,
 * and zeroed (Windows 95 left an earlier section's bytes there, Q34BMP
 * dibpx; nothing should depend on that).
 */
bool user32_bitmap_section_memory(uint32_t size, uint32_t *address_out)
{
    AddressSpace *space = process_address_space();
    uint32_t rounded = (size + PAGE_SIZE - 1U) & ~(PAGE_SIZE - 1U);
    uint32_t base;

    if (space == NULL || rounded == 0 ||
        address_space_reserve(space, 0, rounded, RegionReservation, PAGE_READWRITE, &base) !=
            RegionsOk) {
        return false;
    }

    irq_window_enter();
    regions_error_t error =
        address_space_commit(space, base, rounded, PAGE_READWRITE, VmPageWritable | VmPageUser);
    irq_window_leave();

    if (error != RegionsOk) {
        address_space_release(space, base);
        return false;
    }
    *address_out = base;

    return true;
}

/*
 * A bitmap object is gone: its pixels go with it. A DIB section deleted by
 * its own process gives its memory back too; at the end of a process that
 * memory goes with the address space.
 */
void user32_bitmap_freed(void *context, const GuiGdiObject *object, uint32_t slot)
{
    const uint32_t *deleting_pid = context;
    BitmapPixels *store = &stores[slot];

    if (object->kind != GuiGdiBitmap || !store->held) {
        return;
    }
    if (object->bitmap.section && deleting_pid != NULL && *deleting_pid == store->owner_pid) {
        AddressSpace *space = process_address_space();

        if (space != NULL) {
            address_space_release(space, object->bitmap.section_bits);
        }
    }
    phys_release_range(store->allocator, store->range);
    memset(store, 0, sizeof(*store));
}

/* A new bitmap of the caller's with one of the system's pictures drawn in it, or 0. */
uint32_t user32_system_bitmap(uint32_t pid, uint32_t id)
{
    GuiGdiBitmapInfo info;
    GfxSurface surface;
    bool mono;

    memset(&info, 0, sizeof(info));
    if (!gui_obm_shape(id, &info.width, &info.height, &mono)) {
        return 0;
    }
    info.planes = 1;
    info.bits = mono ? 1U : 32U;
    info.type = mono ? 0U : GUI_BITMAP_TYPE_DEVICE;

    uint32_t handle = user32_bitmap_create(pid, &info);

    if (handle != 0 && user32_bitmap_surface(handle, &surface)) {
        gui_obm_draw(&surface, id);
        user32_bitmap_settle(handle, gfx_surface_bounds(&surface));
    }

    return handle;
}

GfxSurface *user32_dc_surface(const GuiDc *dc)
{
    if (!dc->memory) {
        return user32_surface();
    }

    return user32_bitmap_surface(dc->bitmap, &dc_surface) ? &dc_surface : NULL;
}

void user32_dc_begin(const GuiDc *dc, const GuiRegion *region)
{
    if (!dc->memory) {
        user32_draw_begin(region);
        return;
    }
    user32_bitmap_pull(dc->bitmap);
}

void user32_dc_end(const GuiDc *dc, const GuiRegion *region, RECT drawn)
{
    if (!dc->memory) {
        user32_draw_end();
        return;
    }

    RECT bounds = gui_rect_intersect(gui_region_bounds(region), drawn);

    user32_bitmap_settle(dc->bitmap,
                         gfx_rect(bounds.left, bounds.top, bounds.right, bounds.bottom));
}

void user32_dc_read_begin(const GuiDc *dc, const GuiRegion *region)
{
    if (!dc->memory) {
        user32_read_begin(region);
        return;
    }
    user32_bitmap_pull(dc->bitmap);
}

void user32_dc_read_end(const GuiDc *dc)
{
    if (!dc->memory) {
        user32_draw_end();
    }
}

/* A scratch surface for one call: given back with user32_scratch_release before it returns. */
bool user32_scratch(uint32_t width, uint32_t height, PhysRange *range_out, GfxSurface *surface_out)
{
    VmSpace *space = process_space();
    uint64_t bytes = (uint64_t) width * height * GFX_BYTES_PER_PIXEL;

    if (space == NULL || width == 0 || height == 0 || bytes > BITMAP_BYTES_MAX ||
        phys_allocate_aligned_range(space->allocator, (uint32_t) bytes, PHYS_FRAME_SIZE,
                                    range_out) != PhysOk) {
        return false;
    }

    return gfx_surface_init(surface_out, phys_to_virt(range_out->base), width, height,
                            width * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888()) == GfxSurfaceOk;
}

void user32_scratch_release(PhysRange range)
{
    VmSpace *space = process_space();

    if (space != NULL) {
        phys_release_range(space->allocator, range);
    }
}
