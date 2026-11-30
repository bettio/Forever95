/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "idlist.h"

#include "libk.h"

#define KIND_ROOT 0x1FU
#define KIND_DRIVE 0x23U
#define KIND_FOLDER 0x31U
#define KIND_FILE 0x32U
#define KIND_NAME 0x30U
/* The byte after a name item's kind, as every RecentDocs value holds it (98R kdb). */
#define NAME_ITEM_FLAG 0x81U
/* An item's attributes word: the entry's attributes with this bit (Q94PM, 85:89-96). */
#define ITEM_ATTRIBUTES_BIT 0x8000U

static const uint8_t my_computer[16] = {0xE0, 0x4F, 0xD0, 0x20, 0xEA, 0x3A, 0x69, 0x10,
                                        0xA2, 0xD8, 0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};

/*
 * What a drive's item ends with in every list measured (Q94PM's two links,
 * Q85SHL2's four): not understood, so written as it was.
 */
static const uint8_t drive_tail[2] = {0x11, 0xEE};

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static uint32_t get16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static bool is_small(char c)
{
    return c >= 'a' && c <= 'z';
}

static bool is_capital(char c)
{
    return c >= 'A' && c <= 'Z';
}

static char small(char c)
{
    return is_capital(c) ? (char) (c - 'A' + 'a') : c;
}

static char capital(char c)
{
    return is_small(c) ? (char) (c - 'a' + 'A') : c;
}

/* Up to eight characters, then a dot and up to three, with no other dot and no small letter. */
static bool is_short_capitals(const char *name)
{
    size_t base = 0;
    size_t extension = 0;
    bool dotted = false;

    for (const char *c = name; *c != '\0'; c++) {
        if (is_small(*c)) {
            return false;
        }
        if (*c == '.') {
            if (dotted) {
                return false;
            }
            dotted = true;
        } else if (dotted) {
            extension++;
        } else {
            base++;
        }
    }

    return base >= 1 && base <= 8 && extension <= 3;
}

void idlist_shown_name(const char *name, char *out, size_t size)
{
    size_t length = strlen(name);
    bool fold = is_short_capitals(name);

    if (size == 0) {
        return;
    }
    if (length + 1 > size) {
        length = size - 1;
    }
    for (size_t i = 0; i < length; i++) {
        out[i] = !fold ? name[i] : i == 0 ? capital(name[i]) : small(name[i]);
    }
    out[length] = '\0';
}

/* An item of kind @p kind at @p out: the fixed part, then the name and the alias. */
static uint32_t put_item(uint8_t kind, uint8_t flag, const IdListEntry *entry, const char *name,
                         uint8_t *out, uint32_t capacity)
{
    const char *alias = entry != NULL ? entry->alias : "";
    uint32_t name_size = (uint32_t) strlen(name) + 1;
    uint32_t alias_size = (uint32_t) strlen(alias) + 1;
    uint32_t size = IDLIST_ITEM_HEADER + name_size + alias_size;

    if (size > capacity || size > 0xFFFFU) {
        return 0;
    }
    memset(out, 0, IDLIST_ITEM_HEADER);
    put16(out, size);
    out[2] = kind;
    out[3] = flag;
    if (entry != NULL) {
        put32(out + 4, entry->size);
        put16(out + 8, entry->date);
        put16(out + 10, entry->time);
        put16(out + 12, ITEM_ATTRIBUTES_BIT | (entry->attributes & 0xFFU));
    }
    memcpy(out + IDLIST_ITEM_HEADER, name, name_size);
    memcpy(out + IDLIST_ITEM_HEADER + name_size, alias, alias_size);

    return size;
}

uint32_t idlist_build(char drive, const IdListEntry *entries, uint32_t count, idlist_names_t names,
                      uint8_t *out, uint32_t capacity)
{
    uint32_t at = IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE;

    if (capacity < at + IDLIST_TERMINATOR_SIZE) {
        return 0;
    }
    memset(out, 0, at);
    put16(out, IDLIST_COMPUTER_SIZE);
    out[2] = KIND_ROOT;
    memcpy(out + 4, my_computer, sizeof(my_computer));

    uint8_t *drive_item = out + IDLIST_COMPUTER_SIZE;

    put16(drive_item, IDLIST_DRIVE_SIZE);
    drive_item[2] = KIND_DRIVE;
    drive_item[3] = (uint8_t) capital(drive);
    drive_item[4] = ':';
    drive_item[5] = '\\';
    memcpy(drive_item + IDLIST_DRIVE_SIZE - sizeof(drive_tail), drive_tail, sizeof(drive_tail));

    for (uint32_t i = 0; i < count; i++) {
        char shown[260];
        const char *name = entries[i].name;

        if (names == IdListNamesShown && entries[i].alias[0] == '\0') {
            idlist_shown_name(name, shown, sizeof(shown));
            name = shown;
        }

        uint32_t size = put_item(entries[i].folder ? KIND_FOLDER : KIND_FILE, 0, &entries[i], name,
                                 out + at, capacity - at - IDLIST_TERMINATOR_SIZE);

        if (size == 0) {
            return 0;
        }
        at += size;
    }
    put16(out + at, 0);

    return at + IDLIST_TERMINATOR_SIZE;
}

uint32_t idlist_name_item(const char *name, uint8_t *out, uint32_t capacity)
{
    return put_item(KIND_NAME, NAME_ITEM_FLAG, NULL, name, out, capacity);
}

uint32_t idlist_size(const uint8_t *list, uint32_t capacity, uint32_t *items_out)
{
    uint32_t at = 0;
    uint32_t items = 0;

    while (at + IDLIST_TERMINATOR_SIZE <= capacity) {
        uint32_t size = get16(list + at);

        if (size == 0) {
            if (items_out != NULL) {
                *items_out = items;
            }
            return at + IDLIST_TERMINATOR_SIZE;
        }
        if (size < IDLIST_TERMINATOR_SIZE + 1 || size > capacity - at) {
            return 0;
        }
        at += size;
        items++;
    }

    return 0;
}

bool idlist_item_name(const uint8_t *item, uint32_t item_size, char *out, size_t size)
{
    size_t length = 0;

    if (item_size <= IDLIST_ITEM_HEADER || size == 0) {
        return false;
    }
    while (IDLIST_ITEM_HEADER + length < item_size && item[IDLIST_ITEM_HEADER + length] != 0) {
        length++;
    }
    if (IDLIST_ITEM_HEADER + length >= item_size || length + 1 > size) {
        return false;
    }
    memcpy(out, item + IDLIST_ITEM_HEADER, length);
    out[length] = '\0';

    return true;
}

/* @p text appended to the path at @p out, which holds @p length bytes. */
static bool append(char *out, size_t size, size_t *length, const char *text, size_t count)
{
    if (*length + count + 1 > size) {
        return false;
    }
    memcpy(out + *length, text, count);
    *length += count;
    out[*length] = '\0';

    return true;
}

bool idlist_path(const uint8_t *list, uint32_t list_size, char *out, size_t size)
{
    uint32_t at = 0;
    size_t length = 0;
    uint32_t index = 0;

    if (idlist_size(list, list_size, NULL) == 0 || size == 0) {
        return false;
    }
    out[0] = '\0';
    for (;; index++) {
        uint32_t item_size = get16(list + at);
        const uint8_t *item = list + at;

        if (item_size == 0) {
            break;
        }
        if (index == 0) {
            if (item[2] != KIND_ROOT || item_size != IDLIST_COMPUTER_SIZE ||
                memcmp(item + 4, my_computer, sizeof(my_computer)) != 0) {
                return false;
            }
        } else if (index == 1) {
            if (item[2] != KIND_DRIVE || item_size < 6 ||
                !append(out, size, &length, (const char *) item + 3, 3)) {
                return false;
            }
        } else {
            char name[260];
            size_t name_length = 0;

            if ((item[2] != KIND_FOLDER && item[2] != KIND_FILE) ||
                !idlist_item_name(item, item_size, name, sizeof(name))) {
                return false;
            }
            name_length = strlen(name);
            /*
             * A name with no alias after it is an 8.3 entry's, kept in capitals
             * whatever the item shows (98F:56-74: "W95t" names C:\W95T).
             */
            if (IDLIST_ITEM_HEADER + name_length + 1 < item_size &&
                item[IDLIST_ITEM_HEADER + name_length + 1] == 0) {
                for (size_t i = 0; i < name_length; i++) {
                    name[i] = capital(name[i]);
                }
            }
            if ((index > 2 && !append(out, size, &length, "\\", 1)) ||
                !append(out, size, &length, name, name_length)) {
                return false;
            }
        }
        at += item_size;
    }

    return index >= 2;
}
