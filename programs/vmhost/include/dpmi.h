/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI 0.90 host of Windows 95's DOS box (ADR-337): a real-mode program
 * that calls the entry INT 2Fh 1687h names goes on in protected mode, a
 * 16-bit or a 32-bit client, with INT 31h to ask for the rest. Portable C
 * over the CPU interface; DOSHOST only.
 *
 * The machine (machine.c) offers the host every event of the guest's first:
 * what is not a client's it leaves to real mode, and it does nothing at all
 * while there is no client.
 */

#ifndef _VMHOST_DPMI_H_
#define _VMHOST_DPMI_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"
#include "dos_memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the host asks of its own host. */
typedef struct
{
    /* @p size zeroed bytes the guest cannot reach, or NULL; and back. */
    void *(*take)(void *context, uint32_t size);
    void (*give)(void *context, void *memory);
    /*
     * The linear address at which the guest has a device's memory that is at
     * physical @p address, past the megabyte, or 0. NULL for no such device.
     */
    uint32_t (*device)(void *context, uint32_t address);
} DpmiOs;

/* The limit of a program whose settings give none. */
#define DPMI_NO_LIMIT 0xFFFFFFFFU

/* The memory past the megabyte, in kilobytes: the machine's, and the most the clients may have. */
typedef struct
{
    uint32_t machine;
    uint32_t limit;
} DpmiAmounts;

typedef struct DpmiClient DpmiClient;
typedef struct DpmiLevel DpmiLevel;
typedef struct DpmiCallback DpmiCallback;

/* A zeroed one but for what dpmi_start sets is a host with no client yet. */
typedef struct
{
    const DpmiOs *os;
    void *os_context;
    Dos *dos;
    DosMemory *memory;
    DpmiAmounts amounts;
    /*
     * The client whose code runs, and the newest: the same one, but while an
     * outer client's callback serves its child, which runs for the outer.
     */
    DpmiClient *client;
    DpmiClient *newest;
    /* What is to go on when the code running now returns to the host, the newest first. */
    DpmiLevel *level;
    DpmiLevel *spare;
    /* Every client's, by their numbers. */
    DpmiCallback *callbacks;
    /* How many selectors the table covers, and the lowest that may be free. */
    uint32_t covered;
    uint32_t free_from;
    /* INT 31h's functions said not built, a bit each. */
    uint32_t said[256 / 32];
} Dpmi;

/**
 * @brief A host for @p dos's programs, whose memory below 640 KB is
 *        @p memory's to give and past the megabyte @p amounts; its code is
 *        not yet in the guest's memory (dpmi_lay)
 */
void dpmi_start(Dpmi *dpmi, const DpmiOs *os, void *os_context, Dos *dos, DosMemory *memory,
                const DpmiAmounts *amounts);

/** @brief The host's code written into the ROM's segment; false when it could not be */
bool dpmi_lay(Vm *vm);

/** @brief INT 2Fh with @p regs in real mode: true for 1687h, which names the entry, and 1686h */
bool dpmi_found(const Vm *vm, GuestRegs *regs);

/**
 * @brief An event of the guest's: true when it was the host's to serve, and
 *        served, with what is next in @p next_out
 */
bool dpmi_interrupt(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs, cpu_next_t *next_out);
bool dpmi_halt(Dpmi *dpmi, Vm *vm, GuestRegs *regs, cpu_next_t *next_out);
bool dpmi_fault(Dpmi *dpmi, Vm *vm, const CpuEvent *event, GuestRegs *regs, cpu_next_t *next_out);

/**
 * @brief Interrupt @p vector of the machine's own entered from protected mode
 *
 * @return false when it is real mode's to enter as if there were no host
 */
bool dpmi_deliver(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint8_t vector);

/**
 * @brief The real-mode code at @p segment : @p offset entered from protected
 *        mode as the handler of an interrupt the machine makes, the code that
 *        runs now to go on as it was
 */
bool dpmi_enter_real(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t segment, uint16_t offset);

/** @brief The ROM's selector in the running client, whose stubs its calls may come through; or 0 */
uint16_t dpmi_stub_selector(const Dpmi *dpmi);

/** @brief The program at @p psp ends: its clients end, and @p vm is in real mode */
void dpmi_program_ends(Dpmi *dpmi, Vm *vm, uint16_t psp);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DPMI_H_ */
