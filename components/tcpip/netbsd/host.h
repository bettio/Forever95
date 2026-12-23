/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HOST_H_
#define _HOST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * What the layer under NetBSD's kernel asks of whoever it runs in (ADR-697),
 * in a header both sides can read: NetBSD's own headers and the component's
 * cannot be read together.
 */

/**
 * @brief Nanoseconds since some moment before the start
 */
uint64_t host_time(void);

/**
 * @brief Bytes nobody can guess
 */
void host_random(void *into, uint32_t size);

/**
 * @brief Memory for the heap, as NetHeapHost has it: on a 64 KiB boundary, or NULL
 */
void *host_take_memory(uint32_t size);
void host_give_memory(void *memory);

/**
 * @brief Write a line of the log
 */
void host_say(const char *line);

/**
 * @brief End, saying why, when nothing can go on
 */
__attribute__((noreturn)) void host_end(const char *why);

#ifdef __cplusplus
}
#endif

#endif /* _HOST_H_ */
