/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETBSD_LAYER_H_
#define _NETBSD_LAYER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * NetBSD's kernel believes that it has one processor, which the fiber that
 * runs its code holds. A fiber that is to wait gives it up first, or the
 * others wait for ever.
 */

/**
 * @brief Give the processor up, and the kernel's big lock with it
 *
 * @param interlock The mutex a condition is waited for with, or NULL
 * @return How deeply the big lock was held, which netbsd_take_back() needs
 */
int netbsd_let_go(void *interlock);
void netbsd_take_back(int locks, void *interlock);

#ifdef __cplusplus
}
#endif

#endif /* _NETBSD_LAYER_H_ */
