/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_screen.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * DefWindowProcA's modal loops (ADR-095): a window moved or sized with the
 * mouse. Each takes the capture and then the pointer's records from the
 * system's queue itself, one at a time, blocking while none waits; nothing
 * else is handed out while it runs, not even what was posted meanwhile
 * (Q15NCWIN, move). Like Windows 95's, a loop follows where the pointer is
 * rather than where each record says it was, so a drag queued whole comes
 * to one step, and it ends at the release.
 *
 * The window is not moved while it is dragged: an outline follows the
 * pointer, and the window goes there, once, when the button is let go, as
 * Windows 95 did unless its Plus! pack said otherwise.
 */

#define WM_SIZING 0x0214U
#define WM_MOVING 0x0216U
#define WM_ENTERSIZEMOVE 0x0231U
#define WM_EXITSIZEMOVE 0x0232U

#define SWP_TO_TOP (SWP_NOSIZE | SWP_NOMOVE)

static POINT point_of(uint32_t lparam)
{
    POINT point = {(int16_t) (lparam & 0xFFFFU), (int16_t) (lparam >> 16)};

    return point;
}

static POINT pointer_now(void)
{
    const GuiPointer *pointer = &user32_desktop()->pointer;
    POINT point = {pointer->x, pointer->y};

    return point;
}

static bool same_rect(RECT a, RECT b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

/* The loop holds the capture quietly: no window had it to be told it went. */
static void hold_capture(uint32_t hwnd)
{
    user32_desktop()->capture = hwnd;
}

/* What a loop that hands its input to no filter passes as its code. */
#define NO_FILTER 0xFFFFFFFFU

/*
 * The next record for the loop, waiting for one; false when the window is
 * gone. A record the message filters take is forgotten (PROVISIONAL).
 */
static bool next_input(const GuiCall *call, uint32_t hwnd, uint32_t filter, GuiInputRecord *record,
                       bool *escape)
{
    for (;;) {
        if (user32_window(hwnd) == NULL) {
            return false;
        }
        if (user32_take_tracked_input(record, escape)) {
            if (filter != NO_FILTER && user32_filter_record(call, record, hwnd, filter)) {
                *escape = false;
                continue;
            }
            return true;
        }
        user32_wait_for_input(call);
    }
}

/* A rectangle the program is told about in a message, and may change. */
static RECT ask_rect(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                     RECT rect)
{
    uint32_t address = 0;
    RECT answered;

    if (!user32_send_with(call, hwnd, message, wparam, &rect, sizeof(rect), &address, NULL) ||
        !process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        return rect;
    }

    return answered;
}

MINMAXINFO user32_proposed_limits(const GuiWindow *window)
{
    const GuiWindow *parent =
        window != NULL ? gui_window_parent(&user32_desktop()->windows, window) : NULL;
    /* One without a caption fills the screen, a taskbar or not (user.made_maximized). */
    bool captioned = window != NULL && (window->style & WS_CAPTION) == WS_CAPTION;
    RECT area = captioned ? user32_desktop()->work_area : gui_screen_rect();

    if (parent != NULL) {
        area = gui_rect_offset(parent->client, -parent->client.left, -parent->client.top);
    }

    return window != NULL ? gui_frame_minmax(window->style, window->ex_style, area)
                          : gui_frame_minmax(0, 0, area);
}

static MINMAXINFO ask_limits(const GuiCall *call, uint32_t hwnd)
{
    MINMAXINFO limits = user32_proposed_limits(user32_window(hwnd));
    MINMAXINFO answered;
    uint32_t address = 0;

    if (user32_send_with(call, hwnd, WM_GETMINMAXINFO, 0, &limits, sizeof(limits), &address,
                         NULL) &&
        process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        return answered;
    }

    return limits;
}

/*
 * The window is not dragged until the pointer moves with the button down:
 * released where it was pressed, the window is only brought to the top
 * (Q15NCWIN, move_still). Either way the capture goes.
 */
static bool wait_for_drag(const GuiCall *call, uint32_t hwnd, POINT start)
{
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (;;) {
        if (!next_input(call, hwnd, USER32_MSGF_MOVE, &record, &escape)) {
            return false;
        }

        POINT now = pointer_now();

        if (escape || record.message == WM_LBUTTONUP) {
            user32_release_capture(call);
            return false;
        }
        if (now.x != start.x || now.y != start.y) {
            user32_release_capture(call);
            return true;
        }
    }
}

/*
 * SC_MOVE from the mouse: GETMINMAXINFO and ENTERSIZEMOVE, then WM_MOVING
 * each time the outline would move, the first time at once since the
 * pointer has already moved, the program free to change where it
 * goes; at the release the capture goes, the window moves with SWP_NOSIZE,
 * and EXITSIZEMOVE ends it (Q15NCWIN, move). Escape leaves the window where
 * it was (PROVISIONAL: the probe's Escape came after its release).
 */
static void track_move(const GuiCall *call, uint32_t hwnd, POINT start)
{
    if (!wait_for_drag(call, hwnd, start)) {
        const GuiWindow *window = user32_window(hwnd);

        if (window == NULL) {
            return;
        }
        /*
         * Brought to the top, a minimized window opens its system menu too,
         * a child's by '-', as Alt+- does (Q41MDIB, icon_click), any other's
         * by ' ' (PROVISIONAL).
         */
        user32_place_window(call, hwnd, window->window, SWP_TO_TOP);
        window = user32_window(hwnd);
        if (window != NULL && (window->style & WS_MINIMIZE) != 0) {
            user32_send(call, hwnd, WM_SYSCOMMAND, SC_KEYMENU,
                        (window->style & WS_CHILD) != 0 ? '-' : ' ', NULL);
        }
        return;
    }

    (void) ask_limits(call, hwnd);
    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    RECT last = original;
    bool cancelled = false;
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (;;) {
        POINT now = pointer_now();
        RECT wanted = gui_rect_offset(original, now.x - start.x, now.y - start.y);

        if (!same_rect(wanted, last)) {
            last = ask_rect(call, hwnd, WM_MOVING, 9, wanted);
            user32_show_outline(last);
        }

        if (!next_input(call, hwnd, USER32_MSGF_MOVE, &record, &escape)) {
            user32_hide_outline();
            return;
        }
        if (escape) {
            cancelled = true;
            break;
        }
        if (record.message == WM_LBUTTONUP) {
            break;
        }
    }

    user32_hide_outline();
    user32_release_capture(call);
    if (!cancelled && !same_rect(last, original)) {
        user32_place_window(call, hwnd, last, SWP_NOSIZE);
    }
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

static int32_t clamp(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}

/*
 * The edges SC_SIZE names follow the pointer; the size stays within the
 * track limits, the edge that did not move holding still.
 */
static RECT resized(RECT original, uint32_t edge, int32_t dx, int32_t dy, const MINMAXINFO *limits)
{
    bool left = edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT;
    bool right = edge == WMSZ_RIGHT || edge == WMSZ_TOPRIGHT || edge == WMSZ_BOTTOMRIGHT;
    bool top = edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT;
    bool bottom = edge == WMSZ_BOTTOM || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_BOTTOMRIGHT;
    RECT rect = original;

    rect.left += left ? dx : 0;
    rect.right += right ? dx : 0;
    rect.top += top ? dy : 0;
    rect.bottom += bottom ? dy : 0;

    int32_t width =
        clamp(rect.right - rect.left, limits->ptMinTrackSize.x, limits->ptMaxTrackSize.x);
    int32_t height =
        clamp(rect.bottom - rect.top, limits->ptMinTrackSize.y, limits->ptMaxTrackSize.y);

    if (left) {
        rect.left = rect.right - width;
    } else {
        rect.right = rect.left + width;
    }
    if (top) {
        rect.top = rect.bottom - height;
    } else {
        rect.bottom = rect.top + height;
    }

    return rect;
}

/*
 * SC_SIZE from the mouse: no wait for a drag, GETMINMAXINFO, what the window
 * and its children owe painted, and ENTERSIZEMOVE; WM_SIZING as it starts,
 * each time the outline would change and once more at the release, then the
 * capture goes, the window takes the new rectangle and EXITSIZEMOVE ends it
 * (Q15NCWIN, size_corner, size_left). Escape places it again where it was,
 * which tells it WM_WINDOWPOSCHANGING alone (Q32SBAR, grip_press).
 */
static void track_size(const GuiCall *call, uint32_t hwnd, uint32_t edge, POINT start)
{
    MINMAXINFO limits = ask_limits(call, hwnd);

    user32_update_family(call, hwnd);
    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    RECT last = original;
    bool cancelled = false;
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (bool first = true;; first = false) {
        POINT now = pointer_now();
        RECT wanted = resized(original, edge, now.x - start.x, now.y - start.y, &limits);

        if (first || !same_rect(wanted, last)) {
            last = ask_rect(call, hwnd, WM_SIZING, edge, wanted);
            user32_show_outline(last);
        }

        if (!next_input(call, hwnd, USER32_MSGF_SIZE, &record, &escape)) {
            user32_hide_outline();
            return;
        }
        if (escape) {
            cancelled = true;
            break;
        }
        if (record.message == WM_LBUTTONUP) {
            now = pointer_now();
            last = ask_rect(call, hwnd, WM_SIZING, edge,
                            resized(original, edge, now.x - start.x, now.y - start.y, &limits));
            break;
        }
    }

    user32_hide_outline();
    user32_release_capture(call);
    user32_place_window(call, hwnd, cancelled ? original : last, 0);
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

/* How far an arrow moves the outline or an edge (Q27KMENU, kbd_move and kbd_size). */
#define KEY_STEP 9

/* The pointer goes where the keyboard's loop puts it, and the cursor with it. */
static void place_pointer(POINT at)
{
    GuiPointer *pointer = &user32_desktop()->pointer;

    pointer->x = at.x;
    pointer->y = at.y;
    user32_move_cursor();
}

/*
 * The next key pressed, waiting for one; every other record is taken and
 * forgotten, so a release is not left for the window, and the mouse does
 * nothing (PROVISIONAL: not measured). False when the window went.
 */
static bool next_key(const GuiCall *call, uint32_t hwnd, uint32_t filter, uint32_t *vk_out)
{
    for (;;) {
        GuiInputRecord record;

        if (user32_window(hwnd) == NULL) {
            return false;
        }
        if (!user32_peek_input(&record)) {
            user32_wait_for_input(call);
            continue;
        }
        user32_drop_input();
        if (user32_filter_record(call, &record, hwnd, filter)) {
            continue;
        }
        if (record.message == WM_KEYDOWN || record.message == WM_SYSKEYDOWN) {
            *vk_out = record.vk;
            return true;
        }
    }
}

static int32_t step_of(uint32_t vk, uint32_t less, uint32_t more)
{
    return vk == less ? -KEY_STEP : vk == more ? KEY_STEP : 0;
}

/*
 * SC_MOVE from the keyboard (Q27KMENU, kbd_move): GETMINMAXINFO, the
 * pointer put in the middle of the caption and hit-tested there,
 * ENTERSIZEMOVE and a cursor asked for on no part of the window. Each arrow
 * moves the outline and the pointer 9 pixels, telling WM_MOVING twice,
 * for the key and for the pointer. Enter lets the capture go and moves the
 * window; Esc lets it go and asks for the window where it was, which
 * changes nothing; EXITSIZEMOVE ends it either way.
 */
static void key_move(const GuiCall *call, uint32_t hwnd)
{
    (void) ask_limits(call, hwnd);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    RECT client = gui_frame_client(window->style, window->ex_style, original);
    int32_t caption_top = original.top + gui_frame_width(window->style, window->ex_style);
    POINT at = {(original.left + original.right) / 2,
                caption_top + (client.top - caption_top) / 2 - 1};
    RECT last = original;
    bool cancelled = false;
    uint32_t vk;

    /*
     * The pointer goes onto the window, which holds it from here on, so its
     * thread's cursor is the screen's wherever the pointer was before.
     */
    place_pointer(at);
    user32_pointer_taken(call);
    user32_send(call, hwnd, WM_NCHITTEST, 0, pack(at.x, at.y), NULL);
    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);
    user32_send(call, hwnd, WM_SETCURSOR, hwnd, pack(HTNOWHERE, WM_MOUSEMOVE), NULL);
    /* Moved by keys, the window shows the four-way arrow (PROVISIONAL: never read back). */
    user32_set_cursor(call, gui_cursor_system(IDC_SIZEALL));
    hold_capture(hwnd);
    for (;;) {
        if (!next_key(call, hwnd, USER32_MSGF_MOVE, &vk)) {
            user32_hide_outline();
            return;
        }
        if (vk == VK_ESCAPE || vk == VK_RETURN) {
            cancelled = vk == VK_ESCAPE;
            break;
        }

        int32_t dx = step_of(vk, VK_LEFT, VK_RIGHT);
        int32_t dy = step_of(vk, VK_UP, VK_DOWN);

        if (dx == 0 && dy == 0) {
            continue;
        }
        at.x += dx;
        at.y += dy;
        place_pointer(at);
        last = ask_rect(call, hwnd, WM_MOVING, 9, gui_rect_offset(last, dx, dy));
        last = ask_rect(call, hwnd, WM_MOVING, 9, last);
        user32_show_outline(last);
    }

    user32_hide_outline();
    user32_release_capture(call);
    user32_place_window(call, hwnd, cancelled ? original : last, SWP_NOSIZE);
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

/* The sizing border named by the edges chosen, -1, 0 or 1 across and down. */
static uint32_t edge_hit(int32_t across, int32_t down)
{
    static const uint32_t hits[3][3] = {
        {HTTOPLEFT, HTTOP, HTTOPRIGHT},
        {HTLEFT, HTNOWHERE, HTRIGHT},
        {HTBOTTOMLEFT, HTBOTTOM, HTBOTTOMRIGHT},
    };

    return hits[down + 1][across + 1];
}

/*
 * SC_SIZE from the keyboard (Q27KMENU, kbd_size): GETMINMAXINFO, the
 * pointer put in the middle of the window, hit-tested there and its cursor
 * asked for, then ENTERSIZEMOVE. An arrow on an axis with no edge chosen yet
 * chooses that edge: the cursor asked for on that border, the pointer put on
 * it, WM_SIZING twice with nothing changed. Later arrows on that axis move
 * the edge 9 pixels. Enter sizes the window; Esc asks for it where it was
 * (PROVISIONAL: as a move's Esc does).
 */
static void key_size(const GuiCall *call, uint32_t hwnd)
{
    MINMAXINFO limits = ask_limits(call, hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    POINT at = {(original.left + original.right) / 2, (original.top + original.bottom) / 2};
    RECT last = original;
    int32_t across = 0;
    int32_t down = 0;
    int32_t dx = 0;
    int32_t dy = 0;
    uint32_t hit = HTNOWHERE;
    bool cancelled = false;
    uint32_t vk;

    place_pointer(at);
    user32_pointer_taken(call);
    user32_send(call, hwnd, WM_NCHITTEST, 0, pack(at.x, at.y), &hit);
    user32_send(call, hwnd, WM_SETCURSOR, hwnd, pack((int32_t) hit, WM_MOUSEMOVE), NULL);
    /* Sized by keys, the four-way arrow until a key picks a side (PROVISIONAL, as moving). */
    user32_set_cursor(call, gui_cursor_system(IDC_SIZEALL));
    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);
    hold_capture(hwnd);
    for (;;) {
        if (!next_key(call, hwnd, USER32_MSGF_SIZE, &vk)) {
            user32_hide_outline();
            return;
        }
        if (vk == VK_ESCAPE || vk == VK_RETURN) {
            cancelled = vk == VK_ESCAPE;
            break;
        }

        int32_t step_x = step_of(vk, VK_LEFT, VK_RIGHT);
        int32_t step_y = step_of(vk, VK_UP, VK_DOWN);

        if (step_x == 0 && step_y == 0) {
            continue;
        }
        if (step_x != 0 && across == 0) {
            across = step_x < 0 ? -1 : 1;
        } else if (step_y != 0 && down == 0) {
            down = step_y < 0 ? -1 : 1;
        } else {
            dx += step_x;
            dy += step_y;
        }

        uint32_t border = edge_hit(across, down);
        uint32_t edge = border - HTLEFT + WMSZ_LEFT;
        RECT wanted = resized(original, edge, dx, dy, &limits);

        at.x = across < 0 ? wanted.left : across > 0 ? wanted.right : at.x;
        at.y = down < 0 ? wanted.top : down > 0 ? wanted.bottom : at.y;
        user32_send(call, hwnd, WM_SETCURSOR, hwnd, pack((int32_t) border, WM_MOUSEMOVE), NULL);
        place_pointer(at);
        last = ask_rect(call, hwnd, WM_SIZING, edge, wanted);
        last = ask_rect(call, hwnd, WM_SIZING, edge, last);
        user32_show_outline(last);
    }

    user32_hide_outline();
    user32_release_capture(call);
    if (cancelled) {
        user32_place_window(call, hwnd, original, SWP_NOSIZE);
    } else {
        user32_place_window(call, hwnd, last, 0);
    }
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

/*
 * Only a loop entered through an operation that may block can wait for
 * input. The low bits of SC_MOVE and SC_SIZE name what the mouse pressed;
 * 0 is the keyboard's, from the system menu (Q27KMENU).
 */
bool user32_track_system_command(const GuiCall *call, uint32_t hwnd, uint32_t command,
                                 uint32_t lparam)
{
    uint32_t source = command & ~SC_COMMAND_MASK;
    uint32_t which = command & SC_COMMAND_MASK;

    if (!gui_op_may_block(call->op) || (which != SC_MOVE && which != SC_SIZE)) {
        return false;
    }

    /*
     * The thread's WH_CBT hook may refuse the move or size, handed the
     * window's rectangle on the screen as it is before (ADR-248; Windows
     * NT asks once the loop knows where the window goes, PROVISIONAL).
     */
    const GuiWindow *window = user32_window(hwnd);
    RECT before = window != NULL ? window->window : (RECT) {0, 0, 0, 0};

    if (user32_cbt(call, USER32_HCBT_MOVESIZE, hwnd, 0, &before, sizeof(before)) != 0) {
        return true;
    }
    if (source == 0) {
        if (which == SC_MOVE) {
            key_move(call, hwnd);
        } else {
            key_size(call, hwnd);
        }
        return true;
    }
    if (which == SC_MOVE) {
        track_move(call, hwnd, point_of(lparam));
    } else {
        track_size(call, hwnd, source, point_of(lparam));
    }

    return true;
}

/* The button is drawn again only when it changes. */
static void push_button(uint32_t hwnd, uint32_t hit)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->caption_pushed != hit) {
        window->caption_pushed = hit;
        user32_paint_caption_buttons(hwnd);
    }
}

/*
 * A caption button held down is pushed while the pointer is over it and
 * raised while it is not; letting go over it is what presses it. Nothing is
 * sent until the capture goes (Q15NCWIN, close_out). What it looks like
 * pushed was not measured (PROVISIONAL); Escape lets it go unpressed.
 */
static bool track_caption_button(const GuiCall *call, uint32_t hwnd, uint32_t hit)
{
    GuiInputRecord record;
    bool escape;
    bool inside = true;

    hold_capture(hwnd);
    push_button(hwnd, hit);
    for (;;) {
        if (!next_input(call, hwnd, NO_FILTER, &record, &escape)) {
            return false;
        }

        const GuiWindow *window = user32_window(hwnd);
        POINT now = pointer_now();

        inside = !escape && gui_frame_hit_test(window->style, user32_caption_ex_style(window),
                                               window->window, window->client, now.x, now.y) == hit;
        push_button(hwnd, inside ? hit : 0);
        if (escape || record.message == WM_LBUTTONUP) {
            break;
        }
    }

    push_button(hwnd, 0);
    user32_release_capture(call);

    return inside;
}

static uint32_t button_command(const GuiWindow *window, uint32_t hit)
{
    switch (hit) {
    case HTCLOSE:
        return SC_CLOSE;
    case HTMINBUTTON:
        return (window->style & WS_MINIMIZE) != 0 ? SC_RESTORE : SC_MINIMIZE;
    default:
        return (window->style & WS_MAXIMIZE) != 0 ? SC_RESTORE : SC_MAXIMIZE;
    }
}

bool user32_caption_activates(const GuiCall *call, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    uint32_t top = gui_window_root(&state->windows, window)->hwnd;

    user32_activate(call, top, WA_CLICKACTIVE);

    return state->active == top && user32_window(hwnd) != NULL;
}

/*
 * A press on the caption activates the window it is of, as a click in its
 * client does (Q100FOC, nf_click), then asks to move it; one on a sizing
 * border asks to size it by that edge, both as WM_SYSCOMMAND with the point
 * (Q15NCWIN); a maximized window does neither (drag_max). A caption button
 * pressed and let go over it asks for what it is for, with the point it
 * was let go at (close, maximize, restore). A minimize or maximize button
 * the style does not ask for, drawn embossed, takes no press, as Wine's
 * NC_TrackMinMaxBox ignores one, and neither does a grayed close box
 * (PROVISIONAL: neither measured).
 */
void user32_caption_pressed(const GuiCall *call, uint32_t hwnd, uint32_t hit, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (hit == HTCAPTION && !user32_caption_activates(call, hwnd))) {
        return;
    }

    window = user32_window(hwnd);

    bool maximized = (window->style & WS_MAXIMIZE) != 0;

    if (hit == HTCAPTION && !maximized) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, lparam, NULL);
    } else if (hit >= HTLEFT && hit <= HTBOTTOMRIGHT && !maximized) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_SIZE | (hit - HTLEFT + WMSZ_LEFT), lparam, NULL);
    } else if (hit == HTHELP && gui_op_may_block(call->op)) {
        /*
         * The "?" button is pushed and let go as the others are; what its
         * press then asks for, the help mode, was never measured, and
         * nothing is sent (PROVISIONAL).
         */
        (void) track_caption_button(call, hwnd, hit);
    } else if (((hit == HTCLOSE && !window->close_grayed) ||
                (hit == HTMAXBUTTON && (window->style & WS_MAXIMIZEBOX) != 0) ||
                (hit == HTMINBUTTON && (window->style & WS_MINIMIZEBOX) != 0)) &&
               gui_op_may_block(call->op) && track_caption_button(call, hwnd, hit)) {
        window = user32_window(hwnd);
        if (window != NULL) {
            POINT now = pointer_now();

            user32_send(call, hwnd, WM_SYSCOMMAND, button_command(window, hit), pack(now.x, now.y),
                        NULL);
        }
    }
}

/*
 * A double click on the caption is a press too: the capture is held until
 * the button is let go, which nothing else is told of, and only then does
 * the window maximize or restore, with the caption's code in the command's
 * low bits (Q23SCROL, dbl_caption). What a drag after the second press does
 * was not measured; it is waited out (PROVISIONAL).
 */
void user32_caption_double_clicked(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    /* A minimized window is restored, whatever its boxes (Q41MDIB, icon_dbl: SC_RESTORE). */
    if (window == NULL || (window->style & (WS_MAXIMIZEBOX | WS_MINIMIZE)) == 0) {
        return;
    }
    if (gui_op_may_block(call->op)) {
        GuiInputRecord record;
        bool escape;

        hold_capture(hwnd);
        while (next_input(call, hwnd, NO_FILTER, &record, &escape) && !escape &&
               record.message != WM_LBUTTONUP) {
        }
        user32_release_capture(call);
    }

    window = user32_window(hwnd);
    if (window != NULL) {
        uint32_t command =
            (window->style & (WS_MAXIMIZE | WS_MINIMIZE)) != 0 ? SC_RESTORE : SC_MAXIMIZE;

        user32_send(call, hwnd, WM_SYSCOMMAND, command | HTCAPTION, lparam, NULL);
    }
}

MINMAXINFO user32_min_max_info(const GuiCall *call, uint32_t hwnd)
{
    return ask_limits(call, hwnd);
}
