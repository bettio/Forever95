/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clock chip a DOS program finds (cmos.c): the time in its registers, the
 * bit that says it is about to change, the memory the BIOS found and its
 * bytes' sum, and what a program's writes do and don't do.
 */
#include "host_test.h"

#include "cmos.h"

#define REAL_KILOBYTES 64384U
#define ALL_BYTES 0x80U

static DosTime told;

static void tell_time(void *context, DosTime *time_out)
{
    (void) context;
    *time_out = told;
}

static const DosOs clock_os = {.local_time = tell_time};
static Cmos cmos;

static uint8_t read_byte(uint8_t index)
{
    uint8_t value = 0;

    host_expect("an index", cmos_port_out(&cmos, 0x70, index));
    host_expect("its byte", cmos_port_in(&cmos, 0x71, &value));

    return value;
}

static void write_byte(uint8_t index, uint8_t value)
{
    host_expect("an index", cmos_port_out(&cmos, 0x70, index));
    host_expect("a byte", cmos_port_out(&cmos, 0x71, value));
}

static uint32_t read_word(uint8_t index)
{
    return read_byte(index) | (uint32_t) read_byte((uint8_t) (index + 1U)) << 8;
}

static void test_time(void)
{
    static const uint8_t registers[] = {0x00, 0x02, 0x04, 0x06, 0x07, 0x08, 0x09, 0x32};
    static const uint8_t bytes[] = {0x59, 0x07, 0x23, 0x05, 0x24, 0x12, 0x26, 0x20};

    told = (DosTime) {2026, 12, 24, 4, 23, 7, 59, 93};
    cmos_start(&cmos, &clock_os, NULL, REAL_KILOBYTES);
    for (uint32_t i = 0; i < sizeof(registers); i++) {
        host_expect_u32("the time's bytes", read_byte(registers[i]), bytes[i]);
        write_byte(registers[i], 0x11);
        host_expect_u32("which a program does not set", read_byte(registers[i]), bytes[i]);
    }
    host_expect_u32("A, the time at rest", read_byte(0x0A), 0x26);
    told.hundredths = 94;
    host_expect_u32("A, the time about to change", read_byte(0x0A), 0xA6);
    host_expect_u32("the index with the NMI held back", read_byte(0x80), 0x59);
}

static void test_memory(void)
{
    uint32_t sum = 0;

    cmos_start(&cmos, &clock_os, NULL, REAL_KILOBYTES);
    host_expect_u32("640 below", read_word(0x15), 640);
    host_expect_u32("63 megabytes above", read_word(0x30), 63U * 1024U);
    host_expect_u32("and once more", read_word(0x17), 63U * 1024U);
    for (uint8_t at = 0x10; at < 0x2E; at++) {
        sum += read_byte(at);
    }
    host_expect_u32("their sum, its high byte first", read_byte(0x2E) << 8 | read_byte(0x2F), sum);
    host_expect("a sum of something", sum != 0);
    cmos_start(&cmos, &clock_os, NULL, 15U * 1024U);
    host_expect_u32("16 megabytes, whole already", read_word(0x30), 15U * 1024U);
    cmos_start(&cmos, &clock_os, NULL, 65U * 1024U);
    host_expect_u32("more than a word says", read_word(0x30), 0xFFFF);
}

static void test_writes(void)
{
    uint8_t value = 0;

    cmos_start(&cmos, &clock_os, NULL, REAL_KILOBYTES);
    write_byte(0x40, 0x5A);
    host_expect_u32("a byte kept", read_byte(0x40), 0x5A);
    write_byte(0x7F, 0xA5);
    host_expect_u32("the last one", read_byte(0x7F), 0xA5);
    write_byte(0x01, 0x30);
    host_expect_u32("the alarm's", read_byte(0x01), 0x30);
    write_byte(0x0A, 0xAF);
    told.hundredths = 0;
    host_expect_u32("A without its top bit", read_byte(0x0A), 0x2F);
    write_byte(0x0B, 0x74);
    host_expect_u32("B in the form it has", read_byte(0x0B), 0x72);
    write_byte(0x0C, 0xFF);
    host_expect_u32("C, no interrupt", read_byte(0x0C), 0);
    write_byte(0x0D, 0);
    host_expect_u32("D, the battery", read_byte(0x0D), 0x80);
    host_expect("the index's port", cmos_port_in(&cmos, 0x70, &value));
    host_expect_u32("reads nothing", value, 0xFF);
    host_expect("the ports beside them",
                !cmos_port_in(&cmos, 0x72, &value) && !cmos_port_in(&cmos, 0x6F, &value) &&
                    !cmos_port_out(&cmos, 0x72, 0) && !cmos_port_out(&cmos, 0x6F, 0));
}

/* A system without a clock still has the memory's bytes. */
static void test_no_time(void)
{
    static const DosOs bare = {0};

    cmos_start(&cmos, &bare, NULL, REAL_KILOBYTES);
    for (uint32_t at = 0; at < ALL_BYTES; at++) {
        (void) read_byte((uint8_t) at);
    }
    host_expect_u32("no time", read_byte(0x00), 0);
    host_expect_u32("the memory", read_word(0x30), 63U * 1024U);
}

void test_vmhost_cmos(void)
{
    test_time();
    test_memory();
    test_writes();
    test_no_time();
}
