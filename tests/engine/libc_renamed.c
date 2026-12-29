/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The functions that an engine in a program of ours has for a C library's
 * (programs/engine/libc), under names of their own, so that test_libc.c can
 * hold them to this machine's. They are a PC's instructions.
 */
#if defined(__x86_64__) || defined(__i386__)

#define atan2 libc_atan2
#define ceil libc_ceil
#define copysign libc_copysign
#define cos libc_cos
#define fabs libc_fabs
#define floor libc_floor
#define frexp libc_frexp
#define log2 libc_log2
#define nearbyint libc_nearbyint
#define pow libc_pow
#define sin libc_sin
#define sqrt libc_sqrt
#define tan libc_tan
#define trunc libc_trunc
#define __udivdi3 libc_udivdi3
#define __divdi3 libc_divdi3

#include "../../programs/engine/libc/divide.c"
#include "../../programs/engine/libc/math.c"

#endif
