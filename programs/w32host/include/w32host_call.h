/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _W32HOST_CALL_H_
#define _W32HOST_CALL_H_

/*
 * What W32HOST and the one kernel that has it know of each other (ADR-960,
 * ADR-961). W32HOST is an emulator in a Win32 program's own process: it runs
 * the program's code, which stays where a PC has it, and the kernel deals with
 * it wherever it would deal with the processor.
 *
 * Both sides hand over a block. In it are the program's registers, which the
 * kernel gives where a thread or a call into the program begins, and
 * W32HOST when the program calls the kernel or faults.
 */

/*
 * Its image, and from W32HOST_AREAS on an area for each thread, by the number
 * of the thread's kernel stack. A program has nothing at these addresses on
 * any machine: they are past its own 2 GB and past the files it can map.
 */
#define W32HOST_BASE 0xA0000000
#define W32HOST_AREAS 0xA0400000
#define W32HOST_AREA_SIZE 0x00010000
#define W32HOST_END 0xA0800000

/*
 * Within an area: a page that is not there, the stack with the thread's block at
 * its top, and memory for all else that a thread has.
 */
#define W32HOST_STACK_AT 0x00001000
#define W32HOST_BLOCK_AT 0x00004F50
#define W32HOST_OWN_AT 0x00005000
#define W32HOST_OWN_END 0x00009000

/*
 * The two calls that it makes, through the program's own gate, the number in
 * EAX and what goes with it in ECX. Any other kernel refuses them, and so does
 * this one from a program.
 *
 * STOPPED: the program has stopped, where and why is in the block. This does not
 * return. When the program can go on, or is called in the middle of a call of
 * its own, W32HOST begins anew from what is in the block then: nothing that it
 * has on its stack outlives a stop.
 * PAGE: what the program may do with the page at the address in ECX, asked where
 * the processor has refused it something; EAX comes back as one of W32HOST_PAGE_*.
 */
#define W32HOST_CALL_STOPPED 0xF950
#define W32HOST_CALL_PAGE 0xF951

#define W32HOST_PAGE_NONE 0
#define W32HOST_PAGE_READ 1
#define W32HOST_PAGE_WRITE 2

/* A block's vector: a call of the kernel, or else the processor's number of a fault. */
#define W32HOST_VECTOR_CALL 0x30

/* What the kernel says beside the registers. The x87's state in the block is to be taken. */
#define W32HOST_TOLD_X87 0x1
/*
 * The registers in the block are old. The processor refused the engine what it
 * did at the block's address, where it is with the program's rights, for the
 * reason in the block's error code. That instruction of the program's is to
 * begin again.
 */
#define W32HOST_TOLD_LEFT 0x2

#ifndef __ASSEMBLER__

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The registers come first, as a VM host's block has them (kernel/arch/i386/vm86/block.h). */
typedef struct
{
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t esi;
    uint32_t edi;
    uint32_t ebp;
    uint32_t esp;
    uint32_t eip;
    uint32_t eflags;
    uint16_t cs;
    uint16_t ss;
    uint16_t ds;
    uint16_t es;
    uint16_t fs;
    uint16_t gs;
    uint32_t vector;
    uint32_t error;
    uint32_t address;
    /* W32HOST_TOLD_*. */
    uint32_t told;
    /* As FNSAVE stores it: the thread's at a fault, and where the kernel says so. */
    uint8_t x87[108];
} W32HostBlock;

_Static_assert(offsetof(W32HostBlock, vector) == 52, "the registers are 52 bytes");
_Static_assert(sizeof(W32HostBlock) == 176, "a block has no holes");

/* At W32HOST_OWN_AT of an area, written by the kernel: where FS reaches, and how far. */
typedef struct
{
    uint32_t thread_block;
    uint32_t thread_block_size;
} W32HostThread;

/*
 * At the image's start: the offsets of its first instruction, of the first
 * page that it writes to, and of its end, which can lie past what the image's
 * file holds.
 */
typedef struct
{
    uint32_t entry;
    uint32_t data;
    uint32_t end;
} W32HostImage;

#ifdef __cplusplus
}
#endif

#endif /* __ASSEMBLER__ */

#endif /* _W32HOST_CALL_H_ */
