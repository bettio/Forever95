/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_DC_H_
#define _GUI_DC_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_mapping.h"
#include "object_pool.h"
#include "surface.h"
#include "user32_abi.h"

/*
 * Device contexts: where a window's drawing lands and how it is clipped,
 * with the state GDI calls change. A DC belongs to the program that got it
 * (ADR-669), and its handle is shaped like an HWND but starts at 0x400 and is
 * tagged 1 (gui_window.h), so the two can never be taken for each other
 * (documents/02 §6.2, ADR-074).
 *
 * The table grows with what programs ask for (ADR-810): a program may keep a
 * DC for each of a hundred controls. What bounds it is the handles' range,
 * past the 4096 that a program got on Windows 95 without coming to an end
 * (Q119DCS).
 */
#define GUI_DC_MOST 0x3F00U
/* The DCs there is always room for. */
#define GUI_DC_FIRST 32U

/* SetROP2's mixes, R2_BLACK to R2_WHITE; R2_COPYPEN is where every DC starts (Q36RGN start). */
#define GUI_R2_FIRST 1U
#define GUI_R2_COPYPEN 13U

/* SetPolyFillMode's modes. */
#define GUI_ALTERNATE 1U
#define GUI_WINDING 2U

/* SetArcDirection's directions. */
#define GUI_AD_COUNTERCLOCKWISE 1U
#define GUI_AD_CLOCKWISE 2U
#define GUI_R2_LAST 16U

#define GUI_OBJECT_DC 2U
/* A state SaveDC keeps: an object of the table as a DC is, which no handle finds. */
#define GUI_OBJECT_DC_STATE 3U

/* SetBkMode's two modes; a paint DC starts OPAQUE (Q06METR). */
#define GUI_BK_TRANSPARENT 1U
#define GUI_BK_OPAQUE 2U

/* SetICMMode's modes a DC can be in. */
#define GUI_ICM_OFF 1U
#define GUI_ICM_ON 2U

/* What a DC covers of its window, and so how it goes with it. */
typedef enum
{
    /* No window's, or a menu item's: it stays as it was made. */
    GuiDcStays,
    /* A part of its window's client, which stays where it is on the screen (BeginPaint's). */
    GuiDcPart,
    /* The whole client, or its parent's (visible_hwnd). */
    GuiDcClient,
    /* The whole window, from its own corner (GetWindowDC's). */
    GuiDcWindow
} gui_dc_covers_t;

typedef struct GuiDc
{
    uint32_t hdc;
    /* The program that got it, any of whose threads may use it. */
    uint32_t owner_pid;
    uint32_t hwnd;
    gui_dc_covers_t covers;
    /* A window's or a class's for life: giving it back does nothing, and painting borrows it. */
    bool kept;
    /* The client's top left, in screen coordinates: where (0, 0) draws. */
    int32_t origin_x;
    int32_t origin_y;
    /* In screen coordinates. */
    RECT clip;
    GfxColor text_color;
    GfxColor background_color;
    /*
     * The two as they were set, where that named a palette's entry, and 0
     * where it did not: what reading them answers (Q100PAL pidxc).
     */
    uint32_t text_entry;
    uint32_t background_entry;
    uint32_t background_mode;
    /* The selected pen and brush, and where LineTo draws from (client coordinates). */
    uint32_t pen;
    uint32_t brush;
    uint32_t font;
    int32_t position_x;
    int32_t position_y;
    /* A paint DC hid its window's caret, which EndPaint shows again. */
    bool caret_hidden;
    /*
     * A memory DC (CreateCompatibleDC) draws into its selected bitmap, whose
     * pixels are its whole surface: origin 0, 0 and the clip its size.
     */
    bool memory;
    /*
     * An information context (CreateICA): the screen's to ask about, with
     * nowhere to draw (Q53GAME icdraw).
     */
    bool information;
    /*
     * A DC of the whole screen CreateDCA made for the display: DeleteDC's to
     * free, as a memory DC is, where GetDC's is ReleaseDC's.
     */
    bool created;
    uint32_t bitmap;
    uint32_t palette;
    /* SetStretchBltMode's; BLACKONWHITE to start with (Q34BMP stretch prev=1). */
    uint32_t stretch_mode;
    /*
     * SetBrushOrgEx's origin, in device coordinates: a brush takes it when it
     * is realized, which is when it is selected after UnrealizeObject, not
     * when the origin changes (Q34BMP org35, org35u; gui_gdi.h).
     */
    int32_t brush_origin_x;
    int32_t brush_origin_y;
    /* SetTextAlign's: TA_TOP | TA_LEFT to start with (Q35FONT cp prev=0). */
    uint32_t text_align;
    /* From the logical coordinates a program gives to the DC's device coordinates. */
    GuiMapping mapping;
    /* SetROP2's mix. */
    uint32_t rop2;
    /* SetPolyFillMode's mode, as given: WINDING (2) fills by winding, any other alternately. */
    uint32_t poly_fill_mode;
    /* SetArcDirection's: AD_COUNTERCLOCKWISE (1) or AD_CLOCKWISE (2). */
    uint32_t arc_direction;
    /* SetTextCharacterExtra's pixels after each character. */
    int32_t char_extra;
    /* SetTextJustification's pixels, shared among that many break characters of each run. */
    int32_t break_extra;
    int32_t break_count;
    /* SetMapperFlags', kept and read back: every face here has the screen's aspect. */
    uint32_t mapper_flags;
    /*
     * How many states SaveDC holds for the DC, and the newest one's name in
     * the table: each state names the one before it in its own.
     */
    uint32_t saved_levels;
    uint32_t saved;
    /*
     * The program's clip region (SelectClipRgn and the clip calls) and the
     * window system's (a paint DC's update region, GetDCEx's), both in
     * device coordinates, by the window system's names for their
     * rectangles; 0 for none. A drawing lands only where both allow
     * (Q36RGN clip, update).
     */
    uint32_t clip_region;
    uint32_t meta_region;
    /*
     * What clips the DC's visible region (gui_window_visible_region_flags):
     * GUI_VISIBLE_STYLES, its window's own styles, or GetDCEx's flags; and
     * whose visible region it is, 0 for its window's own (GetDCEx's
     * DCX_PARENTCLIP names the parent, Q36RGN dcex).
     */
    uint32_t visible_flags;
    uint32_t visible_hwnd;
    /* GetDCEx's DCX_LOCKWINDOWUPDATE: it draws whatever window is locked. */
    bool lock_proof;
    /* SetICMMode's, kept and read back: no colour is ever matched here. */
    uint32_t icm_mode;
    /* The DC's path, where it lies in physical memory; 0 for none (gui_path.h). */
    uint32_t path;
} GuiDc;

/* The memory the table grows by at a time, and the DCs there is room for in it. */
#define GUI_DC_PART_BYTES 0x4000U
#define GUI_DC_PART ((uint32_t) (GUI_DC_PART_BYTES / (sizeof(GuiDc) + sizeof(ObjectPoolSlot))))
#define GUI_DC_PARTS ((GUI_DC_MOST - GUI_DC_FIRST + GUI_DC_PART - 1U) / GUI_DC_PART)

/**
 * @brief Told of each DC state that goes: a DC freed, a level dropped, a state RestoreDC replaced
 */
typedef void (*GuiDcDropped)(void *context, const GuiDc *state);

/**
 * @brief Puts a window's DC where its window is now
 */
typedef void (*GuiDcPlace)(void *context, GuiDc *dc);

typedef struct GuiDcs
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_DC_FIRST];
    GuiDc storage[GUI_DC_FIRST];
    ObjectPoolPart parts[GUI_DC_PARTS];
    GuiDcDropped dropped;
    void *dropped_context;
    GuiDcPlace place;
    void *place_context;
} GuiDcs;

/**
 * @brief Empty the table, which holds GUI_DC_FIRST objects until it is told where memory is
 */
void gui_dcs_init(GuiDcs *dcs);

/**
 * @brief Where the table's memory past its first objects comes from
 */
void gui_dcs_grow_by(GuiDcs *dcs, object_pool_room_fn room, void *room_context);

/**
 * @brief A new DC for a window, with Windows 95's defaults
 *
 * Black text on white, drawn opaque (Q06METR), with the black pen, the
 * white brush and the position at the client's origin (Q14GDI).
 *
 * @return The DC, or NULL when there is no memory for one
 */
GuiDc *gui_dc_create(GuiDcs *dcs, uint32_t owner_pid, uint32_t hwnd, int32_t origin_x,
                     int32_t origin_y, RECT clip);

/**
 * @brief A new memory DC, drawing into the 1x1 default bitmap
 *
 * @return The DC, or NULL when there is no memory for one
 */
GuiDc *gui_dc_create_memory(GuiDcs *dcs, uint32_t owner_pid);

/**
 * @brief The DC an HDC names, or NULL
 *
 * A window's DC is first put where its window is now (gui_dcs_set_place),
 * which may have moved since the DC was made or last used.
 */
GuiDc *gui_dc_find(GuiDcs *dcs, uint32_t hdc);

/**
 * @brief Give a DC back; its HDC names nothing afterwards
 */
bool gui_dc_free(GuiDcs *dcs, uint32_t hdc);

/**
 * @brief Give back every DC a process holds
 */
uint32_t gui_dc_release_owner(GuiDcs *dcs, uint32_t owner_pid);

/**
 * @brief Whether any DC has @p object selected: pen, brush, font or bitmap
 */
bool gui_dc_selects(const GuiDcs *dcs, uint32_t object);

/**
 * @brief The DC that has @p bitmap selected, or NULL
 */
GuiDc *gui_dc_selecting_bitmap(GuiDcs *dcs, uint32_t bitmap);

/**
 * @brief How many DCs are held, with the states SaveDC keeps for them
 */
uint32_t gui_dc_live(const GuiDcs *dcs);

/**
 * @brief Who is told of the states that go (gui_dcs_init tells no one)
 */
void gui_dcs_set_dropped(GuiDcs *dcs, GuiDcDropped dropped, void *context);

/**
 * @brief Who puts a window's DC in its place each time it is looked up (gui_dcs_init: no one)
 */
void gui_dcs_set_place(GuiDcs *dcs, GuiDcPlace place, void *context);

/**
 * @brief SaveDC: keep the DC's state as its next level
 *
 * The level keeps the DC's clip region's name as it is; the window
 * system's region stays the DC's own and is not kept.
 *
 * @return The new level, counted from 1, or 0 when there is no memory for it
 */
uint32_t gui_dc_save(GuiDcs *dcs, GuiDc *dc);

/**
 * @brief The state a DC keeps at @p level, or NULL
 */
GuiDc *gui_dc_saved_state(GuiDcs *dcs, uint32_t hdc, uint32_t level);

/**
 * @brief RestoreDC: the DC as it was at a level, the levels from it up dropped
 *
 * What makes the DC this DC, its window, what it covers of it, origin, owner,
 * the window system's region and, but for a memory DC whose bitmap it
 * follows, its clip rectangle, is kept (Q36RGN savedc).
 *
 * @param level A level, or how many back when negative; 0 counts as -1
 *              (PROVISIONAL: Q36RGN zero, with one level held, can not tell
 *              it from the first level)
 * @return False for a level the DC does not hold
 */
bool gui_dc_restore(GuiDcs *dcs, GuiDc *dc, int32_t level);

/**
 * @brief A logical point's x in the DC's device coordinates
 */
int32_t gui_dc_device_x(const GuiDc *dc, int32_t x);

/**
 * @brief A logical point's y in the DC's device coordinates
 */
int32_t gui_dc_device_y(const GuiDc *dc, int32_t y);

/**
 * @brief Whether the DC's mapping does more to a point than move it
 */
bool gui_dc_scales(const GuiDc *dc);

/**
 * @brief How many of the DC's device units a logical width takes from a logical x on
 */
int32_t gui_dc_device_width(const GuiDc *dc, int32_t x, int32_t width);

/**
 * @brief How many of the DC's device units a logical height takes from a logical y on
 */
int32_t gui_dc_device_height(const GuiDc *dc, int32_t y, int32_t height);

/**
 * @brief A device point's x as a logical one
 */
int32_t gui_dc_logical_x(const GuiDc *dc, int32_t x);

/**
 * @brief A device point's y as a logical one
 */
int32_t gui_dc_logical_y(const GuiDc *dc, int32_t y);

/**
 * @brief A logical point's x on the surface the DC draws on
 */
int32_t gui_dc_screen_x(const GuiDc *dc, int32_t x);

/**
 * @brief A logical point's y on the surface the DC draws on
 */
int32_t gui_dc_screen_y(const GuiDc *dc, int32_t y);

/**
 * @brief A logical rectangle on the surface the DC draws on
 */
RECT gui_dc_screen_rect(const GuiDc *dc, RECT rect);

/**
 * @brief The pixels a logical rectangle covers on the surface the DC draws on
 *
 * gui_dc_screen_rect's with its sides in order, as a fill takes it on an axis
 * that runs the other way (Q119MDR fills and opaque).
 */
RECT gui_dc_screen_area(const GuiDc *dc, RECT rect);

/**
 * @brief A rectangle on the DC's surface as a logical one
 */
RECT gui_dc_logical_rect(const GuiDc *dc, RECT rect);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DC_H_ */
