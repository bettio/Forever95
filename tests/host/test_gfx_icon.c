/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system's icons and cursors as the build converted them, and how one is
 * drawn: its mask ANDed onto the ground, its image XORed over, and nothing
 * outside the clip.
 */

#include "host_test.h"

#include "cursor.h"
#include "format.h"
#include "gui_paint.h"
#include "icon.h"
#include "resource.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH 48
#define HEIGHT 40
#define LEFT 5
#define TOP 3
#define GROUND GFX_RGB(0xC0, 0xC0, 0xC0)

static uint32_t storage[WIDTH * HEIGHT];
static GfxSurface surface;

static void reset(void)
{
    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
    for (uint32_t index = 0; index < WIDTH * HEIGHT; index++) {
        storage[index] = gfx_surface_pack(&surface, GROUND);
    }
}

static uint32_t count_opaque(const GfxIconImage *icon)
{
    uint32_t count = 0;

    for (uint32_t y = 0; y < icon->height; y++) {
        for (uint32_t x = 0; x < icon->width; x++) {
            count += gfx_icon_masked(icon, x, y) ? 0U : 1U;
        }
    }

    return count;
}

/*
 * Every system icon has a 32x32 picture, with a transparent corner to show the box through;
 * the application's and the logo's have a 16x16 one too, as Windows 95's do.
 */
static void test_converted(void)
{
    bool all = true;
    bool colours = true;

    for (uint32_t id = 0; id < GfxIconCount; id++) {
        const GfxIconImage *icon = gfx_icon_system((gfx_icon_id_t) id, 32);
        uint32_t opaque = icon != NULL ? count_opaque(icon) : 0;

        all = all && icon != NULL && icon->width == 32 && icon->height == 32 && !icon->mono &&
              opaque > 100 && opaque < 32U * 32U && gfx_icon_masked(icon, 0, 0);
        for (uint32_t i = 0; icon != NULL && i < 32U * 32U; i++) {
            colours = colours && icon->color[i] <= 0x00FFFFFFU;
        }
    }
    host_expect("every icon has a picture and a transparent corner", all);
    host_expect("no colour of one has a top byte", colours);
    host_expect("past the last icon is none", gfx_icon_system(GfxIconCount, 32) == NULL);
    host_expect("the application has a small picture",
                gfx_icon_system(GfxIconApplication, 16) != NULL);
    host_expect("the logo has a small picture", gfx_icon_system(GfxIconWinLogo, 16) != NULL);
    host_expect("the hand has none", gfx_icon_system(GfxIconHand, 16) == NULL);
    host_expect("no size but 32 and 16", gfx_icon_system(GfxIconHand, 24) == NULL);
}

/*
 * A shortcut's arrow laid over a picture: its opaque pixels replace the
 * picture's, its transparent ones leave them, and the picture keeps its own
 * transparency elsewhere.
 */
static void test_overlay(void)
{
    static uint8_t storage[2048];
    GfxIconImage picture;
    const GfxIconImage *arrow = gfx_icon_system(GfxIconLink, 16);

    gfx_icon_layout(&picture, 16, 16, false, storage);
    for (uint32_t y = 0; y < 16; y++) {
        for (uint32_t x = 0; x < 16; x++) {
            gfx_icon_set(&picture, x, y, x == 15 && y == 0, 0xFF0000U);
        }
    }
    host_expect("the arrow has a small picture", arrow != NULL);
    if (arrow == NULL) {
        return;
    }
    gfx_icon_overlay(&picture, arrow);
    host_expect("the arrow's frame laid over, opaque",
                !gfx_icon_masked(&picture, 0, 15) && gfx_icon_xor(&picture, 0, 15) == 0x000000U);
    host_expect("the picture kept where the arrow is clear",
                !gfx_icon_masked(&picture, 12, 3) && gfx_icon_xor(&picture, 12, 3) == 0xFF0000U);
    host_expect("and its own clear corner", gfx_icon_masked(&picture, 15, 0));

    /* An overlay's last column and row are laid over too. */
    static uint8_t corner_storage[2048];
    GfxIconImage corner;

    gfx_icon_layout(&picture, 16, 16, false, storage);
    gfx_icon_layout(&corner, 16, 16, false, corner_storage);
    for (uint32_t y = 0; y < 16; y++) {
        for (uint32_t x = 0; x < 16; x++) {
            gfx_icon_set(&picture, x, y, false, 0xFF0000U);
            gfx_icon_set(&corner, x, y, x != 15 || y != 15, 0x0000FFU);
        }
    }
    gfx_icon_overlay(&picture, &corner);
    host_expect("an overlay's bottom right pixel laid over",
                !gfx_icon_masked(&picture, 15, 15) && gfx_icon_xor(&picture, 15, 15) == 0x0000FFU &&
                    gfx_icon_xor(&picture, 14, 15) == 0xFF0000U);
}

/* Every cursor is a 32x32 monochrome picture with Windows 95's hot spot (Q37ICON system). */
static void test_cursors(void)
{
    static const int32_t hot[GfxCursorCount][2] = {
        {0, 0},   {15, 16}, {16, 16}, {15, 16}, {15, 6}, {16, 16}, {16, 16},
        {16, 16}, {15, 16}, {15, 16}, {15, 15}, {0, 0},  {5, 7},
    };
    bool all = true;

    for (uint32_t id = 0; id < GfxCursorCount; id++) {
        const GfxIconImage *cursor = gfx_cursor_system((gfx_cursor_id_t) id);

        all = all && cursor != NULL && cursor->width == 32 && cursor->height == 32 &&
              cursor->mono && cursor->hot_x == hot[id][0] && cursor->hot_y == hot[id][1];
    }
    host_expect("every cursor is 32x32, monochrome, with its hot spot", all);
    host_expect("past the last cursor is none", gfx_cursor_system(GfxCursorCount) == NULL);

#if !FOREVER95_WIN95_ICONS
    /*
     * The project's arrow, pixel for pixel: B black, W white, the rest clear
     * (ADR-084).
     */
    static const char *const screen_arrow[19] = {
        "B............", "BB...........", "BWB..........", "BWWB.........", "BWWWB........",
        "BWWWWB.......", "BWWWWWB......", "BWWWWWWB.....", "BWWWWWWWB....", "BWWWWWWWWB...",
        "BWWWWWWWWWB..", "BWWWWWWWWWWB.", "BWWWWWWBBBBBB", "BWWWBWWB.....", "BWWB.BWWB....",
        "BWB..BWWB....", "BB....BWWB...", "B.....BWWB...", ".......BB....",
    };
    const GfxIconImage *arrow = gfx_cursor_system(GfxCursorArrow);
    bool same = true;

    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            char code = x < 13U && y < 19U ? screen_arrow[y][x] : '.';
            bool masked = code != 'B' && code != 'W';
            GfxColor color = code == 'W' ? GFX_RGB(255, 255, 255) : GFX_RGB(0, 0, 0);

            same = same && gfx_icon_masked(arrow, x, y) == masked &&
                   gfx_icon_xor(arrow, x, y) == color;
        }
    }
    host_expect("the arrow is the screen's arrow", same);
#endif
}

/* An icon is drawn as DrawIcon does: the ground ANDed with its mask, its image XORed over. */
static void test_drawn(void)
{
    const GfxIconImage *icon = gfx_icon_system(GfxIconExclamation, 32);
    GuiRegion clip;
    bool exact = true;
    bool outside = true;

    reset();
    gui_region_init(&clip, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_icon(&surface, &clip, LEFT, TOP, icon);

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = 0; x < WIDTH; x++) {
            bool inside = x >= LEFT && x < LEFT + 32U && y >= TOP && y < TOP + 32U;
            GfxColor read = gfx_surface_read(&surface, x, y);

            if (!inside) {
                outside = outside && read == GROUND;
                continue;
            }

            GfxColor image = gfx_icon_xor(icon, x - LEFT, y - TOP);
            GfxColor under = gfx_icon_masked(icon, x - LEFT, y - TOP) ? GROUND : 0;

            exact = exact && read == (under ^ image);
        }
    }
    host_expect("the icon is drawn pixel for pixel", exact);
    host_expect("nothing outside it changes", outside);

    reset();
    gui_region_init(&clip, (RECT) {0, 0, LEFT + 16, HEIGHT});
    gui_paint_icon(&surface, &clip, LEFT, TOP, icon);

    bool clipped = true;

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = LEFT + 16; x < WIDTH; x++) {
            clipped = clipped && gfx_surface_read(&surface, x, y) == GROUND;
        }
    }
    host_expect("nothing past the clip is drawn", clipped);
}

/*
 * Q37ICON's own pictures, read from the probe's binary as Windows 95 read them, and what the
 * trace says Windows 95 made of them (w95tests/REF/OSR2/RESULTS/AUTO/Q37ICON.TXT): which picture
 * a size picks, what GetIconInfo's bitmaps hold (CRCs of 24-bit rows, bottom first), what a
 * picture drawn on green reads back, and DrawIconEx's areas.
 */

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define Q37_TRACE STRINGIFY(FOREVER95_W95T_RESULTS) "/Q37ICON.TXT"
#define Q37_EXE STRINGIFY(FOREVER95_W95T_RESULTS) "/../../BIN/Q37ICON.EXE"

#define TRACE_LINES 600
#define TRACE_LINE 512
#define SCREEN_DEPTH 24U
#define DC_SIDE 48
#define GREEN GFX_RGB(0x00, 0x80, 0x00)
#define RED GFX_RGB(0xFF, 0x00, 0x00)
#define PICTURE_BYTES (GFX_ICON_SIDE_MAX * GFX_ICON_SIDE_MAX * 5U)
#define DRAW_BOTH (GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE)

typedef struct Image
{
    uint8_t *bytes;
    uint32_t size;
} Image;

static char trace[TRACE_LINES][TRACE_LINE];
static uint32_t trace_count;
static Image q37;
static PeResourceSource q37_source;
static bool q37_loaded;

static void load_trace(void)
{
    FILE *file = fopen(Q37_TRACE, "rb");

    trace_count = 0;
    if (file == NULL) {
        return;
    }
    while (trace_count < TRACE_LINES && fgets(trace[trace_count], TRACE_LINE, file) != NULL) {
        trace[trace_count][strcspn(trace[trace_count], "\r\n")] = '\0';
        trace_count++;
    }
    fclose(file);
}

/* The first line of a kind for f=name, or NULL. */
static const char *line_of(const char *kind, const char *name)
{
    char prefix[64];

    snprintf(prefix, sizeof(prefix), "Q37ICON|%s|f=%s|", kind, name);
    for (uint32_t index = 0; index < trace_count; index++) {
        if (strncmp(trace[index], prefix, strlen(prefix)) == 0) {
            return trace[index];
        }
    }

    return NULL;
}

/* A field's text, up to the next '|'. */
static bool field(const char *line, const char *key, char *out, size_t size)
{
    char pattern[32];
    const char *at;

    if (line == NULL) {
        return false;
    }
    snprintf(pattern, sizeof(pattern), "|%s=", key);
    at = strstr(line, pattern);
    if (at == NULL) {
        return false;
    }
    at += strlen(pattern);

    size_t length = strcspn(at, "|");

    if (length >= size) {
        return false;
    }
    memcpy(out, at, length);
    out[length] = '\0';

    return true;
}

static uint32_t hex_field(const char *line, const char *key)
{
    char value[32];

    return field(line, key, value, sizeof(value)) ? (uint32_t) strtoul(value, NULL, 16) : 0xDEADU;
}

static uint32_t number_field(const char *line, const char *key)
{
    char value[32];

    return field(line, key, value, sizeof(value)) ? (uint32_t) strtoul(value, NULL, 10) : 0xDEADU;
}

static bool image_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    const Image *image = context;

    if (rva > image->size || size > image->size - rva) {
        return false;
    }
    memcpy(out, image->bytes + rva, size);

    return true;
}

static bool load_q37(void)
{
    FILE *file = fopen(Q37_EXE, "rb");
    static uint8_t raw[1 << 20];
    PeHeaders headers;

    if (file == NULL) {
        return false;
    }

    size_t size = fread(raw, 1, sizeof(raw), file);

    fclose(file);
    if (pe_validate(raw, (uint32_t) size, PeImageWindowsExecutable, &headers) != PeOk) {
        return false;
    }
    q37.size = headers.size_of_image;
    q37.bytes = calloc(1, q37.size);
    if (q37.bytes == NULL ||
        pe_map_image(&headers, raw, (uint32_t) size, q37.bytes, q37.size) != PeOk) {
        return false;
    }
    q37_source.read = image_read;
    q37_source.context = &q37;
    q37_source.directory_rva =
        headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
    q37_source.directory_size = headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].Size;

    return true;
}

/* Reads a resource's bytes, offsets counted from its start. */
typedef struct ResourceBytes
{
    uint32_t rva;
    uint32_t size;
} ResourceBytes;

static bool resource_read(void *context, uint32_t offset, void *out, uint32_t size)
{
    const ResourceBytes *resource = context;

    if (offset > resource->size || size > resource->size - offset) {
        return false;
    }

    return image_read(&q37, resource->rva + offset, out, size);
}

static bool find(uint16_t type, PeResourceName name, ResourceBytes *out)
{
    PeResourceName kind = pe_resource_id(type);
    PeResourceData data;

    if (pe_resource_find(&q37_source, &kind, &name, &data) != PeResourceFound) {
        return false;
    }
    out->rva = data.rva;
    out->size = data.size;

    return true;
}

static uint8_t storage_a[PICTURE_BYTES];
static uint8_t storage_b[PICTURE_BYTES];

/*
 * Load a picture of a group as LoadImageA does: the entry the size picks, decoded, resized when
 * it is another size. @p cursor reads RT_GROUP_CURSOR, whose entries say twice the height.
 */
static bool load_picture(const char *group, bool cursor, uint32_t width, uint32_t height,
                         uint32_t depth, GfxIconImage *out)
{
    ResourceBytes directory;
    GfxIconEntry entries[16];
    uint16_t ids[16];
    uint8_t header[6];
    GfxIconImage natural;

    if (!find(cursor ? PE_RESOURCE_GROUP_CURSOR : PE_RESOURCE_GROUP_ICON, pe_resource_named(group),
              &directory) ||
        !resource_read(&directory, 0, header, sizeof(header))) {
        return false;
    }

    uint32_t count = (uint32_t) (header[4] | (header[5] << 8));

    if (count > 16) {
        return false;
    }
    for (uint32_t index = 0; index < count; index++) {
        uint8_t entry[14];

        if (!resource_read(&directory, 6 + 14 * index, entry, sizeof(entry))) {
            return false;
        }
        if (cursor) {
            entries[index].width = (uint32_t) (entry[0] | (entry[1] << 8));
            entries[index].height = (uint32_t) (entry[2] | (entry[3] << 8)) / 2U;
        } else {
            entries[index].width = entry[0] != 0 ? entry[0] : 256U;
            entries[index].height = entry[1] != 0 ? entry[1] : 256U;
        }
        entries[index].bits = (uint32_t) (entry[6] | (entry[7] << 8));
        entries[index].colors = cursor ? 0U : entry[2];
        ids[index] = (uint16_t) (entry[12] | (entry[13] << 8));
    }

    uint32_t chosen = gfx_icon_choose(entries, count, width, height, depth);
    ResourceBytes picture;
    uint32_t skip = 0;
    int32_t hot_x = 0;
    int32_t hot_y = 0;

    if (chosen >= count || !find(cursor ? PE_RESOURCE_CURSOR : PE_RESOURCE_ICON,
                                 pe_resource_id(ids[chosen]), &picture)) {
        return false;
    }
    if (cursor) {
        uint8_t hot[4];

        if (!resource_read(&picture, 0, hot, sizeof(hot))) {
            return false;
        }
        hot_x = hot[0] | (hot[1] << 8);
        hot_y = hot[2] | (hot[3] << 8);
        skip = 4;
    }

    ResourceBytes dib = {picture.rva + skip, picture.size - skip};
    uint32_t dib_width;
    uint32_t dib_height;
    uint32_t bits;

    if (gfx_icon_dib_shape(resource_read, &dib, dib.size, &dib_width, &dib_height, &bits) !=
        GfxIconOk) {
        return false;
    }
    gfx_icon_layout(&natural, dib_width, dib_height, bits == 1, storage_a);
    if (gfx_icon_dib_decode(resource_read, &dib, dib.size, &natural) != GfxIconOk) {
        return false;
    }
    if (cursor) {
        natural.hot_x = hot_x;
        natural.hot_y = hot_y;
    }
    if ((width == 0 || width == dib_width) && (height == 0 || height == dib_height)) {
        *out = natural;
        return true;
    }
    gfx_icon_layout(out, width, height, natural.mono, storage_b);
    gfx_icon_resize(&natural, out, cursor);

    return true;
}

static uint32_t crc32_bytes(uint32_t crc, const uint8_t *bytes, uint32_t size)
{
    crc = ~crc;
    for (uint32_t index = 0; index < size; index++) {
        crc ^= bytes[index];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1U) != 0 ? (crc >> 1) ^ 0xEDB88320U : crc >> 1;
        }
    }

    return ~crc;
}

static uint32_t crc_color_row(uint32_t crc, GfxColor color)
{
    uint8_t bgr[3] = {(uint8_t) color, (uint8_t) (color >> 8), (uint8_t) (color >> 16)};

    return crc32_bytes(crc, bgr, sizeof(bgr));
}

/*
 * GetIconInfo's mask bitmap read back as the probe does: 24-bit rows, bottom first. A
 * monochrome picture's holds its XOR image under the mask.
 */
static uint32_t mask_crc(const GfxIconImage *image)
{
    uint32_t crc = 0;

    if (image->mono) {
        for (uint32_t row = image->height; row-- > 0;) {
            for (uint32_t x = 0; x < image->width; x++) {
                crc = crc_color_row(crc, gfx_icon_xor(image, x, row));
            }
        }
    }
    for (uint32_t row = image->height; row-- > 0;) {
        for (uint32_t x = 0; x < image->width; x++) {
            crc = crc_color_row(crc, gfx_icon_masked(image, x, row) ? GFX_RGB(255, 255, 255)
                                                                    : GFX_RGB(0, 0, 0));
        }
    }

    return crc;
}

static uint32_t color_crc(const GfxIconImage *image)
{
    uint32_t crc = 0;

    for (uint32_t row = image->height; row-- > 0;) {
        for (uint32_t x = 0; x < image->width; x++) {
            crc = crc_color_row(crc, gfx_icon_xor(image, x, row));
        }
    }

    return crc;
}

/* The ico line: hot spot, mask size and CRC, colour size and CRC. */
static void expect_info(const char *name, const GfxIconImage *image, bool colors_too)
{
    const char *line = line_of("ico", name);
    char what[96];
    char want[32];
    char got[32];

    snprintf(what, sizeof(what), "%s is in the trace", name);
    host_expect(what, line != NULL);
    if (line == NULL) {
        return;
    }
    snprintf(got, sizeof(got), "%d,%d", image->hot_x, image->hot_y);
    field(line, "hot", want, sizeof(want));
    snprintf(what, sizeof(what), "%s hot spot", name);
    host_expect_string(what, got, want);
    snprintf(got, sizeof(got), "%u,%u", image->width, image->height * (image->mono ? 2U : 1U));
    field(line, "mask", want, sizeof(want));
    snprintf(what, sizeof(what), "%s mask size", name);
    host_expect_string(what, got, want);
    snprintf(what, sizeof(what), "%s mask", name);
    host_expect_u32(what, mask_crc(image), hex_field(line, "mcrc"));
    if (colors_too) {
        snprintf(what, sizeof(what), "%s colours", name);
        host_expect_u32(what, image->mono ? 0 : color_crc(image), hex_field(line, "ccrc"));
    }
}

static uint32_t dc_pixels[DC_SIDE * DC_SIDE];
static GfxSurface dc;

static void green(void)
{
    gfx_surface_init(&dc, dc_pixels, DC_SIDE, DC_SIDE, DC_SIDE * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
    for (uint32_t index = 0; index < DC_SIDE * DC_SIDE; index++) {
        dc_pixels[index] = gfx_surface_pack(&dc, GREEN);
    }
}

static uint32_t colorref(GfxColor color)
{
    return ((color & 0xFFU) << 16) | (color & 0xFF00U) | ((color >> 16) & 0xFFU);
}

static void draw(const GfxIconImage *image, uint32_t width, uint32_t height, uint32_t parts,
                 const GfxBrush *ground)
{
    GfxRect all = gfx_rect(0, 0, DC_SIDE, DC_SIDE);

    gfx_icon_draw(&dc, &all, 0, 0, width, height, image, parts, ground, false);
}

/* The pick line: the picture drawn at its own size on green, four pixels read back. */
static void expect_pick(const char *name, const GfxIconImage *image)
{
    const char *line = line_of("pick", name);
    char what[96];

    green();
    draw(image, image->width, image->height, DRAW_BOTH, NULL);
    snprintf(what, sizeof(what), "%s marker", name);
    host_expect_u32(what, colorref(gfx_surface_read(&dc, 3, 3)), hex_field(line, "marker"));
    snprintf(what, sizeof(what), "%s corner", name);
    host_expect_u32(what, colorref(gfx_surface_read(&dc, 0, 0)), hex_field(line, "corner"));
    snprintf(what, sizeof(what), "%s middle", name);
    host_expect_u32(what, colorref(gfx_surface_read(&dc, 7, 9)), hex_field(line, "mid"));
    snprintf(what, sizeof(what), "%s far", name);
    host_expect_u32(what, colorref(gfx_surface_read(&dc, 40, 40)), hex_field(line, "far"));
}

/* An area line: the DC's top-left corner as COLORREFs, top row first, and how many are not green.
 */
static void expect_area(const char *name, uint32_t side)
{
    const char *line = line_of("area", name);
    uint32_t crc = 0;
    uint32_t count = 0;
    char what[96];

    for (uint32_t y = 0; y < side; y++) {
        for (uint32_t x = 0; x < side; x++) {
            GfxColor color = gfx_surface_read(&dc, x, y);
            uint32_t value = colorref(color);
            uint8_t bytes[4] = {(uint8_t) value, (uint8_t) (value >> 8), (uint8_t) (value >> 16),
                                (uint8_t) (value >> 24)};

            crc = crc32_bytes(crc, bytes, sizeof(bytes));
            count += color != GREEN ? 1U : 0U;
        }
    }
    snprintf(what, sizeof(what), "area %s drawn", name);
    host_expect_u32(what, count, number_field(line, "n"));
    snprintf(what, sizeof(what), "area %s pixels", name);
    host_expect_u32(what, crc, hex_field(line, "crc"));
}

static void test_q37_choice(void)
{
    GfxIconImage image;

    host_expect("LoadIconA's choice loads",
                load_picture("Q37I", false, 32, 32, SCREEN_DEPTH, &image));
    expect_info("loadicon", &image, true);
    expect_pick("loadicon", &image);
    host_expect("a size of 0 loads", load_picture("Q37I", false, 0, 0, SCREEN_DEPTH, &image));
    expect_info("li_0", &image, true);
    host_expect("16x16 loads", load_picture("Q37I", false, 16, 16, SCREEN_DEPTH, &image));
    expect_info("li_16", &image, true);
    expect_pick("li_16", &image);
    host_expect("LR_MONOCHROME loads", load_picture("Q37I", false, 32, 32, 1, &image));
    expect_info("li_mono", &image, true);
    expect_pick("li_mono", &image);
}

/*
 * A colour picture of another size: the masks and hot spots are held, and so are li_24's
 * read-back pixels; the colours as a whole are not (gfx_icon_resize, PROVISIONAL).
 */
static void test_q37_resized(void)
{
    GfxIconImage image;

    host_expect("24x24 loads", load_picture("Q37I", false, 24, 24, SCREEN_DEPTH, &image));
    expect_info("li_24", &image, false);
    expect_pick("li_24", &image);
    host_expect("48x48 loads", load_picture("Q37I", false, 48, 48, SCREEN_DEPTH, &image));
    expect_info("li_48", &image, false);
    host_expect("Q37S at 32 loads", load_picture("Q37S", false, 32, 32, SCREEN_DEPTH, &image));
    expect_info("ls_32", &image, false);
}

static void test_q37_cursor(void)
{
    GfxIconImage image;

    host_expect("the cursor loads", load_picture("Q37C", true, 32, 32, SCREEN_DEPTH, &image));
    expect_info("loadcur", &image, true);
    expect_pick("lc_0", &image);
    host_expect("the cursor at 16 loads", load_picture("Q37C", true, 16, 16, SCREEN_DEPTH, &image));
    expect_info("lc_16", &image, true);
    expect_pick("lc_16", &image);
}

/* CopyImage to 16x16 averages each 2x2 block, rounding down. */
static void test_q37_copy(void)
{
    static uint8_t storage[PICTURE_BYTES];
    GfxIconImage image;
    GfxIconImage copy;

    host_expect("the original loads", load_picture("Q37I", false, 32, 32, SCREEN_DEPTH, &image));
    gfx_icon_layout(&copy, 16, 16, false, storage);
    gfx_icon_resize(&image, &copy, false);
    expect_info("copy16", &copy, true);
    expect_pick("copy16", &copy);
}

static void test_q37_draw(void)
{
    GfxIconImage icon;
    GfxBrush red;
    static const struct
    {
        const char *name;
        uint32_t parts;
    } kinds[] = {
        {"normal", DRAW_BOTH}, {"mask", GFX_ICON_DRAW_MASK}, {"image", GFX_ICON_DRAW_IMAGE},
        {"compat", 0},         {"ncompat", DRAW_BOTH},
    };

    host_expect("Q37I loads", load_picture("Q37I", false, 32, 32, SCREEN_DEPTH, &icon));
    green();
    draw(&icon, 32, 32, DRAW_BOTH, NULL);
    expect_area("drawicon", 34);
    expect_area("defsize", 34);
    green();
    draw(&icon, 16, 16, DRAW_BOTH, NULL);
    expect_area("shrink", 18);

    host_expect("Q37S loads", load_picture("Q37S", false, 16, 16, SCREEN_DEPTH, &icon));
    for (uint32_t index = 0; index < sizeof(kinds) / sizeof(kinds[0]); index++) {
        green();
        draw(&icon, 16, 16, kinds[index].parts, NULL);
        expect_area(kinds[index].name, 18);
    }
    green();
    draw(&icon, 40, 40, DRAW_BOTH, NULL);
    expect_area("grow", 42);
    gfx_brush_solid(&red, RED);
    green();
    draw(&icon, 16, 16, DRAW_BOTH, &red);
    expect_area("flicker", 18);
}

/* CreateIconIndirect's and CreateIcon's pictures, made from the probe's own bits. */
static void test_q37_create(void)
{
    static uint8_t storage[PICTURE_BYTES];
    GfxIconImage image;

    gfx_icon_layout(&image, 32, 32, false, storage);
    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            bool white = x >= 4 && x < 12 && y >= 4 && y < 12;

            gfx_icon_set(&image, x, y, y < 8, white ? GFX_RGB(255, 255, 255) : GFX_RGB(0, 0, 0));
        }
    }
    expect_info("indirect", &image, true);
    expect_pick("indirect", &image);

    gfx_icon_layout(&image, 32, 32, true, storage);
    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            /* The probe's XOR bytes: 0xF0 in a row's first two, 0x0F in its last two. */
            uint8_t byte = x / 8U < 2U ? 0xF0U : 0x0FU;
            bool white = ((byte >> (7U - x % 8U)) & 1U) != 0;

            gfx_icon_set(&image, x, y, y < 8, white ? GFX_RGB(255, 255, 255) : GFX_RGB(0, 0, 0));
        }
    }
    expect_info("createicon", &image, true);
    expect_pick("createicon", &image);
}

/*
 * Where the middle of a stretch's pixel falls on the line between two of the
 * source's, a row takes the next one and a column the one before (Q37ICON
 * grow).
 */
static void test_stretch_span(void)
{
    uint32_t first;
    uint32_t count;
    uint32_t rows[40];
    uint32_t columns[40];

    for (uint32_t index = 0; index < 40; index++) {
        gfx_stretch_span(index, 40, 16, true, &first, &count);
        rows[index] = first;
        gfx_stretch_span(index, 40, 16, false, &first, &count);
        columns[index] = first;
    }
    host_expect_u32("the last grown row", rows[39], 15);
    host_expect_u32("the first grown row", rows[0], 0);
    host_expect_u32("row 1 of 40 is source row 0", rows[1], 0);
    host_expect_u32("row 2 of 40 is source row 1", rows[2], 1);
    host_expect_u32("column 2 of 40 is source column 0", columns[2], 0);
    gfx_stretch_span(0, 2, 4, true, &first, &count);
    host_expect("a whole shrink's rows keep the last of their group", first == 0 && count == 2);
    gfx_stretch_span(1, 2, 4, false, &first, &count);
    host_expect("and its columns", first == 2 && count == 2);
}

/*
 * FreeCell's caption icon (run 4's shot F01): of two 4-bit 32x32 pictures,
 * one of 8 colours and one of 16, the 16-colour one is taken, and its 2x2
 * blocks stay opaque wherever any pixel of them is.
 */
static void test_freecell_small(void)
{
    static uint8_t big_storage[PICTURE_BYTES];
    static uint8_t small_storage[PICTURE_BYTES];
    const GfxIconEntry entries[] = {
        {32, 32, 1, 2},
        {32, 32, 4, 8},
        {32, 32, 4, 16},
    };
    GfxIconImage big;
    GfxIconImage small;

    host_expect_u32("the 16-colour picture is taken", gfx_icon_choose(entries, 3, 16, 16, 24), 2);
    host_expect_u32("a monochrome request takes the 2-colour one",
                    gfx_icon_choose(entries, 3, 32, 32, 1), 0);

    gfx_icon_layout(&big, 32, 32, false, big_storage);
    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            gfx_icon_set(&big, x, y, !(x == 2 && y == 0), 0);
        }
    }
    gfx_icon_layout(&small, 16, 16, false, small_storage);
    gfx_icon_resize(&big, &small, false);
    host_expect("a block with one opaque pixel stays opaque", !gfx_icon_masked(&small, 1, 0));
    host_expect("a block with none is transparent", gfx_icon_masked(&small, 0, 0));
}

/* ---- any picture, by its definition ------------------------------------------ */

/* Wider than two of gfx_icon_draw's strips and a part of a third. */
#define SCENE_WIDTH 150
#define SCENE_HEIGHT 40
#define SCENE_ROUNDS 2000
#define PICTURE_SIDE 40U

static uint32_t scene_pixels[SCENE_WIDTH * SCENE_HEIGHT];
static uint32_t scene_before[SCENE_WIDTH * SCENE_HEIGHT];
static uint32_t scene_seed;

static uint32_t scene_random(uint32_t below)
{
    scene_seed = scene_seed * 1103515245U + 12345U;

    return (scene_seed >> 16) % below;
}

/* Any colour, white and black often enough for a mask's to be told from the picture's. */
static GfxColor scene_color(void)
{
    uint32_t which = scene_random(5);

    if (which < 2U) {
        return which == 0 ? GFX_RGB(255, 255, 255) : 0;
    }

    return (scene_random(0x10000) << 8 ^ scene_random(0x10000)) & 0x00FFFFFFU;
}

typedef struct
{
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
    GfxRect clip;
    uint32_t parts;
    const GfxBrush *ground;
    bool mono;
} IconDrawing;

/* What icon.h says is at (x, y) after the drawing, from what was there. */
static GfxColor defined_icon(const IconDrawing *drawing, const GfxIconImage *image, GfxColor before,
                             int32_t x, int32_t y)
{
    int64_t column = (int64_t) x - drawing->x;
    int64_t row = (int64_t) y - drawing->y;
    uint32_t parts = drawing->parts & DRAW_BOTH;
    uint32_t first[2];
    uint32_t count[2];

    if (column < 0 || row < 0 || column >= drawing->width || row >= drawing->height ||
        x < drawing->clip.left || x >= drawing->clip.right || y < drawing->clip.top ||
        y >= drawing->clip.bottom || parts == 0) {
        return before;
    }

    /* The brush under the picture is not turned with it. */
    int64_t down = (drawing->parts & GFX_ICON_DRAW_FLIPPED) != 0 ? drawing->height - 1U - row : row;

    gfx_stretch_span((uint32_t) column, drawing->width, image->width, false, &first[0], &count[0]);
    gfx_stretch_span((uint32_t) down, drawing->height, image->height, true, &first[1], &count[1]);

    uint32_t from_x = first[0] + count[0] - 1U;
    uint32_t from_y = first[1] + count[1] - 1U;
    uint32_t rows = 1;

    /* A monochrome picture made smaller: a group's first column, and all of its rows. */
    if (image->mono && drawing->width < image->width) {
        bool turned = (drawing->parts & (GFX_ICON_DRAW_MIRRORED | GFX_ICON_DRAW_FLIPPED)) != 0;

        for (from_x = first[0]; !turned && from_x * drawing->width < column * image->width;) {
            from_x++;
        }
        while (!turned && from_x != 0 && (from_x - 1U) * drawing->width >= column * image->width) {
            from_x--;
        }
    }
    if (image->mono && drawing->height < image->height) {
        gfx_stretch_span((uint32_t) down, drawing->height, image->height, false, &from_y, &rows);
    }
    if ((drawing->parts & GFX_ICON_DRAW_MIRRORED) != 0) {
        from_x = image->width - 1U - from_x;
    }

    GfxColor through = GFX_RGB(255, 255, 255);
    GfxColor over = GFX_RGB(255, 255, 255);

    for (uint32_t row_of = 0; row_of < rows; row_of++) {
        through &= gfx_icon_masked(image, from_x, from_y + row_of) ? GFX_RGB(255, 255, 255) : 0;
        over &= gfx_icon_xor(image, from_x, from_y + row_of);
    }

    GfxColor ground = drawing->ground != NULL
                          ? gfx_brush_at(drawing->ground, (int32_t) column, (int32_t) row)
                          : before;
    GfxColor result = parts == DRAW_BOTH            ? (ground & through) ^ over
                      : parts == GFX_ICON_DRAW_MASK ? through
                                                    : over;

    return drawing->mono ? gfx_mono_of(result) : result;
}

/* A picture of any size up to PICTURE_SIDE, colour or monochrome, its planes at random. */
static void random_picture(GfxIconImage *image)
{
    static uint32_t planes[PICTURE_SIDE * PICTURE_SIDE + PICTURE_SIDE * PICTURE_SIDE / 4U];

    gfx_icon_layout(image, 1U + scene_random(PICTURE_SIDE), 1U + scene_random(PICTURE_SIDE),
                    scene_random(3) == 0, planes);
    for (uint32_t y = 0; y < image->height; y++) {
        for (uint32_t x = 0; x < image->width; x++) {
            gfx_icon_set(image, x, y, scene_random(2) == 0, scene_color());
        }
    }
}

static void random_drawing(IconDrawing *drawing, const GfxIconImage *image, GfxBrush *brush)
{
    bool own_size = scene_random(2) == 0;
    uint8_t rows[GFX_PATTERN_SIZE];

    for (uint32_t row = 0; row < GFX_PATTERN_SIZE; row++) {
        rows[row] = (uint8_t) scene_random(256);
    }
    gfx_brush_bits(brush, rows, scene_color(), scene_color());
    brush->origin_x = (int32_t) scene_random(20) - 10;
    brush->origin_y = (int32_t) scene_random(20) - 10;
    drawing->x = (int32_t) scene_random(SCENE_WIDTH + 40U) - 40;
    drawing->y = (int32_t) scene_random(SCENE_HEIGHT + 20U) - 20;
    drawing->width = own_size ? image->width : 1U + scene_random(SCENE_WIDTH + 40U);
    drawing->height = own_size ? image->height : 1U + scene_random(SCENE_HEIGHT + 20U);
    drawing->clip = gfx_rect((int32_t) scene_random(30) - 10, (int32_t) scene_random(8) - 4,
                             SCENE_WIDTH + 10 - (int32_t) scene_random(60),
                             SCENE_HEIGHT + 4 - (int32_t) scene_random(8));
    drawing->parts = scene_random(4) == 0 ? scene_random(4) : DRAW_BOTH;
    drawing->parts |= scene_random(4) == 0 ? GFX_ICON_DRAW_MIRRORED : 0U;
    drawing->parts |= scene_random(4) == 0 ? GFX_ICON_DRAW_FLIPPED : 0U;
    drawing->ground = scene_random(3) == 0 ? brush : NULL;
    drawing->mono = scene_random(4) == 0;
}

/* Whether a drawing leaves what the definition says, everywhere on a surface of the layout. */
static bool icon_as_defined(const IconDrawing *drawing, const GfxIconImage *image,
                            const GfxFormat *format)
{
    GfxSurface scene;
    bool same = true;

    (void) gfx_surface_init(&scene, scene_pixels, SCENE_WIDTH, SCENE_HEIGHT,
                            SCENE_WIDTH * GFX_BYTES_PER_PIXEL, format);
    for (uint32_t i = 0; i < SCENE_WIDTH * SCENE_HEIGHT; i++) {
        scene_pixels[i] = gfx_surface_pack(&scene, scene_color());
    }
    memcpy(scene_before, scene_pixels, sizeof(scene_before));
    gfx_icon_draw(&scene, &drawing->clip, drawing->x, drawing->y, drawing->width, drawing->height,
                  image, drawing->parts, drawing->ground, drawing->mono);
    for (int32_t y = 0; y < SCENE_HEIGHT; y++) {
        for (int32_t x = 0; x < SCENE_WIDTH; x++) {
            uint32_t at = (uint32_t) (y * SCENE_WIDTH + x);
            GfxColor before = gfx_surface_unpack(&scene, scene_before[at]);

            same = same && scene_pixels[at] ==
                               gfx_surface_pack(&scene, defined_icon(drawing, image, before, x, y));
        }
    }

    return same;
}

/*
 * Pictures of any size, drawn at their own or another, turned round or not,
 * anywhere on surfaces of three layouts: each pixel by its definition,
 * whatever way gfx_icon_draw takes to it. And one as wide and high as a program can ask for, of
 * which only what is on the surface may cost anything.
 */
static void test_any_icon(void)
{
    static const GfxFormat formats[3] = {{32, {16, 8}, {8, 8}, {0, 8}},
                                         {32, {0, 8}, {8, 8}, {16, 8}},
                                         {32, {11, 5}, {5, 6}, {0, 5}}};
    GfxIconImage image;
    IconDrawing drawing;
    GfxBrush brush;
    bool as_defined = true;

    scene_seed = 3;
    for (uint32_t round = 0; round < SCENE_ROUNDS; round++) {
        random_picture(&image);
        random_drawing(&drawing, &image, &brush);
        as_defined = icon_as_defined(&drawing, &image,
                                     &formats[scene_random(2) == 0 ? 0 : scene_random(3)]) &&
                     as_defined;
    }
    host_expect("any icon, a pixel at a time", as_defined);

    drawing = (IconDrawing) {
        -3,        -2,   INT32_MAX, INT32_MAX, gfx_rect(0, 0, SCENE_WIDTH, SCENE_HEIGHT),
        DRAW_BOTH, NULL, false};
    host_expect("an icon of any size", icon_as_defined(&drawing, &image, &formats[0]));
}

/* A row of a picture as letters: black, white, the ground's grey and that inverted. */
static void expect_row(const char *what, const GfxSurface *scene, uint32_t y, const char *wanted)
{
    char got[SCENE_WIDTH + 1U] = "";
    uint32_t length = (uint32_t) strlen(wanted);

    for (uint32_t x = 0; x < length; x++) {
        GfxColor color = gfx_surface_read(scene, x, y);

        got[x] = color == 0                           ? 'K'
                 : color == GFX_RGB(255, 255, 255)    ? 'W'
                 : color == GFX_RGB(0xC0, 0xC0, 0xC0) ? 'S'
                 : color == GFX_RGB(0x3F, 0x3F, 0x3F) ? '0'
                                                      : '?';
    }
    host_expect_string(what, got, wanted);
}

static void grey_scene(GfxSurface *scene)
{
    static const GfxFormat format = {32, {16, 8}, {8, 8}, {0, 8}};

    (void) gfx_surface_init(scene, scene_pixels, SCENE_WIDTH, SCENE_HEIGHT,
                            SCENE_WIDTH * GFX_BYTES_PER_PIXEL, &format);
    for (uint32_t i = 0; i < SCENE_WIDTH * SCENE_HEIGHT; i++) {
        scene_pixels[i] = gfx_surface_pack(scene, GFX_RGB(0xC0, 0xC0, 0xC0));
    }
}

/*
 * A 48x48 cursor of one bit drawn at 32x32, as Q119CUR drew it (c48): a black
 * border, a white cross, a quarter that inverts. The cross's row goes black
 * where the row under it is clear, and its column stays white.
 */
static void test_mono_shrunk(void)
{
    static uint8_t storage[PICTURE_BYTES];
    GfxRect all = gfx_rect(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
    GfxIconImage image;
    GfxSurface scene;

    gfx_icon_layout(&image, 48, 48, true, storage);
    for (uint32_t y = 0; y < 48; y++) {
        for (uint32_t x = 0; x < 48; x++) {
            bool border = x == 0 || y == 0 || x == 47 || y == 47;
            bool cross = !border && (x == 24 || y == 24);
            bool inverted = !border && !cross && x < 24 && y < 24;

            gfx_icon_set(&image, x, y, !border && !cross,
                         cross || inverted ? GFX_RGB(255, 255, 255) : 0);
        }
    }
    grey_scene(&scene);
    gfx_icon_draw(&scene, &all, 0, 0, 32, 32, &image, DRAW_BOTH, NULL, false);
    expect_row("c48's border", &scene, 0, "KKKKKKKKKKKKKKKKKKKKKKKKKKKKKKKKSS");
    expect_row("c48's first row inside", &scene, 1, "K000000000000000WSSSSSSSSSSSSSSKSS");
    expect_row("c48's last row above the cross", &scene, 15, "K000000000000000WSSSSSSSSSSSSSSKSS");
    expect_row("c48's cross", &scene, 16, "KKKKKKKKKKKKKKKKWKKKKKKKKKKKKKKKSS");
    expect_row("c48's first row below it", &scene, 17, "KSSSSSSSSSSSSSSSWSSSSSSSSSSSSSSKSS");
    expect_row("c48's last row inside", &scene, 30, "KSSSSSSSSSSSSSSSWSSSSSSSSSSSSSSKSS");
    expect_row("c48's lower border", &scene, 31, "KKKKKKKKKKKKKKKKKKKKKKKKKKKKKKKKSS");
}

/*
 * A 16x16 icon of one bit, its first 4x4 black and the rest white or clear,
 * drawn at 15x14 (Q119MDR icon): four rows of black always, and three columns
 * upright but four turned round on either axis. At 1x1 it is black.
 */
static void test_mono_shrunk_turned(void)
{
    static const struct
    {
        const char *what;
        uint32_t turn;
        uint32_t columns;
    } ways[] = {{"upright", 0, 3},
                {"mirrored", GFX_ICON_DRAW_MIRRORED, 4},
                {"flipped", GFX_ICON_DRAW_FLIPPED, 4}};
    static uint8_t storage[PICTURE_BYTES];
    GfxRect all = gfx_rect(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
    GfxIconImage image;
    GfxSurface scene;

    gfx_icon_layout(&image, 16, 16, true, storage);
    for (uint32_t y = 0; y < 8; y++) {
        for (uint32_t x = 0; x < 8; x++) {
            gfx_icon_set(&image, x, y, false, x < 4 && y < 4 ? 0 : GFX_RGB(255, 255, 255));
        }
    }
    for (uint32_t way = 0; way < 3; way++) {
        uint32_t columns = 0;
        uint32_t rows = 0;

        grey_scene(&scene);
        gfx_icon_draw(&scene, &all, 0, 0, 15, 14, &image, DRAW_BOTH | ways[way].turn, NULL, false);
        for (uint32_t x = 0; x < 15; x++) {
            uint32_t black = 0;

            for (uint32_t y = 0; y < 14; y++) {
                black += gfx_surface_read(&scene, x, y) == 0 ? 1U : 0U;
            }
            columns += black != 0 ? 1U : 0U;
            rows = black > rows ? black : rows;
        }
        host_expect_u32(ways[way].what, columns, ways[way].columns);
        host_expect_u32("and its rows", rows, 4);
    }
    grey_scene(&scene);
    gfx_icon_draw(&scene, &all, 0, 0, 1, 1, &image, DRAW_BOTH | GFX_ICON_DRAW_FLIPPED, NULL, false);
    expect_row("one pixel of it", &scene, 0, "KS");
}

void test_gfx_icon(void)
{
    test_converted();
    test_cursors();
    test_drawn();
    test_any_icon();
    test_mono_shrunk();
    test_mono_shrunk_turned();
    test_stretch_span();
    test_freecell_small();
    test_overlay();

    load_trace();
    host_expect("Q37ICON's trace is read", trace_count > 400);
    q37_loaded = load_q37();
    host_expect("Q37ICON.EXE is read", q37_loaded);
    if (!q37_loaded || trace_count == 0) {
        return;
    }
    test_q37_choice();
    test_q37_resized();
    test_q37_cursor();
    test_q37_copy();
    test_q37_draw();
    test_q37_create();
}
