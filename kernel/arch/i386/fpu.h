/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FPU_H_
#define _FPU_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* What FNSAVE writes with a 32-bit operand size in protected mode. */
#define FPU_STATE_SIZE 108U

/*
 * A thread's x87 registers, environment and stack, as the CPU laid them out.
 * The bytes are CPU state, not an ABI, so nothing reads inside them
 * (i386-cpu-contract section 6.2).
 */
typedef struct
{
    uint8_t bytes[FPU_STATE_SIZE];
} __attribute__((aligned(4))) FpuState;

_Static_assert(sizeof(FpuState) == FPU_STATE_SIZE, "FNSAVE writes 108 bytes");

/**
 * @brief Let programs use the x87 and put it in its initial state
 *
 * Sets CR0 so an x87 instruction runs on the unit instead of raising #NM,
 * and never traps for a lazy switch: the switch is eager (ADR-061).
 */
void fpu_init(void);

/**
 * @brief Check that there is an x87 and it answers as one after FNINIT
 */
bool fpu_is_present(void);

/**
 * @brief Save the x87 state into a thread's area
 *
 * FNSAVE also reinitializes the unit, so nothing of this thread's state is
 * left behind for the next one.
 */
void fpu_save(FpuState *state);

/**
 * @brief Load a thread's saved x87 state
 */
void fpu_restore(const FpuState *state);

/**
 * @brief Give the x87 the state a new thread starts with
 */
void fpu_reset(void);

/**
 * @brief Load the x87 control word
 */
void fpu_set_control(uint16_t control);

#ifdef __cplusplus
}
#endif

#endif /* _FPU_H_ */
