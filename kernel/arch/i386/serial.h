/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SERIAL_H_
#define _SERIAL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Bring COM1 up as the kernel diagnostic channel
 *
 * Must run before any other serial call. COM1 is the canonical machine-readable
 * test output, so it is initialized before every other subsystem.
 */
void serial_init(void);

/**
 * @brief Write one character to COM1, blocking until the UART accepts it
 *
 * No newline translation is performed. The character is kept in the kernel
 * log as well (ADR-173).
 */
void serial_putc(char ch);

/**
 * @brief Write one character to COM1 without keeping it in the kernel log
 *
 * For what programs write: the log is the kernel's own, and a program that
 * shows the log must not read its own output back from it.
 */
void serial_putc_unlogged(char ch);

/**
 * @brief Write a NUL-terminated string to COM1 without keeping it in the log
 */
void serial_write_unlogged(const char *text);

/**
 * @brief Write a NUL-terminated string to COM1
 */
void serial_write(const char *text);

/**
 * @brief Write a value as exactly 8 uppercase hexadecimal digits
 */
void serial_write_hex8(uint32_t value);

/**
 * @brief Write a value as unpadded decimal
 */
void serial_write_dec(uint32_t value);

/**
 * @brief Write a NUL-terminated string followed by a newline
 */
void serial_write_line(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* _SERIAL_H_ */
