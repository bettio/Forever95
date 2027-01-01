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

typedef struct
{
    const char *command_line;
    file_path_error_t error;
    const char *program;
} ProgramCase;

/* One way to write a path, out of all that a file system takes for the same. */
static void test_plain(void)
{
    static const char *const same[] = {"C:\\A b\\C.d",   "C:\\A b\\\\C.d",   "C:\\\\A b\\C.d",
                                       "C:\\A b.\\C.d.", "C:\\A b  .\\C.d ", "C:\\A b\\C.d\\"};
    static const char *const never[] = {
        "C:\\A\\ \\B", "C:\\..", "C:\\A\\. .", "C:\\A*",  "C:\\A?",  "C:\\A:B",  "C:\\A|",
        "C:\\A<",      "C:\\A>", "C:\\A\"",    "C:\\A/B", "C:\\A\n", "C:\\\x1F", "C:\\A\tB\\C"};
    char plain[FILE_PATH_MAX];

    for (size_t at = 0; at < sizeof(same) / sizeof(same[0]); at++) {
        host_expect(same[at], file_path_plain(same[at], plain));
        host_expect_string(same[at], plain, "C:\\A b\\C.d");
    }
    for (size_t at = 0; at < sizeof(never) / sizeof(never[0]); at++) {
        host_expect(never[at], !file_path_plain(never[at], plain));
    }
    host_expect("a root", file_path_plain("d:\\", plain));
    host_expect_string("stays one", plain, "d:\\");
    host_expect("letters past the plain ones are a name's", file_path_letter((char) 0xE9));
    host_expect("a blank is too", file_path_letter(' ') && !file_path_letter('\0'));
}

/* How a command line names its program (Q54PROC's quoted path, WinExec's bare ones). */
static void test_program_names(void)
{
    static const ProgramCase cases[] = {
        {"\"C:\\APP.EXE\" /child 00000001", FilePathOk, "C:\\APP.EXE"},
        {"C:\\W95T\\NOPE.EXE", FilePathOk, "C:\\W95T\\NOPE.EXE"},
        {"  OUT\\BIN\\Q54PROC.EXE /child 4", FilePathOk, "OUT\\BIN\\Q54PROC.EXE"},
        {"\"C:\\Program Files\\x.exe\" -a", FilePathOk, "C:\\Program Files\\x.exe"},
        {"\"C:\\open", FilePathOk, "C:\\open.EXE"},
        {"notepad readme.txt", FilePathOk, "notepad.EXE"},
        {"C:\\DIR.D\\NAME", FilePathOk, "C:\\DIR.D\\NAME.EXE"},
        {"\t", FilePathEmpty, ""},
        {"\"\"", FilePathEmpty, ""},
    };
    char out[FILE_PATH_MAX];
    char long_name[FILE_PATH_MAX + 8];

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        file_path_error_t error = file_path_program(cases[i].command_line, out);

        host_expect_u32(cases[i].command_line, error, cases[i].error);
        if (error == FilePathOk) {
            host_expect(cases[i].command_line, strcmp(out, cases[i].program) == 0);
        }
    }

    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    host_expect_u32("a name longer than a path", file_path_program(long_name, out),
                    FilePathTooLong);
    long_name[FILE_PATH_MAX - 3] = '\0';
    host_expect_u32("no room left for .EXE", file_path_program(long_name, out), FilePathTooLong);

    host_expect("a name in the root", strcmp(file_path_root_name("C:\\APP.EXE"), "APP.EXE") == 0);
    host_expect("in lower case", strcmp(file_path_root_name("c:\\x"), "x") == 0);
    host_expect("not the root itself", file_path_root_name("C:\\") == NULL);
    host_expect("not below a directory", file_path_root_name("C:\\W95T\\NOPE.EXE") == NULL);
    host_expect("not on another drive", file_path_root_name("D:\\APP.EXE") == NULL);
}

/*
 * Q55FILE path259 and path260: a full path of 259 characters resolves, one of
 * 260 does not, nor 259 with a '\' after them; a long name fills a path to
 * its last character.
 */
static void test_lengths(void)
{
    char name[FILE_PATH_MAX + 8];
    char out[FILE_PATH_MAX];
    int32_t part;

    memset(name, 'n', sizeof(name));
    memcpy(name, "C:\\W95T\\", 8);
    name[259] = '\0';
    host_expect_u32("259 characters", file_path_full("C:\\", name, out, &part), FilePathOk);
    host_expect_u32("all of them kept", (uint32_t) strlen(out), 259);
    host_expect_u32("the last name's start", (uint32_t) part, 8);
    name[259] = '\\';
    name[260] = '\0';
    host_expect_u32("259 and a separator", file_path_full("C:\\", name, out, &part),
                    FilePathTooLong);
    name[259] = 'n';
    host_expect_u32("260 characters", file_path_full("C:\\", name, out, &part), FilePathTooLong);
    name[259] = '\0';
    host_expect_u32("relative, 259 in all", file_path_full("C:\\W95T", name + 8, out, &part),
                    FilePathOk);
}

/* What one name gives, from a current and a start directory. */
static void expect_from(const char *label, const char *current, const char *started,
                        const char *name, const char *expected)
{
    char out[FILE_PATH_MAX];
    int32_t part;

    host_expect(label, file_path_full_from(current, started, name, out, sizeof(out), &part) ==
                               FilePathOk &&
                           strcmp(out, expected) == 0);
}

/*
 * Q72FLOP cwd: a name relative to another drive takes the directory the
 * program started in when that is on the drive, and the drive's root
 * otherwise; the current drive keeps its own directory.
 */
static void test_other_drives(void)
{
    expect_from("full_cx", "D:\\SUB", "C:\\W95T", "C:X", "C:\\W95T\\X");
    expect_from("C: alone from D:", "D:\\SUB", "C:\\W95T", "C:", "C:\\W95T");
    expect_from("in either case", "d:\\SUB", "c:\\W95T", "c:x", "c:\\W95T\\x");
    expect_from("the directory's spelling", "c:\\w95t\\sub", "C:\\W95T", "C:", "c:\\w95t\\sub");
    expect_from("the start's spelling", "D:\\SUB", "c:\\w95t", "C:X", "c:\\w95t\\X");
    expect_from("back_on_c D:X", "C:\\W95T", "C:\\W95T", "D:X", "D:\\X");
    expect_from("back_on_c D:", "C:\\W95T", "C:\\W95T", "D:", "D:\\");
    expect_from("on_a D:X", "D:\\SUB", "C:\\W95T", "D:X", "D:\\SUB\\X");
    expect_from("the current drive first", "C:\\W95T\\SUB", "C:\\W95T", "C:X", "C:\\W95T\\SUB\\X");
    expect_from("started in a root", "D:\\SUB", "C:\\", "C:X", "C:\\X");
    expect_from("no start", "D:\\SUB", NULL, "C:X", "C:\\X");
    expect_from("a rooted name", "D:\\SUB", "C:\\W95T", "C:\\X", "C:\\X");
    expect_from("up from the start", "D:\\SUB", "C:\\W95T", "C:..\\X", "C:\\X");
}

/* No path has one of these in it, whatever is asked of it (Q138ODD); a pattern has its own. */
static void test_bad_letters(void)
{
    static const char *const bad[] = {"C:\\FO\n",   "C:\\FO\tX", "C:\\FO\n\\*.*", "FO\x01", "\n",
                                      "C:\\FO\x1F", "C:\\FO|",   "C:\\<FO",       ">"};
    static const char *const good[] = {"C:\\FO \\*.*",  "C:\\FO?",  "FO\x7F",
                                       "C:\\\xE9t\xE9", "C:\\FO:X", "\"C:\\FO\""};
    char full[FILE_PATH_MAX];
    int32_t part;

    for (size_t at = 0; at < sizeof(bad) / sizeof(bad[0]); at++) {
        host_expect(bad[at], file_path_full("C:\\", bad[at], full, &part) == FilePathBad);
    }
    for (size_t at = 0; at < sizeof(good) / sizeof(good[0]); at++) {
        host_expect(good[at], file_path_full("C:\\", good[at], full, &part) == FilePathOk);
    }
    host_expect("nothing is no name either",
                file_path_full("C:\\", "", full, &part) == FilePathEmpty);

    /* A computer's name and a share's, or none of this one's. */
    host_expect("a share",
                file_path_full("C:\\", "\\\\FO/SUB\\A.TXT", full, &part) == FilePathRemote);
    host_expect_string("as it is", full, "\\\\FO\\SUB\\A.TXT");
    host_expect("its last name", part == 9);
    host_expect("a computer alone", file_path_full("C:\\", "\\\\FO", full, &part) == FilePathBad);
    host_expect("and no share", file_path_full("C:\\", "\\\\FO\\", full, &part) == FilePathBad);
    host_expect("two after a drive",
                file_path_full("C:\\", "C:\\\\FO", full, &part) == FilePathOk &&
                    file_path_elsewhere(full));
    host_expect("a root with two", file_path_full("C:\\", "C:\\\\", full, &part) == FilePathOk &&
                                       !file_path_elsewhere(full) &&
                                       !file_path_elsewhere("C:\\FO"));
}

void test_file_path(void)
{
    test_program_names();
    test_plain();
    test_bad_letters();
    test_lengths();
    test_other_drives();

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
