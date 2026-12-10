/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_DOS_H_
#define _VMHOST_DOS_H_

/*
 * DOS, as the VM host gives it to a real-mode program (ADR-273): the low
 * megabyte laid out as Windows 95 lays a DOS box's (Q101DOSV), and a .COM
 * or MZ program loaded into it. Pure: guest memory only through the CPU
 * interface, no Windows call, no C runtime.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where Windows 95's DOS box had them (Q101DOSV; PROVISIONAL, one sample). */
#define DOS_ENVIRONMENT_SEGMENT 0x1001U
#define DOS_PARENT_PSP 0x0A72U
#define DOS_MEMORY_TOP 0xA000U

/* Where the host's own stubs are: vector n's default is DOS_STUB_SEGMENT:2n. */
#define DOS_STUB_SEGMENT 0xF000U

typedef enum
{
    DosLoadOk,
    /* A .COM past FF00h bytes, or an MZ wanting more than there is. */
    DosLoadTooBig,
    /* An MZ header that does not describe its file. */
    DosLoadBadHeader,
    /* Guest memory that could not be written. */
    DosLoadNoMemory
} dos_load_error_t;

/* A program as its host has it. */
typedef struct
{
    const uint8_t *image;
    uint32_t image_size;
    bool mz;
    /* Its tail, leading space kept, at most COMMAND_TAIL_MAX characters. */
    const char *tail;
    /* "NAME=value" strings, each with its NUL, ended by an empty one. */
    const char *environment;
    /* Its path, as its environment's end names it. */
    const char *path;
} DosProgram;

/* Where a program was put, and its first registers. */
typedef struct
{
    uint16_t psp;
    GuestRegs regs;
} DosLoaded;

/* The system behind DOS: what the host does for it. */
typedef struct
{
    /* Write to DOS's handle 1 or 2; false, and nothing written, when it cannot. */
    bool (*write)(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out);
    /* Say once that DOS's @p name is not built, as our DLLs' stubs do (ADR-251). */
    void (*stub)(void *context, const char *name);
} DosOs;

/* A DOS program's state, which DOS's callouts keep: a VM's callouts_context. */
typedef struct
{
    const DosOs *os;
    void *os_context;
    uint16_t psp;
    bool ended;
    uint8_t exit_code;
    /* A fault no handler took: the host ends the program with it. */
    bool faulted;
    uint32_t fault_vector;
    /* What has been said not built, a bit each: INT 21h's functions, other vectors, ports. */
    uint32_t said_functions[256 / 32];
    uint32_t said_vectors[256 / 32];
    uint32_t said_ports[65536 / 32];
} Dos;

/* What serves a DOS program's events: INT 20h and 21h, its own handlers, the stubs. */
extern const CpuCallouts dos_callouts;

/**
 * @brief INT 21h with @p regs, the Dos its callouts context, whatever mode
 * the VM runs: a 16-bit Windows task's DOS3Call and raw INT 21h reach it too.
 */
cpu_next_t dos_int21(Vm *vm, GuestRegs *regs);

/**
 * @brief Make @p vm a DOS program's, whose PSP is at @p psp, served by @p os
 */
void dos_start(Vm *vm, Dos *dos, const DosOs *os, void *os_context, uint16_t psp);

/**
 * @brief Lay out the low megabyte and load @p program into it
 *
 * The vector table points at the host's stubs, the environment and the
 * PSP follow Windows 95's DOS box, and the program gets DOS's first
 * registers for its kind.
 */
dos_load_error_t dos_load(Vm *vm, const DosProgram *program, DosLoaded *loaded_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOS_H_ */
