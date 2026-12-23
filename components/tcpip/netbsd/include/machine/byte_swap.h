/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the names here are the ones NetBSD's own header for the
 * i386 has, in whose place this one is.
 */

#ifndef _MACHINE_BYTE_SWAP_H_
#define _MACHINE_BYTE_SWAP_H_

/*
 * The byte order of a word turned round without BSWAP, which came with the
 * 80486 and is what NetBSD's header uses.
 */

#include <sys/stdint.h>

#define __BYTE_SWAP_U32_VARIABLE __byte_swap_u32_variable
static __inline uint32_t __byte_swap_u32_variable(uint32_t value)
{
    __asm volatile("rorw $8, %w0\n\troll $16, %0\n\trorw $8, %w0" : "+r"(value) : : "cc");

    return value;
}

#define __BYTE_SWAP_U16_VARIABLE __byte_swap_u16_variable
static __inline uint16_t __byte_swap_u16_variable(uint16_t value)
{
    __asm volatile("rorw $8, %w0" : "+r"(value) : : "cc");

    return value;
}

#endif /* _MACHINE_BYTE_SWAP_H_ */
