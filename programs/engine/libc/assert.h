/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* C's header, for an engine on a machine without a C library of its own: see math.h. */
#ifndef _ENGINE_LIBC_ASSERT_H_
#define _ENGINE_LIBC_ASSERT_H_

/* What a processor holds of itself, not of its guest: the host ends where it is broken. */
#define assert(condition) ((condition) ? (void) 0 : __builtin_trap())

#endif /* _ENGINE_LIBC_ASSERT_H_ */
