/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client's calls into real mode, INT 31h 0300h to 0302h (ADR-338), as
 * Windows 95 made D3REAL's: the registers go in from a block of the client's
 * and come back into it, with words of its stack copied under the call.
 */
#include "dpmi_state.h"

#include <stddef.h>

#define INTERRUPT_CALL 0x00U
#define FAR_CALL 0x01U
#define FRAME_CALL 0x02U
/* The flags a caller gives and gets; the bit that is always set; the privilege it is shown. */
#define FLAGS_TAKEN 0x0FD5U
#define FLAGS_ALWAYS 0x0002U
#define FLAGS_SHOWN 0x3000U

/* The block at ES:(E)DI. */
#define BLOCK_EDI 0U
#define BLOCK_ESI 4U
#define BLOCK_EBP 8U
#define BLOCK_EBX 16U
#define BLOCK_EDX 20U
#define BLOCK_ECX 24U
#define BLOCK_EAX 28U
#define BLOCK_FLAGS 32U
#define BLOCK_ES 34U
#define BLOCK_DS 36U
#define BLOCK_FS 38U
#define BLOCK_GS 40U
#define BLOCK_IP 42U
#define BLOCK_CS 44U
#define BLOCK_SP 46U
#define BLOCK_SS 48U
#define BLOCK_SIZE 50U
/* What a call gives back of it: everything before the addresses it was given. */
#define BLOCK_ANSWERED BLOCK_IP

static uint16_t word_at(const uint8_t *block, uint32_t at)
{
    return (uint16_t) (block[at] | (block[at + 1U] << 8));
}

static uint32_t long_at(const uint8_t *block, uint32_t at)
{
    return word_at(block, at) | ((uint32_t) word_at(block, at + 2U) << 16);
}

static void put_word(uint8_t *block, uint32_t at, uint32_t value)
{
    block[at] = (uint8_t) (value & 0xFFU);
    block[at + 1U] = (uint8_t) ((value >> 8) & 0xFFU);
}

static void put_long(uint8_t *block, uint32_t at, uint32_t value)
{
    put_word(block, at, value & DPMI_WORD);
    put_word(block, at + 2U, value >> 16);
}

static void take_registers(const uint8_t *block, GuestRegs *regs)
{
    regs->edi = long_at(block, BLOCK_EDI);
    regs->esi = long_at(block, BLOCK_ESI);
    regs->ebp = long_at(block, BLOCK_EBP);
    regs->ebx = long_at(block, BLOCK_EBX);
    regs->edx = long_at(block, BLOCK_EDX);
    regs->ecx = long_at(block, BLOCK_ECX);
    regs->eax = long_at(block, BLOCK_EAX);
    regs->eflags = (word_at(block, BLOCK_FLAGS) & FLAGS_TAKEN) | FLAGS_ALWAYS;
    regs->es = word_at(block, BLOCK_ES);
    regs->ds = word_at(block, BLOCK_DS);
    regs->fs = word_at(block, BLOCK_FS);
    regs->gs = word_at(block, BLOCK_GS);
}

void dpmi_call_returned(Vm *vm, const GuestRegs *caller, const GuestRegs *regs)
{
    uint32_t offset = cpu_offset(vm, caller->edi);
    uint8_t block[BLOCK_ANSWERED];

    if (!cpu_read(vm, caller->es, offset, block, sizeof(block))) {
        return;
    }
    put_long(block, BLOCK_EDI, regs->edi);
    put_long(block, BLOCK_ESI, regs->esi);
    put_long(block, BLOCK_EBP, regs->ebp);
    put_long(block, BLOCK_EBX, regs->ebx);
    put_long(block, BLOCK_EDX, regs->edx);
    put_long(block, BLOCK_ECX, regs->ecx);
    put_long(block, BLOCK_EAX, regs->eax);
    put_word(block, BLOCK_FLAGS, (regs->eflags & FLAGS_TAKEN) | FLAGS_ALWAYS | FLAGS_SHOWN);
    put_word(block, BLOCK_ES, regs->es);
    put_word(block, BLOCK_DS, regs->ds);
    put_word(block, BLOCK_FS, regs->fs);
    put_word(block, BLOCK_GS, regs->gs);
    (void) cpu_write(vm, caller->es, offset, block, sizeof(block));
}

/* CX words from the client's stack, the first at SS:(E)SP, laid the same way at @p ss : @p sp. */
static bool copy_words(Vm *vm, const GuestRegs *regs, uint16_t ss, uint16_t sp)
{
    uint32_t from = cpu_segment_big(vm, regs->ss) ? regs->esp : regs->esp & DPMI_WORD;
    uint32_t count = regs->ecx & DPMI_WORD;
    uint16_t word;

    for (uint32_t at = 0; at < count; at++) {
        if (!cpu_read16(vm, regs->ss, from + 2U * at, &word) ||
            !cpu_low_write16(vm, ss, (uint16_t) (sp + 2U * at), word)) {
            return false;
        }
    }

    return true;
}

bool dpmi_real_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t how = regs->eax & 0xFFU;
    uint8_t block[BLOCK_SIZE];
    GuestRegs real = {0};
    uint32_t target;
    uint16_t ss;
    uint16_t sp;

    if (how > FRAME_CALL ||
        !cpu_read(vm, regs->es, cpu_offset(vm, regs->edi), block, sizeof(block))) {
        return false;
    }
    take_registers(block, &real);
    ss = word_at(block, BLOCK_SS);
    sp = word_at(block, BLOCK_SP);
    if (ss == 0 && sp == 0) {
        dpmi_real_stack(dpmi, &ss, &sp);
    }
    sp = (uint16_t) (sp - 2U * (regs->ecx & DPMI_WORD));
    target = how == INTERRUPT_CALL ? dpmi_real_vector(vm, (uint8_t) (regs->ebx & 0xFFU))
                                   : long_at(block, BLOCK_IP);
    if (!copy_words(vm, regs, ss, sp)) {
        return false;
    }
    real.ss = ss;
    real.esp = sp;

    return how == FAR_CALL ? dpmi_enter_procedure(dpmi, vm, regs, &real, target, DpmiLevelCalled)
                           : dpmi_enter_called(dpmi, vm, regs, &real, target, DpmiLevelCalled);
}
