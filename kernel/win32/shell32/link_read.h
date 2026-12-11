/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What SHELL.EXE and SHELL32 read of a shortcut, a .LNK file as Windows 95's
 * shell writes it (run 10's Q94PM: its two links, byte for byte): the
 * program it starts, in which folder and with which arguments, the icon it
 * shows and how its window opens. Pure, so the host tests it on Q94PM's
 * links, and built into both.
 */

#ifndef _LINK_READ_H_
#define _LINK_READ_H_

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define LINK_PATH_SIZE 260

typedef struct ShellLink
{
    /* The target: LinkInfo's local path and its common suffix, else the relative path. */
    char target[LINK_PATH_SIZE];
    char working_directory[LINK_PATH_SIZE];
    char arguments[LINK_PATH_SIZE];
    /* Empty when the link has none. */
    char description[LINK_PATH_SIZE];
    /* Empty when the target's own icon is meant. */
    char icon_file[LINK_PATH_SIZE];
    int32_t icon_index;
    uint32_t show;
    /* HOTKEYF_ flags over the virtual key, 0 for none. */
    uint32_t hot_key;
} ShellLink;

/** @brief Read a .LNK file's bytes; false when they are not a shell link it can read */
bool link_read(const uint8_t *bytes, size_t size, ShellLink *out);

#endif /* _LINK_READ_H_ */
