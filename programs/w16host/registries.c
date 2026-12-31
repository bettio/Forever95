/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_host.h"

#include <stddef.h>

#include "cd16_registry.h"
#include "dd16_registry.h"
#include "fp16_registry.h"
#include "g16_registry.h"
#include "k16_registry.h"
#include "kb16_registry.h"
#include "lz16_registry.h"
#include "mm16_registry.h"
#include "sh16_registry.h"
#include "snd16_registry.h"
#include "sy16_registry.h"
#include "th16_registry.h"
#include "u16_registry.h"
#include "ver16_registry.h"
#include "w16_handlers.h"
#include "wsk16_registry.h"

#define W16_BUILT(ordinal, name, kind, bytes, handler) {ordinal, kind, bytes, handler, #name},

static const W16Built kernel_built[] = {W16_KERNEL_ENTRIES(W16_BUILT)};
static const W16Built user_built[] = {W16_USER_ENTRIES(W16_BUILT)};
static const W16Built gdi_built[] = {W16_GDI_ENTRIES(W16_BUILT)};
static const W16Built keyboard_built[] = {W16_KEYBOARD_ENTRIES(W16_BUILT)};
static const W16Built shell_built[] = {W16_SHELL_ENTRIES(W16_BUILT)};
static const W16Built sound_built[] = {W16_SOUND_ENTRIES(W16_BUILT)};
static const W16Built mmsystem_built[] = {W16_MMSYSTEM_ENTRIES(W16_BUILT)};
static const W16Built ver_built[] = {W16_VER_ENTRIES(W16_BUILT)};
static const W16Built winsock_built[] = {W16_WINSOCK_ENTRIES(W16_BUILT)};
static const W16Built win87em_built[] = {W16_WIN87EM_ENTRIES(W16_BUILT)};
static const W16Built commdlg_built[] = {W16_COMMDLG_ENTRIES(W16_BUILT)};
static const W16Built toolhelp_built[] = {W16_TOOLHELP_ENTRIES(W16_BUILT)};
static const W16Built ddeml_built[] = {W16_DDEML_ENTRIES(W16_BUILT)};
static const W16Built lzexpand_built[] = {W16_LZEXPAND_ENTRIES(W16_BUILT)};
static const W16Built system_built[] = {W16_SYSTEM_ENTRIES(W16_BUILT)};

const W16Registry w16_registries[W16ModuleCount] = {
    {kernel_built, sizeof(kernel_built) / sizeof(kernel_built[0])},
    {user_built, sizeof(user_built) / sizeof(user_built[0])},
    {gdi_built, sizeof(gdi_built) / sizeof(gdi_built[0])},
    {keyboard_built, sizeof(keyboard_built) / sizeof(keyboard_built[0])},
    {shell_built, sizeof(shell_built) / sizeof(shell_built[0])},
    {sound_built, sizeof(sound_built) / sizeof(sound_built[0])},
    {mmsystem_built, sizeof(mmsystem_built) / sizeof(mmsystem_built[0])},
    {ver_built, sizeof(ver_built) / sizeof(ver_built[0])},
    {winsock_built, sizeof(winsock_built) / sizeof(winsock_built[0])},
    {win87em_built, sizeof(win87em_built) / sizeof(win87em_built[0])},
    {commdlg_built, sizeof(commdlg_built) / sizeof(commdlg_built[0])},
    {toolhelp_built, sizeof(toolhelp_built) / sizeof(toolhelp_built[0])},
    {ddeml_built, sizeof(ddeml_built) / sizeof(ddeml_built[0])},
    {lzexpand_built, sizeof(lzexpand_built) / sizeof(lzexpand_built[0])},
    {system_built, sizeof(system_built) / sizeof(system_built[0])},
};
