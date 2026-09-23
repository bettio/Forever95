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

/* The pointer starts in the middle, moves as far as it is told and stays on the screen. */
static void test_pointer(void)
{
    GuiPointer pointer;
    InputEvent event;

    gui_pointer_init(&pointer, screen);
    host_expect("it starts in the middle", pointer.x == 320 && pointer.y == 240);
    host_expect("unseen", !pointer.seen);

    event = move(10, -20);
    host_expect("a move moves it", gui_pointer_apply(&pointer, &event, screen) == GuiPointerMoved &&
                                       pointer.x == 330 && pointer.y == 220);
    host_expect("by exactly as much, and it is seen now", pointer.seen);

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

    event = button(InputButtonRight, true);
    host_expect("the right button only joins the key state",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerNothing &&
                    pointer.keys == (MK_LBUTTON | MK_RBUTTON));

    event = button(InputButtonLeft, false);
    host_expect("the left button up",
                gui_pointer_apply(&pointer, &event, screen) == GuiPointerReleased &&
                    pointer.keys == MK_RBUTTON);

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
    host_expect("again is nothing",
                gui_pointer_apply(&pointer, &place, screen) == GuiPointerNothing);

    host_expect_u32("a move is WM_MOUSEMOVE", gui_pointer_message(GuiPointerMoved), WM_MOUSEMOVE);
    host_expect_u32("a press WM_LBUTTONDOWN", gui_pointer_message(GuiPointerPressed),
                    WM_LBUTTONDOWN);
    host_expect_u32("a release WM_LBUTTONUP", gui_pointer_message(GuiPointerReleased),
                    WM_LBUTTONUP);
    host_expect_u32("nothing is no message", gui_pointer_message(GuiPointerNothing), 0);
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

void test_gui_input(void)
{
    test_pointer();
    test_hit();
}
