/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ldt.h"

#include "segments.h"

#define SYSCALL_LDT_SET 0xF026UL
#define SYSCALL_LDT_CLEAR 0xF027UL

/* A set's request: the first selector, the count, then the descriptors. */
static uint32_t request[2U + 2U * CPU_SEGMENTS_SET_MAX];

static uint32_t private_call(uint32_t id, uint32_t ecx, uint32_t edx)
{
    uint32_t answer = id;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(ecx), "+d"(edx) : : "memory", "cc");

    return answer;
}

bool ldt_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors)
{
    (void) vm;
    request[0] = first;
    request[1] = count;
    for (uint32_t at = 0; at < count; at++) {
        request[2U + 2U * at] = descriptors[at].low;
        request[3U + 2U * at] = descriptors[at].high;
    }

    return private_call(SYSCALL_LDT_SET, (uint32_t) (uintptr_t) request, 0) == 0;
}

void ldt_clear(Vm *vm, uint16_t first, uint32_t count)
{
    (void) vm;
    (void) private_call(SYSCALL_LDT_CLEAR, first, count);
}
