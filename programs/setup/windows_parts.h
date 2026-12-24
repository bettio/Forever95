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
 * Windows 95 on the wizard's page of parts (ADR-606): the components the
 * source chosen has (components.h), in their groups, for the user to take one
 * by one. SetupState's windows is their list, each component at its own place
 * in it, and what is chosen there is what setup_install_plan takes.
 */

#ifndef _WINDOWS_PARTS_H_
#define _WINDOWS_PARTS_H_

#include "components.h"
#include "parts_page.h"

extern const SetupPartsKind setup_windows_parts;

/**
 * @brief Make the list, every component chosen and none there yet
 */
BOOL setup_windows_start(SetupState *state);

/**
 * @brief See what the source chosen has
 *
 * @return FALSE for a folder of cabinets that cannot be read now, as while its
 *         CD is not in the drive: the list then has everything
 */
BOOL setup_windows_look(SetupState *state);

/**
 * @brief Whether the source setup_windows_look saw has a file
 */
BOOL setup_windows_has(const SetupState *state, const SetupFile *file);

#endif
