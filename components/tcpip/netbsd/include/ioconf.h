/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What config(1) writes for a NetBSD kernel: the functions that make its
 * pseudo-devices (ADR-697). One file of those here reads it, for its own.
 */

#ifndef _IOCONF_H_
#define _IOCONF_H_

void ksymsattach(int count);

#endif /* _IOCONF_H_ */
