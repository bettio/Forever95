/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_PAINT_H_
#define _GUI_PAINT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_menu.h"
#include "gui_region.h"
#include "gui_window.h"
#include "icon.h"
#include "surface.h"
#include "text.h"
#include "user32_abi.h"

/*
 * What the window system draws, as drawing: the desktop, a window's frame
 * and caption, a filled rectangle and a run of text. It knows windows and
 * colours but nothing of how a program asked for them, and it reaches pixels
 * only through the renderer (documents/02 §17, §18). Everything is clipped to
 * the surface and to the region it is given, in screen coordinates, which
 * is only ever what the window system says can be seen (ADR-076).
 *
 * The frame, the caption and the title have Windows 95's metrics and
 * colours (ADR-074); the caption's icon and buttons are its pixels, as the
 * reference machine drew them (Q15NCWIN, ADR-094).
 */

/* The system colours a program can name, COLOR_SCROLLBAR to COLOR_INFOBK. */
#define GUI_SYSTEM_COLORS 25U

#define GUI_COLOR_BACKGROUND 1U
#define GUI_COLOR_ACTIVECAPTION 2U
#define GUI_COLOR_INACTIVECAPTION 3U
#define GUI_COLOR_MENU 4U
#define GUI_COLOR_WINDOW 5U
#define GUI_COLOR_WINDOWFRAME 6U
#define GUI_COLOR_MENUTEXT 7U
#define GUI_COLOR_WINDOWTEXT 8U
#define GUI_COLOR_APPWORKSPACE 12U
#define GUI_COLOR_HIGHLIGHT 13U
#define GUI_COLOR_HIGHLIGHTTEXT 14U
#define GUI_COLOR_CAPTIONTEXT 9U
#define GUI_COLOR_BTNFACE 15U
#define GUI_COLOR_BTNSHADOW 16U
#define GUI_COLOR_GRAYTEXT 17U
#define GUI_COLOR_BTNTEXT 18U
#define GUI_COLOR_INACTIVECAPTIONTEXT 19U
#define GUI_COLOR_BTNHIGHLIGHT 20U
#define GUI_COLOR_3DDKSHADOW 21U
#define GUI_COLOR_3DLIGHT 22U

/*
 * Where the title starts, from the caption's left: 2 pixels past the system
 * menu's icon, or 2 pixels in on a caption with none (Q35FONT ui: the title's
 * ink matched to the pixel; run 3's message boxes).
 */
#define GUI_CAPTION_TEXT_LEFT 20
#define GUI_CAPTION_TEXT_INSET 2

/**
 * @brief A system colour: Windows 95's (Q06METR) until one is set; black past the table
 */
GfxColor gui_system_color(uint32_t index);

/**
 * @brief Give a system colour another value, for every program; an index past the table is ignored
 */
void gui_system_color_set(uint32_t index, GfxColor color);

/**
 * @brief Put Windows 95's colours back, as a boot has them
 */
void gui_system_colors_reset(void);

/**
 * @brief The colour a class brush paints, when it names one
 *
 * A brush handle from 1 to 25 is a system colour plus one, as
 * (HBRUSH) (COLOR_WINDOW + 1) is. There are no other brushes yet.
 */
bool gui_brush_color(uint32_t brush, GfxColor *color_out);

/* A desktop pattern's rows, eight bits each. */
#define GUI_PATTERN_ROWS 8U

/*
 * The desktop's wallpaper (ADR-254): a picture at most the screen's size,
 * repeated from the screen's top left, or once in its middle; and its
 * pattern under the picture, when it has one (ADR-406).
 */
typedef struct
{
    const GfxSurface *picture;
    bool tiled;
    bool patterned;
    uint8_t pattern[GUI_PATTERN_ROWS];
} GuiWallpaper;

/**
 * @brief Fill part of the desktop with its colour, its pattern over it and its
 *        wallpaper over both
 *
 * @param area What of the desktop shows there: the caller has taken out
 *             every window above it
 * @param wallpaper The wallpaper, or NULL, or one with no picture, for none
 * @param laid The screen the wallpaper is laid out on, tiled from its top
 *             left or centred in it, in the surface's coordinates: a memory
 *             DC's bitmap is laid as the screen's top left (Q100WALL mem_a);
 *             the pattern's rows and bits start at its top left too
 */
void gui_paint_desktop(GfxSurface *surface, const GuiRegion *area, const GuiWallpaper *wallpaper,
                       RECT laid);

/**
 * @brief Draw one of a window's scroll bars again, as a change to it or a
 * press on it asks
 *
 * @param bar GUI_SB_HORZ or GUI_SB_VERT
 */
void gui_paint_scroll_bar(GfxSurface *surface, const GuiWindow *window, uint32_t bar,
                          const GuiRegion *visible);

/*
 * What a bar's track is filled with between its arrows and round its thumb:
 * a checkerboard whose colour at x, y is even or odd by whether x + y,
 * counted from the origin, is even; a solid track has both colours alike.
 * The held colours are where a press holds a page.
 */
typedef struct GuiTrack
{
    GfxColor even;
    GfxColor odd;
    GfxColor held_even;
    GfxColor held_odd;
    int32_t origin_x;
    int32_t origin_y;
    /*
     * A brush a program answered: two-pixel lines along the track's sides,
     * shadow outside and face inside, with the brush between them (Q32SBAR,
     * h_red and v_red_b).
     */
    bool sides;
} GuiTrack;

/* A bar drawn anywhere: a window's own, or the whole of a scroll bar control. */
typedef struct GuiBarLook
{
    /* On the screen. */
    RECT rect;
    bool vertical;
    GuiScrollBar bar;
    /* The part a press holds, and where a held thumb is drawn, from the bar's top or left. */
    gui_scroll_part_t held;
    int32_t held_thumb_top;
    /* A disabled control: both arrows grey and no thumb, whatever the bar's own flags. */
    bool inactive;
    GuiTrack track;
} GuiBarLook;

/** @brief The track a window's own bars have: light grey and white from its top left */
GuiTrack gui_paint_frame_track(const GuiWindow *window);

/** @brief A bar, its arrows, track and thumb, in each visible piece */
void gui_paint_bar(GfxSurface *surface, const GuiRegion *visible, const GuiBarLook *look);

/**
 * @brief A size box control: the size grip's dots, or with no grip the
 * plain face
 */
void gui_paint_size_box(GfxSurface *surface, const GuiRegion *visible, RECT rect, bool grip);

/**
 * @brief Draw a window's frame and caption, with the title it answered
 *
 * @param icon The small icon its caption shows, drawn 16x16 two pixels in
 * and one down as DrawIconEx draws it (Q37ICON small), or NULL for a caption
 * with none, whose title starts at its left
 * @param grip Whether its size box, where both scroll bars meet, shows the
 * size grip, as one that sizes a window does (gui_window_box_sizes)
 * @param menu_bar_height How tall its menu bar is, 0 for none: a client edge
 * goes around what is below it, the bar being USER32's to draw
 * @param visible What of the window may be drawn on, in screen coordinates
 */
void gui_paint_frame(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                     const GfxIconImage *icon, bool grip, int32_t menu_bar_height,
                     const GuiRegion *visible);

/**
 * @brief Draw only the caption, as activation changes it
 */
void gui_paint_caption(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                       const GfxIconImage *icon, const GuiRegion *visible);

/* The glyphs a caption button can show. */
typedef enum
{
    GuiCaptionMinimize,
    GuiCaptionMaximize,
    GuiCaptionRestore,
    GuiCaptionClose
} gui_caption_glyph_t;

/**
 * @brief One caption button over @p rect, raised or held down, with its glyph
 */
void gui_paint_caption_glyph(GfxSurface *surface, RECT rect, gui_caption_glyph_t glyph,
                             bool pushed);

/**
 * @brief A menu item's 7x7 check mark at x, y
 */
void gui_paint_menu_check(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                          GfxColor color);

/**
 * @brief Draw only the caption's buttons, as holding one down changes them
 */
void gui_paint_caption_buttons(GfxSurface *surface, const GuiWindow *window,
                               const GuiRegion *visible);

/* How gui_paint_button's button looks. */
#define GUI_BUTTON_DOWN 0x1U
#define GUI_BUTTON_DEFAULT 0x2U
/* It is a program's for Windows 3.x (GuiWindow.before_95). */
#define GUI_BUTTON_BEFORE_95 0x4U
/* A check box that looks like one (BS_PUSHLIKE) and is checked. */
#define GUI_BUTTON_CHECKED 0x8U

/**
 * @brief Draw a push button's face and its 3-D edges over @p rect
 *
 * Raised, the outer edge is white above and left and black below and right,
 * the inner one light and shadow grey. Pushed, the edges are sunken. The
 * default button has a black frame around all of that (Q10CHILD, Q12BUTN,
 * Q16EDIT). In a program for Windows 3.x the two edges' colours above and left
 * are the other way round (Q121LOK). A checked one is sunken too, its face a
 * checkerboard with the highlight (Q121PLK).
 *
 * @param look GUI_BUTTON_* flags
 */
void gui_paint_button(GfxSurface *surface, const GuiRegion *visible, RECT rect, uint32_t look);

/**
 * @brief The dots of the push button @p rect's focus, all along @p focus's
 *        edges (Q12BUTN, Q16EDIT)
 *
 * Black on the face. On a checked one's board they fall on the highlight, and
 * are what is left of that without the face's colour (Q121PLK).
 *
 * @param look What gui_paint_button drew it with
 */
void gui_paint_button_focus(GfxSurface *surface, const GuiRegion *visible, RECT rect, RECT focus,
                            uint32_t look);

/**
 * @brief Draw a check box's box, or a radio button's circle, with its top
 *        left at x, y: 13 by 13 pixels, the lines as Windows 95 draws them
 *        (Q18RES)
 *
 * @param check BST_UNCHECKED, BST_CHECKED or BST_INDETERMINATE, whose mark
 *              is gray on a pattern (Q45PIX)
 * @param held Drawn as while the mouse or Space holds it: the inside in the
 *             button face's colour (Q61OBM's picture of OBM_CHECKBOXES)
 * @param disabled Drawn as a disabled control's: the inside in that colour
 *                 too (Solitaire's Keep score, run 4's shot L07) and the
 *                 mark in the shadow colour
 */
void gui_paint_check_mark(GfxSurface *surface, const GuiRegion *visible, int32_t x, int32_t y,
                          bool radio, uint32_t check, bool held, bool disabled);

/**
 * @brief Draw a group box's etched frame from half its font's height down, and
 *        @p fill where its label goes over it, as Windows 95 drew the Find
 *        box's (run 3's shot N08)
 *
 * @param label Where the label goes, as wide as it is: 0 for none.
 */
void gui_paint_group_frame(GfxSurface *surface, const GuiRegion *visible, RECT rect,
                           const GfxFace *face, RECT label, GfxColor fill);

/**
 * @brief Draw a menu bar over @p bar: the menu's colour and each item's text
 *        from the left, its mnemonic underlined, grayed ones embossed
 *
 * Each item is where gui_menu_bar_item puts it (Q20MENU), its text in the
 * menu font 6 pixels in and in the middle of the bar (Q35FONT ui). The item
 * at @p highlighted, if any, is filled with the highlight colour, its text
 * in the highlight text colour. An owner-drawn item is left to its owner.
 *
 * @param highlighted A position, or GUI_MENU_NO_POSITION
 * @param byte_aligned Whether the window's class has CS_BYTEALIGNCLIENT
 * @param icon What GUI_MENU_PICTURE_SYSTEM's item shows, the maximized MDI
 *             child's small icon, or NULL
 */
void gui_paint_menu_bar(GfxSurface *surface, const GuiRegion *visible, RECT bar,
                        const GuiMenu *menu, uint32_t highlighted, bool byte_aligned,
                        const GfxIconImage *icon);

/**
 * @brief Draw a popup menu at @p popup, as gui_menu_popup_size sized it
 *
 * A raised frame over the menu's colour, then each item: its check mark,
 * its label with the mnemonic underlined and its accelerator in a column of
 * its own, embossed when grayed; a separator as a shadow line over a
 * highlight line. The item at @p selected is highlighted (Q20MENU). An
 * owner-drawn item is left to its owner: only the menu's colour is under it.
 *
 * @param selected A position, or GUI_MENU_NO_POSITION
 */
/**
 * @brief A popup item's submenu arrow alone, drawn over what its owner drew
 *        there: Windows 95 draws it on an owner-drawn item too (Q82MDRW, MN05)
 */
void gui_paint_menu_item_arrow(GfxSurface *surface, const GuiRegion *visible, RECT place,
                               bool highlighted);

void gui_paint_menu_popup(GfxSurface *surface, const GuiRegion *visible, RECT popup,
                          const GuiMenu *menu, uint32_t selected);

/**
 * @brief Draw a control's or a menu item's label with its cell's top left at
 * x, y: up to a tab, each '&' dropped but for "&&", the character after the
 * first underlined across its advance, the row below the baseline
 */
/* A disabled control's label: embossed, the shadow over a highlight copy a pixel down and right. */
void gui_paint_label_grayed(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                            const GfxFace *face, const char *text);

void gui_paint_label(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                     const GfxFace *face, const char *text, GfxColor color);

/**
 * @brief Draw an icon at its size with its top left at x, y, as DrawIcon
 * does: its mask ANDed onto the screen and its image XORed over it
 */
void gui_paint_icon(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                    const GfxIconImage *icon);

/**
 * @brief Fill a rectangle, both it and the clip in screen coordinates
 */
void gui_paint_fill(GfxSurface *surface, const GuiRegion *clip, RECT rect, GfxColor color);

/**
 * @brief Draw text in a face with its first cell's top left at x, y
 *
 * @param background NULL draws only the glyphs' ink
 */
void gui_paint_text(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                    const GfxFace *face, const char *text, uint32_t length, GfxColor foreground,
                    const GfxColor *background);

/**
 * @brief Draw text in a face with its first cell's top left at x, y
 *
 * @param dx Each byte's advance instead of the face's, or NULL
 * @param background NULL draws only the glyphs' ink
 */
void gui_paint_text_face(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                         const GfxFace *face, const char *text, uint32_t length, const int32_t *dx,
                         GfxColor foreground, const GfxColor *background);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_PAINT_H_ */
