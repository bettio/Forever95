/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's printing for 16-bit code, over GDI32's, which has no printer: a DC
 * can be made for the display alone. On a DC that is no printer's, Windows
 * 95's GDI takes a document and its abort procedure, and refuses every page
 * and the document's end (run.w16_print). Then the walk over the fonts, whose
 * callback is shown each as 16-bit structures.
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* What a document call answers for a DC that is none. */
#define NO_DC (-1)

static const char *text_of(W16Host *host, uint32_t far)
{
    uint32_t length = 0;

    return far != 0
               ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length)
               : NULL;
}

/*
 * CreateDC(lpszDriver, lpszDevice, lpszOutput, lpvInitData). A DEVMODE is
 * not passed on: there is no printer, and the display takes none.
 */
cpu_next_t g16_CreateDC(W16Host *host, GuestRegs *regs)
{
    HDC hdc =
        CreateDCA(text_of(host, w16_arg32(host, regs, 12)), text_of(host, w16_arg32(host, regs, 8)),
                  text_of(host, w16_arg32(host, regs, 4)), NULL);

    w16_set_ax(regs, w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) hdc));

    return CpuGoOn;
}

/* ResetDC(hdc, lpdm). */
cpu_next_t g16_ResetDC(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, ResetDCA(w16_hdc_arg(host, regs, 4), NULL) != 0 ? 1U : 0U);

    return CpuGoOn;
}

/*
 * Escape(hdc, nEscape, cbInput, lpszInData, lpvOutData). GDI32's looks at no
 * data, the display having no escape: what each one's structures hold is
 * not converted.
 */
cpu_next_t g16_Escape(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) Escape(w16_hdc_arg(host, regs, 12),
                                       (int16_t) w16_arg16(host, regs, 10), 0, NULL, NULL));

    return CpuGoOn;
}

/* What needs nothing of a DC but that it is one. */
static cpu_next_t answer_taken(GuestRegs *regs, HDC hdc)
{
    w16_set_ax(regs, GetObjectType(hdc) != 0 ? 1U : (uint16_t) NO_DC);

    return CpuGoOn;
}

/* StartDoc(hdc, lpdi) and SetAbortProc(hdc, lpfn), a procedure nothing here ever calls. */
cpu_next_t g16_StartDoc(W16Host *host, GuestRegs *regs)
{
    return answer_taken(regs, w16_hdc_arg(host, regs, 4));
}

cpu_next_t g16_SetAbortProc(W16Host *host, GuestRegs *regs)
{
    return answer_taken(regs, w16_hdc_arg(host, regs, 4));
}

cpu_next_t g16_EndDoc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) EndDoc(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_StartPage(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) StartPage(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_EndPage(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) EndPage(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_AbortDoc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) AbortDoc(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* SetMapperFlags(hdc, dwFlag): the flags before. */
cpu_next_t g16_SetMapperFlags(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, SetMapperFlags(w16_hdc_arg(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* A walk over the fonts, and the 16-bit block each is shown in: its LOGFONT, its TEXTMETRIC. */
typedef struct
{
    W16Callback callback;
    uint16_t block;
} FontWalk;

static int WINAPI each_font(const LOGFONTA *font, const TEXTMETRICA *metrics, DWORD type,
                            LPARAM data)
{
    const FontWalk *walk = (const FontWalk *) data;
    uint16_t selector = w16_global_selector(walk->block);
    uint8_t bytes[W16_LOGFONT_BYTES + W16_TEXTMETRIC_BYTES];
    uint16_t words[7];

    w16_logfont_to16(font, bytes);
    w16_metrics_to16(metrics, bytes + W16_LOGFONT_BYTES);
    if (!cpu_write(walk->callback.host->vm, selector, 0, bytes, sizeof(bytes))) {
        return 0;
    }
    words[0] = selector;
    words[1] = 0;
    words[2] = selector;
    words[3] = W16_LOGFONT_BYTES;
    words[4] = (uint16_t) type;
    words[5] = (uint16_t) (walk->callback.data >> 16);
    words[6] = (uint16_t) walk->callback.data;

    return (int16_t) w16_call_back(&walk->callback, words, 7);
}

/* What EnumFontFamilies shows past a LOGFONT and a TEXTMETRIC, in bytes: the full name and the
 * style, and a TrueType font's four numbers. */
#define NAMES_BYTES (64U + 32U)
#define NEWTEXT16_BYTES 10U
#define FAMILY_FONT_BYTES (W16_LOGFONT_BYTES + NAMES_BYTES)
#define FAMILY_METRIC_BYTES (W16_TEXTMETRIC_BYTES + NEWTEXT16_BYTES)

static int WINAPI each_family(const LOGFONTA *font, const TEXTMETRICA *metrics, DWORD type,
                              LPARAM data)
{
    const FontWalk *walk = (const FontWalk *) data;
    uint16_t selector = w16_global_selector(walk->block);
    const uint8_t *names = (const uint8_t *) (font + 1);
    const uint8_t *numbers = (const uint8_t *) (metrics + 1);
    uint8_t bytes[FAMILY_FONT_BYTES + FAMILY_METRIC_BYTES];
    uint8_t *to = bytes + FAMILY_FONT_BYTES + W16_TEXTMETRIC_BYTES;

    w16_logfont_to16(font, bytes);
    /* A raster font has neither name to 16-bit code (run.w16_families). */
    for (uint32_t at = 0; at < NAMES_BYTES; at++) {
        bytes[W16_LOGFONT_BYTES + at] = (type & TRUETYPE_FONTTYPE) != 0 ? names[at] : 0U;
    }
    w16_metrics_to16(metrics, bytes + FAMILY_FONT_BYTES);
    /* The flags are a long in both, the three sizes after it words here. */
    for (uint32_t at = 0; at < NEWTEXT16_BYTES; at++) {
        to[at] = (type & TRUETYPE_FONTTYPE) == 0 ? 0U
                 : at < 4U                       ? numbers[at]
                                                 : numbers[4U + (at - 4U) / 2U * 4U + at % 2U];
    }
    if (!cpu_write(walk->callback.host->vm, selector, 0, bytes, sizeof(bytes))) {
        return 0;
    }

    const uint16_t words[7] = {selector,
                               0,
                               selector,
                               FAMILY_FONT_BYTES,
                               (uint16_t) type,
                               (uint16_t) (walk->callback.data >> 16),
                               (uint16_t) walk->callback.data};

    return (int16_t) w16_call_back(&walk->callback, words, 7);
}

/* EnumFontFamilies(hdc, lpszFamily, lpEnumFontProc, lParam): EnumFonts', each family once, with its
 * full name and its style. */
cpu_next_t g16_EnumFontFamilies(W16Host *host, GuestRegs *regs)
{
    FontWalk walk = {
        w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)),
        w16_global_alloc(host->global, W16_GMEM_MOVEABLE, FAMILY_FONT_BYTES + FAMILY_METRIC_BYTES)};
    int answer = 0;

    if (walk.block != 0) {
        answer =
            EnumFontFamiliesA(w16_hdc_arg(host, regs, 12), text_of(host, w16_arg32(host, regs, 8)),
                              each_family, (LPARAM) &walk);
        (void) w16_global_free(host->global, walk.block);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* EnumFonts(hdc, lpszFace, lpFontFunc, lParam): the callback's last answer. */
cpu_next_t g16_EnumFonts(W16Host *host, GuestRegs *regs)
{
    FontWalk walk = {w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)),
                     w16_global_alloc(host->global, W16_GMEM_MOVEABLE,
                                      W16_LOGFONT_BYTES + W16_TEXTMETRIC_BYTES)};
    int answer = 0;

    if (walk.block != 0) {
        answer = EnumFontsA(w16_hdc_arg(host, regs, 12), text_of(host, w16_arg32(host, regs, 8)),
                            each_font, (LPARAM) &walk);
        (void) w16_global_free(host->global, walk.block);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}
