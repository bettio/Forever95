/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SYSCALL_LIMITS_H_
#define _SYSCALL_LIMITS_H_

/*
 * The most argument bytes any system DLL export takes, which sizes the gate's
 * copy of them: CreateWindowExA's twelve arguments.
 */
#define SYSCALL_MAX_ARG_BYTES 48U

#endif /* _SYSCALL_LIMITS_H_ */
