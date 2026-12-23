/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_paint.h"

#include <stddef.h>

#include "bitmap.h"
#include "draw.h"
#include "gui_edge.h"
#include "gui_font.h"
#include "gui_frame.h"
#include "libk.h"
#include "text.h"

/*
 * GetSysColor 0 to 24 on the reference machine (Q06METR), turned from
 * Windows' 0x00BBGGRR into the renderer's 0x00RRGGBB.
 */
static const GfxColor system_colors[GUI_SYSTEM_COLORS] = {
    GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0x00, 0x80, 0x80), GFX_RGB(0x00, 0x00, 0x80),
    GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0x00, 0x00, 0x00),
    GFX_RGB(0xFF, 0xFF, 0xFF), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xC0, 0xC0, 0xC0),
    GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0x00, 0x00, 0x80), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0x80, 0x80, 0x80),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0xDF, 0xDF, 0xDF), GFX_RGB(0x00, 0x00, 0x00),
    GFX_RGB(0xFF, 0xFF, 0xE1),
};

GfxColor gui_system_color(uint32_t index)
{
    return index < GUI_SYSTEM_COLORS ? system_colors[index] : GFX_RGB(0, 0, 0);
}

bool gui_brush_color(uint32_t brush, GfxColor *color_out)
{
    if (brush == 0 || brush > GUI_SYSTEM_COLORS) {
        return false;
    }

    *color_out = gui_system_color(brush - 1);

    return true;
}

static GfxRect to_gfx(RECT rect)
{
    return gfx_rect(rect.left, rect.top, rect.right, rect.bottom);
}

static RECT screen_of(const GfxSurface *surface)
{
    RECT screen = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    return screen;
}

void gui_paint_fill(GfxSurface *surface, const GuiRegion *clip, RECT rect, GfxColor color)
{
    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = to_gfx(clip->rects[index]);

        gfx_fill_rect(surface, &limit, to_gfx(rect), color);
    }
}

void gui_paint_icon(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                    const GfxIconImage *icon)
{
    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = to_gfx(clip->rects[index]);

        gfx_icon_draw(surface, &limit, x, y, icon->width, icon->height, icon,
                      GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE, NULL, false);
    }
}

void gui_paint_text_face(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                         const GfxFace *face, const char *text, uint32_t length, const int32_t *dx,
                         GfxColor foreground, const GfxColor *background)
{
    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = to_gfx(clip->rects[index]);

        gfx_draw_text(surface, &limit, x, y, face, text, length, dx, foreground, background);
    }
}

void gui_paint_text(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                    const GfxFace *face, const char *text, uint32_t length, GfxColor foreground,
                    const GfxColor *background)
{
    gui_paint_text_face(surface, clip, x, y, face, text, length, NULL, foreground, background);
}

/* SRCCOPY's operation index, the high word's low byte of its ROP code 0x00CC0020. */
#define SRCCOPY_INDEX 0xCCU

/* One copy of the wallpaper's picture with its top left at @p x, @p y, inside @p clip. */
static void paint_tile(GfxSurface *surface, const GfxSurface *picture, int32_t x, int32_t y,
                       RECT clip)
{
    GfxSource source = {picture, false, 0, 0, 0};
    GfxBlt blt = {surface,
                  false,
                  gfx_rect(x, y, x + (int32_t) picture->width, y + (int32_t) picture->height),
                  gfx_rect(clip.left, clip.top, clip.right, clip.bottom),
                  &source,
                  -x,
                  -y,
                  NULL,
                  SRCCOPY_INDEX};

    gfx_blt(&blt);
}

/*
 * The pattern in @p part: each set bit black over the desktop's colour, the
 * first bit of a row at the left, the rows and bits counted from @p laid's
 * top left (V1, vb-09-bricks: 2,545 of 2,560 pixels).
 */
static void paint_pattern(GfxSurface *surface, const uint8_t pattern[GUI_PATTERN_ROWS], RECT laid,
                          RECT part)
{
    uint32_t black = gfx_surface_pack(surface, GFX_RGB(0, 0, 0));

    for (int32_t y = part.top; y < part.bottom; y++) {
        uint32_t bits = pattern[(uint32_t) (y - laid.top) % GUI_PATTERN_ROWS];
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = part.left; bits != 0 && x < part.right; x++) {
            if ((bits & (0x80U >> ((uint32_t) (x - laid.left) % 8U))) != 0) {
                row[x] = black;
            }
        }
    }
}

void gui_paint_desktop(GfxSurface *surface, const GuiRegion *area, const GuiWallpaper *wallpaper,
                       RECT laid)
{
    GuiRegion visible = *area;
    RECT screen = screen_of(surface);

    gui_region_intersect(&visible, screen);
    gui_paint_fill(surface, &visible, screen, gui_system_color(GUI_COLOR_BACKGROUND));
    for (uint32_t index = 0; wallpaper != NULL && wallpaper->patterned && index < visible.count;
         index++) {
        paint_pattern(surface, wallpaper->pattern, laid, visible.rects[index]);
    }
    if (wallpaper == NULL || wallpaper->picture == NULL || wallpaper->picture->width == 0 ||
        wallpaper->picture->height == 0) {
        return;
    }

    const GfxSurface *picture = wallpaper->picture;
    int32_t width = (int32_t) picture->width;
    int32_t height = (int32_t) picture->height;

    for (uint32_t index = 0; index < visible.count; index++) {
        RECT part = visible.rects[index];

        if (!wallpaper->tiled) {
            paint_tile(surface, picture, laid.left + (laid.right - laid.left - width) / 2,
                       laid.top + (laid.bottom - laid.top - height) / 2, part);
            continue;
        }
        for (int32_t y = part.top - (part.top - laid.top) % height; y < part.bottom; y += height) {
            for (int32_t x = part.left - (part.left - laid.left) % width; x < part.right;
                 x += width) {
                paint_tile(surface, picture, x, y, part);
            }
        }
    }
}

static int32_t frame_width(const GuiWindow *window)
{
    return gui_frame_width(window->style);
}

/* DrawEdge's rings all round a rectangle: every 3D edge the window system draws is one. */
static void edge_in(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t edge,
                    uint32_t flags)
{
    RECT box = {rect.left, rect.top, rect.right, rect.bottom};

    (void) gui_edge_draw(surface, clip, &box, edge, GUI_BF_RECT | flags);
}

static RECT caption_rect(const GuiWindow *window)
{
    int32_t frame = frame_width(window);
    RECT caption = {
        window->window.left + frame,
        window->window.top + frame,
        window->window.right - frame,
        window->window.top + frame + gui_frame_caption_bar(window->style, window->ex_style),
    };

    return caption;
}

/*
 * A small bitmap, one character per pixel: '.' leaves what is under it, and
 * each other character is a colour (see bitmap_color).
 */
typedef struct GuiBitmap
{
    int32_t width;
    int32_t height;
    const char *const *rows;
} GuiBitmap;

static GfxColor bitmap_color(char code)
{
    switch (code) {
    case 'r':
        return GFX_RGB(0xFF, 0x00, 0x00);
    case 'l':
        return GFX_RGB(0x00, 0xFF, 0x00);
    case 'b':
        return GFX_RGB(0x00, 0x00, 0xFF);
    case 'y':
        return GFX_RGB(0xFF, 0xFF, 0x00);
    case 'W':
        return GFX_RGB(0xFF, 0xFF, 0xFF);
    case 'T':
        return GFX_RGB(0x00, 0x80, 0x80);
    default:
        return GFX_RGB(0x00, 0x00, 0x00);
    }
}

/* A bitmap's pixels in their own colours, or all in @p only when it is given. */
static void bitmap_shape_in(GfxSurface *surface, const GfxRect *clip, const GuiBitmap *bitmap,
                            int32_t x, int32_t y, const GfxColor *only)
{
    for (int32_t row = 0; row < bitmap->height; row++) {
        for (int32_t column = 0; column < bitmap->width; column++) {
            char code = bitmap->rows[row][column];

            if (code != '.') {
                gfx_fill_rect(surface, clip,
                              gfx_rect(x + column, y + row, x + column + 1, y + row + 1),
                              only != NULL ? *only : bitmap_color(code));
            }
        }
    }
}

static void bitmap_in(GfxSurface *surface, const GfxRect *clip, const GuiBitmap *bitmap, int32_t x,
                      int32_t y)
{
    bitmap_shape_in(surface, clip, bitmap, x, y, NULL);
}

/*
 * Where a caption's small icon goes, and its size, SM_CXSMICON's (Q37ICON
 * small: 2 pixels in and 1 down).
 */
#define CAPTION_ICON_LEFT 2
#define CAPTION_ICON_TOP 1
#define CAPTION_ICON_SIZE 16U

/* The caption buttons' glyphs, black, placed inside their 16x14 button (Q15NCWIN). */
typedef struct GuiGlyph
{
    int32_t x;
    int32_t y;
    GuiBitmap bitmap;
} GuiGlyph;

static const char *const close_rows[] = {
    "KK....KK", ".KK..KK.", "..KKKK..", "...KK...", "..KKKK..", ".KK..KK.", "KK....KK",
};
static const char *const minimize_rows[] = {"KKKKKK", "KKKKKK"};
static const char *const maximize_rows[] = {
    "KKKKKKKKK", "KKKKKKKKK", "K.......K", "K.......K", "K.......K",
    "K.......K", "K.......K", "K.......K", "KKKKKKKKK",
};
static const char *const restore_rows[] = {
    "..KKKKKK", "..KKKKKK", "..K....K", "KKKKKK.K", "KKKKKK.K",
    "K....KKK", "K....K..", "K....K..", "KKKKKK..",
};

/* WS_EX_CONTEXTHELP's question mark (run 3's N08, run 9's BF01, run 8's R12). */
static const char *const help_rows[] = {
    ".KKKK.", "KK..KK", "KK..KK", "...KK.", "..KK..", "..KK..", "......", "..KK..", "..KK..",
};

/* A small caption's close box is 11 pixels square, its cross smaller (U06). */
static const char *const small_close_rows[] = {
    "KK..KK", ".KKKK.", "..KK..", ".KKKK.", "KK..KK",
};

static const GuiGlyph close_glyph = {4, 3, {8, 7, close_rows}};
static const GuiGlyph small_close_glyph = {2, 3, {6, 5, small_close_rows}};
static const GuiGlyph minimize_glyph = {4, 9, {6, 2, minimize_rows}};
static const GuiGlyph maximize_glyph = {3, 2, {9, 9, maximize_rows}};
static const GuiGlyph restore_glyph = {3, 2, {8, 9, restore_rows}};
static const GuiGlyph help_glyph = {5, 2, {6, 9, help_rows}};

static void edge_in(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t edge,
                    uint32_t flags);

/*
 * A caption button is a push button's face and edges with a glyph on it.
 * Held down it is sunken and the glyph moves a pixel down and right, as a
 * push button's label does (PROVISIONAL: never measured). A button the
 * style does not ask for, shown because its pair is, is embossed: the glyph
 * in the shadow colour over a copy in the highlight colour a pixel down and
 * right (CALC's maximize box, run 3's and run 4's shots C01 to C15).
 */
static void caption_button_in(GfxSurface *surface, const GfxRect *limit, RECT rect,
                              const GuiGlyph *glyph, bool pushed, bool enabled)
{
    GfxRect outer = to_gfx(rect);
    int32_t shift = pushed ? 1 : 0;
    int32_t x = rect.left + glyph->x + shift;
    int32_t y = rect.top + glyph->y + shift;

    gfx_fill_rect(surface, limit, outer, gui_system_color(GUI_COLOR_BTNFACE));
    edge_in(surface, limit, outer, pushed ? GUI_EDGE_SUNKEN : GUI_EDGE_RAISED, GUI_BF_SOFT);
    if (enabled) {
        bitmap_in(surface, limit, &glyph->bitmap, x, y);
    } else {
        GfxColor highlight = gui_system_color(GUI_COLOR_BTNHIGHLIGHT);
        GfxColor shadow = gui_system_color(GUI_COLOR_BTNSHADOW);

        bitmap_shape_in(surface, limit, &glyph->bitmap, x + 1, y + 1, &highlight);
        bitmap_shape_in(surface, limit, &glyph->bitmap, x, y, &shadow);
    }
}

void gui_paint_caption_glyph(GfxSurface *surface, RECT rect, gui_caption_glyph_t glyph, bool pushed)
{
    static const GuiGlyph *const glyphs[] = {&minimize_glyph, &maximize_glyph, &restore_glyph,
                                             &close_glyph};
    GfxRect limit = gfx_surface_bounds(surface);

    if ((uint32_t) glyph < sizeof(glyphs) / sizeof(glyphs[0])) {
        caption_button_in(surface, &limit, rect, glyphs[glyph], pushed, true);
    }
}

static void caption_buttons_in(GfxSurface *surface, const GuiWindow *window, const GfxRect *limit)
{
    GuiCaptionButtons buttons =
        gui_frame_caption_buttons(window->style, window->ex_style, window->window);
    int32_t x = window->window.left;
    int32_t y = window->window.top;
    const GuiGlyph *maximize =
        (window->style & WS_MAXIMIZE) != 0 ? &restore_glyph : &maximize_glyph;
    /* A minimized window's minimize button restores it. */
    const GuiGlyph *minimize =
        (window->style & WS_MINIMIZE) != 0 ? &restore_glyph : &minimize_glyph;
    const GuiGlyph *close = gui_frame_is_small_caption(window->style, window->ex_style)
                                ? &small_close_glyph
                                : &close_glyph;

    if (!gui_rect_is_empty(buttons.minimize)) {
        caption_button_in(surface, limit, gui_rect_offset(buttons.minimize, x, y), minimize,
                          window->caption_pushed == HTMINBUTTON,
                          (window->style & WS_MINIMIZEBOX) != 0);
        caption_button_in(surface, limit, gui_rect_offset(buttons.maximize, x, y), maximize,
                          window->caption_pushed == HTMAXBUTTON,
                          (window->style & WS_MAXIMIZEBOX) != 0);
    }
    if (!gui_rect_is_empty(buttons.help)) {
        caption_button_in(surface, limit, gui_rect_offset(buttons.help, x, y), &help_glyph,
                          window->caption_pushed == HTHELP, true);
    }
    if (!gui_rect_is_empty(buttons.close)) {
        caption_button_in(surface, limit, gui_rect_offset(buttons.close, x, y), close,
                          window->caption_pushed == HTCLOSE, !window->close_grayed);
    }
}

/*
 * Where the title must end: a zone and a pixel short of the caption's end for
 * the close box, and two zones more for the minimize and maximize buttons
 * (Minesweeper's caption, run 4's shot M01: "Minesweeper" would end at 98,
 * the title stops at 96, and "Mineswee..." is what Windows 95 drew), and
 * one more for a "?" button (PROVISIONAL: no title measured that long). The
 * close box's extra pixel is Wine's: M01 holds for a stop at 96 or 97
 * alike (PROVISIONAL).
 */
static int32_t title_right(const GuiWindow *window, RECT caption)
{
    GuiCaptionButtons buttons =
        gui_frame_caption_buttons(window->style, window->ex_style, window->window);
    int32_t right = caption.right;
    int32_t zone = gui_frame_is_small_caption(window->style, window->ex_style)
                       ? GUI_SMALL_CAPTION_ZONE
                       : GUI_CAPTION_ZONE;

    if (!gui_rect_is_empty(buttons.close)) {
        right -= zone + 1;
    }
    if (!gui_rect_is_empty(buttons.minimize)) {
        right -= 2 * GUI_CAPTION_ZONE;
    }
    if (!gui_rect_is_empty(buttons.help)) {
        right -= GUI_CAPTION_ZONE;
    }

    return right;
}

/*
 * A title too wide for its room ends in "...": as much of it as fits with
 * the dots after it, and its first letter always, as DrawTextA's
 * DT_END_ELLIPSIS cuts a line (Q113RGNF: "s..." where only the dots fit).
 */
static uint32_t title_fitted(const GfxFace *face, const char *title, int32_t room, char *out,
                             uint32_t size)
{
    static const char dots[] = "...";
    uint32_t length = (uint32_t) strlen(title);
    int32_t overhang = gfx_face_overhang(face);

    if (length >= size) {
        length = size - 1U;
    }
    memcpy(out, title, length);
    out[length] = '\0';
    if (gfx_text_width(face, out, length, NULL) + overhang <= room) {
        return length;
    }

    uint32_t kept = length;

    while (kept > 1) {
        kept--;
        if (kept + sizeof(dots) > size) {
            continue;
        }
        memcpy(out + kept, dots, sizeof(dots));
        if (kept == 1 ||
            gfx_text_width(face, out, kept + sizeof(dots) - 1U, NULL) + overhang <= room) {
            return kept + (uint32_t) sizeof(dots) - 1U;
        }
    }

    return length;
}

/* A title as the caption shows it, cut short when it does not fit. */
static char fitted_title[GUI_WINDOW_TITLE_SIZE + 4U];

/*
 * The title in the caption font, MS Sans Serif 8 bold, in the middle of the
 * bar; a small caption's is the small caption font, which asks for a face
 * smaller than MS Sans Serif has and so gets its 8 in the regular weight
 * (U06).
 */
static void caption_in(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                       const GfxIconImage *small_icon, RECT limit)
{
    RECT clip = gui_rect_intersect(limit, window->window);
    RECT caption = caption_rect(window);
    GfxColor bar = gui_system_color(active ? GUI_COLOR_ACTIVECAPTION : GUI_COLOR_INACTIVECAPTION);
    GfxColor ink = gui_system_color(active ? GUI_COLOR_CAPTIONTEXT : GUI_COLOR_INACTIVECAPTIONTEXT);
    bool small = gui_frame_is_small_caption(window->style, window->ex_style);
    GfxFace face = gui_font_interface_face(small ? GuiFontSmallCaption : GuiFontCaption);
    bool icon = gui_frame_has_icon(window->style, window->ex_style);
    int32_t text_left = caption.left + (icon ? GUI_CAPTION_TEXT_LEFT : GUI_CAPTION_TEXT_INSET);
    int32_t text_top = caption.top + (caption.bottom - caption.top - gfx_face_height(&face)) / 2;
    RECT text_area = {caption.left, caption.top, title_right(window, caption), caption.bottom};
    GfxRect bar_limit = to_gfx(clip);
    GfxRect text_limit = to_gfx(gui_rect_intersect(clip, text_area));

    gfx_fill_rect(surface, &bar_limit, to_gfx(caption), bar);
    if (icon && small_icon != NULL) {
        gfx_icon_draw(surface, &bar_limit, caption.left + CAPTION_ICON_LEFT,
                      caption.top + CAPTION_ICON_TOP, CAPTION_ICON_SIZE, CAPTION_ICON_SIZE,
                      small_icon, GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE, NULL, false);
    }
    uint32_t shown =
        title_fitted(&face, title, text_area.right - text_left, fitted_title, sizeof(fitted_title));

    gfx_draw_text(surface, &text_limit, text_left, text_top, &face, fitted_title, shown, NULL, ink,
                  NULL);
    caption_buttons_in(surface, window, &bar_limit);
}

void gui_paint_caption_buttons(GfxSurface *surface, const GuiWindow *window,
                               const GuiRegion *visible)
{
    if ((window->style & WS_CAPTION) != WS_CAPTION) {
        return;
    }

    for (uint32_t index = 0; index < visible->count; index++) {
        GfxRect limit = to_gfx(gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), window->window));

        caption_buttons_in(surface, window, &limit);
    }
}

void gui_paint_caption(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                       const GfxIconImage *icon, const GuiRegion *visible)
{
    if ((window->style & WS_CAPTION) != WS_CAPTION) {
        return;
    }

    for (uint32_t index = 0; index < visible->count; index++) {
        caption_in(surface, window, title, active, icon,
                   gui_rect_intersect(visible->rects[index], screen_of(surface)));
    }
}

/*
 * A sizing or dialog frame is two raised edges, Windows 95's window edge,
 * with button face inside them; a thin border is one line of the window
 * frame colour.
 */
static void frame_in(GfxSurface *surface, const GuiWindow *window, RECT clip,
                     int32_t menu_bar_height)
{
    GfxRect limit = to_gfx(clip);
    GfxRect outer = to_gfx(window->window);
    RECT client = gui_frame_client(window->style, window->ex_style, window->window);
    int32_t frame = frame_width(window);
    bool static_edge = (window->ex_style & WS_EX_STATICEDGE) != 0;

    /*
     * A static edge is a sunken line, shadow grey above and left and white
     * below and right, and it goes outside a thin border, as Windows 95 draws
     * it (Q48CCA, progress: the vertical bar's edge reads black, then white,
     * going out). Inside a window edge it is drawn as before (PROVISIONAL:
     * never measured).
     */
    if (static_edge && frame < 2) {
        edge_in(surface, &limit, outer, GUI_BDR_SUNKENOUTER, 0);
        outer = gfx_rect(outer.left + 1, outer.top + 1, outer.right - 1, outer.bottom - 1);
    }

    if (frame >= 2) {
        RECT above_client = {window->window.left, window->window.top, window->window.right,
                             client.top};
        RECT left_of_client = {window->window.left, client.top, client.left, client.bottom};
        RECT right_of_client = {client.right, client.top, window->window.right, client.bottom};
        RECT below_client = {window->window.left, client.bottom, window->window.right,
                             window->window.bottom};
        GfxColor face = gui_system_color(GUI_COLOR_BTNFACE);

        gfx_fill_rect(surface, &limit, to_gfx(above_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(left_of_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(right_of_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(below_client), face);
        edge_in(surface, &limit, outer, GUI_EDGE_RAISED, 0);
    } else if (frame == 1) {
        gfx_frame_rect(surface, &limit, outer, gui_system_color(GUI_COLOR_WINDOWFRAME));
    }

    if (static_edge && frame >= 2) {
        edge_in(surface, &limit, to_gfx(client), GUI_BDR_SUNKENOUTER, 0);
    }
    if (static_edge) {
        client = gui_frame_client_ex(window->style, WS_EX_STATICEDGE, window->window);
    }

    /*
     * A client edge is sunken: shadow grey above and left, white below and
     * right, and inside it black and light grey (Q16EDIT). It goes around
     * what is below a menu bar, as Windows 95 drew Solitaire's (the w16-games
     * run).
     */
    if ((window->ex_style & WS_EX_CLIENTEDGE) != 0) {
        client.top += menu_bar_height;
        if (client.top > client.bottom) {
            client.top = client.bottom;
        }
        edge_in(surface, &limit, to_gfx(client), GUI_EDGE_SUNKEN, 0);
    }
}

/* Where the focus rectangle sits, inside the button's edges (Q12BUTN, Q16EDIT). */
#define BUTTON_FOCUS_INSET 3
#define DEFAULT_FOCUS_INSET 4

static void dot(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y, GfxColor color)
{
    gfx_fill_rect(surface, clip, gfx_rect(x, y, x + 1, y + 1), color);
}

/*
 * The focus rectangle's dots fall where x+y counted from the button's top
 * left is odd, along every edge, as DrawFocusRect places them (Q12BUTN,
 * Q16EDIT; the 16-colour screen once read them otherwise).
 */
static void dotted_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, int32_t origin_x,
                        int32_t origin_y, GfxColor color)
{
    for (int32_t y = rect.top; y < rect.bottom; y++) {
        bool edge_row = y == rect.top || y == rect.bottom - 1;

        for (int32_t x = rect.left; x < rect.right; x++) {
            bool edge = edge_row || x == rect.left || x == rect.right - 1;

            if (edge && ((x - origin_x) + (y - origin_y)) % 2 != 0) {
                dot(surface, clip, x, y, color);
            }
        }
    }
}

/*
 * A label as it shows: up to a tab, each '&' dropped but for "&&", and
 * where the mnemonic is among what shows.
 */
static uint32_t shown_label(const char *text, char *out, uint32_t out_size, int32_t *mnemonic_out)
{
    uint32_t length = 0;

    *mnemonic_out = -1;
    for (uint32_t index = 0; text[index] != '\0' && text[index] != '\t' && length + 1 < out_size;
         index++) {
        if (text[index] == '&' && text[index + 1] != '\0') {
            index++;
            if (text[index] != '&' && *mnemonic_out < 0) {
                *mnemonic_out = (int32_t) length;
            }
        }
        out[length++] = text[index];
    }

    out[length] = '\0';

    return length;
}

/* How far below the font's baseline a mnemonic's underline is drawn, as DrawTextA draws it. */
#define LABEL_UNDERLINE_DROP 1

/*
 * A label's mnemonic underline: under its character, as wide as the
 * character's extent, its advance and the overhang a made bold adds
 * (Q27KMENU: the system menu's bold Close, 9 pixels under its C), from where
 * the text before it ends.
 */
static GfxRect underline_of(const GfxFace *face, int32_t x, int32_t y, const char *shown,
                            int32_t mnemonic)
{
    int32_t left = x + gfx_text_width(face, shown, (uint32_t) mnemonic, NULL);
    int32_t top = y + gfx_face_ascent(face) + LABEL_UNDERLINE_DROP;
    int32_t width = gfx_face_advance(face, (uint8_t) shown[mnemonic]) + gfx_face_overhang(face);

    return gfx_rect(left, top, left + width, top + 1);
}

void gui_paint_label(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                     const GfxFace *face, const char *text, GfxColor color)
{
    char shown[GUI_WINDOW_TITLE_SIZE];
    int32_t mnemonic;
    uint32_t length = shown_label(text, shown, sizeof(shown), &mnemonic);

    gui_paint_text(surface, clip, x, y, face, shown, length, color, NULL);
    if (mnemonic >= 0) {
        GfxRect line = underline_of(face, x, y, shown, mnemonic);

        gui_paint_fill(surface, clip, (RECT) {line.left, line.top, line.right, line.bottom}, color);
    }
}

/* A push button's label at @p x, @p y in @p color, its mnemonic underlined. */
static void button_label_in(GfxSurface *surface, const GfxRect *limit, const GfxFace *face,
                            int32_t x, int32_t y, const char *shown, uint32_t length,
                            int32_t mnemonic, GfxColor color)
{
    gfx_draw_text(surface, limit, x, y, face, shown, length, NULL, color, NULL);
    if (mnemonic >= 0) {
        gfx_fill_rect(surface, limit, underline_of(face, x, y, shown, mnemonic), color);
    }
}

static void button_in(GfxSurface *surface, RECT limit_rect, RECT rect, const GfxFace *face,
                      const char *label, bool pushed, bool focused, bool is_default, bool disabled)
{
    GfxRect limit = to_gfx(gui_rect_intersect(limit_rect, rect));
    GfxRect whole = to_gfx(rect);
    GfxRect outer = is_default
                        ? gfx_rect(whole.left + 1, whole.top + 1, whole.right - 1, whole.bottom - 1)
                        : whole;
    GfxColor black = gui_system_color(GUI_COLOR_3DDKSHADOW);
    char shown[GUI_WINDOW_TITLE_SIZE];
    int32_t mnemonic;
    uint32_t length = shown_label(label, shown, sizeof(shown), &mnemonic);
    int32_t shift = pushed ? 1 : 0;
    int32_t text_x =
        rect.left + ((rect.right - rect.left) - gfx_text_width(face, shown, length, NULL)) / 2;
    /*
     * A row above the middle when the space left is even (Q10CHILD and
     * Q12BUTN: 7 rows above in 32; Q16EDIT: 3 in 23).
     */
    int32_t text_y = rect.top + ((rect.bottom - rect.top) - gfx_face_height(face) - 1) / 2;

    if (is_default) {
        gfx_frame_rect(surface, &limit, whole, black);
    }
    gfx_fill_rect(surface, &limit, outer, gui_system_color(GUI_COLOR_BTNFACE));
    edge_in(surface, &limit, outer, pushed ? GUI_EDGE_SUNKEN : GUI_EDGE_RAISED, GUI_BF_SOFT);

    if (disabled) {
        button_label_in(surface, &limit, face, text_x + shift + 1, text_y + shift + 1, shown,
                        length, mnemonic, gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
        button_label_in(surface, &limit, face, text_x + shift, text_y + shift, shown, length,
                        mnemonic, gui_system_color(GUI_COLOR_BTNSHADOW));
    } else {
        button_label_in(surface, &limit, face, text_x + shift, text_y + shift, shown, length,
                        mnemonic, gui_system_color(GUI_COLOR_BTNTEXT));
    }

    if (focused) {
        int32_t inset = is_default ? DEFAULT_FOCUS_INSET : BUTTON_FOCUS_INSET;

        dotted_rect(surface, &limit,
                    gfx_rect(whole.left + inset, whole.top + inset, whole.right - inset,
                             whole.bottom - inset),
                    whole.left, whole.top, gui_system_color(GUI_COLOR_BTNTEXT));
    }
}

void gui_paint_button(GfxSurface *surface, const GuiRegion *visible, RECT rect, const GfxFace *face,
                      const char *label, bool pushed, bool focused, bool is_default, bool disabled)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        button_in(surface, gui_rect_intersect(visible->rects[index], screen_of(surface)), rect,
                  face, label, pushed, focused, is_default, disabled);
    }
}

void gui_paint_button_focus(GfxSurface *surface, const GuiRegion *visible, RECT rect,
                            bool is_default)
{
    int32_t inset = is_default ? DEFAULT_FOCUS_INSET : BUTTON_FOCUS_INSET;

    for (uint32_t index = 0; index < visible->count; index++) {
        GfxRect limit = to_gfx(gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), rect));

        dotted_rect(
            surface, &limit,
            gfx_rect(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset),
            rect.left, rect.top, gui_system_color(GUI_COLOR_BTNTEXT));
    }
}

/*
 * A bar's track is a checkerboard of two colours, each pixel's chosen by
 * whether its offsets from the track's origin add up even. A window's own
 * bars lay light grey and white from the window's top left, so the bars of
 * one window line up, and the two inverted, dark grey and black, where a
 * press holds a page (Q23SCROL; which origin Windows 95 lays it from is
 * PROVISIONAL, the reference window's being even).
 */
static void track_in(GfxSurface *surface, const GfxRect *clip, const GuiTrack *track, RECT rect,
                     bool vertical, bool pressed)
{
    GfxColor even = pressed ? track->held_even : track->even;
    GfxColor odd = pressed ? track->held_odd : track->odd;
    GfxColor shadow = gui_system_color(GUI_COLOR_BTNSHADOW);
    GfxColor face = gui_system_color(GUI_COLOR_BTNFACE);

    for (int32_t y = rect.top; y < rect.bottom; y++) {
        if (y < clip->top || y >= clip->bottom) {
            continue;
        }
        for (int32_t x = rect.left; x < rect.right; x++) {
            uint32_t parity = (uint32_t) ((x - track->origin_x) + (y - track->origin_y)) & 1U;
            int32_t across = vertical ? x - rect.left : y - rect.top;
            int32_t thickness = vertical ? rect.right - rect.left : rect.bottom - rect.top;
            int32_t edge = across < thickness - 1 - across ? across : thickness - 1 - across;
            GfxColor color = parity == 0 ? even : odd;

            if (track->sides && edge == 0) {
                color = shadow;
            } else if (track->sides && edge == 1) {
                color = face;
            }
            gfx_fill_rect(surface, clip, gfx_rect(x, y, x + 1, y + 1), color);
        }
    }
}

GuiTrack gui_paint_frame_track(const GuiWindow *window)
{
    GuiTrack track = {
        .even = gui_system_color(GUI_COLOR_BTNFACE),
        .odd = gui_system_color(GUI_COLOR_BTNHIGHLIGHT),
        .held_even = GFX_RGB(0x3F, 0x3F, 0x3F),
        .held_odd = gui_system_color(GUI_COLOR_3DDKSHADOW),
        .origin_x = window->window.left,
        .origin_y = window->window.top,
    };

    return track;
}

/* A part of a bar, from @p from to @p to pixels along it. */
static RECT bar_part(RECT bar, bool vertical, int32_t from, int32_t to)
{
    return vertical ? (RECT) {bar.left, bar.top + from, bar.right, bar.top + to}
                    : (RECT) {bar.left + from, bar.top, bar.left + to, bar.bottom};
}

static void scroll_arrow_in(GfxSurface *surface, const GfxRect *clip, RECT rect, uint32_t kind,
                            bool disabled, bool held)
{
    uint32_t state = kind;

    if (disabled) {
        state |= GUI_DFCS_INACTIVE;
    } else if (held) {
        /* A held arrow is flat, as Windows 95 draws it (Q23SCROL, held_arrow). */
        state |= GUI_DFCS_PUSHED | GUI_DFCS_FLAT;
    }
    (void) gui_edge_frame_control(surface, clip, &rect, GUI_DFC_SCROLL, state);
}

/*
 * One bar: its two arrows, inactive where EnableScrollBar disabled them,
 * the track between them and, unless both are disabled, the thumb as a
 * raised edge.
 */
static void bar_at(GfxSurface *surface, const GfxRect *clip, const GuiBarLook *look)
{
    RECT rect = look->rect;
    bool vertical = look->vertical;
    GuiScrollBar bar = look->bar;
    int32_t length = vertical ? rect.bottom - rect.top : rect.right - rect.left;
    gui_scroll_part_t held = look->held;

    if (look->inactive) {
        bar.disabled = GUI_ESB_DISABLE_BOTH;
    }

    GuiScrollLayout layout = gui_scrollbar_layout(&bar, length);

    if (layout.length <= 0) {
        return;
    }

    scroll_arrow_in(surface, clip, bar_part(rect, vertical, 0, layout.arrow),
                    vertical ? GUI_DFCS_SCROLLUP : GUI_DFCS_SCROLLLEFT,
                    (bar.disabled & GUI_ESB_DISABLE_LTUP) != 0, held == GuiScrollPartLineUp);
    scroll_arrow_in(surface, clip, bar_part(rect, vertical, length - layout.arrow, length),
                    vertical ? GUI_DFCS_SCROLLDOWN : GUI_DFCS_SCROLLRIGHT,
                    (bar.disabled & GUI_ESB_DISABLE_RTDN) != 0, held == GuiScrollPartLineDown);

    int32_t track_start = layout.arrow;
    int32_t track_end = length - layout.arrow;

    if (track_start >= track_end) {
        return;
    }
    if (!layout.has_thumb) {
        track_in(surface, clip, &look->track, bar_part(rect, vertical, track_start, track_end),
                 vertical, false);
        return;
    }

    if (held == GuiScrollPartThumb) {
        layout.thumb_top = look->held_thumb_top;
    }

    int32_t thumb_end = layout.thumb_top + layout.thumb_size;

    track_in(surface, clip, &look->track, bar_part(rect, vertical, track_start, layout.thumb_top),
             vertical, held == GuiScrollPartPageUp);
    track_in(surface, clip, &look->track, bar_part(rect, vertical, thumb_end, track_end), vertical,
             held == GuiScrollPartPageDown);
    edge_in(surface, clip, to_gfx(bar_part(rect, vertical, layout.thumb_top, thumb_end)),
            GUI_EDGE_RAISED, GUI_BF_MIDDLE);
}

/* One of a window's own bars, where its style and client put it. */
static void scroll_bar_in(GfxSurface *surface, const GfxRect *clip, const GuiWindow *window,
                          uint32_t index)
{
    GuiBarLook look = {.vertical = index == GUI_SB_VERT,
                       .bar = window->scroll[index],
                       .held = window->scroll_held_bar == index ? window->scroll_held
                                                                : GuiScrollPartNone,
                       .held_thumb_top = window->scroll_thumb_top,
                       .inactive = false,
                       .track = gui_paint_frame_track(window)};

    if (!gui_window_scroll_rect(window, index, &look.rect)) {
        return;
    }
    bar_at(surface, clip, &look);
}

void gui_paint_bar(GfxSurface *surface, const GuiRegion *visible, const GuiBarLook *look)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip = gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), look->rect);
        GfxRect limit = to_gfx(clip);

        bar_at(surface, &limit, look);
    }
}

/*
 * A size box control draws the size grip's dots when it is SBS_SIZEGRIP,
 * and the face colour alone otherwise (Q32SBAR, grip_px: g and x).
 */
void gui_paint_size_box(GfxSurface *surface, const GuiRegion *visible, RECT rect, bool grip)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip =
            gui_rect_intersect(gui_rect_intersect(visible->rects[index], screen_of(surface)), rect);
        GfxRect limit = to_gfx(clip);

        if (grip) {
            gfx_fill_rect(surface, &limit, to_gfx(rect), gui_system_color(GUI_COLOR_BTNFACE));
            (void) gui_edge_frame_control(surface, &limit, &rect, GUI_DFC_SCROLL,
                                          GUI_DFCS_SCROLLSIZEGRIP);
        } else {
            gfx_fill_rect(surface, &limit, to_gfx(rect), gui_system_color(GUI_COLOR_BTNFACE));
        }
    }
}

/*
 * The box where both bars meet is the size grip on a window that can be
 * sized (Q23SCROL), plain face on any other (PROVISIONAL).
 */
static void size_box_in(GfxSurface *surface, const GfxRect *clip, const GuiWindow *window,
                        bool grip)
{
    RECT rect;

    if (!gui_window_size_box(window, &rect)) {
        return;
    }
    if (grip) {
        (void) gui_edge_frame_control(surface, clip, &rect, GUI_DFC_SCROLL,
                                      GUI_DFCS_SCROLLSIZEGRIP);
    } else {
        gfx_fill_rect(surface, clip, to_gfx(rect), gui_system_color(GUI_COLOR_BTNFACE));
    }
}

static void scroll_bars_in(GfxSurface *surface, const GuiWindow *window, RECT clip, bool grip)
{
    GfxRect limit = to_gfx(clip);

    scroll_bar_in(surface, &limit, window, GUI_SB_VERT);
    scroll_bar_in(surface, &limit, window, GUI_SB_HORZ);
    size_box_in(surface, &limit, window, grip);
}

void gui_paint_scroll_bar(GfxSurface *surface, const GuiWindow *window, uint32_t bar,
                          const GuiRegion *visible)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip = gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), window->window);
        GfxRect limit = to_gfx(clip);

        scroll_bar_in(surface, &limit, window, bar);
    }
}

void gui_paint_frame(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                     const GfxIconImage *icon, bool grip, int32_t menu_bar_height,
                     const GuiRegion *visible)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip = gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), window->window);

        frame_in(surface, window, clip, menu_bar_height);
        scroll_bars_in(surface, window, clip, grip);
    }

    gui_paint_caption(surface, window, title, active, icon, visible);
}

#define CHECK_MARK_SIZE 13

/* The tick: three pixels in each of seven columns, two steps down and four up. */
static bool tick_at(int32_t x, int32_t y)
{
    int32_t top = x < 2 ? x + 2 : 6 - x;

    return x >= 0 && x < 7 && y >= top && y < top + 3;
}

/*
 * What each pixel of a check box or a radio button is, both 13 pixels square:
 * 'G' shadow, 'K' dark shadow, 'W' highlight, 'L' light, 'w' the inside, 'k'
 * the mark on it, and '.' what is under it. The box is a sunken edge of two
 * lines with the tick in it, the radio button two rings and a dot round a
 * point between the pixels, dark towards the upper left and lit towards the
 * lower right. The look is Windows 95's (Q18RES), apart from the radio
 * button's dot, which the probe never saw checked (PROVISIONAL).
 */
static char check_box_at(int32_t x, int32_t y)
{
    int32_t dark = x < y ? x : y;
    int32_t lit = CHECK_MARK_SIZE - 1 - (x > y ? x : y);

    if (dark >= 2 && lit >= 2) {
        return tick_at(x - 3, y - 3) ? 'k' : 'w';
    }
    /* The lit lines have the corners where the two meet. */
    if (lit <= dark) {
        return lit == 0 ? 'W' : 'L';
    }

    return dark == 0 ? 'G' : 'K';
}

static char radio_at(int32_t x, int32_t y)
{
    /* Everything is doubled here, since the middle lies between two pixels. */
    int32_t across = 2 * x - 13;
    int32_t down = 2 * y - 11;
    int32_t away = across * across + down * down;
    bool lit = across + down > 0 || (across + down == 0 && down > 0);

    if (away > 130) {
        return '.';
    }
    if (away > 98) {
        return lit ? 'W' : 'G';
    }
    if (away > 58) {
        return lit ? 'L' : 'K';
    }

    return away > 10 ? 'w' : 'k';
}

#define CHECK_THIRD_STATE 2U

/*
 * A box in its third state is highlight and face by turns inside, highlight
 * where @p even, its mark in the shadow colour (Q45PIX, check3). A disabled
 * one's inside is the face's alone, as another disabled box's (PROVISIONAL).
 */
static GfxColor check_color(char code, uint32_t check, bool disabled, bool even, bool *draw)
{
    bool third = check == CHECK_THIRD_STATE;
    uint32_t inside = disabled || (third && !even) ? GUI_COLOR_BTNFACE
                      : third                      ? GUI_COLOR_BTNHIGHLIGHT
                                                   : GUI_COLOR_WINDOW;

    *draw = true;

    switch (code) {
    case 'G':
        return gui_system_color(GUI_COLOR_BTNSHADOW);
    case 'K':
        return gui_system_color(GUI_COLOR_3DDKSHADOW);
    case 'W':
        return gui_system_color(GUI_COLOR_BTNHIGHLIGHT);
    case 'L':
        return gui_system_color(GUI_COLOR_3DLIGHT);
    case 'k':
        return gui_system_color(check == 0          ? inside
                                : disabled || third ? GUI_COLOR_BTNSHADOW
                                                    : GUI_COLOR_WINDOWTEXT);
    case 'w':
        return gui_system_color(inside);
    default:
        *draw = false;
        return gui_system_color(GUI_COLOR_WINDOW);
    }
}

void gui_paint_check_mark(GfxSurface *surface, const GuiRegion *visible, int32_t x, int32_t y,
                          bool radio, uint32_t check, bool disabled)
{
    char (*at)(int32_t x, int32_t y) = radio ? radio_at : check_box_at;

    for (uint32_t index = 0; index < visible->count; index++) {
        GfxRect clip = to_gfx(gui_rect_intersect(visible->rects[index], screen_of(surface)));

        for (int32_t row = 0; row < CHECK_MARK_SIZE; row++) {
            for (int32_t column = 0; column < CHECK_MARK_SIZE; column++) {
                bool draw;
                GfxColor color =
                    check_color(at(column, row), check, disabled, (row + column) % 2 == 0, &draw);

                if (draw) {
                    gfx_fill_rect(surface, &clip,
                                  gfx_rect(x + column, y + row, x + column + 1, y + row + 1),
                                  color);
                }
            }
        }
    }
}

#define MENU_CHECK_LEFT 6
#define MENU_CHECK_TOP 5

/*
 * An item that opens a submenu shows OBM_MNARROW's triangle, four columns
 * from seven rows tall to one, ending 7 pixels in from the item's right
 * and starting 4 rows down (K03: the console window's Edit).
 */
#define MENU_ARROW_RIGHT 10
#define MENU_ARROW_TOP 4
#define MENU_ARROW_COLUMNS 4

void gui_paint_label_grayed(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                            const GfxFace *face, const char *text)
{
    gui_paint_label(surface, clip, x + 1, y + 1, face, text,
                    gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
    gui_paint_label(surface, clip, x, y, face, text, gui_system_color(GUI_COLOR_BTNSHADOW));
}

/*
 * Grayed text is embossed: highlight a pixel down and right, the shadow over
 * it, in a template's menu and a text box's alike (Q20MENU, Q26RBTN; the
 * 16-colour screen once showed a text box's flat).
 */
static void menu_text(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                      const GfxFace *face, const char *text, bool grayed, bool selected,
                      bool is_label)
{
    GfxColor color = gui_system_color(selected ? GUI_COLOR_HIGHLIGHTTEXT : GUI_COLOR_MENUTEXT);

    if (grayed && !selected) {
        if (is_label) {
            gui_paint_label(surface, clip, x + 1, y + 1, face, text,
                            gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
        } else {
            gui_paint_text(surface, clip, x + 1, y + 1, face, text, (uint32_t) strlen(text),
                           gui_system_color(GUI_COLOR_BTNHIGHLIGHT), NULL);
        }
        color = gui_system_color(GUI_COLOR_BTNSHADOW);
    } else if (grayed) {
        color = gui_system_color(GUI_COLOR_GRAYTEXT);
    }

    if (is_label) {
        gui_paint_label(surface, clip, x, y, face, text, color);
    } else {
        gui_paint_text(surface, clip, x, y, face, text, (uint32_t) strlen(text), color, NULL);
    }
}

/*
 * Where a maximized MDI child's icon and buttons lie in their items: the
 * icon 4 pixels in and one down; the buttons a caption's own size, two down,
 * the first two in from its item's left, the others at theirs (Q41MDIB
 * bar_icon and bar_end). One held down is drawn so (PROVISIONAL).
 */
#define BAR_ICON_LEFT 4
#define BAR_ICON_TOP 1
#define BAR_ICON_SIZE 16
#define BAR_BUTTON_WIDTH 16
#define BAR_BUTTON_HEIGHT 14
#define BAR_BUTTON_TOP 2
#define BAR_FIRST_BUTTON_LEFT 2

static void menu_picture(GfxSurface *surface, RECT limit_rect, RECT place, const GuiMenuItem *item,
                         bool pushed, const GfxIconImage *icon)
{
    GfxRect limit = to_gfx(limit_rect);

    if (item->bitmap == GUI_MENU_PICTURE_SYSTEM) {
        if (icon != NULL) {
            gfx_icon_draw(surface, &limit, place.left + BAR_ICON_LEFT, place.top + BAR_ICON_TOP,
                          BAR_ICON_SIZE, BAR_ICON_SIZE, icon,
                          GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE, NULL, false);
        }
        return;
    }

    bool grayed = item->bitmap == GUI_MENU_PICTURE_MINIMIZE_GRAYED ||
                  item->bitmap == GUI_MENU_PICTURE_CLOSE_GRAYED;
    bool first = item->bitmap == GUI_MENU_PICTURE_MINIMIZE ||
                 item->bitmap == GUI_MENU_PICTURE_MINIMIZE_GRAYED;
    int32_t left = place.left + (first ? BAR_FIRST_BUTTON_LEFT : 0);
    RECT button = {left, place.top + BAR_BUTTON_TOP, left + BAR_BUTTON_WIDTH,
                   place.top + BAR_BUTTON_TOP + BAR_BUTTON_HEIGHT};
    const GuiGlyph *glyph = first                                      ? &minimize_glyph
                            : item->bitmap == GUI_MENU_PICTURE_RESTORE ? &restore_glyph
                                                                       : &close_glyph;

    caption_button_in(surface, &limit, button, glyph, pushed && !grayed, !grayed);
}

void gui_paint_menu_bar(GfxSurface *surface, const GuiRegion *visible, RECT bar,
                        const GuiMenu *menu, uint32_t highlighted, bool byte_aligned,
                        const GfxIconImage *icon)
{
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    int32_t text_top = bar.top + (GUI_MENU_BAR_ITEM_HEIGHT - gfx_face_height(&face)) / 2;

    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip_rect =
            gui_rect_intersect(gui_rect_intersect(visible->rects[index], bar), screen_of(surface));
        GuiRegion clip;

        gui_region_init(&clip, clip_rect);
        gui_paint_fill(surface, &clip, bar, gui_system_color(GUI_COLOR_MENU));

        for (uint32_t position = 0; menu != NULL && position < menu->count; position++) {
            const GuiMenuItem *item = &menu->items[position];
            RECT place = gui_menu_bar_item(menu, bar, position, &face, byte_aligned);
            bool selected = position == highlighted;

            if (gui_menu_owner_drawn(item)) {
                continue;
            }
            if (gui_menu_picture(item)) {
                menu_picture(surface, clip_rect, place, item, selected, icon);
                continue;
            }
            if (selected) {
                gui_paint_fill(surface, &clip, place, gui_system_color(GUI_COLOR_HIGHLIGHT));
            }
            menu_text(surface, &clip, place.left + GUI_MENU_BAR_PADDING, text_top, &face,
                      item->text, (item->flags & GUI_MF_GRAYED) != 0, selected, true);
        }
    }
}

/* The tick, where a checked item's text is not (Q20MENU, view). */
static void menu_check(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                       GfxColor color)
{
    for (int32_t row = 0; row < 7; row++) {
        for (int32_t column = 0; column < 7; column++) {
            if (tick_at(column, row)) {
                RECT dot = {x + column, y + row, x + column + 1, y + row + 1};

                gui_paint_fill(surface, clip, dot, color);
            }
        }
    }
}

/*
 * A radio item's bullet where its check mark would be, a dot 5 pixels across
 * (MFT_RADIOCHECK; its pixels were not measured, PROVISIONAL).
 */
static void menu_bullet(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                        GfxColor color)
{
    static const int8_t inset[] = {1, 0, 0, 0, 1};

    for (int32_t row = 0; row < 5; row++) {
        RECT line = {x + 1 + inset[row], y + 1 + row, x + 6 - inset[row], y + 2 + row};

        gui_paint_fill(surface, clip, line, color);
    }
}

void gui_paint_menu_check(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                          GfxColor color)
{
    menu_check(surface, clip, x, y, color);
}

static void menu_arrow(GfxSurface *surface, const GuiRegion *clip, RECT place, GfxColor color)
{
    int32_t left = place.right - MENU_ARROW_RIGHT;
    int32_t top = place.top + MENU_ARROW_TOP;

    for (int32_t column = 0; column < MENU_ARROW_COLUMNS; column++) {
        RECT line = {left + column, top + column, left + column + 1,
                     top + 2 * MENU_ARROW_COLUMNS - 1 - column};

        gui_paint_fill(surface, clip, line, color);
    }
}

/* A menu's default item is drawn bold (Q27KMENU, run 3's shots: the system menu's Close). */
void gui_paint_menu_popup(GfxSurface *surface, const GuiRegion *visible, RECT popup,
                          const GuiMenu *menu, uint32_t selected)
{
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    GfxFace bold = face;

    bold.bold = true;

    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip_rect = gui_rect_intersect(gui_rect_intersect(visible->rects[index], popup),
                                            screen_of(surface));
        GfxRect limit = to_gfx(clip_rect);
        GuiRegion clip;

        gui_region_init(&clip, clip_rect);
        edge_in(surface, &limit, to_gfx(popup), GUI_EDGE_RAISED, GUI_BF_MIDDLE);
        gui_paint_fill(surface, &clip,
                       gui_rect_offset((RECT) {2, 2, popup.right - popup.left - 2,
                                               popup.bottom - popup.top - 2},
                                       popup.left, popup.top),
                       gui_system_color(GUI_COLOR_MENU));

        for (uint32_t position = 0; position < menu->count; position++) {
            const GuiMenuItem *item = &menu->items[position];
            RECT place = gui_menu_popup_item(menu, popup, position);
            int32_t accelerator_left = gui_menu_accelerator_left_at(menu, position, &face);

            /* MF_MENUBARBREAK's gap holds an etched line in its middle two pixels (MN07). */
            if (position > 0 && (item->flags & GUI_MF_MENUBARBREAK) != 0 &&
                gui_menu_column_first(menu, position) == position) {
                int32_t x = place.left - GUI_MENU_COLUMN_GAP + 1;
                RECT shadow = {x, popup.top + GUI_MENU_POPUP_BORDER, x + 1,
                               popup.bottom - GUI_MENU_POPUP_BORDER};
                RECT light = {x + 1, shadow.top, x + 2, shadow.bottom};

                gui_paint_fill(surface, &clip, shadow, gui_system_color(GUI_COLOR_BTNSHADOW));
                gui_paint_fill(surface, &clip, light, gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
            }
            bool highlighted = position == selected;
            bool grayed = (item->flags & GUI_MF_GRAYED) != 0;

            if (gui_menu_owner_drawn(item)) {
                continue;
            }
            if ((item->flags & GUI_MF_SEPARATOR) != 0) {
                RECT shadow = {place.left, place.top + 3, place.right, place.top + 4};
                RECT light = {place.left, place.top + 4, place.right, place.top + 5};

                gui_paint_fill(surface, &clip, shadow, gui_system_color(GUI_COLOR_BTNSHADOW));
                gui_paint_fill(surface, &clip, light, gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
                continue;
            }

            if (highlighted) {
                gui_paint_fill(surface, &clip, place, gui_system_color(GUI_COLOR_HIGHLIGHT));
            }
            if ((item->flags & GUI_MF_CHECKED) != 0) {
                GfxColor mark =
                    gui_system_color(highlighted ? GUI_COLOR_HIGHLIGHTTEXT : GUI_COLOR_MENUTEXT);

                if ((item->flags & GUI_MF_RADIOCHECK) != 0) {
                    menu_bullet(surface, &clip, place.left + MENU_CHECK_LEFT,
                                place.top + MENU_CHECK_TOP, mark);
                } else {
                    menu_check(surface, &clip, place.left + MENU_CHECK_LEFT,
                               place.top + MENU_CHECK_TOP, mark);
                }
            }

            int32_t text_y = place.top + GUI_MENU_POPUP_TEXT_TOP;
            const GfxFace *drawn = (item->flags & GUI_MF_DEFAULT) != 0 ? &bold : &face;

            menu_text(surface, &clip, place.left + GUI_MENU_POPUP_TEXT_LEFT, text_y, drawn,
                      item->text, grayed, highlighted, true);

            const char *tab = gui_menu_accelerator(item->text);

            if (tab != NULL) {
                menu_text(surface, &clip, place.left + accelerator_left, text_y, drawn, tab, grayed,
                          highlighted, false);
            }
            /* A grayed item's arrow is the gray text's colour (PROVISIONAL). */
            if (item->submenu != 0) {
                menu_arrow(surface, &clip, place,
                           gui_system_color(highlighted ? GUI_COLOR_HIGHLIGHTTEXT
                                            : grayed    ? GUI_COLOR_GRAYTEXT
                                                        : GUI_COLOR_MENUTEXT));
            }
        }
    }
}

void gui_paint_menu_item_arrow(GfxSurface *surface, const GuiRegion *visible, RECT place,
                               bool highlighted)
{
    menu_arrow(surface, visible, place,
               gui_system_color(highlighted ? GUI_COLOR_HIGHLIGHTTEXT : GUI_COLOR_MENUTEXT));
}

/*
 * Where a group box's label starts, and the gap left round it in the frame
 * (run 3's shot N08: the Find box's "Direction").
 */
#define GROUP_LABEL_INSET 9
#define GROUP_LABEL_GAP 2

void gui_paint_group_box(GfxSurface *surface, const GuiRegion *visible, RECT rect,
                         const GfxFace *face, const char *label, GfxColor color, GfxColor fill)
{
    char shown[GUI_WINDOW_TITLE_SIZE];
    int32_t mnemonic;
    uint32_t length = shown_label(label, shown, sizeof(shown), &mnemonic);
    int32_t height = gfx_face_height(face);
    GfxRect frame = gfx_rect(rect.left, rect.top + height / 2, rect.right, rect.bottom);

    for (uint32_t index = 0; index < visible->count; index++) {
        GfxRect clip = to_gfx(visible->rects[index]);

        edge_in(surface, &clip, frame, GUI_BDR_SUNKENOUTER | GUI_BDR_RAISEDINNER, 0);
    }

    if (length == 0) {
        return;
    }

    int32_t x = rect.left + GROUP_LABEL_INSET;
    RECT behind = {x - GROUP_LABEL_GAP, rect.top,
                   x + gfx_text_width(face, shown, length, NULL) + GROUP_LABEL_GAP,
                   rect.top + height};

    gui_paint_fill(surface, visible, gui_rect_intersect(behind, rect), fill);
    gui_paint_label(surface, visible, x, rect.top, face, label, color);
}
