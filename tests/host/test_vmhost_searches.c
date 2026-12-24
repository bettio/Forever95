/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DOS program's searches (dos_searches.c, ADR-375) over folders in memory,
 * whose system matches names as the FAT server does (match.c) and has as many
 * searches as the host's own (dos_os.c). Each search has to go on where its
 * record stands: with more of them than the system has, from a copy of the
 * record, with names gone meanwhile, and from another current folder. And
 * DOS's wildcards, which Win32's are not.
 */
#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "dos.h"
#include "dos_calls.h"
#include "match.h"

#define FILES 6U
/* The system's: those that are lent, and one for a whole name. */
#define OPEN_MOST (DOS_SEARCHES + 1U)
#define ATTRIBUTES 0x10U

typedef struct
{
    bool open;
    char pattern[DOS_PATH_SIZE + 16U];
    uint32_t next;
} Open;

static Dos dos;
static Vm vm;
static const char *names[FILES];
static Open opened[OPEN_MOST];
static uint32_t begun;
/* The current folder of C:, and the only one that has the files. */
static char folder[16];
static bool no_memory;

static uint32_t open_count(void)
{
    uint32_t count = 0;

    for (uint32_t at = 0; at < OPEN_MOST; at++) {
        count += opened[at].open ? 1U : 0U;
    }

    return count;
}

static bool next_of(Open *search, DosFound *found_out)
{
    const char *pattern = search->pattern;

    for (const char *at = pattern; *at != '\0'; at++) {
        if (*at == '\\' || *at == ':') {
            pattern = at + 1;
        }
    }
    while (search->next < FILES) {
        const char *name = names[search->next++];

        if (name != NULL && match_entry(pattern, name, NULL)) {
            memset(found_out, 0, sizeof(*found_out));
            strcpy(found_out->name, name);
            return true;
        }
    }

    return false;
}

static bool first(void *context, const char *pattern, uint8_t attributes, DosFound *found_out,
                  uint32_t *search_out, uint16_t *error_out)
{
    uint32_t slot = 0;

    (void) context;
    host_expect_u32("the attributes it was begun with", attributes, ATTRIBUTES);
    *error_out = DOS_ERROR_NO_MORE_FILES;
    while (slot < OPEN_MOST && opened[slot].open) {
        slot++;
    }
    host_expect("the system has one more", slot < OPEN_MOST);
    if (slot == OPEN_MOST) {
        return false;
    }
    strcpy(opened[slot].pattern, pattern);
    opened[slot].next = 0;
    if (!next_of(&opened[slot], found_out)) {
        return false;
    }
    opened[slot].open = true;
    begun++;
    *search_out = slot + 1U;

    return true;
}

static bool next(void *context, uint32_t search, DosFound *found_out, uint16_t *error_out)
{
    (void) context;
    host_expect("an open search", search != 0 && opened[search - 1U].open);
    *error_out = DOS_ERROR_NO_MORE_FILES;

    return next_of(&opened[search - 1U], found_out);
}

static void close(void *context, uint32_t search)
{
    (void) context;
    host_expect("ended once", search != 0 && opened[search - 1U].open);
    opened[search - 1U].open = false;
}

static uint8_t drive_get(void *context)
{
    (void) context;

    return 2;
}

static bool dir_get(void *context, uint8_t drive, bool long_names, char *path_out, uint32_t size,
                    uint16_t *error_out)
{
    (void) context;
    (void) long_names;
    *error_out = DOS_ERROR_INVALID_DRIVE;
    if (drive != 3) {
        return false;
    }
    strncpy(path_out, folder, size);

    return true;
}

static uint8_t arena[0x20000];
static uint32_t arena_used;

static void *memory(void *context, uint32_t bytes)
{
    void *at = &arena[arena_used];

    (void) context;
    if (no_memory || sizeof(arena) - arena_used < bytes) {
        return NULL;
    }
    arena_used += (bytes + 15U) & ~15U;

    return at;
}

static const DosOs os = {
    .dir_get = dir_get,
    .drive_get = drive_get,
    .find_first = first,
    .find_next = next,
    .find_close = close,
    .memory = memory,
};

static void start(void)
{
    static const char *const all[FILES] = {"F0.TXT", "F1.TXT", "F2.TXT",
                                           "F3.TXT", "F4.TXT", "F5.TXT"};

    memcpy(names, all, sizeof(names));
    memset(opened, 0, sizeof(opened));
    memset(&vm, 0, sizeof(vm));
    memset(arena, 0, sizeof(arena));
    arena_used = 0;
    no_memory = false;
    begun = 0;
    strcpy(folder, "SUB");
    dos_start(&vm, &dos, &os, NULL, 0x1000);
}

static void begin(const char *pattern, uint8_t *record)
{
    DosFound found;
    uint16_t error = 0;

    host_expect("begun", dos_search_first(&dos, pattern, ATTRIBUTES, record, &found, &error));
    host_expect_string("its first name", found.name, "F0.TXT");
}

/* As many others begun and left. */
static void leave(uint32_t count)
{
    uint8_t record[DOS_SEARCH_BYTES];

    for (uint32_t i = 0; i < count; i++) {
        begin("*.*", record);
    }
}

static void expect_next(const char *what, uint8_t *record, const char *name)
{
    DosFound found;
    uint16_t error = 0;

    memset(&found, 0, sizeof(found));
    host_expect(what, dos_search_next(&dos, record, &found, &error));
    host_expect_string(what, found.name, name);
}

/* What is left of a search: the files' numbers as digits, in the order they come. */
static uint32_t rest(uint8_t *record)
{
    DosFound found;
    uint16_t error = 0;
    uint32_t digits = 0;

    while (digits < 1000000 && dos_search_next(&dos, record, &found, &error)) {
        digits = digits * 10 + (uint32_t) (found.name[1] - '0');
    }
    host_expect_u32("its end", error, DOS_ERROR_NO_MORE_FILES);

    return digits;
}

static void test_whole_name(void)
{
    uint8_t record[DOS_SEARCH_BYTES];
    DosFound found;
    uint16_t error = 0;

    start();
    host_expect("wildcards", dos_wildcards("C:\\*.TXT") && dos_wildcards("A?.TXT"));
    host_expect("none", !dos_wildcards("C:\\A.TXT"));
    memset(record, 0xEE, sizeof(record));
    host_expect("a whole name",
                dos_search_first(&dos, "F3.TXT", ATTRIBUTES, record, &found, &error));
    host_expect_string("found", found.name, "F3.TXT");
    host_expect("in the record",
                memcmp(&record[DOS_SEARCH_TEMPLATE], "F3      TXT", DOS_TEMPLATE_SIZE) == 0);
    host_expect("the drive left alone", record[DOS_SEARCH_DRIVE] == 0xEE);
    host_expect_u32("none open", open_count(), 0);
    host_expect("no more", !dos_search_next(&dos, record, &found, &error));
    host_expect_u32("18", error, DOS_ERROR_NO_MORE_FILES);

    /* However many others there are, it takes none from them. */
    leave(DOS_SEARCHES);
    host_expect("another", dos_search_first(&dos, "F4.TXT", ATTRIBUTES, record, &found, &error));
    host_expect_u32("they stay", open_count(), DOS_SEARCHES);
    host_expect("none such", !dos_search_first(&dos, "G.TXT", ATTRIBUTES, record, &found, &error));
    host_expect_u32("they still stay", open_count(), DOS_SEARCHES);
}

/* Twice as many as the system has: those that lost its own go on where they stood. */
static void test_many(void)
{
    static uint8_t records[2U * DOS_SEARCHES][DOS_SEARCH_BYTES];

    start();
    for (uint32_t at = 0; at < 2U * DOS_SEARCHES; at++) {
        begin("*.*", records[at]);
        if (at % 2U != 0) {
            expect_next("on", records[at], "F1.TXT");
        }
    }
    host_expect_u32("the system's are all lent", open_count(), DOS_SEARCHES);
    for (uint32_t at = 0; at < 2U * DOS_SEARCHES; at++) {
        host_expect_u32("the rest, each once", rest(records[at]), at % 2U != 0 ? 2345 : 12345);
    }
    host_expect_u32("all given back", open_count(), 0);

    /* The one used last keeps the system's: it is never begun again. */
    start();
    begin("*.*", records[0]);
    for (uint32_t at = 1; at < FILES; at++) {
        leave(DOS_SEARCHES - 1U);
        expect_next("in order", records[0], names[at]);
    }
    host_expect_u32("begun once each", begun, 1U + (FILES - 1U) * (DOS_SEARCHES - 1U));
}

/* A program's copy of a record stands where it was made, whatever the first one did since. */
static void test_copy(void)
{
    uint8_t record[DOS_SEARCH_BYTES];
    uint8_t copy[DOS_SEARCH_BYTES];

    start();
    begin("*.*", record);
    expect_next("on", record, "F1.TXT");
    memcpy(copy, record, sizeof(copy));
    expect_next("on", record, "F2.TXT");
    expect_next("on", record, "F3.TXT");
    host_expect_u32("the copy", rest(copy), 2345);
    host_expect_u32("the first", rest(record), 45);
}

/* Without the system's search: names gone or come since, another current folder. */
static void test_without(void)
{
    uint8_t record[DOS_SEARCH_BYTES];
    char longest[DOS_PATH_SIZE];
    DosFound found;
    uint16_t error = 0;

    start();
    begin("*.*", record);
    expect_next("on", record, "F1.TXT");
    leave(DOS_SEARCHES);
    names[0] = NULL;
    host_expect_u32("one before it gone", rest(record), 2345);

    start();
    begin("*.*", record);
    expect_next("on", record, "F1.TXT");
    leave(DOS_SEARCHES);
    names[0] = NULL;
    names[1] = NULL;
    host_expect_u32("itself gone, and all before it", rest(record), 2345);

    start();
    names[2] = NULL;
    begin("*.*", record);
    expect_next("on", record, "F1.TXT");
    expect_next("on", record, "F3.TXT");
    leave(DOS_SEARCHES);
    names[2] = "F2.TXT";
    host_expect_u32("one come before it", rest(record), 45);

    /* The pattern's folder is the current one of when it was begun. */
    start();
    begin("*.*", record);
    leave(DOS_SEARCHES);
    strcpy(folder, "OTHER");
    expect_next("on", record, "F1.TXT");
    host_expect("in the folder it was begun in",
                strcmp(opened[0].pattern, "C:\\SUB\\*.*") == 0 || open_count() != DOS_SEARCHES ||
                    strcmp(opened[1].pattern, "C:\\SUB\\*.*") == 0);

    /* With no memory for the folder's name it goes on as long as the system's is lent. */
    start();
    no_memory = true;
    begin("*.*", record);
    expect_next("with the system's", record, "F1.TXT");
    leave(DOS_SEARCHES);
    host_expect("not without", !dos_search_next(&dos, record, &found, &error));
    host_expect_u32("18", error, DOS_ERROR_NO_MORE_FILES);

    /* So does one whose path is too long from the root on. */
    start();
    memset(longest, 'A', sizeof(longest));
    strcpy(&longest[sizeof(longest) - 5U], "\\*.*");
    begin(longest, record);
    expect_next("with the system's", record, "F1.TXT");
    leave(DOS_SEARCHES);
    host_expect("not without", !dos_search_next(&dos, record, &found, &error));
}

/* The folder in a record's number, as the search is begun again there. */
static void expect_folder(const char *pattern, const char *asked)
{
    uint8_t record[DOS_SEARCH_BYTES];
    bool seen = false;

    start();
    folder[0] = '\0';
    begin(pattern, record);
    leave(DOS_SEARCHES);
    expect_next("on", record, "F1.TXT");
    for (uint32_t at = 0; at < OPEN_MOST; at++) {
        seen = seen || (opened[at].open && strcmp(opened[at].pattern, asked) == 0);
    }
    host_expect(asked, seen);
}

/* Many folders, more than a block of them: each search in its own. */
static void test_folders(void)
{
    static uint8_t records[100][DOS_SEARCH_BYTES];
    char pattern[32];

    expect_folder("*.*", "C:\\*.*");
    expect_folder("c:*.*", "C:\\*.*");
    expect_folder("/SUB\\*.*", "C:\\SUB\\*.*");
    expect_folder("D:\\A\\B\\*.TXT", "D:\\A\\B\\*.TXT");

    start();
    for (uint32_t round = 0; round < 2; round++) {
        for (uint32_t at = 0; at < 100; at++) {
            sprintf(pattern, "C:\\D%02u\\*.*", at);
            begin(pattern, records[at]);
        }
    }
    host_expect("a folder's name is kept once", arena_used <= 4U * 0x1000U);
    for (uint32_t at = 0; at < 100; at++) {
        bool seen = false;

        expect_next("on", records[at], "F1.TXT");
        sprintf(pattern, "C:\\D%02u\\*.*", at);
        for (uint32_t i = 0; i < OPEN_MOST; i++) {
            seen = seen || (opened[i].open && strcmp(opened[i].pattern, pattern) == 0);
        }
        host_expect("in its own folder", seen);
    }
}

/* The names @p pattern finds, a bit each. */
static uint32_t found_by(const char *pattern)
{
    uint8_t record[DOS_SEARCH_BYTES];
    DosFound found;
    uint16_t error = 0;
    uint32_t bits = 0;
    bool more = dos_search_first(&dos, pattern, ATTRIBUTES, record, &found, &error);

    while (more) {
        for (uint32_t at = 0; at < FILES; at++) {
            bits |= strcmp(found.name, names[at]) == 0 ? 1U << at : 0U;
        }
        more = dos_search_next(&dos, record, &found, &error);
    }
    host_expect_u32("none left open", open_count(), 0);

    return bits;
}

/*
 * A '?' takes the blank after a short name too, a '*' all of its part and
 * what follows it there is not looked at, and a pattern with no dot finds
 * names with no extension (MS-DOS's own; PROVISIONAL for Windows 95).
 */
static void test_wildcards(void)
{
    static const char *const some[FILES] = {"A.TXT", "AB.TXT", "AB",
                                            "ABC.T", "B.TXT",  "ABCDEFGH.TXT"};

    start();
    memcpy(names, some, sizeof(names));
    host_expect_u32("*.*", found_by("*.*"), 0x3F);
    host_expect_u32("????????.???", found_by("????????.???"), 0x3F);
    host_expect_u32("a????.txt", found_by("a????.txt"), 0x03);
    host_expect_u32("A???????.TXT", found_by("A???????.TXT"), 0x23);
    host_expect_u32("?.TXT", found_by("?.TXT"), 0x11);
    host_expect_u32("??.TXT", found_by("??.TXT"), 0x13);
    host_expect_u32("*.T?", found_by("*.T?"), 0x08);
    host_expect_u32("*.T??", found_by("*.T??"), 0x3B);
    host_expect_u32("*", found_by("*"), 0x04);
    host_expect_u32("A*", found_by("A*"), 0x04);
    host_expect_u32("*.", found_by("*."), 0x04);
    host_expect_u32("A*B.TXT", found_by("A*B.TXT"), 0x23);
    host_expect_u32("?B*.*", found_by("?B*.*"), 0x2E);
    host_expect_u32("none", found_by("Z*.*"), 0);
    host_expect_u32("nor by what the system finds and DOS does not", found_by("B*"), 0);
}

void test_vmhost_searches(void)
{
    test_whole_name();
    test_many();
    test_copy();
    test_without();
    test_folders();
    test_wildcards();
}
