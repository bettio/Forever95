/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's machine: the PC (pc.h) under its guest, the BIOS's code in a ROM
 * at F000:0200, and the callouts that end every event of the guest's with the
 * PC's work: the timer's ticks advanced, at most one interrupt delivered, the
 * next step's deadline and interrupt window set. Portable C over the CPU
 * interface; the time and the waiting are the host's (MachineClock).
 */

#ifndef _VMHOST_MACHINE_H_
#define _VMHOST_MACHINE_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"
#include "dpmi.h"
#include "mouse.h"
#include "packet.h"
#include "pc.h"
#include "soundblaster.h"
#include "xms.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where the ROM's routines start: the 256 vector stubs are below it. */
#define MACHINE_ROM_SEGMENT 0xF000U
#define MACHINE_ROM_START 0x0200U
/* Where the ROM keeps the mouse's handler, which INT 33h 000Ch sets. */
#define MACHINE_ROM_MOUSE_HANDLER 0x0241U
/* Where INT 23h's handler returns to, for DOSHOST to tell how it returned (ADR-331). */
#define MACHINE_ROM_BREAK_RETURN 0x0245U
/* The extended memory driver's entry, which INT 2Fh 4310h names (ADR-335). */
#define MACHINE_ROM_XMS 0x0247U

/* What has become of an error of the coprocessor's that the program does not mask. */
typedef enum
{
    MachineErrorNone,
    /* The interrupt for it has come, and its handler has not come back. */
    MachineErrorTold,
    /* The handler has come back, and the coprocessor has the error still. */
    MachineErrorLeft
} machine_error_t;

/* The host's time and its idle wait. */
typedef struct
{
    /* GetTickCount's time, in milliseconds: it may stand still for ten of them. */
    uint32_t (*now)(void *context);
    /* Wait until @p until, or less: the guest is idle with its interrupts on. */
    void (*wait)(void *context, uint32_t until);
    void *context;
    /* Show what the guest drew, when it idles and at most once a tick otherwise; may be NULL. */
    void (*flush)(void *context);
    /* Give the keyboard what was typed, at every step and after an idle wait; may be NULL. */
    void (*keys)(void *context, uint32_t now);
    /*
     * INT 23h's handler has returned to the ROM, SP as it left it: what the
     * run does next. May be NULL, when the call is made again.
     */
    cpu_next_t (*broke)(void *context, Vm *vm, GuestRegs *regs);
    /*
     * A fault before anybody else has it: true when it was for memory of the
     * host's own making, and the instruction is done. Else @p event may have
     * become the fault it has beside that one. May be NULL.
     */
    bool (*fault)(void *context, Vm *vm, CpuEvent *event, GuestRegs *regs);
    /* The time in a PC timer's counts, 1193182 a second, which go round. */
    uint32_t (*counts)(void *context);
} MachineClock;

typedef struct
{
    Pc pc;
    MachineClock clock;
    /* The event under way: its time in counts, and the milliseconds as last told, and when. */
    uint32_t counts;
    uint32_t now;
    uint32_t asked;
    /* The event is a HLT of the guest's, waited at. */
    bool halted;
    /* The guest went on from the event before with its interrupts off. */
    bool off;
    /* A tick count that was set, which the data area has from its next tick on. */
    bool count_set;
    uint32_t count;
    /* The coprocessor's error, and the program's stack as its interrupt came. */
    machine_error_t error;
    uint16_t error_ss;
    uint32_t error_esp;
    /* When the host was last asked to flush. */
    uint32_t flushed;
    /* The mouse's driver, whose handler the ROM calls; NULL for none. */
    DosMouse *mouse;
    /* The extended memory driver, whose entry is in the ROM; NULL for none. */
    DosXms *xms;
    /* The packet driver, whose receivers the ROM calls; NULL on a PC without a network card. */
    DosPacket *packet;
    /* The DPMI host, which every event of the guest's goes to first; NULL for none. */
    Dpmi *dpmi;
    /* The sound card, which plays as the clock moves, and when it was last let; NULL for none. */
    SoundBlaster *sound;
    uint32_t sounded;
} Machine;

/* What serves the guest's events: DOS's callouts, each followed by the machine's work. */
extern const CpuCallouts machine_callouts;

/**
 * @brief Put the machine under @p vm's DOS program, which dos_start has set up
 *
 * The ROM written and INT 08h's and 1Ch's vectors pointed at it, the data
 * area's tick count set to @p ticks_since_midnight, the PC started, and @p vm
 * made timed with the machine's callouts. One machine a process.
 *
 * @return false when the guest's memory could not be written
 */
bool machine_start(Machine *machine, Vm *vm, GuestRegs *regs, const MachineClock *clock,
                   uint32_t ticks_since_midnight);

/** @brief A port of the PC's, as DosOs port_in answers: false for one it has none of */
bool machine_port_in(Machine *machine, uint16_t port, uint8_t *value_out);

/** @brief A port of the PC's, as DosOs port_out takes it: false for one it has none of */
bool machine_port_out(Machine *machine, uint16_t port, uint8_t value);

/**
 * @brief A key's press or release, in scan code set 1, into the keyboard controller
 *
 * @return false when its bytes do not fit, and nothing was queued
 */
bool machine_key(Machine *machine, uint8_t scan, bool extended, bool down);

/** @brief Pause and Ctrl+Break, which a keyboard sends whole at their press */
bool machine_key_pause(Machine *machine);
bool machine_key_break(Machine *machine);

/**
 * @brief Whether a key typed ahead may go in now: the controller holds no byte
 *        and the BIOS's buffer has room for one more key
 */
bool machine_keys_ready(Machine *machine, Vm *vm);

/** @brief The guest gives up its time slice (INT 2Fh 1680h): the screen shown, a wait for the next tick */
void machine_idle(Machine *machine);

/**
 * @brief @p vector's handler entered as a 386 in real mode enters one: FLAGS, CS
 *        and IP pushed, IF and TF cleared
 *
 * @return false when the frame could not be pushed
 */
bool machine_interrupt(Vm *vm, GuestRegs *regs, uint8_t vector);

/**
 * @brief ^C: INT 23h's handler entered as DOS enters it, the carry clear, the FLAGS
 *        it was given on the stack below a return to the ROM's MACHINE_ROM_BREAK_RETURN
 */
bool machine_break(Vm *vm, GuestRegs *regs);

/** @brief The guest's IP back on the INT (2) it has made, or on its stub's HLT (1) */
void machine_call_again(const Vm *vm, GuestRegs *regs, bool via_stub);

/**
 * @brief INT 16h found no key: the call is made again once the guest has waited
 *        for one, its IP back on the INT (2) or on its stub's HLT (1), and its
 *        interrupts on, as the BIOS's own wait has them, so the key's INT 9 runs
 *        first
 */
void machine_wait_key(Machine *machine, Vm *vm, GuestRegs *regs, bool via_stub);

/** @brief The BIOS's tick count as INT 1Ah tells it: the data area's, or one set since its last
 * tick */
uint32_t machine_count(const Machine *machine, Vm *vm);

/**
 * @brief Set the tick count: INT 1Ah tells @p count at once, the data area
 *        goes on from it at its next tick, as on Windows 95 (run.dos_setclock)
 */
void machine_set_count(Machine *machine, uint32_t count);

/** @brief The data area's mark that its count passed a day's end, 0 or 1, which is taken away */
uint8_t machine_day_passed(Vm *vm);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MACHINE_H_ */
