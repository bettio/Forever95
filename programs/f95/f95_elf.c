/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "f95_elf.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* The ELF32 header's fields, by offset (the System V ABI's Elf32_Ehdr). */
#define ELF_CLASS_OFFSET 4
#define ELF_DATA_OFFSET 5
#define ELF_TYPE_OFFSET 16
#define ELF_MACHINE_OFFSET 18
#define ELF_ENTRY_OFFSET 24
#define ELF_PHOFF_OFFSET 28
#define ELF_PHENTSIZE_OFFSET 42
#define ELF_PHNUM_OFFSET 44
#define ELF_HEADER_SIZE 52

#define ELF_CLASS_32 1
#define ELF_DATA_LITTLE 1
#define ELF_TYPE_EXECUTABLE 2
#define ELF_MACHINE_386 3

/* A program header's fields (Elf32_Phdr). */
#define PH_TYPE_OFFSET 0
#define PH_OFFSET_OFFSET 4
#define PH_PADDR_OFFSET 12
#define PH_FILESZ_OFFSET 16
#define PH_MEMSZ_OFFSET 20
#define PH_SIZE 32
#define PH_TYPE_LOAD 1

/* The Multiboot header: the magic, its flags and checksum, then its video request. */
#define MULTIBOOT_MAGIC 0x1BADB002U
#define MULTIBOOT_ALIGN 4
#define MULTIBOOT_FLAGS_OFFSET 4
#define MULTIBOOT_CHECKSUM_OFFSET 8
#define MULTIBOOT_MODE_TYPE_OFFSET 32
#define MULTIBOOT_WIDTH_OFFSET 36
#define MULTIBOOT_HEIGHT_OFFSET 40
#define MULTIBOOT_DEPTH_OFFSET 44
#define MULTIBOOT_HEADER_SIZE 48
/*
 * The low sixteen flags are requirements a loader must meet or refuse. F95
 * meets three: modules on page boundaries, a memory map, a video mode.
 */
#define MULTIBOOT_REQUIRED_FLAGS 0x0000FFFFU
#define MULTIBOOT_KNOWN_FLAGS 0x00000007U
#define MULTIBOOT_WANT_VIDEO (1U << 2)
/* The a.out kludge's addresses would place the image other than its ELF headers do. */
#define MULTIBOOT_AOUT_KLUDGE (1U << 16)
#define MULTIBOOT_MODE_LINEAR 0

static uint32_t read_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t read_u32(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

static f95_elf_result_t read_multiboot(const uint8_t *head, uint32_t head_size, F95Video *video)
{
    video->wanted = false;
    video->width = 0;
    video->height = 0;
    video->depth = 0;

    for (uint32_t offset = 0; offset + MULTIBOOT_CHECKSUM_OFFSET + 4 <= head_size;
         offset += MULTIBOOT_ALIGN) {
        const uint8_t *header = head + offset;
        uint32_t flags = read_u32(header + MULTIBOOT_FLAGS_OFFSET);

        if (read_u32(header) != MULTIBOOT_MAGIC ||
            MULTIBOOT_MAGIC + flags + read_u32(header + MULTIBOOT_CHECKSUM_OFFSET) != 0) {
            continue;
        }
        if ((flags & MULTIBOOT_REQUIRED_FLAGS & ~MULTIBOOT_KNOWN_FLAGS) != 0 ||
            (flags & MULTIBOOT_AOUT_KLUDGE) != 0) {
            return F95ElfUnsupported;
        }
        if ((flags & MULTIBOOT_WANT_VIDEO) == 0) {
            return F95ElfOk;
        }
        if (offset + MULTIBOOT_HEADER_SIZE > head_size) {
            return F95ElfHeadersOutside;
        }
        /* A text mode needs nothing from F95: DOS left one. */
        if (read_u32(header + MULTIBOOT_MODE_TYPE_OFFSET) == MULTIBOOT_MODE_LINEAR) {
            video->wanted = true;
            video->width = read_u32(header + MULTIBOOT_WIDTH_OFFSET);
            video->height = read_u32(header + MULTIBOOT_HEIGHT_OFFSET);
            video->depth = read_u32(header + MULTIBOOT_DEPTH_OFFSET);
        }
        return F95ElfOk;
    }

    return F95ElfNoMultiboot;
}

static f95_elf_result_t read_segment(const uint8_t *header, F95Segment *segment)
{
    segment->offset = read_u32(header + PH_OFFSET_OFFSET);
    segment->address = read_u32(header + PH_PADDR_OFFSET);
    segment->file_size = read_u32(header + PH_FILESZ_OFFSET);
    segment->memory_size = read_u32(header + PH_MEMSZ_OFFSET);

    if (segment->file_size > segment->memory_size ||
        segment->offset + segment->file_size < segment->offset ||
        segment->address + segment->memory_size < segment->address) {
        return F95ElfBadSegment;
    }
    if (segment->address < F95_ELF_LOWEST_ADDRESS) {
        return F95ElfBelowOneMiB;
    }

    return F95ElfOk;
}

/* In rising address order, so each segment can be checked against the next. */
static void sort_segments(F95Kernel *kernel)
{
    for (uint32_t i = 1; i < kernel->segments_len; i++) {
        F95Segment moving = kernel->segments[i];
        uint32_t j = i;

        while (j > 0 && kernel->segments[j - 1].address > moving.address) {
            kernel->segments[j] = kernel->segments[j - 1];
            j--;
        }
        kernel->segments[j] = moving;
    }
}

static f95_elf_result_t check_segments(const F95Kernel *kernel)
{
    bool entry_inside = false;

    for (uint32_t i = 0; i < kernel->segments_len; i++) {
        const F95Segment *segment = &kernel->segments[i];
        uint32_t end = segment->address + segment->memory_size;

        if (i + 1 < kernel->segments_len && end > kernel->segments[i + 1].address) {
            return F95ElfOverlap;
        }
        if (kernel->entry >= segment->address && kernel->entry < end) {
            entry_inside = true;
        }
    }

    return entry_inside ? F95ElfOk : F95ElfEntryOutside;
}

f95_elf_result_t f95_elf_read(const uint8_t *head, uint32_t head_size, F95Kernel *out)
{
    out->entry = 0;
    out->segments_len = 0;

    if (head_size < ELF_HEADER_SIZE || head[0] != 0x7F || head[1] != 'E' || head[2] != 'L' ||
        head[3] != 'F') {
        return F95ElfNotElf;
    }
    if (head[ELF_CLASS_OFFSET] != ELF_CLASS_32 || head[ELF_DATA_OFFSET] != ELF_DATA_LITTLE ||
        read_u16(head + ELF_MACHINE_OFFSET) != ELF_MACHINE_386) {
        return F95ElfNotI386;
    }
    if (read_u16(head + ELF_TYPE_OFFSET) != ELF_TYPE_EXECUTABLE) {
        return F95ElfNotExecutable;
    }

    uint32_t phoff = read_u32(head + ELF_PHOFF_OFFSET);
    uint32_t entry_size = read_u16(head + ELF_PHENTSIZE_OFFSET);
    uint32_t count = read_u16(head + ELF_PHNUM_OFFSET);

    if (entry_size < PH_SIZE || phoff > head_size || count > (head_size - phoff) / entry_size) {
        return F95ElfHeadersOutside;
    }

    out->entry = read_u32(head + ELF_ENTRY_OFFSET);
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *header = head + phoff + i * entry_size;

        if (read_u32(header + PH_TYPE_OFFSET) != PH_TYPE_LOAD ||
            read_u32(header + PH_MEMSZ_OFFSET) == 0) {
            continue;
        }
        if (out->segments_len == F95_ELF_SEGMENTS_MAX) {
            return F95ElfTooManySegments;
        }

        f95_elf_result_t result = read_segment(header, &out->segments[out->segments_len]);

        if (result != F95ElfOk) {
            return result;
        }
        out->segments_len++;
    }
    if (out->segments_len == 0) {
        return F95ElfNoSegments;
    }
    sort_segments(out);

    f95_elf_result_t result = check_segments(out);

    if (result != F95ElfOk) {
        return result;
    }

    return read_multiboot(head, head_size, &out->video);
}
