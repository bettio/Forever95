/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_QUEUE_H_
#define _GUI_QUEUE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_caret.h"
#include "gui_window.h"
#include "user32_abi.h"

/*
 * A thread's messages. They are kinds of state, not one queue
 * (documents/02 §11): posted messages are a FIFO of copies; a quit is a flag
 * with a code; a paint is derived from a window's update region whenever it
 * is asked for; a timer is a due time that keeps no count of what it missed.
 *
 * GetMessageA takes them in the order Windows 95 was measured handing them
 * out (Q04QUIT, Q05TIMER): posted messages first, window and thread messages
 * together in the order they were posted, then the quit, then a paint, then a
 * timer. Pointer input comes after the quit and before a paint (Q11CLICK). A quit is retrieved
 * once; of two posted before, the first code wins. A timer that fell behind fires once, not once
 * per period it missed.
 */
#define GUI_QUEUE_POSTED_CAPACITY 64U
#define GUI_QUEUE_TIMER_CAPACITY 16U

/*
 * Messages another thread sent to this one's windows without waiting for
 * an answer: what activation tells the application losing the foreground
 * (Q09EXPOS, child_runs). GetMessageA hands each to its window's procedure
 * before it looks for anything else, as Windows 95 delivers sent messages.
 * This is not the cross-thread SendMessage, which waits for an answer
 * (ADR-202, ADR-077).
 *
 * A queue has room for a few, and is lent a longer row while more of them
 * wait: a thread of eight windows is left more than twenty when the foreground
 * leaves it and comes back before it looks. No such limit is known of Windows
 * 95 either.
 */
#define GUI_QUEUE_NOTICES_IN_PLACE 16U

/* Where the ids Windows gives timers without a window start (Q05TIMER). */
#define GUI_QUEUE_THREAD_TIMER_BASE 0x80U

/*
 * Windows 95 fires a timer on its 55 ms system tick, never between two
 * (Q60PROV, Q05TIMER): its interval is a whole number of them, and the first
 * is shorter by where in a tick the timer was set. Here the scheduler ticks
 * every 10 ms, and a timer is due at the first of those at or after its
 * 55 ms boundary.
 */
#define GUI_TIMER_STEP_MS 55U
#define GUI_TIMER_TICK_MS 10U

typedef struct GuiTimer
{
    bool used;
    uint32_t hwnd;
    uint32_t id;
    uint32_t procedure;
    uint32_t steps;
    uint32_t due;
} GuiTimer;

typedef struct GuiQueue
{
    bool used;
    uint32_t tid;
    uint32_t pid;
    MSG posted[GUI_QUEUE_POSTED_CAPACITY];
    uint32_t posted_head;
    uint32_t posted_count;
    bool quit;
    uint32_t quit_code;
    GuiTimer timers[GUI_QUEUE_TIMER_CAPACITY];
    uint32_t next_thread_timer;
    MSG notices[GUI_QUEUE_NOTICES_IN_PLACE];
    /* A longer row, in place of the one above while it is lent, or NULL. */
    MSG *lent_notices;
    uint32_t lent_room;
    uint32_t notice_head;
    uint32_t notice_count;
    /* Notices refused because their row was full and no longer one was lent. */
    uint32_t notices_dropped;
    /* The window whose WM_PAINT was taken last, until it calls BeginPaint; 0 for none. */
    uint32_t paint_taken;
    /* Another thread's call wants something of some of the thread's windows (GuiHanded). */
    bool handed_waits;
    /* Where the pointer was and when, for the last message the thread retrieved. */
    POINT last_pt;
    uint32_t last_time;
    /*
     * What GetMessageExtraInfo answers: what the last input message retrieved
     * came with, or what SetMessageExtraInfo put there since.
     */
    uint32_t extra_info;
    /* Windows keeps one caret per message queue. */
    GuiCaret caret;
    /* And one cursor: what SetCursor set last, which GetCursor answers (Q37ICON setcursor). */
    uint32_t cursor;
    /* The window being told that another thread activated it, some time ago, or 0. */
    uint32_t activated_late;
    /*
     * The window that had the focus as another thread's took the foreground:
     * the thread's focus still, until it tells that window, or 0.
     */
    uint32_t focus_leaving;
    /*
     * GetQueueStatus's QS_ kinds that came since the thread last looked at
     * its queue, and the kinds it held then (run 11's Q98WAIT2).
     */
    uint32_t arrived;
    uint32_t seen;
    /*
     * The thread waits for input now, or a WaitForInputIdle on its process
     * ended by a look and it has not waited since (Q120IDL).
     */
    bool input_idle;
} GuiQueue;

/*
 * What GetMessageA's last three arguments ask for; all zero asks for anything.
 * A window stands for all that are inside it too, however deep.
 */
typedef struct GuiFilter
{
    uint32_t hwnd;
    uint32_t first;
    uint32_t last;
} GuiFilter;

/**
 * @brief Make an empty queue for a thread
 */
void gui_queue_init(GuiQueue *queue, uint32_t pid, uint32_t tid);

/**
 * @brief Post a copy of a message
 *
 * @return false when the queue is full; nothing already posted is lost
 */
bool gui_queue_post(GuiQueue *queue, const MSG *message);

/**
 * @brief Leave a message for one of the thread's windows, which is not told
 *        now because the thread is not the one running
 *
 * @return false when there is no room; it is counted, never overwritten
 */
bool gui_queue_notify(GuiQueue *queue, const MSG *message);

/** @brief Whether one more notice needs a longer row than the queue has */
bool gui_queue_notices_full(const GuiQueue *queue);

/**
 * @brief Lend the queue a longer row for its notices, those waiting moved there in order
 *
 * The row stays the queue's until the last notice in it is taken, or until a
 * longer one is lent; lent_notices names the one in use.
 *
 * @param room How many it holds, more than wait now
 */
void gui_queue_lend_notices(GuiQueue *queue, MSG *row, uint32_t room);

/**
 * @brief Take the oldest notice
 *
 * @return false when there is none
 */
bool gui_queue_take_notice(GuiQueue *queue, MSG *out);

/**
 * @brief Find the newest notice of a message that waits for a window
 *
 * @return false when none waits
 */
bool gui_queue_last_notice(const GuiQueue *queue, uint32_t hwnd, uint32_t message, MSG *out);

/**
 * @brief Whether a message the filter takes would be retrieved before input
 *
 * Posted messages and the quit come before input, so while one waits the
 * system's next input record is not taken yet: its window is decided only
 * when it is the thread's next message (Windows 95 decides it then; a
 * posted command may change the focus first).
 */
bool gui_queue_ahead_of_input(const GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter);

/**
 * @brief Take the oldest message posted, whatever it is, and nothing else
 *
 * @return false when nothing is posted; a quit asked for is not looked at
 */
bool gui_queue_take_posted(GuiQueue *queue, MSG *out);

/**
 * @brief Ask the thread to quit
 *
 * A quit already asked for and not yet retrieved keeps its code.
 */
void gui_queue_quit(GuiQueue *queue, uint32_t code);

/**
 * @brief Start or restart a timer
 *
 * A timer of the same window and id is replaced. With no window the id is
 * the queue's to choose, and the chosen one is returned.
 *
 * @param elapse The milliseconds asked for, rounded up to whole 55 ms steps,
 * at least one
 * @param now The tick it starts at
 * @param[out] id_out Receives the timer's id, which a window's timer may have as 0
 * @return false when the queue has no room
 */
bool gui_queue_set_timer(GuiQueue *queue, uint32_t hwnd, uint32_t id, uint32_t procedure,
                         uint32_t elapse, uint32_t now, uint32_t *id_out);

/**
 * @brief How many 55 ms steps a timer of @p elapse milliseconds waits
 */
uint32_t gui_timer_steps(uint32_t elapse);

/**
 * @brief The tick of the @p steps -th 55 ms boundary after the tick @p now
 */
uint32_t gui_timer_due(uint32_t now, uint32_t steps);

/**
 * @brief Stop a timer
 *
 * @return false when there was none
 */
bool gui_queue_kill_timer(GuiQueue *queue, uint32_t hwnd, uint32_t id);

/**
 * @brief Stop every timer of a window
 */
void gui_queue_kill_window_timers(GuiQueue *queue, uint32_t hwnd);

/**
 * @brief Drop every message posted to a window, the others kept in their
 *        order, and the focus it was still to be told it lost
 *
 * DestroyWindow flushes them: a list box made and destroyed at once never
 * gets the WM_SIZE it posted itself (Q32SBAR, class).
 */
void gui_queue_forget_window(GuiQueue *queue, uint32_t hwnd);

/**
 * @brief The tick the next timer is due at
 *
 * @return false when no timer runs
 */
bool gui_queue_next_due(const GuiQueue *queue, uint32_t *due_out);

/**
 * @brief The QS_ kind of an input message: a key, a move or a button, whose
 *        kind the wheel's is too, as in Windows NT 4.0 (PROVISIONAL)
 */
uint32_t gui_queue_input_kind(uint32_t message);

/**
 * @brief Whether one of the thread's shown windows wants WM_PAINT
 */
bool gui_queue_paint_pending(const GuiQueue *queue, GuiWindows *windows);

/**
 * @brief Take the next message the filter allows, without waiting
 *
 * Input is not among them: it waits in the system's queue, where the caller
 * looks once gui_queue_ahead_of_input says that nothing comes before it.
 *
 * @param windows Where a paint is looked for: a visible window of the queue's
 * thread whose update region is not empty
 * @param now The current tick, which timers are measured against
 * @param time What to stamp a synthesized message's time with
 * @param[out] out Receives the message
 * @return false when nothing is there to take
 */
bool gui_queue_take(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, uint32_t now,
                    uint32_t time, MSG *out);

/**
 * @brief Whether a filter lets a message through
 */
bool gui_filter_allows(GuiWindows *windows, const GuiFilter *filter, uint32_t hwnd,
                       uint32_t message);

/**
 * @brief The QS_ kinds of input that a filter asks for
 *
 * What the mouse did is asked for by either name, the client's or the frame's:
 * which of them it is, its window alone can say.
 */
uint32_t gui_filter_input_kinds(const GuiFilter *filter);

/**
 * @brief Find what gui_queue_take would take next, and leave it there
 *
 * @return false when nothing is there to take
 */
bool gui_queue_look(GuiQueue *queue, GuiWindows *windows, const GuiFilter *filter, uint32_t now,
                    uint32_t time, MSG *out);

/**
 * @brief Whether a window's update region has anything in it
 */
bool gui_update_pending(const GuiWindow *window);

/**
 * @brief Whether a WM_PAINT is owed: an update area, or RedrawWindow's internal paint
 */
bool gui_paint_wanted(const GuiWindow *window);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_QUEUE_H_ */
