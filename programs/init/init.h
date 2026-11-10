/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _INIT_H_
#define _INIT_H_

#include "win32.h"

/* The longest line init says, its terminator included. */
#define INIT_LINE_SIZE 128

/*
 * The calls only init may make (ADR-174), which no Windows export gives:
 * the kernel log, read and written, and the end of every other process.
 */

/**
 * @brief Wait for what the kernel logged since the last read, and copy it
 *
 * @return Bytes copied into @p buffer, at most @p size
 */
DWORD init_log_read(char *buffer, DWORD size);

/**
 * @brief Add a line to the kernel log, which sends it out as "INIT: " and the text
 */
void init_log_write(const char *text, DWORD length);

void init_log_write_text(const char *text);

/**
 * @brief End every process but init
 */
void init_end_others(void);

/**
 * @brief Show the kernel log in init's console, when its output is one, and
 *        wait for the console's window to be shown
 *
 * Without a console, as in a kernel with no window system, the log already
 * goes out on the serial line and there is nothing to show it on.
 */
void log_view_start(void);

/* Text without a C runtime. */
DWORD text_append(char *line, DWORD length, const char *text);
DWORD text_append_decimal(char *line, DWORD length, DWORD value);
void text_copy(char *out, const char *text, DWORD size);

#endif
