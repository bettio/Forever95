/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Handles for the system modules, which W16HOST is itself: a program loads
 * USER by its name to call an entry it did not import, as Visual Basic's
 * declared calls do. A module's handle is a block that begins as a module's
 * header does, and its instance another block, each made when it is first
 * asked for. What names each answers to is as Windows 95 has it
 * (run.w16_sysmods).
 */

#include "w16_handlers.h"

#include <stddef.h>

#define HANDLE_BYTES 64U

/* What each module's file is called in Windows' system folder. */
static const char *const system_files[W16ModuleCount] = {
    [W16ModuleKernel] = "KRNL386.EXE",    [W16ModuleUser] = "USER.EXE",
    [W16ModuleGdi] = "GDI.EXE",           [W16ModuleKeyboard] = "KEYBOARD.DRV",
    [W16ModuleShell] = "SHELL.DLL",       [W16ModuleSound] = "MMSOUND.DRV",
    [W16ModuleMmsystem] = "MMSYSTEM.DLL", [W16ModuleVer] = "VER.DLL",
    [W16ModuleWinsock] = "WINSOCK.DLL",   [W16ModuleWin87em] = "WIN87EM.DLL",
    [W16ModuleCommdlg] = "COMMDLG.DLL",   [W16ModuleToolhelp] = "TOOLHELP.DLL",
    [W16ModuleDdeml] = "DDEML.DLL",       [W16ModuleLzexpand] = "LZEXPAND.DLL",
    [W16ModuleSystem] = "SYSTEM.DRV",
};

static char upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

static bool is_file(const char *file, const char *name, uint32_t length)
{
    for (uint32_t at = 0; at < length; at++) {
        if (file[at] == '\0' || file[at] != upper(name[at])) {
            return false;
        }
    }

    return file[length] == '\0';
}

bool w16_system_named(const char *name, uint32_t length, bool to_load, w16_module_t *module_out)
{
    uint32_t base = 0;
    uint32_t stem;

    for (uint32_t at = 0; at < length; at++) {
        if (name[at] == '\\' || name[at] == '/' || name[at] == ':') {
            base = at + 1U;
        }
    }
    name += base;
    length -= base;
    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        if (is_file(system_files[module], name, length)) {
            *module_out = (w16_module_t) module;
            return true;
        }
    }
    for (stem = 0; to_load && stem < length && name[stem] != '.'; stem++) {
    }

    return w16_module_named(name, to_load ? stem : length, module_out);
}

uint16_t w16_system_handle(W16Host *host, w16_module_t module, bool instance)
{
    static const uint8_t signature[2] = {'N', 'E'};
    uint16_t *handle = instance ? &host->system_instances[module] : &host->system_handles[module];

    if (*handle == 0) {
        uint16_t block =
            w16_global_alloc(host->global, W16_GMEM_MOVEABLE | W16_GMEM_ZEROINIT, HANDLE_BYTES);

        *handle = block != 0 ? w16_global_selector(block) : 0U;
        if (*handle != 0 && !instance) {
            (void) cpu_write(host->vm, *handle, 0, signature, sizeof(signature));
        }
    }

    return *handle;
}

bool w16_system_of(const W16Host *host, uint16_t handle, w16_module_t *module_out)
{
    for (uint32_t module = 0; handle != 0 && module < W16ModuleCount; module++) {
        if (host->system_handles[module] == handle || host->system_instances[module] == handle) {
            *module_out = (w16_module_t) module;
            return true;
        }
    }

    return false;
}

const char *w16_system_path(W16Host *host, w16_module_t module)
{
    char *out = host->system_path;
    const char *file = system_files[module];
    uint32_t length = host->os->system_directory(host->os_context, out, W16_LIBRARY_PATH_SIZE);

    if (length + 2U + 12U > W16_LIBRARY_PATH_SIZE) {
        length = 0;
    }
    if (length != 0 && out[length - 1U] != '\\') {
        out[length++] = '\\';
    }
    for (; *file != '\0'; file++) {
        out[length++] = *file;
    }
    out[length] = '\0';

    return out;
}
