/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "step_time.h"

void test_step_time(void)
{
    /* A step that has only begun stays for all of its time, one on its way for the rest. */
    host_expect_u32("step.begun", step_time_left(250, 1000, 1000), 250);
    host_expect_u32("step.on_its_way", step_time_left(250, 1000, 1100), 150);
    host_expect_u32("step.last_moment", step_time_left(250, 1000, 1249), 1);
    /* One that has taken as long by itself, or longer, gets nothing on top. */
    host_expect_u32("step.as_long", step_time_left(250, 1000, 1250), 0);
    host_expect_u32("step.longer", step_time_left(250, 1000, 9000), 0);
    host_expect_u32("step.over_the_clock", step_time_left(250, 0xFFFFFFF0U, 0x10U), 218);
    /* A shut down's steps have no least time. */
    host_expect_u32("step.none", step_time_left(0, 1000, 1000), 0);
}
