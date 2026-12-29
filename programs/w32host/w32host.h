/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _W32HOST_H_
#define _W32HOST_H_

#include <stdint.h>

#include "w32host_call.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Of what a thread has in its area, how much is w32host.c's; an engine's memory is behind it. */
#define W32HOST_THREAD_SIZE 0x100U

/**
 * @brief Make a call of the kernel's, of those that it has for W32HOST alone
 *
 * What a machine does for it is in a file of the machine's own (i386.S).
 */
uint32_t w32host_call(uint32_t number, uint32_t argument);

/** @brief Where the running thread's area has what is the thread's own */
void *w32host_thread(void);

/** @brief Run the program from @p block on; its caller is the machine's first instruction */
__attribute__((noreturn)) void w32host_begin(W32HostBlock *block);

#ifdef __cplusplus
}
#endif

#endif /* _W32HOST_H_ */
