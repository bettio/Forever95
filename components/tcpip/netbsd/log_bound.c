/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "log_bound.h"

bool log_bound_allows(LogBound *bound, uint64_t now, uint32_t *left_out)
{
    *left_out = 0;
    while (bound->used != 0 && now - bound->since >= LOG_BOUND_AGAIN_NS) {
        bound->used--;
        bound->since += LOG_BOUND_AGAIN_NS;
    }
    if (bound->used == LOG_BOUND_LINES) {
        bound->left_out++;
        return false;
    }
    if (bound->used == 0) {
        bound->since = now;
    }
    bound->used++;
    *left_out = bound->left_out;
    bound->left_out = 0;

    return true;
}
