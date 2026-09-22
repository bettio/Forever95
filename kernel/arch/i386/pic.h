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

/**
 * @brief Move both controllers off the exception vectors and mask every line
 *
 * The BIOS leaves IRQ 0-7 on vectors 8-15, where a timer tick would read as
 * a double fault. Nothing is unmasked until a driver needs a line, so this is
 * what makes it safe to run programs with interrupts enabled.
 */
void pic_init(void);

/**
 * @brief Check that both interrupt mask registers read back all ones
 */
bool pic_is_masked(void);

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _PIC_H_ */
