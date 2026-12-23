/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * How much NetBSD's kernel may say (components/tcpip/netbsd/log_bound.c,
 * ADR-697): all of it on a quiet day, and a line now and then when another
 * machine makes it say one for every frame.
 */

#include "host_test.h"
#include "log_bound.h"

#define SECOND 1000000000ULL

static uint32_t said_in(LogBound *bound, uint64_t from, uint64_t to, uint64_t step,
                        uint32_t *left_out)
{
    uint32_t said = 0;

    *left_out = 0;
    for (uint64_t now = from; now < to; now += step) {
        uint32_t more;

        said += log_bound_allows(bound, now, &more);
        *left_out += more;
    }

    return said;
}

void test_tcpip_log(void)
{
    LogBound bound = {0};
    uint32_t left_out;

    host_expect_u32("what is said at the start is said",
                    said_in(&bound, 100U * SECOND, 100U * SECOND + 20U, 1, &left_out), 20);
    host_expect("but not without end", !log_bound_allows(&bound, 100U * SECOND + 20U, &left_out));
    host_expect_u32("as nobody is told yet", left_out, 0);
    host_expect("and not a little later", !log_bound_allows(&bound, 105U * SECOND - 1U, &left_out));
    host_expect("one more is, after a while", log_bound_allows(&bound, 105U * SECOND, &left_out));
    host_expect_u32("which says how many were not", left_out, 2);
    host_expect("and only one", !log_bound_allows(&bound, 105U * SECOND + 1U, &left_out));

    /* A thousand a second, for an hour. */
    uint32_t said = said_in(&bound, 106U * SECOND, 3706U * SECOND, SECOND / 1000U, &left_out);

    host_expect_u32("a flood is a line now and then", said, 720);
    host_expect("and none of it is forgotten", left_out > 3590000U && left_out <= 3600001U);

    host_expect_u32("a quiet time makes room for as many as at first",
                    said_in(&bound, 5000U * SECOND, 5000U * SECOND + 50U, 1, &left_out), 20);
    bound = (LogBound) {0};
    host_expect_u32("a line now and then is always said",
                    said_in(&bound, 0, 100000U * SECOND, 5U * SECOND, &left_out), 20000);
    host_expect_u32("all of them", left_out, 0);
}
