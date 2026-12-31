/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client's interrupts (ADR-338): the handlers it sets for protected mode
 * and for real mode, INT 31h 0200h to 0205h and 0900h to 0902h, and which
 * handler gets what, as Windows 95 did for D3INT.
 *
 * A vector no handler was set for has a stub of the ROM's as its handler, a
 * HLT and an IRET, which a program's own handler may go on to. It stands for
 * what the host does by itself.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"

#define BREAKPOINT 3U
#define OVERFLOW 4U
#define USER_TICK 0x1CU
#define COPROCESSOR 0x75U
#define DEVICES_END 0x10U
#define SLAVE_DEVICES 0x70U
#define SLAVE_DEVICES_END 0x78U
#define STUB_SIZE 2U

bool dpmi_handled(const DpmiClient *client, uint8_t vector)
{
    return ((client->handled[vector / 32U] >> (vector % 32U)) & 1U) != 0;
}

void dpmi_handler_get(const DpmiClient *client, uint8_t vector, DpmiAddress *handler_out)
{
    if (dpmi_handled(client, vector)) {
        *handler_out = client->handlers[vector];
        return;
    }
    handler_out->selector = client->rom_selector;
    handler_out->offset = vector * STUB_SIZE;
}

/* The vector's own stub put back is no handler, so what comes goes to the host at once. */
void dpmi_handler_set(DpmiClient *client, uint8_t vector, DpmiAddress handler)
{
    uint32_t bit = 1U << (vector % 32U);

    client->handlers[vector] = handler;
    client->handled[vector / 32U] |= bit;
    if (handler.selector == client->rom_selector && handler.offset == vector * STUB_SIZE) {
        client->handled[vector / 32U] &= ~bit;
    }
}

/*
 * An INT the client makes goes to its handler on the stack it is on. The
 * processor's own vectors and the devices' turn the virtual interrupt flag
 * off, and nothing but the handler's STI turns it on again: an IRET does not.
 * PROVISIONAL: of these ranges D3INT asked 01h, 03h, 05h and 70h.
 */
cpu_next_t dpmi_software(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs)
{
    DpmiAddress handler;
    uint32_t interrupts = regs->eflags & CPU_FLAG_INTERRUPT;

    if (!dpmi_handled(dpmi->client, vector)) {
        return dpmi_default(dpmi, vm, vector, regs);
    }
    dpmi_handler_get(dpmi->client, vector, &handler);
    if (!cpu_interrupt_enter(vm, regs, handler.selector, handler.offset)) {
        return dpmi_lost(dpmi);
    }
    if (vector >= DEVICES_END && (vector < SLAVE_DEVICES || vector >= SLAVE_DEVICES_END)) {
        regs->eflags |= interrupts;
    }

    return CpuGoOn;
}

/*
 * A handler that goes on to its vector's stub has the host do what it would
 * have done for the INT itself, with the interrupted code's virtual flag, and
 * the answer in the flags is the one the stub's IRET takes (D3INT: real mode's
 * INT 8 finds the flag on though the handler before it ran with it off).
 */
bool dpmi_stub(Dpmi *dpmi, Vm *vm, uint32_t at, GuestRegs *regs, cpu_next_t *next_out)
{
    if (at >= DPMI_VECTORS * STUB_SIZE || at % STUB_SIZE != 0) {
        return false;
    }
    dpmi_stub_entered(dpmi, vm, regs);
    *next_out = dpmi_default(dpmi, vm, (uint8_t) (at / STUB_SIZE), regs);
    dpmi_stub_answers(dpmi, vm, regs);

    return true;
}

/*
 * In protected mode INT 3 and INTO are the processor's exceptions 3 and 4,
 * whichever way they are written, and every other INT is only an interrupt.
 *
 * In real mode only INT 1Ch is a client's: the BIOS makes it at each tick,
 * and Windows 95 gives it to the protected-mode handler first (D3INT). INT
 * 75h is the coprocessor's interrupt, which the ROM passes on so. INT 23h and
 * 24h come there too, by the vectors the host took at the switch.
 */
bool dpmi_interrupt(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs, cpu_next_t *next_out)
{
    if (vm->mode == CpuModeProtected) {
        *next_out = vector == BREAKPOINT || vector == OVERFLOW
                        ? dpmi_raise(dpmi, vm, vector, 0, regs)
                        : dpmi_software(dpmi, vm, vector, regs);
        return true;
    }
    if ((vector != USER_TICK && vector != COPROCESSOR) || dpmi->client == NULL ||
        !dpmi_handled(dpmi->client, vector) ||
        !dpmi_enter_handler(dpmi, vm, regs, vector, regs->eflags & CPU_FLAG_INTERRUPT)) {
        return false;
    }
    *next_out = CpuGoOn;

    return true;
}

bool dpmi_deliver(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint8_t vector)
{
    uint32_t handler;

    if (dpmi->client != NULL && dpmi_handled(dpmi->client, vector)) {
        return dpmi_enter_handler(dpmi, vm, regs, vector, 0);
    }
    if (vm->mode != CpuModeProtected) {
        return false;
    }
    handler = dpmi_real_vector(vm, vector);

    return dpmi_enter_real(dpmi, vm, regs, (uint16_t) (handler >> 16),
                           (uint16_t) (handler & DPMI_WORD));
}

/* CX:(E)DX, an address answered or given. */
static void answer_address(const Vm *vm, GuestRegs *regs, DpmiAddress address)
{
    dos_set_word(&regs->ecx, address.selector);
    cpu_answer(vm, &regs->edx, address.offset);
}

static DpmiAddress address_given(const Vm *vm, const GuestRegs *regs)
{
    DpmiAddress address = {cpu_offset(vm, regs->edx), (uint16_t) (regs->ecx & DPMI_WORD)};

    return address;
}

bool dpmi_vectors_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiClient *client = dpmi->client;
    uint8_t vector = (uint8_t) (regs->ebx & 0xFFU);
    DpmiAddress address;
    uint32_t handler;

    switch (regs->eax & 0xFFU) {
    case 0x00:
        handler = dpmi_real_vector(vm, vector);
        dos_set_word(&regs->ecx, (uint16_t) (handler >> 16));
        dos_set_word(&regs->edx, (uint16_t) (handler & DPMI_WORD));
        return true;
    case 0x01:
        dpmi_set_real_vector(vm, vector,
                             ((regs->ecx & DPMI_WORD) << 16) | (regs->edx & DPMI_WORD));
        return true;
    /* The exceptions' handlers, kept as they are given: any selector will do, here and in 0205h. */
    case 0x02:
        if (vector >= DPMI_EXCEPTIONS) {
            return false;
        }
        answer_address(vm, regs, client->faults[vector]);
        return true;
    case 0x03:
        if (vector >= DPMI_EXCEPTIONS) {
            return false;
        }
        client->faults[vector] = address_given(vm, regs);
        return true;
    case 0x04:
        dpmi_handler_get(client, vector, &address);
        answer_address(vm, regs, address);
        return true;
    case 0x05:
        dpmi_handler_set(client, vector, address_given(vm, regs));
        return true;
    default:
        return false;
    }
}

/* 0900h, 0901h and 0902h answer the virtual interrupt flag as it was, AH as it is. */
bool dpmi_flag_call(GuestRegs *regs)
{
    uint32_t function = regs->eax & 0xFFU;
    uint32_t before = (regs->eflags & CPU_FLAG_INTERRUPT) != 0 ? 1U : 0U;

    if (function > 2U) {
        return false;
    }
    if (function == 0) {
        regs->eflags &= ~(uint32_t) CPU_FLAG_INTERRUPT;
    } else if (function == 1U) {
        regs->eflags |= CPU_FLAG_INTERRUPT;
    }
    regs->eax = (regs->eax & ~0xFFU) | before;

    return true;
}
