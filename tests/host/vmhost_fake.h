/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_FAKE_H_
#define _VMHOST_FAKE_H_

/*
 * The VM host's fake backend: a megabyte of guest memory as an array, and
 * steps that run nothing but say what ended them, as a script gives them.
 * The layers above the CPU interface run on it in the host tests as they run
 * on the V86 monitor and the LDT, which is what proves they need nothing
 * else. In protected mode its memory is an arena at the linear address a
 * program's arena starts at, handed out a page at a time and never given
 * back, and its descriptor table only counts what it is asked.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * One scripted step: what ends it, and where it leaves IP; @p act, when set,
 * runs first, as the guest code would, to lay out a call's stack or set
 * registers.
 */
typedef struct
{
    cpu_step_t kind;
    CpuEvent event;
    uint32_t eip;
    void (*act)(Vm *vm, GuestRegs *regs);
} VmhostFakeStep;

#define VMHOST_FAKE_ARENA_BASE 0x00400000U
#define VMHOST_FAKE_ARENA_SIZE 0x00800000U

typedef struct
{
    uint8_t memory[CPU_MEMORY_SIZE];
    uint8_t arena[VMHOST_FAKE_ARENA_SIZE];
    /* The arena's bytes handed out, from its start, and how many times some were given back. */
    uint32_t reserved;
    uint32_t released;
    /* The last place given back, and the last cut short, with the size it was cut to. */
    uint32_t released_at;
    uint32_t shrunk_at;
    uint32_t shrunk_to;
    /* Descriptor sets and clears asked, and whether the next set is refused as the kernel can. */
    uint32_t sets;
    uint32_t clears;
    bool refuse_sets;
    /* Protected-mode code too finds in the arena what was handed out, and nothing past it. */
    bool only_given;
    /* The coprocessor's status word, once there is one. */
    uint16_t coprocessor;
    const VmhostFakeStep *steps;
    uint32_t count;
    uint32_t taken;
} VmhostFake;

/**
 * @brief Make @p vm a VM over @p fake's zeroed memory, its steps @p steps
 */
void vmhost_fake_start(Vm *vm, VmhostFake *fake, const VmhostFakeStep *steps, uint32_t count);

/**
 * @brief The same, then protected mode over @p segments, which it zeroes.
 */
void vmhost_fake_start_protected(Vm *vm, VmhostFake *fake, CpuSegments *segments,
                                 const VmhostFakeStep *steps, uint32_t count);

/**
 * @brief Give @p vm a coprocessor that can be read from outside, @p status its
 *        status word: without this the backend says that it has none
 */
void vmhost_fake_coprocessor(Vm *vm, uint16_t status);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_FAKE_H_ */
