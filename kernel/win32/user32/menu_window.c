/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_font.h"
#include "gui_paint.h"
#include "libk.h"
#include "user32_internal.h"

/*
 * The windows menus open in, of Windows 95's class #32768 (Q82MENU). The
 * system keeps one, made with the desktop and hidden between menus, which
 * level 1 of every menu bar and system menu opens in: hidden it is no
 * thread's and has no owner; shown it is the menu thread's, owned by the
 * menu's window, and it keeps its last rectangle when it goes, across
 * processes too. Every deeper level, and TrackPopupMenuEx's first, is a
 * window made for it, the menu thread's, and destroyed as the level closes.
 * A menu that opens while the system's window is in use, another thread's,
 * gets one made for it too (PROVISIONAL: not measured).
 *
 * The menu loop draws a level itself as it changes; a window keeps the menu
 * it shows and the item selected there, so a WM_PAINT draws it again, and
 * MN_GETHMENU answers the menu.
 */

#define MN_GETHMENU 0x01E1U

#define WS_POPUP 0x80000000U
#define WS_VISIBLE 0x10000000U
#define WS_CLIPSIBLINGS 0x04000000U
#define WS_BORDER 0x00800000U
#define WS_EX_DLGMODALFRAME 0x00000001U
#define WS_EX_TOPMOST 0x00000008U
#define WS_EX_TOOLWINDOW 0x00000080U
#define WS_EX_WINDOWEDGE 0x00000100U

/* Hidden, as Q82MENU found the system's (lv2: st=0x84800000, ex=0x00000189). */
#define MENU_WINDOW_STYLE (WS_POPUP | WS_CLIPSIBLINGS | WS_BORDER)
#define MENU_WINDOW_EX_STYLE                                                                       \
    (WS_EX_DLGMODALFRAME | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_WINDOWEDGE)

static GuiWindows *windows(void)
{
    return &user32_desktop()->windows;
}

/* The class's own fields, as CreateWindowExA would give them. */
static void dress(GuiWindow *window)
{
    const GuiClass *menu_class =
        gui_class_find_atom(&user32_desktop()->classes, GUI_CLASS_SYSTEM, USER32_MENU_ATOM, 0);

    if (menu_class != NULL) {
        window->class_atom = menu_class->atom;
        window->class_style = menu_class->style;
        window->wndproc = menu_class->wndproc;
        window->instance = menu_class->instance;
    }
    window->style = MENU_WINDOW_STYLE;
    window->ex_style = MENU_WINDOW_EX_STYLE;
}

void user32_menu_window_boot(void)
{
    GuiWindow *window = gui_window_create_system(windows());

    if (window != NULL) {
        dress(window);
    }
}

bool user32_is_menu_window(const GuiWindow *window)
{
    return window->class_atom == USER32_MENU_ATOM;
}

/*
 * A program may make a window that the system's one owns while that shows, and
 * the window stays when the menu closes (Q121MOW). Its own menu cannot be shown
 * in the system's then, or each would own the other: it gets a fresh one, as a
 * menu does that finds the system's in use (PROVISIONAL: Windows 95 ends the
 * program there, with an illegal operation).
 */
uint32_t user32_menu_window_take(const GuiCall *call, uint32_t owner, bool system)
{
    GuiWindows *table = windows();
    GuiWindow *window = gui_window_find(table, table->system_window);

    if (system && window != NULL && window->owner_tid == 0 &&
        gui_window_set_owner(table, window, owner)) {
        window->owner_pid = call->context.pid;
        window->owner_tid = call->context.tid;
        gui_window_stack(table, window, true);
        return window->hwnd;
    }

    window = gui_window_create(table, call->context.pid, call->context.tid);
    if (window == NULL) {
        return 0;
    }
    dress(window);
    (void) gui_window_set_owner(table, window, owner);
    gui_window_settle(table, window);

    return window->hwnd;
}

void user32_menu_window_show(uint32_t hwnd, RECT rect, uint32_t menu)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT client = {rect.left + GUI_MENU_POPUP_BORDER, rect.top + GUI_MENU_POPUP_BORDER,
                   rect.right - GUI_MENU_POPUP_BORDER, rect.bottom - GUI_MENU_POPUP_BORDER};

    window->window = rect;
    window->client = client;
    window->style |= WS_VISIBLE;
    window->visible = true;
    window->control_state = menu;
    window->menu_highlight = 0;
    window->update = (RECT) {0, 0, 0, 0};
}

void user32_menu_window_select(uint32_t hwnd, uint32_t position)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        window->menu_highlight = position != GUI_MENU_NO_POSITION ? position + 1U : 0;
    }
}

void user32_menu_window_give_back(uint32_t hwnd)
{
    GuiWindows *table = windows();
    GuiWindow *window = gui_window_find(table, hwnd);

    if (window == NULL) {
        return;
    }
    if (hwnd != table->system_window) {
        (void) gui_window_free(table, hwnd);
        return;
    }

    gui_window_stack(table, window, false);
    window->style &= ~WS_VISIBLE;
    window->visible = false;
    window->owner_pid = GUI_WINDOW_SYSTEM_OWNER;
    window->owner_tid = 0;
    window->owner_hwnd = 0;
    window->control_state = 0;
    window->menu_highlight = 0;
}

void user32_menu_window_release(uint32_t pid, uint32_t tid)
{
    GuiWindows *table = windows();
    const GuiWindow *window = gui_window_find(table, table->system_window);

    if (window != NULL && window->owner_tid != 0 &&
        (window->owner_pid == pid || window->owner_tid == tid)) {
        user32_menu_window_give_back(window->hwnd);
    }
}

/* The level's menu drawn as it is now, within @p visible. */
static void draw(const GuiWindow *window, const GuiRegion *visible)
{
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, window->control_state);
    GfxSurface *surface = user32_surface();

    if (menu != NULL && surface != NULL) {
        user32_draw_begin(visible);
        gui_paint_menu_popup(surface, visible, window->window, menu,
                             window->menu_highlight != 0 ? window->menu_highlight - 1U
                                                         : GUI_MENU_NO_POSITION);
        user32_draw_end();
    }
}

/* The level's menu drawn again where the window asks to be painted. */
static void paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT painted;
    uint32_t hdc = user32_begin_paint(call, hwnd, &painted);
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        GuiRegion visible;

        user32_visible(window, window->window, &visible);
        draw(window, &visible);
    }
    if (hdc != 0) {
        user32_end_paint(call, hdc);
    }
}

/*
 * The frame alone. The loop and WM_PAINT draw it with the rest, but a window
 * of the menu's own thread that goes from over it has it asked for at once,
 * and the loop never hears that it is owed.
 */
static void paint_frame(const GuiWindow *window)
{
    GuiRegion visible;

    user32_visible(window, window->window, &visible);
    gui_region_subtract(&visible, window->client);
    draw(window, &visible);
}

uint32_t user32_menu_window_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                      uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    switch (message) {
    case MN_GETHMENU:
        return window != NULL ? window->control_state : 0;
    case WM_PAINT:
        paint(call, hwnd);
        return 0;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_NCPAINT:
        if (window != NULL) {
            paint_frame(window);
        }
        return 0;
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
