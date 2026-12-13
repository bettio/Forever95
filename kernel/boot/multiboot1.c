/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "multiboot1.h"

#include "libk.h"
#include "physmap.h"

/*
 * Field offsets within the Multiboot v1 information block. Fields are read
 * with memcpy at these offsets rather than through an overlaid struct: the
 * block is bootloader-owned external data, and nothing in the handover
 * guarantees it matches this compiler's idea of structure padding.
 */
#define INFO_FLAGS_OFFSET 0
#define INFO_CMDLINE_OFFSET 16
#define INFO_MODULES_COUNT_OFFSET 20
#define INFO_MODULES_ADDR_OFFSET 24
#define INFO_MMAP_LENGTH_OFFSET 44
#define INFO_MMAP_ADDR_OFFSET 48
#define INFO_FRAMEBUFFER_ADDR_OFFSET 88
#define INFO_FRAMEBUFFER_PITCH_OFFSET 96
#define INFO_FRAMEBUFFER_WIDTH_OFFSET 100
#define INFO_FRAMEBUFFER_HEIGHT_OFFSET 104
#define INFO_FRAMEBUFFER_BPP_OFFSET 108
#define INFO_FRAMEBUFFER_TYPE_OFFSET 109
/*
 * The Multiboot text puts the colour fields at 110, straight after the type.
 * GRUB writes its own C structure, in which they share a union with the
 * 32-bit palette address and so start at 112, the offset a loader actually
 * uses; a read at 110 finds red's position and size to be zero.
 */
#define INFO_FRAMEBUFFER_COLOR_OFFSET 112

/*
 * The information block is 120 bytes through the framebuffer fields, which is
 * everything a Multiboot v1 loader may write. Its exact length is not carried
 * anywhere in the handover, so the whole of it is recorded.
 */
#define INFO_BLOCK_SIZE 120

#define FLAG_CMDLINE (1U << 2)
#define FLAG_MODULES (1U << 3)
#define FLAG_MEMORY_MAP (1U << 6)
#define FLAG_FRAMEBUFFER (1U << 12)

#define MODULE_START_OFFSET 0
#define MODULE_END_OFFSET 4
#define MODULE_STRING_OFFSET 8
#define MODULE_RECORD_SIZE 16

/*
 * Each memory map entry starts with its own size, which counts the bytes that
 * follow it, so the next entry sits size + 4 bytes further on.
 */
#define MMAP_ENTRY_SIZE_OFFSET 0
#define MMAP_ENTRY_BASE_OFFSET 4
#define MMAP_ENTRY_LENGTH_OFFSET 12
#define MMAP_ENTRY_TYPE_OFFSET 20
#define MMAP_ENTRY_MINIMUM_SIZE 20

#define MMAP_TYPE_AVAILABLE 1

static uint32_t read_u32(uint32_t address)
{
    uint32_t value;
    memcpy(&value, phys_to_virt(address), sizeof(value));

    return value;
}

static uint64_t read_u64(uint32_t address)
{
    uint64_t value;
    memcpy(&value, phys_to_virt(address), sizeof(value));

    return value;
}

/* Whether the whole string fit: a string cut short would name something else. */
static bool copy_string(uint32_t address, char out[], size_t out_size)
{
    out[0] = '\0';
    if (address == 0) {
        return true;
    }

    const char *source = phys_to_virt(address);
    size_t i = 0;
    while (i + 1 < out_size && source[i] != '\0') {
        out[i] = source[i];
        i++;
    }
    out[i] = '\0';

    return source[i] == '\0';
}

/*
 * Where the handover was read from, as opposed to what it said. The bytes
 * stay live until the kernel has finished with the modules, and QEMU's direct
 * Multiboot path puts the module table above 1 MiB immediately behind the
 * kernel, where the allocator would otherwise be free to hand it out.
 *
 * The command line and the module name strings are not recorded, because they
 * are copied into kernel storage during this same walk and nothing allocates
 * before it finishes.
 */
static void record_bootloader_range(BootInfo *out, uint32_t base, uint32_t size)
{
    if (base == 0 || size == 0) {
        return;
    }

    if (out->bootloader_ranges_len >= BOOT_INFO_BOOTLOADER_RANGES_CAPACITY) {
        return;
    }

    PhysRange *range = &out->bootloader_ranges[out->bootloader_ranges_len];
    range->base = base;
    range->size = size;

    out->bootloader_ranges_len++;
}

/*
 * Returns false when the bootloader passed more modules than fit. The ones that
 * fit are still collected, but a module left out would surface much later as
 * a library that was never packaged, so the caller refuses the boot instead.
 * The built-in library's module is kept apart and counts against nothing
 * (ADR-252). A line cut short would name another module, or give the program
 * other arguments, and is refused the same way (ADR-355).
 */
static bool collect_modules(uint32_t info_addr, BootInfo *out, bool *lines_whole_out)
{
    uint32_t count = read_u32(info_addr + INFO_MODULES_COUNT_OFFSET);
    uint32_t table = read_u32(info_addr + INFO_MODULES_ADDR_OFFSET);
    bool all_kept = true;

    *lines_whole_out = true;
    if (table == 0) {
        return true;
    }

    record_bootloader_range(out, table, count * MODULE_RECORD_SIZE);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t record = table + (i * MODULE_RECORD_SIZE);
        BootModule module;

        module.start = read_u32(record + MODULE_START_OFFSET);
        module.end = read_u32(record + MODULE_END_OFFSET);
        if (!copy_string(read_u32(record + MODULE_STRING_OFFSET), module.name,
                         BOOT_MODULE_NAME_SIZE)) {
            *lines_whole_out = false;
        }

        if (!out->has_builtin && boot_command_names(module.name, BOOT_BUILTIN_MODULE_WORD)) {
            out->builtin = module;
            out->has_builtin = true;
        } else if (out->modules_len < BOOT_INFO_MODULES_CAPACITY) {
            out->modules[out->modules_len++] = module;
        } else {
            all_kept = false;
        }
    }

    return all_kept;
}

static void collect_memory_map(uint32_t info_addr, BootInfo *out)
{
    uint32_t length = read_u32(info_addr + INFO_MMAP_LENGTH_OFFSET);
    uint32_t table = read_u32(info_addr + INFO_MMAP_ADDR_OFFSET);

    if (table == 0 || length == 0) {
        return;
    }

    record_bootloader_range(out, table, length);

    uint32_t offset = 0;
    while (offset < length && out->memory_regions_len < BOOT_INFO_MEMORY_REGIONS_CAPACITY) {
        uint32_t entry = table + offset;
        uint32_t entry_size = read_u32(entry + MMAP_ENTRY_SIZE_OFFSET);

        if (entry_size < MMAP_ENTRY_MINIMUM_SIZE) {
            break;
        }

        MemoryRegion *region = &out->memory_regions[out->memory_regions_len];
        region->base = read_u64(entry + MMAP_ENTRY_BASE_OFFSET);
        region->length = read_u64(entry + MMAP_ENTRY_LENGTH_OFFSET);
        region->type = (read_u32(entry + MMAP_ENTRY_TYPE_OFFSET) == MMAP_TYPE_AVAILABLE)
                           ? MemoryRegionAvailable
                           : MemoryRegionReserved;

        out->memory_regions_len++;
        offset += entry_size + sizeof(uint32_t);
    }

    out->has_memory_map = out->memory_regions_len > 0;
}

#ifdef CONFIG_GUI
static uint8_t read_u8(uint32_t address)
{
    return *(const uint8_t *) phys_to_virt(address);
}

/* Only a GUI build asked for a framebuffer, so only it looks for one. */
static void collect_framebuffer(uint32_t info_addr, BootInfo *out)
{
    BootFramebuffer *framebuffer = &out->framebuffer;
    uint32_t color = info_addr + INFO_FRAMEBUFFER_COLOR_OFFSET;

    framebuffer->address = read_u64(info_addr + INFO_FRAMEBUFFER_ADDR_OFFSET);
    framebuffer->pitch = read_u32(info_addr + INFO_FRAMEBUFFER_PITCH_OFFSET);
    framebuffer->width = read_u32(info_addr + INFO_FRAMEBUFFER_WIDTH_OFFSET);
    framebuffer->height = read_u32(info_addr + INFO_FRAMEBUFFER_HEIGHT_OFFSET);
    framebuffer->bits_per_pixel = read_u8(info_addr + INFO_FRAMEBUFFER_BPP_OFFSET);
    framebuffer->type = read_u8(info_addr + INFO_FRAMEBUFFER_TYPE_OFFSET);
    framebuffer->red_shift = read_u8(color);
    framebuffer->red_bits = read_u8(color + 1);
    framebuffer->green_shift = read_u8(color + 2);
    framebuffer->green_bits = read_u8(color + 3);
    framebuffer->blue_shift = read_u8(color + 4);
    framebuffer->blue_bits = read_u8(color + 5);
    out->has_framebuffer = true;
}
#endif

bool multiboot1_is_valid_magic(uint32_t magic)
{
    return magic == MULTIBOOT1_BOOTLOADER_MAGIC;
}

bool multiboot1_copy_command_line(uint32_t info_addr, char out[], size_t out_size)
{
    if (out_size == 0) {
        return false;
    }

    out[0] = '\0';

    if (info_addr == 0) {
        return false;
    }

    uint32_t flags = read_u32(info_addr + INFO_FLAGS_OFFSET);
    if ((flags & FLAG_CMDLINE) == 0) {
        return false;
    }

    uint32_t cmdline_addr = read_u32(info_addr + INFO_CMDLINE_OFFSET);
    if (cmdline_addr == 0) {
        return false;
    }

    return copy_string(cmdline_addr, out, out_size) && out[0] != '\0';
}

bool multiboot1_command_line_fits(uint32_t info_addr, size_t size)
{
    char line[MULTIBOOT1_COMMAND_LINE_PROBE];

    if (info_addr == 0 || size > sizeof(line) ||
        (read_u32(info_addr + INFO_FLAGS_OFFSET) & FLAG_CMDLINE) == 0) {
        return true;
    }

    return copy_string(read_u32(info_addr + INFO_CMDLINE_OFFSET), line, size);
}

multiboot1_result_t multiboot1_read_boot_info(uint32_t magic, uint32_t info_addr, BootInfo *out)
{
    memset(out, 0, sizeof(*out));

    if (!multiboot1_is_valid_magic(magic)) {
        return Multiboot1BadMagic;
    }

    if (info_addr == 0) {
        return Multiboot1NoInformation;
    }

    record_bootloader_range(out, info_addr, INFO_BLOCK_SIZE);

    uint32_t flags = read_u32(info_addr + INFO_FLAGS_OFFSET);

    bool modules_fit = true;
    bool lines_whole = true;

    if ((flags & FLAG_MODULES) != 0) {
        modules_fit = collect_modules(info_addr, out, &lines_whole);
    }

    if ((flags & FLAG_MEMORY_MAP) != 0) {
        collect_memory_map(info_addr, out);
    }

#ifdef CONFIG_GUI
    if ((flags & FLAG_FRAMEBUFFER) != 0) {
        collect_framebuffer(info_addr, out);
    }
#endif

    if (!out->has_memory_map) {
        return Multiboot1NoMemoryMap;
    }

    if (!modules_fit) {
        return Multiboot1TooManyModules;
    }

    if (!lines_whole) {
        return Multiboot1ModuleLineTooLong;
    }

    return Multiboot1Ok;
}
