/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The options NetBSD's kernel is built with (ADR-697), read before every file
 * of it: those it has for itself inside a program, so that a new one comes
 * with the next sync, less what nothing here has a use for. It is read for
 * its macros alone, more than once, and has no guard.
 */

#include <opt/opt_rumpkernel.h>

/* To have it back takes its files too (tools/netbsd_sync.py add), and addresses for it. */
#undef INET6

/* This machine passes nothing on between networks. */
#undef GATEWAY

#undef MPLS
#undef CAN

/* Shares of a line that many use. */
#undef ALTQ
#undef ALTQ_CBQ

/*
 * Ports nobody can guess (RFC 6056), and not the same ones again after a
 * restart: the machines that the last ones were connected to remember those
 * for some minutes, and would refuse them.
 */
#define PORTALGO_INET4_DEFAULT PORTALGO_RANDOM_PICK

/*
 * The window of a new connection, 20 segments. An RTL8139 has 32 KB for all
 * that comes, a full frame takes 1524 bytes of them, and beside a busy program
 * nobody empties it for some hundredths of a second: NetBSD's own window of
 * 32 KB would not fit. It grows from here when a program keeps up.
 */
#define TCP_RECVSPACE (20 * 1460)

/*
 * NetBSD's TCP does more than Windows 95's by itself, and is left to:
 *   windows past 64 KB, and time stamps with them (RFC 7323);
 *   selective acknowledgements (RFC 2018);
 *   a segment sent again at the third acknowledgement in a row that lacks it.
 * Introduced in Windows 98; not in Windows 95.
 */
