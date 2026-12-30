/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TLS_H_
#define _TLS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "thread_pool.h"

/*
 * Which TLS slots of a process TlsAlloc has given out. Each thread holds its
 * own value for every slot; only who owns a slot is the process's.
 */
typedef struct TlsSlots
{
    uint32_t used[THREAD_TLS_SLOTS / 32];
} TlsSlots;

/**
 * @brief Give out the lowest free slot
 *
 * Only marks it. What a thread has put there while nobody had the slot stays
 * (ADR-1001).
 *
 * @param[out] slot_out Receives the slot
 * @return false when every slot is taken
 */
bool tls_alloc(TlsSlots *slots, uint32_t *slot_out);

/**
 * @brief Whether a value names a slot that has been given out
 *
 * @param slot Value as received, trusted for nothing
 */
bool tls_allocated(const TlsSlots *slots, uint32_t slot);

/**
 * @brief Take a slot back
 *
 * Zeroing it in every thread of the process is the caller's, which knows the
 * threads.
 *
 * @param slot Value as received, trusted for nothing
 * @return false when the slot was not given out
 */
bool tls_free(TlsSlots *slots, uint32_t slot);

#ifdef __cplusplus
}
#endif

#endif /* _TLS_H_ */
