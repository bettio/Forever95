/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The profile store, walked through Q18RES's profile phase in its order and
 * held to what Windows 95 answered there.
 */

#include "host_test.h"

#include <string.h>

#include "profile.h"

#define SECTION "W95TQ18"

static Profile profile;

/* GetProfileStringA's answer for a key, or its default, into a sized buffer. */
static uint32_t read_value(const char *key, const char *fallback, uint32_t size, char *out)
{
    const char *value = profile_get(&profile, SECTION, key);

    return profile_copy(value != NULL ? value : fallback, out, size);
}

static int32_t read_int(const char *key, int32_t fallback)
{
    const char *value = profile_get(&profile, SECTION, key);

    return value != NULL ? profile_int(value) : fallback;
}

static void expect_value(const char *key, const char *fallback, uint32_t size, uint32_t length,
                         const char *text)
{
    char out[40];

    memset(out, 'x', sizeof(out));
    host_expect_u32("profile string length", read_value(key, fallback, size, out), length);
    host_expect_string("profile string", out, text);
}

static void expect_keys(uint32_t size, uint32_t length, const char *bytes, uint32_t bytes_len)
{
    char out[40];

    memset(out, 'x', sizeof(out));
    host_expect_u32("key list length", profile_keys(&profile, SECTION, out, size), length);
    host_expect("key list bytes", memcmp(out, bytes, bytes_len) == 0);
    host_expect("nothing past the last NUL", out[bytes_len] == 'x');
}

/*
 * Q53GAME's private profile, the part the store decides: a key list cut
 * mid-key, the sections listed, numbers read in hexadecimal and wrapping, and
 * quotes taken off.
 */
static void test_private(void)
{
    static const char *const keys[] = {"name", "spaced", "quoted", "single", "num",
                                       "neg",  "hex",    "tail",   "big",    "blank"};
    char out[140];
    char quoted[16] = "\"in quotes\"";
    char single[16] = "'single'";

    profile_init(&profile);
    for (uint32_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        host_expect("a key", profile_set(&profile, "game", keys[i], "1"));
    }
    host_expect("another section", profile_set(&profile, "other", "k", "v"));

    memset(out, 'x', sizeof(out));
    host_expect_u32("keys", profile_keys(&profile, "game", out, 128), 53);
    memset(out, 'x', sizeof(out));
    host_expect_u32("keys cut", profile_keys(&profile, "GAME", out, 12), 10);
    host_expect("cut mid-key, two NULs", memcmp(out, "name\0spac\0\0", 11) == 0);
    host_expect("nothing past them", out[11] == 'x');

    memset(out, 'x', sizeof(out));
    host_expect_u32("sections", profile_sections(&profile, out, 128), 11);
    host_expect("game then other", memcmp(out, "game\0other\0\0", 12) == 0);
    memset(out, 'x', sizeof(out));
    host_expect_u32("sections cut", profile_sections(&profile, out, 8), 6);
    host_expect("game alone", memcmp(out, "game\0\0\0", 7) == 0);
    host_expect("game has keys", profile_has_section(&profile, "Game"));
    host_expect("nosuch has none", !profile_has_section(&profile, "nosuch"));

    host_expect_u32("0x10", (uint32_t) profile_int("0x10"), 16);
    host_expect_u32("4294967295", (uint32_t) profile_int("4294967295"), 0xFFFFFFFFU);
    host_expect_u32("42abc", (uint32_t) profile_int("42abc"), 42);
    host_expect_u32("-7", (uint32_t) profile_int("-7"), (uint32_t) -7);
    host_expect_u32("Cards", (uint32_t) profile_int("Cards"), 0);

    host_expect_u32("double quotes", profile_unquote(quoted, 11), 9);
    host_expect_string("in quotes", quoted, "in quotes");
    host_expect_u32("single quotes", profile_unquote(single, 8), 6);
    host_expect_string("single", single, "single");
}

/* A SYSTEM.INI as the boot carries it, with what a file may hold besides keys. */
static void test_parse(void)
{
    static Profile file;
    static const char text[] = "stray=before any section\r\n"
                               "; a comment\r\n"
                               "\r\n"
                               "  [ boot ]  \r\n"
                               "shell=CALC.EXE\r\n"
                               "\tspaced\t =  a value  \n"
                               "no equals sign\n"
                               "shell=second\n"
                               "empty=\r"
                               "=no key\n"
                               "[386Enh]\n"
                               "device=*vpicd\n"
                               "[unclosed\n"
                               "kept=yes";

    profile_init(&file);
    host_expect_u32("keys added", profile_parse(&file, (const uint8_t *) text, sizeof(text) - 1),
                    5);
    host_expect("nothing before a section", profile_get(&file, "", "stray") == NULL);
    host_expect_string("a section's name loses its blanks, and a key's first value stays",
                       profile_get(&file, "boot", "shell"), "CALC.EXE");
    host_expect_string("a key and value lose their outer blanks",
                       profile_get(&file, "BOOT", "spaced"), "a value");
    host_expect("a line with no '=' adds nothing",
                profile_get(&file, "boot", "no equals sign") == NULL);
    host_expect_string("an empty value is a key", profile_get(&file, "boot", "empty"), "");
    host_expect_string("a later section", profile_get(&file, "386enh", "device"), "*vpicd");
    host_expect_string("a section without its bracket, a last line without its end",
                       profile_get(&file, "unclosed", "kept"), "yes");

    static const char comment_key[] = "[boot]\n;shell=commented\n";

    profile_init(&file);
    host_expect_u32("a comment adds no key",
                    profile_parse(&file, (const uint8_t *) comment_key, sizeof(comment_key) - 1),
                    0);
    host_expect_u32("an empty file adds nothing", profile_parse(&file, NULL, 0), 0);
}

void test_profile(void)
{
    test_parse();

    profile_init(&profile);

    host_expect_u32("missing, default 7", (uint32_t) read_int("none", 7), 7);
    host_expect_u32("missing, default -3", (uint32_t) read_int("none", -3), (uint32_t) -3);
    expect_value("none", "def", 16, 3, "def");
    expect_value("none", "default", 4, 3, "def");
    expect_value("none", "default", 1, 0, "");
    expect_keys(16, 0, "\0", 1);

    host_expect("write k", profile_set(&profile, SECTION, "k", "v42"));
    host_expect("write n", profile_set(&profile, SECTION, "n", "12abc"));
    host_expect("write m", profile_set(&profile, SECTION, "m", " 34 "));
    expect_value("k", "def", 16, 3, "v42");
    expect_value("K", "def", 16, 3, "v42");
    expect_value("m", "def", 16, 3, " 34");
    host_expect_u32("k as a number", (uint32_t) read_int("k", 7), 0);
    host_expect_u32("n as a number", (uint32_t) read_int("n", 7), 12);
    host_expect_u32("m as a number", (uint32_t) read_int("m", 7), 34);
    expect_keys(32, 6, "k\0n\0m\0\0", 7);
    expect_keys(4, 2, "k\0\0", 3);
    expect_keys(1, 0, "\0", 1);

    host_expect("section names ignore case", profile_get(&profile, "w95tq18", "N") != NULL);

    profile_delete_key(&profile, SECTION, "k");
    expect_value("k", "gone", 16, 4, "gone");
    profile_delete_section(&profile, SECTION);
    expect_keys(32, 0, "\0", 1);
    host_expect_u32("n gone with its section", (uint32_t) read_int("n", 7), 7);

    host_expect("a value that does not fit is refused",
                !profile_set(&profile, SECTION, "long",
                             "0123456789012345678901234567890123456789012345678901234567890123"
                             "0123456789012345678901234567890123456789012345678901234567890123"
                             "0123456789012345678901234567890123456789012345678901234567890123"
                             "0123456789012345678901234567890123456789012345678901234567890123"));

    for (uint32_t index = 0; index < PROFILE_ENTRIES; index++) {
        char key[8] = {'k', (char) ('A' + index / 26), (char) ('a' + index % 26), '\0'};

        host_expect("the profile fills", profile_set(&profile, SECTION, key, "1"));
    }
    host_expect("a full profile refuses a new key", !profile_set(&profile, SECTION, "new", "1"));
    host_expect("but takes a new value for a key it has",
                profile_set(&profile, SECTION, "kAa", "2"));
    host_expect_u32("the one it took", (uint32_t) read_int("kAa", 7), 2);

    test_private();
}
