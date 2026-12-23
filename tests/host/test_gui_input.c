/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_input.h"
#include "gui_window.h"

#define PID 5U
#define TID 50U

static const RECT screen = {0, 0, 640, 480};
static GuiWindows windows;

static InputEvent move(int32_t dx, int32_t dy)
{
    InputEvent event;

    memset(&event, 0, sizeof(event));
    event.type = InputPointerMove;
    event.u.move.dx = dx;
    event.u.move.dy = dy;

    return event;
}

static InputEvent button(uint8_t which, bool pressed)
{
    InputEvent event;

    memset(&event, 0, sizeof(event));
    event.type = InputPointerButton;
    event.u.button.button = which;
    event.u.button.pressed = pressed ? 1 : 0;

    return event;
}

/* The pointer starts in the middle, goes further for a quick move and stays on the screen. */
static void test_pointer(void)
{
    GuiPointer pointer;
    InputEvent event;

    gui_pointer_init(&pointer, screen);
    host_expect("it starts in the middle", pointer.x == 320 && pointer.y == 240);
    host_expect("unseen", !pointer.seen);

    event = move(2, -1);
    host_expect("a slow move goes as far as its counts, and it is seen now",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerMoved &&
                    pointer.x == 322 && pointer.y == 239 && pointer.seen);
    event = move(4, -9);
    host_expect("a quicker one twice as far",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerMoved &&
                    pointer.x == 330 && pointer.y == 221);

    event = move(-1000, 1000);
    host_expect("a long move stops at the edge",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerMoved && pointer.x == 0 &&
                    pointer.y == 479);

    event = move(-5, 5);
    host_expect("pushing on past the edge is nothing",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerNothing);

    event = button(InputButtonLeft, true);
    host_expect("the left button down",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerPressed &&
                    pointer.keys == MK_LBUTTON);
    host_expect("again is nothing new",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerNothing);

    host_expect("named by its key bit", pointer.button == MK_LBUTTON);

    event = button(InputButtonRight, true);
    host_expect("the right button down, while the left is held",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerPressed &&
                    pointer.keys == (MK_LBUTTON | MK_RBUTTON) && pointer.button == MK_RBUTTON);

    event = button(InputButtonLeft, false);
    host_expect("the left button up",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerReleased &&
                    pointer.keys == MK_RBUTTON && pointer.button == MK_LBUTTON);

    event = button(InputButtonMiddle, true);
    host_expect("the middle button down",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerPressed &&
                    pointer.keys == (MK_RBUTTON | MK_MBUTTON) && pointer.button == MK_MBUTTON);
    event = button(InputButtonRight, false);
    host_expect("the right button up",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerReleased &&
                    pointer.keys == MK_MBUTTON && pointer.button == MK_RBUTTON);
    event = button(InputButtonRight, false);
    host_expect("up again is nothing, and names nothing new",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerNothing &&
                    pointer.button == MK_RBUTTON);

    InputEvent place;

    memset(&place, 0, sizeof(place));
    place.type = InputPointerAbsolute;
    place.u.absolute.x = 0;
    place.u.absolute.y = 0;
    host_expect("an absolute place at one corner",
                gui_pointer_apply(&pointer, &place, screen) == GuiPointerMoved && pointer.x == 0 &&
                    pointer.y == 0);
    place.u.absolute.x = 65535;
    place.u.absolute.y = 65535;
    gui_pointer_apply(&pointer, &place, screen);
    host_expect("the other", pointer.x == 639 && pointer.y == 479);
    place.u.absolute.x = (uint16_t) ((134U * 65536U + 32768U) / 640U);
    place.u.absolute.y = (uint16_t) ((99U * 65536U + 32768U) / 480U);
    gui_pointer_apply(&pointer, &place, screen);
    host_expect("the middle of a pixel is that pixel", pointer.x == 134 && pointer.y == 99);
    host_expect("placed there again, it is still a move",
                gui_pointer_apply(&pointer, &place, screen) == GuiPointerMoved);

    host_expect_u32("a move is WM_MOUSEMOVE", gui_pointer_message(GuiPointerMoved, MK_RBUTTON),
                    WM_MOUSEMOVE);
    host_expect_u32("a left press WM_LBUTTONDOWN",
                    gui_pointer_message(GuiPointerPressed, MK_LBUTTON), WM_LBUTTONDOWN);
    host_expect_u32("a left release WM_LBUTTONUP",
                    gui_pointer_message(GuiPointerReleased, MK_LBUTTON), WM_LBUTTONUP);
    host_expect_u32("a right press WM_RBUTTONDOWN",
                    gui_pointer_message(GuiPointerPressed, MK_RBUTTON), WM_RBUTTONDOWN);
    host_expect_u32("a right release WM_RBUTTONUP",
                    gui_pointer_message(GuiPointerReleased, MK_RBUTTON), WM_RBUTTONUP);
    host_expect_u32("a middle press WM_MBUTTONDOWN",
                    gui_pointer_message(GuiPointerPressed, MK_MBUTTON), WM_MBUTTONDOWN);
    host_expect_u32("a middle release WM_MBUTTONUP",
                    gui_pointer_message(GuiPointerReleased, MK_MBUTTON), WM_MBUTTONUP);
    host_expect_u32("nothing is no message", gui_pointer_message(GuiPointerNothing, MK_LBUTTON), 0);
    host_expect("presses",
                gui_pointer_is_press(WM_LBUTTONDOWN) && gui_pointer_is_press(WM_RBUTTONDOWN) &&
                    gui_pointer_is_press(WM_MBUTTONDOWN) && !gui_pointer_is_press(WM_RBUTTONUP) &&
                    !gui_pointer_is_press(WM_RBUTTONDBLCLK) && !gui_pointer_is_press(WM_MOUSEMOVE));
    host_expect("buttons", gui_pointer_is_button(WM_LBUTTONDOWN) &&
                               gui_pointer_is_button(WM_MBUTTONDBLCLK) &&
                               !gui_pointer_is_button(WM_MOUSEMOVE) &&
                               !gui_pointer_is_button(WM_MBUTTONDBLCLK + 1U));
}

typedef struct
{
    GuiPointerSpeed speed;
    int32_t counts;
    int32_t distance;
} SpeedCase;

/*
 * What each setting makes of a move's counts, from Q112MOVE's trace: the
 * same on both axes and both ways, and each axis on its own.
 */
static void test_speed(void)
{
    static const SpeedCase cases[] = {
        {{{2, 0}, 1}, 2, 2},       {{{2, 0}, 1}, 3, 6},     {{{2, 0}, 1}, 100, 200},
        {{{0, 0}, 0}, 100, 100},   {{{2, 0}, 0}, 100, 100}, {{{0, 0}, 1}, 1, 2},
        {{{4, 6}, 2}, 4, 4},       {{{4, 6}, 2}, 5, 10},    {{{4, 6}, 2}, 6, 12},
        {{{4, 6}, 2}, 7, 28},      {{{10, 4}, 2}, 10, 10},  {{{10, 4}, 2}, 11, 44},
        {{{3, 5}, 3}, 20, 40},     {{{2, 0}, 2}, 2, 2},     {{{2, 0}, 2}, 3, 12},
        {{{65535, 0}, 1}, 40, 40},
    };
    GuiPointer pointer;
    InputEvent event;
    bool right = true;
    bool up = true;

    for (uint32_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        gui_pointer_init(&pointer, screen);
        pointer.speed = cases[index].speed;
        event = move(cases[index].counts, 0);
        gui_pointer_apply(&pointer, &event, screen);
        right = right && pointer.x == 320 + cases[index].distance && pointer.y == 240;
        event = move(0, -cases[index].counts);
        gui_pointer_apply(&pointer, &event, screen);
        up = up && pointer.x == 320 + cases[index].distance &&
             pointer.y == 240 - cases[index].distance;
    }
    host_expect("each setting takes a move across as far as Windows 95 does", right);
    host_expect("and one up as far", up);

    gui_pointer_init(&pointer, screen);
    event = move(1, 3);
    gui_pointer_apply(&pointer, &event, screen);
    host_expect("each axis on its own", pointer.x == 321 && pointer.y == 246);
}

static GuiWindow *top_level(RECT rect, RECT client)
{
    GuiWindow *window = gui_window_create(&windows, PID, TID);

    window->window = rect;
    window->client = client;
    window->visible = true;

    return window;
}

static GuiWindow *child(GuiWindow *parent, RECT rect)
{
    GuiWindow *window = gui_window_create_child(&windows, PID, TID, parent);

    window->window = rect;
    window->client = rect;
    window->visible = true;

    return window;
}

/* The window under a point: the top one, then down its children. */
static void test_hit(void)
{
    gui_windows_init(&windows);

    GuiWindow *a = top_level((RECT) {40, 40, 360, 280}, (RECT) {44, 63, 356, 276});
    GuiWindow *button = child(a, (RECT) {64, 83, 204, 115});
    GuiWindow *b = top_level((RECT) {240, 200, 560, 440}, (RECT) {244, 223, 556, 436});

    host_expect("the desktop is nobody", gui_window_from_point(&windows, 10, 10) == NULL);
    host_expect("a's client", gui_window_from_point(&windows, 300, 100) == a);
    host_expect("a's caption", gui_window_from_point(&windows, 100, 50) == a);
    host_expect("a's child", gui_window_from_point(&windows, 100, 90) == button);
    host_expect("b over a", gui_window_from_point(&windows, 300, 250) == b);
    host_expect("the right and bottom edges are outside",
                gui_window_from_point(&windows, 204, 90) == a &&
                    gui_window_from_point(&windows, 100, 115) == a);

    button->visible = false;
    host_expect("a hidden child is passed over", gui_window_from_point(&windows, 100, 90) == a);
    button->visible = true;

    gui_window_raise(&windows, a);
    host_expect("raised, a is over b", gui_window_from_point(&windows, 300, 250) == a);

    b->visible = false;
    a->visible = false;
    host_expect("hidden windows are passed over",
                gui_window_from_point(&windows, 300, 250) == NULL);
}

static GuiInputRecord record(uint32_t message, int32_t x)
{
    GuiInputRecord made = {message, x, 0, 0, 0, 0, 0, 0};

    return made;
}

/* The system's queue keeps order, merges moves in a row and drops the newest when full. */
static void test_system_queue(void)
{
    GuiInputQueue queue;
    GuiInputRecord made;

    gui_input_queue_init(&queue);
    host_expect("empty", gui_input_queue_peek(&queue) == NULL);

    made = record(WM_MOUSEMOVE, 1);
    gui_input_queue_push(&queue, &made);
    made = record(WM_MOUSEMOVE, 2);
    gui_input_queue_push(&queue, &made);
    made = record(WM_LBUTTONDOWN, 2);
    gui_input_queue_push(&queue, &made);
    made = record(WM_MOUSEMOVE, 3);
    gui_input_queue_push(&queue, &made);

    host_expect("two moves in a row are one, the later",
                gui_input_queue_peek(&queue)->message == WM_MOUSEMOVE &&
                    gui_input_queue_peek(&queue)->x == 2);
    gui_input_queue_remove(&queue, 0);
    host_expect("then the press", gui_input_queue_peek(&queue)->message == WM_LBUTTONDOWN);
    gui_input_queue_remove(&queue, 0);
    host_expect("a move after a press is its own", gui_input_queue_peek(&queue)->x == 3);
    gui_input_queue_remove(&queue, 0);
    host_expect("and then nothing", gui_input_queue_peek(&queue) == NULL);

    for (uint32_t index = 0; index < GUI_INPUT_QUEUE_CAPACITY + 3; index++) {
        made = record(index % 2 == 0 ? WM_LBUTTONDOWN : WM_LBUTTONUP, (int32_t) index);
        gui_input_queue_push(&queue, &made);
    }
    host_expect_u32("full, the newest are lost", queue.dropped, 3);
    host_expect("the oldest kept", gui_input_queue_peek(&queue)->x == 0);
}

/* A record taken from the middle leaves the rest in order, across the wrap. */
static void test_system_queue_remove(void)
{
    GuiInputQueue queue;
    GuiInputRecord made;

    gui_input_queue_init(&queue);
    queue.head = GUI_INPUT_QUEUE_CAPACITY - 2;
    for (int32_t index = 0; index < 5; index++) {
        made = record(index % 2 == 0 ? WM_LBUTTONDOWN : WM_LBUTTONUP, index);
        gui_input_queue_push(&queue, &made);
    }

    host_expect("a record behind the front", gui_input_queue_at(&queue, 3)->x == 3);
    host_expect("none past the end", gui_input_queue_at(&queue, 5) == NULL);
    gui_input_queue_remove(&queue, 1);
    gui_input_queue_remove(&queue, 7);
    host_expect_u32("one fewer", queue.count, 4);

    bool ordered = true;
    int32_t expected[] = {0, 2, 3, 4};

    for (uint32_t index = 0; index < 4; index++) {
        ordered = ordered && gui_input_queue_at(&queue, index)->x == expected[index];
    }
    host_expect("the rest keep their order", ordered);
    gui_input_queue_remove(&queue, 0);
    host_expect("and the next is in front", gui_input_queue_peek(&queue)->x == 2);
}

static GuiInputRecord turn_record(int32_t turn, int32_t x)
{
    GuiInputRecord made = record(WM_MOUSEWHEEL, x);

    made.turn = turn;

    return made;
}

/* Turns of the wheel in a row are one, where the last one was, in 16 bits. */
static void test_turns(void)
{
    GuiInputQueue queue;
    GuiInputRecord made;
    GuiPointer pointer;
    InputEvent event;

    gui_pointer_init(&pointer, screen);
    memset(&event, 0, sizeof(event));
    event.type = InputPointerWheel;
    host_expect("no turn is nothing",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerNothing);
    event.u.wheel.turn = -120;
    host_expect("a turn leaves the pointer where it is, and unseen",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerTurned &&
                    pointer.x == 320 && pointer.y == 240 && pointer.keys == 0 && !pointer.seen);
    host_expect_u32("and is WM_MOUSEWHEEL", gui_pointer_message(GuiPointerTurned, MK_LBUTTON),
                    WM_MOUSEWHEEL);

    gui_input_queue_init(&queue);
    made = turn_record(120, 1);
    gui_input_queue_push(&queue, &made);
    made = turn_record(-360, 2);
    gui_input_queue_push(&queue, &made);
    host_expect("two turns in a row are one, in the later's place",
                queue.count == 1 && gui_input_queue_peek(&queue)->turn == -240 &&
                    gui_input_queue_peek(&queue)->x == 2);
    made = record(WM_MOUSEMOVE, 3);
    gui_input_queue_push(&queue, &made);
    made = turn_record(120, 3);
    gui_input_queue_push(&queue, &made);
    host_expect("a move between two keeps them apart",
                queue.count == 3 && gui_input_queue_at(&queue, 0)->turn == -240 &&
                    gui_input_queue_at(&queue, 2)->turn == 120);
    made = turn_record(32700, 3);
    gui_input_queue_push(&queue, &made);
    host_expect("a sum past 16 bits loses its high ones",
                queue.count == 3 && gui_input_queue_at(&queue, 2)->turn == 32820 - 65536);
}

/* Parts of a notch add up, and a control scrolls by the setting's lines, a page at most. */
static void test_wheel_steps(void)
{
    int32_t left = 0;

    host_expect_u32("a notch away goes up", (uint32_t) gui_wheel_notches(&left, 120),
                    (uint32_t) -1);
    host_expect_u32("two near go down", (uint32_t) gui_wheel_notches(&left, -240), 2);
    host_expect("nothing is left over", left == 0);
    host_expect("a part is no notch", gui_wheel_notches(&left, -50) == 0 && left == 50);
    host_expect("nor two", gui_wheel_notches(&left, -50) == 0 && left == 100);
    host_expect("three are, and some is left", gui_wheel_notches(&left, -50) == 1 && left == 30);
    host_expect("the way back uses that up", gui_wheel_notches(&left, 140) == 0 && left == -110);
    host_expect("and goes on", gui_wheel_notches(&left, 10) == -1 && left == 0);

    host_expect("three lines a notch", gui_wheel_steps(3, 10, 2) == 6);
    host_expect("and up", gui_wheel_steps(3, 10, -1) == -3);
    host_expect("a line of the page stays", gui_wheel_steps(3, 3, 1) == 2);
    host_expect("a page of two moves by one", gui_wheel_steps(3, 2, 1) == 1);
    host_expect("and so does one of none", gui_wheel_steps(3, 0, 1) == 1);
    host_expect("a page a notch", gui_wheel_steps(0xFFFFFFFFU, 10, -1) == -9);
    host_expect("no lines, no steps", gui_wheel_steps(0, 10, 5) == 0);
}

static GuiInputRecord key_record(uint32_t message, uint32_t vk, uint32_t lparam)
{
    GuiInputRecord made = {message, 0, 0, 0, 0, vk, lparam, 0};

    return made;
}

/*
 * A key pressed again while its press waits adds a repeat to it, keeping
 * the rest of the first lParam (Q13KEYS, repeat); anything between ends it.
 */
static void test_key_repeats(void)
{
    GuiInputQueue queue;
    GuiInputRecord made;

    gui_input_queue_init(&queue);
    made = key_record(WM_KEYDOWN, 'A', 0x001E0001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYDOWN, 'A', 0x401E0001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYDOWN, 'A', 0x401E0001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYDOWN, 'B', 0x00300001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYUP, 'B', 0xC0300001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYUP, 'B', 0xC0300001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_SYSKEYDOWN, 'B', 0x20300001U);
    gui_input_queue_push(&queue, &made);
    made = key_record(WM_KEYDOWN, 'B', 0x40300001U);
    gui_input_queue_push(&queue, &made);

    host_expect_u32("three presses are one with a count of 3", gui_input_queue_peek(&queue)->lparam,
                    0x001E0003U);
    gui_input_queue_remove(&queue, 0);
    host_expect_u32("another key is its own", gui_input_queue_peek(&queue)->vk, 'B');
    gui_input_queue_remove(&queue, 0);
    gui_input_queue_remove(&queue, 0);
    host_expect_u32("a release is never merged", gui_input_queue_peek(&queue)->message, WM_KEYUP);
    gui_input_queue_remove(&queue, 0);
    host_expect_u32("a system press is not merged with a plain one",
                    gui_input_queue_peek(&queue)->lparam, 0x20300001U);
    gui_input_queue_remove(&queue, 0);
    host_expect_u32("and the plain one after it stays", gui_input_queue_peek(&queue)->lparam,
                    0x40300001U);
}

/*
 * Windows 95's 500 ms and its 4 by 4 box (Q23SCROL, Q06METR), held to the
 * window, its part and the button (Q26RBTN).
 */
static void test_double_click(void)
{
    GuiDoubleClick last;

    memset(&last, 0, sizeof(last));
    host_expect("a first press is not one",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 1000, 50, 50, 4, 4));
    host_expect("the second is, looked at as often as one likes",
                gui_double_click_ahead(&last, WM_LBUTTONDOWN, 0x282, 1, 1490, 50, 50, 4, 4) &&
                    gui_double_click_ahead(&last, WM_LBUTTONDOWN, 0x282, 1, 1490, 50, 50, 4, 4));
    host_expect("and a press looked at elsewhere is not",
                !gui_double_click_ahead(&last, WM_LBUTTONDOWN, 0x2A2, 1, 1490, 50, 50, 4, 4));
    host_expect("the second is",
                gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 1490, 50, 50, 4, 4));
    host_expect("a third starts over, however soon",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 1495, 50, 50, 4, 4));
    host_expect("and a fourth is the second again",
                gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 1600, 51, 49, 4, 4));

    host_expect("too late",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 2000, 50, 50, 4, 4) &&
                    !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 2500, 50, 50, 4, 4));
    host_expect("but it counts from the late one",
                gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 2600, 50, 50, 4, 4));

    gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 3000, 50, 50, 4, 4);
    host_expect("two to the left is inside",
                gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 3010, 48, 50, 4, 4));
    gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 3100, 50, 50, 4, 4);
    host_expect("two to the right is the box's right edge, outside",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 3110, 52, 50, 4, 4));

    gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 4000, 50, 50, 4, 4);
    host_expect("another window is a first press",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x2A2, 1, 4010, 50, 50, 4, 4));
    gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 2, 4100, 50, 50, 4, 4);
    host_expect("so is another part",
                !gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 4110, 50, 50, 4, 4));

    gui_double_click(&last, WM_RBUTTONDOWN, 0x282, 1, 5000, 50, 50, 4, 4);
    host_expect("the right button has double clicks too",
                gui_double_click(&last, WM_RBUTTONDOWN, 0x282, 1, 5010, 50, 50, 4, 4));
    gui_double_click(&last, WM_LBUTTONDOWN, 0x282, 1, 5100, 50, 50, 4, 4);
    host_expect("a left press then a right is not one (Q26RBTN, left_right)",
                !gui_double_click(&last, WM_RBUTTONDOWN, 0x282, 1, 5110, 50, 50, 4, 4));
    host_expect("and the right one is what the next is held against",
                gui_double_click(&last, WM_RBUTTONDOWN, 0x282, 1, 5120, 50, 50, 4, 4));
}

void test_gui_input(void)
{
    test_pointer();
    test_speed();
    test_hit();
    test_system_queue();
    test_system_queue_remove();
    test_key_repeats();
    test_turns();
    test_wheel_steps();
    test_double_click();
}
