/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HIVE_H_
#define _HIVE_H_

/*
 * The registry kept on C: as REGEDIT4 text (ADR-192): what differs from the
 * built-in defaults, written from two snapshots of the kernel's tree, and
 * read back as the keys and values to make and delete. Pure: no Windows
 * call, no C runtime, so the host tests hold it too.
 *
 * A file is REGEDIT4's: "REGEDIT4" on its first line, then "[ROOT\path]"
 * headers each followed by its values, "@" the default one, as "string",
 * dword:XXXXXXXX, hex:xx,xx or hex(n):xx,xx (n the type in hexadecimal); and,
 * as the later REGEDIT writes them, "[-ROOT\path]" for a key deleted with its
 * subkeys and "name"=- for a value deleted. Lines end in CR LF or LF, a ';'
 * starts a comment, and a hex list may go on past a '\' at a line's end.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "registry_records.h"

/* The longest value data a file may give, as the registry keeps it. */
#define HIVE_DATA_MAX 16383U
#define HIVE_NAME_MAX 255U

/* A snapshot's records, as the kernel gave them (0xF016). */
typedef struct
{
    const uint8_t *bytes;
    uint32_t length;
} HiveRecords;

/* Text being written: as much as fits, and how much was wanted. */
typedef struct
{
    char *bytes;
    uint32_t capacity;
    uint32_t length;
} HiveText;

/**
 * @brief The REGEDIT4 text of what @p live holds under @p root that
 *        @p defaults does not, or holds otherwise
 *
 * Keys the defaults have and the live tree lacks come first, each deleted
 * once, by its topmost key; then each key made or changed, with the values
 * set or deleted since. The text is complete when out->length is no more than
 * its capacity.
 */
void hive_difference(const HiveRecords *defaults, const HiveRecords *live, uint16_t root,
                     HiveText *out);

/* What a file asks for, one key or value at a time. */
typedef struct
{
    void *context;
    /* A key under @p root made, or deleted with its subkeys; "" is the root itself. */
    bool (*key)(void *context, uint16_t root, const char *path, bool deleted);
    /* A value of the last key made: set to @p data, or deleted when it is NULL. */
    bool (*value)(void *context, const char *name, uint32_t type, const uint8_t *data,
                  uint32_t length);
} HiveSink;

/* Where the reader decodes a key's path, a value's name and its data. */
typedef struct
{
    char path[REGISTRY_RECORD_PATH_MAX + 1U];
    char name[HIVE_NAME_MAX + 1U];
    uint8_t data[HIVE_DATA_MAX + 1U];
} HiveScratch;

typedef enum
{
    HiveOk,
    /* A line that is not REGEDIT4, at the line hive_read says. */
    HiveBadText,
    /* The sink refused a key or a value, at that line. */
    HiveNotApplied
} hive_result_t;

/**
 * @brief Read a REGEDIT4 file's text, telling @p sink each key and value, or
 *        only checking it when @p sink is NULL
 *
 * @param line_out The line of the first error, counted from 1
 */
hive_result_t hive_read(const char *text, uint32_t length, const HiveSink *sink,
                        HiveScratch *scratch, uint32_t *line_out);

#endif /* _HIVE_H_ */
