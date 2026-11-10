/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL_LOG_H_
#define _KERNEL_LOG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * The kernel's own lines, kept after the serial line has sent them, so that
 * INIT.EXE can show them in its console (ADR-173). The log is a ring: the
 * newest bytes overwrite the oldest, and a reader that fell behind by more
 * than the ring holds is told how much it missed.
 *
 * Bytes are counted from boot rather than by position in the ring, so a
 * reader's cursor names the same byte however often the ring wrapped. A
 * 32-bit count wraps after 4 GiB of log; every comparison is a difference,
 * which stays right across that wrap as long as no reader is 4 GiB behind.
 */
#define KERNEL_LOG_EARLY_CAPACITY 1024U
#define KERNEL_LOG_CAPACITY 16384U

typedef struct KernelLog
{
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t total;
    uint32_t held;
} KernelLog;

/**
 * @brief Start an empty log over storage of a given size
 *
 * @param log Log to start
 * @param storage Where the bytes go; it must outlive the log
 * @param capacity Bytes of storage, a power of two, so that the count from
 *                 boot wrapping at 4 GiB lands on the same slot
 */
void kernel_log_init(KernelLog *log, uint8_t *storage, uint32_t capacity);

/**
 * @brief Append one byte, dropping the oldest when the ring is full
 */
void kernel_log_put(KernelLog *log, uint8_t byte);

/**
 * @brief Move the log to other storage, keeping as much as fits
 *
 * The newest bytes are kept and every cursor goes on naming the same bytes,
 * since the count from boot does not change.
 *
 * @param log Log to move
 * @param storage The new storage; it must outlive the log
 * @param capacity Bytes of the new storage, a power of two
 */
void kernel_log_move(KernelLog *log, uint8_t *storage, uint32_t capacity);

/**
 * @brief Whether bytes were logged after a cursor
 */
bool kernel_log_has_news(const KernelLog *log, uint32_t cursor);

/**
 * @brief Copy out what was logged after a cursor, and move the cursor past it
 *
 * A cursor the ring has overtaken moves to the oldest byte still held first,
 * and the bytes it skipped are counted.
 *
 * @param log Log to read
 * @param cursor In: the count of bytes already read; out: past what was copied
 * @param out Where the bytes go
 * @param size Bytes out holds
 * @param[out] lost_out Receives the bytes the cursor skipped, 0 for none
 * @return Bytes copied
 */
uint32_t kernel_log_read(const KernelLog *log, uint32_t *cursor, uint8_t *out, uint32_t size,
                         uint32_t *lost_out);

/**
 * @brief The machine's log, which the serial line feeds
 *
 * A singleton because the serial line writes into it from anywhere, panics
 * included, before any context exists. It starts in a small static ring and
 * moves to frames taken at boot (kernel_init).
 */
KernelLog *kernel_log_machine(void);

#ifdef __cplusplus
}
#endif

#endif
