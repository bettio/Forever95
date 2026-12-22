/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>
#include <stdbool.h>

#include "libk.h"

/* The kernel's own copies and fills, under other names than the host's library has. */
#if defined(__i386__) || defined(__x86_64__)
#define HAS_KERNEL_MEMORY 1
#define memcpy kernel_memcpy
#define memmove kernel_memmove
#define memset kernel_memset
#define memcmp kernel_memcmp
#include "memory.c"
#undef memcpy
#undef memmove
#undef memset
#undef memcmp
#endif

static void test_u32_to_hex8(void)
{
    char buf[LIBK_HEX8_SIZE];

    libk_u32_to_hex8(0, buf);
    host_expect_string("hex8(0)", buf, "00000000");

    libk_u32_to_hex8(0x401234, buf);
    host_expect_string("hex8(0x401234)", buf, "00401234");

    libk_u32_to_hex8(0xDEADBEEF, buf);
    host_expect_string("hex8(0xDEADBEEF)", buf, "DEADBEEF");

    libk_u32_to_hex8(0xFFFFFFFF, buf);
    host_expect_string("hex8(0xFFFFFFFF)", buf, "FFFFFFFF");
}

static void test_u32_to_dec(void)
{
    char buf[LIBK_DEC32_SIZE];

    libk_u32_to_dec(0, buf);
    host_expect_string("dec(0)", buf, "0");

    libk_u32_to_dec(42, buf);
    host_expect_string("dec(42)", buf, "42");

    libk_u32_to_dec(4294967295U, buf);
    host_expect_string("dec(UINT32_MAX)", buf, "4294967295");
}

static void test_strcasecmp(void)
{
    host_expect_sign("strcasecmp equal", libk_strcasecmp("KERNEL32.DLL", "kernel32.dll"), 0);
    host_expect_sign("strcasecmp mixed", libk_strcasecmp("Kernel32.Dll", "KERNEL32.DLL"), 0);
    host_expect_sign("strcasecmp less", libk_strcasecmp("APP.EXE", "app.exf"), -1);
    host_expect_sign("strcasecmp greater", libk_strcasecmp("app.exf", "APP.EXE"), 1);
    host_expect_sign("strcasecmp prefix", libk_strcasecmp("app", "app.exe"), -1);
}

static void test_string_primitives(void)
{
    host_expect("strlen", strlen("APP.EXE") == 7);

    host_expect_sign("strcmp equal", strcmp("abc", "abc"), 0);
    host_expect_sign("strcmp less", strcmp("abc", "abd"), -1);
    host_expect_sign("strncmp bounded", strncmp("abcZ", "abcY", 3), 0);
}

#ifdef HAS_KERNEL_MEMORY
#define ROOM 64U
#define LONGEST 21U

static void number_bytes(uint8_t bytes[ROOM])
{
    for (uint32_t i = 0; i < ROOM; i++) {
        bytes[i] = (uint8_t) (i + 1U);
    }
}

/* Moves of every length to five words between any two places, over each other or not. */
static void test_moves(void)
{
    bool moved = true;
    bool copied = true;
    bool filled = true;

    for (uint32_t from = 0; from < ROOM - LONGEST; from++) {
        for (uint32_t to = 0; to < ROOM - LONGEST; to++) {
            for (uint32_t length = 0; length <= LONGEST; length++) {
                uint8_t bytes[ROOM];
                uint8_t expected[ROOM];

                number_bytes(bytes);
                number_bytes(expected);
                for (uint32_t i = 0; i < length; i++) {
                    expected[to + i] = (uint8_t) (from + i + 1U);
                }
                moved = kernel_memmove(bytes + to, bytes + from, length) == bytes + to && moved;
                moved = memcmp(bytes, expected, ROOM) == 0 && moved;

                if (to + length <= from || from + length <= to) {
                    number_bytes(bytes);
                    copied =
                        kernel_memcpy(bytes + to, bytes + from, length) == bytes + to && copied;
                    copied = memcmp(bytes, expected, ROOM) == 0 && copied;
                }

                for (uint32_t i = 0; i < length; i++) {
                    expected[to + i] = 0xA5U;
                }
                number_bytes(bytes);
                filled = kernel_memset(bytes + to, 0x1A5, length) == bytes + to && filled;
                filled = memcmp(bytes, expected, ROOM) == 0 && filled;
            }
        }
    }

    host_expect("memmove, from anywhere to anywhere", moved);
    host_expect("memcpy, where nothing lies over", copied);
    host_expect("memset, its value's low byte", filled);
    host_expect_sign("memcmp equal", kernel_memcmp("abcdef", "abcdeg", 5), 0);
    host_expect_sign("memcmp as unsigned", kernel_memcmp("abc\x7F", "abc\x80", 4), -1);
}
#endif

void test_libk(void)
{
#ifdef HAS_KERNEL_MEMORY
    test_moves();
#endif
    test_u32_to_hex8();
    test_u32_to_dec();
    test_strcasecmp();
    test_string_primitives();
}
