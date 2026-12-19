/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>
#include <dirent.h>

#include "k32_registry.h"

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)

#define FIXTURE_DIR STRINGIFY(FOREVER95_FIXTURE_DIR)

/*
 * The kernel side cannot check its own byte counts: the registry and the
 * bodies are both written from the same headers. The .def files are what the
 * fixture programs are linked against, and their import libraries keep the
 * @N, so a count that disagrees with one of them is a count some program was
 * compiled against differently. A line that also gives an ordinal, which the
 * program then imports by, has to give Windows 95's for that name.
 */
static void check_def_line(const char *file, const char *line, int *checked)
{
    char name[128];
    unsigned bytes;
    unsigned ordinal;
    int fields = sscanf(line, "%127[A-Za-z0-9_]@%u @%u", name, &bytes, &ordinal);

    if (fields < 2) {
        return;
    }

    char what[256];
    uint32_t id;
    bool known;

    if (fields == 3) {
        known = k32_registry_find_ordinal(ordinal, &id) && strcmp(k32_registry_name(id), name) == 0;
        snprintf(what, sizeof(what), "%s: %s is Windows 95's ordinal %u", file, name, ordinal);
    } else {
        known = k32_registry_find(name, &id);
        snprintf(what, sizeof(what), "%s: %s is registered", file, name);
    }
    host_expect(what, known);
    if (!known) {
        return;
    }

    snprintf(what, sizeof(what), "%s: %s removes the bytes its .def says", file, name);
    host_expect_u32(what, k32_registry_arg_bytes(id), bytes);
    (*checked)++;
}

static void test_def_files_agree(void)
{
    DIR *dir = opendir(FIXTURE_DIR);
    int files = 0;
    int checked = 0;

    host_expect("fixture directory opens", dir != NULL);
    if (dir == NULL) {
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        size_t length = strlen(entry->d_name);
        if (strncmp(entry->d_name, "kernel32", 8) != 0 || length < 4 ||
            strcmp(entry->d_name + length - 4, ".def") != 0) {
            continue;
        }

        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", FIXTURE_DIR, entry->d_name);

        FILE *def = fopen(path, "r");
        host_expect("a .def file opens", def != NULL);
        if (def == NULL) {
            continue;
        }

        char line[256];
        while (fgets(line, sizeof(line), def) != NULL) {
            check_def_line(entry->d_name, line, &checked);
        }
        fclose(def);
        files++;
    }
    closedir(dir);

    /* An empty directory would otherwise pass every check it never made. */
    host_expect("several .def files read", files > 10);
    host_expect("many exports compared", checked > 50);
}

static void test_ids(void)
{
    uint32_t count = k32_registry_count();

    host_expect("inside the KERNEL32 namespace", count > 0 && count < K32_REGISTRY_ID_LIMIT);

    for (uint32_t id = 0; id < count; id++) {
        uint32_t found;
        const char *name = k32_registry_name(id);

        host_expect("every ID is named", name != NULL);
        if (k32_registry_named(id)) {
            host_expect("a name finds its own ID", k32_registry_find(name, &found) && found == id);
        } else {
            host_expect("a function exported by ordinal only is not found by its name",
                        !k32_registry_find(name, &found));
        }
    }

    host_expect("past the end has no name", k32_registry_name(count) == NULL);
    host_expect("names match exactly", !k32_registry_find("writefile", &(uint32_t) {0}));

    /* The order is frozen into every thunk: these two pin its ends. */
    uint32_t id;
    host_expect("the historical list comes first", k32_registry_find("GetCPInfo", &id) && id == 0);
    host_expect("ExitProcess keeps its ID", k32_registry_find("ExitProcess", &id) && id == 3);
}

/*
 * Each function has one of Windows 95's ordinals and no other function has it;
 * a few, written out here, hold the column to Windows 95's.
 */
static void test_ordinals(void)
{
    uint32_t count = k32_registry_count();
    bool in_range = true;
    bool unique = true;
    bool round_trip = true;

    for (uint32_t id = 0; id < count; id++) {
        uint32_t ordinal = k32_registry_ordinal(id);
        uint32_t found = 0;

        in_range = in_range && ordinal >= 1 && ordinal <= K32_REGISTRY_ORDINALS;
        round_trip = round_trip && k32_registry_find_ordinal(ordinal, &found) && found == id;
        for (uint32_t earlier = 0; earlier < id; earlier++) {
            unique = unique && k32_registry_ordinal(earlier) != ordinal;
        }
    }

    host_expect("every ordinal is one of Windows 95's", in_range);
    host_expect("no two functions share one", unique);
    host_expect("an ordinal finds its own function", round_trip);

    uint32_t id;
    host_expect("AddAtomA is Windows 95's 50",
                k32_registry_find("AddAtomA", &id) && k32_registry_ordinal(id) == 50);
    host_expect("GetProcAddress is its 374",
                k32_registry_find("GetProcAddress", &id) && k32_registry_ordinal(id) == 374);
    host_expect("lstrlenA is its 781",
                k32_registry_find("lstrlenA", &id) && k32_registry_ordinal(id) == 781);
    host_expect("lstrlenW is its 782, the last of ours",
                k32_registry_find("lstrlenW", &id) && k32_registry_ordinal(id) == 782);
    host_expect("ordinal 1, VxDCall0, is none of ours", !k32_registry_find_ordinal(1, &id));
    host_expect("36 is FreeLibrary16, which Windows 95 does not name",
                k32_registry_find_ordinal(36, &id) &&
                    strcmp(k32_registry_name(id), "FreeLibrary16") == 0 && !k32_registry_named(id));
}

void test_k32_registry(void)
{
    test_def_files_agree();
    test_ids();
    test_ordinals();
}
