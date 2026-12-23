/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CARD_MEMORY_H_
#define _CARD_MEMORY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A display card's memory, written in groups where the CPU can (ADR-785).
 * A PC's firmware leaves the cards' addresses uncached: each write crosses the
 * bus alone, and the CPU waits for it. With write combining, neighbouring
 * writes gather in the CPU and cross together. That is for pixels alone, never
 * for a card's registers, where each write and its order count.
 *
 * A virtual machine is left as it is: its card is its host's memory, with no
 * bus to cross, and where a host goes by what a page says, reading it would lose
 * the cache.
 */

/**
 * @brief Ask the CPU what it has, and make its page attribute table ready
 *
 * Before paging is enabled.
 *
 * @return Whether pages can say that they are write combined
 */
bool card_memory_init(void);

/**
 * @brief What a page of a card's memory is mapped with, besides its protection
 *
 * @return VmPageWriteCombined, or 0 on a CPU without the page attribute table
 */
uint32_t card_memory_page_flags(void);

/**
 * @brief Have a range register say the same of a card's memory, where the pages' word is not enough
 *
 * Nothing on a CPU that does not need it, with no register free, or where one
 * the firmware set meets the range: uncached wins there.
 *
 * @param address The memory's first byte, on a page boundary
 * @param size At least a page; what lies past its largest part a register can hold is left out
 */
void card_memory_combine_range(uint32_t address, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _CARD_MEMORY_H_ */
