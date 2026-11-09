/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CONSOLE_TRACE_H_
#define _CONSOLE_TRACE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "console_screen.h"

/*
 * Q57CON's trace, read at run time, and its lines rebuilt from a console
 * the way Q57CON.C prints them, so the console's suites compare whole lines
 * with what Windows 95 printed.
 */

#define CONSOLE_TRACE_LINE 256

/**
 * @brief Read Q57CON's trace from REF, once
 */
bool console_trace_load(void);

/**
 * @brief Compare a rebuilt line with the trace's line that starts with @p prefix
 */
void console_trace_expect(const char *what, const char *prefix, const char *made);

/**
 * @brief CRC-32 as PROBEPX's probe_crc32 and zlib compute it
 */
uint32_t console_trace_crc32(uint32_t crc, const uint8_t *bytes, uint32_t count);

/**
 * @brief Q57CON.C's q57_chars: at most 22 characters, controls as '~', "-" for none
 *
 * @param out At least 23 bytes
 */
void console_trace_chars(const uint8_t *text, uint32_t count, char *out);

/**
 * @brief Q57CON.C's q57_row for row @p y of @p screen, compared with the trace
 */
void console_trace_expect_row(const ConsoleScreen *screen, const char *tag, int32_t y,
                              uint32_t width);

/**
 * @brief Q57CON.C's q57_cursor for @p screen, compared with the trace
 */
void console_trace_expect_cursor(const ConsoleScreen *screen, const char *tag);

#ifdef __cplusplus
}
#endif

#endif /* _CONSOLE_TRACE_H_ */
