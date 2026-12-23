/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What DOS and the BIOS do for a client's protected-mode code (ADR-337). INT
 * 21h is served where it stands: the DOS layer takes a client's selectors and
 * its registers' width as they are, so nothing is copied to the low megabyte
 * and back. A real-mode program that has hooked INT 21h does not see those
 * calls, where on Windows 95 it does. Every other interrupt goes to real
 * mode's handler.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"

#define PSP_STACK 0x2EU
/* What INT 21h pushes in all on its caller's stack: the registers, and the INT's own frame. */
#define DOS_FRAME 24U

/*
 * Where DOS keeps its caller's stack, the PSP has real mode's in the area, as
 * when Windows 95's host makes the call there (D3ENTRY: 2Eh to 31h change).
 */
static void keep_stack(Dpmi *dpmi, Vm *vm)
{
    (void) cpu_low_write16(vm, dpmi->dos->psp, PSP_STACK, DPMI_REAL_SP - DOS_FRAME);
    (void) cpu_low_write16(vm, dpmi->dos->psp, PSP_STACK + 2U, dpmi->client->area);
}

/*
 * The disk transfer area is the client's while its call is served, and real
 * mode's again after it: each mode's calls keep their own.
 */
static cpu_next_t dos_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    Dos *dos = dpmi->dos;
    DpmiClient *client = dpmi->client;
    uint16_t segment = dos->dta_segment;
    uint32_t offset = dos->dta_offset;
    DpmiAddress handler;
    cpu_next_t next;

    keep_stack(dpmi, vm);
    switch ((regs->eax >> 8) & 0xFFU) {
    /* The vectors of protected mode, the same ones 0204h and 0205h reach (D3INT). */
    case 0x25:
        handler.selector = regs->ds;
        handler.offset = cpu_offset(vm, regs->edx);
        dpmi_handler_set(client, (uint8_t) (regs->eax & 0xFFU), handler);
        return CpuGoOn;
    case 0x35:
        dpmi_handler_get(client, (uint8_t) (regs->eax & 0xFFU), &handler);
        regs->es = handler.selector;
        cpu_answer(vm, &regs->ebx, handler.offset);
        return CpuGoOn;
    case 0x51:
    case 0x62:
        dos_set_word(&regs->ebx, client->psp_selector);
        return CpuGoOn;
    /* Memory past the megabyte, where real mode's calls give DOS's own (D3MEM). */
    case 0x48:
    case 0x49:
    case 0x4A:
        (void) dpmi_program_memory(dpmi, vm, regs);
        dos_note_failure(dos, regs);
        return CpuGoOn;
    default:
        break;
    }
    dos->dta_segment = client->dta.selector;
    dos->dta_offset = client->dta.offset;
    if (dos->os->interrupt == NULL ||
        !dos->os->interrupt(dos->os_context, vm, 0x21, regs, &next)) {
        next = dos_int21(vm, regs);
    }
    /* A program that ended is no client any more, and DOS's area is its parent's by now. */
    if (vm->mode != CpuModeProtected) {
        return next;
    }
    client->dta.selector = dos->dta_segment;
    client->dta.offset = dos->dta_offset;
    dos->dta_segment = segment;
    dos->dta_offset = offset;

    return next;
}

static cpu_next_t multiplex(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    switch (regs->eax & DPMI_WORD) {
    /* The caller is in protected mode. */
    case 0x1686:
        dos_set_word(&regs->eax, 0);
        return CpuGoOn;
    /* There already: Windows 95's host names its entry in real mode alone (D3ENTRY). */
    case 0x1687:
        return CpuGoOn;
    default:
        return dpmi_reflect(dpmi, vm, 0x2F, regs);
    }
}

cpu_next_t dpmi_default(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs)
{
    switch (vector) {
    case 0x31:
        return dpmi_call(dpmi, vm, regs);
    case 0x21:
        return dos_call(dpmi, vm, regs);
    case 0x2F:
        return multiplex(dpmi, vm, regs);
    default:
        return dpmi_reflect(dpmi, vm, vector, regs);
    }
}
