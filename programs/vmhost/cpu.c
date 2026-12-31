/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cpu.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define OFFSET_MASK 0xFFFFU

/* A descriptor's high doubleword. */
#define DESCRIPTOR_WRITABLE 0x00000200U
#define DESCRIPTOR_EXPAND_DOWN 0x00000400U
#define DESCRIPTOR_CODE 0x00000800U
#define DESCRIPTOR_SEGMENT 0x00001000U
#define DESCRIPTOR_PRESENT 0x00008000U
#define DESCRIPTOR_BIG 0x00400000U
#define DESCRIPTOR_GRANULAR 0x00800000U
#define SELECTOR_TABLE 0x0004U
/* What goes from one place in guest memory to another at a time. */
#define COPY_PIECE 4096U

bool cpu_linear(uint16_t segment, uint32_t offset, uint32_t size, uint32_t *linear_out)
{
    uint32_t linear = ((uint32_t) segment << 4) + offset;

    if (offset > CPU_SEGMENT_SIZE || size > CPU_SEGMENT_SIZE - offset || linear > CPU_MEMORY_SIZE ||
        size > CPU_MEMORY_SIZE - linear) {
        return false;
    }
    *linear_out = linear;

    return true;
}

/* The descriptor @p selector names in @p vm's table, if it is a present code or data one. */
static bool descriptor_of(const Vm *vm, uint16_t selector, CpuDescriptor *out)
{
    uint32_t index = CPU_SELECTOR_INDEX(selector);

    if (vm->segments == NULL || (selector & SELECTOR_TABLE) == 0 || index >= CPU_SELECTORS) {
        return false;
    }
    *out = vm->segments->entries[index];

    return (out->high & (DESCRIPTOR_PRESENT | DESCRIPTOR_SEGMENT)) ==
           (DESCRIPTOR_PRESENT | DESCRIPTOR_SEGMENT);
}

/*
 * Whether @p size bytes at @p offset lie inside @p descriptor's segment:
 * offsets 0 to its limit, or past its limit up to FFFFh (FFFFFFFFh when
 * big) for expand-down data. A 16-bit segment's limit may pass FFFFh, as a
 * huge block's first tile's does (W1 §3): the host reaches all of it.
 */
static bool inside(CpuDescriptor descriptor, uint32_t offset, uint32_t size, uint32_t *linear_out)
{
    uint32_t base = (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
                    (descriptor.high & 0xFF000000U);
    uint32_t limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);
    uint32_t last = offset + (size != 0 ? size - 1U : 0U);

    if ((descriptor.high & DESCRIPTOR_GRANULAR) != 0) {
        limit = (limit << 12) | 0xFFFU;
    }
    if (last < offset) {
        return false;
    }
    if ((descriptor.high & (DESCRIPTOR_CODE | DESCRIPTOR_EXPAND_DOWN)) == DESCRIPTOR_EXPAND_DOWN) {
        uint32_t upper = (descriptor.high & DESCRIPTOR_BIG) != 0 ? 0xFFFFFFFFU : OFFSET_MASK;

        if (offset <= limit || last > upper) {
            return false;
        }
    } else if (last > limit) {
        return false;
    }
    if (base + last < base) {
        return false;
    }
    *linear_out = base + offset;

    return true;
}

bool cpu_segment_linear(const Vm *vm, uint16_t segment, uint32_t offset, uint32_t size,
                        uint32_t *linear_out)
{
    CpuDescriptor descriptor;

    if (vm->mode != CpuModeProtected) {
        return cpu_linear(segment, offset, size, linear_out);
    }

    return descriptor_of(vm, segment, &descriptor) && inside(descriptor, offset, size, linear_out);
}

bool cpu_is_wide(const Vm *vm)
{
    return vm->wide && vm->mode == CpuModeProtected;
}

uint32_t cpu_offset(const Vm *vm, uint32_t value)
{
    return cpu_is_wide(vm) ? value : value & OFFSET_MASK;
}

void cpu_answer(const Vm *vm, uint32_t *reg, uint32_t value)
{
    *reg = cpu_is_wide(vm) ? value : (*reg & ~OFFSET_MASK) | (value & OFFSET_MASK);
}

bool cpu_segment_big(const Vm *vm, uint16_t segment)
{
    CpuDescriptor descriptor;

    return vm->mode == CpuModeProtected && descriptor_of(vm, segment, &descriptor) &&
           (descriptor.high & DESCRIPTOR_BIG) != 0;
}

/* How many of @p size bytes at @p linear come before the closed part begins or ends. */
static uint32_t stretch(const CpuClosed *closed, uint32_t linear, uint32_t size, bool *closed_out)
{
    uint32_t left = size;

    *closed_out = linear - closed->linear < closed->size;
    if (*closed_out) {
        left = closed->size - (linear - closed->linear);
    } else if (linear < closed->linear) {
        left = closed->linear - linear;
    }

    return left < size ? left : size;
}

static bool read_linear(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    const CpuClosed *closed = vm->closed;
    uint8_t *bytes = out;

    if (closed == NULL) {
        return vm->backend->read(vm, linear, out, size);
    }
    while (size != 0) {
        bool through;
        uint32_t count = stretch(closed, linear, size, &through);

        for (uint32_t at = 0; through && at < count; at++) {
            bytes[at] = closed->read(vm->closed_context, linear - closed->linear + at);
        }
        if (!through && !vm->backend->read(vm, linear, bytes, count)) {
            return false;
        }
        linear += count;
        bytes += count;
        size -= count;
    }

    return true;
}

static bool write_linear(Vm *vm, uint32_t linear, const void *in, uint32_t size)
{
    const CpuClosed *closed = vm->closed;
    const uint8_t *bytes = in;

    if (closed == NULL) {
        return vm->backend->write(vm, linear, in, size);
    }
    while (size != 0) {
        bool through;
        uint32_t count = stretch(closed, linear, size, &through);

        for (uint32_t at = 0; through && at < count; at++) {
            closed->write(vm->closed_context, linear - closed->linear + at, bytes[at]);
        }
        if (!through && !vm->backend->write(vm, linear, bytes, count)) {
            return false;
        }
        linear += count;
        bytes += count;
        size -= count;
    }

    return true;
}

bool cpu_read(Vm *vm, uint16_t segment, uint32_t offset, void *out, uint32_t size)
{
    uint32_t linear;

    return cpu_segment_linear(vm, segment, offset, size, &linear) &&
           read_linear(vm, linear, out, size);
}

bool cpu_write(Vm *vm, uint16_t segment, uint32_t offset, const void *bytes, uint32_t size)
{
    uint32_t linear;

    return cpu_segment_linear(vm, segment, offset, size, &linear) &&
           write_linear(vm, linear, bytes, size);
}

void *cpu_host_at(Vm *vm, uint16_t selector, uint32_t offset, uint32_t size, bool write)
{
    CpuDescriptor descriptor;
    uint32_t linear;

    if (vm->mode != CpuModeProtected || vm->backend->host_at == NULL ||
        !descriptor_of(vm, selector, &descriptor) || !inside(descriptor, offset, size, &linear)) {
        return NULL;
    }

    bool code = (descriptor.high & DESCRIPTOR_CODE) != 0;

    /* For a code segment the bit means readable; for data, writable. */
    if (write ? code || (descriptor.high & DESCRIPTOR_WRITABLE) == 0
              : code && (descriptor.high & DESCRIPTOR_WRITABLE) == 0) {
        return NULL;
    }

    return vm->backend->host_at(vm, linear, size);
}

const char *cpu_string_at(Vm *vm, uint16_t selector, uint32_t offset, uint32_t *length_out)
{
    for (uint32_t length = 0;; length++) {
        const char *at = cpu_host_at(vm, selector, offset + length, 1, false);

        if (at == NULL || offset + length < offset) {
            return NULL;
        }
        if (*at == '\0') {
            *length_out = length;
            return cpu_host_at(vm, selector, offset, length + 1U, false);
        }
    }
}

static uint16_t word_of(const uint8_t *bytes)
{
    return (uint16_t) (bytes[0] | (bytes[1] << 8));
}

bool cpu_read16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t *value_out)
{
    uint8_t bytes[2];

    if (!cpu_read(vm, segment, offset, bytes, sizeof(bytes))) {
        return false;
    }
    *value_out = word_of(bytes);

    return true;
}

bool cpu_write16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t value)
{
    uint8_t bytes[2] = {(uint8_t) (value & 0xFFU), (uint8_t) (value >> 8)};

    return cpu_write(vm, segment, offset, bytes, sizeof(bytes));
}

static bool low_linear(const Vm *vm, uint16_t segment, uint32_t offset, uint32_t size,
                       uint32_t *linear_out)
{
    return vm->low ? cpu_linear(segment, offset, size, linear_out)
                   : cpu_segment_linear(vm, segment, offset, size, linear_out);
}

bool cpu_low_read(Vm *vm, uint16_t segment, uint32_t offset, void *out, uint32_t size)
{
    uint32_t linear;

    return low_linear(vm, segment, offset, size, &linear) &&
           read_linear(vm, linear, out, size);
}

bool cpu_low_write(Vm *vm, uint16_t segment, uint32_t offset, const void *bytes, uint32_t size)
{
    uint32_t linear;

    return low_linear(vm, segment, offset, size, &linear) &&
           write_linear(vm, linear, bytes, size);
}

bool cpu_low_read16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t *value_out)
{
    uint8_t bytes[2];

    if (!cpu_low_read(vm, segment, offset, bytes, sizeof(bytes))) {
        return false;
    }
    *value_out = word_of(bytes);

    return true;
}

bool cpu_low_write16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t value)
{
    uint8_t bytes[2] = {(uint8_t) (value & 0xFFU), (uint8_t) (value >> 8)};

    return cpu_low_write(vm, segment, offset, bytes, sizeof(bytes));
}

/* How much of ESP points at the stack: SS's own width says, not the code's. */
static uint32_t stack_mask(const Vm *vm, const GuestRegs *regs)
{
    return cpu_segment_big(vm, regs->ss) ? 0xFFFFFFFFU : OFFSET_MASK;
}

/* The stack pointer goes down inside its segment, wrapping at 0 as the processor's does. */
static bool push(Vm *vm, GuestRegs *regs, uint32_t value, uint32_t size)
{
    uint32_t mask = stack_mask(vm, regs);
    uint32_t sp = (regs->esp - size) & mask;
    uint8_t bytes[4] = {(uint8_t) (value & 0xFFU), (uint8_t) ((value >> 8) & 0xFFU),
                        (uint8_t) ((value >> 16) & 0xFFU), (uint8_t) (value >> 24)};

    if (!cpu_write(vm, regs->ss, sp, bytes, size)) {
        return false;
    }
    regs->esp = (regs->esp & ~mask) | sp;

    return true;
}

static bool pop(Vm *vm, GuestRegs *regs, uint32_t *value_out, uint32_t size)
{
    uint32_t mask = stack_mask(vm, regs);
    uint32_t sp = regs->esp & mask;
    uint8_t bytes[4] = {0, 0, 0, 0};

    if (!cpu_read(vm, regs->ss, sp, bytes, size)) {
        return false;
    }
    *value_out = word_of(bytes) | ((uint32_t) word_of(&bytes[2]) << 16);
    regs->esp = (regs->esp & ~mask) | ((sp + size) & mask);

    return true;
}

bool cpu_coprocessor_status(Vm *vm, uint16_t *status_out)
{
    if (vm->backend->coprocessor_status == NULL) {
        return false;
    }
    *status_out = vm->backend->coprocessor_status(vm);

    return true;
}

void cpu_coprocessor_clear(Vm *vm)
{
    if (vm->backend->coprocessor_clear != NULL) {
        vm->backend->coprocessor_clear(vm);
    }
}

bool cpu_push16(Vm *vm, GuestRegs *regs, uint16_t value)
{
    return push(vm, regs, value, 2);
}

bool cpu_pop16(Vm *vm, GuestRegs *regs, uint16_t *value_out)
{
    uint32_t value;

    if (!pop(vm, regs, &value, 2)) {
        return false;
    }
    *value_out = (uint16_t) value;

    return true;
}

bool cpu_push(Vm *vm, GuestRegs *regs, uint32_t value)
{
    return push(vm, regs, value, cpu_is_wide(vm) ? 4U : 2U);
}

bool cpu_pop(Vm *vm, GuestRegs *regs, uint32_t *value_out)
{
    return pop(vm, regs, value_out, cpu_is_wide(vm) ? 4U : 2U);
}

bool cpu_far_return(Vm *vm, GuestRegs *regs, uint16_t bytes)
{
    uint32_t mask = stack_mask(vm, regs);
    uint32_t ip;
    uint32_t cs;

    if (!cpu_pop(vm, regs, &ip) || !cpu_pop(vm, regs, &cs)) {
        return false;
    }
    regs->eip = ip;
    regs->cs = (uint16_t) (cs & OFFSET_MASK);
    regs->esp = (regs->esp & ~mask) | ((regs->esp + bytes) & mask);

    return true;
}

bool cpu_interrupt_enter(Vm *vm, GuestRegs *regs, uint16_t segment, uint32_t offset)
{
    if (!cpu_push(vm, regs, regs->eflags) || !cpu_push(vm, regs, regs->cs) ||
        !cpu_push(vm, regs, regs->eip)) {
        return false;
    }
    regs->eflags &= ~(uint32_t) (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);
    regs->cs = segment;
    regs->eip = offset;

    return true;
}

bool cpu_memory_take(Vm *vm, uint32_t size, uint32_t *linear_out)
{
    if (vm->backend->memory_reserve == NULL || !vm->backend->memory_reserve(vm, size, linear_out)) {
        return false;
    }
    if (!vm->backend->memory_commit(vm, *linear_out, size)) {
        vm->backend->memory_release(vm, *linear_out);
        return false;
    }

    return true;
}

/* A piece at a time through the host, from the end that is not written over first. */
bool cpu_memory_copy(Vm *vm, uint32_t to, uint32_t from, uint32_t size)
{
    static uint8_t piece[COPY_PIECE];
    bool backwards = to > from;

    for (uint32_t done = 0; done < size;) {
        uint32_t count = size - done < COPY_PIECE ? size - done : COPY_PIECE;
        uint32_t at = backwards ? size - done - count : done;

        if (!read_linear(vm, from + at, piece, count) ||
            !write_linear(vm, to + at, piece, count)) {
            return false;
        }
        done += count;
    }

    return true;
}

cpu_next_t cpu_serve(Vm *vm, cpu_step_t step, const CpuEvent *event, GuestRegs *regs)
{
    const CpuCallouts *callouts = vm->callouts;

    switch (step) {
    case CpuStepInterrupt:
        return callouts->interrupt(vm, (uint8_t) event->vector, regs);
    case CpuStepPort:
        return callouts->port(vm, (uint16_t) event->address, regs);
    case CpuStepHalt:
        return callouts->halt(vm, regs);
    case CpuStepFault:
        return callouts->fault(vm, event, regs);
    case CpuStepEntry:
        return callouts->entry != NULL ? callouts->entry(vm, event->vector, regs) : CpuStop;
    case CpuStepStopped:
        return callouts->stopped != NULL ? callouts->stopped(vm, event->vector, regs) : CpuGoOn;
    case CpuStepNotRun:
    case CpuStepReturned:
    default:
        return CpuStop;
    }
}

/* A backend that steps: each step's event served, until a callout stops or a call comes back. */
static cpu_run_t step_level(Vm *vm, GuestRegs *regs)
{
    for (;;) {
        CpuEvent event = {0, 0, 0};
        cpu_step_t step = vm->backend->step(vm, regs, &event);

        if (step == CpuStepNotRun) {
            return CpuRunNotRun;
        }
        if (step == CpuStepReturned) {
            return CpuRunReturned;
        }
        if (cpu_serve(vm, step, &event, regs) == CpuStop) {
            return CpuRunStopped;
        }
    }
}

static cpu_run_t run_level(Vm *vm, GuestRegs *regs)
{
    return vm->backend->run != NULL ? vm->backend->run(vm, regs) : step_level(vm, regs);
}

bool cpu_run(Vm *vm, GuestRegs *regs)
{
    return run_level(vm, regs) != CpuRunNotRun;
}

bool cpu_entries_make(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out)
{
    if (vm->backend->entries_make == NULL ||
        !vm->backend->entries_make(vm, first_index, count, out)) {
        return false;
    }
    if (first_index == CPU_ENTRY_RETURN) {
        vm->return_cs = out->selector;
        vm->return_ip = out->first_offset;
    }

    return true;
}

cpu_run_t cpu_call_far(Vm *vm, GuestRegs *regs, uint16_t cs, uint16_t ip, const uint16_t *words,
                       uint32_t count)
{
    uint16_t stack_ss = vm->stack_ss;
    uint32_t stack_esp = vm->stack_esp;

    if (vm->depth >= CPU_DEPTH_MAX || vm->return_cs == 0) {
        return CpuRunNotRun;
    }
    for (uint32_t at = 0; at < count; at++) {
        if (!cpu_push16(vm, regs, words[at])) {
            return CpuRunNotRun;
        }
    }
    if (!cpu_push16(vm, regs, vm->return_cs) || !cpu_push16(vm, regs, vm->return_ip)) {
        return CpuRunNotRun;
    }
    regs->cs = cs;
    regs->eip = ip;
    vm->depth++;

    cpu_run_t result = run_level(vm, regs);

    vm->depth--;
    vm->stack_ss = stack_ss;
    vm->stack_esp = stack_esp;

    return result;
}
