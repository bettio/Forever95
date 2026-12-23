/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* ISC's own header, before the others. What string.h and stdio.h lack for these files is here. */

#ifndef _DNS_PORT_BEFORE_H_
#define _DNS_PORT_BEFORE_H_

#include <ctype.h>
#include <stddef.h>

/* By another name, as a host's own string.h may have it too. */
#define strncasecmp dns_strncasecmp

static inline int dns_strncasecmp(const char *one, const char *other, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        int difference = tolower((unsigned char) one[i]) - tolower((unsigned char) other[i]);

        if (difference != 0 || one[i] == '\0') {
            return difference;
        }
    }

    return 0;
}

/*
 * For names with labels of bits, which were given up in 2002: the functions
 * that call these are not linked, as nothing here writes such a name out.
 */
int sprintf(char *out, const char *format, ...);
long strtol(const char *text, char **end, int base);

#endif /* _DNS_PORT_BEFORE_H_ */
