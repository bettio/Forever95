/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DNS_SYS_TYPES_H_
#define _DNS_SYS_TYPES_H_

#include <stddef.h>
#include <stdint.h>

/* u_char and the like come with arpa/nameser.h. */
typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
typedef int32_t ssize_t;
typedef int64_t time_t;

#endif /* _DNS_SYS_TYPES_H_ */
