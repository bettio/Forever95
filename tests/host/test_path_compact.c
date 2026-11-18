/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PathSetDlgItemPath's cuts on Q80SHL's paths, measured here at 6 pixels a
 * character so each width is a number of characters: the rules are the
 * measured ones, the pixels the dialog font's (the Q80SHL test holds those).
 */

#include "host_test.h"

#include <stddef.h>

#include "path_compact.h"

static int32_t six_each(const char *text, uint32_t length, void *context)
{
    (void) text;
    (void) context;

    return (int32_t) length * 6;
}

static void expect(const char *what, const char *path, int32_t characters, const char *want)
{
    char out[300];

    path_compact(path, characters * 6, six_each, NULL, out, sizeof(out));
    host_expect_string(what, out, want);
}

void test_path_compact(void)
{
    const char *deep = "C:\\W95T\\TMP\\ONE\\TWO\\THREE\\FOUR\\FIVE\\SIX\\FILE.TXT";
    const char *saved = "C:\\My Documents\\Saved Registry Settings.reg";

    expect("whole once it fits", deep, 48, deep);
    expect("folders cut at any character", deep, 21, "C:\\W95T\\T...\\FILE.TXT");
    expect("as much of the folders as fits", deep, 38,
           "C:\\W95T\\TMP\\ONE\\TWO\\THREE\\...\\FILE.TXT");
    expect("the drive and the name", deep, 15, "C:\\...\\FILE.TXT");
    expect("never less than the name", deep, 0, "...\\FILE.TXT");
    expect("a long name stays whole", saved, 20, "...\\Saved Registry Settings.reg");
    expect("a name with no folder is cut at its end", "FILE.TXT", 6, "FIL...");
    expect("to nothing", "FILE.TXT", 0, "");
    expect("a root is whole or nothing", "C:\\", 0, "");
    expect("a root that fits", "C:\\", 3, "C:\\");
    expect("an empty path stays empty", "", 0, "");
}
