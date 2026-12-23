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
 * FreeDOS on the wizard's page of parts (ADR-603): the packages the CD has,
 * in the groups its FREEDOS.INI gives them, and their sources.
 */

#ifndef _FREEDOS_PARTS_H_
#define _FREEDOS_PARTS_H_

#include "parts_page.h"

extern const SetupPartsKind setup_freedos_parts;

/**
 * @brief In KB, what drive C: needs for FreeDOS, as chosen, and Forever95
 */
DWORD setup_freedos_room(const SetupState *state);

#endif
