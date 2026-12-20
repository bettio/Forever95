/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "link_write.h"

#include "libk.h"

#define HAS_ID_LIST 0x01U
#define HAS_LINK_INFO 0x02U
#define HAS_NAME 0x04U
#define HAS_RELATIVE_PATH 0x08U
#define HAS_WORKING_DIR 0x10U
#define HAS_ARGUMENTS 0x20U
#define HAS_ICON_LOCATION 0x40U

/* LinkInfo's fixed part, and its volume: a fixed disk with no label. */
#define INFO_HEADER 0x1CU
#define VOLUME_SIZE 0x11U
#define DRIVE_FIXED 3U
#define VOLUME_LABEL_AT 0x10U
#define INFO_LOCAL 1U

static const uint8_t link_clsid[16] = {0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                       0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};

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

static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

/* The length of the name starting at @p name, up to a backslash or the end. */
static size_t name_length(const char *name)
{
    size_t length = 0;

    while (name[length] != '\0' && name[length] != '\\') {
        length++;
    }

    return length;
}

static bool same_name(const char *a, size_t a_length, const char *b, size_t b_length)
{
    if (a_length != b_length) {
        return false;
    }
    for (size_t i = 0; i < a_length; i++) {
        if (capital(a[i]) != capital(b[i])) {
            return false;
        }
    }

    return true;
}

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

bool link_relative_path(const char *folder, const char *target, char *out, size_t size)
{
    size_t folder_end = strlen(folder);
    size_t length = 0;
    const char *f = folder;
    const char *t = target;

    if (size == 0) {
        return false;
    }
    out[0] = '\0';
    while (folder_end > 0 && folder[folder_end - 1] == '\\') {
        folder_end--;
    }

    /* The common names, never the target's last. */
    for (;;) {
        size_t f_length = name_length(f);
        size_t t_length = name_length(t);

        if (f >= folder + folder_end || t[t_length] != '\\' ||
            !same_name(f, f_length, t, t_length)) {
            break;
        }
        f += f_length + (f[f_length] == '\\' ? 1 : 0);
        t += t_length + 1;
    }
    while (f < folder + folder_end) {
        size_t f_length = name_length(f);

        if (!append(out, size, &length, "..\\", 3)) {
            return false;
        }
        f += f_length + (f[f_length] == '\\' ? 1 : 0);
    }

    return append(out, size, &length, t, strlen(t));
}

/* A counted string: its length in a word, then its bytes. */
static uint32_t put_counted(const char *text, uint8_t *out, uint32_t at, uint32_t capacity)
{
    uint32_t length = (uint32_t) strlen(text);

    if (at + 2 + length > capacity) {
        return 0;
    }
    put16(out + at, length);
    memcpy(out + at + 2, text, length);

    return at + 2 + length;
}

uint32_t link_write(const LinkSpec *spec, uint8_t *out, uint32_t capacity)
{
    char relative[260];
    uint32_t flags = HAS_ID_LIST | HAS_LINK_INFO | HAS_RELATIVE_PATH;
    uint32_t path_size = (uint32_t) strlen(spec->target) + 1;
    uint32_t info_size = INFO_HEADER + VOLUME_SIZE + path_size + 1;
    uint32_t at = LINK_HEADER_SIZE;

    if (spec->description != NULL) {
        flags |= HAS_NAME;
    }
    if (spec->working_directory != NULL) {
        flags |= HAS_WORKING_DIR;
    }
    if (spec->arguments != NULL) {
        flags |= HAS_ARGUMENTS;
    }
    if (spec->icon_location != NULL) {
        flags |= HAS_ICON_LOCATION;
    }
    if (!link_relative_path(spec->link_folder, spec->target, relative, sizeof(relative)) ||
        at + 2 + spec->id_list_size + info_size > capacity) {
        return 0;
    }

    memset(out, 0, LINK_HEADER_SIZE);
    put32(out, LINK_HEADER_SIZE);
    memcpy(out + 4, link_clsid, sizeof(link_clsid));
    put32(out + 0x14, flags);
    put32(out + 0x18, spec->attributes);
    put32(out + 0x1C, spec->created[0]);
    put32(out + 0x20, spec->created[1]);
    put32(out + 0x24, spec->accessed[0]);
    put32(out + 0x28, spec->accessed[1]);
    put32(out + 0x2C, spec->written[0]);
    put32(out + 0x30, spec->written[1]);
    put32(out + 0x34, spec->size);
    put32(out + 0x38, (uint32_t) spec->icon_index);
    put32(out + 0x3C, spec->show);
    put16(out + 0x40, spec->hot_key);

    put16(out + at, spec->id_list_size);
    memcpy(out + at + 2, spec->id_list, spec->id_list_size);
    at += 2 + spec->id_list_size;

    uint8_t *info = out + at;
    uint32_t volume_at = INFO_HEADER;
    uint32_t path_at = volume_at + VOLUME_SIZE;
    uint32_t suffix_at = path_at + path_size;

    put32(info, info_size);
    put32(info + 4, INFO_HEADER);
    put32(info + 8, INFO_LOCAL);
    put32(info + 12, volume_at);
    put32(info + 16, path_at);
    put32(info + 20, spec->unused);
    put32(info + 24, suffix_at);
    put32(info + volume_at, VOLUME_SIZE);
    put32(info + volume_at + 4, DRIVE_FIXED);
    put32(info + volume_at + 8, spec->serial);
    put32(info + volume_at + 12, VOLUME_LABEL_AT);
    info[volume_at + 16] = 0;
    memcpy(info + path_at, spec->target, path_size);
    info[suffix_at] = 0;
    at += info_size;

    if (spec->description != NULL) {
        at = put_counted(spec->description, out, at, capacity);
    }
    if (at != 0) {
        at = put_counted(relative, out, at, capacity);
    }
    if (at != 0 && spec->working_directory != NULL) {
        at = put_counted(spec->working_directory, out, at, capacity);
    }
    if (at != 0 && spec->arguments != NULL) {
        at = put_counted(spec->arguments, out, at, capacity);
    }
    if (at != 0 && spec->icon_location != NULL) {
        at = put_counted(spec->icon_location, out, at, capacity);
    }

    return at;
}
