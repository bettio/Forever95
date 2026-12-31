/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The instruction a fault in protected-mode code stopped at (ADR-293): its
 * length, its prefixes, and the memory it reaches, through which segment and
 * at which offset, read or written, so that whoever serves the fault can tell
 * what the program wanted, do it for the program, or pass over it. In a 16-bit
 * code segment 66h and 67h make an operand or an address 32-bit, and in a Big
 * one, a 32-bit DPMI client's, 16-bit (ADR-336). The 486's instructions are
 * known; anything later, and every invalid opcode, is not.
 */

#include "decode16.h"

#define WORD_MASK 0xFFFFU

#define PREFIX_ES 0x26U
#define PREFIX_CS 0x2EU
#define PREFIX_SS 0x36U
#define PREFIX_DS 0x3EU
#define PREFIX_FS 0x64U
#define PREFIX_GS 0x65U
#define PREFIX_OPERAND 0x66U
#define PREFIX_ADDRESS 0x67U
#define PREFIX_LOCK 0xF0U
#define PREFIX_REPNE 0xF2U
#define PREFIX_REP 0xF3U

/* How an instruction uses its ModRM operand when it is memory. */
typedef enum
{
    /* LEA's: an address, no access. */
    AccessNone,
    AccessRead,
    AccessWrite,
    AccessReadWrite
} access_t;

typedef struct
{
    const uint8_t *bytes;
    uint32_t available;
    uint32_t at;
    /* The code segment's Big bit: what operands and addresses are without a prefix. */
    bool big;
    const GuestRegs *regs;
    Decode16Instruction *out;
} Reader;

static bool take(Reader *reader, uint8_t *byte)
{
    if (reader->at >= reader->available || reader->at >= DECODE16_INSTRUCTION_MAX) {
        return false;
    }
    *byte = reader->bytes[reader->at++];

    return true;
}

/* @p count bytes of immediate or displacement, four at most, little-endian. */
static bool take_value(Reader *reader, uint32_t count, uint32_t *value)
{
    uint32_t result = 0;

    for (uint32_t i = 0; i < count; i++) {
        uint8_t byte;

        if (!take(reader, &byte)) {
            return false;
        }
        result |= (uint32_t) byte << (8U * i);
    }
    *value = result;

    return true;
}

/* @p count bytes that name no memory: an immediate, or a far pointer, six bytes in 32-bit code. */
static bool skip(Reader *reader, uint32_t count)
{
    uint8_t ignored;

    for (uint32_t i = 0; i < count; i++) {
        if (!take(reader, &ignored)) {
            return false;
        }
    }

    return true;
}

/* The next byte's ModRM fields, not taken: its reg field, and whether it names memory. */
static bool peek(const Reader *reader, uint8_t *reg, bool *memory)
{
    if (reader->at >= reader->available || reader->at >= DECODE16_INSTRUCTION_MAX) {
        return false;
    }
    *reg = (reader->bytes[reader->at] >> 3) & 7U;
    *memory = (reader->bytes[reader->at] >> 6) != 3;

    return true;
}

/* An operand of the operand size: 2 bytes or 4. */
static uint32_t size_v(const Reader *reader)
{
    return reader->out->operand32 ? 4U : 2U;
}

static void add_operand(Reader *reader, decode16_segment_t segment, uint32_t offset, uint32_t size,
                        access_t access)
{
    Decode16Instruction *out = reader->out;
    Decode16Operand *operand = &out->operands[out->operand_count++];

    operand->segment = segment;
    operand->offset = out->address32 ? offset : offset & WORD_MASK;
    operand->size = size;
    operand->read = access == AccessRead || access == AccessReadWrite;
    operand->write = access == AccessWrite || access == AccessReadWrite;
}

/* The segment an operand goes through: its override, else @p fallback. */
static decode16_segment_t segment_of(const Reader *reader, decode16_segment_t fallback)
{
    return reader->out->override != Decode16NoSegment ? reader->out->override : fallback;
}

static uint32_t register32(const GuestRegs *regs, uint32_t number)
{
    const uint32_t values[8] = {regs->eax, regs->ecx, regs->edx, regs->ebx,
                                regs->esp, regs->ebp, regs->esi, regs->edi};

    return values[number & 7U];
}

/* A 16-bit ModRM memory operand's offset: BX, BP, SI and DI in their eight sums. */
static bool address16(Reader *reader, uint8_t mod, uint8_t rm, uint32_t *offset,
                      decode16_segment_t *segment)
{
    const GuestRegs *regs = reader->regs;
    const uint32_t bx = regs->ebx & WORD_MASK;
    const uint32_t bp = regs->ebp & WORD_MASK;
    const uint32_t si = regs->esi & WORD_MASK;
    const uint32_t di = regs->edi & WORD_MASK;
    const uint32_t bases[8] = {bx + si, bx + di, bp + si, bp + di, si, di, bp, bx};
    uint32_t displacement = 0;

    *segment = rm == 2 || rm == 3 || (rm == 6 && mod != 0) ? Decode16Ss : Decode16Ds;
    if (mod == 0 && rm == 6) {
        if (!take_value(reader, 2, &displacement)) {
            return false;
        }
        *offset = displacement;
        return true;
    }
    if (mod == 1) {
        if (!take_value(reader, 1, &displacement)) {
            return false;
        }
        displacement = (uint32_t) (int32_t) (int8_t) displacement;
    } else if (mod == 2 && !take_value(reader, 2, &displacement)) {
        return false;
    }
    *offset = (bases[rm] + displacement) & WORD_MASK;

    return true;
}

/* A 32-bit ModRM memory operand's offset: a base, a scaled index from SIB, a displacement. */
static bool address32(Reader *reader, uint8_t mod, uint8_t rm, uint32_t *offset,
                      decode16_segment_t *segment)
{
    const GuestRegs *regs = reader->regs;
    uint32_t base = 0;
    uint32_t index = 0;
    uint32_t displacement = 0;
    bool based = true;
    uint8_t base_number = rm;

    if (rm == 4) {
        uint8_t sib;

        if (!take(reader, &sib)) {
            return false;
        }
        base_number = sib & 7U;
        if (((sib >> 3) & 7U) != 4) {
            index = register32(regs, (sib >> 3) & 7U) << (sib >> 6);
        }
        if (base_number == 5 && mod == 0) {
            based = false;
            if (!take_value(reader, 4, &displacement)) {
                return false;
            }
        }
    } else if (rm == 5 && mod == 0) {
        based = false;
        if (!take_value(reader, 4, &displacement)) {
            return false;
        }
    }
    if (based) {
        base = register32(regs, base_number);
    }
    *segment = based && (base_number == 4 || base_number == 5) ? Decode16Ss : Decode16Ds;
    if (mod == 1) {
        if (!take_value(reader, 1, &displacement)) {
            return false;
        }
        displacement = (uint32_t) (int32_t) (int8_t) displacement;
    } else if (mod == 2 && !take_value(reader, 4, &displacement)) {
        return false;
    }
    *offset = base + index + displacement;

    return true;
}

/*
 * The ModRM byte and its address: a memory operand of @p size bytes, used as
 * @p access says, when mod is not 3. @p reg gets the reg field; @p memory
 * whether there was memory.
 */
static bool modrm(Reader *reader, access_t access, uint32_t size, uint8_t *reg, bool *memory)
{
    uint8_t byte;
    uint8_t mod;
    uint8_t rm;
    uint32_t offset;
    decode16_segment_t fallback;

    if (!take(reader, &byte)) {
        return false;
    }
    mod = byte >> 6;
    rm = byte & 7U;
    *reg = (byte >> 3) & 7U;
    *memory = mod != 3;
    if (mod == 3) {
        return true;
    }
    if (!(reader->out->address32 ? address32(reader, mod, rm, &offset, &fallback)
                                 : address16(reader, mod, rm, &offset, &fallback))) {
        return false;
    }
    if (access != AccessNone) {
        add_operand(reader, segment_of(reader, fallback), offset, size, access);
    }

    return true;
}

/* A ModRM instruction whose reg field does not matter, with an immediate of @p immediate bytes. */
static bool plain(Reader *reader, access_t access, uint32_t size, uint32_t immediate)
{
    uint8_t reg;
    bool memory;

    return modrm(reader, access, size, &reg, &memory) && skip(reader, immediate);
}

/* LDS, LES, LSS, LFS and LGS: a far pointer read, a segment register loaded; memory only. */
static bool load_pointer(Reader *reader, decode16_segment_t segment)
{
    uint8_t reg;
    bool memory;

    reader->out->kind = Decode16Load;
    reader->out->loads = segment;

    return modrm(reader, AccessRead, size_v(reader) + 2U, &reg, &memory) && memory;
}

/* A string instruction: the source at DS:SI (its segment overridable), the destination at ES:DI. */
static bool string(Reader *reader, uint32_t size, bool source, access_t destination)
{
    const GuestRegs *regs = reader->regs;
    uint32_t mask = reader->out->address32 ? 0xFFFFFFFFU : WORD_MASK;

    reader->out->kind = Decode16String;
    if (source) {
        add_operand(reader, segment_of(reader, Decode16Ds), regs->esi & mask, size, AccessRead);
    }
    if (destination != AccessNone) {
        add_operand(reader, Decode16Es, regs->edi & mask, size, destination);
    }

    return true;
}

/* An x87 escape's memory operand: its size, by opcode and reg field, and whether it is stored. */
static bool x87(Reader *reader, uint8_t opcode)
{
    /*
     * For each escape D8-DF and reg field: the operand's size, 0xFF for invalid. One row an
     * escape, its reg fields in order.
     */
    /* clang-format off */
    static const uint8_t sizes[8][8] = {
        {4, 4, 4, 4, 4, 4, 4, 4},
        {4, 0xFF, 4, 4, 14, 2, 14, 2},
        {4, 4, 4, 4, 4, 4, 4, 4},
        {4, 0xFF, 4, 4, 0xFF, 10, 0xFF, 10},
        {8, 8, 8, 8, 8, 8, 8, 8},
        {8, 0xFF, 8, 8, 94, 0xFF, 94, 2},
        {2, 2, 2, 2, 2, 2, 2, 2},
        {2, 0xFF, 2, 2, 10, 8, 10, 8},
    };
    /* clang-format on */
    /* The stores: D9 /2 /3 /6 /7, DB /2 /3 /7, DD /2 /3 /6 /7, DF /2 /3 /6 /7. */
    static const uint8_t stores[8] = {0x00, 0xCC, 0x00, 0x8C, 0x00, 0xCC, 0x00, 0xCC};
    uint8_t escape = opcode & 7U;
    uint8_t reg;
    uint32_t size;
    bool memory;

    if (!peek(reader, &reg, &memory)) {
        return false;
    }
    if (!memory) {
        reader->at++;
        return true;
    }
    size = sizes[escape][reg];
    if (size == 0xFF) {
        return false;
    }
    /* The environment and the whole state are larger in 32-bit form. */
    if (size == 14 || size == 94) {
        size += reader->out->operand32 ? 14U : 0U;
    }

    return modrm(reader, (stores[escape] >> reg) & 1U ? AccessWrite : AccessRead, size, &reg,
                 &memory);
}

/* 0F 00 and 0F 01: SLDT and STR store a word, LLDT, LTR, VERR and VERW read one; the table loads
 * and stores take 6 bytes. */
static bool system_group(Reader *reader, uint8_t opcode)
{
    static const uint8_t access6[8] = {AccessWrite, AccessWrite, AccessRead, AccessRead,
                                       AccessRead,  AccessRead,  0xFF,       0xFF};
    static const uint8_t access7[8] = {AccessWrite, AccessWrite, AccessRead, AccessRead,
                                       AccessWrite, 0xFF,        AccessRead, AccessRead};
    static const uint8_t size7[8] = {6, 6, 6, 6, 2, 0, 2, 1};
    uint8_t reg;
    bool memory;

    if (!peek(reader, &reg, &memory)) {
        return false;
    }

    uint8_t access = opcode == 0x00 ? access6[reg] : access7[reg];

    if (access == 0xFF || (opcode == 0x01 && reg != 4 && reg != 6 && !memory)) {
        return false;
    }

    return plain(reader, (access_t) access, opcode == 0x00 ? 2U : size7[reg], 0);
}

/* 0F's map: the 386's and the 486's. */
static bool two_byte(Reader *reader)
{
    Decode16Instruction *out = reader->out;
    uint8_t opcode;
    uint8_t reg;
    bool memory;

    if (!take(reader, &opcode)) {
        return false;
    }
    if (opcode >= 0x80 && opcode <= 0x8F) {
        return skip(reader, size_v(reader));
    }
    if (opcode >= 0x90 && opcode <= 0x9F) {
        return plain(reader, AccessWrite, 1, 0);
    }
    if (opcode >= 0xC8) {
        /* BSWAP. */
        return true;
    }
    switch (opcode) {
    case 0x00:
    case 0x01:
        return system_group(reader, opcode);
    case 0x02:
    case 0x03:
        /* LAR and LSL read a selector. */
        return plain(reader, AccessRead, 2, 0);
    case 0xA2:
        /* CPUID. */
        return true;
    case 0x06:
    case 0x08:
    case 0x09:
        /* CLTS, INVD, WBINVD. */
        out->kind = Decode16Control;
        return true;
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x26:
        /* MOV to and from the control, debug and test registers: always a register. */
        out->kind = Decode16Control;
        return skip(reader, 1);
    case 0xA0:
    case 0xA8:
        out->kind = Decode16Stack;
        return true;
    case 0xA1:
    case 0xA9:
        out->kind = Decode16Load;
        out->loads = opcode == 0xA1 ? Decode16Fs : Decode16Gs;
        return true;
    case 0xA3:
    case 0xBC:
    case 0xBD:
    case 0xAF:
        /* BT, BSF, BSR, IMUL: read. BT's offset past the operand is not followed. */
        return plain(reader, AccessRead, size_v(reader), 0);
    case 0xAB:
    case 0xB3:
    case 0xBB:
        return plain(reader, AccessReadWrite, size_v(reader), 0);
    case 0xA4:
    case 0xAC:
        return plain(reader, AccessReadWrite, size_v(reader), 1);
    case 0xA5:
    case 0xAD:
        return plain(reader, AccessReadWrite, size_v(reader), 0);
    case 0xB0:
    case 0xC0:
        /* CMPXCHG and XADD of bytes. */
        return plain(reader, AccessReadWrite, 1, 0);
    case 0xB1:
    case 0xC1:
        return plain(reader, AccessReadWrite, size_v(reader), 0);
    case 0xB2:
        return load_pointer(reader, Decode16Ss);
    case 0xB4:
        return load_pointer(reader, Decode16Fs);
    case 0xB5:
        return load_pointer(reader, Decode16Gs);
    case 0xB6:
    case 0xBE:
        return plain(reader, AccessRead, 1, 0);
    case 0xB7:
    case 0xBF:
        return plain(reader, AccessRead, 2, 0);
    case 0xBA:
        /* BT, BTS, BTR and BTC with an immediate bit. */
        if (!peek(reader, &reg, &memory) || reg < 4) {
            return false;
        }
        return plain(reader, reg == 4 ? AccessRead : AccessReadWrite, size_v(reader), 1);
    default:
        return false;
    }
}

/* 80-83, C0, C1 and D0-D3: CMP only reads; every other operation reads and writes. */
static bool arithmetic_group(Reader *reader, uint32_t size, uint32_t immediate, bool shift)
{
    uint8_t reg;
    bool memory;

    if (!peek(reader, &reg, &memory)) {
        return false;
    }

    return plain(reader, !shift && reg == 7 ? AccessRead : AccessReadWrite, size, immediate);
}

/* F6 and F7: TEST, NOT, NEG, MUL, IMUL, DIV, IDIV. Only TEST has an immediate. */
static bool unary_group(Reader *reader, uint32_t size)
{
    uint8_t reg;
    bool memory;

    if (!peek(reader, &reg, &memory)) {
        return false;
    }

    return plain(reader, reg == 2 || reg == 3 ? AccessReadWrite : AccessRead, size,
                 reg <= 1 ? (size == 1 ? 1U : size) : 0U);
}

/* FE and FF: INC and DEC; FF's near and far calls and jumps through memory, and PUSH. */
static bool increment_group(Reader *reader, bool bytes)
{
    Decode16Instruction *out = reader->out;
    uint8_t reg;
    bool memory;

    if (!peek(reader, &reg, &memory)) {
        return false;
    }
    if (reg <= 1) {
        return plain(reader, AccessReadWrite, bytes ? 1U : size_v(reader), 0);
    }
    if (bytes || reg == 7 || ((reg == 3 || reg == 5) && !memory)) {
        return false;
    }
    if (reg == 6) {
        out->kind = Decode16Stack;
        return plain(reader, AccessRead, size_v(reader), 0);
    }
    out->kind = Decode16Transfer;
    out->loads = reg == 3 || reg == 5 ? Decode16Cs : Decode16NoSegment;

    return plain(reader, AccessRead, size_v(reader) + (reg == 3 || reg == 5 ? 2U : 0U), 0);
}

/* 00-3F's arithmetic: the operation by its low three bits, CMP's 38-3D only reading. */
static bool arithmetic(Reader *reader, uint8_t opcode)
{
    bool compare = (opcode & 0xF8U) == 0x38;

    switch (opcode & 7U) {
    case 0:
        return plain(reader, compare ? AccessRead : AccessReadWrite, 1, 0);
    case 1:
        return plain(reader, compare ? AccessRead : AccessReadWrite, size_v(reader), 0);
    case 2:
        return plain(reader, AccessRead, 1, 0);
    case 3:
        return plain(reader, AccessRead, size_v(reader), 0);
    case 4:
        return skip(reader, 1);
    default:
        return skip(reader, size_v(reader));
    }
}

/* The opcodes 00-3F that are not arithmetic: segment pushes and pops, and the decimal adjusts. */
static bool low_other(Reader *reader, uint8_t opcode)
{
    Decode16Instruction *out = reader->out;

    switch (opcode) {
    case 0x06:
    case 0x0E:
    case 0x16:
    case 0x1E:
        out->kind = Decode16Stack;
        return true;
    case 0x07:
    case 0x17:
    case 0x1F:
        out->kind = Decode16Load;
        out->loads = (decode16_segment_t) (opcode >> 3);
        return true;
    case 0x0F:
        return two_byte(reader);
    default:
        /* DAA, DAS, AAA, AAS. */
        return true;
    }
}

/* MOV to and from memory at an offset in the instruction (A0-A3), of the address size. */
static bool offset_move(Reader *reader, uint8_t opcode)
{
    uint32_t offset;

    if (!take_value(reader, reader->out->address32 ? 4U : 2U, &offset)) {
        return false;
    }
    add_operand(reader, segment_of(reader, Decode16Ds), offset,
                (opcode & 1U) != 0 ? size_v(reader) : 1U,
                opcode >= 0xA2 ? AccessWrite : AccessRead);

    return true;
}

static bool port(Reader *reader, uint8_t opcode)
{
    Decode16Instruction *out = reader->out;
    uint32_t number;

    out->kind = Decode16Port;
    if (opcode >= 0xE4 && opcode <= 0xE7) {
        if (!take_value(reader, 1, &number)) {
            return false;
        }
        out->port = (uint16_t) number;
        return true;
    }
    out->port_in_dx = true;

    return true;
}

static bool interrupt(Reader *reader, uint8_t vector)
{
    reader->out->kind = Decode16Interrupt;
    reader->out->vector = vector;

    return true;
}

/* 40-BF: the opcodes between the arithmetic and the shifts. */
static bool middle(Reader *reader, uint8_t opcode)
{
    Decode16Instruction *out = reader->out;
    uint8_t reg;
    bool memory;

    if (opcode <= 0x4F || (opcode >= 0x90 && opcode <= 0x99) || opcode == 0x9B || opcode == 0x9E ||
        opcode == 0x9F) {
        /* INC, DEC, XCHG with eAX, CBW, CWD, WAIT, SAHF, LAHF. */
        return true;
    }
    if (opcode <= 0x5F || opcode == 0x60 || opcode == 0x61) {
        out->kind = Decode16Stack;
        return true;
    }
    if (opcode >= 0x70 && opcode <= 0x7F) {
        return skip(reader, 1);
    }
    if (opcode >= 0xB0) {
        return skip(reader, opcode <= 0xB7 ? 1U : size_v(reader));
    }
    switch (opcode) {
    case 0x62:
        /* BOUND reads both limits. */
        return peek(reader, &reg, &memory) && memory &&
               plain(reader, AccessRead, 2U * size_v(reader), 0);
    case 0x63:
        return plain(reader, AccessReadWrite, 2, 0);
    case 0x68:
        out->kind = Decode16Stack;
        return skip(reader, size_v(reader));
    case 0x69:
        return plain(reader, AccessRead, size_v(reader), size_v(reader));
    case 0x6A:
        out->kind = Decode16Stack;
        return skip(reader, 1);
    case 0x6B:
        return plain(reader, AccessRead, size_v(reader), 1);
    case 0x6C:
    case 0x6D:
    case 0x6E:
    case 0x6F:
        return port(reader, opcode);
    case 0x80:
    case 0x82:
        return arithmetic_group(reader, 1, 1, false);
    case 0x81:
        return arithmetic_group(reader, size_v(reader), size_v(reader), false);
    case 0x83:
        return arithmetic_group(reader, size_v(reader), 1, false);
    case 0x84:
        return plain(reader, AccessRead, 1, 0);
    case 0x85:
        return plain(reader, AccessRead, size_v(reader), 0);
    case 0x86:
        return plain(reader, AccessReadWrite, 1, 0);
    case 0x87:
        return plain(reader, AccessReadWrite, size_v(reader), 0);
    case 0x88:
        return plain(reader, AccessWrite, 1, 0);
    case 0x89:
        return plain(reader, AccessWrite, size_v(reader), 0);
    case 0x8A:
        return plain(reader, AccessRead, 1, 0);
    case 0x8B:
        return plain(reader, AccessRead, size_v(reader), 0);
    case 0x8C:
        /* MOV r/m, Sreg: a register of 6 does not exist. */
        return peek(reader, &reg, &memory) && reg <= 5 && plain(reader, AccessWrite, 2, 0);
    case 0x8D:
        return peek(reader, &reg, &memory) && memory && plain(reader, AccessNone, 0, 0);
    case 0x8E:
        /* MOV Sreg, r/m: never CS. */
        if (!peek(reader, &reg, &memory) || reg == 1 || reg > 5) {
            return false;
        }
        out->kind = Decode16Load;
        out->loads = (decode16_segment_t) reg;
        return plain(reader, AccessRead, 2, 0);
    case 0x8F:
        out->kind = Decode16Stack;
        return peek(reader, &reg, &memory) && reg == 0 &&
               plain(reader, AccessWrite, size_v(reader), 0);
    case 0x9A:
        out->kind = Decode16Transfer;
        out->loads = Decode16Cs;
        return skip(reader, size_v(reader) + 2U);
    case 0x9C:
        out->kind = Decode16Pushf;
        return true;
    case 0x9D:
        out->kind = Decode16Popf;
        return true;
    case 0xA0:
    case 0xA1:
    case 0xA2:
    case 0xA3:
        return offset_move(reader, opcode);
    case 0xA4:
    case 0xA5:
        return string(reader, opcode == 0xA4 ? 1U : size_v(reader), true, AccessWrite);
    case 0xA6:
    case 0xA7:
        return string(reader, opcode == 0xA6 ? 1U : size_v(reader), true, AccessRead);
    case 0xA8:
        return skip(reader, 1);
    case 0xA9:
        return skip(reader, size_v(reader));
    case 0xAA:
    case 0xAB:
        return string(reader, opcode == 0xAA ? 1U : size_v(reader), false, AccessWrite);
    case 0xAC:
    case 0xAD:
        return string(reader, opcode == 0xAC ? 1U : size_v(reader), true, AccessNone);
    case 0xAE:
    case 0xAF:
        return string(reader, opcode == 0xAE ? 1U : size_v(reader), false, AccessRead);
    default:
        return false;
    }
}

/* C0-FF: shifts, returns, far pointers, the x87, loops, ports, and the last groups. */
static bool high(Reader *reader, uint8_t opcode)
{
    Decode16Instruction *out = reader->out;
    uint32_t vector;
    uint8_t reg;
    bool memory;

    if (opcode >= 0xD8 && opcode <= 0xDF) {
        return x87(reader, opcode);
    }
    if (opcode >= 0xE0 && opcode <= 0xE3) {
        return skip(reader, 1);
    }
    if ((opcode >= 0xE4 && opcode <= 0xE7) || (opcode >= 0xEC && opcode <= 0xEF)) {
        return port(reader, opcode);
    }
    switch (opcode) {
    case 0xC0:
        return arithmetic_group(reader, 1, 1, true);
    case 0xC1:
        return arithmetic_group(reader, size_v(reader), 1, true);
    case 0xD0:
    case 0xD2:
        return arithmetic_group(reader, 1, 0, true);
    case 0xD1:
    case 0xD3:
        return arithmetic_group(reader, size_v(reader), 0, true);
    case 0xC2:
    case 0xCA:
        out->kind = opcode == 0xCA ? Decode16Transfer : Decode16Stack;
        out->loads = opcode == 0xCA ? Decode16Cs : Decode16NoSegment;
        return skip(reader, 2);
    case 0xC3:
    case 0xC9:
    case 0xE8:
        out->kind = Decode16Stack;
        return skip(reader, opcode == 0xE8 ? size_v(reader) : 0U);
    case 0xCB:
        out->kind = Decode16Transfer;
        out->loads = Decode16Cs;
        return true;
    case 0xC4:
        return load_pointer(reader, Decode16Es);
    case 0xC5:
        return load_pointer(reader, Decode16Ds);
    case 0xC6:
        return peek(reader, &reg, &memory) && reg == 0 && plain(reader, AccessWrite, 1, 1);
    case 0xC7:
        return peek(reader, &reg, &memory) && reg == 0 &&
               plain(reader, AccessWrite, size_v(reader), size_v(reader));
    case 0xC8:
        out->kind = Decode16Stack;
        return skip(reader, 3);
    case 0xCC:
        return interrupt(reader, 3);
    case 0xCD:
        return take_value(reader, 1, &vector) && interrupt(reader, (uint8_t) vector);
    case 0xCE:
        return interrupt(reader, 4);
    case 0xCF:
        out->kind = Decode16Iret;
        return true;
    case 0xD4:
    case 0xD5:
        return skip(reader, 1);
    case 0xD6:
    case 0xF5:
    case 0xF8:
    case 0xF9:
    case 0xFC:
    case 0xFD:
        /* SALC, CMC, CLC, STC, CLD, STD. */
        return true;
    case 0xD7:
        /* XLAT reads the byte at BX plus AL. */
        add_operand(reader, segment_of(reader, Decode16Ds),
                    (out->address32 ? reader->regs->ebx : reader->regs->ebx & WORD_MASK) +
                        (reader->regs->eax & 0xFFU),
                    1, AccessRead);
        return true;
    case 0xE9:
        return skip(reader, size_v(reader));
    case 0xEA:
        out->kind = Decode16Transfer;
        out->loads = Decode16Cs;
        return skip(reader, size_v(reader) + 2U);
    case 0xEB:
        return skip(reader, 1);
    case 0xF1:
        return interrupt(reader, 1);
    case 0xF4:
        out->kind = Decode16Halt;
        return true;
    case 0xF6:
        return unary_group(reader, 1);
    case 0xF7:
        return unary_group(reader, size_v(reader));
    case 0xFA:
        out->kind = Decode16Cli;
        return true;
    case 0xFB:
        out->kind = Decode16Sti;
        return true;
    case 0xFE:
        return increment_group(reader, true);
    case 0xFF:
        return increment_group(reader, false);
    default:
        return false;
    }
}

/* Its prefixes: the last segment override wins, as the processor takes it. */
static bool prefixes(Reader *reader, uint8_t *opcode)
{
    Decode16Instruction *out = reader->out;

    for (;;) {
        if (!take(reader, opcode)) {
            return false;
        }
        switch (*opcode) {
        case PREFIX_ES:
        case PREFIX_CS:
        case PREFIX_SS:
        case PREFIX_DS:
            out->override = (decode16_segment_t) ((*opcode >> 3) & 3U);
            break;
        case PREFIX_FS:
            out->override = Decode16Fs;
            break;
        case PREFIX_GS:
            out->override = Decode16Gs;
            break;
        case PREFIX_OPERAND:
            out->operand32 = !reader->big;
            break;
        case PREFIX_ADDRESS:
            out->address32 = !reader->big;
            break;
        case PREFIX_REP:
        case PREFIX_REPNE:
            out->repeat = true;
            break;
        case PREFIX_LOCK:
            break;
        default:
            out->prefix_bytes = reader->at - 1U;
            return true;
        }
    }
}

bool decode_instruction(const uint8_t *bytes, uint32_t available, bool big, const GuestRegs *regs,
                        Decode16Instruction *out)
{
    Reader reader = {bytes, available, 0, big, regs, out};
    uint8_t opcode;
    bool known;

    *out = (Decode16Instruction) {0};
    out->operand32 = big;
    out->address32 = big;
    out->kind = Decode16Plain;
    out->override = Decode16NoSegment;
    out->loads = Decode16NoSegment;
    if (!prefixes(&reader, &opcode)) {
        return false;
    }
    if (opcode < 0x40) {
        known = (opcode & 7U) < 6 ? arithmetic(&reader, opcode) : low_other(&reader, opcode);
    } else if (opcode < 0xC0) {
        known = middle(&reader, opcode);
    } else {
        known = high(&reader, opcode);
    }
    if (out->kind != Decode16String && out->kind != Decode16Port) {
        out->repeat = false;
    }
    out->length = reader.at;

    return known;
}

bool decode16(const uint8_t *bytes, uint32_t available, const GuestRegs *regs,
              Decode16Instruction *out)
{
    return decode_instruction(bytes, available, false, regs, out);
}

bool decode_at(Vm *vm, const GuestRegs *regs, Decode16Instruction *out)
{
    bool big = cpu_segment_big(vm, regs->cs);
    uint32_t mask = big ? 0xFFFFFFFFU : WORD_MASK;
    uint8_t bytes[DECODE16_INSTRUCTION_MAX];
    uint32_t available = 0;

    /* All at once but near a segment's end: some programs have each access to a card decoded. */
    if (cpu_read(vm, regs->cs, regs->eip & mask, bytes, sizeof(bytes))) {
        available = sizeof(bytes);
    }
    while (available < sizeof(bytes) &&
           cpu_read(vm, regs->cs, (regs->eip + available) & mask, &bytes[available], 1)) {
        available++;
    }

    return decode_instruction(bytes, available, big, regs, out);
}
