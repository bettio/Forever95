/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _W16HOST_FAULT16_H_
#define _W16HOST_FAULT16_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "decode16.h"

/** The processor's fault vectors the table tells apart. */
#define FAULT16_DIVIDE 0U
#define FAULT16_INVALID_OPCODE 6U
#define FAULT16_STACK 12U
#define FAULT16_GENERAL_PROTECTION 13U
#define FAULT16_PAGE 14U

/** A segment register as the fault found it: its selector and what its descriptor says. */
typedef struct
{
    uint16_t selector;
    /* A descriptor the LDT holds for it. */
    bool known;
    /* A code segment, else data. */
    bool code;
    /* Data that can be written. */
    bool writable;
    uint32_t base;
    /* Its last offset. */
    uint32_t limit;
} Fault16Segment;

/** A fault in 16-bit code: the processor's event and the instruction it stopped at. */
typedef struct
{
    uint32_t vector;
    uint32_t error;
    /* decode16 knew the instruction. */
    bool decoded;
    Decode16Instruction instruction;
    /* The segment registers, in decode16_segment_t's order. */
    Fault16Segment segments[Decode16NoSegment];
} Fault16Event;

/** What Windows 95 does with a fault (W1-W3). */
typedef enum
{
    /* The instruction again, through an alias of its operand's segment that lets it land. */
    Fault16Redo,
    /* On past the instruction, as if it had run. */
    Fault16Skip,
    /* The white box: Ignore goes on past the instruction, Close ends the task. */
    Fault16Ask,
    /* The task ends with the fatal box at once. */
    Fault16Fatal
} fault16_action_t;

/** The fault's name in the fatal box's words. */
typedef enum
{
    Fault16PageFault,
    Fault16GeneralProtection,
    Fault16InvalidInstruction,
    Fault16DivideError,
    Fault16StackFault
} fault16_kind_t;

typedef struct
{
    fault16_action_t action;
    fault16_kind_t kind;
    /* The memory operand a redo or a skip is for. */
    uint32_t operand;
} Fault16Answer;

/**
 * @brief The fault table: what a fault in a task's code comes to (ADR-293)
 */
Fault16Answer fault16_answer(const Fault16Event *event);

/**
 * @brief A segment register's facts from its descriptor
 *
 * @param descriptor The LDT's descriptor for @p selector, NULL when it holds none
 */
Fault16Segment fault16_segment(uint16_t selector, const CpuDescriptor *descriptor);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_FAULT16_H_ */
