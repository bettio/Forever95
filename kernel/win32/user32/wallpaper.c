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
#include "gui_screen.h"
#include "irq.h"
#include "kernel32.h"
#include "libk.h"
#include "load_set.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

/* The frames taken at boot hold a picture as large as the boot's screen. */
#define WALLPAPER_BOOT_PIXELS ((uint32_t) GUI_SCREEN_BOOT_WIDTH * (uint32_t) GUI_SCREEN_BOOT_HEIGHT)
#define PATH_BYTES 260U
#define DESKTOP_KEY "Control Panel\\Desktop"

#define FILE_HEADER_SIZE 14U
#define CORE_HEADER_SIZE 12U
#define INFO_HEADER_SIZE 40U
#define BI_RGB 0U
#define BI_RLE8 1U
#define BI_RLE4 2U
#define SIDE_MAX 0x10000U

#define SPIF_UPDATEINIFILE 0x0001U
/* Eight numbers of three digits, their spaces and a terminator, with room to spare. */
#define PATTERN_TEXT_BYTES 64U

typedef struct
{
    uint32_t width;
    uint32_t rows;
    uint32_t stride;
    const uint8_t *bits;
    GfxRowFormat format;
} BitmapFile;

/* An RLE file's rows, decoded into frames of the caller's space for the call alone. */
typedef struct
{
    bool taken;
    PhysRange range;
} Unpacked;

/* Taken at boot: a picture as big as the screen, whatever the file held. */
static uint32_t *pixels;
/*
 * The frames taken at boot, and larger ones taken while the screen is larger
 * than they hold (ADR-405); a picture is taken up to the screen's size.
 */
static PhysAllocator *memory;
static uint32_t *boot_pixels;
static PhysRange grown;
static bool has_grown;
static uint32_t limit_width = GUI_SCREEN_BOOT_WIDTH;
static uint32_t limit_height = GUI_SCREEN_BOOT_HEIGHT;
/* The file of the picture shown, read again when the screen changes. */
static char shown_path[PATH_BYTES];
static GfxSurface picture;
static GuiWallpaper current;
static GfxColor table[GFX_DIB_TABLE_MAX];

bool user32_wallpaper_boot(PhysAllocator *allocator)
{
    memory = allocator;
    boot_pixels = user32_take_zeroed(allocator, WALLPAPER_BOOT_PIXELS * GFX_BYTES_PER_PIXEL);
    pixels = boot_pixels;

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

/* An RLE file's rows decoded, as BI_RGB holds them, into frames of the caller's space. */
static bool unpack(const uint8_t *stream, uint32_t stream_size, BitmapFile *file,
                   Unpacked *unpacked)
{
    VmSpace *space = process_space();
    uint32_t rows_size = file->stride * file->rows;
    bool decoded;

    if (space == NULL || phys_allocate_aligned_range(space->allocator, rows_size, PHYS_FRAME_SIZE,
                                                     &unpacked->range) != PhysOk) {
        return false;
    }
    unpacked->taken = true;

    uint8_t *rows = phys_to_virt(unpacked->range.base);

    irq_window_enter();
    memset(rows, 0, rows_size);
    decoded = gfx_rle_decode(stream, stream_size, file->format.bits, file->width, file->rows, rows,
                             file->stride);
    irq_window_leave();
    file->bits = rows;

    return decoded;
}

static void unpacked_end(Unpacked *unpacked)
{
    VmSpace *space = process_space();

    if (unpacked->taken && space != NULL) {
        (void) phys_release_range(space->allocator, unpacked->range);
    }
    unpacked->taken = false;
}

/*
 * A bitmap file's table and rows: with a BITMAPINFOHEADER at 1, 4, 8, 16,
 * 24 or 32 bits, BI_RGB, or RLE8 at 8 and RLE4 at 4, decoded into
 * @p unpacked; or with OS/2's 12-byte header and its three-byte table, all
 * shown as Windows 95 shows them (Q100WBAD os2, rle4 and rle8). A top-down
 * file is refused, as Windows 95 refused it before the desktop's next paint
 * brought it down (Q100WALL btop, on run 12's first try).
 */
static bool file_read(const uint8_t *bytes, uint32_t size, BitmapFile *out, Unpacked *unpacked)
{
    if (size < FILE_HEADER_SIZE + CORE_HEADER_SIZE || bytes[0] != 'B' || bytes[1] != 'M') {
        return false;
    }

    uint32_t offset = le32(bytes + 10);
    uint32_t header = le32(bytes + 14);
    bool core = header == CORE_HEADER_SIZE;
    uint32_t compression = BI_RGB;
    uint32_t used = 0;
    int32_t width;
    int32_t height;
    uint32_t planes;
    uint32_t bits;

    if (core) {
        width = (int32_t) le16(bytes + 18);
        height = (int32_t) le16(bytes + 20);
        planes = le16(bytes + 22);
        bits = le16(bytes + 24);
    } else {
        if (header < INFO_HEADER_SIZE || header > size - FILE_HEADER_SIZE) {
            return false;
        }
        width = (int32_t) le32(bytes + 18);
        height = (int32_t) le32(bytes + 22);
        planes = le16(bytes + 26);
        bits = le16(bytes + 28);
        compression = le32(bytes + 30);
        used = le32(bytes + 46);
    }

    bool packed = (compression == BI_RLE8 && bits == 8) || (compression == BI_RLE4 && bits == 4);

    if (width <= 0 || height <= 0 || (uint32_t) width > SIDE_MAX || (uint32_t) height > SIDE_MAX ||
        planes != 1 || (compression != BI_RGB && !packed) ||
        (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32)) {
        return false;
    }

    uint32_t rows = (uint32_t) height;
    uint32_t stride = gfx_dib_stride((uint32_t) width, bits);
    uint32_t entry = core ? 3U : 4U;
    uint32_t colors = bits <= 8 ? (used != 0 ? used : 1U << bits) : 0;
    uint32_t table_at = FILE_HEADER_SIZE + header;
    uint64_t rows_size = (uint64_t) stride * rows;

    if (colors > GFX_DIB_TABLE_MAX || offset > size || table_at + colors * entry > offset ||
        rows_size > UINT32_MAX || (!packed && rows_size > size - offset)) {
        return false;
    }
    for (uint32_t index = 0; index < colors; index++) {
        const uint8_t *entry_at = bytes + table_at + index * entry;

        table[index] = GFX_RGB(entry_at[2], entry_at[1], entry_at[0]);
    }

    out->width = (uint32_t) width;
    out->rows = rows;
    out->stride = stride;
    out->bits = bytes + offset;
    out->format = (GfxRowFormat) {bits, table, colors, GfxFieldsNone};

    return !packed || unpack(bytes + offset, size - offset, out, unpacked);
}

/*
 * Frames for a picture of @p count pixels: those taken at boot while they
 * hold it, else larger ones of its own, given back as soon as a picture fits
 * the boot's again or there is none (ADR-405).
 */
static bool room_for(uint32_t count)
{
    if (has_grown && (count <= WALLPAPER_BOOT_PIXELS || grown.size < count * GFX_BYTES_PER_PIXEL)) {
        (void) phys_release_range(memory, grown);
        has_grown = false;
    }
    pixels = boot_pixels;
    if (count <= WALLPAPER_BOOT_PIXELS) {
        return true;
    }
    if (!has_grown && phys_allocate_aligned_range(memory, count * GFX_BYTES_PER_PIXEL,
                                                  PHYS_FRAME_SIZE, &grown) != PhysOk) {
        return false;
    }
    has_grown = true;
    pixels = phys_to_virt(grown.base);

    return true;
}

/*
 * The part of the file's picture the screen shows: its top left when it is
 * tiled, from its first tile on, its middle when it is centred. With no
 * frames for it, none.
 */
static bool take_picture(const BitmapFile *file, bool tiled)
{
    uint32_t width = file->width < limit_width ? file->width : limit_width;
    uint32_t height = file->rows < limit_height ? file->rows : limit_height;
    uint32_t from_x = tiled ? 0 : (file->width - width) / 2U;
    uint32_t from_y = tiled ? 0 : (file->rows - height) / 2U;

    if (!room_for(width * height)) {
        return false;
    }

    (void) gfx_surface_init(&picture, pixels, width, height, width * GFX_BYTES_PER_PIXEL,
                            gfx_format_xrgb8888());
    irq_window_enter();
    for (uint32_t y = 0; y < height; y++) {
        uint32_t scan = file->rows - 1U - (from_y + y);

        gfx_row_read_run(file->bits + scan * file->stride, from_x, width, &file->format,
                         gfx_surface_row(&picture, y));
    }
    irq_window_leave();

    return true;
}

/* A string asks for tiles when the number it starts with is not 0. */
static bool asks_tiles(const RegistryValueView *value)
{
    bool tiles = false;

    for (uint32_t index = 0;
         index < value->data_length && value->data[index] >= '0' && value->data[index] <= '9';
         index++) {
        tiles = tiles || value->data[index] != '0';
    }

    return tiles;
}

/*
 * Whether HKEY_CURRENT_USER\Control Panel\Desktop's TileWallpaper asks for
 * tiles, whatever WIN.INI says: with no value it does, "1" does, as Paint
 * writes it, and "0" centres (Q100WINI dflt, i1, i0, r1, r0, i1r0, i0r1).
 * Other strings tile unless their number is 0, and other types tile
 * (PROVISIONAL).
 */
static bool tile_asked(void)
{
    Registry *registry = registry_machine();
    RegistryValueView value;
    uint32_t key;
    bool tiled = true;

    if (registry_open(registry, REGISTRY_CURRENT_USER, DESKTOP_KEY, false, &key, NULL) !=
        RegistryOk) {
        return true;
    }
    if (registry_query(registry, key, "TileWallpaper", &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ) {
        tiled = asks_tiles(&value);
    }
    (void) registry_close(registry, key);

    return tiled;
}

/*
 * SPIF_UPDATEINIFILE's: the path as given, "(None)" kept so, as the Desktop
 * key's Wallpaper and WIN.INI's [Desktop] Wallpaper=, where "" is "(None)",
 * and the tiling the picture took as WIN.INI's TileWallpaper= (Q100WINI
 * upd, updnone, updempty, paint1, paint0; PROVISIONAL: "" written there or
 * left, and the tiling or uiParam, which agreed in every case). The key's
 * own TileWallpaper is left alone (PROVISIONAL), and so is the caller's
 * last error.
 */
static void keep_path(const char *path, bool tiled)
{
    Registry *registry = registry_machine();
    uint32_t error = thread_last_error();
    uint32_t key;

    if (registry_open(registry, REGISTRY_CURRENT_USER, DESKTOP_KEY, true, &key, NULL) ==
        RegistryOk) {
        (void) registry_set(registry, key, "Wallpaper", REGISTRY_TYPE_SZ, (const uint8_t *) path,
                            (uint32_t) strlen(path) + 1U);
        (void) registry_close(registry, key);
        registry_keep_changed();
    }
    (void) k32_win_ini_write("Desktop", "Wallpaper", path[0] != '\0' ? path : "(None)");
    (void) k32_win_ini_write("Desktop", "TileWallpaper", tiled ? "1" : "0");
    thread_set_last_error(error);
}

/*
 * SPI_SETDESKWALLPAPER: "" or "(None)", in any case, takes the wallpaper
 * away (Q100WALL empty, none, nonelc); any other path names a bitmap file a
 * drive holds, read before the gateway, where nothing may wait. A file that
 * cannot be read as one answers FALSE and takes the wallpaper away too, and
 * a missing one says ERROR_FILE_NOT_FOUND (Q100WALL miss, Q100WBAD text).
 * Every set draws the desktop again and invalidates every window over it,
 * whose paint shows the new picture, as Explorer's desktop showed it with
 * no notice (Q100WLAB set; PROVISIONAL: which windows).
 */
bool user32_set_wallpaper(const char *path_pointer, uint32_t flags)
{
    Unpacked unpacked = {false, {0, 0}};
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
    bool taken = bytes != NULL && file_read(bytes, size, &file, &unpacked);
    bool tiled = tile_asked();

    if (!none && bytes == NULL) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
    }

    gui_gateway_enter(&call, GuiOpSettings);

    RECT screen = gui_screen_rect();

    current.picture = NULL;
    shown_path[0] = '\0';
    taken = taken && take_picture(&file, tiled);
    if (taken) {
        current.picture = &picture;
        current.tiled = tiled;
        memcpy(shown_path, path, sizeof(shown_path));
    } else {
        (void) room_for(0);
    }
    user32_paint_desktop(screen);
    user32_redraw_every_window(screen, true);

    gui_gateway_leave(&call);

    unpacked_end(&unpacked);
    if (set != NULL) {
        load_set_end(set);
    }
    if ((none || taken) && (flags & SPIF_UPDATEINIFILE) != 0) {
        keep_path(path, tiled);
    }

    return none || taken;
}

/* "b1 b2 ... b8", each a row's eight bits from 0 to 255, into @p rows; false for anything else. */
static bool parse_pattern(const char *text, uint8_t rows[GUI_PATTERN_ROWS])
{
    uint32_t count = 0;
    const char *c = text;

    for (;;) {
        while (*c == ' ') {
            c++;
        }
        if (*c == '\0') {
            return count == GUI_PATTERN_ROWS;
        }
        if (*c < '0' || *c > '9' || count == GUI_PATTERN_ROWS) {
            return false;
        }

        uint32_t value = 0;

        while (*c >= '0' && *c <= '9') {
            value = value * 10U + (uint32_t) (*c - '0');
            if (value > 255U) {
                return false;
            }
            c++;
        }
        if (*c != ' ' && *c != '\0') {
            return false;
        }
        rows[count++] = (uint8_t) value;
    }
}

/*
 * SPI_SETDESKPATTERN (ADR-406): the desktop's pattern from the eight numbers
 * of the string given, each a row's bits, or from WIN.INI's [Desktop]
 * Pattern= for NULL, as Windows 95 documents it; "(None)", or anything that
 * is not eight numbers, takes the pattern away (PROVISIONAL: Windows 95's
 * answers to those are unmeasured). SPIF_UPDATEINIFILE keeps the string as
 * WIN.INI's Pattern=, "(None)" for none, the caller's last error left alone.
 * Every set draws the desktop again, as the wallpaper's does.
 */
bool user32_set_pattern(const char *string_pointer, uint32_t flags)
{
    char text[PATTERN_TEXT_BYTES];
    uint8_t rows[GUI_PATTERN_ROWS];
    GuiCall call;

    if (string_pointer == NULL) {
        if (!k32_win_ini_read("Desktop", "Pattern", text, sizeof(text))) {
            text[0] = '\0';
        }
    } else if (process_user_string(text, sizeof(text), string_pointer) != UserAccessOk) {
        return false;
    }

    bool patterned = parse_pattern(text, rows);

    gui_gateway_enter(&call, GuiOpSettings);

    RECT screen = gui_screen_rect();

    current.patterned = patterned;
    if (patterned) {
        memcpy(current.pattern, rows, sizeof(rows));
    }
    user32_paint_desktop(screen);
    user32_redraw_every_window(screen, true);

    gui_gateway_leave(&call);

    if (string_pointer != NULL && (flags & SPIF_UPDATEINIFILE) != 0) {
        uint32_t error = thread_last_error();

        (void) k32_win_ini_write("Desktop", "Pattern", patterned ? text : "(None)");
        thread_set_last_error(error);
    }

    return true;
}

/*
 * At a change of the screen (ADR-405): pictures are taken up to the new size
 * from now on, and the picture shown is read from its file again, before the
 * gateway, where nothing may wait, and taken as it was, tiled or centred.
 * With no frames for a larger picture, or its file gone, the desktop shows
 * none (PROVISIONAL).
 */
void user32_wallpaper_resize(uint32_t width, uint32_t height)
{
    Unpacked unpacked = {false, {0, 0}};
    char path[PATH_BYTES];
    LoadSet *set = NULL;
    BitmapFile file;
    GuiCall call;
    uint32_t size = 0;

    memcpy(path, shown_path, sizeof(path));

    const uint8_t *bytes = path[0] != '\0' ? k32_program_file(path, &set, &size) : NULL;
    bool taken = bytes != NULL && file_read(bytes, size, &file, &unpacked);

    gui_gateway_enter(&call, GuiOpSettings);

    current.picture = NULL;
    limit_width = width;
    limit_height = height;
    if (taken && take_picture(&file, current.tiled)) {
        current.picture = &picture;
    } else {
        shown_path[0] = '\0';
        (void) room_for(0);
    }

    gui_gateway_leave(&call);

    unpacked_end(&unpacked);
    if (set != NULL) {
        load_set_end(set);
    }
}

/*
 * The desktop drawn where a DC can draw, its colour and its wallpaper as
 * the desktop itself lays them, from the screen's top left: Explorer's
 * desktop draws its background so. A memory DC takes it from its own top
 * left, as if it were the screen's (Q100WALL mem_a and mem_none: the
 * desktop's colour; PROVISIONAL for the wallpaper's own pixels there).
 */
BOOL WINAPI u32_PaintDesktop(DWORD hdc)
{
    RECT screen = gui_screen_rect();
    GuiCall call;
    BOOL painted = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = dc != NULL && !dc->information ? user32_dc_surface(dc) : NULL;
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
            gui_paint_desktop(surface, part, user32_wallpaper(), screen);
        }
        user32_dc_end(dc, &visible, bounds);
        painted = TRUE;
    }

    gui_gateway_leave(&call);

    return painted;
}
