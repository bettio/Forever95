/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RESTART_H_
#define _RESTART_H_

#include <stdint.h>

/* What the restart test's server and client share (components/tests/restart.system). */
typedef struct
{
    /* The calls the server has answered since the region was last taken. */
    uint32_t served;
} RestartShared;

/* The client's calls: one counted and answered, and one that ends the server. */
#define RESTART_CALL_COUNT 1U
#define RESTART_CALL_END 2U

#endif /* _RESTART_H_ */
