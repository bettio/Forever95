/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that does one thing ring 3 forbids, chosen by FAULT at build time:
 * reads page 0, writes its own read-only data, KERNEL32's thunks or the page
 * that says who runs, reads the kernel's image, its direct map of RAM or a
 * kernel stack, or runs cli, out or int3. Each has to fault, end this program
 * and nothing else (ADR-058). The accesses are written in assembly, so the
 * compiler can neither drop them nor turn them into a trap of its own.
 *
 * ExitProcess is imported so that surviving is visible: the kernel would see
 * the program exit instead of fault.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define FAULT_NULL_READ 1
#define FAULT_RDATA_WRITE 2
#define FAULT_THUNK_WRITE 3
#define FAULT_KERNEL_READ 4
#define FAULT_PHYSMAP_READ 5
#define FAULT_KERNEL_STACK_READ 6
#define FAULT_CLI 7
#define FAULT_OUT 8
#define FAULT_BREAKPOINT 9
#define FAULT_RUNNING_WRITE 10

static const unsigned long read_only_word = 0x52444154UL;

static void read_at(unsigned long address)
{
    __asm__ __volatile__("movl (%0), %%eax" : : "r"(address) : "eax", "memory");
}

static void write_at(unsigned long address)
{
    __asm__ __volatile__("movl $0, (%0)" : : "r"(address) : "memory");
}

void mainCRTStartup(void)
{
#if FAULT == FAULT_NULL_READ
    read_at(0);
#elif FAULT == FAULT_RDATA_WRITE
    write_at((unsigned long) &read_only_word);
#elif FAULT == FAULT_THUNK_WRITE
    write_at(0xBFF70000UL);
#elif FAULT == FAULT_RUNNING_WRITE
    write_at(0xBFF7F000UL);
#elif FAULT == FAULT_KERNEL_READ
    read_at(0x00100000UL);
#elif FAULT == FAULT_PHYSMAP_READ
    read_at(0xC0000000UL);
#elif FAULT == FAULT_KERNEL_STACK_READ
    read_at(0xE0001000UL);
#elif FAULT == FAULT_CLI
    __asm__ __volatile__("cli");
#elif FAULT == FAULT_OUT
    __asm__ __volatile__("outb %%al, $0x80" : : "a"(0));
#elif FAULT == FAULT_BREAKPOINT
    __asm__ __volatile__("int3");
#else
#error FAULT names nothing
#endif

    ExitProcess(0);
}
