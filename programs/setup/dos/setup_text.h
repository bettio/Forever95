/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The text work Setup's DOS stage shares between its INI and batch files:
 * lines and stretches of a text, names compared without regard to case, and
 * a new text put together in a buffer that refuses to overrun. No C library:
 * the same code runs in the DOS stage and in the host tests.
 */

#ifndef _SETUP_TEXT_H_
#define _SETUP_TEXT_H_

#include <stdbool.h>
#include <stdint.h>

/* A stretch of a text, by its offsets. */
typedef struct SetupSpan
{
    uint32_t start;
    uint32_t end;
} SetupSpan;

/* One line: its text without its end, and where the next line starts. */
typedef struct SetupLine
{
    SetupSpan content;
    uint32_t next;
} SetupLine;

/* A new text being put together; once it overruns, nothing more goes in. */
typedef struct SetupOutput
{
    char *out;
    uint32_t size;
    uint32_t length;
    bool overrun;
} SetupOutput;

uint32_t setup_text_length(const char *text);
bool setup_text_blank(char c);
char setup_text_small(char c);
SetupLine setup_text_line(const char *text, uint32_t length, uint32_t at);
SetupSpan setup_text_trimmed(const char *text, SetupSpan span);

/**
 * @brief Whether a stretch is @p name, without regard to case
 */
bool setup_text_is(const char *text, SetupSpan span, const char *name);

/**
 * @brief Whether two strings are the same, without regard to case
 */
bool setup_text_same(const char *first, const char *second);

/**
 * @brief A stretch and its end into @p out; false when it does not fit
 */
bool setup_text_copy(const char *text, SetupSpan span, char *out, uint32_t size);

/**
 * @brief How the text's lines end: CR LF, unless its first line ends with
 *        LF alone
 */
const char *setup_text_line_end(const char *text, uint32_t length);

void setup_text_put(SetupOutput *output, const char *text, uint32_t length);
void setup_text_put_string(SetupOutput *output, const char *text);

#endif
