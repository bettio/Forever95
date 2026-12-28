/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "components.h"

/* What MFC's DLLs and the accessories' own files take, as Windows 95 has them. */
#define MFC_BYTES 962352U
#define ACCESSORIES_BYTES (MFC_BYTES + 829920U)
#define WORDPAD_BYTES 424416U
#define CARDS_BYTES 148528U
#define GAMES_BYTES (CARDS_BYTES + 224128U)
#define SHARED_BYTES (173536U + 91648U + 280576U)
/* The two of them, the controls, the three network programs and what two of those share. */
#define TOOLS_BYTES (105984U + 28672U + 379152U + 66672U + 37520U + 9056U + 161280U + SHARED_BYTES)

/* A source with every file but those named. */
typedef struct
{
    const char *const *missing;
    unsigned count;
} TestSource;

static bool test_has(void *context, const SetupFile *file)
{
    const TestSource *source = context;

    for (unsigned i = 0; i < source->count; i++) {
        if (strcmp(file->name, source->missing[i]) == 0) {
            return false;
        }
    }

    return true;
}

static uint32_t place_of(const char *title)
{
    uint32_t place = 0;

    while (place < setup_components_len && strcmp(setup_components[place].title, title) != 0) {
        place++;
    }
    host_expect(title, place < setup_components_len);

    return place < setup_components_len ? place : 0;
}

static SetupPackage *part_of(const SetupPackageList *parts, const char *title)
{
    return &parts->packages[place_of(title)];
}

static bool taken(const SetupPackageList *parts, const char *title)
{
    return setup_packages_installs(parts, place_of(title));
}

/* The list as the wizard starts it: everything chosen, whatever a source has. */
static SetupPackageList all_chosen(void)
{
    SetupPackageList parts = {calloc(setup_components_len, sizeof(SetupPackage)),
                              setup_components_len};

    for (uint32_t i = 0; parts.packages != NULL && i < parts.count; i++) {
        parts.packages[i].chosen = true;
    }

    return parts;
}

static uint32_t count_taken(const SetupPackageList *parts)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < parts->count; i++) {
        count += setup_packages_installs(parts, i) ? 1U : 0U;
    }

    return count;
}

static void check_offered(SetupPackageList *parts)
{
    static const char *const no_cards[] = {"cards.dll"};
    static const char *const no_mfc[] = {"mfcuia32.dll"};
    static const char *const no_controls[] = {"comctl32.dll"};
    static const char *const no_registry[] = {"regedit.exe", "taskman.exe"};
    static const char *const no_library[] = {"msvcrt.dll", "riched32.dll"};
    TestSource everything = {NULL, 0};
    TestSource without_cards = {no_cards, 1};
    TestSource without_mfc = {no_mfc, 1};
    TestSource without_controls = {no_controls, 1};
    TestSource without_registry = {no_registry, 2};
    TestSource without_library = {no_library, 1};
    TestSource without_text_box = {no_library, 2};

    setup_components_offer(test_has, &everything, false, parts);
    host_expect_u32("components.all", count_taken(parts), setup_components_len);
    host_expect_string("components.title", parts->packages[0].title, "Calculator");
    host_expect_string("components.picture", parts->packages[0].name, "CALC");
    host_expect_u32("components.group", part_of(parts, "Solitaire")->group, SetupGames);

    setup_components_offer(test_has, &without_cards, false, parts);
    host_expect("components.cards_needed", !taken(parts, "FreeCell") && !taken(parts, "Solitaire"));
    host_expect("components.minesweeper_alone", taken(parts, "Minesweeper"));
    host_expect("components.choice_stays", part_of(parts, "FreeCell")->chosen);
    host_expect_u32("components.absent", part_of(parts, "FreeCell")->group, SETUP_GROUP_ABSENT);

    setup_components_offer(test_has, &without_mfc, false, parts);
    host_expect("components.mfc_shared", !taken(parts, "Paint") && !taken(parts, "WordPad"));
    host_expect("components.back_again", taken(parts, "FreeCell") && taken(parts, "Solitaire"));

    setup_components_offer(test_has, &without_controls, false, parts);
    host_expect("components.need_missing",
                !taken(parts, "Registry Editor") && !taken(parts, "Task List") &&
                    !taken(parts, "Common controls") && !taken(parts, "Files for other programs"));

    /* A Windows 95 CD has no C library of a later compiler's, and the rest is there. */
    setup_components_offer(test_has, &without_library, false, parts);
    host_expect("components.does_without", taken(parts, "Files for other programs"));
    setup_components_offer(test_has, &without_text_box, false, parts);
    host_expect("components.not_without_the_rest", !taken(parts, "Files for other programs"));

    setup_components_offer(test_has, &without_registry, false, parts);
    part_of(parts, "Files for other programs")->chosen = false;
    host_expect("components.need_alone", taken(parts, "Common controls"));
    host_expect_u32("components.nobody_needs",
                    setup_packages_needed_by(parts, place_of("Common controls")),
                    SETUP_PACKAGE_NONE);
    part_of(parts, "Files for other programs")->chosen = true;

    /* A CD that is not in the drive yet; and what was left out stays out. */
    part_of(parts, "Paint")->chosen = false;
    setup_components_offer(NULL, NULL, false, parts);
    host_expect_u32("components.unread", count_taken(parts), setup_components_len - 1);
    host_expect("components.left_out_stays", !taken(parts, "Paint"));
    part_of(parts, "Paint")->chosen = true;
}

static void check_needs(SetupPackageList *parts)
{
    uint32_t controls = place_of("Common controls");

    setup_components_offer(NULL, NULL, false, parts);
    parts->packages[controls].chosen = false;
    host_expect("needs.stays", setup_packages_installs(parts, controls));
    host_expect_u32("needs.first", setup_packages_needed_by(parts, controls),
                    place_of("Registry Editor"));
    part_of(parts, "Registry Editor")->chosen = false;
    host_expect_u32("needs.second", setup_packages_needed_by(parts, controls),
                    place_of("Task List"));
    part_of(parts, "Task List")->chosen = false;
    host_expect_u32("needs.third", setup_packages_needed_by(parts, controls),
                    place_of("Files for other programs"));
    part_of(parts, "Files for other programs")->chosen = false;
    host_expect("needs.none", !setup_packages_installs(parts, controls));
    part_of(parts, "Telnet")->chosen = false;
    part_of(parts, "FTP")->chosen = false;
    part_of(parts, "Tracert")->chosen = false;
    host_expect("needs.group_out",
                setup_packages_choice(parts, SetupSystemTools) == SetupChoiceNone);
    setup_packages_choose(parts, SetupSystemTools, true);
}

/* Where Windows starts the PC itself, only what Setup makes or sets something for. */
static void check_in_place(SetupPackageList *parts)
{
    TestSource everything = {NULL, 0};
    uint32_t all;

    setup_components_offer(test_has, &everything, true, parts);
    host_expect("in_place.shortcut", taken(parts, "Calculator") && taken(parts, "MS-DOS Prompt"));
    host_expect("in_place.sound", taken(parts, "Tada"));
    host_expect("in_place.nothing_to_do",
                !taken(parts, "Attrib") && !taken(parts, "Clouds") &&
                    !taken(parts, "Registry Editor") && !taken(parts, "Telnet") &&
                    !taken(parts, "Common controls") && !taken(parts, "Files for other programs"));
    setup_packages_installed(parts, SetupWallpapers, &all);
    host_expect_u32("in_place.no_wallpapers", all, 0);
    host_expect_u32("in_place.no_room", setup_components_size(parts, SETUP_EVERY_GROUP).bytes, 0);
    host_expect_u32("in_place.no_files", setup_components_size(parts, SetupAccessories).count, 0);
}

static void check_sizes(SetupPackageList *parts)
{
    SetupPackageSize size;

    setup_components_offer(NULL, NULL, false, parts);
    host_expect_u32("sizes.paint", part_of(parts, "Paint")->files.bytes, MFC_BYTES + 311808U);
    host_expect_u32("sizes.paint_files", part_of(parts, "Paint")->files.count, 7);
    /* MFC's DLLs count once, though Paint and WordPad each bring them. */
    size = setup_components_size(parts, SetupAccessories);
    host_expect_u32("sizes.accessories", size.bytes, ACCESSORIES_BYTES);
    host_expect_u32("sizes.accessories_files", size.count, 13);
    host_expect_u32("sizes.games", setup_components_size(parts, SetupGames).bytes, GAMES_BYTES);
    /* The one a source may lack counts all the same: the room is never too small. */
    host_expect_u32("sizes.shared", part_of(parts, "Files for other programs")->files.bytes,
                    SHARED_BYTES);
    host_expect_u32("sizes.tools", setup_components_size(parts, SetupSystemTools).bytes,
                    TOOLS_BYTES);

    part_of(parts, "WordPad")->chosen = false;
    host_expect_u32("sizes.without_wordpad", setup_components_size(parts, SetupAccessories).bytes,
                    ACCESSORIES_BYTES - WORDPAD_BYTES);
    /* The other way round, the DLLs are WordPad's. */
    part_of(parts, "WordPad")->chosen = true;
    part_of(parts, "Paint")->chosen = false;
    host_expect_u32("sizes.without_paint", setup_components_size(parts, SetupAccessories).bytes,
                    ACCESSORIES_BYTES - 311808U);

    /* A group left out shows what it would take, and takes nothing of the whole. */
    setup_packages_choose(parts, SetupAccessories, false);
    host_expect_u32("sizes.none_chosen", setup_components_size(parts, SetupAccessories).bytes,
                    ACCESSORIES_BYTES);
    for (uint32_t group = 0; group <= SetupSystemTools; group++) {
        setup_packages_choose(parts, group, group == SetupGames);
    }
    host_expect_u32("sizes.games_alone", setup_components_size(parts, SETUP_EVERY_GROUP).bytes,
                    GAMES_BYTES);
    setup_packages_choose(parts, SetupGames, false);
    host_expect_u32("sizes.nothing", setup_components_size(parts, SETUP_EVERY_GROUP).count, 0);
}

static void check_titles(SetupPackageList *parts)
{
    static const char *const no_mfc[] = {"mfc30.dll", "notepad.exe"};
    TestSource without_mfc = {no_mfc, 1};
    TestSource calculator_alone = {no_mfc, 2};
    char titles[48];

    setup_components_offer(NULL, NULL, false, parts);
    setup_components_titles(parts, SetupAccessories, titles, sizeof(titles));
    host_expect_string("titles.all", titles, "Calculator, Notepad, Paint and WordPad.");
    /* What is there, whether it is chosen or not. */
    setup_packages_choose(parts, SetupAccessories, false);
    setup_components_offer(test_has, &without_mfc, false, parts);
    setup_components_titles(parts, SetupAccessories, titles, sizeof(titles));
    host_expect_string("titles.two", titles, "Calculator and Notepad.");
    setup_components_offer(test_has, &calculator_alone, false, parts);
    setup_components_titles(parts, SetupAccessories, titles, sizeof(titles));
    host_expect_string("titles.one", titles, "Calculator.");
    setup_components_titles(parts, SetupAccessories, titles, 6);
    host_expect_string("titles.cut", titles, "Calcu");
}

/* Whether Setup has a picture of that name (cmake/Setup.cmake). */
static bool has_picture(const char *key)
{
    char word[16];

    snprintf(word, sizeof(word), " %s ", key);

    return strlen(key) < SETUP_PACKAGE_NAME && strstr(FOREVER95_SETUP_PICTURES, word) != NULL;
}

static void check_table(void)
{
    for (uint32_t i = 0; i < setup_component_groups_len; i++) {
        const SetupComponentGroup *group = &setup_component_groups[i];

        host_expect(group->name, has_picture(group->key));
        host_expect("table.group_said", strlen(group->name) < SETUP_GROUP_NAME &&
                                            (group->about == NULL || strlen(group->about) < 128));
    }
    for (uint32_t i = 0; i < setup_components_len; i++) {
        const SetupComponent *component = &setup_components[i];

        host_expect(component->title, has_picture(component->key) && component->files_len > 0 &&
                                          component->optional_len < component->files_len &&
                                          component->group < setup_component_groups_len);
        host_expect("table.said", strlen(component->title) < SETUP_PACKAGE_TITLE &&
                                      (component->about == NULL || strlen(component->about) < 128));
        host_expect("table.title_once", place_of(component->title) == i);
        host_expect("table.need_there",
                    component->needs == NULL || place_of(component->needs) != i);
        for (uint32_t link = 0; link < component->links_len; link++) {
            host_expect("table.link_file", component->links[link].file < component->files_len);
        }
        for (uint32_t sound = 0; sound < component->sounds_len; sound++) {
            host_expect("table.sound_file", component->sounds[sound].file < component->files_len);
        }
        for (uint32_t file = 0; file < component->files_len; file++) {
            host_expect("table.on_c", strncmp(component->files[file].folder, "C:\\", 3) == 0);
            host_expect("table.size", component->files[file].bytes > 0);
        }
    }
}

static void check_paths(void)
{
    const SetupFile *calc = &setup_components[place_of("Calculator")].files[0];
    const SetupFile *stone = &setup_components[place_of("Carved Stone")].files[0];
    char path[64];

    host_expect("components.path", setup_components_path(calc, 'C', path, sizeof(path)));
    host_expect_string("components.path_text", path, "C:\\WINDOWS\\CALC.EXE");
    host_expect("components.path_d", setup_components_path(calc, 'D', path, sizeof(path)));
    host_expect_string("components.path_d_text", path, "D:\\WINDOWS\\CALC.EXE");
    host_expect("components.path_short", !setup_components_path(calc, 'C', path, 12));
    host_expect("components.path_long", setup_components_path(stone, 'C', path, sizeof(path)));
    host_expect_string("components.path_long_text", path, "C:\\WINDOWS\\Carved Stone.bmp");
}

void test_f95_components(void)
{
    SetupPackageList parts = all_chosen();

    host_expect("components.room", parts.packages != NULL);
    if (parts.packages != NULL) {
        check_offered(&parts);
        check_needs(&parts);
        check_in_place(&parts);
        check_sizes(&parts);
        check_titles(&parts);
    }
    free(parts.packages);
    check_table();
    check_paths();
}
