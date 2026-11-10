/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A table of what is known about each pair of positions keeps a pattern of
 * many stars from taking time exponential in its length; the server is one
 * thread, so the table is a static.
 */

#include "match.h"

#include <stddef.h>

#include "codepage.h"

#define UNKNOWN 0U
#define NO 1U
#define YES 2U

static uint8_t known[MATCH_NAME_MAX + 1][MATCH_NAME_MAX + 1];

typedef struct
{
    const char *pattern;
    uint32_t pattern_length;
    const char *name;
    uint32_t name_length;
    /* Trailing '?' may match nothing: a pattern and a name with no dot. */
    bool short_tail;
} Glob;

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static bool has_dot(const char *text, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        if (text[i] == '.') {
            return true;
        }
    }

    return false;
}

static bool same(char pattern, char name)
{
    return codepage_upper_1252((uint8_t) pattern) == codepage_upper_1252((uint8_t) name);
}

/* The rest of the pattern is '?' alone. */
static bool only_questions(const Glob *glob, uint32_t i)
{
    for (; i < glob->pattern_length; i++) {
        if (glob->pattern[i] != '?') {
            return false;
        }
    }

    return true;
}

static bool glob_from(const Glob *glob, uint32_t i, uint32_t j)
{
    if (known[i][j] != UNKNOWN) {
        return known[i][j] == YES;
    }

    bool matched;

    if (i == glob->pattern_length) {
        matched = j == glob->name_length;
    } else if (glob->pattern[i] == '*') {
        matched = glob_from(glob, i + 1, j) || (j < glob->name_length && glob_from(glob, i, j + 1));
    } else if (glob->pattern[i] == '?') {
        matched = (j < glob->name_length && glob_from(glob, i + 1, j + 1)) ||
                  (glob->short_tail && j == glob->name_length && only_questions(glob, i));
    } else {
        matched = j < glob->name_length && same(glob->pattern[i], glob->name[j]) &&
                  glob_from(glob, i + 1, j + 1);
    }
    known[i][j] = matched ? YES : NO;

    return matched;
}

static bool glob_matches(const char *pattern, uint32_t pattern_length, const char *name,
                         uint32_t name_length, bool short_tail)
{
    Glob glob = {pattern, pattern_length, name, name_length, short_tail};

    for (uint32_t i = 0; i <= pattern_length; i++) {
        for (uint32_t j = 0; j <= name_length; j++) {
            known[i][j] = UNKNOWN;
        }
    }

    return glob_from(&glob, 0, 0);
}

static bool match_name(const char *pattern, uint32_t pattern_length, const char *name)
{
    uint32_t name_length = length_of(name);

    if (name_length > MATCH_NAME_MAX) {
        return false;
    }

    bool name_dotted = has_dot(name, name_length);

    if (glob_matches(pattern, pattern_length, name, name_length,
                     !has_dot(pattern, pattern_length) && !name_dotted)) {
        return true;
    }

    return !name_dotted && pattern_length >= 2 && pattern[pattern_length - 2] == '.' &&
           pattern[pattern_length - 1] == '*' &&
           glob_matches(pattern, pattern_length - 2, name, name_length, false);
}

bool match_entry(const char *pattern, const char *long_name, const char *alias)
{
    uint32_t length = length_of(pattern);

    if (length > MATCH_NAME_MAX) {
        return false;
    }
    while (length > 0 && pattern[length - 1] == ' ') {
        length--;
    }

    uint32_t undotted = length;

    while (undotted > 0 && pattern[undotted - 1] == '.') {
        undotted--;
    }
    /* A pattern of dots alone keeps them. */
    if (undotted != 0) {
        length = undotted;
    }

    return match_name(pattern, length, long_name) ||
           (alias != NULL && match_name(pattern, length, alias));
}
