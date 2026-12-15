/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Palettes and DIBs (ADR-283), in W16HOST's own Win32 calls. LOGPALETTE,
 * PALETTEENTRY, BITMAPINFO and a DIB's bits are laid out alike in both
 * widths, so GDI32 is given them where they lie. A DIB's bits may fill a
 * huge block past 64 KiB: each of its selectors reaches the rest of the
 * block, so the first one gives them all.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define CBM_INIT16 0x04UL
#define DIB_PAL_COLORS16 1U
#define CORE_HEADER_BYTES 12U
#define INFO_HEADER_BYTES 40U
#define BI_RLE8_16 1UL
#define BI_RLE4_16 2UL
#define BI_BITFIELDS16 3UL
#define BITFIELDS_BYTES 12U
#define RT_BITMAP16 2U

static uint32_t get16(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

/* @p size bytes of 16-bit memory at @p far, in place; NULL for none or a bad pointer. */
static const uint8_t *flat_at(W16Host *host, uint32_t far, uint32_t size, bool write)
{
    if (far == 0 || size == 0) {
        return NULL;
    }

    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, write);
}

/* A DIB's header at @p far, whole; NULL for a bad pointer or an unknown header. */
static const uint8_t *header_at(W16Host *host, uint32_t far)
{
    const uint8_t *size = flat_at(host, far, 4, false);

    if (size == NULL || (get32(size) != CORE_HEADER_BYTES && get32(size) < INFO_HEADER_BYTES)) {
        return NULL;
    }

    return flat_at(host, far, get32(size), false);
}

/* The header with its colour table: its bytes, by @p usage's kind of entry. */
static uint32_t info_size(const uint8_t *header, uint32_t usage)
{
    uint32_t size = get32(header);

    if (size == CORE_HEADER_BYTES) {
        uint32_t bits = get16(header + 10);

        return size + (bits <= 8U ? (1U << bits) : 0U) * (usage == DIB_PAL_COLORS16 ? 2U : 3U);
    }

    uint32_t bits = get16(header + 14);
    uint32_t used = get32(header + 32);
    uint32_t colors = bits <= 8U && used == 0 ? 1U << bits : used;

    return size + colors * (usage == DIB_PAL_COLORS16 ? 2U : 4U) +
           (get32(header + 16) == BI_BITFIELDS16 ? BITFIELDS_BYTES : 0U);
}

/* Its bits' bytes: rows of DWORDs, or a compressed image's own size. */
static uint32_t bits_size(const uint8_t *header)
{
    uint32_t width;
    uint32_t height;
    uint32_t bits;

    if (get32(header) == CORE_HEADER_BYTES) {
        width = get16(header + 4);
        height = get16(header + 6);
        bits = get16(header + 10);
    } else {
        int32_t signed_height = (int32_t) get32(header + 8);
        uint32_t compression = get32(header + 16);

        if (compression == BI_RLE8_16 || compression == BI_RLE4_16) {
            return get32(header + 20);
        }
        width = get32(header + 4);
        height = (uint32_t) (signed_height < 0 ? -signed_height : signed_height);
        bits = get16(header + 14);
    }

    return (width * bits + 31U) / 32U * 4U * height;
}

/*
 * CreateDIBitmap(hdc, lpbmih, fdwInit, lpbInit, lpbmi, fuUsage): with
 * CBM_INIT, its bits as far as its header says they go.
 */
cpu_next_t g16_CreateDIBitmap(W16Host *host, GuestRegs *regs)
{
    const uint8_t *header = header_at(host, w16_arg32(host, regs, 14));
    DWORD init = w16_arg32(host, regs, 10);
    UINT usage = w16_arg16(host, regs, 0);
    const uint8_t *info = NULL;
    const uint8_t *bits = NULL;

    if (header == NULL) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    if ((init & CBM_INIT16) != 0) {
        uint32_t info_far = w16_arg32(host, regs, 2);
        const uint8_t *info_header = header_at(host, info_far);

        info = info_header != NULL ? flat_at(host, info_far, info_size(info_header, usage), false)
                                   : NULL;
        bits =
            info != NULL ? flat_at(host, w16_arg32(host, regs, 6), bits_size(info), false) : NULL;
        if (bits == NULL) {
            w16_set_ax(regs, 0);
            return CpuGoOn;
        }
    }
    w16_set_ax(regs, (uint16_t) (uintptr_t) CreateDIBitmap(w16_hdc_arg(host, regs, 18),
                                                           (const BITMAPINFOHEADER *) header, init,
                                                           bits, (const BITMAPINFO *) info, usage));

    return CpuGoOn;
}

/* @p rows of its bits' bytes: rows of DWORDs, or a compressed image's own size. */
static uint32_t scans_size(const uint8_t *header, uint32_t rows)
{
    bool core = get32(header) == CORE_HEADER_BYTES;
    uint32_t width = core ? get16(header + 4) : get32(header + 4);
    uint32_t bits = core ? get16(header + 10) : get16(header + 14);

    if (!core && (get32(header + 16) == BI_RLE8_16 || get32(header + 16) == BI_RLE4_16)) {
        return get32(header + 20);
    }

    return (width * bits + 31U) / 32U * 4U * rows;
}

/*
 * SetDIBitsToDevice(hdc, XDest, YDest, cx, cy, XSrc, YSrc, uStartScan,
 * cScanLines, lpvBits, lpbmi, fuColorUse): cScanLines rows of bits from
 * uStartScan; the rows set, 0 for a bad header or bits.
 */
cpu_next_t g16_SetDIBitsToDevice(W16Host *host, GuestRegs *regs)
{
    uint32_t info_far = w16_arg32(host, regs, 2);
    UINT usage = w16_arg16(host, regs, 0);
    UINT scans = w16_arg16(host, regs, 10);
    const uint8_t *header = header_at(host, info_far);
    const uint8_t *info =
        header != NULL ? flat_at(host, info_far, info_size(header, usage), false) : NULL;
    const uint8_t *bits =
        info != NULL ? flat_at(host, w16_arg32(host, regs, 6), scans_size(info, scans), false)
                     : NULL;

    if (bits == NULL) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    w16_set_ax(regs, (uint16_t) SetDIBitsToDevice(
                         w16_hdc_arg(host, regs, 26), (int16_t) w16_arg16(host, regs, 24),
                         (int16_t) w16_arg16(host, regs, 22), w16_arg16(host, regs, 20),
                         w16_arg16(host, regs, 18), (int16_t) w16_arg16(host, regs, 16),
                         (int16_t) w16_arg16(host, regs, 14), w16_arg16(host, regs, 12), scans,
                         bits, (const BITMAPINFO *) info, usage));

    return CpuGoOn;
}

/*
 * LoadBitmap(hInstance, lpBitmapName): a module's bitmap resource, a DIB
 * with no file header, made as the screen's; with no instance an OBM_
 * number, the system's own.
 */
cpu_next_t u16_LoadBitmap(W16Host *host, GuestRegs *regs)
{
    uint16_t instance = w16_arg16(host, regs, 4);
    uint32_t name = w16_arg32(host, regs, 0);
    HGDIOBJ bitmap = NULL;

    if (instance == 0) {
        if ((name >> 16) == 0) {
            bitmap = LoadBitmapA(NULL, (const char *) (uintptr_t) name);
        }
    } else {
        uint32_t length = 0;
        const uint8_t *dib = w16_resource_bytes(host, instance, RT_BITMAP16, name, &length, NULL);

        if (dib != NULL && length >= CORE_HEADER_BYTES &&
            (get32(dib) == CORE_HEADER_BYTES ||
             (length >= INFO_HEADER_BYTES && get32(dib) >= INFO_HEADER_BYTES)) &&
            info_size(dib, DIB_RGB_COLORS) + bits_size(dib) <= length) {
            HDC screen = GetDC(NULL);

            bitmap = CreateDIBitmap(screen, (const BITMAPINFOHEADER *) dib, CBM_INIT16,
                                    dib + info_size(dib, DIB_RGB_COLORS), (const BITMAPINFO *) dib,
                                    DIB_RGB_COLORS);
            (void) ReleaseDC(NULL, screen);
        }
    }
    w16_set_ax(regs, (uint16_t) (uintptr_t) bitmap);

    return CpuGoOn;
}

/* CreatePalette(lplgpl): its entries as many as it says. */
cpu_next_t g16_CreatePalette(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    const uint8_t *head = flat_at(host, far, 4, false);
    const uint8_t *palette =
        head != NULL ? flat_at(host, far, 4U + 4U * get16(head + 2), false) : NULL;

    w16_set_ax(regs, palette != NULL ? (uint16_t) (uintptr_t) CreatePalette(palette) : 0U);

    return CpuGoOn;
}

/* GetSystemPaletteEntries(hdc, wStartIndex, wNumEntries, lppe): with no buffer, their count. */
cpu_next_t g16_GetSystemPaletteEntries(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    UINT count = w16_arg16(host, regs, 4);
    void *entries = far != 0 ? (void *) flat_at(host, far, 4U * count, true) : NULL;

    w16_set_ax(regs, far == 0 || entries != NULL
                         ? (uint16_t) GetSystemPaletteEntries(
                               w16_hdc_arg(host, regs, 8), w16_arg16(host, regs, 6), count, entries)
                         : 0U);

    return CpuGoOn;
}

/* SelectPalette(hdc, hpal, bForceBackground), USER's in Win16: the palette before. */
cpu_next_t u16_SelectPalette(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) (uintptr_t) SelectPalette(
                         w16_hdc_arg(host, regs, 4), (HANDLE) (uintptr_t) w16_arg16(host, regs, 2),
                         w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* RealizePalette(hdc), USER's in Win16: the entries brought up to date. */
cpu_next_t u16_RealizePalette(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) RealizePalette(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* GetPaletteEntries(hpal, wStartIndex, wNumEntries, lppe): with no buffer, their count. */
cpu_next_t g16_GetPaletteEntries(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    UINT count = w16_arg16(host, regs, 4);
    void *entries = far != 0 ? (void *) flat_at(host, far, 4U * count, true) : NULL;

    w16_set_ax(regs,
               far == 0 || entries != NULL
                   ? (uint16_t) GetPaletteEntries((HANDLE) (uintptr_t) w16_arg16(host, regs, 8),
                                                  w16_arg16(host, regs, 6), count, entries)
                   : 0U);

    return CpuGoOn;
}
