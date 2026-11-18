/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FORMAT_MESSAGE_H_
#define _FORMAT_MESSAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * FormatMessageA's text, without the program or the kernel around it: the
 * escapes and inserts of a message's text, the line width asked for, and
 * the message tables a module or the system keeps. Pure, so the host tests
 * hold it.
 */

/* FORMAT_MESSAGE_MAX_WIDTH_MASK's value that keeps lines as they are, and the one that joins them.
 */
#define FORMAT_MESSAGE_WIDTH_AS_WRITTEN 0U
#define FORMAT_MESSAGE_WIDTH_JOINED 0xFFU

/* RT_MESSAGETABLE, the resource type a module keeps its messages in, under name 1. */
#define FORMAT_MESSAGE_TABLE_TYPE 11U
#define FORMAT_MESSAGE_TABLE_NAME 1U

typedef struct FormatMessageInserts
{
    /*
     * Insert @p number (1 first) as its printf format says, "s" when the
     * text gives none, into @p out of @p size bytes; false when it cannot be
     * read.
     */
    bool (*insert)(void *context, uint32_t number, const char *format, char *out, uint32_t size,
                   uint32_t *length_out);
    void *context;
} FormatMessageInserts;

/**
 * @brief Format a message's text into @p out
 *
 * @param inserts How %1 to %99 are filled, or NULL to pass them through as
 *        written (FORMAT_MESSAGE_IGNORE_INSERTS)
 * @param width FORMAT_MESSAGE_MAX_WIDTH_MASK's bits
 * @return false when an insert cannot be read or the text does not fit
 */
bool format_message(const char *text, const FormatMessageInserts *inserts, uint32_t width,
                    char *out, uint32_t size, uint32_t *length_out);

/* A message table's bytes, read where they are. */
typedef struct FormatMessageTable
{
    bool (*read)(void *context, uint32_t offset, void *out, uint32_t size);
    uint32_t size;
    void *context;
} FormatMessageTable;

/**
 * @brief Find message @p id in a module's message table (MESSAGE_RESOURCE_DATA)
 *
 * A Unicode entry's characters past 0xFF become '?'.
 *
 * @return false when the table has no such message, or it does not fit in @p size
 */
bool format_message_table_find(const FormatMessageTable *table, uint32_t id, char *out,
                               uint32_t size);

/**
 * @brief The system's text for an error code, or NULL for one it has none for
 */
const char *format_message_system(uint32_t id);

#ifdef __cplusplus
}
#endif

#endif /* _FORMAT_MESSAGE_H_ */
