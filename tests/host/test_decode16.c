/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The instruction a fault in 16-bit code stopped at (ADR-293): its length and
 * prefixes, and the memory it reaches through which segment, at which offset,
 * how much and how, for W3's faults and the forms around them: 16-bit and
 * 32-bit addresses, the segment a base register implies, string and x87
 * instructions, loads of segment registers, transfers; and what it refuses.
 */

#include <string.h>

#include "host_test.h"

#include "decode16.h"
#include "segments.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static CpuSegments segments;

static GuestRegs regs_set(void)
{
    GuestRegs regs = {0};

    regs.eax = 0xFFF7;
    regs.ebx = 0x1234;
    regs.esi = 0x0010;
    regs.edi = 0x0020;
    regs.ebp = 0xFFF0;

    return regs;
}

static bool decoded(const uint8_t *bytes, uint32_t available, Decode16Instruction *out)
{
    GuestRegs regs = regs_set();

    return decode16(bytes, available, &regs, out);
}

/* Whether its one memory operand is as given. */
static bool operand_is(const Decode16Instruction *got, decode16_segment_t segment, uint32_t offset,
                       uint32_t size, bool read, bool write)
{
    const Decode16Operand *operand = &got->operands[0];

    return got->operand_count == 1 && operand->segment == segment && operand->offset == offset &&
           operand->size == size && operand->read == read && operand->write == write;
}

static void faults_measured(void)
{
    static const uint8_t cs_write[] = {0x2E, 0x88, 0x07};
    static const uint8_t null_es[] = {0x26, 0x88, 0x05};
    static const uint8_t load_es[] = {0x8E, 0xC0};
    static const uint8_t ud2[] = {0x0F, 0x0B};
    static const uint8_t div_reg[] = {0xF7, 0xF3};
    static const uint8_t div_memory[] = {0xF7, 0x72, 0x04};
    Decode16Instruction got;

    host_expect("a write through CS: its override, BX's offset, a byte written",
                decoded(cs_write, sizeof(cs_write), &got) && got.length == 3 &&
                    got.prefix_bytes == 1 && got.override == Decode16Cs &&
                    operand_is(&got, Decode16Cs, 0x1234, 1, false, true));
    host_expect("a write through ES at DI", decoded(null_es, sizeof(null_es), &got) &&
                                                got.length == 3 &&
                                                operand_is(&got, Decode16Es, 0x20, 1, false, true));
    host_expect("MOV ES, AX loads ES and touches no memory",
                decoded(load_es, sizeof(load_es), &got) && got.length == 2 &&
                    got.kind == Decode16Load && got.loads == Decode16Es && got.operand_count == 0);
    host_expect("UD2 is not known", !decoded(ud2, sizeof(ud2), &got));
    host_expect("DIV BX: two bytes, no memory", decoded(div_reg, sizeof(div_reg), &got) &&
                                                    got.length == 2 && got.operand_count == 0);
    host_expect("DIV [BP+SI+4] reads a word through SS, wrapped at 64K",
                decoded(div_memory, sizeof(div_memory), &got) && got.length == 3 &&
                    operand_is(&got, Decode16Ss, (0xFFF0U + 0x10U + 4U) & 0xFFFFU, 2, true, false));
}

static void addresses(void)
{
    static const uint8_t sib[] = {0x66, 0x67, 0x8B, 0x44, 0xB3, 0x10};
    static const uint8_t ebp_base[] = {0x67, 0x8B, 0x45, 0x08};
    static const uint8_t absolute[] = {0x8B, 0x1E, 0x78, 0x56};
    static const uint8_t moffs[] = {0xA1, 0x78, 0x56};
    static const uint8_t moffs32[] = {0x67, 0xA2, 0x78, 0x56, 0x00, 0x00};
    static const uint8_t immediate[] = {0xC7, 0x87, 0x00, 0x01, 0x34, 0x12};
    static const uint8_t last_override[] = {0x2E, 0x26, 0x88, 0x07};
    static const uint8_t xlat[] = {0x2E, 0xD7};
    Decode16Instruction got;

    host_expect("67h: a SIB's base and scaled index, 66h's dword",
                decoded(sib, sizeof(sib), &got) && got.length == 6 && got.operand32 &&
                    got.address32 &&
                    operand_is(&got, Decode16Ds, 0x1234 + 0x40 + 0x10, 4, true, false));
    host_expect("67h: EBP's base goes through SS",
                decoded(ebp_base, sizeof(ebp_base), &got) && got.length == 4 &&
                    operand_is(&got, Decode16Ss, 0xFFF0 + 8, 2, true, false));
    host_expect("a 16-bit absolute address goes through DS",
                decoded(absolute, sizeof(absolute), &got) && got.length == 4 &&
                    operand_is(&got, Decode16Ds, 0x5678, 2, true, false));
    host_expect("MOV AX, [moffs]", decoded(moffs, sizeof(moffs), &got) && got.length == 3 &&
                                       operand_is(&got, Decode16Ds, 0x5678, 2, true, false));
    host_expect("67h's moffs is 4 bytes", decoded(moffs32, sizeof(moffs32), &got) &&
                                              got.length == 6 &&
                                              operand_is(&got, Decode16Ds, 0x5678, 1, false, true));
    host_expect("MOV [BX+100h], 1234h: displacement and immediate",
                decoded(immediate, sizeof(immediate), &got) && got.length == 6 &&
                    operand_is(&got, Decode16Ds, 0x1334, 2, false, true));
    host_expect("the last override wins", decoded(last_override, sizeof(last_override), &got) &&
                                              got.prefix_bytes == 2 &&
                                              operand_is(&got, Decode16Es, 0x1234, 1, false, true));
    host_expect("XLAT reads BX plus AL",
                decoded(xlat, sizeof(xlat), &got) && got.length == 2 &&
                    operand_is(&got, Decode16Cs, 0x1234 + 0xF7, 1, true, false));
}

/* What only the processor's most privileged code may do, and no memory with it. */
static void control(void)
{
    static const uint8_t opcodes[] = {0x06, 0x08, 0x09, 0x20, 0x21, 0x22, 0x23, 0x24, 0x26};
    static const uint8_t cpuid[] = {0x0F, 0xA2};
    Decode16Instruction got;

    for (uint32_t i = 0; i < sizeof(opcodes); i++) {
        const uint8_t bytes[] = {0x66, 0x0F, opcodes[i], 0xC0};

        host_expect("one of the processor's control", decoded(bytes, sizeof(bytes), &got) &&
                                                          got.kind == Decode16Control &&
                                                          got.operand_count == 0);
        host_expect_u32("a MOV has a register's byte", got.length, opcodes[i] < 0x20 ? 3 : 4);
    }
    host_expect("CPUID is anyone's",
                decoded(cpuid, sizeof(cpuid), &got) && got.kind == Decode16Plain);
}

static void kinds(void)
{
    static const uint8_t movsw[] = {0xF3, 0xA5};
    static const uint8_t stosb[] = {0xAA};
    static const uint8_t int21[] = {0xCD, 0x21};
    static const uint8_t out_dx[] = {0xF3, 0x6F};
    static const uint8_t in_imm[] = {0xE4, 0x60};
    static const uint8_t fnstsw[] = {0xDD, 0x3F};
    static const uint8_t fld[] = {0xDD, 0x46, 0xF8};
    static const uint8_t fnsave32[] = {0x66, 0xDD, 0x37};
    static const uint8_t call_far[] = {0xFF, 0x1F};
    static const uint8_t jmp_near[] = {0xFF, 0xE3};
    static const uint8_t les[] = {0xC4, 0x1C};
    static const uint8_t lss_register[] = {0x0F, 0xB2, 0xC0};
    static const uint8_t enter[] = {0xC8, 0x08, 0x00, 0x00};
    static const uint8_t pop_ds[] = {0x1F};
    static const uint8_t retf[] = {0xCA, 0x04, 0x00};
    static const uint8_t test_imm[] = {0xF6, 0x07, 0x01};
    static const uint8_t cmp[] = {0x39, 0x07};
    static const uint8_t setcc[] = {0x0F, 0x94, 0x07};
    static const uint8_t lea[] = {0x8D, 0x47, 0x02};
    Decode16Instruction got;

    host_expect("REP MOVSW: DS:SI read, ES:DI written",
                decoded(movsw, sizeof(movsw), &got) && got.kind == Decode16String && got.repeat &&
                    got.operand_count == 2 && got.operands[0].segment == Decode16Ds &&
                    got.operands[0].offset == 0x10 && got.operands[0].read &&
                    got.operands[1].segment == Decode16Es && got.operands[1].offset == 0x20 &&
                    got.operands[1].write);
    host_expect("STOSB writes ES:DI only", decoded(stosb, sizeof(stosb), &got) &&
                                               operand_is(&got, Decode16Es, 0x20, 1, false, true));
    host_expect("INT 21h", decoded(int21, sizeof(int21), &got) && got.kind == Decode16Interrupt &&
                               got.vector == 0x21 && got.length == 2);
    host_expect("REP OUTSW takes DX's port", decoded(out_dx, sizeof(out_dx), &got) &&
                                                 got.kind == Decode16Port && got.port_in_dx &&
                                                 got.length == 2);
    host_expect("IN AL, 60h names its port", decoded(in_imm, sizeof(in_imm), &got) &&
                                                 got.kind == Decode16Port && got.port == 0x60 &&
                                                 !got.port_in_dx);
    host_expect("FNSTSW [BX] stores a word",
                decoded(fnstsw, sizeof(fnstsw), &got) &&
                    operand_is(&got, Decode16Ds, 0x1234, 2, false, true));
    host_expect("FLD QWORD [BP-8] through SS",
                decoded(fld, sizeof(fld), &got) && got.length == 3 &&
                    operand_is(&got, Decode16Ss, 0xFFE8, 8, true, false));
    host_expect("66h FNSAVE stores 108 bytes",
                decoded(fnsave32, sizeof(fnsave32), &got) &&
                    operand_is(&got, Decode16Ds, 0x1234, 108, false, true));
    host_expect("CALL FAR [BX]: a transfer loading CS from a pointer",
                decoded(call_far, sizeof(call_far), &got) && got.kind == Decode16Transfer &&
                    got.loads == Decode16Cs &&
                    operand_is(&got, Decode16Ds, 0x1234, 4, true, false));
    host_expect("JMP BX: a near transfer through no memory",
                decoded(jmp_near, sizeof(jmp_near), &got) && got.kind == Decode16Transfer &&
                    got.loads == Decode16NoSegment && got.operand_count == 0);
    host_expect("LES BX, [SI] loads ES from a far pointer",
                decoded(les, sizeof(les), &got) && got.kind == Decode16Load &&
                    got.loads == Decode16Es && operand_is(&got, Decode16Ds, 0x10, 4, true, false));
    host_expect("LSS from a register is not known",
                !decoded(lss_register, sizeof(lss_register), &got));
    host_expect("ENTER: a stack instruction of 4 bytes", decoded(enter, sizeof(enter), &got) &&
                                                             got.kind == Decode16Stack &&
                                                             got.length == 4);
    host_expect("POP DS loads DS", decoded(pop_ds, sizeof(pop_ds), &got) &&
                                       got.kind == Decode16Load && got.loads == Decode16Ds);
    host_expect("RETF 4: a far transfer", decoded(retf, sizeof(retf), &got) &&
                                              got.kind == Decode16Transfer &&
                                              got.loads == Decode16Cs && got.length == 3);
    host_expect("TEST BYTE [BX], 1 reads",
                decoded(test_imm, sizeof(test_imm), &got) && got.length == 3 &&
                    operand_is(&got, Decode16Ds, 0x1234, 1, true, false));
    host_expect("CMP [BX], AX only reads",
                decoded(cmp, sizeof(cmp), &got) &&
                    operand_is(&got, Decode16Ds, 0x1234, 2, true, false));
    host_expect("SETE [BX] writes a byte",
                decoded(setcc, sizeof(setcc), &got) &&
                    operand_is(&got, Decode16Ds, 0x1234, 1, false, true));
    host_expect("LEA touches no memory",
                decoded(lea, sizeof(lea), &got) && got.length == 3 && got.operand_count == 0);
}

static void refusals(void)
{
    static const uint8_t truncated[] = {0x8B, 0x87};
    static const uint8_t long_prefixes[16] = {0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
                                              0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x90};
    static const uint8_t mov_cs[] = {0x8E, 0xC8};
    static const uint8_t fe_call[] = {0xFE, 0x17};
    Decode16Instruction got;

    host_expect("bytes ending before the displacement",
                !decoded(truncated, sizeof(truncated), &got));
    host_expect("past 15 bytes", !decoded(long_prefixes, sizeof(long_prefixes), &got));
    host_expect("MOV CS, AX is not known", !decoded(mov_cs, sizeof(mov_cs), &got));
    host_expect("FE /2 is not known", !decoded(fe_call, sizeof(fe_call), &got));
}

/* A Big code segment (ADR-336): 32 bits without a prefix, 16 with one. */
static void big_code(void)
{
    static const uint8_t load[] = {0xA1, 0x78, 0x56, 0x34, 0x12};
    static const uint8_t word[] = {0x66, 0xC7, 0x43, 0x08, 0x34, 0x12};
    static const uint8_t short_address[] = {0x67, 0x8B, 0x07};
    static const uint8_t call_far[] = {0x9A, 0x78, 0x56, 0x34, 0x12, 0x0F, 0x01};
    static const uint8_t outs[] = {0xF3, 0x6E};
    static const uint8_t push[] = {0x68, 0x78, 0x56, 0x34, 0x12};
    GuestRegs regs = regs_set();
    Decode16Instruction got;

    regs.ebx = 0x00451234U;
    host_expect("MOV EAX, [moffs32]",
                decode_instruction(load, sizeof(load), true, &regs, &got) && got.length == 5 &&
                    got.operand32 && got.address32 &&
                    operand_is(&got, Decode16Ds, 0x12345678U, 4, true, false));
    host_expect("66h: a word at EBX, its immediate two bytes",
                decode_instruction(word, sizeof(word), true, &regs, &got) && got.length == 6 &&
                    !got.operand32 && operand_is(&got, Decode16Ds, 0x0045123CU, 2, false, true));
    host_expect("67h: a doubleword at BX",
                decode_instruction(short_address, sizeof(short_address), true, &regs, &got) &&
                    got.length == 3 && !got.address32 &&
                    operand_is(&got, Decode16Ds, 0x1234U, 4, true, false));
    host_expect("a far call's six bytes",
                decode_instruction(call_far, sizeof(call_far), true, &regs, &got) &&
                    got.length == 7 && got.kind == Decode16Transfer);
    host_expect("REP OUTSB", decode_instruction(outs, sizeof(outs), true, &regs, &got) &&
                                 got.length == 2 && got.kind == Decode16Port && got.repeat &&
                                 got.port_in_dx);
    host_expect("PUSH imm32", decode_instruction(push, sizeof(push), true, &regs, &got) &&
                                  got.length == 5 && got.kind == Decode16Stack);
    host_expect("the same bytes in 16-bit code are shorter",
                decode_instruction(push, sizeof(push), false, &regs, &got) && got.length == 3);
}

/* The bytes are read where CS:(E)IP is, IP a word in a 16-bit segment, and as its Big bit says. */
static void at_the_registers(void)
{
    static const uint8_t code[] = {0xA1, 0x78, 0x56, 0x34, 0x12};
    CpuDescriptor descriptor = cpu_descriptor(VMHOST_FAKE_ARENA_BASE, 0x1FFFFU, CpuSegmentCode32);
    GuestRegs regs = regs_set();
    Decode16Instruction got;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    regs.cs = 0x1000;
    regs.eip = 0xFFFE;
    memcpy(&fake.memory[0x1FFFE], code, 2);
    memcpy(&fake.memory[0x10000], &code[2], 3);
    host_expect("past a segment's end, from its start",
                decode_at(&vm, &regs, &got) && got.length == 3 &&
                    operand_is(&got, Decode16Ds, 0x5678, 2, true, false));

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    regs.cs = 0;
    host_expect("a selector", cpu_selectors_alloc(&vm, 1, &regs.cs) &&
                                  cpu_segments_set(&vm, regs.cs, 1, &descriptor));
    memcpy(&fake.arena[0xFFFE], code, sizeof(code));
    host_expect("in a Big one, on past 64 KiB and by 32 bits",
                decode_at(&vm, &regs, &got) && got.length == 5 &&
                    operand_is(&got, Decode16Ds, 0x12345678U, 4, true, false));
}

void test_decode16(void)
{
    faults_measured();
    addresses();
    control();
    kinds();
    refusals();
    big_code();
    at_the_registers();
}
