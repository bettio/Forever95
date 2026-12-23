/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI host's clients (ADR-337): the switch that makes a real-mode
 * program one, what of the guest's events is the host's to serve, and the
 * client's end.
 *
 * The low megabyte stays where it is, and so does all DOS keeps there: only
 * the way the program's code names memory changes.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"
#include "segments.h"

#define OPCODE_HLT 0xF4U
#define OPCODE_IRET 0xCFU
#define OPCODE_RETF 0xCBU
#define STACK_FAULT 12U
#define SEGMENT_LAST 0xFFFFU
#define PSP_LAST 0xFFU
#define PSP_ENVIRONMENT 0x2CU
#define PARAGRAPH 16U

/* 1687h's answer: 32-bit programs too, a 486, DPMI 0.90 (Windows 95's own: D1MPLX, D3ENTRY). */
#define FOUND_FLAGS 0x0001U
#define FOUND_PROCESSOR 0x0104U
#define FOUND_VERSION 0x005AU

void *dpmi_take(Dpmi *dpmi, uint32_t size)
{
    return dpmi->os->take(dpmi->os_context, size);
}

void dpmi_give(Dpmi *dpmi, void *memory)
{
    dpmi->os->give(dpmi->os_context, memory);
}

cpu_next_t dpmi_ends_by(Dpmi *dpmi, uint8_t vector)
{
    dpmi->dos->faulted = true;
    dpmi->dos->fault_vector = vector;

    return CpuStop;
}

cpu_next_t dpmi_lost(Dpmi *dpmi)
{
    return dpmi_ends_by(dpmi, STACK_FAULT);
}

void dpmi_start(Dpmi *dpmi, const DpmiOs *os, void *os_context, Dos *dos, DosMemory *memory,
                const DpmiAmounts *amounts)
{
    dpmi->os = os;
    dpmi->os_context = os_context;
    dpmi->dos = dos;
    dpmi->memory = memory;
    dpmi->amounts = *amounts;
    dpmi->client = NULL;
    dpmi->newest = NULL;
    dpmi->callbacks = NULL;
    dpmi->level = NULL;
    dpmi->spare = NULL;
    dpmi->covered = DPMI_TABLE_STEP;
    dpmi->free_from = DPMI_NAMED;
    for (uint32_t at = 0; at < sizeof(dpmi->said) / sizeof(dpmi->said[0]); at++) {
        dpmi->said[at] = 0;
    }
}

bool dpmi_lay(Vm *vm)
{
    uint8_t code[DPMI_ROM_END - DPMI_AT_ENTRY];

    for (uint32_t at = 0; at < sizeof(code); at++) {
        code[at] = OPCODE_HLT;
    }
    code[DPMI_AT_STATE + 1U - DPMI_AT_ENTRY] = OPCODE_RETF;
    code[DPMI_AT_REAL_BREAK + 1U - DPMI_AT_ENTRY] = OPCODE_IRET;
    code[DPMI_AT_REAL_CRITICAL + 1U - DPMI_AT_ENTRY] = OPCODE_IRET;
    code[DPMI_AT_REAL_MOUSE + 1U - DPMI_AT_ENTRY] = OPCODE_RETF;
    code[DPMI_AT_CALLBACK + 1U - DPMI_AT_ENTRY] = OPCODE_RETF;
    code[DPMI_AT_VENDOR + 1U - DPMI_AT_ENTRY] = OPCODE_RETF;

    return cpu_low_write(vm, DOS_STUB_SEGMENT, DPMI_AT_ENTRY, code, sizeof(code));
}

bool dpmi_found(const Vm *vm, GuestRegs *regs)
{
    if (vm->mode != CpuModeReal) {
        return false;
    }
    switch (regs->eax & DPMI_WORD) {
    /* Whether the caller is in protected mode: AX stays as it came when it is not. */
    case 0x1686:
        return true;
    case 0x1687:
        dos_set_word(&regs->eax, 0);
        dos_set_word(&regs->ebx, FOUND_FLAGS);
        dos_set_word(&regs->ecx, FOUND_PROCESSOR);
        dos_set_word(&regs->edx, FOUND_VERSION);
        dos_set_word(&regs->esi, DPMI_AREA);
        dos_set_word(&regs->edi, DPMI_AT_ENTRY);
        regs->es = DOS_STUB_SEGMENT;
        return true;
    default:
        return false;
    }
}

static uint32_t rom_address(uint32_t offset)
{
    return ((uint32_t) DOS_STUB_SEGMENT << 16) | offset;
}

/* One of the two vectors pointed @p to, if it is still where it was left, at @p from. */
static void vector_move(Vm *vm, uint8_t vector, uint32_t from, uint32_t to)
{
    if (dpmi_real_vector(vm, vector) == from) {
        dpmi_set_real_vector(vm, vector, to);
    }
}

void dpmi_vectors_take(const Dpmi *dpmi, Vm *vm)
{
    vector_move(vm, DPMI_BREAK, dpmi->client->real_break, rom_address(DPMI_AT_REAL_BREAK));
    vector_move(vm, DPMI_CRITICAL, dpmi->client->real_critical,
                rom_address(DPMI_AT_REAL_CRITICAL));
}

/* A vector the program has pointed elsewhere since is left there, as any other is (D3DOS). */
void dpmi_vectors_give(const Dpmi *dpmi, Vm *vm)
{
    vector_move(vm, DPMI_BREAK, rom_address(DPMI_AT_REAL_BREAK), dpmi->client->real_break);
    vector_move(vm, DPMI_CRITICAL, rom_address(DPMI_AT_REAL_CRITICAL),
                dpmi->client->real_critical);
}

/* The descriptors' table, the VM's own from the first switch on. */
static bool table_there(Dpmi *dpmi, Vm *vm)
{
    if (vm->segments == NULL) {
        vm->segments = dpmi_take(dpmi, sizeof(*vm->segments));
    }

    return vm->segments != NULL;
}

/*
 * The stack for the handlers in protected mode. Its selector is a 16-bit
 * client's first; a 32-bit client's is none of those it counts (D3EXC, and
 * the numbers D3ENTRY and D3SEL got).
 */
static bool stack_make(Dpmi *dpmi, Vm *vm, DpmiClient *client)
{
    if (!cpu_memory_take(vm, DPMI_STACK_SIZE, &client->stack_linear)) {
        client->stack_linear = 0;
        return false;
    }
    if (!(client->wide ? dpmi_selector_own(vm, &client->stack_selector)
                       : dpmi_selectors_take(dpmi, vm, 1, &client->stack_selector))) {
        return false;
    }

    return dpmi_describe(vm, client->stack_selector, client->stack_linear, DPMI_STACK_SIZE - 1U,
                         DPMI_DATA, client->wide);
}

/*
 * The ROM as code of the client's own width, and with it the handlers it
 * starts with. Its selector too is none of those a client counts.
 */
static bool rom_make(Vm *vm, DpmiClient *client)
{
    if (!dpmi_selector_own(vm, &client->rom_selector)) {
        return false;
    }
    for (uint32_t fault = 0; fault < DPMI_EXCEPTIONS; fault++) {
        client->faults[fault].selector = client->rom_selector;
        client->faults[fault].offset = DPMI_AT_FAULTS + fault;
    }

    return dpmi_describe(vm, client->rom_selector, (uint32_t) DOS_STUB_SEGMENT * PARAGRAPH,
                         SEGMENT_LAST, DPMI_CODE, client->wide);
}

/* A new selector for the @p limit + 1 bytes at @p paragraph. */
static bool selector_for(Dpmi *dpmi, Vm *vm, uint16_t paragraph, uint32_t limit, uint8_t access,
                         bool big, uint16_t *selector_out)
{
    return dpmi_selectors_take(dpmi, vm, 1, selector_out) &&
           dpmi_describe(vm, *selector_out, (uint32_t) paragraph * PARAGRAPH, limit, access, big);
}

/*
 * The PSP names its program's environment by a selector while the client
 * lives, as long as the environment's block is (D3ENTRY). A program that gave
 * its environment back and says so has none to name.
 */
static bool environment_named(Dpmi *dpmi, Vm *vm, DpmiClient *client)
{
    uint16_t environment = 0;
    uint16_t paragraphs = 0;
    uint32_t limit = SEGMENT_LAST;
    uint16_t selector;

    (void) cpu_low_read16(vm, client->psp, PSP_ENVIRONMENT, &environment);
    if (environment == 0) {
        return true;
    }
    if (dos_memory_size(vm, environment, &paragraphs) && paragraphs != 0) {
        limit = (uint32_t) paragraphs * PARAGRAPH - 1U;
    }
    if (!selector_for(dpmi, vm, environment, limit, DPMI_DATA, client->wide, &selector)) {
        return false;
    }
    client->environment = environment;

    return cpu_low_write16(vm, client->psp, PSP_ENVIRONMENT, selector);
}

/* The disk transfer area as DOS has it now, for protected mode's calls. */
static bool transfer_area_named(Dpmi *dpmi, Vm *vm, DpmiClient *client)
{
    const Dos *dos = dpmi->dos;

    client->dta.offset = dos->dta_offset;
    client->dta.selector = client->psp_selector;

    return dos->dta_segment == client->psp ||
           dpmi_segment_selector(dpmi, vm, dos->dta_segment, &client->dta.selector);
}

/* The newest client's end, whatever it still holds, or a switch that failed half-way. */
static void client_end(Dpmi *dpmi, Vm *vm)
{
    DpmiClient *client = dpmi->client;

    while (dpmi->level != NULL && dpmi->level != client->under) {
        dpmi_level_drop(dpmi);
    }
    dpmi_callbacks_end(dpmi);
    dpmi_memory_end(dpmi, vm);
    for (uint32_t index = 0; index < CPU_SELECTORS; index++) {
        if (((client->owned[index / 32U] >> (index % 32U)) & 1U) != 0) {
            cpu_selectors_free(vm, CPU_SELECTOR(index), 1);
        }
    }
    if (client->stack_selector != 0) {
        cpu_selectors_free(vm, client->stack_selector, 1);
    }
    if (client->rom_selector != 0) {
        cpu_selectors_free(vm, client->rom_selector, 1);
    }
    if (client->stack_linear != 0) {
        vm->backend->memory_release(vm, client->stack_linear);
    }
    while (client->segments != NULL) {
        DpmiSegment *segment = client->segments;

        client->segments = segment->next;
        dpmi_give(dpmi, segment);
    }
    if (client->environment != 0) {
        (void) cpu_low_write16(vm, client->psp, PSP_ENVIRONMENT, client->environment);
    }
    dpmi_vectors_give(dpmi, vm);
    dpmi->newest = client->outer;
    dpmi->client = client->outer;
    dpmi->free_from = DPMI_NAMED;
    vm->mode = CpuModeReal;
    vm->wide = dpmi->client != NULL && dpmi->client->wide;
    dpmi_give(dpmi, client);
}

/*
 * The program that called becomes a client, @p regs its registers where the
 * call returns to: each general one stays as it is (D3ENTRY), the segment
 * ones name what they named, and ES the PSP. Windows 95 gave the selectors in
 * this order: the data's, one for DS and SS where they are the same, the
 * code's, the PSP's, the environment's.
 */
static bool client_make(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiClient *client = table_there(dpmi, vm) ? dpmi_take(dpmi, sizeof(*client)) : NULL;
    uint16_t cs = 0;
    uint16_t ds = 0;
    uint16_t ss = 0;

    if (client == NULL) {
        return false;
    }
    client->outer = dpmi->newest;
    client->under = dpmi->level;
    client->wide = (regs->eax & 1U) != 0;
    client->psp = dpmi->dos->psp;
    client->area = regs->es;
    client->real.ds = regs->ds;
    client->real.es = regs->es;
    client->real.fs = regs->fs;
    client->real.gs = regs->gs;
    client->real_break = dpmi_real_vector(vm, DPMI_BREAK);
    client->real_critical = dpmi_real_vector(vm, DPMI_CRITICAL);
    dpmi->client = client;
    dpmi->newest = client;

    bool made = stack_make(dpmi, vm, client) && rom_make(vm, client) &&
                selector_for(dpmi, vm, regs->ds, SEGMENT_LAST, DPMI_DATA, client->wide, &ds);

    ss = ds;
    made = made &&
           (regs->ss == regs->ds ||
            selector_for(dpmi, vm, regs->ss, SEGMENT_LAST, DPMI_DATA, client->wide, &ss)) &&
           selector_for(dpmi, vm, regs->cs, SEGMENT_LAST, DPMI_CODE, false, &cs) &&
           selector_for(dpmi, vm, client->psp, PSP_LAST, DPMI_DATA, client->wide,
                        &client->psp_selector) &&
           environment_named(dpmi, vm, client) && transfer_area_named(dpmi, vm, client);
    if (!made) {
        client_end(dpmi, vm);
        return false;
    }
    dpmi_vectors_take(dpmi, vm);
    regs->cs = cs;
    regs->ds = ds;
    regs->ss = ss;
    regs->es = client->psp_selector;
    regs->fs = 0;
    regs->gs = 0;
    regs->esp &= DPMI_WORD;
    regs->eflags &= DPMI_CLIENT_FLAGS & ~CPU_FLAG_CARRY;
    vm->mode = CpuModeProtected;
    vm->wide = client->wide;

    return true;
}

/* The entry 1687h names, called far: back in real mode with the carry set, if it cannot switch. */
static void enter_protected(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    if (cpu_far_return(vm, regs, 0) && !client_make(dpmi, vm, regs)) {
        regs->eflags |= CPU_FLAG_CARRY;
    }
}

/*
 * INT 23h or 24h in real mode while there is a client: its own handler in
 * protected mode, then on by the stub's IRET; where it has set none, the
 * handler the vector had before the switches, those of the clients under
 * this one included, with the frame it was given.
 */
static void real_vector_taken(Dpmi *dpmi, Vm *vm, uint32_t at, GuestRegs *regs)
{
    uint8_t vector = at == DPMI_AT_REAL_BREAK ? DPMI_BREAK : DPMI_CRITICAL;
    uint32_t handler = rom_address(at);

    if (dpmi->client != NULL && dpmi_handled(dpmi->client, vector) &&
        dpmi_enter_handler(dpmi, vm, regs, vector, 0)) {
        return;
    }

    for (const DpmiClient *client = dpmi->client; client != NULL && handler == rom_address(at);
         client = client->outer) {
        handler = at == DPMI_AT_REAL_BREAK ? client->real_break : client->real_critical;
    }
    if (handler != rom_address(at)) {
        regs->cs = (uint16_t) (handler >> 16);
        regs->eip = handler & DPMI_WORD;
    }
}

bool dpmi_halt(Dpmi *dpmi, Vm *vm, GuestRegs *regs, cpu_next_t *next_out)
{
    uint32_t at = (regs->eip - 1U) & DPMI_WORD;
    bool real = vm->mode == CpuModeReal;

    *next_out = CpuGoOn;
    if (real && dpmi_callback_called(dpmi, vm, regs, next_out)) {
        return true;
    }
    if (regs->cs != (real ? DOS_STUB_SEGMENT : dpmi_stub_selector(dpmi))) {
        return false;
    }
    if (at == DPMI_AT_RETURN) {
        *next_out = dpmi_level_return(dpmi, vm, regs);
    } else if (at == DPMI_AT_STATE) {
        dpmi_state_call(vm, regs);
    } else if (at == DPMI_AT_SWITCH && dpmi->client != NULL) {
        *next_out = dpmi_raw_switch(dpmi, vm, regs);
    } else if (at == DPMI_AT_VENDOR && !real) {
        dpmi_vendor_call(regs);
    } else if (!real) {
        return dpmi_stub(dpmi, vm, at, regs, next_out) ||
               dpmi_fault_stub(dpmi, vm, at, regs, next_out);
    } else if (at == DPMI_AT_ENTRY) {
        enter_protected(dpmi, vm, regs);
    } else if (at == DPMI_AT_REAL_BREAK || at == DPMI_AT_REAL_CRITICAL) {
        real_vector_taken(dpmi, vm, at, regs);
    } else if (at == DPMI_AT_REAL_MOUSE) {
        /* With no handler of the client's that runs, the RETF after the HLT is all there is. */
        (void) dpmi_enter_mouse(dpmi, vm, regs);
    } else {
        return false;
    }

    return true;
}

uint16_t dpmi_stub_selector(const Dpmi *dpmi)
{
    return dpmi->client != NULL ? dpmi->client->rom_selector : 0;
}

void dpmi_program_ends(Dpmi *dpmi, Vm *vm, uint16_t psp)
{
    while (dpmi->newest != NULL && dpmi->newest->psp == psp) {
        /* It may have ended in an outer client's callback. */
        dpmi->client = dpmi->newest;
        client_end(dpmi, vm);
    }
}
