/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_modules.h"

#include <stddef.h>

/* The tables, from programs/w16host/modules (tools/w16_modules.py). */
#include "w16_module_data.inc"

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

/* Whether @p length characters of @p name spell @p text, all of it, without case. */
static bool same(const char *text, const char *name, uint32_t length)
{
    uint32_t at = 0;

    for (; at < length; at++) {
        if (text[at] == '\0' || upper(text[at]) != upper(name[at])) {
            return false;
        }
    }

    return text[at] == '\0';
}

bool w16_module_named(const char *name, uint32_t length, w16_module_t *module_out)
{
    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        if (same(w16_modules[module].name, name, length)) {
            *module_out = (w16_module_t) module;
            return true;
        }
    }

    return false;
}

const W16Export *w16_export_at(w16_module_t module, uint16_t ordinal)
{
    const W16Export *exports = w16_modules[module].exports;
    uint32_t low = 0;
    uint32_t high = w16_modules[module].count;

    while (low < high) {
        uint32_t middle = low + (high - low) / 2U;

        if (exports[middle].ordinal == ordinal) {
            return &exports[middle];
        }
        if (exports[middle].ordinal < ordinal) {
            low = middle + 1U;
        } else {
            high = middle;
        }
    }

    return NULL;
}

const W16Export *w16_export_named(w16_module_t module, const char *name, uint32_t length)
{
    for (uint32_t at = 0; at < w16_modules[module].count; at++) {
        const W16Export *entry = &w16_modules[module].exports[at];

        if (same(w16_export_name(module, entry), name, length)) {
            return entry;
        }
    }

    return NULL;
}

const char *w16_export_name(w16_module_t module, const W16Export *entry)
{
    return w16_modules[module].names + entry->name;
}
