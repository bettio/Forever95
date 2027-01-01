/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "global_memory.h"
#include "gui_queue.h"
#include "handle_table.h"
#include "kernel32.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "socket_watch.h"
#include "thread.h"
#include "user32_internal.h"
#include "wait_queue.h"
#include "waitable.h"

/*
 * One queue per thread that has used messages, made the first time it does
 * and given back when the thread ends (ADR-226), so a shell that keeps a
 * thread for each folder window it opens never runs out. TIDs are never
 * reused in a boot, so a queue can never be mistaken for another thread's.
 */
#define QUEUE_CAPACITY USER32_QUEUE_CAPACITY

_Static_assert(QUEUE_CAPACITY == THREAD_POOL_SIZE, "a queue for every thread there can be");

/* The PIT's period, which timers are rounded up to. */
#define MILLISECONDS_PER_TICK 10U

/*
 * Sends between threads (ADR-202). A sender keeps its record on its own
 * kernel stack while it waits, linked here into the receiving thread's queue
 * until that thread answers it; the receiver's answers in progress are kept
 * innermost last, so that a sender gone meanwhile is never written to.
 */
typedef enum
{
    SendQueued,
    SendAnswering,
    SendAnswered,
    SendFailed,
    /* Its receiver's thread has ended. */
    SendAbandoned
} send_state_t;

/* What a send between processes carries in its record, its lParam being the other's address. */
typedef enum
{
    CarryNothing,
    CarryTextIn,
    CarryTextOut,
    /* A COPYDATASTRUCT and its data, the structure's lpData pointing past it. */
    CarryCopyData,
    /* A text longer than the record holds, in and out, kept in a run of the text store. */
    CarryLongIn,
    CarryLongOut
} send_carry_t;

#define WM_COPYDATA 0x004AU
/* COPYDATASTRUCT: dwData, cbData, then lpData at 8. */
#define COPYDATA_HEAD 12U
#define COPYDATA_DATA_FIELD 8U

typedef struct User32Send
{
    struct User32Send *next;
    uint32_t sender_tid;
    MSG message;
    send_state_t state;
    uint32_t result;
    send_carry_t carry;
    uint32_t carry_size;
    char text[PROCESS_CALL_USER_PAYLOAD];
    /* A long carry's text and its room, a run of the window texts' store (ADR-287). */
    GuiTextRun long_text;
    uint32_t long_size;
    /* The sender gave up while the text was being answered: the receiver gives the run back. */
    bool run_with_receiver;
} User32Send;

#define ANSWER_DEPTH THREAD_USER_CALL_DEPTH

/* Taken at boot: a queue for every thread is too much for the kernel's image. */
typedef struct
{
    GuiQueue queues[QUEUE_CAPACITY];
    WaitQueue waiting[QUEUE_CAPACITY];
    User32Send *sends_head[QUEUE_CAPACITY];
    User32Send *sends_tail[QUEUE_CAPACITY];
    User32Send *answering[QUEUE_CAPACITY][ANSWER_DEPTH];
    uint32_t answering_depth[QUEUE_CAPACITY];
    /* What a queue's longer row of notices lies in, its size 0 while none is lent. */
    PhysRange notice_pages[QUEUE_CAPACITY];
} QueueTables;

static QueueTables *tables;
static PhysAllocator *pages;

#define queues (tables->queues)
#define waiting (tables->waiting)
#define sends_head (tables->sends_head)
#define sends_tail (tables->sends_tail)
#define answering (tables->answering)
#define answering_depth (tables->answering_depth)
#define notice_pages (tables->notice_pages)

bool user32_queues_boot(PhysAllocator *allocator)
{
    pages = allocator;
    tables = user32_take_zeroed(allocator, sizeof(*tables));

    return tables != NULL;
}

static bool (*settled_hook)(void);

void user32_on_settled(bool (*hook)(void))
{
    settled_hook = hook;
}

/*
 * A window left to paint, a paint begun and not ended, or a notice left to
 * deliver, which may draw a caption. BeginPaint validates before the
 * program has drawn anything, and the program may be preempted before it
 * does, so a paint DC still out means the frame is not whole yet.
 */
static bool work_pending_anywhere(void)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;

    if (gui_dc_live(&user32_desktop()->dcs) != 0) {
        return true;
    }

    for (const GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        if (gui_window_shown(windows, window) && gui_paint_wanted(window)) {
            return true;
        }
    }

    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used && (queues[index].notice_count != 0 || sends_head[index] != NULL)) {
            return true;
        }
    }

    return false;
}

/* Runs outside the GUI lock, until the hook says it is done. */
static void notice_settled(void)
{
    bool (*hook)(void) = settled_hook;

    if (hook != NULL && !work_pending_anywhere() && hook()) {
        settled_hook = NULL;
    }
}

static GuiQueue *queue_of(uint32_t pid, uint32_t tid, bool create)
{
    GuiQueue *free_slot = NULL;

    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used && queues[index].tid == tid) {
            return &queues[index];
        }
        if (!queues[index].used && free_slot == NULL) {
            free_slot = &queues[index];
        }
    }

    if (!create || free_slot == NULL) {
        return NULL;
    }

    gui_queue_init(free_slot, pid, tid);
    free_slot->cursor = user32_arrow_cursor();
    wait_queue_init(&waiting[free_slot - queues]);

    return free_slot;
}

static GuiQueue *caller_queue(const GuiCall *call, bool create)
{
    return queue_of(call->context.pid, call->context.tid, create);
}

void user32_paint_begun(const GuiCall *call, uint32_t hwnd)
{
    GuiQueue *queue = caller_queue(call, false);

    if (queue != NULL && queue->paint_taken == hwnd) {
        queue->paint_taken = 0;
    }
}

/* The window whose WM_PAINT the thread took and did not paint: what is drawn for it. */
static void finish_paint(const GuiCall *call, GuiQueue *queue)
{
    uint32_t unpainted = queue->paint_taken;

    if (unpainted != 0) {
        queue->paint_taken = 0;
        user32_paint_for(call, unpainted);
    }
}

GuiCaret *user32_thread_caret(uint32_t pid, uint32_t tid, bool create, uint32_t *slot_out)
{
    GuiQueue *queue = queue_of(pid, tid, create);

    if (queue == NULL) {
        return NULL;
    }
    if (slot_out != NULL) {
        *slot_out = (uint32_t) (queue - queues);
    }

    return &queue->caret;
}

uint32_t *user32_thread_cursor(uint32_t pid, uint32_t tid)
{
    GuiQueue *queue = queue_of(pid, user32_input_of(tid), true);

    return queue != NULL ? &queue->cursor : NULL;
}

bool user32_thread_has_queue(uint32_t tid)
{
    return queue_of(0, tid, false) != NULL;
}

GuiCaret *user32_caret_slot(uint32_t slot)
{
    return slot < QUEUE_CAPACITY && queues[slot].used ? &queues[slot].caret : NULL;
}

/* A thread waiting in GetMessageA for this queue runs again, to look. */
static void wake(GuiQueue *queue)
{
    Thread *waiter = wait_queue_pop(&waiting[queue - queues]);

    if (waiter != NULL) {
        scheduler_wake(waiter, 0);
    }
}

void user32_wake_all_queues(void)
{
    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used) {
            while (waiting[index].count != 0) {
                wake(&queues[index]);
            }
        }
    }
}

bool user32_any_waiting(void)
{
    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used && waiting[index].count != 0) {
            return true;
        }
    }

    return false;
}

void user32_queue_changed(uint32_t tid)
{
    GuiQueue *queue = queue_of(0, tid, false);

    if (queue != NULL) {
        wake(queue);
    }
}

static void release_notice_pages(const GuiQueue *queue)
{
    PhysRange *range = &notice_pages[queue - queues];

    if (range->size != 0) {
        phys_release_range(pages, *range);
        range->size = 0;
    }
}

/*
 * Twice the room for a queue's notices, in whole pages, as a region's
 * rectangles get theirs. With no memory to be had the queue keeps the row it
 * has, and the notice is refused.
 */
static void lend_notice_pages(GuiQueue *queue)
{
    uint32_t bytes = (uint32_t) (2U * queue->notice_count * sizeof(MSG) + PHYS_FRAME_SIZE - 1U) &
                     ~(uint32_t) (PHYS_FRAME_SIZE - 1U);
    PhysRange range;

    if (phys_allocate_aligned_range(pages, bytes, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return;
    }

    gui_queue_lend_notices(queue, phys_to_virt(range.base), bytes / (uint32_t) sizeof(MSG));
    release_notice_pages(queue);
    notice_pages[queue - queues] = range;
}

void user32_notify(const GuiWindow *window, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, true);
    MSG notice = {window->hwnd, message, wparam, lparam, 0, {0, 0}};

    if (queue == NULL) {
        return;
    }

    gui_lock();
    if (gui_queue_notices_full(queue)) {
        lend_notice_pages(queue);
    }

    bool left = gui_queue_notify(queue, &notice);

    gui_unlock();

    if (left) {
        queue->arrived |= QS_SENDMESSAGE;
        wake(queue);
    }
}

bool user32_notice_waits(const GuiWindow *window, uint32_t message, MSG *newest)
{
    const GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, false);

    if (queue == NULL) {
        return false;
    }

    gui_lock();

    bool waits = gui_queue_last_notice(queue, window->hwnd, message, newest);

    gui_unlock();

    return waits;
}

/* A window's own thread woken for what its GuiHanded holds. */
static void wake_for_handed(const GuiWindow *window)
{
    GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, true);

    if (queue != NULL) {
        queue->handed_waits = true;
        queue->arrived |= QS_SENDMESSAGE;
        wake(queue);
    }
}

void user32_hand_placement(GuiWindow *window, const GuiHanded *handed)
{
    window->handed = *handed;
    window->handed.waits = true;
    wake_for_handed(window);
}

void user32_hand_command(GuiWindow *window, uint32_t command)
{
    window->handed.command = command + 1U;
    wake_for_handed(window);
}

/* What other threads' calls want of the caller's windows, all that waits. */
static bool do_handed(const GuiCall *call, GuiQueue *queue)
{
    if (!queue->handed_waits) {
        return false;
    }
    queue->handed_waits = false;
    while (user32_do_handed(call)) {
    }

    return true;
}

/* Where the pointer is now, for a message made rather than posted. */
static POINT pointer_now(void)
{
    const GuiPointer *pointer = &user32_desktop()->pointer;
    POINT point = {pointer->x, pointer->y};

    return point;
}

/*
 * The oldest notice goes to its window's procedure, if the window is still
 * the thread's: one destroyed since it was left names nothing, and its
 * notice is dropped.
 */
static bool deliver_notice(const GuiCall *call, GuiQueue *queue)
{
    MSG notice;

    gui_lock();
    bool taken = gui_queue_take_notice(queue, &notice);

    if (taken && (queue->notice_count == 0 ||
                  (notice.message == WM_KILLFOCUS && notice.hwnd == queue->focus_leaving))) {
        queue->focus_leaving = 0;
    }
    if (queue->lent_notices == NULL) {
        release_notice_pages(queue);
    }
    gui_unlock();

    if (!taken) {
        return false;
    }

    const GuiWindow *window = user32_window(notice.hwnd);

    if (window != NULL && window->owner_tid == call->context.tid) {
        bool activated = notice.message == WM_ACTIVATE && (notice.wParam & 0xFFFFU) != WA_INACTIVE;
        uint32_t outer = queue->activated_late;

        queue->activated_late = activated ? notice.hwnd : 0;
        user32_send(call, notice.hwnd, notice.message, notice.wParam, notice.lParam, NULL);
        queue->activated_late = outer;
        /* Another thread activated it: the focus follows here, on its own (Q113ACT). */
        if (activated) {
            user32_focus_activated(call, notice.hwnd);
        }
    }

    return true;
}

void user32_focus_leaves(const GuiWindow *window)
{
    GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, false);

    if (queue != NULL) {
        queue->focus_leaving = window->hwnd;
    }
}

uint32_t user32_focus_leaving(const GuiCall *call)
{
    const GuiQueue *queue = caller_queue(call, false);

    return queue != NULL ? queue->focus_leaving : 0;
}

bool user32_activated_late(const GuiCall *call, uint32_t hwnd)
{
    const GuiQueue *queue = caller_queue(call, false);

    return queue != NULL && queue->activated_late == hwnd;
}

/* The sender reads its answer when it runs again: it waits on its own queue. */
static void answer_back(User32Send *send, send_state_t state, uint32_t result)
{
    GuiQueue *queue = queue_of(0, send->sender_tid, false);

    send->state = state;
    send->result = result;
    if (queue != NULL) {
        wake(queue);
    }
}

static void unlink_send(uint32_t slot, const User32Send *send)
{
    User32Send *previous = NULL;

    for (User32Send *at = sends_head[slot]; at != NULL; previous = at, at = at->next) {
        if (at != send) {
            continue;
        }
        if (previous != NULL) {
            previous->next = at->next;
        } else {
            sends_head[slot] = at->next;
        }
        if (sends_tail[slot] == at) {
            sends_tail[slot] = previous;
        }
        at->next = NULL;
        return;
    }
}

/*
 * The oldest message another thread sent to this one goes to its window's
 * procedure on this thread, whatever the caller asked for, before notices
 * and anything posted (ADR-202). A window destroyed since, or no longer this
 * thread's, answers 0. The record is the sender's: what the call needs is read
 * before it, and the answer is written only if the sender still waits for it.
 */
static GuiTextStore *text_store(void)
{
    return &user32_desktop()->windows.texts;
}

static bool is_long(send_carry_t carry)
{
    return carry == CarryLongIn || carry == CarryLongOut;
}

/*
 * A long text handed to the receiver in a block of its own global memory,
 * as DDE's data is (dde.c), and an answer read back from it into the
 * sender's run. With no block to be had it goes as a short one does, cut.
 */
static bool deliver_long(const GuiCall *call, const MSG *message, send_carry_t carry,
                         GuiTextRun run, uint32_t size, uint32_t *result)
{
    GlobalMemory *global = process_global_memory();
    char *kept = gui_text_store_at(text_store(), run);
    uint32_t block = 0;
    uint32_t pointer = 0;
    uint32_t wparam = carry == CarryLongOut ? size : message->wParam;
    static const char end = '\0';
    bool answered;
    bool locked;

    if (global == NULL || global_alloc(global, 0, size, &block) != GlobalOk) {
        static char cut[PROCESS_CALL_USER_PAYLOAD];
        uint32_t cut_size = carry == CarryLongOut ? sizeof(cut) : (uint32_t) strlen(kept) + 1U;
        uint32_t address = 0;

        if (cut_size > sizeof(cut)) {
            cut_size = sizeof(cut);
        }
        memcpy(cut, kept, cut_size);
        cut[cut_size - 1] = '\0';
        answered = user32_send_with(call, message->hwnd, message->message,
                                    carry == CarryLongOut ? cut_size : wparam, cut, cut_size,
                                    &address, result);
        if (answered && carry == CarryLongOut &&
            !process_copy_in(kept, (const void *) (uintptr_t) address, cut_size)) {
            kept[0] = '\0';
        }
        return answered;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0 ||
        !process_copy_out((void *) (uintptr_t) pointer, carry == CarryLongIn ? kept : &end,
                          carry == CarryLongIn ? size : 1U)) {
        (void) global_free(global, block);
        return false;
    }
    answered = user32_send(call, message->hwnd, message->message, wparam, pointer, result);
    if (answered && carry == CarryLongOut &&
        !process_copy_in(kept, (const void *) (uintptr_t) pointer, size)) {
        kept[0] = '\0';
    }
    (void) global_unlock(global, block, &locked);
    (void) global_free(global, block);

    return answered;
}

static bool deliver_send(const GuiCall *call, GuiQueue *queue)
{
    static const char room[PROCESS_CALL_USER_PAYLOAD];
    uint32_t slot = (uint32_t) (queue - queues);
    User32Send *send = sends_head[slot];

    if (send == NULL || answering_depth[slot] >= ANSWER_DEPTH) {
        return false;
    }

    unlink_send(slot, send);
    send->state = SendAnswering;

    uint32_t depth = answering_depth[slot]++;
    MSG message = send->message;
    send_carry_t carry = send->carry;
    uint32_t carry_size = send->carry_size;
    GuiTextRun long_text = send->long_text;
    uint32_t long_size = send->long_size;
    const GuiWindow *window = user32_window(message.hwnd);
    uint32_t payload_address = 0;
    uint32_t result = 0;
    bool answered = false;

    answering[slot][depth] = send;

    if (window != NULL && window->owner_tid == call->context.tid) {
        if (carry == CarryNothing) {
            answered = user32_send(call, message.hwnd, message.message, message.wParam,
                                   message.lParam, &result);
        } else if (is_long(carry)) {
            answered = deliver_long(call, &message, carry, long_text, long_size, &result);
        } else {
            if (carry == CarryCopyData) {
                uint32_t data = process_call_user_payload_address(carry_size) + COPYDATA_HEAD;

                memcpy(send->text + COPYDATA_DATA_FIELD, &data, sizeof(data));
            }
            answered = user32_send_with(call, message.hwnd, message.message, message.wParam,
                                        carry == CarryTextOut ? room : send->text, carry_size,
                                        &payload_address, &result);
        }
    }

    if (answering[slot][depth] == send) {
        if (answered && carry == CarryTextOut &&
            !process_copy_in(send->text, (const void *) (uintptr_t) payload_address, carry_size)) {
            send->text[0] = '\0';
        }
        answer_back(send, answered ? SendAnswered : SendFailed, answered ? result : 0);
    } else if (is_long(carry)) {
        /* Its sender gave up meanwhile, and left the text's run to this side. */
        gui_text_store_release(text_store(), &long_text);
    }
    answering[slot][depth] = NULL;
    answering_depth[slot] = depth;

    return true;
}

/* A list box's item, whose length the sender asked first: its buffer has no size. */
#define LB_GETTEXT 0x0189U
#define CB_GETLBTEXT 0x0148U

/* The messages whose lParam is a text the receiver reads (ADR-287). */
#define WM_WININICHANGE 0x001AU
#define WM_DEVMODECHANGE 0x001BU
#define LB_ADDSTRING 0x0180U
#define LB_INSERTSTRING 0x0181U
#define LB_SELECTSTRING 0x018CU
#define LB_DIR 0x018DU
#define LB_FINDSTRING 0x018FU
#define LB_ADDFILE 0x0196U
#define LB_FINDSTRINGEXACT 0x01A2U
#define CB_ADDSTRING 0x0143U
#define CB_DIR 0x0145U
#define CB_INSERTSTRING 0x014AU
#define CB_FINDSTRING 0x014CU
#define CB_SELECTSTRING 0x014DU
#define CB_FINDSTRINGEXACT 0x0158U
#define CB_FIRST 0x0140U
#define CB_LAST 0x015FU
/* A list's styles: drawn by its owner, which keeps its items' data and not texts unless asked. */
#define LIST_OWNER_DRAWN 0x0030U
#define LBS_HASSTRINGS 0x0040U
#define CBS_HASSTRINGS 0x0200U

/*
 * Whether a list keeps its items' texts: one its owner draws keeps their
 * data instead, and its lParam is no address, unless it asks for strings,
 * as the Win16 host decides it for 16-bit code (msg16.c).
 */
static bool keeps_strings(uint32_t hwnd, uint32_t message)
{
    const GuiWindow *window = user32_window(hwnd);
    bool combo = message >= CB_FIRST && message <= CB_LAST;

    return window != NULL && ((window->style & LIST_OWNER_DRAWN) == 0 ||
                              (window->style & (combo ? CBS_HASSTRINGS : LBS_HASSTRINGS)) != 0);
}

/* A message whose lParam is a text for the receiver to read, NULL being none. */
static bool reads_text(uint32_t hwnd, uint32_t message)
{
    switch (message) {
    case WM_SETTEXT:
    case WM_WININICHANGE:
    case WM_DEVMODECHANGE:
    case EM_REPLACESEL:
    case LB_DIR:
    case LB_ADDFILE:
    case CB_DIR:
        return true;
    case LB_ADDSTRING:
    case LB_INSERTSTRING:
    case LB_SELECTSTRING:
    case LB_FINDSTRING:
    case LB_FINDSTRINGEXACT:
    case CB_ADDSTRING:
    case CB_INSERTSTRING:
    case CB_SELECTSTRING:
    case CB_FINDSTRING:
    case CB_FINDSTRINGEXACT:
        return keeps_strings(hwnd, message);
    default:
        return false;
    }
}

/*
 * WM_COPYDATA between processes: the structure and the bytes it names are
 * copied into the send, and the receiver's lpData points at its own copy of
 * them, read-only as Windows documents it. More than a send carries is
 * refused (PROVISIONAL: Windows 95's limit was not measured; the tray's two
 * messages are 96 and 44 bytes, run 9's Q85SHL2).
 */
static bool carry_copy_data(User32Send *send, uint32_t structure)
{
    uint32_t head[3];

    if (!process_copy_in(head, (const void *) (uintptr_t) structure, sizeof(head)) ||
        head[1] > sizeof(send->text) - COPYDATA_HEAD) {
        return false;
    }
    memcpy(send->text, head, sizeof(head));
    if (head[1] != 0 &&
        !process_copy_in(send->text + COPYDATA_HEAD, (const void *) (uintptr_t) head[2], head[1])) {
        return false;
    }
    send->carry = CarryCopyData;
    send->carry_size = COPYDATA_HEAD + head[1];

    return true;
}

/*
 * A text past what the record holds, up to the longest a window keeps, goes
 * in a run of the window texts' store while the send waits (ADR-287); with
 * no room for it, it is cut as a short one is. False when it is short.
 */
static bool carry_long_in(User32Send *send, uint32_t text)
{
    uint32_t length = 0;
    char *kept;

    if (!process_user_string_length((const char *) (uintptr_t) text, GUI_WINDOW_TEXT_MOST,
                                    &length) ||
        length < sizeof(send->text) || length > GUI_WINDOW_TEXT_MOST ||
        !gui_text_store_reserve(text_store(), &send->long_text, length + 1U)) {
        return false;
    }
    kept = gui_text_store_at(text_store(), send->long_text);
    if (!process_copy_in(kept, (const void *) (uintptr_t) text, length)) {
        gui_text_store_release(text_store(), &send->long_text);
        return false;
    }
    kept[length] = '\0';
    send->carry = CarryLongIn;
    send->long_size = length + 1U;

    return true;
}

/* A WM_GETTEXT buffer past what the record holds, as a run as long as the buffer. */
static bool carry_long_out(User32Send *send)
{
    uint32_t asked = send->message.wParam;
    uint32_t size = asked < GUI_WINDOW_TEXT_MOST + 1U ? asked : GUI_WINDOW_TEXT_MOST + 1U;

    if (asked <= sizeof(send->text) ||
        !gui_text_store_reserve(text_store(), &send->long_text, size)) {
        return false;
    }
    gui_text_store_at(text_store(), send->long_text)[0] = '\0';
    send->carry = CarryLongOut;
    send->long_size = size;
    send->message.wParam = size;

    return true;
}

/*
 * A send to another process carries a text its window procedure reads or
 * writes, the other address being no use there: WM_SETTEXT's and WM_GETTEXT's,
 * as Q63WIN's serve phase measured, and a list box's item asked with
 * LB_GETTEXT, as Q94XTRC read WinRAR's folder list from the probe's process;
 * the texts a list or combo box keeps, as W1 saw LB_ADDSTRING reach another
 * process's list box, an edit's EM_REPLACESEL, and the section a
 * WM_WININICHANGE names (ADR-287). Up to the payload a call into the program
 * places (PROVISIONAL: a longer text is cut there, and any other message's
 * lParam is passed as it is).
 */
static bool carry_in(User32Send *send)
{
    uint32_t text = send->message.lParam;

    if (text != 0 && reads_text(send->message.hwnd, send->message.message) &&
        carry_long_in(send, text)) {
        return true;
    }
    if (send->message.message == WM_GETTEXT && text != 0 && carry_long_out(send)) {
        return true;
    }
    if (text != 0 && reads_text(send->message.hwnd, send->message.message)) {
        switch (
            process_user_string(send->text, sizeof(send->text), (const char *) (uintptr_t) text)) {
        case UserAccessOk:
            break;
        case UserAccessTooLong:
            send->text[sizeof(send->text) - 1] = '\0';
            break;
        default:
            return false;
        }
        send->carry = CarryTextIn;
        send->carry_size = (uint32_t) strlen(send->text) + 1;
    } else if (send->message.message == WM_GETTEXT && text != 0) {
        send->carry = CarryTextOut;
        send->carry_size =
            send->message.wParam < sizeof(send->text) ? send->message.wParam : sizeof(send->text);
        send->message.wParam = send->carry_size;
    } else if ((send->message.message == LB_GETTEXT ||
                (send->message.message == CB_GETLBTEXT &&
                 keeps_strings(send->message.hwnd, CB_GETLBTEXT))) &&
               text != 0) {
        send->carry = CarryTextOut;
        send->carry_size = sizeof(send->text);
    } else if (send->message.message == WM_COPYDATA && text != 0) {
        return carry_copy_data(send, text);
    }

    return true;
}

/*
 * The text and its terminator back into the sender's buffer, as much as fits;
 * nothing for LB_ERR, an item that is not there.
 */
static void carry_out(const User32Send *send, uint32_t buffer)
{
    uint32_t size = send->result < send->carry_size ? send->result + 1 : send->carry_size;

    if (size != 0 && (int32_t) send->result >= 0) {
        (void) process_copy_out((void *) (uintptr_t) buffer, send->text, size);
    }
}

/* A send that waited long enough: still queued it is dropped, being answered its answer is lost. */
static void give_up(User32Send *send, uint32_t slot)
{
    if (send->state == SendQueued) {
        unlink_send(slot, send);
    } else if (send->state == SendAnswering) {
        for (uint32_t depth = 0; depth < ANSWER_DEPTH; depth++) {
            if (answering[slot][depth] == send) {
                answering[slot][depth] = NULL;
            }
        }
        send->run_with_receiver = is_long(send->carry);
    }
    send->state = SendFailed;
}

/*
 * A send queued for another thread, waited for until it is answered,
 * answering what is sent here meanwhile (ADR-202); false when it was not.
 */
static bool send_and_wait(GuiCall *call, GuiQueue *own, GuiQueue *target, User32Send *send,
                          uint32_t flags, bool timed, uint32_t deadline)
{
    uint32_t slot = (uint32_t) (target - queues);

    if (sends_tail[slot] != NULL) {
        sends_tail[slot]->next = send;
    } else {
        sends_head[slot] = send;
    }
    sends_tail[slot] = send;
    target->arrived |= QS_SENDMESSAGE;
    wake(target);

    while (send->state == SendQueued || send->state == SendAnswering) {
        if ((flags & SMTO_BLOCK) == 0 && deliver_send(call, own)) {
            continue;
        }
        if (timed && (int32_t) (deadline - scheduler_ticks()) <= 0) {
            give_up(send, slot);
            break;
        }

        notice_settled();

        ThreadWait *wait = &call->context.thread->wait;

        wait_queue_push(&waiting[own - queues], call->context.thread);
        wait->kind = ThreadWaitMessage;
        wait->target = 0;
        wait->timed_out = false;
        wait->has_deadline = timed;
        wait->deadline = deadline;
        gui_gateway_block(call);
    }
    /* A timeout keeps the last error (Q97HUNG), a receiver that ends does not (Q113THW send). */
    if (send->state == SendAbandoned) {
        thread_set_last_error(ERROR_SUCCESS);
    }

    return send->state == SendAnswered;
}

bool user32_send_between(GuiCall *call, const GuiWindow *window, uint32_t message, uint32_t wparam,
                         uint32_t lparam, uint32_t flags, bool timed, uint32_t deadline,
                         uint32_t *result_out)
{
    GuiQueue *own = caller_queue(call, true);
    GuiQueue *target = queue_of(window->owner_pid, window->owner_tid, true);
    const Thread *owner = thread_find(window->owner_tid);
    User32Send send;

    if (own == NULL || target == NULL || owner == NULL || owner->state == ThreadTerminated) {
        return false;
    }

    memset(&send, 0, sizeof(send));
    send.sender_tid = call->context.tid;
    send.message = (MSG) {window->hwnd, message, wparam, lparam, 0, {0, 0}};
    send.state = SendQueued;
    if (window->owner_pid != call->context.pid && !carry_in(&send)) {
        return false;
    }

    bool answered = send_and_wait(call, own, target, &send, flags, timed, deadline);

    if (answered && send.carry == CarryTextOut) {
        carry_out(&send, lparam);
    }
    if (answered && send.carry == CarryLongOut && (int32_t) send.result >= 0) {
        uint32_t size = send.result < send.long_size ? send.result + 1U : send.long_size;

        (void) process_copy_out((void *) (uintptr_t) lparam,
                                gui_text_store_at(text_store(), send.long_text), size);
    }
    if (is_long(send.carry) && !send.run_with_receiver) {
        gui_text_store_release(text_store(), &send.long_text);
    }
    if (!answered) {
        return false;
    }
    *result_out = send.result;

    return true;
}

bool user32_send_copydata(GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t kind,
                          const void *bytes, uint32_t size, uint32_t *result_out)
{
    const GuiWindow *window = user32_window(hwnd);
    User32Send send;
    uint32_t head[3] = {kind, size, 0};

    if (window == NULL || size > sizeof(send.text) - COPYDATA_HEAD) {
        return false;
    }

    memset(&send, 0, sizeof(send));
    memcpy(send.text, head, sizeof(head));
    memcpy(send.text + COPYDATA_HEAD, bytes, size);

    if (window->owner_tid == call->context.tid) {
        uint32_t data = process_call_user_payload_address(COPYDATA_HEAD + size) + COPYDATA_HEAD;

        memcpy(send.text + COPYDATA_DATA_FIELD, &data, sizeof(data));

        return user32_send_with(call, hwnd, WM_COPYDATA, wparam, send.text, COPYDATA_HEAD + size,
                                NULL, result_out);
    }

    GuiQueue *own = caller_queue(call, true);
    GuiQueue *target = queue_of(window->owner_pid, window->owner_tid, true);
    const Thread *owner = thread_find(window->owner_tid);

    if (own == NULL || target == NULL || owner == NULL || owner->state == ThreadTerminated) {
        return false;
    }

    /* Built here, the bytes are carried whatever process the window is in. */
    send.sender_tid = call->context.tid;
    send.message = (MSG) {hwnd, WM_COPYDATA, wparam, 0, 0, {0, 0}};
    send.state = SendQueued;
    send.carry = CarryCopyData;
    send.carry_size = COPYDATA_HEAD + size;

    if (!send_and_wait(call, own, target, &send, SMTO_NORMAL, false, 0)) {
        return false;
    }
    *result_out = send.result;

    return true;
}

bool user32_in_send(const GuiCall *call)
{
    GuiQueue *queue = caller_queue(call, false);

    return queue != NULL && answering_depth[queue - queues] != 0;
}

void user32_thread_ended(uint32_t tid)
{
    GuiQueue *queue = queue_of(0, tid, false);

    /* What was sent to it is answered 0, and its senders wait no longer. */
    if (queue != NULL) {
        uint32_t slot = (uint32_t) (queue - queues);
        User32Send *send;

        while ((send = sends_head[slot]) != NULL) {
            unlink_send(slot, send);
            answer_back(send, SendAbandoned, 0);
        }
        for (uint32_t depth = 0; depth < ANSWER_DEPTH; depth++) {
            if (answering[slot][depth] != NULL) {
                answer_back(answering[slot][depth], SendAbandoned, 0);
                answering[slot][depth] = NULL;
            }
        }
        answering_depth[slot] = 0;
    }

    /* What it sent goes from every queue: its record is on a stack that goes with it. */
    for (uint32_t slot = 0; slot < QUEUE_CAPACITY; slot++) {
        User32Send *at = sends_head[slot];

        while (at != NULL) {
            User32Send *next = at->next;

            if (at->sender_tid == tid) {
                unlink_send(slot, at);
            }
            at = next;
        }
        for (uint32_t depth = 0; depth < ANSWER_DEPTH; depth++) {
            if (answering[slot][depth] != NULL && answering[slot][depth]->sender_tid == tid) {
                answering[slot][depth] = NULL;
            }
        }
    }

    user32_hot_keys_forget_thread(tid);
    user32_attachments_forget(tid);
    user32_message_boxes_forget_thread(tid);
    user32_regions_left(tid, UINT32_MAX);
}

void user32_forget_window_queue(const GuiWindow *window)
{
    GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, false);

    if (queue != NULL) {
        gui_queue_kill_window_timers(queue, window->hwnd);
        gui_queue_forget_window(queue, window->hwnd);
    }
}

void user32_carets_release(uint32_t pid)
{
    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used && queues[index].pid == pid) {
            user32_caret_drop(index);
            (void) gui_caret_destroy(&queues[index].caret);
        }
    }
}

void user32_release_thread_queue(uint32_t tid)
{
    GuiQueue *queue = queue_of(0, tid, false);

    user32_thread_ended(tid);
    if (queue != NULL) {
        uint32_t slot = (uint32_t) (queue - queues);

        user32_caret_drop(slot);
        (void) gui_caret_destroy(&queue->caret);
        release_notice_pages(queue);
        memset(queue, 0, sizeof(*queue));
    }
}

void user32_release_queues(uint32_t pid)
{
    user32_carets_release(pid);
    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        if (queues[index].used && queues[index].pid == pid) {
            user32_thread_ended(queues[index].tid);
            release_notice_pages(&queues[index]);
            memset(&queues[index], 0, sizeof(queues[index]));
        }
    }
}

uint32_t user32_live_queues(void)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < QUEUE_CAPACITY; index++) {
        live += queues[index].used ? 1U : 0U;
    }

    return live;
}

static uint32_t message_time(void)
{
    return scheduler_ticks() * MILLISECONDS_PER_TICK;
}

/*
 * A look for a message ends each WaitForInputIdle on the process that is
 * under way, whatever it finds, and so does beginning to wait for one; done
 * while nobody waits, it leaves nothing behind (Q120IDL early, late, asked).
 */
static void count_look(const GuiCall *call)
{
    (*process_input_looks(call->context.thread->process))++;
}

/* Block until input comes: the thread is idle for as long as that lasts. */
static void block_for_input(const GuiCall *call, GuiQueue *queue)
{
    queue->input_idle = true;
    gui_gateway_block(call);
    queue->input_idle = false;
}

/* Block until input or a post comes, or until @p deadline if @p timed. */
static void wait_on_queue(const GuiCall *call, bool timed, uint32_t deadline)
{
    GuiQueue *queue = caller_queue(call, true);

    if (queue == NULL) {
        return;
    }

    /*
     * A modal loop, the menus', moving and sizing among them, answers what
     * other threads send it before it waits, as Windows 95's do (run 9's
     * answers, part C): a sender is not kept waiting until the loop ends.
     */
    if (deliver_send(call, queue)) {
        return;
    }

    notice_settled();
    count_look(call);

    ThreadWait *wait = &call->context.thread->wait;

    wait_queue_push(&waiting[queue - queues], call->context.thread);
    wait->kind = ThreadWaitMessage;
    wait->target = 0;
    wait->timed_out = false;
    wait->has_deadline = timed;
    wait->deadline = deadline;
    block_for_input(call, queue);
}

void user32_wait_for_input(const GuiCall *call)
{
    wait_on_queue(call, false, 0);
}

void user32_wait_for_input_or_timer(const GuiCall *call)
{
    GuiQueue *queue = caller_queue(call, true);
    uint32_t due = 0;
    bool timed;

    if (queue == NULL) {
        return;
    }

    gui_lock();
    timed = gui_queue_next_due(queue, &due);
    gui_unlock();
    if (timed && (int32_t) (due - scheduler_ticks()) <= 0) {
        return;
    }

    wait_on_queue(call, timed, due);
}

void user32_wait_for_input_until(const GuiCall *call, uint32_t deadline)
{
    GuiQueue *queue = caller_queue(call, true);
    uint32_t due = 0;

    if (queue == NULL) {
        return;
    }

    gui_lock();
    if (gui_queue_next_due(queue, &due) && (int32_t) (due - deadline) < 0) {
        deadline = due;
    }
    gui_unlock();
    if ((int32_t) (deadline - scheduler_ticks()) <= 0) {
        return;
    }

    wait_on_queue(call, true, deadline);
}

bool user32_take_posted(const GuiCall *call, MSG *message_out)
{
    GuiQueue *queue = caller_queue(call, false);
    bool taken;

    if (queue == NULL) {
        return false;
    }

    gui_lock();
    taken = gui_queue_take_posted(queue, message_out);
    gui_unlock();
    if (taken) {
        socket_watch_room();
        user32_dde_carry_take(call, message_out);
        user32_hook_message(call, message_out, true);
    }

    return taken;
}

bool user32_take_paint(const GuiCall *call, MSG *message_out)
{
    static const GuiFilter paints = {.first = WM_PAINT, .last = WM_PAINT};
    GuiQueue *queue = caller_queue(call, false);
    bool taken;

    if (queue == NULL) {
        return false;
    }
    finish_paint(call, queue);

    gui_lock();
    taken = gui_queue_take(queue, &user32_desktop()->windows, &paints, scheduler_ticks(),
                           message_time(), message_out);
    gui_unlock();
    if (taken) {
        queue->paint_taken = message_out->hwnd;
        message_out->pt = pointer_now();
        user32_hook_message(call, message_out, true);
    }

    return taken;
}

bool user32_take_due_timer(const GuiCall *call, MSG *timer_out)
{
    GuiQueue *queue = caller_queue(call, false);
    GuiFilter only_timers = {0, WM_TIMER, WM_TIMER};
    bool taken;

    if (queue == NULL) {
        return false;
    }

    gui_lock();
    taken = gui_queue_take(queue, &user32_desktop()->windows, &only_timers, scheduler_ticks(),
                           message_time(), timer_out);
    gui_unlock();

    return taken && timer_out->message == WM_TIMER;
}

/*
 * What the queue holds now, as GetQueueStatus's QS_ kinds: what is posted,
 * sent or waiting at the front of the system's input for this thread, a timer
 * due, a window to paint.
 */
static uint32_t queue_present(GuiQueue *queue)
{
    uint32_t present = user32_input_waiting_kinds(queue->tid);
    uint32_t due = 0;

    if (queue->posted_count != 0 || queue->quit) {
        present |= QS_POSTMESSAGE;
    }
    /* What another thread handed over, or left word of, shows as its sends do. */
    if (sends_head[queue - queues] != NULL || queue->handed_waits || queue->notice_count != 0) {
        present |= QS_SENDMESSAGE;
    }
    gui_lock();
    if (gui_queue_next_due(queue, &due) && (int32_t) (due - scheduler_ticks()) <= 0) {
        present |= QS_TIMER;
    }
    if (gui_queue_paint_pending(queue, &user32_desktop()->windows)) {
        present |= QS_PAINT;
    }
    gui_unlock();

    return present;
}

/*
 * What came since the thread last looked: what arrived, and what is there
 * now that was not then. Only that wakes MsgWaitForMultipleObjects: a post a
 * PeekMessage saw does not, a send pending from before does (Q98WAIT2
 * post_peek, send_pend).
 */
static uint32_t queue_new(GuiQueue *queue, uint32_t present)
{
    return queue->arrived | (present & ~queue->seen);
}

/*
 * A look at the queue, by GetMessage, PeekMessage or GetQueueStatus, makes
 * all it holds old, input its filter passed over included (Q98WAIT2 key_peek).
 */
static void mark_seen(GuiQueue *queue)
{
    queue->seen = queue_present(queue);
    queue->arrived = 0;
}

/*
 * Pointer input waiting in the machine's ring is routed first: this is a
 * safe point. What another thread left for this one's windows is delivered
 * next: its sends, then what it wants done to them (ADR-728), then each
 * notice to its window's procedure, whatever the filter asks for. Pointer
 * input taken is made into its window's message here, on the window's own
 * thread, and may come to nothing. The answer is whether a message came out,
 * and if not, the tick the next timer is due at, if one runs.
 */
static bool look(GuiCall *call, GuiQueue *queue, const GuiFilter *filter, bool remove, MSG *out,
                 bool *timed_out, uint32_t *due_out)
{
    for (;;) {
        bool taken;

        user32_route_input();
        socket_watch_release();
        user32_switch_settle(call);

        finish_paint(call, queue);
        if (deliver_send(call, queue) || do_handed(call, queue) || deliver_notice(call, queue)) {
            continue;
        }

        gui_lock();
        bool posted_first = gui_queue_ahead_of_input(queue, &user32_desktop()->windows, filter);
        gui_unlock();

        /*
         * Input is taken, and so given its window, only once nothing posted
         * comes before it: a posted command may move the focus first, as
         * Notepad's File > New does when its save prompt comes up.
         */
        if (!posted_first) {
            input_look_t seen = remove ? user32_take_input(call, filter, out)
                                       : user32_look_at_input(call, filter, out);

            if (seen == InputLookAgain) {
                continue;
            }
            if (seen == InputLookFound) {
                *timed_out = false;
                mark_seen(queue);
                return true;
            }
        }

        gui_lock();
        if (remove) {
            taken = gui_queue_take(queue, &user32_desktop()->windows, filter, scheduler_ticks(),
                                   message_time(), out);
        } else {
            taken = gui_queue_look(queue, &user32_desktop()->windows, filter, scheduler_ticks(),
                                   message_time(), out);
        }
        *timed_out = !taken && gui_queue_next_due(queue, due_out);
        gui_unlock();

        if (taken && remove) {
            socket_watch_room();
            user32_dde_carry_take(call, out);
        }
        if (taken && remove && out->message == WM_PAINT) {
            queue->paint_taken = out->hwnd;
        }
        if (taken &&
            (out->message == WM_QUIT || out->message == WM_PAINT || out->message == WM_TIMER)) {
            out->pt = pointer_now();
        }

        mark_seen(queue);

        return taken;
    }
}

#define WAIT_IDLE_MILLISECONDS_PER_TICK 10U

/*
 * The queue of the thread a process started on, or NULL where it has none.
 * That thread may have ended before the others, and its slot may be another
 * process's thread by now.
 */
static GuiQueue *first_queue(const Win32Process *process)
{
    const Thread *first = process_primary_thread(process);

    return first != NULL && first->process == process
               ? queue_of(process_id(process), first->tid, false)
               : NULL;
}

/*
 * The answer is 0 at once if the process's first thread waits for input at
 * that moment, whatever its other threads do, and 0 as soon as any of them
 * looks for a message or begins to wait for one, but for PeekMessage with
 * PM_NOYIELD (Q120IDL). After a look the first thread counts as idle until it
 * has next waited (PROVISIONAL for a look of another thread's). A console
 * program always is idle: nobody waits for one to look at its messages
 * (Q97IDLE con).
 *
 * It is WAIT_TIMEOUT if the time runs out first; WAIT_FAILED, with the last
 * error as it was, for a process that ended meanwhile and for the caller's
 * own, which cannot look while it waits here (exit, self); and WAIT_FAILED
 * with ERROR_INVALID_PARAMETER for a handle that names no process (thread,
 * null). It waits a tick at a time.
 */
DWORD WINAPI u32_WaitForInputIdle(DWORD hProcess, DWORD dwMilliseconds)
{
    GuiCall call;
    DWORD answer = WAIT_FAILED;

    gui_gateway_enter(&call, GuiOpInputIdle);

    uint32_t ticks =
        (dwMilliseconds + WAIT_IDLE_MILLISECONDS_PER_TICK - 1U) / WAIT_IDLE_MILLISECONDS_PER_TICK;
    uint32_t deadline = scheduler_ticks() + ticks;
    uint32_t looks = 0;

    for (bool begun = false;; begun = true) {
        Win32Process *process = hProcess == K32_PSEUDO_PROCESS
                                    ? process_current()
                                    : handle_table_find_process(process_handles(), hProcess);

        if (process == NULL) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            answer = WAIT_FAILED;
            break;
        }

        GuiQueue *first = first_queue(process);
        uint32_t looks_before = looks;

        looks = *process_input_looks(process);

        bool looked = begun && looks != looks_before;

        if (looked && first != NULL) {
            first->input_idle = true;
        }
        if (looked || (first != NULL && first->input_idle) ||
            process_loaded_image_of(process)->headers.subsystem == IMAGE_SUBSYSTEM_WINDOWS_CUI) {
            answer = 0;
            break;
        }
        if (!process_running(process) || process == process_current()) {
            answer = WAIT_FAILED;
            break;
        }
        if (dwMilliseconds != INFINITE && (int32_t) (deadline - scheduler_ticks()) <= 0) {
            answer = WAIT_TIMEOUT;
            break;
        }
        gui_gateway_sleep(&call, 1);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * GetMessageA's wait. With nothing retrievable the thread blocks until
 * something is posted to it, input is routed to it, a window of its is
 * invalidated, a notice is left, or its next timer is due. The GUI lock is
 * released first: another thread must be able to post while this one waits
 * (documents/13 §15).
 */
static void wait_message(GuiCall *call, GuiQueue *queue, const GuiFilter *filter, MSG *message)
{
    bool timed;
    uint32_t due = 0;

    count_look(call);
    while (!look(call, queue, filter, true, message, &timed, &due)) {
        notice_settled();

        ThreadWait *wait = &call->context.thread->wait;

        wait_queue_push(&waiting[queue - queues], call->context.thread);
        wait->kind = ThreadWaitMessage;
        wait->target = 0;
        wait->timed_out = false;
        wait->has_deadline = timed;
        wait->deadline = due;
        block_for_input(call, queue);
    }
}

bool user32_take_message(GuiCall *call, MSG *message_out)
{
    GuiFilter filter = {0, 0, 0};
    GuiQueue *queue = caller_queue(call, true);
    bool timed;
    uint32_t due = 0;

    count_look(call);
    if (queue == NULL || !look(call, queue, &filter, true, message_out, &timed, &due)) {
        return false;
    }
    user32_hook_message(call, message_out, true);

    return true;
}

/*
 * DispatchMessageA's work done in the kernel, for a modal loop the kernel
 * runs: the procedure as dispatch_target finds it, called on this thread.
 */
uint32_t user32_dispatch(const GuiCall *call, const MSG *message)
{
    const GuiWindow *window = user32_window(message->hwnd);
    uint32_t arguments[4] = {message->hwnd, message->message, message->wParam, message->lParam};
    uint32_t target = 0;
    uint32_t result = 0;

    if (message->message == WM_TIMER && message->lParam != 0) {
        target = message->lParam;
        arguments[3] = message->time;
    } else if (window != NULL && window->owner_tid == call->context.tid) {
        target = window->wndproc;
    }

    if (target != 0 && !gui_gateway_call_back(call, target, arguments, NULL, 0, 3, NULL, &result)) {
        process_abort("window procedure depth");
    }

    return result;
}

/* WM_KEYFIRST to WM_KEYLAST, WM_MOUSEFIRST to WM_MOUSELAST, and the frame's mouse messages. */
#define INPUT_KEY_LAST 0x0108U
#define INPUT_FRAME_LAST 0x00A9U

static bool is_input(uint32_t message)
{
    return (message >= WM_KEYDOWN && message <= INPUT_KEY_LAST) ||
           (message >= WM_MOUSEMOVE && message <= WM_MOUSEWHEEL) ||
           (message >= WM_NCMOUSEMOVE && message <= INPUT_FRAME_LAST);
}

/*
 * What GetMessagePos and GetMessageTime answer until the next message is
 * retrieved, and GetMessageExtraInfo until the next input message: the
 * extra information keybd_event and mouse_event are given does not travel
 * with their input here, so input leaves 0 (PROVISIONAL: Q100WORD).
 */
static void remember(GuiQueue *queue, const MSG *message)
{
    queue->last_pt = message->pt;
    queue->last_time = message->time;
    if (is_input(message->message)) {
        queue->extra_info = 0;
    }
}

LONG WINAPI u32_GetMessageA(MSG *lpMsg, DWORD hWnd, DWORD wMsgFilterMin, DWORD wMsgFilterMax)
{
    GuiCall call;
    GuiFilter filter = {hWnd, wMsgFilterMin, wMsgFilterMax};
    MSG message;
    LONG result = -1;

    gui_gateway_enter(&call, GuiOpGetMessage);

    GuiQueue *queue = caller_queue(&call, true);

    if (queue == NULL || !process_user_writable(lpMsg, sizeof(*lpMsg)) ||
        (hWnd != 0 && user32_window(hWnd) == NULL)) {
        gui_gateway_leave(&call);
        return -1;
    }

    wait_message(&call, queue, &filter, &message);
    remember(queue, &message);
    user32_hook_message(&call, &message, true);

    if (process_copy_out(lpMsg, &message, sizeof(message))) {
        result = message.message == WM_QUIT ? 0 : 1;
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * GetMessageA's look, once, without waiting. PM_NOREMOVE leaves what it
 * finds where it is, input included: an MFC program calls GetMessageA only
 * once such a look has found something, and does its idle work until then.
 * The call never gives the CPU away, so all that PM_NOYIELD changes is that
 * the look does not count for WaitForInputIdle.
 */
BOOL WINAPI u32_PeekMessageA(MSG *lpMsg, DWORD hWnd, DWORD wMsgFilterMin, DWORD wMsgFilterMax,
                             DWORD wRemoveMsg)
{
    GuiCall call;
    GuiFilter filter = {hWnd, wMsgFilterMin, wMsgFilterMax};
    MSG message;
    BOOL result = FALSE;
    bool timed;
    uint32_t due;

    gui_gateway_enter(&call, GuiOpPeekMessage);

    GuiQueue *queue = caller_queue(&call, true);

    if (queue == NULL || !process_user_writable(lpMsg, sizeof(*lpMsg)) ||
        (hWnd != 0 && user32_window(hWnd) == NULL)) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    if ((wRemoveMsg & PM_NOYIELD) == 0) {
        count_look(&call);
    }
    if (look(&call, queue, &filter, (wRemoveMsg & PM_REMOVE) != 0, &message, &timed, &due)) {
        remember(queue, &message);
        user32_hook_message(&call, &message, (wRemoveMsg & PM_REMOVE) != 0);
        result = process_copy_out(lpMsg, &message, sizeof(message)) ? TRUE : FALSE;
    } else {
        notice_settled();
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * A window's message goes to the thread that owns it, whichever process that
 * is (Q08SCOPE); no window at all posts to the caller's own thread (Q04QUIT).
 */
bool user32_post(const GuiCall *call, const MSG *message)
{
    GuiQueue *queue;
    bool posted = false;
    bool elsewhere = false;
    MSG carried = *message;

    if (message->hwnd == 0) {
        queue = caller_queue(call, true);
    } else {
        const GuiWindow *window = user32_window(message->hwnd);

        queue = window != NULL ? queue_of(window->owner_pid, window->owner_tid, true) : NULL;
        elsewhere = queue != NULL && call != NULL && window->owner_pid != call->context.pid;
        if (elsewhere && !user32_dde_carry_post(&carried, window->owner_pid)) {
            queue = NULL;
        }
    }

    if (queue != NULL) {
        gui_lock();
        posted = gui_queue_post(queue, &carried);
        gui_unlock();

        if (posted) {
            wake(queue);
        }
        if (elsewhere) {
            user32_dde_carry_posted(message, &carried, posted);
        }
    }

    return posted;
}

/* To HWND_BROADCAST: every top-level window but owned ones, and TRUE (W2: Q102BCST). */
BOOL WINAPI u32_PostMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    MSG message = {hWnd, Msg, wParam, lParam, message_time(), pointer_now()};
    BOOL posted;

    gui_gateway_enter(&call, GuiOpPostMessage);

    if (user32_is_broadcast(hWnd)) {
        GuiWindows *windows = &user32_desktop()->windows;
        GuiWindowList list;

        user32_broadcast_windows(&list, false);
        for (uint32_t index = 0; index < list.count; index++) {
            const GuiWindow *window = gui_window_list_at(windows, &list, index);

            if (window != NULL) {
                message.hwnd = window->hwnd;
                (void) user32_post(&call, &message);
            }
        }
        posted = TRUE;
    } else {
        posted = user32_post(&call, &message) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return posted;
}

/*
 * A message with no window, to a thread of any process, which takes it as
 * GetMessageA or PeekMessageA's hwnd NULL; its parameters are not carried
 * as a window's DDE ones are. The thread's queue is made if it has none
 * yet; a thread that does not exist, or has ended, answers FALSE with
 * ERROR_INVALID_THREAD_ID (PROVISIONAL: Windows 95 refuses a thread with no
 * queue; Q100USR).
 */
#define ERROR_INVALID_THREAD_ID 1444U

BOOL WINAPI u32_PostThreadMessageA(DWORD idThread, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    const Thread *target = thread_find(idThread);

    if (target == NULL || target->state == ThreadTerminated) {
        thread_set_last_error(ERROR_INVALID_THREAD_ID);
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpPostMessage);

    bool posted = user32_post_thread(process_id(target->process), idThread, Msg, wParam, lParam);

    gui_gateway_leave(&call);

    return posted ? TRUE : FALSE;
}

/*
 * Until something comes to the queue that the thread has not looked at yet,
 * as MsgWaitForMultipleObjects waits with no objects for every kind.
 */
BOOL WINAPI u32_WaitMessage(void)
{
    (void) u32_MsgWaitForMultipleObjects(0, NULL, FALSE, INFINITE, QS_ALLINPUT);

    return TRUE;
}

/* Queues grow as they need, so there is nothing to set (PROVISIONAL: TRUE, Q100USR). */
BOOL WINAPI u32_SetMessageQueue(LONG cMessagesMax)
{
    (void) cMessagesMax;

    return TRUE;
}

bool user32_post_thread(uint32_t pid, uint32_t tid, uint32_t message, uint32_t wparam,
                        uint32_t lparam)
{
    GuiQueue *queue = queue_of(pid, tid, true);
    MSG posted = {0, message, wparam, lparam, message_time(), pointer_now()};

    if (queue == NULL) {
        return false;
    }

    gui_lock();
    bool left = gui_queue_post(queue, &posted);
    gui_unlock();

    if (left) {
        wake(queue);
    }

    return left;
}

bool user32_post_window(uint32_t hwnd, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    MSG posted = {hwnd, message, wparam, lparam, message_time(), pointer_now()};

    return hwnd != 0 && user32_post(NULL, &posted);
}

void user32_post_quit(const GuiCall *call, uint32_t code)
{
    GuiQueue *queue = caller_queue(call, true);

    if (queue != NULL) {
        gui_queue_quit(queue, code);
    }
}

void WINAPI u32_PostQuitMessage(LONG nExitCode)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpPostQuit);

    GuiQueue *queue = caller_queue(&call, true);

    if (queue != NULL) {
        gui_queue_quit(queue, (uint32_t) nExitCode);
    }

    gui_gateway_leave(&call);
}

/*
 * A window's timer is the caller's own window's, and SetTimer answers with
 * its id, or 1 for an id of 0, as Windows 95 does; a timer with no window
 * gets an id chosen here (Q05TIMER). The queue rounds the elapse up to
 * Windows 95's 55 ms steps (Q60PROV).
 */
DWORD WINAPI u32_SetTimer(DWORD hWnd, DWORD nIDEvent, DWORD uElapse, DWORD lpTimerFunc)
{
    GuiCall call;
    uint32_t id = 0;
    DWORD result = 0;

    gui_gateway_enter(&call, GuiOpSetTimer);

    const GuiWindow *window = hWnd != 0 ? user32_window(hWnd) : NULL;
    GuiQueue *queue = NULL;

    if (hWnd == 0 || (window != NULL && window->owner_tid == call.context.tid)) {
        queue = caller_queue(&call, true);
    }

    if (queue != NULL &&
        gui_queue_set_timer(queue, hWnd, nIDEvent, lpTimerFunc, uElapse, scheduler_ticks(), &id)) {
        result = hWnd != 0 && id == 0 ? 1 : id;
    }

    gui_gateway_leave(&call);

    return result;
}

BOOL WINAPI u32_KillTimer(DWORD hWnd, DWORD uIDEvent)
{
    GuiCall call;
    BOOL killed = FALSE;

    gui_gateway_enter(&call, GuiOpKillTimer);

    GuiQueue *queue = caller_queue(&call, false);

    if (queue != NULL && gui_queue_kill_timer(queue, hWnd, uIDEvent)) {
        killed = TRUE;
    }

    gui_gateway_leave(&call);

    return killed;
}

/* The window's paint, then its children's, each sent only if it is owed. */
void user32_update_family(const GuiCall *call, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList children;
    const GuiWindow *window = user32_window(hwnd);

    /* A paint asked for with nothing to paint is sent too (Q30DRAW, rdw_internal_upd). */
    if (window != NULL && gui_window_shown(windows, window) && gui_paint_wanted(window)) {
        user32_send(call, hwnd, WM_PAINT, 0, 0, NULL);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    gui_window_list_start(windows, &children);
    for (const GuiWindow *child = gui_window_child_at(windows, window, 0); child != NULL;
         child = gui_window_child_at(windows, window, children.count)) {
        gui_window_list_add(windows, &children, child);
    }

    for (uint32_t index = 0; index < children.count; index++) {
        user32_update_family(call, gui_window_list_hwnd(windows, &children, index));
    }
}

/*
 * A window with something to paint is sent WM_PAINT now, and nothing
 * otherwise; either way the answer is TRUE for a window (Q03PAINT). Its
 * children are brought up to date after it (PROVISIONAL until measured).
 */
BOOL WINAPI u32_UpdateWindow(DWORD hWnd)
{
    GuiCall call;
    BOOL updated = FALSE;

    gui_gateway_enter(&call, GuiOpUpdateWindow);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        updated = TRUE;
        user32_update_family(&call, hWnd);
    }

    gui_gateway_leave(&call);

    return updated;
}

/*
 * The procedure is the window's as it is now, and only for the thread that
 * owns it; a message for no window, or for a window that is gone, calls
 * nothing. A WM_TIMER that carries a TIMERPROC goes to that.
 */
uint32_t user32_dispatch_target(uint32_t msg_address)
{
    GuiCall call;
    MSG message;
    uint32_t target = 0;

    gui_gateway_enter(&call, GuiOpDispatchTarget);

    if (process_copy_in(&message, (const void *) (uintptr_t) msg_address, sizeof(message))) {
        const GuiWindow *window = user32_window(message.hwnd);

        if (message.message == WM_TIMER && message.lParam != 0) {
            target = message.lParam;
        } else if (window != NULL && window->owner_tid == call.context.tid) {
            target = window->wndproc;
        }
    }

    gui_gateway_leave(&call);

    return target;
}

uint32_t user32_request_close(uint32_t pid)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;
    uint32_t posted = 0;

    for (const GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        /* A menu's window is not closed this way. */
        if (window->owner_pid != pid || !window->visible || window->parent != 0 ||
            window->owner_hwnd != 0 || window->owner_tid == 0 || user32_is_menu_window(window)) {
            continue;
        }

        GuiQueue *queue = queue_of(window->owner_pid, window->owner_tid, true);
        MSG message = {window->hwnd, WM_CLOSE, 0, 0, message_time(), {0, 0}};

        if (queue == NULL) {
            continue;
        }

        gui_lock();
        bool queued = gui_queue_post(queue, &message);
        gui_unlock();

        if (queued) {
            posted++;
            wake(queue);
        }
    }

    return posted;
}

/* The value is the thread's, and the setter answers the one before (PROVISIONAL). */
DWORD WINAPI u32_GetMessageExtraInfo(void)
{
    GuiCall call;
    DWORD value = 0;

    gui_gateway_enter(&call, GuiOpQueueStatus);

    const GuiQueue *queue = caller_queue(&call, false);

    if (queue != NULL) {
        value = queue->extra_info;
    }

    gui_gateway_leave(&call);

    return value;
}

DWORD WINAPI u32_SetMessageExtraInfo(DWORD lParam)
{
    GuiCall call;
    DWORD old = 0;

    gui_gateway_enter(&call, GuiOpQueueStatus);

    GuiQueue *queue = caller_queue(&call, true);

    if (queue != NULL) {
        old = queue->extra_info;
        queue->extra_info = lParam;
    }

    gui_gateway_leave(&call);

    return old;
}

/* The pointer's screen position packed as two signed 16-bit halves, x low. */
DWORD WINAPI u32_GetMessagePos(void)
{
    GuiCall call;
    DWORD position = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiQueue *queue = caller_queue(&call, false);

    if (queue != NULL) {
        position = ((uint32_t) queue->last_pt.y << 16) | ((uint32_t) queue->last_pt.x & 0xFFFFU);
    }

    gui_gateway_leave(&call);

    return position;
}

LONG WINAPI u32_GetMessageTime(void)
{
    GuiCall call;
    LONG time = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiQueue *queue = caller_queue(&call, false);

    if (queue != NULL) {
        time = (LONG) queue->last_time;
    }

    gui_gateway_leave(&call);

    return time;
}

/*
 * The kinds present in the high word, the new ones in the low word (Q98WAIT2:
 * a post 0x00080008, a key 0x00010001, a send 0x00400040), each only as
 * flags asks; the look makes them old.
 */
DWORD WINAPI u32_GetQueueStatus(UINT flags)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpQueueStatus);

    GuiQueue *queue = caller_queue(&call, true);

    if (queue != NULL) {
        user32_route_input();
        socket_watch_release();

        uint32_t present = queue_present(queue);

        answer = ((present & flags) << 16) | (queue_new(queue, present) & flags);
        mark_seen(queue);
    }

    gui_gateway_leave(&call);

    return answer;
}

#define MSG_WAIT_MAX_OBJECTS 63U
#define ERROR_INVALID_EVENT_COUNT 151U

/*
 * Run 11's Q98WAIT2, case by case: input new since the thread last looked,
 * of a kind the mask names, answers WAIT_OBJECT_0 + nCount, and wins over a
 * signalled object; a wait for all is met by that input alone and never by
 * the objects; nothing is dispatched; up to 63 objects (64 → 151), checked
 * as WaitForMultipleObjects checks them. The wait looks again every tick
 * until its time is up, which is when Windows 95 answers too: 10 ms after
 * the cause (an event set at 60 ms answers at 70).
 */
DWORD WINAPI u32_MsgWaitForMultipleObjects(DWORD nCount, const DWORD *pHandles, BOOL fWaitAll,
                                           DWORD dwMilliseconds, DWORD dwWakeMask)
{
    if (nCount > MSG_WAIT_MAX_OBJECTS) {
        thread_set_last_error(ERROR_INVALID_EVENT_COUNT);
        return WAIT_FAILED;
    }

    DWORD handles[MSG_WAIT_MAX_OBJECTS];
    WaitMany many;

    if (nCount != 0 && !process_copy_in(handles, pHandles, nCount * sizeof(DWORD))) {
        thread_set_last_error(ERROR_NOACCESS);
        return WAIT_FAILED;
    }
    if (!waitable_prepare(handles, nCount, &many)) {
        return WAIT_FAILED;
    }

    GuiCall call;
    DWORD answer = WAIT_TIMEOUT;
    uint32_t ticks = (dwMilliseconds + MILLISECONDS_PER_TICK - 1U) / MILLISECONDS_PER_TICK;
    uint32_t deadline = scheduler_ticks() + ticks;

    gui_gateway_enter(&call, GuiOpMsgWait);

    GuiQueue *queue = caller_queue(&call, true);
    ThreadWait *wait = &call.context.thread->wait;
    bool waited = false;

    waitable_hold(&many);
    for (;;) {
        if (queue != NULL) {
            user32_route_input();
            socket_watch_release();
            if ((queue_new(queue, queue_present(queue)) & dwWakeMask) != 0) {
                answer = WAIT_OBJECT_0 + nCount;
                break;
            }
        }
        if (fWaitAll == FALSE && nCount != 0) {
            answer = waitable_try(&many, false);
            if (answer != WAIT_TIMEOUT) {
                break;
            }
        }
        if (dwMilliseconds != INFINITE && (int32_t) (deadline - scheduler_ticks()) <= 0) {
            answer = WAIT_TIMEOUT;
            break;
        }

        if (!waited) {
            waited = true;
            count_look(&call);
        }
        wait->many = &many;
        wait->many_release = waitable_release;
        if (queue == NULL) {
            gui_gateway_sleep(&call, 1);
        } else {
            /*
             * What comes to the queue, a send among it, wakes the thread at
             * once, as it wakes one in GetMessageA; the objects are looked at
             * again a tick later, as they were (Q98WAIT2's times).
             */
            wait_queue_push(&waiting[queue - queues], call.context.thread);
            wait->kind = ThreadWaitMessage;
            wait->target = 0;
            wait->timed_out = false;
            wait->has_deadline = true;
            wait->deadline = scheduler_ticks() + 1U;
            block_for_input(&call, queue);
        }
        wait->many = NULL;
        wait->many_release = NULL;
    }
    waitable_release(&many);

    gui_gateway_leave(&call);

    return answer;
}
