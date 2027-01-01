/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NAMES_H_
#define _NAMES_H_

#include <stdbool.h>
#include <stdint.h>

#include "forever95/fs_protocol.h"

/*
 * Names between the kernel's ANSI, code page 1252 as programs give them
 * (fs_protocol.h), and the UTF-8 FatFs takes (ffconf.h). Every byte of 1252
 * is a character, which UTF-8 writes in one to three bytes.
 */

/* The longest UTF-8 a name of the protocol becomes, its terminator included. */
#define NAMES_UTF8_SIZE (3U * FS_NAME_SIZE + 1U)

/**
 * @brief An ANSI name as UTF-8
 *
 * @param size The room at out, its terminator included
 * @return false when it does not fit, or has a character in it that no name has
 */
bool names_to_utf8(const char *ansi, char *out, uint32_t size);

/**
 * @brief A UTF-8 name as ANSI, a character 1252 has no byte for as '?'
 *        (PROVISIONAL: what Windows 95 showed for one is unmeasured)
 *
 * @param size The room at out, its terminator included; a name too long is cut
 */
void names_from_utf8(const char *utf8, char *out, uint32_t size);

/**
 * @brief Whether the last name of a UTF-8 path is longer than a long name may
 *        be, each character counted by its lead byte
 *
 * FatFs finds such a name invalid, as it finds a character no name may hold;
 * Windows 95 answers 5 for the first (Q72FLOP lname, Q77DRV longsub).
 */
bool names_too_long(const char *path);

#endif /* _NAMES_H_ */
