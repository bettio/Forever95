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
 * file it loaded. Only the leading file name is of interest.
 */
static void extract_file_name(const char *command, char out[], size_t out_size)
{
    size_t start = 0;
    size_t i = 0;

    while (command[i] != '\0' && command[i] != ' ' && command[i] != '\t') {
        if (command[i] == '/' || command[i] == '\\') {
            start = i + 1;
        }
        i++;
    }

    size_t len = i - start;
    if (len > out_size - 1) {
        len = out_size - 1;
    }

    memcpy(out, &command[start], len);
    out[len] = '\0';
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
    if (info->modules_len == 0) {
        return NULL;
    }

    if (info->modules_len == 1) {
        return &info->modules[0];
    }

    char file_name[BOOT_MODULE_NAME_SIZE];
    for (size_t i = 0; i < info->modules_len; i++) {
        extract_file_name(info->modules[i].name, file_name, sizeof(file_name));

        if (libk_strcasecmp(file_name, BOOT_APPLICATION_MODULE_NAME) == 0) {
            return &info->modules[i];
        }
    }

    return NULL;
}
