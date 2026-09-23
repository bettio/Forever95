/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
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

uint32_t profile_keys(const Profile *profile, const char *section, char *out, uint32_t size)
{
    uint32_t written = 0;

    if (size == 0) {
        return 0;
    }

    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        const ProfileEntry *entry = &profile->entries[index];

        if (!entry->used || !same_name(entry->section, section)) {
            continue;
        }

        uint32_t length = (uint32_t) strlen(entry->key);

        if (written + length + 1 > size - 1) {
            break;
        }

        memcpy(out + written, entry->key, length + 1);
        written += length + 1;
    }

    out[written] = '\0';

    return written;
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
    int32_t value = 0;

    while (text[index] == ' ' || text[index] == '\t') {
        index++;
    }
    if (text[index] == '-') {
        negative = true;
        index++;
    }
    while (text[index] >= '0' && text[index] <= '9') {
        value = value * 10 + (text[index] - '0');
        index++;
    }

    return negative ? -value : value;
}
