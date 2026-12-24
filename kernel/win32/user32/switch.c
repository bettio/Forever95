/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The switching keys (ADR-218), as run 9's Q84SWCH measured them under
 * Program Manager and Q84HOOK under a taskbar shell: Alt+Tab's box, Alt+Esc
 * and Ctrl+Esc, and a Windows key by itself, which does as Ctrl+Esc does.
 * Each key is acted on where the thread that takes it retrieves it, the active
 * window's, one press at a time: a program that peeks for its messages switches
 * as one that waits for them does, and nothing waits in a loop of its own.
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_keyboard.h"
#include "gui_shell_hook.h"
#include "gui_switch.h"
#include "kernel32.h"
#include "libk.h"
#include "physmap.h"
#include "user32_internal.h"

/* Hidden, as Q84SWCH found it (swpre: st=0x8C800000, ex=0x00000189); shown it adds WS_VISIBLE. */
#define SWITCH_STYLE 0x8C800000U
#define SWITCH_EX_STYLE 0x00000189U

/* A key message's context bit: Alt was down as the key was pressed. */
#define KEY_ALT_DOWN 0x20000000U

#define SWITCH_SAVED_PIXELS ((uint32_t) GUI_SWITCH_WIDTH * (uint32_t) GUI_SWITCH_HEIGHT)

/* What was on the screen under the box, put back as it goes (the class's CS_SAVEBITS). */
static uint32_t *saved_pixels;

static User32Switch *switching(void)
{
    return &user32_desktop()->switching;
}

bool user32_switch_boot(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, SWITCH_SAVED_PIXELS * 4U, PHYS_FRAME_SIZE, &range) !=
        PhysOk) {
        return false;
    }
    saved_pixels = phys_to_virt(range.base);

    return true;
}

/*
 * Alt+Tab's window is made the first time the box comes up, and stays,
 * hidden between uses: Q82MENU's run counted no #32771 above the menu's
 * window, Q92END's, after Q84SWCH had switched, found one there.
 */
static GuiWindow *switch_window(void)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window = gui_window_find(&state->windows, state->windows.switch_window);

    if (window != NULL || state->windows.switch_window != 0) {
        return window;
    }

    window = gui_window_create_switch(&state->windows);

    const GuiClass *switch_class =
        gui_class_find_atom(&state->classes, GUI_CLASS_SYSTEM, USER32_SWITCH_ATOM, 0);

    if (window == NULL) {
        return NULL;
    }
    if (switch_class != NULL) {
        window->class_atom = switch_class->atom;
        window->class_style = switch_class->style;
        window->wndproc = switch_class->wndproc;
        window->instance = switch_class->instance;
    }
    window->style = SWITCH_STYLE;
    window->ex_style = SWITCH_EX_STYLE;

    return window;
}

static bool key_down(uint32_t vk)
{
    return (user32_desktop()->key_state[vk] & GUI_KEY_DOWN) != 0;
}

static const GuiWindow *owner_of(const GuiWindow *window)
{
    return user32_window(window->owner_hwnd);
}

/* A window with WS_EX_APPWINDOW heads its own family, so its owner does not count for it. */
static const GuiWindow *owner_in_family(const GuiWindow *window)
{
    if ((window->ex_style & WS_EX_APPWINDOW) != 0U) {
        return NULL;
    }

    return user32_window(window->owner_hwnd);
}

static const GuiWindow *window_to_activate(const GuiWindow *window)
{
    const GuiWindow *last = user32_window(window->last_active);

    if (last == NULL) {
        return window;
    }

    return last;
}

static bool is_presentable(const GuiWindow *window)
{
    uint32_t kind = window->ex_style & (WS_EX_TOOLWINDOW | WS_EX_APPWINDOW);
    bool is_shown = window->visible || window->hwnd == user32_desktop()->active;

    if (!is_shown || kind == WS_EX_TOOLWINDOW) {
        return false;
    }

    return (window_to_activate(window)->style & WS_DISABLED) == 0U;
}

static bool is_below_tool_window(const GuiWindow *window)
{
    const GuiWindow *above = owner_in_family(window);

    for (; above != NULL; above = owner_in_family(above)) {
        if ((above->ex_style & WS_EX_TOOLWINDOW) != 0U) {
            return true;
        }
    }

    return false;
}

static const GuiWindow *cell_holder(const GuiWindow *window)
{
    const GuiWindow *head = window;

    for (const GuiWindow *up = window; up != NULL; up = owner_in_family(up)) {
        head = up;
    }

    /* This follows every owner, even out of the family: a holder found there leaves
       this window without a cell. */
    for (const GuiWindow *heir = window_to_activate(head); heir != NULL;
         heir = user32_window(heir->owner_hwnd)) {
        if (is_presentable(heir)) {
            return heir;
        }
    }

    return window;
}

/*
 * A program shows up once, as the window the user last worked in, so that
 * switching to it ends in its open box and not in the disabled window behind.
 * Only where no window can stand for the rest does each get a cell. What a tool
 * window owns has none. All of it is PROVISIONAL.
 */
static bool is_offered(const GuiWindow *window)
{
    if (!is_presentable(window) || is_below_tool_window(window)) {
        return false;
    }

    return cell_holder(window)->hwnd == window->hwnd;
}

/*
 * The windows the box lists, minimized ones too, in the stack's order
 * (Q84SWCH, SW01: the console and Program Manager's icon among them). The
 * answer is the active one's place, or -1 when it has none, as while the
 * shell's desktop is active: the window at the top is the next one then.
 */
static int32_t gather(User32Switch *state)
{
    User32Desktop *desktop = user32_desktop();
    const GuiWindow *window;
    int32_t active = -1;

    state->count = 0;
    for (uint32_t depth = 0; state->count < GUI_SWITCH_CELLS &&
                             (window = gui_window_at_depth(&desktop->windows, depth)) != NULL;
         depth++) {
        if (window->parent != 0 || window->owner_pid == GUI_WINDOW_SYSTEM_OWNER ||
            !is_offered(window)) {
            continue;
        }
        if (window->hwnd == desktop->active) {
            active = (int32_t) state->count;
        }
        state->windows[state->count++] = window->hwnd;
    }

    return active;
}

/* A window's picture in the box: its topmost owner's big icon, its class's, or the logo. */
static const GfxIconImage *icon_of(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    while (window != NULL && owner_of(window) != NULL) {
        window = owner_of(window);
    }

    const GuiClass *window_class =
        window != NULL ? gui_class_find_atom(&user32_desktop()->classes, window->owner_pid,
                                             window->class_atom, window->class_instance)
                       : NULL;
    const GfxIconImage *image =
        window != NULL && window->icon_big != 0 ? user32_icon_image(window->icon_big) : NULL;

    if (image == NULL && window_class != NULL && window_class->icon != 0) {
        image = user32_icon_image(window_class->icon);
    }

    return image != NULL ? image : gfx_icon_system(GfxIconWinLogo, 32);
}

static void draw_box(const GuiWindow *box)
{
    User32Switch *state = switching();
    GfxSurface *surface = user32_surface();
    const GfxIconImage *icons[GUI_SWITCH_CELLS];
    const GuiWindow *chosen = user32_window(state->windows[state->chosen]);
    GuiRegion visible;

    if (surface == NULL) {
        return;
    }
    for (uint32_t index = 0; index < state->count; index++) {
        icons[index] = icon_of(state->windows[index]);
    }
    user32_visible(box, box->window, &visible);
    user32_draw_begin(&visible);
    gui_switch_paint(surface, &visible, box->window, icons, state->count, state->chosen,
                     chosen != NULL ? gui_window_text(&user32_desktop()->windows, chosen) : "");
    user32_draw_end();
}

/* The screen under the box, kept as it comes up and put back as it goes. */
static void keep_under(RECT rect, bool restore)
{
    GfxSurface *surface = user32_surface();
    RECT screen;
    GuiRegion area;

    if (surface == NULL || saved_pixels == NULL) {
        return;
    }
    screen = (RECT) {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    RECT kept = gui_rect_intersect(rect, screen);
    uint32_t stride = (uint32_t) GUI_SWITCH_WIDTH;

    gui_region_init(&area, kept);
    user32_draw_begin(&area);
    for (int32_t y = kept.top; y < kept.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);
        uint32_t *copy = &saved_pixels[(uint32_t) (y - kept.top) * stride];

        for (int32_t x = kept.left; x < kept.right; x++) {
            if (restore) {
                row[x] = copy[x - kept.left];
            } else {
                copy[x - kept.left] = row[x];
            }
        }
    }
    user32_draw_end();
}

/* The box comes up on top of everything, never active, the system's still. */
static void open_box(void)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *box = switch_window();
    GfxSurface *surface = user32_surface();

    if (box == NULL) {
        return;
    }

    int32_t width = surface != NULL ? (int32_t) surface->width : gui_screen_width();

    box->window = gui_switch_box(width, state->work_area);
    box->client = box->window;
    box->style = SWITCH_STYLE | WS_VISIBLE;
    box->visible = true;
    gui_window_stack(&state->windows, box, true);
    keep_under(box->window, false);
    draw_box(box);
}

static void close_box(void)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *box = switch_window();

    switching()->open = false;
    if (box == NULL || !box->visible) {
        return;
    }
    gui_window_stack(&state->windows, box, false);
    box->style = SWITCH_STYLE;
    box->visible = false;
    keep_under(box->window, true);
}

/*
 * Tab with Alt down: the first press tells the active window to give up any
 * mode it is in (WM_CANCELMODE) and brings up the box with the window after
 * the active one chosen, or the one before it with Shift; each press after
 * chooses the next, or the one before (Q84SWCH alttab, altshtab). Tab itself
 * is never delivered.
 */
static void tab(const GuiCall *call, bool backwards)
{
    User32Switch *state = switching();
    GuiWindow *box = switch_window();

    state->alt_used = true;
    if (state->open) {
        if (state->count > 1) {
            state->chosen = backwards ? (state->chosen + state->count - 1U) % state->count
                                      : (state->chosen + 1U) % state->count;
        }
        if (box != NULL) {
            draw_box(box);
        }
        return;
    }

    int32_t active_at = gather(state);

    if (state->count == 0) {
        return;
    }

    uint32_t active = user32_desktop()->active;
    const GuiWindow *window = user32_window(active);

    if (window != NULL && window->owner_tid == call->context.tid) {
        user32_send(call, active, WM_CANCELMODE, 0, 0, NULL);
    }
    /* Two rounds more keep the sum above 0: backwards, from no place at all, it starts at -2. */
    state->chosen =
        (uint32_t) (active_at + (backwards ? -1 : 1) + 2 * (int32_t) state->count) % state->count;
    state->open = true;
    open_box();
}

/*
 * Alt+Esc: the active window is told to give up any mode, goes to the
 * bottom, and the window under it, a tool window too, is raised and
 * activated, in one placement (Q84SWCH altesc1-3: WINDOWPOSCHANGING for the
 * next with 0x4003, then the old with 0x4013). A minimized or disabled
 * window is passed over (PROVISIONAL).
 */
static void alt_escape(const GuiCall *call)
{
    User32Desktop *state = user32_desktop();
    uint32_t active = state->active;
    const GuiWindow *window = user32_window(active);

    switching()->alt_used = true;
    if (window == NULL) {
        return;
    }
    if (window->owner_tid == call->context.tid) {
        user32_send(call, active, WM_CANCELMODE, 0, 0, NULL);
    }

    window = user32_window(active);
    if (window == NULL) {
        return;
    }

    uint32_t next = 0;
    const GuiWindow *below;

    for (uint32_t depth = gui_window_depth(&state->windows, window) + 1U;
         (below = gui_window_at_depth(&state->windows, depth)) != NULL; depth++) {
        if (below->visible && below->parent == 0 &&
            (below->style & (WS_MINIMIZE | WS_DISABLED)) == 0 &&
            below->owner_pid != GUI_WINDOW_SYSTEM_OWNER) {
            next = below->hwnd;
            break;
        }
    }
    if (next != 0) {
        user32_cycle_windows(call, next, active);
    }
}

/*
 * What Ctrl+Esc brings up: with minimized windows hidden, the task list
 * registered with RegisterShellHook is posted HSHELL_TASKMAN and nothing
 * starts; with them hidden and no task list, nothing happens; otherwise
 * TASKMAN starts (Q84HOOK 68-77, 102-110; Q84SWCH ctrlesc). HSHELL_TASKMAN's
 * lParam was a window not identified (PROVISIONAL: 0 here).
 */
static void show_task_list(void)
{
    User32Desktop *state = user32_desktop();

    if ((state->minimized_arrange & USER32_ARW_HIDE) != 0) {
        uint32_t task_list = gui_shell_hooks_nth(&state->shell_hooks, GUI_SHELL_TASKMAN, 0);

        if (task_list != 0) {
            (void) user32_post_window(task_list, user32_register_message("SHELLHOOK"),
                                      HSHELL_TASKMAN, 0);
        }
        return;
    }
    (void) k32_start_command("TASKMAN.EXE", NULL, SW_SHOWNORMAL, NULL);
}

/* What a key is to the switching, told from the keys as they are: nothing is done yet. */
typedef enum
{
    SwitchNoKey,
    SwitchTab,
    SwitchCloseBox,
    SwitchAltEscape,
    SwitchControlEscape,
    SwitchWindowsKey,
    SwitchReleaseKept,
    SwitchEscapeUp,
    SwitchAltUp
} switch_key_t;

static bool is_windows_key(uint32_t vk)
{
    return vk == VK_LWIN || vk == VK_RWIN;
}

static switch_key_t key_of(const MSG *message)
{
    const User32Switch *state = switching();
    uint32_t vk = message->wParam;
    bool down = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
    bool alt = (message->lParam & KEY_ALT_DOWN) != 0;
    bool control = key_down(VK_CONTROL);

    /*
     * A system-modal window holds the desktop: no key switches away from it, and
     * each is delivered as any other (ADR-294).
     */
    if (user32_window(user32_desktop()->system_modal) != NULL) {
        return SwitchNoKey;
    }
    if (vk == VK_TAB && down && alt && !control) {
        return SwitchTab;
    }
    if (vk == VK_ESCAPE && down && state->open) {
        return SwitchCloseBox;
    }
    if (vk == VK_ESCAPE && down && alt && !control) {
        return SwitchAltEscape;
    }
    if (vk == VK_ESCAPE && down && control && !alt) {
        return SwitchControlEscape;
    }
    /*
     * A Windows key pressed and released with no other key's press or release in
     * between, its release never delivered (PROVISIONAL).
     */
    if (is_windows_key(vk) && !down && state->windows_key_alone) {
        return SwitchWindowsKey;
    }
    /* Ctrl+Esc's Esc comes up as a system key (Q84SWCH ctrlesc 02). */
    if (vk == VK_ESCAPE && !down && state->escape_up_system) {
        return SwitchEscapeUp;
    }
    /* Tab's and Esc's releases while Alt switches are never delivered (tabesc, altesc1). */
    if ((vk == VK_TAB || vk == VK_ESCAPE) && !down && state->alt_used) {
        return SwitchReleaseKept;
    }

    return vk == VK_MENU && !down && state->alt_used ? SwitchAltUp : SwitchNoKey;
}

/*
 * Alt's release after switching comes to the window it is for as WM_KEYUP,
 * the box going first; the window chosen is activated once that has been
 * delivered (alttab 04-29, tabesc 04).
 */
static void alt_up(const GuiCall *call)
{
    User32Switch *state = switching();
    bool was_open = state->open;

    state->alt_used = false;
    if (was_open) {
        close_box();
        state->activate = state->windows[state->chosen];
        state->activate_tid = call->context.tid;
    }
}

bool user32_switch_look(MSG *message)
{
    switch (key_of(message)) {
    case SwitchNoKey:
        return true;
    case SwitchEscapeUp:
        message->message = WM_SYSKEYUP;
        return true;
    case SwitchAltUp:
        message->message = WM_KEYUP;
        return true;
    case SwitchTab:
    case SwitchCloseBox:
    case SwitchAltEscape:
    case SwitchControlEscape:
    case SwitchWindowsKey:
    case SwitchReleaseKept:
        break;
    }

    return false;
}

void user32_switch_hot_key(void)
{
    switching()->windows_key_alone = false;
}

/*
 * As Ctrl+Esc, Alt+Tab's box gone first, but nothing while a program shows a
 * screen mode of its own (PROVISIONAL).
 */
static void windows_key(void)
{
    if (switching()->open) {
        close_box();
    }
    if (!user32_exclusive_held()) {
        show_task_list();
    }
}

bool user32_switch_key(const GuiCall *call, MSG *message)
{
    switch_key_t key = key_of(message);
    bool delivered = user32_switch_look(message);

    switching()->windows_key_alone =
        is_windows_key(message->wParam) &&
        (message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN);
    switch (key) {
    case SwitchTab:
        tab(call, key_down(VK_SHIFT));
        break;
    case SwitchCloseBox:
        close_box();
        break;
    case SwitchAltEscape:
        alt_escape(call);
        break;
    case SwitchControlEscape:
        switching()->escape_up_system = true;
        show_task_list();
        break;
    case SwitchWindowsKey:
        windows_key();
        break;
    case SwitchEscapeUp:
        switching()->escape_up_system = false;
        break;
    case SwitchAltUp:
        alt_up(call);
        break;
    case SwitchReleaseKept:
    case SwitchNoKey:
        break;
    }

    return delivered;
}

/*
 * The window Alt+Tab chose, activated and raised, restored if it was
 * minimized, by the thread that delivered Alt's release, as it next looks
 * for a message (alttab: after KEYUP's dispatch).
 */
void user32_switch_settle(const GuiCall *call)
{
    User32Switch *state = switching();
    uint32_t chosen = state->activate;

    if (chosen == 0 || state->activate_tid != call->context.tid) {
        return;
    }
    state->activate = 0;
    state->activate_tid = 0;

    const GuiWindow *window = user32_window(chosen);

    if (window == NULL) {
        return;
    }
    if ((window->style & WS_MINIMIZE) != 0) {
        user32_restore_window(call, chosen);
    } else if (user32_desktop()->active != chosen) {
        user32_activate(call, chosen, WA_ACTIVE);
    }
}

void user32_switch_forget(uint32_t hwnd)
{
    User32Switch *state = switching();

    for (uint32_t index = 0; index < state->count; index++) {
        if (state->windows[index] == hwnd) {
            state->windows[index] = 0;
        }
    }
    if (state->activate == hwnd) {
        state->activate = 0;
    }
}
