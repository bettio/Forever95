/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GetFileTitleA's reading of a path, held to every path Q25NLS gave it on
 * Windows 95: the inputs are Q25NLS's own and the answers come from its trace.
 * A buffer too small is the KERNEL32-side rule, worked out here as the body
 * does it. Then the parse codes the trace does not show.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file_title.h"

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q25NLS.TXT"

typedef struct
{
    const char *name;
    const char *path;
    uint32_t size;
} TitleCase;

static char trace[32768];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    size_t length;

    if (file == NULL) {
        return false;
    }
    length = fread(trace, 1, sizeof(trace) - 1, file);
    fclose(file);
    trace[length] = '\0';

    return length != 0 && length < sizeof(trace) - 1;
}

/* What the body answers: a parse code, the size needed, or 0 with the title in @p out. */
static int32_t answer(const char *path, uint32_t size, char *out)
{
    int32_t start = file_title_start(path, (uint32_t) strlen(path));
    uint32_t needed;

    if (start < 0) {
        return start;
    }
    needed = (uint32_t) strlen(path + start) + 1;
    if (size < needed) {
        return (int32_t) needed;
    }
    memcpy(out, path + start, needed);

    return 0;
}

static void test_trace(void)
{
    static const TitleCase cases[] = {
        {"path", "C:\\DIR\\FILE.TXT", 64}, {"bare", "FILE.TXT", 64},
        {"noext", "C:\\DIR\\README", 64},  {"long", "C:\\Long Dir\\Long Name.Text", 64},
        {"drive", "A:FILE.TXT", 64},       {"slash", "C:/DIR/FILE.TXT", 64},
        {"dir", "C:\\DIR\\", 64},          {"empty", "", 64},
        {"wild", "C:\\DIR\\*.TXT", 64},    {"small", "C:\\DIR\\FILE.TXT", 4},
        {"untitled", "Untitled", 64},
    };

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        char prefix[40];
        char out[64];
        char expected[64];
        const char *line;
        const char *text;
        int32_t result;

        snprintf(prefix, sizeof(prefix), "Q25NLS|title|n=%s|", cases[index].name);
        line = strstr(trace, prefix);
        host_expect(prefix, line != NULL);
        if (line == NULL) {
            continue;
        }

        memset(out, 'X', sizeof(out));
        out[sizeof(out) - 1] = '\0';
        result = answer(cases[index].path, cases[index].size, out);
        host_expect_u32(prefix, (uint32_t) result,
                        (uint32_t) strtol(strstr(line, "|r=") + 3, NULL, 10));

        /* The trace shows 24 of the buffer's bytes; the probe filled it with X. */
        text = strstr(line, "|t=") + 3;
        memset(expected, 0, sizeof(expected));
        for (size_t at = 0; text[at] != '\0' && text[at] != '\n' && text[at] != '\r'; at++) {
            expected[at] = text[at];
        }
        if (result == 0) {
            host_expect_string(prefix, out, expected);
        } else {
            host_expect(prefix, strncmp(expected, "XXXXXXXX", 8) == 0 && out[0] == 'X');
        }
    }

    const char *size_line = strstr(trace, "Q25NLS|title_size|r=");

    host_expect("the size alone",
                size_line != NULL && answer("C:\\DIR\\FILE.TXT", 0, NULL) ==
                                         (int32_t) strtol(size_line + 20, NULL, 10));
}

static void test_codes(void)
{
    host_expect_u32("a wildcard in a directory",
                    (uint32_t) file_title_start("C:\\D*R\\FILE.TXT", 14),
                    (uint32_t) FILE_TITLE_WILDCARD_IN_DIRECTORY);
    host_expect_u32("a question mark", (uint32_t) file_title_start("FILE?.TXT", 9),
                    (uint32_t) FILE_TITLE_WILDCARD);
    host_expect_u32("a bar", (uint32_t) file_title_start("A|B", 3),
                    (uint32_t) FILE_TITLE_INVALID_CHARACTER);
    host_expect_u32("a colon past the drive", (uint32_t) file_title_start("C:\\A:B", 6),
                    (uint32_t) FILE_TITLE_INVALID_CHARACTER);
    host_expect_u32("a drive alone", (uint32_t) file_title_start("C:", 2),
                    (uint32_t) FILE_TITLE_DIRECTORY);
}

void test_file_title(void)
{
    host_expect("the Q25NLS trace can be read", load_trace());
    test_trace();
    test_codes();
}
