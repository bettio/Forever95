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

/* A DIB's header and its colours at @p far, whole; NULL for a bad one. */
static const uint8_t *info_at(W16Host *host, uint32_t far, UINT usage)
{
    const uint8_t *header = header_at(host, far);

    return header != NULL ? flat_at(host, far, info_size(header, usage), false) : NULL;
}

/*
 * StretchDIBits(hdc, XDest, YDest, cxDest, cyDest, XSrc, YSrc, cxSrc, cySrc,
 * lpvBits, lpbmi, fuColorUse, fdwRop): the rows copied, 0 for a bad header
 * or bits.
 */
cpu_next_t g16_StretchDIBits(W16Host *host, GuestRegs *regs)
{
    UINT usage = w16_arg16(host, regs, 4);
    const uint8_t *info = info_at(host, w16_arg32(host, regs, 6), usage);
    const uint8_t *bits =
        info != NULL ? flat_at(host, w16_arg32(host, regs, 10), bits_size(info), false) : NULL;
    int rows = 0;

    if (bits != NULL) {
        rows =
            StretchDIBits(w16_hdc_arg(host, regs, 30), (int16_t) w16_arg16(host, regs, 28),
                          (int16_t) w16_arg16(host, regs, 26), (int16_t) w16_arg16(host, regs, 24),
                          (int16_t) w16_arg16(host, regs, 22), (int16_t) w16_arg16(host, regs, 20),
                          (int16_t) w16_arg16(host, regs, 18), (int16_t) w16_arg16(host, regs, 16),
                          (int16_t) w16_arg16(host, regs, 14), bits, (const BITMAPINFO *) info,
                          usage, w16_arg32(host, regs, 0));
    }
    w16_set_ax(regs, (uint16_t) rows);

    return CpuGoOn;
}

/* SetDIBits(hdc, hbmp, uStartScan, cScanLines, lpvBits, lpbmi, fuColorUse): the rows set. */
cpu_next_t g16_SetDIBits(W16Host *host, GuestRegs *regs)
{
    UINT usage = w16_arg16(host, regs, 0);
    UINT scans = w16_arg16(host, regs, 10);
    const uint8_t *info = info_at(host, w16_arg32(host, regs, 2), usage);
    const uint8_t *bits =
        info != NULL ? flat_at(host, w16_arg32(host, regs, 6), scans_size(info, scans), false)
                     : NULL;

    w16_set_ax(regs, bits != NULL
                         ? (uint16_t) SetDIBits(w16_hdc_arg(host, regs, 16),
                                                (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 14),
                                                w16_arg16(host, regs, 12), scans, bits,
                                                (const BITMAPINFO *) info, usage)
                         : 0U);

    return CpuGoOn;
}

/*
 * GetDIBits(hdc, hbmp, uStartScan, cScanLines, lpvBits, lpbi, fuColorUse):
 * the rows read, into a buffer that holds as many as the header is high. With
 * no buffer only the header is written, and one that names no depth has no
 * colours to be written.
 */
cpu_next_t g16_GetDIBits(W16Host *host, GuestRegs *regs)
{
    UINT usage = w16_arg16(host, regs, 0);
    uint32_t info_far = w16_arg32(host, regs, 2);
    uint32_t bits_far = w16_arg32(host, regs, 6);
    UINT scans = w16_arg16(host, regs, 10);
    const uint8_t *header = header_at(host, info_far);
    bool core = header != NULL && get32(header) == CORE_HEADER_BYTES;
    uint32_t depth = header != NULL ? get16(header + (core ? 10U : 14U)) : 0U;
    void *info = header != NULL
                     ? (void *) flat_at(host, info_far,
                                        depth != 0 ? info_size(header, usage) : get32(header), true)
                     : NULL;
    void *bits = NULL;
    int rows = 0;

    if (info != NULL && bits_far != 0) {
        int32_t height = core ? (int32_t) get16(header + 6) : (int32_t) get32(header + 8);
        uint32_t high = (uint32_t) (height < 0 ? -height : height);

        bits =
            (void *) flat_at(host, bits_far, scans_size(header, scans < high ? scans : high), true);
    }
    if (info != NULL && (bits_far == 0 || bits != NULL)) {
        rows =
            GetDIBits(w16_hdc_arg(host, regs, 16), (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 14),
                      w16_arg16(host, regs, 12), scans, bits, info, usage);
    }
    w16_set_ax(regs, (uint16_t) rows);

    return CpuGoOn;
}

/* GetBitmapBits(hbmp, cbBuffer, lpvBits) and SetBitmapBits(hbmp, cBytes, lpBits): the bytes. */
cpu_next_t g16_GetBitmapBits(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg32(host, regs, 4);
    void *bits = (void *) flat_at(host, w16_arg32(host, regs, 0), size, true);

    w16_set_dx_ax(regs, bits != NULL
                            ? (uint32_t) GetBitmapBits(
                                  (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 8), (LONG) size, bits)
                            : 0U);

    return CpuGoOn;
}

cpu_next_t g16_SetBitmapBits(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg32(host, regs, 4);
    const void *bits = flat_at(host, w16_arg32(host, regs, 0), size, false);

    w16_set_dx_ax(regs, bits != NULL
                            ? (uint32_t) SetBitmapBits(
                                  (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 8), size, bits)
                            : 0U);

    return CpuGoOn;
}

/* CreateDiscardableBitmap(hdc, nWidth, nHeight). */
cpu_next_t g16_CreateDiscardableBitmap(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) (uintptr_t) CreateDiscardableBitmap(
                         w16_hdc_arg(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                         (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* Whether a DIB of one bit a pixel has black and white for its colours, in either order. */
static bool is_black_and_white(const uint8_t *dib)
{
    bool core = get32(dib) == CORE_HEADER_BYTES;
    const uint8_t *table = dib + get32(dib);
    uint32_t step = core ? 3U : 4U;

    if (get16(dib + (core ? 10U : 14U)) != 1U) {
        return false;
    }
    for (uint32_t at = 1; at < 3U; at++) {
        if (table[at] != table[0] || table[step + at] != table[step]) {
            return false;
        }
    }

    return (table[0] == 0 && table[step] == 0xFFU) || (table[0] == 0xFFU && table[step] == 0);
}

/*
 * A resource's DIB as the bitmap that LoadBitmap makes of it: the screen's,
 * but for one in black and white, which takes the colours of the DC that it is
 * drawn on (run.w16_monobmp).
 */
static HGDIOBJ bitmap_of(HDC screen, const uint8_t *dib)
{
    const BITMAPINFO *info = (const BITMAPINFO *) dib;
    const uint8_t *bits = dib + info_size(dib, DIB_RGB_COLORS);
    bool core = get32(dib) == CORE_HEADER_BYTES;
    int width = core ? (int) get16(dib + 4) : (int) get32(dib + 4);
    int height = core ? (int) get16(dib + 6) : (int) get32(dib + 8);
    HGDIOBJ bitmap;

    if (!is_black_and_white(dib)) {
        return CreateDIBitmap(screen, (const BITMAPINFOHEADER *) dib, CBM_INIT16, bits, info,
                              DIB_RGB_COLORS);
    }
    height = height < 0 ? -height : height;
    bitmap = CreateBitmap(width, height, 1, 1, NULL);
    if (bitmap != NULL) {
        (void) SetDIBits(screen, bitmap, 0, (UINT) height, bits, info, DIB_RGB_COLORS);
    }

    return bitmap;
}

/*
 * LoadBitmap(hInstance, lpBitmapName): a module's bitmap resource, a DIB
 * with no file header; with no instance an OBM_ number, the system's own.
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

            bitmap = bitmap_of(screen, dib);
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

/* SetPaletteEntries(hpal, iStart, cEntries, lppe): how many were set. */
cpu_next_t g16_SetPaletteEntries(W16Host *host, GuestRegs *regs)
{
    UINT count = w16_arg16(host, regs, 4);
    const void *entries = flat_at(host, w16_arg32(host, regs, 0), 4U * count, false);

    w16_set_ax(regs, entries != NULL ? (uint16_t) SetPaletteEntries(
                                           (HANDLE) (uintptr_t) w16_arg16(host, regs, 8),
                                           w16_arg16(host, regs, 6), count, entries)
                                     : 0U);

    return CpuGoOn;
}

/* AnimatePalette(hpal, iStart, cEntries, lppe): those marked PC_RESERVED alone; no answer. */
cpu_next_t g16_AnimatePalette(W16Host *host, GuestRegs *regs)
{
    UINT count = w16_arg16(host, regs, 4);
    const void *entries = flat_at(host, w16_arg32(host, regs, 0), 4U * count, false);

    if (entries != NULL) {
        (void) AnimatePalette((HANDLE) (uintptr_t) w16_arg16(host, regs, 8),
                              w16_arg16(host, regs, 6), count, entries);
    }

    return CpuGoOn;
}

/* ResizePalette(hpal, cEntries). */
cpu_next_t g16_ResizePalette(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs, ResizePalette((HANDLE) (uintptr_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0))
                  ? 1U
                  : 0U);

    return CpuGoOn;
}

/* SetSystemPaletteUse(hdc, fuUse) and GetSystemPaletteUse(hdc): SYSPAL_ERROR, for a screen without
 * a palette. */
cpu_next_t g16_SetSystemPaletteUse(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs, (uint16_t) SetSystemPaletteUse(w16_hdc_arg(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetSystemPaletteUse(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetSystemPaletteUse(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* CreateDIBPatternBrush(hglbDIBPacked, fuColorSpec): the block holds the whole bitmap. */
cpu_next_t g16_CreateDIBPatternBrush(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 2);
    const uint8_t *whole = flat_at(host, (uint32_t) w16_global_selector(block) << 16,
                                   w16_global_size(host->global, block), false);

    w16_set_ax(regs, whole != NULL ? (uint16_t) (uintptr_t) CreateDIBPatternBrushPt(
                                         whole, w16_arg16(host, regs, 0))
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
