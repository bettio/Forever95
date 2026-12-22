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
 * The wizard's page on FreeDOS (ADR-603): the parts of it the CD has, by what
 * they are for, in a list as Windows 95's Setup had for its own components,
 * with the room they need, the room there is, and what the selected one is.
 * Its Details button opens a box on the packages of that one alone.
 */

#ifndef _FREEDOS_PAGE_H_
#define _FREEDOS_PAGE_H_

#include "f95setup.h"
#include "template.h"

/**
 * @brief Add the page's controls to the wizard's template
 */
void setup_freedos_page_items(SetupTemplate *template);

/**
 * @brief Fill the page's list, at WM_INITDIALOG
 */
void setup_freedos_page_start(HWND dialog, SetupState *state);

void setup_freedos_page_show(HWND dialog, SetupState *state, BOOL shown);

/**
 * @brief A message to the wizard; FALSE when it is not the page's
 */
BOOL setup_freedos_page_message(HWND dialog, SetupState *state, UINT message, WPARAM wparam,
                                LPARAM lparam);

/**
 * @brief Whether drive C: has the room for what is chosen
 */
BOOL setup_freedos_page_fits(const SetupState *state);

#endif
