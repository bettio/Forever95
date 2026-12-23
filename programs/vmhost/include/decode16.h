/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_DECODE16_H_
#define _VMHOST_DECODE16_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

/** The longest instruction the processor takes, prefixes included. */
#define DECODE16_INSTRUCTION_MAX 15U

/** The segment registers, numbered as the processor numbers them. */
typedef enum
{
    Decode16Es,
    Decode16Cs,
    Decode16Ss,
    Decode16Ds,
    Decode16Fs,
    Decode16Gs,
    Decode16NoSegment
} decode16_segment_t;

/** What an instruction is, beside the memory it reads and writes. */
typedef enum
{
    /* An ordinary instruction: its memory operands are all it touches. */
    Decode16Plain,
    /* INT n, INT 3, INTO or INT1. */
    Decode16Interrupt,
    Decode16Halt,
    /* IN, OUT, INS or OUTS. */
    Decode16Port,
    Decode16Cli,
    Decode16Sti,
    Decode16Pushf,
    Decode16Popf,
    Decode16Iret,
    /* Any other that goes through the stack: PUSH, POP, CALL, RET, ENTER, LEAVE, PUSHA, POPA. */
    Decode16Stack,
    /* A far transfer, or a near one through memory: what it loads into CS and IP is data. */
    Decode16Transfer,
    /* A load of a segment register other than CS: MOV, POP, LDS and its kin. */
    Decode16Load,
    /* A string instruction past the ports: MOVS, CMPS, STOS, LODS, SCAS. */
    Decode16String,
    /* CLTS, INVD, WBINVD, or a MOV to or from a control, debug or test register. */
    Decode16Control
} decode16_kind_t;

/** Memory an instruction reaches: through which segment, where, how much, and how. */
typedef struct
{
    decode16_segment_t segment;
    /* The effective offset, wrapped as its address size wraps it. */
    uint32_t offset;
    uint32_t size;
    bool read;
    bool write;
} Decode16Operand;

typedef struct
{
    decode16_kind_t kind;
    /* Its bytes, prefixes included; the prefixes are its first prefix_bytes. */
    uint32_t length;
    uint32_t prefix_bytes;
    bool operand32;
    bool address32;
    /* The segment override, or Decode16NoSegment. */
    decode16_segment_t override;
    /* A REP, REPE or REPNE before a string or port instruction. */
    bool repeat;
    /* An interrupt's vector. */
    uint8_t vector;
    /* A port's number, when the instruction names it rather than taking DX's. */
    uint16_t port;
    bool port_in_dx;
    /* The register a load fills: for a transfer, Decode16Cs when it is far. */
    decode16_segment_t loads;
    /* Its memory operands: a string instruction's source first. */
    uint32_t operand_count;
    Decode16Operand operands[2];
} Decode16Instruction;

/**
 * @brief Decode the protected-mode instruction at CS:IP that faulted, in a
 * code segment that is Big or not
 *
 * The memory operands' offsets are computed from @p regs, which hold the
 * registers as the instruction found them.
 *
 * @param bytes What is there, up to DECODE16_INSTRUCTION_MAX bytes
 * @param available How many of them could be read
 * @return false when the bytes end before the instruction does, or it is
 *         none the decoder knows: an invalid opcode, or one past the 486
 */
bool decode_instruction(const uint8_t *bytes, uint32_t available, bool big, const GuestRegs *regs,
                        Decode16Instruction *out);

/** @brief decode_instruction() in a 16-bit code segment. */
bool decode16(const uint8_t *bytes, uint32_t available, const GuestRegs *regs,
              Decode16Instruction *out);

/** @brief decode_instruction() of what is at @p regs' CS:(E)IP in @p vm's memory. */
bool decode_at(Vm *vm, const GuestRegs *regs, Decode16Instruction *out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DECODE16_H_ */
