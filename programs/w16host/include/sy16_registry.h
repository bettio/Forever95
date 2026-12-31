/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SYSTEM's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take. Programs name the module, Windows 3.1x's
 * driver of the clock, and hardly call it.
 */
#ifndef _W16HOST_SY16_REGISTRY_H_
#define _W16HOST_SY16_REGISTRY_H_

#define W16_SYSTEM_ENTRIES(X)                                                                      \
    X(1, INQUIRESYSTEM, W16Pascal, 4, sy16_InquireSystem)                                          \
    X(6, GETSYSTEMMSECCOUNT, W16Pascal, 0, sy16_GetSystemMSecCount)

#endif /* _W16HOST_SY16_REGISTRY_H_ */
