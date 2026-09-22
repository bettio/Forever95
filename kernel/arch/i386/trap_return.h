/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TRAP_RETURN_H_
#define _TRAP_RETURN_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Leave the kernel through the trap frame ESP points at
 *
 * Never called: it is jumped to, as a new thread's first kernel context, with
 * ESP at the frame. It restores everything the frame holds and returns to its
 * EIP, in ring 3, on the stack the frame names.
 */
void trap_return(void);

#ifdef __cplusplus
}
#endif

#endif /* _TRAP_RETURN_H_ */
