/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _IOPORT_H_
#define _IOPORT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Write a byte to an x86 I/O port
 */
static inline void ioport_outb(uint16_t port, uint8_t value)
{
    __asm__ __volatile__("outb %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * @brief Write a 16-bit word to an x86 I/O port
 */
static inline void ioport_outw(uint16_t port, uint16_t value)
{
    __asm__ __volatile__("outw %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * @brief Write a 32-bit word to an x86 I/O port
 */
static inline void ioport_outl(uint16_t port, uint32_t value)
{
    __asm__ __volatile__("outl %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * @brief Read a byte from an x86 I/O port
 */
static inline uint8_t ioport_inb(uint16_t port)
{
    uint8_t value;
    __asm__ __volatile__("inb %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

/**
 * @brief Read a 16-bit word from an x86 I/O port
 */
static inline uint16_t ioport_inw(uint16_t port)
{
    uint16_t value;
    __asm__ __volatile__("inw %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

/**
 * @brief Read a 32-bit word from an x86 I/O port
 */
static inline uint32_t ioport_inl(uint16_t port)
{
    uint32_t value;
    __asm__ __volatile__("inl %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

#ifdef __cplusplus
}
#endif

#endif /* _IOPORT_H_ */
