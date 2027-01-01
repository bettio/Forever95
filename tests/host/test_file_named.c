/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a name given to SHFileOperationA names, for every way to write one that
 * Windows 95 was asked about (shell.delete_names): what it deletes there, or
 * less.
 */

#include "host_test.h"

#include <string.h>

#include "file_named.h"

typedef struct
{
    const char *given;
    /* The folder the program is in. */
    const char *current;
    file_named_t named;
    /* An entry's path. */
    const char *plain;
} NamedCase;

static const NamedCase cases[] = {
    /* Separators. */
    {"C:\\FO", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\FO\\", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\\\\", "C:\\", FileNamedNothing, NULL},
    {"C:\\\\FO", "C:\\", FileNamedNothing, NULL},
    {"C:\\\\\\FO", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\\\\SUB", "C:\\", FileNamedEntry, "C:\\FO\\SUB"},
    {"C:\\FO\\\\\\SUB", "C:\\", FileNamedEntry, "C:\\FO\\SUB"},
    {"C:/FO", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:/FO/", "C:\\", FileNamedNothing, NULL},
    {"C://FO", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO/\\SUB", "C:\\", FileNamedEntry, "C:\\FO\\SUB"},
    /* From where the program is. */
    {"FO", "C:\\", FileNamedEntry, "C:\\FO"},
    {"FO\\", "C:\\", FileNamedNothing, NULL},
    {"\\FO", "C:\\OTHER", FileNamedEntry, "C:\\FO"},
    {"C:SUB", "C:\\FO", FileNamedEntry, "C:\\FO\\SUB"},
    {"C:", "C:\\FO\\SUB", FileNamedNothing, NULL},
    {"D:", "C:\\FO\\SUB", FileNamedNothing, NULL},
    {"C:.", "C:\\FO\\SUB", FileNamedEntry, "C:\\FO\\SUB"},
    {"C:..", "C:\\FO\\SUB", FileNamedEntry, "C:\\FO"},
    {"C:SUB\\..", "C:\\FO", FileNamedEntry, "C:\\FO"},
    {".", "C:\\FO\\SUB", FileNamedHere, NULL},
    {".\\.", "C:\\FO\\SUB", FileNamedHere, NULL},
    {"..", "C:\\FO\\SUB", FileNamedAbove, NULL},
    {"..\\.", "C:\\FO\\SUB", FileNamedAbove, NULL},
    {"SUB\\..", "C:\\FO", FileNamedAbove, NULL},
    {"..\\..", "C:\\FO\\SUB", FileNamedAbove, NULL},
    {"../..", "C:\\FO\\SUB", FileNamedAbove, NULL},
    {"SUB\\.", "C:\\FO", FileNamedEntry, "C:\\FO\\SUB"},
    {"..\\OTHER", "C:\\FO", FileNamedEntry, "C:\\OTHER"},
    {"..\\..\\FO", "C:\\FO\\SUB", FileNamedEntry, "C:\\FO"},
    /* "." and ".." on a way from the root. */
    {"C:\\FO\\.", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\FO\\SUB\\..", "C:\\", FileNamedEntry, "C:\\FO"},
    {"\\FO\\SUB\\..", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\..\\FO", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\FO\\\\..\\OTHER", "C:\\", FileNamedEntry, "C:\\FO\\OTHER"},
    /* What a file system leaves out at a name's end. */
    {"C:\\FO.", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\FO . ", "C:\\", FileNamedEntry, "C:\\FO"},
    {"C:\\FO .\\SUB ", "C:\\", FileNamedEntry, "C:\\FO\\SUB"},
    {"C:\\FO\\...", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\\ ", "C:\\", FileNamedNothing, NULL},
    /* Characters that no name has. */
    {"C:\\FO\n", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\tSUB", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO|", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO:X", "C:\\", FileNamedNothing, NULL},
    {" C:\\FO", "C:\\", FileNamedNothing, NULL},
    {"\"C:\\FO\"", "C:\\", FileNamedNothing, NULL},
    /* Patterns. */
    {"C:\\FO\\*.*", "C:\\", FileNamedPattern, NULL},
    {"*", "C:\\FO", FileNamedPattern, NULL},
    {"C:\\F?", "C:\\", FileNamedPattern, NULL},
    {"C:\\FO\\*.*\\", "C:\\", FileNamedNothing, NULL},
    /* A root, which only its own name names. */
    {"C:\\", "C:\\FO", FileNamedRoot, NULL},
    {"C:/", "C:\\FO", FileNamedRoot, NULL},
    {"\\", "C:\\FO", FileNamedRoot, NULL},
    {"C:\\\\", "C:\\", FileNamedNothing, NULL},
    {"C:\\.", "C:\\", FileNamedNothing, NULL},
    {"C:\\..", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\\..", "C:\\", FileNamedNothing, NULL},
    {"C:\\FO\\..\\", "C:\\", FileNamedNothing, NULL},
    {"C:", "C:\\", FileNamedNothing, NULL},
    {"C:.", "C:\\", FileNamedNothing, NULL},
    {".", "C:\\", FileNamedHere, NULL},
    {"..", "C:\\FO", FileNamedAbove, NULL},
};

void test_file_named(void)
{
    char full[FILE_PATH_MAX];
    char plain[FILE_PATH_MAX];
    int32_t part;

    for (size_t at = 0; at < sizeof(cases) / sizeof(cases[0]); at++) {
        const NamedCase *one = &cases[at];

        if (file_path_full(one->current, one->given, full, &part) != FilePathOk) {
            full[0] = '\0';
        }
        host_expect(one->given, file_named(one->given, full, plain) == one->named);
        if (one->plain != NULL) {
            host_expect_string(one->given, plain, one->plain);
        }
    }
}
