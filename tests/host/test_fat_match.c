/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The FAT server's wildcards against what FindFirstFileA found on Windows 95,
 * read from the traces at run time: every "wild" line of Q69NAME, over the
 * fourteen names it made and its directory's "." and "..", and every find of
 * Q56DIR whose pattern names no directory, over the entries its "*" listed.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match.h"

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
#define RESULTS STRINGIFY(FOREVER95_W95T_RESULTS)

#define ENTRIES_MAX 32U
#define NAME_SIZE 264U

typedef struct
{
    char name[NAME_SIZE];
    char alias[16];
    bool has_alias;
} Entry;

typedef struct
{
    const char *label;
    const char *pattern;
} Find;

/* Q56DIR.C's q56_find calls whose pattern names no directory, label by label. */
static const Find finds[] = {
    {"star", "*"},
    {"starstar", "*.*"},
    {"txt", "*.txt"},
    {"tex", "*.tex"},
    {"TXT", "*.TXT"},
    {"qmark", "long?ame1.*"},
    {"alias", "LONGNA~1.TXT"},
    {"aliasq", "LONGNA~?.TXT"},
    {"long", "Long File Name.text"},
    {"longcase", "long file name.text"},
    {"noext", "*."},
    {"trail", "trail."},
    {"trail_bare", "trail"},
    {"dotstart", ".*"},
    {"none", "nomatch*.zzz"},
    {"none_exact", "nomatch.zzz"},
};

static const char *field(const char *line, const char *key, char *out, size_t size)
{
    const char *at = strstr(line, key);
    size_t length = 0;

    if (at == NULL) {
        return NULL;
    }
    at += strlen(key);
    while (at[length] != '\0' && at[length] != '|' && at[length] != '\r' && at[length] != '\n' &&
           length + 1 < size) {
        length++;
    }
    memcpy(out, at, length);
    out[length] = '\0';

    return out;
}

static void entry_from(const char *line, Entry *entry)
{
    char alias[16];

    field(line, "|n=", entry->name, sizeof(entry->name));
    field(line, "|alt=", alias, sizeof(alias));
    entry->has_alias = strcmp(alias, "-") != 0;
    snprintf(entry->alias, sizeof(entry->alias), "%s", entry->has_alias ? alias : "");
}

static bool matches(const char *pattern, const Entry *entry)
{
    return match_entry(pattern, entry->name, entry->has_alias ? entry->alias : NULL);
}

/* A pattern given in hex, as the probe wrote one whose blanks a line would hide. */
static void unhex(const char *hex, char *out, size_t size)
{
    size_t length = 0;

    for (; hex[0] != '\0' && hex[1] != '\0' && length + 1 < size; hex += 2) {
        char pair[3] = {hex[0], hex[1], '\0'};

        out[length++] = (char) strtol(pair, NULL, 16);
    }
    out[length] = '\0';
}

/*
 * Q69NAME: its names in the order it made them, then each "wild" line's
 * "got", a character an entry: '.' and ':' for "." and "..", 'A' on for the
 * names.
 */
static uint32_t test_q69(void)
{
    FILE *file = fopen(RESULTS "/Q69NAME.TXT", "rb");
    char line[512];
    Entry entries[ENTRIES_MAX];
    uint32_t count = 2;
    uint32_t checked = 0;

    host_expect("the Q69NAME trace can be read", file != NULL);
    if (file == NULL) {
        return 0;
    }
    snprintf(entries[0].name, sizeof(entries[0].name), ".");
    snprintf(entries[1].name, sizeof(entries[1].name), "..");
    entries[0].has_alias = false;
    entries[1].has_alias = false;
    while (fgets(line, sizeof(line), file) != NULL) {
        char pattern[NAME_SIZE];
        char hex[2 * NAME_SIZE];
        char got[64];

        if (strncmp(line, "Q69NAME|ent|c=w|", 16) == 0 && count < ENTRIES_MAX) {
            entry_from(line, &entries[count++]);
            continue;
        }
        if (strncmp(line, "Q69NAME|wild|", 13) != 0) {
            continue;
        }
        if (field(line, "|p=", pattern, sizeof(pattern)) == NULL) {
            field(line, "|px=", hex, sizeof(hex));
            unhex(hex, pattern, sizeof(pattern));
        }
        field(line, "|got=", got, sizeof(got));
        for (uint32_t i = 0; i < count; i++) {
            char letter = i == 0 ? '.' : i == 1 ? ':' : (char) ('A' + i - 2);
            bool expected = strcmp(got, "-") != 0 && strchr(got, letter) != NULL;
            char what[NAME_SIZE * 2 + 8];

            snprintf(what, sizeof(what), "%s on %s", pattern, entries[i].name);
            host_expect(what, matches(pattern, &entries[i]) == expected);
        }
        checked++;
    }
    fclose(file);

    return checked;
}

/* Q56DIR: the entries "*" listed, then each find's: those it listed and no others. */
static uint32_t test_q56(void)
{
    FILE *file = fopen(RESULTS "/Q56DIR.TXT", "rb");
    char line[512];
    Entry entries[ENTRIES_MAX];
    uint32_t count = 0;
    uint32_t checked = 0;
    const char *pattern = NULL;
    bool found[ENTRIES_MAX];

    host_expect("the Q56DIR trace can be read", file != NULL);
    if (file == NULL) {
        return 0;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char label[32];

        if (strncmp(line, "Q56DIR|ent|p=star|", 18) == 0 && count < ENTRIES_MAX) {
            entry_from(line, &entries[count++]);
        }
        if (strncmp(line, "Q56DIR|find|", 12) == 0) {
            field(line, "|p=", label, sizeof(label));
            pattern = NULL;
            for (size_t i = 0; i < sizeof(finds) / sizeof(finds[0]); i++) {
                if (strcmp(finds[i].label, label) == 0 &&
                    checked < sizeof(finds) / sizeof(finds[0])) {
                    pattern = finds[i].pattern;
                }
            }
            memset(found, 0, sizeof(found));
            if (pattern != NULL && strstr(line, "|ok=0|") != NULL) {
                for (uint32_t i = 0; i < count; i++) {
                    host_expect(pattern, !matches(pattern, &entries[i]));
                }
                checked++;
                pattern = NULL;
            }
            continue;
        }
        if (pattern != NULL && strncmp(line, "Q56DIR|ent|", 11) == 0) {
            char name[NAME_SIZE];

            field(line, "|n=", name, sizeof(name));
            for (uint32_t i = 0; i < count; i++) {
                found[i] = found[i] || strcmp(entries[i].name, name) == 0;
            }
            continue;
        }
        if (pattern != NULL && strncmp(line, "Q56DIR|fend|", 12) == 0) {
            for (uint32_t i = 0; i < count; i++) {
                char what[NAME_SIZE * 2 + 8];

                snprintf(what, sizeof(what), "%s on %s", pattern, entries[i].name);
                host_expect(what, matches(pattern, &entries[i]) == found[i]);
            }
            checked++;
            pattern = NULL;
        }
    }
    fclose(file);

    return checked;
}

/* Cases no trace holds: a pattern of dots alone, and names and patterns longer than a path. */
static void test_edges(void)
{
    char long_name[MATCH_NAME_MAX + 2];

    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';

    host_expect("a pattern of dots keeps them", match_entry("..", "..", NULL));
    host_expect("and takes no other name", !match_entry("..", "a", NULL));
    host_expect("a name past a path matches nothing", !match_entry("*", long_name, NULL));
    host_expect("a pattern past a path matches nothing", !match_entry(long_name, "a", NULL));
    host_expect("many stars", match_entry("*a*a*a*a*a*a*a*a*a*b", "aaaaaaaaaaaaaaaaaaab", NULL));
    host_expect("many stars, no match",
                !match_entry("*a*a*a*a*a*a*a*a*a*b", "aaaaaaaaaaaaaaaaaaaa", NULL));
    host_expect("case, in 1252", match_entry("\xC9T\xC9", "\xE9t\xE9", NULL));
}

void test_fat_match(void)
{
    host_expect_u32("Q69NAME's patterns", test_q69(), 30);
    host_expect_u32("Q56DIR's patterns", test_q56(), sizeof(finds) / sizeof(finds[0]));
    test_edges();
}
