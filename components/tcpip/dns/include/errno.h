/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DNS_ERRNO_H_
#define _DNS_ERRNO_H_

/* Written, and read by nobody: that something went wrong is all that counts. */
extern int dns_errno;
#define errno dns_errno

enum
{
    ENOENT = 2,
    ENODEV = 19,
    EISDIR = 21,
    EINVAL = 22,
    EMSGSIZE = 40,
    ENAMETOOLONG = 63
};

#endif /* _DNS_ERRNO_H_ */
