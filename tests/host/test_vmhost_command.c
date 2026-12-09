/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "command.h"

static CommandSplit split;
static char text[COMMAND_TAIL_MAX + 1];

/* Quoted, as ShellExecuteA and the Run box give it, and not; the tail keeps its leading space. */
static void test_split(void)
{
    host_expect("quoted", command_split("\"C:\\DOS\\HELLO.COM\" a b", &split));
    host_expect_u32("the path, quotes off", split.length, 16);
    host_expect("its first letter", split.program[0] == 'C');
    host_expect_u32("the tail", command_tail(&split, text), 4);
    host_expect_string("its leading space kept", text, " a b");

    host_expect("plain", command_split("  c:\\dos\\hello.com w1arg", &split));
    host_expect_u32("leading blanks skipped", split.length, 16);
    host_expect_u32("Q101DOSV's tail, 6 long", command_tail(&split, text), 6);
    host_expect_string("as it saw it", text, " w1arg");

    host_expect("alone", command_split("\"C:\\HELLO.COM\"", &split));
    host_expect_u32("no tail", command_tail(&split, text), 0);
    host_expect_string("empty", text, "");
    host_expect("nothing to run", !command_split("   ", &split));
    host_expect("empty quotes", !command_split("\"\" x", &split));
}

/* A tail is cut to the 126 characters a PSP holds (PROVISIONAL: B8). */
static void test_long_tail(void)
{
    static char line[300];
    uint32_t at = 0;

    for (const char *program = "A.COM "; *program != '\0'; program++) {
        line[at++] = *program;
    }
    while (at < sizeof(line) - 1) {
        line[at++] = 'x';
    }
    line[at] = '\0';
    host_expect("split", command_split(line, &split));
    host_expect_u32("cut to 126", command_tail(&split, text), COMMAND_TAIL_MAX);
    host_expect("ended", text[COMMAND_TAIL_MAX] == '\0');
}

/* The window's title: the name as spelled, without directory or extension (W1 §8). */
static void test_name(void)
{
    char name[16];

    command_split("\"C:\\DOS\\HELLO.COM\"", &split);
    host_expect_u32("HELLO", command_name(&split, name, sizeof(name)), 5);
    host_expect_string("from C:\\DOS\\HELLO.COM", name, "HELLO");
    command_split("c:\\dos\\hello.com", &split);
    command_name(&split, name, sizeof(name));
    host_expect_string("as typed", name, "hello");
    command_split("waitkey", &split);
    command_name(&split, name, sizeof(name));
    host_expect_string("no extension", name, "waitkey");
    command_split("D:hello.exe", &split);
    command_name(&split, name, sizeof(name));
    host_expect_string("after a drive", name, "hello");
    command_split("C:\\A\\LONGNAMEPROGRAM.COM", &split);
    host_expect_u32("cut to fit", command_name(&split, name, 5), 4);
    host_expect_string("four of it", name, "LONG");
}

void test_vmhost_command(void)
{
    test_split();
    test_long_tail();
    test_name();
}
