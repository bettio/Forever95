/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "tls.h"

static void test_lowest_free(void)
{
    TlsSlots slots = {{0}};
    uint32_t first = 0xFFFFFFFFU;
    uint32_t second = 0xFFFFFFFFU;
    uint32_t again = 0xFFFFFFFFU;

    host_expect("first slot given", tls_alloc(&slots, &first) && first == 0);
    host_expect("second slot given", tls_alloc(&slots, &second) && second == 1);
    host_expect("both allocated", tls_allocated(&slots, 0) && tls_allocated(&slots, 1));
    host_expect("freed", tls_free(&slots, first));
    host_expect("no longer allocated", !tls_allocated(&slots, first));
    host_expect("lowest free comes back", tls_alloc(&slots, &again) && again == first);
}

static void test_bad_values(void)
{
    TlsSlots slots = {{0}};

    host_expect("never given is not allocated", !tls_allocated(&slots, 5));
    host_expect("never given cannot be freed", !tls_free(&slots, 5));
    host_expect("out of range is not allocated", !tls_allocated(&slots, THREAD_TLS_SLOTS));
    host_expect("out of range cannot be freed", !tls_free(&slots, 0xFFFFFFFFU));
}

static void test_exhaustion(void)
{
    TlsSlots slots = {{0}};
    uint32_t slot;
    uint32_t given = 0;

    while (tls_alloc(&slots, &slot)) {
        given++;
    }

    host_expect("every slot given once", given == THREAD_TLS_SLOTS);
    host_expect("the last word is used too", tls_allocated(&slots, THREAD_TLS_SLOTS - 1));
    host_expect("a free makes room",
                tls_free(&slots, 40) && tls_alloc(&slots, &slot) && slot == 40);
}

void test_tls(void)
{
    test_lowest_free();
    test_bad_values();
    test_exhaustion();
}
