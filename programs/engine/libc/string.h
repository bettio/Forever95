/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* C's header, for an engine on a machine without a C library of its own: see math.h. */
#ifndef _ENGINE_LIBC_STRING_H_
#define _ENGINE_LIBC_STRING_H_

#include <stddef.h>

void *memcpy(void *restrict to, const void *restrict from, size_t size);
void *memset(void *to, int value, size_t size);

#endif /* _ENGINE_LIBC_STRING_H_ */
