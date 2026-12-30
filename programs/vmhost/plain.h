/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_PLAIN_H_
#define _VMHOST_PLAIN_H_

/*
 * A guest in plain memory of its host's own, for an engine to run (ADR-956).
 * What v86.c and pm16.c ask of an x86 kernel, a megabyte at address 0 and a
 * descriptor table, is asked of nobody here, so it is the same on any machine.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where a graphics card shows the guest a part of its memory. */
#define PLAIN_WINDOW 0xA0000U
#define PLAIN_WINDOW_SIZE 0x10000U

/**
 * @brief Give @p vm, a DOS program's, its megabyte and a backend that keeps its
 * memory, but runs nothing: that is for emulated_start() to add
 *
 * @return false when there is no memory for it
 */
bool plain_start(Vm *vm);

/** @brief The same for a Windows program's, which has no megabyte. */
void plain_start_blocks(Vm *vm);

/** @brief An EngineHost's page(): where that memory is; it needs no context. */
engine_page_t plain_page(void *context, uint32_t linear, uint8_t **place_out);

/**
 * @brief An EngineHost's table of pages: what a DOS program has past its
 * megabyte, kept up as that comes and goes
 *
 * @return NULL for a Windows program, whose segments of 16 bits no engine looks
 *         up there, and where there was no memory for it
 */
const uint8_t *plain_pages(void);

/**
 * @brief Let the guest reach a card's memory whole as well, at the host's own
 * address of it, which is the one that DPMI names to a client
 *
 * @return Whether that is new, and an engine to be told of it: a DOS host has
 *         one card, whose memory stays where it is
 */
bool plain_card(uint8_t *memory, uint32_t size);

/**
 * @brief Have the card's memory from @p place on in its window, @p size bytes
 * or as many as go in, and nothing behind them; with NULL the megabyte's own
 * memory is there again
 *
 * Whoever has told an engine of these places tells it of the change.
 */
void plain_window(uint8_t *place, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PLAIN_H_ */
