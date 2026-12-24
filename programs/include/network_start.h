/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETWORK_START_H_
#define _NETWORK_START_H_

/*
 * How WSOCK32.DLL has INIT.EXE start the network of a PC without a network
 * card (ADR-706). Both events are init's, and there only where the boot left
 * no network: the first is set by a program that wants it, the second by init
 * once it has tried, and it stays set.
 */
#define NETWORK_WANTED_EVENT "Forever95NetworkWanted"
#define NETWORK_ANSWERED_EVENT "Forever95NetworkAnswered"

#endif /* _NETWORK_START_H_ */
