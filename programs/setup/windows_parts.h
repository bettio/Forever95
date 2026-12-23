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
 * What the source chosen has of Windows 95's components (components.h, ADR-606).
 * SetupState's windows is their list, each component at its own place in it,
 * and what is chosen there is what setup_install_plan takes.
 */

#ifndef _WINDOWS_PARTS_H_
#define _WINDOWS_PARTS_H_

#include "f95setup.h"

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

#endif
