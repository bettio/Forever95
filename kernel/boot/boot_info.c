/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "boot_info.h"

#include "libk.h"

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* Where the separator word begins, or NULL when the command line has none. */
static const char *find_separator(const char *command)
{
    size_t i = 0;

    while (command[i] != '\0') {
        while (is_blank(command[i])) {
            i++;
        }

        size_t start = i;

        while (command[i] != '\0' && !is_blank(command[i])) {
            i++;
        }

        if (i - start == sizeof(BOOT_ARGUMENTS_SEPARATOR) - 1 &&
            memcmp(&command[start], BOOT_ARGUMENTS_SEPARATOR, i - start) == 0) {
            return &command[start];
        }
    }

    return NULL;
}

/*
 * Module names arrive as whole command lines: GRUB passes what grub.cfg wrote
 * after the file, and QEMU's direct Multiboot path passes the host path of the
 * file it loaded, followed by whatever was written after it. Each word before
 * the separator counts by its file name alone; the words after it are the
 * program's arguments and name nothing. Returns false once there are no words
 * left.
 */
static bool next_file_name(const char *command, size_t *position, char *out, size_t out_size)
{
    const char *separator = find_separator(command);
    size_t end = separator != NULL ? (size_t) (separator - command) : strlen(command);
    size_t i = *position;

    while (i < end) {
        while (i < end && is_blank(command[i])) {
            i++;
        }

        size_t start = i;

        while (i < end && !is_blank(command[i])) {
            if (command[i] == '/' || command[i] == '\\') {
                start = i + 1;
            }
            i++;
        }

        size_t len = i - start;
        if (len == 0) {
            continue;
        }
        if (len > out_size - 1) {
            len = out_size - 1;
        }

        memcpy(out, &command[start], len);
        out[len] = '\0';
        *position = i;

        return true;
    }

    *position = i;

    return false;
}

bool boot_command_names(const char *command, const char *name)
{
    char file_name[BOOT_MODULE_NAME_SIZE];
    size_t position = 0;

    while (next_file_name(command, &position, file_name, sizeof(file_name))) {
        if (libk_strcasecmp(file_name, name) == 0) {
            return true;
        }
    }

    return false;
}

bool boot_command_file_name(const char *command, char *out, size_t out_size)
{
    size_t position = 0;
    bool found = false;

    while (next_file_name(command, &position, out, out_size)) {
        found = true;
    }

    return found;
}

bool boot_command_arguments(const char *command, char *out, size_t out_size)
{
    const char *separator = find_separator(command);

    out[0] = '\0';
    if (separator == NULL) {
        return true;
    }

    const char *start = separator + sizeof(BOOT_ARGUMENTS_SEPARATOR) - 1;

    while (is_blank(*start)) {
        start++;
    }

    size_t len = strlen(start);

    while (len > 0 && is_blank(start[len - 1])) {
        len--;
    }
    if (len > out_size - 1) {
        return false;
    }

    memcpy(out, start, len);
    out[len] = '\0';

    return true;
}

bool boot_module_file_name(const BootModule *module, char *out, size_t out_size)
{
    return boot_command_file_name(module->name, out, out_size);
}

uint32_t boot_module_size(const BootModule *module)
{
    if (module->end <= module->start) {
        return 0;
    }

    return module->end - module->start;
}

const BootModule *boot_info_find_application(const BootInfo *info)
{
    if (info->modules_len == 1) {
        return &info->modules[0];
    }

    return boot_info_find_module(info, BOOT_APPLICATION_MODULE_NAME);
}

const BootModule *boot_info_find_module(const BootInfo *info, const char *name)
{
    for (size_t i = 0; i < info->modules_len; i++) {
        if (boot_command_names(info->modules[i].name, name)) {
            return &info->modules[i];
        }
    }

    return NULL;
}

bool boot_info_overlaps_ram(const BootInfo *info, uint64_t base, uint64_t size)
{
    for (size_t i = 0; i < info->memory_regions_len; i++) {
        const MemoryRegion *region = &info->memory_regions[i];

        if (region->type == MemoryRegionAvailable && region->base < base + size &&
            base < region->base + region->length) {
            return true;
        }
    }

    return false;
}
