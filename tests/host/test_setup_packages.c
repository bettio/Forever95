/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "packages.h"

#define EXPECT_SIZE(what, size, wanted_bytes, wanted_count)                                        \
    do {                                                                                           \
        SetupPackageSize got = size;                                                               \
        host_expect_u32(what, got.bytes, wanted_bytes);                                            \
        host_expect_u32(what, got.count, wanted_count);                                            \
    } while (0)

static const char listing[] = "; what this CD carries\r\n"
                              "[FreeDOS]\r\nVersion=1.4\r\n\r\n"
                              "[Groups]\r\nDISK=Disk tools\r\nFILES=File and text commands\r\n\r\n"
                              "[Packages]\r\n"
                              "KERNEL=ALWAYS 300 3 7000 40\r\n"
                              "FDISK=DISK 1000 10 20 2\r\n"
                              "FIND=FILES 50 1 0 0\r\n"
                              "FORMAT=DISK 24 4 5 6\r\n"
                              "[Commands]\r\n"
                              "FIND=LOOK HERE EDIT/FIND/FIND.COM\r\n"
                              "FDISK=CHESS FOLDER GAMES/CHESS/CHESS.EXE\r\n"
                              "FIND=LOOK2 HERE BIN/FIND2.COM\r\n";
static const uint32_t listing_length = sizeof(listing) - 1;

static void check_groups(void)
{
    char name[SETUP_GROUP_NAME];

    host_expect("packages.first_group", setup_packages_group(listing, listing_length, 0, name));
    host_expect_string("packages.first_group_name", name, "Disk tools");
    host_expect("packages.second_group", setup_packages_group(listing, listing_length, 1, name));
    host_expect_string("packages.second_group_name", name, "File and text commands");
    host_expect("packages.no_third", !setup_packages_group(listing, listing_length, 2, name));
}

static void check_packages(void)
{
    static const char *const names[] = {"KERNEL", "FDISK", "FIND", "FORMAT"};
    static const uint32_t groups[] = {SETUP_GROUP_ALWAYS, 0, 1, 0};
    SetupPackage package;
    uint32_t cursor = 0;

    for (uint32_t i = 0; i < 4; i++) {
        host_expect_u32("packages.next",
                        setup_packages_next(listing, listing_length, &cursor, &package),
                        SetupPackagesOk);
        host_expect_string("packages.name", package.name, names[i]);
        host_expect_u32("packages.group", package.group, groups[i]);
        host_expect("packages.always_chosen",
                    setup_packages_chosen(&package, 0) == (groups[i] == SETUP_GROUP_ALWAYS));
        host_expect("packages.chosen", setup_packages_chosen(&package, 1U) == (groups[i] != 1));
        host_expect("packages.all_chosen", setup_packages_chosen(&package, 3U));
        if (i == 1) {
            EXPECT_SIZE("packages.files", package.files, 1000, 10);
            EXPECT_SIZE("packages.sources", package.sources, 20, 2);
        }
    }
    host_expect_u32("packages.end", setup_packages_next(listing, listing_length, &cursor, &package),
                    SetupPackagesEnd);
}

static void check_sizes(void)
{
    EXPECT_SIZE("packages.size_group", setup_packages_size(listing, listing_length, 0, false), 1024,
                14);
    EXPECT_SIZE("packages.size_sources", setup_packages_size(listing, listing_length, 0, true),
                1049, 22);
    EXPECT_SIZE("packages.size_always",
                setup_packages_size(listing, listing_length, SETUP_GROUP_ALWAYS, true), 7300, 43);
    EXPECT_SIZE("packages.size_none", setup_packages_size(listing, listing_length, 5, true), 0, 0);
    /* 10 files of 1000 bytes in clusters of 8 KB may take 10 of them. */
    host_expect_u32("packages.room", setup_packages_room((SetupPackageSize) {10000, 10}, 8192), 90);
    host_expect_u32("packages.room_small", setup_packages_room((SetupPackageSize) {10000, 10}, 512),
                    15);
}

static void check_commands(void)
{
    SetupCommand command;
    uint32_t cursor = 0;

    host_expect_u32("packages.command",
                    setup_packages_command(listing, listing_length, "FIND", &cursor, &command),
                    SetupPackagesOk);
    host_expect_string("packages.command_name", command.name, "LOOK");
    host_expect_string("packages.command_program", command.program, "EDIT/FIND/FIND.COM");
    host_expect("packages.command_here", !command.in_its_folder);
    host_expect_u32("packages.command_second",
                    setup_packages_command(listing, listing_length, "FIND", &cursor, &command),
                    SetupPackagesOk);
    host_expect_string("packages.command_second_name", command.name, "LOOK2");
    host_expect_u32("packages.command_end",
                    setup_packages_command(listing, listing_length, "FIND", &cursor, &command),
                    SetupPackagesEnd);
    cursor = 0;
    host_expect_u32("packages.command_in_folder",
                    setup_packages_command(listing, listing_length, "FDISK", &cursor, &command),
                    SetupPackagesOk);
    host_expect("packages.command_folder", command.in_its_folder);
    cursor = 0;
    host_expect_u32("packages.no_command",
                    setup_packages_command(listing, listing_length, "FORMAT", &cursor, &command),
                    SetupPackagesEnd);
}

static void expect_bad_command(const char *what, const char *line)
{
    char text[160] = "[Commands]\r\n";
    SetupCommand command;
    uint32_t cursor = 0;

    strcat(text, line);
    host_expect_u32(what,
                    setup_packages_command(text, (uint32_t) strlen(text), "A", &cursor, &command),
                    SetupPackagesBad);
}

static void expect_target(const char *what, const char *name, const char *wanted)
{
    char out[64] = "";

    host_expect(what, setup_packages_target(name, (uint32_t) strlen(name), "C:\\FREEDOS", out,
                                            sizeof(out)));
    host_expect_string(what, out, wanted);
}

/* Where FDNPKG.CFG puts what is no part of FreeDOS's own folder. */
static void check_places(void)
{
    char out[32];

    expect_target("packages.place_game", "GAMES/ZMIY/ZMIY.EXE", "C:\\GAMES\\ZMIY\\ZMIY.EXE");
    expect_target("packages.place_editor", "edit/uhex/uhex.com", "C:\\APPS\\UHEX\\UHEX.COM");
    expect_target("packages.place_sound", "SOUND/DOSMID/DOSMID.EXE",
                  "C:\\APPS\\DOSMID\\DOSMID.EXE");
    expect_target("packages.place_application", "APPS/A.EXE", "C:\\APPS\\A.EXE");
    expect_target("packages.place_utility", "UTIL/TESTDISK/A.TXT", "C:\\UTIL\\TESTDISK\\A.TXT");
    expect_target("packages.place_own", "DOC/GAMES/A.TXT", "C:\\FREEDOS\\DOC\\GAMES\\A.TXT");
    /* 14 characters and their end. */
    host_expect("packages.place_fits",
                setup_packages_target("GAMES/AB.EX", 11, "C:\\FREEDOS", out, 15));
    host_expect("packages.place_too_long",
                !setup_packages_target("GAMES/AB.EX", 11, "C:\\FREEDOS", out, 14));
    host_expect("packages.place_above",
                !setup_packages_target("GAMES/../A.EXE", 14, "C:\\FREEDOS", out, sizeof(out)));
    host_expect("packages.link", setup_packages_is_link("LINKS/UHEX.BAT", 14) &&
                                     setup_packages_is_link("batlinks/A.BAT", 14));
    host_expect("packages.no_link", !setup_packages_is_link("BIN/LINKS/A.BAT", 15) &&
                                        !setup_packages_is_link("LINKS", 5));
}

static void check_targets(void)
{
    static const char mixed[] = "BIN/HimemX.exe";
    char out[32];

    host_expect("packages.source", setup_packages_is_source("SOURCE/FDISK/MAIN.C", 19) &&
                                       setup_packages_is_source("source/x", 8));
    host_expect("packages.no_source", !setup_packages_is_source("DOC/SOURCE/A.TXT", 16) &&
                                          !setup_packages_is_source("SOURCE", 6) &&
                                          !setup_packages_is_source("SOURCES.TXT", 11));
    host_expect("packages.target",
                setup_packages_target(mixed, 14, "C:\\FREEDOS", out, sizeof(out)));
    host_expect_string("packages.target_name", out, "C:\\FREEDOS\\BIN\\HIMEMX.EXE");
    /* 25 characters and their end. */
    host_expect("packages.target_fits", setup_packages_target(mixed, 14, "C:\\FREEDOS", out, 26));
    host_expect("packages.target_too_long",
                !setup_packages_target(mixed, 14, "C:\\FREEDOS", out, 25));
    host_expect("packages.target_no_room",
                !setup_packages_target(mixed, 14, "C:\\FREEDOS", out, 4));
    host_expect("packages.target_above",
                !setup_packages_target("../KERNEL.SYS", 13, "C:\\FREEDOS", out, sizeof(out)));
    host_expect("packages.target_long_name",
                !setup_packages_target("BIN/LONGNAMES.COM", 17, "C:\\FREEDOS", out, sizeof(out)));
}

static void expect_bad(const char *what, const char *line)
{
    char text[160] = "[Groups]\r\nDISK=Disk tools\r\n[Packages]\r\n";
    SetupPackage package;
    uint32_t cursor = 0;

    strcat(text, line);
    host_expect_u32(what, setup_packages_next(text, (uint32_t) strlen(text), &cursor, &package),
                    SetupPackagesBad);
}

static void check_bad(void)
{
    expect_bad("packages.no_group", "FDISK=NOWHERE 1 2 3 4\r\n");
    expect_bad("packages.part_of_a_group", "FDISK=DIS 1 2 3 4\r\n");
    expect_bad("packages.no_key", "FDISK\r\n");
    expect_bad("packages.long_name", "NINECHARS=DISK 1 2 3 4\r\n");
    expect_bad("packages.short_line", "FDISK=DISK 1 2 3\r\n");
    expect_bad("packages.long_line", "FDISK=DISK 1 2 3 4 5\r\n");
    expect_bad("packages.no_number", "FDISK=DISK 1 x 3 4\r\n");
    expect_bad_command("packages.command_where", "A=ZMIY THERE GAMES/A.EXE\r\n");
    expect_bad_command("packages.command_where_longer", "A=ZMIY HEREBY GAMES/A.EXE\r\n");
    expect_bad_command("packages.command_short", "A=ZMIY FOLDER\r\n");
    expect_bad_command("packages.command_long", "A=ZMIY FOLDER GAMES/A.EXE B\r\n");
    expect_bad_command("packages.command_long_name", "A=NINECHARS HERE GAMES/A.EXE\r\n");
}

void test_setup_packages(void)
{
    check_groups();
    check_packages();
    check_sizes();
    check_commands();
    check_places();
    check_targets();
    check_bad();
}
