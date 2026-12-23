/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_LEAVE_H_
#define _FOREVER95_LEAVE_H_

/*
 * The end of a component that has nothing to do on this machine, a driver
 * whose card is not there, ours beside Microkit's interface (ADR-694). Its
 * memory and its place among the processes go back. It is no failure: a boot
 * goes on with the next component, and nobody starts it again.
 */
__attribute__((noreturn)) void forever95_leave(void);

#endif /* _FOREVER95_LEAVE_H_ */
