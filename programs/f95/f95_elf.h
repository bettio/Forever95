/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The kernel as F95 loads it: what a Multiboot loader reads of an ELF32
 * image, from the file's first bytes, before reading the rest. The segments
 * go to their physical addresses, as GRUB places them, and the Multiboot
 * header says whether the kernel wants a graphics mode.
 */

#ifndef _F95_ELF_H_
#define _F95_ELF_H_

#include <stdbool.h>
#include <stdint.h>

/* A Multiboot loader looks for the header in the image's first 8 KiB. */
#define F95_ELF_HEAD_SIZE 8192
#define F95_ELF_SEGMENTS_MAX 8
/* A kernel below 1 MiB would land on the DOS that is still loading it. */
#define F95_ELF_LOWEST_ADDRESS 0x00100000U

typedef struct F95Segment
{
    uint32_t offset;
    uint32_t address;
    uint32_t file_size;
    uint32_t memory_size;
} F95Segment;

typedef struct F95Video
{
    bool wanted;
    uint32_t width;
    uint32_t height;
    uint32_t depth;
} F95Video;

typedef struct F95Kernel
{
    uint32_t entry;
    F95Segment segments[F95_ELF_SEGMENTS_MAX];
    uint32_t segments_len;
    F95Video video;
} F95Kernel;

typedef enum
{
    F95ElfOk,
    F95ElfNotElf,
    F95ElfNotI386,
    F95ElfNotExecutable,
    F95ElfHeadersOutside,
    F95ElfTooManySegments,
    F95ElfNoSegments,
    F95ElfBadSegment,
    F95ElfBelowOneMiB,
    F95ElfOverlap,
    F95ElfEntryOutside,
    F95ElfNoMultiboot,
    F95ElfUnsupported
} f95_elf_result_t;

/**
 * @brief Read the kernel's headers
 *
 * @param head The file's first bytes: F95_ELF_HEAD_SIZE of them, or the whole
 *        file when it is shorter
 * @param head_size How many bytes head holds
 * @param out The entry, the loadable segments in rising address order, and
 *        the video mode the Multiboot header asks for
 * @return F95ElfOk, or why F95 cannot load it
 */
f95_elf_result_t f95_elf_read(const uint8_t *head, uint32_t head_size, F95Kernel *out);

#endif
