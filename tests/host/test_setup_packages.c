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
                              "FDISK=DISK 1000 10 20 2 Fdisk, a tool\r\n"
                              "FIND=FILES 50 1 0 0 Find\r\n"
                              "FORMAT=DISK 24 4 5 6 Format\r\n"
                              "[Needs]\r\nFIND=FORMAT\r\n"
                              "[Commands]\r\n"
                              "FIND=LOOK HERE EDIT/FIND/FIND.COM\r\n"
                              "FDISK=CHESS FOLDER GAMES/CHESS/CHESS.EXE\r\n"
                              "FIND=LOOK2 HERE BIN/FIND2.COM\r\n";
static const uint32_t listing_length = sizeof(listing) - 1;

static void check_groups(void)
{
    SetupGroup group;

    host_expect("packages.first_group", setup_packages_group(listing, listing_length, 0, &group));
    host_expect_string("packages.first_group_key", group.key, "DISK");
    host_expect_string("packages.first_group_name", group.name, "Disk tools");
    host_expect("packages.second_group", setup_packages_group(listing, listing_length, 1, &group));
    host_expect_string("packages.second_group_key", group.key, "FILES");
    host_expect_string("packages.second_group_name", group.name, "File and text commands");
    host_expect("packages.no_third", !setup_packages_group(listing, listing_length, 2, &group));
}

/* A longer key or name than there is room for is cut, not written past it. */
static void check_long_group(void)
{
    static const char text[] =
        "[Groups]\r\n"
        "NINECHARS=A name that is longer than the room a group has for it.\r\n";
    SetupGroup group;

    host_expect("packages.long_group", setup_packages_group(text, sizeof(text) - 1, 0, &group));
    host_expect_string("packages.long_group_key", group.key, "NINECHAR");
    host_expect_u32("packages.long_group_name", (uint32_t) strlen(group.name),
                    SETUP_GROUP_NAME - 1);
}

static SetupPackage packages[4];
static SetupPackageList list = {packages, 4};

static void read_list(void)
{
    host_expect("packages.read", setup_packages_read(listing, listing_length, &list));
}

static void check_packages(void)
{
    static const char *const names[] = {"KERNEL", "FDISK", "FIND", "FORMAT"};
    static const uint32_t groups[] = {SETUP_GROUP_ALWAYS, 0, 1, 0};

    host_expect_u32("packages.count", setup_packages_count(listing, listing_length), 4);
    host_expect_u32("packages.count_none", setup_packages_count("[Groups]\r\nA=B\r\n", 15), 0);
    read_list();
    for (uint32_t i = 0; i < 4; i++) {
        host_expect_string("packages.name", packages[i].name, names[i]);
        host_expect_u32("packages.group", packages[i].group, groups[i]);
        host_expect("packages.chosen_at_first", packages[i].chosen);
        host_expect_u32("packages.needs", packages[i].needs, i == 2 ? 3 : SETUP_PACKAGE_NONE);
    }
    host_expect_string("packages.title", packages[1].title, "Fdisk, a tool");
    host_expect_string("packages.no_title", packages[0].title, "");
    EXPECT_SIZE("packages.files", packages[1].files, 1000, 10);
    EXPECT_SIZE("packages.sources", packages[1].sources, 20, 2);
}

/*
 * DISK has FDISK and FORMAT, FILES has FIND, and KERNEL is no choice. FIND,
 * which needs FORMAT, is out of the way here.
 */
static void check_choice(void)
{
    uint32_t all;

    read_list();
    packages[2].needs = SETUP_PACKAGE_NONE;
    host_expect_u32("packages.installed_of_all", setup_packages_installed(&list, 0, &all), 2);
    host_expect_u32("packages.all_of_them", all, 2);
    host_expect_u32("packages.choice_all", setup_packages_choice(&list, 0), SetupChoiceAll);
    host_expect_u32("packages.choice_of_no_group", setup_packages_choice(&list, 5),
                    SetupChoiceNone);
    EXPECT_SIZE("packages.group_size", setup_packages_group_size(&list, 0), 1024, 14);

    packages[3].chosen = false;
    host_expect("packages.one_left_out",
                setup_packages_installs(&list, 1) && !setup_packages_installs(&list, 3));
    host_expect_u32("packages.choice_part", setup_packages_choice(&list, 0), SetupChoicePart);
    host_expect_u32("packages.one_of_two", setup_packages_installed(&list, 0, &all), 1);
    host_expect_u32("packages.two_still", all, 2);
    EXPECT_SIZE("packages.group_size_part", setup_packages_group_size(&list, 0), 1000, 10);
    EXPECT_SIZE("packages.installed", setup_packages_installed_size(&list, false), 1350, 14);
    EXPECT_SIZE("packages.installed_sources", setup_packages_installed_size(&list, true), 8370, 56);

    setup_packages_choose(&list, 0, false);
    host_expect_u32("packages.choice_none", setup_packages_choice(&list, 0), SetupChoiceNone);
    host_expect_u32("packages.other_group_stays", setup_packages_choice(&list, 1), SetupChoiceAll);
    /* What it would take, while it takes nothing. */
    EXPECT_SIZE("packages.group_size_none", setup_packages_group_size(&list, 0), 1024, 14);

    setup_packages_choose(&list, SETUP_GROUP_ALWAYS, false);
    host_expect("packages.always_installed", setup_packages_installs(&list, 0));
    setup_packages_choose(&list, 0, true);
    host_expect("packages.group_chosen",
                setup_packages_installs(&list, 1) && setup_packages_installs(&list, 3));
}

/* FIND needs FORMAT: with FIND chosen, FORMAT is installed whatever was chosen for it. */
static void check_needs(void)
{
    read_list();
    setup_packages_choose(&list, 0, false);
    host_expect("packages.needed_comes", setup_packages_installs(&list, 3));
    host_expect_u32("packages.needed_by", setup_packages_needed_by(&list, 3), 2);
    host_expect_u32("packages.needed_by_none", setup_packages_needed_by(&list, 1),
                    SETUP_PACKAGE_NONE);
    host_expect_u32("packages.needed_part", setup_packages_choice(&list, 0), SetupChoicePart);
    EXPECT_SIZE("packages.needed_size", setup_packages_installed_size(&list, false), 374, 8);
    packages[2].chosen = false;
    host_expect("packages.needed_no_more", !setup_packages_installs(&list, 3));
    host_expect_u32("packages.needed_by_no_more", setup_packages_needed_by(&list, 3),
                    SETUP_PACKAGE_NONE);
}

/* What a box's Cancel does. */
static void check_kept(void)
{
    read_list();
    packages[1].chosen = false;
    setup_packages_keep(&list);
    packages[1].chosen = true;
    packages[3].chosen = false;
    setup_packages_put_back(&list);
    host_expect("packages.put_back",
                !packages[1].chosen && packages[2].chosen && packages[3].chosen);
}

static void check_room(void)
{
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
    SetupPackageList bad = {packages, 1};

    strcat(text, line);
    host_expect_u32(what, setup_packages_count(text, (uint32_t) strlen(text)), 1);
    host_expect(what, !setup_packages_read(text, (uint32_t) strlen(text), &bad));
}

/* A line longer than any the CD has counts as a package, and is no good one. */
static void check_long_line(void)
{
    static const char text[] =
        "[Groups]\r\nDISK=Disk tools\r\n[Packages]\r\n"
        "FDISK=DISK 1 2 3 4 A title that goes on and on, past the room the wizard has for one, "
        "and then past the end of all that a line of the list may hold\r\n"
        "FORMAT=DISK 1 2 3 4 Format\r\n";
    SetupPackageList two = {packages, 2};

    host_expect_u32("packages.count_with_long_line", setup_packages_count(text, sizeof(text) - 1),
                    2);
    host_expect("packages.long_line_read", !setup_packages_read(text, sizeof(text) - 1, &two));
}

static void check_bad(void)
{
    expect_bad("packages.no_group", "FDISK=NOWHERE 1 2 3 4\r\n");
    expect_bad("packages.part_of_a_group", "FDISK=DIS 1 2 3 4\r\n");
    expect_bad("packages.no_key", "FDISK\r\n");
    expect_bad("packages.long_name", "NINECHARS=DISK 1 2 3 4\r\n");
    expect_bad("packages.short_line", "FDISK=DISK 1 2 3\r\n");
    expect_bad("packages.number_with_more", "FDISK=DISK 1 2 3 4x\r\n");
    expect_bad("packages.needs_no_package", "FDISK=DISK 1 2 3 4\r\n[Needs]\r\nFDISK=OTHER\r\n");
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
    check_long_group();
    check_packages();
    check_choice();
    check_needs();
    check_kept();
    check_room();
    check_commands();
    check_places();
    check_targets();
    check_long_line();
    check_bad();
}
