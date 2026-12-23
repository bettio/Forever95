/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _STACK_NATIVE_H_
#define _STACK_NATIVE_H_

#ifdef __cplusplus
extern "C" {
#endif

/* What the files that make the door in front of NetBSD's kernel share. */

#include <sys/types.h>

/**
 * @brief One of NetBSD's errors as a NET_ERROR_*, 0 for none
 */
uint32_t stack_error_of(int error);

#ifdef __cplusplus
}
#endif

#endif /* _STACK_NATIVE_H_ */
