/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_DECODE_H_
#define _VM86_DECODE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/** The longest instruction the processor takes, prefixes included. */
#define VM86_INSTRUCTION_MAX 15U

/** What a virtual-8086 general protection fault was raised by (ADR-270). */
typedef enum
{
    /* Anything else: the fault goes to the host as one. */
    Vm86OpOther,
    /*
     * INT n, which IOPL 0 refuses in virtual-8086 mode, or INT 3 or INTO,
     * which their gates' DPL 0 refuses.
     */
    Vm86OpInterrupt,
    Vm86OpHalt,
    /* IN, OUT, INS or OUTS of a port the TSS's map refuses, which is every one. */
    Vm86OpPort,
    /* What IOPL 0 refuses so that the monitor keeps the interrupt flag virtual. */
    Vm86OpCli,
    Vm86OpSti,
    Vm86OpPushf,
    Vm86OpPopf,
    Vm86OpIret
} vm86_op_t;

typedef struct
{
    vm86_op_t op;
    /* Its bytes, prefixes included. */
    uint32_t length;
    /* The interrupt's vector. */
    uint8_t vector;
    /* The port, when the instruction names it rather than taking DX's. */
    uint16_t port;
    bool port_in_dx;
    /* An operand-size prefix: PUSHFD, POPFD or IRETD. */
    bool operand32;
} Vm86Instruction;

/**
 * @brief Decode the instruction at CS:IP that raised a general protection fault
 *
 * @param bytes What is there, up to VM86_INSTRUCTION_MAX bytes
 * @param available How many of them could be read
 * @return false when the bytes end before the instruction does
 */
bool vm86_decode(const uint8_t *bytes, uint32_t available, Vm86Instruction *out);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_DECODE_H_ */
