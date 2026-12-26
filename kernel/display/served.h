/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SERVED_H_
#define _SERVED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "component.h"
#include "display_server.h"
#include "icon.h"
#include "phys.h"
#include "sha256.h"

/**
 * @brief Take a display server's offer (ADR-402): the desktop moves into its
 *        surface, and the kernel draws there and posts what it drew
 *
 * @return false when a display is served already
 */
bool display_served_offer(Component *server, ComponentRegion *control, ComponentRegion *surface,
                          uint32_t surface_at, uint32_t channel);

/**
 * @brief The server answered on its channel: post what was drawn meanwhile
 */
void display_served_notified(void);

/**
 * @brief The server ended: the desktop back in the kernel's own memory
 */
void display_served_server_ended(const Component *server);

/**
 * @brief What was drawn on the desktop, right and bottom exclusive
 *
 * Nothing while no server presents it: every pixel is where it is shown.
 */
void display_damage(int32_t left, int32_t top, int32_t right, int32_t bottom);

/**
 * @brief Post what was drawn, if the server answered the last post
 *
 * Where the kernel lock is given up (scheduler_serve_pending).
 */
void display_serve_pending(void);

/* The most pixels of a post counted as a small one: a caret and a few letters, not a window. */
#define DISPLAY_TRAFFIC_SMALL 4096U

/* What a display server was sent of the desktop, and how long its answers took. */
typedef struct
{
    uint32_t posts;
    uint32_t small_posts;
    uint64_t pixels;
    /* From the first drawing a post tells of to its answer, in the clock's counts. */
    uint64_t waited;
    uint64_t longest;
} DisplayTraffic;

/**
 * @brief Count the desktop's posts from now on, for a suite that measures them
 *
 * @param clock What the waits are read by; until one is given nothing is counted
 */
void display_traffic_watch(uint64_t (*clock)(void));

/**
 * @brief What was counted since display_traffic_watch
 */
DisplayTraffic display_traffic(void);

/**
 * @brief Wait until what was drawn is on the screen, as far as the server was told of it
 *
 * A thread sleeps a tick at a time; the controller runs the threads. At once
 * when no server presents the desktop.
 *
 * @return false when the server did not answer in time
 */
bool display_settle(void);

/**
 * @brief The same for the whole desktop, drawn or not: before a frame is captured
 */
bool display_flush(void);

/**
 * @brief Whether a display server presents the desktop
 */
bool display_is_served(void);

/* A size the server can show the desktop at (display_server.h's DisplayMode). */
typedef struct
{
    uint32_t width;
    uint32_t height;
} DisplaySize;

/**
 * @brief The sizes the desktop can be shown at, smallest first (ADR-404)
 *
 * The server's list, each size whole and sane, at most @p max; with no
 * server, the desktop's own size alone. Answers how many it wrote.
 */
uint32_t display_sizes(DisplaySize *out, uint32_t max);

typedef enum
{
    DisplayChangeDone,
    /* Not a size display_sizes lists, or one too large for any surface. */
    DisplayChangeNotListed,
    /* No memory for the new surface, or nowhere in the server's space for it. */
    DisplayChangeNoMemory,
    /* The server said no, or did not answer in time: the old size is kept. */
    DisplayChangeRefused,
} display_change_t;

/**
 * @brief Show the desktop at another size (ADR-404)
 *
 * The desktop is moved into a surface of the new size (what it showed kept
 * at its top left, the rest black) and the server asked to show it; on its
 * answer the old surface is given back. With no server, only the desktop's
 * own size is done. The caller repaints what the new desktop shows.
 */
display_change_t display_change(uint32_t width, uint32_t height);

/* An exclusive program's buffers (ADR-415), as display_buffers_take made them. */
typedef struct
{
    uint32_t count;
    uint32_t format;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    PhysRange frames[DISPLAY_SERVER_BUFFERS];
} DisplayBuffers;

/**
 * @brief Buffers for an exclusive program's screen, of 16-bit words or of bytes, shown to the
 * server
 *
 * Each is frames of the kernel's, zeroed, mapped read only in the server's
 * space; mapping them into the program is the caller's. Refused while a server
 * of version 3 is not there, while buffers exist, or with no memory.
 *
 * @param format DISPLAY_FORMAT_RGB565, DISPLAY_FORMAT_RGB555 or DISPLAY_FORMAT_INDEX8
 */
bool display_buffers_take(uint32_t count, uint32_t width, uint32_t height, uint32_t format,
                          DisplayBuffers *out);

/** @brief The buffers given back, the screen showing the desktop first. */
void display_buffers_give(void);

/**
 * @brief A buffer on the screen, or a rectangle of the one shown, waited for
 *
 * The rectangle is the whole buffer when @p whole; the call returns once the
 * server has presented it. False when it did not in time or has gone.
 */
bool display_buffer_show(uint32_t index, bool whole, int32_t left, int32_t top, int32_t right,
                         int32_t bottom);

/**
 * @brief Rows of the shown buffer written outside any present, presented at the next post
 *
 * Nothing when @p index is not the buffer shown: the scan-out of an exclusive
 * program's buffer (ADR-415).
 */
void display_buffer_rows(uint32_t index, uint32_t top, uint32_t bottom);

/**
 * @brief A rectangle of the desktop copied into the shown buffer, as GDI draws on the screen
 *
 * Each pixel becomes the byte whose colour is nearest, the lowest of several.
 * Nothing where the desktop is shown, or a buffer that is not
 * DISPLAY_FORMAT_INDEX8.
 */
void display_buffer_draw(const DisplayRect *rect);

/**
 * @brief The shown buffer's bytes under a window, kept in the top bytes of the pixels it keeps
 *
 * @p bits begins at @p kept's top left corner, its rows @p stride pixels apart;
 * the part @p part of it is kept. As display_buffer_draw(), nothing where no
 * DISPLAY_FORMAT_INDEX8 buffer is shown.
 */
void display_buffer_keep(const DisplayRect *kept, const DisplayRect *part, uint32_t *bits,
                         int32_t stride);

/** @brief What display_buffer_keep() kept, put back into the buffer that is shown now */
void display_buffer_put(const DisplayRect *kept, const DisplayRect *part, const uint32_t *bits,
                        int32_t stride);

/**
 * @brief The desktop's rectangles drawn over a shown buffer: the windows above
 *        an exclusive program's own (ADR-417)
 *
 * Posted when they differ from the last, or when @p drawn, a drawing on the
 * desktop, meets one of them; the areas they leave and take are presented
 * again. Kept while the desktop is shown, for the next buffer's post.
 *
 * @param rects the rectangles, at most DISPLAY_OVERLAY_MAX
 * @param count how many
 * @param drawn what a drawing just changed on the desktop, or NULL
 */
void display_overlay_set(const DisplayRect *rects, uint32_t count, const DisplayRect *drawn);

/**
 * @brief What the bytes of a DISPLAY_FORMAT_INDEX8 buffer show
 *
 * Seen at once where one is shown, though nothing was drawn, and not waited
 * for: several changes before the server's next answer are one.
 *
 * @param xrgb DISPLAY_BUFFER_COLOURS colours, 0x00RRGGBB
 */
void display_colours_set(const uint32_t *xrgb);

/** @brief How many of the desktop's rectangles are drawn over a shown buffer now (ADR-417) */
uint32_t display_overlay_count(void);

/** @brief The depth programs are told the screen has: 8 or 16 while an exclusive program's mode is.
 */
uint32_t display_reported_bits(void);

/** @brief The shown buffer as the screen shows it, hashed as RGB24 rows; false with none shown */
bool display_shown_hash(uint8_t digest[SHA256_DIGEST_SIZE], uint32_t *width, uint32_t *height);
void display_report_bits(uint32_t bits);

/** @brief The desktop on the screen again, whole, waited for. */
void display_desktop_show(void);

/** @brief Whether the screen shows a buffer: 0 the desktop, else the buffer's number from 1. */
uint32_t display_shown(void);

/** @brief The card's memory in bytes as its BIOS says; 0 when no display server knows it. */
uint32_t display_card_memory(void);

/**
 * @brief The pointer as the screen's cursor shows it, for a buffer's screen
 *
 * Called wherever the cursor is drawn or taken off; never waits. While a
 * buffer is shown, the boxes it leaves and takes are posted with the buffer.
 */
void display_pointer(bool shown, int32_t x, int32_t y, const GfxIconImage *image);

#ifdef __cplusplus
}
#endif

#endif /* _SERVED_H_ */
