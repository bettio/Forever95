/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DNS_RESOLV_H_
#define _DNS_RESOLV_H_

#include <arpa/nameser.h>

/* The two functions of the resolver's that the parser calls. */

static inline int dn_skipname(const u_char *name, const u_char *end)
{
    const u_char *behind = name;

    return ns_name_skip(&behind, end) == 0 ? (int) (behind - name) : -1;
}

static inline int dn_expand(const u_char *message, const u_char *end, const u_char *name, char *out,
                            int size)
{
    return ns_name_uncompress(message, end, name, out, (size_t) size);
}

#endif /* _DNS_RESOLV_H_ */
