/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_system.h"

#define LOW_WORD 0xFFFFU
#define HIGH_WORDS 0xFFFF0000UL

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & HIGH_WORDS) | value;
}

bool w16_int2f(GuestRegs *regs)
{
    switch (regs->eax & LOW_WORD) {
    /* Enhanced-mode Windows, version 4.00. */
    case 0x1600:
        set_word(&regs->eax, 0x0004);
        return true;
    /* Windows 4.00 in enhanced mode (3). */
    case 0x160A:
        set_word(&regs->eax, 0);
        set_word(&regs->ebx, 0x0400);
        set_word(&regs->ecx, 3);
        return true;
    /* The current virtual machine: the System VM, 1, with AX as Windows 95 left it. */
    case 0x1683:
        set_word(&regs->eax, 0x1600);
        set_word(&regs->ebx, 1);
        return true;
    /* No DPMI host for a Windows program to enter, and no XMS: AX left as it was. */
    case 0x1687:
    case 0x4300:
        return true;
    /* MS-DOS 7: AX 0. Windows 95 also answered DX and SI, values of its own DOS. */
    case 0x4A33:
        set_word(&regs->eax, 0);
        return true;
    default:
        return false;
    }
}

bool w16_port_in(uint16_t port, uint8_t *value_out)
{
    switch (port) {
    /* The keyboard controller's port B, as Windows 95 answered it. */
    case 0x61:
        *value_out = 0x30;
        return true;
    /* The master interrupt controller's mask. */
    case 0x21:
        *value_out = 0xB8;
        return true;
    default:
        return false;
    }
}

/* POST's diagnostic port, which Windows 95 let a program write. */
bool w16_port_out(uint16_t port)
{
    return port == 0x80;
}
