/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel_log.h"

/*
 * The lines a boot prints before any frame can be taken: the boot marker, the
 * modules, paging. Small enough for the image; the ring moves out of it once
 * memory is up.
 */
static uint8_t early_bytes[KERNEL_LOG_EARLY_CAPACITY];
static KernelLog machine = {early_bytes, KERNEL_LOG_EARLY_CAPACITY, 0, 0};

void kernel_log_init(KernelLog *log, uint8_t *storage, uint32_t capacity)
{
    log->bytes = storage;
    log->capacity = capacity;
    log->total = 0;
    log->held = 0;
}

void kernel_log_put(KernelLog *log, uint8_t byte)
{
    log->bytes[log->total % log->capacity] = byte;
    log->total++;
    if (log->held < log->capacity) {
        log->held++;
    }
}

void kernel_log_move(KernelLog *log, uint8_t *storage, uint32_t capacity)
{
    uint32_t kept = log->held < capacity ? log->held : capacity;
    uint32_t first = log->total - kept;

    for (uint32_t index = 0; index < kept; index++) {
        uint32_t count = first + index;

        storage[count % capacity] = log->bytes[count % log->capacity];
    }
    log->bytes = storage;
    log->capacity = capacity;
    log->held = kept;
}

bool kernel_log_has_news(const KernelLog *log, uint32_t cursor)
{
    return log->total != cursor;
}

uint32_t kernel_log_read(const KernelLog *log, uint32_t *cursor, uint8_t *out, uint32_t size,
                         uint32_t *lost_out)
{
    uint32_t oldest = log->total - log->held;
    uint32_t behind = log->total - *cursor;

    *lost_out = 0;
    if (behind > log->held) {
        *lost_out = oldest - *cursor;
        *cursor = oldest;
        behind = log->held;
    }

    uint32_t taken = behind < size ? behind : size;

    for (uint32_t index = 0; index < taken; index++) {
        out[index] = log->bytes[(*cursor + index) % log->capacity];
    }
    *cursor += taken;

    return taken;
}

KernelLog *kernel_log_machine(void)
{
    return &machine;
}
