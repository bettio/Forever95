/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "idlist.h"

#include "libk.h"
#include "sort.h"

#define KIND_ROOT 0x1FU
/* A drive's: its type is added. Control Panel's and Printers' share the range. */
#define KIND_DRIVE 0x20U
#define KIND_COMPUTER_ITEM 0x2EU
#define KIND_CLASS_MASK 0x70U
#define KIND_FOLDER 0x31U
#define KIND_FILE 0x32U
#define KIND_NAME 0x30U
/* The byte after a name item's kind, as every RecentDocs value holds it (98R kdb). */
#define NAME_ITEM_FLAG 0x81U
/* In an item's attributes: its name was in capitals, and is kept as it is shown (Q94PM). */
#define ITEM_NAME_SHOWN 0x8000U

static const uint8_t my_computer[16] = {0xE0, 0x4F, 0xD0, 0x20, 0xEA, 0x3A, 0x69, 0x10,
                                        0xA2, 0xD8, 0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};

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

/*
 * An item of kind @p kind at @p out: the fixed part, then the name and the
 * alias. A name in capitals with no other form beside it is kept as Explorer
 * shows it, and marked, for its path to have it back as it was.
 */
static uint32_t put_item(uint8_t kind, uint8_t flag, const IdListEntry *entry, uint8_t *out,
                         uint32_t capacity)
{
    char shown[260];
    const char *name = entry->name;
    uint32_t attributes = entry->attributes & 0xFFU;

    if (kind != KIND_NAME && entry->alias[0] == '\0' && is_short_capitals(name)) {
        idlist_shown_name(name, shown, sizeof(shown));
        name = shown;
        attributes |= ITEM_NAME_SHOWN;
    }

    uint32_t name_size = (uint32_t) strlen(name) + 1;
    uint32_t alias_size = (uint32_t) strlen(entry->alias) + 1;
    uint32_t size = IDLIST_ITEM_HEADER + name_size + alias_size;

    if (size > capacity || size > 0xFFFFU) {
        return 0;
    }
    memset(out, 0, IDLIST_ITEM_HEADER);
    put16(out, size);
    out[2] = kind;
    out[3] = flag;
    put32(out + 4, entry->size);
    put16(out + 8, entry->date);
    put16(out + 10, entry->time);
    put16(out + 12, attributes);
    memcpy(out + IDLIST_ITEM_HEADER, name, name_size);
    memcpy(out + IDLIST_ITEM_HEADER + name_size, entry->alias, alias_size);

    return size;
}

/* A character shifted this far has left the 8-bit result, so earlier ones cannot matter. */
#define CHECK_BITS 8U

/*
 * The two bytes that end a drive's item: 0x11 0xEE for " (C:)" in every list
 * measured (Q94PM, Q85SHL2, 98P2:54-115).
 */
static void name_check(const char *name, uint8_t check_out[2])
{
    /* Plain char may be signed, which would spoil characters from 0x80 up. */
    const uint8_t *text = (const uint8_t *) name;
    uint32_t length = 0U;
    uint32_t sum = 0U;

    while (text[length] != 0U) {
        sum += text[length];
        length++;
    }

    uint32_t mix = 0U;

    for (uint32_t shift = 0U; shift < CHECK_BITS && shift < length; shift++) {
        mix ^= (uint32_t) text[length - 1U - shift] << shift;
    }

    check_out[0] = (uint8_t) mix;
    check_out[1] = (uint8_t) sum;
}

void idlist_drive_item(char letter, uint32_t type, const char *shown,
                       uint8_t out[IDLIST_DRIVE_SIZE])
{
    memset(out, 0, IDLIST_DRIVE_SIZE);
    put16(out, IDLIST_DRIVE_SIZE);
    out[2] = (uint8_t) (KIND_DRIVE | type);
    out[3] = (uint8_t) capital(letter);
    out[4] = ':';
    out[5] = '\\';
    name_check(shown, out + IDLIST_DRIVE_SIZE - 2);
}

void idlist_root_items(const uint8_t drive[IDLIST_DRIVE_SIZE], uint8_t out[IDLIST_ROOT_SIZE])
{
    memset(out, 0, IDLIST_COMPUTER_SIZE);
    put16(out, IDLIST_COMPUTER_SIZE);
    out[2] = KIND_ROOT;
    memcpy(out + 4, my_computer, sizeof(my_computer));
    memcpy(out + IDLIST_COMPUTER_SIZE, drive, IDLIST_DRIVE_SIZE);
}

uint32_t idlist_entry_item(const IdListEntry *entry, uint8_t *out, uint32_t capacity)
{
    return put_item(entry->folder ? KIND_FOLDER : KIND_FILE, 0, entry, out, capacity);
}

uint32_t idlist_build(const uint8_t drive[IDLIST_DRIVE_SIZE], const IdListEntry *entries,
                      uint32_t count, uint8_t *out, uint32_t capacity)
{
    uint32_t at = IDLIST_ROOT_SIZE;

    if (capacity < at + IDLIST_TERMINATOR_SIZE) {
        return 0;
    }
    idlist_root_items(drive, out);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t size =
            idlist_entry_item(&entries[i], out + at, capacity - at - IDLIST_TERMINATOR_SIZE);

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
    const IdListEntry entry = {name, "", 0, 0, 0, 0, false};

    return put_item(KIND_NAME, NAME_ITEM_FLAG, &entry, out, capacity);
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

static bool is_entry(const uint8_t *item)
{
    return item[2] == KIND_FOLDER || item[2] == KIND_FILE;
}

static bool is_computer(const uint8_t *item)
{
    return item[2] == KIND_ROOT && get16(item) == IDLIST_COMPUTER_SIZE &&
           memcmp(item + 4, my_computer, sizeof(my_computer)) == 0;
}

static bool is_drive(const uint8_t *item)
{
    return get16(item) == IDLIST_DRIVE_SIZE && (item[2] & KIND_CLASS_MASK) == KIND_DRIVE &&
           item[2] != KIND_COMPUTER_ITEM;
}

bool idlist_on_desktop(const uint8_t *list)
{
    return get16(list) == 0 || is_entry(list);
}

idlist_place_t idlist_place(const uint8_t *list)
{
    if (get16(list) == 0) {
        return IdListDesktop;
    }
    if (!is_entry(list)) {
        if (!is_computer(list)) {
            return IdListOther;
        }
        list += get16(list);
        if (get16(list) == 0) {
            return IdListComputer;
        }
        if (!is_drive(list)) {
            return IdListOther;
        }
        list += get16(list);
        if (get16(list) == 0) {
            return IdListDrive;
        }
    }

    const uint8_t *last = list;

    for (; get16(list) != 0; list += get16(list)) {
        if (!is_entry(list)) {
            return IdListOther;
        }
        last = list;
    }

    return last[2] == KIND_FOLDER ? IdListFolder : IdListFile;
}

bool idlist_read_entry(const uint8_t *item, IdListEntry *entry_out)
{
    uint32_t size = get16(item);
    uint32_t names[2] = {IDLIST_ITEM_HEADER, 0};
    uint32_t at = IDLIST_ITEM_HEADER;

    if (size <= IDLIST_ITEM_HEADER || !is_entry(item)) {
        return false;
    }
    for (uint32_t name = 0; name < 2; name++) {
        names[name] = at;
        while (at < size && item[at] != 0) {
            at++;
        }
        if (at == size) {
            return false;
        }
        at++;
    }
    *entry_out = (IdListEntry) {
        .name = (const char *) item + names[0],
        .alias = (const char *) item + names[1],
        .size = get16(item + 4) | get16(item + 6) << 16,
        .date = (uint16_t) get16(item + 8),
        .time = (uint16_t) get16(item + 10),
        .attributes = get16(item + 12) & ~ITEM_NAME_SHOWN,
        .folder = item[2] == KIND_FOLDER,
    };

    return true;
}

static bool read_name(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    memcpy(out, (const char *) context + offset, count);

    return true;
}

/* As lstrcmpiA orders them. */
static int32_t compare_names(const char *first, const char *second)
{
    const SortText texts[2] = {{read_name, (void *) (uintptr_t) first, (uint32_t) strlen(first)},
                               {read_name, (void *) (uintptr_t) second, (uint32_t) strlen(second)}};
    sort_result_t result = sort_compare(&texts[0], &texts[1], SORT_IGNORE_CASE);

    return result == SortLess ? -1 : result == SortGreater ? 1 : 0;
}

static int32_t compare_numbers(uint32_t first, uint32_t second)
{
    return first < second ? -1 : first > second ? 1 : 0;
}

/* Which kind of item comes first: My Computer, the desktop's others, a drive, a file or folder. */
static uint32_t rank_of(const uint8_t *item)
{
    return is_computer(item) ? 0U : is_drive(item) ? 2U : is_entry(item) ? 3U : 1U;
}

static int32_t compare_items(const uint8_t *first, const uint8_t *second, uint32_t by)
{
    IdListEntry one;
    IdListEntry other;
    int32_t order = compare_numbers(rank_of(first), rank_of(second));

    if (order != 0) {
        return order;
    }
    if (is_drive(first)) {
        order = compare_numbers(first[3], second[3]);
        if (order == 0) {
            order = compare_numbers(get16(first + IDLIST_DRIVE_SIZE - 2),
                                    get16(second + IDLIST_DRIVE_SIZE - 2));
        }
        return order != 0 ? order : compare_numbers(first[2], second[2]);
    }
    if (!idlist_read_entry(first, &one) || !idlist_read_entry(second, &other)) {
        order = compare_numbers(get16(first), get16(second));
        return order != 0 ? order : memcmp(first, second, get16(first));
    }
    if (one.folder != other.folder) {
        return one.folder ? -1 : 1;
    }
    if (by == IDLIST_BY_SIZE) {
        order = compare_numbers(one.size, other.size);
    } else if (by == IDLIST_BY_DATE) {
        /* The newest first. */
        order = compare_numbers((uint32_t) other.date << 16 | other.time,
                                (uint32_t) one.date << 16 | one.time);
    }

    return order != 0 ? order : compare_names(one.name, other.name);
}

int32_t idlist_compare(const uint8_t *first, const uint8_t *second, uint32_t by)
{
    while (get16(first) != 0 && get16(second) != 0) {
        int32_t order = compare_items(first, second, by);

        if (order != 0 || by != IDLIST_BY_NAME) {
            return order;
        }
        first += get16(first);
        second += get16(second);
    }

    return compare_numbers(get16(first) != 0, get16(second) != 0);
}

/* A file's or a folder's name at the end of the path at @p out. */
static bool append_entry(char *out, size_t size, size_t *length, const uint8_t *item,
                         uint32_t item_size)
{
    char name[260];

    if (!is_entry(item) || !idlist_item_name(item, item_size, name, sizeof(name))) {
        return false;
    }
    /* "W95t", marked, names C:\W95T (98F:56-74). */
    if ((get16(item + 12) & ITEM_NAME_SHOWN) != 0) {
        for (char *at = name; *at != '\0'; at++) {
            *at = capital(*at);
        }
    }

    return (out[*length - 1] == '\\' || append(out, size, length, "\\", 1)) &&
           append(out, size, length, name, strlen(name));
}

bool idlist_path(const uint8_t *list, uint32_t list_size, const char *desktop, char *out,
                 size_t size)
{
    size_t length = 0;

    if (idlist_size(list, list_size, NULL) == 0 || size == 0) {
        return false;
    }
    out[0] = '\0';
    if (idlist_on_desktop(list)) {
        if (desktop == NULL || desktop[0] == '\0' ||
            !append(out, size, &length, desktop, strlen(desktop))) {
            return false;
        }
    } else {
        const uint8_t *drive = list + IDLIST_COMPUTER_SIZE;

        if (!is_computer(list) || !is_drive(drive) ||
            !append(out, size, &length, (const char *) drive + 3, 3)) {
            return false;
        }
        list = drive + get16(drive);
    }
    while (get16(list) != 0) {
        if (!append_entry(out, size, &length, list, get16(list))) {
            return false;
        }
        list += get16(list);
    }

    return true;
}
