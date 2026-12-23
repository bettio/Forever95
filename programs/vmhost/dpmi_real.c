/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The ways to real mode and back that a client asks for, INT 31h 0300h to
 * 0306h (ADR-338, 341), as Windows 95 made D3REAL's. A call: the registers go
 * in from a block of the client's and come back into it, with words of its
 * stack copied under the call. A callback: a real-mode address that runs a
 * procedure of the client's, with real mode's registers in such a block. And
 * where a client finds the raw switch, by which it goes itself.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"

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

#define PARAGRAPH 16U
/*
 * Callback n's address is n segments below the ROM's and 16 n bytes further,
 * as far as an offset goes: one HLT, which its segment tells apart. Windows
 * 95's are names of one byte too (D3REAL's raw lines).
 */
#define CALLBACK_SEGMENT(number) (DOS_STUB_SEGMENT - (number))
#define CALLBACK_OFFSET(number) (DPMI_AT_CALLBACK + (number) * PARAGRAPH)
#define CALLBACK_LINEAR (DOS_STUB_SEGMENT * PARAGRAPH + DPMI_AT_CALLBACK)
#define LAST_CALLBACK ((DPMI_WORD - DPMI_AT_CALLBACK) / PARAGRAPH)

/* The room Windows 95 asks for a state. */
#define STATE_SIZE 0x24U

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

static void put_registers(uint8_t *block, const GuestRegs *regs)
{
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
}

void dpmi_call_returned(Vm *vm, const GuestRegs *caller, const GuestRegs *regs)
{
    uint32_t offset = cpu_offset(vm, caller->edi);
    uint8_t block[BLOCK_ANSWERED];

    if (cpu_read(vm, caller->es, offset, block, sizeof(block))) {
        put_registers(block, regs);
        (void) cpu_write(vm, caller->es, offset, block, sizeof(block));
    }
}

/* What is between the registers in the block is the client's, and stays. */
bool dpmi_block_give(Vm *vm, DpmiAddress at, const GuestRegs *regs)
{
    uint8_t block[BLOCK_SIZE];

    if (!cpu_read(vm, at.selector, at.offset, block, sizeof(block))) {
        return false;
    }
    put_registers(block, regs);
    put_word(block, BLOCK_IP, regs->eip);
    put_word(block, BLOCK_CS, regs->cs);
    put_word(block, BLOCK_SP, regs->esp);
    put_word(block, BLOCK_SS, regs->ss);

    return cpu_write(vm, at.selector, at.offset, block, sizeof(block));
}

bool dpmi_block_take(Vm *vm, const GuestRegs *at, GuestRegs *regs_out)
{
    uint8_t block[BLOCK_SIZE];

    if (!cpu_read(vm, at->es, cpu_offset(vm, at->edi), block, sizeof(block))) {
        return false;
    }
    take_registers(block, regs_out);
    regs_out->eip = word_at(block, BLOCK_IP);
    regs_out->cs = word_at(block, BLOCK_CS);
    regs_out->esp = word_at(block, BLOCK_SP);
    regs_out->ss = word_at(block, BLOCK_SS);

    return true;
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
    target = how == INTERRUPT_CALL ? dpmi_real_handler(vm, (uint8_t) (regs->ebx & 0xFFU))
                                   : long_at(block, BLOCK_IP);
    if (!copy_words(vm, regs, ss, sp)) {
        return false;
    }
    real.ss = ss;
    real.esp = sp;

    return how == FAR_CALL ? dpmi_enter_procedure(dpmi, vm, regs, &real, target, DpmiLevelCalled)
                           : dpmi_enter_called(dpmi, vm, regs, &real, target, DpmiLevelCalled);
}

/*
 * Where the list has the callback of address @p segment : @p offset, whichever
 * client's it is: a child's code may come to its parent's. NULL for no one's.
 */
static DpmiCallback **callback_at(Dpmi *dpmi, uint32_t segment, uint32_t offset)
{
    for (DpmiCallback **link = &dpmi->callbacks; *link != NULL; link = &(*link)->next) {
        if (segment == CALLBACK_SEGMENT((*link)->number) &&
            offset == CALLBACK_OFFSET((*link)->number)) {
            return link;
        }
    }

    return NULL;
}

/*
 * 0303h takes any two addresses as they are, a null one too (D3REAL). The
 * selector for real mode's stack is the callback's own, so that one entered
 * inside another leaves the other's where it was.
 */
static bool callback_make(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiCallback **link = &dpmi->callbacks;
    DpmiCallback *callback;
    uint32_t number = 0;

    while (*link != NULL && (*link)->number == number) {
        link = &(*link)->next;
        number++;
    }
    callback = number <= LAST_CALLBACK ? dpmi_take(dpmi, sizeof(*callback)) : NULL;
    if (callback == NULL) {
        return false;
    }
    if (!dpmi_selectors_take(dpmi, vm, 1, &callback->stack_selector)) {
        dpmi_give(dpmi, callback);
        return false;
    }
    callback->client = dpmi->client;
    callback->number = number;
    callback->procedure.selector = regs->ds;
    callback->procedure.offset = cpu_offset(vm, regs->esi);
    callback->block.selector = regs->es;
    callback->block.offset = cpu_offset(vm, regs->edi);
    callback->next = *link;
    *link = callback;
    dos_set_word(&regs->ecx, (uint16_t) CALLBACK_SEGMENT(number));
    dos_set_word(&regs->edx, (uint16_t) CALLBACK_OFFSET(number));

    return true;
}

static bool callback_end(Dpmi *dpmi, Vm *vm, const GuestRegs *regs)
{
    DpmiCallback **link = callback_at(dpmi, regs->ecx & DPMI_WORD, regs->edx & DPMI_WORD);

    if (link == NULL || (*link)->client != dpmi->client) {
        return false;
    }

    DpmiCallback *callback = *link;

    *link = callback->next;
    dpmi_selectors_give(dpmi, vm, callback->stack_selector, 1);
    dpmi_give(dpmi, callback);

    return true;
}

void dpmi_callbacks_end(Dpmi *dpmi)
{
    DpmiCallback **link = &dpmi->callbacks;

    while (*link != NULL) {
        DpmiCallback *callback = *link;

        if (callback->client == dpmi->client) {
            *link = callback->next;
            dpmi_give(dpmi, callback);
        } else {
            link = &callback->next;
        }
    }
}

/* One that was given back has only the RETF after its HLT: whoever calls it still goes on. */
bool dpmi_callback_called(Dpmi *dpmi, Vm *vm, GuestRegs *regs, cpu_next_t *next_out)
{
    uint32_t offset = (regs->eip - 1U) & DPMI_WORD;
    DpmiCallback **link;

    if ((uint32_t) regs->cs * PARAGRAPH + offset != CALLBACK_LINEAR) {
        return false;
    }
    link = callback_at(dpmi, regs->cs, offset);
    if (link != NULL && !dpmi_enter_callback(dpmi, vm, regs, *link)) {
        *next_out = dpmi_lost(dpmi);
    }

    return true;
}

/*
 * 0305h's routine: AL 0 has what the other mode left written at ES:(E)DI, 1
 * takes it back. The host tells what goes on there by the stack
 * (dpmi_levels.c) and needs nothing kept, so what it writes is zeros.
 */
void dpmi_state_call(Vm *vm, const GuestRegs *regs)
{
    static const uint8_t state[STATE_SIZE];

    if ((regs->eax & 0xFFU) == 0) {
        (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), state, sizeof(state));
    }
}

/* A place of the ROM's by both its names: BX:CX real mode's, SI:(E)DI the client's. */
static void answer_place(const Dpmi *dpmi, const Vm *vm, GuestRegs *regs, uint32_t at)
{
    dos_set_word(&regs->ebx, DOS_STUB_SEGMENT);
    dos_set_word(&regs->ecx, (uint16_t) at);
    dos_set_word(&regs->esi, dpmi->client->rom_selector);
    cpu_answer(vm, &regs->edi, at);
}

bool dpmi_real_address(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    switch (regs->eax & 0xFFU) {
    case 0x03:
        return callback_make(dpmi, vm, regs);
    case 0x04:
        return callback_end(dpmi, vm, regs);
    case 0x05:
        answer_place(dpmi, vm, regs, DPMI_AT_STATE);
        dos_set_word(&regs->eax, STATE_SIZE);
        return true;
    case 0x06:
        answer_place(dpmi, vm, regs, DPMI_AT_SWITCH);
        return true;
    default:
        return false;
    }
}
