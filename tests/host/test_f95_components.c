/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "components.h"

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

static int component_named(const char *title)
{
    for (uint32_t i = 0; i < setup_components_len; i++) {
        if (strcmp(setup_components[i].title, title) == 0) {
            return (int) i;
        }
    }

    return -1;
}

static void check_found(void)
{
    static const char *const no_cards[] = {"cards.dll"};
    static const char *const no_mfc[] = {"mfcuia32.dll"};
    TestSource everything = {NULL, 0};
    TestSource without_cards = {no_cards, 1};
    TestSource without_mfc = {no_mfc, 1};
    uint32_t all = setup_components_len == 32 ? 0xFFFFFFFFU : (1U << setup_components_len) - 1U;
    int freecell = component_named("FreeCell");
    int solitaire = component_named("Solitaire");
    int minesweeper = component_named("Minesweeper");
    int paint = component_named("Paint");
    int wordpad = component_named("WordPad");

    host_expect("components.fit_a_word", setup_components_len <= 32);
    host_expect("components.named",
                freecell >= 0 && solitaire >= 0 && minesweeper >= 0 && paint >= 0 && wordpad >= 0);
    host_expect_u32("components.all", setup_components_found(test_has, &everything), all);
    if (freecell >= 0 && solitaire >= 0 && minesweeper >= 0 && paint >= 0 && wordpad >= 0) {
        uint32_t found = setup_components_found(test_has, &without_cards);

        host_expect("components.cards_needed",
                    (found & (1U << freecell)) == 0 && (found & (1U << solitaire)) == 0);
        host_expect("components.minesweeper_alone", (found & (1U << minesweeper)) != 0);
        found = setup_components_found(test_has, &without_mfc);
        host_expect("components.mfc_shared",
                    (found & (1U << paint)) == 0 && (found & (1U << wordpad)) == 0);
    }
}

static void check_table(void)
{
    char path[64];

    for (uint32_t i = 0; i < setup_components_len; i++) {
        const SetupComponent *component = &setup_components[i];

        host_expect("components.has_files", component->files_len > 0);
        for (uint32_t link = 0; link < component->links_len; link++) {
            host_expect("components.link_file", component->links[link].file < component->files_len);
        }
        for (uint32_t file = 0; file < component->files_len; file++) {
            host_expect("components.on_c", strncmp(component->files[file].folder, "C:\\", 3) == 0);
        }
    }
    int calculator = component_named("Calculator");

    host_expect("components.calculator", calculator >= 0);
    if (calculator >= 0) {
        const SetupFile *calc = &setup_components[calculator].files[0];

        host_expect("components.path", setup_components_path(calc, 'C', path, sizeof(path)));
        host_expect_string("components.path_text", path, "C:\\WINDOWS\\CALC.EXE");
        host_expect("components.path_d", setup_components_path(calc, 'D', path, sizeof(path)));
        host_expect_string("components.path_d_text", path, "D:\\WINDOWS\\CALC.EXE");
        host_expect("components.path_short", !setup_components_path(calc, 'C', path, 12));
    }
}

void test_f95_components(void)
{
    check_found();
    check_table();
}
