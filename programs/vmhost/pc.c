/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The two 8259A controllers and the 8254's channel 0 under DOSHOST's guest.
 *
 * The controllers keep what a DOS program can see and needs: requests, what
 * is in service and the masks, the initialization words' vector bases, EOI
 * both ways, and OCW3's choice of what the command port reads. Priority is a
 * PC's: 0, 1, then the slave's 8 to 15 through input 2, then 3 to 7.
 *
 * The timer counts its period in microseconds from GetTickCount's
 * milliseconds, all in 32 bits. That clock moves by 10 ms, so a fast timer
 * has several ticks in one move, which come one after another, as fast as the
 * program ends them: Windows 95 gave a program every one of 1000 a second
 * (D3TMR). What comes while the last request still waits is lost, as on a
 * PC: a program that kept interrupts off for three ticks got one INT 8 when
 * it turned them on (D1BIOS).
 */
#include "pc.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define MASTER_COMMAND 0x20U
#define MASTER_DATA 0x21U
#define SLAVE_COMMAND 0xA0U
#define SLAVE_DATA 0xA1U
#define TIMER_0 0x40U
#define TIMER_1 0x41U
#define TIMER_2 0x42U
#define TIMER_MODE 0x43U

/* As Windows 95's DOS box read them (D1BIOS: IN 21h B8h, IN A1h 8Eh), and a PC's bases. */
#define KEYBOARD_DATA 0x60U
#define KEYBOARD_STATUS 0x64U
/* 64h with nothing to read: the system flag and the keyboard not inhibited (D1BIOS). */
#define STATUS_IDLE 0x14U
#define STATUS_FULL 0x01U
#define KEYBOARD_ACK 0xFAU
#define KEY_RELEASE 0x80U
#define KEY_EXTENDED 0xE0U

#define MASTER_MASK 0xB8U
#define SLAVE_MASK 0x8EU
#define MASTER_BASE 0x08U
#define SLAVE_BASE 0x70U

#define ICW1 0x10U
#define ICW1_NEEDS_ICW4 0x01U
#define ICW1_SINGLE 0x02U
#define ICW4_AUTO_EOI 0x02U
#define BASE_MASK 0xF8U
#define OCW3 0x08U
#define OCW3_READ 0x02U
#define OCW3_READ_ISR 0x01U
#define OCW2_EOI 0x20U
#define OCW2_SPECIFIC 0x40U
#define OCW2_LEVEL 0x07U
#define NO_INPUT 8U

#define MODE_CHANNEL_SHIFT 6U
#define MODE_ACCESS_SHIFT 4U
#define MODE_ACCESS_MASK 0x03U
#define ACCESS_LATCH 0U
#define ACCESS_LOW 1U
#define ACCESS_HIGH 2U
#define ACCESS_BOTH 3U

#define COUNTS_A_SECOND 1193182U
#define FULL_COUNT 65536U
/* A run stops at least this often, in milliseconds: the BIOS's own tick. */
#define LONGEST_RUN 55U
/* Time owed past this is forgiven: a host that slept owes no ticks. */
#define CATCH_UP_LIMIT COUNTS_A_SECOND
/* A little less than the 10 ms the host may run the guest for without a look at the clock. */
#define HOST_STEP 11000U
/* The longest a tick is kept back, 2.5 ms (pc_advance_running). */
#define KEPT_MOST 2983U
#define MILLISECONDS 1000U

static uint32_t period_of(const PcTimer *timer)
{
    return timer->reload == 0 ? FULL_COUNT : timer->reload;
}

/* The highest-priority input among @p bits, NO_INPUT for none. */
static uint8_t first_of(uint8_t bits)
{
    for (uint8_t input = 0; input < NO_INPUT; input++) {
        if ((bits & (1U << input)) != 0) {
            return input;
        }
    }

    return NO_INPUT;
}

/* The input a controller hands over now: requested, unmasked, above all in service. */
static uint8_t wanted(const PcPic *pic, uint8_t more)
{
    uint8_t input = first_of((uint8_t) ((pic->irr | more) & ~pic->imr));

    return input < first_of(pic->isr) ? input : NO_INPUT;
}

static uint8_t slave_wanted(const Pc *pc)
{
    return wanted(&pc->slave, 0);
}

static uint8_t master_wanted(const Pc *pc)
{
    uint8_t cascade = slave_wanted(pc) != NO_INPUT ? (uint8_t) (1U << PC_IRQ_CASCADE) : 0;

    return wanted(&pc->master, cascade);
}

static void start_pic(PcPic *pic, uint8_t base, uint8_t mask)
{
    pic->irr = 0;
    pic->isr = 0;
    pic->imr = mask;
    pic->base = base;
    pic->expecting = 0;
    pic->needs_icw4 = true;
    pic->single = false;
    pic->auto_eoi = false;
    pic->read_isr = false;
    for (uint32_t input = 0; input < NO_INPUT; input++) {
        pic->opened[input] = 0;
    }
}

static void set_reload(PcTimer *timer, uint16_t reload, uint32_t now)
{
    timer->reload = reload;
    timer->gone = 0;
    timer->then = now;
    timer->behind = 0;
}

/* All of @p bytes behind what the controller holds, or none. */
static bool keyboard_push(PcKeyboard *keyboard, const uint8_t *bytes, uint32_t count)
{
    if (PC_KEYBOARD_QUEUE - keyboard->count < count) {
        return false;
    }
    for (uint32_t at = 0; at < count; at++) {
        keyboard->queue[(keyboard->head + keyboard->count) % PC_KEYBOARD_QUEUE] = bytes[at];
        keyboard->count++;
    }

    return true;
}

/*
 * The next byte goes to port 60h only once the last was read and INT 9 for
 * it has ended, so that a program's hook and the BIOS it chains to read one
 * byte (D1KEY), and the byte raises IRQ1.
 */
static void keyboard_latch(Pc *pc)
{
    PcKeyboard *keyboard = &pc->keyboard;
    uint8_t irq1 = 1U << PC_IRQ_KEYBOARD;

    if (keyboard->full || keyboard->count == 0 || (pc->master.isr & irq1) != 0 ||
        (pc->master.irr & irq1) != 0) {
        return;
    }
    keyboard->output = keyboard->queue[keyboard->head];
    keyboard->head = (keyboard->head + 1U) % PC_KEYBOARD_QUEUE;
    keyboard->count--;
    keyboard->full = true;
    pc_raise(pc, PC_IRQ_KEYBOARD);
}

bool pc_key(Pc *pc, uint8_t scan, bool extended, bool down)
{
    uint8_t bytes[2] = {KEY_EXTENDED, (uint8_t) ((scan & 0x7FU) | (down ? 0U : KEY_RELEASE))};

    return extended ? keyboard_push(&pc->keyboard, bytes, 2)
                    : keyboard_push(&pc->keyboard, &bytes[1], 1);
}

bool pc_key_pause(Pc *pc)
{
    static const uint8_t bytes[] = {0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5};

    return keyboard_push(&pc->keyboard, bytes, sizeof(bytes));
}

bool pc_key_break(Pc *pc)
{
    static const uint8_t bytes[] = {0xE0, 0x46, 0xE0, 0xC6};

    return keyboard_push(&pc->keyboard, bytes, sizeof(bytes));
}

bool pc_keyboard_idle(const Pc *pc)
{
    return !pc->keyboard.full && pc->keyboard.count == 0;
}

void pc_start(Pc *pc, uint32_t now)
{
    pc->keyboard.head = 0;
    pc->keyboard.count = 0;
    pc->keyboard.output = 0;
    pc->keyboard.full = false;
    pc->openings = 0;
    start_pic(&pc->master, MASTER_BASE, MASTER_MASK);
    start_pic(&pc->slave, SLAVE_BASE, SLAVE_MASK);
    pc->timer.access = ACCESS_BOTH;
    pc->timer.high_next = false;
    pc->timer.low_written = 0;
    pc->timer.latched = false;
    pc->timer.latch = 0;
    pc->timer.read_high = false;
    pc->timer.spent = 0;
    pc->timer.kept = 0;
    set_reload(&pc->timer, 0, now);
}

/*
 * The @p ticks the clock has just moved past: several at once after a step of
 * the guest's in which nobody looked at it, and each has its interrupt. If
 * some still wait a whole step later, the program keeps its interrupts off or
 * has no time for so many: all are lost but the one that is requested.
 */
static void request_ticks(Pc *pc, uint32_t ticks)
{
    PcTimer *timer = &pc->timer;
    uint8_t request = (uint8_t) (1U << PC_IRQ_TIMER);

    if ((pc->master.irr & request) == 0) {
        pc->master.irr |= request;
        timer->behind = ticks - 1U;
        timer->waits = timer->then;
    } else if (timer->then - timer->waits >= HOST_STEP) {
        timer->behind = 0;
        timer->waits = timer->then;
    } else {
        timer->behind += ticks;
    }
}

/*
 * @p now is at or before the timer's own time: the program has looked at the
 * count while the clock stood still (look_at_count), and the clock catches up.
 */
static bool clock_behind(const PcTimer *timer, uint32_t now)
{
    return timer->then - now <= HOST_STEP;
}

/* The timer's own time is @p now: how many ticks that makes. */
static uint32_t ticks_until(Pc *pc, uint32_t now)
{
    PcTimer *timer = &pc->timer;
    uint32_t period = period_of(timer);
    uint32_t elapsed = now - timer->then;
    uint32_t ticks;

    keyboard_latch(pc);
    if (clock_behind(timer, now)) {
        return 0;
    }
    timer->then = now;
    timer->gone += elapsed > CATCH_UP_LIMIT ? CATCH_UP_LIMIT : elapsed;
    ticks = timer->gone / period;
    timer->gone %= period;

    return ticks;
}

void pc_advance(Pc *pc, uint32_t now)
{
    uint32_t ticks = ticks_until(pc, now) + pc->timer.kept;

    pc->timer.kept = 0;
    if (ticks != 0) {
        request_ticks(pc, ticks);
    }
}

/*
 * Our guest stops at each port and takes up to a millisecond, where a PC's
 * processor takes microseconds. So a tick falls due here far more often while a
 * program has the interrupts off, as to set a card up, and the program would
 * lose a period of its clock. Such a tick waits for the program's next look at
 * the clock.
 */
void pc_advance_running(Pc *pc, uint32_t now, bool off)
{
    PcTimer *timer = &pc->timer;
    uint32_t most = period_of(timer) / 2U;

    if (timer->kept == 0) {
        if (!off || timer->reload == 0 || pc->master.isr != 0 ||
            (pc->master.irr & (1U << PC_IRQ_TIMER)) != 0) {
            pc_advance(pc, now);
            return;
        }
        timer->kept_from = now;
    }
    timer->kept += ticks_until(pc, now);
    if (now - timer->kept_from >= (most > KEPT_MOST ? KEPT_MOST : most)) {
        pc_advance(pc, now);
    }
}

void pc_raise(Pc *pc, uint8_t irq)
{
    if (irq < NO_INPUT) {
        pc->master.irr |= (uint8_t) (1U << irq);
    } else if (irq < 2U * NO_INPUT) {
        pc->slave.irr |= (uint8_t) (1U << (irq - NO_INPUT));
    }
}

void pc_lower(Pc *pc, uint8_t irq)
{
    if (irq < NO_INPUT) {
        pc->master.irr &= (uint8_t) ~(1U << irq);
    } else if (irq < 2U * NO_INPUT) {
        pc->slave.irr &= (uint8_t) ~(1U << (irq - NO_INPUT));
    }
}

bool pc_pending(const Pc *pc, uint8_t *vector_out)
{
    uint8_t master = master_wanted(pc);

    if (master == NO_INPUT) {
        return false;
    }
    if (master == PC_IRQ_CASCADE && !pc->master.single) {
        *vector_out = (uint8_t) (pc->slave.base + slave_wanted(pc));
    } else {
        *vector_out = (uint8_t) (pc->master.base + master);
    }

    return true;
}

/* The request taken: in service, unless the controller ends its interrupts itself. */
static void take(PcPic *pic, uint8_t input)
{
    pic->irr &= (uint8_t) ~(1U << input);
    if (!pic->auto_eoi) {
        pic->isr |= (uint8_t) (1U << input);
    }
}

/*
 * A tick taken: the next one owed is requested, and its counts are kept for
 * the BIOS's handler. Never two whole ticks of them: what a program does not
 * pass on is not made up for later.
 */
static void timer_taken(Pc *pc)
{
    PcTimer *timer = &pc->timer;

    if (timer->behind > 0) {
        timer->behind--;
        pc->master.irr |= (uint8_t) (1U << PC_IRQ_TIMER);
    }
    timer->spent += period_of(timer);
    if (timer->spent >= 2U * FULL_COUNT) {
        timer->spent = 2U * FULL_COUNT - 1U;
    }
}

bool pc_whole_tick(Pc *pc)
{
    if (pc->timer.spent < FULL_COUNT) {
        return false;
    }
    pc->timer.spent -= FULL_COUNT;

    return true;
}

void pc_acknowledge(Pc *pc)
{
    uint8_t master = master_wanted(pc);

    if (master == PC_IRQ_CASCADE && !pc->master.single) {
        take(&pc->slave, slave_wanted(pc));
        if (!pc->master.auto_eoi) {
            pc->master.isr |= (uint8_t) (1U << PC_IRQ_CASCADE);
        }
        return;
    }
    take(&pc->master, master);
    if (master == PC_IRQ_TIMER) {
        timer_taken(pc);
    }
}

bool pc_lets(const Pc *pc, uint8_t irq)
{
    if (irq < NO_INPUT) {
        return (pc->master.imr & (1U << irq)) == 0;
    }

    return (pc->slave.imr & (1U << (irq - NO_INPUT))) == 0 &&
           (pc->master.imr & (1U << PC_IRQ_CASCADE)) == 0;
}

uint32_t pc_opened(const Pc *pc, uint8_t irq)
{
    if (!pc_lets(pc, irq)) {
        return 0;
    }

    return irq < NO_INPUT ? pc->master.opened[irq] : pc->slave.opened[irq - NO_INPUT];
}

bool pc_serving(const Pc *pc, uint8_t irq)
{
    const PcPic *pic = irq < NO_INPUT ? &pc->master : &pc->slave;
    uint8_t bit = (uint8_t) (1U << (irq % NO_INPUT));

    return (pic->isr & bit) != 0 || ((pic->irr & bit) != 0 && pc_lets(pc, irq));
}

bool pc_unclaimed(Pc *pc, uint8_t vector)
{
    bool slave = vector >= pc->slave.base && vector < pc->slave.base + NO_INPUT;
    PcPic *pic = slave ? &pc->slave : &pc->master;
    uint8_t bit = (uint8_t) (1U << (vector % NO_INPUT));

    if ((!slave && (vector < pic->base || vector >= pic->base + NO_INPUT)) ||
        (pic->isr & bit) == 0) {
        return false;
    }
    pic->imr |= bit;
    pic->isr &= (uint8_t) ~bit;
    if (slave) {
        pc->master.isr &= (uint8_t) ~(1U << PC_IRQ_CASCADE);
    }

    return true;
}

uint16_t pc_in_service(const Pc *pc)
{
    return (uint16_t) ((pc->master.isr & ~(1U << PC_IRQ_CASCADE)) |
                       ((uint32_t) pc->slave.isr << NO_INPUT));
}

bool pc_deliver(Pc *pc, Vm *vm, GuestRegs *regs)
{
    uint8_t vector;
    uint16_t offset;
    uint16_t segment;

    if ((regs->eflags & CPU_FLAG_INTERRUPT) == 0 || !pc_pending(pc, &vector) ||
        !cpu_low_read16(vm, 0, vector * 4U, &offset) ||
        !cpu_low_read16(vm, 0, vector * 4U + 2U, &segment) ||
        !cpu_interrupt_enter(vm, regs, segment, offset)) {
        return false;
    }
    pc_acknowledge(pc);

    return true;
}

bool pc_wants_window(const Pc *pc, const GuestRegs *regs)
{
    uint8_t vector;

    return (regs->eflags & CPU_FLAG_INTERRUPT) == 0 && pc_pending(pc, &vector);
}

uint32_t pc_longest_run(const Pc *pc)
{
    uint32_t left = pc->timer.kept != 0 ? 1U : period_of(&pc->timer) - pc->timer.gone;
    uint32_t milliseconds = (left * MILLISECONDS + COUNTS_A_SECOND - 1U) / COUNTS_A_SECOND;

    return milliseconds > LONGEST_RUN ? LONGEST_RUN : milliseconds;
}

static uint8_t pic_read(const PcPic *pic, bool data)
{
    if (data) {
        return pic->imr;
    }

    return pic->read_isr ? pic->isr : pic->irr;
}

static void set_mask(Pc *pc, PcPic *pic, uint8_t mask)
{
    uint8_t opens = (uint8_t) (pic->imr & ~mask);

    if (opens != 0) {
        pc->openings++;
    }
    for (uint32_t input = 0; input < NO_INPUT; input++) {
        if ((opens & (1U << input)) != 0) {
            pic->opened[input] = pc->openings;
        }
    }
    pic->imr = mask;
}

static void pic_write(Pc *pc, PcPic *pic, bool data, uint8_t value)
{
    if (!data && (value & ICW1) != 0) {
        pic->expecting = 2;
        pic->needs_icw4 = (value & ICW1_NEEDS_ICW4) != 0;
        pic->single = (value & ICW1_SINGLE) != 0;
        set_mask(pc, pic, 0);
        pic->isr = 0;
        pic->auto_eoi = false;
        pic->read_isr = false;
        return;
    }
    if (data) {
        switch (pic->expecting) {
        case 2:
            pic->base = (uint8_t) (value & BASE_MASK);
            pic->expecting = pic->single ? (pic->needs_icw4 ? 4U : 0U) : 3U;
            return;
        case 3:
            pic->expecting = pic->needs_icw4 ? 4U : 0U;
            return;
        case 4:
            pic->auto_eoi = (value & ICW4_AUTO_EOI) != 0;
            pic->expecting = 0;
            return;
        default:
            set_mask(pc, pic, value);
            return;
        }
    }
    if ((value & OCW3) != 0) {
        if ((value & OCW3_READ) != 0) {
            pic->read_isr = (value & OCW3_READ_ISR) != 0;
        }
        return;
    }
    if ((value & OCW2_EOI) != 0) {
        uint8_t input = (value & OCW2_SPECIFIC) != 0 ? (uint8_t) (value & OCW2_LEVEL)
                                                       : first_of(pic->isr);

        if (input < NO_INPUT) {
            pic->isr &= (uint8_t) ~(1U << input);
        }
    }
}

static uint16_t current_count(const PcTimer *timer)
{
    return (uint16_t) (period_of(timer) - timer->gone);
}

/*
 * A program's look at the count, each at least a count after the one before:
 * on a PC it takes longer than that to reach a port. The kernel's clock can
 * stand still for a while, its own interrupt being late on a busy machine.
 */
static void look_at_count(Pc *pc, uint32_t now)
{
    uint32_t then = pc->timer.then;

    pc_advance(pc, then - now < HOST_STEP ? then + 1U : now);
}

static uint8_t timer_read(PcTimer *timer)
{
    uint16_t count = timer->latched ? timer->latch : current_count(timer);
    bool high = timer->access == ACCESS_HIGH || (timer->access == ACCESS_BOTH && timer->read_high);

    if (timer->access == ACCESS_BOTH) {
        timer->read_high = !timer->read_high;
    }
    if (timer->latched && (timer->access != ACCESS_BOTH || !timer->read_high)) {
        timer->latched = false;
    }

    return high ? (uint8_t) (count >> 8) : (uint8_t) (count & 0xFFU);
}

static void timer_mode(PcTimer *timer, uint8_t value)
{
    uint8_t access = (uint8_t) ((value >> MODE_ACCESS_SHIFT) & MODE_ACCESS_MASK);

    /* Channels 1 and 2, the refresh and the speaker, are taken and kept nowhere. */
    if ((value >> MODE_CHANNEL_SHIFT) != 0) {
        return;
    }
    if (access == ACCESS_LATCH) {
        if (!timer->latched) {
            timer->latched = true;
            timer->latch = current_count(timer);
            timer->read_high = false;
        }
        return;
    }
    timer->access = access;
    timer->high_next = false;
    timer->read_high = false;
    timer->latched = false;
}

static void timer_write(PcTimer *timer, uint8_t value, uint32_t now)
{
    switch (timer->access) {
    case ACCESS_LOW:
        set_reload(timer, value, now);
        return;
    case ACCESS_HIGH:
        set_reload(timer, (uint16_t) (value << 8), now);
        return;
    default:
        if (!timer->high_next) {
            timer->low_written = value;
            timer->high_next = true;
            return;
        }
        timer->high_next = false;
        set_reload(timer, (uint16_t) (timer->low_written | (value << 8)), now);
        return;
    }
}

bool pc_port_in(Pc *pc, uint16_t port, uint32_t now, uint8_t *value_out)
{
    switch (port) {
    case MASTER_COMMAND:
    case MASTER_DATA:
        *value_out = pic_read(&pc->master, port == MASTER_DATA);
        return true;
    case SLAVE_COMMAND:
    case SLAVE_DATA:
        *value_out = pic_read(&pc->slave, port == SLAVE_DATA);
        return true;
    case TIMER_0:
        if (!pc->timer.latched) {
            look_at_count(pc, now);
        }
        *value_out = timer_read(&pc->timer);
        return true;
    case TIMER_1:
    case TIMER_2:
        *value_out = 0;
        return true;
    case TIMER_MODE:
        *value_out = 0xFFU;
        return true;
    case KEYBOARD_DATA:
        *value_out = pc->keyboard.output;
        pc->keyboard.full = false;
        return true;
    case KEYBOARD_STATUS:
        *value_out = (uint8_t) (STATUS_IDLE | (pc->keyboard.full ? STATUS_FULL : 0U));
        return true;
    default:
        return false;
    }
}

/* A command to the keyboard is acknowledged before anything it had to send (PROVISIONAL). */
static void keyboard_command(PcKeyboard *keyboard)
{
    if (keyboard->count == PC_KEYBOARD_QUEUE) {
        return;
    }
    keyboard->head = (keyboard->head + PC_KEYBOARD_QUEUE - 1U) % PC_KEYBOARD_QUEUE;
    keyboard->queue[keyboard->head] = KEYBOARD_ACK;
    keyboard->count++;
}

bool pc_port_out(Pc *pc, uint16_t port, uint8_t value, uint32_t now)
{
    switch (port) {
    case MASTER_COMMAND:
    case MASTER_DATA:
        pic_write(pc, &pc->master, port == MASTER_DATA, value);
        return true;
    case SLAVE_COMMAND:
    case SLAVE_DATA:
        pic_write(pc, &pc->slave, port == SLAVE_DATA, value);
        return true;
    case KEYBOARD_DATA:
        keyboard_command(&pc->keyboard);
        return true;
    /* The controller's own commands are taken and do nothing (PROVISIONAL). */
    case KEYBOARD_STATUS:
        return true;
    case TIMER_0:
        pc_advance(pc, now);
        timer_write(&pc->timer, value, now);
        return true;
    case TIMER_MODE:
        look_at_count(pc, now);
        timer_mode(&pc->timer, value);
        return true;
    case TIMER_1:
    case TIMER_2:
        return true;
    default:
        return false;
    }
}
