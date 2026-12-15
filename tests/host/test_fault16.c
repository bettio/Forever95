/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The fault table for 16-bit tasks (ADR-293), a row at a time as W1-W3
 * measured Windows 95: writes through code and past a limit redone, a write
 * through a null selector skipped, the white box for a divide error, a bad
 * selector loaded and a page fault, the fatal box for an invalid opcode; and
 * what ends the task, PROVISIONAL, where no run measured.
 */

#include "host_test.h"

#include "fault16.h"

/* A task's segments: code in CS, data elsewhere, DS's limit 0FFFh, ES null. */
static Fault16Event event_of(uint32_t vector, uint32_t error, const uint8_t *bytes, uint32_t count)
{
    Fault16Event event = {0};
    GuestRegs regs = {0};

    regs.ebx = 0x1000;
    regs.edi = 0x0020;
    event.vector = vector;
    event.error = error;
    event.decoded = decode16(bytes, count, &regs, &event.instruction);
    for (uint32_t i = 0; i < Decode16NoSegment; i++) {
        event.segments[i].selector = (uint16_t) (0x0107U + 8U * i);
        event.segments[i].known = true;
        event.segments[i].writable = true;
        event.segments[i].limit = 0xFFFF;
    }
    event.segments[Decode16Cs].code = true;
    event.segments[Decode16Cs].writable = false;
    event.segments[Decode16Ds].limit = 0x0FFF;
    event.segments[Decode16Es].selector = 0;

    return event;
}

static bool is(Fault16Answer got, fault16_action_t action, fault16_kind_t kind)
{
    return got.action == action && got.kind == kind;
}

/* Descriptors read as the table needs them: code, data written or not, byte and page limits. */
static void descriptors(void)
{
    const CpuDescriptor code = {0x0000FFFFU, 0x00009B00U};
    const CpuDescriptor data = {0x56780FFFU, 0x12009334U};
    const CpuDescriptor read_only = {0x00000FFFU, 0x00009100U};
    const CpuDescriptor pages = {0x00000001U, 0x00809300U};
    Fault16Segment got;

    got = fault16_segment(0x010F, &code);
    host_expect("a code descriptor", got.known && got.code && !got.writable && got.limit == 0xFFFF);
    got = fault16_segment(0x0117, &data);
    host_expect("a data descriptor written, its base", got.known && !got.code && got.writable &&
                                                           got.limit == 0x0FFF &&
                                                           got.base == 0x12345678);
    got = fault16_segment(0x011F, &read_only);
    host_expect("a data descriptor read only", got.known && !got.writable);
    got = fault16_segment(0x0127, &pages);
    host_expect("a limit in pages", got.limit == 0x1FFF);
    got = fault16_segment(0x0127, NULL);
    host_expect("no descriptor", !got.known && got.selector == 0x0127);
}

void test_fault16(void)
{
    descriptors();
    static const uint8_t cs_write[] = {0x2E, 0x88, 0x07};
    static const uint8_t cs_read[] = {0x2E, 0x8A, 0x07};
    static const uint8_t ds_past[] = {0x88, 0x07};
    static const uint8_t ds_past_read[] = {0x8A, 0x07};
    static const uint8_t ds_word_across[] = {0x8B, 0x47, 0xFF};
    static const uint8_t null_write[] = {0x26, 0x88, 0x05};
    static const uint8_t null_read[] = {0x26, 0x8A, 0x05};
    static const uint8_t divide[] = {0xF7, 0xF3};
    static const uint8_t load_es[] = {0x8E, 0xC0};
    static const uint8_t far_call[] = {0xFF, 0x1F};
    static const uint8_t ud2[] = {0x0F, 0x0B};
    static const uint8_t rep_movsb[] = {0xF3, 0xA4};
    static const uint8_t in_limits[] = {0x8A, 0x45, 0x10};
    Fault16Event event;
    Fault16Answer got;

    event = event_of(FAULT16_GENERAL_PROTECTION, 0, cs_write, sizeof(cs_write));
    got = fault16_answer(&event);
    host_expect("a write through CS is redone (Q102CSW, F1)",
                is(got, Fault16Redo, Fault16GeneralProtection) && got.operand == 0);
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, cs_read, sizeof(cs_read));
    host_expect("a read through CS inside its limit is no fault the table knows",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, ds_past, sizeof(ds_past));
    host_expect("a write at DS's limit plus one is redone (F1)",
                is(fault16_answer(&event), Fault16Redo, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, ds_past_read, sizeof(ds_past_read));
    host_expect("a read at DS's limit plus one is redone (F7)",
                is(fault16_answer(&event), Fault16Redo, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, ds_word_across, sizeof(ds_word_across));
    host_expect("a word whose second byte is past the limit is redone",
                is(fault16_answer(&event), Fault16Redo, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, in_limits, sizeof(in_limits));
    host_expect("a read inside every limit is no fault the table knows",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, null_write, sizeof(null_write));
    host_expect("a write through a null ES is skipped (F4)",
                is(fault16_answer(&event), Fault16Skip, Fault16GeneralProtection));
    event = event_of(FAULT16_PAGE, 6, null_write, sizeof(null_write));
    host_expect("a write through a null ES that page faults at 0 is skipped (QEMU's TCG)",
                is(fault16_answer(&event), Fault16Skip, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, null_read, sizeof(null_read));
    host_expect("a read through a null ES ends the task (PROVISIONAL)",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_DIVIDE, 0, divide, sizeof(divide));
    host_expect("a divide error asks (F2)",
                is(fault16_answer(&event), Fault16Ask, Fault16DivideError));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0xFFF4, load_es, sizeof(load_es));
    host_expect("a bad selector loaded asks (F5)",
                is(fault16_answer(&event), Fault16Ask, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0xFFF4, far_call, sizeof(far_call));
    host_expect("a bad selector in a far transfer ends the task (PROVISIONAL)",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_PAGE, 2, ds_past, sizeof(ds_past));
    host_expect("a page fault asks (F8)", is(fault16_answer(&event), Fault16Ask, Fault16PageFault));
    event = event_of(FAULT16_INVALID_OPCODE, 0, ud2, sizeof(ud2));
    host_expect("an invalid opcode ends the task (F3)",
                is(fault16_answer(&event), Fault16Fatal, Fault16InvalidInstruction));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, ud2, sizeof(ud2));
    host_expect("an instruction not decoded ends the task",
                !event.decoded &&
                    is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, rep_movsb, sizeof(rep_movsb));
    host_expect("a repeated string instruction ends the task (PROVISIONAL)",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, 0, ds_past, sizeof(ds_past));
    event.segments[Decode16Ds].known = false;
    host_expect("an operand through a selector the LDT lacks ends the task",
                is(fault16_answer(&event), Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_STACK, 0, divide, sizeof(divide));
    host_expect("a stack fault ends the task (PROVISIONAL)",
                is(fault16_answer(&event), Fault16Fatal, Fault16StackFault));
}
