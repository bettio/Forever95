/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_DOSFAULT_H_
#define _VMHOST_DOSFAULT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

/** What is said of an exception that ended a DOS program (ADR-357). */
typedef struct
{
    /* What the program did, a sentence. */
    char words[64];
    /* Where: "008F:2723", the offset longer where it is. */
    char place[16];
    /* The interrupts it was serving, "None" or their numbers. */
    char served[64];
    /* The log's line. */
    char line[64];
} DosFaultTexts;

/**
 * @brief Compose them for exception @p vector at @p regs, with the interrupt
 *        lines in service in @p served, a bit each
 */
void dosfault_texts(uint32_t vector, const GuestRegs *regs, uint16_t served,
                    DosFaultTexts *texts_out);

/**
 * @brief Show Windows 95's box for it over the console's window, until it is closed
 *
 * @return false where there is no window system, and nothing was shown
 */
bool dosfault_show(const DosFaultTexts *texts);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOSFAULT_H_ */
