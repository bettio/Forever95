/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "recycle.h"

static uint8_t info[RECYCLE_HEADER_SIZE + 8 * RECYCLE_RECORD_SIZE];

static uint32_t word(uint32_t offset)
{
    return (uint32_t) info[offset] | ((uint32_t) info[offset + 1] << 8) |
           ((uint32_t) info[offset + 2] << 16) | ((uint32_t) info[offset + 3] << 24);
}

static uint32_t add(uint32_t size, const char *path, uint32_t bytes)
{
    RecycleRecord record;

    memset(&record, 0, sizeof(record));
    strcpy(record.path, path);
    record.drive = 2;
    record.time_low = 0x87ABAD20U;
    record.time_high = 0x01DD7843U;
    record.size = recycle_rounded_size(bytes, 32768);

    return recycle_add(info, size, sizeof(info), &record);
}

/* Q85SHL2's four deletes (85:161-177): INFO of 1140 bytes, its header 0, 4, 4, 280, 0x20000. */
static void test_q85(void)
{
    uint32_t size = RECYCLE_HEADER_SIZE;
    RecycleRecord record;

    recycle_header_init(info);
    host_expect_u32("a new INFO's record size", word(12), 280);
    size = add(size, "C:\\W95T\\TMP\\Q85\\Q85DEL.TXT", 14);
    size = add(size, "C:\\W95T\\TMP\\Q85\\Q85DEL2.TXT", 14);
    size = add(size, "C:\\W95T\\TMP\\Q85\\Q85 Deleted Long.txt", 17);
    size = add(size, "C:\\W95T\\TMP\\Q85\\Q85DIR\\INNER.TXT", 11);
    host_expect_u32("1140 bytes", size, 1140);
    host_expect_u32("h0", word(0), 0);
    host_expect_u32("h1 the count", word(4), 4);
    host_expect_u32("h2 the next", word(8), 4);
    host_expect_u32("h3 the record's size", word(12), 280);
    host_expect_u32("h4 the sizes", word(16), 0x20000);
    host_expect("the third record", recycle_record(info, size, 2, &record));
    host_expect_string("keeps its long path", record.path,
                       "C:\\W95T\\TMP\\Q85\\Q85 Deleted Long.txt");
    host_expect_u32("its index", record.index, 2);
    host_expect_u32("its drive", record.drive, 2);
    host_expect_u32("its size, a cluster", record.size, 32768);
    host_expect_u32("the index at 260", word(20 + 2 * 280 + 260), 2);
    host_expect_u32("the time at 268", word(20 + 2 * 280 + 268), 0x87ABAD20U);
    host_expect_u32("the size at 276", word(20 + 2 * 280 + 276), 32768);

    /* A restore takes its record out and the rest close up; the next index stays. */
    size = recycle_remove(info, size, 1);
    host_expect_u32("860 bytes after one restore", size, 860);
    host_expect("then the long name is second",
                recycle_record(info, size, 1, &record) && record.index == 2);
    host_expect_u32("three counted", word(4), 3);
    host_expect_u32("the next stays", word(8), 4);
    host_expect_u32("the sizes less one", word(16), 0x18000);
    size = recycle_remove(info, size, 0);
    size = recycle_remove(info, size, 0);
    size = recycle_remove(info, size, 0);
    host_expect_u32("the header stays when the last goes", size, 20);
    host_expect_u32("still the next", word(8), 4);
    host_expect_u32("nothing to remove", recycle_remove(info, size, 0), 20);
}

/* A call that was stopped, or a disk that was full, left a part of a record, or one not counted. */
static void test_cut(void)
{
    uint32_t size = RECYCLE_HEADER_SIZE;
    RecycleHeader header;

    recycle_header_init(info);
    size = add(size, "C:\\ONE.TXT", 1);
    size = add(size, "C:\\TWO.TXT", 1);
    host_expect_u32("a whole one", recycle_whole(size), size);
    host_expect_u32("one that ends within a record", recycle_whole(size - 1), size - 280);
    host_expect_u32("within its first", recycle_whole(20 + 279), 20);
    host_expect_u32("within its header", recycle_whole(19), 19);
    host_expect_u32("one whole one", recycle_count(size - 1), 1);
    host_expect_u32("none in a header", recycle_count(20), 0);
    host_expect_u32("none in less", recycle_count(19), 0);
    host_expect("its size tells how many", recycle_header_read(info, size - 280, &header) &&
                                               header.count == 1 && header.next == 2);

    host_expect("a new one takes a cluster", recycle_takes_more(0, 300, 4096));
    host_expect("the fourteenth has room", !recycle_takes_more(20 + 13 * 280, 20 + 14 * 280, 4096));
    host_expect("the fifteenth has not", recycle_takes_more(20 + 14 * 280, 20 + 15 * 280, 4096));
    host_expect("a cluster to its last byte", !recycle_takes_more(4000, 4096, 4096));
    host_expect("nobody can say", recycle_takes_more(300, 580, 0));

    recycle_pass_over(info);
    host_expect("a number passed over",
                recycle_header_read(info, size, &header) && header.next == 3 && header.count == 2);
}

/* Run 11's sizes and names (SHOTSB5, Q98SHL3). */
static void test_names_and_sizes(void)
{
    char name[16];

    recycle_file_name('C', 0, "C:\\A\\Q85DEL.TXT", name);
    host_expect_string("DC0.TXT", name, "DC0.TXT");
    recycle_file_name('C', 5, "C:\\A\\README", name);
    host_expect_string("no extension", name, "DC5");
    recycle_file_name('c', 6, "C:\\A\\Long name.abcd", name);
    host_expect_string("a four-letter one, in capitals", name, "DC6.ABCD");
    recycle_file_name('D', 12, "D:\\X.Y\\FILE", name);
    host_expect_string("a dot in a folder is no extension", name, "DD12");

    host_expect_u32("0 bytes is a cluster", recycle_rounded_size(0, 32768), 32768);
    host_expect_u32("40,000 is two", recycle_rounded_size(40000, 32768), 65536);
    host_expect_u32("100,000 is four", recycle_rounded_size(100000, 32768), 131072);
    host_expect_u32("on D:'s 512", recycle_rounded_size(40000, 512), 40448);
    host_expect_u32("desktop.ini is 65 bytes", (uint32_t) strlen(recycle_desktop_ini), 65);
}

void test_recycle(void)
{
    test_q85();
    test_cut();
    test_names_and_sizes();
}
