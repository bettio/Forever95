/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_elf.h"

#include "component_abi.h"
#include "libk.h"

#define ELF_HEADER_SIZE 52U
#define ELF_SEGMENT_SIZE 32U
#define ELF_PAGE_SIZE 0x1000U

#define ELF_CLASS_32 1U
#define ELF_DATA_LSB 1U
#define ELF_VERSION_CURRENT 1U
#define ELF_TYPE_EXEC 2U
#define ELF_MACHINE_386 3U

#define ELF_SEGMENT_NULL 0U
#define ELF_SEGMENT_LOAD 1U
#define ELF_SEGMENT_NOTE 4U
#define ELF_SEGMENT_GNU_STACK 0x6474E551U
#define ELF_SEGMENT_GNU_PROPERTY 0x6474E553U

#define ELF_FLAG_X 1U
#define ELF_FLAG_W 2U
#define ELF_FLAG_R 4U

/* Offsets in the ELF header and in a program header (System V ABI, i386). */
#define ELF_IDENT_CLASS 4U
#define ELF_IDENT_DATA 5U
#define ELF_IDENT_VERSION 6U
#define ELF_TYPE 16U
#define ELF_MACHINE 18U
#define ELF_VERSION 20U
#define ELF_ENTRY 24U
#define ELF_PHOFF 28U
#define ELF_EHSIZE 40U
#define ELF_PHENTSIZE 42U
#define ELF_PHNUM 44U

#define SEGMENT_TYPE 0U
#define SEGMENT_OFFSET 4U
#define SEGMENT_VADDR 8U
#define SEGMENT_FILESZ 16U
#define SEGMENT_MEMSZ 20U
#define SEGMENT_FLAGS 24U

/* Every field is copied out at its offset, never read through a cast (AVMCCS-M004). */
static uint32_t read_u32(const uint8_t *bytes, size_t offset)
{
    uint32_t value;

    memcpy(&value, bytes + offset, sizeof(value));

    return value;
}

static uint16_t read_u16(const uint8_t *bytes, size_t offset)
{
    uint16_t value;

    memcpy(&value, bytes + offset, sizeof(value));

    return value;
}

static component_elf_error_t read_header(const uint8_t *bytes, size_t size, uint32_t *phoff_out,
                                         uint32_t *phnum_out)
{
    if (size < ELF_HEADER_SIZE) {
        return ComponentElfTruncated;
    }
    if (bytes[0] != 0x7F || bytes[1] != 'E' || bytes[2] != 'L' || bytes[3] != 'F') {
        return ComponentElfNotElf;
    }
    if (bytes[ELF_IDENT_CLASS] != ELF_CLASS_32 || bytes[ELF_IDENT_DATA] != ELF_DATA_LSB ||
        bytes[ELF_IDENT_VERSION] != ELF_VERSION_CURRENT ||
        read_u32(bytes, ELF_VERSION) != ELF_VERSION_CURRENT) {
        return ComponentElfWrongClass;
    }
    if (read_u16(bytes, ELF_TYPE) != ELF_TYPE_EXEC) {
        return ComponentElfNotExecutable;
    }
    if (read_u16(bytes, ELF_MACHINE) != ELF_MACHINE_386) {
        return ComponentElfWrongMachine;
    }

    uint32_t phoff = read_u32(bytes, ELF_PHOFF);
    uint32_t phnum = read_u16(bytes, ELF_PHNUM);

    if (read_u16(bytes, ELF_EHSIZE) < ELF_HEADER_SIZE ||
        read_u16(bytes, ELF_PHENTSIZE) != ELF_SEGMENT_SIZE || phnum == 0 ||
        phnum > COMPONENT_ELF_SEGMENTS_MAX) {
        return ComponentElfBadHeaders;
    }
    if (phoff > size || phnum * ELF_SEGMENT_SIZE > size - phoff) {
        return ComponentElfTruncated;
    }

    *phoff_out = phoff;
    *phnum_out = phnum;

    return ComponentElfOk;
}

static component_elf_error_t read_segment(size_t size, uint32_t flags, const uint8_t *header,
                                          ComponentSegment *out)
{
    uint32_t offset = read_u32(header, SEGMENT_OFFSET);
    uint32_t address = read_u32(header, SEGMENT_VADDR);
    uint32_t file_size = read_u32(header, SEGMENT_FILESZ);
    uint32_t memory_size = read_u32(header, SEGMENT_MEMSZ);

    if (memory_size == 0 || address % ELF_PAGE_SIZE != 0 || offset % ELF_PAGE_SIZE != 0 ||
        file_size > memory_size || (flags & ~(ELF_FLAG_R | ELF_FLAG_W | ELF_FLAG_X)) != 0 ||
        (flags & ELF_FLAG_R) == 0) {
        return ComponentElfBadSegment;
    }
    if (offset > size || file_size > size - offset) {
        return ComponentElfTruncated;
    }
    if (address < COMPONENT_ARENA_BASE || address >= COMPONENT_ARENA_END ||
        memory_size > COMPONENT_ARENA_END - address) {
        return ComponentElfOutsideArena;
    }
    if ((flags & ELF_FLAG_W) != 0 && (flags & ELF_FLAG_X) != 0) {
        return ComponentElfWrittenCode;
    }

    out->address = address;
    out->memory_size = memory_size;
    out->file_offset = offset;
    out->file_size = file_size;
    out->writable = (flags & ELF_FLAG_W) != 0;
    out->executable = (flags & ELF_FLAG_X) != 0;

    return ComponentElfOk;
}

static uint32_t page_end(const ComponentSegment *segment)
{
    uint32_t end = segment->address + segment->memory_size;

    return (end + ELF_PAGE_SIZE - 1) & ~(ELF_PAGE_SIZE - 1);
}

/* Few enough to sort by insertion; the linker writes them in order anyway. */
static void sort_segments(ComponentElf *elf)
{
    for (size_t i = 1; i < elf->segments_len; i++) {
        ComponentSegment moving = elf->segments[i];
        size_t j = i;

        while (j > 0 && elf->segments[j - 1].address > moving.address) {
            elf->segments[j] = elf->segments[j - 1];
            j--;
        }
        elf->segments[j] = moving;
    }
}

component_elf_error_t component_elf_read(const uint8_t *bytes, size_t size, ComponentElf *out)
{
    ComponentElf elf;
    uint32_t phoff;
    uint32_t phnum;

    memset(&elf, 0, sizeof(elf));

    component_elf_error_t error = read_header(bytes, size, &phoff, &phnum);
    if (error != ComponentElfOk) {
        return error;
    }

    for (uint32_t i = 0; i < phnum; i++) {
        const uint8_t *header = bytes + phoff + i * ELF_SEGMENT_SIZE;
        uint32_t type = read_u32(header, SEGMENT_TYPE);

        if (type == ELF_SEGMENT_NULL || type == ELF_SEGMENT_NOTE || type == ELF_SEGMENT_GNU_STACK ||
            type == ELF_SEGMENT_GNU_PROPERTY) {
            continue;
        }
        if (type != ELF_SEGMENT_LOAD) {
            return ComponentElfRefusedSegment;
        }

        error = read_segment(size, read_u32(header, SEGMENT_FLAGS), header,
                             &elf.segments[elf.segments_len]);
        if (error != ComponentElfOk) {
            return error;
        }
        elf.segments_len++;
    }

    if (elf.segments_len == 0) {
        return ComponentElfNothingToLoad;
    }

    sort_segments(&elf);
    for (size_t i = 1; i < elf.segments_len; i++) {
        if (page_end(&elf.segments[i - 1]) > elf.segments[i].address) {
            return ComponentElfSharedPage;
        }
    }

    elf.entry = read_u32(bytes, ELF_ENTRY);
    error = ComponentElfBadEntry;
    for (size_t i = 0; i < elf.segments_len; i++) {
        const ComponentSegment *segment = &elf.segments[i];

        if (segment->executable && elf.entry >= segment->address &&
            elf.entry - segment->address < segment->memory_size) {
            error = ComponentElfOk;
        }
    }
    if (error != ComponentElfOk) {
        return error;
    }

    elf.base = elf.segments[0].address;
    elf.end = page_end(&elf.segments[elf.segments_len - 1]);
    *out = elf;

    return ComponentElfOk;
}

const char *component_elf_error_text(component_elf_error_t error)
{
    switch (error) {
    case ComponentElfOk:
        return "ok";
    case ComponentElfTruncated:
        return "truncated";
    case ComponentElfNotElf:
        return "not ELF";
    case ComponentElfWrongClass:
        return "not 32-bit little-endian ELF version 1";
    case ComponentElfNotExecutable:
        return "not an executable";
    case ComponentElfWrongMachine:
        return "not for the 80386";
    case ComponentElfBadHeaders:
        return "bad program headers";
    case ComponentElfRefusedSegment:
        return "a segment it does not load";
    case ComponentElfNothingToLoad:
        return "nothing to load";
    case ComponentElfBadSegment:
        return "a bad segment";
    case ComponentElfOutsideArena:
        return "a segment outside the arena";
    case ComponentElfWrittenCode:
        return "a segment both written and executed";
    case ComponentElfSharedPage:
        return "segments sharing a page";
    case ComponentElfBadEntry:
        return "an entry outside its code";
    }

    return "unknown";
}
