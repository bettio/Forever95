/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TRAP_FRAME_H_
#define _TRAP_FRAME_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Byte offsets of the canonical trap frame (PRABI-1 section 6). They are the
 * one place the layout is written down: the entry and return assembly uses
 * these names, and the structure below is asserted against every one of them,
 * so the two cannot drift apart without the build failing.
 */
#define TRAP_FRAME_GS 0
#define TRAP_FRAME_FS 4
#define TRAP_FRAME_ES 8
#define TRAP_FRAME_DS 12
#define TRAP_FRAME_EDI 16
#define TRAP_FRAME_ESI 20
#define TRAP_FRAME_EBP 24
#define TRAP_FRAME_SAVED_ESP 28
#define TRAP_FRAME_EBX 32
#define TRAP_FRAME_EDX 36
#define TRAP_FRAME_ECX 40
#define TRAP_FRAME_EAX 44
#define TRAP_FRAME_VECTOR 48
#define TRAP_FRAME_ERROR_CODE 52
#define TRAP_FRAME_EIP 56
#define TRAP_FRAME_CS 60
#define TRAP_FRAME_EFLAGS 64
#define TRAP_FRAME_USER_ESP 68
#define TRAP_FRAME_USER_SS 72
#define TRAP_FRAME_SIZE 76

/*
 * An entry from virtual-8086 mode pushes four more words above user_ss: the
 * segment registers the CPU then loads with null, so that ring 0 never runs
 * with a real-mode paragraph in one (PRABI-1 section 6's frame, extended).
 */
#define TRAP_FRAME_V86_ES 76
#define TRAP_FRAME_V86_DS 80
#define TRAP_FRAME_V86_FS 84
#define TRAP_FRAME_V86_GS 88
#define TRAP_FRAME_V86_SIZE 92

#ifndef __ASSEMBLER__

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * A segment register pushed as a doubleword has undefined upper bits on some
 * processors, and so does the CS the CPU pushes, so only the low 16 bits of
 * those slots are a selector.
 *
 * user_esp and user_ss are pushed by the CPU only on an entry from ring 3. On
 * an entry from ring 0 those slots are whatever was on the stack before, and
 * nothing may read them as state.
 */
typedef struct
{
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t saved_esp;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t vector;
    uint32_t error_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    uint32_t user_esp;
    uint32_t user_ss;
} TrapFrame;

_Static_assert(offsetof(TrapFrame, gs) == TRAP_FRAME_GS, "trap frame gs");
_Static_assert(offsetof(TrapFrame, fs) == TRAP_FRAME_FS, "trap frame fs");
_Static_assert(offsetof(TrapFrame, es) == TRAP_FRAME_ES, "trap frame es");
_Static_assert(offsetof(TrapFrame, ds) == TRAP_FRAME_DS, "trap frame ds");
_Static_assert(offsetof(TrapFrame, edi) == TRAP_FRAME_EDI, "trap frame edi");
_Static_assert(offsetof(TrapFrame, esi) == TRAP_FRAME_ESI, "trap frame esi");
_Static_assert(offsetof(TrapFrame, ebp) == TRAP_FRAME_EBP, "trap frame ebp");
_Static_assert(offsetof(TrapFrame, saved_esp) == TRAP_FRAME_SAVED_ESP, "trap frame saved esp");
_Static_assert(offsetof(TrapFrame, ebx) == TRAP_FRAME_EBX, "trap frame ebx");
_Static_assert(offsetof(TrapFrame, edx) == TRAP_FRAME_EDX, "trap frame edx");
_Static_assert(offsetof(TrapFrame, ecx) == TRAP_FRAME_ECX, "trap frame ecx");
_Static_assert(offsetof(TrapFrame, eax) == TRAP_FRAME_EAX, "trap frame eax");
_Static_assert(offsetof(TrapFrame, vector) == TRAP_FRAME_VECTOR, "trap frame vector");
_Static_assert(offsetof(TrapFrame, error_code) == TRAP_FRAME_ERROR_CODE, "trap frame error code");
_Static_assert(offsetof(TrapFrame, eip) == TRAP_FRAME_EIP, "trap frame eip");
_Static_assert(offsetof(TrapFrame, cs) == TRAP_FRAME_CS, "trap frame cs");
_Static_assert(offsetof(TrapFrame, eflags) == TRAP_FRAME_EFLAGS, "trap frame eflags");
_Static_assert(offsetof(TrapFrame, user_esp) == TRAP_FRAME_USER_ESP, "trap frame user esp");
_Static_assert(offsetof(TrapFrame, user_ss) == TRAP_FRAME_USER_SS, "trap frame user ss");
_Static_assert(sizeof(TrapFrame) == TRAP_FRAME_SIZE, "trap frame size");

typedef struct
{
    TrapFrame frame;
    uint32_t v86_es;
    uint32_t v86_ds;
    uint32_t v86_fs;
    uint32_t v86_gs;
} TrapFrameV86;

_Static_assert(offsetof(TrapFrameV86, v86_es) == TRAP_FRAME_V86_ES, "v86 frame es");
_Static_assert(offsetof(TrapFrameV86, v86_ds) == TRAP_FRAME_V86_DS, "v86 frame ds");
_Static_assert(offsetof(TrapFrameV86, v86_fs) == TRAP_FRAME_V86_FS, "v86 frame fs");
_Static_assert(offsetof(TrapFrameV86, v86_gs) == TRAP_FRAME_V86_GS, "v86 frame gs");
_Static_assert(sizeof(TrapFrameV86) == TRAP_FRAME_V86_SIZE, "v86 frame size");

/** EFLAGS.DF, which the Win32 calling convention requires clear on every call. */
#define TRAP_FRAME_EFLAGS_DIRECTION 0x400U

/** EFLAGS.VM, set in a frame the CPU pushed on leaving virtual-8086 mode. */
#define TRAP_FRAME_EFLAGS_VM 0x20000U

/** The selector held in a pushed segment slot. */
#define TRAP_FRAME_SELECTOR(slot) ((slot) & 0xFFFFU)

/** @brief Whether the interrupted code ran in virtual-8086 mode */
static inline bool trap_frame_from_v86(const TrapFrame *frame)
{
    return (frame->eflags & TRAP_FRAME_EFLAGS_VM) != 0;
}

/**
 * @brief Whether the interrupted code ran outside the kernel
 *
 * CS's low bits say which ring ran, but not in virtual-8086 mode: there CS
 * holds a real-mode paragraph whose low bits are anything, while the code
 * always ran at CPL 3. Asking the selector alone would take a V86 fault for
 * the kernel's own, and a tick in V86 mode for a kernel tick.
 */
static inline bool trap_frame_from_user(const TrapFrame *frame)
{
    return trap_frame_from_v86(frame) || (TRAP_FRAME_SELECTOR(frame->cs) & 3U) != 0;
}

/** @brief How many bytes the CPU and the entry stub pushed for this frame */
static inline uint32_t trap_frame_size(const TrapFrame *frame)
{
    return trap_frame_from_v86(frame) ? TRAP_FRAME_V86_SIZE : TRAP_FRAME_SIZE;
}

/**
 * @brief The stack pointer the interrupted code had when it trapped
 *
 * An entry from ring 3 switched stacks and saved the old pointer in user_esp.
 * One from ring 0 switched nothing and pushed no ESP or SS, so the interrupted
 * stack carries on right where the CPU's own three words end, which is where
 * the user_esp slot would be.
 */
static inline uint32_t trap_frame_interrupted_esp(const TrapFrame *frame)
{
    if (trap_frame_from_user(frame)) {
        return frame->user_esp;
    }

    return (uint32_t) (uintptr_t) &frame->user_esp;
}

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _TRAP_FRAME_H_ */
