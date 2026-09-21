/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal CRT, so printf and the string helpers are fair
 * game; that is the point of this reporter.
 */

#include "TEST.H"

#include <stdio.h>
#include <string.h>

#define TEST_CAP 1024

static char test_notes[TEST_CAP];
static char test_id[64];
static unsigned long test_checks;
static int test_failed;
static char test_reason[128];

static void test_append(const char *text)
{
    unsigned long have = strlen(test_notes);
    unsigned long room = TEST_CAP - 1 - have;

    strncat(test_notes, text, room);
}

void test_begin(const char *id)
{
    test_notes[0] = '\0';
    test_reason[0] = '\0';
    test_checks = 0;
    test_failed = 0;
    strncpy(test_id, id, sizeof(test_id) - 1);
    test_id[sizeof(test_id) - 1] = '\0';
}

void test_check(int condition, const char *label)
{
    test_checks++;
    if (!condition && !test_failed) {
        test_failed = (int) test_checks;
        strncpy(test_reason, label, sizeof(test_reason) - 1);
        test_reason[sizeof(test_reason) - 1] = '\0';
    }
}

void test_check_u32(unsigned long actual, unsigned long expected, const char *label)
{
    test_check(actual == expected, label);
}

void test_check_str(const char *actual, const char *expected, const char *label)
{
    test_check(actual != NULL && expected != NULL && strcmp(actual, expected) == 0, label);
}

void test_note_u32(const char *key, unsigned long value)
{
    char piece[64];

    sprintf(piece, "|%s=%lu", key, value);
    test_append(piece);
}

void test_note(const char *key, const char *value)
{
    char piece[256];

    sprintf(piece, "|%s=%.200s", key, value);
    test_append(piece);
}

int test_finish(void)
{
    if (test_failed) {
        printf("W95T|%s|FAIL|check=%d|reason=%s%s\n", test_id, test_failed, test_reason,
               test_notes);
        fflush(stdout);
        return 1;
    }
    printf("W95T|%s|PASS%s\n", test_id, test_notes);
    fflush(stdout);
    return 0;
}
