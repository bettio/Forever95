/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _IRQ_H_
#define _IRQ_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

#define IRQ_LINES 16U

/*
 * A top half. It runs with interrupts off and the line still in service, and
 * may only read its device, record a bounded amount of work and return: no
 * blocking, no allocation, no program code (ADR-079).
 */
typedef void (*irq_handler_t)(uint32_t line, void *context, const TrapFrame *frame);

typedef enum
{
    IrqOk,
    IrqBadLine,
    IrqTaken,
} irq_result_t;

/**
 * @brief Name the top half of one line
 *
 * The line stays masked; a driver opens it with irq_unmask() once its device
 * is ready to interrupt.
 *
 * @param line IRQ 0 to 15
 * @param handler Called for every interrupt the line raises
 * @param context Passed back to the handler unchanged
 * @return IrqTaken if the line already has one
 */
irq_result_t irq_register(uint32_t line, irq_handler_t handler, void *context);

/**
 * @brief Take a line's top half away, the line masked first
 *
 * It can be named again; how many interrupts it served is kept.
 */
void irq_unregister(uint32_t line);

/**
 * @brief The lines that have a top half, one bit per IRQ
 */
uint16_t irq_lines_taken(void);

/**
 * @brief Let one line through, and the slave's cascade with it
 */
void irq_unmask(uint32_t line);

/**
 * @brief Stop one line
 */
void irq_mask(uint32_t line);

/**
 * @brief Serve an interrupt vector, if it is one of the controllers'
 *
 * An unregistered line is masked, so it cannot fire again while the fault is
 * reported, and is left for the caller to report.
 *
 * @return true if the vector was a line's and has been dealt with
 */
bool irq_serve(const TrapFrame *frame);

/**
 * @brief How many interrupts each line's handler has served since boot
 */
uint32_t irq_served(uint32_t line);

/**
 * @brief Let interrupts in during a stretch of long kernel work
 *
 * For the controller, which otherwise runs with interrupts off, and whose
 * work longer than a tick would lose ticks, the PIC latching one per line.
 * Inside a section a top half can run at any instruction, so the work may
 * touch nothing a top half touches (device state, the tick counters, the
 * input ring). A thread's kernel code has interrupts on already, and a
 * section there changes nothing (ADR-351). Sections nest.
 */
void irq_window_enter(void);

/**
 * @brief End the section irq_window_enter() began, interrupts off again
 */
void irq_window_leave(void);

/**
 * @brief Whether the kernel is inside an interruptible section
 */
bool irq_window_is_open(void);

#ifdef __cplusplus
}
#endif

#endif /* _IRQ_H_ */
