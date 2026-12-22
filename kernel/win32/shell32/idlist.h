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
#define IDLIST_ROOT_SIZE (IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE)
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

/**
 * @brief An 8.3 name as Explorer shows it: its first letter capital, the rest small
 *
 * A name with a small letter in it, or longer than 8.3, is shown as it is.
 *
 * @param out @p size bytes, at least strlen(name) + 1
 */
void idlist_shown_name(const char *name, char *out, size_t size);

/**
 * @brief A drive's item: 0x20 with its type, its root, and at its end a check
 *        of its name, so that a drive with another disc in is another item
 *
 * @param type As GetDriveTypeA answers it: 1 for a drive that is not there
 * @param shown The drive's name as Explorer shows it, " (C:)"
 */
void idlist_drive_item(char letter, uint32_t type, const char *shown,
                       uint8_t out[IDLIST_DRIVE_SIZE]);

/**
 * @brief What every path's list begins with: My Computer's item, then @p drive, the drive's
 */
void idlist_root_items(const uint8_t drive[IDLIST_DRIVE_SIZE], uint8_t out[IDLIST_ROOT_SIZE]);

/**
 * @brief A folder's or a file's item, with no terminator after it
 *
 * A name in capitals that is its entry's only one is kept as Explorer shows
 * it, with a bit in the item's attributes that says so; any other as it is,
 * its alias after it (Q94PM; 98P2:82-103; BRX:112-163).
 *
 * @return the item's size, or 0 when it does not fit @p capacity
 */
uint32_t idlist_entry_item(const IdListEntry *entry, uint8_t *out, uint32_t capacity);

/**
 * @brief The list for a path under @p drive, a drive's item, through
 *        @p entries, its folders and its end
 *
 * @return the list's size with its terminator, or 0 when it does not fit @p capacity
 */
uint32_t idlist_build(const uint8_t drive[IDLIST_DRIVE_SIZE], const IdListEntry *entries,
                      uint32_t count, uint8_t *out, uint32_t capacity);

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
 * @brief Whether a list begins on the desktop, with nothing or with a file or
 *        a folder that lies there
 */
bool idlist_on_desktop(const uint8_t *list);

/**
 * @brief The file-system path a list names: its drive, then each item's long
 *        name, back in capitals where the item says it was
 *
 * @param desktop The folder of a list that begins on the desktop, or NULL to
 *                take none
 * @return false for a list of anything but file-system items after My
 *         Computer and a drive, or a path longer than @p size
 */
bool idlist_path(const uint8_t *list, uint32_t list_size, const char *desktop, char *out,
                 size_t size);

/* What a list names, read from the desktop. */
typedef enum
{
    IdListDesktop,
    IdListComputer,
    IdListDrive,
    IdListFolder,
    IdListFile,
    /* Anything else: the Recycle Bin, the network, a list no path has. */
    IdListOther
} idlist_place_t;

idlist_place_t idlist_place(const uint8_t *list);

/**
 * @brief What a file's or a folder's item says, its names those in the item
 *
 * @param item Of a list idlist_size has read through
 * @return false for any other item, and for one without both its names
 */
bool idlist_read_entry(const uint8_t *item, IdListEntry *entry_out);

/* What CompareIDs orders a folder's files and folders by; any other number is by name alone. */
#define IDLIST_BY_NAME 0U
#define IDLIST_BY_SIZE 1U
#define IDLIST_BY_TYPE 2U
#define IDLIST_BY_DATE 3U

/**
 * @brief Which of two lists comes first in a folder: folders before files, each
 *        by what is asked, then by name
 *
 * By name, two lists that begin alike go by what follows, the one that ends
 * first the first. The type is the caller's to compare: here it is by name.
 *
 * @return Below 0 when @p first does, 0 when they are alike, else above 0
 */
int32_t idlist_compare(const uint8_t *first, const uint8_t *second, uint32_t by);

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
