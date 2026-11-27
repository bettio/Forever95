/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Items' pictures, one icon for each place SHELL32 names a picture by, for
 * every folder window of the shell's, on whatever thread: SHGetFileInfoA
 * makes a new icon at every call, and the window system holds 256 for the
 * whole machine, where Windows 95 keeps one system image list. Past the
 * cache's room an item takes SHELL32's own icon for it, uncached
 * (PROVISIONAL).
 */

#include "shell.h"

#define ICONS_MAX 96

typedef struct
{
    char file[MAX_PATH];
    int index;
    HICON icon;
} CachedIcon;

static CachedIcon cache[ICONS_MAX];
static int cached;
static CRITICAL_SECTION lock;

void shell_icons_start(void)
{
    InitializeCriticalSection(&lock);
}

HICON shell_icon_of(const char *path)
{
    SHFILEINFOA where;
    SHFILEINFOA made;
    HICON icon = 0;

    where.szDisplayName[0] = '\0';
    where.iIcon = 0;
    SHGetFileInfoA(path, 0, &where, sizeof(where), SHGFI_ICONLOCATION);
    EnterCriticalSection(&lock);
    for (int index = 0; index < cached; index++) {
        if (cache[index].index == where.iIcon &&
            lstrcmpiA(cache[index].file, where.szDisplayName) == 0) {
            icon = cache[index].icon;
            break;
        }
    }
    if (icon == 0) {
        made.hIcon = 0;
        SHGetFileInfoA(path, 0, &made, sizeof(made), SHGFI_ICON | SHGFI_LARGEICON);
        icon = made.hIcon;
        if (icon != 0 && cached < ICONS_MAX && where.szDisplayName[0] != '\0') {
            lstrcpynA(cache[cached].file, where.szDisplayName, MAX_PATH);
            cache[cached].index = where.iIcon;
            cache[cached].icon = icon;
            cached++;
        }
    }
    LeaveCriticalSection(&lock);

    return icon;
}
