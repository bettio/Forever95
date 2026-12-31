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
/** The coprocessor's error, which WIN87EM answers before the table is asked (float16.c). */
#define FAULT16_COPROCESSOR 16U

/** A fault in 16-bit code: the processor's event and the instruction it stopped at. */
typedef struct
{
    uint32_t vector;
    /* The code is a module's: the task's own, or a library's. */
    bool in_module;
    /* decode16 knew the instruction. */
    bool decoded;
    Decode16Instruction instruction;
    /* Its bytes, from its first prefix on. */
    uint8_t bytes[DECODE16_INSTRUCTION_MAX];
    /* The segment registers, in decode16_segment_t's order. */
    uint16_t selectors[Decode16NoSegment];
} Fault16Event;

/** What Windows 95 does with a fault (ADR-959). */
typedef enum
{
    /* On past the instruction, and nothing is said. */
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
} Fault16Answer;

/**
 * @brief The fault table: what a fault in a task's code comes to
 */
Fault16Answer fault16_answer(const Fault16Event *event);

/**
 * @brief Go on past the instruction as Windows 95 does when it is told to
 * ignore its fault: nothing of it is done, but a segment register that it was
 * to load names nothing, LFS's and LGS's excepted
 */
void fault16_pass_over(const Fault16Event *event, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_FAULT16_H_ */
