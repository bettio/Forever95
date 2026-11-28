/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "progman_parse.h"

static ProgmanCommand parsed;

/* WinRAR's installer's commands, one after another (win95-winrar-measured.md §10). */
static void test_commands(void)
{
    static const char text[] = "[CreateGroup(WinRAR)][ShowGroup(WinRAR,1)]"
                               "[AddItem(C:\\WINRAR\\WINRAR.EXE,WinRAR,,,,,C:\\WINRAR)]";
    uint32_t at = 0;

    host_expect("the first command", progman_parse_next(text, &at, &parsed));
    host_expect("CreateGroup, any case", progman_is(&parsed, "creategroup"));
    host_expect_u32("one argument", parsed.count, 1);
    host_expect_string("its name", parsed.arguments[0], "WinRAR");
    host_expect("the second", progman_parse_next(text, &at, &parsed));
    host_expect("ShowGroup", progman_is(&parsed, "ShowGroup"));
    host_expect_u32("its show command", (uint32_t) progman_number(&parsed, 1, -1), 1);
    host_expect("the third", progman_parse_next(text, &at, &parsed));
    host_expect_u32("seven arguments, empty ones counted", parsed.count, 7);
    host_expect("the empty third not given", !parsed.given[2]);
    host_expect_string("the folder", parsed.arguments[6], "C:\\WINRAR");
    host_expect("then the end", !progman_parse_next(text, &at, &parsed));
}

/* Quotes keep commas and spaces; spaces around a word go; a number's fallback. */
static void test_arguments(void)
{
    static const char text[] = " [ AddItem( \"C:\\Program Files\\A.EXE, B\" , Name , 7 ) ] ";
    uint32_t at = 0;

    host_expect("spaces around the brackets", progman_parse_next(text, &at, &parsed));
    host_expect_u32("three arguments", parsed.count, 3);
    host_expect_string("quoted, its comma kept", parsed.arguments[0],
                       "C:\\Program Files\\A.EXE, B");
    host_expect("the first in quotes", parsed.quoted[0]);
    host_expect_string("trimmed", parsed.arguments[1], "Name");
    host_expect("the second not", !parsed.quoted[1]);
    host_expect_u32("a number", (uint32_t) progman_number(&parsed, 2, -1), 7);
    host_expect_u32("not a number: the fallback", (uint32_t) progman_number(&parsed, 1, 99), 99);
    host_expect_u32("past the last: the fallback", (uint32_t) progman_number(&parsed, 5, 42), 42);
}

/* No arguments, ten of them, and what is not a command. */
static void test_counts(void)
{
    static const char reload[] = "[Reload()][ExitProgman]";
    static const char ten[] = "[AddItem(a,b,c,d,e,f,g,h,i,j)]";
    static const char broken[] = "[AddItem(\"open)]";
    static const char plain[] = "CreateGroup(X)";
    uint32_t at = 0;

    host_expect("Reload()", progman_parse_next(reload, &at, &parsed));
    host_expect_u32("an empty list is none", parsed.count, 0);
    host_expect("ExitProgman, no parentheses", progman_parse_next(reload, &at, &parsed));
    host_expect("named", progman_is(&parsed, "ExitProgman"));
    at = 0;
    host_expect("ten arguments read", progman_parse_next(ten, &at, &parsed));
    host_expect_u32("ten counted, for AddItem to refuse", parsed.count, 10);
    at = 0;
    host_expect("an open quote is no command", !progman_parse_next(broken, &at, &parsed));
    at = 0;
    host_expect("no bracket, no command", !progman_parse_next(plain, &at, &parsed));
}

void test_progman_parse(void)
{
    test_commands();
    test_arguments();
    test_counts();
}
