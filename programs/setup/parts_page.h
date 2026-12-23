/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The wizard's pages of parts to choose (ADR-603): groups of them, by what
 * they are for, in a list as Windows 95's Setup had for its own components,
 * with the room they need, the room there is, and what the selected group is.
 * The Details button opens a box on the parts of that one alone. The pages
 * share their controls, and each is told apart by its SetupPartsKind:
 * FreeDOS's packages (freedos_parts.c) and Windows' components
 * (windows_parts.c, ADR-606).
 */

#ifndef _PARTS_PAGE_H_
#define _PARTS_PAGE_H_

#include "f95setup.h"
#include "template.h"

/* What is said of a group or of a part, with its zero. */
#define SETUP_ABOUT_SIZE 128U

typedef struct SetupPartsKind
{
    /* What stands above the page's list, and above the one of a group's box. */
    const char *(*text)(const SetupState *state);
    const char *(*box_text)(DWORD group);
    /* The name of the row that offers the parts' source code, 0 for none (SetupState's sources). */
    const char *sources;
    /* Each part has a picture of its own, by its name; without, the box shows its group's. */
    BOOL own_pictures;
    /* A box lists the parts by their titles; without, in their list's order. */
    BOOL sorted;
    SetupPackageList *(*parts)(SetupState *state);
    /* The group at a place, whose key names its picture; FALSE past the last one. */
    BOOL (*group)(const SetupState *state, DWORD index, SetupGroup *group);
    /* Of the part at @p part, or of its group when that is SETUP_PACKAGE_NONE. */
    void (*about)(const SetupState *state, DWORD group, DWORD part, char *text);
    /* What a group's parts take: those chosen, or all when none is. */
    SetupPackageSize (*group_size)(const SetupState *state, DWORD group);
    /* In KB, what drive C: needs for everything chosen. */
    DWORD (*room)(const SetupState *state);
} SetupPartsKind;

/**
 * @brief Add the pages' controls to the wizard's template
 */
void setup_parts_page_items(SetupTemplate *template);

/**
 * @brief Make the list ready, at WM_INITDIALOG
 */
void setup_parts_page_start(HWND dialog);

/**
 * @brief Show the page of @p kind, or none when it is 0
 */
void setup_parts_page_show(HWND dialog, SetupState *state, const SetupPartsKind *kind);

/**
 * @brief A message to the wizard; FALSE when it is not the page's
 */
BOOL setup_parts_page_message(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

/**
 * @brief Whether drive C: has the room for what is chosen on the page shown
 */
BOOL setup_parts_page_fits(void);

#endif
