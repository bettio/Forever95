/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The machine under DOSHOST's guest. Every event of the guest's goes to
 * DOS's callout first, then to settle(): the timer advanced to now, at most
 * one interrupt delivered if the guest's interrupts are on, and the next
 * step bounded by the timer's next tick, with the interrupt window asked
 * when an interrupt waits on a guest whose interrupts are off. A step that
 * ends at its deadline or at the window is an event like the others.
 *
 * The BIOS's code is real-mode code in a ROM at F000:0200, above the vector
 * stubs: what it cannot do itself it asks the host with a HLT followed by a
 * service byte. INT 08h is an IBM BIOS's: the data area's ticks, INT 1Ch,
 * then the end of the interrupt at the controller. Each INT 08h adds its
 * period's share of a full count's tick, so a program that sped the timer up
 * leaves the time of day as it was (D1TMR: 364 interrupts at a quarter of the
 * count, 91 ticks); a tick the guest missed with interrupts off is not made
 * up (D1BIOS).
 *
 * A HLT of the program's own with its interrupts on waits for the next
 * interrupt, as a processor's does.
 */
#include "machine.h"

#include "keyboard.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "bios_clock.h"
#include "decode16.h"
#include "dos.h"

#define OFFSET_MASK 0xFFFFU
#define VECTOR_TIMER 0x08U
#define VECTOR_KEYBOARD 0x09U
#define VECTOR_USER_TICK 0x1CU
#define VECTOR_COPROCESSOR 0x75U

#define DATA_SEGMENT 0x0040U
#define DATA_TICKS 0x006CU
#define DATA_MIDNIGHT 0x0070U

#define DIVIDE_ERROR 0U
#define GENERAL_PROTECTION 13U
#define COPROCESSOR_ERROR 16U

#define OPCODE_FWAIT 0x9BU
/* In the coprocessor's status word: it holds an error that the program does not mask. */
#define STATUS_ERROR 0x0080U

/* The screen is shown at most this often while the guest runs, in milliseconds: a BIOS tick. */
#define FLUSH_INTERVAL 55U
#define COUNTS_A_MILLISECOND 1193U
/* The timer's ports: 40h to 43h. */
#define TIMER_PORT 0x40U
#define TIMER_PORTS 4U
/* A guest whose sound card plays, or that has a network card, has a step this often, in
 * milliseconds: the host's own tick. */
#define SOUND_INTERVAL 10U

/* The ROM's services: HLT, then one of these. */
#define SERVICE_TICK 0x01U
#define SERVICE_KEY 0x02U
#define SERVICE_MOUSE_ARGUMENTS 0x03U
#define SERVICE_MOUSE_RETURNED 0x04U
#define SERVICE_BREAK_RETURNED 0x05U
#define SERVICE_XMS 0x06U
#define SERVICE_ERROR_RETURNED 0x0BU

_Static_assert(SERVICE_ERROR_RETURNED > PACKET_SERVICE_DONE, "07h to 0Ah are the packet driver's");

/*
 * 0200 INT 08h: push ax; hlt, SERVICE_TICK, which is the BIOS's STI too;
 *      int 1Ch; mov al, 20h; out 20h, al; pop ax; iret
 * 020B INT 1Ch: iret
 * 020C INT 09h: push ax; in al, 60h; mov ah, 4Fh; stc; int 15h; jnc 021E;
 *      hlt, SERVICE_KEY; test ah, ah; jz 021E; int 1Bh;
 * 021E cli; mov al, 20h; out 20h, al; pop ax; iret
 * 0225 the mouse's handler: push ax, bx, cx, dx, si, di, bp, ds, es;
 *      hlt, SERVICE_MOUSE_ARGUMENTS; call far [cs:0241]; hlt,
 *      SERVICE_MOUSE_RETURNED; pop es, ds, bp, di, si, dx, cx, bx, ax; iret
 * 0241 the handler's address, which INT 33h 000Ch writes
 * 0245 INT 23h's return: hlt, SERVICE_BREAK_RETURNED
 * 0247 the extended memory driver's entry: jmp 024C; nop, nop, nop;
 * 024C hlt, SERVICE_XMS; retf
 * 024F an error of the coprocessor's: int 75h; hlt,
 *      SERVICE_ERROR_RETURNED; iret
 * 0254 INT 75h: push ax; xor al, al; out F0h, al; mov al, 20h;
 *      out A0h, al; out 20h, al; pop ax; int 2; iret
 *
 * The driver's jump over three bytes is the specification's: a program that
 * hooks the driver writes a far jump of its own there.
 *
 * INT 09h is an AT BIOS's: the byte port 60h gives goes to INT 15h's
 * keyboard intercept with the carry set, and only a carry still set leaves
 * it to the BIOS (D1KEY), which answers AH 1 for Ctrl+Break.
 */
/* clang-format off */
static const uint8_t rom[] = {
    0x50, 0xF4, SERVICE_TICK, 0xCD, 0x1C, 0xB0, 0x20, 0xE6, 0x20, 0x58, 0xCF,
    0xCF,
    0x50, 0xE4, 0x60, 0xB4, 0x4F, 0xF9, 0xCD, 0x15, 0x73, 0x08,
    0xF4, SERVICE_KEY, 0x84, 0xE4, 0x74, 0x02, 0xCD, 0x1B,
    0xFA, 0xB0, 0x20, 0xE6, 0x20, 0x58, 0xCF,
    0x50, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55, 0x1E, 0x06,
    0xF4, SERVICE_MOUSE_ARGUMENTS, 0x2E, 0xFF, 0x1E, 0x41, 0x02,
    0xF4, SERVICE_MOUSE_RETURNED,
    0x07, 0x1F, 0x5D, 0x5F, 0x5E, 0x5A, 0x59, 0x5B, 0x58, 0xCF,
    0x00, 0x00, 0x00, 0x00,
    0xF4, SERVICE_BREAK_RETURNED,
    0xEB, 0x03, 0x90, 0x90, 0x90,
    0xF4, SERVICE_XMS, 0xCB,
    0xCD, VECTOR_COPROCESSOR, 0xF4, SERVICE_ERROR_RETURNED, 0xCF,
    0x50, 0x30, 0xC0, 0xE6, 0xF0, 0xB0, 0x20, 0xE6, 0xA0, 0xE6, 0x20, 0x58, 0xCD, 0x02, 0xCF,
};
/* clang-format on */

#define ROM_TIMER 0x0200U
#define ROM_USER_TICK 0x020BU
#define ROM_KEYBOARD 0x020CU
#define ROM_MOUSE 0x0225U
#define ROM_ERROR 0x024FU
#define ROM_COPROCESSOR 0x0254U

/* One VM a process, and so one machine. */
static Machine *the_machine;

static uint32_t counts_of(const Machine *machine)
{
    return machine->clock.counts(machine->clock.context);
}

/*
 * Both clocks for the event under way. The one in milliseconds stands still
 * for ten of them, so it is asked once in one: a guest in a port's loop makes
 * a hundred thousand events a second, and each question calls the kernel.
 */
static uint32_t look_at_clocks(Machine *machine)
{
    machine->counts = counts_of(machine);
    if (machine->counts - machine->asked >= COUNTS_A_MILLISECOND) {
        machine->asked = machine->counts;
        machine->now = machine->clock.now(machine->clock.context);
    }

    return machine->now;
}

/* The kernel's own clock has moved: it has ended a step by it, or a wait. */
static void clock_moved(Machine *machine)
{
    machine->asked = machine->counts - COUNTS_A_MILLISECOND;
}

static bool write_ticks(Vm *vm, uint32_t count)
{
    return cpu_low_write16(vm, DATA_SEGMENT, DATA_TICKS, (uint16_t) (count & OFFSET_MASK)) &&
           cpu_low_write16(vm, DATA_SEGMENT, DATA_TICKS + 2U, (uint16_t) (count >> 16));
}

uint32_t machine_count(const Machine *machine, Vm *vm)
{
    uint16_t low = 0;
    uint16_t high = 0;

    if (machine->count_set) {
        return machine->count;
    }
    (void) cpu_low_read16(vm, DATA_SEGMENT, DATA_TICKS, &low);
    (void) cpu_low_read16(vm, DATA_SEGMENT, DATA_TICKS + 2U, &high);

    return ((uint32_t) high << 16) | low;
}

void machine_set_count(Machine *machine, uint32_t count)
{
    machine->count = count;
    machine->count_set = true;
}

/*
 * The BIOS's INT 08h: a tick more at 40:6C, and past a day 40:70 set, once
 * the interrupts taken make a whole one. So the count keeps its pace with a
 * faster timer both where every interrupt comes here (D1TMR) and where a
 * program's handler passes on one in so many, as a PC wants it (PROVISIONAL:
 * no run has looked at it on Windows 95).
 */
static bool tick_data_area(Machine *machine, Vm *vm)
{
    uint32_t count;

    if (!pc_whole_tick(&machine->pc)) {
        return true;
    }
    count = machine_count(machine, vm) + 1U;
    machine->count_set = false;
    if (count >= BIOS_DAY_TICKS) {
        count = 0;
        if (!cpu_low_write16(vm, DATA_SEGMENT, DATA_MIDNIGHT, 1)) {
            return false;
        }
    }

    return write_ticks(vm, count);
}

/* The sound card plays on once the clock has moved, and may have an interrupt for it. */
static void run_sound(Machine *machine, uint32_t now)
{
    if (machine->sound != NULL && now != machine->sounded) {
        machine->sounded = now;
        soundblaster_run(machine->sound);
    }
}

/* When the guest's next step ends at the latest. */
static uint32_t deadline(const Machine *machine, uint32_t now)
{
    uint32_t longest = pc_longest_run(&machine->pc);

    if (((machine->sound != NULL && soundblaster_busy(machine->sound)) ||
         (machine->packet != NULL && packet_open(machine->packet))) &&
        longest > SOUND_INTERVAL) {
        longest = SOUND_INTERVAL;
    }

    return now + longest;
}

/* A routine of the ROM's that calls a handler of the program's, which is real-mode code. */
static bool enter_routine(Machine *machine, Vm *vm, GuestRegs *regs, uint16_t offset)
{
    if (vm->mode == CpuModeReal) {
        return cpu_interrupt_enter(vm, regs, MACHINE_ROM_SEGMENT, offset);
    }

    return machine->dpmi != NULL &&
           dpmi_enter_real(machine->dpmi, vm, regs, MACHINE_ROM_SEGMENT, offset);
}

/*
 * The coprocessor's interrupt goes through the ROM, which says when its
 * handler has come back.
 */
static bool deliver_error(Machine *machine, Vm *vm, GuestRegs *regs)
{
    uint16_t ss = regs->ss;
    uint32_t esp = regs->esp;

    if (!enter_routine(machine, vm, regs, ROM_ERROR)) {
        return false;
    }
    machine->error = MachineErrorTold;
    machine->error_ss = ss;
    machine->error_esp = esp;

    return true;
}

/*
 * The interrupt that is due, if the guest's are on: a DPMI client's by its
 * host's way in, which real mode's vectors are not, any other's as a
 * processor in real mode takes it. False when none was entered.
 */
static bool deliver(Machine *machine, Vm *vm, GuestRegs *regs)
{
    uint8_t vector;
    bool entered;

    if ((regs->eflags & CPU_FLAG_INTERRUPT) == 0 || !pc_pending(&machine->pc, &vector)) {
        return false;
    }
    if (vector == VECTOR_COPROCESSOR) {
        entered = deliver_error(machine, vm, regs);
    } else {
        entered = machine->dpmi != NULL && dpmi_deliver(machine->dpmi, vm, regs, vector);
        if (!entered && vm->mode == CpuModeReal) {
            return pc_deliver(&machine->pc, vm, regs);
        }
    }
    if (entered) {
        pc_acknowledge(&machine->pc);
    }

    return entered;
}

/* Whether a handler may be called now: with the guest's interrupts on and none in service. */
static bool may_enter(const Machine *machine, const GuestRegs *regs)
{
    return (regs->eflags & CPU_FLAG_INTERRUPT) != 0 && machine->pc.master.isr == 0 &&
           machine->pc.slave.isr == 0;
}

/*
 * Whether the mouse's handler is to be called, as Windows 95's driver calls
 * it: with the guest's interrupts on and none in service, one call at a time
 * (D1MOU).
 */
static bool mouse_waits(const Machine *machine, const GuestRegs *regs, uint32_t now)
{
    return machine->mouse != NULL && may_enter(machine, regs) && mouse_due(machine->mouse, now);
}

/* Whether a frame's receiver is, as a card's interrupt would have it called. */
static bool packet_waits(const Machine *machine, Vm *vm, const GuestRegs *regs)
{
    return machine->packet != NULL && may_enter(machine, regs) && packet_due(machine->packet, vm);
}

/*
 * The guest is just past a HLT, which an interrupt alone ends: with none due
 * it halts again. The host's wait may end before the timer's interrupt is
 * due, as the two clocks have steps of their own.
 */
static void halt_on(Machine *machine, Vm *vm, GuestRegs *regs, uint32_t now)
{
    uint8_t vector;

    machine->halted = false;
    if (!pc_pending(&machine->pc, &vector) && !mouse_waits(machine, regs, now) &&
        !packet_waits(machine, vm, regs)) {
        regs->eip--;
    }
}

/* Whether the coprocessor holds an error that the program does not mask. */
static bool error_is_there(Vm *vm)
{
    uint16_t status;

    return cpu_coprocessor_status(vm, &status) && (status & STATUS_ERROR) != 0;
}

/* After an event: the timer up to now, what is due delivered, the next step bounded. */
static cpu_next_t settle(Vm *vm, GuestRegs *regs, cpu_next_t next)
{
    Machine *machine = the_machine;

    if (next != CpuGoOn) {
        return next;
    }

    uint32_t now = look_at_clocks(machine);

    if (machine->clock.flush != NULL && now - machine->flushed >= FLUSH_INTERVAL) {
        machine->clock.flush(machine->clock.context);
        machine->flushed = now;
    }
    if (machine->clock.keys != NULL) {
        machine->clock.keys(machine->clock.context, now);
    }
    if (machine->halted) {
        pc_advance(&machine->pc, machine->counts);
    } else {
        pc_advance_running(&machine->pc, machine->counts,
                           machine->off || (regs->eflags & CPU_FLAG_INTERRUPT) == 0);
    }
    run_sound(machine, now);
    if (machine->halted) {
        halt_on(machine, vm, regs, now);
    }
    if (machine->error != MachineErrorNone && !error_is_there(vm)) {
        machine->error = MachineErrorNone;
    }
    (void) deliver(machine, vm, regs);
    if (mouse_waits(machine, regs, now) && enter_routine(machine, vm, regs, ROM_MOUSE)) {
        mouse_entered(machine->mouse, now);
    } else if (packet_waits(machine, vm, regs) &&
               enter_routine(machine, vm, regs, PACKET_ROM_RECEIVER)) {
        packet_entered(machine->packet);
    }
    vm->until = deadline(machine, now);
    /* The window for these handlers too: an INT 8 that ends with IRET otherwise hides it. */
    if (pc_wants_window(&machine->pc, regs) ||
        ((regs->eflags & CPU_FLAG_INTERRUPT) == 0 &&
         ((machine->mouse != NULL && mouse_due(machine->mouse, now)) ||
          (machine->packet != NULL && packet_due(machine->packet, vm))))) {
        regs->eflags |= CPU_FLAG_WINDOW;
    } else {
        regs->eflags &= ~(uint32_t) CPU_FLAG_WINDOW;
    }
    machine->off = (regs->eflags & CPU_FLAG_INTERRUPT) == 0;

    return CpuGoOn;
}

/* A HLT and its service byte in the ROM: IP past the byte. */
static cpu_next_t rom_call(Machine *machine, Vm *vm, GuestRegs *regs)
{
    uint32_t at = regs->eip & OFFSET_MASK;
    uint8_t service = 0;

    if (!cpu_read(vm, regs->cs, at, &service, 1)) {
        return CpuGoOn;
    }
    regs->eip = (at + 1U) & OFFSET_MASK;
    if (service == SERVICE_TICK) {
        (void) tick_data_area(machine, vm);
        /* INT 1Ch's handlers have the interrupts on, the timer still in service (D3INT). */
        regs->eflags |= CPU_FLAG_INTERRUPT;
    } else if (service == SERVICE_KEY) {
        bool broke = keyboard_byte(vm, (uint8_t) (regs->eax & 0xFFU));

        regs->eax = (regs->eax & 0xFFFF00FFU) | (broke ? 0x0100U : 0U);
    } else if (service == SERVICE_MOUSE_ARGUMENTS && machine->mouse != NULL) {
        mouse_arguments(machine->mouse, regs);
    } else if (service == SERVICE_MOUSE_RETURNED && machine->mouse != NULL) {
        mouse_returned(machine->mouse);
    } else if (service == SERVICE_XMS && machine->xms != NULL) {
        xms_call(machine->xms, vm, regs);
    } else if (service == SERVICE_ERROR_RETURNED) {
        machine->error = MachineErrorLeft;
    } else if (service >= PACKET_SERVICE_CALL && service <= PACKET_SERVICE_DONE &&
               machine->packet != NULL) {
        packet_service(machine->packet, vm, regs, service);
    } else if (service == SERVICE_BREAK_RETURNED && machine->clock.broke != NULL) {
        return machine->clock.broke(machine->clock.context, vm, regs);
    }

    return CpuGoOn;
}

/* The guest waits with its interrupts on: until one may be due, unless one already waits. */
static void idle(Machine *machine)
{
    uint32_t now = look_at_clocks(machine);
    uint8_t vector;

    pc_advance(&machine->pc, machine->counts);
    run_sound(machine, now);
    if (!pc_pending(&machine->pc, &vector)) {
        if (machine->clock.flush != NULL) {
            machine->clock.flush(machine->clock.context);
            machine->flushed = now;
        }
        machine->clock.wait(machine->clock.context, deadline(machine, now));
        clock_moved(machine);
    }
}

void machine_idle(Machine *machine)
{
    idle(machine);
}

bool machine_key(Machine *machine, uint8_t scan, bool extended, bool down)
{
    return pc_key(&machine->pc, scan, extended, down);
}

bool machine_key_pause(Machine *machine)
{
    return pc_key_pause(&machine->pc);
}

bool machine_key_break(Machine *machine)
{
    return pc_key_break(&machine->pc);
}

bool machine_keys_ready(Machine *machine, Vm *vm)
{
    return pc_keyboard_idle(&machine->pc) && keyboard_room(vm);
}

void machine_call_again(const Vm *vm, GuestRegs *regs, bool via_stub)
{
    uint32_t mask = cpu_segment_big(vm, regs->cs) ? 0xFFFFFFFFU : OFFSET_MASK;

    regs->eip = (regs->eip - (via_stub ? 1U : 2U)) & mask;
}

void machine_wait_key(Machine *machine, Vm *vm, GuestRegs *regs, bool via_stub)
{
    machine_call_again(vm, regs, via_stub);
    idle(machine);
    regs->eflags |= CPU_FLAG_INTERRUPT;
}

static cpu_next_t on_interrupt(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    Dpmi *dpmi = the_machine->dpmi;
    cpu_next_t next;

    if (dpmi == NULL || !dpmi_interrupt(dpmi, vm, vector, regs, &next)) {
        next = dos_callouts.interrupt(vm, vector, regs);
    }

    return settle(vm, regs, next);
}

static cpu_next_t on_port(Vm *vm, uint16_t port, GuestRegs *regs)
{
    return settle(vm, regs, dos_callouts.port(vm, port, regs));
}

static cpu_next_t on_halt(Vm *vm, GuestRegs *regs)
{
    Machine *machine = the_machine;
    uint32_t halt = (regs->eip - 1U) & OFFSET_MASK;
    bool rom = regs->cs == MACHINE_ROM_SEGMENT;
    cpu_next_t next;

    if (machine->dpmi != NULL && dpmi_halt(machine->dpmi, vm, regs, &next)) {
        return settle(vm, regs, next);
    }
    if (rom && halt >= MACHINE_ROM_START) {
        return settle(vm, regs, rom_call(machine, vm, regs));
    }
    next = dos_callouts.halt(vm, regs);

    if (next == CpuGoOn && !rom && (regs->eflags & CPU_FLAG_INTERRUPT) != 0) {
        idle(machine);
        machine->halted = true;
    }

    return settle(vm, regs, next);
}

static bool enter_vector(Vm *vm, GuestRegs *regs, uint8_t vector)
{
    uint16_t offset;
    uint16_t segment;

    return cpu_low_read16(vm, 0, vector * 4U, &offset) &&
           cpu_low_read16(vm, 0, vector * 4U + 2U, &segment) &&
           cpu_interrupt_enter(vm, regs, segment, offset);
}

bool machine_interrupt(Vm *vm, GuestRegs *regs, uint8_t vector)
{
    return enter_vector(vm, regs, vector);
}

bool machine_break(Vm *vm, GuestRegs *regs)
{
    uint16_t offset;
    uint16_t segment;

    regs->eflags &= ~(uint32_t) CPU_FLAG_CARRY;
    if (!cpu_low_read16(vm, 0, 0x23U * 4U, &offset) ||
        !cpu_low_read16(vm, 0, 0x23U * 4U + 2U, &segment) ||
        !cpu_push16(vm, regs, (uint16_t) (regs->eflags & 0xFFFFU)) ||
        !cpu_push16(vm, regs, MACHINE_ROM_SEGMENT) ||
        !cpu_push16(vm, regs, MACHINE_ROM_BREAK_RETURN)) {
        return false;
    }
    regs->eflags &= ~(uint32_t) (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);
    regs->cs = segment;
    regs->eip = offset;

    return true;
}

/*
 * Past an instruction for the processor's own control: a DOS extender's
 * start-up code reads CR0 before it looks for a host (PMODE/W). It does
 * nothing, a register read left as it was, as for a DPMI client's code
 * (D3EXC; PROVISIONAL for real mode's, which it did not ask).
 */
static bool past_control(Vm *vm, const CpuEvent *event, GuestRegs *regs)
{
    Decode16Instruction instruction;

    if (event->vector != GENERAL_PROTECTION || !decode_at(vm, regs, &instruction) ||
        instruction.kind != Decode16Control) {
        return false;
    }
    regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;

    return true;
}

/*
 * Whether the coprocessor's error is one whose handler has come, and is not
 * another that came after it. A handler may clear the error and leave by a
 * jump, with nothing seen of either here: then the program is back on its own
 * stack, no deeper than where the first one came.
 */
static bool error_is_known(const Machine *machine, const Vm *vm, const GuestRegs *regs)
{
    uint32_t mask = cpu_segment_big(vm, regs->ss) ? UINT32_MAX : OFFSET_MASK;

    return machine->error == MachineErrorLeft ||
           (machine->error == MachineErrorTold &&
            (regs->ss != machine->error_ss ||
             (regs->esp & mask) < (machine->error_esp & mask)));
}

/*
 * An error of the coprocessor's that the program does not mask is interrupt 13
 * on a PC, never the processor's exception (ADR-830, D3NPX). The coprocessor
 * goes on once port F0h is written, whether the error was cleared or not, and
 * with the interrupts off or this one shut out Windows 95 lets the program go
 * on too.
 * Here each instruction that waits for the coprocessor faults as long as the
 * error is there. So the interrupt is asked for, and where it does not come,
 * or has come already, the program goes on past the instruction: past an
 * FWAIT with the error still there to be read, as on Windows 95, and at any
 * other with the error cleared, which a PC does not do.
 */
static void coprocessor_error(Machine *machine, Vm *vm, GuestRegs *regs)
{
    uint32_t eip = cpu_offset(vm, regs->eip);
    uint8_t opcode = 0;

    if (!error_is_known(machine, vm, regs)) {
        pc_raise(&machine->pc, PC_IRQ_COPROCESSOR);
        if (deliver(machine, vm, regs)) {
            return;
        }
    } else if (machine->error == MachineErrorLeft) {
        /* Past this instruction alone: the program may clear the error, and have another. */
        machine->error = MachineErrorNone;
    }
    if (cpu_read(vm, regs->cs, eip, &opcode, 1) && opcode == OPCODE_FWAIT) {
        regs->eip = cpu_offset(vm, eip + 1U);
    } else {
        cpu_coprocessor_clear(vm);
    }
}

/*
 * A divide error goes through the vector table, IP at the instruction, as a
 * 386 in real mode takes it: to the program's handler, or to DOS's stub,
 * which DOSHOST answers as Windows 95's DOS box did (ADR-307). Any other
 * fault is DOS's to decide, but for a DPMI client's in protected mode.
 */
static cpu_next_t on_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs)
{
    const MachineClock *clock = &the_machine->clock;
    Dpmi *dpmi = the_machine->dpmi;
    CpuEvent fault = *event;
    cpu_next_t next;

    if (clock->fault != NULL && clock->fault(clock->context, vm, &fault, regs)) {
        return settle(vm, regs, CpuGoOn);
    }
    if (fault.vector == COPROCESSOR_ERROR) {
        coprocessor_error(the_machine, vm, regs);
        return settle(vm, regs, CpuGoOn);
    }
    if (dpmi != NULL && dpmi_fault(dpmi, vm, &fault, regs, &next)) {
        return settle(vm, regs, next);
    }
    if (past_control(vm, &fault, regs) ||
        (fault.vector == DIVIDE_ERROR && enter_vector(vm, regs, DIVIDE_ERROR))) {
        return settle(vm, regs, CpuGoOn);
    }

    return settle(vm, regs, dos_callouts.fault(vm, &fault, regs));
}

static cpu_next_t on_stopped(Vm *vm, uint32_t reason, GuestRegs *regs)
{
    if (reason == CPU_STOPPED_DEADLINE) {
        clock_moved(the_machine);
    }

    return settle(vm, regs, CpuGoOn);
}

const CpuCallouts machine_callouts = {
    .interrupt = on_interrupt,
    .port = on_port,
    .halt = on_halt,
    .fault = on_fault,
    .stopped = on_stopped,
};

static bool set_vector(Vm *vm, uint8_t vector, uint16_t offset)
{
    return cpu_write16(vm, 0, vector * 4U, offset) &&
           cpu_write16(vm, 0, vector * 4U + 2U, MACHINE_ROM_SEGMENT);
}

bool machine_start(Machine *machine, Vm *vm, GuestRegs *regs, const MachineClock *clock,
                   uint32_t ticks_since_midnight)
{
    machine->clock = *clock;
    machine->mouse = NULL;
    machine->packet = NULL;
    machine->dpmi = NULL;
    machine->sound = NULL;
    machine->halted = false;
    machine->off = false;
    machine->count_set = false;
    machine->error = MachineErrorNone;
    machine->counts = counts_of(machine);
    clock_moved(machine);
    machine->flushed = look_at_clocks(machine);
    machine->sounded = machine->flushed;
    pc_start(&machine->pc, machine->counts);
    the_machine = machine;

    if (!cpu_write(vm, MACHINE_ROM_SEGMENT, MACHINE_ROM_START, rom, sizeof(rom)) ||
        !set_vector(vm, VECTOR_TIMER, ROM_TIMER) ||
        !set_vector(vm, VECTOR_USER_TICK, ROM_USER_TICK) ||
        !set_vector(vm, VECTOR_KEYBOARD, ROM_KEYBOARD) ||
        !set_vector(vm, VECTOR_COPROCESSOR, ROM_COPROCESSOR) ||
        !write_ticks(vm, ticks_since_midnight % BIOS_DAY_TICKS)) {
        return false;
    }
    vm->callouts = &machine_callouts;
    vm->timed = true;
    (void) settle(vm, regs, CpuGoOn);

    return true;
}

/*
 * Ports no device of the PC's has yet, answered as D1BIOS read Windows 95's:
 * the system port 61h 20h, the POST port 80h FFh. The coprocessor's F0h and
 * F1h, which a program's start-up code writes to make it ready again, hold
 * nothing to read (PROVISIONAL: FFh). Writes to all of them are taken.
 */
static bool fixed_port(uint16_t port, uint8_t *value_out)
{
    switch (port) {
    case 0x61:
        *value_out = 0x20;
        return true;
    case 0x80:
    case 0xF0:
    case 0xF1:
        *value_out = 0xFF;
        return true;
    default:
        return false;
    }
}

/* The time a port is reached at, which matters to the timer's alone. */
static uint32_t time_at(const Machine *machine, uint16_t port)
{
    return port >= TIMER_PORT && port < TIMER_PORT + TIMER_PORTS ? counts_of(machine) : 0;
}

bool machine_port_in(Machine *machine, uint16_t port, uint8_t *value_out)
{
    return pc_port_in(&machine->pc, port, time_at(machine, port), value_out) ||
           fixed_port(port, value_out);
}

bool machine_port_out(Machine *machine, uint16_t port, uint8_t value)
{
    uint8_t unused;

    return pc_port_out(&machine->pc, port, value, time_at(machine, port)) ||
           fixed_port(port, &unused);
}

uint8_t machine_day_passed(Vm *vm)
{
    uint8_t passed = 0;
    uint8_t none = 0;

    (void) cpu_low_read(vm, DATA_SEGMENT, DATA_MIDNIGHT, &passed, 1);
    (void) cpu_low_write(vm, DATA_SEGMENT, DATA_MIDNIGHT, &none, 1);

    return passed;
}
