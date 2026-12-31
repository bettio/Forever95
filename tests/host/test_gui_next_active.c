/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "gui_next_active.h"

#define OUR_THREAD 11U
#define PEER_THREAD 22U

/*
 * What Windows 95 answered to Q121ACT's cases. A row has how F goes (D for
 * destroyed, H hidden, M minimized), the windows from the top, the one that was
 * active before F or a "-", and the one that is active then. A name is followed
 * by "^" for one always on top, "_" minimized, "!" disabled, "-" hidden, "t" a
 * tool window, "p" a popup, and ":O" for one that O owns. Q1 and Q2 are another
 * program's. T, the taskbar, lies over them all, and W, the desktop, under
 * them, in every case.
 */
static const char *const cases[] = {
    "D F Q1 Q2 P1 / - Q1",
    "H F Q1 Q2 P1 / - Q1",
    "M F Q1 Q2 P1 / - Q1",
    "D F P1 Q1 Q2 / Q1 Q1",
    "D F P1 Q1 Q2 / - P1",
    "D F Q1 P2 P1 Q2 / - Q1",
    "D F Q2 P1 Q1_ / - Q2",
    "D F Q1_ Q2 P1 / - Q1",
    "D P1_ F Q1 Q2 / - Q1",
    "D F Q2 P1 Q1_ / Q1 Q1",
    "D F Q1_ Q2_ P1_ / - Q1",
    "D F X! P1 Q1 Q2 / - P1",
    "D F Xt P1 Q1 Q2 / - P1",
    "D F X:O O P1 Q1 Q2 / - X",
    "D Q1 Q2 P1 F / - Q1",
    "D F P1_ Q1 Q2 / - P1",
    "H F Q1_ Q2 P1 / - Q1",
    "M F Q1_ Q2 P1 / - Q2",
    "M F Q1 Q2 P1_ / P1 Q1",
    "D Q1 F Q2 P1 / - Q2",
    "H Q1 Q2 F P1 / - Q1",
    "D Q1 Q2 F P1! / - Q1",
    "D F X! Q2 P1 Q1 / X Q2",
    "D F X- Q2 P1 Q1 / X Q2",
    "D F Q2 Xt P1 Q1 / X X",
    "D F X:O O Q2 P1 Q1 / X X",
    "D X^ F Q1 Q2 P1 / - Q1",

    /* F and its owner, both plain. */
    "D F:O O Q1 Q2 P1 / O O",
    "H F:O O Q1 Q2 P1 / O O",
    "M F:O O Q1 Q2 P1 / O O",
    "D F:O O Q1 Q2 P1 / Q1 Q1",
    "H F:O O Q1 Q2 P1 / Q1 Q1",
    "M F:O O Q1 Q2 P1 / Q1 O",
    "D F:O O Q1 Q2 P1 / - Q1",
    "H F:O O Q1 Q2 P1 / - Q1",
    "M F:O O Q1 Q2 P1 / - O",
    "D F:O Q1 O Q2 P1 / - Q2",
    "H F:O Q1 O Q2 P1 / - Q1",
    "M F:O Q1 O Q2 P1 / - Q1",
    "D Q1 F:O O Q2 P1 / Q1 Q1",
    "H Q1 F:O O Q2 P1 / Q1 Q1",
    "M Q1 F:O O Q2 P1 / Q1 Q1",
    "D F:X X:O O Q1 Q2 P1 / - Q1",
    "H F:X X:O O Q1 Q2 P1 / - Q1",
    "M F:X X:O O Q1 Q2 P1 / - X",
    "D F:O X:O O Q1 Q2 P1 / - X",
    "H F:O X:O O Q1 Q2 P1 / - X",
    "M F:O X:O O Q1 Q2 P1 / - X",
    "D F:O X:O O Q1 Q2 P1 / X X",
    "H F:O X:O O Q1 Q2 P1 / X X",
    "M F:O X:O O Q1 Q2 P1 / X X",
    "D Q1 Q2 P1 F:O O_ / - Q1",
    "H Q1 Q2 P1 F:O O_ / - Q1",
    "M Q1 Q2 P1 F:O O_ / - Q1",
    "D F^ O^ Q1 Q2 P1 / - O",
    "H F^ O^ Q1 Q2 P1 / - O",
    "M F^ O^ Q1 Q2 P1 / - Q1",
    "D O^ F Q1 Q2 P1 / O O",
    "H O^ F Q1 Q2 P1 / O O",
    "M O^ F Q1 Q2 P1 / O O",
    "D O^ F Q1! Q2! P1! / - O",
    "H O^ F Q1! Q2! P1! / - O",
    "M O^ F Q1! Q2! P1! / - O",
    "D F Q1! Q2! P1! Ot / - O",
    "H F Q1! Q2! P1! Ot / - O",
    "M F Q1! Q2! P1! Ot / - T",

    /* F a popup. */
    "D Fp:O O Q1 Q2 P1 / O O",
    "H Fp:O O Q1 Q2 P1 / O O",
    "M Fp:O O Q1 Q2 P1 / O O",
    "D Fp:O O Q1 Q2 P1 / Q1 O",
    "H Fp:O O Q1 Q2 P1 / Q1 O",
    "M Fp:O O Q1 Q2 P1 / Q1 O",
    "D Fp:O O Q1 Q2 P1 / - O",
    "H Fp:O O Q1 Q2 P1 / - O",
    "M Fp:O O Q1 Q2 P1 / - O",
    "D Fp:O Q1 O Q2 P1 / - O",
    "H Fp:O Q1 O Q2 P1 / - O",
    "M Fp:O Q1 O Q2 P1 / - Q1",
    "D Fp:X Xp:O O Q1 Q2 P1 / - X",
    "H Fp:X Xp:O O Q1 Q2 P1 / - X",
    "M Fp:X Xp:O O Q1 Q2 P1 / - X",
    "D Fp:O Xp:O O Q1 Q2 P1 / - O",
    "H Fp:O Xp:O O Q1 Q2 P1 / - O",
    "M Fp:O Xp:O O Q1 Q2 P1 / - X",
    "D Fp:O Xp:O O Q1 Q2 P1 / X O",
    "H Fp:O Xp:O O Q1 Q2 P1 / X O",
    "M Fp:O Xp:O O Q1 Q2 P1 / X X",
    "D Q1 Q2 P1 Fp:O O_ / - O",
    "H Q1 Q2 P1 Fp:O O_ / - O",
    "M Q1 Q2 P1 Fp:O O_ / - Q1",
    "D Fp:O O! Q1 Q2 P1 / - Q1",
    "H Fp:O O! Q1 Q2 P1 / - Q1",
    "M Fp:O O! Q1 Q2 P1 / - Q1",
    "D Fp:O O- Q1 Q2 P1 / - Q1",
    "H Fp:O O- Q1 Q2 P1 / - Q1",
    "M Fp:O O- Q1 Q2 P1 / - Q1",
    "D Q1 Fp Q2 P1 / - Q2",
    "H Q1 Fp Q2 P1 / - Q1",
    "M Q1 Fp Q2 P1 / - Q1",

    /* Plain again, with another of the owner's, or of another owner's between. */
    "D Q1 F:O X:O O Q2 P1 / - X",
    "H Q1 F:O X:O O Q2 P1 / - X",
    "D F:O X!:O O Q1 Q2 P1 / - Q1",
    "H F:O X!:O O Q1 Q2 P1 / - Q1",
    "D F:O O Q1! Q2! P1! / - O",
    "H F:O O Q1! Q2! P1! / - O",
    "D F:O O X:A A Q1 Q2 P1 / - X",
    "H F:O O X:A A Q1 Q2 P1 / - X",
};

typedef struct
{
    char name[4];
    char owner[4];
    GuiWindow *window;
} Named;

static GuiWindows windows;
static Named named[12];
static uint32_t named_count;

static bool usable(const GuiWindow *window)
{
    return window->visible && (window->style & WS_DISABLED) == 0;
}

static GuiWindow *window_named(const char *name)
{
    for (uint32_t index = 0; index < named_count; index++) {
        if (strcmp(named[index].name, name) == 0) {
            return named[index].window;
        }
    }

    return NULL;
}

/* The window that a word of a row tells of, made under those before it. */
static void make(const char *word)
{
    Named *made = &named[named_count++];
    GuiWindow *window = gui_window_create(&windows, 1, word[0] == 'Q' ? PEER_THREAD : OUR_THREAD);
    size_t length = word[1] >= '1' && word[1] <= '9' ? 2 : 1;

    memset(made, 0, sizeof(*made));
    memcpy(made->name, word, length);
    made->window = window;
    window->visible = true;
    for (const char *mark = word + length; *mark != '\0'; mark++) {
        if (*mark == ':') {
            memcpy(made->owner, mark + 1, strlen(mark + 1));
            break;
        }
        window->ex_style |= *mark == '^' ? WS_EX_TOPMOST : *mark == 't' ? WS_EX_TOOLWINDOW : 0U;
        window->style |= *mark == '_'   ? WS_MINIMIZE
                         : *mark == '!' ? WS_DISABLED
                         : *mark == 'p' ? WS_POPUP
                                        : 0U;
        window->visible = window->visible && *mark != '-';
    }
    gui_window_lower(&windows, window);
    window->ex_style |= strchr(word, '^') != NULL ? WS_EX_TOPMOST : 0U;
}

/* What the rule answers to a row, by name, with the row's own answer in @p wanted_out. */
static const char *answer(const char *row, char *wanted_out)
{
    char words[80];
    char previous[4] = "";
    bool order = true;
    const GuiWindow *next;

    gui_windows_init(&windows);
    named_count = 0;
    make("T^t");
    (void) snprintf(words, sizeof(words), "%s", row + 2);
    for (char *word = strtok(words, " "); word != NULL; word = strtok(NULL, " ")) {
        if (strcmp(word, "/") == 0) {
            order = false;
        } else if (order) {
            make(word);
        } else if (previous[0] == '\0') {
            (void) snprintf(previous, sizeof(previous), "%s", word);
        } else {
            (void) snprintf(wanted_out, 4, "%s", word);
        }
    }
    make("Wt");
    for (uint32_t index = 0; index < named_count; index++) {
        const GuiWindow *owner = window_named(named[index].owner);

        (void) gui_window_set_owner(&windows, named[index].window, owner != NULL ? owner->hwnd : 0);
    }

    next = gui_next_active(&windows, window_named("F"), window_named(previous),
                           row[0] == 'D'   ? GuiLeavesDestroyed
                           : row[0] == 'H' ? GuiLeavesHidden
                                           : GuiLeavesMinimized,
                           usable);
    for (uint32_t index = 0; index < named_count; index++) {
        if (named[index].window == next) {
            return named[index].name;
        }
    }

    return "none";
}

void test_gui_next_active(void)
{
    char wanted[4];

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        const char *next = answer(cases[index], wanted);

        host_expect_string(cases[index], next, wanted);
    }
    host_expect_string("with nothing else, the desktop", answer("D F / - W", wanted), wanted);
    host_expect_string("and hidden, that too", answer("H F / - W", wanted), wanted);
    host_expect_string("but the taskbar for one that is minimized", answer("M F / - T", wanted),
                       wanted);
}
