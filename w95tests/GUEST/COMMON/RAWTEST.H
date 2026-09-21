/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89: no stdint.h, no stdbool.h, no declarations after statements, no
 * _Static_assert. It links no C runtime, so it may not call memcpy, memset or
 * anything that makes the compiler emit a helper.
 */

#ifndef W95T_RAWTEST_H
#define W95T_RAWTEST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/**
 * @file
 * @brief The CRT-free result reporter (backend A).
 *
 * A raw test calls @ref rawtest_begin once, records checks and notes, and ends
 * with @ref rawtest_finish, which writes exactly one line
 *   W95T|<id>|PASS|<notes>
 * or
 *   W95T|<id>|FAIL|check=<n>|reason=<label>|<notes>
 * through a single @c WriteFile and then @c ExitProcess. It uses only
 * @c GetStdHandle, @c WriteFile and @c ExitProcess, and formats numbers itself.
 * A note key or value must not contain '|'.
 */

/** @brief Start a test with the given stable id. */
void rawtest_begin(const char *id);

/** @brief Record a check; the first failing one decides the verdict. */
void rawtest_check(int condition, const char *label);

/** @brief Record @c actual == @c expected as a check. */
void rawtest_check_u32(DWORD actual, DWORD expected, const char *label);

/** @brief Append a decimal note @c key=value to the result line. */
void rawtest_note_u32(const char *key, DWORD value);

/** @brief Append a hexadecimal note @c key=0x... to the result line. */
void rawtest_note_hex(const char *key, DWORD value);

/** @brief Append a string note @c key=value to the result line. */
void rawtest_note_str(const char *key, const char *value);

/**
 * @brief Emit the result line and terminate the process.
 *
 * Exit status is 0 on pass, 1 on a failed check, 3 if the line overflowed the
 * internal buffer. This function does not return.
 */
void rawtest_finish(void);

/** @brief Emit a skip (status 2) with a reason, then terminate. */
void rawtest_skip(const char *reason);

#endif /* W95T_RAWTEST_H */
