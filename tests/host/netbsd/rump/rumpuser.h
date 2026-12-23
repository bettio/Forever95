/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * NetBSD's header of what its kernel asks of the program it runs in, as that
 * program reads it: for the tests of components/tcpip/netbsd/rumpuser_locks.c,
 * which are no part of the kernel. It wants these three names defined.
 */

#ifndef _TESTS_HOST_RUMPUSER_H_
#define _TESTS_HOST_RUMPUSER_H_

#define LIBRUMPUSER
#define __dead __attribute__((noreturn))
#define __printflike(text, first) __attribute__((format(printf, text, first)))

#include "../../../../third_party/netbsd/sys/rump/include/rump/rumpuser.h"

#endif /* _TESTS_HOST_RUMPUSER_H_ */
