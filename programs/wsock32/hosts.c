/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* The file HOSTS: a line for each host, its address, its name and others it goes by. */

#include "names.h"
#include "tables.h"

static BOOL has_name(Span names, const char *name)
{
    Span word;

    while (next_word(&names, &word)) {
        if (word_is(&word, name)) {
            return TRUE;
        }
    }

    return FALSE;
}

/* The address a line begins with, INADDR_NONE for a line without one, and the names behind it. */
static DWORD take_address(Span *line)
{
    Span word;
    Span names;
    Span first;

    if (!next_word(line, &word)) {
        return INADDR_NONE;
    }
    names = *line;

    /* An address ends where the word does, at a blank or at the end of the line. */
    return next_word(&names, &first) ? inet_addr(word.at) : INADDR_NONE;
}

BOOL hosts_find(const char *name, DWORD address, HostAnswer *answer)
{
    BOOL found = FALSE;
    Table hosts;
    Span line;
    Span word;

    if (!table_open(&hosts, "\\HOSTS")) {
        return FALSE;
    }
    while (!found && table_line(&hosts, &line)) {
        DWORD its_address = take_address(&line);

        found = its_address != INADDR_NONE &&
                (name != 0 ? has_name(line, name) : its_address == address);
        if (!found) {
            continue;
        }
        answer_begin(answer, sizeof(its_address));
        answer_add_address(answer, its_address);
        while (next_word(&line, &word)) {
            answer_add_name(answer, word.at, (UINT) (word.end - word.at));
        }
    }
    table_close(&hosts);

    return found;
}
