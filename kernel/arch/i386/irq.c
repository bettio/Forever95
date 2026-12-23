/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "irq.h"

#include <stddef.h>

#include "cpu.h"
#include "entropy.h"
#include "panic.h"
#include "pic.h"

#define CASCADE_LINE 2U
#define SLAVE_FIRST_LINE 8U

typedef struct
{
    irq_handler_t handler;
    void *context;
    uint32_t served;
} IrqLine;

/* The controllers are one per machine, and so is the table naming their lines. */
static IrqLine lines[IRQ_LINES];

static uint32_t window_depth;

/* The outermost section found interrupts off, so it turns them off again when it ends. */
static bool window_opened;

irq_result_t irq_register(uint32_t line, irq_handler_t handler, void *context)
{
    if (line >= IRQ_LINES || handler == NULL) {
        return IrqBadLine;
    }

    if (lines[line].handler != NULL) {
        return IrqTaken;
    }

    lines[line].handler = handler;
    lines[line].context = context;

    return IrqOk;
}

uint16_t irq_lines_taken(void)
{
    uint16_t taken = 0;

    for (uint32_t line = 0; line < IRQ_LINES; line++) {
        if (lines[line].handler != NULL) {
            taken |= (uint16_t) (1U << line);
        }
    }

    return taken;
}

/*
 * The masks are read, changed and written back, so a top half that masks its
 * line between the read and the write would be undone: each change is one
 * step with interrupts off, since a component's acknowledgement unmasks from
 * a thread's kernel code (ADR-380).
 */
void irq_unmask(uint32_t line)
{
    if (line >= IRQ_LINES) {
        return;
    }

    uint32_t flags = cpu_interrupts_save();

    if (line >= SLAVE_FIRST_LINE) {
        pic_unmask(CASCADE_LINE);
    }

    pic_unmask(line);

    cpu_interrupts_restore(flags);
}

void irq_mask(uint32_t line)
{
    if (line >= IRQ_LINES) {
        return;
    }

    uint32_t flags = cpu_interrupts_save();

    pic_mask(line);

    cpu_interrupts_restore(flags);
}

void irq_unregister(uint32_t line)
{
    if (line >= IRQ_LINES) {
        return;
    }

    uint32_t flags = cpu_interrupts_save();

    pic_mask(line);
    lines[line].handler = NULL;
    lines[line].context = NULL;

    cpu_interrupts_restore(flags);
}

bool irq_serve(const TrapFrame *frame)
{
    uint32_t line = frame->vector - PIC_VECTOR_BASE;

    if (frame->vector < PIC_VECTOR_BASE || line >= IRQ_LINES) {
        return false;
    }

    if (pic_spurious(line)) {
        return true;
    }

    IrqLine *entry = &lines[line];
    if (entry->handler == NULL) {
        irq_mask(line);
        return false;
    }

    entry->served++;
    entropy_note(line);
    entry->handler(line, entry->context, frame);

    /*
     * Acknowledged after the top half, so the line cannot be raised again
     * until its device has been read; with interrupts off throughout, the
     * order is otherwise invisible.
     */
    pic_end_of_interrupt(line);

    return true;
}

uint32_t irq_served(uint32_t line)
{
    return line < IRQ_LINES ? lines[line].served : 0;
}

/*
 * A thread's kernel code has interrupts on already, and a section there
 * changes nothing; only one entered with them off, the controller's, turns
 * them on and, at its end, off (ADR-351). Only one runner at a time can be
 * in a section: the controller, or the thread holding the kernel lock.
 */
void irq_window_enter(void)
{
    if (window_depth++ == 0) {
        window_opened = !cpu_interrupts_enabled();
        cpu_enable_interrupts();
    }
}

void irq_window_leave(void)
{
    if (window_depth == 0) {
        panic("an interruptible section was left that was never entered");
    }

    if (--window_depth == 0 && window_opened) {
        cpu_disable_interrupts();
    }
}

bool irq_window_is_open(void)
{
    return window_depth != 0;
}
