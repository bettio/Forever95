/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "deadlines.h"

static void test_deadlines_order(void)
{
    Deadlines deadlines;

    deadlines_clear(&deadlines);
    host_expect("nothing noted is never due",
                !deadlines_due(&deadlines, 0) && !deadlines_due(&deadlines, 0xFFFFFFFFU));

    deadlines_note(&deadlines, 100);
    host_expect("not due the tick before", !deadlines_due(&deadlines, 99));
    host_expect("due at its tick", deadlines_due(&deadlines, 100));
    host_expect("and after it", deadlines_due(&deadlines, 101));

    deadlines_note(&deadlines, 150);
    host_expect_u32("a later one leaves the earliest", deadlines.earliest, 100);

    deadlines_note(&deadlines, 60);
    host_expect_u32("an earlier one takes its place", deadlines.earliest, 60);
    host_expect("and is due at its own tick", deadlines_due(&deadlines, 60));

    deadlines_note(&deadlines, 60);
    host_expect_u32("the same one twice changes nothing", deadlines.earliest, 60);

    deadlines_clear(&deadlines);
    host_expect("cleared, nothing is due", !deadlines_due(&deadlines, 1000));
}

/* Counts wrap after 497 days of ticks; the order holds across the wrap. */
static void test_deadlines_wrap(void)
{
    Deadlines deadlines;

    deadlines_clear(&deadlines);
    deadlines_note(&deadlines, 5);
    deadlines_note(&deadlines, 0xFFFFFFF0U);
    host_expect_u32("the one before the wrap is earlier", deadlines.earliest, 0xFFFFFFF0U);
    host_expect("not due before it", !deadlines_due(&deadlines, 0xFFFFFFEFU));
    host_expect("due across the wrap", deadlines_due(&deadlines, 3));

    deadlines_clear(&deadlines);
    deadlines_note(&deadlines, 2);
    host_expect("one past the wrap is not due before it", !deadlines_due(&deadlines, 0xFFFFFFFEU));
    host_expect("but due at it", deadlines_due(&deadlines, 2));
}

/* A wait made with its deadline already past is due at once, not a wrap ahead. */
static void test_deadlines_past(void)
{
    Deadlines deadlines;

    deadlines_clear(&deadlines);
    deadlines_note(&deadlines, 40);
    host_expect("a deadline already past is due", deadlines_due(&deadlines, 45));
}

void test_deadlines(void)
{
    test_deadlines_order();
    test_deadlines_wrap();
    test_deadlines_past();
}
