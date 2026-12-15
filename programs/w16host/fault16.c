/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows 95's fault table for 16-bit tasks, as runs W1-W3 measured it
 * (specs/win95-win16-measured.md), a pure function of the fault and the
 * instruction it stopped at (ADR-293):
 *   - a write through a code segment, and a read or a write past a segment's
 *     limit, land: the instruction runs again through an alias (Q102CSW,
 *     Q103's F1 and F7);
 *   - a write through a null selector is skipped (F4);
 *   - a divide error, a selector loaded that is no segment's, and a page fault
 *     ask in the white box, whose Close ends the task (F2, F5, F8);
 *   - an invalid opcode ends it at once (F3).
 * What no run measured ends the task at once, PROVISIONAL: a stack fault, a
 * transfer through memory, a string instruction repeated, an access through
 * a null selector that only reads, and any other vector.
 *
 * QEMU's TCG checks no data segment's limit or type, so there writes through
 * code and accesses past a limit land without a fault, as on Windows 95, and
 * an access through a null selector goes to its base, 0, and page faults: the
 * table takes that page fault as a 386 takes the access, #GP(0).
 */

#include "fault16.h"

#define SELECTOR_INDEX_MASK 0xFFF8U
#define DESCRIPTOR_LIMIT_LOW 0x0000FFFFU
#define DESCRIPTOR_LIMIT_HIGH 0x000F0000U
#define DESCRIPTOR_PAGES 0x00800000U
#define DESCRIPTOR_BASE_MIDDLE 0x000000FFU
#define DESCRIPTOR_BASE_HIGH 0xFF000000U
#define DESCRIPTOR_CODE 0x00000800U
#define DESCRIPTOR_WRITABLE 0x00000200U
#define PAGE_OFFSET_MASK 0xFFFU

static Fault16Answer answer(fault16_action_t action, fault16_kind_t kind, uint32_t operand)
{
    Fault16Answer result = {action, kind, operand};

    return result;
}

/* Whether a memory operand reaches past its segment's limit. */
static bool past_limit(const Decode16Operand *operand, const Fault16Segment *segment)
{
    uint32_t last = operand->offset + (operand->size != 0 ? operand->size - 1U : 0U);

    return operand->offset > segment->limit || last > segment->limit || last < operand->offset;
}

/* An operand through a null selector: a write is skipped (F4), a read ends the task. */
static bool null_operand(const Fault16Event *event, Fault16Answer *out)
{
    const Decode16Instruction *instruction = &event->instruction;

    for (uint32_t i = 0; i < instruction->operand_count; i++) {
        const Decode16Operand *operand = &instruction->operands[i];

        if ((event->segments[operand->segment].selector & SELECTOR_INDEX_MASK) == 0) {
            *out = answer(operand->write ? Fault16Skip : Fault16Fatal, Fault16GeneralProtection, i);
            return true;
        }
    }

    return false;
}

/* A general protection fault with no selector in its error code: its memory operands say why. */
static Fault16Answer memory_fault(const Fault16Event *event)
{
    const Decode16Instruction *instruction = &event->instruction;

    if (instruction->kind != Decode16Plain && instruction->kind != Decode16String) {
        return answer(Fault16Fatal, Fault16GeneralProtection, 0);
    }
    if (instruction->kind == Decode16String && instruction->repeat) {
        return answer(Fault16Fatal, Fault16GeneralProtection, 0);
    }
    for (uint32_t i = 0; i < instruction->operand_count; i++) {
        const Decode16Operand *operand = &instruction->operands[i];
        const Fault16Segment *segment = &event->segments[operand->segment];

        if ((segment->selector & SELECTOR_INDEX_MASK) != 0 && !segment->known) {
            return answer(Fault16Fatal, Fault16GeneralProtection, 0);
        }
        if ((segment->selector & SELECTOR_INDEX_MASK) == 0) {
            return answer(operand->write ? Fault16Skip : Fault16Fatal, Fault16GeneralProtection, i);
        }
        if ((operand->write && (segment->code || !segment->writable)) ||
            past_limit(operand, segment)) {
            return answer(Fault16Redo, Fault16GeneralProtection, i);
        }
    }

    return answer(Fault16Fatal, Fault16GeneralProtection, 0);
}

Fault16Segment fault16_segment(uint16_t selector, const CpuDescriptor *descriptor)
{
    Fault16Segment segment = {selector, false, false, false, 0, 0};

    if (descriptor == NULL) {
        return segment;
    }
    segment.known = true;
    segment.code = (descriptor->high & DESCRIPTOR_CODE) != 0;
    segment.writable = !segment.code && (descriptor->high & DESCRIPTOR_WRITABLE) != 0;
    segment.base = descriptor->low >> 16 | (descriptor->high & DESCRIPTOR_BASE_MIDDLE) << 16 |
                   (descriptor->high & DESCRIPTOR_BASE_HIGH);
    segment.limit =
        (descriptor->low & DESCRIPTOR_LIMIT_LOW) | (descriptor->high & DESCRIPTOR_LIMIT_HIGH);
    if ((descriptor->high & DESCRIPTOR_PAGES) != 0) {
        segment.limit = segment.limit << 12 | PAGE_OFFSET_MASK;
    }

    return segment;
}

Fault16Answer fault16_answer(const Fault16Event *event)
{
    Fault16Answer result;

    switch (event->vector) {
    case FAULT16_DIVIDE:
        return answer(Fault16Ask, Fault16DivideError, 0);
    case FAULT16_PAGE:
        if (event->decoded && null_operand(event, &result)) {
            return result;
        }
        return answer(Fault16Ask, Fault16PageFault, 0);
    case FAULT16_STACK:
        return answer(Fault16Fatal, Fault16StackFault, 0);
    case FAULT16_GENERAL_PROTECTION:
        if (!event->decoded) {
            return answer(Fault16Fatal, Fault16GeneralProtection, 0);
        }
        if (event->error != 0) {
            return answer(event->instruction.kind == Decode16Load ? Fault16Ask : Fault16Fatal,
                          Fault16GeneralProtection, 0);
        }
        return memory_fault(event);
    case FAULT16_INVALID_OPCODE:
        return answer(Fault16Fatal, Fault16InvalidInstruction, 0);
    default:
        return answer(Fault16Fatal, Fault16GeneralProtection, 0);
    }
}
