/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An icon's or a cursor's handle as the memory it is in Windows 3.1. A program
 * locks one to read its picture, as Visual Basic does to save an icon: twelve
 * bytes say its hot spot, its size, the mask's bytes a row and the picture's
 * planes and bits a pixel; the mask follows, then the picture, as GetBitmapBits
 * has them (run.w16_iconmem). USER32's icons are no such blocks, so one is made
 * at the first lock and goes with the icon. What a program writes there changes
 * no icon (PROVISIONAL).
 */

#include "w16_handlers.h"
#include "w16_win32.h"

#define HEADER_BYTES 12U
#define ICON_SIDE_MAX 256U

struct W16IconMemory
{
    uint16_t icon;
    uint16_t block;
    W16IconMemory *next;
};

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

/* The block's bytes from the icon's two bitmaps, @p size of them; NULL for no memory. */
static uint8_t *picture_of(const ICONINFO *info, uint32_t *size)
{
    BITMAP mask;
    BITMAP color;
    bool colored = info->hbmColor != NULL;
    uint8_t *bytes = NULL;

    if (GetObjectA(info->hbmMask, sizeof(mask), &mask) == 0 ||
        (colored && GetObjectA(info->hbmColor, sizeof(color), &color) == 0) ||
        (uint32_t) mask.bmWidth > ICON_SIDE_MAX || (uint32_t) mask.bmHeight > 2U * ICON_SIDE_MAX) {
        return NULL;
    }

    /* A picture of one bit has its two planes one above the other. */
    uint32_t mask_bytes = (uint32_t) mask.bmWidthBytes * (uint32_t) mask.bmHeight;
    uint32_t color_bytes = colored ? (uint32_t) color.bmWidthBytes * (uint32_t) color.bmHeight : 0U;

    *size = HEADER_BYTES + mask_bytes + color_bytes;
    bytes = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, *size);
    if (bytes == NULL) {
        return NULL;
    }
    put16(bytes + 0, info->xHotspot);
    put16(bytes + 2, info->yHotspot);
    put16(bytes + 4, (uint32_t) mask.bmWidth);
    put16(bytes + 6, (uint32_t) mask.bmHeight / (colored ? 1U : 2U));
    put16(bytes + 8, (uint32_t) mask.bmWidthBytes);
    bytes[10] = colored ? (uint8_t) color.bmPlanes : 1U;
    bytes[11] = colored ? (uint8_t) color.bmBitsPixel : 1U;
    (void) GetBitmapBits(info->hbmMask, (LONG) mask_bytes, bytes + HEADER_BYTES);
    if (colored) {
        (void) GetBitmapBits(info->hbmColor, (LONG) color_bytes, bytes + HEADER_BYTES + mask_bytes);
    }

    return bytes;
}

static uint16_t block_of(W16Host *host, const uint8_t *bytes, uint32_t size)
{
    uint16_t block = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, size);
    uint32_t far = w16_global_lock(host->global, block);

    if (far != 0) {
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), 0, bytes, size);
        (void) w16_global_unlock(host->global, block);
    }

    return block;
}

uint16_t w16_icon_memory(W16Host *host, uint16_t icon)
{
    HICON full = (HICON) (uintptr_t) w16_object32(host, W16HandleIcon, icon);
    ICONINFO info;
    W16IconMemory *made;
    uint32_t size = 0;
    uint8_t *bytes;

    for (const W16IconMemory *kept = host->icon_memory; kept != NULL; kept = kept->next) {
        if (kept->icon == icon) {
            return kept->block;
        }
    }
    if (icon == 0 || !GetIconInfo(full, &info)) {
        return 0;
    }
    bytes = picture_of(&info, &size);
    made = bytes != NULL ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*made)) : NULL;
    if (made != NULL) {
        made->icon = icon;
        made->block = block_of(host, bytes, size);
        made->next = host->icon_memory;
        host->icon_memory = made;
    }
    if (bytes != NULL) {
        (void) HeapFree(GetProcessHeap(), 0, bytes);
    }
    (void) DeleteObject(info.hbmMask);
    if (info.hbmColor != NULL) {
        (void) DeleteObject(info.hbmColor);
    }

    return made != NULL ? made->block : 0U;
}

void w16_icon_forget(W16Host *host, uint16_t icon)
{
    for (W16IconMemory **at = &host->icon_memory; *at != NULL; at = &(*at)->next) {
        W16IconMemory *kept = *at;

        if (kept->icon == icon) {
            *at = kept->next;
            (void) w16_global_free(host->global, kept->block);
            (void) HeapFree(GetProcessHeap(), 0, kept);
            return;
        }
    }
}
