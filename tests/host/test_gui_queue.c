/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_queue.h"

#define PID 4U
#define TID 40U
#define OTHER_TID 41U
#define MARK 0x0501U

static GuiQueue queue;
static GuiWindows windows;
static const GuiFilter anything = {0, 0, 0};

static void reset(void)
{
    gui_queue_init(&queue, PID, TID);
    gui_windows_init(&windows);
}

static void post(uint32_t hwnd, uint32_t message, uint32_t wparam)
{
    MSG posted = {hwnd, message, wparam, 0, 0, {0, 0}};

    gui_queue_post(&queue, &posted);
}

static GuiWindow *visible_window(uint32_t tid)
{
    GuiWindow *window = gui_window_create(&windows, PID, tid);

    window->visible = true;

    return window;
}

static void invalidate(GuiWindow *window)
{
    window->update.left = 0;
    window->update.top = 0;
    window->update.right = 10;
    window->update.bottom = 10;
}

static uint32_t take(const GuiFilter *filter, uint32_t now, MSG *message)
{
    if (!gui_queue_take(&queue, &windows, filter, now, now * 10, message)) {
        return 0;
    }
    return message->message;
}

/*
 * Everything pending at once comes out posted first, window and thread
 * messages in the order posted, then the quit, then the paint, then the
 * timer (Q04QUIT, Q05TIMER).
 */
static void test_order(void)
{
    MSG message;
    uint32_t id;

    reset();

    GuiWindow *window = visible_window(TID);

    gui_queue_set_timer(&queue, window->hwnd, 1, 0, 50, 0, &id);
    invalidate(window);
    post(window->hwnd, MARK, 1);
    gui_queue_quit(&queue, 7);
    post(window->hwnd, MARK, 2);
    post(0, MARK, 3);

    host_expect("first posted first", take(&anything, 10, &message) == MARK && message.wParam == 1);
    host_expect("then the next posted",
                take(&anything, 10, &message) == MARK && message.wParam == 2);
    host_expect("a thread message in its turn",
                take(&anything, 10, &message) == MARK && message.wParam == 3 && message.hwnd == 0);
    host_expect("then the quit, before the paint", take(&anything, 10, &message) == WM_QUIT &&
                                                       message.wParam == 7 && message.hwnd == 0);
    host_expect("then the paint",
                take(&anything, 10, &message) == WM_PAINT && message.hwnd == window->hwnd);
    host_expect("the paint is asked for again while not validated",
                take(&anything, 10, &message) == WM_PAINT);

    memset(&window->update, 0, sizeof(window->update));
    host_expect("then the timer", take(&anything, 10, &message) == WM_TIMER &&
                                      message.wParam == 1 && message.hwnd == window->hwnd);
    host_expect("and then nothing", take(&anything, 10, &message) == 0);
}

/* A quit is state: retrieved once, and the first code asked for wins (Q04QUIT). */
static void test_quit(void)
{
    MSG message;

    reset();
    gui_queue_quit(&queue, 8);
    gui_queue_quit(&queue, 9);

    host_expect("the first code wins",
                take(&anything, 0, &message) == WM_QUIT && message.wParam == 8);
    host_expect("a quit is retrieved once", take(&anything, 0, &message) == 0);

    gui_queue_quit(&queue, 10);
    host_expect("a later quit is a new one",
                take(&anything, 0, &message) == WM_QUIT && message.wParam == 10);
}

/*
 * A menu that is open has what the program posts dispatched (Q41MDIB, remax):
 * the oldest first, and nothing else that waits.
 */
static void test_take_posted(void)
{
    MSG message;

    reset();

    GuiWindow *window = visible_window(TID);

    invalidate(window);
    gui_queue_quit(&queue, 7);
    host_expect("a quit and a paint are not messages posted",
                !gui_queue_take_posted(&queue, &message) && message.message == 0);

    post(window->hwnd, MARK, 1);
    post(0, MARK, 2);
    host_expect("the oldest posted", gui_queue_take_posted(&queue, &message) &&
                                         message.hwnd == window->hwnd && message.wParam == 1);
    host_expect("then the thread's own", gui_queue_take_posted(&queue, &message) &&
                                             message.hwnd == 0 && message.wParam == 2);
    host_expect("and no more", !gui_queue_take_posted(&queue, &message));
    host_expect("the quit waits for the program's own loop",
                take(&anything, 0, &message) == WM_QUIT && message.wParam == 7);
}

/* A timer that fell behind fires once, not once per period missed (Q05TIMER). */
static void test_timer_coalescing(void)
{
    MSG message;
    uint32_t id;

    reset();

    GuiWindow *window = visible_window(TID);

    gui_queue_set_timer(&queue, window->hwnd, 5, 0, 50, 0, &id);

    host_expect("not due early", take(&anything, 5, &message) == 0);
    host_expect("due late", take(&anything, 60, &message) == WM_TIMER);
    host_expect("ten steps missed make one message", take(&anything, 60, &message) == 0);
    host_expect("the next is a step from when it fired, on the step's boundary",
                take(&anything, 60, &message) == 0 && take(&anything, 61, &message) == WM_TIMER);

    uint32_t due = 0;

    host_expect("the next due time is known", gui_queue_next_due(&queue, &due) && due == 66);
}

/*
 * Windows 95 fires timers on its 55 ms tick: 1, 10, 50 and 55 ms take one
 * step, 56 to 110 two, 300 six (Q60PROV), 0 one and 200 four (Q05TIMER).
 */
static void test_timer_steps(void)
{
    host_expect("0 ms is one step", gui_timer_steps(0) == 1);
    host_expect("1 ms is one step", gui_timer_steps(1) == 1);
    host_expect("55 ms is one step", gui_timer_steps(55) == 1);
    host_expect("56 ms is two", gui_timer_steps(56) == 2);
    host_expect("110 ms is two", gui_timer_steps(110) == 2);
    host_expect("200 ms is four", gui_timer_steps(200) == 4);
    host_expect("300 ms is six", gui_timer_steps(300) == 6);
    host_expect("the largest elapse does not wrap", gui_timer_steps(0xFFFFFFFFU) == 78090315U);

    /* The boundaries fall at 0, 6, 11, 17, 22, ... ticks: 5.5 ticks apart. */
    host_expect("from 0, the first boundary is at 6", gui_timer_due(0, 1) == 6);
    host_expect("from 5, still at 6", gui_timer_due(5, 1) == 6);
    host_expect("from 6, the next, at 11", gui_timer_due(6, 1) == 11);
    host_expect("from 10, at 11", gui_timer_due(10, 1) == 11);
    host_expect("from 11, at 17", gui_timer_due(11, 1) == 17);
    host_expect("two steps from 0 are 11 ticks", gui_timer_due(0, 2) == 11);
    host_expect("six steps from 0 are 33 ticks", gui_timer_due(0, 6) == 33);
    host_expect("six steps from 7 end at 39", gui_timer_due(7, 6) == 39);
    host_expect("one step from 109 is 110", gui_timer_due(109, 1) == 110);
    host_expect("one step from 110 is 116", gui_timer_due(110, 1) == 116);
    host_expect("near the wrap, still ahead",
                (int32_t) (gui_timer_due(0xFFFFFFF0U, 1) - 0xFFFFFFF0U) > 0 &&
                    (int32_t) (gui_timer_due(0xFFFFFFF0U, 1) - 0xFFFFFFF0U) <= 6);
}

static void test_timers(void)
{
    MSG message;
    uint32_t id = 99;
    uint32_t first;
    uint32_t second;

    reset();

    GuiWindow *window = visible_window(TID);

    host_expect("a window's timer keeps its id",
                gui_queue_set_timer(&queue, window->hwnd, 5, 0, 10, 0, &id) && id == 5);
    host_expect("setting it again replaces it",
                gui_queue_set_timer(&queue, window->hwnd, 5, 0, 100, 0, &id) &&
                    take(&anything, 10, &message) == 0 &&
                    take(&anything, 11, &message) == WM_TIMER);
    host_expect("a window's timer may be 0",
                gui_queue_set_timer(&queue, window->hwnd, 0, 0, 10, 0, &id) && id == 0);
    host_expect("a thread's timers get ids of their own",
                gui_queue_set_timer(&queue, 0, 0, 0, 10, 0, &first) &&
                    gui_queue_set_timer(&queue, 0, 0, 0, 10, 0, &second) && first != 0 &&
                    second != 0 && first != second);

    host_expect("killed once", gui_queue_kill_timer(&queue, window->hwnd, 5));
    host_expect("not twice", !gui_queue_kill_timer(&queue, window->hwnd, 5));
    host_expect("nor one that never was", !gui_queue_kill_timer(&queue, window->hwnd, 999));

    gui_queue_kill_window_timers(&queue, window->hwnd);
    host_expect("a window's timers die with it", !gui_queue_kill_timer(&queue, window->hwnd, 0));
    host_expect("but not the thread's", gui_queue_kill_timer(&queue, 0, first));

    host_expect("a TIMERPROC travels in lParam",
                gui_queue_set_timer(&queue, window->hwnd, 9, 0x401234, 1, 0, &id) &&
                    take(&anything, 6, &message) == WM_TIMER && message.lParam == 0x401234);

    reset();
    for (uint32_t index = 0; index < GUI_QUEUE_TIMER_CAPACITY; index++) {
        gui_queue_set_timer(&queue, 0, 0, 0, 10, 0, &id);
    }
    host_expect("the timer table fills, then refuses",
                !gui_queue_set_timer(&queue, 0, 0, 0, 10, 0, &id));
}

/* DestroyWindow flushes what was posted to the window (Q32SBAR, class). */
static void test_forget(void)
{
    MSG message;

    reset();

    GuiWindow *window = visible_window(TID);
    MSG gone = {window->hwnd, WM_USER, 1, 0, 0, {0, 0}};
    MSG kept = {0, WM_USER, 2, 0, 0, {0, 0}};

    gui_queue_post(&queue, &gone);
    gui_queue_post(&queue, &kept);
    gui_queue_post(&queue, &gone);
    gui_queue_forget_window(&queue, window->hwnd);
    host_expect("what was posted to a window goes with it, the rest kept",
                take(&anything, 0, &message) == WM_USER && message.wParam == 2 &&
                    take(&anything, 0, &message) == 0);
}

static void test_filters(void)
{
    MSG message;

    reset();

    GuiWindow *mine = visible_window(TID);
    GuiWindow *other = visible_window(TID);
    GuiFilter only_other = {other->hwnd, 0, 0};
    GuiFilter only_paint = {0, WM_PAINT, WM_PAINT};

    post(mine->hwnd, MARK, 1);
    post(other->hwnd, MARK, 2);
    post(0, MARK, 3);

    host_expect("a window filter takes that window's message, out of turn",
                take(&only_other, 0, &message) == MARK && message.wParam == 2);
    host_expect("and nothing else", take(&only_other, 0, &message) == 0);
    host_expect("a range passes over what it excludes", take(&only_paint, 0, &message) == 0);
    host_expect("which is still there, in order",
                take(&anything, 0, &message) == MARK && message.wParam == 1 &&
                    take(&anything, 0, &message) == MARK && message.wParam == 3);

    invalidate(other);
    invalidate(mine);
    host_expect("the top window paints first",
                take(&only_paint, 0, &message) == WM_PAINT && message.hwnd == other->hwnd);

    GuiWindow *foreign = visible_window(OTHER_TID);

    memset(&mine->update, 0, sizeof(mine->update));
    memset(&other->update, 0, sizeof(other->update));
    invalidate(foreign);
    host_expect("another thread's window never paints here", take(&anything, 0, &message) == 0);

    foreign->visible = false;
    invalidate(mine);
    mine->visible = false;
    host_expect("nor does a hidden one", take(&anything, 0, &message) == 0);

    memset(&mine->update, 0, sizeof(mine->update));
    mine->visible = true;
    mine->frame_dirty = true;
    mine->window = (RECT) {0, 0, 100, 100};
    mine->client = mine->window;
    host_expect("a frame owed by a window with none is no paint",
                take(&anything, 0, &message) == 0);
    mine->client = (RECT) {4, 23, 96, 96};
    host_expect("an uncovered frame alone is a paint",
                take(&anything, 0, &message) == WM_PAINT && message.hwnd == mine->hwnd);
}

/* A parent paints before its children, and a child of a hidden or minimized one never. */
static void test_child_paint(void)
{
    MSG message;

    reset();

    GuiWindow *parent = visible_window(TID);
    GuiWindow *child = gui_window_create_child(&windows, PID, TID, parent);

    child->visible = true;
    invalidate(child);
    invalidate(parent);
    host_expect("the parent first",
                take(&anything, 0, &message) == WM_PAINT && message.hwnd == parent->hwnd);

    memset(&parent->update, 0, sizeof(parent->update));
    host_expect("then the child",
                take(&anything, 0, &message) == WM_PAINT && message.hwnd == child->hwnd);

    parent->visible = false;
    host_expect("nothing while the parent is hidden", take(&anything, 0, &message) == 0);

    parent->visible = true;
    parent->style = WS_MINIMIZE;
    host_expect("nor while it is minimized (Q41MDIB, mintop)", take(&anything, 0, &message) == 0);
    parent->style = 0;
    host_expect("and then the child again",
                take(&anything, 0, &message) == WM_PAINT && message.hwnd == child->hwnd);
}

/* What arrives is marked by its GetQueueStatus kind, for the waits that ask what is new. */
static void test_arrived(void)
{
    reset();

    GuiWindow *window = visible_window(TID);

    host_expect_u32("nothing has come", queue.arrived, 0);
    post(window->hwnd, MARK, 1);
    host_expect_u32("a post", queue.arrived, QS_POSTMESSAGE);
    host_expect_u32("a move", gui_queue_input_kind(WM_MOUSEMOVE), QS_MOUSEMOVE);
    host_expect_u32("a release is a button", gui_queue_input_kind(WM_RBUTTONUP), QS_MOUSEBUTTON);
    host_expect_u32("a key", gui_queue_input_kind(WM_KEYDOWN), QS_KEY);
    host_expect_u32("a double-click is a button", gui_queue_input_kind(WM_MBUTTONDBLCLK),
                    QS_MOUSEBUTTON);
    host_expect_u32("and so is the wheel", gui_queue_input_kind(WM_MOUSEWHEEL), QS_MOUSEBUTTON);
    host_expect_u32("a character is a key", gui_queue_input_kind(WM_SYSCHAR), QS_KEY);

    host_expect("no paint is pending", !gui_queue_paint_pending(&queue, &windows));
    invalidate(window);
    host_expect("then one is", gui_queue_paint_pending(&queue, &windows));
}

/*
 * A window filter takes what the windows inside that window are owed too,
 * however deep, and nothing of its parent's or of another's (user.mouse_filter).
 */
static void test_window_filter_reaches_inside(void)
{
    MSG message;
    uint32_t id;

    reset();

    GuiWindow *outer = visible_window(TID);
    GuiWindow *child = gui_window_create_child(&windows, PID, TID, outer);
    GuiWindow *deep = gui_window_create_child(&windows, PID, TID, child);
    GuiWindow *beside = gui_window_create_child(&windows, PID, TID, outer);
    GuiFilter of_outer = {outer->hwnd, 0, 0};
    GuiFilter of_child = {child->hwnd, 0, 0};

    host_expect("the filter of a window lets a window deep inside it through",
                gui_filter_allows(&windows, &of_outer, deep->hwnd, MARK));
    host_expect("but not its parent's", !gui_filter_allows(&windows, &of_child, outer->hwnd, MARK));
    host_expect("nor what is beside it",
                !gui_filter_allows(&windows, &of_child, beside->hwnd, MARK));
    host_expect("nor a thread message", !gui_filter_allows(&windows, &of_child, 0, MARK));

    post(beside->hwnd, MARK, 1);
    post(deep->hwnd, MARK, 2);
    host_expect("a message posted deep inside comes past one beside",
                gui_queue_ahead_of_input(&queue, &windows, &of_child) &&
                    take(&of_child, 0, &message) == MARK && message.wParam == 2);
    host_expect("which stays", take(&of_child, 0, &message) == 0 &&
                                   take(&of_outer, 0, &message) == MARK && message.wParam == 1);

    gui_queue_set_timer(&queue, deep->hwnd, 1, 0, 50, 0, &id);
    host_expect("a timer deep inside is its timer",
                take(&of_child, 10, &message) == WM_TIMER && message.hwnd == deep->hwnd);
}

/* What the mouse did is asked for by the client's name and by the frame's. */
static void test_filter_input_kinds(void)
{
    static const struct
    {
        const char *what;
        uint32_t first;
        uint32_t last;
        uint32_t kinds;
    } cases[] = {
        {"no range asks for all input", 0, 0, QS_INPUT},
        {"the keys", WM_KEYDOWN, WM_KEYLAST, QS_KEY},
        {"a move in the client", WM_MOUSEMOVE, WM_MOUSEMOVE, QS_MOUSEMOVE},
        {"a move on the frame", WM_NCMOUSEMOVE, WM_NCMOUSEMOVE, QS_MOUSEMOVE},
        {"the client's buttons", WM_LBUTTONDOWN, WM_MBUTTONDBLCLK, QS_MOUSEBUTTON},
        {"the frame's buttons", WM_NCLBUTTONDOWN, WM_NCMBUTTONDBLCLK, QS_MOUSEBUTTON},
        {"the wheel's turns with the buttons", WM_MOUSEWHEEL, WM_MOUSEWHEEL, QS_MOUSEBUTTON},
        {"all before the mouse is no input", 1, WM_NCMOUSEMOVE - 1, 0},
        {"what is between the frame's and the keys is none", WM_NCMBUTTONDBLCLK + 1, WM_KEYDOWN - 1,
         0},
        {"a range over keys and moves", WM_KEYDOWN, WM_MOUSEMOVE, QS_KEY | QS_MOUSEMOVE},
    };

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        GuiFilter filter = {0, cases[index].first, cases[index].last};

        host_expect(cases[index].what, gui_filter_input_kinds(&filter) == cases[index].kinds);
    }
}

/* What is posted, or a quit, keeps the system's input waiting, as far as the filter takes it. */
static void test_ahead_of_input(void)
{
    GuiFilter painting = {0, WM_PAINT, WM_PAINT};
    GuiFilter mark_only = {0, MARK, MARK};
    MSG message;

    reset();
    host_expect("an empty queue lets input be taken",
                !gui_queue_ahead_of_input(&queue, &windows, &anything));

    post(0, MARK, 1);
    host_expect("a posted message comes first",
                gui_queue_ahead_of_input(&queue, &windows, &anything));
    host_expect("unless the filter passes over it",
                !gui_queue_ahead_of_input(&queue, &windows, &painting) &&
                    gui_queue_ahead_of_input(&queue, &windows, &mark_only));
    (void) take(&anything, 0, &message);
    host_expect("taken, input is next", !gui_queue_ahead_of_input(&queue, &windows, &anything));

    gui_queue_quit(&queue, 0);
    host_expect("a quit comes first", gui_queue_ahead_of_input(&queue, &windows, &anything));
    host_expect("unless the filter passes over it too",
                !gui_queue_ahead_of_input(&queue, &windows, &painting));
}

/* A full queue refuses the next post and loses nothing it holds. */
static uint32_t look(uint32_t now, MSG *message)
{
    if (!gui_queue_look(&queue, &windows, &anything, now, now * 10, message)) {
        return 0;
    }
    return message->message;
}

/*
 * PM_NOREMOVE: each kind is seen where take would find it and is still there
 * afterwards, a timer's due time included; input is passed over, and is the
 * caller's to look at.
 */
static void test_look(void)
{
    MSG message;
    uint32_t id;

    reset();

    GuiWindow *window = visible_window(TID);

    gui_queue_set_timer(&queue, window->hwnd, 1, 0, 50, 0, &id);
    post(window->hwnd, MARK, 1);
    gui_queue_quit(&queue, 7);

    host_expect("the posted message is seen", look(10, &message) == MARK && message.wParam == 1);
    host_expect("and seen again", look(10, &message) == MARK);
    host_expect("and still taken", take(&anything, 10, &message) == MARK);
    host_expect("the quit is seen", look(10, &message) == WM_QUIT && message.wParam == 7);
    host_expect("and still taken once", take(&anything, 10, &message) == WM_QUIT &&
                                            take(&anything, 10, &message) == WM_TIMER);

    host_expect("a timer seen early is not due", look(10, &message) == 0);
    host_expect("a timer seen when due", look(11, &message) == WM_TIMER);
    host_expect("keeps its due time", take(&anything, 11, &message) == WM_TIMER);

    invalidate(window);
    host_expect("a paint is seen before the next timer", look(16, &message) == WM_PAINT);
}

static void test_overflow(void)
{
    MSG message;
    uint32_t taken = 0;

    reset();
    for (uint32_t index = 0; index < GUI_QUEUE_POSTED_CAPACITY; index++) {
        MSG posted = {0, MARK, index, 0, 0, {0, 0}};

        host_expect("a post fits", gui_queue_post(&queue, &posted));
    }

    MSG extra = {0, MARK, 999, 0, 0, {0, 0}};

    host_expect("one more is refused", !gui_queue_post(&queue, &extra));

    while (take(&anything, 0, &message) == MARK) {
        host_expect("in order, and none overwritten", message.wParam == taken);
        taken++;
    }
    host_expect_u32("every post came back", taken, GUI_QUEUE_POSTED_CAPACITY);
}

/* Notices come out in the order they were left, and a full queue drops, never overwrites. */
static void test_notices(void)
{
    MSG notice;
    uint32_t taken = 0;

    reset();
    for (uint32_t index = 0; index < GUI_QUEUE_NOTICES_IN_PLACE; index++) {
        MSG left = {0x282, MARK, index, 0, 0, {0, 0}};

        host_expect("room for one more", !gui_queue_notices_full(&queue));
        host_expect("a notice fits", gui_queue_notify(&queue, &left));
    }
    host_expect("and then none", gui_queue_notices_full(&queue));

    MSG extra = {0x282, MARK, 999, 0, 0, {0, 0}};

    host_expect("one more is refused", !gui_queue_notify(&queue, &extra));
    host_expect_u32("and counted", queue.notices_dropped, 1);

    while (gui_queue_take_notice(&queue, &notice)) {
        host_expect("in order", notice.wParam == taken && notice.hwnd == 0x282);
        taken++;
    }
    host_expect_u32("every one", taken, GUI_QUEUE_NOTICES_IN_PLACE);

    MSG posted = {0, MARK, 7, 0, 0, {0, 0}};

    gui_queue_post(&queue, &posted);
    host_expect("a notice is not a posted message", !gui_queue_take_notice(&queue, &notice));
}

static void notify(uint32_t number)
{
    MSG left = {0x282, MARK, number, 0, 0, {0, 0}};

    host_expect("a notice fits", gui_queue_notify(&queue, &left));
}

static void expect_notice(uint32_t number)
{
    MSG notice = {0};

    host_expect("a notice waits", gui_queue_take_notice(&queue, &notice));
    host_expect_u32("the oldest", notice.wParam, number);
}

/*
 * A longer row lent while notices wait, once and again, keeps them and their
 * order, wherever the oldest stood; with the last one taken the queue goes
 * back to its own places.
 */
static void test_lent_notices(void)
{
    static MSG longer[20];
    static MSG longest[50];
    uint32_t left = 0;
    uint32_t taken = 0;

    reset();
    while (left < GUI_QUEUE_NOTICES_IN_PLACE) {
        notify(left++);
    }
    /* The oldest stands in the middle of the row, and the newest before it. */
    for (uint32_t index = 0; index < 5; index++) {
        expect_notice(taken++);
        notify(left++);
    }
    gui_queue_lend_notices(&queue, longer, 20);
    host_expect("room again", !gui_queue_notices_full(&queue));
    while (!gui_queue_notices_full(&queue)) {
        notify(left++);
    }
    host_expect_u32("as many as were lent", left - taken, 20);
    for (uint32_t index = 0; index < 7; index++) {
        expect_notice(taken++);
        notify(left++);
    }
    host_expect("the row lent first is in use", queue.lent_notices == longer);
    gui_queue_lend_notices(&queue, longest, 50);
    memset(longer, 0xEE, sizeof(longer));
    while (!gui_queue_notices_full(&queue)) {
        notify(left++);
    }
    host_expect_u32("as many as were lent then", left - taken, 50);
    while (taken < left) {
        host_expect("the row lent last is in use", queue.lent_notices == longest);
        expect_notice(taken++);
    }
    host_expect("given back with the last one", queue.lent_notices == NULL);
    host_expect_u32("none lost", queue.notices_dropped, 0);

    memset(longest, 0xEE, sizeof(longest));
    for (uint32_t index = 0; index < GUI_QUEUE_NOTICES_IN_PLACE; index++) {
        notify(index);
    }
    host_expect("its own places again", gui_queue_notices_full(&queue));
    for (uint32_t index = 0; index < GUI_QUEUE_NOTICES_IN_PLACE; index++) {
        expect_notice(index);
    }
}

/* The newest notice of a message for a window is found, and only one still waiting. */
static void test_last_notice(void)
{
    static MSG longer[20];
    MSG other_window = {0x286, MARK, 900, 0, 0, {0, 0}};
    MSG other_message = {0x282, MARK + 1, 901, 0, 0, {0, 0}};
    MSG found = {0};
    uint32_t left = 0;

    reset();
    host_expect("none in an empty queue", !gui_queue_last_notice(&queue, 0x282, MARK, &found));
    /* The oldest stands in the middle of the row, and the newest before it. */
    while (left < GUI_QUEUE_NOTICES_IN_PLACE) {
        notify(left++);
    }
    for (uint32_t index = 0; index < 5; index++) {
        expect_notice(index);
    }
    notify(left++);
    host_expect("another window's fits", gui_queue_notify(&queue, &other_window));
    host_expect("another message fits", gui_queue_notify(&queue, &other_message));
    host_expect("one waits", gui_queue_last_notice(&queue, 0x282, MARK, &found));
    host_expect_u32("the newest", found.wParam, left - 1);
    gui_queue_lend_notices(&queue, longer, 20);
    notify(left);
    host_expect("in a longer row too", gui_queue_last_notice(&queue, 0x282, MARK, &found));
    host_expect_u32("the newest there", found.wParam, left);
    host_expect("another window's own", gui_queue_last_notice(&queue, 0x286, MARK, &found));
    host_expect_u32("is what is found for it", found.wParam, 900);
    while (gui_queue_take_notice(&queue, &found)) {
    }
    host_expect("none once all are taken", !gui_queue_last_notice(&queue, 0x282, MARK, &found));
}

void test_gui_queue(void)
{
    test_ahead_of_input();
    test_order();
    test_quit();
    test_take_posted();
    test_timer_coalescing();
    test_timer_steps();
    test_timers();
    test_forget();
    test_filters();
    test_window_filter_reaches_inside();
    test_filter_input_kinds();
    test_child_paint();
    test_arrived();
    test_look();
    test_overflow();
    test_notices();
    test_last_notice();
    test_lent_notices();
}
