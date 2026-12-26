/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_font.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_menu_cascade.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "system_sounds.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * The menu loop (ADR-106): a menu bar pressed with the mouse, or a popup
 * menu from TrackPopupMenuEx. Like the move loop it holds the capture and
 * reads the system's queue itself, blocking while it is empty, and hands no
 * input out while it runs; unlike it, it reads the keyboard's records in
 * their turn too, and leaves a press outside the menu in the queue for the
 * window it lands on (Q20MENU, menu_outside). Each time the queue runs dry
 * the owner is sent WM_ENTERIDLE, naming the popup open, if any. What the
 * program posts is dispatched while it runs, before its input (Q41MDIB,
 * remax), and its timers still come due, after it, as Windows 95's do
 * (Q48CCA, status_menu: the probe's steps go on inside it).
 *
 * A popup opens in a window of class #32768 (menu_window.c), which the
 * loop draws itself as it changes. It keeps what was under it and puts it
 * back when it goes, as Windows 95's menu class, which saves the bits under
 * it, does: the windows under a menu are not asked to paint when it closes
 * (Q20MENU), but for what they drew there meanwhile (Q41MDIB, btn_close).
 */

#define WM_INITMENU 0x0116U
#define WM_INITMENUPOPUP 0x0117U
#define WM_MENUSELECT 0x011FU
#define WM_ENTERMENULOOP 0x0211U
#define WM_EXITMENULOOP 0x0212U
#define WM_NEXTMENU 0x0213U

/* What WM_MENUCHAR's answer asks for in its high word. */
#define MNC_IGNORE 0U
#define MNC_CLOSE 1U
#define MNC_EXECUTE 2U
#define MNC_SELECT 3U

#define MSGF_MENU 2U

/* MessageBeep's default sound. */
#define MB_OK 0U

#define MENU_CLOSED 0xFFFFU

/* The bar position before a menu bar's first item: the system menu's icon. */
#define SYSTEM_POSITION 0xFFFFFFFEU

#define SC_CLOSE 0xF060U
#define SC_RESTORE 0xF120U

#define TPM_CENTERALIGN 0x0004U
#define TPM_RIGHTALIGN 0x0008U
#define TPM_VCENTERALIGN 0x0010U
#define TPM_BOTTOMALIGN 0x0020U
#define TPM_RIGHTBUTTON 0x0002U
#define TPM_RETURNCMD 0x0100U
#define TPM_VERTICAL 0x0040U

/* TPMPARAMS: its size, then the rectangle a popup keeps clear of. */
typedef struct
{
    uint32_t cbSize;
    RECT rcExclude;
} TPMPARAMS;

/*
 * What the open levels keep of what is under them on the screen, one after
 * another, a screen's worth in all: a level that does not fit repaints what
 * it covered. One that runs off the screen keeps what it covers of it, and
 * nothing under it is repainted when it closes (Q82MDRW long). The pixels are taken from physical
 * memory once, at boot, rather than kept in the kernel's image, which has
 * to end below 4 MiB.
 */
#define MENU_SAVED_PIXELS ((uint32_t) GUI_SCREEN_BOOT_WIDTH * (uint32_t) GUI_SCREEN_BOOT_HEIGHT)

static uint32_t *saved_pixels;

/*
 * The windows of the levels that keep pixels, where they are, and the box of
 * what windows under them drew since: that is painted again, not put back.
 */
static struct
{
    uint32_t hwnd;
    RECT rect;
    RECT stale;
    /* The 256-colour picture whose bytes are kept with them, or 0. */
    uint32_t picture;
} keepers[GUI_MENU_DEPTH];

/*
 * What a level's owner-drawn items still wait for from their owner: to be
 * drawn at all, or, drawn once a deeper level had opened, only for the strip
 * that one covers, which it keeps as it was before.
 */
typedef enum
{
    ItemsDrawn,
    ItemsUnderLevel,
    ItemsUndrawn
} items_owed_t;

/* A level under the one open, kept as it was while a deeper one is open. */
typedef struct MenuLevel
{
    uint32_t popup;
    uint32_t popup_window;
    RECT popup_rect;
    uint32_t selected;
    bool saved;
    uint32_t save_at;
    items_owed_t items_owed;
    bool system_open;
    /* The item whose menu is the next level; the pointer may have selected another since. */
    uint32_t opener;
} MenuLevel;

typedef enum
{
    MenuGoOn,
    MenuCancelled,
    MenuChosen
} menu_outcome_t;

/*
 * What waits on the resting pointer, the level it is about and the tick it
 * happens at. The selected item's menu opens, and the levels above the
 * pointer's close, each on a delay of its own: going back to the item that
 * opened them stops no close, and its menu opens again after it (Q96HOVX,
 * hs 12 and 13; Q100MHOV).
 */
typedef struct
{
    bool waits;
    uint32_t level;
    uint32_t due;
} HoverWait;

/*
 * The delay, in steps of the 55 ms grid timers fire on (ADR-199): a level
 * opens 8 steps after its item is selected and closes 8 after the pointer
 * leaves its item, and a pass of 110 ms opens nothing (82D:86-92).
 */
#define HOVER_STEPS 8U

typedef struct MenuLoop
{
    const GuiCall *call;
    uint32_t owner;
    /* The menu bar and its item open, or 0 and GUI_MENU_NO_POSITION for a popup menu alone. */
    uint32_t bar;
    uint32_t bar_item;
    /* The popup menu open, its window and where it is, and its item selected. */
    uint32_t popup;
    uint32_t popup_window;
    RECT popup_rect;
    uint32_t selected;
    bool saved;
    /* The loop ended on a press outside the menu, left for the window it lands on. */
    bool left_press;
    /* The right button works the menu as the left does (TPM_RIGHTBUTTON). */
    bool right_button;
    /* The system menu opened from a taskbar's button (0x0313). */
    bool from_task;
    /*
     * A menu of the window system's own, a text box's: its owner hears of
     * no loop and no menu, only of selections, and what it covered is
     * repainted rather than kept (Q26RBTN, edit_copy).
     */
    bool quiet;
    /* Where the pointer was when the loop last looked. */
    int32_t pointer_x;
    int32_t pointer_y;
    /* The owner is told the loop is idle before the next record is read. */
    bool idle_now;
    /* A press on what opened the menu, not a double click's second, closes it as it is let go. */
    bool toggling;
    /* A button went down in the menu, or to open it, and has not been let go. */
    bool pressed;
    uint16_t chosen;
    /*
     * The system menu's outer menu, when the loop may show it, whether the
     * loop made it for itself, whether its popup is the one open, and
     * whether the item chosen was one of its own.
     */
    uint32_t system;
    bool system_made;
    bool system_open;
    bool chosen_system;
    /* A press ended the loop and its release, queued behind it, is the loop's too. */
    bool drop_release;
    /* What the open popup's owner-drawn items still wait for. */
    items_owed_t items_owed;
    /* Where the open level's pixels are kept, and where the next level's would go. */
    uint32_t save_at;
    uint32_t save_next;
    /* The levels under the open one, from the first, and how many there are. */
    MenuLevel under[GUI_MENU_DEPTH];
    uint32_t depth;
    /* A level opened to the left, so the levels under it go left too (82:560). */
    bool leftward;
    /* A level deeper than the first has opened since the loop began. */
    bool deeper_opened;
    /* The menu of the item the pointer rests on, and the levels it left. */
    HoverWait opening;
    HoverWait closing;
} MenuLoop;

/* The command chosen reaches the owner as a posted WM_COMMAND, after the loop (Q20MENU). */
static void post_command(const GuiCall *call, uint32_t hwnd, uint16_t command)
{
    MSG message;

    memset(&message, 0, sizeof(message));
    message.hwnd = hwnd;
    message.message = WM_COMMAND;
    message.wParam = command;
    (void) user32_post(call, &message);
}

/* A system menu's choice reaches the owner as a posted WM_SYSCOMMAND, as a command does (Q27KMENU).
 */
static void post_system_command(const GuiCall *call, uint32_t hwnd, uint16_t command)
{
    MSG message;

    memset(&message, 0, sizeof(message));
    message.hwnd = hwnd;
    message.message = WM_SYSCOMMAND;
    message.wParam = command;
    (void) user32_post(call, &message);
}

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFU) | (high << 16);
}

static GuiMenus *menus(void)
{
    return &user32_desktop()->menus;
}

static uint32_t system_popup(const MenuLoop *loop)
{
    return loop->system != 0 ? gui_menu_submenu(menus(), loop->system, 0) : 0;
}

/*
 * The window's own copy of the system menu, or a fresh one made for this
 * loop alone: a window that never asked for its copy is shown Windows 95's
 * shared one (Q27KMENU, nomenu), whose states nobody keeps.
 */
static void take_system_menu(MenuLoop *loop)
{
    const GuiWindow *window = user32_window(loop->owner);

    if (window == NULL || (window->style & WS_SYSMENU) == 0) {
        return;
    }
    if (window->system_menu != 0) {
        loop->system = window->system_menu;
        return;
    }
    loop->system = gui_menu_system_create(menus(), window->owner_pid,
                                          (window->ex_style & WS_EX_MDICHILD) != 0);
    loop->system_made = loop->system != 0;
}

static void drop_system_menu(MenuLoop *loop)
{
    if (loop->system_made) {
        (void) gui_menu_destroy(menus(), loop->system);
    }
    loop->system = 0;
    loop->system_made = false;
}

/* The system menu's states follow the window each time it opens (Q27KMENU, max_open). */
static void ready_system_popup(uint32_t popup, uint32_t hwnd, bool from_task)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    GuiMenuSystemState state = {
        .maximized = (window->style & WS_MAXIMIZE) != 0,
        .minimized = (window->style & WS_MINIMIZE) != 0,
        .sizable = (window->style & WS_THICKFRAME) != 0,
        .minimize_box = (window->style & WS_MINIMIZEBOX) != 0,
        .maximize_box = (window->style & WS_MAXIMIZEBOX) != 0,
        .from_task = from_task,
    };

    gui_menu_system_ready(menus(), popup, state);
}

static void ready_system_menu(const MenuLoop *loop)
{
    ready_system_popup(system_popup(loop), loop->owner, loop->from_task);
}

/* Whether the menu is a minimized window's: its icon stands for the bar, and is told of nothing. */
static bool of_icon(const MenuLoop *loop)
{
    const GuiWindow *window = user32_window(loop->owner);

    return window != NULL && (window->style & WS_MINIMIZE) != 0;
}

/*
 * The item selected in an open menu reads MF_HILITE in GetMenuState, and only
 * it (Q27KMENU), and so does the bar's. The mark is taken from the place
 * @p from: an item put in front of the marked one meanwhile leaves it marked
 * (Q41MDIB, bar: File, once a child was maximized with File's menu open).
 */
static void mark_hilite(uint32_t handle, uint32_t from, uint32_t to)
{
    GuiMenu *menu = gui_menu_find(menus(), handle);

    if (menu != NULL && from < menu->count) {
        menu->items[from].flags &= ~GUI_MF_HILITE;
    }
    if (menu != NULL && to < menu->count) {
        menu->items[to].flags |= GUI_MF_HILITE;
    }
}

static GfxFace menu_face(void)
{
    return gui_font_interface_face(GuiFontMenu);
}

static RECT bar_rect(const MenuLoop *loop)
{
    const GuiWindow *window = user32_window(loop->owner);

    return window != NULL ? user32_menu_bar_rect(window) : (RECT) {0, 0, 0, 0};
}

static bool bar_byte_aligned(const MenuLoop *loop)
{
    const GuiWindow *window = user32_window(loop->owner);

    return window != NULL && (window->class_style & CS_BYTEALIGNCLIENT) != 0;
}

static void highlight_bar(const MenuLoop *loop, uint32_t position)
{
    GuiWindow *window = user32_window(loop->owner);

    if (window == NULL || loop->bar == 0) {
        return;
    }

    uint32_t before =
        window->menu_highlight != 0 ? window->menu_highlight - 1 : GUI_MENU_NO_POSITION;

    window->menu_highlight = position != GUI_MENU_NO_POSITION ? position + 1 : 0;
    if (before != position) {
        user32_paint_menu_bar(loop->call, loop->owner, before, position);
    }
}

bool user32_menu_track_init(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, MENU_SAVED_PIXELS * 4U, PHYS_FRAME_SIZE, &range) !=
        PhysOk) {
        return false;
    }
    saved_pixels = phys_to_virt(range.base);

    return true;
}

/*
 * Save what a level covers, or restore it but for @p stale, row by row, from
 * @p at in the saved pixels. The picture under it is put back whole.
 */
static void keep_pixels(uint32_t hwnd, RECT rect, bool restore, uint32_t at, RECT stale,
                        uint32_t *picture)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;

    if (surface == NULL) {
        return;
    }

    RECT screen = {0, 0, (int32_t) surface->width, (int32_t) surface->height};
    RECT kept = gui_rect_intersect(rect, screen);
    uint32_t stride = (uint32_t) (kept.right - kept.left);

    gui_region_init(&area, kept);
    if (!gui_rect_is_empty(stale)) {
        gui_region_subtract(&area, stale);
    }
    user32_draw_begin(&area);
    for (uint32_t piece = 0; piece < area.count; piece++) {
        RECT part = area.rects[piece];

        for (int32_t y = part.top; y < part.bottom; y++) {
            uint32_t *row = gfx_surface_row(surface, (uint32_t) y);
            uint32_t *copy = &saved_pixels[at + (uint32_t) (y - kept.top) * stride];

            for (int32_t x = part.left; x < part.right; x++) {
                if (restore) {
                    row[x] = copy[x - kept.left];
                } else {
                    copy[x - kept.left] = row[x];
                }
            }
        }
    }
    user32_draw_end();
    if (restore) {
        user32_picture_put(*picture, kept, kept, &saved_pixels[at], (int32_t) stride);
    } else {
        *picture = user32_picture_keep(hwnd, kept, &saved_pixels[at], (int32_t) stride);
    }
}

/* A level's window keeps pixels from now on; @return false when no more can. */
static bool keeper_add(uint32_t hwnd, RECT rect)
{
    for (uint32_t index = 0; index < GUI_MENU_DEPTH; index++) {
        if (keepers[index].hwnd == 0) {
            keepers[index].hwnd = hwnd;
            keepers[index].rect = rect;
            keepers[index].stale = (RECT) {0, 0, 0, 0};
            return true;
        }
    }

    return false;
}

/* Which picture the window's kept bytes are of; NULL when it keeps none. */
static uint32_t *keeper_picture(uint32_t hwnd)
{
    for (uint32_t index = 0; index < GUI_MENU_DEPTH; index++) {
        if (keepers[index].hwnd == hwnd) {
            return &keepers[index].picture;
        }
    }

    return NULL;
}

/* A level's window keeps none any more: what it kept that no longer holds. */
static RECT keeper_drop(uint32_t hwnd)
{
    for (uint32_t index = 0; index < GUI_MENU_DEPTH; index++) {
        if (keepers[index].hwnd == hwnd) {
            keepers[index].hwnd = 0;
            return keepers[index].stale;
        }
    }

    return (RECT) {0, 0, 0, 0};
}

void user32_menu_bits_touched(const GuiWindow *window, RECT area)
{
    for (uint32_t index = 0; index < GUI_MENU_DEPTH; index++) {
        const GuiWindow *keeper = user32_window(keepers[index].hwnd);

        if (keeper != NULL && user32_lies_under(window, keeper)) {
            keepers[index].stale =
                gui_rect_union(keepers[index].stale, gui_rect_intersect(area, keepers[index].rect));
        }
    }
}

/* The open popup, or the part of it @p area covers, drawn as it is. */
static void draw_popup_area(const MenuLoop *loop, RECT area)
{
    GfxSurface *surface = user32_surface();
    const GuiWindow *window = user32_window(loop->popup_window);
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);
    GuiRegion visible;

    if (surface == NULL || window == NULL || menu == NULL) {
        return;
    }

    user32_visible(window, area, &visible);
    user32_draw_begin(&visible);
    gui_paint_menu_popup(surface, &visible, loop->popup_rect, menu, loop->selected);
    user32_draw_end();
}

static void draw_popup(const MenuLoop *loop)
{
    draw_popup_area(loop, loop->popup_rect);
}

static const GuiMenuItem *popup_item(const MenuLoop *loop, uint32_t position);

/*
 * A popup's owner-drawn item drawn by the loop's owner, in a DC whose (0, 0)
 * is inside the popup's frame (Q39ODRAW menu_popup: rc=0,0,92,20).
 */
static void draw_popup_item(const MenuLoop *loop, uint32_t position, uint32_t action)
{
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);
    RECT inner = {loop->popup_rect.left + GUI_MENU_POPUP_BORDER,
                  loop->popup_rect.top + GUI_MENU_POPUP_BORDER,
                  loop->popup_rect.right - GUI_MENU_POPUP_BORDER,
                  loop->popup_rect.bottom - GUI_MENU_POPUP_BORDER};

    if (menu == NULL || position >= menu->count) {
        return;
    }

    User32MenuDraw draw = {
        .owner = loop->owner,
        .menu = loop->popup,
        .position = position,
        .hwnd = loop->popup_window,
        .origin = {inner.left, inner.top},
        .clip = inner,
        .rect = gui_menu_popup_item(menu, loop->popup_rect, position),
        .action = action,
        .selected = position == loop->selected,
    };

    user32_draw_menu_item(loop->call, &draw);

    /* The arrow goes over the owner's drawing (Q82MDRW, MN05). */
    const GuiMenuItem *item = popup_item(loop, position);
    const GuiWindow *window = user32_window(loop->popup_window);
    GfxSurface *surface = user32_surface();

    if (item != NULL && item->submenu != 0 && window != NULL && surface != NULL) {
        GuiRegion visible;

        user32_visible(window, draw.rect, &visible);
        user32_draw_begin(&visible);
        gui_paint_menu_item_arrow(surface, &visible, draw.rect, draw.selected);
        user32_draw_end();
    }
}

/*
 * One item drawn again, so that its owner-drawn neighbours keep what their
 * owner drew, and an owner-drawn one by its owner, told why by @p action: as
 * the selection changes, ODA_SELECT for the item left, then for the item
 * reached (Q39ODRAW menu_popup).
 */
static void redraw_popup_item(const MenuLoop *loop, uint32_t position, uint32_t action)
{
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

    if (menu == NULL || position >= menu->count) {
        return;
    }
    if (gui_menu_owner_drawn(&menu->items[position])) {
        draw_popup_item(loop, position, action);
        return;
    }
    draw_popup_area(loop, gui_menu_popup_item(menu, loop->popup_rect, position));
}

/* A popup's size, its owner-drawn items measured first, the first time it opens (Q82MDRW). */
static bool popup_size(MenuLoop *loop, uint32_t popup, int32_t *width_out, int32_t *height_out)
{
    user32_menu_measure(loop->call, loop->owner, popup, false);

    const GuiMenu *menu = gui_menu_find(menus(), popup);

    if (menu == NULL) {
        return false;
    }

    GfxFace face = menu_face();

    gui_menu_popup_size(menu, &face, width_out, height_out);

    return true;
}

/*
 * A level opened at @p rect, in its window: the system's for the first
 * level of a menu bar or of the system menu, one of its own for any other,
 * which the menu's window owns, or nothing for a popup menu alone's first
 * (Q82MENU lv2). It keeps what it covers on the screen when that fits
 * beside what the levels under it keep.
 */
static bool show_level(MenuLoop *loop, uint32_t popup, RECT rect)
{
    const GuiMenu *menu = gui_menu_find(menus(), popup);
    bool alone = loop->bar == 0 && loop->system == 0;
    bool first = loop->depth == 0;
    uint32_t hwnd =
        menu != NULL
            ? user32_menu_window_take(loop->call, alone && first ? 0 : loop->owner, first && !alone)
            : 0;

    if (hwnd == 0) {
        return false;
    }

    user32_menu_window_show(hwnd, rect, popup);

    RECT screen = gui_screen_rect();
    RECT kept = gui_rect_intersect(rect, screen);
    uint32_t size = (uint32_t) (kept.right - kept.left) * (uint32_t) (kept.bottom - kept.top);

    loop->popup = popup;
    loop->popup_window = hwnd;
    loop->popup_rect = rect;
    loop->selected = GUI_MENU_NO_POSITION;
    loop->save_at = loop->save_next;
    loop->saved = saved_pixels != NULL && !loop->quiet &&
                  loop->save_next + size <= MENU_SAVED_PIXELS && keeper_add(hwnd, rect);
    if (loop->saved) {
        keep_pixels(hwnd, rect, false, loop->save_at, (RECT) {0, 0, 0, 0}, keeper_picture(hwnd));
        loop->save_next += size;
    }
    draw_popup(loop);
    loop->items_owed = ItemsUndrawn;

    return true;
}

/*
 * A popup alone, or the system menu at a point: at the point, moved by the
 * TPM_ alignment flags, then off TPMPARAMS's rectangle and kept on the
 * screen (gui_menu_cascade_track).
 */
static bool open_popup(MenuLoop *loop, uint32_t popup, int32_t x, int32_t y, uint32_t align,
                       const RECT *exclude)
{
    int32_t width;
    int32_t height;

    if (!popup_size(loop, popup, &width, &height)) {
        return false;
    }

    if ((align & TPM_CENTERALIGN) != 0) {
        x -= width / 2;
    } else if ((align & TPM_RIGHTALIGN) != 0) {
        x -= width;
    }
    if ((align & TPM_VCENTERALIGN) != 0) {
        y -= height / 2;
    } else if ((align & TPM_BOTTOMALIGN) != 0) {
        y -= height;
    }

    RECT aligned = {x, y, x + width, y + height};
    RECT screen = gui_screen_rect();

    return show_level(
        loop, popup, gui_menu_cascade_track(aligned, exclude, (align & TPM_VERTICAL) != 0, screen));
}

static void close_popup(MenuLoop *loop)
{
    if (loop->popup_window == 0) {
        return;
    }

    RECT owed = loop->popup_rect;
    uint32_t picture = 0;

    if (loop->saved) {
        picture = *keeper_picture(loop->popup_window);
        owed = keeper_drop(loop->popup_window);
    }
    user32_menu_window_give_back(loop->popup_window);
    if (loop->saved) {
        keep_pixels(0, loop->popup_rect, true, loop->save_at, owed, &picture);
        loop->save_next = loop->save_at;
        if (!gui_rect_is_empty(owed)) {
            user32_share_screen(loop->call, owed);
        }
    } else {
        user32_uncover(loop->call, owed, 0);
    }
    mark_hilite(loop->popup, loop->selected, GUI_MENU_NO_POSITION);
    loop->system_open = false;
    loop->popup = 0;
    loop->popup_window = 0;
    loop->selected = GUI_MENU_NO_POSITION;
    loop->items_owed = ItemsDrawn;
}

static const GuiMenuItem *popup_item(const MenuLoop *loop, uint32_t position)
{
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

    return menu != NULL && position < menu->count ? &menu->items[position] : NULL;
}

/*
 * A popup's item selected: WM_MENUSELECT with its command, or its position
 * for a popup item, its own state and MF_HILITE, and MF_MOUSESELECT when
 * the mouse chose it (Q20MENU, menu_mouse and menu_grayed); MF_SYSMENU for
 * the system menu's items (Q27KMENU).
 */
/*
 * The owner told of the open level's selected item: a popup item by its
 * position, any other by its id, with the item's state and its type's bits,
 * MF_MENUBREAK among them (82:52; 82D:129, 446).
 */
static void tell_selected(const MenuLoop *loop, bool by_mouse)
{
    const GuiMenuItem *item = popup_item(loop, loop->selected);

    if (item == NULL) {
        return;
    }

    uint32_t state =
        item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED | GUI_MF_BITMAP | GUI_MF_CHECKED |
                       GUI_MF_POPUP | GUI_MF_MENUBARBREAK | GUI_MF_MENUBREAK | GUI_MF_OWNERDRAW);
    uint32_t which = (item->flags & GUI_MF_POPUP) != 0 ? loop->selected : item->id;

    state |= GUI_MF_HILITE | (by_mouse ? GUI_MF_MOUSESELECT : 0) |
             (loop->system_open ? GUI_MF_SYSMENU : 0);
    user32_send(loop->call, loop->owner, WM_MENUSELECT, pack(which, state), loop->popup, NULL);
}

static void select_item(MenuLoop *loop, uint32_t position, bool by_mouse)
{
    const GuiMenuItem *item = popup_item(loop, position);

    if (item == NULL || (item->flags & GUI_MF_SEPARATOR) != 0 || position == loop->selected) {
        return;
    }

    uint32_t before = loop->selected;

    loop->selected = position;
    user32_menu_window_select(loop->popup_window, position);
    mark_hilite(loop->popup, before, position);
    redraw_popup_item(loop, before, ODA_SELECT);
    redraw_popup_item(loop, position, ODA_SELECT);
    tell_selected(loop, by_mouse);
}

/* The open level put under the next, which opens with nothing selected. */
static void push_level(MenuLoop *loop)
{
    MenuLevel *level = &loop->under[loop->depth++];

    level->popup = loop->popup;
    level->popup_window = loop->popup_window;
    level->popup_rect = loop->popup_rect;
    level->selected = loop->selected;
    level->saved = loop->saved;
    level->save_at = loop->save_at;
    level->items_owed = loop->items_owed;
    level->system_open = loop->system_open;
    level->opener = loop->selected;
    loop->popup = 0;
    loop->popup_window = 0;
    loop->selected = GUI_MENU_NO_POSITION;
    loop->saved = false;
    loop->items_owed = ItemsDrawn;
    loop->system_open = false;
}

static void restore_level(MenuLoop *loop)
{
    const MenuLevel *level = &loop->under[--loop->depth];

    loop->popup = level->popup;
    loop->popup_window = level->popup_window;
    loop->popup_rect = level->popup_rect;
    loop->selected = level->selected;
    loop->saved = level->saved;
    loop->save_at = level->save_at;
    loop->items_owed = level->items_owed;
    loop->system_open = level->system_open;
    if (loop->depth == 0) {
        loop->leftward = false;
    }
}

/*
 * The open level closed, and its parent the open one again, its item, still
 * drawn selected, announced again: each level that closes does so
 * (82:104-108, 475-480). What the level covered of its parent came back as
 * it was when the level opened: where the pointer has selected another item
 * since, that one and the one it left are drawn again whole, an owner-drawn
 * one as a window's repaint asks for it (PROVISIONAL: not measured).
 */
static void close_level_by(MenuLoop *loop, bool announce, bool by_mouse)
{
    if (loop->depth == 0) {
        return;
    }

    uint32_t opener = loop->under[loop->depth - 1U].opener;

    close_popup(loop);
    restore_level(loop);
    if (loop->selected != opener) {
        redraw_popup_item(loop, opener, ODA_DRAWENTIRE);
        redraw_popup_item(loop, loop->selected, ODA_DRAWENTIRE);
    }
    if (announce) {
        tell_selected(loop, by_mouse);
    }
}

static void close_level(MenuLoop *loop, bool announce)
{
    close_level_by(loop, announce, false);
}

static void close_levels(MenuLoop *loop)
{
    while (loop->depth > 0) {
        close_level(loop, true);
    }
}

/* Every level gone, the first too, as the loop ends: none is announced or drawn again. */
static void drop_levels(MenuLoop *loop)
{
    while (loop->depth > 0) {
        close_popup(loop);
        restore_level(loop);
    }
    close_popup(loop);
}

static uint32_t step(const MenuLoop *loop, bool forward);

/*
 * The selected popup item's menu opened beside its level, told first with
 * WM_INITMENUPOPUP and the item's position (82:22), with its first item
 * selected when the keyboard opened it (82:60-64), or nothing when the
 * mouse did (82:372-375). A grayed item opens nothing.
 */
static bool open_submenu(MenuLoop *loop, bool keyboard)
{
    const GuiMenuItem *item = popup_item(loop, loop->selected);
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

    if (item == NULL || item->submenu == 0 ||
        (item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0 ||
        loop->depth + 1U >= GUI_MENU_DEPTH) {
        return false;
    }

    uint32_t submenu = item->submenu;
    uint32_t position = loop->selected;
    RECT parent = loop->popup_rect;
    RECT beside = gui_menu_popup_item(menu, parent, position);
    RECT screen = gui_screen_rect();
    int32_t width;
    int32_t height;

    user32_send(loop->call, loop->owner, WM_INITMENUPOPUP, submenu, pack(position, 0), NULL);
    if (!popup_size(loop, submenu, &width, &height)) {
        return false;
    }

    RECT rect = gui_menu_cascade_place(parent, beside, width, height, screen, &loop->leftward);

    push_level(loop);
    if (!show_level(loop, submenu, rect)) {
        restore_level(loop);
        return false;
    }
    loop->deeper_opened = true;
    if (keyboard) {
        select_item(loop, step(loop, true), false);
    }

    return true;
}

/*
 * The owner told of the bar's place selected: WM_MENUSELECT with an item's
 * position (Q20MENU, menu_keys), or its id when it is a command (Q41MDIB
 * btn_close: 0xF060), and the item's own state, MF_HILITE with it: one put in
 * the bar where the one selected was has none (btn_close: a maximized child's
 * picture, 0x8014). The system menu's place names its outer menu.
 */
static void tell_bar_item(const MenuLoop *loop, bool by_mouse)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
    uint32_t mouse = by_mouse ? GUI_MF_MOUSESELECT : 0;

    if (loop->bar_item == SYSTEM_POSITION) {
        user32_send(loop->call, loop->owner, WM_MENUSELECT,
                    pack(0, GUI_MF_SYSMENU | GUI_MF_HILITE | GUI_MF_POPUP | mouse), loop->system,
                    NULL);
    } else if (bar != NULL && loop->bar_item < bar->count) {
        const GuiMenuItem *item = &bar->items[loop->bar_item];
        uint32_t state = item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED | GUI_MF_POPUP |
                                        GUI_MF_OWNERDRAW | GUI_MF_BITMAP | GUI_MF_HILITE);

        user32_send(loop->call, loop->owner, WM_MENUSELECT,
                    pack(item->submenu != 0 ? loop->bar_item : item->id, state | mouse), loop->bar,
                    NULL);
    }
}

/*
 * A bar item selected, or the system menu's place, for which nothing on the
 * caption is drawn selected (Q27KMENU, escaped) and, on an icon, nothing is
 * told (Q41MDIB, icon_click).
 */
static void select_bar_item(MenuLoop *loop, uint32_t position, bool by_mouse)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
    uint32_t marked = position == SYSTEM_POSITION ? GUI_MENU_NO_POSITION : position;

    if (position != SYSTEM_POSITION && (bar == NULL || position >= bar->count)) {
        return;
    }

    mark_hilite(loop->bar, loop->bar_item, marked);
    loop->bar_item = position;
    highlight_bar(loop, marked);
    if (!of_icon(loop)) {
        tell_bar_item(loop, by_mouse);
    }
}

/*
 * The system menu, readied for the window, told as a system menu and opened
 * under the caption's left end, over any menu bar (Q27KMENU, system). An
 * icon's opens over the icon, or under it where there is no room, and leaves
 * it to be pressed again (Q41MDIB, icon_dbl; PROVISIONAL: its exact place).
 */
static void open_system_popup(MenuLoop *loop)
{
    const GuiWindow *window = user32_window(loop->owner);
    uint32_t popup = system_popup(loop);

    if (window == NULL || popup == 0) {
        return;
    }

    /* Over the line under the caption, as a bar's popups are over the bar's (Q27KMENU's pixels). */
    RECT below = gui_frame_client(window->style, window->ex_style, window->window);
    RECT icon = window->window;
    bool minimized = of_icon(loop);

    ready_system_menu(loop);
    user32_send(loop->call, loop->owner, WM_INITMENUPOPUP, popup, pack(0, TRUE), NULL);

    int32_t width = 0;
    int32_t height = 0;

    if (minimized && popup_size(loop, popup, &width, &height)) {
        int32_t top = icon.top >= height ? icon.top - height : icon.bottom;

        loop->system_open = open_popup(loop, popup, icon.left, top, 0, NULL);
    } else if (!minimized) {
        loop->system_open = open_popup(loop, popup, below.left, below.top - 1, 0, NULL);
    }
}

/* The bar item's popup, told first and opened under it. */
static void open_bar_popup(MenuLoop *loop)
{
    if (loop->bar_item == SYSTEM_POSITION) {
        open_system_popup(loop);
        return;
    }

    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
    uint32_t popup = gui_menu_submenu(menus(), loop->bar, loop->bar_item);

    if (bar == NULL || popup == 0) {
        return;
    }

    GfxFace face = menu_face();
    RECT item =
        gui_menu_bar_item(bar, bar_rect(loop), loop->bar_item, &face, bar_byte_aligned(loop));
    RECT screen = gui_screen_rect();
    int32_t width;
    int32_t height;

    /* A maximized MDI child's own system menu, behind its icon. */
    if (gui_menu_picture(&bar->items[loop->bar_item])) {
        ready_system_popup(popup, bar->items[loop->bar_item].data, false);
    }
    user32_send(loop->call, loop->owner, WM_INITMENUPOPUP, popup, pack(loop->bar_item, 0), NULL);
    if (popup_size(loop, popup, &width, &height)) {
        (void) show_level(loop, popup, gui_menu_cascade_drop(item, width, height, screen));
    }
}

/*
 * The open menu closed, each level announcing the item it hung from, the bar's
 * last, as the keyboard and the mouse alike leave a bar item for the next
 * (Q20MENU, menu_keys; Q41MDIB, btn_close).
 */
static void leave_popup(MenuLoop *loop, bool by_mouse)
{
    if (loop->popup == 0) {
        return;
    }
    while (loop->depth > 0) {
        close_level_by(loop, true, by_mouse);
    }
    close_popup(loop);
    tell_bar_item(loop, by_mouse);
}

/* The bar item the pointer comes to: its popup replaces the one open. */
static void move_to_bar_item(MenuLoop *loop, uint32_t position)
{
    leave_popup(loop, true);
    select_bar_item(loop, position, true);
    open_bar_popup(loop);
}

static bool holds(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/*
 * An item chosen: a command ends the loop with it; a grayed or disabled one
 * ends it with nothing from the keyboard (Q20MENU, menu_grayed), and a button
 * let go on it does nothing at all (PROVISIONAL); a popup item opens its menu,
 * its first item selected from the keyboard (82:60-64, 277-291).
 */
static menu_outcome_t choose(MenuLoop *loop, bool keyboard)
{
    const GuiMenuItem *item = popup_item(loop, loop->selected);

    if (item == NULL) {
        return MenuGoOn;
    }
    if ((item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0) {
        return keyboard ? MenuCancelled : MenuGoOn;
    }
    if (item->submenu != 0) {
        (void) open_submenu(loop, keyboard);
        return MenuGoOn;
    }

    loop->chosen = item->id;
    loop->chosen_system = loop->system_open;

    /*
     * The item chosen is drawn as no longer selected before the loop ends
     * (Q39ODRAW menu_popup: Enter's ODA_SELECT, then WM_CAPTURECHANGED).
     */
    uint32_t before = loop->selected;

    loop->selected = GUI_MENU_NO_POSITION;
    user32_menu_window_select(loop->popup_window, GUI_MENU_NO_POSITION);
    mark_hilite(loop->popup, before, GUI_MENU_NO_POSITION);
    redraw_popup_item(loop, before, ODA_SELECT);

    return MenuChosen;
}

/*
 * Whether a press on what the menu hangs from, the part of the owner @p hit
 * names, is the second of a double click, the press that opened the menu
 * being the first.
 */
static bool pressed_twice(const MenuLoop *loop, const GuiInputRecord *record, uint32_t hit)
{
    return gui_double_click(&user32_desktop()->double_click, WM_LBUTTONDOWN, loop->owner, hit,
                            record->time, record->x, record->y, gui_metric(GUI_SM_CXDOUBLECLK),
                            gui_metric(GUI_SM_CYDOUBLECLK));
}

/*
 * The mouse on the icon of a minimized window whose menu is open: the second
 * press of a double click restores it (Q41MDIB, icon_dbl), and another press
 * closes the menu as it is let go.
 */
static menu_outcome_t on_icon(MenuLoop *loop, const GuiInputRecord *record, bool release)
{
    const GuiMenu *popup = gui_menu_find(menus(), system_popup(loop));
    GuiMenuPlace place;

    if (record->message == WM_LBUTTONDOWN && pressed_twice(loop, record, HTCAPTION)) {
        if (popup == NULL || !gui_menu_locate(menus(), popup->handle, SC_RESTORE, false, &place) ||
            (place.menu->items[place.position].flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0) {
            return MenuCancelled;
        }
        loop->chosen = SC_RESTORE;
        loop->chosen_system = true;
        return MenuChosen;
    }
    if (record->message == WM_LBUTTONDOWN) {
        loop->toggling = true;
    }

    return release && loop->toggling ? MenuCancelled : MenuGoOn;
}

/* The icon whose system menu is open. */
static bool over_system_icon(const MenuLoop *loop, const GuiInputRecord *record)
{
    const GuiWindow *window = user32_window(loop->owner);

    return loop->system_open && window != NULL &&
           gui_frame_hit_test(window->style, user32_caption_ex_style(window), window->window,
                              window->client, record->x, record->y) == HTSYSMENU;
}

/* The default item of @p popup chosen, or its own popup's when it opens one. */
static menu_outcome_t choose_default(MenuLoop *loop, uint32_t popup)
{
    for (uint32_t depth = 0; depth < GUI_MENU_DEPTH; depth++) {
        uint32_t position = gui_menu_default(menus(), popup, true, 0);

        if (position == GUI_MENU_NO_ITEM) {
            break;
        }

        const GuiMenuItem *item = &gui_menu_find(menus(), popup)->items[position];

        if (item->submenu == 0) {
            loop->chosen = item->id;
            loop->chosen_system = loop->system_open;
            loop->drop_release = true;
            return MenuChosen;
        }
        popup = item->submenu;
    }

    return MenuGoOn;
}

/*
 * The mouse on what opened @p popup, a bar item or the system menu's icon. The
 * second press of a double click chooses the popup's default item, Close in a
 * system menu (Q27KMENU, sys_click); where it has none, Windows 95 only goes
 * idle, even with the release queued behind it, and the release does nothing
 * (Q20MENU, menu_toggle). Another press closes the menu as it is let go
 * (PROVISIONAL).
 */
static menu_outcome_t on_opener(MenuLoop *loop, const GuiInputRecord *record, uint32_t popup,
                                uint32_t hit, bool release)
{
    if (record->message == WM_LBUTTONDOWN) {
        loop->idle_now = true;
        loop->toggling = !pressed_twice(loop, record, hit);
        loop->pressed = loop->toggling;
        if (!loop->toggling) {
            return choose_default(loop, popup);
        }
    }

    return release && loop->toggling ? MenuCancelled : MenuGoOn;
}

static uint32_t bar_hit(const MenuLoop *loop, int32_t x, int32_t y)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
    GfxFace face = menu_face();

    return bar != NULL ? gui_menu_bar_hit(bar, bar_rect(loop), x, y, &face, bar_byte_aligned(loop))
                       : GUI_MENU_NO_POSITION;
}

static bool is_right(uint32_t message)
{
    return message == WM_RBUTTONDOWN || message == WM_RBUTTONUP;
}

/*
 * A right press or release over a menu that does not take the right button
 * is the owner's, sent to it as a client's message, a press that follows a
 * right press closely being a double click (Q26RBTN, track_left). Its point
 * is the one on the screen, as Windows 95 sends it, so the context menu its
 * release asks for is placed as if that were a client point.
 */
static void pass_to_owner(const MenuLoop *loop, const GuiInputRecord *record)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *owner = user32_window(loop->owner);
    uint32_t message = record->message;

    if (owner == NULL) {
        return;
    }
    if (message == WM_RBUTTONDOWN &&
        gui_double_click(&state->double_click, message, owner->hwnd, HTCLIENT, record->time,
                         record->x, record->y, gui_metric(GUI_SM_CXDOUBLECLK),
                         gui_metric(GUI_SM_CYDOUBLECLK)) &&
        (owner->class_style & CS_DBLCLKS) != 0) {
        message = WM_RBUTTONDBLCLK;
    }

    user32_send(loop->call, owner->hwnd, message, record->keys,
                pack((uint32_t) record->x, (uint32_t) record->y), NULL);
}

/*
 * The mouse: moving or pressing over an item selects it, and letting go over
 * one chooses it; over another bar item it opens that one's popup. A press
 * anywhere else ends the loop and is left for the window it lands on
 * (Q20MENU). The right button does the same in a menu that takes it, its
 * presses counting towards a double click all the same (Q26RBTN).
 */
/* What level_at answers for a point on no level. */
#define NO_LEVEL 0xFFFFFFFFU

/* The level under a point, the open one first: the open one is loop->depth. */
static uint32_t level_at(const MenuLoop *loop, int32_t x, int32_t y)
{
    if (loop->popup != 0 && holds(loop->popup_rect, x, y)) {
        return loop->depth;
    }
    for (uint32_t level = loop->depth; level-- > 0;) {
        if (holds(loop->under[level].popup_rect, x, y)) {
            return level;
        }
    }

    return NO_LEVEL;
}

static void start_waiting(HoverWait *wait, uint32_t level)
{
    wait->waits = true;
    wait->level = level;
    wait->due = gui_timer_due(scheduler_ticks(), HOVER_STEPS);
}

/* A key or a press does at once what it does: nothing opens or closes by itself after it. */
static void stop_waiting(MenuLoop *loop)
{
    loop->opening.waits = false;
    loop->closing.waits = false;
}

/*
 * The delay of the resting pointer's that is up first, or NULL while none
 * runs. A close begins with the item's own delay or before it, so it is
 * never the later of the two.
 */
static const HoverWait *next_hover(const MenuLoop *loop)
{
    if (loop->closing.waits) {
        return &loop->closing;
    }

    return loop->opening.waits ? &loop->opening : NULL;
}

/* The open level's fields and a level's under it, traded, so either can be worked as the open one.
 */
static void trade_level(MenuLoop *loop, uint32_t level)
{
    MenuLevel *under = &loop->under[level];
    MenuLevel open = {loop->popup,      loop->popup_window, loop->popup_rect,
                      loop->selected,   loop->saved,        loop->save_at,
                      loop->items_owed, loop->system_open,  under->opener};

    loop->popup = under->popup;
    loop->popup_window = under->popup_window;
    loop->popup_rect = under->popup_rect;
    loop->selected = under->selected;
    loop->saved = under->saved;
    loop->save_at = under->save_at;
    loop->items_owed = under->items_owed;
    loop->system_open = under->system_open;
    *under = open;
}

/*
 * The owner-drawn items a level owes, drawn whole by its owner. One drawn
 * under a deeper level is drawn once more when that has closed, for the
 * strip it covered comes back from before (PROVISIONAL: not measured).
 */
static void draw_owed_items(MenuLoop *loop, bool under)
{
    if (loop->items_owed == ItemsDrawn || (under && loop->items_owed == ItemsUnderLevel)) {
        return;
    }

    loop->items_owed = under ? ItemsUnderLevel : ItemsDrawn;
    for (uint32_t position = 0;; position++) {
        const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

        if (menu == NULL || position >= menu->count) {
            return;
        }
        if (gui_menu_owner_drawn(&menu->items[position])) {
            draw_popup_item(loop, position, ODA_DRAWENTIRE);
        }
    }
}

/*
 * What another window uncovered of a level as it went, drawn again: the
 * frame, the ground and the plain items there, and by its owner each item
 * of the owner's that it touches (PROVISIONAL: not measured). The loop hands
 * out no messages, so nothing else would paint a menu's window.
 */
static void draw_uncovered(MenuLoop *loop)
{
    GuiWindow *window = user32_window(loop->popup_window);

    if (window == NULL ||
        !(gui_update_pending(window) || window->frame_whole || window->frame_dirty)) {
        return;
    }

    RECT area = gui_rect_offset(window->update, window->client.left, window->client.top);

    if (window->frame_whole) {
        area = window->window;
    } else if (window->frame_dirty) {
        area = gui_rect_union(area, window->frame_area);
    }
    window->frame_whole = false;
    window->frame_dirty = false;
    window->frame_area = (RECT) {0, 0, 0, 0};
    window->update_erase = false;
    user32_update_clear(window);

    draw_popup_area(loop, area);
    for (uint32_t position = 0;; position++) {
        const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

        if (menu == NULL || position >= menu->count) {
            return;
        }

        RECT touched =
            gui_rect_intersect(gui_menu_popup_item(menu, loop->popup_rect, position), area);

        if (gui_menu_owner_drawn(&menu->items[position]) && !gui_rect_is_empty(touched)) {
            draw_popup_item(loop, position, ODA_DRAWENTIRE);
        }
    }
}

/*
 * Every open level drawn where it has to be, from the first level up, once
 * the loop has nothing queued to take: Windows 95 paints a popup as any
 * window, after the input queued for it (Q39ODRAW menu_popup: Down, Down and
 * Enter queued, no ODA_DRAWENTIRE at all). A key that waited already may
 * have opened a deeper level by then.
 */
static void draw_levels(MenuLoop *loop)
{
    for (uint32_t level = 0; level < loop->depth; level++) {
        trade_level(loop, level);
        draw_uncovered(loop);
        draw_owed_items(loop, true);
        trade_level(loop, level);
    }
    draw_uncovered(loop);
    draw_owed_items(loop, false);
}

/* An item of any level selected by the mouse, the levels above it as they are. */
static void select_on_level(MenuLoop *loop, uint32_t level, uint32_t position)
{
    if (level == loop->depth) {
        select_item(loop, position, true);
        return;
    }
    trade_level(loop, level);
    select_item(loop, position, true);
    trade_level(loop, level);
}

/*
 * The pointer selects another item of a level. That level stays: an item
 * under it that the pointer passed over on its way gives the selection back
 * to the one that opened the level, and the close begun there stops
 * (Q96HOVX, hs 2 and 4). The levels above it close after the delay, which
 * the first item left them for began: the item that opened them does not
 * start it over (hs 12), nor does any other (PROVISIONAL: not measured).
 * The item's own menu opens after a delay from now.
 */
static void point_at(MenuLoop *loop, uint32_t level, uint32_t position)
{
    for (uint32_t under = 0; under < level; under++) {
        select_on_level(loop, under, loop->under[under].opener);
    }
    if (loop->closing.waits && loop->closing.level < level) {
        loop->closing.waits = false;
    }
    select_on_level(loop, level, position);
    if (level < loop->depth && !(loop->closing.waits && loop->closing.level == level)) {
        start_waiting(&loop->closing, level);
    }

    const GuiMenu *menu =
        gui_menu_find(menus(), level < loop->depth ? loop->under[level].popup : loop->popup);

    loop->opening.waits = false;
    if (menu != NULL && position < menu->count && menu->items[position].submenu != 0) {
        start_waiting(&loop->opening, level);
    }
}

/*
 * The pointer on a level under the open one. A press on any item but the
 * one that opened the next level closes the levels above at once, and that
 * level is the open one again (true). Resting on another item selects it at
 * once, the levels above still open (82D: hov 15-17, hcl). A further move on
 * the item selected changes nothing, but starts again a close that a key
 * stopped (PROVISIONAL: not measured).
 */
static bool back_to_level(MenuLoop *loop, uint32_t level, int32_t x, int32_t y, bool press)
{
    const MenuLevel *under = &loop->under[level];
    const GuiMenu *menu = gui_menu_find(menus(), under->popup);
    uint32_t position =
        menu != NULL ? gui_menu_popup_hit(menu, under->popup_rect, x, y) : GUI_MENU_NO_POSITION;

    if (position == GUI_MENU_NO_POSITION || (menu->items[position].flags & GUI_MF_SEPARATOR) != 0) {
        return false;
    }
    if (press && position != under->opener) {
        while (loop->depth > level) {
            close_level(loop, false);
        }
        return true;
    }
    if (position != under->selected || (position != under->opener && next_hover(loop) == NULL)) {
        point_at(loop, level, position);
    }

    return false;
}

/* A delay of the resting pointer's is up: the levels above it close, or its item's menu opens. */
static void hover_now(MenuLoop *loop)
{
    if (loop->closing.waits) {
        loop->closing.waits = false;
        /* What the pointer closed announces its parent's item as the mouse's (82:19-21). */
        while (loop->depth > loop->closing.level) {
            close_level_by(loop, true, true);
        }
        return;
    }
    loop->opening.waits = false;
    if (loop->depth == loop->opening.level) {
        (void) open_submenu(loop, false);
    }
}

/* @p leave_out says the record is not to be dropped: it is the window's, or taken already. */
static menu_outcome_t on_pointer(MenuLoop *loop, const GuiInputRecord *record, bool *leave_out)
{
    const GuiMenu *popup = gui_menu_find(menus(), loop->popup);
    uint32_t level = level_at(loop, record->x, record->y);
    uint32_t bar_position = bar_hit(loop, record->x, record->y);
    bool right = is_right(record->message);
    bool press = record->message == WM_LBUTTONDOWN ||
                 (loop->right_button && record->message == WM_RBUTTONDOWN);
    bool release =
        record->message == WM_LBUTTONUP || (loop->right_button && record->message == WM_RBUTTONUP);
    bool held = loop->pressed;

    *leave_out = false;
    if (press || release) {
        loop->pressed = press;
    }
    if (level == NO_LEVEL && over_system_icon(loop, record)) {
        return on_opener(loop, record, system_popup(loop), HTSYSMENU, release);
    }
    if (level == NO_LEVEL && loop->system_open && of_icon(loop) &&
        holds(user32_window(loop->owner)->window, record->x, record->y)) {
        return on_icon(loop, record, release);
    }
    if (popup != NULL && level != NO_LEVEL) {
        /* Taken off the queue first, so GetKeyState has the button as the message says. */
        if (right && !loop->right_button) {
            user32_drop_input();
            *leave_out = true;
            pass_to_owner(loop, record);
            return MenuGoOn;
        }
        if (record->message == WM_RBUTTONDOWN) {
            User32Desktop *state = user32_desktop();

            (void) gui_double_click(&state->double_click, WM_RBUTTONDOWN, loop->owner, HTCLIENT,
                                    record->time, record->x, record->y,
                                    gui_metric(GUI_SM_CXDOUBLECLK), gui_metric(GUI_SM_CYDOUBLECLK));
        }
        if (press) {
            stop_waiting(loop);
        }
        if (level < loop->depth && !back_to_level(loop, level, record->x, record->y, press)) {
            return MenuGoOn;
        }
        popup = gui_menu_find(menus(), loop->popup);

        uint32_t position = popup != NULL
                                ? gui_menu_popup_hit(popup, loop->popup_rect, record->x, record->y)
                                : GUI_MENU_NO_POSITION;

        if (position != GUI_MENU_NO_POSITION) {
            const GuiMenuItem *item = popup_item(loop, position);

            /*
             * A popup item the pointer comes to opens once it has rested
             * there, and so does one the keyboard had selected already
             * (SHOTSW16: Alt+F selects New, the pointer resting on it
             * opens its level).
             */
            if (position != loop->selected && (item->flags & GUI_MF_SEPARATOR) == 0) {
                point_at(loop, loop->depth, position);
            } else if (next_hover(loop) == NULL && item->submenu != 0 && !press && !release) {
                start_waiting(&loop->opening, loop->depth);
            }
            item = popup_item(loop, position);

            /* A press on a popup item opens it at once, nothing selected (82:372-375). */
            if (press && item != NULL && item->submenu != 0 && position == loop->selected) {
                (void) open_submenu(loop, false);
                return MenuGoOn;
            }
            if (release && position == loop->selected) {
                return choose(loop, false);
            }
        }
        return MenuGoOn;
    }

    /* A right press outside ends the loop as a left one does (track_outside). */
    if (popup != NULL && bar_position == GUI_MENU_NO_POSITION &&
        record->message == WM_RBUTTONDOWN) {
        *leave_out = true;
        loop->left_press = true;
        return MenuCancelled;
    }

    if (bar_position != GUI_MENU_NO_POSITION) {
        /* A press on the open item still closes the menu when it is let go on another. */
        if (bar_position != loop->bar_item) {
            if (record->message == WM_LBUTTONDOWN) {
                loop->toggling = false;
            }
            if (record->message != WM_LBUTTONUP) {
                move_to_bar_item(loop, bar_position);
            }
            return MenuGoOn;
        }
        /*
         * A command among the bar's items is chosen by the release over it
         * (Q41MDIB btn_close), and nothing comes of one on a grayed command,
         * as in a popup.
         */
        const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
        const GuiMenuItem *item = &bar->items[bar_position];

        if (release && item->submenu == 0) {
            if ((item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0) {
                return MenuGoOn;
            }
            loop->chosen = item->id;
            loop->chosen_system = false;
            return MenuChosen;
        }
        /* The item selected already, by Alt say, only opens. */
        if (record->message == WM_LBUTTONDOWN && loop->popup == 0) {
            open_bar_popup(loop);
            return MenuGoOn;
        }
        return on_opener(loop, record, item->submenu, HTMENU, release);
    }

    if (record->message == WM_LBUTTONDOWN) {
        *leave_out = true;
        loop->left_press = true;
        return MenuCancelled;
    }

    /*
     * Pressed in the menu and let go outside it, a button closes it, and
     * nothing is chosen (PROVISIONAL).
     */
    return release && held ? MenuCancelled : MenuGoOn;
}

/* The next or previous item that is not a separator, round the popup. */
static uint32_t step(const MenuLoop *loop, bool forward)
{
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

    if (menu == NULL || menu->count == 0) {
        return GUI_MENU_NO_POSITION;
    }

    uint32_t position = loop->selected;

    for (uint32_t tries = 0; tries < menu->count; tries++) {
        if (position == GUI_MENU_NO_POSITION) {
            position = forward ? 0 : menu->count - 1;
        } else {
            position =
                forward ? (position + 1) % menu->count : (position + menu->count - 1) % menu->count;
        }
        if ((menu->items[position].flags & GUI_MF_SEPARATOR) == 0) {
            return position;
        }
    }

    return GUI_MENU_NO_POSITION;
}

/* How many places Left and Right go round: the system menu's, then the bar's items. */
static uint32_t bar_count(const MenuLoop *loop)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);

    return bar != NULL ? bar->count : 0;
}

/*
 * The place beside the selected one on the bar, round it, the system menu's
 * first. A separator is none, nor are a maximized MDI child's buttons: of its
 * four pictures only its icon is stopped at (PROVISIONAL).
 */
static uint32_t beside(const MenuLoop *loop, bool forward)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);
    uint32_t first = loop->system != 0 ? 1U : 0U;
    uint32_t places = bar_count(loop) + first;
    uint32_t index = loop->bar_item == SYSTEM_POSITION ? 0 : loop->bar_item + first;

    for (uint32_t tries = 0; tries < places; tries++) {
        index = forward ? (index + 1) % places : (index + places - 1) % places;
        if (index < first) {
            return SYSTEM_POSITION;
        }

        const GuiMenuItem *item = &bar->items[index - first];

        if ((item->flags & GUI_MF_SEPARATOR) == 0 &&
            (!gui_menu_picture(item) || item->bitmap == GUI_MENU_PICTURE_SYSTEM)) {
            return index - first;
        }
    }

    return loop->bar_item;
}

/*
 * The owner is asked about the next menu when Left or Right crosses between
 * the system menu and the menu bar, with an MDINEXTMENU naming the menu
 * left, the system menu's popup as GetSystemMenu answers it (82:139-174);
 * what it answers is not used (Q27KMENU, alt_tap and alt_space).
 */
static void ask_next_menu(const MenuLoop *loop, uint32_t vk)
{
    uint32_t next[3] = {loop->bar_item == SYSTEM_POSITION ? system_popup(loop) : loop->bar, 0, 0};

    (void) user32_send_with(loop->call, loop->owner, WM_NEXTMENU, vk, next, sizeof(next), NULL,
                            NULL);
}

/* A bar place opened from the keyboard: its popup, with the first item selected. */
static void open_from_keyboard(MenuLoop *loop)
{
    open_bar_popup(loop);
    select_item(loop, step(loop, true), false);
}

/*
 * Enter on a bar place with no popup open, and what stands for it: the place's
 * popup opens. A command among the bar's items is chosen instead, and a grayed
 * place ends the loop with nothing chosen (PROVISIONAL).
 */
static menu_outcome_t enter_bar_place(MenuLoop *loop)
{
    const GuiMenu *bar = gui_menu_find(menus(), loop->bar);

    if (loop->bar_item != SYSTEM_POSITION && bar != NULL && loop->bar_item < bar->count) {
        const GuiMenuItem *item = &bar->items[loop->bar_item];

        if ((item->flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0) {
            return MenuCancelled;
        }
        if (item->submenu == 0) {
            loop->chosen = item->id;
            loop->chosen_system = false;
            return MenuChosen;
        }
    }
    open_from_keyboard(loop);

    return MenuGoOn;
}

/*
 * Left and Right: with no popup open the selection moves along the bar
 * alone; with one open the place left is announced again, the next one
 * selected and its popup opened (Q20MENU, menu_keys; Q27KMENU, alt_tap and
 * alt_space).
 */
static void move_sideways(MenuLoop *loop, uint32_t vk)
{
    uint32_t next = beside(loop, vk == VK_RIGHT);

    if (next == loop->bar_item) {
        return;
    }
    if ((next == SYSTEM_POSITION) != (loop->bar_item == SYSTEM_POSITION)) {
        ask_next_menu(loop, vk);
    }
    if (loop->popup == 0) {
        select_bar_item(loop, next, false);
        return;
    }

    leave_popup(loop, false);
    select_bar_item(loop, next, false);
    open_from_keyboard(loop);
}

static menu_outcome_t go_to_place(MenuLoop *loop, uint32_t position, bool enter)
{
    if (loop->popup != 0U) {
        select_item(loop, position, false);
        if (enter) {
            return choose(loop, true);
        }
    } else {
        select_bar_item(loop, position, false);
        if (enter) {
            return enter_bar_place(loop);
        }
    }

    return MenuGoOn;
}

static uint32_t ask_owner_about_letter(const MenuLoop *loop, uint32_t character)
{
    uint32_t menu = loop->popup;
    uint32_t flags = 0U;
    uint32_t answer = 0U;

    if (menu != 0U) {
        flags = GUI_MF_POPUP;
        if (loop->system_open) {
            flags |= GUI_MF_SYSMENU;
        }
    } else if (loop->bar == 0U || loop->bar_item == SYSTEM_POSITION) {
        menu = loop->system;
        flags = GUI_MF_SYSMENU;
    } else {
        menu = loop->bar;
    }

    if (!user32_send(loop->call, loop->owner, WM_MENUCHAR, pack(character, flags), menu, &answer)) {
        /* An owner that cannot answer has no use for the letter, so it counts as ignored. */
        answer = pack(0U, MNC_IGNORE);
    }

    return answer;
}

static bool count_places(const MenuLoop *loop, bool in_popup, uint32_t *count_out)
{
    const GuiMenu *popup = NULL;

    if (!in_popup) {
        *count_out = bar_count(loop);
        return true;
    }

    /* The owner's code may have destroyed the popup, so no earlier pointer to it can be trusted. */
    popup = gui_menu_find(menus(), loop->popup);
    if (popup == NULL) {
        return false;
    }
    *count_out = popup->count;

    return true;
}

/*
 * The owner decides about a letter that no item takes, in its answer to
 * WM_MENUCHAR. For a 0 there is a beep, and the bar's loop is over (Q27KMENU,
 * alt_nomatch and armed_letter), while a popup stays open (Q67HOOK, menuchar;
 * FreeCell's Game menu and an O, shots F08 of runs 5, 6b and 6c). There
 * MNC_SELECT and MNC_CLOSE were seen to work too (Q82MENU, kchar). PROVISIONAL:
 * MNC_EXECUTE, the three of them on the bar, and that a text box is asked for its
 * own menu as well.
 */
static menu_outcome_t on_unanswered_letter(MenuLoop *loop, uint32_t character)
{
    const bool in_popup = loop->popup != 0U;
    const uint32_t answer = ask_owner_about_letter(loop, character);
    const uint32_t position = answer & 0xFFFFU;
    const uint32_t action = answer >> 16;
    uint32_t count = 0U;

    switch (action) {
    case MNC_IGNORE:
        (void) system_sound_request(MB_OK);
        return (in_popup && count_places(loop, in_popup, &count)) ? MenuGoOn : MenuCancelled;
    case MNC_CLOSE:
        return MenuCancelled;
    case MNC_EXECUTE:
    case MNC_SELECT:
        if (!count_places(loop, in_popup, &count)) {
            return MenuCancelled;
        }
        if (position >= count) {
            return MenuGoOn;
        }
        return go_to_place(loop, position, action == MNC_EXECUTE);
    default:
        /* Even an answer that means nothing may come from an owner that destroyed the popup. */
        return count_places(loop, in_popup, &count) ? MenuGoOn : MenuCancelled;
    }
}

static menu_outcome_t letter_in_menu(MenuLoop *loop, const GuiMenu *menu, uint32_t selected,
                                     uint32_t character)
{
    uint32_t position = 0U;

    switch (gui_menu_letter(menu, selected, character, &position)) {
    case GuiMenuLetterOne:
        return go_to_place(loop, position, true);
    case GuiMenuLetterMany:
        return go_to_place(loop, position, false);
    case GuiMenuLetterGrayed:
        return MenuCancelled;
    case GuiMenuLetterNone:
        break;
    }

    if (loop->popup == 0U && character == (uint32_t) ' ' && loop->system != 0U) {
        return go_to_place(loop, SYSTEM_POSITION, true);
    }

    return on_unanswered_letter(loop, character);
}

/*
 * What a letter does on the bar: an item that is the only one for it opens, the
 * next of several is selected, and the loop is over where all of them are grayed.
 * The space that no item takes opens the system menu. PROVISIONAL but for the
 * first (Q27KMENU, alt_letter).
 */
static menu_outcome_t bar_letter(MenuLoop *loop, uint32_t character)
{
    uint32_t selected = loop->bar_item;

    /* The system menu's place is no item of the bar, so the search starts at the front. */
    if (selected == SYSTEM_POSITION) {
        selected = GUI_MENU_NO_POSITION;
    }

    return letter_in_menu(loop, gui_menu_find(menus(), loop->bar), selected, character);
}

/* What a key types now, with the keys that are held. Shift alone, or an arrow, types nothing. */
static menu_outcome_t on_letter(MenuLoop *loop, uint32_t vk)
{
    const GuiMenu *popup = NULL;
    uint32_t character = 0U;

    if (loop->popup == 0U && loop->bar_item == GUI_MENU_NO_POSITION) {
        return MenuGoOn;
    }

    if (!gui_keyboard_char(user32_desktop()->key_state, vk, &character)) {
        return MenuGoOn;
    }

    if (loop->popup == 0U) {
        return bar_letter(loop, character);
    }

    popup = gui_menu_find(menus(), loop->popup);
    if (popup == NULL) {
        /* A missing menu would look like one without a match, and the owner would be asked. */
        return MenuGoOn;
    }

    return letter_in_menu(loop, popup, loop->selected, character);
}

/*
 * The keyboard: Up and Down move through the popup, Left and Right along
 * the bar and the system menu, Enter chooses, and a letter works its item.
 * Esc closes the popup, leaving its bar place selected, and ends the loop
 * when none is open; Alt and F10 end it at once (Q20MENU, menu_keys and
 * menu_escape; Q27KMENU, alt_again and f10_tap). Only presses count; a
 * release is taken and forgotten.
 */
/*
 * The item on the same row of the next or previous column of the open
 * level, or GUI_MENU_NO_POSITION when there is none that way (82D:429-468).
 */
static uint32_t column_beside(const MenuLoop *loop, bool forward)
{
    const GuiMenu *menu = gui_menu_find(menus(), loop->popup);

    if (menu == NULL || loop->selected >= menu->count || !gui_menu_has_columns(menu)) {
        return GUI_MENU_NO_POSITION;
    }

    uint32_t first = gui_menu_column_first(menu, loop->selected);
    uint32_t row = loop->selected - first;
    uint32_t start = GUI_MENU_NO_POSITION;

    if (forward) {
        for (uint32_t position = loop->selected + 1U; position < menu->count; position++) {
            if (gui_menu_column_first(menu, position) == position) {
                start = position;
                break;
            }
        }
    } else if (first > 0) {
        start = gui_menu_column_first(menu, first - 1U);
    }
    if (start == GUI_MENU_NO_POSITION) {
        return GUI_MENU_NO_POSITION;
    }

    uint32_t target = start;

    while (target + 1U < menu->count && target < start + row &&
           gui_menu_column_first(menu, target + 1U) == start) {
        target++;
    }

    return target;
}

static menu_outcome_t on_key(MenuLoop *loop, const GuiInputRecord *record)
{
    if (record->message != WM_KEYDOWN && record->message != WM_SYSKEYDOWN) {
        return MenuGoOn;
    }
    /*
     * A key takes over from the resting pointer: no menu opens by itself
     * after it (Q96HOVR, hkd and hkx), and no level closes (PROVISIONAL: not
     * measured).
     */
    stop_waiting(loop);

    bool on_bar = loop->bar_item != GUI_MENU_NO_POSITION;

    switch (record->vk) {
    case VK_MENU:
    case VK_F10:
        return MenuCancelled;
    case VK_ESCAPE:
        /* An icon has no bar place to go back to (Q41MDIB, icon_esc). */
        if (of_icon(loop)) {
            return MenuCancelled;
        }
        if (loop->depth > 0) {
            close_level(loop, true);
            return MenuGoOn;
        }
        if (loop->popup != 0 && on_bar) {
            leave_popup(loop, false);
            return MenuGoOn;
        }
        return MenuCancelled;
    case VK_UP:
    case VK_DOWN:
        if (loop->popup == 0 && on_bar) {
            open_bar_popup(loop);
        }
        select_item(loop, step(loop, record->vk == VK_DOWN), false);
        return MenuGoOn;
    case VK_LEFT:
        /*
         * Left moves to the previous column's same row; else it closes the
         * open level and goes back to its parent, or moves along the bar.
         */
        if (column_beside(loop, false) != GUI_MENU_NO_POSITION) {
            select_item(loop, column_beside(loop, false), false);
        } else if (loop->depth > 0) {
            close_level(loop, true);
        } else if (on_bar) {
            move_sideways(loop, record->vk);
        }
        return MenuGoOn;
    case VK_RIGHT:
        /*
         * Right on a popup item opens it; on a command it closes every level,
         * each announcing its parent's item, and moves along the bar
         * (82:60-64, 104-116).
         */
        if (open_submenu(loop, true)) {
            return MenuGoOn;
        }
        if (column_beside(loop, true) != GUI_MENU_NO_POSITION) {
            select_item(loop, column_beside(loop, true), false);
            return MenuGoOn;
        }
        if (on_bar) {
            close_levels(loop);
            move_sideways(loop, record->vk);
        }
        return MenuGoOn;
    case VK_RETURN:
        if (loop->popup == 0 && on_bar) {
            return enter_bar_place(loop);
        }
        return loop->selected != GUI_MENU_NO_POSITION ? choose(loop, true) : MenuCancelled;
    default:
        return on_letter(loop, record->vk);
    }
}

/*
 * Send the program the timers that came due, each to its window; a timer
 * with no window has nowhere to be sent and is dropped (PROVISIONAL), as in
 * the scroll bar's loop. True if any was sent.
 */
static bool send_due_timers(const MenuLoop *loop)
{
    MSG timer;
    bool sent = false;

    /*
     * Dispatched as DispatchMessageA would, so that a timer with a TIMERPROC
     * has it called (99K:255-276: the probe's ticks went on while the Open
     * box's context menu was up).
     */
    while (user32_take_due_timer(loop->call, &timer)) {
        if (timer.hwnd != 0 || timer.lParam != 0) {
            (void) user32_dispatch(loop->call, &timer);
            sent = true;
        }
    }

    return sent;
}

/*
 * Dispatch the oldest message the program posted, whichever window of the
 * thread's it is for; false when there is none (Q41MDIB, remax: the client's
 * own, posted while the frame's menu was open).
 */
static bool dispatch_posted(const MenuLoop *loop)
{
    MSG posted;

    if (!user32_take_posted(loop->call, &posted)) {
        return false;
    }
    /* What the message filters take is not dispatched (PROVISIONAL). */
    if (!user32_filter_message(loop->call, &posted, USER32_MSGF_MENU)) {
        (void) user32_dispatch(loop->call, &posted);
    }

    return true;
}

/*
 * Whatever window of the thread's owes a paint is painted while the menu is
 * open, not its owner alone: paints are taken as GetMessage takes them, after
 * the input and before the timers (PROVISIONAL). The desktop under the Start
 * menu is one, where a DOS program's picture had the whole screen until the
 * menu came.
 */
static bool dispatch_paint(const MenuLoop *loop)
{
    MSG paint;

    if (!user32_take_paint(loop->call, &paint)) {
        return false;
    }
    if (!user32_filter_message(loop->call, &paint, USER32_MSGF_MENU)) {
        (void) user32_dispatch(loop->call, &paint);
    }

    return true;
}

/*
 * What WM_ENTERIDLE names: the window of the deepest level whose item is
 * selected, or the open level's when none is; nothing with only the bar
 * armed, nor for a popup menu alone until a deeper level has opened, after
 * which every level is named, the first's too (82:191, 509-591).
 */
static uint32_t idle_window(const MenuLoop *loop, bool popup_named)
{
    if (loop->popup == 0 || (!popup_named && !loop->deeper_opened)) {
        return 0;
    }
    if (loop->selected != GUI_MENU_NO_POSITION) {
        return loop->popup_window;
    }
    for (uint32_t level = loop->depth; level-- > 0;) {
        if (loop->under[level].selected != GUI_MENU_NO_POSITION) {
            return loop->under[level].popup_window;
        }
    }

    return loop->popup_window;
}

/*
 * The owner is told the menu is idle. What that leaves owing is painted before
 * the loop waits, and no second WM_ENTERIDLE follows the paint (PROVISIONAL):
 * MFC sets its status bar's text from WM_ENTERIDLE, and Windows 95 shows it
 * while the menu stays open (SHOTSPA, SHOTSWP, the menu shots).
 */
static void tell_idle(MenuLoop *loop, bool popup_named)
{
    user32_send(loop->call, loop->owner, WM_ENTERIDLE, MSGF_MENU, idle_window(loop, popup_named),
                NULL);
}

/*
 * Read the queue until the loop ends, telling the owner each time it is
 * idle; false when the owner went meanwhile. Input and what the program
 * posted end the idle, so the owner is told again after them; a paint or a
 * timer handed out does not (Q82MENU, mhover's count of the times it was
 * told). What is owed is painted before the owner is told (Q27KMENU, nomenu:
 * a window raised just before its menu opened).
 */
static menu_outcome_t run(MenuLoop *loop, bool popup_named)
{
    bool told_idle = false;

    for (;;) {
        GuiInputRecord record;

        if (user32_window(loop->owner) == NULL) {
            return MenuCancelled;
        }
        if (dispatch_posted(loop)) {
            told_idle = false;
            continue;
        }
        if (!user32_peek_input(&record)) {
            /* The levels lie above the thread's other windows, and the top one is painted first. */
            draw_levels(loop);
            if (dispatch_paint(loop)) {
                continue;
            }

            const HoverWait *hover = next_hover(loop);

            if (hover != NULL && (int32_t) (hover->due - scheduler_ticks()) <= 0) {
                hover_now(loop);
                told_idle = false;
                continue;
            }
            if (send_due_timers(loop)) {
                continue;
            }
            if (!told_idle) {
                told_idle = true;
                tell_idle(loop, popup_named);
                continue;
            }
            /* Untimed unless a level waits on the pointer: a stalled loop must look stalled. */
            if (hover != NULL) {
                user32_wait_for_input_until(loop->call, hover->due);
            } else {
                user32_wait_for_input_or_timer(loop->call);
            }
            continue;
        }
        told_idle = false;

        /* What the message filters take, the menu never sees (PROVISIONAL). */
        if (user32_filter_record(loop->call, &record, loop->owner, USER32_MSGF_MENU)) {
            user32_drop_input();
            continue;
        }

        menu_outcome_t outcome;

        if (gui_keyboard_is_key_message(record.message)) {
            user32_drop_input();
            outcome = on_key(loop, &record);
        } else if (record.message == WM_MOUSEMOVE && record.x == loop->pointer_x &&
                   record.y == loop->pointer_y) {
            /*
             * A move to where the pointer already was selects nothing: a menu
             * opened under a resting pointer has nothing selected (Q26RBTN,
             * track_left).
             */
            user32_drop_input();
            outcome = MenuGoOn;
        } else {
            loop->pointer_x = record.x;
            loop->pointer_y = record.y;
            bool leave = false;

            outcome = on_pointer(loop, &record, &leave);
            if (!leave) {
                user32_drop_input();
            }
        }
        if (outcome != MenuGoOn) {
            if (loop->drop_release && user32_peek_input(&record) &&
                record.message == WM_LBUTTONUP) {
                user32_drop_input();
            }
            return outcome;
        }
        if (loop->idle_now) {
            loop->idle_now = false;
            tell_idle(loop, popup_named);
        }
    }
}

/*
 * The loop ends as Windows 95's does (Q20MENU): the capture goes, the owner
 * hears WM_MENUSELECT with no menu and WM_EXITMENULOOP, and only then does
 * the menu go from the screen.
 */
static void finish(MenuLoop *loop, bool track)
{
    user32_release_capture(loop->call);
    if (loop->quiet) {
        drop_levels(loop);
    }
    user32_send(loop->call, loop->owner, WM_MENUSELECT, pack(0, MENU_CLOSED), 0, NULL);
    if (!loop->quiet) {
        user32_send(loop->call, loop->owner, WM_EXITMENULOOP, track ? TRUE : FALSE, 0, NULL);
    }
    drop_levels(loop);
    mark_hilite(loop->bar, loop->bar_item, GUI_MENU_NO_POSITION);
    highlight_bar(loop, GUI_MENU_NO_POSITION);

    /*
     * The window under the pointer is hit-tested once as the loop goes, and
     * once more for each press and release still queued: three times when a
     * click outside the menu ended it (Q20MENU, menu_outside), twice when a
     * double click's second press did (Q41MDIB, icon_dbl).
     */
    User32Desktop *state = user32_desktop();
    const GuiWindow *under =
        gui_window_from_point(&state->windows, state->pointer.x, state->pointer.y);
    uint32_t times = 1U + user32_buttons_queued();

    for (uint32_t index = 0; under != NULL && index < times; index++) {
        uint32_t hwnd = under->hwnd;

        user32_send(loop->call, hwnd, WM_NCHITTEST, 0,
                    pack((uint32_t) state->pointer.x, (uint32_t) state->pointer.y), NULL);
        under = user32_window(hwnd);
    }
}

/* What every loop starts with: WM_ENTERMENULOOP, the cursor, WM_INITMENU (Q20MENU). */
static void start(MenuLoop *loop, uint32_t menu, bool track)
{
    loop->pointer_x = user32_desktop()->pointer.x;
    loop->pointer_y = user32_desktop()->pointer.y;
    if (!loop->quiet) {
        user32_send(loop->call, loop->owner, WM_ENTERMENULOOP, track ? TRUE : FALSE, 0, NULL);
    }
    user32_desktop()->capture = loop->owner;
    user32_send(loop->call, loop->owner, WM_SETCURSOR, loop->owner, pack(HTCAPTION, 0), NULL);
    if (!loop->quiet) {
        user32_send(loop->call, loop->owner, WM_INITMENU, menu, 0, NULL);
    } else {
        /* A text box paints what it owes before its menu covers it (Q26RBTN, edit_empty). */
        user32_update_family(loop->call, loop->owner);
    }
}

/* The loop's end: the command chosen is posted, and a system menu made for the loop goes. */
static void conclude(MenuLoop *loop, menu_outcome_t outcome)
{
    if (outcome == MenuChosen && loop->chosen_system) {
        post_system_command(loop->call, loop->owner, loop->chosen);
    } else if (outcome == MenuChosen) {
        post_command(loop->call, loop->owner, loop->chosen);
    }
    drop_system_menu(loop);
}

static void begin(MenuLoop *loop, const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    memset(loop, 0, sizeof(*loop));
    loop->call = call;
    loop->owner = hwnd;
    loop->bar = window != NULL ? window->menu : 0;
    loop->bar_item = GUI_MENU_NO_POSITION;
    loop->selected = GUI_MENU_NO_POSITION;
}

/* What WM_INITMENU names: the menu bar, or the system menu of a window that has none. */
static uint32_t initial_menu(const MenuLoop *loop)
{
    return loop->bar != 0 ? loop->bar : loop->system;
}

/*
 * A press on the menu bar opens the item under it, and one on the system
 * menu's icon opens the system menu with nothing selected (Q27KMENU,
 * sys_click).
 */
void user32_menu_bar_track(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    if (user32_window(hwnd) == NULL || !gui_op_may_block(call->op)) {
        return;
    }

    MenuLoop loop;

    begin(&loop, call, hwnd);

    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);
    uint32_t position = SYSTEM_POSITION;

    if ((wparam & 0x000FU) == HTSYSMENU) {
        take_system_menu(&loop);
        if (loop.system == 0) {
            return;
        }
    } else {
        position = bar_hit(&loop, x, y);
        if (position == GUI_MENU_NO_POSITION) {
            return;
        }
    }

    loop.pressed = true;
    start(&loop, initial_menu(&loop), false);
    select_bar_item(&loop, position, true);
    open_bar_popup(&loop);

    menu_outcome_t outcome = run(&loop, true);

    finish(&loop, false);
    conclude(&loop, outcome);
}

/*
 * A right press on the caption opens the system menu at the point, as a
 * popup of its own: WM_INITMENUPOPUP says so with -1 in its high word, and
 * the owner goes idle with no menu named (Q27KMENU, caption_close). The
 * right button works it, so the press's release, on the menu's corner,
 * reaches nobody.
 */
void user32_system_menu_at(const GuiCall *call, uint32_t hwnd, int32_t x, int32_t y, bool from_task)
{
    if (user32_window(hwnd) == NULL || !gui_op_may_block(call->op)) {
        return;
    }

    MenuLoop loop;

    begin(&loop, call, hwnd);
    take_system_menu(&loop);
    if (loop.system == 0) {
        return;
    }

    uint32_t popup = system_popup(&loop);

    start(&loop, initial_menu(&loop), false);
    loop.bar = 0;
    loop.right_button = true;
    loop.from_task = from_task;
    ready_system_menu(&loop);
    user32_send(call, hwnd, WM_INITMENUPOPUP, popup, pack(0, MENU_CLOSED), NULL);

    menu_outcome_t outcome = MenuCancelled;

    if (open_popup(&loop, popup, x, y, 0, NULL)) {
        loop.system_open = true;
        outcome = run(&loop, false);
    }

    finish(&loop, false);
    conclude(&loop, outcome);
}

uint32_t user32_track_popup_menu(const GuiCall *call, uint32_t menu, uint32_t flags, int32_t x,
                                 int32_t y, const RECT *exclude, uint32_t owner, bool quiet,
                                 bool *opened_out)
{
    MenuLoop loop;

    if (opened_out != NULL) {
        *opened_out = false;
    }

    memset(&loop, 0, sizeof(loop));
    loop.call = call;
    loop.owner = owner;
    loop.bar_item = GUI_MENU_NO_POSITION;
    loop.selected = GUI_MENU_NO_POSITION;
    loop.right_button = (flags & TPM_RIGHTBUTTON) != 0;
    loop.quiet = quiet;

    start(&loop, menu, true);
    if (!quiet) {
        user32_send(call, owner, WM_INITMENUPOPUP, menu, 0, NULL);
    }
    if (!open_popup(&loop, menu, x, y, flags, exclude)) {
        finish(&loop, true);
        return 0;
    }
    if (opened_out != NULL) {
        *opened_out = true;
    }

    menu_outcome_t outcome = run(&loop, false);

    finish(&loop, true);
    /* The last error reads 0 once a deeper level has opened, and is kept otherwise (82:601, 707).
     */
    if (loop.deeper_opened) {
        thread_set_last_error(0);
    }

    return outcome == MenuChosen ? loop.chosen : 0;
}

/*
 * SC_KEYMENU: Alt or F10 alone selects the menu bar's first item, or the
 * system menu's place on a window with no bar, and waits; Alt+Space opens
 * the system menu; Alt and a letter opens the bar item it names, and a
 * letter nothing names asks the owner and, unanswered, ends the loop
 * twice over, as Windows 95 tells it (Q27KMENU).
 */
void user32_menu_keyboard_track(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    if (user32_window(hwnd) == NULL || !gui_op_may_block(call->op)) {
        return;
    }

    MenuLoop loop;

    begin(&loop, call, hwnd);
    if (bar_count(&loop) == 0) {
        loop.bar = 0;
    }
    take_system_menu(&loop);
    if (loop.bar == 0 && loop.system == 0) {
        return;
    }

    start(&loop, initial_menu(&loop), false);

    menu_outcome_t outcome = MenuGoOn;

    if (character == 0) {
        select_bar_item(&loop, loop.bar != 0 ? 0 : SYSTEM_POSITION, false);
    } else if (character == ' ' && loop.system == 0) {
        /* No system menu to open, and nobody to ask (PROVISIONAL). */
        (void) system_sound_request(MB_OK);
        outcome = MenuCancelled;
    } else {
        outcome = bar_letter(&loop, character);
        if (outcome != MenuGoOn) {
            finish(&loop, false);
            user32_send(call, hwnd, WM_MENUSELECT, pack(0, MENU_CLOSED), 0, NULL);
            user32_send(call, hwnd, WM_EXITMENULOOP, FALSE, 0, NULL);
            conclude(&loop, outcome);
            return;
        }
    }

    /* With nothing selected, after an owner's answer that names no place too, the loop is over. */
    if (loop.bar_item != GUI_MENU_NO_POSITION) {
        outcome = run(&loop, true);
    }
    finish(&loop, false);
    conclude(&loop, outcome);
}

/*
 * The popup opens with its top left at the point unless the flags say
 * otherwise, and nothing selected. TPM_RETURNCMD answers the command, or 0
 * (Q20MENU, track_*). Without it the command chosen is posted, and the
 * answer is TRUE once the popup opened, whether anything was chosen or not
 * (Q43USER, track3: TRUE for a popup Esc closed); a popup that cannot open
 * answers FALSE (PROVISIONAL). TPM_RIGHTBUTTON lets the right button choose
 * too (Q26RBTN). Only the caller's own window can own the menu.
 */
BOOL WINAPI u32_TrackPopupMenuEx(DWORD hMenu, DWORD uFlags, LONG x, LONG y, DWORD hWnd,
                                 const void *lptpm)
{
    GuiCall call;
    BOOL answer = FALSE;
    TPMPARAMS params;

    /* A TPMPARAMS of another size is refused at once: no loop, the last error kept (82:847-858). */
    if (lptpm != NULL &&
        (!process_copy_in(&params, lptpm, sizeof(params)) || params.cbSize != sizeof(params))) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpTrack);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid &&
        gui_menu_find(menus(), hMenu) != NULL) {
        bool opened;
        uint32_t chosen =
            user32_track_popup_menu(&call, hMenu, uFlags, x, y,
                                    lptpm != NULL ? &params.rcExclude : NULL, hWnd, false, &opened);

        if ((uFlags & TPM_RETURNCMD) != 0) {
            answer = chosen;
        } else {
            if (chosen != 0) {
                post_command(&call, hWnd, (uint16_t) chosen);
            }
            answer = opened ? TRUE : FALSE;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * TrackPopupMenuEx without its TPMPARAMS; the rectangle and the reserved word
 * are not looked at (PROVISIONAL).
 */
BOOL WINAPI u32_TrackPopupMenu(DWORD hMenu, DWORD uFlags, LONG x, LONG y, LONG nReserved,
                               DWORD hWnd, const RECT *prcRect)
{
    (void) nReserved;
    (void) prcRect;

    return u32_TrackPopupMenuEx(hMenu, uFlags, x, y, hWnd, NULL);
}
