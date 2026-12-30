/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INI texts as DOS and Windows keep them, read and changed by both of Setup's
 * stages: SETUP.INI on the Setup CD, SYSTEM.INI, and MSDOS.SYS's [Options]
 * (ADR-454). A section starts at a line "[name]"; a key's line is "key=value";
 * names compare without regard to case, and blanks around them do not count.
 * Lines starting with ';' are comments.
 *
 * A change leaves every other byte as it was, so the text of a Windows that
 * Setup takes over keeps its own lines, comments and order. Lines added end
 * as the text's first line does: CR LF, or LF alone.
 */

#ifndef _SETUP_INI_H_
#define _SETUP_INI_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    SetupIniOk,
    SetupIniTooLong,
    /* A section's lines have all been read. */
    SetupIniEnd
} setup_ini_result_t;

/**
 * @brief A key's value in a section, trimmed, into @p value (at most
 *        @p size - 1 bytes and its end); false when there is no such key
 *        or the value does not fit
 */
bool setup_ini_get(const char *text, uint32_t length, const char *section, const char *key,
                   char *value, uint32_t size);

/**
 * @brief The text with a key's value in a section set: its line changed
 *        where it is, added at the end of its section where it is not, and
 *        the section added at the text's end where that is not there either
 * @param out Room for the new text, which is not the old one's
 */
setup_ini_result_t setup_ini_set(const char *text, uint32_t length, const char *section,
                                 const char *key, const char *value, char *out, uint32_t out_size,
                                 uint32_t *out_length);

/**
 * @brief A section's next line that is neither blank nor a comment,
 *        trimmed, into @p line; SetupIniEnd past its last, and
 *        SetupIniTooLong for a line that does not fit
 * @param cursor Where the search goes on from: 0 the first time
 */
setup_ini_result_t setup_ini_line(const char *text, uint32_t length, const char *section,
                                  uint32_t *cursor, char *line, uint32_t size);

/**
 * @brief What goes behind a text so that it has a section as @p ours has it,
 *        its comments too: a blank line and the section, or nothing where the
 *        text has a section of that name already
 * @param out Room for it; @p out_length is 0 for nothing
 */
setup_ini_result_t setup_ini_to_add(const char *text, uint32_t length, const char *section,
                                    const char *ours, uint32_t ours_length, char *out,
                                    uint32_t out_size, uint32_t *out_length);

/**
 * @brief Whether one of a section's lines is @p line, whatever its case
 */
bool setup_ini_has_line(const char *text, uint32_t length, const char *section, const char *line);

#endif
