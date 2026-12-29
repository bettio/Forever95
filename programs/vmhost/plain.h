/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_PLAIN_H_
#define _VMHOST_PLAIN_H_

/*
 * A DOS host's guest in plain memory of the host's own, for an engine to run
 * (ADR-956). What v86.c asks of an x86 kernel, a megabyte at address 0 and a
 * descriptor table, is asked of nobody here, so it is the same on any machine.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Give @p vm its megabyte and a backend that keeps its memory, but
 * runs nothing: that is for emulated_start() to add
 *
 * @return false when there is no memory for it
 */
bool plain_start(Vm *vm);

/** @brief An EngineHost's page(): where that memory is; it needs no context. */
engine_page_t plain_page(void *context, uint32_t linear, uint8_t **place_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PLAIN_H_ */
