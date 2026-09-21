/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89: no stdint.h, no stdbool.h, no declarations after statements.
 */

#ifndef W95T_TEST_H
#define W95T_TEST_H

/**
 * @file
 * @brief The CRT result reporter (backend B).
 *
 * Same protocol as RAWTEST, but built for a normal Visual C++ 2.0 CRT program:
 * it uses @c printf, which deliberately exercises CRT startup and stdout. A
 * test calls @ref test_begin, records checks and notes, and returns
 * @ref test_finish from @c main.
 */

/** @brief Start a test with the given stable id. */
void test_begin(const char *id);

/** @brief Record a check; the first failing one decides the verdict. */
void test_check(int condition, const char *label);

/** @brief Record @c actual == @c expected as a check. */
void test_check_u32(unsigned long actual, unsigned long expected, const char *label);

/** @brief Record that two NUL-terminated strings are equal, as a check. */
void test_check_str(const char *actual, const char *expected, const char *label);

/** @brief Append a decimal note @c key=value. */
void test_note_u32(const char *key, unsigned long value);

/** @brief Append a string note @c key=value (no '|' in value). */
void test_note(const char *key, const char *value);

/**
 * @brief Print the result line and return the exit status.
 *
 * 0 on pass, 1 on a failed check. The caller returns this from @c main.
 */
int test_finish(void);

#endif /* W95T_TEST_H */
