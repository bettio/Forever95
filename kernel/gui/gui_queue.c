/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_queue.h"

#include <stddef.h>

#include "libk.h"

void gui_queue_init(GuiQueue *queue, uint32_t pid, uint32_t tid)
{
    memset(queue, 0, sizeof(*queue));
    queue->used = true;
    queue->pid = pid;
    queue->tid = tid;
    queue->next_thread_timer = GUI_QUEUE_THREAD_TIMER_BASE;
}

bool gui_queue_post(GuiQueue *queue, const MSG *message)
{
    if (queue->posted_count == GUI_QUEUE_POSTED_CAPACITY) {
        return false;
    }

    uint32_t slot = (queue->posted_head + queue->posted_count) % GUI_QUEUE_POSTED_CAPACITY;

    queue->posted[slot] = *message;
    queue->posted_count++;
    queue->arrived |= QS_POSTMESSAGE;

    return true;
}

void gui_queue_quit(GuiQueue *queue, uint32_t code)
{
    if (!queue->quit) {
        queue->quit = true;
        queue->quit_code = code;
    }
}

static GuiTimer *find_timer(GuiQueue *queue, uint32_t hwnd, uint32_t id)
{
    for (uint32_t index = 0; index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        GuiTimer *timer = &queue->timers[index];

        if (timer->used && timer->hwnd == hwnd && timer->id == id) {
            return timer;
        }
    }

    return NULL;
}

static uint32_t thread_timer_id(GuiQueue *queue)
{
    for (;;) {
        uint32_t id = queue->next_thread_timer++;

        if (id != 0 && find_timer(queue, 0, id) == NULL) {
            return id;
        }
    }
}

uint32_t gui_timer_steps(uint32_t elapse)
{
    uint32_t steps = elapse / GUI_TIMER_STEP_MS + (elapse % GUI_TIMER_STEP_MS != 0 ? 1 : 0);

    return steps != 0 ? steps : 1;
}

/*
 * Two steps are eleven ticks, so boundary k is at tick ceil(k * 11 / 2),
 * worked in pairs to stay in 32 bits; a wrap of the clock moves the grid
 * once, as GetTickCount's wrap does.
 */
uint32_t gui_timer_due(uint32_t now, uint32_t steps)
{
    uint32_t ticks_per_pair = 2 * GUI_TIMER_STEP_MS / GUI_TIMER_TICK_MS;
    uint32_t passed = (now / ticks_per_pair) * 2 + (now % ticks_per_pair) * 2 / ticks_per_pair;
    uint32_t boundary = passed + steps;

    return (boundary / 2) * ticks_per_pair + (boundary % 2) * (ticks_per_pair + 1) / 2;
}

bool gui_queue_set_timer(GuiQueue *queue, uint32_t hwnd, uint32_t id, uint32_t procedure,
                         uint32_t elapse, uint32_t now, uint32_t *id_out)
{
    GuiTimer *timer = hwnd != 0 ? find_timer(queue, hwnd, id) : NULL;

    for (uint32_t index = 0; timer == NULL && index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        if (!queue->timers[index].used) {
            timer = &queue->timers[index];
        }
    }

    if (timer == NULL) {
        return false;
    }

    if (hwnd == 0) {
        id = thread_timer_id(queue);
    }
    timer->used = true;
    timer->hwnd = hwnd;
    timer->id = id;
    timer->procedure = procedure;
    timer->steps = gui_timer_steps(elapse);
    timer->due = gui_timer_due(now, timer->steps);
    *id_out = id;

    return true;
}

bool gui_queue_kill_timer(GuiQueue *queue, uint32_t hwnd, uint32_t id)
{
    GuiTimer *timer = find_timer(queue, hwnd, id);

    if (timer == NULL) {
        return false;
    }

    timer->used = false;

    return true;
}

void gui_queue_kill_window_timers(GuiQueue *queue, uint32_t hwnd)
{
    for (uint32_t index = 0; index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        if (queue->timers[index].used && queue->timers[index].hwnd == hwnd) {
            queue->timers[index].used = false;
        }
    }
}

void gui_queue_forget_window(GuiQueue *queue, uint32_t hwnd)
{
    uint32_t kept = 0;

    for (uint32_t offset = 0; offset < queue->posted_count; offset++) {
        uint32_t from = (queue->posted_head + offset) % GUI_QUEUE_POSTED_CAPACITY;
        uint32_t to = (queue->posted_head + kept) % GUI_QUEUE_POSTED_CAPACITY;

        if (queue->posted[from].hwnd != hwnd) {
            queue->posted[to] = queue->posted[from];
            kept++;
        }
    }
    queue->posted_count = kept;
    if (queue->focus_leaving == hwnd) {
        queue->focus_leaving = 0;
    }
}

/* Ticks wrap; a due time within half the range behind now has passed. */
static bool has_passed(uint32_t due, uint32_t now)
{
    return (int32_t) (now - due) >= 0;
}

bool gui_queue_next_due(const GuiQueue *queue, uint32_t *due_out)
{
    bool found = false;

    for (uint32_t index = 0; index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        const GuiTimer *timer = &queue->timers[index];

        if (timer->used && (!found || (int32_t) (timer->due - *due_out) < 0)) {
            *due_out = timer->due;
            found = true;
        }
    }

    return found;
}

/* Where the notices are now, and how many fit there. */
static MSG *notice_row(GuiQueue *queue)
{
    return queue->lent_notices != NULL ? queue->lent_notices : queue->notices;
}

static uint32_t notice_room(const GuiQueue *queue)
{
    return queue->lent_notices != NULL ? queue->lent_room : GUI_QUEUE_NOTICES_IN_PLACE;
}

bool gui_queue_notices_full(const GuiQueue *queue)
{
    return queue->notice_count == notice_room(queue);
}

bool gui_queue_notify(GuiQueue *queue, const MSG *message)
{
    if (gui_queue_notices_full(queue)) {
        queue->notices_dropped++;
        return false;
    }

    uint32_t tail = (queue->notice_head + queue->notice_count) % notice_room(queue);

    notice_row(queue)[tail] = *message;
    queue->notice_count++;

    return true;
}

void gui_queue_lend_notices(GuiQueue *queue, MSG *row, uint32_t room)
{
    const MSG *old = notice_row(queue);
    uint32_t old_room = notice_room(queue);

    for (uint32_t index = 0; index < queue->notice_count; index++) {
        row[index] = old[(queue->notice_head + index) % old_room];
    }
    queue->lent_notices = row;
    queue->lent_room = room;
    queue->notice_head = 0;
}

bool gui_queue_take_notice(GuiQueue *queue, MSG *out)
{
    if (queue->notice_count == 0) {
        return false;
    }

    *out = notice_row(queue)[queue->notice_head];
    queue->notice_head = (queue->notice_head + 1) % notice_room(queue);
    queue->notice_count--;

    if (queue->notice_count == 0) {
        queue->lent_notices = NULL;
        queue->notice_head = 0;
    }

    return true;
}

bool gui_queue_last_notice(const GuiQueue *queue, uint32_t hwnd, uint32_t message, MSG *out)
{
    const MSG *row = queue->lent_notices != NULL ? queue->lent_notices : queue->notices;

    for (uint32_t index = queue->notice_count; index > 0; index--) {
        const MSG *notice = &row[(queue->notice_head + index - 1) % notice_room(queue)];

        if (notice->hwnd == hwnd && notice->message == message) {
            *out = *notice;
            return true;
        }
    }

    return false;
}

/*
 * A frame owed asks for a paint only of a window that has a frame: one with
 * none, a child whose parent's area was invalidated, is told of it from its
 * parent's BeginPaint instead (Q30DRAW, rdw_validate and rdw_frame_val).
 */
static bool frame_owed(const GuiWindow *window)
{
    bool framed = window->window.left != window->client.left ||
                  window->window.top != window->client.top ||
                  window->window.right != window->client.right ||
                  window->window.bottom != window->client.bottom;

    return framed && (window->frame_dirty || window->frame_whole);
}

bool gui_update_pending(const GuiWindow *window)
{
    return frame_owed(window) || window->paint_owed ||
           (window->update.right > window->update.left &&
            window->update.bottom > window->update.top);
}

bool gui_paint_wanted(const GuiWindow *window)
{
    return window->internal_paint || gui_update_pending(window);
}

static bool in_range(const GuiFilter *filter, uint32_t message)
{
    return (filter->first == 0 && filter->last == 0) ||
           (message >= filter->first && message <= filter->last);
}

/* A window filter takes that window's messages and those of all inside it, no thread message. */
static bool names_window(GuiWindows *windows, const GuiFilter *filter, uint32_t hwnd)
{
    if (filter->hwnd == 0 || filter->hwnd == hwnd) {
        return true;
    }
    for (const GuiWindow *at = gui_window_find(windows, hwnd); at != NULL;
         at = gui_window_parent(windows, at)) {
        if (at->hwnd == filter->hwnd) {
            return true;
        }
    }

    return false;
}

static bool allows(GuiWindows *windows, const GuiFilter *filter, uint32_t hwnd, uint32_t message)
{
    return in_range(filter, message) && names_window(windows, filter, hwnd);
}

bool gui_filter_allows(GuiWindows *windows, const GuiFilter *filter, uint32_t hwnd,
                       uint32_t message)
{
    return allows(windows, filter, hwnd, message);
}

/* Whether a filter asks for any message from @p first to @p last. */
static bool reaches(const GuiFilter *filter, uint32_t first, uint32_t last)
{
    return (filter->first == 0 && filter->last == 0) ||
           (filter->first <= last && filter->last >= first);
}

uint32_t gui_filter_input_kinds(const GuiFilter *filter)
{
    uint32_t kinds = 0;

    if (reaches(filter, WM_KEYDOWN, WM_KEYLAST)) {
        kinds |= QS_KEY;
    }
    if (reaches(filter, WM_MOUSEMOVE, WM_MOUSEMOVE) ||
        reaches(filter, WM_NCMOUSEMOVE, WM_NCMOUSEMOVE)) {
        kinds |= QS_MOUSEMOVE;
    }
    if (reaches(filter, WM_LBUTTONDOWN, WM_MOUSEWHEEL) ||
        reaches(filter, WM_NCLBUTTONDOWN, WM_NCMBUTTONDBLCLK)) {
        kinds |= QS_MOUSEBUTTON;
    }

    return kinds;
}

static bool take_posted(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, bool remove,
                        MSG *out)
{
    for (uint32_t offset = 0; offset < queue->posted_count; offset++) {
        uint32_t slot = (queue->posted_head + offset) % GUI_QUEUE_POSTED_CAPACITY;

        if (!allows(windows, filter, queue->posted[slot].hwnd, queue->posted[slot].message)) {
            continue;
        }

        *out = queue->posted[slot];

        if (!remove) {
            return true;
        }

        /* Close the gap, keeping the rest in the order they were posted. */
        for (uint32_t later = offset; later + 1 < queue->posted_count; later++) {
            uint32_t to = (queue->posted_head + later) % GUI_QUEUE_POSTED_CAPACITY;
            uint32_t from = (queue->posted_head + later + 1) % GUI_QUEUE_POSTED_CAPACITY;

            queue->posted[to] = queue->posted[from];
        }
        queue->posted_count--;

        return true;
    }

    return false;
}

/*
 * The top window first: USER looks for a window to paint from the top of the
 * stack down (Q09EXPOS, where the window moved away painted before the one
 * it uncovered), and a parent before its children, which draw over it. None
 * inside a minimized window is asked (Q41MDIB, mintop).
 */
static GuiWindow *paint_candidate(const GuiQueue *queue, GuiWindows *windows,
                                  const GuiFilter *filter)
{
    for (GuiWindow *window = gui_window_next_in_paint_order(windows, NULL); window != NULL;
         window = gui_window_next_in_paint_order(windows, window)) {
        if (window->owner_tid == queue->tid && gui_paint_wanted(window) &&
            allows(windows, filter, window->hwnd, WM_PAINT) && gui_window_drawn(windows, window)) {
            return window;
        }
    }

    return NULL;
}

static GuiTimer *due_timer(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter,
                           uint32_t now)
{
    GuiTimer *best = NULL;

    for (uint32_t index = 0; index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        GuiTimer *timer = &queue->timers[index];

        if (timer->used && has_passed(timer->due, now) &&
            allows(windows, filter, timer->hwnd, WM_TIMER) &&
            (best == NULL || (int32_t) (timer->due - best->due) < 0)) {
            best = timer;
        }
    }

    return best;
}

bool gui_queue_take_posted(GuiQueue *queue, MSG *out)
{
    static const GuiFilter anything;

    memset(out, 0, sizeof(*out));

    return take_posted(queue, NULL, &anything, true, out);
}

bool gui_queue_ahead_of_input(const GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter)
{
    for (uint32_t offset = 0; offset < queue->posted_count; offset++) {
        uint32_t slot = (queue->posted_head + offset) % GUI_QUEUE_POSTED_CAPACITY;

        if (allows(windows, filter, queue->posted[slot].hwnd, queue->posted[slot].message)) {
            return true;
        }
    }

    return queue->quit && in_range(filter, WM_QUIT);
}

/*
 * What is taken comes in Windows 95's order: posted, quit, input, paint, then
 * timers. Input is not the thread's until it is taken, so the caller looks
 * for it in the system's queue before it comes here with nothing posted.
 * Looking without removing leaves each where it is, a timer's due time
 * included.
 */
static bool take(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, uint32_t now,
                 uint32_t time, bool remove, MSG *out)
{
    memset(out, 0, sizeof(*out));

    if (take_posted(queue, windows, filter, remove, out)) {
        return true;
    }

    if (queue->quit && in_range(filter, WM_QUIT)) {
        queue->quit = queue->quit && !remove;
        out->message = WM_QUIT;
        out->wParam = queue->quit_code;
        out->time = time;
        return true;
    }

    GuiWindow *painted = paint_candidate(queue, windows, filter);

    if (painted != NULL) {
        /* An internal paint is had once: taken, it is not owed again unless asked for. */
        if (remove && !gui_update_pending(painted)) {
            painted->internal_paint = false;
        }
        out->hwnd = painted->hwnd;
        out->message = WM_PAINT;
        out->time = time;
        return true;
    }

    GuiTimer *timer = due_timer(queue, windows, filter, now);

    if (timer != NULL) {
        if (remove) {
            /* Whatever it missed is not owed: the next one is its steps from now. */
            timer->due = gui_timer_due(now, timer->steps);
        }
        out->hwnd = timer->hwnd;
        out->message = WM_TIMER;
        out->wParam = timer->id;
        out->lParam = timer->procedure;
        out->time = time;
        return true;
    }

    return false;
}

bool gui_queue_take(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, uint32_t now,
                    uint32_t time, MSG *out)
{
    return take(queue, windows, filter, now, time, true, out);
}

bool gui_queue_look(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, uint32_t now,
                    uint32_t time, MSG *out)
{
    return take(queue, windows, filter, now, time, false, out);
}

uint32_t gui_queue_input_kind(uint32_t message)
{
    if (message == WM_MOUSEMOVE) {
        return QS_MOUSEMOVE;
    }
    if (message >= WM_MOUSEMOVE && message <= WM_MOUSEWHEEL) {
        return QS_MOUSEBUTTON;
    }

    return QS_KEY;
}

bool gui_queue_paint_pending(const GuiQueue *queue, GuiWindows *windows)
{
    const GuiFilter anything = {0, 0, 0};

    return paint_candidate(queue, windows, &anything) != NULL;
}
