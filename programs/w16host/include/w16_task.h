/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit task's start, as Windows 95 starts one (W1 Q101TASK): its PSP, a
 * 100h-byte block whose selector ES holds, with the command's tail at 80h
 * NUL-ended and without its leading blank; its environment, the strings and
 * then a count of 0 and no path; the registers the loader gives its entry;
 * and InitTask's work: the local heap, the instance words at DGROUP's start,
 * and its answer. One process is one task, so hPrevInstance is always 0
 * (PROVISIONAL). Pure.
 */
#ifndef _W16HOST_W16_TASK_H_
#define _W16HOST_W16_TASK_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "w16_global.h"
#include "w16_load.h"
#include "w16_ne.h"

#ifdef __cplusplus
extern "C" {
#endif

#define W16_PSP_SIZE 0x100U
#define W16_PSP_TAIL 0x80U
#define W16_TAIL_MAX 126U
/* The task database's size, where its module's name is and how long, and its signature. */
#define W16_TDB_SIZE 0x100U
#define W16_TDB_NAME 0xF2U
#define W16_TDB_NAME_SIZE 8U
#define W16_TDB_SIGNATURE 0xFAU

/* The instance words InitTask writes at DGROUP's start. */
#define W16_INSTANCE_LOCAL_HEAP 0x06U
#define W16_INSTANCE_ATOMS 0x08U
#define W16_INSTANCE_STACK_TOP 0x0AU
#define W16_INSTANCE_STACK_MIN 0x0CU
#define W16_INSTANCE_STACK_BOTTOM 0x0EU

typedef struct
{
    uint16_t psp;
    uint16_t environment;
    uint16_t dgroup;
    uint16_t hinstance;
    uint16_t cs;
    uint16_t ip;
    uint16_t ss;
    uint16_t sp;
    uint16_t stack_size;
    uint16_t heap_size;
    uint16_t heap_start;
    uint16_t heap_end;
    uint16_t cmd_show;
    /* The start's event, which the first WaitEvent(0) takes. */
    bool event;
    /*
     * The task's database, whose handle is hTask: its module's name at F2h
     * and "TD" at FAh, the rest 0 (PROVISIONAL).
     */
    uint16_t htask;
} W16Task;

/**
 * @brief Lay out a task for the loaded program @p ne: its PSP with
 * @p tail_length bytes of @p tail, its environment from the NUL-ended strings
 * of @p strings (ending in an empty one), and where it starts.
 */
bool w16_task_lay(W16Global *global, const W16Ne *ne, const W16Loaded *loaded, const char *tail,
                  uint32_t tail_length, const char *strings, uint32_t strings_size,
                  uint16_t cmd_show, W16Task *out);

/** @brief The registers the loader gives the task's entry (W1 §1). */
void w16_task_entry(const W16Task *task, GuestRegs *regs);

/**
 * @brief InitTask, called with @p regs as the program's startup left them
 * (SS:SP at its far return): the local heap made, the instance words
 * written, and the answer in @p regs; its far return is the caller's.
 */
bool w16_init_task(Vm *vm, W16Task *task, GuestRegs *regs);

/** @brief WaitEvent(0): the start's event the first time, nothing to wait for after (PROVISIONAL).
 */
uint16_t w16_wait_event(W16Task *task);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_TASK_H_ */
