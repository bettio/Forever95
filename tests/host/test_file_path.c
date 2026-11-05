/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * GetFullPathNameA's arithmetic against every "full" line of Q56DIR's trace,
 * read at run time. The probe's working directory was C:\W95T\TMP\Q56, which
 * the trace writes as '@'.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file_path.h"

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q56DIR.TXT"
#define WORK "C:\\W95T\\TMP\\Q56"

typedef struct
{
    const char *label;
    const char *name;
} Case;

/* Q56DIR.C's q56_full calls, label by label. */
static const Case cases[] = {
    {"x", "x.txt"},
    {"up", "..\\x.txt"},
    {"dotdot", ".\\a\\..\\b"},
    {"drive_rel", "C:x.txt"},
    {"root", "C:\\"},
    {"rooted", "\\x"},
    {"trailing", "a\\"},
    {"long", "Long File Name.text"},
    {"alias", "LONGFI~1.TEX"},
    {"forward", "a/b"},
    {"above", "..\\..\\..\\..\\..\\x"},
    {"empty", ""},
    {"trail_dot", "a.b."},
    {"lower", "c:\\w95t"},
    {"wild", "*.txt"},
    {"dot", "."},
    {"up_only", ".."},
    {"double", "a\\\\b"},
    {"dir_alone", "sub"},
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

void test_file_path(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char line[512];
    uint32_t checked = 0;

    host_expect("the Q56DIR trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char label[32];
        char cap[16];
        char answer[16];
        char part[16];
        char expected[300];
        char path[FILE_PATH_MAX];
        int32_t offset = 0;

        if (strncmp(line, "Q56DIR|full|", 12) != 0 ||
            field(line, "|f=", label, sizeof(label)) == NULL ||
            field(line, "|cap=", cap, sizeof(cap)) == NULL || strcmp(cap, "260") != 0) {
            continue;
        }
        field(line, "|r=", answer, sizeof(answer));
        field(line, "|part=", part, sizeof(part));
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
            if (strcmp(cases[i].label, label) != 0) {
                continue;
            }
            file_path_error_t error = file_path_full(WORK, cases[i].name, path, &offset);

            if (strcmp(answer, "0") == 0) {
                host_expect(label, error == FilePathEmpty);
            } else {
                char p1[300];

                field(line, "|p1=", p1, sizeof(p1));
                if (p1[0] == '@') {
                    snprintf(expected, sizeof(expected), "%s%s", WORK, p1 + 1);
                } else {
                    snprintf(expected, sizeof(expected), "%s", p1);
                }
                host_expect(label, error == FilePathOk && strcmp(path, expected) == 0);
                host_expect_u32(label, (uint32_t) strlen(path), (uint32_t) atoi(answer));
                if (strcmp(part, "null") == 0) {
                    host_expect(label, offset == -1);
                } else {
                    host_expect_u32(label, (uint32_t) offset, (uint32_t) atoi(part));
                }
            }
            checked++;
        }
    }
    fclose(file);
    host_expect_u32("every full line with a whole buffer", checked, 19);
}
