/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 2006 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

/*
 * ISO 9660's volume and directories, with Joliet's (ADR-466). The names a
 * program sees are Joliet's long ones when the disc has them, through the
 * ANSI code page as FAT's long names are, and else ISO 9660's own without
 * their version and a bare extension's dot. An entry is read only, a
 * directory's attributes are a directory's alone, as Windows 95's CDFS
 * answered (Q77MED). PROVISIONAL until a run measures them: a hidden entry
 * hidden, a recorded time taken as the wall clock it gives whatever its
 * offset, and the serial summed over the primary descriptor's bytes four
 * apart, as Wine computes it.
 */

#include "iso9660.h"

#include "codepage.h"

#define DESCRIPTORS_FIRST 16U
/* How many descriptors past the primary one are looked at for Joliet's, at most. */
#define DESCRIPTORS_MORE 31U
#define DESCRIPTOR_PRIMARY 1U
#define DESCRIPTOR_SUPPLEMENTARY 2U
#define DESCRIPTOR_TERMINATOR 255U
#define DESCRIPTOR_LABEL 40U
#define DESCRIPTOR_LABEL_LENGTH 32U
#define DESCRIPTOR_BLOCKS 80U
#define DESCRIPTOR_ESCAPES 88U
#define DESCRIPTOR_ROOT 156U

#define RECORD_EXTENT 2U
#define RECORD_SIZE 10U
#define RECORD_DATE 18U
#define RECORD_FLAGS 25U
#define RECORD_NAME_LENGTH 32U
#define RECORD_NAME 33U
#define RECORD_MINIMUM 34U

#define FLAG_HIDDEN 0x01U
#define FLAG_DIRECTORY 0x02U
#define FLAG_ASSOCIATED 0x04U

/* What a name on Joliet's tree has no ANSI character for becomes (PROVISIONAL). */
#define UNMAPPED_CHARACTER '_'

static uint32_t little_endian(const uint8_t *bytes)
{
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) |
           ((uint32_t) bytes[3] << 24);
}

/* A volume descriptor of ISO 9660's: CD001, version 1. */
static bool standard(const uint8_t *block)
{
    return block[1] == 'C' && block[2] == 'D' && block[3] == '0' && block[4] == '0' &&
           block[5] == '1' && block[6] == 1;
}

/* Joliet's escape sequences, UCS-2 at its level 1, 2 or 3. */
static bool joliet(const uint8_t *block)
{
    const uint8_t *escapes = &block[DESCRIPTOR_ESCAPES];

    return escapes[0] == '%' && escapes[1] == '/' &&
           (escapes[2] == '@' || escapes[2] == 'C' || escapes[2] == 'E');
}

static Iso9660Directory root_of(const uint8_t *block, bool long_names)
{
    const uint8_t *record = &block[DESCRIPTOR_ROOT];
    Iso9660Directory root = {little_endian(&record[RECORD_EXTENT]),
                             little_endian(&record[RECORD_SIZE]), long_names};

    return root;
}

/* From Wine's VOLUME_GetSuperblockSerial (mountmgr.sys/device.c), changed December 2026. */
static uint32_t serial_of(const uint8_t *block)
{
    uint8_t sums[4] = {0, 0, 0, 0};

    for (uint32_t i = 0; i < ISO9660_BLOCK_SIZE; i++) {
        sums[i % 4U] = (uint8_t) (sums[i % 4U] + block[i]);
    }

    return ((uint32_t) sums[3] << 24) | ((uint32_t) sums[2] << 16) | ((uint32_t) sums[1] << 8) |
           sums[0];
}

iso9660_result_t iso9660_mount(iso9660_read_t read, void *context, uint8_t *scratch,
                               Iso9660Volume *volume)
{
    uint32_t length = 0;

    if (!read(context, DESCRIPTORS_FIRST, scratch)) {
        return Iso9660Failed;
    }
    if (!standard(scratch) || scratch[0] != DESCRIPTOR_PRIMARY) {
        return Iso9660NotIso;
    }
    volume->blocks = little_endian(&scratch[DESCRIPTOR_BLOCKS]);
    for (uint32_t i = 0; i < DESCRIPTOR_LABEL_LENGTH; i++) {
        volume->label[i] = (char) scratch[DESCRIPTOR_LABEL + i];
        if (volume->label[i] != ' ') {
            length = i + 1U;
        }
    }
    volume->label[length] = '\0';
    volume->serial = serial_of(scratch);
    volume->primary = root_of(scratch, false);
    volume->root = volume->primary;
    for (uint32_t number = DESCRIPTORS_FIRST + 1U; number <= DESCRIPTORS_FIRST + DESCRIPTORS_MORE;
         number++) {
        if (!read(context, number, scratch)) {
            return Iso9660Failed;
        }
        if (!standard(scratch) || scratch[0] == DESCRIPTOR_TERMINATOR) {
            break;
        }
        if (scratch[0] == DESCRIPTOR_SUPPLEMENTARY && joliet(scratch)) {
            volume->root = root_of(scratch, true);
            break;
        }
    }

    return Iso9660Found;
}

/* An ISO 9660 name: up to its version, and without a dot that ends it. */
static void name_of_primary(const uint8_t *identifier, uint32_t length, char *name)
{
    uint32_t out = 0;

    for (uint32_t i = 0; i < length && identifier[i] != ';' && out + 1U < ISO9660_NAME_SIZE; i++) {
        name[out++] = (char) identifier[i];
    }
    if (out > 0 && name[out - 1U] == '.') {
        out--;
    }
    name[out] = '\0';
}

/* A Joliet name: UCS-2, big-endian, in the ANSI code page, up to its version. */
static void name_of_joliet(const uint8_t *identifier, uint32_t length, char *name)
{
    uint32_t out = 0;

    for (uint32_t i = 0; i + 1U < length && out + 1U < ISO9660_NAME_SIZE; i += 2U) {
        uint16_t character = (uint16_t) ((identifier[i] << 8) | identifier[i + 1U]);
        uint8_t byte = (uint8_t) character;

        if (character == ';') {
            break;
        }
        if (character >= 0x80U && !codepage_from_unicode(CODEPAGE_ANSI, character, &byte)) {
            byte = UNMAPPED_CHARACTER;
        }
        name[out++] = (char) byte;
    }
    if (out > 0 && name[out - 1U] == '.') {
        out--;
    }
    name[out] = '\0';
}

/* A recorded time as FAT keeps one; a year FAT cannot hold, its first or its last. */
static void stamp_of(const uint8_t *date, uint16_t *dos_date, uint16_t *dos_time)
{
    uint32_t year = 1900U + date[0];

    if (year < 1980U) {
        *dos_date = (uint16_t) ((1U << 5) | 1U);
        *dos_time = 0;
        return;
    }
    if (year > 2107U) {
        year = 2107U;
    }
    *dos_date = (uint16_t) (((year - 1980U) << 9) | ((date[1] & 0x0FU) << 5) | (date[2] & 0x1FU));
    *dos_time = (uint16_t) (((date[3] & 0x1FU) << 11) | ((date[4] & 0x3FU) << 5) |
                            ((date[5] / 2U) & 0x1FU));
}

static void copy_name(char *name, const char *text)
{
    uint32_t i = 0;

    for (; text[i] != '\0'; i++) {
        name[i] = text[i];
    }
    name[i] = '\0';
}

iso9660_result_t iso9660_next(iso9660_read_t read, void *context, uint8_t *scratch,
                              const Iso9660Directory *directory, uint32_t *offset,
                              Iso9660Entry *entry)
{
    while (*offset < directory->size) {
        uint32_t at = *offset % ISO9660_BLOCK_SIZE;

        if (!read(context, directory->extent + *offset / ISO9660_BLOCK_SIZE, scratch)) {
            return Iso9660Failed;
        }

        const uint8_t *record = &scratch[at];
        uint32_t length = record[0];

        /* A record never crosses a block: a zero length is the rest of the block left empty. */
        if (length == 0) {
            *offset += ISO9660_BLOCK_SIZE - at;
            continue;
        }
        if (length < RECORD_MINIMUM || at + length > ISO9660_BLOCK_SIZE ||
            RECORD_NAME + record[RECORD_NAME_LENGTH] > length) {
            return Iso9660Failed;
        }
        *offset += length;

        uint32_t flags = record[RECORD_FLAGS];
        uint32_t name_length = record[RECORD_NAME_LENGTH];

        if ((flags & FLAG_ASSOCIATED) != 0) {
            continue;
        }
        if (name_length == 1 && record[RECORD_NAME] <= 1) {
            copy_name(entry->name, record[RECORD_NAME] == 0 ? "." : "..");
        } else if (directory->joliet) {
            name_of_joliet(&record[RECORD_NAME], name_length, entry->name);
        } else {
            name_of_primary(&record[RECORD_NAME], name_length, entry->name);
        }
        entry->place.extent = little_endian(&record[RECORD_EXTENT]);
        entry->place.size = little_endian(&record[RECORD_SIZE]);
        entry->place.joliet = directory->joliet;
        entry->attributes = (flags & FLAG_DIRECTORY) != 0 ? ISO9660_ATTRIBUTE_DIRECTORY
                                                          : ISO9660_ATTRIBUTE_READ_ONLY;
        if ((flags & FLAG_HIDDEN) != 0) {
            entry->attributes |= ISO9660_ATTRIBUTE_HIDDEN;
        }
        stamp_of(&record[RECORD_DATE], &entry->dos_date, &entry->dos_time);

        return Iso9660Found;
    }

    return Iso9660None;
}

static bool dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* Whether @p name is the @p length characters of @p part, without case. */
static bool same_name(const char *part, uint32_t length, const char *name)
{
    for (uint32_t i = 0; i < length; i++) {
        if (name[i] == '\0' ||
            codepage_upper_1252((uint8_t) name[i]) != codepage_upper_1252((uint8_t) part[i])) {
            return false;
        }
    }

    return name[length] == '\0';
}

static iso9660_result_t find_in(iso9660_read_t read, void *context, uint8_t *scratch,
                                const Iso9660Directory *root, const char *path, Iso9660Entry *entry)
{
    Iso9660Directory here = *root;
    uint32_t offset = 0;
    iso9660_result_t result;

    while (*path == '\\') {
        path++;
    }
    /* The root: its own "." record says when it was recorded. */
    if (*path == '\0') {
        result = iso9660_next(read, context, scratch, root, &offset, entry);
        if (result == Iso9660Found) {
            entry->name[0] = '\0';
            entry->place = *root;
        }
        return result;
    }
    while (*path != '\0') {
        const char *end = path;
        bool found = false;

        while (*end != '\0' && *end != '\\') {
            end++;
        }
        offset = 0;
        while (!found) {
            result = iso9660_next(read, context, scratch, &here, &offset, entry);
            if (result != Iso9660Found) {
                return result;
            }
            found = !dots(entry->name) && same_name(path, (uint32_t) (end - path), entry->name);
        }
        while (*end == '\\') {
            end++;
        }
        if (*end != '\0') {
            if ((entry->attributes & ISO9660_ATTRIBUTE_DIRECTORY) == 0) {
                return Iso9660None;
            }
            here = entry->place;
        }
        path = end;
    }

    return Iso9660Found;
}

iso9660_result_t iso9660_find(iso9660_read_t read, void *context, uint8_t *scratch,
                              const Iso9660Volume *volume, const char *path, Iso9660Entry *entry)
{
    iso9660_result_t result = find_in(read, context, scratch, &volume->root, path, entry);

    if (result == Iso9660None && volume->root.joliet) {
        result = find_in(read, context, scratch, &volume->primary, path, entry);
    }

    return result;
}
