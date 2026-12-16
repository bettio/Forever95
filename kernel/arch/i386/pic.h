/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PIC_H_
#define _PIC_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Where the two 8259s deliver once remapped (PRABI-1 §13): IRQ 0-7 on
 * 0x20-0x27 and IRQ 8-15 on 0x28-0x2F, clear of the CPU exceptions.
 */
#define PIC_VECTOR_BASE 0x20
#define PIC_VECTORS_LEN 16

#ifndef __ASSEMBLER__

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Move both controllers off the exception vectors and mask every line
 *
 * The BIOS leaves IRQ 0-7 on vectors 8-15, where a timer tick would read as
 * a double fault. Nothing is unmasked until a driver needs a line, so this is
 * what makes it safe to run programs with interrupts enabled.
 */
void pic_init(void);

/**
 * @brief Let one line through
 *
 * @param line IRQ 0 to 15
 */
void pic_unmask(uint32_t line);

/**
 * @brief Stop one line
 *
 * @param line IRQ 0 to 15
 */
void pic_mask(uint32_t line);

/**
 * @brief The lines let through, one bit per IRQ, read back from both mask registers
 */
uint16_t pic_open_lines(void);

/**
 * @brief Tell the controllers an interrupt on a line has been served
 *
 * @param line IRQ 0 to 15; a line on the slave needs both controllers told
 */
void pic_end_of_interrupt(uint32_t line);

/**
 * @brief Whether a line of the master controller requests an interrupt not yet taken
 *
 * Read with interrupts off, it tells a timer read whether channel 0 has
 * reloaded since the last interrupt counted.
 *
 * @param line IRQ 0 to 7
 */
bool pic_master_requested(uint32_t line);

/**
 * @brief Whether an interrupt on a line was spurious, dealt with if it was
 *
 * An 8259 that loses a request before acknowledging it delivers its lowest
 * priority vector with nothing in service. Such an interrupt must not be
 * acknowledged, except to the master for one the slave raised.
 *
 * @param line IRQ 0 to 15
 * @return true if the interrupt was spurious and nothing else is to be done
 */
bool pic_spurious(uint32_t line);

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _PIC_H_ */
