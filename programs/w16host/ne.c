/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_ne.h"

#include <stddef.h>

#define MZ_SIZE 0x40U
#define MZ_NEW_HEADER 0x3CU
#define NE_SIZE 0x40U
#define NE_ENTRY_TABLE 0x04U
#define NE_ENTRY_LENGTH 0x06U
#define NE_FLAGS 0x0CU
#define NE_AUTODATA 0x0EU
#define NE_HEAP 0x10U
#define NE_STACK 0x12U
#define NE_IP 0x14U
#define NE_CS 0x16U
#define NE_SP 0x18U
#define NE_SS 0x1AU
#define NE_SEGMENT_COUNT 0x1CU
#define NE_MODULE_COUNT 0x1EU
#define NE_NONRESIDENT_SIZE 0x20U
#define NE_SEGMENT_TABLE 0x22U
#define NE_RESOURCE_TABLE 0x24U
#define NE_RESIDENT_NAMES 0x26U
#define NE_MODULE_REFERENCES 0x28U
#define NE_IMPORTED_NAMES 0x2AU
#define NE_NONRESIDENT_NAMES 0x2CU
#define NE_ALIGNMENT 0x32U
#define NE_TARGET 0x36U
#define NE_EXPECTED_VERSION 0x3EU
#define TARGET_UNKNOWN 0U
#define TARGET_WINDOWS 2U
#define DEFAULT_ALIGNMENT 9U
#define ALIGNMENT_MAX 15U
#define SEGMENT_ENTRY 8U
#define RELOCATION_SIZE 8U
#define FIXED_ENTRY 3U
#define MOVEABLE_ENTRY 6U
#define RESOURCE_ENTRY 12U
#define RESOURCE_TYPE 8U

static uint16_t u16(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static uint32_t u32(const uint8_t *bytes, uint32_t at)
{
    return (uint32_t) u16(bytes, at) | ((uint32_t) u16(bytes, at + 2) << 16);
}

/* Whether @p size bytes at @p offset lie inside the file. */
static bool within(const W16Ne *ne, uint32_t offset, uint32_t size)
{
    return offset <= ne->size && size <= ne->size - offset;
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static bool same_name(const char *text, uint32_t text_length, const char *name, uint32_t length)
{
    if (text_length != length) {
        return false;
    }
    for (uint32_t at = 0; at < length; at++) {
        if (upper(text[at]) != upper(name[at])) {
            return false;
        }
    }

    return true;
}

bool w16_ne_string(const W16Ne *ne, uint32_t offset, const char **text_out, uint32_t *length_out)
{
    if (!within(ne, offset, 1) || !within(ne, offset + 1U, ne->file[offset])) {
        return false;
    }
    *text_out = (const char *) &ne->file[offset + 1U];
    *length_out = ne->file[offset];

    return true;
}

/* A names table's entries in order: each a counted string and an ordinal, a 0 length ending it. */
static bool names_hold(const W16Ne *ne, uint32_t start, uint32_t end)
{
    uint32_t at = start;

    while (at < end && ne->file[at] != 0) {
        at += 1U + ne->file[at] + 2U;
    }

    return at < end;
}

static w16_ne_error_t read_segments(W16Ne *ne, uint16_t alignment)
{
    if (ne->segment_count > W16_NE_SEGMENTS_MAX ||
        !within(ne, ne->segment_table, (uint32_t) ne->segment_count * SEGMENT_ENTRY)) {
        return W16NeBadTable;
    }
    for (uint32_t at = 0; at < ne->segment_count; at++) {
        const uint8_t *entry = &ne->file[ne->segment_table + at * SEGMENT_ENTRY];
        W16NeSegment *segment = &ne->segments[at];
        uint32_t sector = u16(entry, 0);
        uint32_t length = u16(entry, 2);
        uint32_t minalloc = u16(entry, 6);

        segment->flags = u16(entry, 4);
        segment->offset = sector << alignment;
        segment->length = sector != 0 && length == 0 ? W16_NE_SEGMENT_SIZE : length;
        if (sector == 0) {
            segment->length = 0;
        }
        segment->minalloc = minalloc == 0 ? W16_NE_SEGMENT_SIZE : minalloc;
        if (segment->minalloc < segment->length) {
            segment->minalloc = segment->length;
        }
        if ((sector != 0 && !within(ne, segment->offset, segment->length)) ||
            ((segment->flags & W16_NE_SEGMENT_RELOCATIONS) != 0 && sector != 0 &&
             !within(ne, segment->offset + segment->length, 2))) {
            return W16NeBadSegment;
        }
        if ((segment->flags & W16_NE_SEGMENT_RELOCATIONS) != 0 && sector != 0) {
            uint32_t count = u16(ne->file, segment->offset + segment->length);

            if (!within(ne, segment->offset + segment->length + 2U, count * RELOCATION_SIZE)) {
                return W16NeBadSegment;
            }
        }
    }

    return W16NeOk;
}

w16_ne_error_t w16_ne_read(const uint8_t *file, uint32_t size, W16Ne *out)
{
    out->file = file;
    out->size = size;
    if (size < MZ_SIZE || file[0] != 'M' || file[1] != 'Z') {
        return W16NeNoMz;
    }
    out->header = u32(file, MZ_NEW_HEADER);
    if (out->header < MZ_SIZE || !within(out, out->header, NE_SIZE)) {
        return W16NeTruncated;
    }

    const uint8_t *ne = &file[out->header];

    if (ne[0] != 'N' || ne[1] != 'E') {
        return W16NeNoNe;
    }
    if (ne[NE_TARGET] != TARGET_WINDOWS && ne[NE_TARGET] != TARGET_UNKNOWN) {
        return W16NeNotWindows;
    }
    if ((u16(ne, NE_FLAGS) & W16_NE_LOADS_ITSELF) != 0) {
        return W16NeLoadsItself;
    }

    uint16_t alignment = u16(ne, NE_ALIGNMENT);

    if (alignment == 0) {
        alignment = DEFAULT_ALIGNMENT;
    }
    if (alignment > ALIGNMENT_MAX) {
        return W16NeBadTable;
    }
    out->flags = u16(ne, NE_FLAGS);
    out->autodata = u16(ne, NE_AUTODATA);
    out->heap = u16(ne, NE_HEAP);
    out->stack = u16(ne, NE_STACK);
    out->ip = u16(ne, NE_IP);
    out->cs = u16(ne, NE_CS);
    out->sp = u16(ne, NE_SP);
    out->ss = u16(ne, NE_SS);
    out->segment_count = u16(ne, NE_SEGMENT_COUNT);
    out->module_count = u16(ne, NE_MODULE_COUNT);
    out->expected_version = u16(ne, NE_EXPECTED_VERSION);
    out->segment_table = out->header + u16(ne, NE_SEGMENT_TABLE);
    out->resource_table = out->header + u16(ne, NE_RESOURCE_TABLE);
    out->resident_names = out->header + u16(ne, NE_RESIDENT_NAMES);
    out->module_references = out->header + u16(ne, NE_MODULE_REFERENCES);
    out->imported_names = out->header + u16(ne, NE_IMPORTED_NAMES);
    out->entry_table = out->header + u16(ne, NE_ENTRY_TABLE);
    out->entry_end = out->entry_table + u16(ne, NE_ENTRY_LENGTH);
    out->nonresident_names = u32(ne, NE_NONRESIDENT_NAMES);
    out->nonresident_end = out->nonresident_names + u16(ne, NE_NONRESIDENT_SIZE);
    if (!within(out, out->module_references, (uint32_t) out->module_count * 2U) ||
        !within(out, out->entry_table, out->entry_end - out->entry_table) ||
        out->entry_end < out->entry_table || !within(out, out->imported_names, 1) ||
        !within(out, out->resident_names, 1) || !names_hold(out, out->resident_names, out->size) ||
        (out->nonresident_end > out->nonresident_names &&
         (!within(out, out->nonresident_names, out->nonresident_end - out->nonresident_names) ||
          !names_hold(out, out->nonresident_names, out->nonresident_end)))) {
        return W16NeBadTable;
    }
    if (out->autodata > out->segment_count) {
        return W16NeBadTable;
    }

    return read_segments(out, alignment);
}

bool w16_ne_module_name(const W16Ne *ne, const char **text_out, uint32_t *length_out)
{
    return w16_ne_string(ne, ne->resident_names, text_out, length_out);
}

bool w16_ne_import_module(const W16Ne *ne, uint16_t index, const char **text_out,
                          uint32_t *length_out)
{
    if (index == 0 || index > ne->module_count) {
        return false;
    }

    return w16_ne_string(
        ne, ne->imported_names + u16(ne->file, ne->module_references + 2U * (index - 1U)), text_out,
        length_out);
}

bool w16_ne_imported_name(const W16Ne *ne, uint16_t offset, const char **text_out,
                          uint32_t *length_out)
{
    return w16_ne_string(ne, ne->imported_names + offset, text_out, length_out);
}

/* The bytes of each entry in a bundle of @p segment's kind: an unused bundle has none. */
static uint32_t bundle_entry_size(uint8_t segment)
{
    if (segment == 0) {
        return 0;
    }

    return segment == W16_NE_ENTRY_MOVEABLE ? MOVEABLE_ENTRY : FIXED_ENTRY;
}

uint16_t w16_ne_entry_count(const W16Ne *ne)
{
    uint32_t at = ne->entry_table;
    uint32_t count = 0;

    while (at + 2U <= ne->entry_end && ne->file[at] != 0) {
        uint8_t segment = ne->file[at + 1U];
        uint32_t size = bundle_entry_size(segment);

        count += ne->file[at];
        at += 2U + ne->file[at] * size;
    }

    return (uint16_t) (count > 0xFFFFU ? 0xFFFFU : count);
}

bool w16_ne_entry(const W16Ne *ne, uint16_t ordinal, W16NeEntry *out)
{
    uint32_t at = ne->entry_table;
    uint32_t first = 1;

    while (ordinal != 0 && at + 2U <= ne->entry_end) {
        uint8_t count = ne->file[at];
        uint8_t segment = ne->file[at + 1U];
        uint32_t size = bundle_entry_size(segment);

        if (count == 0) {
            return false;
        }
        at += 2U;
        if (ordinal < first + count) {
            if (segment == 0) {
                return false;
            }

            uint32_t entry = at + (ordinal - first) * size;

            if (entry + size > ne->entry_end) {
                return false;
            }
            out->flags = ne->file[entry];
            if (segment == W16_NE_ENTRY_MOVEABLE) {
                out->segment = ne->file[entry + 3U];
                out->offset = u16(ne->file, entry + 4U);
            } else {
                out->segment = segment;
                out->offset = u16(ne->file, entry + 1U);
            }
            return true;
        }
        at += count * size;
        first += count;
    }

    return false;
}

/* The ordinal a names table gives @p name, without case, skipping its first entry (the module's
 * own). */
static uint16_t ordinal_in(const W16Ne *ne, uint32_t start, uint32_t end, const char *name,
                           uint32_t length)
{
    uint32_t at = start;
    bool first = true;

    while (at < end && ne->file[at] != 0) {
        uint32_t text_length = ne->file[at];

        if (!first && same_name((const char *) &ne->file[at + 1U], text_length, name, length)) {
            return u16(ne->file, at + 1U + text_length);
        }
        first = false;
        at += 1U + text_length + 2U;
    }

    return 0;
}

uint16_t w16_ne_ordinal_named(const W16Ne *ne, const char *name, uint32_t length)
{
    uint16_t ordinal = ordinal_in(ne, ne->resident_names, ne->size, name, length);

    if (ordinal == 0 && ne->nonresident_end > ne->nonresident_names) {
        ordinal = ordinal_in(ne, ne->nonresident_names, ne->nonresident_end, name, length);
    }

    return ordinal;
}

uint16_t w16_ne_relocation_count(const W16Ne *ne, uint16_t segment)
{
    const W16NeSegment *entry;

    if (segment == 0 || segment > ne->segment_count) {
        return 0;
    }
    entry = &ne->segments[segment - 1U];
    if ((entry->flags & W16_NE_SEGMENT_RELOCATIONS) == 0 || entry->offset == 0) {
        return 0;
    }

    return u16(ne->file, entry->offset + entry->length);
}

bool w16_ne_relocation(const W16Ne *ne, uint16_t segment, uint16_t index, W16NeRelocation *out)
{
    if (index >= w16_ne_relocation_count(ne, segment)) {
        return false;
    }

    const W16NeSegment *entry = &ne->segments[segment - 1U];
    const uint8_t *record = &ne->file[entry->offset + entry->length + 2U + index * RELOCATION_SIZE];

    out->source = record[0];
    out->flags = record[1];
    out->offset = u16(record, 2);
    out->target1 = u16(record, 4);
    out->target2 = u16(record, 6);

    return true;
}

/* Whether a resource table's type or name word @p word names @p number or @p name. */
static bool names_resource(const W16Ne *ne, uint16_t word, uint16_t number, const char *name,
                           uint32_t length)
{
    const char *text;
    uint32_t text_length;

    if (name == NULL) {
        return word == number;
    }

    return (word & W16_NE_RESOURCE_INTEGER) == 0 &&
           w16_ne_string(ne, ne->resource_table + word, &text, &text_length) &&
           same_name(text, text_length, name, length);
}

/*
 * Walks the resource table to the first entry @p wanted takes: by its type
 * and name, or by its place in the file (@p entry, when not 0). One that
 * ends past the file's end is found all the same: compilers leave the last
 * one so, and Windows 95 tells its size (run.w16_cutres).
 */
static bool find_resource(const W16Ne *ne, uint16_t type, const char *type_name,
                          uint32_t type_length, uint16_t id, const char *id_name,
                          uint32_t id_length, uint32_t entry_at, W16NeResource *out)
{
    uint32_t at = ne->resource_table;

    if (ne->resource_table == ne->resident_names || !within(ne, at, 2)) {
        return false;
    }

    uint16_t shift = u16(ne->file, at);

    if (shift > ALIGNMENT_MAX) {
        return false;
    }
    at += 2U;
    while (within(ne, at, 2) && u16(ne->file, at) != 0) {
        if (!within(ne, at, RESOURCE_TYPE)) {
            return false;
        }

        uint16_t kind = u16(ne->file, at);
        uint16_t count = u16(ne->file, at + 2U);
        bool wanted = entry_at != 0 || names_resource(ne, kind, type, type_name, type_length);

        at += RESOURCE_TYPE;
        if (!within(ne, at, (uint32_t) count * RESOURCE_ENTRY)) {
            return false;
        }
        for (uint32_t item = 0; wanted && item < count; item++) {
            uint32_t place = at + item * RESOURCE_ENTRY;
            const uint8_t *entry = &ne->file[place];

            if (entry_at != 0 ? place == entry_at
                              : names_resource(ne, u16(entry, 6), id, id_name, id_length)) {
                out->offset = (uint32_t) u16(entry, 0) << shift;
                out->length = (uint32_t) u16(entry, 2) << shift;
                out->flags = u16(entry, 4);
                out->entry = place;
                out->whole = within(ne, out->offset, out->length);
                return true;
            }
        }
        at += (uint32_t) count * RESOURCE_ENTRY;
    }

    return false;
}

bool w16_ne_resource(const W16Ne *ne, uint16_t type, const char *type_name, uint32_t type_length,
                     uint16_t id, const char *id_name, uint32_t id_length, W16NeResource *out)
{
    return find_resource(ne, type, type_name, type_length, id, id_name, id_length, 0, out);
}

bool w16_ne_resource_entry(const W16Ne *ne, uint32_t entry, W16NeResource *out)
{
    return entry != 0 && find_resource(ne, 0, NULL, 0, 0, NULL, 0, entry, out);
}
