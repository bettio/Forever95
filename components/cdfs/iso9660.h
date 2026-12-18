/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ISO9660_H_
#define _ISO9660_H_

/*
 * A data CD's file system, ISO 9660, with Joliet's long names when the disc
 * has them (ADR-466): its volume, its directories' entries and the entry a
 * path names. Pure: the disc's blocks come through the caller's reader, one
 * block at a time into the caller's scratch block, so the CD server and the
 * host tests share it.
 */

#include <stdbool.h>
#include <stdint.h>

#define ISO9660_BLOCK_SIZE 2048U
/* A name, ANSI and ended by a NUL, as long as a Win32 path's part can be. */
#define ISO9660_NAME_SIZE 256U
/* The volume's label: ISO 9660's 32 characters and a NUL. */
#define ISO9660_LABEL_SIZE 33U

/* Win32's attributes, as an entry has them on a CD. */
#define ISO9660_ATTRIBUTE_READ_ONLY 0x01U
#define ISO9660_ATTRIBUTE_HIDDEN 0x02U
#define ISO9660_ATTRIBUTE_DIRECTORY 0x10U

/* One block of the disc into @p block, ISO9660_BLOCK_SIZE bytes; false when it cannot be read. */
typedef bool (*iso9660_read_t)(void *context, uint32_t number, uint8_t *block);

typedef enum
{
    Iso9660Found,
    /* A directory read to its end, or a path that names nothing. */
    Iso9660None,
    /* The disc holds no ISO 9660 volume. */
    Iso9660NotIso,
    /* A block could not be read, or the disc's records do not hold together. */
    Iso9660Failed
} iso9660_result_t;

/* A directory's blocks, and which tree it is of: Joliet's names, or ISO 9660's. */
typedef struct
{
    uint32_t extent;
    uint32_t size;
    bool joliet;
} Iso9660Directory;

typedef struct
{
    /* The volume's size in blocks, its label and its serial. */
    uint32_t blocks;
    char label[ISO9660_LABEL_SIZE];
    uint32_t serial;
    /* The tree names come from: Joliet's, when the disc has one, else ISO 9660's own. */
    Iso9660Directory root;
    /* ISO 9660's own tree, of 8.3 names. */
    Iso9660Directory primary;
} Iso9660Volume;

/*
 * An entry: its name, its blocks (a directory's, to be listed, in its own
 * tree), its attributes, and when it was recorded, as FAT keeps a time: the
 * wall clock the disc gives, to the even second.
 */
typedef struct
{
    char name[ISO9660_NAME_SIZE];
    Iso9660Directory place;
    uint32_t attributes;
    uint16_t dos_date;
    uint16_t dos_time;
} Iso9660Entry;

/*
 * The volume on a disc: its Primary Volume Descriptor at block 16, and the
 * Supplementary one of Joliet's after it when the disc has one, up to the
 * set's terminator.
 */
iso9660_result_t iso9660_mount(iso9660_read_t read, void *context, uint8_t *scratch,
                               Iso9660Volume *volume);

/*
 * The entry at @p *offset bytes into @p directory, and @p *offset moved past
 * it: "." and ".." as they are recorded, then the others. Iso9660None past
 * the last.
 */
iso9660_result_t iso9660_next(iso9660_read_t read, void *context, uint8_t *scratch,
                              const Iso9660Directory *directory, uint32_t *offset,
                              Iso9660Entry *entry);

/*
 * The entry @p path names, its parts separated by '\' and looked for
 * without case: the root for "" or "\", with no name. On a Joliet disc a
 * path its long names do not reach is looked for again by its 8.3 names.
 */
iso9660_result_t iso9660_find(iso9660_read_t read, void *context, uint8_t *scratch,
                              const Iso9660Volume *volume, const char *path, Iso9660Entry *entry);

#endif /* _ISO9660_H_ */
