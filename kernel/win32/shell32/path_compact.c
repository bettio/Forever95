/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "path_compact.h"

#include <stddef.h>
#include <stdbool.h>

#include "libk.h"

#define ELLIPSIS "..."
#define ELLIPSIS_FOLDER "...\\"

/* @p head bytes of the path, then @p tail; whether it fits the width. */
static bool try_cut(const char *path, uint32_t head, const char *tail, int32_t width,
                    PathMeasure measure, void *context, char *out, uint32_t out_size)
{
    uint32_t tail_length = (uint32_t) strlen(tail);

    if (head + tail_length + 1 > out_size) {
        return false;
    }
    memcpy(out, path, head);
    memcpy(out + head, tail, tail_length + 1);

    return measure(out, head + tail_length, context) <= width;
}

void path_compact(const char *path, int32_t width, PathMeasure measure, void *context, char *out,
                  uint32_t out_size)
{
    uint32_t length = (uint32_t) strlen(path);
    uint32_t last = length;

    out[0] = '\0';
    if (length + 1 > out_size) {
        return;
    }
    memcpy(out, path, length + 1);
    if (measure(path, length, context) <= width) {
        return;
    }

    for (uint32_t index = 0; index < length; index++) {
        if (path[index] == '\\') {
            last = index;
        }
    }

    /* No folder to cut, or nothing after the last one: the end goes. */
    if (last == length || last + 1 == length) {
        for (uint32_t head = length; head-- > 0;) {
            if (try_cut(path, head, ELLIPSIS, width, measure, context, out, out_size)) {
                return;
            }
        }
        out[0] = '\0';
        return;
    }

    char tail[sizeof(ELLIPSIS_FOLDER) + 260];
    const char *name = path + last + 1;
    uint32_t name_length = length - last - 1;

    if (sizeof(ELLIPSIS_FOLDER) + name_length > sizeof(tail)) {
        return;
    }
    memcpy(tail, ELLIPSIS_FOLDER, sizeof(ELLIPSIS_FOLDER) - 1);
    memcpy(tail + sizeof(ELLIPSIS_FOLDER) - 1, name, name_length + 1);

    for (uint32_t head = last; head-- > 0;) {
        if (try_cut(path, head, tail, width, measure, context, out, out_size)) {
            return;
        }
    }
    (void) try_cut(path, 0, tail, width, measure, context, out, out_size);
}
