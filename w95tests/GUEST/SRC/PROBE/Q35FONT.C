/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Fonts: which faces and sizes Windows 95 has, what CreateFontA makes of a
 * request, and how bold, italic, underlined and struck-out text is drawn.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200 with menu Q35MENU) holds a
 * button b, a static s, an edit e, a list box l and a drop-down list c, and is
 * the owner of the seven dialogs Q35D0..Q35D6. Nothing here needs input, so
 * the phases run one after another once m is up, and no message is traced.
 *
 *   - enum: every font family, and every size of each raster family;
 *   - stock: the stock fonts' LOGFONTs and metrics;
 *   - matrix: twelve faces (fi, listed on "face" lines) at eleven heights
 *     (positive: the cell, negative: the character, 0: the default) and two
 *     weights: the TEXTMETRIC on a "tm" line, then the face GDI chose and
 *     some extents and widths on an "ext" line;
 *   - widths: GetCharWidthA of 32..126 for five fonts, one base-36 digit each;
 *   - rules: text drawn regular and bold, italic, underlined or struck out,
 *     compared in the probe: whether bold is the regular glyphs OR-ed one
 *     pixel to the right, how far each row of the italic is shifted, which
 *     rows the underline and the strike-out take. Only ink boxes and CRCs of
 *     the glyphs are printed: the shapes are the fonts', not this probe's;
 *   - align: where TextOutA and ExtTextOutA put a cell for each alignment,
 *     clip and spacing, drawn with spaces on a red background so only the
 *     cells show;
 *   - setfont: the controls' sizes, item heights and edit rectangles in the
 *     system font, then after WM_SETFONT with two fonts;
 *   - dialogs: each template's font, dialog base units and sizes;
 *   - ncm: SPI_GETNONCLIENTMETRICS and the icon title font;
 *   - ui: where m's caption and menu bar text sit (ink boxes).
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q35_ID "Q35FONT"
#define Q35_W 64
#define Q35_H 32
#define Q35_SHIFT 6

/* Newer than the VC++ 2.0 headers. */
#define Q35_DEFAULT_GUI_FONT 17
#define Q35_SPI_GETNONCLIENTMETRICS 41
#define Q35_EM_GETMARGINS 0x00D4
#define Q35_SM_CYSMCAPTION 51

typedef struct Q35NonClient
{
    UINT cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    LOGFONTA lfCaptionFont;
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    LOGFONTA lfSmCaptionFont;
    int iMenuWidth;
    int iMenuHeight;
    LOGFONTA lfMenuFont;
    LOGFONTA lfStatusFont;
    LOGFONTA lfMessageFont;
} Q35NonClient;

typedef struct Q35Font
{
    const char *name;
    const char *face;
    int height;
    int weight;
} Q35Font;

static const char *const q35_faces[] = {
    "System", "Fixedsys", "Terminal", "MS Sans Serif", "Small Fonts", "Courier",
    "MS Serif", "Arial", "Times New Roman", "Courier New", "W95T No Such Face", "",
};

static const int q35_heights[] = {0, 8, 10, 13, 16, 20, 24, -11, -13, -16, -21};

static const Q35Font q35_width_fonts[] = {
    {"mss8", "MS Sans Serif", -11, 400}, {"mss8b", "MS Sans Serif", -11, 700},
    {"sys", "System", 0, 700},           {"cour", "Courier", -13, 400},
    {"small", "Small Fonts", -9, 400},
};

static const Q35Font q35_rule_fonts[] = {
    {"mss8", "MS Sans Serif", -11, 400}, {"mss10", "MS Sans Serif", -13, 400},
    {"sys", "System", 0, 400},           {"cour", "Courier", -13, 400},
    {"small", "Small Fonts", -9, 400},   {"arial", "Arial", -11, 400},
};

static const char *const q35_dialogs[] = {"Q35D0", "Q35D1", "Q35D2", "Q35D3",
                                          "Q35D4", "Q35D5", "Q35D6"};

static HINSTANCE q35_instance;
static HWND q35_m;
static HWND q35_controls[5];
static HDC q35_screen;
static HDC q35_dc;
static HBITMAP q35_bitmap;
static HGDIOBJ q35_old_bitmap;
static HFONT q35_set_fonts[2];
static BYTE q35_ink[2][Q35_H][Q35_W];
static char q35_raster[16][LF_FACESIZE];
static DWORD q35_raster_count;
static int q35_widths[95];

/* ---- helpers --------------------------------------------------------------- */

static void q35_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static HFONT q35_font(const char *face, int height, int weight, int italic, int underline,
                      int strike)
{
    return CreateFontA(height, 0, 0, 0, weight, (DWORD) italic, (DWORD) underline,
                       (DWORD) strike, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

/* "1,22,3": short lists of numbers in one value. */
static void q35_list(char *out, const int *values, int count)
{
    DWORD used = 0;
    int index;

    for (index = 0; index < count && used < 20; index++) {
        int value = values[index];
        char digits[8];
        int length = 0;

        if (index != 0) {
            out[used++] = ',';
        }
        if (value < 0) {
            out[used++] = '-';
            value = -value;
        }
        do {
            digits[length++] = (char) ('0' + value % 10);
            value /= 10;
        } while (value != 0 && length < 7);
        while (length > 0 && used < 23) {
            out[used++] = digits[--length];
        }
    }
    out[used] = '\0';
}

static void q35_face_copy(char *out, const char *face)
{
    DWORD index;

    for (index = 0; index + 1 < LF_FACESIZE && face[index] != '\0'; index++) {
        out[index] = face[index];
    }
    out[index] = '\0';
}

static void q35_logfont_line(const char *tag, const char *name, const LOGFONTA *font)
{
    probe_start(tag);
    probe_str("f", name);
    probe_str("face", font->lfFaceName);
    probe_s32("h", font->lfHeight);
    probe_s32("w", font->lfWidth);
    probe_s32("wt", font->lfWeight);
    probe_u32("it", font->lfItalic);
    probe_u32("cs", font->lfCharSet);
    probe_u32("pf", font->lfPitchAndFamily);
    probe_end();
}

static void q35_tm_line(const char *tag, const char *name)
{
    TEXTMETRICA metric;

    probe_zero(&metric, sizeof(metric));
    GetTextMetricsA(q35_dc, &metric);
    probe_start(tag);
    probe_str("f", name);
    probe_s32("th", metric.tmHeight);
    probe_s32("as", metric.tmAscent);
    probe_s32("de", metric.tmDescent);
    probe_s32("il", metric.tmInternalLeading);
    probe_s32("el", metric.tmExternalLeading);
    probe_s32("ac", metric.tmAveCharWidth);
    probe_s32("mc", metric.tmMaxCharWidth);
    probe_s32("tw", metric.tmWeight);
    probe_s32("ov", metric.tmOverhang);
    probe_u32("pf", metric.tmPitchAndFamily);
    probe_u32("cs", metric.tmCharSet);
    probe_end();
}

static void q35_ext_line(const char *name)
{
    char face[LF_FACESIZE];
    char list[24];
    SIZE hello;
    SIZE wide;
    int widths[4];

    probe_zero(face, sizeof(face));
    probe_zero(&hello, sizeof(hello));
    probe_zero(&wide, sizeof(wide));
    probe_zero(widths, sizeof(widths));
    GetTextFaceA(q35_dc, LF_FACESIZE, face);
    GetTextExtentPointA(q35_dc, "Hello", 5, &hello);
    GetTextExtentPointA(q35_dc, "W", 1, &wide);
    GetCharWidthA(q35_dc, 'i', 'i', &widths[0]);
    GetCharWidthA(q35_dc, 'W', 'W', &widths[1]);
    GetCharWidthA(q35_dc, 'm', 'm', &widths[2]);
    GetCharWidthA(q35_dc, ' ', ' ', &widths[3]);
    q35_list(list, widths, 4);
    probe_start("ext");
    probe_str("f", name);
    probe_str("face", face);
    probe_point("hello", hello.cx, hello.cy);
    probe_s32("W", wide.cx);
    probe_str("cw", list);
    probe_end();
}

/* ---- enum ------------------------------------------------------------------ */

static int CALLBACK q35_family(const LOGFONTA *font, const TEXTMETRICA *metric, DWORD type,
                               LPARAM data)
{
    (void) metric;
    (void) data;
    probe_start("fam");
    probe_str("face", font->lfFaceName);
    probe_u32("type", type);
    probe_s32("h", font->lfHeight);
    probe_s32("wt", font->lfWeight);
    probe_u32("cs", font->lfCharSet);
    probe_u32("pf", font->lfPitchAndFamily);
    probe_end();
    if ((type & RASTER_FONTTYPE) != 0 && q35_raster_count < 16) {
        q35_face_copy(q35_raster[q35_raster_count], font->lfFaceName);
        q35_raster_count++;
    }
    return 1;
}

static int CALLBACK q35_size(const LOGFONTA *font, const TEXTMETRICA *metric, DWORD type,
                             LPARAM data)
{
    (void) type;
    (void) data;
    probe_start("fsize");
    probe_str("face", font->lfFaceName);
    probe_s32("th", metric->tmHeight);
    probe_s32("il", metric->tmInternalLeading);
    probe_s32("ac", metric->tmAveCharWidth);
    probe_s32("mc", metric->tmMaxCharWidth);
    probe_s32("wt", font->lfWeight);
    probe_u32("it", font->lfItalic);
    probe_u32("cs", font->lfCharSet);
    probe_end();
    return 1;
}

static void q35_enum(void)
{
    DWORD index;
    int answer;

    probe_phase("enum");
    answer = EnumFontFamiliesA(q35_screen, NULL, (FONTENUMPROC) q35_family, 0);
    probe_start("famend");
    probe_s32("r", answer);
    probe_u32("raster", q35_raster_count);
    probe_end();
    for (index = 0; index < q35_raster_count; index++) {
        EnumFontFamiliesA(q35_screen, q35_raster[index], (FONTENUMPROC) q35_size, 0);
    }
}

/* ---- stock ----------------------------------------------------------------- */

static void q35_stock(void)
{
    static const int ids[7] = {OEM_FIXED_FONT,      ANSI_FIXED_FONT,   ANSI_VAR_FONT,
                               SYSTEM_FONT,         DEVICE_DEFAULT_FONT, SYSTEM_FIXED_FONT,
                               Q35_DEFAULT_GUI_FONT};
    static const char *const names[7] = {"oemfix", "ansifix", "ansivar", "system",
                                         "devdef", "sysfix", "gui"};
    DWORD index;

    probe_phase("stock");
    for (index = 0; index < 7; index++) {
        HGDIOBJ font = GetStockObject(ids[index]);
        LOGFONTA logical;
        HGDIOBJ old;
        int got = 0;

        probe_zero(&logical, sizeof(logical));
        if (font != NULL) {
            got = GetObjectA(font, sizeof(logical), &logical);
        }
        probe_start("stockobj");
        probe_str("f", names[index]);
        probe_set("h", font);
        probe_s32("got", got);
        probe_end();
        if (font == NULL) {
            continue;
        }
        q35_logfont_line("stocklf", names[index], &logical);
        old = SelectObject(q35_dc, font);
        q35_tm_line("stocktm", names[index]);
        q35_ext_line(names[index]);
        SelectObject(q35_dc, old);
    }
}

/* ---- matrix ---------------------------------------------------------------- */

static void q35_matrix(void)
{
    DWORD face;
    DWORD height;
    int weight;
    char name[24];

    probe_phase("matrix");
    for (face = 0; face < sizeof(q35_faces) / sizeof(q35_faces[0]); face++) {
        probe_start("face");
        probe_u32("fi", face);
        probe_str("n", q35_faces[face][0] != '\0' ? q35_faces[face] : "(empty)");
        probe_end();
        for (height = 0; height < sizeof(q35_heights) / sizeof(q35_heights[0]); height++) {
            for (weight = 400; weight <= 700; weight += 300) {
                HFONT font = q35_font(q35_faces[face], q35_heights[height], weight, 0, 0, 0);
                HGDIOBJ old;
                int requested[3];

                requested[0] = (int) face;
                requested[1] = q35_heights[height];
                requested[2] = weight;
                q35_list(name, requested, 3);
                if (font == NULL) {
                    probe_start("tm");
                    probe_str("f", name);
                    probe_str("font", "null");
                    probe_end();
                    continue;
                }
                old = SelectObject(q35_dc, font);
                q35_tm_line("tm", name);
                q35_ext_line(name);
                SelectObject(q35_dc, old);
                DeleteObject(font);
            }
        }
    }
}

/* ---- widths ---------------------------------------------------------------- */

static void q35_widths_phase(void)
{
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    DWORD index;

    probe_phase("widths");
    for (index = 0; index < sizeof(q35_width_fonts) / sizeof(q35_width_fonts[0]); index++) {
        const Q35Font *spec = &q35_width_fonts[index];
        HFONT font = q35_font(spec->face, spec->height, spec->weight, 0, 0, 0);
        HGDIOBJ old = SelectObject(q35_dc, font);
        int got;
        int half;

        probe_zero(q35_widths, sizeof(q35_widths));
        got = GetCharWidthA(q35_dc, 32, 126, q35_widths);
        for (half = 0; half < 2; half++) {
            char fields[2][25];
            int first = half == 0 ? 0 : 48;
            int count = half == 0 ? 48 : 47;
            int position;

            for (position = 0; position < count; position++) {
                int width = q35_widths[first + position];

                fields[position / 24][position % 24] =
                    width >= 0 && width < 36 ? digits[width] : '?';
            }
            fields[0][24] = '\0';
            fields[1][count > 24 ? count - 24 : 0] = '\0';
            probe_start("widths");
            probe_str("f", spec->name);
            probe_s32("ok", got);
            probe_s32("from", 32 + first);
            probe_str("r0", fields[0]);
            probe_str("r1", fields[1]);
            probe_end();
        }
        SelectObject(q35_dc, old);
        DeleteObject(font);
    }
}

/* ---- rules ----------------------------------------------------------------- */

/* Draw text at 2,2 in black on white and keep which pixels are ink. */
static void q35_draw(const char *name, int slot, HFONT font, const char *text)
{
    RECT all;
    HGDIOBJ old = SelectObject(q35_dc, font);
    long x;
    long y;

    q35_rect(&all, 0, 0, Q35_W, Q35_H);
    FillRect(q35_dc, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SetBkMode(q35_dc, TRANSPARENT);
    SetTextColor(q35_dc, RGB(0, 0, 0));
    TextOutA(q35_dc, 2, 2, text, lstrlenA(text));
    for (y = 0; y < Q35_H; y++) {
        for (x = 0; x < Q35_W; x++) {
            q35_ink[slot][y][x] = (BYTE) (GetPixel(q35_dc, x, y) != RGB(255, 255, 255));
        }
    }
    probe_px_ink(name, q35_dc, &all, RGB(255, 255, 255));
    SelectObject(q35_dc, old);
}

static void q35_rule_bold(const char *name)
{
    DWORD mismatch = 0;
    DWORD ink = 0;
    long x;
    long y;

    for (y = 0; y < Q35_H; y++) {
        for (x = 0; x < Q35_W; x++) {
            int expected = q35_ink[0][y][x] || (x > 0 && q35_ink[0][y][x - 1]);

            ink += q35_ink[1][y][x];
            if ((int) q35_ink[1][y][x] != (expected ? 1 : 0)) {
                mismatch++;
            }
        }
    }
    probe_start("bold");
    probe_str("f", name);
    probe_u32("n", ink);
    probe_u32("or1", mismatch);
    probe_end();
}

/* For each row, the shift that maps the regular row onto the italic one:
 * 'A' + 6 + shift when exact, lower case when only the best, '.' with no ink. */
static void q35_rule_italic(const char *name)
{
    char rows[2][17];
    long y;

    for (y = 0; y < Q35_H; y++) {
        int any = 0;
        int best_shift = 0;
        DWORD best = 0xFFFFFFFF;
        int shift;
        char code;
        long x;

        for (x = 0; x < Q35_W; x++) {
            any |= q35_ink[0][y][x] | q35_ink[1][y][x];
        }
        for (shift = -Q35_SHIFT; shift <= Q35_SHIFT && any; shift++) {
            DWORD mismatch = 0;

            for (x = 0; x < Q35_W; x++) {
                long from = x - shift;
                int regular = from >= 0 && from < Q35_W ? q35_ink[0][y][from] : 0;

                if (regular != q35_ink[1][y][x]) {
                    mismatch++;
                }
            }
            if (mismatch < best) {
                best = mismatch;
                best_shift = shift;
            }
        }
        if (!any) {
            code = '.';
        } else {
            code = (char) ((best == 0 ? 'A' : 'a') + Q35_SHIFT + best_shift);
        }
        rows[y / 16][y % 16] = code;
    }
    rows[0][16] = '\0';
    rows[1][16] = '\0';
    probe_start("italic");
    probe_str("f", name);
    probe_str("r0", rows[0]);
    probe_str("r1", rows[1]);
    probe_end();
}

/* The rows where the variant has ink the regular text has not. */
static void q35_rule_rows(const char *tag, const char *name)
{
    RECT box;
    DWORD count = 0;
    long x;
    long y;

    q35_rect(&box, Q35_W, Q35_H, 0, 0);
    for (y = 0; y < Q35_H; y++) {
        for (x = 0; x < Q35_W; x++) {
            if (q35_ink[1][y][x] && !q35_ink[0][y][x]) {
                count++;
                if (x < box.left) {
                    box.left = x;
                }
                if (x + 1 > box.right) {
                    box.right = x + 1;
                }
                if (y < box.top) {
                    box.top = y;
                }
                if (y + 1 > box.bottom) {
                    box.bottom = y + 1;
                }
            }
        }
    }
    if (count == 0) {
        q35_rect(&box, 0, 0, 0, 0);
    }
    probe_start(tag);
    probe_str("f", name);
    probe_u32("n", count);
    probe_rect("box", &box);
    probe_end();
}

static void q35_rules(void)
{
    DWORD index;

    probe_phase("rules");
    for (index = 0; index < sizeof(q35_rule_fonts) / sizeof(q35_rule_fonts[0]); index++) {
        const Q35Font *spec = &q35_rule_fonts[index];
        HFONT regular = q35_font(spec->face, spec->height, spec->weight, 0, 0, 0);
        HFONT bold = q35_font(spec->face, spec->height, 700, 0, 0, 0);
        HFONT heavy = q35_font(spec->face, spec->height, 900, 0, 0, 0);
        HFONT italic = q35_font(spec->face, spec->height, spec->weight, 1, 0, 0);
        HFONT under = q35_font(spec->face, spec->height, spec->weight, 0, 1, 0);
        HFONT strike = q35_font(spec->face, spec->height, spec->weight, 0, 0, 1);
        SIZE size_regular;
        SIZE size_bold;
        SIZE size_bold32;
        HGDIOBJ old;

        q35_draw("r_HI", 0, regular, "HI");
        q35_draw("b_HI", 1, bold, "HI");
        q35_rule_bold(spec->name);
        q35_draw("x_HI", 1, heavy, "HI");
        q35_rule_bold("heavy");
        q35_draw("r_lI", 0, regular, "lI");
        q35_draw("i_lI", 1, italic, "lI");
        q35_rule_italic(spec->name);
        q35_draw("r_Hg", 0, regular, "Hg");
        q35_draw("u_Hg", 1, under, "Hg");
        q35_rule_rows("uline", spec->name);
        q35_draw("s_Hg", 1, strike, "Hg");
        q35_rule_rows("strike", spec->name);

        probe_zero(&size_regular, sizeof(size_regular));
        probe_zero(&size_bold, sizeof(size_bold));
        probe_zero(&size_bold32, sizeof(size_bold32));
        old = SelectObject(q35_dc, regular);
        GetTextExtentPointA(q35_dc, "Hello", 5, &size_regular);
        SelectObject(q35_dc, bold);
        GetTextExtentPointA(q35_dc, "Hello", 5, &size_bold);
        GetTextExtentPoint32A(q35_dc, "Hello", 5, &size_bold32);
        SelectObject(q35_dc, old);
        probe_start("extent");
        probe_str("f", spec->name);
        probe_point("reg", size_regular.cx, size_regular.cy);
        probe_point("bold", size_bold.cx, size_bold.cy);
        probe_point("bold32", size_bold32.cx, size_bold32.cy);
        probe_end();

        DeleteObject(regular);
        DeleteObject(bold);
        DeleteObject(heavy);
        DeleteObject(italic);
        DeleteObject(under);
        DeleteObject(strike);
    }
}

/* ---- align ----------------------------------------------------------------- */

static void q35_blank(void)
{
    RECT all;

    q35_rect(&all, 0, 0, Q35_W, Q35_H);
    FillRect(q35_dc, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SetBkMode(q35_dc, OPAQUE);
    SetBkColor(q35_dc, RGB(255, 0, 0));
    SetTextColor(q35_dc, RGB(255, 0, 0));
}

static void q35_cell(const char *name, UINT align, int moved)
{
    RECT all;
    POINT position;
    UINT previous;

    q35_rect(&all, 0, 0, Q35_W, Q35_H);
    q35_blank();
    previous = SetTextAlign(q35_dc, align);
    MoveToEx(q35_dc, 30, 16, NULL);
    TextOutA(q35_dc, moved ? 0 : 20, moved ? 0 : 12, "  ", 2);
    position.x = position.y = 0;
    GetCurrentPositionEx(q35_dc, &position);
    SetTextAlign(q35_dc, previous);
    probe_px_ink(name, q35_dc, &all, RGB(255, 255, 255));
    probe_start("cp");
    probe_str("f", name);
    probe_u32("prev", previous);
    probe_u32("now", GetTextAlign(q35_dc));
    probe_point("pos", position.x, position.y);
    probe_end();
}

static void q35_align(void)
{
    static const int spacing[2] = {9, 3};
    HFONT font = q35_font("MS Sans Serif", -11, 400, 0, 0, 0);
    HFONT bold = q35_font("MS Sans Serif", -11, 700, 0, 0, 0);
    HGDIOBJ old = SelectObject(q35_dc, font);
    RECT all;
    RECT clip;
    SIZE plain;
    SIZE plain32;
    SIZE italic_size;
    HFONT italic = q35_font("MS Sans Serif", -11, 400, 1, 0, 0);

    probe_phase("align");
    q35_rect(&all, 0, 0, Q35_W, Q35_H);
    q35_tm_line("aligntm", "mss8");
    q35_cell("lt", TA_LEFT | TA_TOP, 0);
    q35_cell("ct", TA_CENTER | TA_TOP, 0);
    q35_cell("rt", TA_RIGHT | TA_TOP, 0);
    q35_cell("lb", TA_LEFT | TA_BOTTOM, 0);
    q35_cell("lbase", TA_LEFT | TA_BASELINE, 0);
    q35_cell("cp", TA_LEFT | TA_TOP | TA_UPDATECP, 1);
    q35_cell("rcp", TA_RIGHT | TA_TOP | TA_UPDATECP, 1);

    q35_blank();
    q35_rect(&clip, 4, 4, 30, 20);
    ExtTextOutA(q35_dc, 20, 12, ETO_OPAQUE, &clip, "  ", 2, NULL);
    probe_px_ink("eo", q35_dc, &all, RGB(255, 255, 255));
    q35_blank();
    q35_rect(&clip, 22, 14, 28, 18);
    ExtTextOutA(q35_dc, 20, 12, ETO_CLIPPED | ETO_OPAQUE, &clip, "    ", 4, NULL);
    probe_px_ink("ec", q35_dc, &all, RGB(255, 255, 255));
    q35_blank();
    ExtTextOutA(q35_dc, 20, 12, 0, NULL, "  ", 2, spacing);
    probe_px_ink("edx", q35_dc, &all, RGB(255, 255, 255));
    q35_blank();
    q35_rect(&clip, 2, 2, 10, 10);
    ExtTextOutA(q35_dc, 20, 12, ETO_OPAQUE, &clip, NULL, 0, NULL);
    probe_px_ink("enull", q35_dc, &all, RGB(255, 255, 255));

    probe_zero(&plain, sizeof(plain));
    probe_zero(&plain32, sizeof(plain32));
    probe_zero(&italic_size, sizeof(italic_size));
    SelectObject(q35_dc, bold);
    GetTextExtentPointA(q35_dc, "", 0, &plain);
    GetTextExtentPoint32A(q35_dc, "", 0, &plain32);
    SelectObject(q35_dc, italic);
    GetTextExtentPointA(q35_dc, "Hello", 5, &italic_size);
    probe_start("extent0");
    probe_point("bold", plain.cx, plain.cy);
    probe_point("bold32", plain32.cx, plain32.cy);
    probe_point("italic", italic_size.cx, italic_size.cy);
    probe_end();
    SelectObject(q35_dc, old);
    DeleteObject(font);
    DeleteObject(bold);
    DeleteObject(italic);
    SetBkColor(q35_dc, RGB(255, 255, 255));
    SetTextColor(q35_dc, RGB(0, 0, 0));
}

/* ---- setfont --------------------------------------------------------------- */

static const char *q35_font_name(HFONT font)
{
    if (font == NULL) {
        return "null";
    }
    if (font == q35_set_fonts[0]) {
        return "f1";
    }
    if (font == q35_set_fonts[1]) {
        return "f2";
    }
    return "other";
}

static void q35_controls_lines(const char *when)
{
    static const char *const names[5] = {"b", "s", "e", "l", "c"};
    RECT rect;
    RECT format;
    DWORD index;
    long list_item;
    long field;
    long item;
    DWORD margins;

    probe_start("ctlh");
    probe_str("when", when);
    for (index = 0; index < 5; index++) {
        probe_zero(&rect, sizeof(rect));
        GetWindowRect(q35_controls[index], &rect);
        probe_s32(names[index], rect.bottom - rect.top);
    }
    probe_end();
    probe_start("ctlf");
    probe_str("when", when);
    for (index = 0; index < 5; index++) {
        probe_str(names[index],
                  q35_font_name((HFONT) SendMessageA(q35_controls[index], WM_GETFONT, 0, 0)));
    }
    probe_end();
    list_item = (long) SendMessageA(q35_controls[3], LB_GETITEMHEIGHT, 0, 0);
    field = (long) SendMessageA(q35_controls[4], CB_GETITEMHEIGHT, (WPARAM) -1, 0);
    item = (long) SendMessageA(q35_controls[4], CB_GETITEMHEIGHT, 0, 0);
    probe_zero(&format, sizeof(format));
    SendMessageA(q35_controls[2], EM_GETRECT, 0, (LPARAM) &format);
    margins = (DWORD) SendMessageA(q35_controls[2], Q35_EM_GETMARGINS, 0, 0);
    probe_start("ctlm");
    probe_str("when", when);
    probe_s32("lbih", list_item);
    probe_s32("cbf", field);
    probe_s32("cbi", item);
    probe_rect("erc", &format);
    probe_hex("emarg", margins);
    probe_end();
}

static void q35_setfont(void)
{
    static const char *const classes[5] = {"Button", "Static", "Edit", "ListBox", "ComboBox"};
    static const DWORD styles[5] = {
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_LEFT,
        WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY,
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
    };
    static const int places[5][4] = {
        {4, 4, 80, 24}, {4, 32, 80, 16}, {4, 52, 80, 22}, {100, 4, 80, 60}, {100, 70, 80, 90},
    };
    static const char *const texts[5] = {"Button", "Static", "Edit", "", ""};
    DWORD index;
    DWORD round;

    probe_phase("setfont");
    for (index = 0; index < 5; index++) {
        q35_controls[index] = CreateWindowExA(
            0, classes[index], texts[index], styles[index], places[index][0], places[index][1],
            places[index][2], places[index][3], q35_m, (HMENU) (100 + index), q35_instance, NULL);
    }
    probe_name_window(q35_controls[0], "b");
    probe_name_window(q35_controls[1], "s");
    probe_name_window(q35_controls[2], "e");
    probe_name_window(q35_controls[3], "l");
    probe_name_window(q35_controls[4], "c");
    SendMessageA(q35_controls[3], LB_ADDSTRING, 0, (LPARAM) "one");
    SendMessageA(q35_controls[3], LB_ADDSTRING, 0, (LPARAM) "two");
    SendMessageA(q35_controls[4], CB_ADDSTRING, 0, (LPARAM) "one");
    SendMessageA(q35_controls[4], CB_ADDSTRING, 0, (LPARAM) "two");
    q35_controls_lines("system");
    q35_set_fonts[0] = q35_font("MS Sans Serif", -11, 400, 0, 0, 0);
    q35_set_fonts[1] = q35_font("MS Sans Serif", -16, 700, 0, 0, 0);
    for (round = 0; round < 2; round++) {
        for (index = 0; index < 5; index++) {
            SendMessageA(q35_controls[index], WM_SETFONT, (WPARAM) q35_set_fonts[round], TRUE);
        }
        q35_controls_lines(round == 0 ? "f1" : "f2");
    }
    for (index = 0; index < 5; index++) {
        DestroyWindow(q35_controls[index]);
    }
    DeleteObject(q35_set_fonts[0]);
    DeleteObject(q35_set_fonts[1]);
}

/* ---- dialogs --------------------------------------------------------------- */

static BOOL CALLBACK q35_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) message;
    (void) wparam;
    (void) lparam;
    return FALSE;
}

static void q35_dialogs_phase(void)
{
    DWORD index;
    LONG units = GetDialogBaseUnits();

    probe_phase("dialogs");
    probe_start("base");
    probe_s32("x", LOWORD(units));
    probe_s32("y", HIWORD(units));
    probe_end();
    for (index = 0; index < sizeof(q35_dialogs) / sizeof(q35_dialogs[0]); index++) {
        HWND dialog = CreateDialogParamA(q35_instance, q35_dialogs[index], q35_m,
                                         (DLGPROC) q35_dialog_proc, 0);
        RECT mapped;
        RECT client;
        RECT button;
        HFONT font;
        LOGFONTA logical;

        if (dialog == NULL) {
            probe_start("dlg");
            probe_str("f", q35_dialogs[index]);
            probe_str("made", "no");
            probe_end();
            continue;
        }
        q35_rect(&mapped, 0, 0, 4, 8);
        MapDialogRect(dialog, &mapped);
        probe_zero(&client, sizeof(client));
        probe_zero(&button, sizeof(button));
        GetClientRect(dialog, &client);
        GetWindowRect(GetDlgItem(dialog, 101), &button);
        font = (HFONT) SendMessageA(dialog, WM_GETFONT, 0, 0);
        probe_zero(&logical, sizeof(logical));
        if (font != NULL) {
            GetObjectA(font, sizeof(logical), &logical);
        }
        probe_start("dlg");
        probe_str("f", q35_dialogs[index]);
        probe_point("units", mapped.right, mapped.bottom);
        probe_point("client", client.right, client.bottom);
        probe_point("btn", button.right - button.left, button.bottom - button.top);
        probe_set("font", font);
        probe_end();
        if (font != NULL) {
            q35_logfont_line("dlgfont", q35_dialogs[index], &logical);
        }
        DestroyWindow(dialog);
    }
}

/* ---- ncm ------------------------------------------------------------------- */

static void q35_ncm(void)
{
    static Q35NonClient metrics;
    LOGFONTA icon;
    BOOL got;
    BOOL got_icon;

    probe_phase("ncm");
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    got = SystemParametersInfoA(Q35_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
    probe_start("ncm");
    probe_u32("ok", (DWORD) got);
    probe_u32("size", sizeof(metrics));
    probe_s32("bw", metrics.iBorderWidth);
    probe_s32("sw", metrics.iScrollWidth);
    probe_s32("sh", metrics.iScrollHeight);
    probe_s32("cw", metrics.iCaptionWidth);
    probe_s32("ch", metrics.iCaptionHeight);
    probe_s32("scw", metrics.iSmCaptionWidth);
    probe_s32("sch", metrics.iSmCaptionHeight);
    probe_s32("mw", metrics.iMenuWidth);
    probe_s32("mh", metrics.iMenuHeight);
    probe_end();
    q35_logfont_line("ncf", "caption", &metrics.lfCaptionFont);
    q35_logfont_line("ncf", "smcap", &metrics.lfSmCaptionFont);
    q35_logfont_line("ncf", "menu", &metrics.lfMenuFont);
    q35_logfont_line("ncf", "status", &metrics.lfStatusFont);
    q35_logfont_line("ncf", "message", &metrics.lfMessageFont);
    probe_zero(&icon, sizeof(icon));
    got_icon = SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof(icon), &icon, 0);
    probe_start("iconfont");
    probe_u32("ok", (DWORD) got_icon);
    probe_end();
    q35_logfont_line("ncf", "icon", &icon);
    probe_start("sysm");
    probe_s32("cap", GetSystemMetrics(SM_CYCAPTION));
    probe_s32("menu", GetSystemMetrics(SM_CYMENU));
    probe_s32("smcap", GetSystemMetrics(Q35_SM_CYSMCAPTION));
    probe_s32("frame", GetSystemMetrics(SM_CYFRAME));
    probe_end();
}

/* ---- ui -------------------------------------------------------------------- */

static void q35_ui(void)
{
    RECT window;
    RECT client;
    RECT band;
    POINT origin;
    long frame = GetSystemMetrics(SM_CYFRAME);
    long caption = GetSystemMetrics(SM_CYCAPTION);
    long menu = GetSystemMetrics(SM_CYMENU);

    probe_phase("ui");
    SetForegroundWindow(q35_m);
    RedrawWindow(q35_m, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE | RDW_UPDATENOW);
    probe_in_park();
    GetWindowRect(q35_m, &window);
    GetClientRect(q35_m, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q35_m, &origin);
    q35_rect(&band, window.left + frame + 20, window.top + frame, window.right - frame - 60,
             window.top + frame + caption - 1);
    probe_px_ink("caption", q35_screen, &band, GetSysColor(COLOR_ACTIVECAPTION));
    q35_rect(&band, origin.x, origin.y - menu, origin.x + client.right, origin.y - 1);
    probe_px_ink("menubar", q35_screen, &band, GetSysColor(COLOR_MENU));
    probe_start("uirect");
    probe_rect("win", &window);
    probe_point("client", origin.x, origin.y);
    probe_end();
}

/* ---- the program ----------------------------------------------------------- */

static LRESULT CALLBACK q35_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_begin(Q35_ID);
    probe_in_init(Q35_ID);
    q35_instance = GetModuleHandleA(NULL);
    probe_env("start");

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q35_proc;
    wc.hInstance = q35_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = "Q35MENU";
    wc.lpszClassName = "W95T_Q35";
    RegisterClassA(&wc);
    q35_m = CreateWindowExA(0, "W95T_Q35", "Q35 Caption", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200,
                            NULL, NULL, q35_instance, NULL);
    probe_name_window(q35_m, "m");
    ShowWindow(q35_m, SW_SHOW);
    UpdateWindow(q35_m);
    probe_in_park();
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    q35_screen = GetDC(NULL);
    q35_dc = CreateCompatibleDC(q35_screen);
    q35_bitmap = CreateCompatibleBitmap(q35_screen, Q35_W, Q35_H);
    q35_old_bitmap = SelectObject(q35_dc, q35_bitmap);

    q35_enum();
    q35_stock();
    q35_matrix();
    q35_widths_phase();
    q35_rules();
    q35_align();
    q35_setfont();
    q35_dialogs_phase();
    q35_ncm();
    q35_ui();

    SelectObject(q35_dc, q35_old_bitmap);
    DeleteObject(q35_bitmap);
    DeleteDC(q35_dc);
    ReleaseDC(NULL, q35_screen);
    probe_env("end");
    DestroyWindow(q35_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q35_m), "closed");
    probe_finish();
}
