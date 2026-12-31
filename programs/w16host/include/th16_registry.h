/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take: the walk over the tasks and the memory's
 * figures (tool16.c), the modules, the global blocks and what is said of the
 * whole (walk16.c), and a program told of its faults or ended (told16.c). The rest end the task as
 * any entry not built does.
 */
#ifndef _W16HOST_TH16_REGISTRY_H_
#define _W16HOST_TH16_REGISTRY_H_

#define W16_TOOLHELP_ENTRIES(X)                                                                    \
    X(50, GLOBALHANDLETOSEL, W16Pascal, 2, th16_GlobalHandleToSel)                                 \
    X(51, GLOBALFIRST, W16Pascal, 6, th16_GlobalFirst)                                             \
    X(52, GLOBALNEXT, W16Pascal, 6, th16_GlobalNext)                                               \
    X(53, GLOBALINFO, W16Pascal, 4, th16_GlobalInfo)                                               \
    X(54, GLOBALENTRYHANDLE, W16Pascal, 6, th16_GlobalEntryHandle)                                 \
    X(55, GLOBALENTRYMODULE, W16Pascal, 8, th16_GlobalEntryModule)                                 \
    X(59, MODULEFIRST, W16Pascal, 4, th16_ModuleFirst)                                             \
    X(60, MODULENEXT, W16Pascal, 4, th16_ModuleNext)                                               \
    X(61, MODULEFINDNAME, W16Pascal, 8, th16_ModuleFindName)                                       \
    X(62, MODULEFINDHANDLE, W16Pascal, 6, th16_ModuleFindHandle)                                   \
    X(63, TASKFIRST, W16Pascal, 4, th16_TaskFirst)                                                 \
    X(64, TASKNEXT, W16Pascal, 4, th16_TaskNext)                                                   \
    X(65, TASKFINDHANDLE, W16Pascal, 6, th16_TaskFindHandle)                                       \
    X(71, SYSTEMHEAPINFO, W16Pascal, 4, th16_SystemHeapInfo)                                       \
    X(72, MEMMANINFO, W16Pascal, 4, th16_MemManInfo)                                               \
    X(75, INTERRUPTREGISTER, W16Pascal, 6, th16_InterruptRegister)                                 \
    X(76, INTERRUPTUNREGISTER, W16Pascal, 2, th16_InterruptUnRegister)                             \
    X(77, TERMINATEAPP, W16Pascal, 4, th16_TerminateApp)                                           \
    X(80, TIMERCOUNT, W16Pascal, 4, th16_TimerCount)

#endif /* _W16HOST_TH16_REGISTRY_H_ */
