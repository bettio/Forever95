/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 21h's 4Bh for a client (ADR-340). DOS starts programs in real mode, so
 * the name, the tail and the two file control blocks go to the area the
 * program gave at its switch, below what real mode's stack holds of it, with
 * a block that names them there, and DOS is called as real mode's programs
 * call it. The child may switch to protected mode in its turn.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"

#define ERROR_NOT_ENOUGH_MEMORY 8U
#define ERROR_BAD_ENVIRONMENT 10U

#define PSP_ENVIRONMENT 0x2CU
#define TAIL_SIZE 128U
#define FCB_SIZE 16U

/*
 * The block: a 16-bit client's is real mode's with selectors in it, a 32-bit
 * client's three far pointers of 48 bits and no environment (D3ENTRY).
 */
#define BLOCK_TAIL 2U
#define BLOCK_FCB1 6U
#define BLOCK_FCB2 10U
#define BLOCK_SIZE 14U
#define WIDE_TAIL 0U
#define WIDE_FCB1 6U
#define WIDE_FCB2 12U
#define WIDE_SIZE 18U

/* What INT 21h pushes in all on the stack below: the registers, and the INT's own frame. */
#define DOS_FRAME 24U

/* What DOS is given, one after the other in the area: bytes alone, so nothing is between them. */
typedef struct
{
    uint8_t block[BLOCK_SIZE];
    uint8_t tail[TAIL_SIZE];
    uint8_t fcbs[2][FCB_SIZE];
} ExecGiven;

/* And after them the program's name. */
#define GIVEN_SIZE (sizeof(ExecGiven) + DOS_PATH_SIZE)

static DpmiAddress address_at(const uint8_t *block, uint32_t at, bool wide)
{
    DpmiAddress address;
    uint32_t selector = at + (wide ? 4U : 2U);

    address.offset = block[at] | ((uint32_t) block[at + 1U] << 8);
    if (wide) {
        address.offset |=
            ((uint32_t) block[at + 2U] << 16) | ((uint32_t) block[at + 3U] << 24);
    }
    address.selector = (uint16_t) (block[selector] | (block[selector + 1U] << 8));

    return address;
}

/* What of the @p count bytes at @p from can be read, zeros for the rest, as DOS takes them. */
static void fetch(Vm *vm, DpmiAddress from, uint8_t *bytes_out, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        bytes_out[at] = 0;
        (void) cpu_read(vm, from.selector, cpu_offset(vm, from.offset + at), &bytes_out[at], 1);
    }
}

static void put_pointer(uint8_t *block, uint32_t at, uint32_t offset, uint16_t segment)
{
    block[at] = (uint8_t) (offset & 0xFFU);
    block[at + 1U] = (uint8_t) ((offset >> 8) & 0xFFU);
    block[at + 2U] = (uint8_t) (segment & 0xFFU);
    block[at + 3U] = (uint8_t) (segment >> 8);
}

/*
 * The environment the child gets a copy of: its parent's own, whatever the
 * block names (Microsoft's MS-DOS extensions for DPMI say so, and D3ENTRY
 * named none), which the parent's PSP has by a selector.
 */
static bool environment_of(const Dpmi *dpmi, Vm *vm, uint16_t *paragraph_out)
{
    uint16_t selector = 0;

    *paragraph_out = 0;
    (void) cpu_low_read16(vm, dpmi->dos->psp, PSP_ENVIRONMENT, &selector);

    return selector == 0 || dpmi_selector_paragraph(vm, selector, paragraph_out);
}

/* @p given as the client's block names it, its own block naming it in the area at @p ss : @p sp. */
static void take_block(const Dpmi *dpmi, Vm *vm, const GuestRegs *regs, uint16_t ss, uint16_t sp,
                       ExecGiven *given)
{
    bool wide = dpmi->client->wide;
    DpmiAddress from = {cpu_offset(vm, regs->ebx), regs->es};
    uint8_t block[WIDE_SIZE];

    fetch(vm, from, block, wide ? WIDE_SIZE : BLOCK_SIZE);
    fetch(vm, address_at(block, wide ? WIDE_TAIL : BLOCK_TAIL, wide), given->tail, TAIL_SIZE);
    fetch(vm, address_at(block, wide ? WIDE_FCB1 : BLOCK_FCB1, wide), given->fcbs[0], FCB_SIZE);
    fetch(vm, address_at(block, wide ? WIDE_FCB2 : BLOCK_FCB2, wide), given->fcbs[1], FCB_SIZE);
    put_pointer(given->block, BLOCK_TAIL, sp + offsetof(ExecGiven, tail), ss);
    put_pointer(given->block, BLOCK_FCB1, sp + offsetof(ExecGiven, fcbs[0]), ss);
    put_pointer(given->block, BLOCK_FCB2, sp + offsetof(ExecGiven, fcbs[1]), ss);
}

cpu_next_t dpmi_exec(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    char name[DOS_PATH_SIZE];
    ExecGiven given;
    GuestRegs real = *regs;
    uint32_t length = 0;
    uint16_t environment;
    uint16_t ss;
    uint16_t sp;

    /* Nothing but a program run at once: there is no overlay and no loading alone (PROVISIONAL). */
    if ((regs->eax & 0xFFU) != 0) {
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
    if (!dos_path_at(vm, regs->ds, regs->edx, name)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    if (!environment_of(dpmi, vm, &environment)) {
        return dos_fail(regs, ERROR_BAD_ENVIRONMENT);
    }
    dpmi_real_stack(dpmi, &ss, &sp);
    if (sp < GIVEN_SIZE + DOS_FRAME) {
        return dos_fail(regs, ERROR_NOT_ENOUGH_MEMORY);
    }
    sp = (uint16_t) ((sp - GIVEN_SIZE) & ~1U);
    while (name[length] != '\0') {
        length++;
    }
    take_block(dpmi, vm, regs, ss, sp, &given);
    given.block[0] = (uint8_t) (environment & 0xFFU);
    given.block[1] = (uint8_t) (environment >> 8);
    real.ds = ss;
    real.es = ss;
    real.fs = 0;
    real.gs = 0;
    real.ss = ss;
    real.esp = sp;
    dos_set_word(&real.edx, (uint16_t) (sp + sizeof(given)));
    dos_set_word(&real.ebx, sp);

    /*
     * The child starts with real mode's vectors as they were before the
     * parent's switch, not the host's (D3ENTRY: its own switch changes them
     * again), and its end gives back those it started with.
     */
    dpmi_vectors_give(dpmi, vm);
    if (!cpu_low_write(vm, ss, sp, &given, sizeof(given)) ||
        !cpu_low_write(vm, ss, sp + sizeof(given), name, length + 1U) ||
        !dpmi_enter_called(dpmi, vm, regs, &real, dpmi_real_vector(vm, 0x21), DpmiLevelProgram)) {
        dpmi_vectors_take(dpmi, vm);
        return dos_fail(regs, ERROR_NOT_ENOUGH_MEMORY);
    }

    return CpuGoOn;
}
