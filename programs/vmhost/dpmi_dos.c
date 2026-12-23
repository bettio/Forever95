/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What DOS and the BIOS do for a client's protected-mode code (ADR-337, 340).
 * INT 21h is served where it stands: the DOS layer takes a client's selectors
 * and its registers' width as they are, so nothing is copied to the low
 * megabyte and back; so are the calls of INT 10h and INT 33h that take a
 * pointer Windows 95 translates. A real-mode program that has hooked these
 * does not see those calls, where on Windows 95 it does. Every other
 * interrupt goes to real mode's handler, with real mode's segments: a pointer
 * it takes or gives is not a client's to use, on Windows 95 either (D3DOS:
 * INT 10h's 1130h, 1Bh and 4F00h).
 *
 * INT 2Fh's calls of Windows' own, 16xxh, answer a client as they do in real
 * mode, and the extended memory driver's, 43xxh, do not answer it (D3INFO).
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"

#define PARAGRAPH 16U
#define LOW_LAST 0x000FFFFFU
#define PSP_STACK 0x2EU
/* What INT 21h pushes in all on its caller's stack: the registers, and the INT's own frame. */
#define DOS_FRAME 24U
/* Of Microsoft's extensions to DPMI: 1.0. */
#define VENDOR_VERSION 0x0100U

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
 * A pointer to DOS's own memory, @p segment : @p reg as DOS answered it, as a
 * client reads one: a 16-bit client by a selector for the segment, a 32-bit
 * one by one over the first megabyte, the whole address in the register
 * (D3DOS). A null selector where there is none left to give (PROVISIONAL).
 */
static void pointer_answered(Dpmi *dpmi, Vm *vm, uint16_t *segment, uint32_t *reg)
{
    DpmiClient *client = dpmi->client;
    uint16_t paragraph = *segment;

    *segment = 0;
    if (!client->wide) {
        (void) dpmi_segment_selector(dpmi, vm, paragraph, segment);
        return;
    }
    if (client->low_selector == 0 && dpmi_selectors_take(dpmi, vm, 1, &client->low_selector) &&
        !dpmi_describe(vm, client->low_selector, 0, LOW_LAST, DPMI_DATA, false)) {
        dpmi_selectors_give(dpmi, vm, client->low_selector, 1);
        client->low_selector = 0;
    }
    *segment = client->low_selector;
    *reg = (uint32_t) paragraph * PARAGRAPH + (*reg & DPMI_WORD);
}

/*
 * What @p function left in DS and ES: a pointer where it answers one, and
 * otherwise the client's own selectors, whatever DOS had there (5D06h's DS
 * stays the client's, D3DOS). 2Fh's is the client's already.
 */
static void segments_answered(Dpmi *dpmi, Vm *vm, uint16_t function, const GuestRegs *asked,
                              GuestRegs *regs)
{
    uint8_t ah = (uint8_t) (function >> 8);

    if (ah == 0x34 || ah == 0x52) {
        pointer_answered(dpmi, vm, &regs->es, &regs->ebx);
    } else if (ah != 0x2F) {
        regs->es = asked->es;
    }
    if (function == 0x6300) {
        pointer_answered(dpmi, vm, &regs->ds, &regs->esi);
    } else {
        regs->ds = asked->ds;
    }
}

/*
 * 50h's and 62h's PSP is a selector to a client: its own for its own PSP,
 * 0002h's for another's. PROVISIONAL: 50h with a selector that is no
 * paragraph's changes nothing, and another's PSP was not asked there.
 */
static void psp_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    Dos *dos = dpmi->dos;
    uint16_t selector = dpmi->client->psp_selector;

    if (((regs->eax >> 8) & 0xFFU) == 0x50) {
        (void) dpmi_selector_paragraph(vm, (uint16_t) regs->ebx, &dos->psp);
        return;
    }
    if (dos->psp != dpmi->client->psp) {
        (void) dpmi_segment_selector(dpmi, vm, dos->psp, &selector);
    }
    dos_set_word(&regs->ebx, selector);
}

/* INT @p vector done by DOSHOST's own services with @p regs as they are, when they know it. */
static bool served_here(const Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs,
                        cpu_next_t *next_out)
{
    const Dos *dos = dpmi->dos;

    return dos->os->interrupt != NULL &&
           dos->os->interrupt(dos->os_context, vm, vector, regs, next_out);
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
    GuestRegs asked = *regs;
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
    case 0x50:
    case 0x51:
    case 0x62:
        psp_call(dpmi, vm, regs);
        return CpuGoOn;
    case 0x4B:
        return dpmi_exec(dpmi, vm, regs);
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
    if (!served_here(dpmi, vm, 0x21, regs, &next)) {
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
    segments_answered(dpmi, vm, (uint16_t) (asked.eax & DPMI_WORD), &asked, regs);

    return next;
}

/* 13h writes a string of the client's. PROVISIONAL: 10h's palettes come with graphics. */
static cpu_next_t video(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    cpu_next_t next;

    if (((regs->eax >> 8) & 0xFFU) == 0x13U && served_here(dpmi, vm, 0x10, regs, &next)) {
        return next;
    }

    return dpmi_reflect(dpmi, vm, 0x10, regs);
}

/*
 * The driver's calls with a pointer (D3DOS). A handler set from protected
 * mode is the client's to keep, and the driver, whose handlers are real
 * mode's, gets one of the ROM's that goes on to it. 0014h is not among those
 * Microsoft's extensions translate.
 */
static cpu_next_t mouse(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t function = regs->eax & DPMI_WORD;
    GuestRegs driver = *regs;
    cpu_next_t next;

    if (function == 0x000CU) {
        driver.es = DOS_STUB_SEGMENT;
        driver.edx = DPMI_AT_REAL_MOUSE;
        if (served_here(dpmi, vm, 0x33, &driver, &next)) {
            dpmi->client->mouse.selector = regs->es;
            dpmi->client->mouse.offset = cpu_offset(vm, regs->edx);
            return next;
        }
    } else if ((function == 0x0016U || function == 0x0017U) &&
               served_here(dpmi, vm, 0x33, regs, &next)) {
        return next;
    }

    return dpmi_reflect(dpmi, vm, 0x33, regs);
}

/* INT 15h's C0h answers a table of the BIOS's, which a client reads as it does DOS's (D3INFO). */
static cpu_next_t system_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    cpu_next_t next;

    if (((regs->eax >> 8) & 0xFFU) != 0xC0U || !served_here(dpmi, vm, 0x15, regs, &next)) {
        return dpmi_reflect(dpmi, vm, 0x15, regs);
    }
    pointer_answered(dpmi, vm, &regs->es, &regs->ebx);

    return next;
}

/* Whether DS:(E)SI names the extensions to DPMI that this file is about. */
static bool vendor_named(Vm *vm, const GuestRegs *regs)
{
    static const char vendor[] = "MS-DOS";
    char name[sizeof(vendor)];
    bool same = cpu_read(vm, regs->ds, cpu_offset(vm, regs->esi), name, sizeof(name));

    for (uint32_t at = 0; at < sizeof(name) && same; at++) {
        same = name[at] == vendor[at];
    }

    return same;
}

/*
 * The extensions' own two calls: their version, and a selector over the
 * descriptor table. Microsoft's text lets a host refuse the second, and this
 * one does: the table is the kernel's, and a program that wrote to it would
 * pass by every check there is. PROVISIONAL: the version, never asked.
 */
void dpmi_vendor_call(GuestRegs *regs)
{
    bool version = (regs->eax & DPMI_WORD) == 0;

    if (version) {
        dos_set_word(&regs->eax, VENDOR_VERSION);
    }
    regs->eflags = (regs->eflags & ~(uint32_t) CPU_FLAG_CARRY) | (version ? 0U : CPU_FLAG_CARRY);
}

static cpu_next_t multiplex(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t function = regs->eax & DPMI_WORD;
    cpu_next_t next;

    switch (function) {
    /* The caller is in protected mode. */
    case 0x1686:
        dos_set_word(&regs->eax, 0);
        return CpuGoOn;
    /* There already: Windows 95's host names its entry in real mode alone (D3ENTRY). */
    case 0x1687:
        return CpuGoOn;
    case 0x168A:
        if (vendor_named(vm, regs)) {
            regs->eax &= ~0xFFU;
            regs->es = dpmi->client->rom_selector;
            cpu_answer(vm, &regs->edi, DPMI_AT_VENDOR);
        }
        return CpuGoOn;
    default:
        break;
    }
    if ((function >> 8) == 0x43U) {
        return CpuGoOn;
    }
    if ((function >> 8) == 0x16U && served_here(dpmi, vm, 0x2F, regs, &next)) {
        return next;
    }

    return dpmi_reflect(dpmi, vm, 0x2F, regs);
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
    case 0x15:
        return system_call(dpmi, vm, regs);
    case 0x10:
        return video(dpmi, vm, regs);
    case 0x33:
        return mouse(dpmi, vm, regs);
    default:
        return dpmi_reflect(dpmi, vm, vector, regs);
    }
}
