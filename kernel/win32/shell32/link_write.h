/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LINK_WRITE_H_
#define _LINK_WRITE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * A shortcut, a .LNK file, as Windows 95's shell writes one (ADR-221): the
 * header with the target's attributes, times and size; its item ID list;
 * LinkInfo with the fixed disk's volume and the local path as it was given;
 * a description when there is one; the path relative to the link's own
 * folder; the working directory; the arguments and an icon location when
 * there are; the show command and the hot key. tools/shell_link.py writes the disks'
 * links by the same rules, and both are held to Q94PM's and Q85SHL2's bytes.
 */

#define LINK_HEADER_SIZE 0x4CU

/* What a link says. Times are FILETIMEs, low word first. */
typedef struct
{
    /* The target's full path as it was given. */
    const char *target;
    const uint8_t *id_list;
    uint32_t id_list_size;
    /* The folder the link is made in, which the relative path starts from. */
    const char *link_folder;
    /* NULL for none: what IShellLinkA's SetDescription gave (ADR-289). */
    const char *description;
    /*
     * NULL for none: an installer's IShellLinkA given an empty one (a game's
     * installer's uninstall link on Windows 95 holds none).
     */
    const char *working_directory;
    /* The target's arguments, NULL for none (PROGMAN's AddItem, 98P2:30-45). */
    const char *arguments;
    /* NULL for none. */
    const char *icon_location;
    int32_t icon_index;
    uint32_t show;
    /* HOTKEYF_ flags over the virtual key, as AddItem's 1601 is 0x0641; 0 for none. */
    uint16_t hot_key;
    uint32_t attributes;
    uint32_t created[2];
    uint32_t accessed[2];
    uint32_t written[2];
    uint32_t size;
    uint32_t serial;
    /*
     * LinkInfo's offset to a network part, which a local path does not have:
     * Windows 95 leaves there what it found (Q94PM: 0x18000073 and 0).
     */
    uint32_t unused;
} LinkSpec;

/**
 * @brief @p target as reached from @p folder: ".." up to their common part, then down
 *
 * The names are compared without regard to case; the target's are kept as given.
 *
 * @return false when the result does not fit @p size
 */
bool link_relative_path(const char *folder, const char *target, char *out, size_t size);

/**
 * @brief The link's bytes
 *
 * @return how many, or 0 when they do not fit @p capacity
 */
uint32_t link_write(const LinkSpec *spec, uint8_t *out, uint32_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* _LINK_WRITE_H_ */
