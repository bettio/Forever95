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

/* A file is read a paragraph-aligned piece at a time, and its relocations a batch at a time. */
#define PIECE 0x1000U
#define RELOCATION_BATCH 64U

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

/* A static, as the rest of the host's buffers: off the stack, with no C runtime to zero it. */
static uint8_t piece[PIECE];

static uint16_t word_at(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static void put_word(uint8_t *bytes, uint32_t at, uint16_t value)
{
    bytes[at] = (uint8_t) (value & 0xFFU);
    bytes[at + 1] = (uint8_t) (value >> 8);
}

static void put_far(uint8_t *bytes, uint32_t at, uint32_t pointer)
{
    put_word(bytes, at, (uint16_t) (pointer & OFFSET_MASK));
    put_word(bytes, at + 2, (uint16_t) (pointer >> 16));
}

static void fill(uint8_t *bytes, uint8_t value, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        bytes[at] = value;
    }
}

static void copy(uint8_t *to, const uint8_t *from, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        to[at] = from[at];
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

/* The program a host was started for, a copy of its file in the host's own memory. */
static bool read_memory(void *context, uint32_t offset, uint8_t *bytes_out, uint32_t size)
{
    const DosProgram *program = context;

    if (offset > program->image_size || size > program->image_size - offset) {
        return false;
    }
    copy(bytes_out, program->image + offset, size);

    return true;
}

/*
 * What Windows 95's vector table holds for the interrupts nobody serves
 * (D1BIOS): the PC's one IRET, and nothing at those a program may take for its
 * own. DOS's unused ones share an IRET of DOS's there, and the BIOS's here.
 * With no two vectors alike, DOS/4GW does not start.
 */
static const struct
{
    uint8_t first;
    uint8_t last;
    bool empty;
} unused_vectors[] = {
    {0x06, 0x07, false}, {0x1D, 0x1D, false}, {0x2B, 0x2E, false}, {0x32, 0x32, false},
    {0x34, 0x3F, false}, {0x42, 0x42, false}, {0x44, 0x4A, false}, {0x4C, 0x4E, false},
    {0x50, 0x5B, false}, {0x5D, 0x5F, false}, {0x60, 0x66, true},  {0x68, 0x6F, false},
    {0x78, 0x78, false}, {0x79, 0x79, true},  {0x7A, 0xFF, false},
};

/* Every vector at a stub of the host's own, HLT then IRET (ADR-273), but the unused ones. */
static bool lay_vectors(Vm *vm)
{
    static const uint8_t stub[2] = {STUB_HLT, STUB_IRET};
    static const uint8_t unused = STUB_IRET;

    for (uint32_t vector = 0; vector < VECTORS; vector++) {
        if (!cpu_write16(vm, 0, vector * 4U, (uint16_t) (vector * 2U)) ||
            !cpu_write16(vm, 0, vector * 4U + 2U, DOS_STUB_SEGMENT) ||
            !cpu_write(vm, DOS_STUB_SEGMENT, vector * 2U, stub, sizeof(stub))) {
            return false;
        }
    }
    for (uint32_t i = 0; i < sizeof(unused_vectors) / sizeof(unused_vectors[0]); i++) {
        uint16_t segment = unused_vectors[i].empty ? 0 : DOS_STUB_SEGMENT;
        uint16_t offset = unused_vectors[i].empty ? 0 : DOS_UNUSED_HANDLER;

        for (uint32_t vector = unused_vectors[i].first; vector <= unused_vectors[i].last;
             vector++) {
            if (!cpu_write16(vm, 0, vector * 4U, offset) ||
                !cpu_write16(vm, 0, vector * 4U + 2U, segment)) {
                return false;
            }
        }
    }

    return cpu_write(vm, DOS_STUB_SEGMENT, DOS_UNUSED_HANDLER, &unused, 1);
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

bool dos_arena_name(Vm *vm, uint16_t header, const char *path)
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

    return cpu_write(vm, header, ARENA_NAME, name, sizeof(name));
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

/* The PSP, as Windows 95's DOS box built one (Q101DOSV). */
bool dos_psp_lay(Vm *vm, uint16_t psp, const DosPsp *fields)
{
    uint8_t block[PSP_SIZE];

    fill(block, 0, sizeof(block));
    block[0x00] = 0xCD;
    block[0x01] = 0x20;
    put_word(block, 0x02, fields->top);
    /* CP/M's call: the word at 6 is what it reads as its segment's size. */
    block[0x05] = 0x9A;
    put_word(block, 0x06, 0xFEF0U);
    put_word(block, 0x08, 0xF01DU);
    put_far(block, 0x0A, fields->terminate);
    put_far(block, 0x0E, fields->control_c);
    put_far(block, 0x12, fields->critical);
    put_word(block, 0x16, fields->parent);
    copy(&block[0x18], fields->handles, sizeof(fields->handles));
    put_word(block, 0x2C, fields->environment);
    put_word(block, 0x32, sizeof(fields->handles));
    put_word(block, 0x34, 0x18);
    put_word(block, 0x36, psp);
    put_word(block, 0x38, 0xFFFFU);
    put_word(block, 0x3A, 0xFFFFU);
    put_word(block, 0x40, PSP_VERSION);
    block[0x50] = 0xCD;
    block[0x51] = 0x21;
    block[0x52] = 0xCB;
    copy(&block[0x5C], fields->fcbs[0], DOS_FCB_SIZE);
    copy(&block[0x6C], fields->fcbs[1], DOS_FCB_SIZE);
    copy(&block[0x80], fields->tail, sizeof(fields->tail));

    return cpu_write(vm, psp, 0, block, sizeof(block));
}

static bool read_mz(const DosImage *image, MzHeader *header)
{
    uint8_t bytes[MZ_HEADER_SIZE];
    uint32_t size = image->size;

    if (size < MZ_HEADER_SIZE || !image->read(image->context, 0, bytes, sizeof(bytes)) ||
        !((bytes[0] == 'M' && bytes[1] == 'Z') || (bytes[0] == 'Z' && bytes[1] == 'M'))) {
        return false;
    }

    uint32_t pages = word_at(bytes, MZ_PAGES);
    uint32_t last = word_at(bytes, MZ_LAST_PAGE);

    if (pages == 0 || last > MZ_PAGE) {
        return false;
    }

    /* DOS reads what the file holds of the image its header measures. */
    uint32_t measured = (pages - 1U) * MZ_PAGE + (last != 0 ? last : MZ_PAGE);
    uint32_t end = measured < size ? measured : size;

    header->module = word_at(bytes, MZ_HEADER_PARAGRAPHS) * PARAGRAPH;
    header->relocations = word_at(bytes, MZ_RELOCATION_TABLE);
    header->relocation_count = word_at(bytes, MZ_RELOCATIONS);
    if (header->module > end ||
        header->relocations + header->relocation_count * MZ_RELOCATION_SIZE > size) {
        return false;
    }
    header->module_size = end - header->module;
    header->minimum = word_at(bytes, MZ_MINIMUM);
    header->maximum = word_at(bytes, MZ_MAXIMUM);
    header->ss = word_at(bytes, MZ_SS);
    header->sp = word_at(bytes, MZ_SP);
    header->ip = word_at(bytes, MZ_IP);
    header->cs = word_at(bytes, MZ_CS);

    return true;
}

/* @p size bytes from @p from in the file, to @p segment's paragraphs on. */
static dos_load_error_t copy_file(Vm *vm, const DosImage *image, uint32_t from, uint32_t size,
                                  uint16_t segment)
{
    for (uint32_t done = 0; done < size; done += PIECE) {
        uint32_t count = size - done < PIECE ? size - done : PIECE;

        if (!image->read(image->context, from + done, piece, count)) {
            return DosLoadUnreadable;
        }
        if (!cpu_write(vm, (uint16_t) (segment + done / PARAGRAPH), 0, piece, count)) {
            return DosLoadNoMemory;
        }
    }

    return DosLoadOk;
}

/*
 * Each relocation adds @p factor to a word, which must lie in the module
 * placed at @p load: the load segment itself, but for an overlay.
 */
static dos_load_error_t relocate(Vm *vm, const DosImage *image, const MzHeader *header,
                                 uint16_t load, uint16_t factor)
{
    uint32_t first = (uint32_t) load * PARAGRAPH;

    for (uint32_t done = 0; done < header->relocation_count; done += RELOCATION_BATCH) {
        uint32_t batch = header->relocation_count - done < RELOCATION_BATCH
                             ? header->relocation_count - done
                             : RELOCATION_BATCH;

        if (!image->read(image->context, header->relocations + done * MZ_RELOCATION_SIZE, piece,
                         batch * MZ_RELOCATION_SIZE)) {
            return DosLoadUnreadable;
        }
        for (uint32_t index = 0; index < batch; index++) {
            uint16_t offset = word_at(piece, index * MZ_RELOCATION_SIZE);
            uint16_t segment = (uint16_t) (load + word_at(piece, index * MZ_RELOCATION_SIZE + 2U));
            uint32_t linear;
            uint16_t value;

            if (!cpu_linear(segment, offset, 2, &linear) || linear < first ||
                linear + 2U > first + header->module_size) {
                return DosLoadBadHeader;
            }
            if (!cpu_read16(vm, segment, offset, &value) ||
                !cpu_write16(vm, segment, offset, (uint16_t) (value + factor))) {
                return DosLoadNoMemory;
            }
        }
    }

    return DosLoadOk;
}

dos_load_error_t dos_image_needs(const DosImage *image, bool mz, DosNeeds *needs_out)
{
    MzHeader header;

    if (!mz) {
        if (image->size > COM_MAX) {
            return DosLoadTooBig;
        }
        needs_out->image = paragraphs_of(image->size);
        needs_out->minimum = 0;
        needs_out->maximum = 0;
        return DosLoadOk;
    }
    if (!read_mz(image, &header)) {
        return DosLoadBadHeader;
    }
    needs_out->image = paragraphs_of(header.module_size);
    needs_out->minimum = header.minimum;
    needs_out->maximum = header.maximum;

    return DosLoadOk;
}

uint16_t dos_image_top(const DosNeeds *needs, bool mz, uint16_t psp, uint16_t limit)
{
    uint32_t load = (uint32_t) psp + PSP_PARAGRAPHS;

    if (limit <= load) {
        return 0;
    }

    uint32_t available = limit - load;

    /* A .COM is given all the memory there is: it must hold the image and the stack's first word.
     */
    if (!mz) {
        return needs->image < available ? limit : 0;
    }
    if (needs->image + needs->minimum > available) {
        return 0;
    }

    uint32_t extra =
        available - needs->image < needs->maximum ? available - needs->image : needs->maximum;

    if (extra < needs->minimum) {
        extra = needs->minimum;
    }

    return (uint16_t) (load + needs->image + extra);
}

dos_load_error_t dos_image_load(Vm *vm, const DosImage *image, bool mz, uint16_t psp, uint16_t top,
                                GuestRegs *regs)
{
    dos_load_error_t loaded;

    fill((uint8_t *) regs, 0, sizeof(*regs));
    if (!mz) {
        uint32_t room = ((uint32_t) top - psp) * PARAGRAPH;

        loaded = copy_file(vm, image, 0, image->size, (uint16_t) (psp + PSP_PARAGRAPHS));
        if (loaded != DosLoadOk) {
            return loaded;
        }
        regs->esp = room - 2U < COM_STACK_TOP ? room - 2U : COM_STACK_TOP;
        if (!cpu_write16(vm, psp, regs->esp, 0)) {
            return DosLoadNoMemory;
        }
        regs->cs = psp;
        regs->ss = psp;
        regs->eip = COM_START;
    } else {
        MzHeader header;
        uint16_t load = (uint16_t) (psp + PSP_PARAGRAPHS);

        if (!read_mz(image, &header)) {
            return DosLoadBadHeader;
        }
        loaded = copy_file(vm, image, header.module, header.module_size, load);
        if (loaded == DosLoadOk) {
            loaded = relocate(vm, image, &header, load, load);
        }
        if (loaded != DosLoadOk) {
            return loaded;
        }
        regs->cs = (uint16_t) (load + header.cs);
        regs->eip = header.ip;
        regs->ss = (uint16_t) (load + header.ss);
        regs->esp = header.sp;
    }
    regs->ds = psp;
    regs->es = psp;
    regs->eflags = FIRST_FLAGS;
    regs->ecx = ENTRY_CX;
    regs->edx = psp;
    regs->esi = regs->eip;
    regs->edi = regs->esp;
    regs->ebp = ENTRY_BP;

    return DosLoadOk;
}

dos_load_error_t dos_image_overlay(Vm *vm, const DosImage *image, bool mz, uint16_t segment,
                                   uint16_t factor)
{
    MzHeader header;
    dos_load_error_t loaded;

    if (!mz) {
        return image->size > COM_MAX ? DosLoadTooBig
                                     : copy_file(vm, image, 0, image->size, segment);
    }
    if (!read_mz(image, &header)) {
        return DosLoadBadHeader;
    }
    loaded = copy_file(vm, image, header.module, header.module_size, segment);

    return loaded == DosLoadOk ? relocate(vm, image, &header, segment, factor) : loaded;
}

/* The standard handles: CON for input, output and errors, then AUX and PRN, the rest free. */
static void standard_handles(uint8_t *handles)
{
    static const uint8_t first[5] = {0x01, 0x01, 0x01, 0x00, 0x02};

    fill(handles, 0xFF, DOS_HANDLES);
    copy(handles, first, sizeof(first));
}

void dos_psp_blank_fcb(uint8_t *fcb)
{
    fill(fcb, 0, DOS_FCB_SIZE);
    fill(fcb + 1, ' ', 11);
}

dos_load_error_t dos_load(Vm *vm, const DosProgram *program, DosLoaded *loaded_out)
{
    DosImage image = {read_memory, (void *) program, program->image_size};
    uint32_t environment = paragraphs_of(environment_size(program));
    DosNeeds needs;
    DosPsp fields;

    if (environment * PARAGRAPH > ENVIRONMENT_MAX) {
        return DosLoadTooBig;
    }

    uint16_t psp = (uint16_t) (DOS_ENVIRONMENT_SEGMENT + environment + 1U);

    if (!lay_vectors(vm) || !lay_parent(vm) || !lay_environment(vm, program) ||
        !lay_arena(vm, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U), ARENA_MORE, psp,
                   (uint16_t) environment)) {
        return DosLoadNoMemory;
    }

    dos_load_error_t loaded = dos_image_needs(&image, program->mz, &needs);

    if (loaded != DosLoadOk) {
        return loaded;
    }

    uint16_t top = dos_image_top(&needs, program->mz, psp, DOS_MEMORY_TOP);

    if (top == 0) {
        return DosLoadTooBig;
    }
    loaded = dos_image_load(vm, &image, program->mz, psp, top, &loaded_out->regs);
    if (loaded != DosLoadOk) {
        return loaded;
    }

    /* The program's block, then what is left free, if anything is. */
    bool rest = top < DOS_MEMORY_TOP;
    uint32_t length = text_length(program->tail);

    if (length > COMMAND_TAIL_MAX) {
        length = COMMAND_TAIL_MAX;
    }
    fields.top = top;
    fields.parent = DOS_PARENT_PSP;
    fields.environment = DOS_ENVIRONMENT_SEGMENT;
    fields.terminate = ((uint32_t) DOS_STUB_SEGMENT << 16) | (0x22U * 2U);
    fields.control_c = ((uint32_t) DOS_STUB_SEGMENT << 16) | (0x23U * 2U);
    fields.critical = ((uint32_t) DOS_STUB_SEGMENT << 16) | (0x24U * 2U);
    standard_handles(fields.handles);
    dos_psp_blank_fcb(fields.fcbs[0]);
    dos_psp_blank_fcb(fields.fcbs[1]);
    fill(fields.tail, 0, sizeof(fields.tail));
    fields.tail[0] = (uint8_t) length;
    copy(&fields.tail[1], (const uint8_t *) program->tail, length);
    fields.tail[1 + length] = 0x0D;
    if (!lay_arena(vm, (uint16_t) (psp - 1U), rest ? ARENA_MORE : ARENA_LAST, psp,
                   (uint16_t) (top - psp)) ||
        !dos_arena_name(vm, (uint16_t) (psp - 1U), program->path) ||
        (rest &&
         !lay_arena(vm, top, ARENA_LAST, ARENA_FREE, (uint16_t) (DOS_MEMORY_TOP - top - 1U))) ||
        !dos_psp_lay(vm, psp, &fields)) {
        return DosLoadNoMemory;
    }
    loaded_out->psp = psp;

    return DosLoadOk;
}
