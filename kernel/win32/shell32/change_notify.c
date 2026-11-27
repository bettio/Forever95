/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, since PE32 binaries bind to them by name (AVMCCS-S001, ADR-016). */

/*
 * SHChangeNotify (#210): a program telling the shell what it changed. Explorer's
 * folder windows show it with their own look at the folder, about 2 s on
 * (98N2:10-15): SHCNE_UPDATEITEM shows an item's new details, SHCNE_ATTRIBUTES
 * drops a file newly hidden. SHELL32 hands the shell each change as WM_COPYDATA
 * of kind 3 (ADR-228): the event, the flags, then the items, two NUL-ended paths
 * for a SHCNF_PATH or SHCNF_IDLIST (the flags then saying SHCNF_PATH), or a
 * SHCNF_DWORD's two values. The shell has it when the call returns, so
 * SHCNF_FLUSH asks for nothing more. With no shell, nothing.
 */

#include "shell32.h"

#include <stddef.h>

#include "libk.h"
#include "process.h"

#define SHCNE_UPDATEIMAGE 0x00008000U

#define SHCNF_IDLIST 0x0000U
#define SHCNF_PATH 0x0001U
#define SHCNF_DWORD 0x0003U
#define SHCNF_TYPE 0x00FFU

/* What WM_COPYDATA carries between processes, less the event and the flags. */
#define CHANGE_ITEMS_MAX 236U

typedef struct
{
    uint32_t event;
    uint32_t flags;
    char items[CHANGE_ITEMS_MAX];
} ShellChange;

/* An item's path, empty for none; false when it names no file-system place. */
static bool item_path(uint32_t type, DWORD item, char path[FILE_PATH_MAX])
{
    path[0] = '\0';
    if (item == 0) {
        return true;
    }
    if (type == SHCNF_PATH) {
        return process_user_string(path, FILE_PATH_MAX, (const char *) (uintptr_t) item) ==
               UserAccessOk;
    }

    return shell32_list_path(item, path);
}

static void tell(const ShellChange *change, uint32_t items_size)
{
    (void) shell32_tell_shell(SHELL32_SHELL_CHANGE, change,
                              (uint32_t) (offsetof(ShellChange, items) + items_size));
}

/*
 * Paths too long to carry together are not told (PROVISIONAL), nor are kinds
 * of item no window here shows (printers).
 */
void WINAPI sh32_SHChangeNotify(LONG wEventId, UINT uFlags, DWORD dwItem1, DWORD dwItem2)
{
    static char first[FILE_PATH_MAX];
    static char second[FILE_PATH_MAX];
    ShellChange change = {.event = (uint32_t) wEventId, .flags = uFlags};
    uint32_t type = uFlags & SHCNF_TYPE;

    if (type == SHCNF_DWORD) {
        uint32_t values[2] = {dwItem1, dwItem2};

        memcpy(change.items, values, sizeof(values));
        tell(&change, sizeof(values));
        return;
    }
    if ((type != SHCNF_PATH && type != SHCNF_IDLIST) || !item_path(type, dwItem1, first) ||
        !item_path(type, dwItem2, second)) {
        return;
    }

    uint32_t first_size = (uint32_t) strlen(first) + 1;
    uint32_t second_size = (uint32_t) strlen(second) + 1;

    if (first_size + second_size > CHANGE_ITEMS_MAX) {
        return;
    }
    memcpy(change.items, first, first_size);
    memcpy(change.items + first_size, second, second_size);
    change.flags = (uFlags & ~SHCNF_TYPE) | SHCNF_PATH;
    tell(&change, first_size + second_size);
}

void shell32_tell_bin_icon(uint32_t index)
{
    ShellChange change = {.event = SHCNE_UPDATEIMAGE, .flags = SHCNF_DWORD};
    uint32_t values[2] = {index, 0};

    memcpy(change.items, values, sizeof(values));
    tell(&change, sizeof(values));
}
