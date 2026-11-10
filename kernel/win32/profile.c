/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993 Miguel de Icaza (functions marked "From Wine")
 * Copyright 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "profile.h"

#include "libk.h"

static char fold(char character)
{
    return character >= 'a' && character <= 'z' ? (char) (character - 'a' + 'A') : character;
}

static bool same_name(const char *left, const char *right)
{
    for (size_t index = 0;; index++) {
        if (fold(left[index]) != fold(right[index])) {
            return false;
        }
        if (left[index] == '\0') {
            return true;
        }
    }
}

static ProfileEntry *find(Profile *profile, const char *section, const char *key)
{
    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        ProfileEntry *entry = &profile->entries[index];

        if (entry->used && same_name(entry->section, section) && same_name(entry->key, key)) {
            return entry;
        }
    }

    return NULL;
}

void profile_init(Profile *profile)
{
    memset(profile, 0, sizeof(*profile));
}

const char *profile_get(const Profile *profile, const char *section, const char *key)
{
    const ProfileEntry *entry = find((Profile *) profile, section, key);

    return entry != NULL ? entry->value : NULL;
}

bool profile_set(Profile *profile, const char *section, const char *key, const char *value)
{
    size_t length = strlen(value);

    while (length > 0 && value[length - 1] == ' ') {
        length--;
    }

    if (strlen(section) >= PROFILE_NAME_SIZE || strlen(key) >= PROFILE_NAME_SIZE ||
        length >= PROFILE_VALUE_SIZE) {
        return false;
    }

    ProfileEntry *entry = find(profile, section, key);

    for (uint32_t index = 0; entry == NULL && index < PROFILE_ENTRIES; index++) {
        if (!profile->entries[index].used) {
            entry = &profile->entries[index];
            entry->used = true;
            memcpy(entry->section, section, strlen(section) + 1);
            memcpy(entry->key, key, strlen(key) + 1);
        }
    }

    if (entry == NULL) {
        return false;
    }

    memcpy(entry->value, value, length);
    entry->value[length] = '\0';

    return true;
}

void profile_delete_key(Profile *profile, const char *section, const char *key)
{
    ProfileEntry *entry = find(profile, section, key);

    if (entry != NULL) {
        memset(entry, 0, sizeof(*entry));
    }
}

void profile_delete_section(Profile *profile, const char *section)
{
    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        ProfileEntry *entry = &profile->entries[index];

        if (entry->used && same_name(entry->section, section)) {
            memset(entry, 0, sizeof(*entry));
        }
    }
}

/* A list of names as the profile calls write it, before it is cut to the caller's buffer. */
static char list[PROFILE_ENTRIES * PROFILE_NAME_SIZE];

/*
 * A list that fits is written whole with one more NUL. One that does not is
 * cut three bytes short of the buffer, mid-name if need be, and closed with
 * two NULs, the answer then being the buffer less two: Q18RES's WIN.INI key
 * list in a 4-byte buffer and Q53GAME's private ones in 12 and 8 bytes all
 * end that way.
 */
static uint32_t finish_list(uint32_t length, char *out, uint32_t size)
{
    if (size == 0) {
        return 0;
    }
    if (length + 1 <= size) {
        memcpy(out, list, length);
        out[length] = '\0';
        return length;
    }
    if (size < 3) {
        out[0] = '\0';
        if (size == 2) {
            out[1] = '\0';
        }
        return 0;
    }
    memcpy(out, list, size - 3);
    out[size - 3] = '\0';
    out[size - 2] = '\0';

    return size - 2;
}

static uint32_t add_name(uint32_t length, const char *name)
{
    uint32_t name_length = (uint32_t) strlen(name);

    memcpy(list + length, name, name_length + 1);

    return length + name_length + 1;
}

uint32_t profile_keys(const Profile *profile, const char *section, char *out, uint32_t size)
{
    uint32_t length = 0;

    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        const ProfileEntry *entry = &profile->entries[index];

        if (entry->used && same_name(entry->section, section)) {
            length = add_name(length, entry->key);
        }
    }

    return finish_list(length, out, size);
}

bool profile_has_section(const Profile *profile, const char *section)
{
    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        const ProfileEntry *entry = &profile->entries[index];

        if (entry->used && same_name(entry->section, section)) {
            return true;
        }
    }

    return false;
}

uint32_t profile_sections(const Profile *profile, char *out, uint32_t size)
{
    uint32_t length = 0;

    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        const ProfileEntry *entry = &profile->entries[index];
        bool earlier = false;

        if (!entry->used) {
            continue;
        }
        for (uint32_t before = 0; before < index && !earlier; before++) {
            earlier = profile->entries[before].used &&
                      same_name(profile->entries[before].section, entry->section);
        }
        if (!earlier) {
            length = add_name(length, entry->section);
        }
    }

    return finish_list(length, out, size);
}

uint32_t profile_copy(const char *text, char *out, uint32_t size)
{
    if (size == 0) {
        return 0;
    }

    uint32_t length = (uint32_t) strlen(text);

    if (length > size - 1) {
        length = size - 1;
    }

    memcpy(out, text, length);
    out[length] = '\0';

    return length;
}

int32_t profile_int(const char *text)
{
    size_t index = 0;
    bool negative = false;
    uint32_t value = 0;

    while (text[index] == ' ' || text[index] == '\t') {
        index++;
    }
    if (text[index] == '-') {
        negative = true;
        index++;
    }
    if (text[index] == '0' && (text[index + 1] == 'x' || text[index + 1] == 'X')) {
        for (index += 2;; index++) {
            char c = text[index];

            if (c >= '0' && c <= '9') {
                value = value * 16U + (uint32_t) (c - '0');
            } else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'f') {
                value = value * 16U + (uint32_t) ((c | 0x20) - 'a' + 10);
            } else {
                break;
            }
        }
    } else {
        while (text[index] >= '0' && text[index] <= '9') {
            value = value * 10U + (uint32_t) (text[index] - '0');
            index++;
        }
    }

    return (int32_t) (negative ? 0U - value : value);
}

uint32_t profile_unquote(char *text, uint32_t length)
{
    if (length >= 2 && (text[0] == '"' || text[0] == '\'') && text[length - 1] == text[0]) {
        memmove(text, text + 1, length - 2);
        length -= 2;
        text[length] = '\0';
    }

    return length;
}

static bool is_blank(uint8_t byte)
{
    return byte == ' ' || byte == '\t';
}

/* Copies bytes [first, end) without their outer blanks, if they fit. */
/* From Wine's profile_trim_spaces (kernel32/profile.c), changed November 2026. */
static bool copy_trimmed(const uint8_t *bytes, uint32_t first, uint32_t end, char *out,
                         uint32_t size)
{
    while (first < end && is_blank(bytes[first])) {
        first++;
    }
    while (end > first && is_blank(bytes[end - 1])) {
        end--;
    }
    if (end - first >= size) {
        return false;
    }
    memcpy(out, bytes + first, end - first);
    out[end - first] = '\0';

    return true;
}

/* From Wine's PROFILE_Load (kernel32/profile.c), changed November 2026. */
uint32_t profile_parse(Profile *profile, const uint8_t *bytes, uint32_t length)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    char value[PROFILE_VALUE_SIZE];
    bool in_section = false;
    uint32_t added = 0;
    uint32_t start = 0;

    while (start < length) {
        uint32_t end = start;

        while (end < length && bytes[end] != '\r' && bytes[end] != '\n') {
            end++;
        }

        uint32_t first = start;

        while (first < end && is_blank(bytes[first])) {
            first++;
        }
        if (first < end && bytes[first] == '[') {
            uint32_t close = first + 1;

            while (close < end && bytes[close] != ']') {
                close++;
            }
            in_section = copy_trimmed(bytes, first + 1, close, section, sizeof(section));
        } else if (first < end && bytes[first] != ';' && in_section) {
            uint32_t equals = first;

            while (equals < end && bytes[equals] != '=') {
                equals++;
            }
            if (equals < end && copy_trimmed(bytes, first, equals, key, sizeof(key)) &&
                key[0] != '\0' && copy_trimmed(bytes, equals + 1, end, value, sizeof(value)) &&
                profile_get(profile, section, key) == NULL &&
                profile_set(profile, section, key, value)) {
                added++;
            }
        }
        start = end + 1;
    }

    return added;
}
