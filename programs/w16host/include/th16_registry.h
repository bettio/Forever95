/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take: the walk over the tasks, and the memory
 * (tool16.c). The rest end the task as any entry not built does.
 */
#ifndef _W16HOST_TH16_REGISTRY_H_
#define _W16HOST_TH16_REGISTRY_H_

#define W16_TOOLHELP_ENTRIES(X)                                                                    \
    X(63, TASKFIRST, W16Pascal, 4, th16_TaskFirst)                                                 \
    X(64, TASKNEXT, W16Pascal, 4, th16_TaskNext)                                                   \
    X(65, TASKFINDHANDLE, W16Pascal, 6, th16_TaskFindHandle)                                       \
    X(72, MEMMANINFO, W16Pascal, 4, th16_MemManInfo)

#endif /* _W16HOST_TH16_REGISTRY_H_ */
