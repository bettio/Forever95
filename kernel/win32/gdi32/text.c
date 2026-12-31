/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "font.h"
#include "gdi32_internal.h"
#include "gui_font.h"
#include "libk.h"
#include "text.h"

#include "gui_gateway.h"
#include "gui_paint.h"
#include "process.h"
#include "served.h"
#include "user32_internal.h"

/*
 * The most text one call draws or measures; the rest of a longer string is
 * left out. Windows 95 measured 277 characters whole (Q102WTXT, 1,234 pixels
 * where 256 gave 1,136); how far past that it goes is PROVISIONAL.
 */
#define TEXT_LIMIT 8192U

/*
 * The scratch a call reads its text and advances into, taken from frames
 * at boot (ADR-285): the string, the advances given, and the advances a DC
 * adds space to. One call uses them at a time, under the gateway.
 */
static char *text;
static int32_t *spacing;
static int32_t *spaced;

bool gdi32_text_scratch_boot(PhysAllocator *allocator)
{
    text = user32_take_zeroed(allocator, TEXT_LIMIT);
    spacing = user32_take_zeroed(allocator, TEXT_LIMIT * sizeof(*spacing));
    spaced = user32_take_zeroed(allocator, TEXT_LIMIT * sizeof(*spaced));

    return text != NULL && spacing != NULL && spaced != NULL;
}

static GuiGdiObjects *objects(void)
{
    return &user32_desktop()->gdi;
}

/* A font's size in pixels, never 0 for one a program asks for: 0 is the default size. */
static int32_t font_pixels(const GuiAxis *axis, int32_t size)
{
    int32_t pixels = gui_axis_device_length(axis, size);

    if (pixels == 0 && size != 0) {
        return size < 0 ? -1 : 1;
    }

    return pixels;
}

void gdi32_dc_face(const GuiDc *dc, GfxFace *face_out, GuiFontRequest *request_out)
{
    GuiFontRequest request;

    if (!gui_gdi_font_request(objects(), dc->font, &request)) {
        (void) gui_gdi_font_request(objects(), gui_gdi_stock(GUI_STOCK_SYSTEM_FONT), &request);
    } else if (gui_dc_scales(dc) && !gui_gdi_is_stock_font(dc->font)) {
        /* What a program asks for is in its own units (Q119MTX h13 to h24). */
        request.height = font_pixels(&dc->mapping.y, request.height);
        request.width = font_pixels(&dc->mapping.x, request.width);
    }
    *face_out = gui_font_choose(gfx_font_at(0), gfx_font_count(), &request);
    if (request_out != NULL) {
        *request_out = request;
    }
}

/* At most TEXT_LIMIT bytes of the caller's string, into the scratch buffer. */
static bool text_copy_in(const char *string, LONG count, uint32_t *length_out)
{
    uint32_t length = count < 0 ? 0 : (uint32_t) count;

    if (length > TEXT_LIMIT) {
        length = TEXT_LIMIT;
    }
    *length_out = length;

    return length == 0 || process_copy_in(text, string, length);
}

/*
 * Where a run's first cell goes for the DC's alignment, and where the current
 * position moves with TA_UPDATECP (Q35FONT align, cp): TA_CENTER and
 * TA_RIGHT draw back from x by half and all of the advances, TA_BOTTOM and
 * TA_BASELINE up from y by the cell and the ascent; with TA_UPDATECP the run
 * starts at the current position and that moves to the run's other end, or
 * stays for TA_CENTER (PROVISIONAL).
 *
 * It is worked out in logical units, before the mapping: the run is drawn
 * from there to the right and down however the DC's axes run, so on a turned
 * one going back means going up in numbers. Only what TA_UPDATECP adds is
 * added in any case (Q119MTX text).
 */
static void place(GuiDc *dc, const GfxFace *face, int32_t width, int32_t *x, int32_t *y)
{
    uint32_t align = dc->text_align;
    bool update = (align & TA_UPDATECP) != 0;
    const GuiAxis *down = &dc->mapping.y;
    int32_t units = gui_axis_logical_extent(&dc->mapping.x, width);
    int32_t back = gui_axis_turned(&dc->mapping.x) ? -units : units;
    int32_t up = 0;

    if (update) {
        *x = dc->position_x;
        *y = dc->position_y;
    }
    switch (align & TA_CENTER) {
    case TA_CENTER:
        *x -= back / 2;
        break;
    case TA_RIGHT:
        *x -= back;
        if (update) {
            dc->position_x = *x;
        }
        break;
    default:
        if (update) {
            dc->position_x = *x + units;
        }
        break;
    }
    switch (align & TA_BASELINE) {
    case TA_BASELINE:
        up = gui_axis_logical_measure(down, gfx_face_ascent(face));
        break;
    case TA_BOTTOM:
        up = gui_axis_logical_measure(down, gfx_face_height(face));
        break;
    default:
        break;
    }
    *y -= gui_axis_turned(down) ? -up : up;
}

/*
 * The advances a program gives, in the DC's units, as pixels: each character
 * starts where the sum of those before it comes to (PROVISIONAL).
 */
static const int32_t *advances_in_pixels(const GuiDc *dc, uint32_t length, const int32_t *dx)
{
    int32_t units = 0;
    int32_t before = 0;

    if (dx == NULL || gui_axis_moves(&dc->mapping.x)) {
        return dx;
    }
    for (uint32_t index = 0; index < length; index++) {
        units += dx[index];

        int32_t after = gui_axis_device_length(&dc->mapping.x, units);

        spaced[index] = after - before;
        before = after;
    }

    return spaced;
}

/*
 * The advances of a run the DC adds space to, SetTextCharacterExtra's after
 * each character and SetTextJustification's shared among the break
 * characters, the first ones taking what does not share evenly (ADR-250,
 * PROVISIONAL: Q100GDI); NULL when it adds none.
 */
static const int32_t *added_space(const GuiDc *dc, const GfxFace *face, uint32_t length,
                                  const int32_t *dx)
{
    GuiFontMetrics metrics;
    GuiFontRequest request;
    uint32_t seen = 0;

    if (dx != NULL || (dc->char_extra == 0 && (dc->break_extra == 0 || dc->break_count <= 0))) {
        return dx;
    }

    int32_t char_extra = gui_axis_device_length(&dc->mapping.x, dc->char_extra);
    int32_t break_extra = gui_axis_device_length(&dc->mapping.x, dc->break_extra);

    memset(&request, 0, sizeof(request));
    gui_font_metrics(face, &request, &metrics);
    for (uint32_t index = 0; index < length; index++) {
        spaced[index] = gui_font_char_width(face, (uint8_t) text[index]) + char_extra;
        if ((uint8_t) text[index] == metrics.break_char && dc->break_count > 0 &&
            break_extra != 0) {
            int32_t share = break_extra / dc->break_count;
            int32_t left = break_extra % dc->break_count;

            spaced[index] += share + ((int32_t) seen < left ? 1 : 0);
            seen++;
        }
    }

    return spaced;
}

/* Every pixel a run of text can reach: gfx_draw_text draws nothing outside its extent. */
static RECT text_reach(const GuiDc *dc, const GfxFace *face, int32_t x, int32_t y, uint32_t length,
                       const int32_t *dx)
{
    GfxRect extent =
        gfx_text_extent(face, gui_dc_screen_x(dc, x), gui_dc_screen_y(dc, y), text, length, dx);

    return (RECT) {extent.left, extent.top, extent.right, extent.bottom};
}

/*
 * One run of text into a DC: ETO_OPAQUE fills @p rect with the background
 * colour first, ETO_CLIPPED keeps the text inside it, and the text's own
 * cells are filled too unless the background mode is TRANSPARENT (Q35FONT
 * eo, ec, edx, enull). Only where the DC may draw and no window above covers
 * it (ADR-076).
 *
 * The rectangle is taken with its sides in order: programs of MFC 3.0 ask for
 * some with an extent of -1, and Windows 95 filled the column and the row they
 * name (run 12's WordPad toolbar buttons and status panes), as it does where
 * the DC's mapping turns one round (Q119MDR opaque). PROVISIONAL for
 * ETO_CLIPPED, which nothing has measured.
 */
static void text_out(GuiDc *dc, int32_t x, int32_t y, uint32_t options, const RECT *rect,
                     uint32_t length, const int32_t *dx)
{
    RECT area = {0, 0, 0, 0};
    GfxFace face;
    GfxSurface *surface = user32_dc_surface(dc);
    RECT limit = dc->clip;
    GuiRegion visible;
    User32Parts parts;
    const GuiRegion *part;

    if (rect != NULL) {
        area = gui_dc_screen_area(dc, *rect);
    }
    gdi32_dc_face(dc, &face, NULL);
    dx = added_space(dc, &face, length, advances_in_pixels(dc, length, dx));
    place(dc, &face, gfx_text_width(&face, text, length, dx), &x, &y);
    if (surface == NULL) {
        return;
    }
    if (rect != NULL && (options & ETO_OPAQUE) != 0) {
        user32_dc_drawing(dc, gui_rect_intersect(limit, area));
        if (user32_dc_visible(dc, gui_rect_intersect(limit, area), &visible)) {
            user32_dc_begin(dc, &visible);
            user32_parts_begin(&parts, dc, &visible);
            while ((part = user32_parts_next(&parts)) != NULL) {
                gui_paint_fill(surface, part, area, dc->background_color);
            }
            user32_dc_end(dc, &visible, area);
        }
    }
    if (rect != NULL && (options & ETO_CLIPPED) != 0) {
        limit = gui_rect_intersect(limit, area);
    }
    if (length == 0) {
        return;
    }

    RECT reach = text_reach(dc, &face, x, y, length, dx);

    user32_dc_drawing(dc, limit);
    if (user32_dc_visible(dc, gui_rect_intersect(limit, reach), &visible)) {
        const GfxColor *background =
            dc->background_mode == GUI_BK_OPAQUE ? &dc->background_color : NULL;

        user32_dc_begin(dc, &visible);
        user32_parts_begin(&parts, dc, &visible);
        while ((part = user32_parts_next(&parts)) != NULL) {
            gui_paint_text_face(surface, part, gui_dc_screen_x(dc, x), gui_dc_screen_y(dc, y),
                                &face, text, length, dx, dc->text_color, background);
        }
        user32_dc_end(dc, &visible, reach);
    }
}

/*
 * One call is one semantic drawing operation, never a pixel at a time
 * (documents/02 §16): the run is drawn in the face the DC's font maps to, at
 * the DC's alignment, in its text colour.
 */
BOOL WINAPI g32_TextOutA(DWORD hdc, LONG nXStart, LONG nYStart, const char *lpString,
                         LONG cchString)
{
    GuiCall call;
    BOOL drawn = FALSE;
    uint32_t length;

    if (gdi32_metafile_text(hdc, nXStart, nYStart, 0, NULL, lpString, (DWORD) cchString, NULL,
                            false, &drawn)) {
        return drawn;
    }

    gui_gateway_enter(&call, GuiOpTextOut);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && text_copy_in(lpString, cchString, &length)) {
        text_out(dc, nXStart, nYStart, 0, NULL, length, NULL);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_ExtTextOutA(DWORD hdc, LONG X, LONG Y, DWORD fuOptions, const RECT *lprc,
                            const char *lpString, DWORD cbCount, const LONG *lpDx)
{
    GuiCall call;
    BOOL drawn = FALSE;
    RECT rect;
    uint32_t length;

    if (gdi32_metafile_text(hdc, X, Y, fuOptions, lprc, lpString, cbCount, lpDx, true, &drawn)) {
        return drawn;
    }

    gui_gateway_enter(&call, GuiOpTextOut);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    bool has_rect = lprc != NULL && (fuOptions & (ETO_OPAQUE | ETO_CLIPPED)) != 0;

    if (dc != NULL && (!has_rect || process_copy_in(&rect, lprc, sizeof(rect))) &&
        text_copy_in(lpString, (LONG) cbCount, &length) &&
        (lpDx == NULL || length == 0 || process_copy_in(spacing, lpDx, length * sizeof(LONG)))) {
        text_out(dc, X, Y, fuOptions, has_rect ? &rect : NULL, length,
                 lpDx != NULL ? spacing : NULL);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * A record's text drawn as ExtTextOutA draws, for a metafile playing: the
 * text at its program address, the rectangle and advances the kernel's own.
 */
BOOL gdi32_text_out_from(DWORD hdc, LONG x, LONG y, DWORD options, const RECT *rect,
                         uint32_t string, uint32_t count, const LONG *dx)
{
    GuiCall call;
    BOOL drawn = FALSE;
    uint32_t length;

    gui_gateway_enter(&call, GuiOpTextOut);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && text_copy_in((const char *) (uintptr_t) string, (LONG) count, &length)) {
        if (dx != NULL) {
            memcpy(spacing, dx, length * sizeof(LONG));
        }
        text_out(dc, x, y, options, rect, length, dx != NULL ? spacing : NULL);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/* The DC's face in the DC's units, as GetTextMetricsA tells it (Q35FONT, Q119MTX tm). */
BOOL WINAPI g32_GetTextMetricsA(DWORD hdc, TEXTMETRICA *lptm)
{
    GuiCall call;
    BOOL answered = FALSE;
    TEXTMETRICA metrics;

    if (gdi32_metafile_dc(hdc)) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GfxFace face;
        GuiFontRequest request;
        GuiFontMetrics font;
        const GuiAxis *across = &dc->mapping.x;
        const GuiAxis *down = &dc->mapping.y;

        gdi32_dc_face(dc, &face, &request);
        gui_font_metrics(&face, &request, &font);
        memset(&metrics, 0, sizeof(metrics));
        metrics.tmHeight = gui_axis_logical_measure(down, font.height);
        metrics.tmAscent = gui_axis_logical_measure(down, font.ascent);
        metrics.tmDescent = gui_axis_logical_measure(down, font.descent);
        metrics.tmInternalLeading = gui_axis_logical_measure(down, font.internal_leading);
        metrics.tmExternalLeading = gui_axis_logical_measure(down, font.external_leading);
        metrics.tmAveCharWidth = gui_axis_logical_measure(across, font.average_width);
        metrics.tmMaxCharWidth = gui_axis_logical_measure(across, font.maximum_width);
        metrics.tmWeight = font.weight;
        metrics.tmOverhang = gui_axis_logical_measure(across, font.overhang);
        metrics.tmDigitizedAspectX = font.digitized_aspect_x;
        metrics.tmDigitizedAspectY = font.digitized_aspect_y;
        metrics.tmFirstChar = font.first_char;
        metrics.tmLastChar = font.last_char;
        metrics.tmDefaultChar = font.default_char;
        metrics.tmBreakChar = font.break_char;
        metrics.tmItalic = font.italic;
        metrics.tmUnderlined = font.underlined;
        metrics.tmStruckOut = font.struck_out;
        metrics.tmPitchAndFamily = font.pitch_and_family;
        metrics.tmCharSet = font.charset;
        answered = process_copy_out(lptm, &metrics, sizeof(metrics)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/*
 * The advances and the overhang across, the cell down; an empty string is
 * 0 by 0 (Q35FONT ext, extent, extent0). GetTextExtentPoint32A answers the
 * same on Windows 95.
 */
/*
 * A metafile DC has no face to measure: the metric calls answer FALSE there,
 * and write nothing (PROVISIONAL: Q100META).
 */
static BOOL extent(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize)
{
    GuiCall call;
    BOOL answered = FALSE;
    uint32_t length;

    if (gdi32_metafile_dc(hdc)) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && cbString >= 0 && text_copy_in(lpString, cbString, &length)) {
        GfxFace face;
        SIZE size = {0, 0};

        gdi32_dc_face(dc, &face, NULL);
        if (length != 0) {
            size.cx = gfx_text_width(&face, text, length, added_space(dc, &face, length, NULL)) +
                      gfx_face_overhang(&face);
            size.cx = gui_axis_logical_extent(&dc->mapping.x, size.cx);
            size.cy = gui_axis_logical_extent(&dc->mapping.y, gfx_face_height(&face));
        }
        answered = process_copy_out(lpSize, &size, sizeof(size)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

BOOL WINAPI g32_GetTextExtentPointA(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize)
{
    return extent(hdc, lpString, cbString, lpSize);
}

BOOL WINAPI g32_GetTextExtentPoint32A(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize)
{
    return extent(hdc, lpString, cbString, lpSize);
}

/* Each character's advance and the overhang (Q35FONT ext cw, widths). */
BOOL WINAPI g32_GetCharWidthA(DWORD hdc, DWORD iFirstChar, DWORD iLastChar, LONG *lpBuffer)
{
    GuiCall call;
    BOOL answered = FALSE;

    if (gdi32_metafile_dc(hdc)) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && iFirstChar <= iLastChar && iLastChar <= 0xFFU) {
        GfxFace face;

        gdi32_dc_face(dc, &face, NULL);
        for (uint32_t byte = iFirstChar; byte <= iLastChar; byte++) {
            spacing[byte - iFirstChar] = gui_axis_logical_measure(
                &dc->mapping.x, gui_font_char_width(&face, (uint8_t) byte));
        }
        answered = process_copy_out(lpBuffer, spacing, (iLastChar - iFirstChar + 1U) * sizeof(LONG))
                       ? TRUE
                       : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/*
 * The face the DC's font maps to, not the one asked for (Q35FONT ext face),
 * cut to @p nCount bytes with its NUL. The answer counts what was copied, the
 * NUL included, or what would be with no buffer (PROVISIONAL: Q35FONT does
 * not print it).
 */
LONG WINAPI g32_GetTextFaceA(DWORD hdc, LONG nCount, char *lpFaceName)
{
    GuiCall call;
    LONG answer = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GfxFace face;

        GuiFontRequest request;

        gdi32_dc_face(dc, &face, &request);

        /* A stand-in answers its own name, as the TrueType face would (STAND-IN until TrueType). */
        const char *name = gui_font_stand_in_of(request.face) != NULL
                               ? gui_font_stand_in_of(request.face)
                               : face.font->face;
        uint32_t length = (uint32_t) strlen(name);

        if (lpFaceName == NULL) {
            answer = (LONG) length + 1;
        } else if (nCount > 0) {
            uint32_t copied = (uint32_t) nCount - 1U < length ? (uint32_t) nCount - 1U : length;

            memcpy(text, name, copied);
            text[copied] = '\0';
            answer = process_copy_out(lpFaceName, text, copied + 1U) ? (LONG) copied + 1 : 0;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/* Alignment is the DC's, from TA_TOP | TA_LEFT; the previous one comes back (Q35FONT cp prev). */
DWORD WINAPI g32_SetTextAlign(DWORD hdc, DWORD fMode)
{
    GuiCall call;
    DWORD previous = GDI_ERROR;
    const uint32_t mode[] = {fMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETTEXTALIGN, mode, 1, &recorded)) {
        return (DWORD) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = dc->text_align;
        dc->text_align = fMode & TEXT_ALIGN_BITS;
    }

    gui_gateway_leave(&call);

    return previous;
}

/* Where MoveToEx, LineTo and TextOutA with TA_UPDATECP left the pen (Q35FONT cp pos). */
BOOL WINAPI g32_GetCurrentPositionEx(DWORD hdc, POINT *lpPoint)
{
    GuiCall call;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        POINT point = {dc->position_x, dc->position_y};

        answered = process_copy_out(lpPoint, &point, sizeof(point)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/* A font made from the caller's LOGFONTA, kept as given for GetObjectA. */
DWORD WINAPI g32_CreateFontIndirectA(const void *lplf)
{
    GuiCall call;
    uint8_t logfont[GUI_LOGFONT_SIZE];
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (lplf != NULL && process_copy_in(logfont, lplf, sizeof(logfont))) {
        made = gui_gdi_create_font(objects(), call.context.pid, logfont);
    }

    gui_gateway_leave(&call);

    return made;
}

/* The extra space after each character; the one before is answered (0x80000000 for no DC). */
LONG WINAPI g32_SetTextCharacterExtra(DWORD hdc, LONG nCharExtra)
{
    const uint32_t extra[] = {(uint32_t) nCharExtra};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETTEXTCHAREXTRA, extra, 1, &recorded)) {
        return recorded;
    }

    GuiCall call;
    LONG previous = (LONG) 0x80000000U;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = dc->char_extra;
        dc->char_extra = nCharExtra;
    }

    gui_gateway_leave(&call);

    return previous;
}

/* The pixels each later run shares among that many break characters; 0, 0 stops it. */
BOOL WINAPI g32_SetTextJustification(DWORD hdc, LONG nBreakExtra, LONG nBreakCount)
{
    const uint32_t spread[] = {(uint32_t) nBreakCount, (uint32_t) nBreakExtra};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETTEXTJUSTIFICATION, spread, 2, &recorded)) {
        return recorded;
    }

    GuiCall call;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        dc->break_extra = nBreakExtra;
        dc->break_count = nBreakCount;
        set = TRUE;
    }

    gui_gateway_leave(&call);

    return set;
}

/*
 * Kept and the one before answered; every face here has the screen's
 * aspect, so ASPECT_FILTERING chooses no other (GDI_ERROR for no DC).
 */
DWORD WINAPI g32_SetMapperFlags(DWORD hdc, DWORD dwFlag)
{
    const uint32_t flags[] = {dwFlag, dwFlag >> 16};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETMAPPERFLAGS, flags, 2, &recorded)) {
        return (DWORD) recorded;
    }

    GuiCall call;
    DWORD previous = GDI_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = dc->mapper_flags;
        dc->mapper_flags = dwFlag;
    }

    gui_gateway_leave(&call);

    return previous;
}

/*
 * TrueType's measures. Every face here is a raster one, for which Windows 95
 * answers FALSE and 0 (PROVISIONAL: Q100TEXT).
 */
BOOL WINAPI g32_GetCharABCWidthsA(DWORD hdc, DWORD uFirstChar, DWORD uLastChar, void *lpabc)
{
    (void) hdc;
    (void) uFirstChar;
    (void) uLastChar;
    (void) lpabc;

    return FALSE;
}

DWORD WINAPI g32_GetOutlineTextMetricsA(DWORD hdc, DWORD cbData, void *lpOTM)
{
    (void) hdc;
    (void) cbData;
    (void) lpOTM;

    return 0;
}

#define TCI_SRCCHARSET 1U
#define TCI_SRCCODEPAGE 2U
#define TCI_SRCFONTSIG 3U
#define CHARSETINFO_SIZE 32U
#define CHARSETINFO_SIGNATURE 0x18U

/*
 * Each character set, its code page and its FONTSIGNATURE bit, as Win32
 * documents them.
 */
typedef struct
{
    uint32_t charset;
    uint32_t code_page;
    uint32_t signature;
} CharsetEntry;

/* clang-format off */
static const CharsetEntry charsets[] = {
    {0, 1252, 0x00000001},
    {128, 932, 0x00020000},
    {129, 949, 0x00080000},
    {130, 1361, 0x00200000},
    {134, 936, 0x00040000},
    {136, 950, 0x00100000},
    {177, 1255, 0x00000020},
    {178, 1256, 0x00000040},
    {161, 1253, 0x00000008},
    {162, 1254, 0x00000010},
    {186, 1257, 0x00000080},
    {238, 1250, 0x00000002},
    {204, 1251, 0x00000004},
    {222, 874, 0x00010000},
};
/* clang-format on */

static const CharsetEntry *charset_of(uint32_t which, uint32_t key)
{
    for (uint32_t index = 0; index < sizeof(charsets) / sizeof(charsets[0]); index++) {
        uint32_t value = which == TCI_SRCCHARSET    ? charsets[index].charset
                         : which == TCI_SRCCODEPAGE ? charsets[index].code_page
                                                    : charsets[index].signature;

        if (value == key) {
            return &charsets[index];
        }
    }

    return NULL;
}

/*
 * The CHARSETINFO must be writable (PROVISIONAL), and the signature's other
 * fields are zeroed whatever follows. The source is a character set or a code
 * page in the pointer's own low word, or for TCI_SRCFONTSIG a FONTSIGNATURE's
 * code page bits read through it, with nothing in their second DWORD; it is
 * looked up in the table, the first exact match taken (Q100NLS, tci). Any
 * other kind answers FALSE, and so does TCI_SRCLOCALE, which Windows 95
 * answers for 409h.
 */
BOOL WINAPI g32_TranslateCharsetInfo(DWORD *lpSrc, void *lpCs, DWORD dwFlags)
{
    static const uint8_t zeros[16];
    uint8_t *out = lpCs;
    uint32_t key = (uint32_t) (uintptr_t) lpSrc & 0xFFFFU;
    const CharsetEntry *entry = NULL;

    if (!process_user_writable(lpCs, CHARSETINFO_SIZE) ||
        !process_copy_out(out + 8, zeros, sizeof(zeros)) ||
        !process_copy_out(out + CHARSETINFO_SIGNATURE + 4U, zeros, 4)) {
        return FALSE;
    }
    if (dwFlags == TCI_SRCCHARSET || dwFlags == TCI_SRCCODEPAGE) {
        entry = charset_of(dwFlags, key);
    } else if (dwFlags == TCI_SRCFONTSIG) {
        DWORD signature[2];

        if (process_copy_in(signature, lpSrc, sizeof(signature)) && signature[1] == 0) {
            entry = charset_of(TCI_SRCFONTSIG, signature[0]);
        }
    }
    if (entry == NULL) {
        return FALSE;
    }

    DWORD answer[2] = {entry->charset, entry->code_page};

    return process_copy_out(out, answer, sizeof(answer)) &&
                   process_copy_out(out + CHARSETINFO_SIGNATURE, &entry->signature, 4)
               ? TRUE
               : FALSE;
}

/* What EnumFontFamiliesA hands each callback: an ENUMLOGFONTA, then a NEWTEXTMETRICA. */
#define ENUM_LOGFONT_SIZE 156U
#define NEW_TEXT_METRIC_SIZE 72U
#define RASTER_FONTTYPE 1U
#define TRUETYPE_FONTTYPE 4U
#define OUT_STROKE_PRECIS 3U
#define CLIP_STROKE_PRECIS 2U
#define DRAFT_QUALITY 1U
#define TMPF_FIXED_PITCH 1U
#define TMPF_VECTOR 2U
#define TMPF_TRUETYPE 4U
#define FIXED_PITCH 1U
#define VARIABLE_PITCH 2U
#define NTM_REGULAR 0x40U

static uint8_t enum_payload[ENUM_LOGFONT_SIZE + NEW_TEXT_METRIC_SIZE];

static void put_s32(uint8_t *out, uint32_t offset, int32_t value)
{
    for (uint32_t index = 0; index < 4; index++) {
        out[offset + index] = (uint8_t) ((uint32_t) value >> (8U * index));
    }
}

/*
 * One strike as EnumFontFamiliesA describes it: its LOGFONTA with the
 * strike's height, weight, character set and pitch and family (Q35FONT fam,
 * fsize: System 16, 700, 0, 34), its full name the face; and its TEXTMETRICA.
 * What Q35FONT did not print is PROVISIONAL.
 */
static void describe_strike(const GfxFont *font)
{
    GfxFace face = gfx_face_plain(font);
    GuiFontRequest request;
    GuiFontMetrics metrics;
    uint8_t *logfont = enum_payload;
    uint8_t *tm = enum_payload + ENUM_LOGFONT_SIZE;
    uint32_t length = (uint32_t) strlen(font->face);

    memset(enum_payload, 0, sizeof(enum_payload));
    memset(&request, 0, sizeof(request));
    request.weight = font->weight;
    gui_font_metrics(&face, &request, &metrics);
    put_s32(logfont, 0, font->height);
    put_s32(logfont, 4, font->average_width);
    put_s32(logfont, 16, font->weight);
    logfont[23] = font->charset;
    logfont[27] = (uint8_t) ((font->pitch_and_family & 0xF0U) |
                             ((font->pitch_and_family & 1U) != 0 ? VARIABLE_PITCH : FIXED_PITCH));
    memcpy(logfont + 28, font->face, length < 31U ? length : 31U);
    memcpy(logfont + 60, font->face, length < 63U ? length : 63U);
    memcpy(logfont + 124, "Regular", 7);
    put_s32(tm, 0, metrics.height);
    put_s32(tm, 4, metrics.ascent);
    put_s32(tm, 8, metrics.descent);
    put_s32(tm, 12, metrics.internal_leading);
    put_s32(tm, 16, metrics.external_leading);
    put_s32(tm, 20, metrics.average_width);
    put_s32(tm, 24, metrics.maximum_width);
    put_s32(tm, 28, metrics.weight);
    put_s32(tm, 32, metrics.overhang);
    put_s32(tm, 36, metrics.digitized_aspect_x);
    put_s32(tm, 40, metrics.digitized_aspect_y);
    tm[44] = metrics.first_char;
    tm[45] = metrics.last_char;
    tm[46] = metrics.default_char;
    tm[47] = metrics.break_char;
    tm[51] = metrics.pitch_and_family;
    tm[52] = metrics.charset;
    put_s32(tm, 56, NTM_REGULAR);
    put_s32(tm, 64, metrics.height);
}

/*
 * A stand-in for one of Windows 95's TrueType families, described by the
 * strike it is drawn with under its own name and family, with the precisions
 * and quality Windows 95 enumerates a TrueType face with and its metric's
 * TrueType bits (STAND-IN until TrueType; PROVISIONAL: Q100GDI). Its LOGFONTA
 * keeps the strike's height; selected, it measures as that raster face.
 */
static void describe_stand_in(uint32_t index, const GfxFont *strike)
{
    const char *name = gui_font_stand_in_name(index);
    uint32_t length = (uint32_t) strlen(name);
    uint8_t family = gui_font_stand_in_family(index);

    describe_strike(strike);
    memset(enum_payload + 28, 0, 32);
    memset(enum_payload + 60, 0, 64);
    memcpy(enum_payload + 28, name, length);
    memcpy(enum_payload + 60, name, length);
    enum_payload[24] = OUT_STROKE_PRECIS;
    enum_payload[25] = CLIP_STROKE_PRECIS;
    enum_payload[26] = DRAFT_QUALITY;
    enum_payload[27] = family;
    enum_payload[ENUM_LOGFONT_SIZE + 51] =
        (uint8_t) ((family & 0xF0U) | TMPF_TRUETYPE | TMPF_VECTOR |
                   ((family & 3U) == VARIABLE_PITCH ? TMPF_FIXED_PITCH : 0U));
}

static bool name_is(const char *name, const char *family)
{
    for (uint32_t at = 0;; at++) {
        char one = name[at];
        char other = family[at];

        if ((one >= 'a' && one <= 'z' ? one - 'a' + 'A' : one) !=
            (other >= 'a' && other <= 'z' ? other - 'a' + 'A' : other)) {
            return false;
        }
        if (one == '\0') {
            return true;
        }
    }
}

static bool face_is(const GfxFont *font, const char *family)
{
    for (uint32_t at = 0;; at++) {
        char one = font->face[at];
        char other = family[at];

        if ((one >= 'a' && one <= 'z' ? one - 'a' + 'A' : one) !=
            (other >= 'a' && other <= 'z' ? other - 'a' + 'A' : other)) {
            return false;
        }
        if (one == '\0') {
            return true;
        }
    }
}

/*
 * With no family, one callback a face, its first strike, in the order the
 * faces were loaded; with one, a callback for each of its strikes (Q35FONT
 * fam, fsize). Every face here is a raster one. The answer is the last
 * callback's, 1 when there was none (PROVISIONAL); a callback answering 0
 * stops it.
 */
static LONG enumerate_faces(DWORD hdc, const char *lpszFamily, DWORD lpEnumFontFamProc, LONG lParam)
{
    GuiCall call;
    char family[GUI_FONT_FACE_SIZE];
    LONG answer = 1;
    bool named = lpszFamily != NULL;

    gui_gateway_enter(&call, GuiOpEnumFonts);

    if (gdi32_own_dc(&call, hdc) == NULL ||
        (named && process_user_string(family, sizeof(family), lpszFamily) != UserAccessOk)) {
        gui_gateway_leave(&call);
        return 0;
    }

    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);
        bool earlier = false;

        for (uint32_t before = 0; !named && before < index; before++) {
            earlier = earlier || face_is(gfx_font_at(before), font->face);
        }
        if (named ? !face_is(font, family) : earlier) {
            continue;
        }

        /* The payload's address becomes argument 0, the ENUMLOGFONTA's. */
        uint32_t address = process_call_user_payload_address(sizeof(enum_payload));
        uint32_t arguments[4] = {0, address + ENUM_LOGFONT_SIZE, RASTER_FONTTYPE,
                                 (uint32_t) lParam};
        uint32_t result = 0;

        describe_strike(font);
        if (!gui_gateway_call_back(&call, lpEnumFontFamProc, arguments, enum_payload,
                                   sizeof(enum_payload), 0, NULL, &result)) {
            process_abort("font enumeration depth");
        }
        answer = (LONG) result;
        if (result == 0) {
            break;
        }
    }
    /*
     * After the raster faces, the stand-ins for Windows 95's TrueType
     * families (STAND-IN until TrueType).
     */
    for (uint32_t index = 0; answer != 0 && index < gui_font_stand_in_count(); index++) {
        const GfxFont *strike = gui_font_stand_in_strike(gfx_font_at(0), gfx_font_count(), index);

        if (strike == NULL || (named && !name_is(gui_font_stand_in_name(index), family))) {
            continue;
        }

        uint32_t address = process_call_user_payload_address(sizeof(enum_payload));
        uint32_t arguments[4] = {0, address + ENUM_LOGFONT_SIZE, TRUETYPE_FONTTYPE,
                                 (uint32_t) lParam};
        uint32_t result = 0;

        describe_stand_in(index, strike);
        if (!gui_gateway_call_back(&call, lpEnumFontFamProc, arguments, enum_payload,
                                   sizeof(enum_payload), 0, NULL, &result)) {
            process_abort("font enumeration depth");
        }
        answer = (LONG) result;
    }

    gui_gateway_leave(&call);

    return answer;
}

LONG WINAPI g32_EnumFontFamiliesA(DWORD hdc, const char *lpszFamily, DWORD lpEnumFontFamProc,
                                  LONG lParam)
{
    return enumerate_faces(hdc, lpszFamily, lpEnumFontFamProc, lParam);
}

/*
 * How EnumFontsA and EnumFontFamiliesA differ on Windows 95 was not measured:
 * they walk the same faces here (PROVISIONAL). EnumFontsA's callback's
 * LOGFONTA and TEXTMETRICA are where an ENUMLOGFONTA and a NEWTEXTMETRICA
 * begin, so one payload serves both.
 */
LONG WINAPI g32_EnumFontsA(DWORD hdc, const char *lpFaceName, DWORD lpFontFunc, LONG lParam)
{
    return enumerate_faces(hdc, lpFaceName, lpFontFunc, lParam);
}

/* What EnumFontFamiliesExA hands each callback: an ENUMLOGFONTEXA, then a NEWTEXTMETRICEXA. */
#define ENUM_LOGFONT_EX_SIZE 188U
#define ENUM_SCRIPT_OFFSET 156U
#define NEW_TEXT_METRIC_EX_SIZE 96U
#define DEFAULT_CHARSET 1U
#define OEM_CHARSET 255U
#define SYMBOL_CHARSET 2U
#define ANSI_CHARSET_VALUE 0U

static uint8_t enum_ex_payload[ENUM_LOGFONT_EX_SIZE + NEW_TEXT_METRIC_EX_SIZE];

/* elfScript's name for a character set (PROVISIONAL: Windows 95's words, Q100GDI). */
static const char *script_of(uint8_t charset)
{
    if (charset == OEM_CHARSET) {
        return "OEM/DOS";
    }
    if (charset == SYMBOL_CHARSET) {
        return "Symbol";
    }

    return "Western";
}

/*
 * EnumFontFamiliesA's walk with the LOGFONTA's character set as a filter,
 * DEFAULT_CHARSET for every one, and the longer ENUMLOGFONTEXA, its script
 * named, and NEWTEXTMETRICEXA, an empty signature after it, for raster faces
 * (ADR-250, PROVISIONAL: Q100GDI). The flags are reserved.
 */
LONG WINAPI g32_EnumFontFamiliesExA(DWORD hdc, const void *lpLogfont, DWORD lpEnumFontFamExProc,
                                    LONG lParam, DWORD dwFlags)
{
    GuiCall call;
    uint8_t asked[GUI_LOGFONT_SIZE];
    char family[GUI_FONT_FACE_SIZE];
    LONG answer = 1;

    (void) dwFlags;
    if (!process_copy_in(asked, lpLogfont, sizeof(asked))) {
        return 0;
    }
    memcpy(family, asked + 28, sizeof(family) < 32U ? sizeof(family) : 32U);
    family[sizeof(family) - 1U] = '\0';

    bool named = family[0] != '\0';
    uint8_t charset = asked[23];

    gui_gateway_enter(&call, GuiOpEnumFonts);

    if (gdi32_own_dc(&call, hdc) == NULL) {
        gui_gateway_leave(&call);
        return 0;
    }

    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);
        bool earlier = false;

        for (uint32_t before = 0; !named && before < index; before++) {
            earlier = earlier || face_is(gfx_font_at(before), font->face);
        }
        if ((named ? !face_is(font, family) : earlier) ||
            (charset != DEFAULT_CHARSET && font->charset != charset)) {
            continue;
        }

        uint32_t address = process_call_user_payload_address(sizeof(enum_ex_payload));
        uint32_t arguments[4] = {0, address + ENUM_LOGFONT_EX_SIZE, RASTER_FONTTYPE,
                                 (uint32_t) lParam};
        uint32_t result = 0;
        const char *script = script_of(font->charset);

        describe_strike(font);
        memset(enum_ex_payload, 0, sizeof(enum_ex_payload));
        memcpy(enum_ex_payload, enum_payload, ENUM_LOGFONT_SIZE);
        memcpy(enum_ex_payload + ENUM_SCRIPT_OFFSET, script, strlen(script));
        memcpy(enum_ex_payload + ENUM_LOGFONT_EX_SIZE, enum_payload + ENUM_LOGFONT_SIZE,
               NEW_TEXT_METRIC_SIZE);
        if (!gui_gateway_call_back(&call, lpEnumFontFamExProc, arguments, enum_ex_payload,
                                   sizeof(enum_ex_payload), 0, NULL, &result)) {
            process_abort("font enumeration depth");
        }
        answer = (LONG) result;
        if (result == 0) {
            break;
        }
    }
    /* The stand-ins, ANSI faces, after the raster ones (STAND-IN until TrueType). */
    for (uint32_t index = 0; answer != 0 && index < gui_font_stand_in_count() &&
                             (charset == DEFAULT_CHARSET || charset == ANSI_CHARSET_VALUE);
         index++) {
        const GfxFont *strike = gui_font_stand_in_strike(gfx_font_at(0), gfx_font_count(), index);

        if (strike == NULL || (named && !name_is(gui_font_stand_in_name(index), family))) {
            continue;
        }

        uint32_t address = process_call_user_payload_address(sizeof(enum_ex_payload));
        uint32_t arguments[4] = {0, address + ENUM_LOGFONT_EX_SIZE, TRUETYPE_FONTTYPE,
                                 (uint32_t) lParam};
        uint32_t result = 0;

        describe_stand_in(index, strike);
        memset(enum_ex_payload, 0, sizeof(enum_ex_payload));
        memcpy(enum_ex_payload, enum_payload, ENUM_LOGFONT_SIZE);
        memcpy(enum_ex_payload + ENUM_SCRIPT_OFFSET, "Western", 7);
        memcpy(enum_ex_payload + ENUM_LOGFONT_EX_SIZE, enum_payload + ENUM_LOGFONT_SIZE,
               NEW_TEXT_METRIC_SIZE);
        if (!gui_gateway_call_back(&call, lpEnumFontFamExProc, arguments, enum_ex_payload,
                                   sizeof(enum_ex_payload), 0, NULL, &result)) {
            process_abort("font enumeration depth");
        }
        answer = (LONG) result;
    }

    gui_gateway_leave(&call);

    return answer;
}

#define SCREEN_DRIVER_VERSION 0x400
#define MILLIMETRES_PER_TEN_INCHES 254U

/*
 * What a screen of 256 colours answers differently (Q122PAL, on QEMU's
 * Cirrus): it has a palette, 20 of whose 256 entries are the system's, each
 * of 18 bits, and NUMCOLORS is those 20.
 */
static LONG palette_screen_caps(LONG index, LONG answer)
{
    switch (index) {
    case NUMCOLORS:
        return PALETTE_RESERVED;
    case RASTERCAPS:
        return answer | (LONG) RC_PALETTE;
    case SIZEPALETTE:
        return PALETTE_COLOURS;
    case NUMRESERVED:
        return PALETTE_RESERVED;
    case COLORRES:
        return PALETTE_COLOUR_BITS;
    default:
        return answer;
    }
}

/*
 * What the screen is, for any DC on it, a memory DC included: its size, its
 * depth, one plane and 96 dots per inch (Q06METR; the reference machine's
 * depth was 8, this one's is 32), and its size in millimetres at that, cut
 * short (Q53GAME iccap: 169 by 127 at 640 by 480), which Paint divides by.
 * The driver's version is 0x400 (Q53GAME). NUMCOLORS is -1 above 8 bits, as
 * Win32 says. RASTERCAPS is what Windows 95's True Color screen answered, a
 * 16-bit value widened with its sign, without RC_PALETTE; it had no palette
 * and no colour resolution either (Q34BMP caps). Anything else was not
 * measured and answers 0 (PROVISIONAL).
 */
LONG WINAPI g32_GetDeviceCaps(DWORD hdc, LONG nIndex)
{
    GuiCall call;
    LONG answer = 0;

    /*
     * A metafile DC is a metafile's, not a device's: RichEdit asks it, and
     * scales its text in twips for DT_METAFILE; every other index answers 0
     * (PROVISIONAL: Q100META).
     */
    if (gdi32_metafile_dc(hdc)) {
        return nIndex == TECHNOLOGY ? (LONG) DT_METAFILE : 0;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    GfxSurface *surface = user32_surface();

    if (gdi32_own_dc(&call, hdc) != NULL && surface != NULL) {
        switch (nIndex) {
        case DRIVERVERSION:
            answer = SCREEN_DRIVER_VERSION;
            break;
        case TECHNOLOGY:
            answer = DT_RASDISPLAY;
            break;
        case HORZSIZE:
            answer = (LONG) (surface->width * MILLIMETRES_PER_TEN_INCHES / (SCREEN_DPI * 10U));
            break;
        case VERTSIZE:
            answer = (LONG) (surface->height * MILLIMETRES_PER_TEN_INCHES / (SCREEN_DPI * 10U));
            break;
        case HORZRES:
            answer = (LONG) surface->width;
            break;
        case VERTRES:
            answer = (LONG) surface->height;
            break;
        case BITSPIXEL:
            answer = (LONG) display_reported_bits();
            break;
        case PLANES:
            answer = 1;
            break;
        case NUMCOLORS:
            answer = -1;
            break;
        case RASTERCAPS:
            answer = (LONG) SCREEN_RASTER_CAPS;
            break;
        case LOGPIXELSX:
        case LOGPIXELSY:
            answer = SCREEN_DPI;
            break;
        default:
            break;
        }
        if (display_reported_bits() == 8U) {
            answer = palette_screen_caps(nIndex, answer);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}
