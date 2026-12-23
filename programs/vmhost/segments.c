/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "segments.h"

#include <stddef.h>

#include "ldt_check.h"

#define ACCESS_CODE 0xFBU
#define ACCESS_DATA 0xF3U
#define BYTE_LIMIT_MAX 0x000FFFFFU
#define DESCRIPTOR_GRANULAR 0x00800000U
#define SELECTOR_TABLE 0x0004U
#define FIRST_INDEX 1U
#define DESCRIPTOR_BIG 0x00400000U
#define NULL_SELECTOR_MAX 3U
/* What the native backend's resume writes below SP: DS, ES, EBX, ECX, EIP and CS. */
#define RESUME_BELOW_SP 24U
#define OFFSET_MASK 0xFFFFU

static bool is_taken(const CpuSegments *segments, uint32_t index)
{
    return ((segments->taken[index / 32U] >> (index % 32U)) & 1U) != 0;
}

static void set_taken(CpuSegments *segments, uint32_t index, bool taken)
{
    uint32_t bit = 1U << (index % 32U);

    segments->taken[index / 32U] =
        taken ? segments->taken[index / 32U] | bit : segments->taken[index / 32U] & ~bit;
}

/* The table's indices @p first and @p count name, if they lie inside it. */
static bool span(uint16_t first, uint32_t count, uint32_t *index_out)
{
    uint32_t index = CPU_SELECTOR_INDEX(first);

    if ((first & SELECTOR_TABLE) == 0 || count == 0 || index >= CPU_SELECTORS ||
        count > CPU_SELECTORS - index) {
        return false;
    }
    *index_out = index;

    return true;
}

void cpu_segments_start(Vm *vm, CpuSegments *segments)
{
    vm->segments = segments;
    vm->mode = CpuModeProtected;
}

bool cpu_selectors_alloc(Vm *vm, uint32_t count, uint16_t *first_out)
{
    uint32_t run = 0;

    if (count == 0) {
        return false;
    }
    for (uint32_t index = FIRST_INDEX; index < CPU_SELECTORS; index++) {
        run = is_taken(vm->segments, index) ? 0 : run + 1U;
        if (run == count) {
            uint32_t first = index + 1U - count;

            for (uint32_t at = first; at <= index; at++) {
                set_taken(vm->segments, at, true);
            }
            *first_out = CPU_SELECTOR(first);
            return true;
        }
    }

    return false;
}

bool cpu_selectors_take(Vm *vm, uint16_t first, uint32_t count)
{
    uint32_t index;

    if (!span(first, count, &index)) {
        return false;
    }
    for (uint32_t at = index; at < index + count; at++) {
        if (is_taken(vm->segments, at)) {
            return false;
        }
    }
    for (uint32_t at = index; at < index + count; at++) {
        set_taken(vm->segments, at, true);
    }

    return true;
}

bool cpu_selector_taken(const Vm *vm, uint16_t selector)
{
    uint32_t index;

    return span(selector, 1, &index) && is_taken(vm->segments, index);
}

void cpu_selectors_free(Vm *vm, uint16_t first, uint32_t count)
{
    uint32_t index;

    if (!span(first, count, &index)) {
        return;
    }
    cpu_segments_clear(vm, first, count);
    for (uint32_t at = index; at < index + count; at++) {
        set_taken(vm->segments, at, false);
    }
}

CpuDescriptor cpu_descriptor(uint32_t base, uint32_t limit, cpu_segment_t kind)
{
    bool code = kind == CpuSegmentCode16 || kind == CpuSegmentCode32;
    uint32_t access = code ? ACCESS_CODE : ACCESS_DATA;
    uint32_t big = kind == CpuSegmentCode32 || kind == CpuSegmentData32 ? DESCRIPTOR_BIG : 0U;
    uint32_t granular = 0;
    CpuDescriptor descriptor;

    if (limit > BYTE_LIMIT_MAX) {
        limit >>= 12;
        granular = DESCRIPTOR_GRANULAR;
    }
    descriptor.low = (limit & 0xFFFFU) | (base << 16);
    descriptor.high = ((base >> 16) & 0xFFU) | (access << 8) | (limit & 0x000F0000U) | big |
                      granular | (base & 0xFF000000U);

    return descriptor;
}

bool cpu_segments_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors)
{
    uint32_t index;

    if (!span(first, count, &index) || count > CPU_SEGMENTS_SET_MAX) {
        return false;
    }
    for (uint32_t at = 0; at < count; at++) {
        LdtDescriptor checked = {descriptors[at].low, descriptors[at].high};

        if (!is_taken(vm->segments, index + at) || !ldt_descriptor_allowed(checked)) {
            return false;
        }
    }
    if (!vm->backend->segments_set(vm, first, count, descriptors)) {
        return false;
    }
    for (uint32_t at = 0; at < count; at++) {
        vm->segments->entries[index + at].low = descriptors[at].low;
        vm->segments->entries[index + at].high = descriptors[at].high;
    }

    return true;
}

void cpu_segments_clear(Vm *vm, uint16_t first, uint32_t count)
{
    uint32_t index;

    if (!span(first, count, &index)) {
        return;
    }
    vm->backend->segments_clear(vm, first, count);
    for (uint32_t at = index; at < index + count; at++) {
        vm->segments->entries[at].low = 0;
        vm->segments->entries[at].high = 0;
    }
}

bool cpu_segment_get(const Vm *vm, uint16_t selector, CpuDescriptor *out)
{
    uint32_t index;

    if (vm->segments == NULL || !span(selector, 1, &index)) {
        return false;
    }
    *out = vm->segments->entries[index];

    return true;
}

static LdtDescriptor checked_of(const Vm *vm, uint16_t selector)
{
    CpuDescriptor descriptor = {0, 0};
    LdtDescriptor checked;

    (void) cpu_segment_get(vm, selector, &descriptor);
    checked.low = descriptor.low;
    checked.high = descriptor.high;

    return checked;
}

/* A data selector stays when it is null or still loadable, and becomes null otherwise. */
static uint16_t kept(const Vm *vm, uint16_t selector)
{
    if (selector <= NULL_SELECTOR_MAX ||
        ((selector & SELECTOR_TABLE) != 0 && ldt_data_loadable(checked_of(vm, selector)))) {
        return selector;
    }

    return 0;
}

bool cpu_resume_check(const Vm *vm, GuestRegs *regs)
{
    LdtDescriptor stack = checked_of(vm, regs->ss);

    if ((regs->cs & SELECTOR_TABLE) == 0 ||
        !ldt_code_loadable(checked_of(vm, regs->cs), regs->eip) ||
        (regs->ss & SELECTOR_TABLE) == 0 || !ldt_stack_loadable(stack) ||
        (stack.high & DESCRIPTOR_BIG) != 0 || (regs->esp & OFFSET_MASK) < RESUME_BELOW_SP) {
        return false;
    }
    regs->ds = kept(vm, regs->ds);
    regs->es = kept(vm, regs->es);
    regs->fs = kept(vm, regs->fs);
    regs->gs = kept(vm, regs->gs);
    regs->eflags &= CPU_RESUME_FLAGS;

    return true;
}
