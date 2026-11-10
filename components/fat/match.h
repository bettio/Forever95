/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MATCH_H_
#define _MATCH_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * Windows 95's wildcards, as FindFirstFileA matched them (Q69NAME wild,
 * Q56DIR find), fitted to every pattern those traces hold:
 *
 * - trailing blanks go, then trailing dots ("*.txt." is "*.txt", "*." is "*");
 * - an entry matches when its long name or its alias does, case ignored as
 *   code page 1252 ignores it;
 * - '*' matches any run of characters, dots included, '?' exactly one;
 * - a last ".*" may match nothing in a name with no dot ("*.*" takes "abc");
 * - in a pattern with no dot, trailing '?' may match nothing at the end of a
 *   name with no dot ("????" takes "abc"; PROVISIONAL: one line shows it).
 *
 * Names and patterns are ANSI, at most MATCH_NAME_MAX characters. Pure, so
 * the host holds it to the traces themselves (host.fat_match).
 */

#define MATCH_NAME_MAX 260U

/**
 * @brief Whether an entry matches a pattern
 *
 * @param alias The entry's short name, or NULL when its long name is its only one
 */
bool match_entry(const char *pattern, const char *long_name, const char *alias);

#endif /* _MATCH_H_ */
