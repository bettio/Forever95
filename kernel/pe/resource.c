/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "resource.h"

#include "libk.h"
#include "ne_resource.h"

#define DIRECTORY_SIZE 16
#define DIRECTORY_NAMED_OFFSET 12
#define DIRECTORY_ID_OFFSET 14
#define ENTRY_SIZE 8
#define DATA_ENTRY_SIZE 16
#define SUBDIRECTORY_FLAG 0x80000000U
#define NAME_STRING_FLAG 0x80000000U
#define STRINGS_PER_BLOCK 16

static bool read_bytes(const PeResourceSource *source, uint32_t offset, void *out, uint32_t size)
{
    if (offset > source->directory_size || size > source->directory_size - offset) {
        return false;
    }

    return source->read(source->context, source->directory_rva + offset, out, size);
}

static bool read_u16(const PeResourceSource *source, uint32_t offset, uint16_t *out)
{
    return read_bytes(source, offset, out, sizeof(*out));
}

static bool read_u32(const PeResourceSource *source, uint32_t offset, uint32_t *out)
{
    return read_bytes(source, offset, out, sizeof(*out));
}

static char ascii_upper(uint16_t character)
{
    if (character >= 'a' && character <= 'z') {
        return (char) (character - 'a' + 'A');
    }

    return (char) character;
}

/* A directory's name entry against a wanted name, case folded for ASCII only. */
static pe_resource_lookup_t name_matches(const PeResourceSource *source, uint32_t offset,
                                         const char *wanted, bool *matches)
{
    uint16_t length;

    if (!read_u16(source, offset, &length)) {
        return PeResourceBroken;
    }

    size_t wanted_length = strlen(wanted);

    *matches = false;
    if (length == 0 || length != wanted_length) {
        return PeResourceFound;
    }

    for (uint16_t i = 0; i < length; i++) {
        uint16_t character;

        if (!read_u16(source, offset + 2 + 2U * i, &character)) {
            return PeResourceBroken;
        }
        if (character > 0x7F || ascii_upper(character) != ascii_upper((uint8_t) wanted[i])) {
            return PeResourceFound;
        }
    }

    *matches = true;

    return PeResourceFound;
}

/*
 * Find one entry of the directory at @p offset. Named entries come first,
 * then numbered ones, as the format requires; a name is only looked for among
 * the first and a number among the second.
 */
static pe_resource_lookup_t find_entry(const PeResourceSource *source, uint32_t offset,
                                       const PeResourceName *wanted, uint32_t *target)
{
    uint16_t named;
    uint16_t numbered;

    if (!read_u16(source, offset + DIRECTORY_NAMED_OFFSET, &named) ||
        !read_u16(source, offset + DIRECTORY_ID_OFFSET, &numbered)) {
        return PeResourceBroken;
    }

    uint32_t first = wanted->by_id ? named : 0;
    uint32_t count = wanted->by_id ? numbered : named;

    for (uint32_t i = first; i < first + count; i++) {
        uint32_t entry = offset + DIRECTORY_SIZE + i * ENTRY_SIZE;
        uint32_t name;

        if (!read_u32(source, entry, &name) || !read_u32(source, entry + 4, target)) {
            return PeResourceBroken;
        }

        if (wanted->by_id) {
            if ((name & NAME_STRING_FLAG) == 0 && name == wanted->id) {
                return PeResourceFound;
            }
            continue;
        }

        if ((name & NAME_STRING_FLAG) == 0) {
            continue;
        }

        bool matches;
        pe_resource_lookup_t read =
            name_matches(source, name & ~NAME_STRING_FLAG, wanted->name, &matches);

        if (read != PeResourceFound) {
            return read;
        }
        if (matches) {
            return PeResourceFound;
        }
    }

    return PeResourceMissing;
}

#define LANGUAGE_PRIMARY_MASK 0x3FFU
#define LANGUAGE_TARGET_OFFSET 4U
#define LANGUAGE_FALLBACK_COUNT 5U
#define LAST_OFFSET 0xFFFFFFFFU

/* Lower ranks are preferred; the fallback languages take the ranks from RankFallback on. */
enum
{
    RankAsked = 0,
    RankPrimary = 1,
    RankFallback = 2,
    RankFirstEntry = RankFallback + LANGUAGE_FALLBACK_COUNT,
    RankNone
};

/*
 * The languages a request for no language in particular takes, in turn: the
 * neutral one, the user's default, the system's default, US English, English.
 * PROVISIONAL, and more so for a locale other than US English.
 */
static const uint16_t fallback_languages[LANGUAGE_FALLBACK_COUNT] = {0x000U, 0x400U, 0x800U, 0x409U,
                                                                     0x009U};

static uint32_t language_rank(uint32_t number, uint16_t asked, bool is_first)
{
    uint32_t primary = asked & LANGUAGE_PRIMARY_MASK;

    /* Asking for 0 needs no special case, because neutral is also the first fallback. */
    if (number == asked) {
        return RankAsked;
    }
    if (number == primary) {
        return RankPrimary;
    }
    for (uint32_t i = 0U; i < LANGUAGE_FALLBACK_COUNT; i++) {
        if (number == fallback_languages[i]) {
            return RankFallback + i;
        }
    }
    if (is_first && primary == 0U) {
        return RankFirstEntry;
    }

    return RankNone;
}

static pe_resource_lookup_t language_entry(const PeResourceSource *source, uint32_t offset,
                                           uint16_t asked, uint32_t *target)
{
    /* A damaged offset must not wrap around and read from the start of the source. */
    if (offset > LAST_OFFSET - DIRECTORY_SIZE) {
        return PeResourceBroken;
    }

    uint16_t numbered_count;

    if (!read_u16(source, offset + DIRECTORY_ID_OFFSET, &numbered_count)) {
        return PeResourceBroken;
    }
    if (numbered_count == 0U) {
        return PeResourceMissing;
    }

    uint16_t named_count;

    if (!read_u16(source, offset + DIRECTORY_NAMED_OFFSET, &named_count)) {
        return PeResourceBroken;
    }

    uint32_t best_rank = RankNone;
    uint32_t best_entry = 0U;

    /* Only the asked language ends the search early, as any other could still be outranked. */
    for (uint32_t i = 0U; i < numbered_count && best_rank != RankAsked; i++) {
        uint32_t distance = DIRECTORY_SIZE + ((uint32_t) named_count + i) * ENTRY_SIZE;

        if (distance + ENTRY_SIZE > LAST_OFFSET - offset) {
            return PeResourceBroken;
        }

        uint32_t entry = offset + distance;
        uint32_t number;

        if (!read_u32(source, entry, &number)) {
            return PeResourceBroken;
        }

        uint32_t rank = language_rank(number, asked, i == 0U);

        if (rank < best_rank) {
            best_rank = rank;
            best_entry = entry;
        }
    }

    if (best_rank == RankNone) {
        return PeResourceMissing;
    }
    if (!read_u32(source, best_entry + LANGUAGE_TARGET_OFFSET, target)) {
        return PeResourceBroken;
    }

    return PeResourceFound;
}

PeResourceName pe_resource_id(uint16_t id)
{
    PeResourceName name;

    memset(&name, 0, sizeof(name));
    name.by_id = true;
    name.id = id;

    return name;
}

PeResourceName pe_resource_named(const char *text)
{
    PeResourceName name;

    memset(&name, 0, sizeof(name));

    if (text[0] == '#') {
        uint32_t value = 0;
        size_t i = 1;

        while (text[i] >= '0' && text[i] <= '9' && value <= 0xFFFFU) {
            value = value * 10 + (uint32_t) (text[i] - '0');
            i++;
        }
        if (i > 1 && text[i] == '\0' && value <= 0xFFFFU) {
            return pe_resource_id((uint16_t) value);
        }
    }

    size_t length = strlen(text);

    /* Left empty, a name too long to store matches nothing: no entry is unnamed. */
    if (length > PE_RESOURCE_NAME_MAX) {
        return name;
    }

    memcpy(name.name, text, length + 1);

    return name;
}

pe_resource_lookup_t pe_resource_find(const PeResourceSource *source, const PeResourceName *type,
                                      const PeResourceName *name, PeResourceData *out)
{
    return pe_resource_find_language(source, type, name, 0, out);
}

pe_resource_lookup_t pe_resource_find_language(const PeResourceSource *source,
                                               const PeResourceName *type,
                                               const PeResourceName *name, uint16_t language,
                                               PeResourceData *out)
{
    uint32_t target;
    pe_resource_lookup_t found;

    /* A 16-bit module's resources have no languages (ADR-515). */
    if (ne_resource_is_ne(source)) {
        return ne_resource_find(source, type, name, out);
    }
    if (source->directory_size == 0) {
        return PeResourceMissing;
    }

    found = find_entry(source, 0, type, &target);
    if (found != PeResourceFound) {
        return found;
    }
    if ((target & SUBDIRECTORY_FLAG) == 0) {
        return PeResourceBroken;
    }

    found = find_entry(source, target & ~SUBDIRECTORY_FLAG, name, &target);
    if (found != PeResourceFound) {
        return found;
    }
    if ((target & SUBDIRECTORY_FLAG) == 0) {
        return PeResourceBroken;
    }

    found = language_entry(source, target & ~SUBDIRECTORY_FLAG, language, &target);
    if (found != PeResourceFound) {
        return found;
    }
    if ((target & SUBDIRECTORY_FLAG) != 0) {
        return PeResourceBroken;
    }

    return pe_resource_entry(source, source->directory_rva + target, out);
}

pe_resource_lookup_t pe_resource_entry(const PeResourceSource *source, uint32_t entry_rva,
                                       PeResourceData *out)
{
    uint32_t offset = entry_rva - source->directory_rva;
    uint32_t rva;
    uint32_t size;

    if (ne_resource_is_ne(source)) {
        return ne_resource_entry(source, entry_rva, out);
    }
    if (entry_rva < source->directory_rva || !read_u32(source, offset, &rva) ||
        !read_u32(source, offset + 4, &size) || (uint64_t) rva + size > UINT32_MAX) {
        return PeResourceBroken;
    }

    out->rva = rva;
    out->size = size;
    out->entry_rva = entry_rva;

    return PeResourceFound;
}

pe_resource_lookup_t pe_resource_string(const PeResourceSource *source, uint16_t id,
                                        uint32_t *text_rva, uint16_t *length)
{
    PeResourceName type = pe_resource_id(PE_RESOURCE_STRING);
    PeResourceName block = pe_resource_id((uint16_t) (id / STRINGS_PER_BLOCK + 1));
    PeResourceData data;

    /* A 16-bit string table holds counted 8-bit strings, which nothing reads through here. */
    if (ne_resource_is_ne(source)) {
        return PeResourceMissing;
    }

    pe_resource_lookup_t found = pe_resource_find(source, &type, &block, &data);

    if (found != PeResourceFound) {
        return found;
    }

    uint32_t offset = 0;

    for (uint32_t entry = 0; entry <= (uint32_t) (id % STRINGS_PER_BLOCK); entry++) {
        uint16_t count;

        if (offset + 2 > data.size ||
            !source->read(source->context, data.rva + offset, &count, sizeof(count))) {
            return PeResourceBroken;
        }
        if (entry == id % STRINGS_PER_BLOCK) {
            if (2U * count > data.size - offset - 2) {
                return PeResourceBroken;
            }
            *text_rva = data.rva + offset + 2;
            *length = count;
            return PeResourceFound;
        }
        offset += 2 + 2U * count;
    }

    return PeResourceMissing;
}

/* The type's directory, by its offset in the resource directory. */
static pe_resource_lookup_t type_directory(const PeResourceSource *source,
                                           const PeResourceName *type, uint32_t *offset_out)
{
    uint32_t target;
    pe_resource_lookup_t found;

    if (source->directory_size == 0) {
        return PeResourceMissing;
    }

    found = find_entry(source, 0, type, &target);
    if (found != PeResourceFound) {
        return found;
    }
    if ((target & SUBDIRECTORY_FLAG) == 0) {
        return PeResourceBroken;
    }

    *offset_out = target & ~SUBDIRECTORY_FLAG;

    return PeResourceFound;
}

uint32_t pe_resource_count(const PeResourceSource *source, const PeResourceName *type)
{
    uint32_t offset;
    uint16_t named;
    uint16_t numbered;

    if (ne_resource_is_ne(source)) {
        return ne_resource_count(source, type);
    }
    if (type_directory(source, type, &offset) != PeResourceFound ||
        !read_u16(source, offset + DIRECTORY_NAMED_OFFSET, &named) ||
        !read_u16(source, offset + DIRECTORY_ID_OFFSET, &numbered)) {
        return 0;
    }

    return (uint32_t) named + numbered;
}

/* A name in the directory, a length and that many UTF-16 characters, kept as ASCII. */
static pe_resource_lookup_t read_name(const PeResourceSource *source, uint32_t offset,
                                      PeResourceName *name_out)
{
    uint16_t length;

    if (!read_u16(source, offset, &length)) {
        return PeResourceBroken;
    }
    if (length > PE_RESOURCE_NAME_MAX) {
        return PeResourceMissing;
    }

    name_out->by_id = false;
    name_out->id = 0;
    for (uint32_t index = 0; index < length; index++) {
        uint16_t character;

        if (!read_u16(source, offset + 2 + 2 * index, &character)) {
            return PeResourceBroken;
        }
        name_out->name[index] = character < 0x80 ? (char) character : '?';
    }
    name_out->name[length] = '\0';

    return PeResourceFound;
}

pe_resource_lookup_t pe_resource_nth(const PeResourceSource *source, const PeResourceName *type,
                                     uint32_t index, PeResourceName *name_out)
{
    uint32_t offset;
    uint32_t name;

    if (ne_resource_is_ne(source)) {
        return ne_resource_nth(source, type, index, name_out);
    }

    pe_resource_lookup_t found = type_directory(source, type, &offset);

    if (found != PeResourceFound) {
        return found;
    }
    if (index >= pe_resource_count(source, type)) {
        return PeResourceMissing;
    }
    if (!read_u32(source, offset + DIRECTORY_SIZE + index * ENTRY_SIZE, &name)) {
        return PeResourceBroken;
    }
    if ((name & NAME_STRING_FLAG) != 0) {
        return read_name(source, name & ~NAME_STRING_FLAG, name_out);
    }

    *name_out = pe_resource_id((uint16_t) name);

    return PeResourceFound;
}

static bool read_file(void *context, uint32_t rva, void *out, uint32_t size)
{
    const PeResourceFile *file = context;
    const PeHeaders *headers = file->headers;
    uint64_t end = (uint64_t) rva + size;

    if (end <= headers->size_of_headers && end <= file->size) {
        memcpy(out, file->bytes + rva, size);
        return true;
    }

    for (size_t index = 0; index < headers->sections_len; index++) {
        const PeSection *section = &headers->sections[index];
        uint64_t start = section->virtual_address;

        if (rva < start || end > start + pe_section_copy_size(section)) {
            continue;
        }

        uint64_t at = (uint64_t) section->pointer_to_raw_data + (rva - start);

        if (at + size > file->size) {
            return false;
        }
        memcpy(out, file->bytes + at, size);
        return true;
    }

    return false;
}

PeResourceSource pe_resource_file_source(PeResourceFile *file)
{
    const IMAGE_DATA_DIRECTORY *directory =
        &file->headers->data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE];
    PeResourceSource source = {read_file, file, directory->VirtualAddress, directory->Size};

    return source;
}
