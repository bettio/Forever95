/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _ITEM_LINK_H_
#define _ITEM_LINK_H_

#include "win32.h"

/*
 * A shortcut the kernel writes as the shell writes its own (ADR-230), from
 * the request kernel/win32/shell32/item_link.c reads: PROGMAN's AddItem in
 * SHELL.EXE and OLE32's shell link hand it five paths, the icon's index, the
 * show command, the hot key and a description. The link's folder has to be
 * there; the target need not be. An empty working directory is the target's
 * folder, empty arguments, icon and description are none.
 */
#define ITEM_LINK_CALL 0xF01DUL

typedef struct
{
    char link[MAX_PATH];
    char target[MAX_PATH];
    char arguments[MAX_PATH];
    char working[MAX_PATH];
    char icon[MAX_PATH];
    LONG icon_index;
    DWORD show;
    DWORD hot_key;
    char description[MAX_PATH];
} ItemLinkRequest;

/** @brief Has the kernel write the link: 0, or the Win32 error that stopped it */
static inline DWORD item_link_write(const ItemLinkRequest *request)
{
    DWORD id = ITEM_LINK_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(request) : : "edx", "memory");

    return id;
}

#endif /* _ITEM_LINK_H_ */
