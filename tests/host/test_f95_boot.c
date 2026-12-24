/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>
#include <stdint.h>

#include "boot_info.h"
#include "f95_elf.h"
#include "f95_info.h"
#include "f95_layout.h"
#include "f95_list.h"
#include "f95_vectors.h"
#include "multiboot1.h"
#include "physmap.h"

#define FOLDER "C:\\WINDOWS\\SYSTEM\\F95\\"

static const char good_list[] = "# What F95 starts.\r\n"
                                "kernel KERNEL.ELF exit=qemu\r\n"
                                "\r\n"
                                "module INIT.EXE INIT.EXE\r\n"
                                "  module   START.LST   START.LST  \n"
                                "MODULE builtin.dll BUILTIN COMDLG32.DLL\r\n"
                                "module EMPTY.TXT\r\n";

static void check_list_read(void)
{
    F95List list;
    uint32_t line = 99;

    host_expect("list.good",
                f95_list_read(good_list, sizeof(good_list) - 1, &list, &line) == F95ListOk);
    host_expect_u32("list.good_line", line, 0);
    host_expect_string("list.kernel", list.kernel, "KERNEL.ELF");
    host_expect_string("list.words", list.words, "exit=qemu");
    host_expect_u32("list.modules", list.modules_len, 4);
    host_expect_string("list.module0", list.modules[0].file, "INIT.EXE");
    host_expect_string("list.module0_line", list.modules[0].line, "INIT.EXE");
    host_expect_string("list.module1_trimmed", list.modules[1].line, "START.LST");
    host_expect_string("list.module2_case", list.modules[2].file, "builtin.dll");
    host_expect_string("list.module2_line", list.modules[2].line, "BUILTIN COMDLG32.DLL");
    host_expect_string("list.module3_no_line", list.modules[3].line, "");
}

static f95_list_result_t read_text(const char *text, uint32_t *line)
{
    static F95List list;

    return f95_list_read(text, (uint32_t) strlen(text), &list, line);
}

static void check_list_refusals(void)
{
    uint32_t line = 0;
    char long_line[400];
    char many[64 * 24];

    host_expect("list.no_kernel", read_text("module A.EXE A.EXE\n", &line) == F95ListNoKernel);
    host_expect_u32("list.no_kernel_line", line, 0);
    host_expect("list.second_kernel",
                read_text("kernel A.ELF\nkernel B.ELF\n", &line) == F95ListSecondKernel);
    host_expect_u32("list.second_kernel_line", line, 2);
    host_expect("list.unknown",
                read_text("kernel A.ELF\n\nmodul B.EXE\n", &line) == F95ListUnknownLine);
    host_expect_u32("list.unknown_line", line, 3);
    host_expect("list.no_file", read_text("kernel\n", &line) == F95ListNoFile);
    host_expect("list.path", read_text("kernel C:\\A.ELF\n", &line) == F95ListBadFile);
    host_expect("list.slash", read_text("kernel A/B.ELF\n", &line) == F95ListBadFile);
    host_expect("list.long_name", read_text("kernel ABCDEFGHI.ELF\n", &line) == F95ListBadFile);
    host_expect("list.long_extension", read_text("kernel A.ELFX\n", &line) == F95ListBadFile);
    host_expect("list.two_dots", read_text("kernel A.B.C\n", &line) == F95ListBadFile);
    host_expect("list.bare_dot", read_text("kernel .ELF\n", &line) == F95ListBadFile);
    host_expect("list.trailing_dot", read_text("kernel A.\n", &line) == F95ListBadFile);

    strcpy(long_line, "kernel A.ELF\nmodule B.EXE ");
    memset(long_line + strlen(long_line), 'x', 256);
    long_line[26 + 256] = '\n';
    long_line[26 + 257] = '\0';
    host_expect("list.line_too_long", read_text(long_line, &line) == F95ListTooLong);
    host_expect_u32("list.line_too_long_line", line, 2);

    strcpy(many, "kernel A.ELF\n");
    for (int i = 0; i <= F95_LIST_MODULES_MAX; i++) {
        strcat(many, "module B.EXE B.EXE\n");
    }
    host_expect("list.too_many", read_text(many, &line) == F95ListTooManyModules);
    host_expect_u32("list.too_many_line", line, F95_LIST_MODULES_MAX + 2);
}

static void check_list_lines(void)
{
    F95List list;
    uint32_t line;
    char out[F95_LIST_COMMAND_SIZE];
    char module_out[F95_LIST_LINE_SIZE];

    (void) f95_list_read(good_list, sizeof(good_list) - 1, &list, &line);
    host_expect("list.command_fits", f95_list_command_line(FOLDER, &list, false, out, sizeof(out)));
    host_expect_string("list.command", out, FOLDER "KERNEL.ELF dos exit=qemu");
    host_expect("list.messages_fit", f95_list_command_line(FOLDER, &list, true, out, sizeof(out)));
    host_expect_string("list.command_messages", out, FOLDER "KERNEL.ELF dos messages exit=qemu");
    host_expect("list.module_fits",
                f95_list_module_line(FOLDER, &list.modules[2], module_out, sizeof(module_out)));
    host_expect_string("list.module_line", module_out, FOLDER "builtin.dll BUILTIN COMDLG32.DLL");
    host_expect("list.empty_line_fits",
                f95_list_module_line(FOLDER, &list.modules[3], module_out, sizeof(module_out)));
    host_expect_string("list.empty_line", module_out, FOLDER "EMPTY.TXT");

    list.words[0] = '\0';
    host_expect("list.no_words", f95_list_command_line(FOLDER, &list, false, out, sizeof(out)));
    host_expect_string("list.command_no_words", out, FOLDER "KERNEL.ELF dos");

    /* 127 characters fit the kernel's 128 bytes; 128 do not. */
    memset(list.words, 'w', 127 - (strlen(FOLDER) + strlen("KERNEL.ELF dos ")));
    list.words[127 - (strlen(FOLDER) + strlen("KERNEL.ELF dos "))] = '\0';
    host_expect("list.command_127", f95_list_command_line(FOLDER, &list, false, out, sizeof(out)));
    host_expect_u32("list.command_127_length", (uint32_t) strlen(out), 127);
    strcat(list.words, "w");
    host_expect("list.command_128", !f95_list_command_line(FOLDER, &list, false, out, sizeof(out)));
}

static bool asked(const char *tail)
{
    return f95_list_messages_asked(tail, (uint32_t) strlen(tail));
}

static void check_list_messages(void)
{
    host_expect("list.asked", asked(" /messages"));
    host_expect("list.asked_capitals", asked(" /MESSAGES "));
    host_expect("list.asked_last", asked(" /x\t/Messages"));
    host_expect("list.asked_nothing", !asked(""));
    host_expect("list.asked_blanks", !asked("  "));
    host_expect("list.asked_no_slash", !asked(" messages"));
    host_expect("list.asked_longer", !asked(" /messages2"));
    host_expect("list.asked_shorter", !asked(" /message"));
    /* What lies past the length is no part of the command line. */
    host_expect("list.asked_cut", !f95_list_messages_asked(" /messages", 9));
}

/* An ELF32 image of the test's own: its header, its program headers, a Multiboot header. */
static uint8_t image[F95_ELF_HEAD_SIZE];

static void put_u16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put_u32(uint8_t *at, uint32_t value)
{
    put_u16(at, value);
    put_u16(at + 2, value >> 16);
}

static uint32_t get_u32(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

static void put_segment(uint32_t index, uint32_t type, uint32_t offset, uint32_t address,
                        uint32_t file_size, uint32_t memory_size)
{
    uint8_t *header = image + 52 + index * 32;

    put_u32(header, type);
    put_u32(header + 4, offset);
    put_u32(header + 8, address + 0xC0000000U);
    put_u32(header + 12, address);
    put_u32(header + 16, file_size);
    put_u32(header + 20, memory_size);
}

/* Multiboot header at 0x1000: page-aligned modules, a memory map and 640x480x32 if video. */
static void put_multiboot(uint32_t offset, uint32_t flags)
{
    put_u32(image + offset, 0x1BADB002U);
    put_u32(image + offset + 4, flags);
    put_u32(image + offset + 8, 0U - 0x1BADB002U - flags);
    put_u32(image + offset + 32, 0);
    put_u32(image + offset + 36, 640);
    put_u32(image + offset + 40, 480);
    put_u32(image + offset + 44, 32);
}

static void make_image(void)
{
    memset(image, 0, sizeof(image));
    image[0] = 0x7F;
    image[1] = 'E';
    image[2] = 'L';
    image[3] = 'F';
    image[4] = 1;
    image[5] = 1;
    put_u16(image + 16, 2);
    put_u16(image + 18, 3);
    put_u32(image + 24, 0x0010000CU);
    put_u32(image + 28, 52);
    put_u16(image + 42, 32);
    put_u16(image + 44, 4);
    /* Out of order on purpose, a note between them and a segment with nothing in memory. */
    put_segment(0, 1, 0x3000, 0x00103000U, 0x1001, 0x5000);
    put_segment(1, 4, 0x0, 0x0, 0x20, 0x20);
    put_segment(2, 1, 0x1000, 0x00100000U, 0x2000, 0x2000);
    put_segment(3, 1, 0x5000, 0x00200000U, 0, 0);
    put_multiboot(0x1000, 0x00000007U);
}

static void check_elf(void)
{
    F95Kernel kernel;

    make_image();
    host_expect("elf.good", f95_elf_read(image, sizeof(image), &kernel) == F95ElfOk);
    host_expect_u32("elf.entry", kernel.entry, 0x0010000CU);
    host_expect_u32("elf.segments", kernel.segments_len, 2);
    host_expect_u32("elf.sorted_first", kernel.segments[0].address, 0x00100000U);
    host_expect_u32("elf.physical_not_virtual", kernel.segments[1].address, 0x00103000U);
    host_expect_u32("elf.offset", kernel.segments[1].offset, 0x3000);
    host_expect_u32("elf.file_size", kernel.segments[1].file_size, 0x1001);
    host_expect_u32("elf.memory_size", kernel.segments[1].memory_size, 0x5000);
    host_expect("elf.video", kernel.video.wanted);
    host_expect_u32("elf.video_width", kernel.video.width, 640);
    host_expect_u32("elf.video_height", kernel.video.height, 480);
    host_expect_u32("elf.video_depth", kernel.video.depth, 32);

    make_image();
    put_multiboot(0x1000, 0x00000003U);
    host_expect("elf.serial", f95_elf_read(image, sizeof(image), &kernel) == F95ElfOk);
    host_expect("elf.serial_no_video", !kernel.video.wanted);

    make_image();
    put_u32(image + 0x1000 + 32, 1);
    host_expect("elf.text_mode", f95_elf_read(image, sizeof(image), &kernel) == F95ElfOk);
    host_expect("elf.text_mode_no_video", !kernel.video.wanted);

    make_image();
    image[1] = 'X';
    host_expect("elf.not_elf", f95_elf_read(image, sizeof(image), &kernel) == F95ElfNotElf);
    host_expect("elf.short", f95_elf_read(image, 40, &kernel) == F95ElfNotElf);

    make_image();
    image[4] = 2;
    host_expect("elf.64_bit", f95_elf_read(image, sizeof(image), &kernel) == F95ElfNotI386);

    make_image();
    put_u16(image + 18, 62);
    host_expect("elf.x86_64", f95_elf_read(image, sizeof(image), &kernel) == F95ElfNotI386);

    make_image();
    put_u16(image + 16, 3);
    host_expect("elf.shared_object",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfNotExecutable);

    make_image();
    put_u32(image + 28, sizeof(image) - 64);
    host_expect("elf.headers_outside",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfHeadersOutside);

    make_image();
    put_segment(2, 1, 0x1000, 0x00103000U, 0x1000, 0x1000);
    host_expect("elf.overlap", f95_elf_read(image, sizeof(image), &kernel) == F95ElfOverlap);

    make_image();
    put_segment(2, 1, 0x1000, 0x00080000U, 0x1000, 0x1000);
    host_expect("elf.below_1mib", f95_elf_read(image, sizeof(image), &kernel) == F95ElfBelowOneMiB);

    make_image();
    put_segment(2, 1, 0x1000, 0x00100000U, 0x3000, 0x2000);
    host_expect("elf.file_past_memory",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfBadSegment);

    make_image();
    put_u32(image + 24, 0x00300000U);
    host_expect("elf.entry_outside",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfEntryOutside);

    make_image();
    put_u32(image + 0x1000, 0);
    host_expect("elf.no_multiboot",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfNoMultiboot);

    make_image();
    put_u32(image + 0x1000 + 8, 0);
    host_expect("elf.bad_checksum",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfNoMultiboot);

    make_image();
    put_multiboot(0x1000, 0x00000007U | (1U << 16));
    host_expect("elf.aout_kludge",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfUnsupported);

    make_image();
    put_multiboot(0x1000, 0x00000007U | (1U << 5));
    host_expect("elf.unknown_requirement",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfUnsupported);

    /* A header whose video fields lie past what was read. */
    make_image();
    memset(image + 0x1000, 0, 48);
    put_multiboot(sizeof(image) - 16, 0x00000007U);
    host_expect("elf.video_outside",
                f95_elf_read(image, sizeof(image), &kernel) == F95ElfHeadersOutside);
}

static void check_layout(void)
{
    F95Kernel kernel;
    F95Layout layout;
    uint32_t sizes[3] = {0x1234, 0, 0x2000};
    uint32_t staging = 0;

    make_image();
    (void) f95_elf_read(image, sizeof(image), &kernel);
    host_expect("layout.place", f95_layout_place(&kernel, sizes, 3, &layout));
    host_expect_u32("layout.base", layout.base, 0x00100000U);
    host_expect_u32("layout.kernel_end", layout.kernel_end, 0x00108000U);
    host_expect_u32("layout.first_module", layout.module_start[0], 0x00108000U);
    host_expect_u32("layout.first_module_end", layout.module_end[0], 0x00109234U);
    host_expect_u32("layout.empty_module", layout.module_start[1], 0x0010A000U);
    host_expect_u32("layout.empty_module_end", layout.module_end[1], 0x0010A000U);
    host_expect_u32("layout.third_module", layout.module_start[2], 0x0010A000U);
    host_expect_u32("layout.end", layout.end, 0x0010C000U);

    /* XMS's block just above the HMA: the staging moves above the layout. */
    host_expect("layout.staging_fits",
                f95_layout_staging(&layout, 0x00110000U, 0x00200000U, &staging));
    host_expect_u32("layout.staging_above", staging, 0x00110000U);
    host_expect("layout.staging_low_block",
                f95_layout_staging(&layout, 0x00101000U, 0x00200000U, &staging));
    host_expect_u32("layout.staging_page", staging, 0x0010C000U);
    host_expect("layout.staging_short",
                !f95_layout_staging(&layout, 0x00110000U, 0x0011B000U, &staging));
    host_expect("layout.staging_exact",
                f95_layout_staging(&layout, 0x00110000U, 0x0011C000U, &staging));

    kernel.segments[1].memory_size = 0xFFFFFFFFU - kernel.segments[1].address;
    host_expect("layout.past_4gib", !f95_layout_place(&kernel, sizes, 3, &layout));
}

static void check_available(void)
{
    F95Region regions[4] = {
        {0x00000000U, 0, 0x0009FC00U, 0, 1},
        {0x00100000U, 0, 0x00F00000U, 0, 1},
        {0x01000000U, 0, 0x03000000U, 0, 1},
        {0x000F0000U, 0, 0x00010000U, 0, 2},
    };

    host_expect("available.split", f95_layout_available(regions, 4, 0x00F00000U, 0x02000000U));
    host_expect("available.hole", !f95_layout_available(regions, 4, 0x0009F000U, 0x00101000U));
    host_expect("available.reserved", !f95_layout_available(regions, 4, 0x000F0000U, 0x000F1000U));
    host_expect("available.past_end", !f95_layout_available(regions, 4, 0x03000000U, 0x04000001U));

    F95Region high[1] = {{0x00100000U, 0, 0xFFFFFFFFU, 1, 1}};

    host_expect("available.past_4gib", f95_layout_available(high, 1, 0x00100000U, 0xFFFFF000U));
}

/* Low memory as the kernel's parser reads it: physical address X is low[X]. */
static uint8_t low[0x10000];
static BootInfo info;

static void check_sized_regions(void)
{
    F95Region regions[F95_SIZED_REGIONS];
    uint32_t count = f95_layout_sized_regions(639, 15360, 2000, regions);

    host_expect("layout.sized_three", count == 3);
    host_expect("layout.sized_conventional", regions[0].base_low == 0 &&
                                                 regions[0].length_low == 639U * 1024U &&
                                                 regions[0].type == F95_REGION_AVAILABLE);
    host_expect("layout.sized_below_16m",
                regions[1].base_low == 0x100000U && regions[1].length_low == 15360U * 1024U);
    host_expect("layout.sized_above_16m",
                regions[2].base_low == 0x1000000U && regions[2].length_low == 2000U * 0x10000U);
    count = f95_layout_sized_regions(640, 64512, 0, regions);
    host_expect("layout.sized_old_bios", count == 2 && regions[1].length_low == 64512U * 1024U);
    host_expect("layout.sized_kernel_fits",
                f95_layout_available(regions, count, 0x100000U, 0x400000U));
    count = f95_layout_sized_regions(640, 15360, 0xFFFFU, regions);
    host_expect("layout.sized_below_4g",
                count == 3 && regions[2].base_low + regions[2].length_low > regions[2].base_low);
}

static void check_info(void)
{
    F95Framebuffer framebuffer = {0xFD000000U, 2560, 640, 480, 32, 16, 8, 8, 8, 0, 8};
    F95Region regions[2] = {
        {0x00000000U, 0, 0x0009FC00U, 0, 1},
        {0x00100000U, 0, 0x03F00000U, 0, 1},
    };
    F95InfoParts parts = {0x2000, 0x3000,      2, 0x4000, 2 * F95_INFO_REGION_SIZE,
                          0x5000, &framebuffer};
    uint8_t *block = low + 0x1000;
    char line[F95_LIST_COMMAND_SIZE];

    memset(low, 0, sizeof(low));
    strcpy((char *) low + 0x2000, FOLDER "KERNEL.ELF dos");
    strcpy((char *) low + 0x2100, FOLDER "INIT.EXE INIT.EXE");
    strcpy((char *) low + 0x2200, FOLDER "BUILTIN.DLL BUILTIN COMDLG32.DLL");
    strcpy((char *) low + 0x5000, "F95");
    f95_info_module(low + 0x3000, 0x00200000U, 0x00201234U, 0x2100);
    f95_info_module(low + 0x3010, 0x00202000U, 0x00203000U, 0x2200);
    f95_info_region(low + 0x4000, &regions[0]);
    f95_info_region(low + 0x4000 + F95_INFO_REGION_SIZE, &regions[1]);
    f95_info_block(block, &parts);

    host_expect_u32("info.flags", get_u32(block), 0x0000124CU);
    host_expect_u32("info.framebuffer_address", get_u32(block + 88), 0xFD000000U);
    host_expect_u32("info.framebuffer_high", get_u32(block + 92), 0);
    host_expect_u32("info.pitch", get_u32(block + 96), 2560);
    host_expect_u32("info.width", get_u32(block + 100), 640);
    host_expect_u32("info.height", get_u32(block + 104), 480);
    host_expect_u32("info.depth_and_type", block[108] | ((uint32_t) block[109] << 8), 0x0120);
    host_expect_u32("info.colours_at_112", get_u32(block + 112), 0x08080810U);
    host_expect_u32("info.colours_blue", block[116] | ((uint32_t) block[117] << 8), 0x0800);
    host_expect_u32("info.loader_name", get_u32(block + 64), 0x5000);

    /* The kernel's own parser over the same bytes. */
    physmap_set_offset((uintptr_t) low);
    host_expect("info.kernel_reads",
                multiboot1_read_boot_info(0x2BADB002U, 0x1000, &info) == Multiboot1Ok);
    host_expect_u32("info.kernel_modules", info.modules_len + (info.has_builtin ? 1 : 0), 2);
    host_expect_u32("info.kernel_module_start", info.modules[0].start, 0x00200000U);
    host_expect_u32("info.kernel_module_end", info.modules[0].end, 0x00201234U);
    host_expect_string("info.kernel_module_line", info.modules[0].name, FOLDER "INIT.EXE INIT.EXE");
    host_expect("info.kernel_builtin", info.has_builtin);
    host_expect_u32("info.kernel_builtin_start", info.builtin.start, 0x00202000U);
    host_expect_u32("info.kernel_regions", info.memory_regions_len, 2);
    host_expect_u64("info.kernel_region_length", info.memory_regions[1].length, 0x03F00000U);
    host_expect("info.kernel_command", multiboot1_copy_command_line(0x1000, line, sizeof(line)));
    host_expect_string("info.kernel_command_line", line, FOLDER "KERNEL.ELF dos");

    /* Nothing given, nothing flagged. */
    F95InfoParts bare = {0x2000, 0, 0, 0, 0, 0, NULL};

    f95_info_block(block, &bare);
    host_expect_u32("info.bare_flags", get_u32(block), 0x0000000CU);
    host_expect("info.bare_no_map",
                multiboot1_read_boot_info(0x2BADB002U, 0x1000, &info) == Multiboot1NoMemoryMap);
    physmap_set_offset(0);
}

/* What FreeDOS and MS-DOS 7.1 had at 0070:0100 on QEMU's PC, byte for byte. */
static const uint8_t dos_vectors[F95_VECTORS_SIZE] = {
    0x10, 0x3F, 0x56, 0x00, 0xC0, 0x13, 0xFE, 0xE3, 0x00, 0xF0, 0x15, 0x59, 0xF8,
    0x00, 0xF0, 0x19, 0xF2, 0xE6, 0x00, 0xF0, 0x1B, 0x53, 0xFF, 0x00, 0xF0,
};

static void check_vectors(void)
{
    F95Vector out[F95_VECTORS_COUNT];
    uint8_t table[F95_VECTORS_SIZE];

    host_expect_u32("vectors.all", f95_vectors_read(dos_vectors, out), 5);
    host_expect_u32("vectors.video", out[0].number, 0x10);
    host_expect_u32("vectors.video_handler", out[0].handler, 0xC000563FU);
    host_expect_u32("vectors.last", out[4].number, 0x1B);
    host_expect_u32("vectors.last_handler", out[4].handler, 0xF000FF53U);

    /* A boot loader's INT 13h, in memory, is not the BIOS's: the others are given all the same. */
    memcpy(table, dos_vectors, sizeof(table));
    table[8] = 0x00;
    table[9] = 0x9F;
    host_expect_u32("vectors.in_memory", f95_vectors_read(table, out), 4);
    host_expect_u32("vectors.in_memory_next", out[1].number, 0x15);

    /* Just below the ROMs, their first byte, their last, and past 1 MiB. */
    memcpy(table, dos_vectors, sizeof(table));
    memcpy(table + 1, "\x0F\x00\xFF\xBF", 4);
    memcpy(table + 6, "\x00\x00\x00\xC0", 4);
    memcpy(table + 11, "\x0F\x00\xFF\xFF", 4);
    memcpy(table + 16, "\x10\x00\xFF\xFF", 4);
    host_expect_u32("vectors.bounds", f95_vectors_read(table, out), 3);
    host_expect_u32("vectors.bounds_first", out[0].number, 0x13);
    host_expect_u32("vectors.bounds_last", out[1].number, 0x15);

    memcpy(table, dos_vectors, sizeof(table));
    table[20] = 0x1C;
    host_expect_u32("vectors.another_table", f95_vectors_read(table, out), 0);
}

void test_f95_boot(void)
{
    check_vectors();
    check_list_read();
    check_list_refusals();
    check_list_lines();
    check_list_messages();
    check_elf();
    check_layout();
    check_available();
    check_sized_regions();
    check_info();
}
