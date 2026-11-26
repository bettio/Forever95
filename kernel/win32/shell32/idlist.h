/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _IDLIST_H_
#define _IDLIST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * Item ID lists of the file system, as Windows 95's shell makes them: My
 * Computer's item, the drive's, then an item for each folder and the file,
 * and two zero bytes. Run 10's Q94PM and run 9's Q85SHL2 read them in
 * shortcuts and in SHGetSpecialFolderLocation's answers.
 */

/* My Computer's 20 bytes, the drive's 25, and the terminator. */
#define IDLIST_COMPUTER_SIZE 20U
#define IDLIST_DRIVE_SIZE 25U
#define IDLIST_TERMINATOR_SIZE 2U
/* An item's fixed part: its size, kind, a zero, the size, DOS date and time, attributes. */
#define IDLIST_ITEM_HEADER 14U

/* What a folder's or a file's item says: what a search found for it. */
typedef struct
{
    /* The long name, and the alias, empty when the long name is the entry's only one. */
    const char *name;
    const char *alias;
    uint32_t size;
    uint16_t date;
    uint16_t time;
    uint32_t attributes;
    bool folder;
} IdListEntry;

/* How an item spells a name that is the entry's only one. */
typedef enum
{
    /* As the search found it: SHGetSpecialFolderLocation's "WINDOWS" (85:576). */
    IdListNamesFound,
    /* As Explorer shows it, first letter capital: a shortcut's "Windows" (Q94PM). */
    IdListNamesShown
} idlist_names_t;

/**
 * @brief An 8.3 name as Explorer shows it: its first letter capital, the rest small
 *
 * A name with a small letter in it, or longer than 8.3, is shown as it is.
 *
 * @param out @p size bytes, at least strlen(name) + 1
 */
void idlist_shown_name(const char *name, char *out, size_t size);

/**
 * @brief The list for a path on drive @p drive, through @p entries, its folders and its end
 *
 * @return the list's size with its terminator, or 0 when it does not fit @p capacity
 */
uint32_t idlist_build(char drive, const IdListEntry *entries, uint32_t count, idlist_names_t names,
                      uint8_t *out, uint32_t capacity);

/**
 * @brief An item made from a name alone: kind 0x30, no size, date or attributes
 *
 * What RecentDocs' values hold after the document's name, naming its shortcut
 * (Q98SHL4 kdb, 85:58-77). No terminator follows.
 *
 * @return the item's size, or 0 when it does not fit @p capacity
 */
uint32_t idlist_name_item(const char *name, uint8_t *out, uint32_t capacity);

/**
 * @brief How long a list is, its terminator included, read no further than @p capacity
 *
 * @param[out] items_out How many items it holds, if not NULL
 * @return 0 when no terminator comes within @p capacity
 */
uint32_t idlist_size(const uint8_t *list, uint32_t capacity, uint32_t *items_out);

/**
 * @brief The file-system path a list names: its drive, then each item's long name
 *
 * @return false for a list that is not My Computer, a drive and file-system
 *         items, or a path longer than @p size
 */
bool idlist_path(const uint8_t *list, uint32_t list_size, char *out, size_t size);

/**
 * @brief The name an item made by idlist_name_item or idlist_build carries
 *
 * @return false for an item too short to hold one
 */
bool idlist_item_name(const uint8_t *item, uint32_t item_size, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* _IDLIST_H_ */
