/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "draw.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "served.h"
#include "user32_internal.h"

/* The arrow's handle, which every thread starts with (gui_icon). */
#define ARROW_CURSOR 0x1500U

/* The pointer's owner over the bare desktop, a thread ID no thread has. */
#define POINTER_DESKTOP 0xFFFFFFFFU

/*
 * The software cursor (ADR-084). It is only ever changed here, at a safe
 * point or inside one drawing call, so nothing can draw while it is half
 * moved.
 */
static uint32_t drawing_depth;
static bool hidden_for_drawing;
/* What the drawing now open covers, which a display server is told at its end (ADR-402). */
static RECT drawing_bounds;

/* The cursor's box as it was drawn, for a display server (ADR-402). */
static void damage_cursor(const GfxCursor *cursor)
{
    if (cursor->shown) {
        display_damage(cursor->saved_rect.left, cursor->saved_rect.top, cursor->saved_rect.right,
                       cursor->saved_rect.bottom);
    }
}

static void cursor_hide(GfxCursor *cursor, GfxSurface *surface)
{
    damage_cursor(cursor);
    gfx_cursor_hide(cursor, surface);
    display_pointer(false, cursor->x, cursor->y, cursor->image);
}

/*
 * The cursor taken off the desktop's surface for a drawing there. The pointer
 * a display server draws over an exclusive program's buffer stays: the drawing
 * never reaches the screen, and the pointer would be put back as it was (ADR-415).
 */
static void cursor_hide_for_drawing(GfxCursor *cursor, GfxSurface *surface)
{
    damage_cursor(cursor);
    gfx_cursor_hide(cursor, surface);
}

static void cursor_show(GfxCursor *cursor, GfxSurface *surface, int32_t x, int32_t y)
{
    gfx_cursor_show(cursor, surface, x, y);
    damage_cursor(cursor);
    /* Over an exclusive program's buffer the server draws it, as a card's cursor (ADR-415). */
    display_pointer(cursor->shown, cursor->x, cursor->y, cursor->image);
}

/*
 * The cursor the screen shows, and ShowCursor's count, which shows it from 0
 * up (Q19DRAW); a NULL cursor hides it. Each thread keeps the cursor it set
 * (its queue's); the screen shows the one of the thread whose window took
 * the pointer's last record, as Windows 95 keeps a cursor per input queue
 * (Q37ICON h_desktop: GetCursor still says sizenwse once the pointer is over
 * the desktop). Over the bare desktop the pointer is the desktop's, and the
 * screen shows the desktop window's class cursor, the arrow, whatever any
 * thread sets until one of its windows takes the pointer again
 * (PROVISIONAL: the screen's cursor cannot be read back). Until the pointer
 * is anyone's, whoever sets a cursor shows it. ShowCursor's count is the
 * system's (PROVISIONAL: Windows 95 kept it per queue too, which no probe
 * told apart).
 */
static uint32_t shown_cursor = ARROW_CURSOR;
static uint32_t pointer_tid;
static int32_t display_count;

static bool cursor_wanted(void)
{
    return display_count >= 0 && shown_cursor != 0;
}

/* The picture a cursor handle draws: a destroyed one's is the arrow. */
static const GfxIconImage *shown_image(void)
{
    const GfxIconImage *image = user32_icon_image(shown_cursor);

    return image != NULL ? image : gfx_cursor_system(GfxCursorArrow);
}

/* The screen's cursor in another shape: taken off in its old one and put back in its new. */
static void reshape(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();
    const GfxIconImage *image = shown_image();

    if (state->cursor.image == image) {
        user32_move_cursor();
        return;
    }
    if (surface != NULL && state->cursor.shown) {
        cursor_hide(&state->cursor, surface);
    }
    gfx_cursor_set(&state->cursor, image);
    user32_move_cursor();
}

static void show(uint32_t cursor)
{
    shown_cursor = cursor;
    reshape();
}

/*
 * A picture about to be freed while the screen's cursor draws it, by
 * DestroyCursor or its process's end: taken off in its own shape while that
 * is still there, and put back as the arrow, what shown_image answers for a
 * handle that is gone. Taken off later, it would be put back at a hot spot of
 * nothing, from the wrong part of what it saved.
 */
void user32_cursor_image_going(const GfxIconImage *image)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (state->cursor.image != image) {
        return;
    }
    if (surface != NULL && state->cursor.shown) {
        cursor_hide(&state->cursor, surface);
    }
    gfx_cursor_set(&state->cursor, gfx_cursor_system(GfxCursorArrow));
    if (drawing_depth == 0) {
        user32_move_cursor();
    }
}

uint32_t user32_set_cursor(const GuiCall *call, uint32_t cursor)
{
    uint32_t *mine = user32_thread_cursor(call->context.pid, call->context.tid);
    uint32_t previous;

    if (mine == NULL) {
        return 0;
    }
    previous = *mine;
    *mine = cursor;
    if (pointer_tid == 0 || user32_same_input(pointer_tid, call->context.tid)) {
        show(cursor);
    }

    return previous;
}

/* The pointer's record was taken by one of the caller's windows: its cursor is the screen's. */
void user32_pointer_taken(const GuiCall *call)
{
    uint32_t *mine;

    if (pointer_tid == call->context.tid) {
        return;
    }
    pointer_tid = call->context.tid;
    mine = user32_thread_cursor(call->context.pid, call->context.tid);
    if (mine != NULL) {
        show(*mine);
    }
}

void user32_pointer_on_desktop(void)
{
    pointer_tid = POINTER_DESKTOP;
    show(ARROW_CURSOR);
}

/*
 * A drag outline is drawn over everything, the cursor aside, by inverting
 * a halftone band as wide as a sizing frame (PROVISIONAL: its pixels could
 * not be read back on Windows 95, whose screen is locked while it drags).
 * Like the cursor, it is taken off before anything is drawn under it and put
 * back after, so nothing drawn meanwhile is left inverted.
 */
static RECT outline;
static bool outline_shown;
static bool outline_hidden_for_drawing;

static void invert_outline(GfxSurface *surface)
{
    int32_t width = GUI_FRAME_THICK;
    GfxRect band[4] = {
        gfx_rect(outline.left, outline.top, outline.right, outline.top + width),
        gfx_rect(outline.left, outline.bottom - width, outline.right, outline.bottom),
        gfx_rect(outline.left, outline.top + width, outline.left + width, outline.bottom - width),
        gfx_rect(outline.right - width, outline.top + width, outline.right, outline.bottom - width),
    };

    for (uint32_t index = 0; index < 4; index++) {
        gfx_invert_halftone(surface, NULL, band[index], 0);
    }
    display_damage(outline.left, outline.top, outline.right, outline.bottom);
}

static bool touches_outline(RECT bounds)
{
    return outline_shown && !gui_rect_is_empty(gui_rect_intersect(bounds, outline));
}

/*
 * The carets (ADR-131): one per thread, kept with its queue. Each is inverted
 * over the screen where its window's visible region lets it be, and the
 * region it was inverted in is kept, so that taking it off undoes exactly
 * what putting it on did whatever moved since. Like the outline, a caret is
 * taken off around any drawing under it and put back after. They blink
 * every GetCaretBlinkTime where blinking is asked for; the test kernel leaves
 * them lit so that a frame does not depend on when it is taken.
 */
#define CARET_BLINK_MS_DEFAULT 500U
#define MILLISECONDS_PER_TICK 10U

typedef struct CaretShown
{
    bool drawn;
    bool hidden_for_drawing;
    /* Changed while a drawing was open: put right as that drawing ends. */
    bool changed;
    gui_caret_kind_t kind;
    GuiRegion region;
} CaretShown;

/* One for each queue, taken at boot as the queues are. */
static CaretShown *carets_shown;
static bool caret_blinks;
static uint32_t caret_blink_ms = CARET_BLINK_MS_DEFAULT;

bool user32_carets_boot(PhysAllocator *allocator)
{
    carets_shown = user32_take_zeroed(allocator, USER32_QUEUE_CAPACITY * sizeof(*carets_shown));

    return carets_shown != NULL;
}

static bool touches_caret(const CaretShown *shown, RECT bounds)
{
    return shown->drawn &&
           !gui_rect_is_empty(gui_rect_intersect(bounds, gui_region_bounds(&shown->region)));
}

static void invert_caret(GfxSurface *surface, const CaretShown *shown)
{
    for (uint32_t index = 0; index < shown->region.count; index++) {
        RECT rect = shown->region.rects[index];
        GfxRect area = gfx_rect(rect.left, rect.top, rect.right, rect.bottom);

        if (shown->kind == GuiCaretGray) {
            gfx_invert_halftone(surface, NULL, area, 0);
        } else {
            gfx_invert_rect(surface, NULL, area);
        }
        display_damage(rect.left, rect.top, rect.right, rect.bottom);
    }
}

static void caret_draw(GfxSurface *surface, uint32_t slot);

static void caret_undraw(GfxSurface *surface, uint32_t slot)
{
    CaretShown *shown = &carets_shown[slot];

    if (shown->drawn) {
        invert_caret(surface, shown);
        shown->drawn = false;
    }
}

/* Carets are taken off only for a drawing, never for a read of the screen. */
static void begin(const GuiRegion *region, const RECT *read, bool carets)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (drawing_depth++ != 0 || surface == NULL) {
        return;
    }

    RECT bounds = gui_region_bounds(region);

    if (read != NULL) {
        bounds = gui_rect_union(bounds, *read);
    }
    drawing_bounds = bounds;
    /* A read of the screen, which takes no caret off, draws nothing. */
    user32_exclusive_drawing(carets ? region : NULL);
    if (gfx_cursor_covers(&state->cursor,
                          gfx_rect(bounds.left, bounds.top, bounds.right, bounds.bottom))) {
        cursor_hide_for_drawing(&state->cursor, surface);
        hidden_for_drawing = true;
    }
    if (touches_outline(bounds)) {
        invert_outline(surface);
        outline_hidden_for_drawing = true;
    }
    for (uint32_t slot = 0; carets && slot < USER32_QUEUE_CAPACITY; slot++) {
        if (touches_caret(&carets_shown[slot], bounds)) {
            caret_undraw(surface, slot);
            carets_shown[slot].hidden_for_drawing = true;
        }
    }
}

void user32_read_begin(const GuiRegion *region)
{
    begin(region, NULL, false);
}

void user32_draw_begin(const GuiRegion *region)
{
    begin(region, NULL, true);
}

void user32_draw_begin_from(const GuiRegion *region, RECT source)
{
    begin(region, &source, true);
}

void user32_draw_end(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (drawing_depth == 0 || --drawing_depth != 0) {
        return;
    }

    for (uint32_t slot = 0; slot < USER32_QUEUE_CAPACITY; slot++) {
        CaretShown *shown = &carets_shown[slot];

        if (shown->changed && surface != NULL) {
            caret_undraw(surface, slot);
            shown->hidden_for_drawing = true;
        }
        shown->changed = false;
        if (shown->hidden_for_drawing && surface != NULL) {
            caret_draw(surface, slot);
        }
        shown->hidden_for_drawing = false;
    }
    if (outline_hidden_for_drawing && surface != NULL) {
        invert_outline(surface);
    }
    outline_hidden_for_drawing = false;
    user32_exclusive_drawn();
    if (hidden_for_drawing && surface != NULL) {
        cursor_show(&state->cursor, surface, state->pointer.x, state->pointer.y);
    }
    hidden_for_drawing = false;
    display_damage(drawing_bounds.left, drawing_bounds.top, drawing_bounds.right,
                   drawing_bounds.bottom);
    user32_exclusive_overlay(&drawing_bounds);
}

/* Drawn and taken away between user32_draw_begin and end, so the cursor stays whole. */
static void toggle_outline(RECT rect)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;

    if (surface == NULL) {
        return;
    }

    gui_region_init(&area, rect);
    user32_draw_begin(&area);
    outline = rect;
    invert_outline(surface);
    user32_draw_end();
}

void user32_show_outline(RECT rect)
{
    if (outline_shown && outline.left == rect.left && outline.top == rect.top &&
        outline.right == rect.right && outline.bottom == rect.bottom) {
        return;
    }

    user32_hide_outline();
    toggle_outline(rect);
    outline_shown = true;
}

void user32_hide_outline(void)
{
    if (!outline_shown) {
        return;
    }

    outline_shown = false;
    toggle_outline(outline);
}

void user32_move_cursor(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (surface == NULL || !state->pointer.seen) {
        return;
    }
    if (!cursor_wanted()) {
        cursor_hide(&state->cursor, surface);
        return;
    }
    if (state->cursor.shown && state->cursor.x == state->pointer.x &&
        state->cursor.y == state->pointer.y) {
        return;
    }

    cursor_hide(&state->cursor, surface);
    cursor_show(&state->cursor, surface, state->pointer.x, state->pointer.y);
}

/*
 * An edit's WM_SETCURSOR: the default first, which asks the parent; then, over
 * the edit's own client and if the parent left it alone, the I-beam, though
 * the class's cursor is the arrow (Q32SBAR cls: Edit's is IDC_ARROW; Q37ICON
 * h_edit: the I-beam, the parent asked first and answering 0). The edit
 * answers 0 all the same (Q26RBTN edit_copy).
 */
uint32_t user32_edit_cursor(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    uint32_t answer = user32_def_window_proc(call, hwnd, WM_SETCURSOR, wparam, lparam);

    if (answer == 0 && (lparam & 0xFFFFU) == HTCLIENT && wparam == hwnd) {
        user32_set_cursor(call, gui_cursor_system(IDC_IBEAM));
    }

    return answer;
}

/*
 * The caller's own cursor, or that of the thread it is attached to, which the
 * screen shows while the pointer is theirs.
 */
DWORD WINAPI u32_SetCursor(DWORD hCursor)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCursor);

    uint32_t previous = user32_set_cursor(&call, hCursor);

    gui_gateway_leave(&call);

    return previous;
}

/*
 * The cursor the caller set last, wherever the pointer is (Q37ICON
 * h_desktop): for a thread attached to another, the one of that thread, which
 * is how a program asks what the pointer looks like over another's window.
 */
DWORD WINAPI u32_GetCursor(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCursor);

    uint32_t *mine = user32_thread_cursor(call.context.pid, call.context.tid);
    uint32_t cursor = mine != NULL ? *mine : 0;

    gui_gateway_leave(&call);

    return cursor;
}

LONG WINAPI u32_ShowCursor(BOOL bShow)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCursor);

    display_count += bShow ? 1 : -1;

    LONG count = display_count;

    user32_move_cursor();

    gui_gateway_leave(&call);

    return count;
}

/* Where a caret goes, inside its window's client; empty for one not made, shown and lit. */
static RECT caret_place(uint32_t slot)
{
    const GuiCaret *caret = user32_caret_slot(slot);
    const GuiWindow *window = caret != NULL ? user32_window(caret->owner) : NULL;

    if (caret == NULL || !gui_caret_drawn(caret) || window == NULL ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return (RECT) {0, 0, 0, 0};
    }

    RECT screen = {window->client.left + caret->position.x, window->client.top + caret->position.y,
                   window->client.left + caret->position.x + caret->width,
                   window->client.top + caret->position.y + caret->height};

    return gui_rect_intersect(screen, window->client);
}

/*
 * A caret goes on where its window's client is now, if it is made, shown and
 * lit, but not over what the window still owes a paint: that is drawn there
 * after the paint (Q30DRAW, caret_owner: a caret shown in a window just
 * made is not seen).
 */
static void caret_draw(GfxSurface *surface, uint32_t slot)
{
    CaretShown *shown = &carets_shown[slot];
    const GuiCaret *caret = user32_caret_slot(slot);
    RECT place = caret_place(slot);

    if (shown->drawn || gui_rect_is_empty(place)) {
        return;
    }

    const GuiWindow *window = user32_window(caret->owner);

    user32_visible(window, place, &shown->region);
    if (!gui_rect_is_empty(window->update)) {
        gui_region_subtract(&shown->region, gui_rect_offset(window->update, window->client.left,
                                                            window->client.top));
    }
    shown->kind = caret->kind;
    shown->drawn = true;
    invert_caret(surface, shown);
}

/*
 * A caret comes off the screen, and goes back if it should be on, from what
 * its thread's caret says now. Changed inside a drawing of its own, so that
 * the cursor and the outline stay whole: a drawing of where it was and where
 * it goes, no more, since all of it is sent to the screen (ADR-780).
 */
void user32_caret_changed(uint32_t slot)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;

    if (surface == NULL || slot >= USER32_QUEUE_CAPACITY) {
        return;
    }
    if (drawing_depth != 0) {
        carets_shown[slot].changed = true;
        return;
    }

    RECT reach = caret_place(slot);

    if (carets_shown[slot].drawn) {
        reach = gui_rect_union(reach, gui_region_bounds(&carets_shown[slot].region));
    }
    if (gui_rect_is_empty(reach)) {
        return;
    }

    gui_region_init(&area, reach);
    user32_draw_begin(&area);
    caret_undraw(surface, slot);
    carets_shown[slot].hidden_for_drawing = true;
    user32_draw_end();
}

static uint32_t now(void)
{
    return scheduler_ticks();
}

/* The caret of the thread that owns @p hwnd, if the window is still there. */
static GuiCaret *owner_caret(uint32_t hwnd, bool create, uint32_t *slot_out)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return NULL;
    }

    return user32_thread_caret(window->owner_pid, window->owner_tid, create, slot_out);
}

void user32_caret_create(uint32_t owner, int32_t width, int32_t height, gui_caret_kind_t kind)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(owner, true, &slot);

    if (caret == NULL) {
        return;
    }

    gui_caret_create(caret, owner, width, height, kind, now());
    gui_caret_show(caret, owner, now());
    user32_caret_changed(slot);
}

void user32_caret_destroy(uint32_t owner)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(owner, false, &slot);

    if (caret != NULL && caret->owner == owner && gui_caret_destroy(caret)) {
        user32_caret_changed(slot);
    }
}

/*
 * A box moves its thread's caret when it has it, and puts the place where a
 * caret would go when the thread has none; it never moves a caret another
 * window of the thread made.
 */
void user32_caret_move(uint32_t owner, int32_t x, int32_t y)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(owner, false, &slot);

    if (caret == NULL || (caret->owner != 0 && caret->owner != owner)) {
        return;
    }

    (void) gui_caret_set_position(caret, x, y, now());
    user32_caret_changed(slot);
}

void user32_caret_forget(uint32_t hwnd)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(hwnd, false, &slot);

    if (caret != NULL && caret->owner == hwnd && gui_caret_destroy(caret)) {
        user32_caret_changed(slot);
    }
}

void user32_caret_drop(uint32_t slot)
{
    GfxSurface *surface = user32_surface();
    CaretShown *shown = slot < USER32_QUEUE_CAPACITY ? &carets_shown[slot] : NULL;

    if (shown == NULL || !shown->drawn || surface == NULL) {
        return;
    }

    GuiRegion area;

    gui_region_init(&area, gui_region_bounds(&shown->region));
    user32_draw_begin(&area);
    caret_undraw(surface, slot);
    shown->hidden_for_drawing = false;
    user32_draw_end();
}

bool user32_caret_hide_for_paint(uint32_t hwnd)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(hwnd, false, &slot);

    if (caret == NULL || caret->owner != hwnd || !gui_caret_hide(caret, hwnd)) {
        return false;
    }

    user32_caret_changed(slot);

    return true;
}

void user32_caret_show_after_paint(uint32_t hwnd)
{
    uint32_t slot;
    GuiCaret *caret = owner_caret(hwnd, false, &slot);

    if (caret != NULL && caret->owner == hwnd && gui_caret_show(caret, hwnd, now())) {
        user32_caret_changed(slot);
    }
}

void user32_set_caret_blink(bool blinks)
{
    caret_blinks = blinks;
}

void user32_caret_blink(void)
{
    uint32_t period = (caret_blink_ms + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;

    if (!caret_blinks || drawing_depth != 0) {
        return;
    }

    for (uint32_t slot = 0; slot < USER32_QUEUE_CAPACITY; slot++) {
        GuiCaret *caret = user32_caret_slot(slot);

        if (caret != NULL && gui_caret_blink(caret, now(), period)) {
            user32_caret_changed(slot);
        }
    }
}

/*
 * A program's caret calls work on its thread's caret, as Windows 95 keeps one
 * per message queue. The caret belongs to a window of the calling thread
 * (PROVISIONAL: another thread's window is refused); a bitmap of 1 makes it
 * gray, and any other is drawn solid, its picture not used (PROVISIONAL); a
 * width or height of 0 is the window border's (SM_CXBORDER, SM_CYBORDER).
 */
BOOL WINAPI u32_CreateCaret(DWORD hWnd, DWORD hBitmap, LONG nWidth, LONG nHeight)
{
    GuiCall call;
    BOOL made = FALSE;

    gui_gateway_enter(&call, GuiOpCaret);

    const GuiWindow *window = user32_window(hWnd);
    uint32_t slot;
    GuiCaret *caret = window != NULL && window->owner_tid == call.context.tid
                          ? user32_thread_caret(call.context.pid, call.context.tid, true, &slot)
                          : NULL;

    if (caret != NULL) {
        gui_caret_create(caret, hWnd, nWidth != 0 ? nWidth : 1, nHeight != 0 ? nHeight : 1,
                         hBitmap == 1 ? GuiCaretGray : GuiCaretSolid, now());
        user32_caret_changed(slot);
        made = TRUE;
    }

    gui_gateway_leave(&call);

    return made;
}

BOOL WINAPI u32_DestroyCaret(void)
{
    GuiCall call;
    BOOL destroyed = FALSE;
    uint32_t slot;

    gui_gateway_enter(&call, GuiOpCaret);

    GuiCaret *caret = user32_thread_caret(call.context.pid, call.context.tid, false, &slot);

    if (caret != NULL && gui_caret_destroy(caret)) {
        user32_caret_changed(slot);
        destroyed = TRUE;
    }

    gui_gateway_leave(&call);

    return destroyed;
}

typedef enum
{
    CaretShow,
    CaretHide
} caret_toggle_t;

static BOOL toggle(DWORD hWnd, caret_toggle_t toggle)
{
    GuiCall call;
    BOOL done = FALSE;
    uint32_t slot;

    gui_gateway_enter(&call, GuiOpCaret);

    GuiCaret *caret = user32_thread_caret(call.context.pid, call.context.tid, false, &slot);

    if (caret != NULL &&
        (toggle == CaretShow ? gui_caret_show(caret, hWnd, now()) : gui_caret_hide(caret, hWnd))) {
        user32_caret_changed(slot);
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI u32_ShowCaret(DWORD hWnd)
{
    return toggle(hWnd, CaretShow);
}

BOOL WINAPI u32_HideCaret(DWORD hWnd)
{
    return toggle(hWnd, CaretHide);
}

/* The place is kept even with no caret, for the next one the thread makes. */
BOOL WINAPI u32_SetCaretPos(LONG X, LONG Y)
{
    GuiCall call;
    BOOL moved = FALSE;
    uint32_t slot;

    gui_gateway_enter(&call, GuiOpCaret);

    GuiCaret *caret = user32_thread_caret(call.context.pid, call.context.tid, true, &slot);

    if (caret != NULL && gui_caret_set_position(caret, X, Y, now())) {
        user32_caret_changed(slot);
        moved = TRUE;
    }

    gui_gateway_leave(&call);

    return moved;
}

/* Windows 95's blink time is the system's, one for every caret (530 ms). */
DWORD WINAPI u32_GetCaretBlinkTime(void)
{
    return caret_blink_ms;
}

BOOL WINAPI u32_SetCaretBlinkTime(DWORD uMSeconds)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCaret);
    caret_blink_ms = uMSeconds;
    gui_gateway_leave(&call);

    return TRUE;
}

BOOL WINAPI u32_GetCaretPos(POINT *lpPoint)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGetCaretPos);

    const GuiCaret *caret = user32_thread_caret(call.context.pid, call.context.tid, false, NULL);
    POINT position = caret != NULL ? caret->position : (POINT) {0, 0};
    BOOL result = process_copy_out(lpPoint, &position, sizeof(position)) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return result;
}
