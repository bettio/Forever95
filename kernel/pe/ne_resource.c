/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ne_resource.h"

#include "libk.h"

#define MZ_HEADER_BYTES 0x40U
#define MZ_NEW_HEADER_AT 0x3CU
#define NE_HEADER_BYTES 0x40U
#define NE_RESOURCE_TABLE_AT 0x24U
#define NE_RESIDENT_NAMES_AT 0x26U
/* After the table's alignment shift: a type's number, its count and four reserved bytes. */
#define TABLE_TYPES_AT 2U
#define TYPE_HEADER_BYTES 8U
/* A resource's offset, length, flags, number, and four reserved bytes. */
#define NAME_ENTRY_BYTES 12U
#define NAME_ID_AT 6U
#define NUMBERED_FLAG 0x8000U
/* A larger shift would carry an offset out of 32 bits. */
#define ALIGNMENT_SHIFT_MAX 16U

static uint32_t file_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

/* Any of the file's bytes: a resource's data lies outside the table. */
static bool read_file(void *context, uint32_t offset, void *out, uint32_t size)
{
    const NeResourceFile *file = context;

    if (offset > file->size || size > file->size - offset) {
        return false;
    }
    memcpy(out, file->bytes + offset, size);

    return true;
}

/* Bytes of the table at @p offset from its start; false past its end. */
static bool table_read(const PeResourceSource *source, uint32_t offset, void *out, uint32_t size)
{
    if (offset > source->directory_size || size > source->directory_size - offset) {
        return false;
    }

    return source->read(source->context, source->directory_rva + offset, out, size);
}

static bool table_u16(const PeResourceSource *source, uint32_t offset, uint16_t *out)
{
    uint8_t bytes[2];

    if (!table_read(source, offset, bytes, sizeof(bytes))) {
        return false;
    }
    *out = (uint16_t) file_u16(bytes);

    return true;
}

static char ascii_upper(char character)
{
    if (character >= 'a' && character <= 'z') {
        return (char) (character - 'a' + 'A');
    }

    return character;
}

/* A stored name, a counted string at @p offset in the table, as a NUL-terminated one. */
static pe_resource_lookup_t stored_name(const PeResourceSource *source, uint32_t offset,
                                        char name_out[PE_RESOURCE_NAME_MAX + 1])
{
    uint8_t length;

    if (!table_read(source, offset, &length, 1)) {
        return PeResourceBroken;
    }
    if (length > PE_RESOURCE_NAME_MAX) {
        return PeResourceMissing;
    }
    if (!table_read(source, offset + 1, name_out, length)) {
        return PeResourceBroken;
    }
    name_out[length] = '\0';

    return PeResourceFound;
}

/* Whether a stored type or name, a number with its flag or a name's offset, is @p wanted. */
static pe_resource_lookup_t stored_matches(const PeResourceSource *source, uint16_t stored,
                                           const PeResourceName *wanted, bool *matches)
{
    char name[PE_RESOURCE_NAME_MAX + 1];

    *matches = false;
    if ((stored & NUMBERED_FLAG) != 0) {
        *matches = wanted->by_id && wanted->id == (uint16_t) (stored & ~NUMBERED_FLAG);
        return PeResourceFound;
    }
    if (wanted->by_id) {
        return PeResourceFound;
    }

    pe_resource_lookup_t found = stored_name(source, stored, name);

    if (found == PeResourceMissing) {
        return PeResourceFound;
    }
    if (found != PeResourceFound) {
        return found;
    }

    size_t at = 0;

    while (name[at] != '\0' && ascii_upper(name[at]) == ascii_upper(wanted->name[at])) {
        at++;
    }
    *matches = name[at] == '\0' && wanted->name[at] == '\0';

    return PeResourceFound;
}

/*
 * The type's run of entries: where its first entry lies in the table and how
 * many it has. Each step moves past at least a type's header, so the walk
 * ends at the table's end even when its terminating zero is missing.
 */
static pe_resource_lookup_t find_type(const PeResourceSource *source, const PeResourceName *type,
                                      uint32_t *entries_out, uint16_t *count_out)
{
    uint32_t offset = TABLE_TYPES_AT;

    if (source->directory_size == 0) {
        return PeResourceMissing;
    }

    for (;;) {
        uint16_t id;
        uint16_t count;
        bool matches;

        if (!table_u16(source, offset, &id)) {
            return PeResourceBroken;
        }
        if (id == 0) {
            return PeResourceMissing;
        }
        if (!table_u16(source, offset + 2, &count)) {
            return PeResourceBroken;
        }

        uint32_t entries = offset + TYPE_HEADER_BYTES;
        uint32_t end = entries + (uint32_t) count * NAME_ENTRY_BYTES;

        if (end > source->directory_size) {
            return PeResourceBroken;
        }

        pe_resource_lookup_t found = stored_matches(source, id, type, &matches);

        if (found != PeResourceFound) {
            return found;
        }
        if (matches) {
            *entries_out = entries;
            *count_out = count;
            return PeResourceFound;
        }
        offset = end;
    }
}

/* The data an entry names: its offset and length, each in units of the table's alignment. */
static pe_resource_lookup_t entry_data(const PeResourceSource *source, uint32_t entry,
                                       PeResourceData *out)
{
    uint16_t shift;
    uint16_t place;
    uint16_t length;

    if (!table_u16(source, 0, &shift) || !table_u16(source, entry, &place) ||
        !table_u16(source, entry + 2, &length) || shift > ALIGNMENT_SHIFT_MAX) {
        return PeResourceBroken;
    }

    out->rva = (uint32_t) place << shift;
    out->size = (uint32_t) length << shift;
    out->entry_rva = source->directory_rva + entry;

    return PeResourceFound;
}

bool ne_resource_file_source(NeResourceFile *file, PeResourceSource *source_out)
{
    const uint8_t *bytes = file->bytes;

    if (file->size < MZ_HEADER_BYTES || bytes[0] != 'M' || bytes[1] != 'Z') {
        return false;
    }

    uint32_t header =
        file_u16(bytes + MZ_NEW_HEADER_AT) | (file_u16(bytes + MZ_NEW_HEADER_AT + 2) << 16);

    if (header < MZ_HEADER_BYTES || header > file->size || NE_HEADER_BYTES > file->size - header ||
        bytes[header] != 'N' || bytes[header + 1] != 'E') {
        return false;
    }

    uint32_t table = file_u16(bytes + header + NE_RESOURCE_TABLE_AT);
    uint32_t names = file_u16(bytes + header + NE_RESIDENT_NAMES_AT);

    source_out->read = read_file;
    source_out->context = file;
    source_out->directory_rva = header + table;
    /* The table runs to the resident names; a module without resources has them at its place. */
    source_out->directory_size = names > table ? names - table : 0;

    return true;
}

bool ne_resource_is_ne(const PeResourceSource *source)
{
    return source->read == read_file;
}

pe_resource_lookup_t ne_resource_find(const PeResourceSource *source, const PeResourceName *type,
                                      const PeResourceName *name, PeResourceData *out)
{
    uint32_t entries;
    uint16_t count;
    pe_resource_lookup_t found = find_type(source, type, &entries, &count);

    if (found != PeResourceFound) {
        return found;
    }

    for (uint32_t index = 0; index < count; index++) {
        uint32_t entry = entries + index * NAME_ENTRY_BYTES;
        uint16_t id;
        bool matches;

        if (!table_u16(source, entry + NAME_ID_AT, &id)) {
            return PeResourceBroken;
        }
        found = stored_matches(source, id, name, &matches);
        if (found != PeResourceFound) {
            return found;
        }
        if (matches) {
            return entry_data(source, entry, out);
        }
    }

    return PeResourceMissing;
}

pe_resource_lookup_t ne_resource_entry(const PeResourceSource *source, uint32_t entry_rva,
                                       PeResourceData *out)
{
    uint32_t entry = entry_rva - source->directory_rva;

    if (entry_rva < source->directory_rva || entry > source->directory_size ||
        NAME_ENTRY_BYTES > source->directory_size - entry) {
        return PeResourceBroken;
    }

    return entry_data(source, entry, out);
}

uint32_t ne_resource_count(const PeResourceSource *source, const PeResourceName *type)
{
    uint32_t entries;
    uint16_t count;

    if (find_type(source, type, &entries, &count) != PeResourceFound) {
        return 0;
    }

    return count;
}

pe_resource_lookup_t ne_resource_nth(const PeResourceSource *source, const PeResourceName *type,
                                     uint32_t index, PeResourceName *name_out)
{
    uint32_t entries;
    uint16_t count;
    uint16_t id;
    pe_resource_lookup_t found = find_type(source, type, &entries, &count);

    if (found != PeResourceFound) {
        return found;
    }
    if (index >= count) {
        return PeResourceMissing;
    }
    if (!table_u16(source, entries + index * NAME_ENTRY_BYTES + NAME_ID_AT, &id)) {
        return PeResourceBroken;
    }
    if ((id & NUMBERED_FLAG) != 0) {
        *name_out = pe_resource_id((uint16_t) (id & ~NUMBERED_FLAG));
        return PeResourceFound;
    }

    name_out->by_id = false;
    name_out->id = 0;

    return stored_name(source, id, name_out->name);
}
