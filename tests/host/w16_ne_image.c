/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_ne_image.h"

#include <string.h>

#define NE_AT 0x40U
#define ALIGNMENT_SHIFT 4U
#define GRAIN (1U << ALIGNMENT_SHIFT)

typedef struct
{
    uint8_t *out;
    uint32_t capacity;
    uint32_t at;
    bool full;
} Writer;

static void put8(Writer *writer, uint32_t value)
{
    if (writer->at >= writer->capacity) {
        writer->full = true;
        return;
    }
    writer->out[writer->at++] = (uint8_t) value;
}

static void put16(Writer *writer, uint32_t value)
{
    put8(writer, value & 0xFFU);
    put8(writer, (value >> 8) & 0xFFU);
}

static void put_at16(Writer *writer, uint32_t at, uint32_t value)
{
    if (at + 2U <= writer->capacity) {
        writer->out[at] = (uint8_t) (value & 0xFFU);
        writer->out[at + 1U] = (uint8_t) ((value >> 8) & 0xFFU);
    }
}

static void put_counted(Writer *writer, const char *text)
{
    uint32_t length = (uint32_t) strlen(text);

    put8(writer, length);
    for (uint32_t at = 0; at < length; at++) {
        put8(writer, (uint8_t) text[at]);
    }
}

static void align(Writer *writer)
{
    while (writer->at % GRAIN != 0) {
        put8(writer, 0);
    }
}

uint16_t ne_image_imported_offset(const NeImageSpec *spec, uint16_t index)
{
    uint32_t offset = 1;

    for (uint32_t at = 0; at < spec->module_count; at++) {
        offset += 1U + (uint32_t) strlen(spec->modules[at]);
    }
    for (uint32_t at = 0; at < index; at++) {
        offset += 1U + (uint32_t) strlen(spec->imported[at]);
    }

    return (uint16_t) offset;
}

uint32_t ne_image_build(const NeImageSpec *spec, uint8_t *out, uint32_t capacity)
{
    Writer writer = {out, capacity, 0, false};
    uint32_t segment_table;
    uint32_t resource_table;
    uint32_t resident_names;
    uint32_t module_references;
    uint32_t imported_names;
    uint32_t entry_table;
    uint32_t nonresident_names;
    uint32_t moveable_entries = 0;

    memset(out, 0, capacity);
    put8(&writer, 'M');
    put8(&writer, 'Z');
    writer.at = 0x3C;
    put16(&writer, NE_AT);
    put16(&writer, 0);
    writer.at = NE_AT + 0x40U;

    segment_table = writer.at;
    writer.at += (uint32_t) spec->segment_count * 8U;

    resource_table = writer.at;
    if (spec->resource_count != 0) {
        put16(&writer, ALIGNMENT_SHIFT);
        for (uint32_t at = 0; at < spec->resource_count; at++) {
            put16(&writer, spec->resources[at].type);
            put16(&writer, 1);
            put16(&writer, 0);
            put16(&writer, 0);
            writer.at += 12U;
        }
        put16(&writer, 0);
    }

    resident_names = writer.at;
    put_counted(&writer, spec->name);
    put16(&writer, 0);
    for (uint32_t at = 0; at < spec->entry_count; at++) {
        if (spec->entries[at].name != NULL) {
            put_counted(&writer, spec->entries[at].name);
            put16(&writer, spec->entries[at].ordinal);
        }
    }
    put8(&writer, 0);

    module_references = writer.at;
    writer.at += (uint32_t) spec->module_count * 2U;

    imported_names = writer.at;
    put8(&writer, 0);
    for (uint32_t at = 0; at < spec->module_count; at++) {
        put_at16(&writer, module_references + at * 2U, writer.at - imported_names);
        put_counted(&writer, spec->modules[at]);
    }
    for (uint32_t at = 0; at < spec->imported_count; at++) {
        put_counted(&writer, spec->imported[at]);
    }

    entry_table = writer.at;
    for (uint32_t at = 0, next = 1; at < spec->entry_count; at++) {
        const NeImageEntry *entry = &spec->entries[at];
        const NeImageSegment *segment = entry->segment >= 1 && entry->segment <= spec->segment_count
                                            ? &spec->segments[entry->segment - 1U]
                                            : NULL;

        if (entry->ordinal > next) {
            put8(&writer, entry->ordinal - next);
            put8(&writer, 0);
        }
        put8(&writer, 1);
        if (segment != NULL && (segment->flags & W16_NE_SEGMENT_MOVEABLE) != 0) {
            put8(&writer, W16_NE_ENTRY_MOVEABLE);
            put8(&writer, entry->flags);
            put8(&writer, 0xCD);
            put8(&writer, 0x3F);
            put8(&writer, entry->segment);
            put16(&writer, entry->offset);
            moveable_entries++;
        } else {
            put8(&writer, entry->segment);
            put8(&writer, entry->flags);
            put16(&writer, entry->offset);
        }
        next = entry->ordinal + 1U;
    }
    put8(&writer, 0);

    nonresident_names = writer.at;
    put_counted(&writer, spec->name);
    put16(&writer, 0);
    put8(&writer, 0);

    for (uint32_t at = 0; at < spec->segment_count; at++) {
        const NeImageSegment *segment = &spec->segments[at];
        uint32_t entry = segment_table + at * 8U;
        uint16_t flags = segment->flags;

        align(&writer);
        if (segment->relocation_count != 0) {
            flags |= W16_NE_SEGMENT_RELOCATIONS;
        }
        put_at16(&writer, entry, segment->length != 0 ? writer.at >> ALIGNMENT_SHIFT : 0);
        put_at16(&writer, entry + 2U, segment->length);
        put_at16(&writer, entry + 4U, flags);
        put_at16(&writer, entry + 6U, segment->minalloc);
        for (uint32_t byte = 0; byte < segment->length; byte++) {
            put8(&writer, segment->bytes != NULL ? segment->bytes[byte] : 0);
        }
        if (segment->relocation_count != 0) {
            put16(&writer, segment->relocation_count);
            for (uint32_t item = 0; item < segment->relocation_count; item++) {
                const W16NeRelocation *relocation = &segment->relocations[item];

                put8(&writer, relocation->source);
                put8(&writer, relocation->flags);
                put16(&writer, relocation->offset);
                put16(&writer, relocation->target1);
                put16(&writer, relocation->target2);
            }
        }
    }
    for (uint32_t at = 0; at < spec->resource_count; at++) {
        uint32_t entry = resource_table + 2U + at * 20U + 8U;

        align(&writer);
        put_at16(&writer, entry, writer.at >> ALIGNMENT_SHIFT);
        put_at16(&writer, entry + 2U, (spec->resources[at].length + GRAIN - 1U) >> ALIGNMENT_SHIFT);
        put_at16(&writer, entry + 4U, 0x0030);
        put_at16(&writer, entry + 6U, spec->resources[at].id);
        for (uint32_t byte = 0; byte < spec->resources[at].length; byte++) {
            put8(&writer, spec->resources[at].bytes[byte]);
        }
    }
    align(&writer);

    uint32_t size = writer.at;

    writer.at = NE_AT;
    put8(&writer, 'N');
    put8(&writer, 'E');
    put8(&writer, 5);
    put8(&writer, 10);
    put16(&writer, entry_table - NE_AT);
    put16(&writer, nonresident_names - entry_table);
    writer.at = NE_AT + 0x0CU;
    put16(&writer, spec->flags);
    put16(&writer, spec->autodata);
    put16(&writer, spec->heap);
    put16(&writer, spec->stack);
    put16(&writer, spec->ip);
    put16(&writer, spec->cs);
    put16(&writer, spec->sp);
    put16(&writer, spec->ss);
    put16(&writer, spec->segment_count);
    put16(&writer, spec->module_count);
    put16(&writer, (uint32_t) strlen(spec->name) + 4U);
    put16(&writer, segment_table - NE_AT);
    put16(&writer, resource_table - NE_AT);
    put16(&writer, resident_names - NE_AT);
    put16(&writer, module_references - NE_AT);
    put16(&writer, imported_names - NE_AT);
    put16(&writer, nonresident_names & 0xFFFFU);
    put16(&writer, nonresident_names >> 16);
    put16(&writer, moveable_entries);
    put16(&writer, ALIGNMENT_SHIFT);
    put16(&writer, 0);
    put8(&writer, 2);
    writer.at = NE_AT + 0x3EU;
    put16(&writer, 0x030A);

    return writer.full ? 0 : size;
}
