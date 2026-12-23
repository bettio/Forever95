/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "input_gather.h"

static InputEvent gather_move(int32_t dx, int32_t dy, uint32_t stamp)
{
    InputEvent event;

    memset(&event, 0, sizeof(event));
    event.type = InputPointerMove;
    event.timestamp_ticks = stamp;
    event.u.move.dx = dx;
    event.u.move.dy = dy;

    return event;
}

static bool gather_is_move(const InputEvent *event, int32_t dx, int32_t dy, uint32_t stamp)
{
    return event->type == InputPointerMove && event->u.move.dx == dx && event->u.move.dy == dy &&
           event->timestamp_ticks == stamp;
}

/* Moves with nothing between them are one, and a button or a key ends it. */
void test_input_gather(void)
{
    InputGather gather;
    InputEvent out[INPUT_GATHER_EVENTS_MAX];
    InputEvent event;

    input_gather_init(&gather);
    host_expect("nothing waits at first", !input_gather_end(&gather, out));

    event = gather_move(2, -1, 10);
    host_expect("a move waits", input_gather_take(&gather, &event, out) == 0);
    event = gather_move(1, 4, 11);
    host_expect("the next joins it", input_gather_take(&gather, &event, out) == 0);

    memset(&event, 0, sizeof(event));
    event.type = InputPointerButton;
    event.timestamp_ticks = 12;
    event.u.button.button = InputButtonRight;
    event.u.button.pressed = 1;
    host_expect("a button sends both on, the move first",
                input_gather_take(&gather, &event, out) == 2 && gather_is_move(&out[0], 3, 3, 11) &&
                    out[1].type == InputPointerButton &&
                    out[1].u.button.button == InputButtonRight && out[1].timestamp_ticks == 12);
    host_expect("a button with no move waiting goes alone",
                input_gather_take(&gather, &event, out) == 1 && out[0].type == InputPointerButton);

    event = gather_move(-5, 0, 13);
    host_expect("a move after it starts again", input_gather_take(&gather, &event, out) == 0);

    memset(&event, 0, sizeof(event));
    event.type = InputPointerWheel;
    event.timestamp_ticks = 14;
    event.u.wheel.turn = -INPUT_WHEEL_NOTCH;
    host_expect("a turn of the wheel ends it too", input_gather_take(&gather, &event, out) == 2 &&
                                                       gather_is_move(&out[0], -5, 0, 13) &&
                                                       out[1].type == InputPointerWheel &&
                                                       out[1].u.wheel.turn == -INPUT_WHEEL_NOTCH);
    event = gather_move(-5, 0, 13);
    host_expect("and the next move waits", input_gather_take(&gather, &event, out) == 0);
    host_expect("and is whole when nothing more waits",
                input_gather_end(&gather, out) && gather_is_move(&out[0], -5, 0, 13));
    host_expect("once", !input_gather_end(&gather, out));
}
