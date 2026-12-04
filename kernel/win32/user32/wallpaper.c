/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop's wallpaper (ADR-254). SPI_SETDESKWALLPAPER reads a bitmap
 * file whole, as ExtractIconA reads one (ADR-200), and keeps the part of its
 * picture the screen can show in frames taken at boot; the desktop draws it
 * tiled or centred where no window covers it, and PaintDesktop into a DC.
 */

#include "user32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_paint.h"
#include "irq.h"
#include "kernel32.h"
#include "libk.h"
#include "load_set.h"
#include "process.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"

#define WALLPAPER_WIDTH 640U
#define WALLPAPER_HEIGHT 480U
#define PATH_BYTES 260U
#define DESKTOP_KEY "Control Panel\\Desktop"

#define FILE_HEADER_SIZE 14U
#define INFO_HEADER_SIZE 40U
#define BI_RGB 0U
#define SIDE_MAX 0x10000U

#define SPIF_UPDATEINIFILE 0x0001U

typedef struct
{
    uint32_t width;
    uint32_t rows;
    bool top_down;
    uint32_t stride;
    const uint8_t *bits;
    GfxRowFormat format;
} BitmapFile;

/* Taken at boot: a picture as big as the screen, whatever the file held. */
static uint32_t *pixels;
static GfxSurface picture;
static GuiWallpaper current;
static GfxColor table[GFX_DIB_TABLE_MAX];

bool user32_wallpaper_boot(PhysAllocator *allocator)
{
    pixels =
        user32_take_zeroed(allocator, WALLPAPER_WIDTH * WALLPAPER_HEIGHT * GFX_BYTES_PER_PIXEL);

    return pixels != NULL;
}

const GuiWallpaper *user32_wallpaper(void)
{
    return &current;
}

static uint32_t le16(const uint8_t *bytes)
{
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8);
}

static uint32_t le32(const uint8_t *bytes)
{
    return le16(bytes) | (le16(bytes + 2) << 16);
}

/*
 * A BI_RGB bitmap file at 1, 4, 8, 16, 24 or 32 bits, its table and rows
 * inside it (PROVISIONAL: RLE files and OS/2's smaller header are refused).
 */
static bool file_read(const uint8_t *bytes, uint32_t size, BitmapFile *out)
{
    if (size < FILE_HEADER_SIZE + INFO_HEADER_SIZE || bytes[0] != 'B' || bytes[1] != 'M') {
        return false;
    }

    uint32_t offset = le32(bytes + 10);
    uint32_t header = le32(bytes + 14);
    int32_t width = (int32_t) le32(bytes + 18);
    int32_t height = (int32_t) le32(bytes + 22);
    uint32_t bits = le16(bytes + 28);
    uint32_t used = le32(bytes + 46);

    if (header < INFO_HEADER_SIZE || header > size - FILE_HEADER_SIZE || width <= 0 ||
        height == 0 || (uint32_t) width > SIDE_MAX || le16(bytes + 26) != 1 ||
        le32(bytes + 30) != BI_RGB ||
        (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32)) {
        return false;
    }

    uint32_t rows = height < 0 ? 0U - (uint32_t) height : (uint32_t) height;
    uint32_t stride = gfx_dib_stride((uint32_t) width, bits);
    uint32_t colors = bits <= 8 ? (used != 0 ? used : 1U << bits) : 0;
    uint32_t table_at = FILE_HEADER_SIZE + header;

    if (rows > SIDE_MAX || colors > GFX_DIB_TABLE_MAX || offset > size ||
        (uint64_t) stride * rows > size - offset || table_at + colors * 4U > offset) {
        return false;
    }
    for (uint32_t index = 0; index < colors; index++) {
        const uint8_t *quad = bytes + table_at + index * 4U;

        table[index] = GFX_RGB(quad[2], quad[1], quad[0]);
    }

    out->width = (uint32_t) width;
    out->rows = rows;
    out->top_down = height < 0;
    out->stride = stride;
    out->bits = bytes + offset;
    out->format = (GfxRowFormat) {bits, table, colors, GfxFieldsNone};

    return true;
}

/*
 * The part of the file's picture the screen shows: its top left when it is
 * tiled, from its first tile on, its middle when it is centred.
 */
static void take_picture(const BitmapFile *file, bool tiled)
{
    uint32_t width = file->width < WALLPAPER_WIDTH ? file->width : WALLPAPER_WIDTH;
    uint32_t height = file->rows < WALLPAPER_HEIGHT ? file->rows : WALLPAPER_HEIGHT;
    uint32_t from_x = tiled ? 0 : (file->width - width) / 2U;
    uint32_t from_y = tiled ? 0 : (file->rows - height) / 2U;

    (void) gfx_surface_init(&picture, pixels, width, height, width * GFX_BYTES_PER_PIXEL,
                            gfx_format_xrgb8888());
    irq_window_enter();
    for (uint32_t y = 0; y < height; y++) {
        uint32_t row = from_y + y;
        uint32_t scan = file->top_down ? row : file->rows - 1U - row;

        gfx_row_read_run(file->bits + scan * file->stride, from_x, width, &file->format,
                         gfx_surface_row(&picture, y));
    }
    irq_window_leave();
}

/*
 * Whether HKEY_CURRENT_USER\Control Panel\Desktop's TileWallpaper asks for
 * tiles: "1" does, as Paint writes it before it sets its picture; anything
 * else, or nothing, centres (PROVISIONAL).
 */
static bool tile_asked(void)
{
    Registry *registry = registry_machine();
    RegistryValueView value;
    uint32_t key;
    bool tiled = false;

    if (registry_open(registry, REGISTRY_CURRENT_USER, DESKTOP_KEY, false, &key, NULL) !=
        RegistryOk) {
        return false;
    }
    if (registry_query(registry, key, "TileWallpaper", &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length >= 1) {
        tiled = value.data[0] == '1';
    }
    (void) registry_close(registry, key);

    return tiled;
}

/* SPIF_UPDATEINIFILE's: the path as the Desktop key's Wallpaper (PROVISIONAL: not WIN.INI's). */
static void keep_path(const char *path)
{
    Registry *registry = registry_machine();
    uint32_t key;

    if (registry_open(registry, REGISTRY_CURRENT_USER, DESKTOP_KEY, true, &key, NULL) !=
        RegistryOk) {
        return;
    }
    (void) registry_set(registry, key, "Wallpaper", REGISTRY_TYPE_SZ, (const uint8_t *) path,
                        (uint32_t) strlen(path) + 1U);
    (void) registry_close(registry, key);
    registry_keep_changed();
}

/*
 * SPI_SETDESKWALLPAPER (PROVISIONAL where no probe measured): "" or
 * "(None)" takes the wallpaper away; any other path names a bitmap file a
 * drive holds, read before the gateway, where nothing may wait. A file that
 * cannot be read as one answers FALSE and changes nothing.
 */
bool user32_set_wallpaper(const char *path_pointer, uint32_t flags)
{
    char path[PATH_BYTES];
    LoadSet *set = NULL;
    BitmapFile file;
    GuiCall call;

    if (path_pointer == NULL ||
        process_user_string(path, sizeof(path), path_pointer) != UserAccessOk) {
        return false;
    }

    bool none = path[0] == '\0' || libk_strcasecmp(path, "(None)") == 0;
    uint32_t size = 0;
    const uint8_t *bytes = none ? NULL : k32_program_file(path, &set, &size);

    if (!none && (bytes == NULL || !file_read(bytes, size, &file))) {
        if (set != NULL) {
            load_set_end(set);
        }
        return false;
    }

    bool tiled = tile_asked();

    gui_gateway_enter(&call, GuiOpSettings);

    if (none) {
        current.picture = NULL;
    } else {
        take_picture(&file, tiled);
        current.picture = &picture;
        current.tiled = tiled;
    }
    user32_paint_desktop((RECT) {0, 0, (int32_t) WALLPAPER_WIDTH, (int32_t) WALLPAPER_HEIGHT});

    gui_gateway_leave(&call);

    if (set != NULL) {
        load_set_end(set);
    }
    if ((flags & SPIF_UPDATEINIFILE) != 0) {
        keep_path(none ? "" : path);
    }

    return true;
}

/*
 * The desktop drawn where a window's DC can draw, its colour and its
 * wallpaper as the desktop itself lays them, from the screen's top left:
 * Explorer's desktop draws its background so (PROVISIONAL: a memory DC
 * draws nothing and answers FALSE).
 */
BOOL WINAPI u32_PaintDesktop(DWORD hdc)
{
    GuiCall call;
    BOOL painted = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface =
        dc != NULL && !dc->memory && !dc->information ? user32_dc_surface(dc) : NULL;
    GuiRegion visible;

    if (surface != NULL && user32_dc_visible(dc, dc->clip, &visible)) {
        RECT bounds = gui_region_bounds(&visible);
        User32Parts parts;
        const GuiRegion *part;

        user32_dc_drawing(dc, bounds);
        user32_dc_begin(dc, &visible);
        /*
         * Through the DC's own clip, as every drawing call: a paint DC's clip
         * box covers more than its update region when that is not one
         * rectangle, and the desktop laid over the whole box covered icons
         * SHELL.EXE's repaint did not draw again.
         */
        user32_parts_begin(&parts, dc, &visible);
        while ((part = user32_parts_next(&parts)) != NULL) {
            gui_paint_desktop(surface, part, user32_wallpaper());
        }
        user32_dc_end(dc, &visible, bounds);
        painted = TRUE;
    }

    gui_gateway_leave(&call);

    return painted;
}
