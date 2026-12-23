/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DNS_CTYPE_H_
#define _DNS_CTYPE_H_

static inline int isascii(int character)
{
    return character >= 0 && character < 0x80;
}

static inline int isdigit(int character)
{
    return character >= '0' && character <= '9';
}

static inline int isxdigit(int character)
{
    return isdigit(character) || ((character | 0x20) >= 'a' && (character | 0x20) <= 'f');
}

static inline int isupper(int character)
{
    return character >= 'A' && character <= 'Z';
}

static inline int tolower(int character)
{
    return isupper(character) ? character + ('a' - 'A') : character;
}

#endif /* _DNS_CTYPE_H_ */
