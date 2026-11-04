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

#include "object_pool.h"
#include "surface.h"
#include "user32_abi.h"

/*
 * Device contexts: where a window's drawing lands and how it is clipped,
 * with the state GDI calls change. A DC belongs to the thread that got it,
 * and its handle is shaped like an HWND but starts at 0x400 and is tagged 1
 * (gui_window.h), so the two can never be taken for each other
 * (documents/02 §6.2, ADR-074).
 */
#define GUI_DC_CAPACITY 32U

#define GUI_OBJECT_DC 2U

/* SetBkMode's two modes; a paint DC starts OPAQUE (Q06METR). */
#define GUI_BK_TRANSPARENT 1U
#define GUI_BK_OPAQUE 2U

typedef struct GuiDc
{
    uint32_t hdc;
    uint32_t owner_pid;
    uint32_t owner_tid;
    uint32_t hwnd;
    /* The client's top left, in screen coordinates: where (0, 0) draws. */
    int32_t origin_x;
    int32_t origin_y;
    /* In screen coordinates. */
    RECT clip;
    GfxColor text_color;
    GfxColor background_color;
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
} GuiDc;

typedef struct GuiDcs
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_DC_CAPACITY];
    GuiDc storage[GUI_DC_CAPACITY];
} GuiDcs;

/**
 * @brief Empty the table
 */
void gui_dcs_init(GuiDcs *dcs);

/**
 * @brief A new DC for a window, with Windows 95's defaults
 *
 * Black text on white, drawn opaque (Q06METR), with the black pen, the
 * white brush and the position at the client's origin (Q14GDI).
 *
 * @return The DC, or NULL when the table is full
 */
GuiDc *gui_dc_create(GuiDcs *dcs, uint32_t owner_pid, uint32_t owner_tid, uint32_t hwnd,
                     int32_t origin_x, int32_t origin_y, RECT clip);

/**
 * @brief A new memory DC, drawing into the 1x1 default bitmap
 *
 * @return The DC, or NULL when the table is full
 */
GuiDc *gui_dc_create_memory(GuiDcs *dcs, uint32_t owner_pid, uint32_t owner_tid);

/**
 * @brief The DC an HDC names, or NULL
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
 * @brief How many DCs are held
 */
uint32_t gui_dc_live(const GuiDcs *dcs);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DC_H_ */
