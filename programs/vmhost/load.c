/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "dos.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "command.h"

#define PARAGRAPH 16U
#define PSP_SIZE 0x100U
#define PSP_PARAGRAPHS (PSP_SIZE / PARAGRAPH)
#define VECTORS 256U
#define STUB_HLT 0xF4U
#define STUB_IRET 0xCFU
/* IF, and the bit that is always set. */
#define FIRST_FLAGS 0x0202U
#define OFFSET_MASK 0xFFFFU

/* An arena header, the 16 bytes DOS keeps before each block of memory. */
#define ARENA_MORE 'M'
#define ARENA_LAST 'Z'
#define ARENA_FREE 0U

/*
 * The registers EXEC does not set, as MS-DOS 7.10's left them for D1ENV and
 * D1ENTC on Windows 95; and the version a program finds at PSP:40h, which
 * 30h answers too.
 */
#define ENTRY_CX 0x00FFU
#define ENTRY_BP 0x0912U
#define PSP_VERSION 0x0A07U
/* An arena header's name, the program's file name without its extension. */
#define ARENA_NAME 8U
#define ARENA_NAME_SIZE 8U

/* DOS limits an environment to 32 KiB. */
#define ENVIRONMENT_MAX 0x8000U

#define COM_START 0x0100U
#define COM_MAX (CPU_SEGMENT_SIZE - COM_START)
#define COM_STACK_TOP 0xFFFEU

/* The MZ header's fields, at their offsets. */
#define MZ_LAST_PAGE 0x02U
#define MZ_PAGES 0x04U
#define MZ_RELOCATIONS 0x06U
#define MZ_HEADER_PARAGRAPHS 0x08U
#define MZ_MINIMUM 0x0AU
#define MZ_MAXIMUM 0x0CU
#define MZ_SS 0x0EU
#define MZ_SP 0x10U
#define MZ_IP 0x14U
#define MZ_CS 0x16U
#define MZ_RELOCATION_TABLE 0x18U
#define MZ_HEADER_SIZE 0x1CU
#define MZ_PAGE 512U
#define MZ_RELOCATION_SIZE 4U
/* Copied a paragraph-aligned piece at a time, inside one segment each. */
#define MZ_PIECE 0x8000U

/* What an MZ header says, checked against its file. */
typedef struct
{
    uint32_t module;
    uint32_t module_size;
    uint32_t relocations;
    uint32_t relocation_count;
    uint16_t minimum;
    uint16_t maximum;
    uint16_t ss;
    uint16_t sp;
    uint16_t ip;
    uint16_t cs;
} MzHeader;

static uint16_t word_at(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static void put_word(uint8_t *bytes, uint32_t at, uint16_t value)
{
    bytes[at] = (uint8_t) (value & 0xFFU);
    bytes[at + 1] = (uint8_t) (value >> 8);
}

static void put_far(uint8_t *bytes, uint32_t at, uint16_t segment, uint16_t offset)
{
    put_word(bytes, at, offset);
    put_word(bytes, at + 2, segment);
}

static void fill(uint8_t *bytes, uint8_t value, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        bytes[at] = value;
    }
}

static uint32_t text_length(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static uint32_t paragraphs_of(uint32_t size)
{
    return (size + PARAGRAPH - 1U) / PARAGRAPH;
}

/* Every vector at a stub of the host's own, HLT then IRET (ADR-273). */
static bool lay_vectors(Vm *vm)
{
    static const uint8_t stub[2] = {STUB_HLT, STUB_IRET};

    for (uint32_t vector = 0; vector < VECTORS; vector++) {
        if (!cpu_write16(vm, 0, vector * 4U, (uint16_t) (vector * 2U)) ||
            !cpu_write16(vm, 0, vector * 4U + 2U, DOS_STUB_SEGMENT) ||
            !cpu_write(vm, DOS_STUB_SEGMENT, vector * 2U, stub, sizeof(stub))) {
            return false;
        }
    }

    return true;
}

static bool lay_arena(Vm *vm, uint16_t segment, char kind, uint16_t owner, uint16_t paragraphs)
{
    uint8_t arena[PARAGRAPH];

    fill(arena, 0, sizeof(arena));
    arena[0] = (uint8_t) kind;
    put_word(arena, 1, owner);
    put_word(arena, 3, paragraphs);

    return cpu_write(vm, segment, 0, arena, sizeof(arena));
}

/*
 * Windows 95's DOS box had its parent, COMMAND.COM, at 0A72h (Q101DOSV): a
 * program that follows its parents finds one that is its own parent there.
 */
static bool lay_parent(Vm *vm)
{
    uint8_t parent[0x18];

    fill(parent, 0, sizeof(parent));
    parent[0] = 0xCD;
    parent[1] = 0x20;
    put_word(parent, 0x16, DOS_PARENT_PSP);

    return cpu_write(vm, DOS_PARENT_PSP, 0, parent, sizeof(parent));
}

/*
 * The program's name in its block's arena header, as DOS 4 and later write
 * it: the file name from @p path, without its extension, in capitals.
 */
static bool name_arena(Vm *vm, uint16_t segment, const char *path)
{
    uint8_t name[ARENA_NAME_SIZE];
    const char *file = path;

    fill(name, 0, sizeof(name));
    for (const char *at = path; at != NULL && *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            file = at + 1;
        }
    }
    for (uint32_t at = 0; file != NULL && at < sizeof(name) && file[at] != '\0' && file[at] != '.';
         at++) {
        char c = file[at];

        name[at] = (uint8_t) (c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
    }

    return cpu_write(vm, segment, ARENA_NAME, name, sizeof(name));
}

/* The environment's strings, the empty one that ends them, the count 1 and the path. */
static uint32_t environment_size(const DosProgram *program)
{
    uint32_t size = 0;
    const char *at = program->environment;

    while (at != NULL && *at != '\0') {
        uint32_t length = text_length(at) + 1U;

        size += length;
        at += length;
    }

    return size + 1U + 2U + text_length(program->path) + 1U;
}

static bool lay_environment(Vm *vm, const DosProgram *program)
{
    static const uint8_t count[2] = {1, 0};
    const char *at = program->environment;
    uint32_t offset = 0;

    while (at != NULL && *at != '\0') {
        uint32_t length = text_length(at) + 1U;

        if (!cpu_write(vm, DOS_ENVIRONMENT_SEGMENT, offset, at, length)) {
            return false;
        }
        offset += length;
        at += length;
    }

    uint8_t end = 0;

    return cpu_write(vm, DOS_ENVIRONMENT_SEGMENT, offset, &end, 1) &&
           cpu_write(vm, DOS_ENVIRONMENT_SEGMENT, offset + 1U, count, sizeof(count)) &&
           cpu_write(vm, DOS_ENVIRONMENT_SEGMENT, offset + 3U, program->path,
                     text_length(program->path) + 1U);
}

/* The PSP, as Windows 95's DOS box built one (Q101DOSV), its tail ending in CR. */
static bool lay_psp(Vm *vm, uint16_t psp, uint16_t top, const char *tail)
{
    static const uint8_t handles[5] = {0x01, 0x01, 0x01, 0x00, 0x02};
    uint8_t block[PSP_SIZE];
    uint32_t length = text_length(tail);

    if (length > COMMAND_TAIL_MAX) {
        length = COMMAND_TAIL_MAX;
    }
    fill(block, 0, sizeof(block));
    block[0x00] = 0xCD;
    block[0x01] = 0x20;
    put_word(block, 0x02, top);
    /* CP/M's call: the word at 6 is what it reads as its segment's size. */
    block[0x05] = 0x9A;
    put_far(block, 0x06, 0xF01DU, 0xFEF0U);
    put_far(block, 0x0A, DOS_STUB_SEGMENT, 0x22U * 2U);
    put_far(block, 0x0E, DOS_STUB_SEGMENT, 0x23U * 2U);
    put_far(block, 0x12, DOS_STUB_SEGMENT, 0x24U * 2U);
    put_word(block, 0x16, DOS_PARENT_PSP);
    fill(&block[0x18], 0xFF, 20);
    for (uint32_t at = 0; at < sizeof(handles); at++) {
        block[0x18 + at] = handles[at];
    }
    put_word(block, 0x2C, DOS_ENVIRONMENT_SEGMENT);
    put_word(block, 0x32, 20);
    put_far(block, 0x34, psp, 0x18);
    put_far(block, 0x38, 0xFFFFU, 0xFFFFU);
    put_word(block, 0x40, PSP_VERSION);
    block[0x50] = 0xCD;
    block[0x51] = 0x21;
    block[0x52] = 0xCB;
    fill(&block[0x5D], ' ', 11);
    fill(&block[0x6D], ' ', 11);
    block[0x80] = (uint8_t) length;
    for (uint32_t at = 0; at < length; at++) {
        block[0x81 + at] = (uint8_t) tail[at];
    }
    block[0x81 + length] = 0x0D;

    return cpu_write(vm, psp, 0, block, sizeof(block));
}

static dos_load_error_t load_com(Vm *vm, const DosProgram *program, uint16_t psp, uint16_t *top_out,
                                 GuestRegs *regs)
{
    if (program->image_size > COM_MAX) {
        return DosLoadTooBig;
    }
    if (!cpu_write(vm, psp, COM_START, program->image, program->image_size) ||
        !cpu_write16(vm, psp, COM_STACK_TOP, 0)) {
        return DosLoadNoMemory;
    }
    /* A .COM is given all the memory there is. */
    *top_out = DOS_MEMORY_TOP;
    regs->cs = psp;
    regs->ds = psp;
    regs->es = psp;
    regs->ss = psp;
    regs->eip = COM_START;
    regs->esp = COM_STACK_TOP;

    return DosLoadOk;
}

static bool read_mz(const DosProgram *program, MzHeader *header)
{
    const uint8_t *image = program->image;
    uint32_t size = program->image_size;

    if (size < MZ_HEADER_SIZE ||
        !((image[0] == 'M' && image[1] == 'Z') || (image[0] == 'Z' && image[1] == 'M'))) {
        return false;
    }

    uint32_t pages = word_at(image, MZ_PAGES);
    uint32_t last = word_at(image, MZ_LAST_PAGE);

    if (pages == 0 || last > MZ_PAGE) {
        return false;
    }

    /* DOS reads what the file holds of the image its header measures. */
    uint32_t measured = (pages - 1U) * MZ_PAGE + (last != 0 ? last : MZ_PAGE);
    uint32_t end = measured < size ? measured : size;

    header->module = word_at(image, MZ_HEADER_PARAGRAPHS) * PARAGRAPH;
    header->relocations = word_at(image, MZ_RELOCATION_TABLE);
    header->relocation_count = word_at(image, MZ_RELOCATIONS);
    if (header->module > end ||
        header->relocations + header->relocation_count * MZ_RELOCATION_SIZE > size) {
        return false;
    }
    header->module_size = end - header->module;
    header->minimum = word_at(image, MZ_MINIMUM);
    header->maximum = word_at(image, MZ_MAXIMUM);
    header->ss = word_at(image, MZ_SS);
    header->sp = word_at(image, MZ_SP);
    header->ip = word_at(image, MZ_IP);
    header->cs = word_at(image, MZ_CS);

    return true;
}

static bool copy_module(Vm *vm, const uint8_t *bytes, uint32_t size, uint16_t segment)
{
    for (uint32_t done = 0; done < size; done += MZ_PIECE) {
        uint32_t piece = size - done < MZ_PIECE ? size - done : MZ_PIECE;

        if (!cpu_write(vm, (uint16_t) (segment + done / PARAGRAPH), 0, bytes + done, piece)) {
            return false;
        }
    }

    return true;
}

/* Each relocation adds the load segment to a word that must lie in the module. */
static dos_load_error_t relocate(Vm *vm, const DosProgram *program, const MzHeader *header,
                                 uint16_t load)
{
    uint32_t first = (uint32_t) load * PARAGRAPH;

    for (uint32_t index = 0; index < header->relocation_count; index++) {
        uint32_t at = header->relocations + index * MZ_RELOCATION_SIZE;
        uint16_t offset = word_at(program->image, at);
        uint16_t segment = (uint16_t) (load + word_at(program->image, at + 2U));
        uint32_t linear;
        uint16_t value;

        if (!cpu_linear(segment, offset, 2, &linear) || linear < first ||
            linear + 2U > first + header->module_size) {
            return DosLoadBadHeader;
        }
        if (!cpu_read16(vm, segment, offset, &value) ||
            !cpu_write16(vm, segment, offset, (uint16_t) (value + load))) {
            return DosLoadNoMemory;
        }
    }

    return DosLoadOk;
}

static dos_load_error_t load_mz(Vm *vm, const DosProgram *program, uint16_t psp, uint16_t *top_out,
                                GuestRegs *regs)
{
    MzHeader header;

    if (!read_mz(program, &header)) {
        return DosLoadBadHeader;
    }

    uint16_t load = (uint16_t) (psp + PSP_PARAGRAPHS);
    uint32_t module = paragraphs_of(header.module_size);
    uint32_t available = DOS_MEMORY_TOP - load;

    if (module + header.minimum > available) {
        return DosLoadTooBig;
    }

    uint32_t extra = available - module < header.maximum ? available - module : header.maximum;

    if (extra < header.minimum) {
        extra = header.minimum;
    }
    if (!copy_module(vm, program->image + header.module, header.module_size, load)) {
        return DosLoadNoMemory;
    }

    dos_load_error_t relocated = relocate(vm, program, &header, load);

    if (relocated != DosLoadOk) {
        return relocated;
    }
    *top_out = (uint16_t) (load + module + extra);
    regs->cs = (uint16_t) (load + header.cs);
    regs->eip = header.ip;
    regs->ss = (uint16_t) (load + header.ss);
    regs->esp = header.sp;
    regs->ds = psp;
    regs->es = psp;

    return DosLoadOk;
}

dos_load_error_t dos_load(Vm *vm, const DosProgram *program, DosLoaded *loaded_out)
{
    uint32_t environment = paragraphs_of(environment_size(program));

    if (environment * PARAGRAPH > ENVIRONMENT_MAX) {
        return DosLoadTooBig;
    }

    uint16_t psp = (uint16_t) (DOS_ENVIRONMENT_SEGMENT + environment + 1U);
    uint16_t top = 0;
    GuestRegs *regs = &loaded_out->regs;

    if (!lay_vectors(vm) || !lay_parent(vm) || !lay_environment(vm, program) ||
        !lay_arena(vm, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U), ARENA_MORE, psp,
                   (uint16_t) environment)) {
        return DosLoadNoMemory;
    }

    fill((uint8_t *) regs, 0, sizeof(*regs));

    dos_load_error_t loaded = program->mz ? load_mz(vm, program, psp, &top, regs)
                                          : load_com(vm, program, psp, &top, regs);

    if (loaded != DosLoadOk) {
        return loaded;
    }
    regs->eflags = FIRST_FLAGS;
    /*
     * AX holds FFh for an FCB naming a drive that is not there; the FCBs are
     * not parsed here, so it stays 0.
     */
    regs->ecx = ENTRY_CX;
    regs->edx = psp;
    regs->esi = regs->eip;
    regs->edi = regs->esp;
    regs->ebp = ENTRY_BP;

    /* The program's block, then what is left free, if anything is. */
    bool rest = top < DOS_MEMORY_TOP;

    if (!lay_arena(vm, (uint16_t) (psp - 1U), rest ? ARENA_MORE : ARENA_LAST, psp,
                   (uint16_t) (top - psp)) ||
        !name_arena(vm, (uint16_t) (psp - 1U), program->path) ||
        (rest &&
         !lay_arena(vm, top, ARENA_LAST, ARENA_FREE, (uint16_t) (DOS_MEMORY_TOP - top - 1U))) ||
        !lay_psp(vm, psp, top, program->tail)) {
        return DosLoadNoMemory;
    }
    loaded_out->psp = psp;

    return DosLoadOk;
}
