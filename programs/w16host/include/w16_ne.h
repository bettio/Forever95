/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit Windows module's file (NE), read in place: the header, the
 * segment table, names, imports, the entry table, each segment's
 * relocations and the resources. Every table is held to the file's bounds
 * before anything reads it, so a file that lies about itself is refused,
 * not followed. Pure: the file is the host's bytes, the read-only copy the
 * kernel gave the host (0xF029).
 */
#ifndef _W16HOST_W16_NE_H_
#define _W16HOST_W16_NE_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The module's flags. */
#define W16_NE_SINGLE_DATA 0x0001U
#define W16_NE_MULTIPLE_DATA 0x0002U
#define W16_NE_LOADS_ITSELF 0x0800U
#define W16_NE_LIBRARY 0x8000U

/* A segment's flags. */
#define W16_NE_SEGMENT_DATA 0x0001U
/* Its bytes in the file are pieces, each to be repeated. */
#define W16_NE_SEGMENT_ITERATED 0x0008U
#define W16_NE_SEGMENT_MOVEABLE 0x0010U
#define W16_NE_SEGMENT_RELOCATIONS 0x0100U

#define W16_NE_SEGMENTS_MAX 254U
#define W16_NE_SEGMENT_SIZE 0x10000U

/* An entry's segment: a constant's value is its offset. */
#define W16_NE_ENTRY_CONSTANT 0xFEU
#define W16_NE_ENTRY_MOVEABLE 0xFFU
#define W16_NE_ENTRY_EXPORTED 0x01U

/* A relocation's source: what is written. */
#define W16_NE_SOURCE_LOBYTE 0U
#define W16_NE_SOURCE_SEGMENT 2U
#define W16_NE_SOURCE_FAR 3U
#define W16_NE_SOURCE_OFFSET 5U
/* Its target: where the value comes from; ADDITIVE adds rather than chaining. */
#define W16_NE_TARGET_INTERNAL 0U
#define W16_NE_TARGET_ORDINAL 1U
#define W16_NE_TARGET_NAME 2U
#define W16_NE_TARGET_OSFIXUP 3U
#define W16_NE_TARGET_MASK 3U
#define W16_NE_ADDITIVE 4U

/* The resource types a program asks for by number (RT_ with the high bit). */
#define W16_NE_RESOURCE_INTEGER 0x8000U

typedef enum
{
    W16NeOk,
    W16NeNoMz,
    W16NeNoNe,
    W16NeNotWindows,
    W16NeTruncated,
    W16NeBadTable,
    W16NeBadSegment,
    /* Its first segment is a loader of its own, which KERNEL would have to serve. */
    W16NeLoadsItself
} w16_ne_error_t;

typedef struct
{
    /* Where its bytes are in the file, and how many; 0 for a segment the loader zeroes. */
    uint32_t offset;
    uint32_t length;
    /* The bytes it needs in memory, at least its file's. */
    uint32_t minalloc;
    uint16_t flags;
} W16NeSegment;

typedef struct
{
    const uint8_t *file;
    uint32_t size;
    /* Absolute offsets in the file. */
    uint32_t header;
    uint32_t segment_table;
    uint32_t resource_table;
    uint32_t resident_names;
    uint32_t module_references;
    uint32_t imported_names;
    uint32_t entry_table;
    uint32_t entry_end;
    uint32_t nonresident_names;
    uint32_t nonresident_end;
    uint16_t flags;
    /* The automatic data segment's number, from 1; 0 for none. */
    uint16_t autodata;
    uint16_t heap;
    uint16_t stack;
    uint16_t ip;
    uint16_t cs;
    uint16_t sp;
    uint16_t ss;
    uint16_t segment_count;
    uint16_t module_count;
    uint16_t expected_version;
    W16NeSegment segments[W16_NE_SEGMENTS_MAX];
} W16Ne;

typedef struct
{
    uint8_t flags;
    /* A segment's number from 1, or W16_NE_ENTRY_CONSTANT. */
    uint8_t segment;
    uint16_t offset;
} W16NeEntry;

typedef struct
{
    uint8_t source;
    uint8_t flags;
    /* Where in the segment: the first site of a chain unless ADDITIVE. */
    uint16_t offset;
    uint16_t target1;
    uint16_t target2;
} W16NeRelocation;

typedef struct
{
    /* Where its bytes are in the file, and how many; the file may end before them. */
    uint32_t offset;
    uint32_t length;
    bool whole;
    uint16_t flags;
    /* Where its entry in the resource table is in the file. */
    uint32_t entry;
} W16NeResource;

/** @brief Read the NE file of @p size bytes at @p file into @p out, every table checked. */
w16_ne_error_t w16_ne_read(const uint8_t *file, uint32_t size, W16Ne *out);

/** @brief The counted string at @p offset of the file: its bytes and length; false past the file.
 */
bool w16_ne_string(const W16Ne *ne, uint32_t offset, const char **text_out, uint32_t *length_out);

/** @brief The module's own name, the resident names' first. */
bool w16_ne_module_name(const W16Ne *ne, const char **text_out, uint32_t *length_out);

/** @brief The name of module reference @p index, from 1. */
bool w16_ne_import_module(const W16Ne *ne, uint16_t index, const char **text_out,
                          uint32_t *length_out);

/** @brief The imported name at @p offset of the imported names table. */
bool w16_ne_imported_name(const W16Ne *ne, uint16_t offset, const char **text_out,
                          uint32_t *length_out);

/** @brief The last ordinal the entry table describes, used or not. */
uint16_t w16_ne_entry_count(const W16Ne *ne);

/** @brief Entry @p ordinal, from 1; false for none (an unused ordinal or one past the table). */
bool w16_ne_entry(const W16Ne *ne, uint16_t ordinal, W16NeEntry *out);

/** @brief The ordinal exported under @p length characters of @p name, without case; 0 for none. */
uint16_t w16_ne_ordinal_named(const W16Ne *ne, const char *name, uint32_t length);

/** @brief Segment @p segment's relocation count (from 1), 0 for one without. */
uint16_t w16_ne_relocation_count(const W16Ne *ne, uint16_t segment);

/** @brief Relocation @p index of segment @p segment. */
bool w16_ne_relocation(const W16Ne *ne, uint16_t segment, uint16_t index, W16NeRelocation *out);

/**
 * @brief The resource of @p type and @p id, each a number with
 * W16_NE_RESOURCE_INTEGER set, or a name of @p name_length characters
 * (without case) when @p type_name or @p id_name is given.
 */
bool w16_ne_resource(const W16Ne *ne, uint16_t type, const char *type_name, uint32_t type_length,
                     uint16_t id, const char *id_name, uint32_t id_length, W16NeResource *out);

/**
 * @brief The resource whose entry in the resource table is at @p entry in the
 * file, as w16_ne_resource() answered it; false for any other place.
 */
bool w16_ne_resource_entry(const W16Ne *ne, uint32_t entry, W16NeResource *out);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_NE_H_ */
