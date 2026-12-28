/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WINIPCFG_H_
#define _WINIPCFG_H_

/*
 * What WINIPCFG.EXE shows, as text: its boxes and its file have the same.
 */

#include "win32.h"

#define FACT_SIZE 324U

typedef enum
{
    FactHost,
    /* One of them: each click on the button beside it shows the next. */
    FactNameServer,
    FactAdapter,
    FactHardware,
    FactAddress,
    FactMask,
    FactGateway,
    FactLender,
    FactObtained,
    FactExpires,
    FactsCount
} fact_t;

typedef struct Facts
{
    char text[FactsCount][FACT_SIZE];
    DWORD name_servers;
    /* Whether there is a network card, an address that can be given back, and one to ask for. */
    BOOL card;
    BOOL lent;
    BOOL lendable;
    /* The network is being asked for one. */
    BOOL asking;
} Facts;

/**
 * @brief How the PC is on its network now
 *
 * @param name_server Which of the name servers to show, taken round when there are not so many
 */
void facts_read(Facts *facts, DWORD name_server);

/** @brief Write them to a file, as Windows 95's program does; FALSE when it cannot be made */
BOOL facts_write(const char *path);

/** @brief Give the address back, or ask for one: 0, or the network's error */
DWORD facts_release(void);
DWORD facts_renew(void);

#endif /* _WINIPCFG_H_ */
