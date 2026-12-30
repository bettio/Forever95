/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Windows 95 does with a fault in a 16-bit task's code (ADR-959), as it
 * did it on a processor that looks at every access (Q126, Q127), a pure
 * function of the fault and the instruction it stopped at.
 *
 * Whatever the fault is, the instruction decides: a page fault, tried with
 * eleven of them, came to the same as a general protection fault. Where Windows
 * 95 can pass over it, it asks in the white box, and Ignore does so: nothing is
 * read or written, and the flags stay. It can for most that read or write
 * memory, for loads of any segment register but SS, and for a near call through
 * a register or memory. It cannot for strings, pushes, returns, jumps, other
 * calls, the x87's and what is locked, so there the task ends at once, as it
 * does where the code is no module's. What a program may not do with the control
 * registers it passes over unasked.
 *
 * QEMU's own processor looks at no segment's end and no null selector: there
 * most of these accesses land, and one through a null selector goes to its base,
 * 0, and is a page fault, which has the name here that a 386 gives it.
 */

#include "fault16.h"

#define SELECTOR_INDEX_MASK 0xFFF8U
#define PREFIX_LOCK 0xF0U
/* The first of an instruction's two opcode bytes, and some second ones. */
#define TWO_BYTES 0x0FU
#define INVD 0x08U
#define WBINVD 0x09U
#define LFS 0xB4U
#define LGS 0xB5U
#define OFFSET_MASK 0xFFFFU

/* The instruction's opcode, behind its prefixes. */
static const uint8_t *opcode_of(const Fault16Event *event)
{
    return &event->bytes[event->instruction.prefix_bytes];
}

/* Whether a memory operand goes through a null selector. */
static bool has_null_operand(const Fault16Event *event)
{
    for (uint32_t at = 0; at < event->instruction.operand_count; at++) {
        decode16_segment_t segment = event->instruction.operands[at].segment;

        if ((event->selectors[segment] & SELECTOR_INDEX_MASK) == 0) {
            return true;
        }
    }

    return false;
}

/*
 * The opcodes behind 0Fh that it can pass over: SETcc, the POPs of FS and GS,
 * the bit tests, SHLD and SHRD, IMUL, LFS and LGS, MOVZX and MOVSX, BSF and
 * BSR, and XADD, but not CMPXCHG.
 */
static bool can_pass_two_bytes(uint8_t opcode)
{
    static const uint8_t known[] = {0xA1, 0xA3, 0xA4, 0xA5, 0xA9, 0xAB, 0xAC, 0xAD,
                                    0xAF, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xBA, 0xBB,
                                    0xBC, 0xBD, 0xBE, 0xBF, 0xC0, 0xC1};

    if (opcode >= 0x90 && opcode <= 0x9F) {
        return true;
    }
    for (uint32_t at = 0; at < sizeof(known); at++) {
        if (known[at] == opcode) {
            return true;
        }
    }

    return false;
}

/* The others, at @p code: what follows one is read only where the opcode has a ModRM byte. */
static bool can_pass(const uint8_t *code)
{
    uint8_t opcode = code[0];

    if (opcode < 0x40) {
        /* Arithmetic with a ModRM operand; the POPs of segment registers. */
        return (opcode & 7U) <= 3U || (opcode & 7U) == 7U;
    }
    if (opcode < 0x80) {
        return false;
    }
    if (opcode <= 0x8F || (opcode >= 0xA0 && opcode <= 0xA3)) {
        /* Arithmetic, TEST, XCHG, MOV, and POP into memory. */
        return true;
    }

    switch (opcode) {
    case 0xC0:
    case 0xC1:
    case 0xD0:
    case 0xD1:
    case 0xD2:
    case 0xD3:
        /* Shifts and rotates. */
        return true;
    case 0xC4:
    case 0xC5:
    case 0xC6:
    case 0xC7:
    case 0xD7:
    case 0xF6:
    case 0xF7:
        /* LES, LDS, MOV of an immediate, XLAT; TEST, NOT, NEG, MUL and DIV. */
        return true;
    case 0xFE:
    case 0xFF:
        /* INC, DEC and the near CALL, by the ModRM byte's middle field. */
        return ((code[1] >> 3) & 7U) <= 2U;
    default:
        return false;
    }
}

/* Whether Windows 95 asks: the code is a module's, and it can pass over the instruction. */
static bool is_asked(const Fault16Event *event)
{
    const uint8_t *code = opcode_of(event);

    if (!event->in_module || !event->decoded ||
        (event->instruction.kind == Decode16Load && event->instruction.loads == Decode16Ss)) {
        return false;
    }
    for (uint32_t at = 0; at < event->instruction.prefix_bytes; at++) {
        if (event->bytes[at] == PREFIX_LOCK) {
            return false;
        }
    }

    return code[0] == TWO_BYTES ? can_pass_two_bytes(code[1]) : can_pass(code);
}

static fault16_kind_t kind_of(const Fault16Event *event)
{
    switch (event->vector) {
    case FAULT16_DIVIDE:
        return Fault16DivideError;
    case FAULT16_INVALID_OPCODE:
        return Fault16InvalidInstruction;
    case FAULT16_STACK:
        return Fault16StackFault;
    case FAULT16_PAGE:
        return event->decoded && has_null_operand(event) ? Fault16GeneralProtection
                                                         : Fault16PageFault;
    default:
        return Fault16GeneralProtection;
    }
}

/*
 * CLTS and the moves to and from the control and debug registers; not INVD and
 * WBINVD. PROVISIONAL for the test registers: the PC that was asked has none.
 */
static bool is_skipped(const Fault16Event *event)
{
    if (event->vector != FAULT16_GENERAL_PROTECTION || !event->decoded ||
        event->instruction.kind != Decode16Control) {
        return false;
    }

    uint8_t second = opcode_of(event)[1];

    return second != INVD && second != WBINVD;
}

Fault16Answer fault16_answer(const Fault16Event *event)
{
    Fault16Answer answer = {Fault16Fatal, kind_of(event)};

    if (is_skipped(event)) {
        answer.action = Fault16Skip;
    } else if (is_asked(event)) {
        answer.action = Fault16Ask;
    }

    return answer;
}

void fault16_pass_over(const Fault16Event *event, GuestRegs *regs)
{
    uint16_t *const segments[Decode16NoSegment] = {&regs->es, &regs->cs, &regs->ss,
                                                   &regs->ds, &regs->fs, &regs->gs};
    const uint8_t *code = opcode_of(event);
    bool keeps = code[0] == TWO_BYTES && (code[1] == LFS || code[1] == LGS);

    if (event->instruction.kind == Decode16Load && !keeps) {
        *segments[event->instruction.loads] = 0;
    }
    regs->eip = (regs->eip + event->instruction.length) & OFFSET_MASK;
}
