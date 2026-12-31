/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VER's built entries, as KERNEL's are listed (k16_registry.h), each with the
 * bytes its arguments take (ADR-511). The rest end the task as any entry not
 * built does.
 */
#ifndef _W16HOST_VER16_REGISTRY_H_
#define _W16HOST_VER16_REGISTRY_H_

#define W16_VER_ENTRIES(X)                                                                         \
    X(6, GETFILEVERSIONINFOSIZE, W16Pascal, 8, ver16_GetFileVersionInfoSize)                       \
    X(7, GETFILEVERSIONINFO, W16Pascal, 16, ver16_GetFileVersionInfo)                              \
    X(8, VERFINDFILE, W16Pascal, 30, ver16_VerFindFile)                                            \
    X(10, VERLANGUAGENAME, W16Pascal, 8, ver16_VerLanguageName)                                    \
    X(11, VERQUERYVALUE, W16Pascal, 16, ver16_VerQueryValue)

#endif /* _W16HOST_VER16_REGISTRY_H_ */
