/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"

/*
 * Each of these exists so that an image importing it loads. Reaching one is a
 * real failure and is reported as one; returning a plausible value instead
 * would move the failure to wherever the caller first relied on the answer.
 */
#define KERNEL32_DEFINE_STUB(name)                                                                 \
    void WINAPI k32_##name(void)                                                                   \
    {                                                                                              \
        process_unimplemented(#name);                                                              \
    }

KERNEL32_STUBS(KERNEL32_DEFINE_STUB)
