/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WSOCK32_TABLES_H_
#define _WSOCK32_TABLES_H_

/*
 * The four files of names in the folder of Windows, HOSTS, SERVICES, PROTOCOL
 * and NETWORKS (ADR-705, ADR-707): a line for each, its words with blanks
 * between them, and behind a '#' what is meant for people. Each is read again
 * for each question, so a change counts at once (Q114NAD).
 */

#include "winsock.h"

/* A line, or a word in it. */
typedef struct Span
{
    const char *at;
    const char *end;
} Span;

/* One of the files, read whole. */
typedef struct Table
{
    char *text;
    const char *next;
} Table;

/** @brief Read a file, "\\HOSTS" for one; FALSE when it is not there */
BOOL table_open(Table *table, const char *name);

/** @brief The next line without what is behind a '#' */
BOOL table_line(Table *table, Span *line);

void table_close(Table *table);

/** @brief The next word of a line, which moves past it */
BOOL next_word(Span *line, Span *word);

/** @brief Whether a word is this one, in whatever letters */
BOOL word_is(const Span *word, const char *text);

/** @brief The digits at the start of a word, and what is behind them */
DWORD word_number(Span *word);

#endif /* _WSOCK32_TABLES_H_ */
