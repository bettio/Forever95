/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "link.h"

/* The header: its size and CLSID, then the flags and the fields read here. */
#define LINK_HEADER_SIZE 0x4CU
#define LINK_FLAGS 0x14U
#define LINK_ICON_INDEX 0x38U
#define LINK_SHOW 0x3CU
#define LINK_HOT_KEY 0x40U

#define HAS_ID_LIST 0x01U
#define HAS_LINK_INFO 0x02U
#define HAS_NAME 0x04U
#define HAS_RELATIVE_PATH 0x08U
#define HAS_WORKING_DIR 0x10U
#define HAS_ARGUMENTS 0x20U
#define HAS_ICON_LOCATION 0x40U
#define IS_UNICODE 0x80U

/* LinkInfo: its size, then where its local path and the suffix after it are. */
#define INFO_FLAGS 0x08U
#define INFO_LOCAL_PATH 0x10U
#define INFO_SUFFIX 0x18U
#define INFO_LOCAL 0x01U

static const uint8_t link_clsid[16] = {0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                       0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};

static uint32_t read16(const uint8_t *bytes)
{
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8);
}

static uint32_t read32(const uint8_t *bytes)
{
    return read16(bytes) | (read16(bytes + 2) << 16);
}

/* A terminated string from @p at inside [0, @p end), appended to @p out. */
static bool append_string(const uint8_t *bytes, size_t at, size_t end, char *out)
{
    size_t length = 0;

    while (out[length] != '\0') {
        length++;
    }
    for (; at < end && bytes[at] != 0; at++) {
        if (length + 1 >= LINK_PATH_SIZE) {
            return false;
        }
        out[length++] = (char) bytes[at];
    }
    out[length] = '\0';

    return at < end;
}

/* A counted string of the string data, ANSI: its count, then its characters. */
static bool counted(const uint8_t *bytes, size_t size, size_t *at, char *out)
{
    if (*at + 2 > size) {
        return false;
    }

    uint32_t count = read16(bytes + *at);

    *at += 2;
    if (*at + count > size || count >= LINK_PATH_SIZE) {
        return false;
    }
    for (uint32_t index = 0; index < count; index++) {
        out[index] = (char) bytes[*at + index];
    }
    out[count] = '\0';
    *at += count;

    return true;
}

bool link_read(const uint8_t *bytes, size_t size, ShellLink *out)
{
    char ignored[LINK_PATH_SIZE];
    char relative[LINK_PATH_SIZE];

    for (size_t index = 0; index < sizeof(*out); index++) {
        ((uint8_t *) out)[index] = 0;
    }
    relative[0] = '\0';
    if (size < LINK_HEADER_SIZE || read32(bytes) != LINK_HEADER_SIZE) {
        return false;
    }
    for (size_t index = 0; index < sizeof(link_clsid); index++) {
        if (bytes[4 + index] != link_clsid[index]) {
            return false;
        }
    }

    uint32_t flags = read32(bytes + LINK_FLAGS);
    size_t at = LINK_HEADER_SIZE;

    if ((flags & IS_UNICODE) != 0) {
        return false;
    }
    out->icon_index = (int32_t) read32(bytes + LINK_ICON_INDEX);
    out->show = read32(bytes + LINK_SHOW);
    out->hot_key = read32(bytes + LINK_HOT_KEY) & 0xFFFFU;

    if ((flags & HAS_ID_LIST) != 0) {
        if (at + 2 > size) {
            return false;
        }
        at += 2 + read16(bytes + at);
    }
    if ((flags & HAS_LINK_INFO) != 0) {
        if (at + 0x1C > size) {
            return false;
        }

        size_t info_size = read32(bytes + at);
        size_t end = at + info_size;

        if (end > size || info_size < 0x1C) {
            return false;
        }
        if ((read32(bytes + at + INFO_FLAGS) & INFO_LOCAL) != 0 &&
            (!append_string(bytes, at + read32(bytes + at + INFO_LOCAL_PATH), end, out->target) ||
             !append_string(bytes, at + read32(bytes + at + INFO_SUFFIX), end, out->target))) {
            return false;
        }
        at = end;
    }
    if (((flags & HAS_NAME) != 0 && !counted(bytes, size, &at, ignored)) ||
        ((flags & HAS_RELATIVE_PATH) != 0 && !counted(bytes, size, &at, relative)) ||
        ((flags & HAS_WORKING_DIR) != 0 &&
         !counted(bytes, size, &at, out->working_directory)) ||
        ((flags & HAS_ARGUMENTS) != 0 && !counted(bytes, size, &at, out->arguments)) ||
        ((flags & HAS_ICON_LOCATION) != 0 && !counted(bytes, size, &at, out->icon_file))) {
        return false;
    }
    if (out->target[0] == '\0') {
        for (size_t index = 0; index < LINK_PATH_SIZE; index++) {
            out->target[index] = relative[index];
        }
    }

    return out->target[0] != '\0';
}
