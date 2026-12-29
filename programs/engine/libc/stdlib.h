/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* C's header, for an engine on a machine without a C library of its own: see math.h. */
#ifndef _ENGINE_LIBC_STDLIB_H_
#define _ENGINE_LIBC_STDLIB_H_

#include <stddef.h>

void *malloc(size_t size);
void free(void *block);

#endif /* _ENGINE_LIBC_STDLIB_H_ */
