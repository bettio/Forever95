/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _VMHOST_PACKET_CARD_H_
#define _VMHOST_PACKET_CARD_H_

/*
 * The packet driver's card (ADR-718): one of this process's own on the PC's
 * network, which the network process has it for the asking.
 */

#include <stdbool.h>

#include "packet.h"
#include "win32.h"

/** @brief Whether the PC has a network card, without which no program can have one either */
bool packet_card_there(void);

/**
 * @brief The card, not on the network before it is opened
 *
 * @param program The PSP of the program that runs
 */
const PacketCard *packet_card_start(uint16_t (*program)(void *context), void *context);

/** @brief Wait so long, or until a frame comes */
void packet_card_wait(DWORD milliseconds);

#endif /* _VMHOST_PACKET_CARD_H_ */
