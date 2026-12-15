/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "dos.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define STUBS (256U * 2U)
/* The disk transfer area a program starts with, the PSP's second half. */
#define DOS_DTA 0x80U
#define OFFSET_MASK 0xFFFFU
#define LOW_MASK 0xFFFF0000U
/* A guest's text crosses to the host a piece at a time. */
#define PIECE 128U
/* What a function with no body answers: CF and AX 1, ERROR_INVALID_FUNCTION's. */
#define NOT_BUILT 1U
#define INVALID_HANDLE 6U
#define STDOUT_HANDLE 1U
#define STDERR_HANDLE 2U
#define DOLLAR '$'
#define OPERAND_SIZE 0x66U
#define GENERAL_PROTECTION 13U
/* The processor's own exceptions a DOS program may handle: divide error to device not available. */
#define HANDLED_FAULTS 8U

static Dos *dos_of(Vm *vm)
{
    return (Dos *) vm->callouts_context;
}

static uint8_t ah_of(const GuestRegs *regs)
{
    return (uint8_t) ((regs->eax >> 8) & 0xFFU);
}

static uint8_t al_of(const GuestRegs *regs)
{
    return (uint8_t) (regs->eax & 0xFFU);
}

static void set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & LOW_MASK) | value;
}

static void set_al(GuestRegs *regs, uint8_t value)
{
    regs->eax = (regs->eax & ~0xFFU) | value;
}

static void set_carry(GuestRegs *regs, bool carry)
{
    regs->eflags = carry ? regs->eflags | CPU_FLAG_CARRY : regs->eflags & ~CPU_FLAG_CARRY;
}

static char hex_digit(uint32_t value)
{
    return (char) (value < 10 ? '0' + value : 'A' + value - 10);
}

/* "DOS!" @p kind, then @p digits hex digits of @p value, said once for @p index of @p said. */
static void say(Dos *dos, uint32_t *said, uint32_t index, const char *kind, uint32_t value,
                uint32_t digits)
{
    uint32_t bit = 1U << (index % 32U);
    char name[24];
    uint32_t at = 0;

    if ((said[index / 32U] & bit) != 0) {
        return;
    }
    said[index / 32U] |= bit;
    for (const char *c = "DOS!"; *c != '\0'; c++) {
        name[at++] = *c;
    }
    for (const char *c = kind; *c != '\0'; c++) {
        name[at++] = *c;
    }
    for (uint32_t shift = digits * 4U; shift != 0; shift -= 4U) {
        name[at++] = hex_digit((value >> (shift - 4U)) & 0xFU);
    }
    name[at] = '\0';
    dos->os->stub(dos->os_context, name);
}

static void end(Dos *dos, uint8_t code)
{
    dos->ended = true;
    dos->exit_code = code;
}

/* @p count bytes of guest memory at @p segment : @p offset, to a DOS handle. */
static bool write_guest(Vm *vm, uint16_t handle, uint16_t segment, uint32_t offset, uint32_t count,
                        uint32_t *written_out)
{
    Dos *dos = dos_of(vm);
    uint8_t piece[PIECE];

    *written_out = 0;
    while (*written_out < count) {
        uint32_t size = count - *written_out < PIECE ? count - *written_out : PIECE;
        uint32_t written = 0;

        if (!cpu_read(vm, segment, offset + *written_out, piece, size) ||
            !dos->os->write(dos->os_context, handle, piece, size, &written)) {
            return false;
        }
        *written_out += written;
        if (written < size) {
            break;
        }
    }

    return true;
}

/* Function 09h's text: from DS:DX to the '$', which is not written. */
static void write_string(Vm *vm, GuestRegs *regs)
{
    uint32_t offset = regs->edx & OFFSET_MASK;
    uint32_t length = 0;
    uint8_t c = 0;

    while (offset + length < CPU_SEGMENT_SIZE && cpu_read(vm, regs->ds, offset + length, &c, 1) &&
           c != DOLLAR) {
        length++;
    }

    uint32_t written;

    (void) write_guest(vm, STDOUT_HANDLE, regs->ds, offset, length, &written);
    set_al(regs, DOLLAR);
}

/*
 * Whether @p vector still points at the host's stub for it, and where it
 * points: the interrupt table's entry in real mode, the program's own table
 * in protected mode.
 */
static bool own_vector(Vm *vm, uint8_t vector, uint16_t *segment_out, uint16_t *offset_out)
{
    Dos *dos = dos_of(vm);

    *segment_out = dos->stub_segment;
    *offset_out = (uint16_t) (vector * 2U);
    if (vm->mode == CpuModeProtected) {
        if (dos->vectors[vector] != 0) {
            *segment_out = (uint16_t) (dos->vectors[vector] >> 16);
            *offset_out = (uint16_t) (dos->vectors[vector] & OFFSET_MASK);
        }
    } else if (!cpu_read16(vm, 0, vector * 4U, offset_out) ||
               !cpu_read16(vm, 0, vector * 4U + 2U, segment_out)) {
        *segment_out = dos->stub_segment;
        *offset_out = (uint16_t) (vector * 2U);
    }

    return *segment_out == dos->stub_segment && *offset_out == vector * 2U;
}

static void set_vector(Vm *vm, Dos *dos, uint8_t vector, uint16_t segment, uint16_t offset)
{
    if (vm->mode == CpuModeProtected) {
        dos->vectors[vector] = ((uint32_t) segment << 16) | offset;
        return;
    }
    (void) cpu_write16(vm, 0, vector * 4U, offset);
    (void) cpu_write16(vm, 0, vector * 4U + 2U, segment);
}

/* A function not built: said once, and DOS's own failure, AX 1 with the carry set. */
static cpu_next_t unbuilt(Dos *dos, GuestRegs *regs)
{
    say(dos, dos->said_functions, ah_of(regs), "INT21.", ah_of(regs), 2);
    set_ax(regs, NOT_BUILT);
    set_carry(regs, true);

    return CpuGoOn;
}

static cpu_next_t int21(Vm *vm, Dos *dos, GuestRegs *regs)
{
    cpu_next_t next;

    if (dos_files_call(vm, dos, regs, &next) || dos_dirs_call(vm, dos, regs, &next)) {
        return next;
    }

    uint8_t vector = al_of(regs);
    uint16_t offset = 0;
    uint16_t segment = 0;
    uint8_t c;
    uint32_t written;

    switch (ah_of(regs)) {
    case 0x00:
        end(dos, 0);
        return CpuStop;
    case 0x02:
        c = (uint8_t) (regs->edx & 0xFFU);
        (void) dos->os->write(dos->os_context, STDOUT_HANDLE, &c, 1, &written);
        set_al(regs, c);
        return CpuGoOn;
    case 0x09:
        write_string(vm, regs);
        return CpuGoOn;
    case 0x25:
        set_vector(vm, dos, vector, regs->ds, (uint16_t) (regs->edx & OFFSET_MASK));
        return CpuGoOn;
    /*
     * DOS 7.10, MS-DOS's OEM number (Q101DOSV 30_version); asked with AL=1,
     * BH is DOS's flags instead, none set (D1ENV).
     */
    case 0x30:
        set_ax(regs, 0x0A07);
        regs->ebx = (regs->ebx & LOW_MASK) | (vector == 0x01 ? 0x0000U : 0xFF00U);
        regs->ecx &= LOW_MASK;
        return CpuGoOn;
    case 0x35:
        (void) own_vector(vm, vector, &segment, &offset);
        regs->ebx = (regs->ebx & LOW_MASK) | offset;
        regs->es = segment;
        return CpuGoOn;
    case 0x4C:
        end(dos, vector);
        return CpuStop;
    /* The program's PSP. */
    case 0x51:
    case 0x62:
        regs->ebx = (regs->ebx & LOW_MASK) | dos->psp;
        return CpuGoOn;
    /* The true version, 7.10 with DOS in the HMA (W1: Q101VERS); 33h's others are not built. */
    case 0x33:
        if (vector != 0x06) {
            return unbuilt(dos, regs);
        }
        regs->ebx = (regs->ebx & LOW_MASK) | 0x0A07U;
        regs->edx = (regs->edx & LOW_MASK) | 0x1000U;
        return CpuGoOn;
    default:
        return unbuilt(dos, regs);
    }
}

/* What DOS does for @p vector itself: its own functions, or nothing for those it leaves alone. */
static cpu_next_t serve(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    cpu_next_t next;

    if (dos->os->interrupt != NULL &&
        dos->os->interrupt(dos->os_context, vm, vector, regs, &next)) {
        return next;
    }

    switch (vector) {
    case 0x20:
        end(dos, 0);
        return CpuStop;
    case 0x21:
        return int21(vm, dos, regs);
    /* A divide error DOS's own handler meets ends the program. */
    case 0x00:
        dos->faulted = true;
        dos->fault_vector = 0;
        return CpuStop;
    /* DOS's handlers for these are an IRET. */
    case 0x01:
    case 0x03:
    case 0x04:
        return CpuGoOn;
    default:
        say(dos, dos->said_vectors, vector, "INT", vector, 2);
        return CpuGoOn;
    }
}

/*
 * The program's own handler is entered as the processor enters one: FLAGS,
 * CS and IP pushed, the interrupt and trap flags cleared.
 */
static cpu_next_t enter(Vm *vm, GuestRegs *regs, uint16_t segment, uint16_t offset)
{
    Dos *dos = dos_of(vm);

    if (!cpu_push16(vm, regs, (uint16_t) (regs->eflags & OFFSET_MASK)) ||
        !cpu_push16(vm, regs, regs->cs) ||
        !cpu_push16(vm, regs, (uint16_t) (regs->eip & OFFSET_MASK))) {
        dos->faulted = true;
        dos->fault_vector = 12;
        return CpuStop;
    }
    regs->eflags &= ~(CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);
    regs->cs = segment;
    regs->eip = offset;

    return CpuGoOn;
}

static cpu_next_t on_interrupt(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint16_t segment;
    uint16_t offset;

    if (!own_vector(vm, vector, &segment, &offset)) {
        return enter(vm, regs, segment, offset);
    }

    return serve(vm, vector, regs);
}

/*
 * A handler of the program's that chains to what it found in the vector
 * table reaches the host's stub, HLT then IRET: the host serves the vector,
 * then puts its CF and ZF in the FLAGS the stub's IRET restores, which are
 * the ones its INT pushed.
 */
static cpu_next_t serve_stub(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint32_t at = (regs->esp + 4U) & OFFSET_MASK;
    uint16_t flags;
    cpu_next_t next = serve(vm, vector, regs);

    if (next == CpuGoOn && cpu_read16(vm, regs->ss, at, &flags)) {
        flags = (uint16_t) ((flags & ~(CPU_FLAG_CARRY | CPU_FLAG_ZERO)) |
                            (regs->eflags & (CPU_FLAG_CARRY | CPU_FLAG_ZERO)));
        (void) cpu_write16(vm, regs->ss, at, flags);
    }

    return next;
}

static cpu_next_t on_halt(Vm *vm, GuestRegs *regs)
{
    uint32_t at = (regs->eip - 1U) & OFFSET_MASK;

    if (regs->cs == dos_of(vm)->stub_segment && at < STUBS && at % 2U == 0) {
        return serve_stub(vm, (uint8_t) (at / 2U), regs);
    }

    return CpuGoOn;
}

/*
 * No device answers behind any port yet: IN reads all ones and OUT is
 * dropped, each port said once (PROVISIONAL: B8 measures 61h, 21h and 80h).
 * The string forms, and prefixes past the operand size, end the program.
 */
static cpu_next_t on_port(Vm *vm, uint16_t port, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    uint8_t bytes[3] = {0, 0, 0};
    uint32_t ip = regs->eip & OFFSET_MASK;
    uint32_t got = 0;
    uint32_t length;

    /* Near its segment's end an instruction is shorter than three bytes, or cut. */
    while (got < sizeof(bytes) && cpu_read(vm, regs->cs, ip + got, &bytes[got], 1)) {
        got++;
    }

    bool wide = bytes[0] == OPERAND_SIZE;
    uint8_t opcode = bytes[wide ? 1 : 0];

    switch (opcode) {
    case 0xE4:
    case 0xE5:
    case 0xE6:
    case 0xE7:
        length = 2;
        break;
    case 0xEC:
    case 0xED:
    case 0xEE:
    case 0xEF:
        length = 1;
        break;
    default:
        dos->faulted = true;
        dos->fault_vector = GENERAL_PROTECTION;
        return CpuStop;
    }
    uint8_t value = 0;
    bool in = opcode == 0xE4 || opcode == 0xEC;
    bool out = opcode == 0xE6 || opcode == 0xEE;

    if (!wide &&
        ((in && dos->os->port_in != NULL && dos->os->port_in(dos->os_context, port, &value)) ||
         (out && dos->os->port_out != NULL &&
          dos->os->port_out(dos->os_context, port, (uint8_t) (regs->eax & 0xFFU))))) {
        if (in) {
            set_al(regs, value);
        }
        regs->eip = (ip + length) & OFFSET_MASK;
        return CpuGoOn;
    }
    if (in) {
        set_al(regs, 0xFF);
    } else if ((opcode == 0xE5 || opcode == 0xED) && wide) {
        regs->eax = 0xFFFFFFFFU;
    } else if (opcode == 0xE5 || opcode == 0xED) {
        set_ax(regs, 0xFFFF);
    }
    say(dos, dos->said_ports, port, "PORT.", port, 4);
    regs->eip = (ip + length + (wide ? 1U : 0U)) & OFFSET_MASK;

    return CpuGoOn;
}

/*
 * A fault the program has set a handler for is entered there, IP at the
 * instruction, as a 386 enters it; any other ends the program.
 */
static cpu_next_t on_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    uint16_t segment;
    uint16_t offset;

    if (event->vector < HANDLED_FAULTS &&
        !own_vector(vm, (uint8_t) event->vector, &segment, &offset)) {
        return enter(vm, regs, segment, offset);
    }
    dos->faulted = true;
    dos->fault_vector = event->vector;

    return CpuStop;
}

const CpuCallouts dos_callouts = {
    .interrupt = on_interrupt, .port = on_port, .halt = on_halt, .fault = on_fault};

cpu_next_t dos_int21(Vm *vm, GuestRegs *regs)
{
    return int21(vm, dos_of(vm), regs);
}

bool dos_own_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs, cpu_next_t *next_out)
{
    uint16_t segment;
    uint16_t offset;

    if (event->vector >= HANDLED_FAULTS ||
        own_vector(vm, (uint8_t) event->vector, &segment, &offset)) {
        return false;
    }
    *next_out = enter(vm, regs, segment, offset);

    return true;
}

void dos_start(Vm *vm, Dos *dos, const DosOs *os, void *os_context, uint16_t psp)
{
    uint8_t *bytes = (uint8_t *) dos;

    for (size_t at = 0; at < sizeof(*dos); at++) {
        bytes[at] = 0;
    }
    dos->os = os;
    dos->os_context = os_context;
    dos->psp = psp;
    dos->stub_segment = DOS_STUB_SEGMENT;
    dos_files_start(dos);
    dos->dta_segment = psp;
    dos->dta_offset = DOS_DTA;
    vm->callouts = &dos_callouts;
    vm->callouts_context = dos;
}

void dos_protected(Dos *dos, uint16_t stubs)
{
    dos->stub_segment = stubs;
    for (uint32_t vector = 0; vector < 256U; vector++) {
        dos->vectors[vector] = 0;
    }
}
