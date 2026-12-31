/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/*
 * Palettes on a screen that has none (Q34BMP palette, nearest). The default
 * palette and a halftone one hold the twenty static colours, as a halftone
 * palette did on Windows 95's True Color screen; a palette a program makes
 * keeps the entries it is given, in a frame of its maker's memory as a
 * bitmap's pixels are (ADR-250). Realizing changes nothing, and a colour is
 * its own nearest.
 */

static bool is_palette(DWORD handle, GuiGdiObject *object_out);

/* The most entries a palette is made with or resized to (PROVISIONAL). */
#define PALETTE_ENTRIES_MAX 1024U
#define PALETTE_ENTRY_SIZE 4U

typedef struct PaletteEntries
{
    bool held;
    PhysAllocator *allocator;
    PhysRange range;
} PaletteEntries;

/* One per GDI slot, taken at boot with the desktop's tables. */
static PaletteEntries *palette_stores;

bool gdi32_palette_stores_boot(PhysAllocator *allocator)
{
    palette_stores = user32_take_zeroed(allocator, GUI_GDI_CAPACITY * sizeof(*palette_stores));

    return palette_stores != NULL;
}

/* A made palette's PALETTEENTRY array, or NULL for the default and halftone ones. */
static uint8_t *entries_of(DWORD hpal)
{
    uint32_t slot;

    if (!gui_gdi_slot(&user32_desktop()->gdi, hpal, &slot) || !palette_stores[slot].held) {
        return NULL;
    }

    return phys_to_virt(palette_stores[slot].range.base);
}

GfxColor gdi32_palette_color(DWORD hpal, uint32_t index)
{
    GuiGdiObject object;
    const uint8_t *entries = entries_of(hpal);

    /* Past the end its first (Q100PAL pidx; PROVISIONAL for the indexes of a DIB's table). */
    if (entries != NULL && gui_gdi_find(&user32_desktop()->gdi, hpal, &object)) {
        const uint8_t *entry = entries + (index < object.colors ? index : 0) * PALETTE_ENTRY_SIZE;

        return GFX_RGB(entry[0], entry[1], entry[2]);
    }

    return index < GUI_PALETTE_STATIC ? gui_gdi_default_palette()[index] : GFX_RGB(0, 0, 0);
}

void gdi32_palette_freed(const GuiGdiObject *object, uint32_t slot)
{
    if (object->kind != GuiGdiPalette || !palette_stores[slot].held) {
        return;
    }
    phys_release_range(palette_stores[slot].allocator, palette_stores[slot].range);
    memset(&palette_stores[slot], 0, sizeof(palette_stores[slot]));
}

/*
 * A LOGPALETTE's entries, kept as given (PROVISIONAL: the version is not
 * looked at, and none or more than PALETTE_ENTRIES_MAX answer 0).
 */
DWORD WINAPI g32_CreatePalette(const void *plpal)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD palette = gdi32_palette_create(call.context.pid, plpal);

    gui_gateway_leave(&call);

    return palette;
}

uint32_t gdi32_palette_create(uint32_t pid, const void *plpal)
{
    uint16_t header[2];
    DWORD palette = 0;
    uint32_t slot;

    if (!process_copy_in(header, plpal, sizeof(header)) || header[1] == 0 ||
        header[1] > PALETTE_ENTRIES_MAX) {
        return 0;
    }

    User32Desktop *state = user32_desktop();
    VmSpace *space = process_space();

    palette = gui_gdi_create_palette(&state->gdi, pid, header[1]);
    if (palette != 0 && gui_gdi_slot(&state->gdi, palette, &slot)) {
        PaletteEntries *store = &palette_stores[slot];

        if (space == NULL ||
            phys_allocate_aligned_range(space->allocator, PALETTE_ENTRIES_MAX * PALETTE_ENTRY_SIZE,
                                        PHYS_FRAME_SIZE, &store->range) != PhysOk) {
            gui_gdi_delete(&state->gdi, palette, false, user32_gdi_freed, NULL);
            palette = 0;
        } else {
            store->held = true;
            store->allocator = space->allocator;
            memset(phys_to_virt(store->range.base), 0, PALETTE_ENTRIES_MAX * PALETTE_ENTRY_SIZE);
            if (!process_copy_in(phys_to_virt(store->range.base), (const uint8_t *) plpal + 4,
                                 header[1] * PALETTE_ENTRY_SIZE)) {
                gui_gdi_delete(&state->gdi, palette, false, user32_gdi_freed, NULL);
                palette = 0;
            }
        }
    }

    return palette;
}

uint32_t gdi32_palette_logpalette(DWORD hpal, uint8_t *out, uint32_t capacity)
{
    GuiGdiObject object;
    uint32_t size;

    if (!is_palette(hpal, &object)) {
        return 0;
    }
    size = 4U + object.colors * PALETTE_ENTRY_SIZE;
    if (out == NULL || size > capacity) {
        return size;
    }
    out[0] = 0x00;
    out[1] = 0x03;
    out[2] = (uint8_t) object.colors;
    out[3] = (uint8_t) (object.colors >> 8);

    const uint8_t *entries = entries_of(hpal);

    /* A palette's entries keep their flags; the stock one has none to keep. */
    for (uint32_t index = 0; index < object.colors; index++) {
        GfxColor color = gdi32_palette_color(hpal, index);
        uint8_t *entry = out + 4U + index * PALETTE_ENTRY_SIZE;

        entry[0] = (uint8_t) GFX_COLOR_RED(color);
        entry[1] = (uint8_t) GFX_COLOR_GREEN(color);
        entry[2] = (uint8_t) GFX_COLOR_BLUE(color);
        entry[3] = entries != NULL ? entries[index * PALETTE_ENTRY_SIZE + 3U] : 0;
    }

    return size;
}

/* Entries from @p iStart, as many as there are; the default and halftone palettes take none. */
DWORD WINAPI g32_SetPaletteEntries(DWORD hpal, DWORD iStart, DWORD cEntries, const void *lppe)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD set = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint8_t *entries = entries_of(hpal);

    if (entries != NULL && is_palette(hpal, &object) && iStart < object.colors) {
        uint32_t count = cEntries < object.colors - iStart ? cEntries : object.colors - iStart;

        if (process_copy_in(entries + iStart * PALETTE_ENTRY_SIZE, lppe,
                            count * PALETTE_ENTRY_SIZE)) {
            set = count;
        }
    }

    gui_gateway_leave(&call);

    return set;
}

/* PALETTEENTRY's peFlags: the entry is the program's to animate. */
#define PC_RESERVED 0x01U

/*
 * The entries marked PC_RESERVED take the new colours, the others are left
 * (PROVISIONAL, as Windows documents it). Nothing drawn changes on a screen
 * with no palette, and the answer is TRUE whatever is asked (PROVISIONAL).
 */
BOOL WINAPI g32_AnimatePalette(DWORD hPal, DWORD iStartIndex, DWORD cEntries, const void *ppe)
{
    GuiCall call;
    GuiGdiObject object;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint8_t *entries = entries_of(hPal);
    uint32_t held = entries != NULL && is_palette(hPal, &object) ? object.colors : 0;

    for (uint32_t index = 0; index < cEntries && iStartIndex + index < held; index++) {
        uint8_t *entry = entries + (iStartIndex + index) * PALETTE_ENTRY_SIZE;
        uint8_t given[PALETTE_ENTRY_SIZE];

        if (!process_copy_in(given, (const uint8_t *) ppe + index * PALETTE_ENTRY_SIZE,
                             sizeof(given))) {
            break;
        }
        if ((entry[3] & PC_RESERVED) != 0) {
            memcpy(entry, given, sizeof(given));
        }
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/* New entries are black; the default and halftone palettes keep their size (PROVISIONAL). */
BOOL WINAPI g32_ResizePalette(DWORD hpal, DWORD nEntries)
{
    GuiCall call;
    GuiGdiObject object;
    BOOL resized = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint8_t *entries = entries_of(hpal);
    GuiGdiObject *palette = gui_gdi_get(&user32_desktop()->gdi, hpal);

    if (entries != NULL && palette != NULL && is_palette(hpal, &object) && nEntries != 0 &&
        nEntries <= PALETTE_ENTRIES_MAX) {
        if (nEntries > object.colors) {
            memset(entries + object.colors * PALETTE_ENTRY_SIZE, 0,
                   (nEntries - object.colors) * PALETTE_ENTRY_SIZE);
        }
        palette->colors = nEntries;
        resized = TRUE;
    }

    gui_gateway_leave(&call);

    return resized;
}

/*
 * The entry nearest the colour, the first of equals: the least sum of the
 * squared differences of red, green and blue (PROVISIONAL: Q100GDI);
 * a handle that is no palette answers CLR_INVALID.
 */
DWORD WINAPI g32_GetNearestPaletteIndex(DWORD hpal, DWORD crColor)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD nearest = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpQuery);

    if (is_palette(hpal, &object)) {
        GfxColor color = gdi32_color(crColor);
        uint32_t best = 0xFFFFFFFFU;

        for (uint32_t index = 0; index < object.colors; index++) {
            GfxColor entry = gdi32_palette_color(hpal, index);
            int32_t red = (int32_t) GFX_COLOR_RED(entry) - (int32_t) GFX_COLOR_RED(color);
            int32_t green = (int32_t) GFX_COLOR_GREEN(entry) - (int32_t) GFX_COLOR_GREEN(color);
            int32_t blue = (int32_t) GFX_COLOR_BLUE(entry) - (int32_t) GFX_COLOR_BLUE(color);
            uint32_t distance = (uint32_t) (red * red + green * green + blue * blue);

            if (distance < best) {
                best = distance;
                nearest = index;
            }
        }
    }

    gui_gateway_leave(&call);

    return nearest;
}

/* What GetSystemPaletteEntries answers on such a screen (Q34BMP sys=256). */
#define SYSTEM_PALETTE_SIZE 256U
#define STATIC_HALF (GUI_PALETTE_STATIC / 2U)
#define SYSPAL_ERROR 0U

static bool is_palette(DWORD handle, GuiGdiObject *object_out)
{
    return gui_gdi_find(&user32_desktop()->gdi, handle, object_out) &&
           object_out->kind == GuiGdiPalette;
}

/* A PALETTEENTRY: red, green, blue, flags. */
static bool write_entry(void *entries, uint32_t at, GfxColor color)
{
    uint8_t entry[4] = {(uint8_t) GFX_COLOR_RED(color), (uint8_t) GFX_COLOR_GREEN(color),
                        (uint8_t) GFX_COLOR_BLUE(color), 0};

    return process_copy_out((uint8_t *) entries + at * 4U, entry, sizeof(entry));
}

DWORD WINAPI g32_CreateHalftonePalette(DWORD hdc)
{
    GuiCall call;
    DWORD palette = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        palette =
            gui_gdi_create_palette(&user32_desktop()->gdi, call.context.pid, GUI_PALETTE_STATIC);
    }

    gui_gateway_leave(&call);

    return palette;
}

/* The previous palette comes back: the default one for a new DC (Q34BMP oldstock). */
DWORD WINAPI g32_SelectPalette(DWORD hdc, DWORD hpal, BOOL bForceBackground)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD previous = 0;

    (void) bForceBackground;
    if (gdi32_metafile_palette(hdc, hpal, &previous)) {
        return previous;
    }
    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && is_palette(hpal, &object)) {
        previous = dc->palette;
        dc->palette = hpal;
    }

    gui_gateway_leave(&call);

    return previous;
}

/* No entry ever changes on a screen with no palette (Q34BMP real=0). */
/* A display with no palette has no colours to bring up to date (PROVISIONAL: Q100TEXT). */
BOOL WINAPI g32_UpdateColors(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    BOOL known = gdi32_own_dc(&call, hdc) != NULL ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return known;
}

DWORD WINAPI g32_RealizePalette(DWORD hdc)
{
    GuiCall call;
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_REALIZEPALETTE, NULL, 0, &recorded)) {
        return recorded ? 1U : GDI_ERROR;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD answer = gdi32_own_dc(&call, hdc) != NULL ? 0 : GDI_ERROR;

    gui_gateway_leave(&call);

    return answer;
}

/* With no buffer, the entry count; otherwise as many as fit from @p iStartIndex. */
DWORD WINAPI g32_GetPaletteEntries(DWORD hpal, DWORD iStartIndex, DWORD nEntries, void *lppe)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (is_palette(hpal, &object)) {
        if (lppe == NULL) {
            copied = object.colors;
        }
        for (uint32_t index = iStartIndex;
             lppe != NULL && index < object.colors && index < iStartIndex + nEntries; index++) {
            if (!write_entry(lppe, index - iStartIndex, gdi32_palette_color(hpal, index))) {
                break;
            }
            copied++;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * A palette screen's system palette has the static colours at both ends;
 * this one answers 256 entries laid out that way, black between
 * (PROVISIONAL: Q34BMP printed only the count).
 */
DWORD WINAPI g32_GetSystemPaletteEntries(DWORD hdc, DWORD iStartIndex, DWORD nEntries, void *lppe)
{
    GuiCall call;
    DWORD copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        if (lppe == NULL) {
            copied = SYSTEM_PALETTE_SIZE;
        }
        for (uint32_t index = iStartIndex;
             lppe != NULL && index < SYSTEM_PALETTE_SIZE && index < iStartIndex + nEntries;
             index++) {
            GfxColor color = GFX_RGB(0, 0, 0);

            if (index < STATIC_HALF) {
                color = gui_gdi_default_palette()[index];
            } else if (index >= SYSTEM_PALETTE_SIZE - STATIC_HALF) {
                color =
                    gui_gdi_default_palette()[index - (SYSTEM_PALETTE_SIZE - GUI_PALETTE_STATIC)];
            }
            if (!write_entry(lppe, index - iStartIndex, color)) {
                break;
            }
            copied++;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * A screen with no palette has no system palette to share, so a program
 * asking for the static colours' entries is refused, SYSPAL_ERROR, whatever
 * its DC, the last error left alone, as V1 measured Windows 95 at 24 bits
 * (ADR-396; Q105CDS palset).
 */
DWORD WINAPI g32_SetSystemPaletteUse(DWORD hdc, DWORD uUsage)
{
    (void) hdc;
    (void) uUsage;

    return SYSPAL_ERROR;
}

/* What it answers it reports as the use, the last error left alone (Q105CDS paluse). */
DWORD WINAPI g32_GetSystemPaletteUse(DWORD hdc)
{
    (void) hdc;

    return SYSPAL_ERROR;
}

/*
 * The colour itself, except in a memory DC whose bitmap keeps black and
 * white only (Q34BMP nearest: 100 grey black, 160 grey white).
 */
DWORD WINAPI g32_GetNearestColor(DWORD hdc, DWORD crColor)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD nearest = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GfxColor color = gdi32_dc_color(dc, crColor);
        bool mono = dc->memory && gui_gdi_find(&user32_desktop()->gdi, dc->bitmap, &object) &&
                    object.kind == GuiGdiBitmap &&
                    (object.bitmap.section ? object.bitmap.section_bpp
                                           : object.bitmap.planes * object.bitmap.bits) == 1U;

        nearest = gdi32_colorref(mono ? gfx_mono_of(color) : color);
    }

    gui_gateway_leave(&call);

    return nearest;
}
