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

/*
 * What a thread that is not running keeps: FXSAVE's area, the SSE registers
 * beside the x87's state, or FNSAVE's in its first bytes on a CPU without SSE.
 */
#define FPU_THREAD_STATE_SIZE 512U

typedef struct
{
    uint8_t bytes[FPU_THREAD_STATE_SIZE];
} __attribute__((aligned(16))) FpuThreadState;

/**
 * @brief Let programs use the x87, and the SSE registers where the CPU has them
 *
 * Sets CR0 so an x87 instruction runs on the unit instead of raising #NM,
 * and never traps for a lazy switch: the switch is eager (ADR-061).
 *
 * @return Whether programs can use the SSE registers (ADR-661)
 */
bool fpu_init(void);

/**
 * @brief Check that there is an x87 and it answers as one after FNINIT
 */
bool fpu_is_present(void);

/* An error of the x87's, the first of them where there are more. */
typedef enum
{
    FpuErrorNone,
    /* A denormal operand too, but that comes after a division by zero (Q132X87). */
    FpuErrorInvalid,
    FpuErrorZeroDivide,
    FpuErrorOverflow,
    FpuErrorUnderflow,
    FpuErrorInexact
} fpu_error_t;

/**
 * @brief The error that the unit holds, for one that the program did not mask,
 *        which raises #MF at the next instruction that waits (ADR-830)
 *
 * Windows 95 goes by the status word alone: where a masked error is there too
 * and comes before the one that raised it, that is the one it tells (Q132X87).
 */
fpu_error_t fpu_error(void);

/**
 * @brief Take back the errors that a state holds unmasked, so that the program
 *        goes on with it past them
 *
 * On Windows 95 a program goes on whose handler changed nothing (as seen on
 * QEMU's processor, the only one asked); here the instruction it goes on at
 * would raise the same error for ever.
 */
void fpu_state_go_on(FpuState *state);

/**
 * @brief Save the x87 state as a CONTEXT's FloatSave holds it
 *
 * FNSAVE also reinitializes the unit. The SSE registers stay as they are, as
 * in fpu_restore: a Windows 95 CONTEXT has no place for them.
 */
void fpu_save(FpuState *state);

/**
 * @brief Load an x87 state fpu_save saved
 */
void fpu_restore(const FpuState *state);

/**
 * @brief Keep the registers of a thread that gives the CPU up
 *
 * The x87 is reinitialized, so nothing of this thread's state is left behind
 * for the next one, which gets the rest replaced by its own.
 */
void fpu_keep(FpuThreadState *state);

/**
 * @brief Give a thread back the registers fpu_keep kept
 */
void fpu_give_back(const FpuThreadState *state);

/**
 * @brief Give a thread that runs for the first time initialized registers
 *
 * @param control The x87 control word it starts with, or 0 for FNINIT's
 */
void fpu_start(uint16_t control);

#ifdef __cplusplus
}
#endif

#endif /* _FPU_H_ */
