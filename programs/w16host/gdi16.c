/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's objects and a DC's state (ADR-283), in W16HOST's own Win32 calls.
 * A GDI object crosses as its low word, which GDI32 takes alone (ADR-091);
 * a DC through the host's map, since its value carries a generation GDI32
 * needs. The 16-bit structures are words where Win32's are longs: LOGPEN
 * 10 bytes, LOGBRUSH 8, BITMAP 14, LOGFONT 50.
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* What a 16-bit int holds. */
#define INT_MOST 32767
#define INT_LEAST (-32768)

#define LOGPEN16_BYTES 10U
#define LOGBRUSH16_BYTES 8U
#define BITMAP16_BYTES 14U
#define PALETTE16_BYTES 2U
#define LOGFONT16_FACE 18U
/* GetDeviceCaps' indexes that a 16-bit caller hears another answer to. */
#define BITSPIXEL16 12
#define NUMBRUSHES16 16U
#define NUMPENS16 18U
#define NUMCOLORS16 24U
#define TECHNOLOGY16 2
#define DT_RASDISPLAY16 1
#define RASTERCAPS16 38U
#define CAPS_LAST16 108U
#define RC_GDI20_STATE16 0x0020U
#define MANY_COLORS16 0x0800U

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static int16_t word_at(const uint8_t *at)
{
    return (int16_t) ((uint32_t) at[0] | (uint32_t) at[1] << 8);
}

static HGDIOBJ object_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, at);
}

HDC w16_hdc_arg(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HDC) (uintptr_t) w16_object32(host, W16HandleDc, w16_arg16(host, regs, at));
}

static cpu_next_t answer_object(GuestRegs *regs, HGDIOBJ object)
{
    w16_set_ax(regs, (uint16_t) (uintptr_t) object);

    return CpuGoOn;
}

static cpu_next_t answer_bool(GuestRegs *regs, BOOL value)
{
    w16_set_ax(regs, value ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t g16_GetStockObject(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, GetStockObject(w16_arg16(host, regs, 0)));
}

/* SelectObject(hdc, hgdiobj): the object before, or a region's kind. */
cpu_next_t g16_SelectObject(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, SelectObject(w16_hdc_arg(host, regs, 2), object_at(host, regs, 0)));
}

cpu_next_t g16_DeleteObject(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, DeleteObject(object_at(host, regs, 0)));
}

/* IsGDIObject(hobj): whether the handle names an object, a DC too. */
cpu_next_t g16_IsGDIObject(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 0);

    return answer_bool(regs, GetObjectType(object_at(host, regs, 0)) != 0 ||
                                 (dc != NULL && GetObjectType(dc) != 0));
}

cpu_next_t g16_UnrealizeObject(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, UnrealizeObject(object_at(host, regs, 0)));
}

/* CreatePen(fnPenStyle, nWidth, crColor). */
cpu_next_t g16_CreatePen(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs,
                         CreatePen((int16_t) w16_arg16(host, regs, 6),
                                   (int16_t) w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));
}

cpu_next_t g16_CreateSolidBrush(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, CreateSolidBrush(w16_arg32(host, regs, 0)));
}

/* CreateRectRgn(nLeftRect, nTopRect, nRightRect, nBottomRect). */
cpu_next_t g16_CreateRectRgn(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, CreateRectRgn((int16_t) w16_arg16(host, regs, 6),
                                             (int16_t) w16_arg16(host, regs, 4),
                                             (int16_t) w16_arg16(host, regs, 2),
                                             (int16_t) w16_arg16(host, regs, 0)));
}

/* CreateRectRgnIndirect(lprc) and CreateEllipticRgnIndirect(lprc). */
cpu_next_t g16_CreateRectRgnIndirect(W16Host *host, GuestRegs *regs)
{
    RECT box;

    return answer_object(regs, w16_read_rect(host, w16_arg32(host, regs, 0), &box)
                                   ? CreateRectRgnIndirect(&box)
                                   : NULL);
}

cpu_next_t g16_CreateEllipticRgnIndirect(W16Host *host, GuestRegs *regs)
{
    RECT box;

    return answer_object(regs, w16_read_rect(host, w16_arg32(host, regs, 0), &box)
                                   ? CreateEllipticRgnIndirect(&box)
                                   : NULL);
}

/* OffsetRgn(hrgn, nXOffset, nYOffset): the region's kind. */
cpu_next_t g16_OffsetRgn(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) OffsetRgn(object_at(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                                    (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* FillRgn(hdc, hrgn, hbr). */
cpu_next_t g16_FillRgn(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, FillRgn(w16_hdc_arg(host, regs, 4), object_at(host, regs, 2),
                                     (HBRUSH) object_at(host, regs, 0)));
}

/* RectInRegion(hrgn, lprc): whether any of the rectangle is in the region; an empty one has
 * nothing to be there (run.w16_asks). */
cpu_next_t g16_RectInRegion(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    w16_set_ax(regs, w16_read_rect(host, w16_arg32(host, regs, 0), &rect) &&
                             rect.left != rect.right && rect.top != rect.bottom &&
                             RectInRegion((HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 4), &rect)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* CombineRgn(hrgnDest, hrgnSrc1, hrgnSrc2, fnCombineMode): the result's kind. */
cpu_next_t g16_CombineRgn(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) CombineRgn(object_at(host, regs, 6), object_at(host, regs, 4),
                                     object_at(host, regs, 2), (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* SetRectRgn(hrgn, nLeftRect, nTopRect, nRightRect, nBottomRect). */
cpu_next_t g16_SetRectRgn(W16Host *host, GuestRegs *regs)
{
    return answer_bool(
        regs, SetRectRgn(object_at(host, regs, 8), (int16_t) w16_arg16(host, regs, 6),
                         (int16_t) w16_arg16(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                         (int16_t) w16_arg16(host, regs, 0)));
}

/* SelectClipRgn(hdc, hrgn): the new clipping region's kind. */
cpu_next_t g16_SelectClipRgn(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) SelectClipRgn(w16_hdc_arg(host, regs, 2), object_at(host, regs, 0)));

    return CpuGoOn;
}

/*
 * CreateBitmap(nWidth, nHeight, cPlanes, cBitsPerPel, lpvBits): its rows
 * are words as Win32's are, so the bits are given as they lie.
 */
cpu_next_t g16_CreateBitmap(W16Host *host, GuestRegs *regs)
{
    int width = (int16_t) w16_arg16(host, regs, 10);
    int height = (int16_t) w16_arg16(host, regs, 8);
    UINT planes = w16_arg16(host, regs, 6);
    UINT bits_per_pel = w16_arg16(host, regs, 4);
    uint32_t far = w16_arg32(host, regs, 0);
    const void *bits = NULL;

    if (far != 0) {
        uint32_t row = ((uint32_t) width * bits_per_pel + 15U) / 16U * 2U;
        uint32_t size = width > 0 && height > 0 ? row * (uint32_t) height * planes : 0U;

        bits = size != 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       size, false)
                         : NULL;
        if (bits == NULL) {
            w16_set_ax(regs, 0);
            return CpuGoOn;
        }
    }

    return answer_object(regs, CreateBitmap(width, height, planes, bits_per_pel, bits));
}

/* BITMAP16: type, width, height and a row's bytes in words, planes and bits in a byte each, and
 * where the bits are. */
#define BITMAP16_BYTES 14U

/* CreateBitmapIndirect(lpBitmap): rows as long as the structure says. */
cpu_next_t g16_CreateBitmapIndirect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t in[BITMAP16_BYTES];
    BITMAP shape = {0};
    uint32_t bits_far;
    uint64_t size;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, in, sizeof(in))) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    shape.bmWidth = (int16_t) (in[2] | in[3] << 8);
    shape.bmHeight = (int16_t) (in[4] | in[5] << 8);
    shape.bmWidthBytes = (int16_t) (in[6] | in[7] << 8);
    shape.bmPlanes = in[8];
    shape.bmBitsPixel = in[9];
    bits_far = in[10] | (uint32_t) in[11] << 8 | (uint32_t) in[12] << 16 | (uint32_t) in[13] << 24;
    size = shape.bmHeight > 0 && shape.bmWidthBytes > 0
               ? (uint64_t) ((uint32_t) shape.bmHeight * (uint32_t) shape.bmWidthBytes) *
                     shape.bmPlanes
               : 0U;
    if (bits_far != 0) {
        shape.bmBits = size != 0 && size <= UINT32_MAX
                           ? cpu_host_at(host->vm, (uint16_t) (bits_far >> 16),
                                         bits_far & DOS_OFFSET_MASK, (uint32_t) size, false)
                           : NULL;
        if (shape.bmBits == NULL) {
            w16_set_ax(regs, 0);
            return CpuGoOn;
        }
    }

    return answer_object(regs, CreateBitmapIndirect(&shape));
}

void w16_logfont_to32(const uint8_t *in, LOGFONTA *font)
{
    font->lfHeight = word_at(in + 0);
    font->lfWidth = word_at(in + 2);
    font->lfEscapement = word_at(in + 4);
    font->lfOrientation = word_at(in + 6);
    font->lfWeight = word_at(in + 8);
    font->lfItalic = in[10];
    font->lfUnderline = in[11];
    font->lfStrikeOut = in[12];
    font->lfCharSet = in[13];
    font->lfOutPrecision = in[14];
    font->lfClipPrecision = in[15];
    font->lfQuality = in[16];
    font->lfPitchAndFamily = in[17];
    for (uint32_t i = 0; i < LF_FACESIZE; i++) {
        font->lfFaceName[i] = (char) in[LOGFONT16_FACE + i];
    }
    font->lfFaceName[LF_FACESIZE - 1] = '\0';
}

void w16_logfont_to16(const LOGFONTA *font, uint8_t *out)
{
    put16(out + 0, (uint32_t) font->lfHeight);
    put16(out + 2, (uint32_t) font->lfWidth);
    put16(out + 4, (uint32_t) font->lfEscapement);
    put16(out + 6, (uint32_t) font->lfOrientation);
    put16(out + 8, (uint32_t) font->lfWeight);
    out[10] = font->lfItalic;
    out[11] = font->lfUnderline;
    out[12] = font->lfStrikeOut;
    out[13] = font->lfCharSet;
    out[14] = font->lfOutPrecision;
    out[15] = font->lfClipPrecision;
    out[16] = font->lfQuality;
    out[17] = font->lfPitchAndFamily;
    for (uint32_t i = 0; i < LF_FACESIZE; i++) {
        out[LOGFONT16_FACE + i] = (uint8_t) font->lfFaceName[i];
    }
}

/* CreateFontIndirect(lplf). */
cpu_next_t g16_CreateFontIndirect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t font16[W16_LOGFONT_BYTES];
    LOGFONTA font;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, font16,
                  sizeof(font16))) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    w16_logfont_to32(font16, &font);

    return answer_object(regs, CreateFontIndirectA(&font));
}

/* An object's 16-bit structure, by its kind: its size, 0 for none. */
static uint32_t object16(HGDIOBJ object, uint8_t *out)
{
    switch (GetObjectType(object)) {
    case OBJ_PEN: {
        LOGPEN pen;

        if (GetObjectA(object, sizeof(pen), &pen) != (int) sizeof(pen)) {
            return 0;
        }
        put16(out + 0, pen.lopnStyle);
        put16(out + 2, (uint32_t) pen.lopnWidth.x);
        put16(out + 4, (uint32_t) pen.lopnWidth.y);
        put32(out + 6, pen.lopnColor);
        return LOGPEN16_BYTES;
    }
    case OBJ_BRUSH: {
        LOGBRUSH brush;

        if (GetObjectA(object, sizeof(brush), &brush) != (int) sizeof(brush)) {
            return 0;
        }
        put16(out + 0, brush.lbStyle);
        put32(out + 2, brush.lbColor);
        put16(out + 6, (uint32_t) brush.lbHatch);
        return LOGBRUSH16_BYTES;
    }
    case OBJ_BITMAP: {
        BITMAP bitmap;

        if (GetObjectA(object, sizeof(bitmap), &bitmap) != (int) sizeof(bitmap)) {
            return 0;
        }
        put16(out + 0, (uint32_t) bitmap.bmType);
        put16(out + 2, (uint32_t) bitmap.bmWidth);
        put16(out + 4, (uint32_t) bitmap.bmHeight);
        put16(out + 6, (uint32_t) bitmap.bmWidthBytes);
        out[8] = (uint8_t) bitmap.bmPlanes;
        out[9] = (uint8_t) bitmap.bmBitsPixel;
        put32(out + 10, 0);
        return BITMAP16_BYTES;
    }
    case OBJ_FONT: {
        LOGFONTA font;

        if (GetObjectA(object, sizeof(font), &font) != (int) sizeof(font)) {
            return 0;
        }
        w16_logfont_to16(&font, out);
        return W16_LOGFONT_BYTES;
    }
    case OBJ_PAL: {
        WORD entries = 0;

        if (GetObjectA(object, sizeof(entries), &entries) != (int) sizeof(entries)) {
            return 0;
        }
        put16(out, entries);
        return PALETTE16_BYTES;
    }
    default:
        return 0;
    }
}

/*
 * GetObject(hgdiobj, cbBuffer, lpvObject): at most cbBuffer bytes of the
 * object's 16-bit structure and their count; with no buffer, its size.
 */
cpu_next_t g16_GetObject(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 4);
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t out[W16_LOGFONT_BYTES];
    uint32_t length = object16(object_at(host, regs, 6), out);

    if (far != 0) {
        length = size <= 0 ? 0U : length < (uint32_t) size ? length : (uint32_t) size;
        if (length != 0 &&
            !cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, out, length)) {
            length = 0;
        }
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

cpu_next_t g16_CreateCompatibleDC(W16Host *host, GuestRegs *regs)
{
    HDC dc = CreateCompatibleDC(w16_hdc_arg(host, regs, 0));

    w16_set_ax(regs, w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) dc));

    return CpuGoOn;
}

/*
 * CreateIC(lpszDriver, lpszDevice, lpszOutput, lpdvmInit): an information
 * context, held as 16-bit code holds DCs. A printer's DEVMODE is not passed
 * on: the system has no printer, and the display takes none.
 */
cpu_next_t g16_CreateIC(W16Host *host, GuestRegs *regs)
{
    const char *names[3];

    for (uint32_t i = 0; i < 3; i++) {
        uint32_t far = w16_arg32(host, regs, 12U - 4U * i);
        uint32_t length = 0;

        names[i] = far != 0 ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                            &length)
                            : NULL;
    }

    HDC dc = CreateICA(names[0], names[1], names[2], NULL);

    w16_set_ax(regs, dc != 0 ? w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) dc) : 0U);

    return CpuGoOn;
}

cpu_next_t g16_DeleteDC(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, DeleteDC(w16_hdc_arg(host, regs, 0)));
}

cpu_next_t g16_SaveDC(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) SaveDC(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* RestoreDC(hdc, nSavedDC): a negative nSavedDC counts back from the last saved. */
cpu_next_t g16_RestoreDC(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs,
                       RestoreDC(w16_hdc_arg(host, regs, 2), (int16_t) w16_arg16(host, regs, 0)));
}

cpu_next_t g16_SetBkColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, SetBkColor(w16_hdc_arg(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_SetTextColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, SetTextColor(w16_hdc_arg(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetBkColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, GetBkColor(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetTextColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, GetTextColor(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_SetBkMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs, (uint16_t) SetBkMode(w16_hdc_arg(host, regs, 2), (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetBkMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetBkMode(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* The counts that MANY_COLORS16 answers; 17 and 19, which name nothing, go with them. */
static bool counts_by_color(uint16_t index)
{
    switch (index) {
    case NUMBRUSHES16:
    case NUMBRUSHES16 + 1U:
    case NUMPENS16:
    case NUMPENS16 + 1U:
    case NUMCOLORS16:
        return true;
    default:
        return false;
    }
}

/*
 * STAND-IN: GDI32 answers nothing yet for what a display can draw (28 to 36)
 * nor for how its pixels lie (40 to 44), by which Visual Basic's runtime divides.
 */
static uint16_t display_answer(HDC dc, uint16_t index)
{
    static const uint16_t answers[][2] = {{30, 0x0023}, {32, 0x0008}, {34, 0x2004}, {36, 1},
                                          {40, 36},     {42, 36},     {44, 51}};

    for (uint32_t at = 0; at < sizeof(answers) / sizeof(answers[0]); at++) {
        if (answers[at][0] == index && GetDeviceCaps(dc, TECHNOLOGY16) == DT_RASDISPLAY16) {
            return answers[at][1];
        }
    }

    return (uint16_t) GetDeviceCaps(dc, index);
}

/*
 * GetDeviceCaps(hdc, nIndex): a word, GDI32's answer but in three places
 * (run.w16_devcaps): an index past 108 answers 0; RASTERCAPS has
 * RC_GDI20_STATE; and on a device of more than 8 bits a pixel, NUMBRUSHES,
 * NUMPENS and NUMCOLORS answer 2048 where GDI32 answers -1 or nothing. A
 * Windows 3.x program takes a NUMCOLORS of 2 or less for a monochrome screen:
 * on -1, WinMine starts black and white.
 */
cpu_next_t g16_GetDeviceCaps(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 2);
    uint16_t index = w16_arg16(host, regs, 0);
    uint16_t answer = 0;

    if (index <= CAPS_LAST16) {
        answer = display_answer(dc, index);
        if (index == RASTERCAPS16 && answer != 0) {
            answer |= RC_GDI20_STATE16;
        } else if (counts_by_color(index) && GetDeviceCaps(dc, BITSPIXEL16) > 8) {
            answer = MANY_COLORS16;
        }
    }
    w16_set_ax(regs, answer);

    return CpuGoOn;
}

/* SetMapMode(hdc, fnMapMode): the mode before; GetMapMode(hdc). */
cpu_next_t g16_SetMapMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) SetMapMode(w16_hdc_arg(host, regs, 2),
                                           (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetMapMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetMapMode(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* GetClipBox(hdc, lprc): the clip's kind, its box a RECT16. */
cpu_next_t g16_GetClipBox(W16Host *host, GuestRegs *regs)
{
    RECT rect = {0, 0, 0, 0};
    int kind = GetClipBox(w16_hdc_arg(host, regs, 4), &rect);

    w16_write_rect(host, w16_arg32(host, regs, 0), &rect);
    w16_set_ax(regs, (uint16_t) kind);

    return CpuGoOn;
}

/* IntersectClipRect and ExcludeClipRect (hdc, nLeft, nTop, nRight, nBottom): the clip's kind. */
static cpu_next_t clip_rect(W16Host *host, GuestRegs *regs, bool exclude)
{
    HDC dc = w16_hdc_arg(host, regs, 8);
    int left = (int16_t) w16_arg16(host, regs, 6);
    int top = (int16_t) w16_arg16(host, regs, 4);
    int right = (int16_t) w16_arg16(host, regs, 2);
    int bottom = (int16_t) w16_arg16(host, regs, 0);

    w16_set_ax(regs, (uint16_t) (exclude ? ExcludeClipRect(dc, left, top, right, bottom)
                                         : IntersectClipRect(dc, left, top, right, bottom)));

    return CpuGoOn;
}

cpu_next_t g16_IntersectClipRect(W16Host *host, GuestRegs *regs)
{
    return clip_rect(host, regs, false);
}

cpu_next_t g16_ExcludeClipRect(W16Host *host, GuestRegs *regs)
{
    return clip_rect(host, regs, true);
}

/* RectVisible(hdc, lprc) and PtVisible(hdc, x, y). */
cpu_next_t g16_RectVisible(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    return answer_bool(regs, w16_read_rect(host, w16_arg32(host, regs, 0), &rect) &&
                                 RectVisible(w16_hdc_arg(host, regs, 4), &rect));
}

cpu_next_t g16_PtVisible(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs,
                       PtVisible(w16_hdc_arg(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                                 (int16_t) w16_arg16(host, regs, 0)));
}

/* CreateCompatibleBitmap(hdc, nWidth, nHeight). */
cpu_next_t g16_CreateCompatibleBitmap(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, CreateCompatibleBitmap(w16_hdc_arg(host, regs, 4),
                                                      (int16_t) w16_arg16(host, regs, 2),
                                                      (int16_t) w16_arg16(host, regs, 0)));
}

/*
 * CreateFont(nHeight, nWidth, nEscapement, nOrientation, fnWeight, fdwItalic,
 * fdwUnderline, fdwStrikeOut, fdwCharSet, fdwOutputPrecision,
 * fdwClipPrecision, fdwQuality, fdwPitchAndFamily, lpszFace): the eight
 * bytes each pushed as a word.
 */
cpu_next_t g16_CreateFont(W16Host *host, GuestRegs *regs)
{
    LOGFONTA font;
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *face =
        far != 0 ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length)
                 : NULL;
    uint32_t at = 0;

    font.lfHeight = (int16_t) w16_arg16(host, regs, 28);
    font.lfWidth = (int16_t) w16_arg16(host, regs, 26);
    font.lfEscapement = (int16_t) w16_arg16(host, regs, 24);
    font.lfOrientation = (int16_t) w16_arg16(host, regs, 22);
    font.lfWeight = (int16_t) w16_arg16(host, regs, 20);
    font.lfItalic = (BYTE) w16_arg16(host, regs, 18);
    font.lfUnderline = (BYTE) w16_arg16(host, regs, 16);
    font.lfStrikeOut = (BYTE) w16_arg16(host, regs, 14);
    font.lfCharSet = (BYTE) w16_arg16(host, regs, 12);
    font.lfOutPrecision = (BYTE) w16_arg16(host, regs, 10);
    font.lfClipPrecision = (BYTE) w16_arg16(host, regs, 8);
    font.lfQuality = (BYTE) w16_arg16(host, regs, 6);
    font.lfPitchAndFamily = (BYTE) w16_arg16(host, regs, 4);
    for (; face != NULL && face[at] != '\0' && at + 1U < LF_FACESIZE; at++) {
        font.lfFaceName[at] = face[at];
    }
    font.lfFaceName[at] = '\0';

    return answer_object(regs, CreateFontIndirectA(&font));
}

cpu_next_t g16_CreatePatternBrush(W16Host *host, GuestRegs *regs)
{
    return answer_object(regs, CreatePatternBrush(object_at(host, regs, 0)));
}

/* CreateHatchBrush(fnStyle, clrref). */
cpu_next_t g16_CreateHatchBrush(W16Host *host, GuestRegs *regs)
{
    return answer_object(
        regs, CreateHatchBrush((int16_t) w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));
}

#define BS_SOLID16 0U
#define BS_NULL16 1U
#define BS_HATCHED16 2U
#define BS_PATTERN16 3U
#define NULL_BRUSH16 5

/*
 * CreateBrushIndirect(lplb): LOGBRUSH16 made by the call its style names,
 * as GDI32 has no CreateBrushIndirect of ours to take it whole.
 */
cpu_next_t g16_CreateBrushIndirect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t brush16[LOGBRUSH16_BYTES];
    HGDIOBJ brush = NULL;

    if (cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, brush16,
                 sizeof(brush16))) {
        uint32_t style = (uint16_t) word_at(brush16);
        uint32_t color = (uint32_t) (uint16_t) word_at(brush16 + 2) |
                         (uint32_t) (uint16_t) word_at(brush16 + 4) << 16;
        uint32_t hatch = (uint16_t) word_at(brush16 + 6);

        switch (style) {
        case BS_SOLID16:
            brush = CreateSolidBrush(color);
            break;
        case BS_NULL16:
            brush = GetStockObject(NULL_BRUSH16);
            break;
        case BS_HATCHED16:
            brush = CreateHatchBrush((int) hatch, color);
            break;
        case BS_PATTERN16:
            brush = CreatePatternBrush((HGDIOBJ) (uintptr_t) hatch);
            break;
        default:
            break;
        }
    }

    return answer_object(regs, brush);
}

/* CreatePenIndirect(lplgpn): LOGPEN16 made by CreatePen, likewise. */
cpu_next_t g16_CreatePenIndirect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t pen16[LOGPEN16_BYTES];

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, pen16, sizeof(pen16))) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }

    return answer_object(regs, CreatePen(word_at(pen16), word_at(pen16 + 2),
                                         (uint32_t) (uint16_t) word_at(pen16 + 6) |
                                             (uint32_t) (uint16_t) word_at(pen16 + 8) << 16));
}

/* MulDiv(nNumber, nNumerator, nDenominator): where an int cannot hold the quotient, or a division
 * by 0 has none, the int nearest to it (run.w16_muldiv). */
cpu_next_t g16_MulDiv(W16Host *host, GuestRegs *regs)
{
    int32_t product =
        (int32_t) (int16_t) w16_arg16(host, regs, 4) * (int16_t) w16_arg16(host, regs, 2);
    int32_t divisor = (int16_t) w16_arg16(host, regs, 0);
    int32_t answer = divisor != 0  ? MulDiv(product, 1, divisor)
                     : product < 0 ? INT_LEAST
                                   : INT_MOST;

    answer = answer > INT_MOST ? INT_MOST : answer < INT_LEAST ? INT_LEAST : answer;
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}
