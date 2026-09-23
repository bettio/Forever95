/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_SYSTEM_H_
#define _INPUT_SYSTEM_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "input_ring.h"

/**
 * @brief The ring every input driver on this machine pushes into
 *
 * Nothing consumes it yet but the input suites; the window system will
 * drain it at a safe point (ADR-080).
 */
InputRing *input_system_ring(void);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_SYSTEM_H_ */
