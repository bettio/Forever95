/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_system.h"

#include <stddef.h>

#define LOW_WORD 0xFFFFU
#define HIGH_WORDS 0xFFFF0000UL
#define DRIVES 26U

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & HIGH_WORDS) | value;
}

/* The CD-ROM drives, how many and the first one's number, 0 being A:. */
static uint32_t cd_drives(const DosOs *os, void *context, uint8_t *first_out)
{
    uint32_t count = 0;

    for (uint8_t drive = 0; os->drive_kind != NULL && drive < DRIVES; drive++) {
        if (os->drive_kind(context, drive) == DosDriveForeign) {
            *first_out = count == 0 ? drive : *first_out;
            count++;
        }
    }

    return count;
}

/*
 * The CD-ROM extensions' functions, as Windows 95's own file system for CDs
 * answers them: how many drives there are, from which on (0), whether CX's
 * is one (0Bh), the version, 2.95 (0Ch). With no such drive nobody answers
 * (PROVISIONAL: it was asked on a PC with one).
 */
static bool cd_call(const DosOs *os, void *context, GuestRegs *regs)
{
    uint8_t first = 0;
    uint32_t count = cd_drives(os, context, &first);

    if (count == 0) {
        return true;
    }
    switch (regs->eax & LOW_WORD) {
    case 0x1500:
        set_word(&regs->eax, 0x15FF);
        set_word(&regs->ebx, (uint16_t) count);
        set_word(&regs->ecx, first);
        return true;
    case 0x150B:
        set_word(&regs->eax, (regs->ecx & LOW_WORD) < DRIVES &&
                                     os->drive_kind(context, (uint8_t) regs->ecx) == DosDriveForeign
                                 ? 1U
                                 : 0U);
        set_word(&regs->ebx, 0xADAD);
        return true;
    case 0x150C:
        set_word(&regs->ebx, 0x025F);
        return true;
    default:
        return false;
    }
}

bool w16_int2f(const DosOs *os, void *context, GuestRegs *regs)
{
    switch (regs->eax & LOW_WORD) {
    /* SHARE and a network's redirector are there. */
    case 0x1000:
    case 0x1100:
        regs->eax |= 0xFFU;
        return true;
    case 0x1500:
    case 0x150B:
    case 0x150C:
        return cd_call(os, context, regs);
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
