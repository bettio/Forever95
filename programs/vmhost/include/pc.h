/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The PC under DOSHOST's guest: the two interrupt controllers, the timer's
 * channel 0, and the delivery of an interrupt to the guest as a processor
 * delivers one. Portable C over the CPU interface, with time given in
 * GetTickCount's milliseconds, so the host tests drive it with times of
 * their own. Only DOSHOST links it.
 */

#ifndef _VMHOST_PC_H_
#define _VMHOST_PC_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PC_IRQ_TIMER 0U
#define PC_IRQ_KEYBOARD 1U
#define PC_IRQ_CASCADE 2U
#define PC_IRQ_MOUSE 12U
#define PC_IRQ_COPROCESSOR 13U

/* One 8259A interrupt controller. */
typedef struct
{
    /* Requested, in service and masked, a bit an input. */
    uint8_t irr;
    uint8_t isr;
    uint8_t imr;
    /* ICW2's vector of input 0. */
    uint8_t base;
    /* The initialization word expected next, 0 when none is. */
    uint8_t expecting;
    bool needs_icw4;
    bool single;
    bool auto_eoi;
    /* OCW3: the command port reads the in-service register, else the requests. */
    bool read_isr;
    /* The write to a mask that last opened each input (Pc.openings), 0 for none since the start. */
    uint32_t opened[8];
} PcPic;

/*
 * The 8254's channel 0, which drives IRQ0. Its time is its own input's, some
 * 1,193,182 counts a second: a program that reads the count and has the
 * interrupts counted beside it finds the two in step, as on a PC.
 */
typedef struct
{
    /* The count it starts from, 0 for 65536. */
    uint16_t reload;
    /* 43h's access mode for this channel: 1 low byte, 2 high byte, 3 both, low first. */
    uint8_t access;
    bool high_next;
    uint16_t low_written;
    /* A count latched by 43h, and whether a read under access 3 gives the high byte next. */
    bool latched;
    uint16_t latch;
    bool read_high;
    /* The counts since the last tick, and when they were last counted. */
    uint32_t gone;
    uint32_t then;
    /*
     * Ticks past the one requested, each requested as the one before it is
     * taken, and since when some have been waiting without a pause.
     */
    uint32_t behind;
    uint32_t waits;
    /* Ticks kept back from being requested, and since when (pc_advance_running). */
    uint32_t kept;
    uint32_t kept_from;
    /* The counts of the ticks taken, less those of the BIOS's own (pc_whole_tick). */
    uint32_t spent;
} PcTimer;

/* The keyboard's bytes the controller holds before the CPU takes them. */
#define PC_KEYBOARD_QUEUE 64U

/* The 8042's side toward the CPU: port 60h's byte, and the keyboard's bytes behind it. */
typedef struct
{
    uint8_t queue[PC_KEYBOARD_QUEUE];
    uint32_t head;
    uint32_t count;
    /* Port 60h's byte, which a read leaves in place, and whether it waits to be read (64h bit 0). */
    uint8_t output;
    bool full;
} PcKeyboard;

typedef struct
{
    PcPic master;
    PcPic slave;
    /* How many writes to the masks have opened an input. */
    uint32_t openings;
    PcTimer timer;
    PcKeyboard keyboard;
} Pc;

/**
 * @brief The PC as Windows 95's DOS box showed it at a program's start (D1BIOS)
 *
 * The controllers at vectors 08h and 70h, their masks B8h and 8Eh, the timer
 * at 65536 counts, @p now the time it starts from, in the timer's counts as
 * every other time here.
 */
void pc_start(Pc *pc, uint32_t now);

/**
 * @brief Read a port of the PC's: false when the port is none of them
 *
 * @p now matters to the timer's ports, 40h to 43h, alone.
 */
bool pc_port_in(Pc *pc, uint16_t port, uint32_t now, uint8_t *value_out);

/** @brief Write a port of the PC's, as pc_port_in reads one */
bool pc_port_out(Pc *pc, uint16_t port, uint8_t value, uint32_t now);

/** @brief An edge on input @p irq: master 0 to 7, slave 8 to 15 */
void pc_raise(Pc *pc, uint8_t irq);

/**
 * @brief Input @p irq goes down again: a request that no processor has taken
 *        yet is gone, as at an 8259A
 */
void pc_lower(Pc *pc, uint8_t irq);

/**
 * @brief A key's press or release, as a keyboard sends it in scan code set 1:
 *        E0h first for an extended key, the code with bit 7 set for a release
 *
 * @return false, and nothing queued, when the bytes do not all fit
 */
bool pc_key(Pc *pc, uint8_t scan, bool extended, bool down);

/** @brief Pause, which a keyboard sends whole at its press: E1 1D 45 E1 9D C5 */
bool pc_key_pause(Pc *pc);

/** @brief Ctrl+Break, which a keyboard sends whole at its press: E0 46 E0 C6 */
bool pc_key_break(Pc *pc);

/** @brief Whether the controller holds no byte, read or not */
bool pc_keyboard_idle(const Pc *pc);

/** @brief The timer's ticks up to @p now, requested on IRQ0 with any that were kept back */
void pc_advance(Pc *pc, uint32_t now);

/**
 * @brief pc_advance() after an event of a guest that goes on, its interrupts
 *        off now or since the event before when @p off (ADR-372)
 *
 * A tick found due then is kept back until the program looks at the timer's
 * count, half a period and 2.5 ms at the most: one of a timer that the program
 * has made faster than the BIOS's, with no interrupt in service.
 */
void pc_advance_running(Pc *pc, uint32_t now, bool off);

/**
 * @brief Whether the ticks taken make one of the BIOS's, 65536 counts, which is
 *        then taken off them
 */
bool pc_whole_tick(Pc *pc);

/**
 * @brief The vector of the request a processor with interrupts on would take now
 *
 * @return false when none is unmasked above what is in service
 */
bool pc_pending(const Pc *pc, uint8_t *vector_out);

/**
 * @brief Deliver the pending request, if the guest's interrupts are on
 *
 * As a processor does: FLAGS, CS and IP pushed, IF and TF cleared, CS:IP
 * from the vector table, the request moved in service.
 *
 * @return false when nothing was delivered: interrupts off, nothing pending,
 *         or a stack outside the megabyte
 */
bool pc_deliver(Pc *pc, Vm *vm, GuestRegs *regs);

/** @brief The pending request moved in service, once another has entered its handler */
void pc_acknowledge(Pc *pc);

/** @brief Whether the controllers' masks let input @p irq's interrupts through */
bool pc_lets(const Pc *pc, uint8_t irq);

/**
 * @brief Which write to the masks opened input @p irq, a later one greater:
 *        0 for one that is closed, or was open at the start
 */
uint32_t pc_opened(const Pc *pc, uint8_t irq);

/**
 * @brief Whether the guest has input @p irq's interrupt before it: requested and
 *        let through, or its handler not yet at its end
 */
bool pc_serving(const Pc *pc, uint8_t irq);

/** @brief The interrupt lines in service, a bit each, but the one the second controller is on */
uint16_t pc_in_service(const Pc *pc);

/**
 * @brief What a PC's BIOS does at @p vector, a hardware interrupt's that nobody
 *        has hooked: its line masked, and the interrupt ended (ADR-370)
 *
 * @return false, with nothing done, when no interrupt of that vector's is in
 *         service: a program has called it
 */
bool pc_unclaimed(Pc *pc, uint8_t vector);

/** @brief Whether a run should stop when the guest turns its interrupts on */
bool pc_wants_window(const Pc *pc, const GuestRegs *regs);

/**
 * @brief How many milliseconds a run may take at the most: up to the timer's
 *        next tick, and never longer than one of the BIOS's
 */
uint32_t pc_longest_run(const Pc *pc);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PC_H_ */
