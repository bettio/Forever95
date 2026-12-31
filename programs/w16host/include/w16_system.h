/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Windows 95 answers a 16-bit Windows program beyond DOS's functions
 * (W1: Q101VERS, Q101IOPL): the multiplex functions of INT 2Fh it was asked,
 * and the ports it was read and written through. Pure. The DOS host's
 * programs get none of them (PROVISIONAL: B8 measures them under DOS).
 */
#ifndef _W16HOST_W16_SYSTEM_H_
#define _W16HOST_W16_SYSTEM_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief INT 2Fh with @p regs, the drives being those that @p os knows
 *
 * @return true when it answered, false for a function it leaves to DOS
 */
bool w16_int2f(const DosOs *os, void *context, GuestRegs *regs);

/** @brief The byte read from @p port, or false when no device answers there. */
bool w16_port_in(uint16_t port, uint8_t *value_out);

/** @brief Whether a byte written to @p port is taken. */
bool w16_port_out(uint16_t port);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_SYSTEM_H_ */
