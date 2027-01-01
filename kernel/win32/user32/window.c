/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "frames.h"
#include "gdi32.h"
#include "gdi32_internal.h"
#include "global_memory.h"
#include "gui_frame.h"
#include "gui_paint.h"
#include "gui_queue.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "served.h"
#include "shell32.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * Windows 95 stops a failed call without setting the last error: a class
 * registered twice, an unknown class and a stale HWND all leave it at 0
 * (Q07HANDL). So nothing here sets it either.
 */

/* What ShowWindow answers for a window that was visible (Q80RISK exit). */
#define SHOW_WAS_VISIBLE 0x10

/* SetWindowPos's flags as ShowWindow and DestroyWindow pass them (Q01CREAT). */
#define SWP_SHOWING_FIRST 0x0043U
#define SWP_SHOWING_SECOND 0x0003U
#define SWP_SHOWN 0x1847U
#define SWP_HIDING 0x0083U
#define SWP_HIDDEN 0x1887U
#define SWP_RAISED 0x1803U

/* SetWindowPos's flags, as MoveWindow sends them (Q09EXPOS, move_away 00 and 09). */
#define SWP_MOVED 0x0014U

/* What Windows 95 adds to WM_WINDOWPOSCHANGED when the client kept its size or place. */
#define SWP_DESTROYING 0x0097U
#define SWP_DESTROYED 0x1897U

/*
 * A child is shown and hidden without activation or a change of its place
 * among its siblings: SWP_NOACTIVATE and SWP_NOZORDER on top of a top-level
 * window's flags (PROVISIONAL until measured).
 */
#define SWP_CHILD_EXTRA 0x0014U

/*
 * The desktop's tables and the menus are taken at boot, so a run grows
 * nothing in the kernel's image or memory, and the tables can be as big as
 * a machine full of windows needs without the image passing 4 MiB.
 */
static User32Desktop *desktop;
static GuiMenuStore menu_store;
static char *text_store;
/* Where the desktop's tables that grow take their memory. */
static PhysAllocator *frames;
static bool desktop_ready;

void *user32_take_zeroed(PhysAllocator *allocator, size_t size)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }

    /* Frames come as the last user left them. */
    void *memory = phys_to_virt(range.base);

    memset(memory, 0, size);

    return memory;
}

bool user32_desktop_boot(PhysAllocator *allocator)
{
    frames = allocator;
    desktop = user32_take_zeroed(allocator, sizeof(*desktop));
    menu_store.slots = user32_take_zeroed(allocator, GUI_MENU_STORE_SLOTS_SIZE);
    menu_store.storage = user32_take_zeroed(allocator, GUI_MENU_STORE_STORAGE_SIZE);
    menu_store.items = user32_take_zeroed(allocator, GUI_MENU_STORE_ITEMS_SIZE);
    text_store = user32_take_zeroed(allocator, GUI_TEXT_STORE_SIZE);

    return desktop != NULL && menu_store.slots != NULL && menu_store.storage != NULL &&
           menu_store.items != NULL && text_store != NULL && user32_bitmap_stores_boot(allocator) &&
           user32_wallpaper_boot(allocator) && gdi32_palette_stores_boot(allocator) &&
           gdi32_text_scratch_boot(allocator) && user32_clipboard_boot(allocator) &&
           user32_icon_stores_boot(allocator) && user32_message_names_boot(allocator) &&
           user32_switch_boot(allocator) && user32_dde_boot(allocator) &&
           user32_queues_boot(allocator) && user32_carets_boot(allocator) &&
           shell32_file_op_boot(allocator);
}

/*
 * The desktop is set up, and painted, the first time a program uses the
 * window system; a boot that runs no window program draws nothing.
 */
User32Desktop *user32_desktop(void)
{
    if (!desktop_ready) {
        memset(desktop, 0, sizeof(*desktop));
        gui_windows_init(&desktop->windows);
        gui_window_texts_give(&desktop->windows, text_store, GUI_TEXT_STORE_SIZE);
        gui_dcs_init(&desktop->dcs);
        gui_dcs_grow_by(&desktop->dcs, frame_table_room, frames);
        gui_dcs_set_dropped(&desktop->dcs, user32_dc_dropped, NULL);
        gui_dcs_set_place(&desktop->dcs, user32_dc_place, NULL);
        gui_gdi_init(&desktop->gdi);
        gui_resources_init(&desktop->resources);
        gui_icons_init(&desktop->icons);
        gui_menus_init(&desktop->menus, menu_store);
        gui_props_init(&desktop->props);
        gui_defers_init(&desktop->defers);
        gui_hooks_init(&desktop->hooks);
        gui_shell_hooks_init(&desktop->shell_hooks);
        gui_classes_init(&desktop->classes);
        gui_classes_grow_by(&desktop->classes, frame_table_room, frames);
        user32_register_system_classes(&desktop->classes);

        /* The screen is the desktop's surface, 640x480 unless a display server set another. */
        GfxSurface *surface = user32_surface();

        if (surface != NULL) {
            gui_screen_set((int32_t) surface->width, (int32_t) surface->height);
        }

        RECT bounds = gui_screen_rect();

        desktop->work_area = bounds;
        gui_pointer_init(&desktop->pointer, bounds);
        desktop->wheel_lines = GUI_WHEEL_LINES;
        gui_system_colors_reset();
        gfx_cursor_init(&desktop->cursor, gfx_cursor_system(GfxCursorArrow));
        gui_input_queue_init(&desktop->input);
        gui_keyboard_init(&desktop->keyboard);
        desktop_ready = true;
        user32_menu_window_boot();

        if (surface != NULL) {
            user32_paint_desktop(gui_screen_rect());
        }
    }

    return desktop;
}

GuiWindow *user32_window(uint32_t hwnd)
{
    return gui_window_find(&user32_desktop()->windows, hwnd);
}

static bool send_through(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                         uint32_t lparam, const void *payload, uint32_t payload_size,
                         uint32_t *payload_address_out, uint32_t *result_out)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t result = 0;

    if (window == NULL || window->owner_tid != call->context.tid) {
        return false;
    }

    uint32_t arguments[4] = {hwnd, message, wparam, lparam};

    if (!gui_gateway_call_back(call, window->wndproc, arguments, payload, payload_size, 3,
                               payload_address_out, &result)) {
        process_abort("window procedure depth");
    }

    if (result_out != NULL) {
        *result_out = result;
    }

    return true;
}

bool user32_send(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam, uint32_t *result_out)
{
    return send_through(call, hwnd, message, wparam, lparam, NULL, 0, NULL, result_out);
}

bool user32_send_with(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                      const void *payload, uint32_t payload_size, uint32_t *payload_address_out,
                      uint32_t *result_out)
{
    return send_through(call, hwnd, message, wparam, 0, payload, payload_size, payload_address_out,
                        result_out);
}

/*
 * Windows 95's order, as its Solitaire's frame showed it (the w16-games run):
 * the menu bar across the frame's client, as wide as user32_menu_bar_rect
 * paints it, then the client edge around what is below the bar.
 */
RECT user32_styled_client_of(const GuiWindow *window, RECT placed)
{
    RECT client = gui_frame_client(window->style, window->ex_style, placed);

    if (window->menu != 0) {
        client.top += user32_menu_bar_height(window, client);
        if (client.top > client.bottom) {
            client.top = client.bottom;
        }
    }
    if ((window->ex_style & WS_EX_CLIENTEDGE) != 0) {
        client.left += GUI_FRAME_CLIENT_EDGE;
        client.top += GUI_FRAME_CLIENT_EDGE;
        client.right -= GUI_FRAME_CLIENT_EDGE;
        client.bottom -= GUI_FRAME_CLIENT_EDGE;
        if (client.right < client.left) {
            client.right = client.left;
        }
        if (client.bottom < client.top) {
            client.bottom = client.top;
        }
    }
    /* The bars are inside a client edge, below a menu bar (Q23SCROL, Q22MEMO). */
    if ((window->style & WS_VSCROLL) != 0) {
        client.right -= GUI_SCROLL_SIZE;
        if (client.right < client.left) {
            client.right = client.left;
        }
    }
    if ((window->style & WS_HSCROLL) != 0) {
        client.bottom -= GUI_SCROLL_SIZE;
        if (client.bottom < client.top) {
            client.bottom = client.top;
        }
    }

    return client;
}

const RECT *user32_own_frame(const GuiWindow *window)
{
    return (window->style & WS_MINIMIZE) != 0 ? &window->bar_own : &window->frame_own;
}

RECT user32_client_of(const GuiWindow *window, RECT placed)
{
    RECT client = user32_styled_client_of(window, placed);
    const RECT *own = user32_own_frame(window);

    client.left += own->left;
    client.top += own->top;
    client.right -= own->right;
    client.bottom -= own->bottom;
    if (client.right < client.left) {
        client.right = client.left;
    }
    if (client.bottom < client.top) {
        client.bottom = client.top;
    }

    return client;
}

/*
 * The client is what a window's procedure answers WM_NCCALCSIZE with for
 * @p placed, at @p address in its memory: further in than its styles put it,
 * or over the frame they have, up to the whole window (Q100NCP, cs0 to cs3).
 */
static void keep_own_frame(uint32_t hwnd, uint32_t address, RECT placed)
{
    GuiWindow *window = user32_window(hwnd);
    RECT answered;

    if (window == NULL || address == 0 ||
        !process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        return;
    }

    RECT styled = user32_styled_client_of(window, placed);
    RECT own = {answered.left - styled.left, answered.top - styled.top,
                styled.right - answered.right, styled.bottom - answered.bottom};

    if ((window->style & WS_MINIMIZE) != 0) {
        window->bar_own = own;
    } else {
        window->frame_own = own;
    }
}

/* A child's place is given in its parent's client coordinates, as Win32 does. */
static RECT as_placed(const GuiWindow *window, RECT rect)
{
    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);

    if (parent == NULL) {
        return rect;
    }

    return gui_rect_offset(rect, -parent->client.left, -parent->client.top);
}

static bool is_child(const GuiWindow *window)
{
    return window->parent != 0;
}

/*
 * Windows 95 decides how a window is placed, shown and activated by its
 * style, WS_CHILD, and not by where it is in the tree. The two differ only
 * for a window SetParent moved and for a combo box's dropped list: a child
 * on the desktop, and a window with no WS_CHILD inside another (Q43USER,
 * setparent0 and setparentt).
 */
static bool styled_child(const GuiWindow *window)
{
    return user32_child_style(window->style);
}

/* A combo box's list, which keeps what is under it while it is down (ADR-137). */
static bool is_dropped_list(const GuiWindow *window)
{
    return window->class_atom == USER32_COMBOLBOX_ATOM && !is_child(window);
}

static bool below_shown(const GuiWindow *window);

/* WINDOWPOS naming the window @p hwnd goes behind, 0 for none or the top. */
static void send_window_pos_after(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                  const RECT *placed, uint32_t flags, uint32_t after)
{
    WINDOWPOS position;

    memset(&position, 0, sizeof(position));
    position.hwnd = hwnd;
    position.hwndInsertAfter = after;
    position.flags = flags;

    if (placed != NULL) {
        position.x = placed->left;
        position.y = placed->top;
        position.cx = placed->right - placed->left;
        position.cy = placed->bottom - placed->top;
    }

    user32_send_with(call, hwnd, message, 0, &position, sizeof(position), NULL, NULL);
}

static void send_window_pos_at(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               const RECT *placed, uint32_t flags)
{
    send_window_pos_after(call, hwnd, message, placed, flags, 0);
}

/*
 * Showing and hiding ask with no geometry in WM_WINDOWPOSCHANGING;
 * WM_WINDOWPOSCHANGED reports where the window is.
 */
static void send_window_pos(const GuiCall *call, uint32_t hwnd, uint32_t message, bool placed,
                            uint32_t flags)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT where = as_placed(window, window->window);

    send_window_pos_at(call, hwnd, message, placed ? &where : NULL,
                       styled_child(window) ? flags | SWP_CHILD_EXTRA : flags);
}

void user32_ask_in_place(const GuiCall *call, uint32_t hwnd, uint32_t flags)
{
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, flags);

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        RECT place = as_placed(window, window->window);
        NCCALCSIZE_PARAMS sizes = {{place, place, as_placed(window, window->client)}, 0};

        user32_send_with(call, hwnd, WM_NCCALCSIZE, TRUE, &sizes, sizeof(sizes), NULL, NULL);
    }
}

void user32_tell_in_place(const GuiCall *call, uint32_t hwnd, uint32_t flags)
{
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, flags);
}

/* WM_WINDOWPOSCHANGING naming the window @p hwnd is to go behind, with no geometry. */
static void send_window_pos_behind(const GuiCall *call, uint32_t hwnd, uint32_t after,
                                   uint32_t flags)
{
    WINDOWPOS position;

    memset(&position, 0, sizeof(position));
    position.hwnd = hwnd;
    position.hwndInsertAfter = after;
    position.flags = flags;

    user32_send_with(call, hwnd, WM_WINDOWPOSCHANGING, 0, &position, sizeof(position), NULL, NULL);
}

/*
 * An owned window coming to the front takes its owner up behind it, and the
 * owner is told so as a message box's is (Q24FIND, create and refocus).
 */
static void tell_owner_behind(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->owner_hwnd != 0 && user32_window(window->owner_hwnd) != NULL) {
        send_window_pos_behind(call, window->owner_hwnd, hwnd,
                               SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    }
}

/*
 * What a window that goes to the top is told it goes behind: the last of
 * those that are always on top, 0 when it goes over them all (Q121POS).
 */
static uint32_t told_top(const GuiWindow *window)
{
    const GuiWindow *above = gui_window_band_above(&user32_desktop()->windows, window);

    return above != NULL ? above->hwnd : 0;
}

/* The window right above a top-level one in the stacking order, or 0. */
static uint32_t window_above(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t depth = gui_window_depth(windows, window);
    const GuiWindow *above = depth > 0 ? gui_window_at_depth(windows, depth - 1) : NULL;

    return above != NULL ? above->hwnd : 0;
}

/*
 * An owner raised is taken up behind its own windows: each one above it is
 * told first, from the top, that it goes behind the one before it, the first
 * of them where the owner would go, and the owner goes behind the lowest
 * (Q29BASE act_m, bring and place; Q121ALO, three of them). A hidden one is
 * told too (PROVISIONAL): the traces show a hidden window told only as it
 * hands the foreground back to its owner, which hand_on_foreground tells
 * itself (Q30DRAW scr_uncover, Q31DLGX ind_destroy). The answer is that
 * lowest one, or what told_top() says when none of them is above.
 */
static uint32_t tell_owned_above(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);
    GuiWindowList owned;

    if (window == NULL || is_child(window)) {
        return 0;
    }

    uint32_t depth = gui_window_depth(windows, window);
    uint32_t after = told_top(window);

    gui_window_list_start(windows, &owned);
    for (uint32_t above = 0; above < depth; above++) {
        const GuiWindow *other = gui_window_at_depth(windows, above);

        if (other != NULL && gui_window_owns(windows, hwnd, other)) {
            gui_window_list_add(windows, &owned, other);
        }
    }
    for (uint32_t index = 0; index < owned.count; index++) {
        uint32_t next = gui_window_list_hwnd(windows, &owned, index);

        send_window_pos_behind(call, next, after, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        after = next;
    }

    return after;
}

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

static uint32_t owner_tid_of(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? window->owner_tid : 0;
}

/*
 * Who has the focus once the window that has it goes: nobody, or the window
 * in front that it was borrowed from. Each thread has a focus of its own on
 * Windows 95, so what a thread behind the one in front does with its own
 * changes nothing there (Q113ATT, before). The desktop has a single one here,
 * so such a thread borrows it, and the window in front, never told that it
 * went, has it again. STAND-IN until each thread keeps its own (ADR-666).
 */
static uint32_t focus_left(void)
{
    User32Desktop *state = user32_desktop();
    uint32_t lent = state->focus_lent;
    const GuiWindow *window = user32_window(lent);

    state->focus_lent = 0;
    if (window == NULL || gui_window_root(&state->windows, window)->hwnd != state->active) {
        return 0;
    }

    return lent;
}

void user32_tell(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    if (window->owner_tid == call->context.tid) {
        user32_send(call, hwnd, message, wparam, lparam, NULL);
    } else {
        user32_notify(window, message, wparam, lparam);
    }
}

/*
 * An application is a thread here: WM_ACTIVATEAPP names the other one by its
 * thread id, and goes to every top-level window of the thread, the top one
 * first (Q09EXPOS, setup 12-13).
 */
static void tell_application(const GuiCall *call, uint32_t tid, bool active, uint32_t other_tid)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList told;

    gui_window_list_start(windows, &told);
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        if (window->owner_tid == tid) {
            gui_window_list_add(windows, &told, window);
        }
    }

    for (uint32_t index = 0; index < told.count; index++) {
        user32_tell(call, gui_window_list_hwnd(windows, &told, index), WM_ACTIVATEAPP,
                    active ? TRUE : FALSE, other_tid);
    }
}

/*
 * WM_ACTIVATE's high word for a minimized window: its style's WS_MINIMIZE bit
 * moved down a byte, 0x0020 (Q41MDIB, mintop: w=0x00200000).
 */
static uint32_t minimized_word(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? (window->style & WS_MINIMIZE) >> 8 : 0;
}

/*
 * The foreground window gives way to another, or to none. Within one
 * application each is told the other's HWND (Q09EXPOS, setup 27-29); an
 * application that loses the foreground altogether is told which thread
 * took it, and loses the focus (Q01CREAT, child_runs).
 */
static void lose_foreground(const GuiCall *call, uint32_t hwnd, uint32_t next)
{
    User32Desktop *state = user32_desktop();
    uint32_t tid = owner_tid_of(hwnd);
    uint32_t next_tid = next != 0 ? owner_tid_of(next) : 0;
    bool same_application = next != 0 && next_tid == tid;
    uint32_t named = same_application ? next : 0;

    state->active = 0;
    /* With its own thread taking over, WM_NCACTIVATE says it is minimized too (Q80SHL close_n). */
    user32_tell(call, hwnd, WM_NCACTIVATE, same_application ? minimized_word(hwnd) : FALSE, named);
    user32_tell(call, hwnd, WM_ACTIVATE, WA_INACTIVE | minimized_word(hwnd), named);

    if (same_application) {
        return;
    }

    tell_application(call, tid, false, next_tid);
    user32_exclusive_deactivated(tid);

    uint32_t focus = state->focus;

    if (focus != 0 && owner_tid_of(focus) == tid) {
        state->focus = 0;
        if (tid != call->context.tid) {
            user32_focus_leaves(user32_window(focus));
        }
        user32_tell(call, focus, WM_KILLFOCUS, 0, 0);
    }
}

/* The window at the end of a window's owners, itself where nothing owns it; NULL with one gone. */
static GuiWindow *end_of_owners(uint32_t hwnd)
{
    GuiWindow *top = NULL;

    for (uint32_t at = hwnd; at != 0;) {
        top = user32_window(at);
        if (top == NULL) {
            return NULL;
        }
        at = top->owner_hwnd != 0 ? top->owner_hwnd : user32_message_box_owner(at);
    }

    return top;
}

/* The window at the end of its owners keeps it, for GetLastActivePopup (Q91SEND, popup). */
static void note_last_active(uint32_t hwnd)
{
    GuiWindow *top = end_of_owners(hwnd);

    if (top != NULL) {
        top->last_active = hwnd;
    }
}

/* A tool window is none that takes the whole screen, and so the shell's desktop is not. */
static bool takes_whole_screen(const GuiWindow *window)
{
    return (window->ex_style & WS_EX_TOOLWINDOW) == 0 && window->window.left <= 0 &&
           window->window.top <= 0 && window->window.right >= gui_screen_width() &&
           window->window.bottom >= gui_screen_height();
}

/*
 * The shell hears of an activation with the window whose button stands for the
 * active one (gui_shell_active); with none, with 0, or nothing at all.
 *
 * A window over the whole screen is told with the code's high bit set, 0x8004,
 * while it or one it owns is active (PROVISIONAL), and the taskbar goes under
 * it: Paint's View Bitmap covered the taskbar on Windows 95 (SHOTSPA8, PA39).
 */
static void tell_shell_activated(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiWindow *top = end_of_owners(hwnd);
    uint32_t named;

    if (top == NULL || !gui_shell_active(window, user32_window(window->owner_hwnd), top, &named)) {
        return;
    }

    bool full_screen = takes_whole_screen(window) || takes_whole_screen(top);

    user32_shell_tell(HSHELL_WINDOWACTIVATED | (full_screen ? HSHELL_FULL_SCREEN : 0U), named);
}

static RECT covered_bounds(const GuiWindow *window);

/*
 * A window goes to the top of its band with its owners and the windows they
 * own, and each of those owes what it shows again of itself. The whole group
 * is placed in one go, and what each window of it newly shows is marked: a
 * game's menu, a box its frame owns, stayed without its background where
 * another program's window had lain, once a click on the taskbar had brought
 * the frame back. The window itself is the caller's to say.
 */
static void raise_group(const GuiCall *call, GuiWindow *window, User32Repairs *repairs)
{
    uint32_t covered = user32_group_covered(window);

    gui_window_raise(&user32_desktop()->windows, window);
    user32_group_owe(call, window, covered, repairs);
}

/*
 * The window becomes the foreground one and goes on top, and the focus
 * follows it, unless USER32_ACTIVATE_FOR_FOCUS in @p how says that the
 * caller is about to put it in there itself. The rest of @p how is
 * WA_ACTIVE, or WA_CLICKACTIVE when a click did it, as Win32 tells the two
 * apart.
 */
static void gain_foreground(const GuiCall *call, uint32_t hwnd, uint32_t previous,
                            uint32_t previous_tid, uint32_t how)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    bool same_application = previous != 0 && previous_tid == window->owner_tid;
    uint32_t named = same_application ? previous : 0;

    state->active = hwnd;
    if (previous != hwnd) {
        state->previous_active = previous;
    }

    /*
     * The shell's desktop takes the activation where it is, at the bottom
     * (Q83TRAY 40-41: Explorer's Progman active under every other window;
     * PROVISIONAL: why Windows 95 leaves it there was not seen).
     */
    /*
     * Another thread's window raised from here, as when the window active
     * before takes the foreground back from one that went, owes what it was
     * covered by, frame and background, for its own paint, and its thread is
     * told to look, as an activation by call raises one (ADR-077): owing
     * nothing, it left another process's window showing over it
     * (PROVISIONAL: no probe raised another thread's window so).
     */
    if (!user32_shell_is_desktop(hwnd)) {
        User32Repairs repairs = {.count = 0};
        RECT covered =
            window->owner_tid != call->context.tid ? covered_bounds(window) : (RECT) {0, 0, 0, 0};

        raise_group(call, window, &repairs);
        if (!gui_rect_is_empty(covered)) {
            window->active = true;
            user32_invalidate(window, covered, true, true);
            window->frame_whole = true;
            user32_queue_changed(window->owner_tid);
        }
        user32_repairs_run(call, &repairs);

        window = user32_window(hwnd);
        if (window == NULL) {
            return;
        }
    }
    tell_shell_activated(hwnd);
    user32_exclusive_activated(hwnd);

    if (!same_application) {
        tell_application(call, window->owner_tid, true, previous_tid);
    }

    /*
     * A dialog activated from its own program's window while nothing has the
     * focus, as when DialogBox has disabled the owner that had it, hears no
     * WM_SETFOCUS (Q100CFND dm1, dm2 and dm4 against dl1 and dl2).
     */
    bool unfocused_dialog =
        same_application && state->focus == 0 && window->class_atom == USER32_DIALOG_ATOM;
    uint32_t said = how & ~USER32_ACTIVATE_FOR_FOCUS;

    note_last_active(hwnd);
    user32_tell(call, hwnd, WM_NCACTIVATE, TRUE, named);
    user32_tell(call, hwnd, WM_ACTIVATE, said | minimized_word(hwnd), named);
    if ((how & USER32_ACTIVATE_FOR_FOCUS) == 0 && !unfocused_dialog) {
        user32_focus_activated(call, hwnd);
    }
}

/* The other thread's window told it lost the foreground, if it is still to be, then this one won.
 */
static void hand_over(const GuiCall *call, uint32_t hwnd, uint32_t later, uint32_t previous,
                      uint32_t previous_tid, uint32_t how)
{
    if (later != 0 && user32_window(later) != NULL) {
        lose_foreground(call, later, hwnd);
    }
    gain_foreground(call, hwnd, previous, previous_tid, how);
}

/*
 * A window that the foreground can go to: shown and enabled, minimized or not.
 * A dropped list and an open menu's window are none (Q121ACT), nor are the
 * system's own (PROVISIONAL: the box of Alt+Tab was not asked for).
 */
static bool can_take_foreground(const GuiWindow *window)
{
    return window->visible && !is_child(window) && (window->style & WS_DISABLED) == 0 &&
           window->owner_tid != 0 && !is_dropped_list(window) && !user32_is_menu_window(window);
}

/*
 * An ended dialog hands the foreground to its owner even while the owner is
 * still disabled, as MFC keeps its frame through GetSaveFileNameA until the
 * call returns: Windows 95's EndDialog activates the owner whatever its state.
 */
static bool ended_dialog_owner(const GuiWindow *going, const GuiWindow *owner)
{
    return (going->dialog_flags & GUI_DIALOG_ENDED) != 0 && owner->visible && !is_child(owner) &&
           (owner->style & WS_MINIMIZE) == 0;
}

/* Who takes the foreground when the active window goes: the measured rule's (gui_next_active). */
uint32_t user32_next_active(uint32_t leaving, gui_leaves_t leaves)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *going = user32_window(leaving);
    const GuiWindow *next;

    if (going == NULL) {
        return 0;
    }

    const GuiWindow *owner = user32_window(going->owner_hwnd);

    if (leaves != GuiLeavesMinimized && owner != NULL && ended_dialog_owner(going, owner)) {
        return owner->hwnd;
    }
    next = gui_next_active(&state->windows, going, user32_window(state->previous_active), leaves,
                           can_take_foreground);

    return next != NULL ? next->hwnd : 0;
}

/* The topmost window that could take the foreground but neither of two. */
static uint32_t topmost_but(uint32_t first, uint32_t second)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            return 0;
        }
        if (window->visible && window->hwnd != first && window->hwnd != second &&
            !is_dropped_list(window) && (window->style & WS_MINIMIZE) == 0) {
            return window->hwnd;
        }
    }
}

/* What of a window is covered, as the bounding box of its rectangle less what shows of it. */
static RECT covered_bounds(const GuiWindow *window)
{
    GuiRegion shown;
    GuiRegion covered;
    RECT screen = gui_screen_rect();

    gui_window_visible_region(&user32_desktop()->windows, window, screen, &shown);
    gui_window_own_region(window, screen, &covered);
    for (uint32_t index = 0; index < shown.count; index++) {
        gui_region_subtract(&covered, shown.rects[index]);
    }

    return gui_region_bounds(&covered);
}

/* Whether anything shown lies over the window, or the rectangle @p gone did. */
static bool overlapped(const GuiWindow *window, RECT gone)
{
    return !gui_rect_is_empty(covered_bounds(window)) ||
           !gui_rect_is_empty(gui_rect_intersect(gone, window->window));
}

/* Whether @p focus is @p hwnd or one of its children's, however deep. */
static bool focus_within(uint32_t hwnd, uint32_t focus)
{
    for (uint32_t at = focus; at != 0;) {
        const GuiWindow *window = user32_window(at);

        if (window == NULL) {
            return false;
        }
        if (at == hwnd) {
            return true;
        }
        at = window->parent;
    }

    return false;
}

/*
 * A child destroyed with the focus in it, or hidden holding it itself
 * (hide_with), hands the focus to its parent, which is told WM_SETFOCUS naming
 * the child. A parent that gives it straight back (Notepad's does, to the box
 * it is replacing) gets it again: three times in all as a child is destroyed,
 * as it is hidden, before it is told WM_DESTROY and after that, and then it
 * has it to its end and nobody after it, with nobody told (Q22MEMO,
 * wrap_command; Q40MDI, destroywin; the rest PROVISIONAL). A child only hidden
 * is asked for it once (PROVISIONAL).
 */
static void hand_on_focus(const GuiCall *call, uint32_t hwnd, uint32_t rounds)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hwnd);
    uint32_t parent = window != NULL ? window->parent : 0;

    if (!focus_within(hwnd, state->focus)) {
        return;
    }
    if (parent == 0 || owner_tid_of(parent) != call->context.tid) {
        uint32_t focus = state->focus;

        state->focus = focus_left();
        user32_send(call, focus, WM_KILLFOCUS, 0, 0, NULL);
        return;
    }

    for (uint32_t round = 0; round < rounds && focus_within(hwnd, state->focus); round++) {
        uint32_t focus = state->focus;

        state->focus = parent;
        user32_send(call, focus, WM_KILLFOCUS, parent, 0, NULL);
        user32_send(call, parent, WM_SETFOCUS, focus, 0, NULL);
    }
}

static uint32_t others_above(const GuiWindow *window);

/*
 * A window that is hidden or destroyed while in the foreground hands it to
 * the next window down. One of the same thread that something shown still
 * lies above is brought to the top as SetWindowPos does it; one of another
 * thread only hears of it when it next looks for a message (PROVISIONAL:
 * never measured across threads).
 */
static void hand_on_foreground(const GuiCall *call, uint32_t hwnd, uint32_t rounds,
                               gui_leaves_t leaves)
{
    User32Desktop *state = user32_desktop();

    if (state->active != hwnd) {
        hand_on_focus(call, hwnd, rounds);
        return;
    }

    uint32_t tid = owner_tid_of(hwnd);
    uint32_t next = user32_next_active(hwnd, leaves);

    lose_foreground(call, hwnd, next);
    if (next == 0) {
        return;
    }

    const GuiWindow *going = user32_window(hwnd);
    const GuiWindow *taking = user32_window(next);

    /*
     * The top window shown once the leaving one is gone or hidden takes the
     * foreground where it is: nothing is raised or told it moved, and
     * WM_NCACTIVATE redraws its caption (Q09EXPOS, destroy_b and hide_b).
     * Only something shown still above it, a combo box's dropped list,
     * brings the moves back (Q33COMBO, destroy). What follows was measured
     * with the old reference screen's taskbar above every window; the
     * true-colour traces reach only the raise itself, so the owned branch,
     * the repaint and the message box's owner are PROVISIONAL now.
     */
    if (taking == NULL || others_above(taking) == 0) {
        gain_foreground(call, next, hwnd, tid, WA_ACTIVE);
        return;
    }

    /*
     * An owned window hands the foreground back to its owner as it went
     * behind it, with no move to tell of (Q24FIND, cancel).
     */
    if (going != NULL && going->owner_hwnd == next) {
        /*
         * It moves with its owner and is told so first, whether it stays,
         * hidden, as an ended dialog does, or is being destroyed (Q28DLG,
         * modal_ok; Q31DLGX, ind_destroy; Q30DRAW, scr_uncover, all measured
         * with a taskbar above every window). Q24FIND's box, whose procedure
         * is not the probe's, could not show it.
         */
        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false,
                        SWP_SHOWING_SECOND | SWP_NOACTIVATE);
        send_window_pos_behind(call, next, hwnd, SWP_SHOWING_SECOND);
    } else if (owner_tid_of(next) == call->context.tid) {
        RECT left_behind = going != NULL ? going->window : (RECT) {0, 0, 0, 0};
        /*
         * A window that kept what was under it put it back: the next is not
         * repainted. A message box's owner is not told it moved either
         * (Q21MBOX, a box's owner), as an owned window's owner is not; the
         * box is owned on Windows 95, while here its owner is kept apart. An
         * unowned dialog's next window is told (Q28DLG, close).
         */
        bool restored = going != NULL && going->bits_saved;
        bool told_moved = !restored || !user32_is_message_box(hwnd);

        send_window_pos(call, next, WM_WINDOWPOSCHANGING, false, SWP_SHOWING_SECOND);

        /*
         * Where the window that went lay over it, its frame is redrawn
         * active before it is told it is (Q09EXPOS, destroy_b, measured with
         * a taskbar above every window).
         */
        GuiWindow *window = user32_window(next);

        if (window != NULL && !restored && overlapped(window, left_behind)) {
            window->active = true;
            user32_send(call, next, WM_NCPAINT, 1, 0, NULL);

            window = user32_window(next);
            if (window != NULL && gui_update_pending(window)) {
                (void) user32_erase(call, next);
            }
        }

        if (told_moved) {
            send_window_pos(call, next, WM_WINDOWPOSCHANGED, true, SWP_RAISED);
        }
    }

    gain_foreground(call, next, hwnd, tid, WA_ACTIVE);
}

/*
 * A click activates the window it lands in, as Windows 95 hands the
 * foreground on (Q11CLICK, click_a): the foreground window gives way; the
 * clicked one, if anything lies above it, is raised, its frame drawn active
 * and whole and what was covered of it erased, all before it is told it is
 * active, by WA_CLICKACTIVE. What was covered is painted from its next
 * WM_PAINT. The pointer then moves over what has changed under it. @p how
 * is what WM_ACTIVATE says did it.
 */
void user32_activate(const GuiCall *call, uint32_t hwnd, uint32_t how)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window = user32_window(hwnd);

    /* A child on the desktop can be active, and a window inside another without WS_CHILD. */
    if (window == NULL || state->active == hwnd || (is_child(window) && styled_child(window))) {
        return;
    }

    /* The thread's WH_CBT hook may refuse it, before anything is said (ADR-248). */
    CBTACTIVATESTRUCT asked = {how == WA_CLICKACTIVE ? 1 : 0, state->active};

    if (user32_cbt(call, USER32_HCBT_ACTIVATE, hwnd, 0, &asked, sizeof(asked)) != 0) {
        return;
    }
    window = user32_window(hwnd);
    if (window == NULL || state->active == hwnd) {
        return;
    }

    uint32_t previous = state->active;
    uint32_t previous_tid = owner_tid_of(previous);
    /*
     * Another thread's window is told it lost the foreground once this one
     * has gone where it goes: that thread may run as soon as its notices are
     * queued, while this one is still being asked about its move, and must
     * not find itself still on top (gui.click_activate).
     */
    uint32_t later = previous != 0 && previous_tid != window->owner_tid ? previous : 0;

    if (previous != 0 && later == 0) {
        lose_foreground(call, previous, hwnd);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    /*
     * A hidden window, as a dialog is when its first control is given the
     * focus, is raised with nothing to draw: no paint (Q28DLG, modeless and
     * modal_ok); told WM_WINDOWPOSCHANGED, with SWP_NOREDRAW, only when it
     * went past a window, as a dialog goes past its combo boxes' lists
     * (Q33COMBO, dlg).
     */
    if (!window->visible) {
        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, SWP_SHOWING_SECOND);
        tell_owner_behind(call, hwnd);
        window = user32_window(hwnd);
        if (window == NULL) {
            return;
        }

        User32Repairs repairs = {.count = 0};
        bool past = below_shown(window);

        raise_group(call, window, &repairs);
        user32_repairs_run(call, &repairs);
        if (past) {
            send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, SWP_RAISED | SWP_NOREDRAW);
        }
        hand_over(call, hwnd, later, previous, previous_tid, how);
        return;
    }

    /*
     * The shell's desktop is activated where it is, at the bottom, as a click
     * on it leaves every window over it (Q83TRAY 40-41: Explorer's Progman
     * active under every other window).
     */
    if (user32_shell_is_desktop(hwnd)) {
        hand_over(call, hwnd, later, previous, previous_tid, how);
        return;
    }

    /*
     * An owner under its own windows stays where it is: it is told it goes
     * behind the one above, and nothing is asked, drawn or told after
     * (Q24FIND, owner).
     */
    uint32_t above = window_above(window);
    const GuiWindow *above_window = user32_window(above);

    if (above_window != NULL && gui_window_owns(&state->windows, hwnd, above_window) &&
        !gui_window_raise_changes(&state->windows, window)) {
        send_window_pos_behind(call, hwnd, tell_owned_above(call, hwnd), SWP_SHOWING_SECOND);
        tell_owner_behind(call, hwnd);
        hand_over(call, hwnd, later, previous, previous_tid, how);
        return;
    }

    /*
     * A window nothing shown lies above is activated where it is: no move is
     * asked about or told (every probe from Q01CREAT to Q31DLGX on the
     * true-colour screen).
     */
    if (others_above(window) == 0) {
        hand_over(call, hwnd, later, previous, previous_tid, how);
        return;
    }

    /* Nothing moves under the pointer when the window was already where it goes (Q24FIND). */
    bool moves = gui_window_raise_changes(&state->windows, window);

    uint32_t after = told_top(window);

    send_window_pos_behind(call, hwnd, after, SWP_SHOWING_SECOND);
    tell_owner_behind(call, hwnd);

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    User32Repairs repairs = {.count = 0};
    RECT covered = covered_bounds(window);

    raise_group(call, window, &repairs);

    /*
     * A window nothing lay over has its caption redrawn by WM_NCACTIVATE (Q15NCWIN, activate_a),
     * and so has one that lay where it goes, under what is always on top (Q121BND). Another
     * thread's window cannot be called into from here: its frame stays owed, for its own
     * BeginPaint, and its thread is told to look (ADR-077).
     */
    if (moves && !gui_rect_is_empty(covered)) {
        window->active = true;
        user32_invalidate(window, covered, true, true);
        window->frame_whole = true;
        user32_repairs_add(&repairs, hwnd);
    }
    user32_repairs_run(call, &repairs);

    /* A window already where it goes is not told it moved (Q29BASE act_o). */
    window = user32_window(hwnd);
    if (moves && window != NULL) {
        RECT where = as_placed(window, window->window);

        send_window_pos_after(call, hwnd, WM_WINDOWPOSCHANGED, &where, SWP_RAISED, after);
    }
    hand_over(call, hwnd, later, previous, previous_tid, how);
    if (moves) {
        user32_pointer_moved_under();
    }
}

/*
 * A window minimized in the foreground gives it to the next window down that
 * is shown and not minimized, or to none, once it has been placed (Q41MDIB,
 * mintop: deactivated after WM_WINDOWPOSCHANGED; with none of its own left,
 * WM_ACTIVATEAPP tells it another thread took it). How the next one is told
 * was not measured: it takes the foreground where it is (PROVISIONAL).
 */
void user32_minimized_gives_way(const GuiCall *call, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();

    if (state->active != hwnd) {
        return;
    }

    uint32_t tid = owner_tid_of(hwnd);
    uint32_t next = user32_next_active(hwnd, GuiLeavesMinimized);

    lose_foreground(call, hwnd, next);
    if (next != 0) {
        gain_foreground(call, next, hwnd, tid, WA_ACTIVE);
    }
}

/* Whether a window is the caller's own, or of a thread that shares its input (ADR-666). */
static bool shares_input(const GuiCall *call, const GuiWindow *window)
{
    return window != NULL && user32_same_input(window->owner_tid, call->context.tid);
}

/*
 * A disabled window never takes the focus (Q31DLGX, ndc_disabled). A window
 * of a thread attached to the caller's is told by its own thread.
 */
void user32_set_focus(const GuiCall *call, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *taking = user32_window(hwnd);

    if (state->focus == hwnd || (taking != NULL && (taking->style & WS_DISABLED) != 0)) {
        return;
    }
    /* The thread's WH_CBT hook may refuse it, with the window losing it (ADR-248). */
    if (user32_cbt(call, USER32_HCBT_SETFOCUS, hwnd, state->focus, NULL, 0) != 0 ||
        state->focus == hwnd) {
        return;
    }

    const GuiWindow *front = user32_window(state->active);
    bool had_it = shares_input(call, user32_window(state->focus));
    uint32_t previous = had_it ? state->focus : 0;

    /* Behind another program's window the focus is only borrowed (focus_left). */
    if (front == NULL || shares_input(call, front)) {
        state->focus_lent = 0;
    } else if (!had_it) {
        state->focus_lent = state->focus;
    }
    state->focus = hwnd != 0 ? hwnd : focus_left();
    user32_tell(call, previous, WM_KILLFOCUS, hwnd, 0);
    user32_tell(call, hwnd, WM_SETFOCUS, previous, 0);
}

void user32_activate_and_focus(const GuiCall *call, uint32_t hwnd)
{
    uint32_t top = 0;

    for (const GuiWindow *at = user32_window(hwnd); at != NULL; at = user32_window(at->parent)) {
        if ((at->style & (WS_DISABLED | WS_MINIMIZE)) != 0) {
            return;
        }
        top = at->hwnd;
        if (!styled_child(at)) {
            break;
        }
    }
    if (user32_desktop()->active != top) {
        user32_activate(call, top, WA_ACTIVE | USER32_ACTIVATE_FOR_FOCUS);
    }
    if (user32_desktop()->active == top) {
        user32_set_focus(call, hwnd);
    }
}

/*
 * The focus as the caller's thread sees it: its own window's, or none when
 * another thread's window has it, as each Windows 95 queue has its own. A
 * window that lost it to another program has it until its thread tells it so:
 * WM_ACTIVATE comes before that, and there programs and dialogs ask what to
 * give it back to. Attached threads see each other's (Q113ATT).
 */
uint32_t user32_thread_focus(const GuiCall *call)
{
    uint32_t focus = user32_desktop()->focus;

    return shares_input(call, user32_window(focus)) ? focus : user32_focus_leaving(call);
}

DWORD WINAPI u32_GetFocus(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGetFocus);

    DWORD focus = user32_thread_focus(&call);

    gui_gateway_leave(&call);

    return focus;
}

/*
 * The window that had the focus is told first, naming the new one, then the
 * new one, naming the old; NULL takes the focus from the caller's own window
 * (Q13KEYS, no_focus, kid, button), and leaves another program its focus
 * (PROVISIONAL). Only the caller's own windows can be given it, and those of
 * a thread it is attached to (Q113ATT, set).
 * An owned window, or one on it, that is not active is activated first,
 * shown or not (Q24FIND, refocus; Q28DLG, modal_close); so is a shown
 * unowned one, as the Calculator brings its Statistics box forward and goes
 * back from it. The answer is the window that had it, if it was the
 * caller's: once another was activated, that one, which had it from that
 * (Q113ATT, mine; Q100FOC, set_top), or for a dialog, which gives it to a
 * control of its own, the one before (PROVISIONAL).
 */
DWORD WINAPI u32_SetFocus(DWORD hWnd)
{
    GuiCall call;
    DWORD previous = 0;

    gui_gateway_enter(&call, GuiOpSetFocus);

    User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hWnd);
    bool had_it = shares_input(&call, user32_window(state->focus));

    if (hWnd == 0 ? had_it : shares_input(&call, window)) {
        const GuiWindow *root = window != NULL ? gui_window_root(&state->windows, window) : NULL;

        previous = had_it ? state->focus : 0;
        if (root != NULL && root->hwnd != state->active &&
            (root->owner_hwnd != 0 || root->visible)) {
            uint32_t top = root->hwnd;
            bool dialog = root->class_atom == USER32_DIALOG_ATOM;

            user32_activate(&call, top, WA_ACTIVE | USER32_ACTIVATE_FOR_FOCUS);
            if (state->active == top && !dialog) {
                previous = top;
            }
        }
        user32_set_focus(&call, hWnd);
    }

    gui_gateway_leave(&call);

    return previous;
}

/* What ShowWindow sends a hidden window it shows, in Windows 95's order (Q01CREAT). */
static bool paints_later(const GuiWindow *window);
static void draw_shown_clipped(const GuiCall *call, uint32_t hwnd);
static void draw_placed(const GuiCall *call, uint32_t hwnd, uint32_t region, bool always_erase,
                        bool later, User32Repairs *repairs);

/* In a frame of its own: a region is large, and what is sent from a show nests deep. */
__attribute__((noinline)) static bool nothing_seen(const GuiWindow *window)
{
    GuiRegion seen;

    user32_visible_whole(window, window->window, &seen);

    return seen.count == 0;
}

/*
 * A window ShowWindow shows has its frame and background drawn now, from
 * inside the call (Q01CREAT), with the children it clips, whether it took
 * the activation or not; a window with no frame is not told again from its
 * BeginPaint (Q43USER, setparent0). Shown without the activation, it is
 * erased now too (PROVISIONAL: no probe traced such a show's messages).
 * Paint's thumbnail, a popup whose child view draws from UpdateWindow
 * before the popup's own WM_PAINT, was erased over that view when its erase
 * waited for the paint. Another thread's window is not called into from here:
 * it keeps all it owes, its frame too, for its own paint, and its thread is
 * told to look (ADR-077).
 */
static void draw_shown(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    /*
     * A top-level window shown where nothing of it can be seen, under others or
     * past the screen's edges, owes nothing: it is told of no frame and no
     * paint, now or later, until something of it shows (Q123CVR under, out).
     */
    if (window != NULL && window->parent == 0 && nothing_seen(window)) {
        window->frame_whole = false;
        user32_validate(window, window->window, true);
        /* What a box above it keeps is not what is under it any more. */
        user32_saved_bits_touched(window, window->window);
        return;
    }

    if (window != NULL && window->owner_tid != call->context.tid) {
        window->frame_whole = true;
        user32_queue_changed(window->owner_tid);
        return;
    }
    if (window != NULL) {
        window->frame_whole = false;
    }
    user32_send(call, hwnd, WM_NCPAINT, 1, 0, NULL);

    window = user32_window(hwnd);
    if (window != NULL && window->update_erase) {
        (void) user32_erase(call, hwnd);
    }
    user32_repair_children(call, hwnd);
}

/*
 * Whether a window's parents' clients leave nothing of it to see: one moved
 * past its parent's edge has nothing to draw (Q43USER, setparentt).
 */
static bool clipped_away(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    RECT area = window->window;

    for (const GuiWindow *parent = gui_window_parent(windows, window); parent != NULL;
         parent = gui_window_parent(windows, parent)) {
        area = gui_rect_intersect(area, parent->client);
    }

    return gui_rect_is_empty(area);
}

/*
 * A child shown with nothing to it, 0 by 0, is drawn nothing and owes its
 * whole frame to the first paint it gets, whatever sizes it before then
 * (Q50CCC hd_make: a header made empty, then placed by HDM_LAYOUT, is sent
 * NCPAINT 1). Its parent is not repaired for it either (PROVISIONAL: the
 * parents there owed nothing then).
 */
static void owe_first_frame(GuiWindow *window)
{
    if (gui_rect_is_empty(window->window)) {
        window->frame_whole = true;
    }
}

/*
 * A child is shown in place, with no activation. Under a parent on the
 * screen that does not clip its children, the parent's background is drawn
 * under it now and the child is drawn, frame and background, from its own
 * next paint (Q31DLGX, defer_back and ind_control); under one that does, it
 * is drawn now, and its children with it when it clips them. Its size and
 * place were told when it was made, so they are not told again (defer_back).
 */
static void show_child(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    User32Repairs repairs = {.count = 0};

    user32_send(call, hwnd, WM_SHOWWINDOW, TRUE, 0, NULL);

    GuiWindow *window = user32_window(hwnd);
    const GuiWindow *parent = window != NULL ? gui_window_parent(windows, window) : NULL;

    /*
     * A child whose parent is not shown is only marked shown: nothing is
     * placed, and it is told no more (86:12-18: the Open box's hook dialog,
     * shown inside the box's WM_INITDIALOG, hears SHOWWINDOW and then only
     * the SetWindowPos that sizes it, and is never painted, 0 wide).
     */
    if (window != NULL && parent != NULL && !gui_window_shown(windows, parent)) {
        window->visible = true;
        user32_invalidate(window, window->window, true, true);
        owe_first_frame(window);
        return;
    }
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, SWP_SHOWING_FIRST);

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    if (!paints_later(window)) {
        draw_shown_clipped(call, hwnd);
    } else {
        window->visible = true;
        user32_invalidate(window, window->window, true, true);
        owe_first_frame(window);
        if (gui_window_shown(windows, window) && !clipped_away(window) &&
            !gui_rect_is_empty(window->window)) {
            draw_placed(call, hwnd, 1, false, true, &repairs);
            user32_repairs_run(call, &repairs);
        }
    }

    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, SWP_SHOWN);

    window = user32_window(hwnd);
    if (window == NULL || window->size_told) {
        return;
    }

    RECT client = as_placed(window, window->client);
    uint32_t size = pack(client.right - client.left, client.bottom - client.top);

    window->size_told = true;
    user32_send(call, hwnd, WM_SIZE, 0, size, NULL);
    user32_send(call, hwnd, WM_MOVE, 0, pack(client.left, client.top), NULL);
}

/* How many windows shown above a top-level one are not its own. */
static uint32_t others_above(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t depth = gui_window_depth(windows, window);
    uint32_t count = 0;

    for (uint32_t above = 0; above < depth; above++) {
        const GuiWindow *other = gui_window_at_depth(windows, above);

        if (other != NULL && other->visible && !gui_window_owns(windows, window->hwnd, other)) {
            count++;
        }
    }

    return count;
}

/*
 * An owner taken up past other windows behind a window of its own that was
 * shown is told where it went (Q30DRAW, scr_cover); one already right behind
 * it is not (Q29BASE, popup).
 */
static void tell_owner_moved(const GuiCall *call, uint32_t hwnd, uint32_t owner_hwnd,
                             uint32_t above_before)
{
    const GuiWindow *owner = user32_window(owner_hwnd);

    if (owner == NULL || others_above(owner) >= above_before) {
        return;
    }

    RECT where = as_placed(owner, owner->window);

    send_window_pos_after(
        call, owner_hwnd, WM_WINDOWPOSCHANGED, &where,
        SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE, hwnd);
}

/* Whether @p hwnd is @p family or one of its windows, however deep. */
static bool within(uint32_t family, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (const GuiWindow *at = user32_window(hwnd); at != NULL;
         at = gui_window_parent(windows, at)) {
        if (at->hwnd == family) {
            return true;
        }
    }

    return false;
}

static void show_made(const GuiCall *call, uint32_t hwnd, bool made_visible)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *shown = user32_window(hwnd);
    uint32_t owner_hwnd = shown != NULL ? shown->owner_hwnd : 0;
    const GuiWindow *owner = user32_window(owner_hwnd);
    uint32_t owner_above = owner != NULL ? others_above(owner) : 0;

    if (shown != NULL && is_child(shown)) {
        show_child(call, hwnd);
        return;
    }

    /*
     * A window already on top keeps its place: SWP_NOZORDER is in what it is
     * told afterwards only then (Q11CLICK, where it was not; Q01CREAT).
     */
    uint32_t shown_flags = shown != NULL && gui_window_depth(&state->windows, shown) == 0
                               ? SWP_SHOWN
                               : SWP_SHOWN & ~SWP_NOZORDER;
    /*
     * A window already active, as a dialog is once its first control took
     * the focus, is shown with nothing to activate: an unowned one keeps its
     * place too, and so does a dialog of the dialog manager's own class
     * whatever owns it (Q31DLGX, ind_create and ind_modal), while a dialog of
     * the program's own class puts its owner behind it (Q28DLG, modeless and
     * modal_ok). Why the class decides is not known (PROVISIONAL).
     */
    /*
     * A child on the desktop is shown as a top-level window is, its frame
     * and background drawn at once, but takes no activation (Q43USER,
     * setparent0).
     */
    bool inert = shown != NULL && styled_child(shown);
    bool already_active = state->active == hwnd || inert;
    /*
     * A dialog the dialog manager has not given a focus yet, because its
     * procedure answered WM_INITDIALOG with FALSE or shows it from inside, is
     * activated first and raised, then shown as an active one is (86F:37-46:
     * SHOWWINDOW, then WINDOWPOSCHANGING 0x3, NCACTIVATE, ACTIVATE and
     * SETFOCUS, then 0x57; 86R:135-142, the Color box, with no focus to take).
     */
    bool activate_first = !already_active && shown != NULL &&
                          shown->class_atom == USER32_DIALOG_ATOM && !made_visible &&
                          (shown->style & WS_DISABLED) == 0;
    bool keeps_place =
        (already_active || activate_first) && shown != NULL &&
        (shown->owner_hwnd == 0 || shown->class_atom == USER32_DIALOG_ATOM || made_visible);
    uint32_t quiet = keeps_place ? SWP_NOACTIVATE | SWP_NOZORDER : 0;

    user32_send(call, hwnd, WM_SHOWWINDOW, TRUE, 0, NULL);
    if (activate_first && user32_window(hwnd) != NULL) {
        uint32_t before = state->active;
        uint32_t before_tid = owner_tid_of(before);

        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, SWP_NOSIZE | SWP_NOMOVE);
        if (before != 0 && before != hwnd) {
            lose_foreground(call, before, hwnd);
        }
        /* Its owner hears it once (Q24FIND, create: WINDOWPOSCHANGING 0x13). */
        tell_owner_behind(call, hwnd);
        if (user32_window(hwnd) != NULL) {
            gain_foreground(call, hwnd, before, before_tid, WA_ACTIVE);
        }
        already_active = true;
    }
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, SWP_SHOWING_FIRST | quiet);

    /*
     * An owned window not yet active puts its owner behind it twice (Q29BASE
     * popup). A dialog is active before it is shown on Windows 95, its first
     * control having taken the focus or the activation above given it, and
     * its owner hears it once (Q24FIND, create).
     */
    if (!already_active && shown != NULL && shown->class_atom != USER32_DIALOG_ATOM) {
        tell_owner_behind(call, hwnd);
    }

    /*
     * The foreground window gives way before the shown one hears it is
     * active when it is the same application's (Q09EXPOS, setup 25-27);
     * another application's is told whenever its thread next looks.
     */
    uint32_t previous = state->active != hwnd && !inert ? state->active : 0;
    uint32_t previous_tid = owner_tid_of(previous);

    if (previous != 0) {
        lose_foreground(call, previous, hwnd);
    }

    /*
     * Its owner hears it a second time when it was already active, or when
     * it is the dialog manager's (Q28DLG, modal_ok; Q24FIND, create); an
     * owned popup's owner hears it once (Q29BASE, popup; Q30DRAW, scr_cover).
     */
    if (!keeps_place && shown != NULL &&
        (already_active || shown->class_atom == USER32_DIALOG_ATOM)) {
        tell_owner_behind(call, hwnd);
    }

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    user32_save_bits(window);
    window->visible = true;
    user32_invalidate(window, window->window, true, true);
    user32_shell_tell_listed(HSHELL_WINDOWCREATED, window);

    if (state->active != hwnd && !inert) {
        gain_foreground(call, hwnd, previous, previous_tid, WA_ACTIVE);
    }

    draw_shown(call, hwnd);

    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, shown_flags | (quiet & SWP_NOACTIVATE));
    if (owner != NULL) {
        tell_owner_moved(call, hwnd, owner_hwnd, owner_above);
    }
    /* What is under the pointer may have changed, so it moves over it again (Q24FIND, second). */
    user32_pointer_moved_under();

    window = user32_window(hwnd);
    if (window == NULL || window->size_told) {
        return;
    }

    uint32_t size = pack(window->client.right - window->client.left,
                         window->client.bottom - window->client.top);
    uint32_t origin = pack(window->client.left, window->client.top);

    /* One made maximized or minimized hears it again, as it heard it then (Q121MADE). */
    window->size_told = true;
    user32_send(call, hwnd, WM_SIZE, user32_size_type(window->style), size, NULL);
    user32_send(call, hwnd, WM_MOVE, 0, origin, NULL);
}

static void show(const GuiCall *call, uint32_t hwnd)
{
    show_made(call, hwnd, false);
}

/*
 * SW_MINIMIZE and SW_SHOWMINNOACTIVE minimize a window, shown or not; a
 * hidden one is minimized where it is not seen, then shown without taking
 * the foreground; SW_SHOWMINIMIZED shows it as ShowWindow shows any window,
 * active (PROVISIONAL: Q63WIN measured only where SW_SHOWMINNOACTIVE put it;
 * the documented rule for the rest). One that was shown, and hid itself as it
 * heard that it is minimized, stays hidden: so a program leaves the taskbar
 * for an icon in the tray.
 */
static void show_inactive(const GuiCall *call, uint32_t hwnd);

static void show_minimized(const GuiCall *call, uint32_t hwnd, bool activates, bool was_visible)
{
    user32_minimize_window(call, hwnd);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->visible || was_visible) {
        return;
    }
    if (activates) {
        show(call, hwnd);
        return;
    }
    show_inactive(call, hwnd);
}

/*
 * A window shown where it is in the order, the active window staying active:
 * a hidden one minimized without the foreground, and SW_SHOWNOACTIVATE and
 * SW_SHOWNA, as Windows 95 documents them (Q80SHL close: the other thread's
 * window so shown never took the foreground; PROVISIONAL past it).
 */
static void show_inactive(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window;

    user32_send(call, hwnd, WM_SHOWWINDOW, TRUE, 0, NULL);
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false,
                    SWP_SHOWING_FIRST | SWP_NOACTIVATE | SWP_NOZORDER);

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }
    window->visible = true;
    user32_invalidate(window, window->window, true, true);
    user32_shell_tell_listed(HSHELL_WINDOWCREATED, window);
    draw_shown(call, hwnd);
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, SWP_SHOWN | SWP_NOACTIVATE);
}

static void hide_with(const GuiCall *call, uint32_t hwnd, bool tell, uint32_t changing,
                      uint32_t changed)
{
    if (tell) {
        user32_send(call, hwnd, WM_SHOWWINDOW, FALSE, 0, NULL);
    }
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, changing);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    bool was_shown = gui_window_shown(&user32_desktop()->windows, window);
    GuiRegion seen;

    if (was_shown) {
        user32_visible(window, window->window, &seen);
    }
    if (window->visible) {
        user32_shell_tell_listed(HSHELL_WINDOWDESTROYED, window);
    }
    window->visible = false;
    if (was_shown) {
        RECT owed;

        (void) user32_restore_bits(window, &seen, &owed);
        user32_uncover_window(call, window, owed);
    }
    send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, changed);
    /*
     * A hidden window that holds the focus itself hands it to its parent at
     * once (Q51CCD tv_edit1: a tree's label edit hidden, EN_KILLFOCUS before
     * TVN_ENDLABELEDIT), but one holding the window with the focus leaves
     * the focus there until something else takes it: GALLERY's pages, hidden
     * by ShowWindow, keep their edit's and their list view's focus until the
     * next click (list|05, tree|03). The active window hands the foreground,
     * and the focus with it, on.
     */
    User32Desktop *state = user32_desktop();

    if (state->active == hwnd) {
        hand_on_foreground(call, hwnd, 1, GuiLeavesHidden);
    } else if (state->focus == hwnd) {
        hand_on_focus(call, hwnd, 1);
    }
}

/*
 * ShowWindow's hide leaves the order and the activation alone, unless it
 * hides the active window (Q43USER, setparentt: 0x97 for an inactive
 * top-level window; Q09EXPOS and Q44PLACE: 0x83 for the active one).
 */
static void hide(const GuiCall *call, uint32_t hwnd)
{
    uint32_t quiet = user32_desktop()->active == hwnd ? 0 : SWP_NOACTIVATE | SWP_NOZORDER;

    hide_with(call, hwnd, true, SWP_HIDING | quiet, SWP_HIDDEN | quiet);
}

void user32_hide_window(const GuiCall *call, uint32_t hwnd)
{
    hide(call, hwnd);
}

void user32_show_window_inactive(const GuiCall *call, uint32_t hwnd)
{
    show_inactive(call, hwnd);
}

/*
 * EndDialog's SetWindowPos (Q28DLG, modal_ok). A window not shown yet is
 * still asked, and nothing else (Q28DLG, modal_init).
 */
void user32_hide_quietly(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->visible) {
        hide_with(call, hwnd, false, SWP_HIDING | SWP_NOACTIVATE | SWP_NOZORDER,
                  SWP_HIDDEN | SWP_NOACTIVATE | SWP_NOZORDER);
    } else if (window != NULL) {
        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false,
                        SWP_HIDING | SWP_NOACTIVATE | SWP_NOZORDER);
    }
}

/*
 * A child's creation or destruction, which names the child, is told to its
 * parent alone, not to the parents above it as a press is (Q29BASE create,
 * a grandchild; Q51CCD lv_edit1, a list view's label edit destroyed),
 * unless the child asks not to (WS_EX_NOPARENTNOTIFY). A window without
 * WS_CHILD inside another tells nothing (Q43USER, end_m).
 */
static void notify_parents(const GuiCall *call, uint32_t hwnd, uint32_t event)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && is_child(window) && styled_child(window) &&
        (window->ex_style & WS_EX_NOPARENTNOTIFY) == 0) {
        user32_send(call, window->parent, WM_PARENTNOTIFY, event | (window->id << 16), hwnd, NULL);
    }
}

/* WM_DESTROY goes to a window, then to each of its children, parents first. */
static void send_destroy(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList children;

    /* Even with nothing on the clipboard, just before WM_DESTROY (Q22MEMO destroy). */
    user32_clipboard_render_all(call, hwnd);

    GuiWindow *told = user32_window(hwnd);

    if (told != NULL) {
        told->destroy_told = true;
    }
    user32_send(call, hwnd, WM_DESTROY, 0, 0, NULL);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    gui_window_list_start(windows, &children);
    for (const GuiWindow *child = gui_window_child_at(windows, window, 0); child != NULL;
         child = gui_window_child_at(windows, window, children.count)) {
        gui_window_list_add(windows, &children, child);
    }

    for (uint32_t index = 0; index < children.count; index++) {
        send_destroy(call, gui_window_list_hwnd(windows, &children, index));
    }
}

/* The small picture WM_SETICON made of a window's big icon goes with it. */
static void forget_icon_made(GuiWindow *window)
{
    if (window->icon_made != 0) {
        user32_icon_forget(window->icon_made);
        window->icon_made = 0;
    }
}

/*
 * The children go first, each told WM_NCDESTROY before its parent is, and
 * then the window itself. The windows of a thread that has ended are told
 * nothing (@p tell false): there is nobody left to answer.
 */
static void free_family(const GuiCall *call, uint32_t hwnd, bool tell)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    for (const GuiWindow *child = gui_window_child_at(&state->windows, window, 0); child != NULL;
         child = gui_window_child_at(&state->windows, window, 0)) {
        free_family(call, child->hwnd, tell);
        window = user32_window(hwnd);
        if (window == NULL) {
            return;
        }
    }

    if (tell) {
        user32_send(call, hwnd, WM_NCDESTROY, 0, 0, NULL);
    }

    if (state->focus == hwnd) {
        state->focus = focus_left();
    }
    if (state->capture == hwnd) {
        state->capture = 0;
    }
    if (state->system_modal == hwnd) {
        state->system_modal = 0;
    }
    if (state->previous_active == hwnd) {
        state->previous_active = 0;
    }
    user32_lock_forget(hwnd);
    user32_switch_forget(hwnd);
    user32_shell_forget(hwnd);
    user32_hot_keys_forget_window(hwnd);

    window = user32_window(hwnd);
    if (window != NULL) {
        user32_forget_window_queue(window);
        if (window->menu != 0) {
            gui_menu_destroy(&state->menus, window->menu);
        }
        if (window->system_menu != 0) {
            gui_menu_destroy(&state->menus, window->system_menu);
        }
        if ((window->dialog_flags & GUI_DIALOG_OWN_FONT) != 0) {
            (void) gui_gdi_delete(&state->gdi, window->font,
                                  gui_dc_selects(&state->dcs, window->font), NULL, NULL);
        }
    }

    user32_memo_forget(hwnd);
    user32_listbox_forget(hwnd);
    user32_tree_forget(hwnd);
    user32_combo_forget(hwnd);
    user32_clipboard_forget(hwnd);
    user32_caret_forget(hwnd);
    user32_mdi_forget(hwnd);
    user32_exclusive_window_gone(hwnd);
    gui_props_release_window(&state->props, hwnd, user32_release_property_atom);

    GuiWindow *gone = user32_window(hwnd);

    if (gone != NULL) {
        user32_update_clear(gone);
        user32_shape_forget(gone);
        forget_icon_made(gone);
        (void) gui_dc_free(&user32_desktop()->dcs, gone->own_dc);
    }
    gui_window_free(&state->windows, hwnd);
}

static void mark_destroying(GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;

    window->destroying = true;

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        mark_destroying(child);
    }
}

/*
 * The windows a window owns go before it does (PROVISIONAL: Q24FIND's owner
 * outlived its box, so the order was never measured). The windows its open
 * menu is in are the menu loop's, which takes them away as it ends.
 */
static void destroy_owned(const GuiCall *call, uint32_t hwnd)
{
    for (uint32_t round = 0; round < GUI_WINDOW_CAPACITY; round++) {
        uint32_t cursor = 0;
        uint32_t owned = 0;

        for (GuiWindow *window = gui_window_next(&user32_desktop()->windows, &cursor);
             window != NULL && owned == 0;
             window = gui_window_next(&user32_desktop()->windows, &cursor)) {
            if (window->owner_hwnd == hwnd && !window->destroying &&
                !user32_is_menu_window(window)) {
                owned = window->hwnd;
            }
        }
        if (owned == 0 || !user32_destroy_window(call, owned)) {
            return;
        }
    }
}

/* Whether the last pointer message went to @p hwnd or to a window inside it. */
static bool holds_pointer(uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (const GuiWindow *at = user32_window(user32_desktop()->pointer_window); at != NULL;
         at = gui_window_parent(windows, at)) {
        if (at->hwnd == hwnd) {
            return true;
        }
    }

    return false;
}

/*
 * Whether DestroyWindow may take the window now: not when it was taken
 * already, or was told WM_DESTROY as its family went. A child of a window
 * being destroyed may still be destroyed on its own before that, as MFC
 * destroys its control bars from its frame's WM_DESTROY (PROVISIONAL:
 * Windows allows it; the order of its messages is unmeasured).
 */
static bool destroyable(const GuiWindow *window)
{
    return window != NULL && !window->destroy_started && !window->destroy_told;
}

bool user32_destroy_window(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (!destroyable(window) || window->owner_tid != call->context.tid) {
        return false;
    }

    /* The thread's WH_CBT hook may refuse it, before anything is said (ADR-248). */
    if (user32_cbt(call, USER32_HCBT_DESTROYWND, hwnd, 0, NULL, 0) != 0) {
        return false;
    }
    window = user32_window(hwnd);
    if (!destroyable(window)) {
        return false;
    }
    window->destroy_started = true;

    destroy_owned(call, hwnd);

    window = user32_window(hwnd);
    if (window == NULL) {
        return false;
    }

    notify_parents(call, hwnd, WM_DESTROY);

    window = user32_window(hwnd);
    if (window == NULL) {
        return false;
    }

    mark_destroying(window);

    /*
     * A child is told it is hidden first, and a top-level window is not
     * (Q48CCA's controls and Q40MDI's children; Q01CREAT and Q03PAINT),
     * unless it has WS_CHILD beside WS_POPUP.
     */
    if (window->visible && (window->style & WS_CHILD) != 0) {
        user32_send(call, hwnd, WM_SHOWWINDOW, FALSE, 0, NULL);
        window = user32_window(hwnd);
        if (window == NULL) {
            return true;
        }
    }

    bool top_level_went = false;
    uint32_t rounds = window->visible ? 2U : 1U;

    if (window->visible) {
        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGING, false, SWP_DESTROYING);

        window = user32_window(hwnd);
        if (window != NULL) {
            bool was_shown = gui_window_shown(&user32_desktop()->windows, window);
            GuiRegion seen;

            top_level_went = was_shown && !is_child(window);
            if (was_shown) {
                user32_visible(window, window->window, &seen);
            }

            user32_shell_tell_listed(HSHELL_WINDOWDESTROYED, window);
            window->visible = false;
            if (was_shown) {
                RECT owed;

                (void) user32_restore_bits(window, &seen, &owed);
                user32_uncover_window(call, window, owed);
            }
        }

        send_window_pos(call, hwnd, WM_WINDOWPOSCHANGED, true, SWP_DESTROYED);
    }

    hand_on_foreground(call, hwnd, rounds, GuiLeavesDestroyed);
    send_destroy(call, hwnd);
    hand_on_focus(call, hwnd, 1);

    /*
     * The window the pointer was last over going moves the pointer again
     * over what is now under it, and so does a top-level window that was
     * shown going, wherever the pointer is (Q24FIND, cancel: the Find box);
     * another child under the pointer going does not, as COMCTL32's status
     * bar whose grip handed the pointer to its parent does not (Q48CCA,
     * track_vert and status_grip).
     */
    bool pointer_went = holds_pointer(hwnd) || top_level_went;

    free_family(call, hwnd, true);
    if (pointer_went) {
        user32_desktop()->pointer_window = 0;
        user32_pointer_moved_under();
    }

    return true;
}

/* A top-level window's client size and place, told once. */
static void tell_size(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    uint32_t size = pack(window->client.right - window->client.left,
                         window->client.bottom - window->client.top);
    uint32_t origin = pack(window->client.left, window->client.top);

    window->size_told = true;
    user32_send(call, hwnd, WM_SIZE, 0, size, NULL);
    user32_send(call, hwnd, WM_MOVE, 0, origin, NULL);
}

/*
 * A new child's size and place, then its parents' notice of it (Q10CHILD).
 * The size is the client's as it is now, but the place is where it was
 * reckoned before WM_CREATE: a progress bar that gives itself an edge there
 * is told its new size and its old place (Q48CCA, progress: 296,14 at
 * 21,51). Only that case was measured (PROVISIONAL for a child that moves
 * itself in WM_CREATE). One made minimized or maximized is that only now, and
 * its parents hear of it after.
 */
static void announce_child(const GuiCall *call, uint32_t hwnd, RECT created_client)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT client = as_placed(window, window->client);
    RECT created = as_placed(window, created_client);

    window->size_told = true;

    user32_send(call, hwnd, WM_SIZE, 0,
                pack(client.right - client.left, client.bottom - client.top), NULL);
    user32_send(call, hwnd, WM_MOVE, 0, pack(created.left, created.top), NULL);
    user32_zoom_new_child(call, hwnd);
    notify_parents(call, hwnd, WM_CREATE);
}

/*
 * A child created visible under a parent that is not shown yet is only told
 * WM_SHOWWINDOW; it is drawn, frame first, when its parent is (Q10CHILD).
 * Under a parent already on the screen it is shown as ShowWindow shows a
 * child (PROVISIONAL: never measured).
 */
static void show_new_child(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);

    if (parent != NULL && gui_window_shown(&user32_desktop()->windows, parent)) {
        show_child(call, hwnd);
        return;
    }

    user32_send(call, hwnd, WM_SHOWWINDOW, TRUE, 0, NULL);

    window = user32_window(hwnd);
    if (window != NULL) {
        window->visible = true;
        window->frame_whole = true;
        user32_invalidate(window, window->window, true, true);
    }
}

/* A resource number is a name whose upper sixteen bits are zero. */
static bool is_atom(const char *name)
{
    return ((uint32_t) (uintptr_t) name & 0xFFFF0000U) == 0;
}

/* The string is copied before it is looked at; one too long names nothing. */
static bool copy_name(char *out, size_t out_size, const char *name)
{
    return process_user_string(out, out_size, name) == UserAccessOk;
}

/*
 * The class's menu is copied as it is registered, as Windows 95 keeps its
 * own copy of the name (Q18RES: GetClassInfoA answers another pointer). A
 * name that cannot be read or does not fit leaves the class with no menu.
 */
static void copy_menu_name(GuiClass *entry, uint32_t menu_name)
{
    entry->menu_name = menu_name;

    if (menu_name == 0) {
        return;
    }

    if ((menu_name & 0xFFFF0000U) == 0) {
        entry->menu_by_id = true;
        entry->menu_id = (uint16_t) menu_name;
        return;
    }

    if (copy_name(entry->menu_text, sizeof(entry->menu_text),
                  (const char *) (uintptr_t) menu_name)) {
        entry->menu_by_id = false;
        entry->has_menu_text = true;
    }
}

/* NULL stands for the program's own instance, wherever one is given (Q100WORD). */
uint32_t user32_module_of(uint32_t instance)
{
    return instance != 0 ? instance : process_image_base();
}

static uint16_t register_class(const GuiCall *call, const WNDCLASSA *description,
                               uint32_t icon_small)
{
    GuiClass entry;
    char name[GUI_CLASS_NAME_SIZE];

    if (is_atom((const char *) (uintptr_t) description->lpszClassName) ||
        !copy_name(name, sizeof(name), (const char *) (uintptr_t) description->lpszClassName)) {
        return 0;
    }

    memset(&entry, 0, sizeof(entry));
    entry.style = description->style;
    entry.wndproc = description->lpfnWndProc;
    entry.instance = user32_module_of(description->hInstance);
    entry.cursor = description->hCursor;
    entry.background = description->hbrBackground;
    entry.icon = description->hIcon;
    entry.icon_small = icon_small;
    entry.class_extra = description->cbClsExtra;
    entry.window_extra = description->cbWndExtra;
    copy_menu_name(&entry, description->lpszMenuName);

    /* A class with an icon and no small one gets a small one made from it (Q37ICON small). */
    if (entry.icon_small == 0 && entry.icon != 0) {
        entry.icon_small = user32_icon_small_of(call, entry.icon);
        entry.icon_small_made = entry.icon_small != 0;
    }

    uint16_t atom = gui_class_register(&user32_desktop()->classes, call->context.pid, name, &entry);

    if (atom == 0 && entry.icon_small_made) {
        user32_icon_forget(entry.icon_small);
    }

    return atom;
}

DWORD WINAPI u32_RegisterClassA(const WNDCLASSA *lpWndClass)
{
    GuiCall call;
    WNDCLASSA description;
    uint16_t atom = 0;

    gui_gateway_enter(&call, GuiOpRegisterClass);

    if (process_copy_in(&description, lpWndClass, sizeof(description))) {
        atom = register_class(&call, &description, 0);
    }

    gui_gateway_leave(&call);

    return atom;
}

static bool class_has_windows(uint32_t pid, const GuiClass *entry)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;
    const GuiWindow *window;

    while ((window = gui_window_next(windows, &cursor)) != NULL) {
        if (window->owner_pid == pid && window->class_atom == entry->atom &&
            window->class_instance == entry->instance) {
            return true;
        }
    }

    return false;
}

/* The small icon that was made for a class and the DC its windows shared go with it. */
static void drop_class(const GuiClass *entry)
{
    if (entry->icon_small_made) {
        user32_icon_forget(entry->icon_small);
    }
    (void) gui_dc_free(&user32_desktop()->dcs, entry->shared_dc);
    gui_class_forget(&user32_desktop()->classes, entry);
}

/*
 * A class of the program's goes once no window made from it is left: the
 * module's own, by its name, ignoring case, or its atom, or else a global
 * one, whichever module names it. The system's classes, another module's
 * local one and a class with windows stay, and the last error with them
 * (Q100WORD).
 */
BOOL WINAPI u32_UnregisterClassA(const char *lpClassName, DWORD hInstance)
{
    GuiCall call;
    char name[GUI_CLASS_NAME_SIZE];
    const GuiClass *entry = NULL;
    uint32_t module = user32_module_of(hInstance);
    BOOL gone = FALSE;

    gui_gateway_enter(&call, GuiOpRegisterClass);

    GuiClassTable *table = &user32_desktop()->classes;

    if (is_atom(lpClassName)) {
        entry = gui_class_registered(table, call.context.pid, NULL,
                                     (uint16_t) (uintptr_t) lpClassName, module);
    } else if (copy_name(name, sizeof(name), lpClassName)) {
        entry = gui_class_registered(table, call.context.pid, name, 0, module);
    }

    if (entry != NULL && !class_has_windows(call.context.pid, entry)) {
        drop_class(entry);
        gone = TRUE;
    }

    gui_gateway_leave(&call);

    return gone;
}

/* A structure of any other size is refused, the last error untouched (Q18RES). */
DWORD WINAPI u32_RegisterClassExA(const WNDCLASSEXA *lpWndClass)
{
    GuiCall call;
    WNDCLASSEXA extended;
    uint16_t atom = 0;

    gui_gateway_enter(&call, GuiOpRegisterClass);

    if (process_copy_in(&extended, lpWndClass, sizeof(extended)) &&
        extended.cbSize == sizeof(WNDCLASSEXA)) {
        WNDCLASSA description = {
            extended.style,         extended.lpfnWndProc,   extended.cbClsExtra,
            extended.cbWndExtra,    extended.hInstance,     extended.hIcon,
            extended.hCursor,       extended.hbrBackground, extended.lpszMenuName,
            extended.lpszClassName,
        };

        atom = register_class(&call, &description, extended.hIconSm);
    }

    gui_gateway_leave(&call);

    return atom;
}

const GuiClass *user32_find_class(const GuiCall *call, const char *class_name, uint32_t instance)
{
    const GuiClassTable *classes = &user32_desktop()->classes;
    char name[GUI_CLASS_NAME_SIZE];

    if (is_atom(class_name)) {
        const GuiClass *found = gui_class_find_atom(classes, call->context.pid,
                                                    (uint16_t) (uintptr_t) class_name, instance);

        return found != NULL && !found->unnamed ? found : NULL;
    }

    if (!copy_name(name, sizeof(name), class_name)) {
        return NULL;
    }

    return gui_class_find(classes, call->context.pid, name, instance);
}

/* A window that is no more, freed with everything kept for it. */
static void discard(uint32_t hwnd)
{
    user32_memo_forget(hwnd);
    user32_listbox_forget(hwnd);
    user32_tree_forget(hwnd);
    user32_combo_forget(hwnd);
    user32_clipboard_forget(hwnd);
    user32_exclusive_window_gone(hwnd);
    gui_props_release_window(&user32_desktop()->props, hwnd, user32_release_property_atom);

    GuiWindow *gone = user32_window(hwnd);

    if (gone != NULL) {
        user32_update_clear(gone);
        user32_shape_forget(gone);
        forget_icon_made(gone);
        (void) gui_dc_free(&user32_desktop()->dcs, gone->own_dc);
    }
    gui_window_free(&user32_desktop()->windows, hwnd);
}

/*
 * Tells the window it is gone when creation failed after WM_NCCREATE: a
 * WM_CREATE that answered -1 gets WM_DESTROY too (Q02CFAIL).
 */
static void abandon(const GuiCall *call, uint32_t hwnd, bool created)
{
    if (created) {
        user32_send(call, hwnd, WM_DESTROY, 0, 0, NULL);
    }
    user32_send(call, hwnd, WM_NCDESTROY, 0, 0, NULL);
    discard(hwnd);
}

/*
 * HCBT_CREATEWND's CBT_CREATEWNDA, then the CREATESTRUCTA it points at, and
 * a dialog's names after them, laid out for where the call puts them.
 */
/*
 * What a creation's payload has room for after its CREATESTRUCTA, and a
 * WH_CBT hook's after the CBT_CREATEWNDA before that: a kernel-made window's
 * title, then its class's name.
 */
#define CREATE_NAMES_SIZE                                                                          \
    (PROCESS_CALL_USER_PAYLOAD_MAX - sizeof(CBT_CREATEWNDA) - sizeof(CREATESTRUCTA))

typedef struct CbtCreatePayload
{
    CBT_CREATEWNDA cbt;
    CREATESTRUCTA create;
    char names[CREATE_NAMES_SIZE];
} CbtCreatePayload;

_Static_assert(sizeof(CbtCreatePayload) == PROCESS_CALL_USER_PAYLOAD_MAX,
               "a hook's creation payload fills a call's payload and no more");

/*
 * A top-level window given a parent is owned by that window's top-level
 * window, as Win32 makes it. Only the caller's own windows can own one
 * (PROVISIONAL: Q24FIND's box was owned by a window of its own thread).
 */
static bool owner_for(const GuiCall *call, uint32_t hwnd_parent, uint32_t *owner_out)
{
    *owner_out = 0;
    if (hwnd_parent == 0 || hwnd_parent == USER32_DESKTOP_WINDOW) {
        return true;
    }

    GuiWindow *window = user32_window(hwnd_parent);

    if (window == NULL || window->owner_tid != call->context.tid || window->destroying) {
        return false;
    }

    *owner_out = gui_window_root(&user32_desktop()->windows, window)->hwnd;

    return true;
}

/*
 * The parent a new window will have: a child needs one, of the caller's own
 * process (PROVISIONAL: Win32 allows another's). A WS_CHILD window whose parent
 * is the desktop window is a top-level window here, as a combo box's list is on
 * Windows 95 (Q33COMBO, lbox); GetParent answers the desktop window for it.
 */
static bool parent_for(const GuiCall *call, uint32_t style, uint32_t hwnd_parent,
                       GuiWindow **parent_out)
{
    *parent_out = NULL;

    if (!user32_child_style(style) || hwnd_parent == USER32_DESKTOP_WINDOW) {
        return true;
    }

    GuiWindow *parent = user32_window(hwnd_parent);

    if (parent == NULL || parent->owner_pid != call->context.pid || parent->destroying) {
        return false;
    }

    *parent_out = parent;

    return true;
}

/*
 * A top-level window gets the menu it was given, or else its class's,
 * loaded from the class's module; a handle that is no menu gives it none
 * (PROVISIONAL).
 */
static uint32_t menu_for(const GuiCall *call, const GuiClass *window_class, uint32_t menu)
{
    if (menu != 0) {
        return gui_menu_find(&user32_desktop()->menus, menu) != NULL ? menu : 0;
    }

    if (window_class->menu_by_id) {
        PeResourceName name = pe_resource_id(window_class->menu_id);

        return user32_load_menu(call, window_class->instance, &name);
    }

    if (window_class->has_menu_text) {
        PeResourceName name = pe_resource_named(window_class->menu_text);

        return user32_load_menu(call, window_class->instance, &name);
    }

    return 0;
}

/*
 * CREATESTRUCTA, and when the window is a dialog's, the title and class
 * names it points at, laid out for where the call will put them.
 */
typedef struct CreatePayload
{
    CREATESTRUCTA create;
    char names[CREATE_NAMES_SIZE];
} CreatePayload;

_Static_assert(CREATE_NAMES_SIZE >= sizeof(MDICREATESTRUCTA), "an MDI child's fits there");

/* @p size bytes of @p text in a fixed block of the program's global memory: its address, or 0. */
static uint32_t global_copy(const char *text, uint32_t size, uint32_t *block_out)
{
    GlobalMemory *global = process_global_memory();
    uint32_t pointer = 0;
    bool locked;

    *block_out = 0;
    if (global == NULL || global_alloc(global, 0, size, block_out) != GlobalOk) {
        *block_out = 0;
        return 0;
    }
    if (global_lock(global, *block_out, &pointer) != GlobalOk || pointer == 0 ||
        !process_copy_out((void *) (uintptr_t) pointer, text, size)) {
        (void) global_free(global, *block_out);
        *block_out = 0;
        return 0;
    }
    (void) global_unlock(global, *block_out, &locked);

    return pointer;
}

/*
 * An MDI child's MDICREATESTRUCTA follows its CREATESTRUCTA, whose
 * lpCreateParams points at it (Q40MDI, mk_a to mk_d).
 */
static uint32_t lay_out_mdi(CreatePayload *payload, const MDICREATESTRUCTA *mdi)
{
    uint32_t size = (uint32_t) (sizeof(CREATESTRUCTA) + sizeof(*mdi));

    memcpy(payload->names, mdi, sizeof(*mdi));
    payload->create.lpCreateParams =
        process_call_user_payload_address(size) + (uint32_t) sizeof(CREATESTRUCTA);

    return size;
}

/*
 * A kernel-made window's names in the payload, the title first. A title too
 * long to share it with the class's name goes in a block of the program's
 * global memory for the creation, as DDE's data goes (dde.c), and is cut to
 * fit only when there is no block to be had.
 */
static uint32_t lay_out_names(CreatePayload *payload, const User32Create *request,
                              uint32_t *name_block)
{
    *name_block = 0;
    if (request->name == NULL) {
        payload->create.lpszName = request->name_address;
        payload->create.lpszClass = request->class_address;
        return request->mdi != NULL ? lay_out_mdi(payload, request->mdi) : sizeof(CREATESTRUCTA);
    }

    uint32_t name_length = (uint32_t) strlen(request->name) + 1;
    uint32_t class_length = (uint32_t) strlen(request->class_name) + 1;
    uint32_t name_address = 0;

    if (class_length > GUI_WINDOW_TITLE_SIZE) {
        class_length = GUI_WINDOW_TITLE_SIZE;
    }
    if (name_length + class_length > CREATE_NAMES_SIZE) {
        name_address = global_copy(request->name, name_length, name_block);
        if (name_address == 0) {
            name_length = CREATE_NAMES_SIZE - class_length;
        }
    }

    uint32_t in_payload = name_address != 0 ? 0 : name_length;

    if (in_payload != 0) {
        memcpy(payload->names, request->name, in_payload);
        payload->names[in_payload - 1] = '\0';
    }
    memcpy(payload->names + in_payload, request->class_name, class_length);
    payload->names[in_payload + class_length - 1] = '\0';

    uint32_t size = (uint32_t) sizeof(CREATESTRUCTA) + in_payload + class_length;
    uint32_t address = process_call_user_payload_address(size);

    payload->create.lpszName = name_address != 0 ? name_address : address + sizeof(CREATESTRUCTA);
    payload->create.lpszClass = address + sizeof(CREATESTRUCTA) + in_payload;

    return size;
}

/*
 * The thread's WH_CBT hook hears of the window before the window itself
 * hears anything, with the CREATESTRUCTA the window will be handed, and may
 * refuse it (ADR-248). It may subclass the window there, as MFC does, so
 * the window's first message goes to the procedure it set. Insert-after is
 * HWND_TOP, and what the hook writes into the structure is not read back
 * (PROVISIONAL: Q100CBT).
 */
static bool cbt_refuses(const GuiCall *call, uint32_t hwnd, const CreatePayload *creation,
                        uint32_t creation_size)
{
    CbtCreatePayload payload;
    uint32_t size = (uint32_t) sizeof(CBT_CREATEWNDA) + creation_size;
    uint32_t address = process_call_user_payload_address(size);

    /*
     * Both payloads end at one address, whole words below the program's
     * stack, so what the creation's own points at inside itself is here too.
     */
    memset(&payload, 0, sizeof(payload));
    memcpy(&payload.create, creation, creation_size);
    payload.cbt.lpcs = address + sizeof(CBT_CREATEWNDA);

    return user32_cbt(call, USER32_HCBT_CREATEWND, hwnd, 0, &payload, size) != 0;
}

/*
 * The messages CreateWindowExA sends a top-level window, and only those:
 * WM_GETMINMAXINFO, WM_NCCREATE, WM_NCCALCSIZE and WM_CREATE, the last two
 * with one CREATESTRUCTA at one address (Q01CREAT). A child is not asked for
 * its limits, is told its size and place after WM_CREATE, and then its
 * parent hears of it (Q10CHILD). WM_NCCALCSIZE's rectangle is on the screen
 * for both. The window may be destroyed by any of them, so it is looked up
 * again after each.
 */
static uint32_t create_window(const GuiCall *call, const User32Create *request,
                              uint32_t *name_block)
{
    User32Desktop *state = user32_desktop();
    const GuiClass *window_class = request->window_class;
    uint32_t dwStyle = request->style;
    int32_t X = request->x;
    int32_t Y = request->y;
    int32_t nWidth = request->width;
    int32_t nHeight = request->height;
    uint32_t result;
    GuiWindow *parent = NULL;
    GuiWindow *window = NULL;

    uint32_t owner = 0;

    if (window_class != NULL && parent_for(call, dwStyle, request->parent, &parent) &&
        (parent != NULL || owner_for(call, request->parent, &owner))) {
        window = parent != NULL
                     ? gui_window_create_child(&state->windows, call->context.pid,
                                               call->context.tid, parent)
                     : gui_window_create(&state->windows, call->context.pid, call->context.tid);
    }

    if (window == NULL) {
        return 0;
    }

    uint32_t style = gui_frame_top_level_style(dwStyle & ~WS_VISIBLE);

    /* A child has no default place: Win32 puts it at 0,0 with no size. */
    if (parent != NULL && X == GUI_USE_DEFAULT) {
        X = 0;
        Y = 0;
    }
    if (parent != NULL && nWidth == GUI_USE_DEFAULT) {
        nWidth = 0;
        nHeight = 0;
    }

    RECT placed = {X, Y, X + nWidth, Y + nHeight};

    if (X == GUI_USE_DEFAULT || nWidth == GUI_USE_DEFAULT) {
        RECT fallback =
            gui_frame_default_window(gui_window_default_place(&state->windows), state->work_area);

        if (X == GUI_USE_DEFAULT) {
            placed.left = fallback.left;
            placed.top = fallback.top;
        }
        if (nWidth == GUI_USE_DEFAULT) {
            placed.right = placed.left + (fallback.right - fallback.left);
            placed.bottom = placed.top + (fallback.bottom - fallback.top);
        } else {
            placed.right = placed.left + nWidth;
            placed.bottom = placed.top + nHeight;
        }
    }

    uint32_t hwnd = window->hwnd;
    RECT asked = placed;

    if (parent != NULL) {
        placed = gui_rect_offset(placed, parent->client.left, parent->client.top);
        window->id = request->menu;
    } else {
        (void) gui_window_set_owner(&user32_desktop()->windows, window, owner);
        window->menu = menu_for(call, window_class, request->menu);
        window = user32_window(hwnd);
    }

    window->class_atom = window_class->atom;
    window->class_instance = window_class->instance;
    window->class_style = window_class->style;
    window->wndproc = window_class->wndproc;
    window->background = window_class->background;
    window->extra_size = window_class->window_extra > 0 ? (uint32_t) window_class->window_extra : 0;
    if (window->extra_size > GUI_WINDOW_EXTRA_SIZE) {
        window->extra_size = GUI_WINDOW_EXTRA_SIZE;
    }
    window->instance = request->instance;
    window->before_95 =
        process_instance_made_for(process_current(), request->instance) < WINDOWS_4_0;
    window->maximized_at = (POINT) {-1, -1};
    window->minimized_at = (POINT) {-1, -1};
    /*
     * A top-level window always clips its siblings, which GetWindowLongA
     * shows though CREATESTRUCT keeps the style asked for (Q29BASE place).
     */
    window->style = user32_child_style(style) ? style : style | WS_CLIPSIBLINGS;
    window->ex_style = gui_frame_ex_style(style, request->ex_style);
    if ((style & (WS_POPUP | WS_CHILD)) == 0) {
        /* An overlapped window is made with a raised edge even where it asks for a static one. */
        window->ex_style |= WS_EX_WINDOWEDGE;
    }
    if (parent == NULL) {
        /*
         * A window owned by a topmost window is topmost too, as Windows 95
         * documents (PROVISIONAL: never measured).
         */
        const GuiWindow *owner_window = owner != 0 ? user32_window(owner) : NULL;

        if ((window->ex_style & WS_EX_TOPMOST) != 0 ||
            (owner_window != NULL && gui_window_topmost(owner_window))) {
            gui_window_set_topmost(&state->windows, window, true);
            gui_window_settle(&state->windows, window);
        }
    }
    window->window = placed;
    window->client = user32_client_of(window, placed);
    /*
     * Where it was made is where it goes back to: a window made minimized or
     * maximized is restored to it (Q121MADE). WinMine makes its frame
     * minimized, sizes it and only then shows it normal.
     */
    window->restored = placed;

    CreatePayload payload;

    memset(&payload, 0, sizeof(payload));
    payload.create.lpCreateParams = request->param;
    payload.create.hInstance = request->instance;
    payload.create.hMenu = parent != NULL ? request->menu : window->menu;
    payload.create.hwndParent = request->parent;
    payload.create.cy = asked.bottom - asked.top;
    payload.create.cx = asked.right - asked.left;
    payload.create.y = asked.top;
    payload.create.x = asked.left;
    payload.create.style = dwStyle;
    payload.create.dwExStyle = window->ex_style;

    uint32_t payload_size = lay_out_names(&payload, request, name_block);

    if (cbt_refuses(call, hwnd, &payload, payload_size)) {
        if (user32_window(hwnd) != NULL) {
            discard(hwnd);
        }
        return 0;
    }
    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }

    MINMAXINFO limits = user32_proposed_limits(window);
    RECT proposed = placed;

    /*
     * Not to a pop-up that cannot be sized (Q28DLG, Q28B: none before
     * WM_NCCREATE), nor to a child, but for an MDI client's (Q40MDI mk_a).
     */
    if (request->mdi != NULL ||
        (parent == NULL && ((dwStyle & WS_THICKFRAME) != 0 || (dwStyle & WS_POPUP) == 0))) {
        user32_send_with(call, hwnd, WM_GETMINMAXINFO, 0, &limits, sizeof(limits), NULL, NULL);
    }

    result = 0;
    window = user32_window(hwnd);
    if (window != NULL) {
        window->creating = true;
        user32_send_with(call, hwnd, WM_NCCREATE, 0, &payload, payload_size, NULL, &result);
    }

    if (user32_window(hwnd) != NULL && result == 0) {
        abandon(call, hwnd, false);
    }

    /*
     * The client is reckoned at WM_NCCALCSIZE, from the styles the window has
     * by then: COMCTL32's hot key gives itself a client edge in WM_NCCREATE
     * (Q48CCA, hotkey: 154x16 inside 160x22 with WS_BORDER).
     */
    RECT created_client = placed;

    window = user32_window(hwnd);
    if (window != NULL) {
        uint32_t answer = 0;

        window->client = user32_client_of(window, window->window);
        user32_send_with(call, hwnd, WM_NCCALCSIZE, 0, &proposed, sizeof(proposed), &answer, NULL);
        keep_own_frame(hwnd, answer, proposed);
        window = user32_window(hwnd);
        if (window != NULL) {
            window->client = user32_client_of(window, window->window);
            created_client = window->client;
        }
    }

    if (user32_window(hwnd) != NULL &&
        user32_send_with(call, hwnd, WM_CREATE, 0, &payload, payload_size, NULL, &result) &&
        result == 0xFFFFFFFFU && user32_window(hwnd) != NULL) {
        abandon(call, hwnd, true);
    }

    if (user32_window(hwnd) != NULL && parent != NULL) {
        announce_child(call, hwnd, created_client);
    } else if (user32_window(hwnd) != NULL && (dwStyle & WS_POPUP) != 0) {
        tell_size(call, hwnd);
    }
    if (parent == NULL) {
        user32_zoom_new_window(call, hwnd);
    }

    /*
     * A child that made itself visible while it was made, by its style, is
     * shown already, and nothing more is told or drawn (the silent show).
     */
    window = user32_window(hwnd);
    if (window != NULL && (dwStyle & WS_VISIBLE) != 0 && !window->visible) {
        if (parent != NULL) {
            show_new_child(call, hwnd);
        } else {
            show(call, hwnd);
        }
    }
    window = user32_window(hwnd);
    if (window != NULL) {
        window->creating = false;
    }

    return window != NULL ? hwnd : 0;
}

uint32_t user32_create_window(const GuiCall *call, const User32Create *request)
{
    User32Create child;
    MDICREATESTRUCTA told;
    bool mdi = user32_mdi_child_request(call, request, &child, &told);
    uint32_t name_block = 0;
    uint32_t hwnd = create_window(call, mdi ? &child : request, &name_block);
    GlobalMemory *global = process_global_memory();

    if (name_block != 0 && global != NULL) {
        (void) global_free(global, name_block);
    }
    if (mdi && hwnd != 0) {
        user32_mdi_child_made(call, hwnd, (child.style & WS_VISIBLE) != 0);
    } else if (mdi && child.mdi_restored != 0) {
        /* None made, the child it was to cover is maximized again (Q121CLS mdi). */
        user32_show_command(call, child.mdi_restored, SW_SHOWMAXIMIZED);
    }

    return user32_window(hwnd) != NULL ? hwnd : 0;
}

DWORD WINAPI u32_CreateWindowExA(DWORD dwExStyle, const char *lpClassName, const char *lpWindowName,
                                 DWORD dwStyle, LONG X, LONG Y, LONG nWidth, LONG nHeight,
                                 DWORD hWndParent, DWORD hMenu, DWORD hInstance, DWORD lpParam)
{
    GuiCall call;
    uint32_t module = user32_module_of(hInstance);

    gui_gateway_enter(&call, GuiOpCreateWindow);

    User32Create request = {
        .ex_style = dwExStyle,
        .window_class = user32_find_class(&call, lpClassName, module),
        .style = dwStyle,
        .x = X,
        .y = Y,
        .width = nWidth,
        .height = nHeight,
        .parent = hWndParent,
        .menu = hMenu,
        .instance = module,
        .param = lpParam,
        .name_address = (uint32_t) (uintptr_t) lpWindowName,
        .class_address = (uint32_t) (uintptr_t) lpClassName,
    };
    uint32_t hwnd = user32_create_window(&call, &request);

    gui_gateway_leave(&call);

    return hwnd;
}

void user32_show_window(const GuiCall *call, uint32_t hwnd)
{
    show(call, hwnd);
}

/*
 * A dialog whose template asked for WS_VISIBLE is shown as its making ends,
 * and painted, its controls with it, before the call returns (Q31DLGX,
 * ind_create and ind_modal).
 */
void user32_show_window_made(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && is_child(window)) {
        show_child(call, hwnd);
    } else {
        show_made(call, hwnd, true);
    }
    if (user32_window(hwnd) != NULL) {
        user32_update_family(call, hwnd);
    }
}

BOOL WINAPI u32_DestroyWindow(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDestroyWindow);

    BOOL destroyed = user32_destroy_window(&call, hWnd) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return destroyed;
}

/* The answer is whether the window was visible before. */
void user32_show(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && !window->visible) {
        show(call, hwnd);
    }
}

void user32_show_or_hide(const GuiCall *call, uint32_t hwnd, bool shown)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }
    if (shown && !window->visible) {
        show(call, hwnd);
    } else if (!shown && window->visible) {
        hide(call, hwnd);
    }
}

/*
 * Another thread's top-level window is shown, hidden, minimized and restored
 * to its normal size as the caller's own are, as TASKMAN restores another
 * program's minimized window: placed from here, its thread told by notices and
 * never called into, as SetWindowPos places one (PROVISIONAL, ADR-202). It is
 * maximized by its own thread, which asks it first how large it may be
 * (ADR-728). SW_SHOWMAXIMIZED maximizes (Q80SHL arrange: am). A window that
 * was hidden answers 0 (Q01CREAT show); one that was visible answers 0x10
 * (Q80RISK exit: 0x10).
 */
/*
 * The commands that may minimize or restore a window wait for a shell's
 * HSHELL_GETMINRECT and the zoom (ADR-216); the others never wait.
 */
static gui_op_t show_operation(LONG command)
{
    bool zooms = command == SW_MINIMIZE || command == SW_SHOWMINNOACTIVE ||
                 command == SW_SHOWMINIMIZED || command == SW_RESTORE || command == SW_SHOWNORMAL;

    return zooms ? GuiOpShowWindowWait : GuiOpShowWindow;
}

static bool is_zoomed(const GuiWindow *window)
{
    return window != NULL && (window->style & (WS_MAXIMIZE | WS_MINIMIZE)) != 0;
}

BOOL user32_show_command(const GuiCall *call, uint32_t hWnd, LONG nCmdShow)
{
    BOOL was_visible = FALSE;
    GuiWindow *window = user32_window(hWnd);
    bool puts_back =
        nCmdShow == SW_RESTORE || nCmdShow == SW_SHOWNORMAL || nCmdShow == SW_SHOWNOACTIVATE;

    /*
     * A command that minimizes, maximizes or restores is the thread's WH_CBT
     * hook's to refuse first (ADR-248). One that would put a window back is
     * none on a window that is neither minimized nor maximized (Q100CBT).
     */
    bool changes_size = nCmdShow == SW_MINIMIZE || nCmdShow == SW_SHOWMINNOACTIVE ||
                        nCmdShow == SW_SHOWMINIMIZED || nCmdShow == SW_SHOWMAXIMIZED ||
                        (puts_back && is_zoomed(window));

    if (window != NULL && changes_size &&
        user32_cbt(call, USER32_HCBT_MINMAX, hWnd, (uint32_t) nCmdShow, NULL, 0) != 0) {
        return window->visible ? SHOW_WAS_VISIBLE : FALSE;
    }
    window = user32_window(hWnd);

    if (window != NULL && (window->owner_tid == call->context.tid || window->parent == 0)) {
        was_visible = window->visible ? SHOW_WAS_VISIBLE : FALSE;

        bool minimizing = nCmdShow == SW_MINIMIZE || nCmdShow == SW_SHOWMINNOACTIVE ||
                          nCmdShow == SW_SHOWMINIMIZED;

        bool inactive =
            (nCmdShow == SW_SHOWNOACTIVATE || nCmdShow == SW_SHOWNA) && window->parent == 0;

        if (minimizing && window->parent == 0) {
            show_minimized(call, hWnd, nCmdShow == SW_SHOWMINIMIZED, was_visible != FALSE);
        } else if (minimizing) {
            /* A child becomes a bar in its parent, shown if it was not (Q80SHL kids: k3). */
            user32_minimize_window(call, hWnd);
            window = user32_window(hWnd);
            if (window != NULL && !window->visible && was_visible == FALSE) {
                show(call, hWnd);
            }
        } else if (!window->visible && is_zoomed(window) && window->parent == 0 &&
                   window->owner_tid == call->context.tid &&
                   (puts_back || nCmdShow == SW_SHOWMAXIMIZED)) {
            /* All of it in one step: one that opens maximized is not put back after that. */
            user32_show_zoomed(call, hWnd, nCmdShow);
            return was_visible;
        } else if (inactive && !window->visible) {
            show_inactive(call, hWnd);
        } else if (nCmdShow != SW_HIDE && !window->visible) {
            show(call, hWnd);
        } else if (nCmdShow == SW_HIDE && window->visible) {
            hide(call, hWnd);
        }

        /* A shown maximized or minimized window goes back where it was (Q23SCROL, restore_window).
         */
        window = user32_window(hWnd);
        if (window != NULL && window->visible && puts_back && is_zoomed(window)) {
            user32_show_zoomed(call, hWnd, nCmdShow);
        }
        window = user32_window(hWnd);
        if (window != NULL && window->visible && nCmdShow == SW_SHOWMAXIMIZED &&
            (window->style & WS_MAXIMIZE) == 0) {
            user32_maximize_window(call, hWnd);
        }
    }

    return was_visible;
}

BOOL WINAPI u32_ShowWindow(DWORD hWnd, LONG nCmdShow)
{
    GuiCall call;

    gui_gateway_enter(&call, show_operation(nCmdShow));

    BOOL was_visible = user32_show_command(&call, hWnd, nCmdShow);

    gui_gateway_leave(&call);

    return was_visible;
}

/*
 * CloseWindow minimizes any live window, shown or hidden, disabled, without a
 * minimize box, a child or another thread's, and answers TRUE with the last
 * error untouched; one already minimized stays as it is, and no window is
 * FALSE (Q80SHL close). Minimizing a top-level window that is not active
 * moves the activation as well, to the topmost window that is neither it
 * nor the active one (80:170, 172, 176; PROVISIONAL, inferred from three
 * cases); a child's moves nothing.
 */
BOOL WINAPI u32_CloseWindow(DWORD hWnd)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpShowWindowWait);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        answer = TRUE;
        if ((window->style & WS_MINIMIZE) == 0 && window->parent != 0) {
            user32_minimize_window(&call, hWnd);
        } else if ((window->style & WS_MINIMIZE) == 0) {
            uint32_t active = user32_desktop()->active;

            show_minimized(&call, hWnd, false, window->visible);

            uint32_t next = active != 0 && active != hWnd ? topmost_but(hWnd, active) : 0;

            if (next != 0 && user32_desktop()->active == active) {
                uint32_t tid = owner_tid_of(active);

                lose_foreground(&call, active, next);
                gain_foreground(&call, next, active, tid, WA_ACTIVE);
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

void user32_release_process(uint32_t pid)
{
    user32_exclusive_process_gone(pid);
    User32Desktop *state = user32_desktop();
    const GuiWindow *active = user32_window(state->active);
    const GuiWindow *focus = user32_window(state->focus);

    user32_carets_release(pid);

    /*
     * A process that ends holding the active window leaves nothing active,
     * and the shell's desktop is asked to take it (Q84HOOK 25-27). The
     * shell hears that its shown windows went (PROVISIONAL: measured for
     * windows destroyed, not for a process ending with them).
     */
    user32_shell_release(pid);
    if (active != NULL && active->owner_pid == pid) {
        state->active = 0;
        user32_shell_activate_desktop();
    }
    if (focus != NULL && focus->owner_pid == pid) {
        state->focus = focus_left();
    }

    const GuiWindow *capture = user32_window(state->capture);

    if (capture != NULL && capture->owner_pid == pid) {
        state->capture = 0;
    }

    const GuiWindow *modal = user32_window(state->system_modal);

    if (modal != NULL && modal->owner_pid == pid) {
        state->system_modal = 0;
    }

    const GuiWindow *previous = user32_window(state->previous_active);

    if (previous != NULL && previous->owner_pid == pid) {
        state->previous_active = 0;
    }

    RECT *exposed = state->released;
    uint32_t exposed_count = 0;
    uint32_t cursor = 0;

    /* Every window goes before any is uncovered, so none is uncovered onto another. */
    for (GuiWindow *window = gui_window_next(&state->windows, &cursor); window != NULL;
         window = gui_window_next(&state->windows, &cursor)) {
        if (window->owner_pid == pid && window->visible && !is_child(window)) {
            exposed[exposed_count++] = window->window;
            user32_shell_tell_listed(HSHELL_WINDOWDESTROYED, window);
        }
        if (window->owner_pid == pid) {
            gui_props_release_window(&state->props, window->hwnd, user32_release_property_atom);
        }
    }

    user32_lock_release(pid, 0);
    user32_saved_bits_release(pid);
    gui_dc_release_owner(&state->dcs, pid);
    gui_defers_release(&state->defers, pid);
    gui_hooks_release_owner(&state->hooks, pid);
    gui_gdi_release_owner(&state->gdi, pid, user32_gdi_freed, NULL);
    gui_resources_release_owner(&state->resources, pid);
    user32_icons_release(pid);
    gui_menu_release_owner(&state->menus, pid);
    user32_memo_release_owner(pid);
    user32_listbox_release_owner(pid);
    user32_tree_release_owner(pid);
    user32_combo_release_owner(pid);
    user32_clipboard_release_owner(pid);
    user32_update_release_owner(pid);
    user32_shape_release_owner(pid);
    user32_dde_release_owner(pid);
    user32_menu_window_release(pid, 0);
    gui_window_release_owner(&state->windows, pid);

    for (uint32_t index = 0; index < exposed_count; index++) {
        user32_uncover(NULL, exposed[index], 0);
    }

    gui_class_release_owner(&state->classes, pid);
    user32_release_queues(pid);
}

/* Whether @p window goes with thread @p tid: it is one of the thread's, or inside one. */
static bool goes_with(const GuiWindow *window, uint32_t tid)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (const GuiWindow *at = window; at != NULL; at = gui_window_parent(windows, at)) {
        if (at->owner_tid == tid) {
            return true;
        }
    }

    return false;
}

void user32_release_thread(uint32_t tid)
{
    User32Desktop *state = user32_desktop();
    GuiWindows *windows = &state->windows;
    const GuiWindow *active = user32_window(state->active);

    /*
     * As for a process: an active window going leaves nothing active and the
     * shell's desktop is asked to take it (PROVISIONAL for a thread).
     */
    if (active != NULL && goes_with(active, tid)) {
        state->active = 0;
        user32_shell_activate_desktop();
    }

    user32_lock_release(0, tid);
    gui_hooks_release_thread(&state->hooks, tid);

    const GuiWindow *focus = user32_window(state->focus);

    if (focus != NULL && goes_with(focus, tid)) {
        state->focus = focus_left();
    }

    uint32_t *held[] = {&state->capture, &state->previous_active};

    for (uint32_t index = 0; index < sizeof(held) / sizeof(held[0]); index++) {
        const GuiWindow *window = user32_window(*held[index]);

        if (window != NULL && goes_with(window, tid)) {
            *held[index] = 0;
        }
    }

    /* The thread's windows that are not inside another of its own, each with what is inside it. */
    GuiWindowList roots;
    uint32_t cursor = 0;

    gui_window_list_start(windows, &roots);
    for (GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        const GuiWindow *parent = gui_window_parent(windows, window);

        if (window->owner_tid == tid && (parent == NULL || !goes_with(parent, tid))) {
            gui_window_list_add(windows, &roots, window);
        }
    }

    RECT *exposed = state->released;
    uint32_t exposed_count = 0;
    bool pointer_went = false;

    for (uint32_t index = 0; index < roots.count; index++) {
        GuiWindow *window = gui_window_list_at(windows, &roots, index);

        if (window == NULL) {
            continue;
        }
        pointer_went = pointer_went || holds_pointer(window->hwnd);
        if (gui_window_shown(windows, window)) {
            exposed[exposed_count++] = window->window;
            user32_shell_tell_listed(HSHELL_WINDOWDESTROYED, window);
        }
        /* The system's menu window, open in the thread's menu loop, is only lent. */
        if (window->hwnd != windows->system_window) {
            mark_destroying(window);
        }
    }
    user32_menu_window_release(0, tid);

    /* Every window goes before any is uncovered, so none is uncovered onto another. */
    for (uint32_t index = 0; index < roots.count; index++) {
        uint32_t hwnd = gui_window_list_hwnd(windows, &roots, index);

        if (hwnd != windows->system_window) {
            free_family(NULL, hwnd, false);
        }
    }
    for (uint32_t index = 0; index < exposed_count; index++) {
        user32_uncover(NULL, exposed[index], 0);
    }
    if (pointer_went) {
        state->pointer_window = 0;
        user32_pointer_moved_under();
    }

    user32_release_thread_queue(tid);
}

/* A window that the calling thread made from one of the module's classes, and can destroy. */
static bool goes_with_module(const GuiCall *call, const GuiWindow *window, uint32_t module)
{
    return window->owner_tid == call->context.tid && window->class_instance == module &&
           destroyable(window);
}

/* The next one to go: the topmost, or else one inside another window; 0 for none left. */
static uint32_t window_of_module(const GuiCall *call, uint32_t module)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window;
    uint32_t cursor = 0;

    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (goes_with_module(call, window, module)) {
            return window->hwnd;
        }
    }
    while ((window = gui_window_next(windows, &cursor)) != NULL) {
        if (goes_with_module(call, window, module)) {
            return window->hwnd;
        }
    }

    return 0;
}

void user32_release_module(uint32_t module)
{
    if (!desktop_ready) {
        return;
    }

    GuiCall call;
    uint32_t hwnd;
    uint32_t cursor = 0;
    const GuiClass *entry;

    gui_gateway_enter(&call, GuiOpDestroyWindow);

    /*
     * Each is told, and may change the others, so the next is looked for anew.
     * Another thread's stay (Q121DLL). One that a hook does not let go stays
     * too, where Windows 95 asks the hook for ever.
     */
    while ((hwnd = window_of_module(&call, module)) != 0) {
        (void) user32_destroy_window(&call, hwnd);
        if (user32_window(hwnd) != NULL) {
            break;
        }
    }
    while ((entry = gui_class_next(&desktop->classes, &cursor)) != NULL) {
        if (entry->owner_pid == call.context.pid && entry->instance == module) {
            drop_class(entry);
        }
    }

    gui_gateway_leave(&call);
}

size_t user32_live_kinds(User32LiveKind kinds[USER32_LIVE_KINDS])
{
    User32Desktop *state = user32_desktop();
    /* clang-format off: one kind a line, in the order a leak report names them. */
    const User32LiveKind all[] = {
        {"windows", gui_window_live(&state->windows)},
        {"texts", gui_window_text_blocks(&state->windows)},
        {"classes", gui_class_live(&state->classes)},
        {"dcs", gui_dc_live(&state->dcs)},
        {"gdi", gui_gdi_live(&state->gdi)},
        {"resources", gui_resources_live(&state->resources)},
        {"icons", gui_icons_live(&state->icons)},
        {"menus", gui_menu_live(&state->menus)},
        {"queues", user32_live_queues()},
        {"memos", user32_memo_live()},
        {"listboxes", user32_listbox_live()},
        {"trees", user32_tree_live()},
        {"combos", user32_combo_live()},
        {"saved_bits", user32_saved_bits_live()},
        {"props", gui_props_count(&state->props)},
        {"defers", gui_defers_live(&state->defers)},
        {"hooks", gui_hooks_live(&state->hooks)},
        {"regions", user32_regions_held()},
        {"dde", user32_dde_live()},
        {"shell", user32_shell_live()},
        {"hot_keys", user32_hot_keys_live()},
        {"attachments", user32_attachments_live()},
        {"message_boxes", user32_message_boxes_live()},
    };
    /* clang-format on */
    _Static_assert(sizeof(all) / sizeof(all[0]) == USER32_LIVE_KINDS, "every kind is named");

    for (size_t index = 0; index < USER32_LIVE_KINDS; index++) {
        kinds[index] = all[index];
    }
    return USER32_LIVE_KINDS;
}

/*
 * Any window may be named, whoever owns it (Q08SCOPE). A live window
 * answers TRUE where Windows 95 gave a junk non-zero value; a stale or bogus
 * one 0, leaving the last error alone (Q07HANDL).
 */
BOOL WINAPI u32_IsWindow(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpIsWindow);

    BOOL alive = user32_window(hWnd) != NULL ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return alive;
}

/* No window's procedure takes wide text on Windows 95, whatever is asked of (Q119USR isw). */
BOOL WINAPI u32_IsWindowUnicode(DWORD hWnd)
{
    (void) hWnd;

    return FALSE;
}

/*
 * The desktop window's rectangle is the screen, whatever its mode (ADR-405;
 * PROVISIONAL: as Windows documents it, no probe asked).
 */
BOOL WINAPI u32_GetWindowRect(DWORD hWnd, RECT *lpRect)
{
    GuiCall call;
    BOOL result = FALSE;

    gui_gateway_enter(&call, GuiOpGetWindowRect);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL || hWnd == USER32_DESKTOP_WINDOW) {
        RECT rect = window != NULL ? window->window : gui_screen_rect();

        result = process_copy_out(lpRect, &rect, sizeof(rect)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * The desktop's top child is the top of the stacking order, hidden windows
 * included; a window's is the top of its children.
 */
DWORD WINAPI u32_GetTopWindow(DWORD hWnd)
{
    GuiCall call;
    uint32_t top = 0;

    gui_gateway_enter(&call, GuiOpGetTopWindow);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = hWnd != 0 ? user32_window(hWnd) : NULL;
    const GuiWindow *window = NULL;

    if (hWnd == 0) {
        window = gui_window_at_depth(windows, 0);
    } else if (parent != NULL) {
        window = gui_window_child_at(windows, parent, 0);
    }
    top = window != NULL ? window->hwnd : 0;

    gui_gateway_leave(&call);

    return top;
}

#define GW_HWNDFIRST 0U
#define GW_HWNDLAST 1U
#define GW_HWNDNEXT 2U
#define GW_HWNDPREV 3U
#define GW_OWNER 4U
#define GW_CHILD 5U

/* The window at @p depth among @p window's siblings, the top-level windows for one of those. */
static const GuiWindow *sibling_at(GuiWindows *windows, const GuiWindow *window, uint32_t depth)
{
    const GuiWindow *parent = gui_window_parent(windows, window);

    return parent != NULL ? gui_window_child_at(windows, parent, depth)
                          : gui_window_at_depth(windows, depth);
}

static uint32_t sibling_depth(GuiWindows *windows, const GuiWindow *window)
{
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *sibling = sibling_at(windows, window, depth);

        if (sibling == NULL || sibling == window) {
            return depth;
        }
    }
}

/*
 * Siblings are in the stacking order, top first, hidden ones included, so a
 * dialog's controls come in the order they were made (Q24FIND); the owner of
 * a window that has none is NULL. The desktop's child is the topmost
 * top-level window, from which TASKMAN walks them all to list its tasks.
 */
DWORD WINAPI u32_GetWindow(DWORD hWnd, DWORD uCmd)
{
    GuiCall call;
    const GuiWindow *found = NULL;

    gui_gateway_enter(&call, GuiOpQuery);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hWnd);

    if (hWnd == USER32_DESKTOP_WINDOW && uCmd == GW_CHILD) {
        found = gui_window_at_depth(windows, 0);
    } else if (window != NULL) {
        uint32_t depth = sibling_depth(windows, window);

        switch (uCmd) {
        case GW_HWNDFIRST:
            found = sibling_at(windows, window, 0);
            break;
        case GW_HWNDLAST:
            for (uint32_t at = depth; sibling_at(windows, window, at) != NULL; at++) {
                found = sibling_at(windows, window, at);
            }
            break;
        case GW_HWNDNEXT:
            found = sibling_at(windows, window, depth + 1);
            break;
        case GW_HWNDPREV:
            found = depth > 0 ? sibling_at(windows, window, depth - 1) : NULL;
            break;
        case GW_CHILD:
            found = gui_window_child_at(windows, window, 0);
            break;
        case GW_OWNER:
            found = window->owner_hwnd != 0 ? user32_window(window->owner_hwnd) : NULL;
            break;
        default:
            break;
        }
    }

    DWORD answer = found != NULL ? found->hwnd : 0;

    gui_gateway_leave(&call);

    return answer;
}

/* The class's name as it was registered: Windows 95's spelling for its own ("Button"). */
LONG WINAPI u32_GetClassNameA(DWORD hWnd, char *lpClassName, LONG nMaxCount)
{
    GuiCall call;
    LONG copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    const GuiClass *window_class =
        window != NULL ? gui_class_find_atom(&user32_desktop()->classes, window->owner_pid,
                                             window->class_atom, window->class_instance)
                       : NULL;

    if (window_class != NULL && nMaxCount > 0) {
        char name[GUI_CLASS_NAME_SIZE];
        uint32_t length = (uint32_t) strlen(window_class->name);

        if (length > (uint32_t) nMaxCount - 1) {
            length = (uint32_t) nMaxCount - 1;
        }
        memcpy(name, window_class->name, length);
        name[length] = '\0';
        if (process_copy_out(lpClassName, name, length + 1)) {
            copied = (LONG) length;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

BOOL WINAPI u32_IsWindowEnabled(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    BOOL enabled = window != NULL && (window->style & WS_DISABLED) == 0 ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return enabled;
}

/* Visible only while every parent is too. */
BOOL WINAPI u32_IsWindowVisible(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hWnd);
    BOOL visible = window != NULL && gui_window_shown(windows, window) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return visible;
}

/* Left and top in, right and bottom out; a rectangle that cannot be read holds nothing. */
BOOL WINAPI u32_PtInRect(const RECT *lprc, LONG x, LONG y)
{
    RECT rect;

    if (!process_copy_in(&rect, lprc, sizeof(rect))) {
        return FALSE;
    }

    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom ? TRUE : FALSE;
}

/* A window's children, and theirs, stay where they were on it. */
static void carry_children(GuiWindow *window, int32_t dx, int32_t dy)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }

        child->window = gui_rect_offset(child->window, dx, dy);
        child->client = gui_rect_offset(child->client, dx, dy);
        child->restored = gui_rect_offset(child->restored, dx, dy);
        carry_children(child, dx, dy);
    }
}

void user32_carry_window(GuiWindow *window, int32_t dx, int32_t dy)
{
    window->window = gui_rect_offset(window->window, dx, dy);
    window->client = gui_rect_offset(window->client, dx, dy);
    carry_children(window, dx, dy);
}

/*
 * WM_WINDOWPOSCHANGING is the program's to change: what comes back is where
 * the window goes, but for what the flags hold still.
 */
static RECT ask_placement(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags,
                          const RECT *told, uint32_t after)
{
    GuiWindow *window = user32_window(hwnd);

    /*
     * It may be gone before its turn: destroyed by a window placed with it,
     * which was asked first, or by itself, as its caption asked for its title
     * on the way to being maximized. Its placement is left out, and the others
     * go on (PROVISIONAL: never measured).
     */
    if (window == NULL) {
        return placed;
    }

    RECT placed_there = as_placed(window, placed);
    WINDOWPOS position;
    uint32_t address = 0;

    /*
     * Asked to change neither, the caller gave no geometry, and none is passed
     * (move_still); SetWindowPos passes what it was given, whatever the flags
     * say of it (Q19DRAW, swp_calc and swp_move).
     */
    memset(&position, 0, sizeof(position));
    position.hwnd = hwnd;
    position.hwndInsertAfter = after;
    position.flags = flags & ~USER32_SWP_SIZE_KEPT;
    if (told != NULL) {
        position.x = told->left;
        position.y = told->top;
        position.cx = told->right - told->left;
        position.cy = told->bottom - told->top;
    } else if ((flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) {
        position.x = placed_there.left;
        position.y = placed_there.top;
        position.cx = placed_there.right - placed_there.left;
        position.cy = placed_there.bottom - placed_there.top;
    }

    if (!user32_send_with(call, hwnd, WM_WINDOWPOSCHANGING, 0, &position, sizeof(position),
                          &address, NULL) ||
        !process_copy_in(&position, (const void *) (uintptr_t) address, sizeof(position))) {
        return placed;
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return placed;
    }

    RECT asked = as_placed(window, window->window);

    if ((flags & SWP_NOMOVE) == 0) {
        asked = gui_rect_offset(asked, position.x - asked.left, position.y - asked.top);
    }
    if ((flags & SWP_NOSIZE) == 0) {
        asked.right = asked.left + position.cx;
        asked.bottom = asked.top + position.cy;
    }

    return gui_rect_offset(asked, placed.left - placed_there.left, placed.top - placed_there.top);
}

/* A piece of a moved window: where its pixels were and where they go. */
typedef struct CarriedPiece
{
    RECT source;
    RECT target;
} CarriedPiece;

/*
 * The pieces one move carries, at most: past these, what lands is drawn
 * again instead of carried.
 */
#define CARRIED_PIECES 1024U

static CarriedPiece carried[CARRIED_PIECES];

/*
 * Whether piece @p one must be copied before @p other: the pieces of a
 * region are copied from the side the window moves towards, so that none
 * lands on pixels another has still to read.
 */
static bool carried_first(const CarriedPiece *one, const CarriedPiece *other, int32_t dx,
                          int32_t dy)
{
    if (one->source.top != other->source.top) {
        return dy > 0 ? one->source.top > other->source.top : one->source.top < other->source.top;
    }

    return dx > 0 ? one->source.left > other->source.left : one->source.left < other->source.left;
}

/* Copies the first @p count carried pieces, each from the side they move towards. */
static void copy_carried(uint32_t count, int32_t dx, int32_t dy)
{
    GfxSurface *surface = user32_surface();

    for (uint32_t index = 1; index < count; index++) {
        CarriedPiece piece = carried[index];
        uint32_t at = index;

        while (at > 0 && carried_first(&piece, &carried[at - 1], dx, dy)) {
            carried[at] = carried[at - 1];
            at--;
        }
        carried[at] = piece;
    }
    for (uint32_t index = 0; index < count && surface != NULL; index++) {
        RECT source = carried[index].source;
        GuiRegion drawn;

        gui_region_init(&drawn, carried[index].target);
        user32_draw_begin_from(&drawn, source);
        gfx_copy_rect(surface, gfx_rect(source.left, source.top, source.right, source.bottom), dx,
                      dy);
        user32_draw_end();
    }
}

/*
 * A window moved and not resized takes its pixels along, as Windows 95
 * copies them, so it is not asked to paint again (Q15NCWIN, move): what of
 * it showed before and shows now is copied, its children with it, and the
 * rest of what shows now is invalidated. A child placed past its parent's
 * client goes with it too (Solitaire's status bar, run 4's shots L01 to
 * L04).
 */
static void carry_bits(GuiWindow *window, RECT old, const GuiRegion *shown_before)
{
    int32_t dx = window->window.left - old.left;
    int32_t dy = window->window.top - old.top;
    GuiRegion shown_now;
    GuiRegion missing;
    uint32_t count = 0;

    user32_visible_whole(window, window->window, &shown_now);
    gui_region_inside(&missing, &shown_now, window->window);

    for (uint32_t index = 0; index < shown_before->count; index++) {
        RECT to = gui_rect_offset(shown_before->rects[index], dx, dy);
        GuiRegion landing;

        gui_region_inside(&landing, &shown_now, to);
        for (uint32_t part = 0; part < landing.count && count < CARRIED_PIECES; part++) {
            RECT target = landing.rects[part];

            carried[count].source = gui_rect_offset(target, -dx, -dy);
            carried[count].target = target;
            count++;
            gui_region_subtract(&missing, target);
        }
    }

    copy_carried(count, dx, dy);

    if (!gui_region_is_empty(&missing)) {
        RECT bounds = gui_region_bounds(&missing);

        user32_invalidate(window, bounds, true, true);
        gui_region_subtract(&missing, window->client);
        /* A child hears of its frame even when it has none (Q19DRAW, swp_child_move). */
        if (!gui_region_is_empty(&missing) || window->parent != 0) {
            window->frame_dirty = true;
            window->frame_area = gui_rect_union(window->frame_area, bounds);
        }
    }
}

#define CS_VREDRAW 0x0001U
#define CS_HREDRAW 0x0002U

/* Whether the class asked to be painted whole when its client changes width or height. */
static bool class_redraws(const GuiWindow *window, RECT old_client)
{
    bool wider_or_narrower =
        window->client.right - window->client.left != old_client.right - old_client.left;
    bool taller_or_shorter =
        window->client.bottom - window->client.top != old_client.bottom - old_client.top;

    return (wider_or_narrower && (window->class_style & CS_HREDRAW) != 0) ||
           (taller_or_shorter && (window->class_style & CS_VREDRAW) != 0);
}

/*
 * Whether the change of the client's size draws all of it again now: when
 * the client also moved (Q09EXPOS, move_away), or when the class asked for
 * that side; otherwise its pixels stay (Q19DRAW, swp_calc).
 */
static bool redraws_whole(const GuiWindow *window, RECT old_client)
{
    return window->client.left != old_client.left || window->client.top != old_client.top ||
           class_redraws(window, old_client);
}

/*
 * What is owed a paint is only ever inside the client: a client that shrank
 * owes nothing where it no longer reaches (Q23SCROL: a bar hidden, then
 * shown again in the same step, left no WM_PAINT).
 */
static void clip_update(GuiWindow *window)
{
    RECT inside = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};

    user32_update_clip(window, inside);
}

/*
 * An area of a window invalidated, frame and background: the frame is told
 * whole when the window then owes all of itself, what it owed before
 * included (Q48CCA, updown: the buddy that never painted, NCPAINT(1) for a
 * strip of it), and by part otherwise.
 */
static void owe_frame_too(GuiWindow *window, RECT area)
{
    user32_invalidate(window, area, true, false);
    if (gui_rect_equal(area, window->window) || user32_owes_whole(window)) {
        window->frame_whole = true;
    } else {
        window->frame_dirty = true;
        window->frame_area = gui_rect_union(window->frame_area, area);
    }
}

/*
 * A window resized keeps its pixels, but not those it still owes a paint:
 * what it owes is invalidated again, its children's share with it, and a
 * child of a window that clips its children is told of its frame and
 * background there now, after the window (Q48CCA, status_size: the status
 * bar under what its parent owed from the bar's move, told again as the
 * parent grew back; the top bar, under nothing owed, told nothing;
 * PROVISIONAL for a window moved).
 */
static void retell_children_owed(const GuiCall *call, GuiWindow *window, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiRgn *exact = user32_region(window->update_region);
    RECT owed = gui_rect_offset(window->update, window->client.left, window->client.top);

    if (gui_rect_is_empty(window->update)) {
        return;
    }

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }

        RECT in_client = gui_rect_offset(child->window, -window->client.left, -window->client.top);
        bool under = exact != NULL
                         ? gui_rgn_overlaps(exact, in_client)
                         : !gui_rect_is_empty(gui_rect_intersect(window->update, in_client));

        if (!child->visible || child->owner_tid != call->context.tid || !under) {
            continue;
        }

        owe_frame_too(child, gui_rect_intersect(owed, child->window));
        user32_repairs_add(repairs, child->hwnd);
    }
}

/*
 * A window whose client moved, its pixels not carried with it, left its
 * children's pixels behind as well: each child showing owes all of itself,
 * frame and background, where it shows now, and its own children with it,
 * drawn now under a window drawn now that clips them (Paint's colour box,
 * shown again in its dock as the dock came back from nothing high, was
 * drawn only where another window's going uncovered it; PROVISIONAL: no
 * probe moved a window with children so).
 */
static void owe_children_left(const GuiCall *call, GuiWindow *window, bool now,
                              User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            return;
        }
        if (!child->visible) {
            continue;
        }
        owe_frame_too(child, child->window);
        if (child->owner_tid != call->context.tid) {
            user32_queue_changed(child->owner_tid);
        } else if (now) {
            user32_repairs_add(repairs, child->hwnd);
        }
        owe_children_left(call, child, now && (child->style & WS_CLIPCHILDREN) != 0, repairs);
    }
}

/* Whether a client is wider or taller than it was. */
static bool client_grew(const GuiWindow *window, RECT old_client)
{
    return window->client.right - window->client.left > old_client.right - old_client.left ||
           window->client.bottom - window->client.top > old_client.bottom - old_client.top;
}

/*
 * A parent's background erased now behind a child whose frame changed in
 * place, the parent left owing what it owed before, and with @p keep_paint
 * what was erased too.
 */
static void erase_behind(const GuiCall *call, const GuiWindow *window, GuiWindow *behind,
                         bool keep_paint)
{
    RECT area = gui_rect_intersect(window->window, behind->client);

    if (keep_paint) {
        user32_invalidate(behind, area, false, false);
    }
    user32_erase_area(call, behind->hwnd,
                      gui_rect_offset(area, -behind->client.left, -behind->client.top));
}

/* What a client grew by, to its right and below, is left to paint, erased first. */
static void invalidate_gained(GuiWindow *window, RECT old_client)
{
    int32_t old_width = old_client.right - old_client.left;
    int32_t old_height = old_client.bottom - old_client.top;
    RECT client = window->client;

    if (client.right - client.left > old_width) {
        RECT right = {client.left + old_width, client.top, client.right, client.bottom};

        user32_invalidate(window, right, true, true);
    }
    if (client.bottom - client.top > old_height) {
        RECT below = {client.left, client.top + old_height, client.right, client.bottom};

        user32_invalidate(window, below, true, true);
    }
}

/*
 * A client that moved and changed size, of a class that does not ask to be
 * drawn again, keeps its pixels: what showed of the old client is copied to
 * the new one's top left corner, its children's with it, and only the rest
 * is owed a paint, erased first. Its children there owe theirs too: one that
 * keeps its place in the client is told by nothing else, and so the taskbar's
 * buttons went missing once the screen had become smaller.
 *
 * FreeCell, whose class is CS_DBLCLKS alone and which invalidates nothing on
 * WM_SIZE, keeps its board through a maximize and a restore so. Windows 95
 * sends the same messages either way (Q29BASE, place and unplace: NCPAINT,
 * ERASEBKGND, WM_PAINT later); which pixels it keeps no probe has read back
 * (PROVISIONAL: the default NCCALCSIZE answer, the client's top left kept).
 */
static void carry_client(GuiWindow *window, RECT old_client, const GuiRegion *shown_before)
{
    RECT client = window->client;
    int32_t dx = client.left - old_client.left;
    int32_t dy = client.top - old_client.top;
    int32_t kept_width = old_client.right - old_client.left;
    int32_t kept_height = old_client.bottom - old_client.top;
    RECT kept;
    GuiRegion shown_now;
    GuiRegion missing;
    uint32_t count = 0;

    if (client.right - client.left < kept_width) {
        kept_width = client.right - client.left;
    }
    if (client.bottom - client.top < kept_height) {
        kept_height = client.bottom - client.top;
    }
    kept = (RECT) {client.left, client.top, client.left + kept_width, client.top + kept_height};

    user32_visible_whole(window, window->window, &shown_now);
    gui_region_intersect(&shown_now, client);
    gui_region_inside(&missing, &shown_now, client);

    for (uint32_t index = 0; index < shown_before->count; index++) {
        RECT to =
            gui_rect_offset(gui_rect_intersect(shown_before->rects[index], old_client), dx, dy);
        GuiRegion landing;

        gui_region_inside(&landing, &shown_now, gui_rect_intersect(to, kept));
        for (uint32_t part = 0; part < landing.count && count < CARRIED_PIECES; part++) {
            RECT target = landing.rects[part];

            carried[count].source = gui_rect_offset(target, -dx, -dy);
            carried[count].target = target;
            count++;
            gui_region_subtract(&missing, target);
        }
    }
    copy_carried(count, dx, dy);

    for (uint32_t index = 0; index < missing.count; index++) {
        user32_invalidate(window, missing.rects[index], true, true);
    }
    invalidate_gained(window, old_client);
}

/* What WM_WINDOWPOSCHANGED adds to the flags asked with: what did not change (Q15NCWIN). */
static uint32_t changed_flags(uint32_t flags, bool moved, bool sized, bool raised, RECT old_client,
                              RECT client)
{
    if (!moved) {
        flags |= SWP_NOMOVE;
    }
    if (!sized) {
        flags |= SWP_NOSIZE;
    }
    if (!raised) {
        flags |= SWP_NOZORDER;
    }
    if (old_client.right - old_client.left == client.right - client.left &&
        old_client.bottom - old_client.top == client.bottom - client.top) {
        flags |= SWP_NOCLIENTSIZE;
    }
    if (old_client.left == client.left && old_client.top == client.top) {
        flags |= SWP_NOCLIENTMOVE;
    }

    return flags;
}

/*
 * What SetWindowPos does, in Windows 95's order (Q09EXPOS, Q15NCWIN):
 * WM_WINDOWPOSCHANGING with the new geometry, which DefWindowProcA answers
 * with WM_GETMINMAXINFO when the size may change; nothing more when nothing
 * would change; WM_NCCALCSIZE when the size may change or the frame did;
 * the window's own frame and background when it is redrawn, then what it
 * uncovered is told, then WM_WINDOWPOSCHANGED, which DefWindowProcA answers
 * with WM_MOVE and WM_SIZE.
 *
 * A window that keeps its size takes its pixels along; one that changes
 * size or frame is drawn again, now when it is redrawn and otherwise from
 * its next paint. Another thread's window would need the send between
 * threads, and is refused by the callers (PROVISIONAL).
 */
/*
 * A window is raised only past one that can be seen: a hidden window above
 * it, a closed menu's popup say, is not in its way, and the window is told
 * its order did not change (Q27KMENU, kbd_move). Nor are its own windows,
 * which stay above it (Q29BASE place). A combo box's list, hidden or not, is
 * a window Windows 95 has as well, and a dialog activated under its own
 * lists is raised past them (Q33COMBO, dlg).
 */
static bool below_shown(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = gui_window_parent(windows, window);

    /* A window inside another goes past its siblings alone (Q43USER, setparentt). */
    if (parent != NULL) {
        for (uint32_t depth = 0;; depth++) {
            const GuiWindow *sibling = gui_window_child_at(windows, parent, depth);

            if (sibling == NULL || sibling == window) {
                return false;
            }
            if (sibling->visible) {
                return true;
            }
        }
    }

    uint32_t depth = gui_window_depth(windows, window);

    for (uint32_t above = 0; above < depth; above++) {
        const GuiWindow *other = gui_window_at_depth(windows, above);

        if (other != NULL && (other->visible || is_dropped_list(other)) &&
            !gui_window_owns(windows, window->hwnd, other)) {
            return true;
        }
    }

    return false;
}

/*
 * A child whose parent does not clip its children is drawn from its own
 * next paint, frame and background, while its parent's background is drawn
 * under it now: Windows 95 repairs the parent of what it placed, and the
 * children of a parent that clips them (Q31DLGX, defer_three, defer_back,
 * ind_control).
 */
static bool paints_later(const GuiWindow *window)
{
    const GuiWindow *parent = user32_window(window->parent);

    return parent != NULL && (parent->style & WS_CLIPCHILDREN) == 0;
}

/* What a child that paints later now covers is owed by its parent too, with an erase. */
static void owe_parent(const GuiCall *call, const GuiWindow *window, RECT area,
                       User32Repairs *repairs)
{
    GuiWindow *parent = user32_window(window->parent);

    if (parent == NULL || gui_rect_is_empty(gui_rect_intersect(area, parent->client))) {
        return;
    }

    user32_invalidate(parent, area, true, false);
    if (parent->owner_tid == call->context.tid) {
        user32_repairs_add(repairs, parent->hwnd);
    } else {
        user32_queue_changed(parent->owner_tid);
    }
}

/*
 * Placement in Windows 95's phases (ADR-133). SetWindowPos places one
 * window, EndDeferWindowPos several, the same way: each is asked first
 * (WM_WINDOWPOSCHANGING and WM_NCCALCSIZE), against where the windows were
 * before any of it was made; then each is made, moved and drawn; then what
 * they uncovered is repaired, once; then the first is activated if asked;
 * then each is told (WM_WINDOWPOSCHANGED) where it went (Q31DLGX,
 * defer_three, defer_merge and defer_raise).
 */
typedef enum
{
    PlaceMove,
    PlaceShow,
    PlaceHide,
    PlaceRaise,
    PlaceLower,
    /* Its place in the order alone, which `behind` names. */
    PlaceBehind
} place_kind_t;

#define HWND_BOTTOM 1U

typedef struct Placement
{
    uint32_t hwnd;
    place_kind_t kind;
    uint32_t flags;
    /* SWP_SHOWWINDOW, for a window shown already: WM_WINDOWPOSCHANGING alone is told it. */
    uint32_t told_also;
    /* Where the arguments put the window, in screen coordinates. */
    RECT placed;
    /* The arguments themselves, as WM_WINDOWPOSCHANGING is told them, when there are any. */
    RECT told;
    bool has_told;
    /* Put under every other window as it moves: a window minimized (Q41MDIB, mintop). */
    bool to_bottom;
    /* WM_MDINEXT's child: told it goes under the others, not after the lowest (Q40MDI next). */
    bool under_all;
    /*
     * Put in the order right behind a window that is named, or 0 for none, or
     * HWND_BOTTOM; and whether it was not there already (ADR-831).
     */
    bool stacks;
    bool ordered;
    uint32_t behind;
    /* All of it is done already, with the others that change the order (make_stacked). */
    bool made;
    /* Worked out when the placement is asked: whether it goes on, and what it changes. */
    bool live;
    bool moved;
    bool sized;
    bool raised;
    bool reframed;
    uint32_t after;
    RECT old_client;
    /*
     * In a parent that clips its children: what showed of the window before
     * any of the placements was made, a region of the pool or 0, and where
     * its client was then.
     */
    uint32_t before;
    RECT client_from;
    /* A top-level window to be activated is drawn after that: what it is drawn, kept till then. */
    bool waits;
    bool owes_drawing;
    bool draws_later;
    bool draws_erased;
    uint32_t draws_region;
} Placement;

/*
 * What a minimized window is told it goes under: the window at the bottom
 * then, other than itself (Q80SHL close_n: after=cm, the other minimized
 * one), HWND_BOTTOM when there is none (PROVISIONAL).
 */
static uint32_t lowest_other(uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);
    const GuiWindow *parent = window != NULL ? gui_window_parent(windows, window) : NULL;
    uint32_t lowest = HWND_BOTTOM;

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *other = parent != NULL ? gui_window_child_at(windows, parent, depth)
                                                : gui_window_at_depth(windows, depth);

        if (other == NULL) {
            return lowest;
        }
        if (other->hwnd != hwnd) {
            lowest = other->hwnd;
        }
    }
}

/*
 * WM_WINDOWPOSCHANGING and what follows it for a move or a resize: nothing
 * more when nothing would change; WM_NCCALCSIZE when the size changes or the
 * frame did (Q09EXPOS, Q15NCWIN).
 */
static void ask_move(const GuiCall *call, Placement *placement)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t hwnd = placement->hwnd;
    const GuiWindow *shown = user32_window(hwnd);

    /* One shown already is asked, and never told after, that it is (Q41MDIB minimize, mintop). */
    if (shown != NULL && shown->visible) {
        placement->told_also |= placement->flags & SWP_SHOWWINDOW;
        placement->flags &= ~(uint32_t) SWP_SHOWWINDOW;
    }

    uint32_t flags = placement->flags;

    if (placement->stacks) {
        placement->after = placement->behind;
    } else {
        placement->after = (flags & SWP_NOZORDER) == 0 ? tell_owned_above(call, hwnd) : 0;
    }
    if (placement->to_bottom) {
        placement->after = placement->under_all ? HWND_BOTTOM : lowest_other(hwnd);
    }
    placement->placed =
        ask_placement(call, hwnd, placement->placed, flags | placement->told_also,
                      placement->has_told ? &placement->told : NULL, placement->after);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT placed = placement->placed;
    RECT old = window->window;

    placement->old_client = window->client;
    placement->moved = old.left != placed.left || old.top != placed.top;
    placement->sized = old.right - old.left != placed.right - placed.left ||
                       old.bottom - old.top != placed.bottom - placed.top;
    /*
     * A child comes up among its siblings, unless it is the first of them
     * (Q29BASE bring), or a placement under way brings it up already, which
     * has sent it the WM_CHILDACTIVATE this comes from (Q40MDI act_msg: no
     * WM_WINDOWPOSCHANGED for the inner one).
     */
    placement->raised =
        (flags & SWP_NOZORDER) == 0 && !placement->to_bottom && !placement->stacks &&
        !window->raising &&
        (is_child(window)
             ? gui_window_child_at(windows, gui_window_parent(windows, window), 0) != window
             : below_shown(window));
    placement->reframed = (flags & SWP_FRAMECHANGED) != 0;

    /*
     * Only a size that changes, or a frame, is calculated: a move that keeps
     * the size asks for none, whatever its flags (Q30DRAW, scr_children_out).
     */
    if (placement->sized || placement->reframed) {
        NCCALCSIZE_PARAMS sizes = {{as_placed(window, placed), as_placed(window, old),
                                    as_placed(window, placement->old_client)},
                                   0};
        uint32_t answer = 0;

        user32_send_with(call, hwnd, WM_NCCALCSIZE, TRUE, &sizes, sizeof(sizes), &answer, NULL);
        keep_own_frame(hwnd, answer, sizes.rgrc[0]);
    }
}

/*
 * A raise with no other change asks after telling the window's own windows
 * above it; under its own windows only, it is where it goes already, and is
 * told nothing more (Q29BASE bring).
 */
static void ask_raise(const GuiCall *call, Placement *placement)
{
    GuiWindows *windows = &user32_desktop()->windows;

    placement->after = tell_owned_above(call, placement->hwnd);
    send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGING, NULL, placement->flags,
                          placement->after);

    const GuiWindow *window = user32_window(placement->hwnd);

    placement->live = window != NULL && gui_window_depth(windows, window) != 0 &&
                      below_shown(window) && gui_window_raise_changes(windows, window);
}

/* Whether anything is under a window: a top-level one below it, or a sibling below a child. */
static bool anything_below(GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *parent = gui_window_parent(windows, window);

    if (parent == NULL) {
        return gui_window_at_depth(windows, gui_window_depth(windows, window) + 1) != NULL;
    }
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            return false;
        }
        if (child == window) {
            return gui_window_child_at(windows, parent, depth + 1) != NULL;
        }
    }
}

/* A window put under the others, unless it is there already (Q31DLGX, small_switch_n). */
static void ask_lower(const GuiCall *call, Placement *placement)
{
    GuiWindows *windows = &user32_desktop()->windows;

    placement->after = HWND_BOTTOM;
    send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGING, NULL, placement->flags,
                          HWND_BOTTOM);

    const GuiWindow *window = user32_window(placement->hwnd);

    placement->live = window != NULL && anything_below(windows, window);
}

/* A window that goes elsewhere in the order and nothing more, if it is not there already. */
static void ask_behind(const GuiCall *call, Placement *placement)
{
    placement->after = placement->behind;
    send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGING, NULL, placement->flags,
                          placement->after);
}

/*
 * A child placed without SWP_NOACTIVATE is told, changed or not, and so is
 * one on the desktop (Q19DRAW, swp_child; Q43USER, setparent0), once every
 * placement made with its own has been asked: after its frame is calculated
 * if it is (Q41MDIB; Q48CCA, status), and after the child that goes under it
 * in the same placement is asked too (Q40MDI, next).
 */
static void tell_child_activated(const GuiCall *call, const Placement *placement)
{
    GuiWindow *window = user32_window(placement->hwnd);

    if (placement->kind == PlaceLower || window == NULL || !styled_child(window) ||
        (placement->flags & SWP_NOACTIVATE) != 0) {
        return;
    }

    bool was_raising = window->raising;

    window->raising = was_raising || placement->raised;
    user32_send(call, placement->hwnd, WM_CHILDACTIVATE, 0, 0, NULL);
    window = user32_window(placement->hwnd);
    if (window != NULL) {
        window->raising = was_raising;
    }
}

/* Whether a move goes on, once all are asked: only for something that changes. */
static void settle_move(Placement *placement)
{
    const GuiWindow *window = user32_window(placement->hwnd);

    if (placement->kind == PlaceBehind) {
        placement->live = placement->ordered;
    }
    if (placement->kind != PlaceMove || window == NULL) {
        return;
    }

    /* Going to the bottom is a change of its own while a window lies below (Alt+Esc). */
    bool lowers = placement->to_bottom && anything_below(&user32_desktop()->windows, window);

    placement->live = placement->moved || placement->sized || placement->raised ||
                      placement->reframed || placement->ordered || lowers;
}

/* Whether a placement shows a window that did not show, or hides one that did. */
static bool shows_or_hides(const Placement *placement)
{
    return placement->kind == PlaceShow || placement->kind == PlaceHide;
}

/*
 * A window shown or hidden is asked all that one moved is, for the same
 * call may move, size and frame it too (Q41MDIB, max_next: 0x8074), and is
 * made whatever else changes.
 */
static void ask_placed(const GuiCall *call, Placement *placement)
{
    placement->live = false;
    if (placement->kind == PlaceRaise) {
        ask_raise(call, placement);
    } else if (placement->kind == PlaceLower) {
        ask_lower(call, placement);
    } else if (placement->kind == PlaceBehind) {
        ask_behind(call, placement);
    } else {
        ask_move(call, placement);
        placement->live = shows_or_hides(placement) && user32_window(placement->hwnd) != NULL;
    }
}

/*
 * The frame and background of a window placed, drawn now, or later by a
 * child that paints later. A window moved or resized is erased even with no
 * client to erase (Q15NCWIN, size_corner); one shown or raised only when it
 * owes it.
 */
/* A placement owes a frame by region, however much of the client it invalidated. */
static void owe_frame(GuiWindow *window, bool whole)
{
    if (whole) {
        window->frame_whole = true;
    } else {
        window->frame_whole = false;
        window->frame_dirty = true;
        window->frame_area = gui_rect_union(window->frame_area, window->window);
    }
}

static void draw_placed(const GuiCall *call, uint32_t hwnd, uint32_t region, bool always_erase,
                        bool later, User32Repairs *repairs)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }
    /*
     * Another process's window, which another placed and sized, cannot be
     * called into from here: what it owes stays owed for its own BeginPaint,
     * and its thread is told to look (ADR-077, ADR-172).
     */
    if (window->owner_tid != call->context.tid) {
        later = true;
        user32_queue_changed(window->owner_tid);
    }
    if (later) {
        owe_frame(window, region == 1);
        if (!gui_rect_is_empty(window->update)) {
            owe_parent(call, window,
                       gui_rect_offset(window->update, window->client.left, window->client.top),
                       repairs);
        }
        return;
    }

    /* Told now, it owes no frame to its next paint (Q32SBAR, showbar and short). */
    uint32_t sent = region == 1 ? 1U : user32_frame_region(window);

    window->frame_whole = false;
    window->frame_dirty = false;
    window->frame_area = (RECT) {0, 0, 0, 0};
    user32_send(call, hwnd, WM_NCPAINT, sent, 0, NULL);
    user32_frame_region_done(sent);

    window = user32_window(hwnd);
    if (window != NULL && (always_erase || window->update_erase)) {
        (void) user32_erase(call, hwnd);
    }
}

/* The same for a window placed, once it is activated when the placement activates it. */
static void draw_or_wait(const GuiCall *call, Placement *placement, uint32_t region,
                         bool always_erase, bool later, User32Repairs *repairs)
{
    if (!placement->waits) {
        draw_placed(call, placement->hwnd, region, always_erase, later, repairs);
        return;
    }
    placement->owes_drawing = true;
    placement->draws_region = region;
    placement->draws_erased = always_erase;
    placement->draws_later = later;
}

/*
 * A window that keeps its size takes its pixels along; one that changes
 * size or frame is drawn again, now when it is redrawn and otherwise from
 * its next paint. The geometry is the placement's, made from wherever the
 * window is now, an earlier placement of it included.
 */
static void uncover_lowered(const GuiCall *call, const GuiWindow *window, GuiRegion *before,
                            User32Repairs *repairs);

/*
 * A child moved into what its parent still owes, under a parent that does
 * not clip it, is erased over when that is painted: it owes that part too,
 * its children with it, as they would had the parent been invalidated with
 * them there. MFC 3.0's sheet moves its next page over the place the page
 * before left: WordPad's Options pages kept only the control that owed a
 * paint of its own (PROVISIONAL: no probe moved a child into its parent's
 * owed paint). It is owed, not drawn: a header placed by HDM_LAYOUT is told
 * NCPAINT at its own WM_PAINT (Q50CCC hd_make).
 */
static void owe_what_parent_owes(const GuiCall *call, GuiWindow *window)
{
    GuiWindow *parent = user32_window(window->parent);

    if (parent == NULL || (parent->style & WS_CLIPCHILDREN) != 0 || !gui_update_pending(parent)) {
        return;
    }

    /*
     * Exactly what is owed: a child moved a little within its parent leaves
     * it owing what it uncovered, which the child's new place never meets
     * (Q19DRAW swp_child). A child sized too owes its own paint, and its
     * frame is told it by region (Q31DLGX defer_three: c3, moved and sized,
     * hears NCPAINT with one); only the client is owed here.
     */
    const GuiRgn *exact = user32_region(parent->update_region);
    uint32_t count = exact != NULL ? exact->count : 1U;
    bool owes = false;

    for (uint32_t index = 0; index < count; index++) {
        RECT part = exact != NULL ? exact->rects[index] : parent->update;
        RECT owed = gui_rect_intersect(
            gui_rect_offset(part, parent->client.left, parent->client.top), window->client);

        if (!gui_rect_is_empty(owed)) {
            user32_invalidate(window, owed, true, true);
            owes = true;
        }
    }
    if (owes && window->owner_tid != call->context.tid) {
        user32_queue_changed(window->owner_tid);
    }
}

static void make_move(const GuiCall *call, Placement *placement, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t hwnd = placement->hwnd;
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    /*
     * One that was only to be raised or framed again stays where its
     * activation has put it since (Q41MDIB, max_next: maximized there).
     */
    bool stays = (placement->flags & (SWP_NOMOVE | SWP_NOSIZE)) == (SWP_NOMOVE | SWP_NOSIZE);
    RECT old = window->window;
    RECT placed = stays ? old : placement->placed;
    RECT old_client = window->client;
    bool moved = old.left != placed.left || old.top != placed.top;
    bool sized = old.right - old.left != placed.right - placed.left ||
                 old.bottom - old.top != placed.bottom - placed.top;
    bool reframed = placement->reframed;
    bool was_shown = gui_window_shown(windows, window);
    GuiRegion shown_before;

    user32_visible_whole(window, old, &shown_before);

    window->window = placed;
    window->client = user32_client_of(window, placed);
    carry_children(window, window->client.left - old_client.left,
                   window->client.top - old_client.top);
    clip_update(window);
    if (moved || sized) {
        user32_saved_bits_placed(window, old);
    }
    if (placement->raised) {
        raise_group(call, window, repairs);
    } else if (placement->to_bottom) {
        gui_window_lower(windows, window);
    }

    if (!gui_window_shown(windows, window)) {
        return;
    }

    /*
     * One that is all client, and as large as it was, has no frame that a
     * new one would change: it is told and drawn nothing (Q100NCP cs0f, cs3f).
     */
    bool framed = reframed && !(gui_rect_equal(window->window, window->client) &&
                                gui_rect_equal(old, old_client));

    if (!sized && !framed && was_shown) {
        carry_bits(window, old, &shown_before);
    } else if ((placement->flags & SWP_NOREDRAW) == 0) {
        /*
         * SWP_NOREDRAW leaves nothing to paint at all (Q19DRAW,
         * swp_noredraw). Otherwise a window that moved too, or whose class
         * redraws on a change of size, is painted again whole; any other only
         * where its client grew, and its frame by part. A frame changed in
         * place, as a scroll bar shown or hidden changes it, owes the client
         * only what it gained, and its frame is told by region (Q23SCROL).
         */
        bool in_place = reframed && !moved && !sized;
        bool whole = (reframed && !in_place) || redraws_whole(window, old_client);
        bool whole_frame = whole && !in_place;
        /*
         * A child's frame changed in place, as a scroll bar coming or going
         * changes it, leaves its parent's background erased behind it now and
         * itself owing its frame and its client, erased, and its children's,
         * to its next paint (Q38LBOX n_geom: ERASEBKGND m between NCCALCSIZE
         * and WINDOWPOSCHANGED; Q81CCE make and lv_delall: a list view's
         * bar, its header painted in its paint; toggle2 and ensure: a tree's,
         * its frame by region). A bar that
         * went leaves the parent a WM_PAINT too, and so does one that came
         * in a parent that is no dialog (Q28DLG: ins_tail and list_fill leave
         * none, del0 does; Q38LBOX n_geom, Q81CCE ensure: the window's paint).
         * A top-level window's frame changed in place is drawn now.
         */
        GuiWindow *behind = user32_window(window->parent);
        bool behind_first = in_place && behind != NULL;
        bool later = (paints_later(window) && !in_place) || behind_first;

        if (behind_first) {
            erase_behind(call, window, behind,
                         client_grew(window, old_client) ||
                             behind->class_atom != USER32_DIALOG_ATOM);
        }

        bool owed_whole = user32_owes_whole(window);

        /*
         * Its children's pixels go along with the client: they are not
         * painted again (Q29BASE menu_make and place).
         */
        bool keeps_client =
            whole && !later && !class_redraws(window, old_client) && !placement->to_bottom;

        if (sized && !later && (window->style & WS_CLIPCHILDREN) != 0 &&
            (window->style & WS_MINIMIZE) == 0) {
            retell_children_owed(call, window, repairs);
        }
        /*
         * A window minimized keeps no client and is not erased: its bar owes
         * a WM_PAINT, which comes once the minimize is done (Q41MDIB mintop,
         * Q80SHL close_n).
         */
        bool erases = !placement->to_bottom;

        if (keeps_client) {
            carry_client(window, old_client, &shown_before);
        } else if (whole) {
            /*
             * A window that does not clip its children erases over them, so
             * they owe their paint with it, as an invalidation of it owes
             * them: Paint's tool box, which RecalcLayout leaves in place, was
             * drawn only where a tool was pressed after SHOTS sized Paint's
             * frame with its corner kept (PROVISIONAL: no probe sized such a
             * window so).
             */
            user32_invalidate(window, window->window, erases,
                              (window->style & WS_CLIPCHILDREN) == 0);
            if ((window->style & WS_MINIMIZE) == 0 &&
                (window->client.left != old_client.left || window->client.top != old_client.top)) {
                owe_children_left(call, window, !later && (window->style & WS_CLIPCHILDREN) != 0,
                                  repairs);
            }
        } else if (behind_first) {
            user32_invalidate(window, window->client, true, true);
        } else {
            invalidate_gained(window, old_client);
        }
        if (behind_first) {
            /* By region, unless its whole frame is owed already (Q81CCE make: a new list view). */
            window->frame_dirty = true;
            window->frame_area = gui_rect_union(window->frame_area, window->window);
        } else {
            /*
             * By region if it paints later, unless its whole frame was owed
             * already (Q50CCC hd_make: a header made empty, never painted,
             * then placed: NCPAINT 1 in its first paint).
             */
            draw_or_wait(call, placement,
                         (whole_frame && !later) || owed_whole ? 1 : USER32_NCPAINT_PART_REGION,
                         erases, later, repairs);
        }
    }

    /*
     * Only what the window left is uncovered: where it is now is its own
     * (Q30DRAW, scr_children_out: a child moved down a little leaves its
     * parent owing the strip above it alone). SWP_NOREDRAW repaints nothing
     * of what it uncovers either, as a combo box's list cut to its rows
     * leaves its combo box as it was (Q33COMBO, dlg).
     */
    window = user32_window(hwnd);
    if ((moved || sized) && (placement->flags & SWP_NOREDRAW) == 0 && window != NULL &&
        window->shape_region != 0 && !placement->to_bottom) {
        /* What its shape held where it was and does not where it is (Q113RGNM move). */
        uint32_t left = user32_shape_at(window, old);
        uint32_t here = user32_shape_at(window, window->window);

        if (left != 0 && here != 0 && user32_region_combine(left, left, here, GUI_RGN_DIFF)) {
            user32_uncover_region_into(call, left, hwnd, repairs);
            left = 0;
        }
        user32_region_free(left);
        user32_region_free(here);
    } else if ((moved || sized) && (placement->flags & SWP_NOREDRAW) == 0) {
        GuiRegion left_behind;

        gui_region_init(&left_behind, old);
        if (window != NULL) {
            gui_region_subtract(&left_behind, window->window);
        }
        for (uint32_t index = 0; index < left_behind.count; index++) {
            if (placement->to_bottom) {
                user32_uncover_lowered_into(call, left_behind.rects[index], hwnd, repairs);
            } else {
                user32_uncover_into(call, left_behind.rects[index], hwnd, repairs);
            }
        }
    }

    /*
     * Lowered where it was, as Alt+Esc lowers the window it leaves, it
     * uncovers what the windows now over it had under it, as a window put at
     * the bottom does (PROVISIONAL: no probe photographed Alt+Esc's
     * placement).
     */
    if (placement->to_bottom && !moved && !sized && was_shown &&
        (placement->flags & SWP_NOREDRAW) == 0) {
        window = user32_window(hwnd);
        if (window != NULL) {
            uncover_lowered(call, window, &shown_before, repairs);
        }
    }

    window = user32_window(hwnd);
    if (window != NULL && window->parent != 0 && moved && !sized &&
        (placement->flags & SWP_NOREDRAW) == 0) {
        owe_what_parent_owes(call, window);
    }
}

/* What the window had covered of it is drawn now, frame and background (Q19DRAW, swp_top). */
static void make_raise(const GuiCall *call, Placement *placement, User32Repairs *repairs)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(placement->hwnd);

    if (window == NULL) {
        return;
    }

    RECT covered = covered_bounds(window);

    raise_group(call, window, repairs);
    if (!gui_rect_is_empty(covered) && gui_window_shown(windows, window)) {
        user32_invalidate(window, covered, true, true);
        draw_or_wait(call, placement, USER32_NCPAINT_PART_REGION, false, paints_later(window),
                     repairs);
    }
}

/*
 * What a window lowered showed, its children's part too, and shows no more
 * is the windows' now above it to paint: the taskbar going under Paint's
 * View Bitmap leaves its buttons and clock to the picture over them
 * (SHOTSPA8's PA39). Not inlined: its region stays out of the frames of
 * placements, which live across their sends.
 */
__attribute__((noinline)) static void uncover_lowered(const GuiCall *call, const GuiWindow *window,
                                                      GuiRegion *before, User32Repairs *repairs)
{
    GuiRegion now;

    user32_visible_whole(window, window->window, &now);
    for (uint32_t index = 0; index < now.count; index++) {
        gui_region_subtract(before, now.rects[index]);
    }
    for (uint32_t index = 0; index < before->count; index++) {
        user32_uncover_into(call, before->rects[index], 0, repairs);
    }
}

/* What the windows now above it covered of it is theirs to paint. */
static void make_lower(const GuiCall *call, const Placement *placement, User32Repairs *repairs)
{
    GuiWindow *window = user32_window(placement->hwnd);
    GuiRegion before;

    if (window == NULL) {
        return;
    }

    user32_visible_whole(window, window->window, &before);
    gui_window_lower(&user32_desktop()->windows, window);
    uncover_lowered(call, window, &before, repairs);
}

/* Whether a placement's arguments say where the window goes, or how large it is. */
static bool places_anew(const Placement *placement)
{
    return (placement->flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE);
}

/*
 * A window put where its placement says, and its client where its procedure
 * left it, its children with it; one neither placed anew nor framed again
 * stays as it is.
 */
static void take_place(GuiWindow *window, const Placement *placement)
{
    RECT client = window->client;

    if (!places_anew(placement) && !placement->reframed) {
        return;
    }
    if (places_anew(placement)) {
        window->window = placement->placed;
    }
    window->client = user32_client_of(window, window->window);
    carry_children(window, window->client.left - client.left, window->client.top - client.top);
    clip_update(window);
}

/*
 * A window put where its placement says in the order. What it lies behind
 * then is what it is told: a topmost window that a family takes along stops at
 * the end of its band, and the next of them on top of the others.
 */
static void put_in_order(Placement *placement)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(placement->hwnd);
    uint32_t behind = placement->behind;

    if (window == NULL || !placement->stacks) {
        return;
    }
    if (behind == HWND_BOTTOM) {
        behind = lowest_other(placement->hwnd);
    }
    /* The other may be gone since it was named, or be none at all. */
    if (behind != 0 && user32_window(behind) == NULL) {
        return;
    }
    if (gui_window_put_behind(windows, window, behind)) {
        placement->ordered = true;
    }
    if (window->parent == 0 && placement->behind != HWND_BOTTOM) {
        placement->after = window_above(window);
    }
}

/* The same for one that does not show, and its place in the order, which it takes hidden too. */
static void put_unseen(const GuiCall *call, GuiWindow *window, Placement *placement,
                       User32Repairs *repairs)
{
    take_place(window, placement);
    if (placement->stacks) {
        put_in_order(placement);
    } else if (placement->to_bottom) {
        gui_window_lower(&user32_desktop()->windows, window);
    } else if ((placement->flags & SWP_NOZORDER) == 0) {
        raise_group(call, window, repairs);
    }
}

/*
 * SWP_SHOWWINDOW and SWP_HIDEWINDOW: no WM_SHOWWINDOW and no change of the
 * foreground, unlike ShowWindow (Q19DRAW, swp_show and swp_hide). A window
 * shown has its frame and background drawn; one hidden has what it
 * uncovered repainted. Where the same call puts it, in place and in order,
 * it goes while it does not show: before it is shown (Q36RGN ncpaint: o
 * shown at a new place each time, over m), and after it is hidden.
 *
 * With SWP_NOREDRAW nothing of that is painted or given back, and the screen
 * keeps what it has: the window hidden so, its own pixels too, is there as it
 * was for a program that only makes it visible again (user.hidden_unpainted).
 */
static void make_shown(const GuiCall *call, Placement *placement, User32Repairs *repairs)
{
    GuiWindow *window = user32_window(placement->hwnd);
    bool draws = (placement->flags & SWP_NOREDRAW) == 0;

    if (window == NULL) {
        return;
    }

    put_unseen(call, window, placement, repairs);
    /*
     * A window SetWindowPos shows keeps what it covers as ShowWindow's does,
     * and gives it back as it is hidden: COMCTL32's tooltips come and go so
     * with nothing under them painted (Q49CCB tip1, Q50CCC tc_unhov).
     */
    if (!window->visible) {
        if (draws) {
            user32_save_bits(window);
        }
        user32_shell_tell_listed(HSHELL_WINDOWCREATED, window);
    }
    window->visible = true;
    if (!draws) {
        return;
    }
    user32_invalidate(window, window->window, true, true);
    /*
     * A child shown under a parent not shown itself is only marked shown, as
     * ShowWindow's is (Q51CCD ls_show: a list view's header shown inside the
     * list view's WM_SHOWWINDOW draws nothing).
     */
    if (gui_window_shown(&user32_desktop()->windows, window)) {
        draw_or_wait(call, placement, 1, false, paints_later(window), repairs);
    }
}

static void make_hidden(const GuiCall *call, Placement *placement, User32Repairs *repairs)
{
    GuiWindow *window = user32_window(placement->hwnd);

    if (window == NULL) {
        return;
    }

    GuiRegion seen;
    RECT owed = window->window;
    bool shown = gui_window_shown(&user32_desktop()->windows, window);

    if (shown) {
        user32_visible(window, window->window, &seen);
    }
    if (window->visible) {
        user32_shell_tell_listed(HSHELL_WINDOWDESTROYED, window);
    }
    window->visible = false;
    if ((placement->flags & SWP_NOREDRAW) != 0) {
        /* What it kept of the screen under it is not put back any more. */
        user32_saved_bits_placed(window, window->window);
    } else {
        if (shown) {
            (void) user32_restore_bits(window, &seen, &owed);
        }
        user32_uncover_window_into(call, window, owed, repairs);
    }
    put_unseen(call, window, placement, repairs);
}

/*
 * A combo box's list dropped, as Windows 95 drops it: placed with
 * SWP_NOACTIVATE, then shown as ShowWindow(SW_SHOWNA) shows a window, told
 * WM_SHOWWINDOW first (Q33COMBO, btn_click).
 */
void user32_place_dropped(const GuiCall *call, uint32_t hwnd, RECT rect)
{
    GuiWindow *window = user32_window(hwnd);

    /* Dropped, the list is topmost from then on (Q33COMBO, lbox ex=0x88 after find). */
    if (window != NULL) {
        window->ex_style |= WS_EX_TOPMOST;
    }
    (void) user32_set_window_pos(call, hwnd, HWND_TOP, rect.left, rect.top, rect.right - rect.left,
                                 rect.bottom - rect.top, SWP_NOACTIVATE);
}

void user32_reveal_dropped(const GuiCall *call, uint32_t hwnd)
{
    if (user32_window(hwnd) == NULL) {
        return;
    }
    user32_send(call, hwnd, WM_SHOWWINDOW, TRUE, 0, NULL);
    (void) user32_set_window_pos(call, hwnd, HWND_TOP, 0, 0, 0, 0,
                                 SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                     SWP_NOACTIVATE);
}

/*
 * A combo box's list put up as ShowWindow(SW_HIDE) hides it, what was under
 * it put back; it stays where it is in the stacking order (Q33COMBO, find).
 */
void user32_hide_dropped(const GuiCall *call, uint32_t hwnd)
{
    user32_send(call, hwnd, WM_SHOWWINDOW, FALSE, 0, NULL);
    (void) user32_set_window_pos(call, hwnd, HWND_TOP, 0, 0, 0, 0,
                                 SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                     SWP_NOACTIVATE);
}

static void tell_placed(const GuiCall *call, const Placement *placement)
{
    const GuiWindow *window = user32_window(placement->hwnd);

    if (window == NULL) {
        return;
    }

    if (placement->kind == PlaceBehind) {
        RECT where = as_placed(window, window->window);
        bool shows = gui_window_shown(&user32_desktop()->windows, window);

        send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGED, &where,
                              placement->flags | SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE |
                                  (shows ? 0U : SWP_NOREDRAW),
                              placement->after);
        return;
    }
    if (placement->kind == PlaceLower) {
        RECT where = as_placed(window, window->window);

        send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGED, &where,
                              placement->flags | SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE, HWND_BOTTOM);
        return;
    }
    if (placement->kind == PlaceRaise) {
        RECT where = as_placed(window, window->window);

        send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGED, &where,
                              placement->flags | SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE |
                                  (styled_child(window) ? SWP_CHILD_EXTRA : 0U),
                              placement->after);
        return;
    }

    /*
     * Another thread's window is told what DefWindowProcA would have made of
     * WM_WINDOWPOSCHANGED: where its client went and how big it is, as
     * notices for its own thread (PROVISIONAL).
     */
    if (window->owner_tid != call->context.tid) {
        RECT client = window->client;

        if (placement->moved) {
            user32_notify(window, WM_MOVE, 0,
                          ((uint32_t) client.top << 16) | ((uint32_t) client.left & 0xFFFFU));
        }
        if (placement->sized) {
            user32_notify(window, WM_SIZE,
                          (window->style & WS_MAXIMIZE) != 0 ? SIZE_MAXIMIZED : SIZE_RESTORED,
                          ((uint32_t) (client.bottom - client.top) << 16) |
                              ((uint32_t) (client.right - client.left) & 0xFFFFU));
        }
        return;
    }

    /*
     * Each is told where its own placement put it and what that changed,
     * though a later one may have moved it again; WM_MOVE and WM_SIZE then
     * say where it is (Q31DLGX, defer_merge).
     */
    RECT where = as_placed(window, placement->placed);
    uint32_t told =
        changed_flags(placement->flags & ~USER32_SWP_SIZE_KEPT, placement->moved, placement->sized,
                      placement->raised || placement->to_bottom || placement->ordered,
                      placement->old_client, user32_client_of(window, placement->placed));

    /*
     * A window placed where it does not show, hidden itself or under a hidden
     * parent, is told nothing was drawn (Q33COMBO, cb_drop: 0x101A; Q38LBOX,
     * create: a list's bar coming before its parent shows, 0x103F).
     */
    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);
    bool shows = (placement->flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW)) != 0;

    /* One that a placement shows is only as hidden as its parent (Q41MDIB, max_next: 0x807C). */
    if (shows ? parent != NULL && !gui_window_shown(&user32_desktop()->windows, parent)
              : !gui_window_shown(&user32_desktop()->windows, window)) {
        told |= SWP_NOREDRAW;
    }
    send_window_pos_after(call, placement->hwnd, WM_WINDOWPOSCHANGED, &where, told,
                          placement->after);
}

/*
 * What shows of a window, its children's part with it, as a region of the
 * pool; 0 when nothing does. Not inlined: its region stays out of the frames
 * of placements, which live across their sends.
 */
__attribute__((noinline)) static uint32_t shown_part(const GuiWindow *window)
{
    GuiRegion seen;
    uint32_t region = 0;

    user32_visible_whole(window, window->window, &seen);
    if (gui_region_is_empty(&seen)) {
        return 0;
    }
    region = user32_region_new();
    if (!user32_region_from_pieces(region, seen.rects, seen.count)) {
        user32_region_free(region);
        region = 0;
    }

    return region;
}

/* Whether a region of the pool holds anything. */
static bool holds_some(uint32_t region)
{
    const GuiRgn *rgn = user32_region(region);

    return rgn != NULL && rgn->count != 0;
}

/*
 * One placement of a batch made: where the window goes, its place in the
 * order and whether it shows. One that would only change the order and finds
 * the window there already, put so by those made before it, changes nothing
 * and is told nothing (Q40MDI, mdidestroy: b, last already once the child
 * after it went under).
 */
static void put_in_place(Placement *placement)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(placement->hwnd);
    bool raises = placement->kind == PlaceRaise || placement->raised;
    bool lowers = placement->kind == PlaceLower || placement->to_bottom;
    bool only_ordered =
        !places_anew(placement) && !placement->reframed && !shows_or_hides(placement);

    if (window == NULL) {
        placement->live = false;
        return;
    }

    bool there = raises
                     ? gui_window_child_at(windows, gui_window_parent(windows, window), 0) == window
                     : lowers && !anything_below(windows, window);

    if ((raises || lowers) && there && only_ordered) {
        placement->live = false;
        return;
    }
    put_in_order(placement);
    if (placement->stacks && !placement->ordered && !placement->moved && !placement->sized &&
        !placement->reframed && !shows_or_hides(placement)) {
        placement->live = false;
        return;
    }

    RECT from = window->window;

    placement->client_from = window->client;
    take_place(window, placement);
    if (places_anew(placement) || placement->reframed) {
        user32_saved_bits_placed(window, from);
    }
    if (raises) {
        gui_window_raise(windows, window);
    } else if (lowers) {
        gui_window_lower(windows, window);
    }
    if (shows_or_hides(placement)) {
        window->visible = placement->kind == PlaceShow;
    }
}

/* The pixels a window keeps, copied to where they go. */
static void copy_kept(uint32_t kept, int32_t dx, int32_t dy)
{
    const GuiRgn *rgn = user32_region(kept);

    if (dx == 0 && dy == 0) {
        return;
    }
    for (uint32_t index = 0; index < rgn->count; index++) {
        carried[index].source = gui_rect_offset(rgn->rects[index], -dx, -dy);
        carried[index].target = rgn->rects[index];
    }
    copy_carried(rgn->count, dx, dy);
}

static bool takes_part(const Placement *placement)
{
    return placement->live && (placement->flags & SWP_NOREDRAW) == 0U;
}

static bool may_carry(const GuiWindow *window, const Placement *placement)
{
    if ((placement->flags & SWP_NOCOPYBITS) != 0U) {
        return false;
    }
    /* What shows through a transparent window belongs to others and does not move with it. */
    if ((window->ex_style & WS_EX_TRANSPARENT) != 0U) {
        return false;
    }
    if (user32_owes_whole(window)) {
        return false;
    }
    if (placement->sized || placement->reframed) {
        return !class_redraws(window, placement->client_from);
    }

    return true;
}

static bool limit_to_rect(uint32_t region, RECT rect)
{
    uint32_t limit = user32_region_new();
    bool done = user32_region_set_rect(limit, rect) &&
                user32_region_combine(region, region, limit, GUI_RGN_AND);

    user32_region_free(limit);

    return done;
}

static bool drop_waiting(uint32_t region, const GuiWindow *window)
{
    uint32_t waiting = user32_update_copy(window);

    if (waiting == 0U) {
        return false;
    }
    user32_region_offset(waiting, window->client.left, window->client.top);
    bool done = user32_region_combine(region, region, waiting, GUI_RGN_DIFF);

    user32_region_free(waiting);

    return done;
}

/* Fills an empty region with the pixels that are still right, in their new place. */
static bool find_kept(uint32_t kept, const GuiWindow *window, const Placement *placement,
                      uint32_t now, uint32_t carried)
{
    int32_t dx = window->client.left - placement->client_from.left;
    int32_t dy = window->client.top - placement->client_from.top;

    /* Earlier copies have overwritten these places, so this is done where the pixels come from. */
    if (!user32_region_combine(kept, placement->before, carried, GUI_RGN_DIFF)) {
        return false;
    }
    user32_region_offset(kept, dx, dy);
    if (!user32_region_combine(kept, kept, now, GUI_RGN_AND)) {
        return false;
    }
    if (placement->sized || placement->reframed) {
        RECT moved = gui_rect_offset(placement->client_from, dx, dy);

        if (!limit_to_rect(kept, gui_rect_intersect(moved, window->client))) {
            return false;
        }
    }
    if (!drop_waiting(kept, window) || !holds_some(kept)) {
        return false;
    }
    const GuiRgn *pieces = user32_region(kept);

    return pieces != NULL && pieces->count <= CARRIED_PIECES;
}

/* Answers whether the window carried any pixels; those are added to the carried region. */
static bool carry_pixels(const GuiWindow *window, const Placement *placement, uint32_t now,
                         uint32_t carried)
{
    if (placement->before == 0U || now == 0U || !may_carry(window, placement)) {
        return false;
    }
    uint32_t kept = user32_region_new();
    /* Noted before the copy: a copy that later windows did not know of would spoil theirs. */
    bool carries = find_kept(kept, window, placement, now, carried) &&
                   user32_region_combine(carried, carried, kept, GUI_RGN_OR);

    if (carries) {
        copy_kept(kept, window->client.left - placement->client_from.left,
                  window->client.top - placement->client_from.top);
    }
    user32_region_free(kept);

    return carries;
}

/* Takes both regions over and gives back one that holds them together. */
static uint32_t join_regions(uint32_t first, uint32_t second)
{
    if (first == 0U) {
        return second;
    }
    if (second != 0U) {
        (void) user32_region_combine(first, first, second, GUI_RGN_OR);
        user32_region_free(second);
    }

    return first;
}

/* Takes over what a window showed before and shows now, and gives back what one alone holds. */
static uint32_t changed_between(uint32_t before, uint32_t now)
{
    uint32_t both = user32_region_new();
    bool same = user32_region_combine(both, before, now, GUI_RGN_AND);
    uint32_t changed = join_regions(before, now);

    if (same) {
        (void) user32_region_combine(changed, changed, both, GUI_RGN_DIFF);
    }
    user32_region_free(both);

    return changed;
}

/* Leaves in placement->before what is to be drawn because of this window, or 0. */
static void carry_or_owe(const GuiCall *call, Placement *placement, uint32_t carried)
{
    GuiWindow *window = user32_window(placement->hwnd);
    uint32_t now = window != NULL ? shown_part(window) : 0U;
    bool stays = placement->stacks && !placement->moved && !placement->sized &&
                 !placement->reframed && !shows_or_hides(placement);
    bool stale = !stays && holds_some(now) && !carry_pixels(window, placement, now, carried);

    if (stays && placement->before != 0U && now != 0U) {
        placement->before = changed_between(placement->before, now);
    } else {
        placement->before = join_regions(placement->before, now);
    }
    /* If this fails the part stays too large, which costs some drawing but leaves nothing wrong. */
    (void) user32_region_combine(placement->before, placement->before, carried, GUI_RGN_DIFF);
    if (!holds_some(placement->before)) {
        user32_region_free(placement->before);
        placement->before = 0U;
    } else if (stale) {
        user32_owe_whole(call, window);
    }
}

/* Whether one that says where its window goes in the order has changed that, or its place. */
static bool went_elsewhere(const Placement *placement)
{
    return placement->stacks && (placement->ordered || (placement->made && placement->live));
}

/*
 * What the placements changed on the screen is drawn: by their parent and its
 * children, or, where no parent clips them, by the windows there (@p repairs).
 */
static void settle_screen(const GuiCall *call, uint32_t parent_hwnd, Placement *placements,
                          uint32_t count, User32Repairs *repairs)
{
    uint32_t carried = user32_region_new();
    bool top_level = false;

    for (uint32_t i = 0U; i < count; i++) {
        const GuiWindow *window = user32_window(placements[i].hwnd);

        top_level = top_level || (window != NULL && window->parent == 0);
        if (takes_part(&placements[i]) && (parent_hwnd != 0 || went_elsewhere(&placements[i]))) {
            carry_or_owe(call, &placements[i], carried);
        }
    }
    user32_region_free(carried);
    uint32_t damage = 0U;

    /* Placements that take no part hold 0 here, so they need not be told apart. */
    for (uint32_t i = 0U; i < count; i++) {
        damage = join_regions(damage, placements[i].before);
        placements[i].before = 0U;
    }
    GuiWindow *parent = user32_window(parent_hwnd);

    if (parent != NULL && holds_some(damage)) {
        user32_share_out(call, parent, damage);
    } else if (parent_hwnd == 0 && holds_some(damage)) {
        /* They keep the region. */
        if (top_level) {
            user32_uncover_ordered_into(call, damage, repairs);
        } else {
            user32_uncover_region_into(call, damage, 0, repairs);
        }
        return;
    }
    user32_region_free(damage);
}

static void tell_activated(const GuiCall *call, const Placement *placements, uint32_t count)
{
    for (uint32_t i = 0U; i < count; i++) {
        if ((placements[i].flags & SWP_NOACTIVATE) != 0U) {
            continue;
        }
        uint32_t hwnd = placements[i].hwnd;
        const GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            if (styled_child(window)) {
                (void) user32_send(call, hwnd, WM_CHILDACTIVATE, 0U, 0U, NULL);
            }
            return;
        }
    }
}

/*
 * The children all jump to their new places in one step, and pictures that are
 * still good move along with them (Q40MDI and Q41MDIB throughout; Q32SBAR,
 * Q48CCA). The first one that may be activated hears WM_CHILDACTIVATE when all
 * are in place, and only then are the spoiled or uncovered parts painted, before
 * the call returns. Answers whether any was placed.
 */
static bool place_clipped(const GuiCall *call, uint32_t parent_hwnd, Placement *placements,
                          uint32_t count)
{
    bool made = false;
    bool draws = false;

    for (uint32_t i = 0U; i < count; i++) {
        placements[i].before = 0U;
        settle_move(&placements[i]);
        /* Whether one goes elsewhere in the order is seen as it is put there. */
        placements[i].live = placements[i].live || placements[i].stacks;
    }
    /* Each placement can cover or uncover the others, so all are looked at before the first. */
    for (uint32_t i = 0U; i < count; i++) {
        if (takes_part(&placements[i])) {
            const GuiWindow *window = user32_window(placements[i].hwnd);

            if (window != NULL) {
                placements[i].before = shown_part(window);
            }
        }
    }
    for (uint32_t i = 0U; i < count; i++) {
        if (placements[i].live) {
            put_in_place(&placements[i]);
        }
        if (placements[i].live) {
            made = true;
            draws = draws || takes_part(&placements[i]);
        } else {
            user32_region_free(placements[i].before);
            placements[i].before = 0U;
        }
    }
    if (draws) {
        settle_screen(call, parent_hwnd, placements, count, NULL);
    }
    tell_activated(call, placements, count);
    /* The program may have destroyed the parent while it was told. */
    if (draws && user32_window(parent_hwnd) != NULL) {
        user32_paint_now(call, parent_hwnd);
    }

    return made;
}

/* The parent a batch's windows sit in, when it clips its children; 0 for any other. */
static uint32_t clipping_parent(const Placement *placements, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++) {
        const GuiWindow *window = user32_window(placements[index].hwnd);
        const GuiWindow *parent = window != NULL ? user32_window(window->parent) : NULL;

        if (window != NULL) {
            return parent != NULL && (parent->style & WS_CLIPCHILDREN) != 0 ? parent->hwnd : 0;
        }
    }

    return 0;
}

/* A child just made visible under a parent that clips it, drawn as a placement draws it. */
static void draw_shown_clipped(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t parent = window->parent;
    Placement shown = {.hwnd = hwnd,
                       .kind = PlaceShow,
                       .flags =
                           SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW,
                       .live = true};

    (void) place_clipped(call, parent, &shown, 1);
}

/*
 * The placements that say where their windows go in the order, made in one go:
 * a family goes along as one piece, and nothing shows for a moment that the
 * next of them covers again. What another window shows then than did before is
 * that one's to draw, from the top down (Q121POS). A top-level window is moved
 * and sized in the same step; a child in a parent that does not clip it, and
 * one that is shown, only changes its place in the order here. One that is
 * hidden is so before anything moves.
 */
static void make_stacked(const GuiCall *call, Placement *placements, uint32_t count,
                         User32Repairs *repairs)
{
    bool any = false;
    bool top_level = false;

    for (uint32_t index = 0; index < count; index++) {
        Placement *placement = &placements[index];
        const GuiWindow *window = user32_window(placement->hwnd);

        placement->before = 0U;
        if (placement->stacks && placement->kind == PlaceHide && window != NULL) {
            make_hidden(call, placement, repairs);
            placement->made = true;
        }
        if (placement->stacks && window != NULL) {
            any = true;
            top_level = window->parent == 0;
            settle_move(placement);
            placement->before = shown_part(window);
            placement->client_from = window->client;
        }
    }
    if (!any) {
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        Placement *placement = &placements[index];

        if (placement->stacks && top_level && !shows_or_hides(placement)) {
            placement->live = true;
            put_in_place(placement);
            placement->made = true;
        } else {
            put_in_order(placement);
            placement->live = placement->live || placement->ordered;
        }
        /* What one shows that lies where it did has changed only as another went over it or off. */
        if (!went_elsewhere(placement)) {
            user32_region_free(placement->before);
            placement->before = 0U;
        }
    }
    settle_screen(call, 0, placements, count, repairs);
}

/*
 * The placements made in their phases. The first that may activate its
 * window does so once all of them are made, before any is told (Q31DLGX,
 * defer_raise) and before anything is drawn (Q41MDIB restoretop, Q95OWN
 * rswr). What is under the pointer may have changed, so it moves over it
 * again (Q15NCWIN, reset).
 */
static void place_all(const GuiCall *call, Placement *placements, uint32_t count, uint32_t activate)
{
    User32Repairs repairs = {.count = 0};
    uint32_t clipper;
    bool made = false;

    for (uint32_t index = 0; index < count; index++) {
        ask_placed(call, &placements[index]);
    }
    clipper = clipping_parent(placements, count);
    if (clipper != 0) {
        made = place_clipped(call, clipper, placements, count);
    }
    for (uint32_t index = 0; index < count && clipper == 0; index++) {
        tell_child_activated(call, &placements[index]);
    }
    if (clipper == 0) {
        make_stacked(call, placements, count, &repairs);
    }
    for (uint32_t index = 0; index < count && clipper == 0; index++) {
        if (!placements[index].made) {
            settle_move(&placements[index]);
        }
    }

    for (uint32_t index = 0; index < count && clipper == 0; index++) {
        Placement *placement = &placements[index];

        if (!placement->live) {
            continue;
        }
        made = true;
        placement->waits = activate != 0;
        if (placement->made) {
            continue;
        }
        if (placement->kind == PlaceMove) {
            make_move(call, placement, &repairs);
        } else if (placement->kind == PlaceRaise) {
            make_raise(call, placement, &repairs);
        } else if (placement->kind == PlaceLower) {
            make_lower(call, placement, &repairs);
        } else if (placement->kind == PlaceShow) {
            make_shown(call, placement, &repairs);
        } else if (placement->kind == PlaceHide) {
            make_hidden(call, placement, &repairs);
        }
    }
    if (activate != 0 && user32_window(activate) != NULL) {
        user32_activate(call, activate, WA_ACTIVE);
    }
    for (uint32_t index = 0; index < count; index++) {
        const Placement *placement = &placements[index];

        if (placement->owes_drawing) {
            draw_placed(call, placement->hwnd, placement->draws_region, placement->draws_erased,
                        placement->draws_later, &repairs);
        }
    }
    user32_repairs_run(call, &repairs);

    for (uint32_t index = 0; index < count; index++) {
        if (placements[index].live) {
            tell_placed(call, &placements[index]);
        }
    }

    if (made) {
        user32_pointer_moved_under();
    }
}

/* Windows 95's own flag on Alt+Esc's two moves (Q84SWCH altesc: 0x4003 and 0x4013). */
#define SWP_CYCLED 0x4000U

/*
 * Alt+Esc's placement (Q84SWCH altesc): @p next raised and @p old put under
 * every window, told it goes after the one at the bottom, both asked before
 * either moves, then @p next activated.
 */
void user32_cycle_windows(const GuiCall *call, uint32_t next, uint32_t old)
{
    const GuiWindow *window = user32_window(old);

    if (window == NULL || user32_window(next) == NULL) {
        return;
    }

    Placement placements[2] = {
        {.hwnd = next, .kind = PlaceRaise, .flags = SWP_NOSIZE | SWP_NOMOVE | SWP_CYCLED},
        {.hwnd = old,
         .kind = PlaceMove,
         .flags = SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_CYCLED,
         .placed = window->window,
         .to_bottom = true},
    };

    place_all(call, placements, 2, next);
}

void user32_cycle_children(const GuiCall *call, uint32_t next, uint32_t old)
{
    const GuiWindow *raised = user32_window(next);
    const GuiWindow *lowered = user32_window(old);

    if (raised == NULL || lowered == NULL) {
        return;
    }

    Placement placements[2] = {
        {.hwnd = next,
         .kind = PlaceMove,
         .flags = SWP_NOSIZE | SWP_NOMOVE,
         .placed = raised->window},
        {.hwnd = old,
         .kind = PlaceMove,
         .flags = SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE,
         .placed = lowered->window,
         .to_bottom = true,
         .under_all = true},
    };

    place_all(call, placements, 2, 0);
}

static void place_window_told(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags,
                              const RECT *told)
{
    Placement placement = {
        .hwnd = hwnd,
        .kind = PlaceMove,
        .flags = flags,
        .placed = placed,
        .told = told != NULL ? *told : (RECT) {0, 0, 0, 0},
        .has_told = told != NULL,
    };

    place_all(call, &placement, 1, 0);
}

/*
 * What SetWindowPos makes of its arguments: a show, a hide, a raise or a
 * lowering with no other change, or a move. Only the top of the order, and
 * its bottom for a window that does not move, are known as places to put a
 * window: any other hWndInsertAfter leaves the order alone (PROVISIONAL). A
 * child goes to the bottom of its siblings as a top-level window does: MFC
 * puts WordPad's view there, under the ruler that overlaps it, whose bottom
 * then covers the view's top edge (run 12's WordPad shots).
 */
static bool placement_of(const GuiWindow *window, DWORD hWndInsertAfter, LONG X, LONG Y, LONG cx,
                         LONG cy, DWORD uFlags, Placement *out)
{
    bool bottom = hWndInsertAfter == HWND_BOTTOM &&
                  (uFlags & (SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER)) == (SWP_NOMOVE | SWP_NOSIZE);
    uint32_t flags = hWndInsertAfter == HWND_TOP || bottom ? uFlags : uFlags | SWP_NOZORDER;
    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);
    bool child = parent != NULL;
    RECT placed = window->window;

    if ((flags & SWP_NOMOVE) == 0) {
        RECT asked = {X, Y, X, Y};

        if (parent != NULL) {
            asked = gui_rect_offset(asked, parent->client.left, parent->client.top);
        }
        placed = gui_rect_offset(placed, asked.left - placed.left, asked.top - placed.top);
    }
    if ((flags & SWP_NOSIZE) == 0) {
        placed.right = placed.left + cx;
        placed.bottom = placed.top + cy;
    }

    bool geometry = (flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE);

    *out = (Placement) {
        .hwnd = window->hwnd,
        .kind = PlaceMove,
        .flags = flags & ~(uint32_t) (SWP_SHOWWINDOW | SWP_HIDEWINDOW),
        .placed = placed,
        .told = {X, Y, X + cx, Y + cy},
        .has_told = true,
        .told_also = window->visible ? flags & SWP_SHOWWINDOW : 0,
    };
    if ((flags & SWP_HIDEWINDOW) != 0 && window->visible) {
        out->kind = PlaceHide;
        out->flags = flags;
    } else if ((flags & SWP_SHOWWINDOW) != 0 && !window->visible) {
        out->kind = PlaceShow;
        out->flags = flags;
    }
    if (shows_or_hides(out)) {
        out->to_bottom = bottom;
        out->under_all = bottom;
    } else if (bottom) {
        out->kind = PlaceLower;
        out->flags = flags;
    } else if (!geometry && (flags & SWP_NOZORDER) == 0 && !child) {
        out->kind = PlaceRaise;
        out->flags = flags;
    }

    /*
     * A window raised without SWP_NOACTIVATE is activated if it is not
     * already, and so is a window without WS_CHILD inside another, moved
     * without changing the order (Q43USER, setparentt: activated inside a
     * placement of 0x05). A top-level window moved so is not (PROVISIONAL).
     */
    return !styled_child(window) && !bottom && (flags & SWP_NOACTIVATE) == 0 &&
           ((flags & SWP_NOZORDER) == 0 || child);
}

/*
 * HWND_TOPMOST puts a window in the topmost band and on its top. A deferred
 * placement asks for it as one of its own does. What the window goes after from
 * there comes back in @p after.
 */
static void join_band(GuiWindow *window, DWORD *after, DWORD flags)
{
    if (window->parent == 0 && (flags & SWP_NOZORDER) == 0 && *after == HWND_TOPMOST) {
        gui_window_set_topmost(&user32_desktop()->windows, window, true);
        *after = HWND_TOP;
    }
}

/* What comes of the window that SetWindowPos is told to put another behind. */
typedef enum
{
    /* No handle and no constant: the call fails, and says no error. */
    StackRefused,
    /* The window itself, or none beside it: the call does nothing, and answers TRUE. */
    StackNothing,
    /* What placement_of() makes of it. */
    StackPlain,
    /* It goes right behind another, with its family. */
    StackBehind
} stack_kind_t;

/* How many windows a top-level one takes along in the order, itself among them wherever it is. */
static uint32_t family_size(const GuiWindow *window)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t count = 0;
    const GuiWindow *other;

    if (window->parent != 0) {
        return 1;
    }
    for (uint32_t depth = 0; (other = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        count += gui_window_grouped(windows, window, other) ? 1U : 0U;
    }

    return count != 0 ? count : 1U;
}

/*
 * Where a window goes in the order, as Windows 95 has it (Q121POS). One that is
 * to be active too goes on top, whatever window is named; one that leaves the
 * topmost band for that goes as if it were not (Q121BND). With SWP_NOOWNERZORDER
 * a window leaves its family where it is, one to be active too: what gathers
 * that is the activation (Q121ALO). A child goes behind a sibling alone, and
 * what is always on top is not for it. With @p in_turn the window is one of
 * several placed together, and one of them goes behind another that is named:
 * they all change the order one after the other then.
 */
static stack_kind_t stack_kind(const GuiWindow *window, DWORD *after, DWORD flags, bool in_turn)
{
    bool child = window->parent != 0;
    bool stays = (flags & (SWP_NOMOVE | SWP_NOSIZE)) == (SWP_NOMOVE | SWP_NOSIZE);
    bool inactive = (flags & SWP_NOACTIVATE) != 0;

    if ((flags & SWP_NOZORDER) != 0) {
        return StackPlain;
    }

    bool has_family = !child && family_size(window) > 1;
    bool leaves_family = has_family && (flags & SWP_NOOWNERZORDER) != 0;
    bool in_order = leaves_family || (inactive && (has_family || in_turn));

    if (*after == HWND_BOTTOM) {
        return !stays || has_family || in_turn ? StackBehind : StackPlain;
    }
    if (*after == HWND_TOPMOST || *after == HWND_NOTOPMOST) {
        if (child) {
            return StackNothing;
        }
        return in_order || (*after == HWND_NOTOPMOST && gui_window_topmost(window)) ? StackBehind
                                                                                    : StackPlain;
    }
    if (*after == HWND_TOP) {
        return in_order ? StackBehind : StackPlain;
    }

    const GuiWindow *other = user32_window(*after);

    if (other == NULL) {
        return StackRefused;
    }
    if (other == window || other->parent != window->parent) {
        return StackNothing;
    }
    if (!child && !inactive) {
        *after = HWND_TOP;
        return in_order ? StackBehind : StackPlain;
    }

    return StackBehind;
}

/* The windows of a family but the one that is asked for are told no more than this. */
#define SWP_GOES_ALONG (SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE)

/*
 * The placements of a window that goes right behind another, and of the family
 * that goes along, each behind the one before it; how many there are, no more
 * than @p room, which is one at least. Not inlined, as what it works in is on
 * the stack of nobody who sends.
 */
__attribute__((noinline)) static uint32_t stack_placements(GuiWindow *window, DWORD after,
                                                           const Placement *own,
                                                           Placement *placements, uint32_t room)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList family;
    const GuiWindow *other = after != HWND_BOTTOM ? user32_window(after) : NULL;
    gui_place_t place = after == HWND_TOP         ? GuiPlaceTop
                        : after == HWND_BOTTOM    ? GuiPlaceBottom
                        : after == HWND_TOPMOST   ? GuiPlaceTopmost
                        : after == HWND_NOTOPMOST ? GuiPlaceNotTopmost
                                                  : GuiPlaceBehind;
    bool apart = (own->flags & SWP_NOOWNERZORDER) != 0;
    uint32_t behind = after;

    if (window->parent != 0 || apart || (after == HWND_BOTTOM && family_size(window) == 1)) {
        if (window->parent == 0) {
            behind = gui_window_place_alone(windows, window, place, other);
        }
        placements[0] = *own;
        /* One that goes to the bottom is told so, and not whom it lies behind then. */
        placements[0].behind = after == HWND_BOTTOM ? after : behind;
        /*
         * Where one that is topmost no longer becomes active by that, its family
         * goes with it after all, as the activation gathers it (Q121ALO).
         */
        if (after == HWND_NOTOPMOST && (own->flags & SWP_NOACTIVATE) == 0 &&
            user32_desktop()->active != window->hwnd) {
            gui_window_set_topmost(windows, window, false);
        }
        return 1;
    }

    behind = gui_window_place(windows, window, place, other, &family);
    uint32_t count = family.count < room ? family.count : room;

    for (uint32_t index = 0; index < count; index++) {
        const GuiWindow *member = gui_window_list_at(windows, &family, index);

        placements[index] = member == window ? *own
                                             : (Placement) {.hwnd = member->hwnd,
                                                            .kind = PlaceBehind,
                                                            .flags = SWP_GOES_ALONG,
                                                            .stacks = true};
        placements[index].behind = behind;
        behind = member->hwnd;
    }

    return count;
}

/*
 * What SetWindowPos and an entry of a deferral make of their arguments, which
 * are the same: placements in @p placements, which has @p room for the window's
 * family, and how many. The first window to be activated goes in @p activate.
 * Nothing of a program's runs here, so a call may count the windows it takes
 * along first, and then have their placements worked out.
 */
__attribute__((noinline)) static uint32_t placements_of(const GuiDeferEntry *asked, bool in_turn,
                                                        Placement *placements, uint32_t room,
                                                        uint32_t *activate)
{
    GuiWindow *window = user32_window(asked->hwnd);
    DWORD after = asked->after;
    stack_kind_t kind =
        window != NULL ? stack_kind(window, &after, asked->flags, in_turn) : StackNothing;
    Placement own;
    bool activates;

    if (room == 0 || (kind != StackPlain && kind != StackBehind)) {
        return 0;
    }
    if (kind == StackPlain) {
        join_band(window, &after, asked->flags);
    }
    activates = placement_of(window, kind == StackBehind ? HWND_TOP : after, asked->x, asked->y,
                             asked->cx, asked->cy, asked->flags, &own);
    if (*activate == 0 && activates && after != HWND_BOTTOM) {
        *activate = asked->hwnd;
    }
    if (kind == StackPlain) {
        placements[0] = own;
        return 1;
    }

    own.stacks = true;
    if (own.kind == PlaceRaise ||
        (own.kind == PlaceMove && !places_anew(&own) && (own.flags & SWP_FRAMECHANGED) == 0)) {
        own.kind = PlaceBehind;
    }

    return stack_placements(window, after, &own, placements, room);
}

/*
 * A window being destroyed is placed until it is told WM_DESTROY: a combo
 * box in a dialog going puts its list up as the activation moves on, which
 * sizes the box (Q33COMBO, destroy: WINDOWPOSCHANGING cd after the dialog
 * was hidden).
 */
BOOL user32_set_window_pos(const GuiCall *call, DWORD hWnd, DWORD hWndInsertAfter, LONG X, LONG Y,
                           LONG cx, LONG cy, DWORD uFlags)
{
    const GuiWindow *window = user32_window(hWnd);
    GuiDeferEntry asked = {hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags};
    DWORD after = hWndInsertAfter;
    uint32_t activate = 0;

    /*
     * Another process's window can be placed when it is a top-level one, as
     * Q57CON moves its console's window: its thread is not called into, so
     * it cannot change where it goes, and hears where it went by notices
     * (PROVISIONAL: Windows 95 sends it what it would send its own thread).
     */
    if (window == NULL || window->destroy_told ||
        (window->owner_tid != call->context.tid && window->parent != 0)) {
        return FALSE;
    }

    stack_kind_t kind = stack_kind(window, &after, uFlags, false);

    if (kind == StackRefused || kind == StackNothing) {
        return kind == StackNothing;
    }

    uint32_t room = kind == StackPlain ? 1U : family_size(window);

    if (room == 1U) {
        Placement placement;

        if (placements_of(&asked, false, &placement, room, &activate) == 0) {
            return FALSE;
        }
        place_all(call, &placement, 1, activate);
        return TRUE;
    }

    Placement *placements = user32_room_take(room * (uint32_t) sizeof(Placement));

    if (placements == NULL) {
        return FALSE;
    }

    uint32_t count = placements_of(&asked, false, placements, room, &activate);

    place_all(call, placements, count, activate);
    user32_room_give(placements);

    return TRUE;
}

/*
 * EndDeferWindowPos's placements, worked out as SetWindowPos's: the windows
 * must share a parent, or the deferral answers TRUE having done nothing
 * (Q31DLGX, defer_mixed).
 */
void user32_place_deferred(const GuiCall *call, const GuiDeferEntry *entries, uint32_t count)
{
    uint32_t room = 0;
    uint32_t activate = 0;
    uint32_t parent = 0;
    uint32_t placed = 0;
    bool in_turn = false;

    if (count > GUI_DEFER_ENTRIES) {
        count = GUI_DEFER_ENTRIES;
    }
    for (uint32_t index = 0; index < count; index++) {
        const GuiWindow *window = user32_window(entries[index].hwnd);

        if (window == NULL || window->owner_tid != call->context.tid || window->destroying ||
            (index != 0 && window->parent != parent)) {
            return;
        }
        parent = window->parent;
        room += family_size(window);
        in_turn = in_turn || ((entries[index].flags & SWP_NOZORDER) == 0 &&
                              user32_window(entries[index].after) != NULL);
    }

    Placement *placements = user32_room_take(room * (uint32_t) sizeof(Placement));

    if (placements == NULL) {
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        placed +=
            placements_of(&entries[index], in_turn, &placements[placed], room - placed, &activate);
    }
    place_all(call, placements, placed, activate);
    user32_room_give(placements);
}

/* Windows 95 sends it at a change of the screen's mode; VC2's headers predate it. */
#define WM_DISPLAYCHANGE 0x007EU
#define WM_QUERYNEWPALETTE 0x030FU

/* As many of a thread's windows as are placed together; any more follow in their turn. */
#define HANDED_TOGETHER 8U

/* How a window is shown, as a placement handed to its thread keeps it. */
#define SHOWN_STATES (WS_MINIMIZE | WS_MAXIMIZE)

/* The first window of the caller's, from the top, that something waits for. */
static GuiWindow *next_handed(const GuiCall *call)
{
    for (uint32_t depth = 0;; depth++) {
        GuiWindow *window = gui_window_at_depth(&user32_desktop()->windows, depth);

        if (window == NULL || (window->owner_tid == call->context.tid &&
                               (window->handed.waits || window->handed.command != 0))) {
            return window;
        }
    }
}

/*
 * Where a maximized window of the caller's goes in the work area there is
 * now: its program says so, as when it was maximized. False when the window
 * went meanwhile.
 */
static bool ask_maximized(const GuiCall *call, uint32_t hwnd, RECT *placed_out)
{
    MINMAXINFO limits = user32_min_max_info(call, hwnd);
    const GuiWindow *window = user32_window(hwnd);
    RECT asked = {limits.ptMaxPosition.x, limits.ptMaxPosition.y,
                  limits.ptMaxPosition.x + limits.ptMaxSize.x,
                  limits.ptMaxPosition.y + limits.ptMaxSize.y};

    if (window == NULL || window->destroy_told) {
        return false;
    }
    *placed_out = gui_screen_maximized(asked, user32_desktop()->work_area,
                                       (window->style & WS_CAPTION) == WS_CAPTION);

    return true;
}

bool user32_do_handed(const GuiCall *call)
{
    Placement placements[HANDED_TOGETHER];
    uint32_t count = 0;
    bool some = false;
    GuiWindow *window;

    while (count < HANDED_TOGETHER && (window = next_handed(call)) != NULL) {
        uint32_t hwnd = window->hwnd;
        GuiHanded handed = window->handed;
        /* A window goes to its new place before it is minimized, to open there again. */
        bool then_minimized = handed.waits && handed.command == SW_SHOWMINNOACTIVE + 1U;

        some = true;
        window->handed.waits = false;
        window->handed.command = then_minimized ? handed.command : 0;
        if (handed.command != 0 && !then_minimized) {
            (void) user32_show_command(call, hwnd, (LONG) (handed.command - 1U));
            window = user32_window(hwnd);
        }
        if (!handed.waits || window == NULL || (window->style & SHOWN_STATES) != handed.shown ||
            (handed.asked && !ask_maximized(call, hwnd, &handed.placed))) {
            continue;
        }

        window = user32_window(hwnd);
        if ((handed.flags & SWP_NOSIZE) != 0) {
            handed.placed.right = handed.placed.left + window->window.right - window->window.left;
            handed.placed.bottom = handed.placed.top + window->window.bottom - window->window.top;
        }
        if ((window->style & WS_MAXIMIZE) != 0) {
            window->maximized_at = (POINT) {handed.placed.left, handed.placed.top};
        }
        if ((window->style & WS_MINIMIZE) != 0) {
            window->minimized_at = (POINT) {handed.placed.left, handed.placed.top};
        }
        placements[count++] = (Placement) {
            .hwnd = hwnd,
            .kind = PlaceMove,
            .flags = handed.flags,
            .placed = handed.placed,
            .told = handed.placed,
            .has_told = true,
        };
        if (then_minimized) {
            break;
        }
    }
    if (count != 0) {
        place_all(call, placements, count, 0);
    }

    return some;
}

static bool is_as_large_as(RECT rect, RECT area)
{
    return rect.right - rect.left >= area.right - area.left &&
           rect.bottom - rect.top >= area.bottom - area.top;
}

static RECT current_place(const GuiWindow *window)
{
    /* The window's thread may lag behind, and a second change must build on the first. */
    if (window->handed.waits && window->handed.shown == (window->style & SHOWN_STATES)) {
        return window->handed.placed;
    }

    return window->window;
}

static bool prepare_placement(const GuiWindow *window, RECT from, RECT to, GuiHanded *handed)
{
    RECT place = current_place(window);

    /* A shell hides minimized windows outside the screen, and they must not be pulled back in. */
    if (gui_rect_is_empty(gui_rect_intersect(place, from))) {
        return false;
    }

    bool is_maximized = (window->style & WS_MAXIMIZE) != 0U;

    *handed = (GuiHanded) {.command = window->handed.command,
                           .waits = false,
                           .asked = is_maximized && is_as_large_as(place, from),
                           .shown = window->style & SHOWN_STATES,
                           .flags = SWP_NOZORDER | SWP_NOACTIVATE,
                           .placed = gui_screen_replace(place, from, to)};

    return true;
}

/*
 * When the screen changes its size, an open window stays in the same part of it
 * and within reach, and one that filled the screen fills it again. A window
 * hidden off the screen stays hidden (Q105SWCH). Tool windows never get here,
 * as their programs place them (PROVISIONAL).
 */
static void follow_work_area(GuiWindow *window, RECT from, RECT to)
{
    const POINT unknown = {-1, -1};
    GuiHanded handed;
    bool has_placement = prepare_placement(window, from, to, &handed);

    window->restored = gui_screen_replace(window->restored, from, to);
    if ((window->style & WS_MAXIMIZE) == 0U) {
        window->maximized_at = unknown;
    }
    if ((window->style & WS_MINIMIZE) == 0U) {
        window->minimized_at = unknown;
    }

    if (has_placement) {
        user32_hand_placement(window, &handed);
    }
}

static uint32_t screen_told[GUI_WINDOW_CAPACITY];

/*
 * The window system after the desktop went to a surface of another size
 * (ADR-405; V1, Q105SWCH), inside ChangeDisplaySettingsA's call:
 * - the screen and the work area follow it, the work area keeping its
 *   insets (0,0,640,452 becomes 0,0,800,572);
 * - unless the change is for one full-screen program alone, every top-level
 *   window is placed again (follow_work_area), the caller's own now and
 *   another thread's by that thread (ADR-728), with SWP_NOZORDER |
 *   SWP_NOACTIVATE;
 * - the pointer goes to the new screen's middle, and the whole screen is
 *   drawn again, every window from its own paint;
 * - last, every top-level window is told WM_DISPLAYCHANGE, the depth and the
 *   new size, the minimized too, in the stacking order; another thread's by a
 *   notice (ADR-202), after its own placement.
 * At 256 colours the active window is asked for its palette after that, as a
 * program's own change to such a mode has it (Q122PAL).
 */
void user32_screen_changed(const GuiCall *call, RECT old_screen, bool windows_follow)
{
    User32Desktop *state = user32_desktop();
    const GfxSurface *surface = user32_surface();

    if (surface == NULL) {
        return;
    }

    RECT old_work = state->work_area;
    int32_t width = (int32_t) surface->width;
    int32_t height = (int32_t) surface->height;

    gui_screen_set(width, height);

    RECT screen = gui_screen_rect();
    RECT work = {old_work.left, old_work.top, width - (old_screen.right - old_work.right),
                 height - (old_screen.bottom - old_work.bottom)};

    if (work.right <= work.left || work.bottom <= work.top) {
        work = screen;
    }
    state->work_area = work;

    uint32_t told = 0;

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *window = gui_window_at_depth(&state->windows, depth);

        if (window == NULL || told == GUI_WINDOW_CAPACITY) {
            break;
        }
        if (window->destroy_told) {
            continue;
        }
        screen_told[told++] = window->hwnd;
        if (windows_follow && (window->ex_style & WS_EX_TOOLWINDOW) == 0) {
            follow_work_area(window, old_work, work);
        }
    }
    while (user32_do_handed(call)) {
    }

    user32_paint_desktop(screen);
    user32_redraw_every_window(screen, true);
    display_damage(0, 0, width, height);
    /* Over what is drawn now: the bracket's end shows the pointer drawn here. */
    user32_set_pointer(width / 2, height / 2);

    uint32_t size = ((uint32_t) height << 16) | ((uint32_t) width & 0xFFFFU);

    for (uint32_t index = 0; index < told; index++) {
        const GuiWindow *window = user32_window(screen_told[index]);

        if (window == NULL || window->destroy_told) {
            continue;
        }
        if (window->owner_tid == call->context.tid) {
            (void) user32_send(call, screen_told[index], WM_DISPLAYCHANGE, display_reported_bits(),
                               size, NULL);
        } else {
            user32_notify(window, WM_DISPLAYCHANGE, display_reported_bits(), size);
        }
    }

    const GuiWindow *active = user32_window(state->active);

    if (display_reported_bits() == 8U && active != NULL && !active->destroy_told &&
        active->owner_tid == call->context.tid) {
        (void) user32_send(call, active->hwnd, WM_QUERYNEWPALETTE, 0, 0, NULL);
    }
}

#define WM_SYSCOLORCHANGE 0x0015U

/*
 * SetSysColors's end (Q124USR): the caller's own top-level windows hear of it
 * inside the call and another thread's by a notice, as WM_DISPLAYCHANGE goes;
 * then the desktop is drawn and every window owes its paint, frame and all.
 */
void user32_colors_changed(const GuiCall *call)
{
    GuiWindows *windows = &user32_desktop()->windows;
    RECT screen = gui_screen_rect();
    GuiWindowList list;

    user32_broadcast_windows(&list, true);
    for (uint32_t index = 0; index < list.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &list, index);

        if (window == NULL) {
            continue;
        }
        if (window->owner_tid == call->context.tid) {
            (void) user32_send(call, window->hwnd, WM_SYSCOLORCHANGE, 0, 0, NULL);
        } else {
            user32_notify(window, WM_SYSCOLORCHANGE, 0, 0);
        }
    }

    user32_paint_desktop(screen);
    user32_redraw_every_window(screen, true);
}

/*
 * SetParent: the window is hidden, moved to its new family, placed where it
 * was in its old parent's client but in the new one's, and shown again if it
 * was shown (Q43USER: setparent, setparent0, setparentt). One that goes to
 * the desktop gains WS_CLIPSIBLINGS (setparent0: 0x54000000). The answer is
 * the old parent, the desktop for a top-level window. A window not of the
 * caller's, a parent that is no window, or one that would make a cycle,
 * answers NULL and changes nothing (PROVISIONAL).
 */
DWORD WINAPI u32_SetParent(DWORD hWndChild, DWORD hWndNewParent)
{
    GuiCall call;
    DWORD old = 0;

    gui_gateway_enter(&call, GuiOpSetParent);

    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(hWndChild);
    bool to_desktop = hWndNewParent == 0 || hWndNewParent == USER32_DESKTOP_WINDOW;
    const GuiWindow *parent = to_desktop ? NULL : user32_window(hWndNewParent);
    bool cycle = false;

    for (const GuiWindow *above = parent; window != NULL && above != NULL;
         above = gui_window_parent(windows, above)) {
        cycle = cycle || above == window;
    }

    if (window != NULL && window->owner_pid == call.context.pid && (to_desktop || parent != NULL) &&
        !cycle) {
        RECT where = as_placed(window, window->window);
        bool was_visible = window->visible;
        uint32_t parent_hwnd = to_desktop ? 0 : hWndNewParent;

        old = window->parent != 0 ? window->parent : USER32_DESKTOP_WINDOW;
        if (was_visible) {
            hide(&call, hWndChild);
        }

        window = user32_window(hWndChild);
        parent = user32_window(parent_hwnd);
        if (window != NULL && (to_desktop || parent != NULL) &&
            gui_window_set_parent(windows, window, parent)) {
            if (to_desktop) {
                window->style |= WS_CLIPSIBLINGS;
            }
            (void) user32_set_window_pos(&call, hWndChild, 0, where.left, where.top, 0, 0,
                                         SWP_NOSIZE | SWP_NOZORDER);
            window = user32_window(hWndChild);
            if (window != NULL && was_visible && !window->visible) {
                show(&call, hWndChild);
            }
        }
    }

    gui_gateway_leave(&call);

    return old;
}

BOOL WINAPI u32_SetWindowPos(DWORD hWnd, DWORD hWndInsertAfter, LONG X, LONG Y, LONG cx, LONG cy,
                             DWORD uFlags)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    BOOL placed = user32_set_window_pos(&call, hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags);

    gui_gateway_leave(&call);

    return placed;
}

/*
 * The answer is the state before: WS_DISABLED's byte, 8, if it was disabled
 * (Q19DRAW). Disabling a window cancels any mode it is in, then tells it
 * and takes the capture back from it; enabling it only tells it. A disabled child lets the pointer
 * through to its parent, and a disabled top-level window gets none (input.c).
 * Another program's window is disabled as one's own (Q121BGT), and told by
 * notices (PROVISIONAL: Windows 95 waits until it has answered).
 */
bool user32_enable_window(const GuiCall *call, uint32_t hwnd, bool enable)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    User32Desktop *state = user32_desktop();
    bool was_disabled = (window->style & WS_DISABLED) != 0;

    if (!enable) {
        /*
         * Disabling again cancels any mode again, and tells nothing more
         * (Q19DRAW); the focus leaves a window as it is disabled (Q21MBOX),
         * but not a control of it: the Open box's list keeps it while
         * SHELL32's box asks, and has it again after (99K:198-228).
         */
        user32_tell(call, hwnd, WM_CANCELMODE, 0, 0);
        if (!was_disabled && state->focus == hwnd) {
            user32_set_focus(call, 0);
        }
        window = user32_window(hwnd);
        if (window != NULL && !was_disabled) {
            window->style |= WS_DISABLED;
            if (state->capture == hwnd) {
                state->capture = 0;
            }
            user32_tell(call, hwnd, WM_ENABLE, FALSE, 0);
        }
    } else if (was_disabled) {
        window->style &= ~WS_DISABLED;
        user32_tell(call, hwnd, WM_ENABLE, TRUE, 0);
    }

    return was_disabled;
}

BOOL WINAPI u32_EnableWindow(DWORD hWnd, BOOL bEnable)
{
    GuiCall call;
    BOOL was_disabled = FALSE;

    gui_gateway_enter(&call, GuiOpEnableWindow);

    if (user32_enable_window(&call, hWnd, bEnable != FALSE)) {
        was_disabled = (BOOL) (WS_DISABLED >> 24);
    }

    gui_gateway_leave(&call);

    return was_disabled;
}

/* What FlashWindow answers when the caption was drawn active. */
#define FLASH_FRAME_ON 64

/*
 * Q53GAME flash: inverting sends the window WM_NCACTIVATE for the look its
 * caption does not have, and not inverting sends the one its activation
 * calls for; the answer is 64 when the caption was drawn active before the
 * call, else 0. No timer flashes it again.
 */
BOOL WINAPI u32_FlashWindow(DWORD hWnd, BOOL bInvert)
{
    GuiCall call;
    BOOL was_on = FALSE;

    gui_gateway_enter(&call, GuiOpSendMessage);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid) {
        bool active = window->active;
        bool wanted = bInvert ? !active : user32_desktop()->active == hWnd;
        uint32_t ignored;

        was_on = active ? FLASH_FRAME_ON : FALSE;
        user32_send(&call, hWnd, WM_NCACTIVATE, wanted ? TRUE : FALSE, 0, &ignored);
    }

    gui_gateway_leave(&call);

    return was_on;
}

void user32_place_window(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags)
{
    place_window_told(call, hwnd, placed, flags, NULL);
}

void user32_place_window_low(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags)
{
    Placement placement = {
        .hwnd = hwnd,
        .kind = PlaceMove,
        .flags = flags,
        .placed = placed,
        .to_bottom = true,
    };

    place_all(call, &placement, 1, 0);
}

void user32_place_window_active(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags)
{
    Placement placement = {
        .hwnd = hwnd,
        .kind = PlaceMove,
        .flags = flags,
        .placed = placed,
    };

    place_all(call, &placement, 1, hwnd);
}

void user32_place_window_shown(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags)
{
    Placement placement = {
        .hwnd = hwnd,
        .kind = PlaceShow,
        .flags = flags | SWP_SHOWWINDOW,
        .placed = placed,
    };

    place_all(call, &placement, 1, (flags & SWP_NOACTIVATE) == 0 ? hwnd : 0);
}

void user32_reframe(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    RECT told = {0, 0, 0, 0};

    if (window != NULL) {
        place_window_told(
            call, hwnd, window->window,
            SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED, &told);
    }
}

BOOL WINAPI u32_MoveWindow(DWORD hWnd, LONG X, LONG Y, LONG nWidth, LONG nHeight, BOOL bRepaint)
{
    GuiCall call;
    BOOL moved = FALSE;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid && !window->destroying) {
        const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);
        RECT placed = {X, Y, X + nWidth, Y + nHeight};

        if (parent != NULL) {
            placed = gui_rect_offset(placed, parent->client.left, parent->client.top);
        }
        user32_place_window(&call, hWnd, placed,
                            SWP_MOVED | (bRepaint != FALSE ? 0 : SWP_NOREDRAW));
        moved = TRUE;
    }

    gui_gateway_leave(&call);

    return moved;
}

/*
 * The top window shown that is a thread's, past a menu's window, which stays
 * above the window it serves while the menu is open and hidden once it
 * closes.
 */
static const GuiWindow *top_shown_window(void)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = gui_window_at_depth(windows, 0);

    for (uint32_t depth = 1;
         window != NULL && (!window->visible || window->owner_tid == 0 || is_dropped_list(window) ||
                            user32_is_menu_window(window));
         depth++) {
        window = gui_window_at_depth(windows, depth);
    }

    return window;
}

bool user32_top_window_title(char *out, uint32_t size)
{
    const GuiWindow *window = top_shown_window();

    if (window == NULL || size == 0) {
        return false;
    }

    const char *text = gui_window_text(&user32_desktop()->windows, window);
    size_t length = strlen(text);

    if (length >= size) {
        length = size - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';

    return true;
}

bool user32_top_window_child_text(uint32_t id, char *out, uint32_t size)
{
    const GuiWindow *top = top_shown_window();
    const GuiWindow *child = top != NULL ? user32_window(user32_dialog_item(top->hwnd, id)) : NULL;

    if (child == NULL || size == 0) {
        return false;
    }
    if (user32_memo_text(child->hwnd, out, size)) {
        return true;
    }

    const char *text = gui_window_text(&user32_desktop()->windows, child);
    size_t length = strlen(text);

    if (length >= size) {
        length = size - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';

    return true;
}

bool user32_top_window_child_scroll(uint32_t id, GuiScrollBar bars_out[2])
{
    const GuiWindow *top = top_shown_window();
    const GuiWindow *child = top != NULL ? user32_window(user32_dialog_item(top->hwnd, id)) : NULL;

    if (child == NULL) {
        return false;
    }
    bars_out[0] = child->scroll[0];
    bars_out[1] = child->scroll[1];

    return true;
}

/* Top-level windows on the screen; children come and go with them. */
uint32_t user32_visible_windows(void)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;
    uint32_t visible = 0;

    for (const GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        visible += window->visible && !is_child(window) ? 1U : 0U;
    }

    return visible;
}

/* The caller's own active window; another thread's only while the two are attached (Q113ATT). */
DWORD WINAPI u32_GetActiveWindow(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    User32Desktop *state = user32_desktop();
    DWORD active = shares_input(&call, user32_window(state->active)) ? state->active : 0;

    gui_gateway_leave(&call);

    return active;
}

/*
 * Only a window of the caller's is its capture (Q10CHILD, Q12BUTN), or of a
 * thread it is attached to (PROVISIONAL, as the focus is).
 */
DWORD WINAPI u32_GetCapture(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    User32Desktop *state = user32_desktop();
    DWORD capture = shares_input(&call, user32_window(state->capture)) ? state->capture : 0;

    gui_gateway_leave(&call);

    return capture;
}

/* A child's id; a top-level window's is its menu, which no window has here. */
LONG WINAPI u32_GetDlgCtrlID(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    LONG id = window != NULL ? (LONG) window->id : 0;

    gui_gateway_leave(&call);

    return id;
}

/*
 * Windows 95's desktop window is 0x80 (Q07HANDL). Nothing here takes it as a
 * window yet: it is a name a program can compare and hand back
 * (PROVISIONAL).
 */
DWORD WINAPI u32_GetDesktopWindow(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);
    gui_gateway_leave(&call);

    return USER32_DESKTOP_WINDOW;
}

/*
 * The update region's bounding box in client coordinates, or in the units of
 * the DC the window has for life, and whether there is one. bErase is not
 * acted on: nothing measured asks for the erase it would send (PROVISIONAL).
 */
BOOL WINAPI u32_GetUpdateRect(DWORD hWnd, RECT *lpRect, BOOL bErase)
{
    GuiCall call;
    BOOL result = FALSE;
    RECT update;

    (void) bErase;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        memset(&update, 0, sizeof(update));
        result = gui_update_pending(window) ? TRUE : FALSE;
        if (result) {
            update = window->update;
        }
        /*
         * A frame owed and nothing of the client is a region round the
         * client, whose box cut to the client is all of it (Q30DRAW,
         * rdw_frame_val).
         */
        if (result && gui_rect_is_empty(update) && (window->frame_whole || window->frame_dirty)) {
            update = (RECT) {0, 0, window->client.right - window->client.left,
                             window->client.bottom - window->client.top};
        }
        update = user32_own_dc_units(window, update);
        if (lpRect != NULL && !process_copy_out(lpRect, &update, sizeof(update))) {
            result = FALSE;
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/* A point moved between the window's client area and the screen, either way. */
static BOOL map_point(DWORD hWnd, POINT *lpPoint, int32_t sign)
{
    GuiCall call;
    BOOL result = FALSE;
    POINT point;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && process_copy_in(&point, lpPoint, sizeof(point))) {
        point.x += sign * window->client.left;
        point.y += sign * window->client.top;
        result = process_copy_out(lpPoint, &point, sizeof(point)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return result;
}

BOOL WINAPI u32_ClientToScreen(DWORD hWnd, POINT *lpPoint)
{
    return map_point(hWnd, lpPoint, 1);
}

BOOL WINAPI u32_ScreenToClient(DWORD hWnd, POINT *lpPoint)
{
    return map_point(hWnd, lpPoint, -1);
}

/* A class as it was registered, but with the instance and the name it was asked by. */
static void describe_class(const GuiClass *found, DWORD hInstance, const char *name,
                           WNDCLASSA *description)
{
    memset(description, 0, sizeof(*description));
    description->style = found->style;
    description->lpfnWndProc = found->wndproc;
    description->cbClsExtra = found->class_extra;
    description->cbWndExtra = found->window_extra;
    description->hInstance = hInstance;
    description->hIcon = found->icon;
    description->hCursor = found->cursor;
    description->hbrBackground = found->background;
    description->lpszMenuName = found->menu_name;
    description->lpszClassName = (uint32_t) (uintptr_t) name;
}

/*
 * The class as it was registered, the system's included (Q12BUTN reads
 * BUTTON's to superclass it), as the module hInstance would find it to make a
 * window; but NULL is no module here and finds none of the program's local
 * ones, and the instance told is the one asked with (Q100WORD).
 */
BOOL WINAPI u32_GetClassInfoA(DWORD hInstance, const char *lpClassName, WNDCLASSA *lpWndClass)
{
    GuiCall call;
    BOOL result = FALSE;
    WNDCLASSA description;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiClass *found = user32_find_class(&call, lpClassName, hInstance);

    if (found != NULL) {
        describe_class(found, hInstance, lpClassName, &description);
        result = process_copy_out(lpWndClass, &description, sizeof(description)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * GetClassInfoA's answers and the small icon, which is NULL where the class
 * was given none. What cbSize says is neither looked at nor written, and the
 * answer is the class's atom (Q119USR class).
 */
BOOL WINAPI u32_GetClassInfoExA(DWORD hInstance, const char *lpszClass, WNDCLASSEXA *lpwcx)
{
    GuiCall call;
    BOOL result = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiClass *found = user32_find_class(&call, lpszClass, hInstance);

    if (found != NULL) {
        WNDCLASSA description;
        uint32_t small = found->icon_small_made ? 0 : found->icon_small;
        uint8_t *out = (uint8_t *) lpwcx;

        describe_class(found, hInstance, lpszClass, &description);
        if (process_copy_out(out + offsetof(WNDCLASSEXA, style), &description,
                             sizeof(description)) &&
            process_copy_out(out + offsetof(WNDCLASSEXA, hIconSm), &small, sizeof(small))) {
            result = found->atom;
        }
    }

    gui_gateway_leave(&call);

    return result;
}

#define GWL_WNDPROC (-4)
#define GWL_HINSTANCE (-6)
#define GWL_HWNDPARENT (-8)
#define GWL_ID (-12)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWL_USERDATA (-21)

/*
 * Where a GWL_ index is kept, or one of the window's extra bytes for an index
 * from 0 whose four bytes the class's cbWndExtra holds; NULL for one there is
 * nothing behind. The extra bytes need not be aligned, so they are copied.
 */
static uint8_t *window_long(GuiWindow *window, LONG index)
{
    switch (index) {
    case GWL_WNDPROC:
        return (uint8_t *) &window->wndproc;
    case GWL_HINSTANCE:
        return (uint8_t *) &window->instance;
    case GWL_HWNDPARENT:
        return (uint8_t *) &window->parent;
    case GWL_ID:
        return (uint8_t *) &window->id;
    case GWL_STYLE:
        return (uint8_t *) &window->style;
    case GWL_EXSTYLE:
        return (uint8_t *) &window->ex_style;
    case GWL_USERDATA:
        return (uint8_t *) &window->user_data;
    default:
        if (index >= 0 && (uint32_t) index + sizeof(uint32_t) <= window->extra_size) {
            return &window->extra[index];
        }
        return NULL;
    }
}

uint32_t user32_window_extra(const GuiWindow *window, uint32_t offset)
{
    uint32_t value = 0;

    if (offset + sizeof(value) <= window->extra_size) {
        memcpy(&value, &window->extra[offset], sizeof(value));
    }

    return value;
}

void user32_set_window_extra(GuiWindow *window, uint32_t offset, uint32_t value)
{
    if (offset + sizeof(value) <= window->extra_size) {
        memcpy(&window->extra[offset], &value, sizeof(value));
    }
}

/* Any window's values can be read. */
DWORD WINAPI u32_GetWindowLongA(DWORD hWnd, LONG nIndex)
{
    GuiCall call;
    uint32_t value = 0;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);
    uint8_t *kept = window != NULL ? window_long(window, nIndex) : NULL;

    if (window == NULL) {
        thread_set_last_error(ERROR_INVALID_WINDOW_HANDLE);
    } else if (kept == NULL) {
        thread_set_last_error(ERROR_INVALID_INDEX);
    } else {
        memcpy(&value, kept, sizeof(value));
        /* The style is kept without WS_VISIBLE, which is the window's visibility. */
        if (nIndex == GWL_STYLE && window->visible) {
            value |= WS_VISIBLE;
        }
    }

    gui_gateway_leave(&call);

    return value;
}

/*
 * A style is changed as Windows 95 changes it (Q48CCA, progress: a bar adding
 * WS_EX_STATICEDGE in its WM_CREATE): the window is told before, with the
 * style it has and the one asked for, and told again once that one is in
 * place. A new style written into the structure by WM_STYLECHANGING is the
 * one kept (PROVISIONAL: what Windows 95 does with it is not measured).
 */
static uint32_t set_style(uint32_t hwnd, LONG index, uint32_t value)
{
    GuiCall call;
    uint32_t old = 0;

    gui_gateway_enter(&call, GuiOpWindowStyle);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        thread_set_last_error(ERROR_INVALID_WINDOW_HANDLE);
        gui_gateway_leave(&call);
        return 0;
    }
    if (window->owner_pid != call.context.pid) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        gui_gateway_leave(&call);
        return 0;
    }

    old =
        index == GWL_STYLE ? window->style | (window->visible ? WS_VISIBLE : 0U) : window->ex_style;

    STYLESTRUCT change = {old, value};
    STYLESTRUCT answered;
    uint32_t address = 0;

    if (user32_send_with(&call, hwnd, WM_STYLECHANGING, (uint32_t) index, &change, sizeof(change),
                         &address, NULL) &&
        process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        change.styleNew = answered.styleNew;
    }

    window = user32_window(hwnd);
    if (window != NULL) {
        if (index == GWL_STYLE) {
            /*
             * A top-level window clips its siblings whatever style it is
             * given, as at its creation: a tooltip that sets 0x80800000 reads
             * 0x94800000 back (Q49CCB tip2).
             */
            uint32_t style = change.styleNew & ~WS_VISIBLE;

            window->style = is_child(window) ? style : style | WS_CLIPSIBLINGS;
            /*
             * The silent show (ADR-243): a child that gives itself WS_VISIBLE
             * while it is made is visible from then on, with nothing told,
             * invalidated or drawn, and CreateWindowExA shows it no more.
             * COMCTL32's toolbar does in WM_NCCREATE and its tab control in
             * WM_CREATE, and Windows 95 erases nothing under them (Q49CCB
             * tsmake, Q50CCC tc_make). PROVISIONAL outside its making, and for
             * a top-level window: never measured.
             */
            if (window->creating && (style & WS_CHILD) != 0 &&
                (change.styleNew & WS_VISIBLE) != 0 && !window->visible) {
                window->visible = true;
            }
        } else {
            /*
             * Only SetWindowPos moves a window in or out of the topmost band,
             * as Windows 95 documents (PROVISIONAL: never measured).
             */
            window->ex_style =
                (change.styleNew & ~WS_EX_TOPMOST) | (window->ex_style & WS_EX_TOPMOST);
        }
        window->ex_style = gui_frame_ex_style(window->style, window->ex_style);
        user32_send_with(&call, hwnd, WM_STYLECHANGED, (uint32_t) index, &change, sizeof(change),
                         NULL, NULL);
    }

    gui_gateway_leave(&call);

    return old;
}

/*
 * Only the caller's own windows can be changed. A new style keeps the
 * window's visibility, which only ShowWindow and SetWindowPos change here,
 * and a new parent is not taken (both PROVISIONAL). A new procedure is what
 * every message the window gets from then on goes to, which is how a program
 * subclasses a control.
 */
DWORD WINAPI u32_SetWindowLongA(DWORD hWnd, LONG nIndex, DWORD dwNewLong)
{
    GuiCall call;
    uint32_t old = 0;

    if (nIndex == GWL_STYLE || nIndex == GWL_EXSTYLE) {
        return set_style(hWnd, nIndex, dwNewLong);
    }

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);
    uint8_t *kept = window != NULL ? window_long(window, nIndex) : NULL;

    if (window == NULL) {
        thread_set_last_error(ERROR_INVALID_WINDOW_HANDLE);
    } else if (window->owner_pid != call.context.pid) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    } else if (kept == NULL) {
        thread_set_last_error(ERROR_INVALID_INDEX);
    } else {
        memcpy(&old, kept, sizeof(old));
        if (nIndex != GWL_HWNDPARENT) {
            memcpy(kept, &dwNewLong, sizeof(dwNewLong));
        }
    }

    gui_gateway_leave(&call);

    return old;
}

#define GWW_HINSTANCE (-6)
#define GWW_HWNDPARENT (-8)
#define GWW_ID (-12)

/*
 * A word from an extra-bytes offset whose two bytes the class's cbWndExtra
 * holds; the negative indices are the low words of the instance, the parent
 * and the identifier, and on Windows 95 those of -4 and -20 too (Q100WORD,
 * neg).
 */
static uint8_t *window_word(GuiWindow *window, LONG index)
{
    switch (index) {
    case GWW_HINSTANCE:
        return (uint8_t *) &window->instance;
    case GWW_HWNDPARENT:
        return (uint8_t *) &window->parent;
    case GWW_ID:
        return (uint8_t *) &window->id;
    default:
        if (index >= 0 && (uint32_t) index + sizeof(uint16_t) <= window->extra_size) {
            return &window->extra[index];
        }
        return NULL;
    }
}

DWORD WINAPI u32_GetWindowWord(DWORD hWnd, LONG nIndex)
{
    GuiCall call;
    uint16_t value = 0;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);
    uint8_t *kept = window != NULL ? window_word(window, nIndex) : NULL;

    if (window == NULL) {
        thread_set_last_error(ERROR_INVALID_WINDOW_HANDLE);
    } else if (kept == NULL) {
        thread_set_last_error(ERROR_INVALID_INDEX);
    } else {
        memcpy(&value, kept, sizeof(value));
    }

    gui_gateway_leave(&call);

    return value;
}

/* SetWindowLongA's rules for a word: the caller's own windows, and no new parent. */
DWORD WINAPI u32_SetWindowWord(DWORD hWnd, LONG nIndex, DWORD wNewWord)
{
    GuiCall call;
    uint16_t old = 0;
    uint16_t word = (uint16_t) wNewWord;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);
    uint8_t *kept = window != NULL ? window_word(window, nIndex) : NULL;

    if (window == NULL) {
        thread_set_last_error(ERROR_INVALID_WINDOW_HANDLE);
    } else if (window->owner_pid != call.context.pid) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    } else if (kept == NULL) {
        thread_set_last_error(ERROR_INVALID_INDEX);
    } else {
        memcpy(&old, kept, sizeof(old));
        if (nIndex != GWW_HWNDPARENT) {
            memcpy(kept, &word, sizeof(word));
        }
    }

    gui_gateway_leave(&call);

    return old;
}

static bool point_in(RECT rect, LONG x, LONG y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/* The flags of ChildWindowFromPointEx; Windows 95 ignores any other bit. */
#define CWP_SKIPINVISIBLE 0x1U
#define CWP_SKIPDISABLED 0x2U
#define CWP_SKIPTRANSPARENT 0x4U

static bool skipped(const GuiWindow *child, DWORD flags)
{
    return ((flags & CWP_SKIPINVISIBLE) != 0 && !child->visible) ||
           ((flags & CWP_SKIPDISABLED) != 0 && (child->style & WS_DISABLED) != 0) ||
           ((flags & CWP_SKIPTRANSPARENT) != 0 && (child->ex_style & WS_EX_TRANSPARENT) != 0);
}

/*
 * The point is in the parent's client coordinates. The parent's own children
 * are looked at from the top down but for those the flags leave out; their
 * children never are. A point in the parent but in no child is the parent, and
 * one outside it is nothing. The last error is kept, no window included
 * (Q119USR, Q124USR).
 */
static uint32_t child_at(DWORD parent_hwnd, LONG x, LONG y, DWORD flags)
{
    GuiCall call;
    uint32_t found = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    GuiWindow *parent = user32_window(parent_hwnd);

    if (parent != NULL) {
        LONG screen_x = parent->client.left + x;
        LONG screen_y = parent->client.top + y;

        if (point_in(parent->window, screen_x, screen_y)) {
            GuiWindows *windows = &user32_desktop()->windows;
            const GuiWindow *child;

            found = parent_hwnd;
            for (uint32_t depth = 0; (child = gui_window_child_at(windows, parent, depth)) != NULL;
                 depth++) {
                if (gui_window_holds(child, screen_x, screen_y) && !skipped(child, flags)) {
                    found = child->hwnd;
                    break;
                }
            }
        }
    }

    gui_gateway_leave(&call);

    return found;
}

DWORD WINAPI u32_ChildWindowFromPoint(DWORD hWndParent, LONG x, LONG y)
{
    return child_at(hWndParent, x, y, 0);
}

DWORD WINAPI u32_ChildWindowFromPointEx(DWORD hWndParent, LONG x, LONG y, DWORD uFlags)
{
    return child_at(hWndParent, x, y, uFlags);
}

/*
 * MFC asks its main window's before each dialog it opens, to own it: a box
 * opened from another box is that one's, and hands the foreground back to it.
 */
DWORD WINAPI u32_GetLastActivePopup(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    uint32_t answer = 0;

    if (window != NULL) {
        /* One destroyed since is its owner's no longer. */
        answer = user32_window(window->last_active) != NULL ? window->last_active : hWnd;
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The top-level window a window belongs to is activated, as a click would
 * activate it. Only the caller's own windows can be (PROVISIONAL: on Windows
 * 95 a program may bring another's forward).
 */
/*
 * What the task switcher calls to bring a window forward: as
 * SetForegroundWindow; not from Alt+Tab, the window in front goes under the
 * others first (Q31DLGX, small_switch and small_switch_n).
 */
#define SWP_SWITCHED_AWAY 0x4013U

void WINAPI u32_SwitchToThisWindow(DWORD hWnd, BOOL fAltTab)
{
    if (fAltTab == FALSE) {
        GuiCall call;

        gui_gateway_enter(&call, GuiOpMoveWindow);

        const GuiWindow *window = user32_window(hWnd);
        uint32_t front = user32_desktop()->active;
        const GuiWindow *in_front = user32_window(front);

        if (window != NULL && window->owner_tid == call.context.tid && in_front != NULL &&
            in_front->owner_tid == call.context.tid &&
            gui_window_root(&user32_desktop()->windows, window)->hwnd != front) {
            (void) user32_set_window_pos(&call, front, HWND_BOTTOM, 0, 0, 0, 0, SWP_SWITCHED_AWAY);
        }

        gui_gateway_leave(&call);
    }
    (void) u32_SetForegroundWindow(hWnd);
}

void user32_focus_activated(const GuiCall *call, uint32_t hwnd)
{
    const User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && state->active == hwnd && window->owner_tid == call->context.tid &&
        (window->style & WS_MINIMIZE) == 0 && !within(hwnd, state->focus)) {
        user32_set_focus(call, hwnd);
    }
}

bool user32_focus_is_settled(const GuiCall *call, uint32_t hwnd)
{
    const User32Desktop *state = user32_desktop();
    uint32_t tid = owner_tid_of(state->active);

    if (tid != 0 && tid != call->context.tid) {
        return true;
    }

    return user32_activated_late(call, hwnd) && focus_within(hwnd, state->focus);
}

BOOL WINAPI u32_SetForegroundWindow(DWORD hWnd)
{
    GuiCall call;
    BOOL activated = FALSE;

    gui_gateway_enter(&call, GuiOpActivate);

    GuiWindow *window = user32_window(hWnd);

    /*
     * Any program's window, as Windows 95 put no lock on the foreground:
     * Q57CON brings its console's window, which another process draws, to
     * the front. That window's thread hears of it by notices (ADR-077).
     */
    if (window != NULL) {
        const GuiWindow *top = gui_window_root(&user32_desktop()->windows, window);

        if (top->hwnd != user32_desktop()->active) {
            uint32_t activated_hwnd = top->hwnd;

            user32_activate(&call, activated_hwnd, WA_ACTIVE);
        }
        activated = TRUE;
    }

    gui_gateway_leave(&call);

    return activated;
}

GuiWindow *user32_system_menu_window(uint32_t popup)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window;
    uint32_t cursor = 0;

    /* A child's too: an MDI child has a close box of its own. */
    while ((window = gui_window_next(&state->windows, &cursor)) != NULL &&
           (window->system_menu == 0 ||
            gui_menu_submenu(&state->menus, window->system_menu, 0) != popup)) {
    }

    return window;
}

void user32_gray_close(GuiWindow *window, bool grayed)
{
    if (window->close_grayed != grayed) {
        window->close_grayed = grayed;
        user32_paint_caption_buttons(window->hwnd);
    }
}

bool user32_lowest_window(const GuiWindow *window)
{
    return !anything_below(&user32_desktop()->windows, window);
}

uint32_t user32_system_popup(GuiWindow *window)
{
    GuiMenus *menus = &user32_desktop()->menus;

    if (window->system_menu == 0 && (window->style & WS_SYSMENU) != 0) {
        window->system_menu = gui_menu_system_create(menus, window->owner_pid,
                                                     (window->ex_style & WS_EX_MDICHILD) != 0);
    }

    return window->system_menu != 0 ? gui_menu_submenu(menus, window->system_menu, 0) : 0;
}

/*
 * The first call makes the window its own copy of the system menu, which
 * later calls answer and the menu loop opens; reverting drops the copy and
 * answers 0, and the next call makes a fresh one (Q27KMENU, revert). A
 * window without WS_SYSMENU is made none, but keeps the one it has: a
 * maximized MDI child's is in its frame's menu bar (Q41MDIB max).
 */
DWORD WINAPI u32_GetSystemMenu(DWORD hWnd, BOOL bRevert)
{
    GuiCall call;
    uint32_t popup = 0;

    gui_gateway_enter(&call, GuiOpMenu);

    User32Desktop *state = user32_desktop();
    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && !bRevert) {
        popup = user32_system_popup(window);
    } else if (window != NULL && (window->style & WS_SYSMENU) != 0) {
        if (window->system_menu != 0) {
            gui_menu_destroy(&state->menus, window->system_menu);
            window->system_menu = 0;
        }
        /*
         * The fresh copy's Close is enabled, and so is the close box from its
         * next paint (PROVISIONAL: no paint after a revert measured): the
         * revert draws nothing, and the grayed box stays on the screen
         * meanwhile (Q27KMENU revert_now and revert_later).
         */
        window->close_grayed = false;
    }

    gui_gateway_leave(&call);

    return popup;
}
