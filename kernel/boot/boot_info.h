/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BOOT_INFO_H_
#define _BOOT_INFO_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"

#define BOOT_INFO_MEMORY_REGIONS_CAPACITY 32
/*
 * With no filesystem, every program and library a boot may run arrives as a
 * module, and one boot is meant to run several programs, so the protected
 * runtime specification asks for at least 128 (ADR-048). The name is the whole
 * module command line, which on QEMU's direct path starts with a host path
 * that can be long (ADR-042).
 */
#define BOOT_INFO_MODULES_CAPACITY 128
#define BOOT_MODULE_NAME_SIZE 256

/* The information block, the memory map buffer and the module table. */
#define BOOT_INFO_BOOTLOADER_RANGES_CAPACITY 4

/*
 * The word that ends a module's names: whatever follows it on the module's
 * command line is handed to the program as its arguments (ADR-071).
 */
#define BOOT_ARGUMENTS_SEPARATOR "--"

/*
 * A word on a module's command line that makes the module the library the
 * catalog keeps apart from its objects, after them in every search: COMDLG32.DLL
 * in a GUI build (ADR-252). It is not one of the boot's modules: it is not
 * counted, it never makes a lone module two, and it takes no place among the
 * 128. Its file name is the line's last name, as any module's is.
 */
#define BOOT_BUILTIN_MODULE_WORD "BUILTIN"

/** File name the application module is expected to carry. */
#define BOOT_APPLICATION_MODULE_NAME "APP.EXE"
#define BOOT_INPUT_MODULE_NAME "STDIN.TXT"

typedef enum
{
    MemoryRegionAvailable,
    MemoryRegionReserved
} memory_region_type_t;

typedef struct
{
    uint64_t base;
    uint64_t length;
    memory_region_type_t type;
} MemoryRegion;

typedef struct
{
    uint32_t start;
    uint32_t end;
    char name[BOOT_MODULE_NAME_SIZE];
} BootModule;

/*
 * Everything the kernel keeps from the handover, in a form that outlives the
 * bootloader's own structures. Nothing here points into bootloader memory,
 * because that memory may be reclaimed.
 *
 * bootloader_ranges is the exception in spirit: it does not point at that
 * memory, it records where it was, so the physical range manager can keep the
 * allocator away from storage the bootloader still owns.
 */
/*
 * The framebuffer a Multiboot loader set up, as it described it, checked for
 * nothing yet: the display backend decides whether it can use it (ADR-069).
 * The channel fields mean something only for direct RGB.
 */
typedef enum
{
    BootFramebufferIndexed = 0,
    BootFramebufferRgb = 1,
    BootFramebufferText = 2
} boot_framebuffer_type_t;

typedef struct
{
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bits_per_pixel;
    uint8_t type;
    uint8_t red_shift;
    uint8_t red_bits;
    uint8_t green_shift;
    uint8_t green_bits;
    uint8_t blue_shift;
    uint8_t blue_bits;
} BootFramebuffer;

typedef struct
{
    MemoryRegion memory_regions[BOOT_INFO_MEMORY_REGIONS_CAPACITY];
    BootModule modules[BOOT_INFO_MODULES_CAPACITY];
    PhysRange bootloader_ranges[BOOT_INFO_BOOTLOADER_RANGES_CAPACITY];
    size_t memory_regions_len;
    size_t modules_len;
    size_t bootloader_ranges_len;
    bool has_memory_map;
    /* The first module named BOOT_BUILTIN_MODULE_WORD, kept out of modules. */
    BootModule builtin;
    bool has_builtin;
#ifdef CONFIG_GUI
    BootFramebuffer framebuffer;
    bool has_framebuffer;
#endif
} BootInfo;

/**
 * @brief Number of bytes the module occupies
 */
uint32_t boot_module_size(const BootModule *module);

/**
 * @brief Locate the module holding the Windows application image
 *
 * A single module is taken to be the application whatever it is called, since
 * QEMU's direct Multiboot path names the module after its host path rather
 * than after the file. With several modules, the one named
 * BOOT_APPLICATION_MODULE_NAME wins, as boot_info_find_module decides it.
 *
 * @param info Boot information to search
 * @return The application module, or NULL when there is none
 */
const BootModule *boot_info_find_application(const BootInfo *info);

/**
 * @brief Whether a module command line names a file
 *
 * True when any word of command before the separator has name as its file
 * name, ignoring ASCII case. This is the rule boot_info_find_module applies to each module; it is
 * separate so that a copy of the command line can be matched the same way.
 *
 * @param command A module command line
 * @param name File name to look for, without a directory
 * @return true when a word of command is called name
 */
bool boot_command_names(const char *command, const char *name);

/**
 * @brief The file name a module command line gives
 *
 * The last word of command before the separator, without any directory.
 *
 * @param command A module command line
 * @param[out] out Receives the name, cut to out_size - 1 characters
 * @param out_size Bytes available at out, at least 1
 * @return false when command has no words at all
 */
bool boot_command_file_name(const char *command, char *out, size_t out_size);

/**
 * @brief The arguments a module command line gives its program
 *
 * Everything after the separator word, without the blanks around it, or the
 * empty string when there is no separator.
 *
 * @param command A module command line
 * @param[out] out Receives the arguments
 * @param out_size Bytes available at out, at least 1
 * @return false when the arguments do not fit
 */
bool boot_command_arguments(const char *command, char *out, size_t out_size);

/**
 * @brief The file name a module was given
 *
 * The last word of the module's command line before the separator, without
 * any directory. That is
 * the name written after the path on both boot paths, and the file's own name
 * when nothing was written after it (ADR-042).
 *
 * @param module Module to name
 * @param[out] out Receives the name, cut to out_size - 1 characters
 * @param out_size Bytes available at out, at least 1
 * @return false when the command line has no words at all
 */
bool boot_module_file_name(const BootModule *module, char *out, size_t out_size);

/**
 * @brief Locate a module by the file name it was given
 *
 * A module is called name when any word of its command line has name as its
 * file name, ignoring ASCII case. GRUB passes only what grub.cfg wrote after
 * the file, while QEMU's direct path passes the host path first and anything
 * given after it second, so a name that has to work on both boot paths is
 * written as a word of its own.
 *
 * @param info Boot information to search
 * @param name File name to look for, without a directory
 * @return The first module called name, or NULL when there is none
 */
const BootModule *boot_info_find_module(const BootInfo *info, const char *name);

/**
 * @brief Whether any RAM the loader's memory map lists lies in a physical range
 *
 * The map's own entries, before the kernel clips them to what it manages:
 * RAM below 1 MiB and above the cap counts. A component maps device memory
 * only where this says none (ADR-402).
 */
bool boot_info_overlaps_ram(const BootInfo *info, uint64_t base, uint64_t size);

#ifdef __cplusplus
}
#endif

#endif /* _BOOT_INFO_H_ */
