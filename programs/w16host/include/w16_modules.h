/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system modules a 16-bit Windows program imports from, KERNEL, USER,
 * GDI, KEYBOARD, SHELL, SOUND, MMSYSTEM, VER, WINSOCK, WIN87EM, COMMDLG,
 * TOOLHELP, DDEML, LZEXPAND and SYSTEM, with every export Windows 95's own have, by ordinal and
 * name (programs/w16host/modules, turned into C by tools/w16_modules.py). They are facts, like the
 * 32-bit registries' ordinals: an export W16HOST.EXE answers is one of these, and one it does not
 * answer still has its name, so that a call to it can say which it was.
 */
#ifndef _W16HOST_W16_MODULES_H_
#define _W16HOST_W16_MODULES_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    W16ModuleKernel,
    W16ModuleUser,
    W16ModuleGdi,
    W16ModuleKeyboard,
    W16ModuleShell,
    W16ModuleSound,
    W16ModuleMmsystem,
    W16ModuleVer,
    W16ModuleWinsock,
    W16ModuleWin87em,
    W16ModuleCommdlg,
    W16ModuleToolhelp,
    W16ModuleDdeml,
    W16ModuleLzexpand,
    W16ModuleSystem,
    W16ModuleCount
} w16_module_t;

/* A constant entry: a value the loader writes into the importer's code, as __WINFLAGS. */
#define W16_EXPORT_CONSTANT 0x0001U

typedef struct
{
    uint16_t ordinal;
    uint16_t flags;
    /* Where its NUL-ended name starts in its module's names. */
    uint16_t name;
} W16Export;

typedef struct
{
    const char *name;
    /* By ordinal, ascending. */
    const W16Export *exports;
    uint16_t count;
    const char *names;
} W16Module;

extern const W16Module w16_modules[W16ModuleCount];

/* The system module @p length characters of @p name name, without case; false for any other. */
bool w16_module_named(const char *name, uint32_t length, w16_module_t *module_out);

/* @p module's export @p ordinal, or NULL when Windows 95's has none. */
const W16Export *w16_export_at(w16_module_t module, uint16_t ordinal);

/* @p module's export named by @p length characters of @p name, without case, or NULL. */
const W16Export *w16_export_named(w16_module_t module, const char *name, uint32_t length);

const char *w16_export_name(w16_module_t module, const W16Export *entry);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_MODULES_H_ */
