/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "system_sounds.h"
#include "user32_internal.h"

/* MessageBeep's default sound. */
#define MB_OK 0U

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

/*
 * A program's text as the window's (Q102WTXT): kept whole up to
 * GUI_WINDOW_TEXT_MOST characters, and left empty past them or when there is
 * no room for it, the call succeeding either way. A single-line edit keeps
 * GUI_EDIT_TEXT_MOST and cuts a longer text to them.
 */
static void copy_title(GuiWindow *window, uint32_t address)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const char *text = (const char *) (uintptr_t) address;
    uint32_t most = window->text_cut ? GUI_EDIT_TEXT_MOST : GUI_WINDOW_TEXT_MOST;
    uint32_t length = 0;
    char *room;

    if (!process_user_string_length(text, most, &length)) {
        gui_window_text_clear(windows, window);
        return;
    }
    if (length > most && window->text_cut) {
        length = most;
    }
    room = gui_window_text_room(windows, window, length);
    if (room == NULL) {
        return;
    }
    if (length != 0 && !process_copy_in(room, text, length)) {
        gui_window_text_clear(windows, window);
        return;
    }
    room[length] = '\0';
}

/*
 * The title is the window's own: WM_NCCREATE's default handling is what sets
 * it, so a procedure that answers WM_NCCREATE itself has none.
 */
static uint32_t on_nccreate(GuiWindow *window, uint32_t lparam)
{
    CREATESTRUCTA create;

    if (process_copy_in(&create, (const void *) (uintptr_t) lparam, sizeof(create)) &&
        create.lpszName != 0) {
        copy_title(window, create.lpszName);
    }

    return TRUE;
}

/* With WM_NCCALCSIZE's wParam 0, lParam is the window rectangle to make the client of. */
static uint32_t on_nccalcsize(const GuiWindow *window, uint32_t lparam)
{
    RECT rect;

    if (process_copy_in(&rect, (const void *) (uintptr_t) lparam, sizeof(rect))) {
        rect = user32_styled_client_of(window, rect);
        (void) process_copy_out((void *) (uintptr_t) lparam, &rect, sizeof(rect));
    }

    return 0;
}

/*
 * A window's text is its title, but for a message box's text control: the
 * box's whole text, of which its title holds only the start (Q92RUN: 168
 * characters).
 */
static const char *text_of(uint32_t hwnd, const GuiWindow *window)
{
    const char *box_text = user32_message_box_text(hwnd);

    return box_text != NULL ? box_text : gui_window_text(&user32_desktop()->windows, window);
}

static uint32_t on_gettext(uint32_t hwnd, const GuiWindow *window, uint32_t size, uint32_t buffer)
{
    const char *text = text_of(hwnd, window);
    uint32_t length = (uint32_t) strlen(text);
    static const char end = '\0';

    if (size == 0) {
        return 0;
    }
    if (length > size - 1) {
        length = size - 1;
    }

    return process_copy_out((void *) (uintptr_t) buffer, text, length) &&
                   process_copy_out((void *) (uintptr_t) (buffer + length), &end, 1)
               ? length
               : 0;
}

/*
 * The caption follows what it is told, not which window is the foreground
 * one at the moment: a window is told it lost the foreground before the next
 * one takes it, and another thread's is told later still. It is redrawn only
 * when that changes it: a window the foreground was handed to had its frame
 * redrawn active already, and asks for no title again (Q09EXPOS, destroy_b 13).
 */
/*
 * Only wParam's low word says active or not: Windows 95 sets 0x0020 in its
 * high word when a window of the same thread takes over (80:157), and the
 * minimized bar it tells so is drawn inactive, asking its title (80:154-156).
 */
static uint32_t on_ncactivate(const GuiCall *call, GuiWindow *window, uint32_t hwnd,
                              uint32_t wparam)
{
    bool active = (wparam & 0xFFFFU) != 0;

    if (window->active == active) {
        return TRUE;
    }

    window->active = active;
    user32_paint_nonclient(call, hwnd, true);

    return TRUE;
}

/* The class brush, when it names a colour, over what the DC may draw on. */
bool user32_erase_with(const GuiCall *call, uint32_t hwnd, uint32_t hdc, uint32_t brush)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();
    GfxColor color;

    if (window == NULL || dc == NULL || dc->owner_pid != call->context.pid ||
        !user32_brush_color(dc, brush, &color)) {
        return false;
    }

    if (surface != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        user32_fill_through(surface, dc, &visible, dc->clip, color);
        user32_draw_end();
    }

    return true;
}

static uint32_t on_erasebkgnd(const GuiCall *call, const GuiWindow *window, uint32_t hdc)
{
    return user32_erase_with(call, window->hwnd, hdc, window->background) ? TRUE : FALSE;
}

static void on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        user32_end_paint(call, hdc);
    }
}

/*
 * The title is kept, and a caption on the screen is drawn again, asking the
 * window for its title as the frame always does. Windows 95 answers 0
 * (Q10CHILD).
 */
/*
 * A window's own icons, which its caption shows before its class's; the
 * answer is the one replaced (Q37ICON small: NULL for a window that had
 * none). The caption is drawn again at once when it shows one (PROVISIONAL:
 * the probe redrew the frame itself).
 */
static uint32_t on_seticon(const GuiCall *call, GuiWindow *window, uint32_t hwnd, uint32_t which,
                           uint32_t icon)
{
    uint32_t *kept =
        which == ICON_SMALL ? &window->icon_small : (which == ICON_BIG ? &window->icon_big : NULL);
    uint32_t previous;

    if (kept == NULL) {
        return 0;
    }
    previous = *kept;
    if (previous == icon) {
        return previous;
    }

    bool shown = user32_caption_shows_icon(window);

    *kept = icon;
    /*
     * A big icon's small picture is made for the caption at once: Windows 95
     * showed WordPad's document icon there, which WordPad gives as ICON_BIG
     * alone, rather than its class's small icon (run 12's WordPad shots).
     */
    if (which == ICON_BIG) {
        if (window->icon_made != 0) {
            user32_icon_forget(window->icon_made);
        }
        window->icon_made = icon != 0 ? user32_icon_small_of(call, icon) : 0;
        window = user32_window(hwnd);
        if (window == NULL) {
            return previous;
        }
    }
    /* Beside a small icon of the window's own, a big one changes nothing that shows. */
    if (which == ICON_BIG && window->icon_small != 0) {
        return previous;
    }
    if (window->visible && (shown || user32_caption_shows_icon(window))) {
        user32_paint_nonclient(call, hwnd, true);
        window = user32_window(hwnd);
    }
    /* A shell redraws the window's button, as it does for a new title. */
    if (window != NULL && window->visible) {
        user32_shell_tell_listed(HSHELL_REDRAW, window);
    }

    return previous;
}

void user32_take_title(GuiWindow *window, uint32_t text)
{
    if (text == 0) {
        gui_window_text_clear(&user32_desktop()->windows, window);
    } else {
        copy_title(window, text);
    }
}

void user32_text_changed(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }
    if (gui_window_shown(&user32_desktop()->windows, window) &&
        (window->style & WS_CAPTION) == WS_CAPTION) {
        user32_paint_nonclient(call, hwnd, true);
    }

    /* A shell redraws the window's button (Q84HOOK: HSHELL_REDRAW at SetWindowTextA). */
    window = user32_window(hwnd);
    if (window != NULL && window->visible) {
        user32_shell_tell_listed(HSHELL_REDRAW, window);
    }
}

static uint32_t on_settext(const GuiCall *call, GuiWindow *window, uint32_t hwnd, uint32_t text)
{
    user32_take_title(window, text);
    user32_text_changed(call, hwnd);

    return 0;
}

/*
 * A control asks its parent how to colour itself, and a parent that does not
 * say gets the 3-D face with window text on it, or the window colour for an
 * edit or a list box: the brush GetSysColorBrush answers for that colour,
 * DefDlgProcA's answer too (Q98REG's cc lines). A scroll bar gets the
 * halftone brush with the 3-D face and highlight as the DC's colours, the
 * checkerboard a window's own bars have.
 */
static uint32_t on_ctlcolor(const GuiCall *call, uint32_t message, uint32_t hdc)
{
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    uint32_t face = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX ? GUI_COLOR_WINDOW
                                                                                : GUI_COLOR_BTNFACE;
    bool scroll_bar = message == WM_CTLCOLORSCROLLBAR;

    if (dc != NULL && dc->owner_pid == call->context.pid) {
        dc->text_color = gui_system_color(scroll_bar ? GUI_COLOR_BTNFACE : GUI_COLOR_WINDOWTEXT);
        dc->background_color = gui_system_color(scroll_bar ? GUI_COLOR_BTNHIGHLIGHT : face);
        dc->text_entry = 0;
        dc->background_entry = 0;
    }

    return scroll_bar ? GUI_HALFTONE_BRUSH : gui_gdi_system_brush(face);
}

/*
 * Activation gives the window the keyboard focus. The window that had it is
 * told first, naming the new one, when it is the same thread's (Q09EXPOS,
 * setup 35-36); another application's lost it when it lost the foreground.
 *
 * The focus may be settled by the time the window's thread says so. A window
 * told that it is active while it is not becomes active for it. A child on
 * the desktop is not given it here, but once WM_ACTIVATE has been answered
 * (Q43USER, end_m).
 */
static uint32_t on_activate(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if ((wparam & 0xFFFFU) != WA_INACTIVE && window != NULL && !user32_child_style(window->style) &&
        !user32_focus_is_settled(call, hwnd)) {
        user32_activate_and_focus(call, hwnd);
    }

    return 0;
}

/*
 * Alt or F10 whose press DefWindowProcA was given last. Its release asks for
 * the menu; a release whose press a menu loop took asks for nothing, so the
 * Alt or F10 that ends a loop does not open it again (Q27KMENU, alt_again
 * and f10_tap).
 */
static uint32_t menu_key;

/*
 * The keyboard asks for the menu: a character with Alt held, or Alt alone
 * or F10 let go, becomes WM_SYSCOMMAND(SC_KEYMENU) to the same window, a
 * child's too, with the character or 0 (Q13KEYS). A character with no Alt,
 * as keys make with no window focused, asks for nothing.
 */
static void ask_for_menu(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                         uint32_t lparam)
{
    if (message == WM_SYSCHAR && (lparam & GUI_KEY_CONTEXT) != 0) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_KEYMENU, wparam, NULL);
    } else if (message == WM_SYSKEYUP && (wparam == VK_MENU || wparam == VK_F10) &&
               wparam == menu_key) {
        menu_key = 0;
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_KEYMENU, 0, NULL);
    }
}

/*
 * The menu the keyboard asked for is the top-level window's: a child's
 * request goes on to its parent, and the window's own runs its menu loop
 * with the character, 0 for Alt or F10 alone (Q27KMENU). Alt+- is the
 * nearest child's own that has a system menu, which it opens (Q41MDIB
 * alt_minus).
 */
static void on_keymenu(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }
    if (window->parent == 0) {
        user32_menu_keyboard_track(call, hwnd, lparam & 0xFFU);
    } else if ((lparam & 0xFFU) == '-' && (window->style & WS_SYSMENU) != 0) {
        user32_menu_keyboard_track(call, hwnd, ' ');
    } else {
        user32_send(call, window->parent, WM_SYSCOMMAND, wparam, lparam, NULL);
    }
}

/* What a maximize and a restore add to SWP_FRAMECHANGED (Q15NCWIN). */
#define SWP_STATECHANGED 0x8000U

/* A rectangle told in a window's parent's client, or on the screen when it has no parent. */
static RECT on_screen(const GuiWindow *window, RECT placed)
{
    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);

    return parent != NULL ? gui_rect_offset(placed, parent->client.left, parent->client.top)
                          : placed;
}

/*
 * A window opened from its icon is given the focus last, whichever window is
 * active, as on Windows 95 (PROVISIONAL): an MDI client's child brings its
 * frame forward. A top-level one is told once more that it is active, naming
 * no window (Q41MDIB icon_dbl and restoretop; Q95OWN rswr; Q100CBT
 * min_restore; Q113ACT restored).
 */
static void focus_opened(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->owner_tid != call->context.tid) {
        return;
    }
    user32_activate_and_focus(call, hwnd);
    window = user32_window(hwnd);
    if (window != NULL && window->parent == 0) {
        user32_send(call, hwnd, WM_ACTIVATE, WA_ACTIVE, 0, NULL);
    }
}

/*
 * A window is maximized where WM_GETMINMAXINFO says, its frame just off the
 * screen, and remembers where it was; its caption shows the restore button
 * before it moves (Q15NCWIN, maximize). It fills the work area, which is the
 * whole screen unless a shell set one aside for its taskbar (ADR-185). A
 * child fills its parent's client, its frame just outside, and the caption
 * too of an MDI client's (Q41MDIB max). With SWP_SHOWWINDOW in @p more_flags
 * it is shown there, and one that is maximized already is asked and placed
 * again (Q121MADE).
 */
static void maximize(const GuiCall *call, uint32_t hwnd, uint32_t more_flags)
{
    GuiWindow *window = user32_window(hwnd);
    bool shows = (more_flags & SWP_SHOWWINDOW) != 0;

    if (window == NULL || ((window->style & WS_MAXIMIZE) != 0 && !shows)) {
        return;
    }

    /* Its program says how large it may be, which its own thread alone can ask. */
    if (window->owner_tid != call->context.tid && window->parent == 0) {
        user32_hand_command(window, SW_SHOWMAXIMIZED);
        return;
    }

    MINMAXINFO limits = user32_min_max_info(call, hwnd);

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    RECT placed = {limits.ptMaxPosition.x, limits.ptMaxPosition.y,
                   limits.ptMaxPosition.x + limits.ptMaxSize.x,
                   limits.ptMaxPosition.y + limits.ptMaxSize.y};

    /* A minimized window keeps the place it had before (PROVISIONAL: never measured). */
    bool minimized = (window->style & WS_MINIMIZE) != 0;
    bool maximized = (window->style & WS_MAXIMIZE) != 0;

    if (!minimized && !maximized) {
        window->restored = window->window;
    }
    window->maximized_from_icon = minimized;
    window->maximized_at = (POINT) {placed.left, placed.top};
    placed = on_screen(window, placed);
    window->style = (window->style & ~WS_MINIMIZE) | WS_MAXIMIZE;
    user32_paint_nonclient(call, hwnd, true);
    if (shows) {
        user32_place_window_shown(call, hwnd, placed,
                                  SWP_FRAMECHANGED | (maximized ? 0U : SWP_STATECHANGED) |
                                      more_flags);
        if (minimized) {
            focus_opened(call, hwnd);
        }
    } else if (minimized) {
        user32_place_window_active(call, hwnd, placed,
                                   SWP_FRAMECHANGED | SWP_STATECHANGED | more_flags);
        focus_opened(call, hwnd);
    } else {
        user32_place_window(call, hwnd, placed, SWP_FRAMECHANGED | SWP_STATECHANGED | more_flags);
    }
}

void user32_maximize_window(const GuiCall *call, uint32_t hwnd)
{
    maximize(call, hwnd, 0);
}

/* What a minimize and a restore from it add to their placements (Q41MDIB, mintop, restoretop). */
#define SWP_MINIMIZING                                                                             \
    (SWP_STATECHANGED | SWP_NOCOPYBITS | SWP_SHOWWINDOW | SWP_FRAMECHANGED | SWP_NOACTIVATE)
#define SWP_OPENING (SWP_STATECHANGED | SWP_NOCOPYBITS | SWP_FRAMECHANGED)

/*
 * Where minimized windows are put off the screen once a shell asks for them
 * hidden (ARW_HIDE), as Windows 95 puts them (Q105SWCH).
 */
#define HIDDEN_ICON_PLACE 3000

/*
 * A child is minimized to a 160x24 bar at its parent's client's bottom left,
 * under its siblings (Q80SHL close: cc at 0,99 in a 123-high client; Q41MDIB
 * minimize: the next beside it), and the activation stays where it was. Its
 * caption is drawn first, and one that is under them all already keeps its
 * place among them (Q41MDIB minimize: 0x8174 and 0x8170), as @p flags may ask.
 */
static void minimize_child(const GuiCall *call, uint32_t hwnd, uint32_t flags)
{
    GuiWindows *windows = &user32_desktop()->windows;

    user32_paint_nonclient(call, hwnd, true);

    GuiWindow *window = user32_window(hwnd);
    const GuiWindow *parent = window != NULL ? gui_window_parent(windows, window) : NULL;

    if (parent == NULL) {
        return;
    }

    RECT client = parent->client;
    bool maximized = (window->style & WS_MAXIMIZE) != 0;
    POINT place = gui_window_child_icon_place(windows, parent, client.right - client.left,
                                              client.bottom - client.top, window);

    if (!maximized) {
        window->restored = window->window;
    }
    window->restore_maximized = maximized;
    window->style = (window->style & ~WS_MAXIMIZE) | WS_MINIMIZE;
    window->size_told = true;
    window->minimized_at = place;

    RECT placed = {client.left + place.x, client.top + place.y,
                   client.left + place.x + GUI_MINIMIZED_WIDTH,
                   client.top + place.y + GUI_MINIMIZED_HEIGHT};

    if ((flags & SWP_NOZORDER) != 0 || user32_lowest_window(window)) {
        user32_place_window(call, hwnd, placed, flags | SWP_NOZORDER);
    } else {
        user32_place_window_low(call, hwnd, placed, flags);
    }
}

/*
 * A top-level window becomes a minimized one: what it goes back to is kept,
 * and the answer is where it goes, 160x24 in the first free place from the
 * bottom left of the work area, or off the screen for a shell that asked for
 * ARW_HIDE (ADR-188).
 */
static RECT become_icon(GuiWindow *window)
{
    User32Desktop *state = user32_desktop();
    bool maximized = (window->style & WS_MAXIMIZE) != 0;

    if (!maximized) {
        window->restored = window->window;
    }
    window->restore_maximized = maximized;
    window->style = (window->style & ~WS_MAXIMIZE) | WS_MINIMIZE;

    POINT place = {HIDDEN_ICON_PLACE, HIDDEN_ICON_PLACE};

    if ((state->minimized_arrange & USER32_ARW_HIDE) == 0) {
        place = gui_window_icon_place(&state->windows, state->work_area, window);
    }
    window->minimized_at = place;

    return (RECT) {place.x, place.y, place.x + GUI_MINIMIZED_WIDTH, place.y + GUI_MINIMIZED_HEIGHT};
}

/*
 * A top-level window made minimized or maximized is so in name alone until it
 * has heard WM_CREATE. Then, still unseen, it goes where that puts it, and its
 * place until then is the one it goes back to; or it is neither, where the
 * thread's WH_CBT hook refuses (Q121MADE). One made both is minimized, and
 * maximized when it is opened.
 */
void user32_zoom_new_window(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t zoomed = window != NULL ? window->style & (WS_MINIMIZE | WS_MAXIMIZE) : 0;
    bool minimizes = (zoomed & WS_MINIMIZE) != 0;

    if (zoomed == 0) {
        return;
    }

    uint32_t command = minimizes ? SW_SHOWMINNOACTIVE : SW_SHOWMAXIMIZED;
    bool refused = user32_cbt(call, USER32_HCBT_MINMAX, hwnd, command, NULL, 0) != 0;

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    if (refused) {
        window->style &= ~zoomed;
    } else if (minimizes) {
        user32_place_window_low(call, hwnd, become_icon(window), SWP_MINIMIZING & ~SWP_SHOWWINDOW);
    } else {
        window->style &= ~WS_MAXIMIZE;
        maximize(call, hwnd, SWP_NOACTIVATE);
    }
}

/*
 * A child made minimized or maximized has been told the size and the place it
 * was made with, and is that now, still unseen: it is shown after.
 */
void user32_zoom_new_child(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t zoomed = window != NULL ? window->style & (WS_MINIMIZE | WS_MAXIMIZE) : 0;

    if (zoomed == 0) {
        return;
    }

    window->style &= ~zoomed;
    if ((zoomed & WS_MINIMIZE) != 0) {
        minimize_child(call, hwnd, SWP_MINIMIZING & ~SWP_SHOWWINDOW);
    } else {
        maximize(call, hwnd, SWP_NOACTIVATE);
    }
}

/*
 * An owned window hides as its owner is minimized, and is shown again,
 * without the activation, as its owner is restored (Q83ACT n_own: its own
 * WM_SHOWWINDOW and the hide come inside SW_PARENTCLOSING's).
 */
static void on_showwindow(const GuiCall *call, GuiWindow *window, uint32_t hwnd, uint32_t wparam,
                          uint32_t lparam)
{
    if (window->owner_hwnd == 0) {
        return;
    }
    if (lparam == SW_PARENTCLOSING && wparam == FALSE && window->visible) {
        window->hidden_with_owner = true;
        user32_hide_window(call, hwnd);
    } else if (lparam == SW_PARENTOPENING && wparam != FALSE && window->hidden_with_owner) {
        window->hidden_with_owner = false;
        user32_show_window_inactive(call, hwnd);
    }
}

/*
 * A window that shows hears that its owner closes, and one hidden so that it
 * opens. Another thread's that has still to hear the last of it is taken for
 * what that will make it: an owner minimized and restored before its thread
 * looks at its messages shows its windows again.
 */
static bool hears_its_owner(const GuiWindow *window, bool opening)
{
    MSG newest;

    if (user32_notice_waits(window, WM_SHOWWINDOW, &newest)) {
        return opening ? newest.wParam == FALSE && newest.lParam == SW_PARENTCLOSING
                       : newest.wParam != FALSE;
    }

    return opening ? window->hidden_with_owner : window->visible;
}

/*
 * The windows a window owns hear WM_SHOWWINDOW with SW_PARENTCLOSING before it
 * is minimized, and SW_PARENTOPENING after it is restored, from the top down
 * (Q83ACT n_own: the first thing the minimize does; Q95OWN), those owned
 * through another of them too (Q100USR own_hide). Windows 95 sends it to
 * another thread's and waits (PROVISIONAL); here that thread does it as it
 * next looks at its messages.
 */
void user32_tell_owned_popups(const GuiCall *call, uint32_t hwnd, bool opening)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList owned;

    gui_window_list_start(windows, &owned);
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        if (gui_window_owns(windows, hwnd, window)) {
            gui_window_list_add(windows, &owned, window);
        }
    }
    for (uint32_t index = 0; index < owned.count; index++) {
        const GuiWindow *window = user32_window(gui_window_list_hwnd(windows, &owned, index));

        if (window != NULL && hears_its_owner(window, opening)) {
            user32_tell(call, window->hwnd, WM_SHOWWINDOW, opening ? TRUE : FALSE,
                        opening ? SW_PARENTOPENING : SW_PARENTCLOSING);
        }
    }
}

/*
 * ShowOwnedPopups: the popups the window owns are told it closes or opens,
 * and DefWindowProcA hides or shows them as minimizing and restoring do
 * (Q100USR, own_hide and own_show).
 */
BOOL WINAPI u32_ShowOwnedPopups(DWORD hWnd, BOOL fShow)
{
    GuiCall call;
    BOOL known = FALSE;

    gui_gateway_enter(&call, GuiOpShowWindow);

    if (user32_window(hWnd) != NULL) {
        user32_tell_owned_popups(&call, hWnd, fShow != FALSE);
        known = TRUE;
    }

    gui_gateway_leave(&call);

    return known;
}

/*
 * A shown window being minimized or restored asks the shell where its button
 * is (HSHELL_GETMINRECT) and zooms to or from it, when the operation may wait
 * for that (ADR-216); a restore zooms to where the window goes back, its
 * maximized place being PROVISIONALLY the same. False when the window went or
 * changed meanwhile.
 */
static bool zoomed(const GuiCall *call, uint32_t hwnd, bool minimizing)
{
    const GuiWindow *window = user32_window(hwnd);
    RECT button;

    if (window == NULL || !window->visible || !user32_shell_min_rect(call, hwnd, &button)) {
        return window != NULL;
    }

    window = user32_window(hwnd);
    if (window == NULL || ((window->style & WS_MINIMIZE) != 0) == minimizing) {
        return false;
    }
    if (gui_op_may_block(call->op)) {
        RECT place = minimizing ? window->window : window->restored;

        if (minimizing) {
            user32_zoom(call, &place, &button);
        } else {
            user32_zoom(call, &button, &place);
        }
    }

    window = user32_window(hwnd);

    return window != NULL && ((window->style & WS_MINIMIZE) != 0) != minimizing;
}

/*
 * A window is minimized as Q41MDIB's top-level window was (mintop): it loses
 * the focus, its caption is drawn, and it is placed 160x24 in the first free
 * place from the bottom left of the work area and under every other window
 * (WINDOWPOSCHANGING 0x8170, after HWND_BOTTOM), told SIZE_MINIMIZED and 0,0;
 * then the foreground, if it had it, goes to the next window. A shell that
 * asked for ARW_HIDE has it put off the screen instead, still shown, so its
 * taskbar keeps listing it (ADR-188).
 */
void user32_minimize_window(const GuiCall *call, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->style & WS_MINIMIZE) != 0) {
        return;
    }
    if (window->parent != 0) {
        minimize_child(call, hwnd, SWP_MINIMIZING);
        return;
    }

    user32_tell_owned_popups(call, hwnd, false);
    window = user32_window(hwnd);
    if (window == NULL || (window->style & WS_MINIMIZE) != 0) {
        return;
    }

    const GuiWindow *focus = user32_window(state->focus);

    if (focus != NULL && gui_window_root(&state->windows, focus) == window) {
        user32_set_focus(call, 0);
    }

    /* Another thread's window draws its own caption, told by notices (ADR-202). */
    window = user32_window(hwnd);
    if (window != NULL && window->owner_tid == call->context.tid) {
        user32_paint_nonclient(call, hwnd, true);
    }

    if (!zoomed(call, hwnd, true)) {
        return;
    }

    window = user32_window(hwnd);
    if (window == NULL || (window->style & WS_MINIMIZE) != 0) {
        return;
    }

    window->size_told = true;
    user32_place_window_low(call, hwnd, become_icon(window), SWP_MINIMIZING);
    user32_minimized_gives_way(call, hwnd);
}

/*
 * A minimized window asks its program first (WM_QUERYOPEN), and stays as it
 * is when told no; then goes back where it was, maximized if it was, and is
 * activated before it is told where it went (Q41MDIB, restoretop:
 * WINDOWPOSCHANGING 0x8120, the activation, then WINDOWPOSCHANGED), and told
 * once more that it is active at the end, naming no window (Q95OWN rswr,
 * Q113ACT restored). A maximized one goes back where it was. Without
 * @p as_it_was a minimized one opens at its normal size, though it was
 * maximized before, as Windows 95 opens one shown with SW_SHOWNORMAL.
 *
 * @p more_flags are added to those of its placement: with SWP_SHOWWINDOW it is
 * shown where it goes, and with SWP_NOACTIVATE not activated on the way
 * (Q121MADE).
 */
static void restore(const GuiCall *call, uint32_t hwnd, bool as_it_was, uint32_t more_flags)
{
    GuiWindow *window = user32_window(hwnd);
    bool shows = (more_flags & SWP_SHOWWINDOW) != 0;

    if (window != NULL && (window->style & WS_MINIMIZE) != 0) {
        uint32_t open = TRUE;

        /* Another thread's window opens unasked, as it is placed from here (PROVISIONAL). */
        if (window->owner_tid == call->context.tid &&
            (!user32_send(call, hwnd, WM_QUERYOPEN, 0, 0, &open) || open == 0)) {
            return;
        }

        if (!zoomed(call, hwnd, false)) {
            return;
        }

        window = user32_window(hwnd);
        if (window == NULL || (window->style & WS_MINIMIZE) == 0) {
            return;
        }
        if (as_it_was && window->restore_maximized) {
            maximize(call, hwnd, more_flags);
            return;
        }

        window->style &= ~WS_MINIMIZE;
        user32_paint_nonclient(call, hwnd, true);

        window = user32_window(hwnd);
        if (window != NULL && shows) {
            user32_place_window_shown(call, hwnd, window->restored, SWP_OPENING | more_flags);
        } else if (window != NULL && (more_flags & SWP_NOACTIVATE) != 0) {
            user32_place_window(call, hwnd, window->restored, SWP_OPENING | more_flags);
        } else if (window != NULL) {
            user32_place_window_active(call, hwnd, window->restored, SWP_OPENING);
        }
        user32_tell_owned_popups(call, hwnd, true);
        focus_opened(call, hwnd);
        /* An icon that was active already gets no activation to come back by. */
        if (user32_desktop()->active == hwnd) {
            user32_exclusive_activated(hwnd);
        }
        return;
    }

    if (window == NULL || (window->style & WS_MAXIMIZE) == 0) {
        return;
    }

    window->style &= ~WS_MAXIMIZE;
    user32_paint_nonclient(call, hwnd, true);

    window = user32_window(hwnd);
    if (window != NULL && shows) {
        user32_place_window_shown(call, hwnd, window->restored,
                                  SWP_FRAMECHANGED | SWP_STATECHANGED | more_flags);
    } else if (window != NULL) {
        user32_place_window(call, hwnd, window->restored,
                            SWP_FRAMECHANGED | SWP_STATECHANGED | more_flags);
    }
}

void user32_restore_window(const GuiCall *call, uint32_t hwnd)
{
    restore(call, hwnd, true, 0);
}

void user32_show_zoomed(const GuiCall *call, uint32_t hwnd, LONG command)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t more_flags = command == SW_SHOWNOACTIVATE ? SWP_NOACTIVATE : 0;

    if (window != NULL && !window->visible) {
        more_flags |= SWP_SHOWWINDOW;
    }
    if (command == SW_SHOWMAXIMIZED) {
        maximize(call, hwnd, more_flags);
    } else {
        restore(call, hwnd, command != SW_SHOWNORMAL, more_flags);
    }
}

void user32_restore_for_new(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & WS_MAXIMIZE) != 0) {
        window->style &= ~WS_MAXIMIZE;
        user32_place_window(call, hwnd, window->restored, SWP_FRAMECHANGED | SWP_STATECHANGED);
    }
}

/*
 * The child maximized before another is goes back as ShowWindow with
 * SW_SHOWNOACTIVATE puts it, unseen (Q41MDIB, max_next: 0x8074), an icon if
 * it was one.
 */
void user32_restore_behind(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->style & WS_MAXIMIZE) == 0) {
        return;
    }

    if (window->maximized_from_icon) {
        minimize_child(call, hwnd, SWP_MINIMIZING | SWP_NOZORDER);
        return;
    }
    window->style &= ~WS_MAXIMIZE;
    user32_place_window(call, hwnd, window->restored,
                        SWP_FRAMECHANGED | SWP_STATECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE |
                            SWP_NOZORDER);
    window = user32_window(hwnd);
    if (window != NULL) {
        window->visible = true;
    }
}

/*
 * What the system menu's commands do, from the caption's buttons, the
 * keyboard or the program itself: SC_CLOSE sends WM_CLOSE, maximize and
 * restore change the window's place, and SC_MOVE and SC_SIZE from the mouse
 * run their loops (Q15NCWIN). Minimizing puts the window in a place at the
 * bottom of the screen, or off it under a taskbar shell (ADR-188).
 */
static void on_syscommand(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    /*
     * The thread's WH_CBT hook may refuse the command, then the size change
     * it makes (ADR-248).
     */
    if (user32_cbt(call, USER32_HCBT_SYSCOMMAND, wparam, lparam, NULL, 0) != 0) {
        return;
    }

    switch (wparam & SC_COMMAND_MASK) {
    case SC_CLOSE:
        user32_send(call, hwnd, WM_CLOSE, 0, 0, NULL);
        break;
    case SC_MAXIMIZE:
        if (user32_cbt(call, USER32_HCBT_MINMAX, hwnd, SW_SHOWMAXIMIZED, NULL, 0) == 0) {
            user32_maximize_window(call, hwnd);
        }
        break;
    case SC_MINIMIZE:
        if (user32_cbt(call, USER32_HCBT_MINMAX, hwnd, SW_MINIMIZE, NULL, 0) == 0) {
            user32_minimize_window(call, hwnd);
        }
        break;
    case SC_RESTORE:
        if (user32_cbt(call, USER32_HCBT_MINMAX, hwnd, SW_RESTORE, NULL, 0) == 0) {
            user32_restore_window(call, hwnd);
        }
        break;
    case SC_MOUSEMENU:
        user32_menu_bar_track(call, hwnd, wparam, lparam);
        break;
    case SC_KEYMENU:
        on_keymenu(call, hwnd, wparam, lparam);
        break;
    case SC_VSCROLL:
    case SC_HSCROLL: {
        POINT start = {(int16_t) (lparam & 0xFFFFU), (int16_t) (lparam >> 16)};

        (void) user32_scroll_track(call, hwnd, wparam, start);
        break;
    }
    default:
        (void) user32_track_system_command(call, hwnd, wparam, lparam);
        break;
    }
}

/*
 * A double click on the caption maximizes a window with a maximize box, or
 * restores it, and one on the system menu's icon closes it. On a caption
 * button, a scroll bar or the menu bar it is the press it also is; on a
 * border it does nothing (PROVISIONAL: Windows 95's documented behaviour,
 * not measured).
 */
static void on_nc_double_click(const GuiCall *call, uint32_t hwnd, uint32_t hit, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    switch (hit) {
    case HTCAPTION:
        user32_caption_double_clicked(call, hwnd, lparam);
        break;
    case HTSYSMENU:
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_CLOSE, lparam, NULL);
        break;
    case HTMENU:
    case HTHSCROLL:
    case HTVSCROLL:
    case HTMINBUTTON:
    case HTMAXBUTTON:
    case HTCLOSE:
        (void) user32_def_window_proc(call, hwnd, WM_NCLBUTTONDOWN, hit, lparam);
        break;
    default:
        break;
    }
}

/*
 * Alt+F4 posts SC_CLOSE to the thread's active window, not to the one given
 * the key, so that it reaches the program as a message it retrieves (Q15NCWIN,
 * altf4). With the focus nowhere, or in another top-level window, the active
 * one has it first; one of a class with CS_NOCLOSE is left alone. PROVISIONAL.
 * Attached threads have one active window between them (ADR-666). A thread
 * that has any other's window in front of its own closes the one its key went
 * to: Windows 95 keeps an active window for each, and here there is one.
 */
static void close_active(const GuiCall *call, const GuiWindow *window)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *active = user32_window(state->active);
    const GuiWindow *focus = user32_window(state->focus);
    bool in_front = active != NULL && user32_same_input(active->owner_tid, window->owner_tid);
    const GuiWindow *closing = in_front ? active : gui_window_root(&state->windows, window);
    uint32_t hwnd = closing->hwnd;

    if ((closing->class_style & CS_NOCLOSE) != 0) {
        return;
    }
    if (in_front && (focus == NULL || gui_window_root(&state->windows, focus) != active)) {
        user32_set_focus(call, hwnd);
    }
    if (user32_window(hwnd) != NULL) {
        MSG close = {hwnd, WM_SYSCOMMAND, SC_CLOSE, 0, 0, {state->pointer.x, state->pointer.y}};

        (void) user32_post(call, &close);
    }
}

static void on_syskeydown(const GuiCall *call, const GuiWindow *window, uint32_t wparam,
                          uint32_t lparam)
{
    menu_key = wparam == VK_MENU || wparam == VK_F10 ? wparam : 0;

    /* Shift+F10 asks the window for its context menu, from the keyboard (Q26RBTN, keys_a). */
    if (wparam == VK_F10 && (user32_desktop()->key_state[VK_SHIFT] & GUI_KEY_DOWN) != 0) {
        user32_send(call, window->hwnd, WM_CONTEXTMENU, window->hwnd, CONTEXT_FROM_KEYBOARD, NULL);
        return;
    }
    if (wparam == VK_F4 && (lparam & GUI_KEY_CONTEXT) != 0) {
        close_active(call, window);
    }
}

/*
 * A top-level window whose size may change asks what its limits are
 * (Q15NCWIN: WM_GETMINMAXINFO comes from inside WM_WINDOWPOSCHANGING); a
 * WS_CHILD one, as a combo box's list is, does not (Q33COMBO, cb_drop), but
 * for an MDI client's child (Q40MDI, Q41MDIB). A
 * sizable window that is not minimized is then kept within the tracking
 * sizes the program answers: ArrangeWindows placed Q80SHL's a1 20 high, and
 * it came out 27, the least a window can be tracked to (80:264); a minimized
 * one keeps its bar (80:141). Other windows are not held to them
 * (PROVISIONAL). A popup without a sizing frame is not asked either: the
 * Color box folded to its half hears no WM_GETMINMAXINFO (86R:130-133).
 */
static void on_windowposchanging(const GuiCall *call, const GuiWindow *window, uint32_t hwnd,
                                 uint32_t lparam)
{
    WINDOWPOS position;
    uint32_t address = 0;

    if (((window->parent != 0 || user32_child_style(window->style)) &&
         (window->ex_style & WS_EX_MDICHILD) == 0) ||
        (window->style & (WS_POPUP | WS_THICKFRAME)) == WS_POPUP ||
        !process_copy_in(&position, (const void *) (uintptr_t) lparam, sizeof(position)) ||
        (position.flags & SWP_NOSIZE) != 0) {
        return;
    }

    MINMAXINFO limits = user32_proposed_limits(window);

    if (!user32_send_with(call, hwnd, WM_GETMINMAXINFO, 0, &limits, sizeof(limits), &address,
                          NULL) ||
        !process_copy_in(&limits, (const void *) (uintptr_t) address, sizeof(limits))) {
        return;
    }

    window = user32_window(hwnd);
    if (window == NULL || (window->style & (WS_THICKFRAME | WS_MINIMIZE)) != WS_THICKFRAME) {
        return;
    }

    LONG cx = position.cx < limits.ptMinTrackSize.x   ? limits.ptMinTrackSize.x
              : position.cx > limits.ptMaxTrackSize.x ? limits.ptMaxTrackSize.x
                                                      : position.cx;
    LONG cy = position.cy < limits.ptMinTrackSize.y   ? limits.ptMinTrackSize.y
              : position.cy > limits.ptMaxTrackSize.y ? limits.ptMaxTrackSize.y
                                                      : position.cy;

    if (cx != position.cx || cy != position.cy) {
        position.cx = cx;
        position.cy = cy;
        (void) process_copy_out((void *) (uintptr_t) lparam, &position, sizeof(position));
    }
}

/*
 * A window whose client moved or changed size is told so, from here:
 * WM_MOVE with its client's new place, then WM_SIZE with its new size and
 * whether it is maximized, both a child's in its parent's client (Q15NCWIN,
 * where they come from inside WM_WINDOWPOSCHANGED). It is the client that
 * counts: a scroll bar shown or hidden changes the client of a window that
 * stays where it is, and WM_SIZE follows (Q23SCROL, pagebig). It follows too
 * where the window is now minimized, maximized or neither, and its client is as
 * large as before: one made minimized never had any (Q121MADE).
 */
static void on_windowposchanged(const GuiCall *call, const GuiWindow *window, uint32_t hwnd,
                                uint32_t lparam)
{
    WINDOWPOS position;

    if (!process_copy_in(&position, (const void *) (uintptr_t) lparam, sizeof(position))) {
        return;
    }

    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);
    int32_t origin_x = parent != NULL ? parent->client.left : 0;
    int32_t origin_y = parent != NULL ? parent->client.top : 0;
    RECT client = window->client;
    uint32_t size_type = user32_size_type(window->style);
    bool sized =
        (position.flags & SWP_NOCLIENTSIZE) == 0 || (position.flags & SWP_STATECHANGED) != 0;

    if ((position.flags & SWP_NOCLIENTMOVE) == 0) {
        user32_send(call, hwnd, WM_MOVE, 0, pack(client.left - origin_x, client.top - origin_y),
                    NULL);
    }

    window = user32_window(hwnd);
    if (window != NULL && sized) {
        user32_send(call, hwnd, WM_SIZE, size_type,
                    pack(client.right - client.left, client.bottom - client.top), NULL);
    }
}

/* Where on a window a point on the screen is, as Windows 95 answers it (Q15NCWIN). */
/* The menu bar is its own part of the frame (Q20MENU, NCHITTEST answered HTMENU). */
static uint32_t on_nchittest(const GuiWindow *window, uint32_t lparam)
{
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);
    RECT bar = user32_menu_bar_rect(window);
    uint32_t hit = gui_frame_hit_test(window->style, user32_caption_ex_style(window),
                                      window->window, window->client, x, y);

    /* The client is looked at first, whatever part of the frame it covers (Q100NCP cs0, cs2). */
    if (hit != HTCLIENT && x >= bar.left && x < bar.right && y >= bar.top && y < bar.bottom) {
        return HTMENU;
    }

    /* A child's size box that sizes its window is that window's corner (Windows 95 shot N01). */
    if (hit == HTGROWBOX && gui_window_box_sizes(&user32_desktop()->windows, window) != NULL) {
        hit = HTBOTTOMRIGHT;
    }

    return hit;
}

/*
 * A child lets its parent answer first, for WM_MOUSEACTIVATE and
 * WM_SETCURSOR both; a parent that has nothing to say leaves it to the child.
 * Of the wheel the parent hears only once the child has passed on it.
 */
static uint32_t ask_parent(const GuiCall *call, const GuiWindow *window, uint32_t message,
                           uint32_t wparam, uint32_t lparam)
{
    uint32_t answer = 0;

    if (window->parent != 0) {
        user32_send(call, window->parent, message, wparam, lparam, &answer);
    }

    return answer;
}

/*
 * A right button let go in a client asks the window for its context menu,
 * at the point on the screen (Q26RBTN, client_r); the middle button asks for
 * nothing. A child's request goes on to its parent unchanged, still naming
 * the child (child_r). A top-level window shows none for its client.
 */
static void on_rbuttonup(const GuiCall *call, const GuiWindow *window, uint32_t lparam)
{
    int32_t x = window->client.left + (int16_t) (lparam & 0xFFFFU);
    int32_t y = window->client.top + (int16_t) (lparam >> 16);

    user32_send(call, window->hwnd, WM_CONTEXTMENU, window->hwnd, pack(x, y), NULL);
}

/*
 * A right press on the caption or its icon asks for the context menu at once,
 * after a capture change that names no window (Q26RBTN, caption_r). A press
 * on a border asks for nothing (border_r).
 */
static void on_ncrbuttondown(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    if (wparam != HTCAPTION && wparam != HTSYSMENU) {
        return;
    }
    if (wparam == HTCAPTION) {
        (void) user32_caption_activates(call, hwnd);
    }

    user32_send(call, hwnd, WM_CAPTURECHANGED, 0, 0, NULL);
    user32_send(call, hwnd, WM_CONTEXTMENU, hwnd, lparam, NULL);
}

/*
 * A child's request goes on to its parent. A top-level window shows its
 * system menu at a point on its caption or icon (Q27KMENU, caption_close),
 * and nothing for a request from the keyboard or from its client (Q26RBTN,
 * keys_a and client_r).
 */
static void on_contextmenu(const GuiCall *call, const GuiWindow *window, uint32_t message,
                           uint32_t wparam, uint32_t lparam)
{
    if (window->parent != 0) {
        (void) ask_parent(call, window, message, wparam, lparam);
        return;
    }
    if (lparam == CONTEXT_FROM_KEYBOARD) {
        return;
    }

    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);
    uint32_t hit = gui_frame_hit_test(window->style, user32_caption_ex_style(window),
                                      window->window, window->client, x, y);

    if (hit == HTCAPTION || hit == HTSYSMENU) {
        user32_system_menu_at(call, window->hwnd, x, y, false);
    }
}

/* The Applications key asks too, once let go, by a posted request (Q26RBTN, apps_a). */
static void on_keyup(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    if (wparam != VK_APPS) {
        return;
    }

    const GuiPointer *pointer = &user32_desktop()->pointer;
    MSG request = {hwnd, WM_CONTEXTMENU, hwnd, CONTEXT_FROM_KEYBOARD, 0, {pointer->x, pointer->y}};

    (void) user32_post(call, &request);
}

/* The sizing arrow a border shows, by its hit test (Q37ICON hit), or 0 for none. */
static uint32_t sizing_cursor(uint32_t hit)
{
    switch (hit) {
    case HTLEFT:
    case HTRIGHT:
        return IDC_SIZEWE;
    case HTTOP:
    case HTBOTTOM:
        return IDC_SIZENS;
    case HTTOPLEFT:
    case HTBOTTOMRIGHT:
        return IDC_SIZENWSE;
    case HTTOPRIGHT:
    case HTBOTTOMLEFT:
        return IDC_SIZENESW;
    default:
        return 0;
    }
}

/* Whether a window other than the disabled one is of its thread and open to the person. */
static bool is_open_in_thread(const GuiWindow *candidate, uint32_t owner_tid)
{
    return candidate->owner_tid == owner_tid && candidate->visible &&
           (candidate->style & WS_DISABLED) == 0U;
}

/* The box to bring forward for the disabled window, or 0 if there is only the beep. */
static uint32_t box_to_bring_forward(const GuiWindow *disabled)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t chosen_hwnd = 0U;
    bool side_decided = false;
    uint32_t depth = 0U;
    const GuiWindow *candidate = gui_window_at_depth(windows, depth);

    while (candidate != NULL) {
        if (candidate->hwnd == disabled->hwnd) {
            /* What lies below outweighs all above, so the choice is open again from here.
               The one made above stands only if nothing below counts. */
            side_decided = false;
        } else if (!side_decided && is_open_in_thread(candidate, disabled->owner_tid)) {
            if (gui_window_owns(windows, disabled->hwnd, candidate)) {
                chosen_hwnd = candidate->hwnd;
                side_decided = true;
            } else if ((candidate->ex_style & WS_EX_TOPMOST) == 0U) {
                /* The person can go on in this window, so no box is forced on them. */
                chosen_hwnd = 0U;
                side_decided = true;
            }
        }
        depth++;
        candidate = gui_window_at_depth(windows, depth);
    }

    return chosen_hwnd;
}

/*
 * Pressing a window that is disabled gives the default beep, whichever button it
 * is. When it is the left one, the box that the window waits for is activated, and
 * before that the window itself goes on top, a move it is told of although it may
 * have been there already (Q21MBOX, mb_owner_click). With several such boxes,
 * which one is activated is PROVISIONAL.
 */
static void press_on_disabled(const GuiCall *call, const GuiWindow *window, uint32_t press)
{
    if (press == WM_LBUTTONDOWN) {
        /* Program code run below may destroy either window, so only handles are kept. */
        uint32_t disabled_hwnd = window->hwnd;
        uint32_t box_hwnd = box_to_bring_forward(window);

        if (box_hwnd != 0U) {
            (void) user32_set_window_pos(call, disabled_hwnd, HWND_TOP, 0, 0, 0, 0,
                                         SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            user32_activate(call, box_hwnd, WA_ACTIVE);
        }
    }
    (void) system_sound_request(MB_OK);
}

/*
 * The parent is asked first, and its TRUE is the answer. Otherwise the
 * cursor is set as Windows 95 sets it (Q37ICON hit): over a sizing border or
 * the size box the arrow for its sides, answering TRUE (Q15NCWIN); in a
 * client the class's cursor, if it has one, when the pointer is over the
 * window itself, not over a child asking first, which then sets its own (an
 * edit's I-beam); anywhere else the arrow. Those answer 0 (Q11CLICK).
 */
static uint32_t on_setcursor(const GuiCall *call, const GuiWindow *window, uint32_t wparam,
                             uint32_t lparam)
{
    uint32_t hit = lparam & 0xFFFFU;

    if (ask_parent(call, window, WM_SETCURSOR, wparam, lparam) != 0) {
        return TRUE;
    }
    if (hit == (uint16_t) HTERROR && gui_pointer_is_press(lparam >> 16)) {
        press_on_disabled(call, window, lparam >> 16);
    }

    uint32_t sizing = sizing_cursor(hit);

    if (sizing != 0) {
        user32_set_cursor(call, gui_cursor_system(sizing));
        return TRUE;
    }
    if (hit == HTCLIENT) {
        const GuiClass *window_class =
            gui_class_find_atom(&user32_desktop()->classes, window->owner_pid, window->class_atom,
                                window->class_instance);

        if (wparam == window->hwnd && window_class != NULL && window_class->cursor != 0) {
            user32_set_cursor(call, window_class->cursor);
        }
        return 0;
    }
    user32_set_cursor(call, user32_arrow_cursor());

    return 0;
}

/*
 * What Windows 95's default procedure answers (Q07HANDL): 1 for
 * WM_ERASEBKGND, WM_QUERYOPEN, WM_QUERYENDSESSION and WM_NCACTIVATE, the
 * title's length for WM_GETTEXTLENGTH, and 0 for the rest, WM_CLOSE having
 * destroyed the window first.
 */
uint32_t user32_def_window_proc(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                uint32_t wparam, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t result = 0;

    if (window == NULL) {
        return 0;
    }

    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) {
        return on_ctlcolor(call, message, wparam);
    }

    switch (message) {
    case WM_SHOWWINDOW:
        on_showwindow(call, window, hwnd, wparam, lparam);
        break;
    case WM_SETREDRAW:
        /*
         * Redrawing off makes the window invisible without hiding it, and on
         * makes it visible again, with nothing drawn either way: the program
         * asks for the paint it wants after (Q30DRAW, setredraw_off and
         * setredraw_on). Made visible so, it owes its whole frame to that
         * paint (setredraw_on: NCPAINT 1).
         */
        if (wparam != 0 && !window->visible) {
            window->frame_whole = true;
        }
        window->visible = wparam != 0;
        break;
    case WM_NCCREATE:
        result = on_nccreate(window, lparam);
        break;
    case WM_NCCALCSIZE:
        /*
         * A menu bar's owner-drawn items are asked their size the first time
         * the frame is reckoned with them (Q39ODRAW menu_bar: inside
         * SetMenu's WM_NCCALCSIZE, not DrawMenuBar's); the bar's height
         * does not follow them.
         */
        if (window->menu != 0) {
            user32_menu_measure(call, hwnd, window->menu, false);
            window = user32_window(hwnd);
            if (window == NULL) {
                return 0;
            }
        }
        result = on_nccalcsize(window, lparam);
        break;
    case WM_NCACTIVATE:
        result = on_ncactivate(call, window, hwnd, wparam);
        break;
    case WM_ACTIVATE:
        result = on_activate(call, hwnd, wparam);
        break;
    case WM_GETTEXT:
        result = on_gettext(hwnd, window, wparam, lparam);
        break;
    case WM_GETTEXTLENGTH:
        result = (uint32_t) strlen(text_of(hwnd, window));
        break;
    case WM_SETTEXT:
        result = on_settext(call, window, hwnd, lparam);
        break;
    case WM_GETICON:
        result =
            wparam == ICON_SMALL ? window->icon_small : (wparam == ICON_BIG ? window->icon_big : 0);
        break;
    case WM_SETICON:
        result = on_seticon(call, window, hwnd, wparam, lparam);
        break;
    case WM_NCHITTEST:
        result = on_nchittest(window, lparam);
        break;
    case WM_WINDOWPOSCHANGING:
        on_windowposchanging(call, window, hwnd, lparam);
        break;
    case WM_WINDOWPOSCHANGED:
        on_windowposchanged(call, window, hwnd, lparam);
        break;
    case WM_MOUSEACTIVATE:
        /*
         * A press on the caption activates its window as it is handled, not
         * before (Q100FOC, nf_click; Q41MDIB, icon_click).
         */
        result = ask_parent(call, window, message, wparam, lparam);
        if (result == 0) {
            result = lparam == pack(HTCAPTION, WM_LBUTTONDOWN) ? MA_NOACTIVATE : MA_ACTIVATE;
        }
        break;
    case WM_SETCURSOR:
        result = on_setcursor(call, window, wparam, lparam);
        break;
    case WM_CLOSE:
        user32_destroy_window(call, hwnd);
        break;
    case WM_NCPAINT:
        user32_paint_nonclient(call, hwnd, false);
        break;
    case WM_PAINT:
        /* Painting nothing still validates, so the paint is not asked for again. */
        on_paint(call, hwnd);
        break;
    case WM_ERASEBKGND:
        result = on_erasebkgnd(call, window, wparam);
        break;
    case WM_QUERYOPEN:
    case WM_QUERYENDSESSION:
        result = TRUE;
        break;
    case WM_SYSCHAR:
    case WM_SYSKEYUP:
        ask_for_menu(call, hwnd, message, wparam, lparam);
        break;
    case WM_NCLBUTTONDOWN:
        /*
         * A press on the menu bar, the system menu's icon or a scroll bar
         * asks for its loop as a system command (Q20MENU, Q27KMENU,
         * Q23SCROL).
         */
        if (wparam == HTMENU || wparam == HTSYSMENU) {
            user32_send(call, hwnd, WM_SYSCOMMAND, SC_MOUSEMENU | wparam, lparam, NULL);
        } else if (wparam == HTVSCROLL || wparam == HTHSCROLL) {
            user32_send(call, hwnd, WM_SYSCOMMAND,
                        (wparam == HTVSCROLL ? SC_VSCROLL : SC_HSCROLL) | wparam, lparam, NULL);
        } else {
            user32_caption_pressed(call, hwnd, wparam, lparam);
        }
        break;
    case WM_NCLBUTTONDBLCLK:
        on_nc_double_click(call, hwnd, wparam, lparam);
        break;
    case WM_RBUTTONUP:
        on_rbuttonup(call, window, lparam);
        break;
    case WM_NCRBUTTONDOWN:
        on_ncrbuttondown(call, hwnd, wparam, lparam);
        break;
    case WM_CONTEXTMENU:
        on_contextmenu(call, window, message, wparam, lparam);
        break;
    /*
     * Windows 95's own message, which Explorer sends the window of a task
     * button right-clicked: its system menu at the point on the screen,
     * Maximize the default (run 9's SHOTSA, A05).
     */
    case GUI_WM_POPUPSYSTEMMENU:
        user32_system_menu_at(call, hwnd, (int16_t) (lparam & 0xFFFFU), (int16_t) (lparam >> 16),
                              true);
        break;
    /*
     * The wheel goes from a child to its parent, as far up as it takes to find
     * a window that wants it (PROVISIONAL). With none, nothing happens.
     * Introduced in Windows NT 4.0; not in Windows 95.
     */
    case WM_MOUSEWHEEL:
        (void) ask_parent(call, window, message, wparam, lparam);
        break;
    case WM_KEYDOWN:
        menu_key = 0;
        break;
    case WM_KEYUP:
        on_keyup(call, hwnd, wparam);
        break;
    case WM_SYSCOMMAND:
        on_syscommand(call, hwnd, wparam, lparam);
        break;
    case WM_SYSKEYDOWN:
        on_syskeydown(call, window, wparam, lparam);
        break;
    case WM_NOTIFYFORMAT:
        /*
         * Every window here is an ANSI one, which is what a 4.70 control asking
         * its parent at creation is told (Q48CCA, track and updown). Asked to
         * ask again, a window answers nothing (PROVISIONAL: Windows 95 was only
         * measured asked).
         */
        result = lparam == NF_QUERY ? NFR_ANSI : 0U;
        break;
    default:
        break;
    }

    return result;
}

DWORD WINAPI u32_DefWindowProcA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;

    gui_gateway_enter(&call, gui_op_for_procedure(Msg, false, GuiOpDefWindowProc));

    uint32_t result = user32_def_window_proc(&call, hWnd, Msg, wParam, lParam);

    gui_gateway_leave(&call);

    return result;
}
