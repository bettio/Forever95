/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "boot_info.h"

#include "libk.h"

/*
 * Module names arrive as whole command lines: GRUB passes what grub.cfg wrote
 * after the file, and QEMU's direct Multiboot path passes the host path of the
 * file it loaded, followed by whatever was written after it. Each word is
 * compared by its file name alone.
 */
static bool command_names(const char *command, const char *name)
{
    char file_name[BOOT_MODULE_NAME_SIZE];
    size_t i = 0;

    while (command[i] != '\0') {
        while (command[i] == ' ' || command[i] == '\t') {
            i++;
        }

        size_t start = i;

        while (command[i] != '\0' && command[i] != ' ' && command[i] != '\t') {
            if (command[i] == '/' || command[i] == '\\') {
                start = i + 1;
            }
            i++;
        }

        size_t len = i - start;
        if (len == 0) {
            continue;
        }
        if (len > sizeof(file_name) - 1) {
            len = sizeof(file_name) - 1;
        }

        memcpy(file_name, &command[start], len);
        file_name[len] = '\0';

        if (libk_strcasecmp(file_name, name) == 0) {
            return true;
        }
    }

    return false;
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
        if (command_names(info->modules[i].name, name)) {
            return &info->modules[i];
        }
    }

    return NULL;
}
