/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WSOCK32_REQUESTS_H_
#define _WSOCK32_REQUESTS_H_

/* The names a program asked for with a message, as the rest of the DLL has them (ADR-713). */

#include "network.h"

/** @brief What the DLL's load and its end do for them */
void requests_start(void);
void requests_end(void);

/** @brief Tell of each still under way to try again: the program is done with Winsock (Q114ASV) */
void requests_cancel(void);

#endif /* _WSOCK32_REQUESTS_H_ */
