/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _OVERLAPPED_H_
#define _OVERLAPPED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* OVERLAPPED, as a program has it: what the system keeps there, how many bytes, and the event. */
typedef struct
{
    uint32_t internal;
    uint32_t internal_high;
    uint32_t offset;
    uint32_t offset_high;
    uint32_t event;
} Overlapped;

#ifdef __cplusplus
}
#endif

#endif /* _OVERLAPPED_H_ */
