/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "kernel_log.h"

#define KERNEL_LOG_TEST_SMALL 8U
#define KERNEL_LOG_TEST_LARGE 16U

static void put_text(KernelLog *log, const char *text)
{
    for (size_t index = 0; text[index] != '\0'; index++) {
        kernel_log_put(log, (uint8_t) text[index]);
    }
}

/* Reads everything after the cursor into a NUL-terminated string. */
static uint32_t read_text(const KernelLog *log, uint32_t *cursor, char *out, uint32_t size,
                          uint32_t *lost_out)
{
    uint32_t got = kernel_log_read(log, cursor, (uint8_t *) out, size - 1, lost_out);

    out[got] = '\0';

    return got;
}

static void test_kernel_log_reads_in_order(void)
{
    uint8_t storage[KERNEL_LOG_TEST_LARGE];
    KernelLog log;
    uint32_t cursor = 0;
    uint32_t lost = 1;
    char text[32];

    kernel_log_init(&log, storage, sizeof(storage));
    host_expect("an empty log has no news", !kernel_log_has_news(&log, 0));
    host_expect_u32("an empty log reads nothing", read_text(&log, &cursor, text, 32, &lost), 0);
    host_expect_u32("nothing lost from an empty log", lost, 0);

    put_text(&log, "BOOT\n");
    host_expect("a byte is news", kernel_log_has_news(&log, cursor));
    read_text(&log, &cursor, text, 32, &lost);
    host_expect_string("what was logged comes back", text, "BOOT\n");
    host_expect_u32("the cursor moves past it", cursor, 5);
    host_expect("read news is no longer news", !kernel_log_has_news(&log, cursor));

    put_text(&log, "RUN\n");
    read_text(&log, &cursor, text, 32, &lost);
    host_expect_string("a second read starts where the first ended", text, "RUN\n");
}

static void test_kernel_log_reads_in_parts(void)
{
    uint8_t storage[KERNEL_LOG_TEST_LARGE];
    KernelLog log;
    uint32_t cursor = 0;
    uint32_t lost;
    char text[8];

    kernel_log_init(&log, storage, sizeof(storage));
    put_text(&log, "abcdefghij");
    host_expect_u32("a short buffer takes what fits", read_text(&log, &cursor, text, 5, &lost), 4);
    host_expect_string("the oldest part first", text, "abcd");
    read_text(&log, &cursor, text, 8, &lost);
    host_expect_string("then the next part", text, "efghij");
}

static void test_kernel_log_wraps(void)
{
    uint8_t storage[KERNEL_LOG_TEST_SMALL];
    KernelLog log;
    uint32_t cursor = 0;
    uint32_t lost;
    char text[16];

    kernel_log_init(&log, storage, sizeof(storage));
    put_text(&log, "0123456");
    read_text(&log, &cursor, text, 16, &lost);
    put_text(&log, "789AB");
    read_text(&log, &cursor, text, 16, &lost);
    host_expect_string("a read across the ring's end is in order", text, "789AB");
    host_expect_u32("nothing lost by a reader that kept up", lost, 0);
}

static void test_kernel_log_overtaken(void)
{
    uint8_t storage[KERNEL_LOG_TEST_SMALL];
    KernelLog log;
    uint32_t cursor = 0;
    uint32_t lost;
    char text[16];

    kernel_log_init(&log, storage, sizeof(storage));
    put_text(&log, "0123456789ABC");
    read_text(&log, &cursor, text, 16, &lost);
    host_expect_string("an overtaken reader gets the newest bytes held", text, "56789ABC");
    host_expect_u32("and is told how many it missed", lost, 5);
    host_expect_u32("its cursor is at the end", cursor, 13);

    uint32_t stale = 2;

    put_text(&log, "D");
    read_text(&log, &stale, text, 4, &lost);
    host_expect_string("a stale cursor starts at the oldest held byte", text, "678");
    host_expect_u32("having skipped the ones overwritten", lost, 4);
}

static void test_kernel_log_move(void)
{
    uint8_t early[KERNEL_LOG_TEST_SMALL];
    uint8_t larger[KERNEL_LOG_TEST_LARGE];
    uint8_t smaller[4];
    KernelLog log;
    uint32_t cursor = 2;
    uint32_t lost;
    char text[32];

    kernel_log_init(&log, early, sizeof(early));
    put_text(&log, "0123456789");
    kernel_log_move(&log, larger, sizeof(larger));
    host_expect_u32("the count from boot is kept", log.total, 10);
    put_text(&log, "abcdefgh");
    read_text(&log, &cursor, text, 32, &lost);
    host_expect_string("a move keeps what the old ring held", text, "23456789abcdefgh");
    host_expect_u32("and a cursor still names the same byte", lost, 0);

    uint32_t fresh = 10;

    kernel_log_move(&log, smaller, sizeof(smaller));
    read_text(&log, &fresh, text, 32, &lost);
    host_expect_string("a smaller ring keeps the newest", text, "efgh");
    host_expect_u32("what it could not keep is lost", lost, 4);
}

static void test_kernel_log_count_wrap(void)
{
    uint8_t storage[KERNEL_LOG_TEST_SMALL];
    KernelLog log;
    uint32_t lost;
    char text[16];

    kernel_log_init(&log, storage, sizeof(storage));
    put_text(&log, "full ring");
    log.total = 0xFFFFFFFEU;
    uint32_t cursor = log.total;

    put_text(&log, "wxyz");
    host_expect_u32("the count wraps", log.total, 2);
    read_text(&log, &cursor, text, 16, &lost);
    host_expect_string("a read across the count's wrap is in order", text, "wxyz");
    host_expect_u32("and loses nothing", lost, 0);
}

void test_kernel_log(void)
{
    test_kernel_log_reads_in_order();
    test_kernel_log_reads_in_parts();
    test_kernel_log_wraps();
    test_kernel_log_overtaken();
    test_kernel_log_move();
    test_kernel_log_count_wrap();
}
