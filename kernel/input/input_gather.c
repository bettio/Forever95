/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "input_gather.h"

#include "libk.h"

void input_gather_init(InputGather *gather)
{
    memset(gather, 0, sizeof(*gather));
}

size_t input_gather_take(InputGather *gather, const InputEvent *event,
                         InputEvent out[INPUT_GATHER_EVENTS_MAX])
{
    size_t count = 0;

    if (event->type == InputPointerMove) {
        InputEvent joined = *event;

        if (gather->waiting) {
            joined.u.move.dx += gather->move.u.move.dx;
            joined.u.move.dy += gather->move.u.move.dy;
        }
        gather->move = joined;
        gather->waiting = true;
        return 0;
    }

    if (input_gather_end(gather, &out[count])) {
        count++;
    }
    out[count++] = *event;

    return count;
}

bool input_gather_end(InputGather *gather, InputEvent *out)
{
    if (!gather->waiting) {
        return false;
    }

    *out = gather->move;
    gather->waiting = false;

    return true;
}
