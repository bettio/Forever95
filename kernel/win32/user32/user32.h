/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_H_
#define _USER32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "user32_abi.h"
#include "user32_registry.h"

/*
 * The USER32 exports that have a body, which the syscall table is built from.
 * An export with none is refused at the gate like an unknown ID;
 * DispatchMessageA never needs one, since it runs in USER32's own code.
 */
#define USER32_BODIES(X)                                                                           \
    X(TranslateMessage)                                                                            \
    X(LoadCursorA)

BOOL WINAPI u32_TranslateMessage(const MSG *lpMsg);
DWORD WINAPI u32_LoadCursorA(DWORD hInstance, const char *lpCursorName);

/**
 * @brief What DispatchMessageA should call for the program's MSG (SYSCALL_DISPATCH_TARGET)
 *
 * @param msg_address The MSG's address in the program
 * @return The procedure to call in ring 3, or 0 for nothing
 */
uint32_t user32_dispatch_target(uint32_t msg_address);

/**
 * @brief Break a synchronization class on purpose (SYSCALL_GUI_CLASS_PROBE)
 *
 * Never returns: the gateway stops the kernel.
 */
void user32_class_probe(void);

#ifdef __cplusplus
}
#endif

#endif /* _USER32_H_ */
