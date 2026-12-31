/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_mdi.h"
#include "gui_metrics.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * The multiple document interface (Q40MDI and Q41MDIB; PROVISIONAL where they
 * are silent): a frame, the client window of the MDICLIENT class inside it,
 * and the client's children, whose procedures fall back on DefFrameProcA and
 * DefMDIChildProcA. The client keeps what there is to keep (GuiMdiClient). A
 * child is activated by the WM_CHILDACTIVATE a placement sends the one it
 * raises, or by the focus, both of which DefMDIChildProcA answers: whatever
 * else asks for it only raises the child.
 */

/* SetWindowPos's flags for a child brought up where it is. */
#define BRING_UP (SWP_NOSIZE | SWP_NOMOVE)

/* A scroll bar's unit, in pixels (Q40MDI bars). */
#define BAR_UNIT 8

/* A dialog's own styles, and a control Tab stops at. */
#define DS_MODALFRAME 0x0080U
#define WS_TABSTOP 0x00010000U

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFU) | (high << 16);
}

static GuiWindows *all_windows(void)
{
    return &user32_desktop()->windows;
}

static GuiMenus *all_menus(void)
{
    return &user32_desktop()->menus;
}

/* The window, when it is an MDI client, or NULL. */
static GuiWindow *client_window(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    return window != NULL && window->mdi.made ? window : NULL;
}

/* The client a window is a child of, or NULL. */
static GuiWindow *client_of(uint32_t child)
{
    const GuiWindow *window = user32_window(child);

    return window != NULL ? client_window(window->parent) : NULL;
}

static uint32_t frame_menu(uint32_t client_hwnd)
{
    const GuiWindow *client = client_window(client_hwnd);
    const GuiWindow *frame = client != NULL ? user32_window(client->parent) : NULL;

    return frame != NULL ? frame->menu : 0;
}

/* A child's place in the Window menu's list: its id, counted from the first one's. */
static uint32_t number_of(const GuiWindow *client, const GuiWindow *child)
{
    return (child->id - client->mdi.first_id) & 0xFFFFU;
}

static GuiWindow *child_numbered(const GuiWindow *client, uint32_t number)
{
    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(all_windows(), client, depth);

        if (child == NULL || number_of(client, child) == (number & 0xFFFFU)) {
            return child;
        }
    }
}

static void set_number(const GuiWindow *client, GuiWindow *child, uint32_t number)
{
    child->id = (client->mdi.first_id + number) & 0xFFFFU;
}

/* A child takes the last number, and those after its own close the gap. */
static void number_last(const GuiWindow *client, GuiWindow *child)
{
    uint32_t number = number_of(client, child);

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *other = gui_window_child_at(all_windows(), client, depth);

        if (other == NULL) {
            break;
        }
        if (number_of(client, other) > number) {
            set_number(client, other, number_of(client, other) - 1U);
        }
    }
    set_number(client, child, client->mdi.children - 1U);
}

/*
 * The client's scroll bars are seen to by a message it posts itself, one
 * however many of its children moved meanwhile, and none while it moves them
 * itself (Q40MDI mk_a to outside, tile_v).
 */
static void ask_for_bars(GuiWindow *client, bool icons_aside)
{
    if (!client->mdi.bars_asked && !client->mdi.moving && !client->destroying) {
        client->mdi.bars_asked =
            user32_post_window(client->hwnd, USER32_WM_MDI_BARS, icons_aside ? 1U : 0U, 0);
    }
}

/*
 * The smallest rectangle around the client's visible children, from its
 * corner, its icons left out when they are about to be arranged; empty with a
 * maximized child, which needs no bars.
 */
static RECT children_bounds(const GuiWindow *client, bool icons_aside)
{
    RECT bounds = {0, 0, 0, 0};

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(all_windows(), client, depth);

        if (child == NULL) {
            return bounds;
        }
        if (!child->visible || (icons_aside && (child->style & WS_MINIMIZE) != 0)) {
            continue;
        }
        if ((child->style & WS_MAXIMIZE) != 0) {
            return (RECT) {0, 0, 0, 0};
        }
        bounds = gui_rect_union(
            bounds, gui_rect_offset(child->window, -client->client.left, -client->client.top));
    }
}

static void set_bar(GuiWindow *client, uint32_t bar, const GuiMdiBar *needed)
{
    GuiScrollChange change = {
        .mask = GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS,
        .min = needed->min,
        .max = needed->max,
        .page = (uint32_t) needed->page,
    };
    gui_scroll_visibility_t visibility;

    (void) gui_scrollbar_set(&client->scroll[bar], &change, &visibility);
}

/*
 * The bars @p across and @p down allow, reckoned again from where the
 * children are. The frame is drawn again only when one comes or goes: the
 * thumb of one that stays is not (Q40MDI bars).
 */
static void reckon_bars(const GuiCall *call, uint32_t hwnd, bool across, bool down,
                        bool icons_aside)
{
    GuiWindow *client = client_window(hwnd);

    if (client == NULL || (client->style & WS_MINIMIZE) != 0) {
        return;
    }

    uint32_t style = client->style;
    int32_t width = client->client.right - client->client.left;
    int32_t height = client->client.bottom - client->client.top;

    if (down && (style & WS_VSCROLL) != 0) {
        width += GUI_SCROLL_SIZE;
    }
    if (across && (style & WS_HSCROLL) != 0) {
        height += GUI_SCROLL_SIZE;
    }

    GuiMdiBars bars =
        gui_mdi_bars(width, height, children_bounds(client, icons_aside), across, down);

    if (across) {
        style = bars.across.shown ? style | WS_HSCROLL : style & ~WS_HSCROLL;
    }
    if (down) {
        style = bars.down.shown ? style | WS_VSCROLL : style & ~WS_VSCROLL;
    }
    set_bar(client, SB_HORZ, &bars.across);
    set_bar(client, SB_VERT, &bars.down);
    if (style != client->style) {
        client->style = style;
        user32_reframe(call, hwnd);
    }
}

/*
 * What the client posted itself: put off while it moves its children, whose
 * bars it then sees to by itself, the word of it kept. So it is in a client
 * that may show no bar, which posts itself no other.
 */
static void on_bars(const GuiCall *call, GuiWindow *client, bool icons_aside)
{
    uint32_t hwnd = client->hwnd;

    if (client->mdi.moving || (!client->mdi.across && !client->mdi.down)) {
        return;
    }
    reckon_bars(call, hwnd, client->mdi.across, client->mdi.down, icons_aside);
    client = client_window(hwnd);
    if (client != NULL) {
        client->mdi.bars_asked = false;
    }
}

/* A bar moves every child with what the client shows; let go, it is reckoned again. */
static void on_scroll(const GuiCall *call, uint32_t hwnd, uint32_t bar, uint32_t code,
                      int32_t thumb)
{
    GuiWindow *client = client_window(hwnd);

    if (code == GUI_SB_ENDSCROLL) {
        reckon_bars(call, hwnd, bar == SB_HORZ, bar == SB_VERT, false);
        return;
    }

    int32_t from = client->scroll[bar].pos;
    GuiScrollChange change = {.mask = GUI_SIF_POS,
                              .pos = gui_mdi_scrolled(&client->scroll[bar], code, thumb)};
    int32_t step = (from - change.pos) * BAR_UNIT;

    if (step == 0) {
        return;
    }

    client->mdi.moving = true;
    user32_scroll_change(call, hwnd, bar, &change);
    user32_scroll_children(call, hwnd, bar == SB_HORZ ? step : 0, bar == SB_VERT ? step : 0);
    client = client_window(hwnd);
    if (client != NULL) {
        client->mdi.moving = false;
    }
}

/* The Window menu's list goes: the last separator and all after it, when the list follows it. */
static void take_list_out(const GuiWindow *client)
{
    GuiMenu *menu = gui_menu_find(all_menus(), client->mdi.window_menu);
    uint32_t first = menu != NULL ? menu->count : 0;

    while (first != 0 && (menu->items[first - 1U].flags & GUI_MF_SEPARATOR) == 0) {
        first--;
    }
    if (first == 0 || first == menu->count ||
        gui_menu_item_answer_id(&menu->items[first]) != client->mdi.first_id) {
        return;
    }
    while (menu->count >= first) {
        gui_menu_take_out(all_menus(), (GuiMenuPlace) {menu, menu->count - 1U}, false);
    }
}

static void line_of(const GuiWindow *child, uint32_t line, char *out)
{
    gui_mdi_line_text(out, line, gui_window_text(all_windows(), child));
}

/* Hidden, a child has no line in a client whose children may be made so; disabled, in none. */
static bool has_line(const GuiWindow *client, const GuiWindow *child)
{
    return (child->visible || (client->style & MDIS_ALLCHILDSTYLES) == 0) &&
           (child->style & WS_DISABLED) == 0;
}

static void append_line(uint32_t menu, const GuiWindow *child, uint32_t line)
{
    char text[GUI_MDI_LINE_SIZE];

    line_of(child, line, text);
    (void) gui_menu_append(all_menus(), menu, 0U, child->id, text);
}

static GuiWindow *number_line(const GuiWindow *client, uint32_t line, uint32_t *left)
{
    while (*left > 0U) {
        GuiWindow *child = child_numbered(client, line);

        if (child == NULL || has_line(client, child)) {
            (*left)--;
            return child;
        }

        /* The others close up, so the same number then belongs to the next child. */
        number_last(client, child);
        (*left)--;
    }

    return NULL;
}

/*
 * Puts the children without a line behind the others, and answers how many have one.
 * It stops at the tenth with a line, for the menu needs no id behind that one's.
 */
static uint32_t number_listed_first(const GuiWindow *client)
{
    uint32_t left = client->mdi.children;
    uint32_t lines = 0U;

    while (lines <= GUI_MDI_LISTED && number_line(client, lines, &left) != NULL) {
        lines++;
    }

    return lines;
}

/*
 * The active child may have no line in the menu, but an item of the program's own can
 * have its id and is then checked. So this does not depend on what was listed.
 */
static void check_active_item(const GuiWindow *client)
{
    const GuiWindow *active = user32_window(client->mdi.active);

    if (active != NULL) {
        (void) gui_menu_check(all_menus(), client->mdi.window_menu, active->id, GUI_MF_CHECKED);
    }
}

/*
 * What the Window menu shows of the children, at its end: a separator, up to nine
 * of them, and one line more for all the others (Q40MDI places, Q41MDIB many).
 * The ids of the lines have no gaps, for a child without a line that came before
 * the last one shown has its id behind all others.
 */
static void put_list_in(const GuiWindow *client)
{
    uint32_t menu = client->mdi.window_menu;
    uint32_t lines = number_listed_first(client);

    if (menu == 0U) {
        return;
    }

    if (lines > 0U) {
        (void) gui_menu_append(all_menus(), menu, GUI_MENU_SEPARATOR, 0U, NULL);
    }

    /* Every number below lines has a child, since the numbering has just met it there. */
    for (uint32_t line = 0U; line < lines && line < GUI_MDI_LISTED; line++) {
        append_line(menu, child_numbered(client, line), line);
    }
    if (lines > GUI_MDI_LISTED) {
        const GuiWindow *tenth = child_numbered(client, GUI_MDI_LISTED);

        (void) gui_menu_append(all_menus(), menu, 0U, tenth->id, "&More Windows...");
    }

    check_active_item(client);
}

/* A child's line says its title as it is now, and is checked if it is the active one. */
static void write_line(const GuiWindow *client, const GuiWindow *child)
{
    uint32_t line = number_of(client, child);
    char text[GUI_MDI_LINE_SIZE];
    GuiMenuPlace place;

    if (line >= GUI_MDI_LISTED ||
        !gui_menu_locate(all_menus(), frame_menu(client->hwnd), child->id, false, &place)) {
        return;
    }

    uint32_t flags = place.menu->items[place.position].flags;

    line_of(child, line, text);
    (void) gui_menu_modify(all_menus(), place,
                           child->hwnd == client->mdi.active ? flags | GUI_MF_CHECKED : flags,
                           (uint16_t) child->id, 0, text, 0);
}

/*
 * The active child always has a line of its own: one past the ninth changes
 * numbers with the one on it, for good (Q41MDIB many).
 */
static void check_line(const GuiWindow *client, GuiWindow *child)
{
    uint32_t number = number_of(client, child);
    GuiWindow *last = number >= GUI_MDI_LISTED ? child_numbered(client, GUI_MDI_LISTED - 1U) : NULL;

    if (last != NULL) {
        set_number(client, last, number);
        set_number(client, child, GUI_MDI_LISTED - 1U);
        write_line(client, child);
    } else {
        (void) gui_menu_check(all_menus(), client->mdi.window_menu, child->id, GUI_MF_CHECKED);
    }
}

/*
 * The frame's text is its own title, then the maximized child's in brackets,
 * "Q41 - [a]" (Q41MDIB max), kept as its text at once, whatever its window
 * procedure would make of a WM_SETTEXT.
 */
static void compose_title(const GuiWindow *client)
{
    GuiWindows *windows = all_windows();
    GuiWindow *frame = user32_window(client->parent);
    const GuiWindow *child = user32_window(client->mdi.maximized);
    char title[GUI_MDI_TITLE_SIZE];

    if (frame != NULL) {
        gui_mdi_frame_title(title, gui_window_run_text(windows, client->mdi.title),
                            child != NULL ? gui_window_text(windows, child) : "");
        (void) gui_window_text_set(windows, frame, title);
    }
}

/* The frame's text now is its own title, which the client keeps. */
static void keep_own_title(GuiWindow *client)
{
    GuiWindows *windows = all_windows();
    const GuiWindow *frame = user32_window(client->parent);
    const char *text = frame != NULL ? gui_window_text(windows, frame) : "";
    uint32_t size = (uint32_t) strlen(text) + 1U;

    if (gui_text_store_reserve(&windows->texts, &client->mdi.title, size)) {
        /* The room it took may have moved the frame's text. */
        text = frame != NULL ? gui_window_text(windows, frame) : "";
        memcpy(gui_text_store_at(&windows->texts, client->mdi.title), text, size);
    }
}

/* A child was maximized, or is that no longer: the frame is drawn again whole (Q41MDIB max). */
static void show_title(const GuiCall *call, uint32_t client_hwnd)
{
    const GuiWindow *client = client_window(client_hwnd);

    if (client == NULL) {
        return;
    }

    uint32_t frame = client->parent;

    compose_title(client);
    user32_reframe(call, frame);

    const GuiWindow *window = user32_window(frame);

    if (window != NULL && window->visible) {
        user32_shell_tell_listed(HSHELL_REDRAW, window);
    }
}

/* The three buttons a maximized child has at the bar's end, after its icon at the start. */
#define BAR_BUTTONS 3U

/*
 * The maximized child's caption is out of sight, so the frame's menu bar has
 * its system menu, behind its icon, before the program's items, and its three
 * buttons after them, those it cannot use grayed (Q41MDIB max). A frame with
 * no menu shows none of it, nor does one for a child with no system menu. The
 * child's own caption is without them meanwhile.
 */
static void put_bar_in(const GuiCall *call, uint32_t handle, uint32_t child)
{
    GuiWindow *window = user32_window(child);
    const GuiMenu *menu = gui_menu_find(all_menus(), handle);
    uint32_t popup = window != NULL ? user32_system_popup(window) : 0;

    if (menu == NULL || popup == 0) {
        return;
    }

    bool minimizes = (window->style & WS_MINIMIZEBOX) != 0;
    GuiMenuItem icon = {
        .flags = GUI_MF_BITMAP | GUI_MF_POPUP,
        .own_id = true,
        .submenu = popup,
        .bitmap = GUI_MENU_PICTURE_SYSTEM,
        .data = child,
    };
    GuiMenuItem buttons[BAR_BUTTONS] = {
        {.flags = GUI_MF_BITMAP | GUI_MF_RIGHTJUSTIFY,
         .id = SC_MINIMIZE,
         .bitmap = minimizes ? GUI_MENU_PICTURE_MINIMIZE : GUI_MENU_PICTURE_MINIMIZE_GRAYED},
        {.flags = GUI_MF_BITMAP, .id = SC_RESTORE, .bitmap = GUI_MENU_PICTURE_RESTORE},
        {.flags = GUI_MF_BITMAP,
         .id = SC_CLOSE,
         .bitmap = window->close_grayed ? GUI_MENU_PICTURE_CLOSE_GRAYED : GUI_MENU_PICTURE_CLOSE},
    };

    (void) gui_menu_put(all_menus(), handle, 0, &icon);
    for (uint32_t index = 0; index < BAR_BUTTONS; index++) {
        (void) gui_menu_put(all_menus(), handle, menu->count, &buttons[index]);
    }
    window->style &= ~WS_SYSMENU;
    user32_reframe(call, child);
}

static bool drop_bar_items(uint32_t handle)
{
    GuiMenu *menu = gui_menu_find(all_menus(), handle);

    if (menu == NULL || menu->count <= BAR_BUTTONS ||
        gui_menu_item_answer_id(&menu->items[menu->count - 1U]) != SC_CLOSE) {
        return false;
    }
    gui_menu_take_out(all_menus(), (GuiMenuPlace) {menu, 0}, false);
    for (uint32_t index = 0; index < BAR_BUTTONS; index++) {
        gui_menu_take_out(all_menus(), (GuiMenuPlace) {menu, menu->count - 1U}, false);
    }

    return true;
}

/* They go from the bar, and the child's own caption has its menu and buttons again. */
static void take_bar_out(const GuiCall *call, uint32_t handle, uint32_t child)
{
    GuiWindow *window = user32_window(child);

    if (drop_bar_items(handle) && window != NULL) {
        window->style |= WS_SYSMENU;
        user32_reframe(call, child);
    }
}

/* Where a maximized child goes, its own client filling its parent's (Q41MDIB max: -4,-23). */
static RECT maximized_place(const GuiWindow *child, int32_t width, int32_t height)
{
    return gui_metrics_adjust(child->style, child->ex_style, (RECT) {0, 0, width, height});
}

/*
 * A child was maximized: its menu and buttons go in the bar, and the one that
 * was maximized before it goes back where it was, unseen (Q41MDIB max and
 * max_next).
 */
static void take_maximized(const GuiCall *call, uint32_t client_hwnd, uint32_t child)
{
    GuiWindow *client = client_window(client_hwnd);
    uint32_t before = client->mdi.maximized;

    client->mdi.replacing = true;
    client->mdi.moving = true;
    if (before != 0) {
        user32_send(call, before, WM_SETREDRAW, FALSE, 0, NULL);
        take_bar_out(call, frame_menu(client_hwnd), before);
        user32_restore_behind(call, before);
        user32_send(call, before, WM_SETREDRAW, TRUE, 0, NULL);
    }

    client = client_window(client_hwnd);
    if (client == NULL) {
        return;
    }
    client->mdi.maximized = user32_window(child) != NULL ? child : 0;
    put_bar_in(call, frame_menu(client_hwnd), child);
    show_title(call, client_hwnd);

    client = client_window(client_hwnd);
    if (client != NULL) {
        client->mdi.replacing = false;
        client->mdi.moving = false;
    }
}

/* The child on top hears that it is to be the active one once another is an icon (Q41MDIB). */
static void activate_topmost(const GuiCall *call, const GuiWindow *client)
{
    if (gui_window_root(all_windows(), client)->hwnd != user32_desktop()->active) {
        return;
    }
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(all_windows(), client, depth);

        if (child == NULL) {
            return;
        }
        if (child->visible) {
            user32_send(call, child->hwnd, WM_CHILDACTIVATE, 0, 0, NULL);
            return;
        }
    }
}

/*
 * A child that changes its size loses the state first, so one that the program gives
 * another child in the calls is kept. One that is destroyed keeps it until its buttons
 * have left the bar.
 */
static void end_maximized(const GuiCall *call, uint32_t client_hwnd, uint32_t child, bool destroyed)
{
    GuiWindow *client = client_window(client_hwnd);

    if (client == NULL || client->mdi.maximized != child) {
        return;
    }

    /*
     * On destruction the frame shows the state of the active child only, so for another
     * it has nothing to undo. The program may activate one in the calls below, but the
     * title follows anyway.
     */
    bool shown = !destroyed || client->mdi.active == child;

    if (!destroyed) {
        client->mdi.maximized = 0U;
    }
    if (shown) {
        take_bar_out(call, frame_menu(client_hwnd), child);
    }
    if (destroyed) {
        client = client_window(client_hwnd);
        if (client != NULL) {
            client->mdi.maximized = 0U;
        }
    }
    if (shown) {
        show_title(call, client_hwnd);
    }
}

/*
 * What a child's WM_SIZE changes for the client and for the children beside it.
 * A child that is maximized no longer has lost that state before its buttons leave
 * the frame's menu bar (PROVISIONAL), and the frame's title follows last.
 */
static void on_child_sized(const GuiCall *call, uint32_t hwnd, uint32_t how)
{
    GuiWindow *client = client_of(hwnd);

    if (client == NULL) {
        return;
    }

    uint32_t client_hwnd = client->hwnd;

    switch (how) {
    case SIZE_MAXIMIZED:
        if (client->mdi.maximized == hwnd) {
            return;
        }
        take_maximized(call, client_hwnd, hwnd);
        break;
    case SIZE_MINIMIZED:
        if (!client->mdi.replacing) {
            end_maximized(call, client_hwnd, hwnd, false);
        }
        client = client_window(client_hwnd);
        if (client != NULL) {
            activate_topmost(call, client);
        }
        break;
    default:
        if (!client->mdi.replacing) {
            end_maximized(call, client_hwnd, hwnd, false);
        }
        break;
    }

    client = client_window(client_hwnd);
    if (client != NULL) {
        ask_for_bars(client, false);
    }
}

/*
 * The focus goes to the client, which hands it to its active child; a client
 * that has it already is told of it by itself (Q40MDI mk_a: WM_SETFOCUS to
 * the client from the client).
 */
static void focus_client(const GuiCall *call, uint32_t hwnd)
{
    if (user32_desktop()->focus == hwnd) {
        user32_send(call, hwnd, WM_SETFOCUS, hwnd, 0, NULL);
    } else {
        user32_set_focus(call, hwnd);
    }
}

/*
 * With another child maximized, the one that becomes the active one is
 * maximized in its place; one that cannot be, having no maximize box, has it
 * put back where it was instead.
 */
static void pass_maximized(const GuiCall *call, GuiWindow *client, uint32_t child)
{
    const GuiWindow *window = user32_window(child);

    if (window != NULL && (window->style & WS_MAXIMIZEBOX) != 0) {
        client->mdi.active = child;
        user32_show_command(call, child, SW_SHOWMAXIMIZED);
    } else {
        user32_show_command(call, client->mdi.maximized, SW_SHOWNORMAL);
    }
}

typedef struct
{
    uint32_t client;
    uint32_t going;
    uint32_t coming;
    bool frame_active;
} ActiveChange;

/* Only in an active frame does the old child's refusal count. */
static bool old_lets_go(const GuiCall *call, const ActiveChange *change)
{
    if (change->going == 0U) {
        return true;
    }

    uint32_t answer = 0U;

    user32_send(call, change->going, WM_NCACTIVATE, 0U, 0U, &answer);

    return answer != 0U || !change->frame_active;
}

static void tell_old(const GuiCall *call, const ActiveChange *change)
{
    if (user32_window(change->going) != NULL) {
        user32_send(call, change->going, WM_MDIACTIVATE, change->going, change->coming, NULL);
    }
}

static void uncheck_old(const ActiveChange *change)
{
    const GuiWindow *client = client_window(change->client);
    const GuiWindow *old = user32_window(change->going);

    if (client != NULL && client->mdi.window_menu != 0U && old != NULL) {
        (void) gui_menu_check(all_menus(), client->mdi.window_menu, old->id, 0U);
    }
}

static void check_new(const GuiWindow *client)
{
    GuiWindow *active = user32_window(client->mdi.active);

    if (client->mdi.window_menu != 0U && active != NULL) {
        check_line(client, active);
    }
}

/* The client may be gone after any of these calls, and focus_client allows for that itself. */
static void bring_new_up(const GuiCall *call, const ActiveChange *change)
{
    (void) user32_set_window_pos(call, change->coming, HWND_TOP, 0, 0, 0, 0,
                                 BRING_UP | SWP_NOACTIVATE);

    if (!change->frame_active) {
        return;
    }
    if (user32_window(change->coming) != NULL) {
        user32_send(call, change->coming, WM_NCACTIVATE, 1U, 0U, NULL);
    }
    focus_client(call, change->client);
}

/* The program may have activated yet another child, and then that one gets the message. */
static void tell_new(const GuiCall *call, const ActiveChange *change)
{
    const GuiWindow *client = client_window(change->client);

    if (client != NULL && user32_window(client->mdi.active) != NULL) {
        user32_send(call, client->mdi.active, WM_MDIACTIVATE, change->going, change->coming, NULL);
    }
}

/* Answers the client, or NULL when it is gone, since passing the state runs program code. */
static GuiWindow *hand_maximized_over(const GuiCall *call, uint32_t client_hwnd, uint32_t child)
{
    GuiWindow *client = client_window(client_hwnd);

    if (client == NULL || client->mdi.maximized == 0U || client->mdi.maximized == child) {
        return client;
    }
    pass_maximized(call, client, child);

    return client_window(client_hwnd);
}

/*
 * Another child is active from now on, or none with 0. In an active frame the one
 * that goes may refuse, with 0 for its WM_NCACTIVATE. WM_MDIACTIVATE reaches it
 * right after that, even without the client, and then its line in the Window menu
 * loses its check mark, only this once: a mark the program gives it later stays.
 * The one that comes hears it last, when it is on top and, in an active frame, has
 * an active caption and the focus (Q40MDI mk_b and act_msg, Q41MDIB max_next). The
 * caption and the focus follow even if the client goes while the new one comes up,
 * but that last message does not. A client without a parent counts as in an active
 * frame while no window is active.
 */
static void activate_child(const GuiCall *call, uint32_t client_hwnd, uint32_t child)
{
    GuiWindow *client = client_window(client_hwnd);
    const GuiWindow *window = user32_window(child);

    if (client == NULL || client->mdi.active == child) {
        return;
    }
    if (window != NULL && (window->style & WS_DISABLED) != 0U) {
        return;
    }

    /* The messages may change which window is active, but the state at the start counts. */
    const ActiveChange change = {
        .client = client_hwnd,
        .going = user32_window(client->mdi.active) != NULL ? client->mdi.active : 0U,
        .coming = child,
        .frame_active = client->parent == user32_desktop()->active,
    };

    if (!old_lets_go(call, &change)) {
        return;
    }
    tell_old(call, &change);
    uncheck_old(&change);

    client = hand_maximized_over(call, client_hwnd, child);
    if (client == NULL) {
        return;
    }

    /* Looked up only now, since the child may have been destroyed by any of the above. */
    bool present = user32_window(child) != NULL;

    client->mdi.active = present ? child : 0U;
    check_new(client);
    if (present) {
        bring_new_up(call, &change);
        tell_new(call, &change);
    } else if (change.frame_active) {
        user32_set_focus(call, client_hwnd);
    }
}

/* A child asked for: brought up, which activates it. */
static void bring_up(const GuiCall *call, uint32_t child)
{
    (void) user32_set_window_pos(call, child, HWND_TOP, 0, 0, 0, 0, BRING_UP);
}

static bool takes_turn(const GuiWindow *child)
{
    return child->visible && !child->destroying && (child->style & WS_DISABLED) == 0;
}

/*
 * The child whose turn comes after @p from's: the next one down the stacking
 * order, or @p back the one over it, round the order; hidden and disabled
 * ones are passed by. 0 when there is no other.
 */
static uint32_t next_child(const GuiWindow *client, uint32_t from, bool back)
{
    uint32_t found = 0;
    bool passed = false;

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(all_windows(), client, depth);

        if (child == NULL) {
            return found;
        }
        if (child->hwnd == from) {
            /* What was found so far is the one over it, for the way back. */
            if (back && found != 0) {
                return found;
            }
            passed = true;
        } else if (takes_turn(child)) {
            if (!back && passed) {
                return child->hwnd;
            }
            if (back || found == 0) {
                found = child->hwnd;
            }
        }
    }
}

/*
 * WM_MDINEXT: the next child comes up and the one it follows goes under them
 * all, in one placement; the way back only brings the lowest one up (Q40MDI
 * next). With a maximized child the client is not seen meanwhile, and is then
 * shown again, which draws the new one once (Q41MDIB max_next, btn_close).
 */
static void on_next(const GuiCall *call, uint32_t hwnd, uint32_t from, bool back)
{
    GuiWindow *client = client_window(hwnd);

    if (from == 0) {
        from = client->mdi.active;
    }

    uint32_t next = client_of(from) == client ? next_child(client, from, back) : 0;
    bool unseen = client->mdi.maximized != 0;

    if (next == 0) {
        return;
    }
    if (unseen) {
        client->visible = false;
    }
    if (back) {
        bring_up(call, next);
    } else {
        user32_cycle_children(call, next, from);
    }
    if (unseen) {
        user32_show_command(call, hwnd, SW_SHOW);
    }
}

static bool is_active_child(uint32_t client_hwnd, uint32_t child)
{
    const GuiWindow *client = client_window(client_hwnd);

    return client != NULL && client->mdi.active == child;
}

/* A child that is still active after the next one was asked has no successor. */
static void hand_activity_on(const GuiCall *call, uint32_t client_hwnd, uint32_t child)
{
    if (is_active_child(client_hwnd, child)) {
        on_next(call, client_hwnd, child, false);
    }
    if (is_active_child(client_hwnd, child)) {
        user32_show_command(call, child, SW_HIDE);
    }
}

/*
 * The count is 0 already for a child that a WM_MDIDESTROY from inside this one has
 * counted out, and for one that goes while it is being made.
 */
static void count_child_out(const GuiCall *call, uint32_t client_hwnd)
{
    GuiWindow *client = client_window(client_hwnd);

    if (client != NULL && client->mdi.children > 0U) {
        client->mdi.children--;
        user32_send(call, client_hwnd, WM_MDIREFRESHMENU, 0U, 0U, NULL);
    }
}

/*
 * WM_MDIDESTROY: the next child is active before this one goes. Without another
 * it is hidden, and no child is active. If it is still the maximized one, it keeps
 * that state until its buttons have left the frame's menu bar (PROVISIONAL). While
 * it is destroyed it has the last id, which its WM_PARENTNOTIFY names (Q40MDI
 * mdidestroy, Q41MDIB btn_close), and the Window menu has been refreshed without
 * it, unless the client counted no child any more.
 */
static void on_destroy(const GuiCall *call, uint32_t hwnd, uint32_t child)
{
    GuiWindow *client = client_window(hwnd);
    GuiWindow *window = user32_window(child);

    if (client == NULL || window == NULL || client_of(child) != client) {
        return;
    }

    number_last(client, window);
    hand_activity_on(call, hwnd, child);
    end_maximized(call, hwnd, child, true);

    /* The steps above run program code, and a child it has activated meanwhile stays active. */
    if (is_active_child(hwnd, child)) {
        activate_child(call, hwnd, 0U);
    }

    count_child_out(call, hwnd);
    if (user32_window(child) != NULL) {
        (void) user32_destroy_window(call, child);
    }

    client = client_window(hwnd);
    if (client != NULL) {
        ask_for_bars(client, false);
    }
}

/* CLIENTCREATESTRUCT, which the client's lpCreateParams points at, says what it lists and how. */
static void on_client_created(GuiWindow *client, uint32_t lparam)
{
    CREATESTRUCTA create;
    CLIENTCREATESTRUCT asked;

    keep_own_title(client);
    if (process_copy_in(&create, (const void *) (uintptr_t) lparam, sizeof(create)) &&
        process_copy_in(&asked, (const void *) (uintptr_t) create.lpCreateParams, sizeof(asked))) {
        client->mdi.window_menu = asked.hWindowMenu;
        client->mdi.first_id = (uint16_t) asked.idFirstChild;
    }
}

/* A client that goes leaves the frame's menus as they were before it had children. */
static void on_client_destroyed(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *client = client_window(hwnd);

    if (client->mdi.maximized != 0) {
        take_bar_out(call, frame_menu(hwnd), client->mdi.maximized);
        client = client_window(hwnd);
    }
    if (client != NULL) {
        take_list_out(client);
    }
}

/* WM_MDICREATE: MDICREATESTRUCTA's window, made as CreateWindowExA makes one for a client. */
static uint32_t on_make_child(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    MDICREATESTRUCTA asked;

    if (!process_copy_in(&asked, (const void *) (uintptr_t) lparam, sizeof(asked))) {
        return 0;
    }

    uint32_t module = user32_module_of(asked.hOwner);

    User32Create request = {
        .ex_style = WS_EX_MDICHILD,
        .window_class = user32_find_class(call, (const char *) (uintptr_t) asked.szClass, module),
        .style = asked.style,
        .x = asked.x,
        .y = asked.y,
        .width = asked.cx,
        .height = asked.cy,
        .parent = hwnd,
        .instance = module,
        .param = asked.lParam,
        .name_address = asked.szTitle,
        .class_address = asked.szClass,
    };

    return user32_create_window(call, &request);
}

/*
 * What a child has whatever it asks for, and the only window styles it may ask
 * for besides those of its class (Q121MDI).
 */
#define CHILD_STYLE (WS_CHILD | WS_CLIPSIBLINGS)
#define CHILD_ALWAYS (CHILD_STYLE | WS_VISIBLE | WS_OVERLAPPEDWINDOW)
#define CHILD_MAY                                                                                  \
    (WS_MINIMIZE | WS_MAXIMIZE | WS_DISABLED | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL)
#define CLASS_STYLES 0x0000FFFFU

static uint32_t child_style(const GuiWindow *client, uint32_t asked)
{
    if ((client->style & MDIS_ALLCHILDSTYLES) != 0) {
        return asked | CHILD_STYLE;
    }

    return (asked & (CHILD_MAY | CLASS_STYLES)) | CHILD_ALWAYS;
}

/*
 * The place and the sizes that a child leaves to its client (Q40MDI places),
 * each size by itself, one of 0 too (Q121MDI).
 */
static void place_child(const GuiWindow *client, const User32Create *asked, User32Create *request)
{
    RECT place =
        gui_mdi_default_place(client->client.right - client->client.left,
                              client->client.bottom - client->client.top, client->mdi.placed);

    if (asked->x == GUI_USE_DEFAULT) {
        request->x = place.left;
        request->y = place.top;
    }
    if (asked->width == GUI_USE_DEFAULT || asked->width == 0) {
        request->width = place.right - place.left;
    }
    if (asked->height == GUI_USE_DEFAULT || asked->height == 0) {
        request->height = place.bottom - place.top;
    }
}

bool user32_mdi_child_request(const GuiCall *call, const User32Create *asked, User32Create *request,
                              MDICREATESTRUCTA *told)
{
    GuiWindow *client =
        (asked->ex_style & WS_EX_MDICHILD) != 0 ? client_window(asked->parent) : NULL;

    if (client == NULL || asked->window_class == NULL) {
        return false;
    }

    uint32_t client_hwnd = client->hwnd;
    uint32_t maximized = client->mdi.maximized;

    *told = (MDICREATESTRUCTA) {
        .szClass = asked->class_address,
        .szTitle = asked->name_address,
        .hOwner = asked->instance,
        .x = asked->x,
        .y = asked->y,
        .cx = asked->width,
        .cy = asked->height,
        .style = asked->style,
        .lParam = asked->param,
    };
    *request = *asked;
    request->style = child_style(client, asked->style);
    request->mdi = told;
    place_child(client, asked, request);

    /* A client that takes any style takes no pop-up, and its maximized child stays so (Q121MDI). */
    if ((request->style & WS_POPUP) != 0) {
        request->window_class = NULL;
        return true;
    }

    /*
     * The maximized child goes back where it was before a shown one is made
     * (Q41MDIB max_new), undrawn where that is maximized too (Q121MDI). The new
     * one's class is looked for after that: the program may have dropped it, or
     * registered it anew, as it heard of the other's size (Q121CLS mdi).
     */
    if (maximized != 0 && (request->style & WS_VISIBLE) != 0) {
        bool unseen = (request->style & WS_MAXIMIZE) != 0;

        if (unseen) {
            user32_send(call, maximized, WM_SETREDRAW, FALSE, 0, NULL);
        }
        user32_restore_for_new(call, maximized);
        if (unseen) {
            user32_send(call, maximized, WM_SETREDRAW, TRUE, 0, NULL);
        }
        request->mdi_restored = maximized;
        request->window_class = user32_find_class(
            call, (const char *) (uintptr_t) asked->class_address, asked->instance);
        client = client_window(client_hwnd);
    }
    if (client != NULL) {
        request->menu = client->mdi.first_id + client->mdi.children;
    }

    return true;
}

/*
 * Made, a child is counted, and a shown one listed and brought up, which
 * activates it: born under the others, it is then drawn again whole (Q40MDI
 * mk_a, mk_b). Past the tenth the list has nothing new to show; an icon does
 * not take the active one's place.
 */
void user32_mdi_child_made(const GuiCall *call, uint32_t hwnd, bool shown)
{
    GuiWindow *client = client_of(hwnd);

    if (client == NULL) {
        return;
    }
    client->mdi.children++;
    client->mdi.placed++;
    if (!shown) {
        return;
    }

    uint32_t active = client->mdi.active;

    if (client->mdi.children <= GUI_MDI_LISTED + 1U) {
        user32_send(call, client->hwnd, WM_MDIREFRESHMENU, 0, 0, NULL);
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & WS_MINIMIZE) != 0 && active != 0) {
        user32_show_command(call, hwnd, SW_SHOWMINNOACTIVE);
    } else if (window != NULL) {
        (void) user32_set_window_pos(call, hwnd, HWND_TOP, 0, 0, 0, 0, BRING_UP | SWP_SHOWWINDOW);
    }
}

/*
 * One destroyed with no WM_MDIDESTROY stays counted and listed (Q40MDI
 * outside); if it was maximized, its menu and buttons go, whose windows are
 * gone (PROVISIONAL).
 */
void user32_mdi_forget(uint32_t hwnd)
{
    GuiWindow *client = client_of(hwnd);

    if (client == NULL) {
        return;
    }
    if (client->mdi.active == hwnd) {
        client->mdi.active = 0;
    }
    if (client->mdi.maximized == hwnd) {
        client->mdi.maximized = 0;
        (void) drop_bar_items(frame_menu(client->hwnd));
        compose_title(client);
    }
}

/*
 * A press on a child that is not the active one brings it up, before the
 * parents hear of it and before WM_MOUSEACTIVATE (Q40MDI act_client).
 */
static void on_child_pressed(const GuiCall *call, const GuiWindow *client, uint32_t lparam)
{
    int32_t x = client->client.left + (int16_t) (lparam & 0xFFFFU);
    int32_t y = client->client.top + (int16_t) (lparam >> 16);

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(all_windows(), client, depth);

        if (child == NULL) {
            return;
        }
        if (takes_turn(child) && x >= child->window.left && x < child->window.right &&
            y >= child->window.top && y < child->window.bottom) {
            if (child->hwnd != client->mdi.active) {
                bring_up(call, child->hwnd);
            }
            return;
        }
    }
}

/* The focus the client is given is its active child's, unless that is an icon (Q41MDIB). */
static void on_client_focus(const GuiCall *call, const GuiWindow *client)
{
    const GuiWindow *active = user32_window(client->mdi.active);

    if (active != NULL && (active->style & WS_MINIMIZE) == 0) {
        user32_set_focus(call, active->hwnd);
    }
}

static uint32_t on_get_active(const GuiWindow *client, uint32_t lparam)
{
    const GuiWindow *active = user32_window(client->mdi.active);
    uint32_t maximized = client->mdi.maximized != 0 ? TRUE : FALSE;

    if (lparam != 0) {
        (void) process_copy_out((void *) (uintptr_t) lparam, &maximized, sizeof(maximized));
    }

    return active != NULL ? active->hwnd : 0;
}

/* The new Window menu opens from the frame's bar where the old one did, under its name. */
static void put_popup_in_place(uint32_t bar, uint32_t old, uint32_t popup)
{
    GuiMenu *menu = gui_menu_find(all_menus(), bar);

    for (uint32_t position = 0; menu != NULL && position < menu->count; position++) {
        GuiMenuItem *item = &menu->items[position];

        if (item->submenu == 0) {
            return;
        }
        if (item->submenu == old) {
            item->submenu = popup;
            item->flags = popup != 0 ? item->flags | GUI_MF_POPUP : item->flags & ~GUI_MF_POPUP;
            return;
        }
    }
}

/*
 * WM_MDISETMENU: the frame's menu and the Window menu are changed, and what
 * the children put in the old ones goes over to the new. No menu leaves the
 * frame's as it was. Nothing is drawn: the program's DrawMenuBar does that.
 * The answer is the two there were, the frame's in the low word (Q41MDIB
 * setmenu).
 */
static uint32_t on_set_menu(const GuiCall *call, uint32_t hwnd, uint32_t bar, uint32_t window_menu)
{
    GuiWindow *client = client_window(hwnd);
    uint32_t old_bar = frame_menu(hwnd);
    uint32_t old_window_menu =
        gui_menu_find(all_menus(), client->mdi.window_menu) != NULL ? client->mdi.window_menu : 0;
    uint32_t maximized = client->mdi.maximized;
    uint32_t frame = client->parent;

    if (gui_menu_find(all_menus(), bar) != NULL && bar != old_bar && user32_window(frame) != NULL) {
        take_bar_out(call, old_bar, maximized);
        if (user32_window(frame) != NULL) {
            user32_window(frame)->menu = bar;
        }
        put_bar_in(call, bar, maximized);
        client = client_window(hwnd);
    }
    if (client != NULL && window_menu != old_window_menu) {
        take_list_out(client);
        client->mdi.window_menu = gui_menu_find(all_menus(), window_menu) != NULL ? window_menu : 0;
        put_list_in(client);
        put_popup_in_place(frame_menu(hwnd), old_window_menu, client->mdi.window_menu);
    }

    return pack(old_bar, old_window_menu);
}

/* WM_MDIREFRESHMENU: the list made again; the answer is the frame's menu (Q40MDI mk_a). */
static uint32_t on_refresh_menu(const GuiWindow *client)
{
    take_list_out(client);
    put_list_in(client);

    return frame_menu(client->hwnd);
}

/* A maximized child fills the client whatever its size; the others may need bars. */
static void on_client_sized(const GuiCall *call, GuiWindow *client, uint32_t size)
{
    const GuiWindow *active = user32_window(client->mdi.active);

    if (active == NULL || (active->style & WS_MAXIMIZE) == 0) {
        ask_for_bars(client, false);
        return;
    }

    RECT place = maximized_place(active, (int32_t) (size & 0xFFFFU), (int32_t) (size >> 16));

    (void) user32_set_window_pos(call, active->hwnd, HWND_TOP, place.left, place.top,
                                 place.right - place.left, place.bottom - place.top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
}

/* The client's bars go while its children are placed, and come back with the next word of them. */
static uint32_t on_tile(const GuiCall *call, uint32_t hwnd, uint32_t how, bool tiled)
{
    GuiWindow *client = client_window(hwnd);

    client->mdi.moving = true;
    (void) user32_show_scroll_bars(call, hwnd, WS_HSCROLL | WS_VSCROLL, false);

    uint32_t placed = user32_arrange_children(call, hwnd, how, tiled);

    client = client_window(hwnd);
    if (client != NULL) {
        client->mdi.moving = false;
    }

    return placed;
}

static void arrange_icons(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *client = client_window(hwnd);

    client->mdi.moving = true;
    (void) user32_arrange_icons(call, hwnd);
    client = client_window(hwnd);
    if (client != NULL) {
        client->mdi.moving = false;
        ask_for_bars(client, false);
    }
}

/*
 * The icons are arranged once the bars have been seen to without them, which
 * is only asked for here: at once when no word of the bars is waiting
 * (Q41MDIB arrange).
 */
static void on_arrange_icons(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *client = client_window(hwnd);

    client->mdi.moving = false;
    ask_for_bars(client, true);
    if (client->mdi.bars_asked) {
        (void) user32_post_window(hwnd, USER32_WM_MDI_ARRANGE, 0, 0);
    } else {
        arrange_icons(call, hwnd);
    }
}

/* What the program asks of its client about one child; the caller answers 0 for all of them. */
static void on_child_asked(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t child)
{
    const GuiWindow *client = client_window(hwnd);
    const GuiWindow *window = user32_window(child);

    if (client_of(child) != client) {
        return;
    }

    switch (message) {
    case WM_MDIDESTROY:
        on_destroy(call, hwnd, child);
        break;
    case WM_MDIACTIVATE:
        if (client->mdi.active != child) {
            bring_up(call, child);
        }
        break;
    case WM_MDIRESTORE:
        user32_show_command(call, child, SW_SHOWNORMAL);
        break;
    case WM_MDIMAXIMIZE:
        if ((window->style & WS_MAXIMIZEBOX) != 0) {
            user32_show_command(call, child, SW_SHOWMAXIMIZED);
        }
        break;
    default:
        break;
    }
}

/* The scroll bars a client is made with are those its children may need (Q40MDI client). */
static void make_client(GuiWindow *window)
{
    window->mdi = (GuiMdiClient) {
        .made = true,
        .across = (window->style & WS_HSCROLL) != 0,
        .down = (window->style & WS_VSCROLL) != 0,
    };
    window->style &= ~(WS_HSCROLL | WS_VSCROLL);
}

uint32_t user32_mdi_client_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                     uint32_t wparam, uint32_t lparam)
{
    if (message == WM_NCCREATE && user32_window(hwnd) != NULL) {
        make_client(user32_window(hwnd));
    }

    GuiWindow *client = client_window(hwnd);

    if (client == NULL) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }

    switch (message) {
    case WM_CREATE:
        on_client_created(client, lparam);
        return 0;
    case WM_DESTROY:
        on_client_destroyed(call, hwnd);
        return 0;
    case WM_MDICREATE:
        return on_make_child(call, hwnd, lparam);
    case WM_MDIDESTROY:
    case WM_MDIACTIVATE:
    case WM_MDIRESTORE:
    case WM_MDIMAXIMIZE:
        on_child_asked(call, hwnd, message, wparam);
        return 0;
    case WM_MDINEXT:
        on_next(call, hwnd, wparam, lparam != 0);
        return 0;
    case WM_MDIGETACTIVE:
        return on_get_active(client, lparam);
    case WM_MDITILE:
    case WM_MDICASCADE:
        return on_tile(call, hwnd, wparam, message == WM_MDITILE);
    case WM_MDIICONARRANGE:
        on_arrange_icons(call, hwnd);
        return 0;
    case USER32_WM_MDI_ARRANGE:
        arrange_icons(call, hwnd);
        return 0;
    case WM_MDISETMENU:
        return on_set_menu(call, hwnd, wparam, lparam);
    case WM_MDIREFRESHMENU:
        return on_refresh_menu(client);
    case USER32_WM_MDI_BARS:
        on_bars(call, client, wparam != 0);
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL:
        on_scroll(call, hwnd, message == WM_HSCROLL ? SB_HORZ : SB_VERT, wparam & 0xFFFFU,
                  (int16_t) (wparam >> 16));
        return 0;
    case WM_SETFOCUS:
        on_client_focus(call, client);
        return 0;
    case WM_NCACTIVATE:
        user32_send(call, client->mdi.active, WM_NCACTIVATE, wparam, lparam, NULL);
        break;
    case WM_PARENTNOTIFY:
        if ((wparam & 0xFFFFU) == WM_LBUTTONDOWN) {
            on_child_pressed(call, client, lparam);
        }
        return 0;
    case WM_SIZE:
        on_client_sized(call, client, lparam);
        break;
    default:
        break;
    }

    return user32_def_window_proc(call, hwnd, message, wparam, lparam);
}

/* The "Select Window" box's list, and the size of the titles it asks the children for. */
#define ID_CHILDREN 100U
#define LISTED_TITLE_SIZE 256U
#define LBN_DBLCLK 2U
#define LBS_NOTIFY 0x0001U
#define LB_ADDSTRING 0x0180U
#define LB_SETCURSEL 0x0186U
#define LB_GETCURSEL 0x0188U
#define LB_SETTOPINDEX 0x0197U

typedef struct
{
    uint32_t client;
    /* The child chosen, by its place in the list; -1 while none is. */
    int32_t chosen;
} ChildList;

/* The box lists every child, those the Window menu has a line for too. */
static void list_made(const GuiCall *call, uint32_t box, void *context)
{
    const ChildList *children = context;
    uint32_t list = user32_dialog_item(box, ID_CHILDREN);
    char title[LISTED_TITLE_SIZE];

    for (uint32_t number = 0;; number++) {
        const GuiWindow *client = client_window(children->client);
        const GuiWindow *child = client != NULL ? child_numbered(client, number) : NULL;

        if (client == NULL || number >= client->mdi.children) {
            break;
        }
        if (child == NULL || !takes_turn(child)) {
            continue;
        }
        user32_ask_title(call, child->hwnd, LISTED_TITLE_SIZE, title, sizeof(title));
        (void) user32_send_with(call, list, LB_ADDSTRING, 0, title, (uint32_t) strlen(title) + 1U,
                                NULL, NULL);
    }
    user32_send(call, list, LB_SETTOPINDEX, GUI_MDI_LISTED, 0, NULL);
    user32_send(call, list, LB_SETCURSEL, GUI_MDI_LISTED, 0, NULL);
}

/* OK, or a double click in the list, chooses the child selected. */
static bool list_command(const GuiCall *call, uint32_t box, uint32_t id, uint32_t code,
                         void *context)
{
    ChildList *children = context;
    uint32_t chosen = 0;

    if (id != IDOK && !(id == ID_CHILDREN && code == LBN_DBLCLK)) {
        return false;
    }
    user32_send(call, user32_dialog_item(box, ID_CHILDREN), LB_GETCURSEL, 0, 0, &chosen);
    children->chosen = (int32_t) chosen;
    user32_box_end(box, IDOK);

    return true;
}

/*
 * "More Windows..." opens Windows 95's box of all the children, the tenth
 * selected (Q41MDIB more). Its style asks for it round the pointer
 * (PROVISIONAL: its place was not measured).
 */
static int32_t choose_child(GuiCall *call, uint32_t frame, uint32_t client)
{
    static const User32BoxItem items[] = {
        {"LISTBOX", ID_CHILDREN, 6, 6, 128, 96, WS_VSCROLL | LBS_NOTIFY, "", WS_EX_CLIENTEDGE},
        {"BUTTON", IDOK, 22, 106, 40, 14, WS_TABSTOP | BS_DEFPUSHBUTTON, "OK", 0},
        {"BUTTON", IDCANCEL, 78, 106, 40, 14, WS_TABSTOP | BS_PUSHBUTTON, "Cancel", 0},
    };
    static const User32BoxHandler handler = {.made = list_made, .command = list_command};
    ChildList children = {.client = client, .chosen = -1};
    User32Box box = {
        .caption = "Select Window",
        .x = 20,
        .y = 20,
        .cx = 143,
        .cy = 123,
        .style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTERMOUSE,
        .items = items,
        .count = sizeof(items) / sizeof(items[0]),
        .focus_id = ID_CHILDREN,
        .owner_waits = true,
        .tells_idle = true,
        .handler = &handler,
        .context = &children,
    };

    (void) user32_system_box(call, frame, &box);

    return children.chosen;
}

/* A line of the Window menu's list, chosen: its child is activated, and opened from its icon. */
static void on_line(const GuiCall *call, uint32_t client_hwnd, uint32_t line)
{
    const GuiWindow *client = client_window(client_hwnd);
    const GuiWindow *child = client != NULL ? child_numbered(client, line) : NULL;

    if (child == NULL) {
        return;
    }

    uint32_t hwnd = child->hwnd;

    user32_send(call, client_hwnd, WM_MDIACTIVATE, hwnd, 0, NULL);
    child = user32_window(hwnd);
    if (child != NULL && (child->style & WS_MINIMIZE) != 0) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_RESTORE, 0, NULL);
    }
}

/*
 * The maximized child's buttons and its system menu's items, chosen from the
 * frame's menu bar, are its system commands (Q41MDIB btn_close), but for a
 * minimize it has no box for.
 */
static bool for_maximized(const GuiWindow *client, uint32_t id)
{
    const GuiWindow *child = user32_window(client->mdi.maximized);
    uint32_t command = id & 0xFFF0U;

    if (child == NULL || !((command >= SC_SIZE && command <= SC_CLOSE) || command == SC_RESTORE)) {
        return false;
    }

    return command != SC_MINIMIZE || (child->style & WS_MINIMIZEBOX) != 0;
}

/*
 * WM_COMMAND, whatever sent it: an id of the list's is its child's, and the
 * system commands are the maximized one's.
 *
 * @return false when it is the program's own, and DefWindowProcA's
 */
static bool on_frame_command(GuiCall *call, uint32_t hwnd, uint32_t client_hwnd, uint32_t id,
                             uint32_t lparam, uint32_t *answer)
{
    const GuiWindow *client = client_window(client_hwnd);
    uint32_t line = (id - client->mdi.first_id) & 0xFFFFU;

    *answer = 0;
    if (line == GUI_MDI_LISTED) {
        int32_t chosen = choose_child(call, hwnd, client_hwnd);

        if (chosen >= 0) {
            on_line(call, client_hwnd, (uint32_t) chosen);
        }
        return chosen >= 0;
    }
    if (line < client->mdi.children) {
        on_line(call, client_hwnd, line);
        return true;
    }
    if (for_maximized(client, id)) {
        user32_send(call, client->mdi.maximized, WM_SYSCOMMAND, id, lparam, answer);
        return true;
    }

    return false;
}

/*
 * The client fills the frame's; that of a frame minimized is as large as the
 * frame's normal place has it, with one line of menu (Q41MDIB mintop).
 */
static void on_frame_sized(const GuiCall *call, const GuiWindow *frame, uint32_t client,
                           uint32_t how, uint32_t size)
{
    int32_t width = (int32_t) (size & 0xFFFFU);
    int32_t height = (int32_t) (size >> 16);

    if (how == SIZE_MINIMIZED) {
        RECT normal =
            gui_frame_client(frame->style & ~WS_MINIMIZE, frame->ex_style, frame->restored);

        width = normal.right - normal.left;
        height = normal.bottom - normal.top - GUI_MENU_BAR_HEIGHT;
    }
    (void) user32_set_window_pos(call, client, HWND_TOP, 0, 0, width, height,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
}

/* What WM_MENUCHAR's answer asks of the menu's loop: to close, or to open the bar's first item. */
#define ANSWER_CLOSE 0x00010000U
#define ANSWER_OPEN_FIRST 0x00020000U

/*
 * Alt+- in the frame's menu: a maximized child's system menu is the bar's
 * first item, and any other active child's is opened over it.
 */
static bool on_frame_menu_char(const GuiWindow *frame, const GuiWindow *client, uint32_t character,
                               uint32_t *answer)
{
    if (character != '-' || (frame->style & WS_MINIMIZE) != 0) {
        return false;
    }
    if (client->mdi.maximized != 0) {
        *answer = ANSWER_OPEN_FIRST;
        return true;
    }
    if (client->mdi.active != 0) {
        (void) user32_post_window(client->mdi.active, WM_SYSCOMMAND, SC_KEYMENU, '-');
        *answer = ANSWER_CLOSE;
        return true;
    }

    return false;
}

static uint32_t frame_procedure(GuiCall *call, uint32_t hwnd, uint32_t client_hwnd,
                                uint32_t message, uint32_t wparam, uint32_t lparam)
{
    GuiWindow *client = client_window(client_hwnd);
    GuiWindow *frame = user32_window(hwnd);
    uint32_t answer;

    if (client == NULL || frame == NULL || client->owner_tid != call->context.tid) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }

    switch (message) {
    /* Its caption is drawn after its child's (Q40MDI show). */
    case WM_NCACTIVATE:
        user32_send(call, client_hwnd, WM_NCACTIVATE, wparam, lparam, NULL);
        break;
    case WM_SETFOCUS:
        user32_set_focus(call, client_hwnd);
        return 0;
    case WM_SIZE:
        on_frame_sized(call, frame, client_hwnd, wparam, lparam);
        break;
    case WM_COMMAND:
        if (on_frame_command(call, hwnd, client_hwnd, wparam & 0xFFFFU, lparam, &answer)) {
            return answer;
        }
        break;
    case WM_MENUCHAR:
        if (on_frame_menu_char(frame, client, wparam & 0xFFFFU, &answer)) {
            return answer;
        }
        break;
    /* A new title is the frame's own, a maximized child's put after it again. */
    case WM_SETTEXT:
        user32_take_title(frame, lparam);
        keep_own_title(client);
        compose_title(client);
        user32_text_changed(call, hwnd);
        return 0;
    default:
        break;
    }

    return user32_def_window_proc(call, hwnd, message, wparam, lparam);
}

LONG WINAPI u32_DefFrameProcA(DWORD hWnd, DWORD hWndMDIClient, DWORD uMsg, DWORD wParam,
                              LONG lParam)
{
    GuiCall call;

    /* A command may open "Select Window", whose loop waits. */
    gui_gateway_enter(&call, uMsg == WM_COMMAND
                                 ? GuiOpDialogBox
                                 : gui_op_for_procedure(uMsg, false, GuiOpDefWindowProc));

    uint32_t result = frame_procedure(&call, hWnd, hWndMDIClient, uMsg, wParam, (uint32_t) lParam);

    gui_gateway_leave(&call);

    return (LONG) result;
}

/* WM_GETMINMAXINFO: maximized, the child's own client fills its parent's (Q41MDIB max). */
static void on_child_limits(const GuiWindow *child, const GuiWindow *client, uint32_t lparam)
{
    MINMAXINFO limits;

    if (!process_copy_in(&limits, (const void *) (uintptr_t) lparam, sizeof(limits))) {
        return;
    }

    RECT place = maximized_place(child, client->client.right - client->client.left,
                                 client->client.bottom - client->client.top);

    limits.ptMaxPosition = (POINT) {place.left, place.top};
    limits.ptMaxSize = (POINT) {place.right - place.left, place.bottom - place.top};
    (void) process_copy_out((void *) (uintptr_t) lparam, &limits, sizeof(limits));
}

/*
 * The system commands a child of a client takes otherwise than any window: a
 * maximized one is not moved nor sized, and its frame is maximized for it.
 */
static bool on_child_command(const GuiCall *call, uint32_t hwnd, uint32_t command, uint32_t lparam,
                             uint32_t *answer)
{
    const GuiWindow *client = client_of(hwnd);
    bool maximized = client->mdi.maximized == hwnd;

    *answer = 0;
    switch (command & 0xFFF0U) {
    case SC_SIZE:
    case SC_MOVE:
        return maximized;
    case SC_MAXIMIZE:
        if (maximized) {
            user32_send(call, client->parent, WM_SYSCOMMAND, SC_MAXIMIZE, lparam, answer);
        }
        return maximized;
    case SC_NEXTWINDOW:
    case SC_PREVWINDOW:
        user32_send(call, client->hwnd, WM_MDINEXT, hwnd,
                    (command & 0xFFF0U) == SC_PREVWINDOW ? 1U : 0U, NULL);
        return true;
    default:
        return false;
    }
}

/* A child's new title: its line in the Window menu says it, and the frame's if it is maximized. */
static void on_child_named(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *client = client_of(hwnd);
    const GuiWindow *child = user32_window(hwnd);

    if (client == NULL) {
        return;
    }
    write_line(client, child);
    if ((child->style & WS_MAXIMIZE) != 0) {
        compose_title(client);
        user32_text_changed(call, client->parent);
    }
}

static uint32_t child_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    GuiWindow *client = client_of(hwnd);
    uint32_t answer;

    if (client == NULL || window->owner_tid != call->context.tid) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }

    switch (message) {
    case WM_CHILDACTIVATE:
        activate_child(call, client->hwnd, hwnd);
        return 0;
    case WM_SETFOCUS:
        activate_child(call, client->hwnd, hwnd);
        break;
    /* Q40MDI ctrl_f4: WM_CLOSE, then WM_MDIDESTROY to the client. */
    case WM_CLOSE:
        user32_send(call, client->hwnd, WM_MDIDESTROY, hwnd, 0, NULL);
        return 0;
    case WM_GETMINMAXINFO:
        on_child_limits(window, client, lparam);
        return 0;
    case WM_MOVE:
        if ((window->style & WS_MAXIMIZE) == 0) {
            ask_for_bars(client, false);
        }
        break;
    case WM_SIZE:
        on_child_sized(call, hwnd, wparam);
        break;
    case WM_SETTEXT:
        (void) user32_def_window_proc(call, hwnd, message, wparam, lparam);
        on_child_named(call, hwnd);
        return 0;
    case WM_SYSCOMMAND:
        if (on_child_command(call, hwnd, wparam, lparam, &answer)) {
            return answer;
        }
        break;
    /* A letter its system menu has no item for is the frame's bar's. */
    case WM_MENUCHAR:
        (void) user32_post_window(client->parent, WM_SYSCOMMAND, SC_KEYMENU, wparam & 0xFFFFU);
        return ANSWER_CLOSE;
    default:
        break;
    }

    return user32_def_window_proc(call, hwnd, message, wparam, lparam);
}

LONG WINAPI u32_DefMDIChildProcA(DWORD hWnd, DWORD uMsg, DWORD wParam, LONG lParam)
{
    GuiCall call;

    gui_gateway_enter(&call, gui_op_for_procedure(uMsg, false, GuiOpDefWindowProc));

    uint32_t result = child_procedure(&call, hWnd, uMsg, wParam, (uint32_t) lParam);

    gui_gateway_leave(&call);

    return (LONG) result;
}

/* The keys a client takes with Ctrl held, and the system command its active child gets for each. */
static uint32_t command_of_key(uint32_t vk, bool shift)
{
    switch (vk) {
    case VK_F6:
    case VK_TAB:
        return shift ? SC_PREVWINDOW : SC_NEXTWINDOW;
    case VK_F4:
        return SC_CLOSE;
    default:
        return 0;
    }
}

/*
 * Ctrl+F6, Ctrl+Tab and Ctrl+F4 go to the active child as its system
 * commands, the key in lParam, sent before the call answers TRUE (Q40MDI
 * ctrl_f6 to ctrl_f4); not with Alt held, nor to a disabled child.
 */
BOOL WINAPI u32_TranslateMDISysAccel(DWORD hWndClient, const MSG *lpMsg)
{
    GuiCall call;
    MSG message;
    BOOL taken = FALSE;

    if (!process_copy_in(&message, lpMsg, sizeof(message))) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpTranslateAccelerator);

    const GuiWindow *client = client_window(hWndClient);
    const GuiWindow *active = client != NULL ? user32_window(client->mdi.active) : NULL;
    const uint8_t *keys = user32_desktop()->key_state;

    if (active != NULL && client->owner_tid == call.context.tid &&
        (active->style & WS_DISABLED) == 0 &&
        (message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN) &&
        (keys[VK_CONTROL] & GUI_KEY_DOWN) != 0 && (keys[VK_MENU] & GUI_KEY_DOWN) == 0) {
        uint32_t command = command_of_key(message.wParam, (keys[VK_SHIFT] & GUI_KEY_DOWN) != 0);

        if (command != 0) {
            user32_send(&call, active->hwnd, WM_SYSCOMMAND, command, message.wParam, NULL);
            taken = TRUE;
        }
    }

    gui_gateway_leave(&call);

    return taken;
}

/* CreateWindowExA with WS_EX_MDICHILD, by another name (Q40MDI mk_b and mk_d). */
DWORD WINAPI u32_CreateMDIWindowA(const char *lpClassName, const char *lpWindowName, DWORD dwStyle,
                                  LONG X, LONG Y, LONG nWidth, LONG nHeight, DWORD hWndParent,
                                  DWORD hInstance, LONG lParam)
{
    return u32_CreateWindowExA(WS_EX_MDICHILD, lpClassName, lpWindowName, dwStyle, X, Y, nWidth,
                               nHeight, hWndParent, 0, hInstance, (DWORD) lParam);
}
