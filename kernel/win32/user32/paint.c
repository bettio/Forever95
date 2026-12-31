/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "display.h"
#include "gui_frame.h"
#include "gui_paint.h"
#include "gui_queue.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/* What WM_GETTEXT is sent with when the frame needs the title. */
#define CAPTION_TEXT_SIZE 256U

GfxSurface *user32_surface(void)
{
    return display_desktop();
}

static RECT screen_rect(const GfxSurface *surface)
{
    RECT screen = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    return screen;
}

void user32_visible(const GuiWindow *window, RECT limit, GuiRegion *region_out)
{
    GfxSurface *surface = user32_surface();

    if (surface == NULL) {
        gui_region_init(region_out, limit);
        return;
    }

    gui_window_visible_region(&user32_desktop()->windows, window,
                              gui_rect_intersect(screen_rect(surface), limit), region_out);
}

void user32_visible_whole(const GuiWindow *window, RECT limit, GuiRegion *region_out)
{
    GfxSurface *surface = user32_surface();
    uint32_t flags =
        GUI_VISIBLE_EXPLICIT | ((window->style & WS_CLIPSIBLINGS) != 0 ? GUI_VISIBLE_SIBLINGS : 0U);

    if (surface == NULL) {
        gui_region_init(region_out, limit);
        return;
    }

    gui_window_visible_region_flags(&user32_desktop()->windows, window,
                                    gui_rect_intersect(screen_rect(surface), limit), flags,
                                    region_out);
}

/*
 * LockWindowUpdate (Q98REG lk, dc, up, pt, px): one window of the desktop,
 * or the desktop itself, locked by one thread. While it is, a DC of it or of
 * a window on it draws nothing unless GetDCEx gave it DCX_LOCKWINDOWUPDATE.
 * What such a DC would have drawn, what other DCs drew over the locked
 * window, and what its paints were owed are kept, and owed again, erased,
 * at the unlock; what lock-proof DCs drew is left as it is.
 */

static RECT to_screen(const GuiWindow *window, RECT rect);

/* Whether @p hwnd is the locked window or sits on it; the desktop's lock holds every window. */
static bool lock_holds(uint32_t hwnd)
{
    const User32Desktop *desktop = user32_desktop();

    if (desktop->lock_hwnd == 0 || hwnd == 0) {
        return false;
    }
    if (desktop->lock_hwnd == USER32_DESKTOP_WINDOW) {
        return true;
    }
    for (const GuiWindow *window = user32_window(hwnd); window != NULL;
         window = user32_window(window->parent)) {
        if (window->hwnd == desktop->lock_hwnd) {
            return true;
        }
    }

    return false;
}

static bool lock_refuses(const GuiDc *dc)
{
    return !dc->lock_proof && !dc->memory && lock_holds(dc->hwnd);
}

/* @p area, in screen coordinates, owed again at the unlock. */
static void lock_keep(RECT area)
{
    const User32Desktop *desktop = user32_desktop();

    if (desktop->lock_spots != 0 && !gui_rect_is_empty(area)) {
        (void) user32_region_combine_rect(desktop->lock_spots, area, GUI_RGN_OR);
    }
}

/* What the locked window covers of the screen; all of it for the desktop's lock. */
static RECT lock_area(void)
{
    const User32Desktop *desktop = user32_desktop();
    const GuiWindow *window = user32_window(desktop->lock_hwnd);
    GfxSurface *surface = user32_surface();

    if (desktop->lock_hwnd == USER32_DESKTOP_WINDOW && surface != NULL) {
        return screen_rect(surface);
    }

    return window != NULL ? window->window : (RECT) {0, 0, 0, 0};
}

void user32_dc_drawing(const GuiDc *dc, RECT bounds)
{
    const User32Desktop *desktop = user32_desktop();

    if (dc->memory || dc->information) {
        return;
    }

    RECT touched = gui_rect_intersect(bounds, dc->clip);
    const GuiWindow *window = dc->hwnd != 0 ? user32_window(dc->hwnd) : NULL;

    /*
     * A window under a pop-up keeping bits that draws, inside a paint or
     * outside one, leaves what lies under the pop-up other than what it kept,
     * though the pop-up clipped the drawing there (ADR-107).
     */
    if (window != NULL) {
        user32_saved_bits_touched(window, touched);
    }
    if (desktop->lock_hwnd == 0 || dc->lock_proof) {
        return;
    }

    lock_keep(lock_refuses(dc) ? touched : gui_rect_intersect(touched, lock_area()));
}

/* What a locked window was owed, kept for the unlock; it is owed nothing now, nor an erase. */
static void lock_keep_owed(GuiWindow *window)
{
    uint32_t owed = user32_update_take(window);
    const GuiRgn *rects = owed != 0 ? user32_region(owed) : NULL;

    if (rects != NULL) {
        for (uint32_t index = 0; index < rects->count; index++) {
            lock_keep(to_screen(window, rects->rects[index]));
        }
    } else {
        lock_keep(to_screen(window, window->update));
    }
    user32_region_free(owed);
    window->update_erase = false;
    user32_update_clear(window);
}

static void lock_clear(void)
{
    User32Desktop *desktop = user32_desktop();

    desktop->lock_hwnd = 0;
    desktop->lock_tid = 0;
    desktop->lock_pid = 0;
    user32_region_free(desktop->lock_spots);
    desktop->lock_spots = 0;
}

/* @p area owed again, erased, to @p window and those on it, its thread told to look. */
static void owe_again(GuiWindow *window, RECT area)
{
    user32_invalidate(window, area, true, true);
    user32_queue_changed(window->owner_tid);
}

/* The unlock: every spot kept is owed again (Q98REG up, unlocked). */
static void lock_release(void)
{
    User32Desktop *desktop = user32_desktop();
    const GuiRgn *spots = desktop->lock_spots != 0 ? user32_region(desktop->lock_spots) : NULL;
    uint32_t locked = desktop->lock_hwnd;

    for (uint32_t index = 0; spots != NULL && index < spots->count; index++) {
        RECT spot = spots->rects[index];

        if (locked != USER32_DESKTOP_WINDOW) {
            GuiWindow *window = user32_window(locked);

            if (window != NULL) {
                owe_again(window, spot);
            }
            continue;
        }

        /* The desktop's lock: every top-level window under the spot (PROVISIONAL). */
        uint32_t cursor = 0;

        for (GuiWindow *window = gui_window_next(&desktop->windows, &cursor); window != NULL;
             window = gui_window_next(&desktop->windows, &cursor)) {
            if (window->parent == 0 && window->visible &&
                !gui_rect_is_empty(gui_rect_intersect(spot, window->window))) {
                owe_again(window, spot);
            }
        }
    }
    lock_clear();
}

void user32_lock_forget(uint32_t hwnd)
{
    if (hwnd != 0 && user32_desktop()->lock_hwnd == hwnd) {
        lock_clear();
    }
}

void user32_lock_release(uint32_t pid, uint32_t tid)
{
    const User32Desktop *desktop = user32_desktop();
    const GuiWindow *window = user32_window(desktop->lock_hwnd);

    if (desktop->lock_hwnd != 0 && ((tid != 0 && desktop->lock_tid == tid) ||
                                    (pid != 0 && (desktop->lock_pid == pid ||
                                                  (window != NULL && window->owner_pid == pid))))) {
        lock_clear();
    }
}

/*
 * A DC's visible region is its window's, or with DCX_PARENTCLIP its
 * parent's, clipped by the window's styles or by the flags GetDCEx was given;
 * nothing for a DC LockWindowUpdate refuses.
 */
bool user32_dc_visible(const GuiDc *dc, RECT limit, GuiRegion *region_out)
{
    if (dc->hwnd == 0) {
        gui_region_init(region_out, gui_rect_intersect(dc->clip, limit));
        return true;
    }
    if (lock_refuses(dc)) {
        gui_region_init(region_out, (RECT) {0, 0, 0, 0});
        return true;
    }

    const GuiWindow *window = user32_window(dc->visible_hwnd != 0 ? dc->visible_hwnd : dc->hwnd);
    GfxSurface *surface = user32_surface();
    RECT within = gui_rect_intersect(dc->clip, limit);

    if (window == NULL) {
        return false;
    }
    if (surface == NULL) {
        gui_region_init(region_out, within);
        return true;
    }

    gui_window_visible_region_flags(&user32_desktop()->windows, window,
                                    gui_rect_intersect(screen_rect(surface), within),
                                    dc->visible_flags, region_out);

    return true;
}

/* The frame's region, @p exact in it when that is all that made the frame owed. */
static uint32_t frame_region(GuiWindow *window, uint32_t exact)
{
    RECT area = gui_rect_is_empty(window->frame_area) ? window->window : window->frame_area;
    const GuiRgn *made_owed = user32_region(exact);
    uint32_t region = user32_region_new();
    uint32_t handle = 0;

    if (region != 0 && (made_owed != NULL && gui_rect_equal(made_owed->box, area)
                            ? user32_region_copy_rgn(region, made_owed)
                            : user32_region_set_rect(region, area))) {
        handle = gui_gdi_create_region(&user32_desktop()->gdi, window->owner_pid, region);
    }
    if (handle == 0) {
        user32_region_free(region);
        handle = USER32_NCPAINT_PART_REGION;
    }
    window->frame_area = (RECT) {0, 0, 0, 0};

    return handle;
}

uint32_t user32_frame_region(GuiWindow *window)
{
    return frame_region(window, 0);
}

void user32_frame_region_done(uint32_t region)
{
    if (region != 1 && region != USER32_NCPAINT_PART_REGION) {
        gui_gdi_delete(&user32_desktop()->gdi, region, false, user32_gdi_freed, NULL);
    }
}

/*
 * The clip a DC draws through, in device coordinates: the program's, the
 * window system's, or both together; NULL for a DC with neither. Both
 * together are a region made for the caller, named by @p owned_out for it
 * to free; when that cannot be had, nothing is drawn.
 */
static const GuiRgn *dc_clip(const GuiDc *dc, uint32_t *owned_out)
{
    static GuiRgn nothing;
    const GuiRgn *clip = user32_region(dc->clip_region);
    const GuiRgn *meta = user32_region(dc->meta_region);

    *owned_out = 0;
    if (clip != NULL && meta != NULL) {
        *owned_out = user32_region_and(clip, meta);

        const GuiRgn *both = user32_region(*owned_out);

        return both != NULL ? both : &nothing;
    }

    return clip != NULL ? clip : meta;
}

void user32_parts_begin(User32Parts *parts, const GuiDc *dc, const GuiRegion *visible)
{
    parts->dc = dc;
    parts->visible = visible;
    parts->clip = dc_clip(dc, &parts->owned);
    parts->round = 0;
    parts->from = 0;
}

/*
 * A visible region cut by one rectangle of the clip at a time, and no more
 * of its pieces than fit in place, so that a clip and a region of any size
 * are drawn through whole and a part needs no room of its own.
 */
const GuiRegion *user32_parts_next(User32Parts *parts)
{
    static GuiRegion part;

    if (parts->clip == NULL) {
        return parts->round++ == 0 ? parts->visible : NULL;
    }
    if (parts->round >= parts->clip->count) {
        user32_region_free(parts->owned);
        parts->owned = 0;
        return NULL;
    }

    RECT rect =
        gui_rect_offset(parts->clip->rects[parts->round], parts->dc->origin_x, parts->dc->origin_y);

    parts->from = gui_region_cut(&part, parts->visible, parts->from, rect);
    if (parts->from == parts->visible->count) {
        parts->from = 0;
        parts->round++;
    }

    return &part;
}

void user32_fill_through(GfxSurface *surface, const GuiDc *dc, const GuiRegion *visible, RECT rect,
                         GfxColor color)
{
    User32Parts parts;
    const GuiRegion *part;

    user32_parts_begin(&parts, dc, visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        gui_paint_fill(surface, part, rect, color);
    }
}

uint32_t user32_dc_clip_count(const GuiDc *dc)
{
    uint32_t owned;
    const GuiRgn *clip = dc_clip(dc, &owned);
    uint32_t count = clip != NULL ? clip->count : 0U;

    user32_region_free(owned);

    return count;
}

bool user32_dc_clip_holds(const GuiDc *dc, int32_t x, int32_t y)
{
    uint32_t owned;
    const GuiRgn *clip = dc_clip(dc, &owned);
    bool holds = clip == NULL || gui_rgn_contains(clip, x - dc->origin_x, y - dc->origin_y);

    user32_region_free(owned);

    return holds;
}

uint32_t user32_dc_drawable(const GuiDc *dc)
{
    GuiRegion visible;
    uint32_t region = user32_region_new();

    if (region == 0) {
        return 0;
    }
    if (!user32_dc_visible(dc, dc->clip, &visible)) {
        visible.count = 0;
    }
    if (!user32_region_from_pieces(region, visible.rects, visible.count)) {
        user32_region_free(region);
        return 0;
    }
    user32_region_offset(region, -dc->origin_x, -dc->origin_y);
    if ((dc->clip_region != 0 &&
         !user32_region_combine(region, region, dc->clip_region, GUI_RGN_AND)) ||
        (dc->meta_region != 0 &&
         !user32_region_combine(region, region, dc->meta_region, GUI_RGN_AND))) {
        user32_region_free(region);
        return 0;
    }

    return region;
}

void user32_paint_desktop(RECT area)
{
    GfxSurface *surface = user32_surface();
    GuiRegion shown;

    if (surface == NULL) {
        return;
    }

    user32_saved_bits_touched(NULL, area);
    gui_window_desktop_region(&user32_desktop()->windows, area, screen_rect(surface), &shown);
    user32_draw_begin(&shown);
    gui_paint_desktop(surface, &shown, user32_wallpaper(), screen_rect(surface));
    user32_draw_end();
}

static RECT client_size(const GuiWindow *window)
{
    RECT client = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};

    return client;
}

/*
 * What of an area a window's parents let it show: each parent's client
 * clips its children, so a child wholly outside its parent's has nothing to
 * paint (Q43USER, setparent and setparentt: no WM_PAINT for a window placed
 * past its new parent's edge).
 */
static RECT within_parents(GuiWindows *windows, const GuiWindow *window, RECT area)
{
    for (const GuiWindow *parent = gui_window_parent(windows, window); parent != NULL;
         parent = gui_window_parent(windows, parent)) {
        area = gui_rect_intersect(area, parent->client);
    }

    return area;
}

void user32_invalidate(GuiWindow *window, RECT area, bool erase, bool children)
{
    GuiWindows *windows = &user32_desktop()->windows;
    RECT part = gui_rect_intersect(within_parents(windows, window, area), window->client);

    /*
     * A window with no frame whose whole client is invalidated has the whole
     * of itself invalidated, and is told so (Q30DRAW, setredraw_on).
     */
    if (gui_rect_equal(window->window, window->client) && gui_rect_equal(part, window->window) &&
        !gui_rect_is_empty(part)) {
        window->frame_whole = true;
    }

    if (gui_rect_is_empty(window->client) &&
        !gui_rect_is_empty(gui_rect_intersect(area, window->window))) {
        window->paint_owed = true;
    }
    if (!gui_rect_is_empty(part)) {
        user32_update_add(window, gui_rect_offset(part, -window->client.left, -window->client.top));
        /* A part its shape has nothing of owes nothing, an erase neither. */
        window->update_erase =
            window->update_erase || (erase && !gui_rect_is_empty(window->update));
    }

    if (!children) {
        return;
    }

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        /*
         * A child is told of its frame from its BeginPaint: wholly when all of
         * it was touched, by part otherwise (Q19DRAW, swp_top_noact).
         */
        RECT touched = gui_rect_intersect(area, child->window);
        bool outside = gui_rect_is_empty(within_parents(windows, child, child->window));

        if (child->visible && !outside && !gui_rect_is_empty(touched)) {
            if (gui_rect_equal(touched, child->window)) {
                child->frame_whole = true;
            } else {
                child->frame_dirty = true;
                child->frame_area = gui_rect_union(child->frame_area, area);
            }
            /*
             * A child is erased whatever was asked when its parent does not
             * clip it, as the parent's own erase draws over it (Q30DRAW,
             * rdw_inv).
             */
            user32_invalidate(child, area, erase || (window->style & WS_CLIPCHILDREN) == 0, true);
        }
    }
}

void user32_invalidate_client(GuiWindow *window, RECT area, bool erase, bool children)
{
    bool frame_whole = window->frame_whole;

    user32_invalidate(window, area, erase, children);
    window->frame_whole = frame_whole;
}

/*
 * Validation takes the area out of the update; what the frame owed is then
 * no longer the whole window, and is told by region, unless nothing at all
 * is left of a window with no frame (Q30DRAW, validate and rdw_frame_val).
 */
void user32_validate(GuiWindow *window, RECT area, bool children)
{
    GuiWindows *windows = &user32_desktop()->windows;
    RECT part = gui_rect_intersect(area, window->client);

    if (!gui_rect_is_empty(part)) {
        user32_update_subtract(window,
                               gui_rect_offset(part, -window->client.left, -window->client.top));
    }
    if (window->frame_whole && !gui_rect_is_empty(gui_rect_intersect(area, window->window)) &&
        (!gui_rect_is_empty(window->update) || !gui_rect_equal(window->window, window->client))) {
        window->frame_whole = false;
        window->frame_dirty = true;
        window->frame_area = gui_rect_union(window->frame_area, window->window);
    }
    if (gui_rect_is_empty(window->update)) {
        user32_update_clear(window);
        window->update_erase = false;
        window->paint_owed = false;
    }

    for (uint32_t depth = 0; children; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        if (child->visible && !gui_rect_is_empty(gui_rect_intersect(area, child->window))) {
            user32_validate(child, area, true);
        }
    }
}

/* A rectangle in the client's coordinates, moved to the screen's. */
static RECT to_screen(const GuiWindow *window, RECT rect)
{
    RECT moved = {rect.left + window->client.left, rect.top + window->client.top,
                  rect.right + window->client.left, rect.bottom + window->client.top};

    return moved;
}

void user32_ask_title(const GuiCall *call, uint32_t hwnd, uint32_t count, char *title,
                      uint32_t size)
{
    static const uint8_t buffer[CAPTION_TEXT_SIZE];
    uint32_t address = 0;

    title[0] = '\0';

    if (user32_send_with(call, hwnd, WM_GETTEXT, count, buffer, sizeof(buffer), &address, NULL) &&
        process_user_string(title, size, (const char *) (uintptr_t) address) != UserAccessOk) {
        title[0] = '\0';
    }
}

static bool byte_aligned(const GuiWindow *window)
{
    return (window->class_style & CS_BYTEALIGNCLIENT) != 0;
}

static uint32_t bar_highlight(const GuiWindow *window)
{
    return window->menu_highlight != 0 ? window->menu_highlight - 1 : GUI_MENU_NO_POSITION;
}

/*
 * A bar item drawn by its window, if it is owner-drawn, in a DC whose
 * (0, 0) is the window's top left (Q39ODRAW menu_bar: rc=39,23,131,41).
 */
static void draw_bar_item(const GuiCall *call, uint32_t hwnd, uint32_t position, uint32_t action)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiMenu *menu =
        window != NULL ? gui_menu_find(&user32_desktop()->menus, window->menu) : NULL;

    if (menu == NULL || position >= menu->count) {
        return;
    }

    GfxFace face = gui_font_interface_face(GuiFontMenu);
    RECT bar = user32_menu_bar_rect(window);
    User32MenuDraw draw = {
        .owner = hwnd,
        .menu = window->menu,
        .position = position,
        .hwnd = hwnd,
        .origin = {window->window.left, window->window.top},
        .clip = bar,
        .rect = gui_menu_bar_item(menu, bar, position, &face, byte_aligned(window)),
        .action = action,
        .selected = position == bar_highlight(window),
    };

    user32_draw_menu_item(call, &draw);
}

/* The small icon a frame's menu bar shows for its maximized MDI child, or NULL. */
static const GfxIconImage *bar_icon(const GuiMenu *menu)
{
    if (menu == NULL || menu->count == 0 || !gui_menu_picture(&menu->items[0])) {
        return NULL;
    }

    const GuiWindow *child = user32_window(menu->items[0].data);

    return child != NULL ? user32_caption_icon(child) : NULL;
}

/*
 * Where a window's frame is drawn: what shows of it in @p area, but for what
 * its client covers of it, which the window paints (Q100NCP cs2).
 */
static void visible_frame(const GuiWindow *window, RECT area, GuiRegion *visible)
{
    const RECT *own = user32_own_frame(window);

    user32_visible(window, area, visible);
    if (own->left < 0 || own->top < 0 || own->right < 0 || own->bottom < 0) {
        gui_region_subtract(visible, window->client);
    }
}

/* The menu bar, or the part of it @p area covers, drawn as it is. */
static void paint_bar_area(const GuiWindow *window, RECT area)
{
    GfxSurface *surface = user32_surface();
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, window->menu);
    GuiRegion visible;

    if (surface == NULL) {
        return;
    }

    visible_frame(window, area, &visible);
    user32_draw_begin(&visible);
    gui_paint_menu_bar(surface, &visible, user32_menu_bar_rect(window), menu, bar_highlight(window),
                       byte_aligned(window), bar_icon(menu));
    user32_draw_end();
}

/* The whole bar, then each of its owner-drawn items by the window. */
static void paint_bar(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    paint_bar_area(window, user32_menu_bar_rect(window));
    for (uint32_t position = 0;; position++) {
        window = user32_window(hwnd);

        const GuiMenu *menu =
            window != NULL ? gui_menu_find(&user32_desktop()->menus, window->menu) : NULL;

        if (menu == NULL || position >= menu->count) {
            return;
        }
        draw_bar_item(call, hwnd, position, ODA_DRAWENTIRE);
    }
}

/*
 * The menu bar is drawn before the caption asks for the title, its
 * owner-drawn items by the window (Q39ODRAW menu_bar: WM_DRAWITEM inside
 * WM_NCPAINT, before WM_GETTEXT); the frame round it does not touch it.
 */
void user32_paint_nonclient(const GuiCall *call, uint32_t hwnd, bool caption_only)
{
    char title[CAPTION_TEXT_SIZE];
    const GuiWindow *window = user32_window(hwnd);

    /*
     * Under a hidden parent, or in a minimized one, nothing is drawn, nor its
     * title asked for (Q41MDIB, max_next and mintop).
     */
    if (window == NULL || !gui_window_drawn(&user32_desktop()->windows, window)) {
        return;
    }
    /*
     * Nor of a window that is all client, when its frame is asked for (Q100NCP
     * cs0). A caption alone, for a new title or an activation, is drawn
     * whatever the client covers (PROVISIONAL): a program with a caption of
     * its own takes WS_CAPTION away while it sets its title.
     */
    if (!caption_only && gui_rect_equal(window->window, window->client)) {
        return;
    }
    /* A window with no caption has none to draw, nor is any of it touched (gui.exclusive_own). */
    if (caption_only && (window->style & (WS_CAPTION | WS_MINIMIZE)) == 0) {
        return;
    }
    if (!caption_only && window->menu != 0 && (window->style & WS_MINIMIZE) == 0) {
        paint_bar(call, hwnd);
        window = user32_window(hwnd);
        if (window == NULL || !window->visible) {
            return;
        }
    }

    /* Only a caption shows the title, so only a window with one is asked for it (Q11CLICK). */
    title[0] = '\0';
    if ((window->style & WS_CAPTION) == WS_CAPTION) {
        /*
         * As Windows 95's does when it draws the caption, with what the window
         * answers in it (Q01CREAT).
         */
        user32_ask_title(call, hwnd, CAPTION_TEXT_SIZE - 1, title, sizeof(title));
    }

    window = user32_window(hwnd);
    GfxSurface *surface = user32_surface();

    if (window == NULL || !window->visible || surface == NULL) {
        return;
    }

    bool active = window->active;
    GuiRegion visible;
    /* The frame's bands round the client, so that a client nothing painted is not marked. */
    RECT bands[4] = {
        {window->window.left, window->window.top, window->window.right, window->client.top},
        {window->window.left, window->client.bottom, window->window.right, window->window.bottom},
        {window->window.left, window->client.top, window->client.left, window->client.bottom},
        {window->client.right, window->client.top, window->window.right, window->client.bottom},
    };

    for (uint32_t band = 0; band < (caption_only ? 1U : 4U); band++) {
        user32_saved_bits_touched(window, bands[band]);
    }
    if (caption_only) {
        user32_visible(window, window->window, &visible);
    } else {
        visible_frame(window, window->window, &visible);
    }

    const GfxIconImage *icon =
        user32_caption_shows_icon(window) ? user32_caption_icon(window) : NULL;

    user32_draw_begin(&visible);
    if (caption_only) {
        gui_paint_caption(surface, window, title, active, icon, &visible);
    } else {
        RECT bar = user32_menu_bar_rect(window);

        gui_paint_frame(surface, window, title, active, icon,
                        gui_window_box_sizes(&user32_desktop()->windows, window) != NULL,
                        bar.bottom - bar.top, &visible);
    }
    user32_draw_end();
}

/*
 * CS_SAVEBITS: one window at a time keeps the pixels under it from when it
 * is shown, and puts them back when it is hidden or goes, so the windows it
 * covered are not asked to paint (Q21MBOX: a message box's owner is not).
 * What a window under it paints meanwhile, its frame, its background or its
 * client, or the desktop there, makes that part stale: it is not put back
 * but painted again, as the windows it shows ask (hand.shell: the group
 * window the shell made under WinRAR's installer's last box). Drawing outside
 * a paint is not followed, nor what lies under a dropped list (PROVISIONAL).
 * A combo box's dropped list has a second slot of its own, its size taken
 * from physical memory when it drops and given back when it goes up
 * (ADR-137), so that a dialog holding the first does not leave its list
 * without one. Either slot goes with the process whose window holds it. The
 * first slot's pixels are taken from physical memory once, at boot, rather
 * than kept in the kernel's image, which has to end below 4 MiB; without them
 * no window keeps bits.
 */
#define CS_SAVEBITS 0x0800U
#define SAVED_BITS_WIDTH 400
#define SAVED_BITS_HEIGHT 300

static uint32_t *saved_bits;
static uint32_t saved_bits_owner;
/* The 256-colour picture whose bytes are kept with them (user32_picture_keep), or 0. */
static uint32_t saved_bits_picture;
static RECT saved_bits_rect;
/* The box of what windows under the keeper painted since it kept its bits. */
static RECT saved_bits_stale;

static struct
{
    uint32_t owner;
    RECT rect;
    uint32_t picture;
    PhysAllocator *allocator;
    PhysRange range;
} dropped_bits;

/* The pixels of @p part, inside @p rect, which the bits hold row by row. */
static void copy_bits_with(RECT rect, RECT part, uint32_t *bits, int32_t stride, bool restore)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;

    if (surface == NULL) {
        return;
    }

    RECT kept = gui_rect_intersect(gui_rect_intersect(part, rect), screen_rect(surface));

    gui_region_init(&area, kept);
    user32_draw_begin(&area);
    for (int32_t y = kept.top; y < kept.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);
        uint32_t *copy = &bits[(y - rect.top) * stride];

        for (int32_t x = kept.left; x < kept.right; x++) {
            if (restore) {
                row[x] = copy[x - rect.left];
            } else {
                copy[x - rect.left] = row[x];
            }
        }
    }
    user32_draw_end();
}

static void copy_bits(RECT rect, bool restore)
{
    copy_bits_with(rect, rect, saved_bits, SAVED_BITS_WIDTH, restore);
}

bool user32_lies_under(const GuiWindow *window, const GuiWindow *keeper)
{
    GuiWindows *windows = &user32_desktop()->windows;

    if (window == NULL) {
        return true;
    }
    for (const GuiWindow *up = window; up != NULL; up = gui_window_parent(windows, up)) {
        if (up == keeper) {
            return false;
        }
    }

    return gui_window_depth(windows, gui_window_root(windows, window)) >=
           gui_window_depth(windows, keeper);
}

/*
 * A window under the one keeping bits painted @p area of the screen, or the
 * desktop did (@p window NULL): the keeper, its own windows and those above
 * it cover nothing it keeps. An open menu's levels keep theirs apart.
 */
void user32_saved_bits_touched(const GuiWindow *window, RECT area)
{
    const GuiWindow *keeper = user32_window(saved_bits_owner);

    user32_menu_bits_touched(window, area);
    if (keeper == NULL || !user32_lies_under(window, keeper)) {
        return;
    }

    saved_bits_stale = gui_rect_union(saved_bits_stale, gui_rect_intersect(area, saved_bits_rect));
}

static void release_dropped(void)
{
    if (dropped_bits.owner != 0) {
        phys_release_range(dropped_bits.allocator, dropped_bits.range);
    }
    memset(&dropped_bits, 0, sizeof(dropped_bits));
}

static void save_dropped(GuiWindow *window)
{
    RECT rect = window->window;
    int32_t width = rect.right - rect.left;
    int32_t height = rect.bottom - rect.top;
    VmSpace *space = process_space();

    release_dropped();
    if (space == NULL || width <= 0 || height <= 0 ||
        phys_allocate_aligned_range(space->allocator, (uint32_t) (width * height) * 4U,
                                    PHYS_FRAME_SIZE, &dropped_bits.range) != PhysOk) {
        return;
    }
    dropped_bits.allocator = space->allocator;
    dropped_bits.owner = window->hwnd;
    dropped_bits.rect = rect;
    copy_bits_with(rect, rect, phys_to_virt(dropped_bits.range.base), width, false);
    dropped_bits.picture =
        user32_picture_keep(window->hwnd, rect, phys_to_virt(dropped_bits.range.base), width);
    window->bits_saved = true;
}

static bool restore_dropped(const GuiWindow *window)
{
    RECT rect = dropped_bits.rect;
    bool same = gui_rect_equal(rect, window->window);

    if (same) {
        copy_bits_with(rect, rect, phys_to_virt(dropped_bits.range.base), rect.right - rect.left,
                       true);
        user32_picture_put(dropped_bits.picture, rect, rect, phys_to_virt(dropped_bits.range.base),
                           rect.right - rect.left);
    }
    release_dropped();

    return same;
}

bool user32_saved_bits_init(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, SAVED_BITS_WIDTH * SAVED_BITS_HEIGHT * 4U,
                                    PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    saved_bits = phys_to_virt(range.base);

    return true;
}

void user32_save_bits(GuiWindow *window)
{
    RECT rect = window->window;

    window->bits_saved = false;
    if (window->class_atom == USER32_COMBOLBOX_ATOM && window->parent == 0) {
        save_dropped(window);
        return;
    }
    if ((window->class_style & CS_SAVEBITS) == 0 || window->parent != 0 || saved_bits_owner != 0 ||
        saved_bits == NULL || rect.right - rect.left > SAVED_BITS_WIDTH ||
        rect.bottom - rect.top > SAVED_BITS_HEIGHT) {
        return;
    }

    copy_bits(rect, false);
    saved_bits_picture = user32_picture_keep(window->hwnd, rect, saved_bits, SAVED_BITS_WIDTH);
    saved_bits_owner = window->hwnd;
    saved_bits_rect = rect;
    saved_bits_stale = (RECT) {0, 0, 0, 0};
    window->bits_saved = true;
}

bool user32_restore_bits(const GuiWindow *window, const GuiRegion *seen, RECT *owed)
{
    *owed = window->window;
    if (dropped_bits.owner != 0 && dropped_bits.owner == window->hwnd) {
        if (!restore_dropped(window)) {
            return false;
        }
        *owed = (RECT) {0, 0, 0, 0};
        return true;
    }
    if (saved_bits_owner == 0 || saved_bits_owner != window->hwnd) {
        return false;
    }

    saved_bits_owner = 0;
    if (!gui_rect_equal(saved_bits_rect, window->window) || seen->dropped != 0) {
        return false;
    }

    /*
     * All but the stale part, in the bands above, below and beside it, and
     * only where the window was seen: a window above it keeps its own pixels.
     */
    RECT kept = saved_bits_rect;
    RECT stale = gui_rect_intersect(saved_bits_stale, kept);
    RECT bands[4] = {
        {kept.left, kept.top, kept.right, stale.top},
        {kept.left, stale.bottom, kept.right, kept.bottom},
        {kept.left, stale.top, stale.left, stale.bottom},
        {stale.right, stale.top, kept.right, stale.bottom},
    };

    if (gui_rect_is_empty(stale)) {
        bands[0] = kept;
        bands[1] = bands[2] = bands[3] = (RECT) {0, 0, 0, 0};
    }
    for (uint32_t piece = 0; piece < seen->count; piece++) {
        for (uint32_t band = 0; band < 4U; band++) {
            RECT part = gui_rect_intersect(bands[band], seen->rects[piece]);

            if (!gui_rect_is_empty(part)) {
                copy_bits_with(kept, part, saved_bits, SAVED_BITS_WIDTH, true);
            }
        }
        /* The stale part too: what the exclusive window paints is not in its picture. */
        user32_picture_put(saved_bits_picture, kept, gui_rect_intersect(kept, seen->rects[piece]),
                           saved_bits, SAVED_BITS_WIDTH);
    }
    *owed = stale;

    return true;
}

/*
 * A window placed anew: a pop-up keeping bits keeps nothing that lies under
 * it now, and gives its slot back; any other window under one changes what
 * lies under it where it was and where it is (ADR-107).
 */
void user32_saved_bits_placed(GuiWindow *window, RECT old)
{
    if (saved_bits_owner != 0 && window->hwnd == saved_bits_owner) {
        saved_bits_owner = 0;
        window->bits_saved = false;
        return;
    }
    user32_saved_bits_touched(window, old);
    user32_saved_bits_touched(window, window->window);
}

/*
 * A process that ends with a window keeping bits gives its slot back: its
 * windows go without being hidden, and the slot would otherwise stay held
 * for the rest of the boot.
 */
void user32_saved_bits_release(uint32_t pid)
{
    const GuiWindow *owner = user32_window(saved_bits_owner);

    if (saved_bits_owner != 0 && (owner == NULL || owner->owner_pid == pid)) {
        saved_bits_owner = 0;
    }
    owner = user32_window(dropped_bits.owner);
    if (dropped_bits.owner != 0 && (owner == NULL || owner->owner_pid == pid)) {
        release_dropped();
    }
}

uint32_t user32_saved_bits_live(void)
{
    return dropped_bits.owner != 0 ? 1U : 0U;
}

uint32_t user32_menu_bar_rows(const GuiWindow *window, RECT frame_client)
{
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, window->menu);
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    RECT row = {frame_client.left, frame_client.top, frame_client.right,
                frame_client.top + GUI_MENU_BAR_HEIGHT};

    return menu != NULL ? gui_menu_bar_rows(menu, row, &face,
                                            (window->class_style & CS_BYTEALIGNCLIENT) != 0)
                        : 1U;
}

int32_t user32_menu_bar_height(const GuiWindow *window, RECT frame_client)
{
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, window->menu);

    if (menu != NULL && menu->count == 0) {
        return 0;
    }

    return (int32_t) user32_menu_bar_rows(window, frame_client) * GUI_MENU_BAR_ITEM_HEIGHT +
           (GUI_MENU_BAR_HEIGHT - GUI_MENU_BAR_ITEM_HEIGHT);
}

RECT user32_menu_bar_rect(const GuiWindow *window)
{
    RECT frame_client = gui_frame_client(window->style, window->ex_style, window->window);
    RECT bar = {frame_client.left, frame_client.top, frame_client.right,
                frame_client.top + user32_menu_bar_height(window, frame_client)};

    return window->menu != 0 && (window->style & WS_MINIMIZE) == 0 ? bar : (RECT) {0, 0, 0, 0};
}

void user32_paint_scroll_bar(uint32_t hwnd, uint32_t bar)
{
    const GuiWindow *window = user32_window(hwnd);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;
    RECT rect;

    if (window == NULL || surface == NULL ||
        !gui_window_shown(&user32_desktop()->windows, window) ||
        !gui_window_scroll_rect(window, bar, &rect)) {
        return;
    }

    user32_visible(window, rect, &visible);
    user32_draw_begin(&visible);
    gui_paint_scroll_bar(surface, window, bar, &visible);
    user32_draw_end();
}

/*
 * The bar items the highlight left and reached drawn again, the one it left
 * first: an owner-drawn one by the window, told its selection changed
 * (PROVISIONAL: Q39ODRAW never moved the highlight onto its bar's item).
 */
void user32_paint_menu_bar(const GuiCall *call, uint32_t hwnd, uint32_t left, uint32_t reached)
{
    uint32_t positions[2] = {left, reached};

    for (uint32_t index = 0; index < 2U; index++) {
        const GuiWindow *window = user32_window(hwnd);
        const GuiMenu *menu = window != NULL && window->visible
                                  ? gui_menu_find(&user32_desktop()->menus, window->menu)
                                  : NULL;
        uint32_t position = positions[index];

        if (menu == NULL) {
            return;
        }
        if (position >= menu->count || (index == 1U && position == left)) {
            continue;
        }
        if (gui_menu_owner_drawn(&menu->items[position])) {
            draw_bar_item(call, hwnd, position, ODA_SELECT);
            continue;
        }

        GfxFace face = gui_font_interface_face(GuiFontMenu);

        paint_bar_area(window, gui_menu_bar_item(menu, user32_menu_bar_rect(window), position,
                                                 &face, byte_aligned(window)));
    }
}

void user32_paint_caption_buttons(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (window == NULL || !window->visible || surface == NULL) {
        return;
    }

    user32_visible(window, window->window, &visible);
    user32_draw_begin(&visible);
    gui_paint_caption_buttons(surface, window, &visible);
    user32_draw_end();
}

/*
 * A window's DC goes with its window: (0, 0) is its client's corner, or with
 * GetWindowDC its own, and the DC covers all of that, whatever moved, sized or
 * framed the window since the DC was handed out. The program's clip region is
 * kept from (0, 0) and so goes along. What the window system allows the DC, an
 * update region or the one GetDCEx was given, stays where it is on the screen.
 * A program may hold a DC as long as it likes: a form takes its own before it
 * is moved to its place and shown, and draws with it from then on.
 */
void user32_dc_place(void *context, GuiDc *dc)
{
    const GuiWindow *window = user32_window(dc->hwnd);
    const GuiWindow *parent = dc->visible_hwnd != 0 ? user32_window(dc->visible_hwnd) : NULL;
    GfxSurface *surface = user32_surface();

    (void) context;
    if (window == NULL) {
        return;
    }

    RECT whole = dc->covers == GuiDcWindow ? window->window : window->client;

    if (dc->covers != GuiDcPart) {
        dc->clip = parent != NULL ? parent->client : whole;
        if (surface != NULL) {
            dc->clip = gui_rect_intersect(dc->clip, screen_rect(surface));
        }
    }
    if (dc->origin_x != whole.left || dc->origin_y != whole.top) {
        user32_region_offset(dc->meta_region, dc->origin_x - whole.left, dc->origin_y - whole.top);
        dc->origin_x = whole.left;
        dc->origin_y = whole.top;
    }
}

/*
 * A DC over all of a window or of its client; @p visible_hwnd names the parent
 * whose client it covers instead, or is 0.
 */
static GuiDc *whole_dc(const GuiCall *call, const GuiWindow *window, gui_dc_covers_t covers,
                       uint32_t visible_hwnd)
{
    RECT nothing = {0, 0, 0, 0};
    GuiDc *dc =
        gui_dc_create(&user32_desktop()->dcs, call->context.pid, window->hwnd, 0, 0, nothing);

    if (dc != NULL) {
        dc->covers = covers;
        dc->visible_hwnd = visible_hwnd;
        user32_dc_place(NULL, dc);
    }

    return dc;
}

/* A DC that is done with goes, but for one that is kept, which is over its whole client again. */
static void dc_done(GuiDc *dc)
{
    if (!dc->kept) {
        (void) gui_dc_free(&user32_desktop()->dcs, dc->hdc);
        return;
    }

    user32_region_free(dc->meta_region);
    dc->meta_region = 0;
    dc->covers = GuiDcClient;
    user32_dc_place(NULL, dc);
}

/*
 * The DC a window has for life (CS_OWNDC), or the one that the windows of its
 * class share, which is the window's that asked last (CS_CLASSDC); NULL for
 * any other. It keeps all that a program sets in it. Another program gets a DC
 * of its own here, for each may use its own alone; Windows 95 gives it this one,
 * as its owner left it.
 */
static GuiDc *kept_dc(const GuiCall *call, GuiWindow *window)
{
    User32Desktop *desktop = user32_desktop();
    uint32_t *name = NULL;

    if (window->owner_pid != call->context.pid) {
        return NULL;
    }
    if ((window->class_style & CS_OWNDC) != 0) {
        name = &window->own_dc;
    } else if ((window->class_style & CS_CLASSDC) != 0) {
        GuiClass *entry = gui_class_owned(&desktop->classes, window->owner_pid, window->class_atom,
                                          window->class_instance);

        name = entry != NULL ? &entry->shared_dc : NULL;
    }
    if (name == NULL) {
        return NULL;
    }

    GuiDc *dc = gui_dc_find(&desktop->dcs, *name);

    if (dc == NULL) {
        dc = whole_dc(call, window, GuiDcClient, 0);
        if (dc != NULL) {
            dc->kept = true;
            *name = dc->hdc;
        }
    } else if (dc->hwnd != window->hwnd) {
        dc->hwnd = window->hwnd;
        dc_done(dc);
    }

    return dc;
}

/*
 * A DC over the part of the client that needs painting, clipped to the
 * screen: the kept one, or one made for it. What covers the window is taken
 * out at each drawing call instead, since anything may move between the two.
 */
static GuiDc *paint_dc(const GuiCall *call, GuiWindow *window, RECT client_part)
{
    GfxSurface *surface = user32_surface();
    RECT clip = to_screen(window, gui_rect_intersect(client_part, client_size(window)));
    GuiDc *dc = kept_dc(call, window);

    if (dc != NULL) {
        dc_done(dc);
    } else {
        dc = whole_dc(call, window, GuiDcClient, 0);
    }
    if (dc != NULL) {
        dc->covers = GuiDcPart;
        dc->clip = surface != NULL ? gui_rect_intersect(clip, screen_rect(surface)) : clip;
    }

    return dc;
}

uint32_t user32_window_dc(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    const GuiDc *dc = kept_dc(call, window);

    if (dc == NULL) {
        dc = whole_dc(call, window, GuiDcClient, 0);
    }

    return dc != NULL ? dc->hdc : 0;
}

RECT user32_own_dc_units(const GuiWindow *window, RECT rect)
{
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, window->own_dc);

    return dc != NULL ? gui_dc_logical_rect(dc, to_screen(window, rect)) : rect;
}

uint32_t user32_control_dc(const GuiCall *call, uint32_t hwnd)
{
    uint32_t hdc = user32_window_dc(call, hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc != NULL) {
        user32_dc_drawing(dc, dc->clip);
    }

    return hdc;
}

/*
 * WM_ERASEBKGND with a DC over @p area of the client. What is erased is what
 * is owed, rectangle for rectangle and not its box: @p region of the client,
 * which becomes the DC's, unless it is 0.
 *
 * What the window owes comes off it before this (ADR-727). Its program runs
 * now, and so may any other thread, which may uncover more of the window:
 * marks and a region cleared only afterwards took that along, and it was never
 * drawn.
 */
static bool send_erase(const GuiCall *call, uint32_t hwnd, RECT area, uint32_t region)
{
    GuiWindow *window = user32_window(hwnd);
    GuiDc *dc = window != NULL ? paint_dc(call, window, area) : NULL;
    uint32_t erased = 0;

    if (dc == NULL) {
        user32_region_free(region);
        return false;
    }

    uint32_t hdc = dc->hdc;

    /* The default erase tells nothing that it draws: a menu would put back what was there. */
    user32_saved_bits_touched(window, dc->clip);
    dc->meta_region = region;
    user32_send(call, hwnd, WM_ERASEBKGND, hdc, 0, &erased);
    dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    if (dc != NULL) {
        dc_done(dc);
    }

    return erased != 0;
}

bool user32_erase(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    uint32_t region = window->update_region != 0 ? user32_update_copy(window) : 0;

    window->update_erase = false;
    if (send_erase(call, hwnd, window->update, region)) {
        return true;
    }

    window = user32_window(hwnd);
    if (window != NULL) {
        window->update_erase = true;
    }

    return false;
}

void user32_erase_area(const GuiCall *call, uint32_t hwnd, RECT area)
{
    (void) send_erase(call, hwnd, area, 0);
}

/*
 * A child that owes its frame and gets no WM_PAINT of its own is told from
 * its parent's BeginPaint, after the parent's own frame and background
 * (Q30DRAW, rdw_frame_val), even one WM_SETREDRAW made unseen
 * (setredraw_off); but not one with nothing to it, which is never painted
 * (86:12-18: the Open box's hook dialog, 0 wide, hears no WM_NCPAINT).
 */
static void tell_children_frames(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList told;
    const GuiWindow *window = user32_window(hwnd);

    gui_window_list_start(windows, &told);
    for (uint32_t depth = 0; window != NULL; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            break;
        }
        if ((child->frame_whole || child->frame_dirty) && !gui_paint_wanted(child) &&
            !gui_rect_is_empty(child->window)) {
            gui_window_list_add(windows, &told, child);
        }
    }

    for (uint32_t index = 0; index < told.count; index++) {
        GuiWindow *child = gui_window_list_at(windows, &told, index);

        if (child != NULL && (child->frame_whole || child->frame_dirty)) {
            uint32_t region = child->frame_whole ? 1 : user32_frame_region(child);

            child->frame_whole = false;
            child->frame_dirty = false;
            child->frame_area = (RECT) {0, 0, 0, 0};
            user32_send(call, child->hwnd, WM_NCPAINT, region, 0, NULL);
            user32_frame_region_done(region);
        }
    }
}

/* The frame a window of the caller's owes, drawn; the window, or NULL when it went by it. */
static GuiWindow *send_owed_frame(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (!window->frame_whole && !window->frame_dirty)) {
        return window;
    }

    uint32_t region = window->frame_whole ? 1 : user32_frame_region(window);

    window->frame_whole = false;
    window->frame_dirty = false;
    window->frame_area = (RECT) {0, 0, 0, 0};
    user32_send(call, hwnd, WM_NCPAINT, region, 0, NULL);
    user32_frame_region_done(region);

    return user32_window(hwnd);
}

/*
 * A window that took its WM_PAINT and called no BeginPaint has its frame and
 * its background drawn for it, once: what it owes of its client goes on asking
 * for a paint, but its frame does not (Q123FRM). Windows 95 has done so by the
 * time the program looks for another message; when before that was not seen.
 */
void user32_paint_for(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->owner_tid != call->context.tid ||
        !gui_window_drawn(&user32_desktop()->windows, window)) {
        return;
    }
    window = send_owed_frame(call, hwnd);
    if (window != NULL && window->update_erase) {
        (void) user32_erase(call, hwnd);
        /* Once, whatever it answered (PROVISIONAL): it is not asked at every look. */
        window = user32_window(hwnd);
        if (window != NULL) {
            window->update_erase = false;
        }
    }
}

/*
 * fErase says the background still needs erasing: 0 when WM_ERASEBKGND was
 * sent and answered that it erased, and when nothing asked for an erase at
 * all (Q03PAINT).
 */
uint32_t user32_begin_paint(const GuiCall *call, uint32_t hwnd, PAINTSTRUCT *paint)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    /*
     * Another thread may paint a window, too (Q113ODC, with nothing owed). It
     * sends nothing the window's own thread would answer: the frame stays owed
     * to that one, and the background is left to the caller (PROVISIONAL).
     */
    bool own = window->owner_tid == call->context.tid;

    if (own) {
        user32_paint_begun(call, hwnd);
        window = send_owed_frame(call, hwnd);
        if (window == NULL) {
            return 0;
        }
    }

    /*
     * A locked window, or one on it, is painted nothing: what it is owed is
     * kept for the unlock, it is erased nothing, and its rcPaint and clip are
     * empty (Q98REG whilelocked).
     */
    if (lock_holds(hwnd)) {
        lock_keep_owed(window);
    }

    /*
     * What is painted is what needs it and can be seen: none of a window whose
     * update lies under another has nothing erased and an empty rcPaint, and
     * is validated all the same (Q19DRAW, swp_child).
     */
    GuiRegion seen;

    user32_saved_bits_touched(window, to_screen(window, window->update));
    user32_visible(window, to_screen(window, window->update), &seen);
    if (gui_region_is_empty(&seen)) {
        window->update_erase = false;
        user32_update_clear(window);
    }

    bool erase_pending = window->update_erase;
    RECT painted = gui_rect_intersect(window->update, client_size(window));
    uint32_t erased =
        own && erase_pending && window->update_region != 0 ? user32_update_copy(window) : 0;
    uint32_t region = user32_update_take(window);

    user32_update_clear(window);
    window->update_erase = false;
    window->paint_owed = false;
    window->internal_paint = false;

    if (own) {
        user32_region_with_call(region, true);
        if (erase_pending) {
            erase_pending = !send_erase(call, hwnd, painted, erased);
        }
        tell_children_frames(call, hwnd);
        user32_region_with_call(region, false);
    }

    window = user32_window(hwnd);

    GuiDc *dc = window != NULL ? paint_dc(call, window, painted) : NULL;

    if (dc == NULL) {
        user32_region_free(region);
        /* With no DC to be had, it is owed again, by its box, and the erase with it. */
        if (window != NULL) {
            user32_update_add(window, painted);
            window->update_erase = window->update_erase || erase_pending;
        }
        return 0;
    }

    /* The paint DC draws only into what was owed (Q36RGN update: its clip box is complex). */
    dc->meta_region = region;
    memset(paint, 0, sizeof(*paint));
    paint->hdc = dc->hdc;
    paint->fErase = erase_pending ? TRUE : FALSE;
    /* A kept DC may have a scale, which the program is told in (GetUpdateRect too). */
    paint->rcPaint = dc->kept ? gui_dc_logical_rect(dc, to_screen(window, painted)) : painted;
    /* A kept DC may paint already, with the caret hidden for that: EndPaint is to show it still. */
    dc->caret_hidden = user32_caret_hide_for_paint(hwnd) || dc->caret_hidden;

    return dc->hdc;
}

void user32_end_paint(const GuiCall *call, uint32_t hdc)
{
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc != NULL && dc->owner_pid == call->context.pid) {
        uint32_t hwnd = dc->hwnd;
        bool caret_hidden = dc->caret_hidden;

        dc->caret_hidden = false;
        dc_done(dc);
        if (caret_hidden) {
            user32_caret_show_after_paint(hwnd);
        }
    }
}

/*
 * The frame and background of an uncovered window of the caller's own, now.
 * Another thread's window cannot be called into from here, as a child that
 * another thread of the process made, repaired along with the window it
 * sits on: what it owes stays owed for its own BeginPaint, and its thread is
 * told to look (ADR-077; no test makes such a child yet).
 */
static void repair(const GuiCall *call, uint32_t hwnd, uint32_t exact)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->owner_tid != call->context.tid) {
        user32_queue_changed(window->owner_tid);
        return;
    }
    /*
     * A window with nothing to it is repaired nothing, and keeps what it
     * owes (86:12-18: the Open box's hook dialog, 0 wide, hears no
     * WM_NCPAINT).
     */
    if (window != NULL && gui_rect_is_empty(window->window)) {
        return;
    }

    if (window != NULL && (window->frame_whole || window->frame_dirty)) {
        uint32_t region = window->frame_whole ? 1 : frame_region(window, exact);

        window->frame_whole = false;
        window->frame_dirty = false;
        window->frame_area = (RECT) {0, 0, 0, 0};
        user32_send(call, hwnd, WM_NCPAINT, region, 0, NULL);
        user32_frame_region_done(region);
    }

    window = user32_window(hwnd);
    /* A minimized window has no background to erase (Q41MDIB, minimize). */
    if (window != NULL && (window->style & WS_MINIMIZE) != 0) {
        window->update_erase = false;
    }
    if (window != NULL && window->update_erase) {
        (void) user32_erase(call, hwnd);
    }
}

void user32_repair_now(const GuiCall *call, uint32_t hwnd)
{
    repair(call, hwnd, 0);
}

/* Whether @p window is @p ancestor or sits on it. */
static bool within(GuiWindows *windows, const GuiWindow *window, uint32_t ancestor)
{
    for (; window != NULL; window = gui_window_parent(windows, window)) {
        if (window->hwnd == ancestor) {
            return true;
        }
    }

    return false;
}

/*
 * Whether a window is repaired along with its top-level window: it is that
 * window, or every window it sits on clips its children, so that each is
 * drawn without them and they after it.
 */
static bool drawn_with_parents(const GuiWindow *window)
{
    while (window != NULL && window->parent != 0) {
        window = user32_window(window->parent);
        if (window == NULL || (window->style & WS_CLIPCHILDREN) == 0) {
            return false;
        }
    }

    return window != NULL;
}

/*
 * Every window below the one that went that the area now shows gets what
 * it shows of the area added to its update region, which is reported as its
 * bounding box, with an erase; a window whose frame shows there is marked
 * for WM_NCPAINT too. The whole state changes before any window is told,
 * since telling one calls into its program.
 *
 * Windows 95 tells a window of the calling thread at once, from inside the
 * operation that uncovered it (Q09EXPOS, destroy_b), and one whose thread is
 * elsewhere, as when the covering process exited, when it next paints
 * (child_runs). A thread that is not running cannot be called into, so every
 * other thread's window is told the second way (ADR-077).
 */
void user32_repairs_add(User32Repairs *repairs, uint32_t hwnd)
{
    for (uint32_t index = 0; index < repairs->count; index++) {
        if (repairs->hwnds[index] == hwnd) {
            return;
        }
    }
    if (repairs->count < USER32_REPAIRS) {
        repairs->hwnds[repairs->count++] = hwnd;
    }
}

/*
 * The windows are told in painting order, whatever order they were found
 * in: a parent before its children, and of siblings the one on top first,
 * so that one under it, which it does not clip, is drawn after it, as
 * Windows 95 tells them (GALLERY: its pages, under the tab control, drawn
 * after it, a page's progress bars last).
 */
void user32_repairs_run(const GuiCall *call, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t ordered[USER32_REPAIRS];
    uint32_t count = 0;

    for (const GuiWindow *window = gui_window_next_in_paint_order(windows, NULL);
         window != NULL && count < repairs->count;
         window = gui_window_next_in_paint_order(windows, window)) {
        for (uint32_t index = 0; index < repairs->count; index++) {
            if (repairs->hwnds[index] == window->hwnd) {
                ordered[count++] = window->hwnd;
                break;
            }
        }
    }

    for (uint32_t index = 0; index < count; index++) {
        repair(call, ordered[index], repairs->exact);
    }
    user32_region_free(repairs->exact);
    repairs->exact = 0;
}

/*
 * Whether a window owes all of itself: its whole frame, or everything of its
 * client that its parents let show, whatever it has been told of its frame
 * since (Q40MDI, mk_b: a child brought up before it ever painted is told its
 * whole frame again).
 */
bool user32_owes_whole(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;

    if (window->frame_whole) {
        return true;
    }
    if (gui_rect_is_empty(window->client)) {
        return window->paint_owed;
    }

    RECT showing = gui_rect_offset(within_parents(windows, window, window->client),
                                   -window->client.left, -window->client.top);

    return !gui_rect_is_empty(showing) && window->update_region == 0 &&
           gui_rect_equal(gui_rect_intersect(window->update, showing), showing);
}

/* How many pixels of a region lie inside a rectangle. */
static uint32_t pixels_inside(uint32_t region, RECT rect)
{
    const GuiRgn *rgn = user32_region(region);
    uint32_t pixels = 0;

    for (uint32_t index = 0; rgn != NULL && index < rgn->count; index++) {
        RECT part = gui_rect_intersect(rgn->rects[index], rect);

        if (!gui_rect_is_empty(part)) {
            pixels += (uint32_t) (part.right - part.left) * (uint32_t) (part.bottom - part.top);
        }
    }

    return pixels;
}

/* A window owes an area, or all of itself, erased first, and its frame when @p framed. */
static void owe_share(const GuiCall *call, GuiWindow *window, uint32_t area, bool whole,
                      bool framed)
{
    const GuiRgn *rgn = user32_region(area);
    /* A part added to what is owed whole leaves it so, and no part makes it whole (icon_dbl). */
    bool owed_whole = whole || user32_owes_whole(window);

    if (whole) {
        user32_invalidate_client(window, window->window, true, false);
    } else {
        for (uint32_t index = 0; rgn != NULL && index < rgn->count; index++) {
            user32_invalidate_client(window, rgn->rects[index], true, false);
        }
    }
    /* Touched on its frame alone, it is erased all the same (Q41MDIB, max: f). */
    window->update_erase = true;
    if (framed && owed_whole) {
        window->frame_whole = true;
    } else if (framed && rgn != NULL) {
        window->frame_dirty = true;
        window->frame_area = gui_rect_union(window->frame_area, rgn->box);
    }
    if (window->owner_tid != call->context.tid) {
        user32_queue_changed(window->owner_tid);
    }
}

typedef struct ShareTurn
{
    uint32_t left;
    uint32_t beside;
    bool whole;
} ShareTurn;

/* Without a region nothing can be said to be taken, so the turns go on: too much is drawn then. */
static bool anything_left(uint32_t region)
{
    const GuiRgn *rgn = user32_region(region);

    return rgn == NULL || rgn->count != 0U;
}

static uint32_t rect_pixels(RECT rect)
{
    uint32_t width = (uint32_t) rect.right - (uint32_t) rect.left;
    uint32_t height = (uint32_t) rect.bottom - (uint32_t) rect.top;

    return width * height;
}

static bool hides_those_below(GuiWindows *windows, const GuiWindow *window)
{
    if ((window->ex_style & WS_EX_TRANSPARENT) != 0U) {
        return false;
    }

    const GuiWindow *parent = gui_window_parent(windows, window);

    if (parent == NULL) {
        return true;
    }

    return (window->style & WS_CLIPSIBLINGS) != 0U && (parent->style & WS_CLIPCHILDREN) != 0U;
}

static void free_split(const ShareTurn *turn)
{
    if (turn->beside != 0U) {
        user32_region_free(turn->left);
        user32_region_free(turn->beside);
    }
}

static uint32_t split_by_shape(ShareTurn *turn, const GuiWindow *window, RECT share, uint32_t area)
{
    uint32_t inside = user32_shape_at(window, window->window);
    uint32_t beside = 0U;

    /* The shape comes for the whole rectangle, but what it fills outside the share is neither
       owed nor taken and must not count as left. */
    if (inside != 0U && user32_region_combine_rect(inside, share, GUI_RGN_AND)) {
        beside = user32_region_new();
    }

    /* The area itself stays as it is until the turn ends, so that a failure here can still
       fall back to the rectangle. */
    if (beside != 0U && user32_region_combine(beside, area, inside, GUI_RGN_DIFF)) {
        uint32_t shape_pixels = pixels_inside(inside, share);

        if (user32_region_combine(inside, area, inside, GUI_RGN_AND)) {
            turn->left = inside;
            turn->beside = beside;
            return shape_pixels;
        }
    }

    if (beside != 0U) {
        user32_region_free(beside);
    }
    if (inside != 0U) {
        user32_region_free(inside);
    }

    return rect_pixels(share);
}

static bool begin_turn(ShareTurn *turn, const GuiWindow *window, RECT share, uint32_t area,
                       bool whole)
{
    turn->left = area;
    turn->beside = 0U;
    turn->whole = whole;
    if (gui_rect_is_empty(share)) {
        return false;
    }

    uint32_t full;

    if (window->shape_region != 0U) {
        full = split_by_shape(turn, window, share, area);
    } else {
        full = rect_pixels(share);
    }

    /* Inside a window that owes all of itself nothing is asked about what is left, nor whether
       a shape fills anything: the turns would have ended already if this one were not due. */
    bool owes = true;

    if (!whole) {
        uint32_t left = pixels_inside(turn->left, share);

        turn->whole = left == full;
        owes = full != 0U && left != 0U;
    }
    if (!owes) {
        free_split(turn);
    }

    return owes;
}

static void end_turn(const ShareTurn *turn, uint32_t area)
{
    /* Should either fail, the area keeps what was taken: windows below then draw too much, which
       is harmless, and never too little. */
    if (turn->beside != 0U &&
        user32_region_combine(turn->beside, turn->left, turn->beside, GUI_RGN_OR)) {
        (void) user32_region_combine(area, turn->beside, 0U, GUI_RGN_COPY);
    }
    free_split(turn);
}

static bool give_turn(const GuiCall *call, GuiWindow *window, RECT share, uint32_t area, bool whole,
                      bool framed);

static bool give_turns_inside(const GuiCall *call, const GuiWindow *window, RECT share,
                              const ShareTurn *turn)
{
    GuiWindows *windows = &user32_desktop()->windows;
    /*
     * The share is already cut to what can show, so the limits from further up reach the
     * children through it.
     */
    RECT within = gui_rect_intersect(share, window->client);
    bool goes_on = true;

    for (uint32_t depth = 0U; goes_on; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            break;
        }
        if (child->visible) {
            goes_on = give_turn(call, child, gui_rect_intersect(child->window, within), turn->left,
                                turn->whole, true);
        }
    }

    return goes_on;
}

static bool finish_turn(const ShareTurn *turn, const GuiWindow *window, RECT share, uint32_t area,
                        bool goes_on)
{
    bool takes = hides_those_below(&user32_desktop()->windows, window);

    if (takes) {
        /*
         * With a shape, only pixels of the shape are in this region, so the rectangle takes
         * nothing beside it.
         */
        (void) user32_region_combine_rect(turn->left, share, GUI_RGN_DIFF);
    }
    end_turn(turn, area);

    /*
     * An end of the turns inside a shape concerns only the shape's own part, so the area around
     * it has to be asked afresh.
     */
    if (takes || turn->beside != 0U) {
        goes_on = anything_left(area);
    }

    return goes_on;
}

/*
 * An area is shared out from the top window down: each owes what of it shows
 * there, and one with WS_CLIPCHILDREN only what the windows inside it leave. One
 * whose whole part is in the area owes all of itself, and so does everything
 * inside it, covered or not (Q41MDIB, mdirestore: b and a under c). What a
 * window takes is gone for those below it and for its parent (Q40MDI, mk_b:
 * nothing is erased behind a new child). A child takes nothing if it does not
 * clip its siblings (Q32SBAR, showbar; Q48CCA, updown) or its parent does not
 * clip its children, and a transparent window never does. Answers whether the
 * turns go on: they end when nothing is left after a window that takes its
 * share or has a shape, and not merely because nothing is left.
 */
static bool give_turn(const GuiCall *call, GuiWindow *window, RECT share, uint32_t area, bool whole,
                      bool framed)
{
    ShareTurn turn;

    if (!begin_turn(&turn, window, share, area, whole)) {
        return true;
    }

    bool clips_children = (window->style & WS_CLIPCHILDREN) != 0U;
    bool goes_on = true;

    /*
     * The window and those inside it each come once, and the style only settles who is first.
     * If the turns end inside, a window that waited for its children owes nothing more.
     */
    for (uint32_t step = 0U; goes_on && step < 2U; step++) {
        bool inside = (step == 0U) == clips_children;

        if (inside) {
            goes_on = give_turns_inside(call, window, share, &turn);
        } else {
            owe_share(call, window, turn.left, turn.whole, framed);
        }
    }

    return finish_turn(&turn, window, share, area, goes_on);
}

/* The same for a window by itself, its share what lies in @p within. */
static bool give_area(const GuiCall *call, GuiWindow *window, RECT within, uint32_t area,
                      bool whole, bool framed)
{
    return give_turn(call, window, gui_rect_intersect(window->window, within), area, whole, framed);
}

void user32_share_out(const GuiCall *call, GuiWindow *window, uint32_t area)
{
    /* A program can answer with a client larger than its window, and nothing shows outside that. */
    RECT inner = gui_rect_intersect(window->client, window->window);
    RECT share = within_parents(&user32_desktop()->windows, window, inner);

    (void) give_turn(call, window, share, area, false, false);
}

/*
 * An area of the screen handed to the windows there and drawn now, frames
 * and backgrounds, as a parent's is to its children: what an open menu
 * covered and no longer keeps as it is (Q41MDIB, btn_close).
 */
void user32_share_screen(const GuiCall *call, RECT area)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList reached;
    RECT screen = gui_screen_rect();
    uint32_t left = user32_region_new();
    bool more = user32_region_set_rect(left, gui_rect_intersect(area, screen));

    user32_paint_desktop(area);
    gui_window_list_start(windows, &reached);
    for (uint32_t depth = 0; more; depth++) {
        GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        if (window->visible && !gui_rect_is_empty(gui_rect_intersect(window->window, area))) {
            gui_window_list_add(windows, &reached, window);
            more = give_area(call, window, screen, left, false, true);
        }
    }
    user32_region_free(left);

    for (uint32_t index = 0; index < reached.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &reached, index);

        if (window != NULL && window->owner_tid == call->context.tid) {
            user32_paint_now(call, window->hwnd);
        }
    }
}

/* A window that hides what is under it, as far as it goes. */
static bool covers(const GuiWindow *window)
{
    return window->visible && (window->ex_style & WS_EX_TRANSPARENT) == 0;
}

static bool goes_along(GuiWindows *windows, const GuiWindow *window, const GuiWindow *other)
{
    return other != window && other->visible && gui_window_grouped(windows, window, other);
}

uint32_t user32_group_covered(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    RECT screen = gui_screen_rect();
    GuiWindow *other;
    bool alone = true;

    for (uint32_t depth = 0; alone && (other = gui_window_at_depth(windows, depth)) != NULL;
         depth++) {
        alone = !goes_along(windows, window, other);
    }
    if (alone || window->parent != 0) {
        return 0;
    }

    /* What of theirs no window from the top down to here has, and what another's window has. */
    uint32_t left = user32_region_new();
    uint32_t covered = user32_region_new();
    uint32_t part = user32_region_new();

    for (uint32_t depth = 0; (other = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (goes_along(windows, window, other)) {
            (void) user32_region_combine_rect(left, gui_rect_intersect(other->window, screen),
                                              GUI_RGN_OR);
        }
    }
    for (uint32_t depth = 0; (other = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (!covers(other)) {
            continue;
        }
        if (!gui_window_grouped(windows, window, other) &&
            user32_region_combine(part, left, 0, GUI_RGN_COPY) &&
            user32_region_combine_rect(part, other->window, GUI_RGN_AND)) {
            (void) user32_region_combine(covered, covered, part, GUI_RGN_OR);
        }
        (void) user32_region_combine_rect(left, other->window, GUI_RGN_DIFF);
    }
    user32_region_free(left);
    user32_region_free(part);

    const GuiRgn *found = user32_region(covered);

    if (found == NULL || found->count == 0) {
        user32_region_free(covered);
        return 0;
    }

    return covered;
}

/* The caller's windows of a tree that owe a frame or an erase, those drawn with their parents. */
static void add_repairs(const GuiCall *call, const GuiWindow *window, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *child;

    if (window->owner_tid == call->context.tid && gui_update_pending(window)) {
        user32_repairs_add(repairs, window->hwnd);
    }
    if ((window->style & (WS_CLIPCHILDREN | WS_MINIMIZE)) != WS_CLIPCHILDREN) {
        return;
    }
    for (uint32_t depth = 0; (child = gui_window_child_at(windows, window, depth)) != NULL;
         depth++) {
        if (child->visible) {
            add_repairs(call, child, repairs);
        }
    }
}

void user32_group_owe(const GuiCall *call, const GuiWindow *window, uint32_t covered,
                      User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiRgn *left = user32_region(covered);
    GuiWindow *other;

    for (uint32_t depth = 0;
         left != NULL && left->count != 0 && (other = gui_window_at_depth(windows, depth)) != NULL;
         depth++) {
        if (goes_along(windows, window, other)) {
            (void) give_area(call, other, gui_screen_rect(), covered, false, true);
            add_repairs(call, other, repairs);
        } else if (covers(other)) {
            (void) user32_region_combine_rect(covered, other->window, GUI_RGN_DIFF);
        }
        left = user32_region(covered);
    }
    if (covered != 0) {
        user32_region_free(covered);
    }
}

void user32_owe_whole(const GuiCall *call, GuiWindow *window)
{
    RECT within = within_parents(&user32_desktop()->windows, window, window->window);
    uint32_t area = user32_region_new();

    (void) user32_region_set_rect(area, within);
    (void) give_area(call, window, within, area, true, true);
    user32_region_free(area);
}

/*
 * The children of a window that clips them are drawn with it, frame and
 * background, and theirs if they clip theirs too (Q30DRAW, show: p's q).
 */
void user32_repair_children(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList children;
    const GuiWindow *window = user32_window(hwnd);

    /* What a minimized window holds does not show (Q41MDIB, mintop). */
    if (window == NULL || (window->style & (WS_CLIPCHILDREN | WS_MINIMIZE)) != WS_CLIPCHILDREN) {
        return;
    }
    gui_window_list_start(windows, &children);
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            break;
        }
        if (child->visible) {
            gui_window_list_add(windows, &children, child);
        }
    }
    for (uint32_t index = 0; index < children.count; index++) {
        uint32_t child = gui_window_list_hwnd(windows, &children, index);

        user32_repair_now(call, child);
        user32_repair_children(call, child);
    }
}

void user32_paint_now(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    /* What a parent that does not clip it still owes is painted over it: it waits for that. */
    for (const GuiWindow *parent = window != NULL ? user32_window(window->parent) : NULL;
         parent != NULL && (parent->style & WS_CLIPCHILDREN) == 0;
         parent = user32_window(parent->parent)) {
        if (gui_update_pending(parent)) {
            return;
        }
    }
    user32_repair_now(call, hwnd);
    user32_repair_children(call, hwnd);
}

void user32_uncover(const GuiCall *call, RECT area, uint32_t gone)
{
    User32Repairs repairs = {.count = 0};

    user32_uncover_into(call, area, gone, &repairs);
    user32_repairs_run(call, &repairs);
}

/* How what is uncovered came to be. */
typedef enum
{
    /* A window went, or part of one. */
    UncoveredByGoing,
    /* One went under the others as it moved. */
    UncoveredByLowering,
    /* Top-level windows went elsewhere in the order. */
    UncoveredByOrder
} uncovered_t;

static void uncover_into(const GuiCall *call, RECT area, uint32_t exact, uint32_t gone,
                         uncovered_t how, User32Repairs *repairs);

void user32_uncover_into(const GuiCall *call, RECT area, uint32_t gone, User32Repairs *repairs)
{
    uncover_into(call, area, 0, gone, UncoveredByGoing, repairs);
}

static void uncover_region_into(const GuiCall *call, uint32_t region, uint32_t gone,
                                uncovered_t how, User32Repairs *repairs)
{
    const GuiRgn *area = user32_region(region);

    if (area != NULL && area->count != 0) {
        uncover_into(call, area->box, region, gone, how, repairs);
    }
    /* Two areas at once are told as the box of both. */
    if (repairs->exact == 0) {
        repairs->exact = region;
        user32_region_with_call(region, true);
    } else {
        user32_region_free(region);
    }
}

void user32_uncover_region_into(const GuiCall *call, uint32_t region, uint32_t gone,
                                User32Repairs *repairs)
{
    uncover_region_into(call, region, gone, UncoveredByGoing, repairs);
}

void user32_uncover_ordered_into(const GuiCall *call, uint32_t region, User32Repairs *repairs)
{
    uncover_region_into(call, region, 0, UncoveredByOrder, repairs);
}

void user32_uncover_region(const GuiCall *call, uint32_t region, uint32_t gone)
{
    User32Repairs repairs = {.count = 0};

    user32_uncover_region_into(call, region, gone, &repairs);
    user32_repairs_run(call, &repairs);
}

void user32_uncover_window_into(const GuiCall *call, const GuiWindow *window, RECT owed,
                                User32Repairs *repairs)
{
    uint32_t shape = window->shape_region != 0 ? user32_shape_at(window, window->window) : 0;

    if (gui_rect_is_empty(owed)) {
        user32_region_free(shape);
        return;
    }
    if (shape != 0 && user32_region_combine_rect(shape, owed, GUI_RGN_AND)) {
        user32_uncover_region_into(call, shape, window->hwnd, repairs);
        return;
    }
    user32_region_free(shape);
    user32_uncover_into(call, owed, window->hwnd, repairs);
}

void user32_uncover_window(const GuiCall *call, const GuiWindow *window, RECT owed)
{
    User32Repairs repairs = {.count = 0};

    user32_uncover_window_into(call, window, owed, &repairs);
    user32_repairs_run(call, &repairs);
}

/*
 * A window that went under the others as it moved uncovered every window
 * that was over there, those now above it too (PROVISIONAL: never measured).
 */
void user32_uncover_lowered_into(const GuiCall *call, RECT area, uint32_t gone,
                                 User32Repairs *repairs)
{
    uncover_into(call, area, 0, gone, UncoveredByLowering, repairs);
}

/*
 * A child that clips its siblings was never seen under those above it, so
 * what it uncovers leaves them out (Q51CCD lv_edit1: a list view's label
 * edit, grown two pixels over the header's bottom, uncovers nothing of the
 * header).
 */
static void leave_out_siblings_above(GuiWindows *windows, const GuiWindow *gone, GuiRegion *region)
{
    const GuiWindow *parent = gui_window_parent(windows, gone);

    if (parent == NULL || (gone->style & WS_CLIPSIBLINGS) == 0) {
        return;
    }
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *sibling = gui_window_child_at(windows, parent, depth);

        if (sibling == NULL || sibling == gone) {
            return;
        }
        if (sibling->visible) {
            gui_region_subtract(region, sibling->window);
        }
    }
}

/* What the region @p exact holds of the pieces @p shown: a new region, or 0 if it cannot be had. */
static uint32_t shown_of(const GuiRegion *shown, uint32_t exact)
{
    uint32_t region = user32_region_new();

    if (region != 0 && (!user32_region_from_pieces(region, shown->rects, shown->count) ||
                        !user32_region_combine(region, region, exact, GUI_RGN_AND))) {
        user32_region_free(region);
        return 0;
    }

    return region;
}

/* @p area, or of it only what the region @p exact holds when there is one. */
static void uncover_into(const GuiCall *call, RECT area, uint32_t exact, uint32_t gone,
                         uncovered_t how, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList uncovered;
    const GuiWindow *gone_window = gone != 0 ? user32_window(gone) : NULL;
    uint32_t gone_depth = gone_window != NULL && how != UncoveredByLowering
                              ? gui_window_depth(windows, gui_window_root(windows, gone_window))
                              : 0;
    bool ordered = how == UncoveredByOrder;
    bool top_went = ordered || (gone_window != NULL && gone_window->parent == 0);
    /*
     * A child that went uncovered its parent and the windows on it alone:
     * the windows its parent sits on are never told, even one that does not
     * clip its children, and a parent that is itself a child is erased at
     * once, its frame untouched (Q51CCD lv_edit1: a list view's label edit
     * grown and destroyed erases the list view, not the window under it).
     */
    const GuiWindow *gone_parent = gone_window != NULL ? user32_window(gone_window->parent) : NULL;

    /*
     * A child was only ever seen inside its parents' clients, so a larger one
     * moved or hidden uncovers nothing of their frames (Q22MEMO, show).
     */
    for (const GuiWindow *up = gone_window != NULL ? user32_window(gone_window->parent) : NULL;
         up != NULL; up = user32_window(up->parent)) {
        area = gui_rect_intersect(area, up->client);
    }

    user32_paint_desktop(area);

    gui_window_list_start(windows, &uncovered);
    gui_lock();
    for (GuiWindow *window = gui_window_next_in_paint_order(windows, NULL); window != NULL;
         window = gui_window_next_in_paint_order(windows, window)) {
        GuiRegion shown;
        GuiRegion frame;

        /* A window above the one that went was never covered by it (Q11CLICK, destroy). */
        if (gui_window_depth(windows, gui_window_root(windows, window)) < gone_depth ||
            (gone != 0 && within(windows, window, gone)) ||
            (gone_parent != NULL && window != gone_parent &&
             within(windows, gone_parent, window->hwnd))) {
            continue;
        }

        user32_visible(window, area, &shown);
        if (gone_window != NULL) {
            leave_out_siblings_above(windows, gone_window, &shown);
        }

        uint32_t part = exact != 0 ? shown_of(&shown, exact) : 0;
        const GuiRgn *parts = user32_region(part);

        if (parts != NULL ? parts->count == 0 : gui_region_is_empty(&shown)) {
            user32_region_free(part);
            continue;
        }

        for (uint32_t index = 0; parts != NULL && index < parts->count; index++) {
            user32_invalidate(window, parts->rects[index], true, false);
        }
        if (parts == NULL) {
            user32_invalidate(window, gui_region_bounds(&shown), true, false);
        }

        bool in_parts = parts != NULL && parts->count > 1;

        user32_region_free(part);

        /*
         * A top-level window the area held whole has its whole frame drawn
         * again, with WM_NCPAINT(1) (Q15NCWIN, restore); part of one, the
         * part, and all of it too where only the order changed (Q121POS).
         */
        gui_region_inside(&frame, &shown, window->window);
        gui_region_subtract(&frame, window->client);
        RECT held = gui_rect_intersect(area, window->window);

        if (window->parent == 0 && !in_parts && !ordered && held.left == window->window.left &&
            held.top == window->window.top && held.right == window->window.right &&
            held.bottom == window->window.bottom) {
            window->frame_whole = true;
        } else if (!gui_region_is_empty(&frame) || (window->parent != 0 && window != gone_parent) ||
                   top_went) {
            /*
             * Any other hears of its frame by part when its frame shows
             * there, when it is a child, even one with none (Q19DRAW,
             * swp_child_move), and whenever a top-level window went, even
             * from over its client alone (Q30DRAW, scr_uncover). What it is
             * told is the whole of what was uncovered, not cut to its frame
             * (Q36RGN ncpaint).
             */
            window->frame_dirty = true;
            window->frame_area = gui_rect_union(window->frame_area, area);
            /*
             * A window of the caller's own is erased as well when a top-level
             * window that went uncovered only its frame, though nothing of
             * its client is owed (Q36RGN ncpaint3: ERASEBKGND, no PAINT).
             */
            if (top_went && window->parent == 0 && call != NULL &&
                window->owner_tid == call->context.tid) {
                window->update_erase = true;
            }
        }

        gui_window_list_add(windows, &uncovered, window);
    }
    gui_unlock();

    for (uint32_t index = 0; index < uncovered.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &uncovered, index);

        if (window == NULL) {
            continue;
        }

        /*
         * A child is repaired from its own BeginPaint, frame and background,
         * even the caller's (Q19DRAW, swp_move and swp_hide), unless the
         * windows it sits on clip their children: then it is repaired now,
         * after them, as its top-level window is (Q48CCA, updown_wrap: the
         * up-down its buddy's going uncovered; Q44PLACE, t_hide). The
         * parent of a child that went is repaired now whatever it sits on.
         */
        if (call != NULL && window->owner_tid == call->context.tid &&
            (window == gone_parent || drawn_with_parents(window))) {
            user32_repairs_add(repairs, window->hwnd);
        } else {
            user32_queue_changed(window->owner_tid);
        }
    }
}

DWORD WINAPI u32_BeginPaint(DWORD hWnd, PAINTSTRUCT *lpPaint)
{
    GuiCall call;
    PAINTSTRUCT paint;
    uint32_t hdc = 0;

    gui_gateway_enter(&call, GuiOpBeginPaint);

    if (process_user_writable(lpPaint, sizeof(*lpPaint))) {
        hdc = user32_begin_paint(&call, hWnd, &paint);

        if (hdc != 0 && !process_copy_out(lpPaint, &paint, sizeof(paint))) {
            user32_end_paint(&call, hdc);
            hdc = 0;
        }
    }

    gui_gateway_leave(&call);

    return hdc;
}

BOOL WINAPI u32_EndPaint(DWORD hWnd, const PAINTSTRUCT *lpPaint)
{
    GuiCall call;
    PAINTSTRUCT paint;

    (void) hWnd;
    gui_gateway_enter(&call, GuiOpEndPaint);

    if (process_copy_in(&paint, lpPaint, sizeof(paint))) {
        user32_end_paint(&call, paint.hdc);
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * The update region grows to hold the rectangle, clipped to the client, and
 * an erase asked for once stays asked for until BeginPaint. A child is
 * invalidated along with its parent where the parent draws over it. Any process may
 * invalidate any window (Q08SCOPE); its owner is woken to paint it.
 */
BOOL WINAPI u32_InvalidateRect(DWORD hWnd, const RECT *lpRect, BOOL bErase)
{
    GuiCall call;
    RECT rect;
    BOOL invalidated = FALSE;

    gui_gateway_enter(&call, GuiOpInvalidate);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && (lpRect == NULL || process_copy_in(&rect, lpRect, sizeof(rect)))) {
        RECT client = client_size(window);
        RECT added = lpRect == NULL ? client : gui_rect_intersect(rect, client);

        /* Children are part of the area unless the window clips them out. */
        gui_lock();
        user32_invalidate_client(window, to_screen(window, added), bErase != FALSE,
                                 (window->style & WS_CLIPCHILDREN) == 0);
        gui_unlock();

        invalidated = TRUE;
        user32_queue_changed(window->owner_tid);
    }

    gui_gateway_leave(&call);

    return invalidated;
}

/* What a rectangle given in a window's client, or the whole client, covers of the screen. */
static bool client_area(const GuiWindow *window, const RECT *lpRect, RECT *area_out)
{
    RECT rect = client_size(window);

    if (lpRect != NULL && !process_copy_in(&rect, lpRect, sizeof(rect))) {
        return false;
    }

    *area_out = to_screen(window, rect);

    return true;
}

/*
 * InvalidateRgn and ValidateRgn: what InvalidateRect and ValidateRect do,
 * once for each rectangle of the region (client coordinates), which owes
 * or validates exactly the region; with no region, the whole client.
 * Children are part of the area unless the window clips them out.
 */
static BOOL change_by_region(DWORD hWnd, DWORD hRgn, bool invalidate, bool erase)
{
    GuiWindow *window = user32_window(hWnd);
    const GuiRgn *rgn = user32_region(user32_region_object(hRgn));
    RECT whole;

    if (window == NULL || (hRgn != 0 && rgn == NULL)) {
        return FALSE;
    }

    whole = client_size(window);

    bool children = (window->style & WS_CLIPCHILDREN) == 0;
    uint32_t count = rgn != NULL ? rgn->count : 1U;
    uint32_t owner = window->owner_tid;

    gui_lock();
    for (uint32_t index = 0; index < count; index++) {
        RECT area = to_screen(window, gui_rect_intersect(rgn != NULL ? rgn->rects[index] : whole,
                                                         client_size(window)));

        if (invalidate) {
            user32_invalidate_client(window, area, erase, children);
        } else {
            user32_validate(window, area, children);
        }
    }
    gui_unlock();
    if (invalidate) {
        user32_queue_changed(owner);
    }

    return TRUE;
}

BOOL WINAPI u32_InvalidateRgn(DWORD hWnd, DWORD hRgn, BOOL bErase)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpInvalidate);

    BOOL done = change_by_region(hWnd, hRgn, true, bErase != FALSE);

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI u32_ValidateRgn(DWORD hWnd, DWORD hRgn)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpInvalidate);

    BOOL done = change_by_region(hWnd, hRgn, false, false);

    gui_gateway_leave(&call);

    return done;
}

/*
 * The update region exactly, in client coordinates, into a region object,
 * and its type: NULLREGION once nothing is owed (Q36RGN update after). With
 * @p bErase a background still owed is erased first (PROVISIONAL: Q36RGN
 * asked only without).
 */
LONG WINAPI u32_GetUpdateRgn(DWORD hWnd, DWORD hRgn, BOOL bErase)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpRedrawWindow);

    GuiWindow *window = user32_window(hWnd);
    uint32_t target = user32_region_object(hRgn);

    if (window != NULL && bErase != FALSE && window->update_erase &&
        window->owner_tid == call.context.tid) {
        (void) user32_erase(&call, hWnd);
        window = user32_window(hWnd);
    }
    if (window != NULL && target != 0) {
        uint32_t update = user32_update_copy(window);
        const GuiRgn *rgn = user32_region(update);

        if (rgn != NULL && user32_region_copy_rgn(target, rgn)) {
            answer = (LONG) gui_rgn_type(rgn);
        }
        user32_region_free(update);
    }

    gui_gateway_leave(&call);

    return answer;
}

/* Children are part of what a window's area holds unless the window clips them out. */
BOOL WINAPI u32_ValidateRect(DWORD hWnd, const RECT *lpRect)
{
    GuiCall call;
    RECT area;
    BOOL validated = FALSE;

    gui_gateway_enter(&call, GuiOpInvalidate);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && client_area(window, lpRect, &area)) {
        gui_lock();
        user32_validate(window, area, (window->style & WS_CLIPCHILDREN) == 0);
        gui_unlock();
        validated = TRUE;
    }

    gui_gateway_leave(&call);

    return validated;
}

/* A family's frames owed are forgotten, with RDW_NOFRAME (Q30DRAW, rdw_noframe). */
static void forget_frames(GuiWindow *window, RECT area, bool children)
{
    GuiWindows *windows = &user32_desktop()->windows;

    window->frame_whole = false;
    window->frame_dirty = false;
    for (uint32_t depth = 0; children; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        if (!gui_rect_is_empty(gui_rect_intersect(area, child->window))) {
            forget_frames(child, area, true);
        }
    }
}

/*
 * A paint asked for with nothing to paint, RDW_INTERNALPAINT, goes to the
 * children with the window, as RDW_NOINTERNALPAINT's taking it back does
 * (Q30DRAW, rdw_internal).
 */
static void set_internal_paint(GuiWindow *window, bool wanted, bool children)
{
    GuiWindows *windows = &user32_desktop()->windows;

    window->internal_paint = wanted;
    for (uint32_t depth = 0; children; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        if (child->visible) {
            set_internal_paint(child, wanted, true);
        }
    }
}

/*
 * Every window of a family invalidated or validated as RedrawWindow's flags
 * ask. RDW_NOERASE takes back an erase owed only along with RDW_VALIDATE:
 * alone it leaves one owed (Q30DRAW, rdw_noerase).
 */
static void redraw_family(GuiWindow *window, RECT area, uint32_t flags, bool children)
{
    if ((flags & RDW_INVALIDATE) != 0) {
        /*
         * Only RDW_FRAME owes the window its frame, even one with none whose
         * whole client is asked for: COMCTL32's tab controls and headers
         * redraw so and are sent no WM_NCPAINT (Q50CCC tc_multi, hd_drag).
         */
        user32_invalidate_client(window, area, (flags & RDW_ERASE) != 0, children);
        if ((flags & RDW_FRAME) != 0) {
            window->frame_whole = true;
        }
    }
    if ((flags & RDW_INTERNALPAINT) != 0) {
        set_internal_paint(window, true, children);
    }
    if ((flags & RDW_VALIDATE) != 0) {
        user32_validate(window, area, children);
        if ((flags & RDW_NOFRAME) != 0) {
            forget_frames(window, area, children);
        }
        if ((flags & RDW_NOERASE) != 0) {
            window->update_erase = false;
        }
    }
    if ((flags & RDW_NOINTERNALPAINT) != 0) {
        set_internal_paint(window, false, children);
    }
}

/*
 * The desktop's RDW_ALLCHILDREN invalidates every window there, frames and
 * all, and paints none of them now: each is painted from its own WM_PAINT
 * (Q30DRAW, rdw_desktop).
 */
void user32_redraw_every_window(RECT area, bool erase)
{
    GuiWindows *windows = &user32_desktop()->windows;

    gui_lock();
    for (uint32_t depth = 0;; depth++) {
        GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        if (!window->visible || gui_rect_is_empty(gui_rect_intersect(area, window->window))) {
            continue;
        }
        if (gui_rect_equal(gui_rect_intersect(area, window->window), window->window)) {
            window->frame_whole = true;
        } else {
            window->frame_dirty = true;
            window->frame_area = gui_rect_union(window->frame_area, area);
        }
        user32_invalidate(window, area, erase, true);
        user32_queue_changed(window->owner_tid);
    }
    gui_unlock();
}

/*
 * The parts that change what is owed work on any thread's window, whose
 * owner is woken; the ones that paint now, RDW_ERASENOW and RDW_UPDATENOW,
 * reach only the caller's own, as nothing is sent to another thread. There
 * are no regions, so one given answers FALSE (PROVISIONAL). With no window,
 * the desktop is drawn again where no window is, and with RDW_ALLCHILDREN
 * every top-level window too.
 */
BOOL WINAPI u32_RedrawWindow(DWORD hWnd, const RECT *lprcUpdate, DWORD hrgnUpdate, DWORD flags)
{
    GuiCall call;
    BOOL redrawn = FALSE;

    gui_gateway_enter(&call, GuiOpRedrawWindow);

    GuiWindow *window = hWnd == 0 || hWnd == USER32_DESKTOP_WINDOW ? NULL : user32_window(hWnd);
    const GuiRgn *rgn = user32_region(user32_region_object(hrgnUpdate));
    RECT area;

    /* A region is the screen's only for a window (PROVISIONAL: the desktop's is refused). */
    if (hrgnUpdate != 0 && (window == NULL || rgn == NULL)) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    if (window == NULL && (hWnd == 0 || hWnd == USER32_DESKTOP_WINDOW)) {
        RECT screen = gui_screen_rect();

        if (lprcUpdate == NULL || process_copy_in(&screen, lprcUpdate, sizeof(screen))) {
            if ((flags & RDW_INVALIDATE) != 0) {
                user32_paint_desktop(screen);
            }
            if ((flags & RDW_ALLCHILDREN) != 0 && (flags & RDW_INVALIDATE) != 0) {
                user32_redraw_every_window(screen, (flags & RDW_ERASE) != 0);
            }
            redrawn = TRUE;
        }
    } else if (window != NULL && client_area(window, lprcUpdate, &area)) {
        bool children = (flags & RDW_ALLCHILDREN) != 0 ||
                        ((flags & RDW_NOCHILDREN) == 0 && (window->style & WS_CLIPCHILDREN) == 0);
        uint32_t owner = window->owner_tid;

        gui_lock();
        if (rgn != NULL) {
            /* Rectangle by rectangle, which owes or validates exactly the region. */
            for (uint32_t index = 0; index < rgn->count; index++) {
                redraw_family(window, to_screen(window, rgn->rects[index]), flags, children);
            }
        } else {
            redraw_family(window, area, flags, children);
        }
        gui_unlock();
        user32_queue_changed(owner);

        /*
         * RDW_UPDATENOW's paint erases from its own BeginPaint, after the
         * WM_PAINT is sent (Q30DRAW, rdw_updatenow); RDW_ERASENOW alone draws
         * the frame and background now.
         */
        if (owner == call.context.tid && (flags & RDW_UPDATENOW) != 0) {
            user32_update_family(&call, hWnd);
        } else if (owner == call.context.tid && (flags & RDW_ERASENOW) != 0) {
            user32_repair_now(&call, hWnd);
        }
        redrawn = TRUE;
    }

    gui_gateway_leave(&call);

    return redrawn;
}

/*
 * Windows 95 answers with the rectangle's bottom rather than 1 (Q03PAINT).
 * Programs only test it for non-zero, and an empty client still answers 1 here
 * so that it reads as success.
 */
BOOL WINAPI u32_GetClientRect(DWORD hWnd, RECT *lpRect)
{
    GuiCall call;
    BOOL result = FALSE;

    gui_gateway_enter(&call, GuiOpGetClientRect);

    const GuiWindow *window = user32_window(hWnd);

    /* The desktop window's client is the screen (ADR-405; PROVISIONAL, as GetWindowRect's). */
    if (window != NULL || hWnd == USER32_DESKTOP_WINDOW) {
        RECT client = window != NULL ? client_size(window) : gui_screen_rect();

        if (process_copy_out(lpRect, &client, sizeof(client))) {
            result = client.bottom != 0 ? client.bottom : TRUE;
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * A DC over a window's whole client, another thread's or another program's
 * too (Q113ODC, Q100VLCK odc), or with NULL the screen's, which reaches over
 * every window (Q06METR, Q10CHILD and Q12BUTN read pixels through it). The
 * desktop window's DC is the screen's, as a program that asks the screen's
 * capabilities through GetDC(GetDesktopWindow()) needs it (WinMine's colour).
 * Its clip is the whole screen here, and a complex region on Windows 95
 * (Q100VLCK odc: PROVISIONAL).
 */
uint32_t user32_screen_dc(const GuiCall *call)
{
    GfxSurface *surface = user32_surface();
    GuiDc *dc = surface != NULL ? gui_dc_create(&user32_desktop()->dcs, call->context.pid, 0, 0, 0,
                                                screen_rect(surface))
                                : NULL;

    return dc != NULL ? dc->hdc : 0;
}

DWORD WINAPI u32_GetDC(DWORD hWnd)
{
    GuiCall call;
    DWORD hdc = 0;

    gui_gateway_enter(&call, GuiOpGetDC);

    if (hWnd != 0 && hWnd != USER32_DESKTOP_WINDOW) {
        hdc = user32_window_dc(&call, hWnd);
    } else {
        hdc = user32_screen_dc(&call);
    }

    gui_gateway_leave(&call);

    return hdc;
}

/*
 * A DC over the whole window, frame and caption included, with (0, 0) at its
 * top left; any window, as for GetDC. The desktop window's is the screen's
 * (Q100VLCK odc), and so is NULL's (PROVISIONAL).
 */
DWORD WINAPI u32_GetWindowDC(DWORD hWnd)
{
    GuiCall call;
    DWORD hdc = 0;

    gui_gateway_enter(&call, GuiOpGetDC);

    const GuiWindow *window = user32_window(hWnd);

    if (hWnd == 0 || hWnd == USER32_DESKTOP_WINDOW) {
        hdc = user32_screen_dc(&call);
    } else if (window != NULL) {
        const GuiDc *dc = whole_dc(&call, window, GuiDcWindow, 0);

        hdc = dc != NULL ? dc->hdc : 0;
    }

    gui_gateway_leave(&call);

    return hdc;
}

#define DCX_WINDOW 0x00000001U
#define DCX_CACHE 0x00000002U
#define DCX_CLIPCHILDREN 0x00000008U
#define DCX_CLIPSIBLINGS 0x00000010U
#define DCX_PARENTCLIP 0x00000020U
#define DCX_EXCLUDERGN 0x00000040U
#define DCX_INTERSECTRGN 0x00000080U
#define DCX_LOCKWINDOWUPDATE 0x00000400U

_Static_assert(DCX_CLIPCHILDREN == GUI_VISIBLE_CHILDREN && DCX_CLIPSIBLINGS == GUI_VISIBLE_SIBLINGS,
               "GetDCEx's clipping flags are the visible region's");

/* Farther than any screen reaches, each way. */
#define DC_EX_REACH 0x4000

/*
 * The window system's clip of a GetDCEx DC: the region given, in screen
 * coordinates, moved into the DC's device coordinates, or everything less
 * it, since what the DC covers may move and grow. The region is the system's
 * from then on, as GetDCEx takes it, and it goes at once (PROVISIONAL: when
 * Windows 95 deletes it was not measured).
 */
static uint32_t dc_ex_region(const GuiCall *call, const GuiDc *dc, DWORD hrgnClip, bool exclude)
{
    const GuiRgn *given = user32_region(user32_region_object(hrgnClip));
    uint32_t region = given != NULL ? user32_region_new() : 0U;
    RECT everywhere = {-DC_EX_REACH, -DC_EX_REACH, DC_EX_REACH, DC_EX_REACH};
    bool made = false;

    if (region != 0 && user32_region_copy_rgn(region, given)) {
        user32_region_offset(region, -dc->origin_x, -dc->origin_y);
        made = !exclude;
        if (exclude) {
            uint32_t cover = user32_region_new();

            made = cover != 0 && user32_region_set_rect(cover, everywhere) &&
                   user32_region_combine(cover, cover, region, GUI_RGN_DIFF) &&
                   user32_region_combine(region, cover, cover, GUI_RGN_COPY);
            user32_region_free(cover);
        }
    }
    if (!made) {
        user32_region_free(region);
        region = 0;
    }
    if (given != NULL) {
        uint32_t deleting = call->context.pid;

        gui_gdi_delete(&user32_desktop()->gdi, hrgnClip, false, user32_gdi_freed, &deleting);
    }

    return region;
}

/*
 * GetDCEx (Q36RGN dcex). Without DCX_CACHE and DCX_PARENTCLIP it answers the
 * DC that the window or its class keeps, and none where neither keeps one,
 * even with DCX_WINDOW alone. What clips a new DC is its flags, not the
 * window's styles: DCX_CLIPCHILDREN, DCX_CLIPSIBLINGS, and DCX_PARENTCLIP,
 * which gives the parent's whole client seen from the child. DCX_INTERSECTRGN
 * and DCX_EXCLUDERGN take a region in screen coordinates, which limits a kept
 * DC even once it is given back. DCX_LOCKWINDOWUPDATE draws whatever window is
 * locked; the other update flags changed nothing measured and are not read
 * (PROVISIONAL). Any window, as for GetDC; the desktop's is the screen's DC
 * (Q98REG desklock: COMCTL32's drag image draws there).
 */
DWORD WINAPI u32_GetDCEx(DWORD hWnd, DWORD hrgnClip, DWORD flags)
{
    GuiCall call;
    DWORD hdc = 0;

    gui_gateway_enter(&call, GuiOpGetDC);

    GuiWindow *window = user32_window(hWnd);
    GfxSurface *surface = user32_surface();

    if ((flags & DCX_CACHE) != 0 && hWnd == USER32_DESKTOP_WINDOW && surface != NULL) {
        GuiDc *dc =
            gui_dc_create(&user32_desktop()->dcs, call.context.pid, 0, 0, 0, screen_rect(surface));

        if (dc != NULL) {
            dc->lock_proof = (flags & DCX_LOCKWINDOWUPDATE) != 0;
            hdc = dc->hdc;
        }
    } else if (window != NULL) {
        bool exclude = (flags & DCX_EXCLUDERGN) != 0;
        GuiDc *dc;

        if ((flags & (DCX_CACHE | DCX_PARENTCLIP)) == 0) {
            dc = kept_dc(&call, window);
        } else {
            dc = whole_dc(&call, window, (flags & DCX_WINDOW) != 0 ? GuiDcWindow : GuiDcClient,
                          (flags & DCX_PARENTCLIP) != 0 ? window->parent : 0U);
            if (dc != NULL) {
                dc->visible_flags =
                    GUI_VISIBLE_EXPLICIT | (flags & (DCX_CLIPCHILDREN | DCX_CLIPSIBLINGS));
                dc->lock_proof = (flags & DCX_LOCKWINDOWUPDATE) != 0;
            }
        }
        if (dc != NULL && (exclude || (flags & DCX_INTERSECTRGN) != 0) && hrgnClip != 0) {
            user32_region_free(dc->meta_region);
            dc->meta_region = dc_ex_region(&call, dc, hrgnClip, exclude);
        }
        hdc = dc != NULL ? dc->hdc : 0;
    }

    gui_gateway_leave(&call);

    return hdc;
}

/*
 * One lock for the desktop (Q98REG lk, lkt): a window, or the desktop
 * itself, is locked when nothing is, by the calling thread, which alone
 * unlocks it with NULL; a second lock, a handle naming nothing, and an
 * unlock with nothing locked or from another thread answer FALSE. The last
 * error is left alone.
 */
BOOL WINAPI u32_LockWindowUpdate(DWORD hWndLock)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpInvalidate);

    User32Desktop *desktop = user32_desktop();

    if (hWndLock == 0) {
        if (desktop->lock_hwnd != 0 && desktop->lock_tid == call.context.tid) {
            lock_release();
            answer = TRUE;
        }
    } else if (desktop->lock_hwnd == 0 &&
               (hWndLock == USER32_DESKTOP_WINDOW || user32_window(hWndLock) != NULL)) {
        desktop->lock_hwnd = hWndLock;
        desktop->lock_tid = call.context.tid;
        desktop->lock_pid = call.context.pid;
        desktop->lock_spots = user32_region_new();
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A window's DC is given back by any thread of the program, and with NULL for
 * the window (Q113ODC other, wrong_window), or any window's handle. A handle
 * that names no window, and a DC the window system did not hand out, a memory
 * DC or CreateDCA's, answer 0 (PROVISIONAL); a gone window's own DC goes all
 * the same, since here it outlived the window. Windows 95 would take another
 * program's DC back too (PROVISIONAL: refused here). A DC that its window or
 * its class keeps stays, and the answer is 1 each time.
 */
LONG WINAPI u32_ReleaseDC(DWORD hWnd, DWORD hDC)
{
    GuiCall call;
    LONG released = 0;

    gui_gateway_enter(&call, GuiOpReleaseDC);

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hDC);
    bool named = hWnd == 0 || hWnd == USER32_DESKTOP_WINDOW || user32_window(hWnd) != NULL;

    if (dc != NULL && (named || dc->hwnd == hWnd) && dc->owner_pid == call.context.pid &&
        !dc->memory && !dc->information && !dc->created) {
        if (!dc->kept) {
            gui_dc_free(&user32_desktop()->dcs, hDC);
        }
        released = named ? 1 : 0;
    }

    gui_gateway_leave(&call);

    return released;
}
